/* Kindle 4 platform for the k4ui interface.
 *
 * Replaces Revive's `home` when it is installed as /mnt/us/revive/bin/home:
 * framebuffer + e-ink refresh modes, keypad/five-way input, power signals from
 * revive-session, LIPC status (battery, Wi-Fi, clock), the existing books in
 * /mnt/us/documents, our own downloads, wallpapers, save file, and HTTPS
 * requests through mbedTLS. Nothing here ever deletes files in documents/. */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <sys/reboot.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/vfs.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/error.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>

#include "app.h"
#include "epub.h"
#include "gfx.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_HDR
#define STBI_NO_PIC
#define STBI_NO_PNM
#include "stb_image.h"

/* Kernel input event (32-bit ARM: struct timeval is two 32-bit longs, so the
 * whole record is 16 bytes). Declared here because <linux/input.h> defines
 * KEY_UP/KEY_DOWN... macros that clash with the Key enum in app.h. */
struct input_event {
    struct timeval time;
    unsigned short type;
    unsigned short code;
    int value;
};
#define EV_KEY 1

#define US_DIR          "/mnt/us"
#define DOCS_DIR        "/mnt/us/documents"
#define OWN_DIR         "/mnt/us/k4ui"
#define OWN_LIB         "/mnt/us/k4ui/library"
#define OWN_FILES       "/mnt/us/k4ui/files"
#define OWN_WP          "/mnt/us/k4ui/wallpapers"
#define REVIVE_WP       "/mnt/us/revive/wallpapers"
#define SAVE_FILE       "/mnt/us/k4ui/k4ui.save"
#define SETUP_FLAG      "/mnt/us/k4ui/setup.done"
#define ORDER_FILE      "/mnt/us/k4ui/order.txt"
#define CLIP_FILE       "/mnt/us/k4ui/clipboard.txt"
#define LOG_FILE        "/mnt/us/k4ui/k4ui.log"
#define FONT_DIR        "/mnt/us/koreader/fonts/noto"
#define KOREADER_SH     "/mnt/us/koreader/koreader.sh"
#define CA_BUNDLE       "/mnt/us/koreader/data/ca-bundle.crt"
#define NEXT_JSON       "/tmp/revive/next.json"
#define WIFI_CREDS      "/mnt/us/k4ui/wifi.txt"
#define EINK_DIR        "/sys/devices/platform/eink_fb.0"
#define FB_DEV          "/dev/fb0"

/* ------------------------------------------------------------------ log --- */

static time_t clock_now(void);
static int g_clock_synced;
static int g_clock_tries;
static int g_clock_need_sync = 1;

static void usb_msg(const char *fmt, ...);
static int g_log_mem; /* while the USB export is active: keep log lines in RAM */

static void klog(const char *fmt, ...)
{
    if (g_log_mem) {
        char line[300];
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(line, sizeof(line), fmt, ap);
        va_end(ap);
        usb_msg("%s", line);
        return;
    }
    FILE *f = fopen(LOG_FILE, "a");
    if (!f)
        return;
    struct stat st;
    if (fstat(fileno(f), &st) == 0 && st.st_size > 128 * 1024) {
        fclose(f);
        f = fopen(LOG_FILE, "w");
        if (!f)
            return;
    }
    time_t t = clock_now();
    struct tm tm;
    localtime_r(&t, &tm);
    fprintf(f, "%02d:%02d:%02d ", tm.tm_hour, tm.tm_min, tm.tm_sec);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

static void mkdir_p(const char *path)
{
    char tmp[512];
    snprintf(tmp, sizeof(tmp), "%s", path);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(tmp, 0755);
            *p = '/';
        }
    }
    mkdir(tmp, 0755);
}

/* Directory listing through getdents64. glibc opendir() fails with EINVAL on
 * this old Kindle kernel, while open() and the syscall work. */
typedef struct {
    int fd;
    int pos, len;
    char buf[4096];
    struct { char d_name[256]; } ent;
} K4Dir;
struct k4_dirent { char d_name[256]; };
struct k4_dirent64 {
    uint64_t d_ino;
    int64_t d_off;
    unsigned short d_reclen;
    unsigned char d_type;
    char d_name[];
};
static K4Dir *k4_opendir(const char *path)
{
    int fd = open(path, O_RDONLY);
    if (fd < 0)
        return NULL;
    K4Dir *d = calloc(1, sizeof(*d));
    if (!d) {
        close(fd);
        return NULL;
    }
    d->fd = fd;
    return d;
}
static struct k4_dirent *k4_readdir(K4Dir *d)
{
    if (!d)
        return NULL;
    if (d->pos >= d->len) {
#ifdef SYS_getdents64
        long n = syscall(SYS_getdents64, d->fd, d->buf, sizeof(d->buf));
#else
        long n = syscall(__NR_getdents64, d->fd, d->buf, sizeof(d->buf));
#endif
        if (n <= 0)
            return NULL;
        d->pos = 0;
        d->len = (int)n;
    }
    struct k4_dirent64 *kd = (struct k4_dirent64 *)(d->buf + d->pos);
    if (kd->d_reclen < 19 || d->pos + kd->d_reclen > d->len)
        return NULL;
    d->pos += kd->d_reclen;
    snprintf(d->ent.d_name, sizeof(d->ent.d_name), "%s", kd->d_name);
    return (struct k4_dirent *)&d->ent;
}
static void k4_closedir(K4Dir *d)
{
    if (d) {
        close(d->fd);
        free(d);
    }
}

static uint32_t mono_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)((uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u);
}

/* ------------------------------------------------------------ framebuffer --- */

static int g_fb = -1;
static uint32_t g_fb_w = SCREEN_W, g_fb_h = SCREEN_H, g_fb_stride = SCREEN_W;
static int g_eink_ok;
static uint8_t g_last_frame[SCREEN_W * SCREEN_H];
static int g_have_last;
static int g_partial_count;
static int g_force_full;

static void sysfs_write(const char *name, const char *val)
{
    char path[256];
    snprintf(path, sizeof(path), "%s/%s", EINK_DIR, name);
    int fd = open(path, O_WRONLY);
    if (fd < 0)
        return;
    if (write(fd, val, strlen(val)) < 0)
        klog("sysfs %s=%s failed: %s", name, val, strerror(errno));
    close(fd);
}

static int fb_open(void)
{
    g_fb = open(FB_DEV, O_RDWR | O_CLOEXEC);
    if (g_fb < 0) {
        klog("open %s failed: %s", FB_DEV, strerror(errno));
        return 0;
    }
    struct fb_var_screeninfo var;
    struct fb_fix_screeninfo fix;
    memset(&var, 0, sizeof(var));
    memset(&fix, 0, sizeof(fix));
    if (ioctl(g_fb, FBIOGET_VSCREENINFO, &var) < 0 || ioctl(g_fb, FBIOGET_FSCREENINFO, &fix) < 0) {
        klog("fb ioctl failed: %s", strerror(errno));
        close(g_fb);
        g_fb = -1;
        return 0;
    }
    g_fb_w = var.xres;
    g_fb_h = var.yres;
    g_fb_stride = fix.line_length ? fix.line_length : var.xres;
    klog("fb %ux%u stride %u", g_fb_w, g_fb_h, g_fb_stride);
    if (g_fb_w != SCREEN_W || g_fb_h != SCREEN_H) {
        klog("unexpected framebuffer size");
        close(g_fb);
        g_fb = -1;
        return 0;
    }
    g_eink_ok = 1;
    sysfs_write("override_upd_mode", "2");
    sysfs_write("skip_buffers_equal", "0");
    return 1;
}

static void fb_restore(void)
{
    if (g_fb < 0)
        return;
    if (g_eink_ok) {
        sysfs_write("override_upd_mode", "0");
        sysfs_write("skip_buffers_equal", "1");
    }
    close(g_fb);
    g_fb = -1;
}

struct update_area {
    int x1, y1, x2, y2;
    int which_fx;
    unsigned char *buffer;
};
#define FBIO_EINK_UPDATE_DISPLAY_AREA 18141

/* Writes the gray frame to the inverted Kindle framebuffer and triggers an
 * e-ink update. Returns 1 when the screen was refreshed. */
static int fb_present(const uint8_t *px, int full)
{
    if (g_fb < 0)
        return 0;
    if (!full && g_have_last && memcmp(px, g_last_frame, sizeof(g_last_frame)) == 0)
        return 0;
    if (!full && g_partial_count >= 14)
        full = 1;
    if (full)
        sysfs_write("override_upd_mode", "3");
    uint8_t row[SCREEN_W];
    int ok = 1;
    for (int y = 0; y < SCREEN_H; y++) {
        const uint8_t *src = px + y * SCREEN_W;
        for (int x = 0; x < SCREEN_W; x++)
            row[x] = (uint8_t)(255 - src[x]);
        off_t off = (off_t)y * g_fb_stride;
        if (pwrite(g_fb, row, SCREEN_W, off) != SCREEN_W) {
            ok = 0;
            break;
        }
    }
    if (ok) {
        struct update_area ua;
        memset(&ua, 0, sizeof(ua));
        ua.x1 = 0;
        ua.y1 = 0;
        ua.x2 = SCREEN_W;
        ua.y2 = SCREEN_H;
        ua.which_fx = full ? 1 : 0;
        ua.buffer = NULL;
        if (ioctl(g_fb, FBIO_EINK_UPDATE_DISPLAY_AREA, &ua) < 0) {
            klog("eink update failed: %s", strerror(errno));
            ok = 0;
        }
    }
    if (full) {
        sysfs_write("override_upd_mode", "2");
        g_partial_count = 0;
    } else if (ok) {
        g_partial_count++;
    }
    memcpy(g_last_frame, px, sizeof(g_last_frame));
    g_have_last = 1;
    return ok;
}

/* ------------------------------------------------------------ app globals --- */

static App *g_app;
static Gfx *g_gfx;
static int g_quit;
static int g_sleeping;
static int g_status_refresh_due;

static volatile sig_atomic_t g_sig_sleep, g_sig_wake, g_sig_hup, g_sig_term, g_sig_alarm;

static void on_signal(int sig)
{
    if (sig == SIGUSR1)
        g_sig_sleep = 1;
    else if (sig == SIGUSR2)
        g_sig_wake = 1;
    else if (sig == SIGHUP)
        g_sig_hup = 1;
    else if (sig == SIGALRM)
        g_sig_alarm = 1;
    else if (sig == SIGTERM || sig == SIGINT)
        g_sig_term = 1;
}

static void draw_present(int full)
{
    if (!g_app || !g_gfx)
        return;
    app_draw(g_app, g_gfx);
    if (g_force_full) {
        full = 1;
        g_force_full = 0;
    }
    fb_present(gfx_pixels(g_gfx), full);
}

void app_flush(void)
{
    if (g_app && g_gfx)
        draw_present(0);
}

/* ----------------------------------------------------------------- store --- */

int app_store_get(char *out, int out_size)
{
    if (!out || out_size < 1)
        return -1;
    out[0] = '\0';
    FILE *f = fopen(SAVE_FILE, "rb");
    if (!f)
        return -1;
    size_t n = fread(out, 1, (size_t)out_size - 1, f);
    out[n] = '\0';
    fclose(f);
    return (int)n;
}

int app_store_put(const char *text)
{
    if (!text)
        return 0;
    mkdir_p(OWN_DIR);
    char tmp[256];
    snprintf(tmp, sizeof(tmp), "%s.tmp", SAVE_FILE);
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0) {
        klog("save open failed: %s", strerror(errno));
        return 0;
    }
    size_t len = strlen(text), done = 0;
    int ok = 1;
    while (done < len) {
        ssize_t w = write(fd, text + done, len - done);
        if (w <= 0) {
            if (errno == EINTR)
                continue;
            ok = 0;
            break;
        }
        done += (size_t)w;
    }
    if (ok && fsync(fd) < 0)
        ok = 0;
    close(fd);
    if (!ok || rename(tmp, SAVE_FILE) < 0) {
        klog("save failed: %s", strerror(errno));
        unlink(tmp);
        return 0;
    }
    return 1;
}

void app_set_clipboard(const char *text)
{
    if (!text)
        return;
    mkdir_p(OWN_DIR);
    char tmp[256];
    snprintf(tmp, sizeof(tmp), "%s.tmp", CLIP_FILE);
    FILE *f = fopen(tmp, "wb");
    if (!f)
        return;
    fwrite(text, 1, strlen(text), f);
    fclose(f);
    rename(tmp, CLIP_FILE);
}

/* ------------------------------------------------------------- status ----- */

static time_t g_last_status;

static int run_int(const char *cmd)
{
    FILE *f = popen(cmd, "r");
    if (!f)
        return -1;
    char buf[64] = "";
    if (!fgets(buf, sizeof(buf), f)) {
        pclose(f);
        return -1;
    }
    pclose(f);
    return atoi(buf);
}

static void run_str(const char *cmd, char *out, size_t n)
{
    out[0] = '\0';
    FILE *f = popen(cmd, "r");
    if (!f)
        return;
    if (!fgets(out, (int)n, f))
        out[0] = '\0';
    pclose(f);
    size_t l = strlen(out);
    while (l > 0 && (out[l - 1] == '\n' || out[l - 1] == '\r' || out[l - 1] == ' '))
        out[--l] = '\0';
}

static int lipc_int(const char *service, const char *prop)
{
    char cmd[192];
    snprintf(cmd, sizeof(cmd), "/usr/bin/lipc-get-prop -i %s %s 2>/dev/null", service, prop);
    return run_int(cmd);
}

static void lipc_str(const char *service, const char *prop, char *out, size_t n)
{
    char cmd[192];
    snprintf(cmd, sizeof(cmd), "/usr/bin/lipc-get-prop -s %s %s 2>/dev/null", service, prop);
    run_str(cmd, out, n);
}

/* Battery and network come from LIPC every few seconds; the strings live in
 * rotating slots because the app keeps the pointers given by app_refresh_status. */
static int g_batt_pct, g_batt_chg, g_wifi_on, g_wifi_bars;
/* Local time and date come from the Kindle clock with the TZ set at startup;
 * the app shows them directly (time_local = 1) and adds the elapsed time
 * since the last refresh. Strings live in rotating slots. */
static char g_time_buf[4][8], g_date_buf[4][16], g_batt_buf[4][16];
static int g_str_slot;
static char g_cur_time[8], g_cur_date[16], g_cur_batt[16];
static int g_cur_wifi = -1, g_cur_bars = -1, g_cur_chg = -1, g_cur_pct = -1;
static int g_wifi_connected;

static int g_status_ticks;

static void update_status(AppModel *m, int force)
{
    time_t now = clock_now();
    /* LIPC is read every 10 calls (about 10 s) and on force; a counter is used
     * instead of the clock so a changed or wrong clock never freezes it. */
    if (force || g_status_ticks >= 10) {
        static int last_pct = -1, last_chg = -1;
        g_status_ticks = 0;
        g_last_status = now;
        int pct = lipc_int("com.lab126.powerd", "battLevel");
        if (pct < 0 || pct > 100)
            pct = 0;
        g_batt_pct = pct;
        g_batt_chg = lipc_int("com.lab126.powerd", "isCharging") > 0 ? 1 : 0;
        if (pct != last_pct || g_batt_chg != last_chg) {
            klog("power: %d%% chg=%d", pct, g_batt_chg);
            last_pct = pct;
            last_chg = g_batt_chg;
        }
        char st[32];
        lipc_str("com.lab126.wifid", "cmState", st, sizeof(st));
        g_wifi_connected = 0;
        if (st[0] == '\0') {
            g_wifi_on = 1; /* no wifid (simulator/USB test): assume enabled */
            g_wifi_bars = 4;
        } else if (!strcasecmp(st, "NA")) {
            g_wifi_on = 0;
            g_wifi_bars = 0;
        } else {
            g_wifi_on = 1;
            if (!strcasecmp(st, "CONNECTED")) {
                g_wifi_connected = 1;
                int sig = lipc_int("com.lab126.wifid", "signalStrength");
                int bars = 3;
                if (sig > 0 && sig <= 100)
                    bars = sig >= 75 ? 4 : sig >= 50 ? 3 : sig >= 25 ? 2 : 1;
                else if (sig < 0)
                    bars = sig >= -55 ? 4 : sig >= -65 ? 3 : sig >= -75 ? 2 : 1;
                g_wifi_bars = bars;
            } else {
                g_wifi_bars = 0;
            }
        }
    } else {
        g_status_ticks++;
    }
    struct tm loc;
    localtime_r(&now, &loc);
    g_str_slot = (g_str_slot + 1) & 3;
    snprintf(g_time_buf[g_str_slot], sizeof(g_time_buf[0]), "%02d:%02d", loc.tm_hour, loc.tm_min);
    snprintf(g_date_buf[g_str_slot], sizeof(g_date_buf[0]), "%02d/%02d/%04d", loc.tm_mday, loc.tm_mon + 1,
             loc.tm_year + 1900);
    snprintf(g_batt_buf[g_str_slot], sizeof(g_batt_buf[0]), "%d %%", g_batt_pct);
    m->time = g_time_buf[g_str_slot];
    m->time_local = 1;
    m->date = g_date_buf[g_str_slot];
    m->battery = g_batt_buf[g_str_slot];
    m->battery_pct = g_batt_pct;
    m->charging = g_batt_chg;
    m->wifi = g_wifi_on;
    m->wifi_bars = g_wifi_bars;
    m->airplane = 0;
    m->today_year = loc.tm_year + 1900;
    m->today_month = loc.tm_mon + 1;
    m->today_day = loc.tm_mday;
}

/* True when status bar values differ from what the app shows now. */
static int status_differs(const AppModel *m)
{
    return strcmp(g_cur_time, m->time) || strcmp(g_cur_date, m->date) || strcmp(g_cur_batt, m->battery) ||
           g_cur_wifi != m->wifi || g_cur_bars != m->wifi_bars || g_cur_chg != m->charging ||
           g_cur_pct != m->battery_pct;
}

static void status_remember(const AppModel *m)
{
    snprintf(g_cur_time, sizeof(g_cur_time), "%s", m->time);
    snprintf(g_cur_date, sizeof(g_cur_date), "%s", m->date);
    snprintf(g_cur_batt, sizeof(g_cur_batt), "%s", m->battery);
    g_cur_wifi = m->wifi;
    g_cur_bars = m->wifi_bars;
    g_cur_chg = m->charging;
    g_cur_pct = m->battery_pct;
}

/* ------------------------------------------------------------ library ----- */

typedef struct {
    char file[256];      /* relative path in documents/, or base name in library/ */
    int own;             /* 1 = inside /mnt/us/k4ui/library */
} BookPath;

static BookPath g_book_paths[MAX_BOOKS];
static int g_book_paths_n;

static int has_ext(const char *name, const char *const *exts, int n)
{
    const char *dot = strrchr(name, '.');
    if (!dot)
        return 0;
    for (int i = 0; i < n; i++)
        if (!strcasecmp(dot + 1, exts[i]))
            return 1;
    return 0;
}

static const char *const BOOK_EXTS[] = {"epub", "txt", "mobi", "azw", "azw3", "pdf", "fb2", "djvu", "cbz", "md"};

static int is_book_file(const char *name)
{
    if (name[0] == '.')
        return 0;
    if (!strncasecmp(name, "You are Jailbroken", 18) || !strcasecmp(name, "My Clippings.txt"))
        return 0;
    return has_ext(name, BOOK_EXTS, (int)(sizeof(BOOK_EXTS) / sizeof(BOOK_EXTS[0])));
}

/* Maps Book.file to a real file path. Our downloads live in k4ui/library;
 * everything else is relative to /mnt/us/documents. */
static int resolve_book(const char *file, char *out, size_t n)
{
    if (!file || !file[0])
        return 0;
    if (!strstr(file, "..")) {
        if (!strchr(file, '/')) {
            snprintf(out, n, "%s/%s", OWN_LIB, file);
            if (access(out, R_OK) == 0)
                return 1;
        }
        snprintf(out, n, "%s/%s", DOCS_DIR, file);
        if (access(out, R_OK) == 0)
            return 1;
    }
    out[0] = '\0';
    return 0;
}

/* Copies a Lua string value (escapes \\ \" \n...) from p into out. */
static void lua_unescape(const char *p, char *out, size_t n)
{
    size_t o = 0;
    for (; *p && *p != '"' && *p != '\n' && o + 1 < n; p++) {
        if (*p == '\\' && p[1]) {
            p++;
            if (*p == 'n')
                out[o++] = '\n';
            else if (*p == 'r')
                out[o++] = '\r';
            else if (*p == 't')
                out[o++] = '\t';
            else
                out[o++] = *p;
        } else {
            out[o++] = *p;
        }
    }
    out[o] = '\0';
}

/* Reads title/author/percent_finished from a KOReader .sdr sidecar. */
static void sidecar_meta(const char *full_path, char *title, size_t tn, char *author, size_t an, int *pct)
{
    title[0] = '\0';
    author[0] = '\0';
    const char *dot = strrchr(full_path, '.');
    const char *slash = strrchr(full_path, '/');
    if (!dot || (slash && dot < slash))
        return;
    char side[700];
    size_t stem = (size_t)(dot - full_path);
    if (stem + 64 >= sizeof(side))
        return;
    snprintf(side, sizeof(side), "%.*s.sdr/metadata.%s.lua", (int)stem, full_path, dot + 1);
    FILE *f = fopen(side, "rb");
    if (!f)
        return;
    static char buf[131072];
    size_t len = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[len] = '\0';
    const char *p = strstr(buf, "[\"percent_finished\"]");
    if (p) {
        p = strchr(p, '=');
        if (p) {
            double v = atof(p + 1);
            if (v >= 0.0 && v <= 1.0)
                *pct = (int)(v * 100.0 + 0.5);
        }
    }
    p = strstr(buf, "[\"title\"]");
    if (p) {
        p = strchr(p, '=');
        if (p) {
            p = strchr(p, '"');
            if (p)
                lua_unescape(p + 1, title, tn);
        }
    }
    p = strstr(buf, "[\"authors\"]");
    if (p) {
        p = strchr(p, '=');
        if (p) {
            p = strchr(p, '"');
            if (p)
                lua_unescape(p + 1, author, an);
        }
    }
}

static void book_stem(const char *file, char *out, size_t n)
{
    const char *base = strrchr(file, '/');
    base = base ? base + 1 : file;
    snprintf(out, n, "%s", base);
    char *dot = strrchr(out, '.');
    if (dot)
        *dot = '\0';
}

static int book_native_ext(const char *file)
{
    const char *dot = strrchr(file, '.');
    return dot && (!strcasecmp(dot, ".epub") || !strcasecmp(dot, ".txt"));
}

static void add_book(Book *books, int *n, const char *file, const char *full, int own)
{
    if (*n >= MAX_BOOKS)
        return;
    /* One row per book: formats are often duplicated (EPUB + MOBI + PDF...).
     * Keep the native EPUB/TXT when there is one, else the first file. */
    char stem[128];
    book_stem(file, stem, sizeof(stem));
    for (int i = 0; i < *n; i++) {
        if (!strcasecmp(books[i].file, file))
            return;
        char es[128];
        book_stem(books[i].file, es, sizeof(es));
        if (stem[0] && !strcasecmp(es, stem)) {
            if (book_native_ext(books[i].file) || !book_native_ext(file)) {
                klog("book duplicate skipped: %s", file);
                return;
            }
            klog("book duplicate replaced: %s -> %s", books[i].file, file);
            for (int j = i + 1; j < *n; j++)
                books[j - 1] = books[j];
            (*n)--;
            break;
        }
    }
    Book *b = &books[*n];
    memset(b, 0, sizeof(*b));
    snprintf(b->file, sizeof(b->file), "%s", file);
    b->downloaded = 1;
    /* Default title: the file name without extension. */
    const char *base = strrchr(file, '/');
    base = base ? base + 1 : file;
    snprintf(b->title, sizeof(b->title), "%s", base);
    char *dot = strrchr(b->title, '.');
    if (dot)
        *dot = '\0';
    const char *ext = strrchr(base, '.');
    if (ext) {
        ext++;
        if (!strcasecmp(ext, "epub")) {
            char mt[96] = "", ma[64] = "", ml[16] = "";
            if (epub_meta(full, mt, sizeof(mt), ma, sizeof(ma), ml, sizeof(ml))) {
                if (mt[0])
                    snprintf(b->title, sizeof(b->title), "%s", mt);
                if (ma[0])
                    snprintf(b->author, sizeof(b->author), "%s", ma);
                if (ml[0] && !strncasecmp(ml, "en", 2))
                    b->english = 1;
            }
        }
        if (strcasecmp(ext, "epub") && strcasecmp(ext, "txt")) {
            /* Books opened by KOReader keep KOReader's metadata and progress. */
            char st[96], sa[64];
            int pct = 0;
            sidecar_meta(full, st, sizeof(st), sa, sizeof(sa), &pct);
            if (st[0])
                snprintf(b->title, sizeof(b->title), "%s", st);
            if (sa[0])
                snprintf(b->author, sizeof(b->author), "%s", sa);
            b->progress = pct;
        }
    }
    if (g_book_paths_n < MAX_BOOKS && file[0]) {
        snprintf(g_book_paths[g_book_paths_n].file, sizeof(g_book_paths[0].file), "%s", file);
        g_book_paths[g_book_paths_n].own = own;
        g_book_paths_n++;
    }
    (*n)++;
}

static int cmp_str(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static int scan_docs_dir(Book *books, int *n, const char *dir, const char *rel, int depth)
{
    if (depth > 4 || *n >= MAX_BOOKS)
        return 0;
    K4Dir *d = k4_opendir(dir);
    if (!d) {
        klog("cannot open %s: %s", dir, strerror(errno));
        return -1;
    }
    char **names = NULL;
    int nn = 0, cap = 0;
    struct k4_dirent *de;
    while ((de = k4_readdir(d)) != NULL) {
        const char *name = de->d_name;
        if (name[0] == '.')
            continue;
        if (nn >= cap) {
            int nc = cap ? cap * 2 : 32;
            char **tmp = realloc(names, (size_t)nc * sizeof(char *));
            if (!tmp)
                break;
            names = tmp;
            cap = nc;
        }
        names[nn] = strdup(name);
        if (!names[nn])
            break;
        nn++;
    }
    k4_closedir(d);
    if (nn > 1)
        qsort(names, (size_t)nn, sizeof(char *), cmp_str);
    for (int i = 0; i < nn && *n < MAX_BOOKS; i++) {
        const char *name = names[i];
        char full[600], relp[256];
        snprintf(full, sizeof(full), "%s/%s", dir, name);
        if (rel[0])
            snprintf(relp, sizeof(relp), "%s/%s", rel, name);
        else
            snprintf(relp, sizeof(relp), "%s", name);
        struct stat st;
        if (stat(full, &st) == 0) {
            if (S_ISDIR(st.st_mode)) {
                const char *dot = strrchr(name, '.');
                if (strcasecmp(name, "dictionaries") && !(dot && !strcasecmp(dot, ".sdr")) && strlen(relp) < 180)
                    scan_docs_dir(books, n, full, relp, depth + 1);
            } else if (S_ISREG(st.st_mode) && is_book_file(name) && strlen(relp) < 250) {
                add_book(books, n, relp, full, 0);
            }
        }
        free(names[i]);
    }
    free(names);
    return 0;
}

static void scan_own_library(Book *books, int *n)
{
    K4Dir *d = k4_opendir(OWN_LIB);
    if (!d)
        return;
    char **names = NULL;
    int nn = 0, cap = 0;
    struct k4_dirent *de;
    while ((de = k4_readdir(d)) != NULL) {
        if (de->d_name[0] == '.')
            continue;
        if (!is_book_file(de->d_name))
            continue;
        if (nn >= cap) {
            int nc = cap ? cap * 2 : 16;
            char **tmp = realloc(names, (size_t)nc * sizeof(char *));
            if (!tmp)
                break;
            names = tmp;
            cap = nc;
        }
        names[nn] = strdup(de->d_name);
        if (!names[nn])
            break;
        nn++;
    }
    k4_closedir(d);
    if (nn > 1)
        qsort(names, (size_t)nn, sizeof(char *), cmp_str);
    for (int i = 0; i < nn && *n < MAX_BOOKS; i++) {
        /* A file with the same base name in documents is listed once: our own
         * download takes precedence (resolve_book checks the library first). */
        int dup = 0;
        for (int k = 0; k < g_book_paths_n; k++) {
            const char *sl = strrchr(g_book_paths[k].file, '/');
            if (!strcasecmp(sl ? sl + 1 : g_book_paths[k].file, names[i])) {
                dup = 1;
                break;
            }
        }
        if (!dup) {
            char full[512];
            snprintf(full, sizeof(full), "%s/%s", OWN_LIB, names[i]);
            struct stat st;
            if (stat(full, &st) == 0 && S_ISREG(st.st_mode))
                add_book(books, n, names[i], full, 1);
        }
        free(names[i]);
    }
    free(names);
}

static long dir_bytes(const char *dir, int docs_only, int depth)
{
    if (depth > 4)
        return 0;
    K4Dir *d = k4_opendir(dir);
    if (!d)
        return 0;
    long total = 0;
    struct k4_dirent *de;
    while ((de = k4_readdir(d)) != NULL) {
        if (de->d_name[0] == '.')
            continue;
        char full[600];
        snprintf(full, sizeof(full), "%s/%s", dir, de->d_name);
        struct stat st;
        if (stat(full, &st) != 0)
            continue;
        if (S_ISDIR(st.st_mode)) {
            const char *dot = strrchr(de->d_name, '.');
            if (strcasecmp(de->d_name, "dictionaries") && !(dot && !strcasecmp(dot, ".sdr")))
                total += dir_bytes(full, docs_only, depth + 1);
        } else if (S_ISREG(st.st_mode) && (!docs_only || is_book_file(de->d_name))) {
            total += (long)st.st_size;
        }
    }
    k4_closedir(d);
    return total;
}

long app_library_bytes(void)
{
    return dir_bytes(OWN_LIB, 0, 0) + dir_bytes(DOCS_DIR, 1, 0);
}

static int us_space_mb(long *total_mb, long *free_mb)
{
    const char *paths[] = {DOCS_DIR, "/mnt/us", "/"};
    for (int i = 0; i < 3; i++) {
        struct statfs s;
        if (statfs(paths[i], &s) == 0 && s.f_blocks > 0) {
            unsigned long long bs = s.f_bsize > 0 ? (unsigned long long)s.f_bsize : 4096ULL;
            unsigned long long total = (unsigned long long)s.f_blocks * bs;
            unsigned long long avail = (unsigned long long)s.f_bavail * bs;
            if (total_mb)
                *total_mb = (long)(total / (1024ULL * 1024ULL));
            if (free_mb)
                *free_mb = (long)(avail / (1024ULL * 1024ULL));
            return 1;
        }
    }
    return 0;
}

long app_storage_total_mb(void)
{
    long t = 0, f = 0;
    if (!us_space_mb(&t, &f))
        return 0;
    return t;
}

long app_storage_free_mb(void)
{
    long t = 0, f = 0;
    if (!us_space_mb(&t, &f))
        return -1;
    return f;
}

/* Keeps book indices stable between launches: the app saves reading positions,
 * favourites and stats by index, so a book added to documents/ must go to the
 * end of the list instead of shifting the books that follow it. */
static void apply_saved_order(Book *books, int n)
{
    if (n <= 0)
        return;
    static char order[MAX_BOOKS][256];
    int no = 0;
    FILE *f = fopen(ORDER_FILE, "rb");
    if (f) {
        char line[300];
        while (no < MAX_BOOKS && fgets(line, sizeof(line), f)) {
            size_t l = strlen(line);
            while (l > 0 && (line[l - 1] == '\n' || line[l - 1] == '\r'))
                line[--l] = '\0';
            if (l > 0 && l < 256)
                snprintf(order[no++], 256, "%s", line);
        }
        fclose(f);
    }
    static Book sorted[MAX_BOOKS];
    unsigned char used[MAX_BOOKS];
    memset(used, 0, sizeof(used));
    int on = 0;
    for (int k = 0; k < no && on < n; k++) {
        for (int i = 0; i < n; i++) {
            if (!used[i] && !strcmp(books[i].file, order[k])) {
                sorted[on++] = books[i];
                used[i] = 1;
                break;
            }
        }
    }
    for (int i = 0; i < n; i++)
        if (!used[i])
            sorted[on++] = books[i];
    memcpy(books, sorted, (size_t)n * sizeof(Book));
    mkdir_p(OWN_DIR);
    char tmp[256];
    snprintf(tmp, sizeof(tmp), "%s.tmp", ORDER_FILE);
    f = fopen(tmp, "wb");
    if (!f)
        return;
    for (int i = 0; i < n; i++)
        fprintf(f, "%s\n", books[i].file);
    fclose(f);
    rename(tmp, ORDER_FILE);
}

/* --------------------------------------------------------- book hooks ----- */

int app_book_load(const char *file, char ***chapters, char ***titles, int *count)
{
    char path[600];
    if (!resolve_book(file, path, sizeof(path)))
        return 0;
    char **tt = NULL;
    int r = epub_load_book(path, chapters, titles ? titles : &tt, count);
    if (!titles)
        epub_free_titles(tt, r > 0 ? *count : 0);
    if (r <= 0) {
        klog("book load failed: %s", path);
        if (chapters)
            *chapters = NULL;
        if (titles)
            *titles = NULL;
        *count = 0;
        return 0;
    }
    klog("book load ok: %s (%d chapters)", path, *count);
    return 1;
}

void app_book_free(char **chapters, int count)
{
    epub_free(chapters, count);
}

/* Scales a decoded grayscale image with area averaging when shrinking. */
static void scale_gray(const uint8_t *src, int sw, int sh, uint8_t *out, int ow, int oh)
{
    for (int oy = 0; oy < oh; oy++) {
        int y0 = (int)((long long)oy * sh / oh);
        int y1 = (int)((long long)(oy + 1) * sh / oh);
        if (y1 <= y0)
            y1 = y0 + 1;
        if (y1 > sh)
            y1 = sh;
        for (int ox = 0; ox < ow; ox++) {
            int x0 = (int)((long long)ox * sw / ow);
            int x1 = (int)((long long)(ox + 1) * sw / ow);
            if (x1 <= x0)
                x1 = x0 + 1;
            if (x1 > sw)
                x1 = sw;
            unsigned sum = 0, cnt = 0;
            for (int y = y0; y < y1; y++)
                for (int x = x0; x < x1; x++) {
                    sum += src[y * sw + x];
                    cnt++;
                }
            out[oy * ow + ox] = cnt ? (uint8_t)(sum / cnt) : 0;
        }
    }
}

static int decode_gray(const unsigned char *data, size_t len, uint8_t *out, int ow, int oh)
{
    int w = 0, h = 0, comp = 0;
    unsigned char *img = stbi_load_from_memory(data, (int)len, &w, &h, &comp, 1);
    if (!img)
        return 0;
    int ok = 0;
    if (w > 0 && h > 0 && w <= 10000 && h <= 10000) {
        scale_gray(img, w, h, out, ow, oh);
        ok = 1;
    }
    stbi_image_free(img);
    return ok;
}

int app_book_cover(const char *file, uint8_t *out, int out_w, int out_h)
{
    char path[600];
    if (!resolve_book(file, path, sizeof(path)))
        return 0;
    unsigned char *data = NULL;
    size_t len = 0;
    const char *dot = strrchr(path, '.');
    int got = 0;
    if (dot && !strcasecmp(dot, ".epub"))
        got = epub_cover(path, &data, &len);
    else if (dot && (!strcasecmp(dot, ".mobi") || !strcasecmp(dot, ".azw") || !strcasecmp(dot, ".azw3")))
        got = mobi_cover(path, &data, &len);
    if (!got || !data)
        return 0;
    int ok = decode_gray(data, len, out, out_w, out_h);
    free(data);
    return ok;
}

/* Never deletes anything from /mnt/us/documents: only our own downloads. */
void app_library_delete(const char *file)
{
    if (!file || !file[0] || strchr(file, '/') || strstr(file, ".."))
        return;
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", OWN_LIB, file);
    unlink(path);
}

/* ------------------------------------------------------------ handoff ----- */

static int json_escape(const char *in, char *out, size_t n)
{
    size_t o = 0;
    for (; *in; in++) {
        unsigned char c = (unsigned char)*in;
        const char *rep = NULL;
        char tmp[8];
        if (c == '"' || c == '\\') {
            tmp[0] = '\\';
            tmp[1] = (char)c;
            tmp[2] = '\0';
            rep = tmp;
        } else if (c < 0x20) {
            snprintf(tmp, sizeof(tmp), "\\u%04x", c);
            rep = tmp;
        } else {
            if (o + 2 >= n)
                return 0;
            out[o++] = (char)c;
            continue;
        }
        size_t l = strlen(rep);
        if (o + l >= n)
            return 0;
        memcpy(out + o, rep, l);
        o += l;
    }
    out[o] = '\0';
    return 1;
}

static int write_next_json(const char *json)
{
    mkdir_p("/tmp/revive");
    char tmp[128];
    snprintf(tmp, sizeof(tmp), "%s.tmp", NEXT_JSON);
    FILE *f = fopen(tmp, "wb");
    if (!f)
        return 0;
    fwrite(json, 1, strlen(json), f);
    fclose(f);
    if (rename(tmp, NEXT_JSON) < 0) {
        unlink(tmp);
        return 0;
    }
    return 1;
}

int app_open_external(const char *file)
{
    char path[600];
    if (!resolve_book(file, path, sizeof(path)))
        return 0;
    struct stat kst;
    if (stat(KOREADER_SH, &kst) != 0) {
        klog("KOReader not found at %s: %s", KOREADER_SH, strerror(errno));
        return 0;
    }
    char esc[1400], json[1800];
    if (!json_escape(path, esc, sizeof(esc)))
        return 0;
    snprintf(json, sizeof(json),
             "{\"kind\":\"LaunchExternal\",\"program\":\"%s\",\"args\":[\"%s\"],\"handles_power\":true}",
             KOREADER_SH, esc);
    if (!write_next_json(json)) {
        klog("cannot write %s", NEXT_JSON);
        return 0;
    }
    klog("handoff to KOReader: %s", path);
    g_quit = 1;
    return 1;
}

/* -------------------------------------------------------------- HTTP ------ */

typedef struct {
    int status;
    char *body;
    size_t len;
    char final_url[1024];
} HttpResp;

static mbedtls_x509_crt g_ca;
static int g_ca_loaded;
static int g_ca_ok;

static void tls_init_once(void)
{
    static int done;
    if (done)
        return;
    done = 1;
    mbedtls_x509_crt_init(&g_ca);
    if (access(CA_BUNDLE, R_OK) == 0) {
        int r = mbedtls_x509_crt_parse_file(&g_ca, CA_BUNDLE);
        g_ca_ok = g_ca.version != 0;
        klog("CA bundle %s (r=%d)", g_ca_ok ? "loaded" : "unusable", r);
    } else {
        klog("no CA bundle at %s", CA_BUNDLE);
    }
    g_ca_loaded = 1;
}

static int url_parse(const char *url, int *https, char *host, size_t hn, char *port, size_t pn, char *path, size_t pthn)
{
    if (!url || strlen(url) > 2000)
        return 0;
    const char *p;
    if (!strncasecmp(url, "https://", 8)) {
        *https = 1;
        p = url + 8;
    } else if (!strncasecmp(url, "http://", 7)) {
        *https = 0;
        p = url + 7;
    } else {
        return 0;
    }
    const char *slash = p;
    while (*slash && *slash != '/' && *slash != '?' && *slash != '#')
        slash++;
    size_t hp = (size_t)(slash - p);
    if (hp == 0 || hp >= 250)
        return 0;
    char hostport[256];
    memcpy(hostport, p, hp);
    hostport[hp] = '\0';
    char *colon = strrchr(hostport, ':');
    if (colon) {
        *colon = '\0';
        snprintf(port, pn, "%s", colon + 1);
    } else {
        snprintf(port, pn, "%s", *https ? "443" : "80");
    }
    snprintf(host, hn, "%s", hostport);
    if (!host[0])
        return 0;
    if (*slash == '\0') {
        snprintf(path, pthn, "/");
    } else if (*slash == '?') {
        snprintf(path, pthn, "/%s", slash);
    } else {
        snprintf(path, pthn, "%s", slash);
    }
    char *hash = strchr(path, '#');
    if (hash)
        *hash = '\0';
    return 1;
}

/* ---- IPv4 resolver and sockets ------------------------------------------
 * Done here instead of glibc getaddrinfo: a static glibc binary would need
 * the Kindle's NSS shared libraries, which do not match the build glibc. */
static int skip_dns_name(const unsigned char *m, size_t len, size_t *off)
{
    size_t p = *off;
    int guard = 0;
    while (p < len && guard++ < 256) {
        unsigned char b = m[p++];
        if (b == 0)
            break;
        if ((b & 0xc0) == 0xc0) {
            if (p >= len)
                return 0;
            p++;
            break;
        }
        p += b;
    }
    *off = p;
    return p <= len;
}

static int dns_ask(const char *ns, const char *host, char out[4][16])
{
    unsigned char q[512];
    unsigned id = (unsigned)((getpid() * 7919 + (unsigned)time(NULL)) & 0xffff);
    memset(q, 0, sizeof(q));
    q[0] = (unsigned char)(id >> 8);
    q[1] = (unsigned char)id;
    q[2] = 0x01;
    q[3] = 0x00; /* recursion desired */
    q[5] = 1;    /* one question */
    size_t p = 12;
    const char *h = host;
    while (*h) {
        const char *dot = strchr(h, '.');
        size_t l = dot ? (size_t)(dot - h) : strlen(h);
        if (l == 0 || l > 63 || p + l + 6 >= sizeof(q))
            return 0;
        q[p++] = (unsigned char)l;
        memcpy(q + p, h, l);
        p += l;
        if (!dot)
            break;
        h = dot + 1;
    }
    q[p++] = 0;
    q[p++] = 0;
    q[p++] = 1; /* A */
    q[p++] = 0;
    q[p++] = 1; /* IN */
    int fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (fd < 0)
        return 0;
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons(53);
    if (inet_pton(AF_INET, ns, &sa.sin_addr) != 1) {
        close(fd);
        return 0;
    }
    int n = 0;
    for (int attempt = 0; attempt < 2 && n == 0; attempt++) {
        if (sendto(fd, q, p, 0, (struct sockaddr *)&sa, sizeof(sa)) < 0)
            break;
        struct pollfd pf;
        pf.fd = fd;
        pf.events = POLLIN;
        pf.revents = 0;
        if (poll(&pf, 1, 1800) <= 0)
            continue;
        unsigned char r[1024];
        ssize_t rl = recv(fd, r, sizeof(r), 0);
        if (rl < 12 || ((((unsigned)r[0] << 8) | r[1]) != id))
            continue;
        if (!(r[2] & 0x80) || (r[3] & 0x0f))
            continue; /* not a response or server error */
        int qd = (r[4] << 8) | r[5], an = (r[6] << 8) | r[7];
        size_t o = 12;
        for (int i = 0; i < qd; i++) {
            if (!skip_dns_name(r, (size_t)rl, &o) || o + 4 > (size_t)rl) {
                o = (size_t)rl;
                break;
            }
            o += 4;
        }
        for (int i = 0; i < an && o < (size_t)rl && n < 4; i++) {
            if (!skip_dns_name(r, (size_t)rl, &o) || o + 10 > (size_t)rl)
                break;
            int type = (r[o] << 8) | r[o + 1];
            int cls = (r[o + 2] << 8) | r[o + 3];
            int rdlen = (r[o + 8] << 8) | r[o + 9];
            o += 10;
            if (o + (size_t)rdlen > (size_t)rl)
                break;
            if (type == 1 && cls == 1 && rdlen == 4) {
                char ip[16];
                inet_ntop(AF_INET, r + o, ip, sizeof(ip));
                int dup = 0;
                for (int k = 0; k < n; k++)
                    if (!strcmp(out[k], ip))
                        dup = 1;
                if (!dup)
                    snprintf(out[n++], 16, "%s", ip);
            }
            o += (size_t)rdlen;
        }
    }
    close(fd);
    return n;
}

static int dns_resolve(const char *host, char out[4][16])
{
    struct in_addr num;
    if (inet_pton(AF_INET, host, &num) == 1) {
        snprintf(out[0], 16, "%s", host);
        return 1;
    }
    char ns[6][16];
    int nns = 0;
    FILE *f = fopen("/etc/resolv.conf", "r");
    if (f) {
        char line[256];
        while (fgets(line, sizeof(line), f) && nns < 4) {
            char *p = line;
            while (*p == ' ' || *p == '\t')
                p++;
            if (strncmp(p, "nameserver", 10))
                continue;
            p += 10;
            while (*p == ' ' || *p == '\t')
                p++;
            char ip[16];
            size_t l = 0;
            while (*p && *p != '\n' && *p != '\r' && *p != ' ' && *p != '\t' && l < 15)
                ip[l++] = *p++;
            ip[l] = '\0';
            struct in_addr na;
            if (inet_pton(AF_INET, ip, &na) != 1)
                continue;
            int dup = 0;
            for (int k = 0; k < nns; k++)
                if (!strcmp(ns[k], ip))
                    dup = 1;
            if (!dup)
                snprintf(ns[nns++], 16, "%s", ip);
        }
        fclose(f);
    }
    /* Public resolvers and the usual home router as fallbacks. */
    const char *fallback[3] = {"8.8.8.8", "1.1.1.1", "192.168.1.1"};
    for (int i = 0; i < 3 && nns < 6; i++) {
        int dup = 0;
        for (int k = 0; k < nns; k++)
            if (!strcmp(ns[k], fallback[i]))
                dup = 1;
        if (!dup)
            snprintf(ns[nns++], 16, "%s", fallback[i]);
    }
    for (int i = 0; i < nns; i++) {
        int n = dns_ask(ns[i], host, out);
        if (n > 0)
            return n;
    }
    return 0;
}

static int tcp_open(const char *host, const char *port)
{
    char ips[4][16];
    int n = dns_resolve(host, ips);
    int pn = atoi(port);
    if (pn <= 0 || pn > 65535)
        return -1;
    for (int i = 0; i < n; i++) {
        int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (fd < 0)
            continue;
        struct sockaddr_in sa;
        memset(&sa, 0, sizeof(sa));
        sa.sin_family = AF_INET;
        sa.sin_port = htons((unsigned short)pn);
        inet_pton(AF_INET, ips[i], &sa.sin_addr);
        int fl = fcntl(fd, F_GETFL, 0);
        fcntl(fd, F_SETFL, fl | O_NONBLOCK);
        int r = connect(fd, (struct sockaddr *)&sa, sizeof(sa));
        int ok = 0;
        if (r == 0) {
            ok = 1;
        } else if (errno == EINPROGRESS) {
            struct pollfd pf;
            pf.fd = fd;
            pf.events = POLLOUT;
            pf.revents = 0;
            if (poll(&pf, 1, 5000) > 0) {
                int err = 0;
                socklen_t el = sizeof(err);
                if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &el) == 0 && err == 0)
                    ok = 1;
            }
        }
        if (!ok) {
            close(fd);
            continue;
        }
        fcntl(fd, F_SETFL, fl & ~O_NONBLOCK);
        struct timeval tv;
        tv.tv_sec = 15;
        tv.tv_usec = 0;
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
        klog("connect %s -> %s", host, ips[i]);
        return fd;
    }
    return -1;
}

static int bio_send(void *ctx, const unsigned char *buf, size_t len)
{
    int fd = *(int *)ctx;
    ssize_t r = send(fd, buf, len, MSG_NOSIGNAL);
    if (r < 0) {
        if (errno == EINTR && !g_sig_alarm)
            return MBEDTLS_ERR_SSL_WANT_WRITE;
        return MBEDTLS_ERR_NET_SEND_FAILED;
    }
    return (int)r;
}

static int bio_recv(void *ctx, unsigned char *buf, size_t len)
{
    int fd = *(int *)ctx;
    ssize_t r = recv(fd, buf, len, 0);
    if (r < 0) {
        if (errno == EINTR && !g_sig_alarm)
            return MBEDTLS_ERR_SSL_WANT_READ;
        return MBEDTLS_ERR_NET_RECV_FAILED;
    }
    return (int)r;
}

/* One request without redirect handling. Returns raw HTTP response bytes. */
static int http_raw_direct(const char *method, const char *url, const char *body, const char *cookies,
                           size_t max_bytes, char **raw_out, size_t *len_out)
{
    *raw_out = NULL;
    *len_out = 0;
    int https = 0;
    char host[256], port[8], path[1024];
    if (!url_parse(url, &https, host, sizeof(host), port, sizeof(port), path, sizeof(path)))
        return -1;
    char req[20480];
    size_t rl = 0;
    const char *ua = "Mozilla/5.0 (X11; Linux armv7l) AppleWebKit/537.36 (KHTML, like Gecko) "
                     "Chrome/124.0.0.0 Safari/537.36";
    int is_post = method && !strcasecmp(method, "POST");
    size_t blen = body && is_post ? strlen(body) : 0;
    if (blen > 12000)
        return -1;
    rl += (size_t)snprintf(req + rl, sizeof(req) - rl, "%s %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: %s\r\n",
                           is_post ? "POST" : "GET", path, host, ua);
    rl += (size_t)snprintf(req + rl, sizeof(req) - rl,
                           "Accept: */*\r\nAccept-Language: fr,en;q=0.7\r\nAccept-Encoding: identity\r\n"
                           "Connection: close\r\n");
    if (cookies && cookies[0])
        rl += (size_t)snprintf(req + rl, sizeof(req) - rl, "Cookie: %s\r\n", cookies);
    if (is_post) {
        /* The recommendation endpoint takes a JSON body; the login form and
         * the other API calls take the usual form encoding. */
        const char *ctype = blen && body[0] == '{' ? "application/json" : "application/x-www-form-urlencoded";
        rl += (size_t)snprintf(req + rl, sizeof(req) - rl,
                               "Content-Type: %s\r\nContent-Length: %u\r\n", ctype, (unsigned)blen);
    }
    rl += (size_t)snprintf(req + rl, sizeof(req) - rl, "\r\n");
    if (is_post && blen) {
        if (rl + blen >= sizeof(req))
            return -1;
        memcpy(req + rl, body, blen);
        rl += blen;
    }

    mbedtls_ssl_context ssl;
    mbedtls_ssl_config conf;
    mbedtls_ctr_drbg_context drbg;
    mbedtls_entropy_context entropy;
    int have_ssl = 0, have_conf = 0, have_drbg = 0, have_ent = 0;
    int rc = -1, fd = -1;
    mbedtls_ssl_init(&ssl);
    mbedtls_ssl_config_init(&conf);
    mbedtls_ctr_drbg_init(&drbg);
    mbedtls_entropy_init(&entropy);

    g_sig_alarm = 0;
    alarm(45);
    fd = tcp_open(host, port);
    if (fd < 0) {
        klog("connect %s failed", host);
        goto out;
    }

    if (https) {
        tls_init_once();
        have_drbg = have_ent = 1;
        const char *pers = "k4ui";
        if (mbedtls_ctr_drbg_seed(&drbg, mbedtls_entropy_func, &entropy, (const unsigned char *)pers,
                                  strlen(pers)) != 0) {
            klog("tls rng seed failed");
            goto out;
        }
        have_conf = 1;
        if (mbedtls_ssl_config_defaults(&conf, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM,
                                        MBEDTLS_SSL_PRESET_DEFAULT) != 0)
            goto out;
        mbedtls_ssl_conf_rng(&conf, mbedtls_ctr_drbg_random, &drbg);
        /* OPTIONAL, not REQUIRED: the Kindle clock is often wrong (1970), which
         * makes every certificate look "not yet valid". The result is checked
         * below and only date errors are accepted. */
        mbedtls_ssl_conf_authmode(&conf, g_ca_ok ? MBEDTLS_SSL_VERIFY_OPTIONAL : MBEDTLS_SSL_VERIFY_NONE);
        if (g_ca_ok)
            mbedtls_ssl_conf_ca_chain(&conf, &g_ca, NULL);
        mbedtls_ssl_conf_read_timeout(&conf, 15000);
        if (mbedtls_ssl_setup(&ssl, &conf) != 0)
            goto out;
        have_ssl = 1;
        mbedtls_ssl_set_hostname(&ssl, host);
        mbedtls_ssl_set_bio(&ssl, &fd, bio_send, bio_recv, NULL);
        int hr;
        while ((hr = mbedtls_ssl_handshake(&ssl)) != 0) {
            if (hr == MBEDTLS_ERR_SSL_WANT_READ || hr == MBEDTLS_ERR_SSL_WANT_WRITE) {
                klog("tls handshake %s timed out", host);
                goto out;
            }
            klog("tls handshake %s failed (-0x%04x)", host, (unsigned)-hr);
            goto out;
        }
        uint32_t vr = mbedtls_ssl_get_verify_result(&ssl);
        if (vr != 0) {
            uint32_t allow = MBEDTLS_X509_BADCERT_EXPIRED | MBEDTLS_X509_BADCERT_FUTURE;
            if (vr & ~allow) {
                klog("tls verify %s failed (0x%08x)", host, (unsigned)vr);
                goto out;
            }
            klog("tls verify %s: clock-only mismatch, accepted", host);
        }
        size_t sent = 0;
        while (sent < rl) {
            int w = mbedtls_ssl_write(&ssl, (const unsigned char *)req + sent, rl - sent);
            if (w == MBEDTLS_ERR_SSL_WANT_READ || w == MBEDTLS_ERR_SSL_WANT_WRITE)
                continue;
            if (w <= 0)
                goto out;
            sent += (size_t)w;
        }
    } else {
        size_t sent = 0;
        while (sent < rl) {
            int w = bio_send(&fd, (const unsigned char *)req + sent, rl - sent);
            if (w == MBEDTLS_ERR_SSL_WANT_WRITE)
                continue;
            if (w <= 0)
                goto out;
            sent += (size_t)w;
        }
    }

    size_t cap = 32768, len = 0;
    if (cap > max_bytes + 1)
        cap = max_bytes + 1;
    char *buf = malloc(cap + 1);
    if (!buf)
        goto out;
    for (;;) {
        if (len >= cap) {
            if (cap >= max_bytes + 1)
                break;
            size_t nc = cap * 2;
            if (nc > max_bytes + 1)
                nc = max_bytes + 1;
            char *nb = realloc(buf, nc + 1);
            if (!nb)
                break;
            buf = nb;
            cap = nc;
        }
        int n;
        if (have_ssl) {
            n = mbedtls_ssl_read(&ssl, (unsigned char *)buf + len, cap - len);
            if (n < 0 && n != MBEDTLS_ERR_SSL_WANT_READ && n != MBEDTLS_ERR_SSL_WANT_WRITE)
                klog("tls read %s failed (-0x%04x) after %u bytes", host, (unsigned)-n, (unsigned)len);
        } else {
            ssize_t rr = recv(fd, buf + len, cap - len, 0);
            if (rr > 0)
                n = (int)rr;
            else if (rr < 0 && errno == EINTR && !g_sig_alarm)
                continue;
            else
                n = 0; /* closed or socket timeout: keep what arrived */
        }
        if (n > 0) {
            len += (size_t)n;
            continue;
        }
        if (n == MBEDTLS_ERR_SSL_WANT_READ || n == MBEDTLS_ERR_SSL_WANT_WRITE)
            break;
        break;
    }
    buf[len] = '\0';
    if (len > 0) {
        *raw_out = buf;
        *len_out = len;
        rc = 0;
    } else {
        klog("http: no data from %s", host);
        free(buf);
    }

out:
    alarm(0);
    if (have_ssl) {
        mbedtls_ssl_close_notify(&ssl);
        mbedtls_ssl_free(&ssl);
    }
    if (have_conf)
        mbedtls_ssl_config_free(&conf);
    if (have_drbg)
        mbedtls_ctr_drbg_free(&drbg);
    if (have_ent)
        mbedtls_entropy_free(&entropy);
    if (fd >= 0)
        close(fd);
    return rc;
}

/* Time the UI waits for one network exchange. The Wi-Fi link can stall after
 * boot (the first request hung for minutes, see the log): a request must then
 * fail on its own instead of freezing the whole of k4ui. */
static int g_http_wait_s = 15;
static int g_http_deadline_hit;

/* A request that hit its deadline usually means the Wi-Fi link stopped passing
 * data; the main loop then toggles the radio (see wifi_kick_maybe). */
static int g_wifi_kick, g_wifi_kick_n;
static uint32_t g_wifi_kick_ms;
static pid_t g_clksync_pid;
static uint32_t g_clksync_ms;

/* Helper processes of http_raw that still have to be collected. */
#define HTTP_HELPER_SLOTS 8
static pid_t g_http_helpers[HTTP_HELPER_SLOTS];

static void http_reap_helpers(void)
{
    for (int i = 0; i < HTTP_HELPER_SLOTS; i++) {
        if (g_http_helpers[i] > 0 && waitpid(g_http_helpers[i], NULL, WNOHANG) != 0)
            g_http_helpers[i] = 0;
    }
}

static void http_keep_helper(pid_t pid)
{
    if (waitpid(pid, NULL, WNOHANG) != 0)
        return; /* already gone */
    for (int i = 0; i < HTTP_HELPER_SLOTS; i++) {
        if (g_http_helpers[i] <= 0) {
            g_http_helpers[i] = pid;
            return;
        }
    }
    g_http_helpers[0] = pid; /* full: overwrite the oldest one */
}

/* Runs http_raw_direct in a child process and reads its reply from a pipe, so
 * a request stuck in the network stack is stopped at the deadline. Returns 0
 * with the raw response bytes, -1 on failure (g_http_deadline_hit says the
 * deadline stopped it). */
static int http_raw(const char *method, const char *url, const char *body, const char *cookies,
                    size_t max_bytes, char **raw_out, size_t *len_out)
{
    *raw_out = NULL;
    *len_out = 0;
    g_http_deadline_hit = 0;
    http_reap_helpers();
    int pfd[2];
    if (pipe(pfd) != 0)
        return http_raw_direct(method, url, body, cookies, max_bytes, raw_out, len_out);
    pid_t pid = fork();
    if (pid < 0) {
        close(pfd[0]);
        close(pfd[1]);
        return http_raw_direct(method, url, body, cookies, max_bytes, raw_out, len_out);
    }
    if (pid == 0) {
        /* Child: the network only; leave without running any cleanup code. */
        close(pfd[0]);
        signal(SIGALRM, SIG_DFL);
        char *raw = NULL;
        size_t len = 0;
        int rc = http_raw_direct(method, url, body, cookies, max_bytes, &raw, &len);
        if (rc == 0 && raw && len > 0) {
            size_t off = 0;
            while (off < len) {
                ssize_t w = write(pfd[1], raw + off, len - off);
                if (w <= 0)
                    break;
                off += (size_t)w;
            }
            free(raw);
        }
        close(pfd[1]);
        _exit(0);
    }
    close(pfd[1]);
    size_t cap = 65536, limit = max_bytes + 1024;
    if (cap > limit)
        cap = limit;
    char *buf = malloc(cap + 1);
    size_t len = 0;
    int complete = 0, stopped = 0;
    uint32_t t0 = mono_ms();
    uint32_t wait_ms = (uint32_t)g_http_wait_s * 1000u;
    while (buf) {
        uint32_t used = mono_ms() - t0;
        if (used >= wait_ms) {
            stopped = 1;
            break;
        }
        if (len >= cap) {
            if (cap >= limit) {
                complete = 1; /* http_raw_direct already capped the reply */
                break;
            }
            size_t nc = cap * 2;
            if (nc > limit)
                nc = limit;
            char *nb = realloc(buf, nc + 1);
            if (!nb)
                break;
            buf = nb;
            cap = nc;
        }
        struct pollfd pf;
        pf.fd = pfd[0];
        pf.events = POLLIN;
        pf.revents = 0;
        int pr = poll(&pf, 1, (int)(wait_ms - used));
        if (pr < 0) {
            if (errno == EINTR)
                continue;
            break;
        }
        if (pr == 0) {
            stopped = 1;
            break;
        }
        ssize_t r = read(pfd[0], buf + len, cap - len);
        if (r > 0) {
            len += (size_t)r;
            continue;
        }
        if (r == 0) {
            complete = 1;
            break;
        }
        if (errno == EINTR)
            continue;
        break;
    }
    close(pfd[0]);
    if (stopped) {
        g_http_deadline_hit = 1;
        g_wifi_kick = 1;
        kill(pid, SIGKILL);
        klog("http: %.90s: no answer after %d s, stopped", url, g_http_wait_s);
    } else if (!complete || len == 0) {
        kill(pid, SIGKILL);
    }
    http_keep_helper(pid);
    if (!complete || len == 0) {
        free(buf);
        return -1;
    }
    g_wifi_kick_n = 0;
    buf[len] = '\0';
    *raw_out = buf;
    *len_out = len;
    return 0;
}

static int hdr_find(const char *hdrs, size_t hlen, const char *name, char *out, size_t outn)
{
    out[0] = '\0';
    size_t nl = strlen(name);
    const char *p = hdrs, *end = hdrs + hlen;
    while (p < end) {
        const char *eol = strstr(p, "\r\n");
        if (!eol || eol > end)
            eol = end;
        if ((size_t)(eol - p) > nl && !strncasecmp(p, name, nl) && p[nl] == ':') {
            const char *v = p + nl + 1;
            while (v < eol && (*v == ' ' || *v == '\t'))
                v++;
            size_t l = (size_t)(eol - v);
            if (l >= outn)
                l = outn - 1;
            memcpy(out, v, l);
            out[l] = '\0';
            return 1;
        }
        if (eol == end)
            break;
        p = eol + 2;
    }
    return 0;
}

static int resolve_redirect(const char *base, const char *loc, char *out, size_t n)
{
    if (!strncasecmp(loc, "http://", 7) || !strncasecmp(loc, "https://", 8)) {
        snprintf(out, n, "%s", loc);
        return 1;
    }
    int https = 0;
    char host[256], port[8], path[1024];
    if (!url_parse(base, &https, host, sizeof(host), port, sizeof(port), path, sizeof(path)))
        return 0;
    const char *scheme = https ? "https" : "http";
    int defport = (https && !strcmp(port, "443")) || (!https && !strcmp(port, "80"));
    char origin[300];
    if (defport)
        snprintf(origin, sizeof(origin), "%s", host);
    else
        snprintf(origin, sizeof(origin), "%s:%s", host, port);
    if (loc[0] == '/' && loc[1] == '/') {
        snprintf(out, n, "%s:%s", scheme, loc);
    } else if (loc[0] == '/') {
        snprintf(out, n, "%s://%s%s", scheme, origin, loc);
    } else {
        char dir[1024];
        snprintf(dir, sizeof(dir), "%s", path);
        char *q = strchr(dir, '?');
        if (q)
            *q = '\0';
        char *sl = strrchr(dir, '/');
        if (sl)
            sl[1] = '\0';
        else
            snprintf(dir, sizeof(dir), "/");
        snprintf(out, n, "%s://%s%s%s", scheme, origin, dir, loc);
    }
    return out[0] != '\0';
}

/* Performs a request, follows redirects and decodes the body. Returns 0 on a
 * complete exchange (even 4xx/5xx) and -1 on a network or protocol error. */
static int http_do(const char *method, const char *url, const char *body, const char *cookies,
                   size_t max_bytes, HttpResp *resp)
{
    memset(resp, 0, sizeof(*resp));
    snprintf(resp->final_url, sizeof(resp->final_url), "%s", url);
    char cur[1024];
    snprintf(cur, sizeof(cur), "%s", url);
    const char *m = method ? method : "GET";
    for (int hop = 0; hop < 6; hop++) {
        char *raw = NULL;
        size_t rlen = 0;
        if (http_raw(m, cur, body, cookies, max_bytes + 65536, &raw, &rlen) != 0) {
            klog("http: %s %.110s: no reply", m, cur);
            return -1;
        }
        /* Status line */
        if (rlen < 12 || strncmp(raw, "HTTP/", 5) != 0) {
            klog("http: %.110s: bad reply (%u bytes)", cur, (unsigned)rlen);
            free(raw);
            return -1;
        }
        const char *sp = strchr(raw, ' ');
        int status = sp ? atoi(sp + 1) : 0;
        klog("http: %.110s -> %d (%u bytes)", cur, status, (unsigned)rlen);
        char *hend = strstr(raw, "\r\n\r\n");
        size_t hlen = hend ? (size_t)(hend - raw) : rlen;
        if ((status == 301 || status == 302 || status == 303 || status == 307 || status == 308)) {
            char loc[1024], next[1024];
            if (hdr_find(raw + 9, hlen > 9 ? hlen - 9 : 0, "Location", loc, sizeof(loc)) && loc[0] &&
                resolve_redirect(cur, loc, next, sizeof(next))) {
                free(raw);
                snprintf(cur, sizeof(cur), "%s", next);
                if (status == 303 || ((status == 301 || status == 302) && !strcasecmp(m, "POST"))) {
                    m = "GET";
                    body = NULL;
                }
                continue;
            }
        }
        char *bstart = hend ? hend + 4 : raw + rlen;
        size_t blen = hend ? rlen - (size_t)(bstart - raw) : 0;
        char te[128] = "", cl[64] = "";
        hdr_find(raw + 9, hlen > 9 ? hlen - 9 : 0, "Transfer-Encoding", te, sizeof(te));
        if (!strcasestr(te, "chunked")) {
            if (hdr_find(raw + 9, hlen > 9 ? hlen - 9 : 0, "Content-Length", cl, sizeof(cl))) {
                long want = atol(cl);
                if (want >= 0 && (size_t)want < blen)
                    blen = (size_t)want;
            }
            if (blen > max_bytes)
                blen = max_bytes;
            resp->body = malloc(blen + 1);
            if (!resp->body) {
                free(raw);
                return -1;
            }
            memcpy(resp->body, bstart, blen);
            resp->body[blen] = '\0';
            resp->len = blen;
        } else {
            char *out = malloc(max_bytes + 1);
            if (!out) {
                free(raw);
                return -1;
            }
            /* The body starts after the header block: chunk sizes and data are
             * read from there, not from the start of the reply. */
            size_t o = 0, pos = (size_t)(bstart - raw), end = pos + blen;
            while (pos < end && o < max_bytes) {
                size_t hs = pos;
                while (pos < end && raw[pos] != '\r' && raw[pos] != '\n')
                    pos++;
                char hbuf[32];
                size_t hl = pos - hs;
                if (hl >= sizeof(hbuf))
                    hl = sizeof(hbuf) - 1;
                memcpy(hbuf, raw + hs, hl);
                hbuf[hl] = '\0';
                unsigned long chunk = strtoul(hbuf, NULL, 16);
                if (pos < end && raw[pos] == '\r')
                    pos++;
                if (pos < end && raw[pos] == '\n')
                    pos++;
                if (chunk == 0)
                    break;
                if (chunk > end - pos)
                    chunk = end - pos;
                size_t take = chunk;
                if (take > max_bytes - o)
                    take = max_bytes - o;
                memcpy(out + o, raw + pos, take);
                o += take;
                pos += (size_t)chunk;
                if (pos + 1 < end && raw[pos] == '\r' && raw[pos + 1] == '\n')
                    pos += 2;
                else if (pos < end && (raw[pos] == '\r' || raw[pos] == '\n'))
                    pos++;
            }
            out[o] = '\0';
            resp->body = out;
            resp->len = o;
        }
        resp->status = status;
        snprintf(resp->final_url, sizeof(resp->final_url), "%s", cur);
        free(raw);
        return 0;
    }
    return -1;
}

static void http_resp_free(HttpResp *r)
{
    free(r->body);
    r->body = NULL;
    r->len = 0;
}

int app_http_get(const char *url, char *out, int out_size)
{
    if (!out || out_size < 1)
        return -1;
    out[0] = '\0';
    HttpResp r;
    if (http_do("GET", url, NULL, NULL, (size_t)out_size + 4096, &r) != 0)
        return -1;
    int ret = -1;
    if (r.status == 404) {
        ret = -2;
    } else if (r.status >= 200 && r.status < 300) {
        size_t n = r.len < (size_t)out_size - 1 ? r.len : (size_t)out_size - 1;
        memcpy(out, r.body ? r.body : "", n);
        out[n] = '\0';
        ret = (int)n;
    }
    http_resp_free(&r);
    return ret;
}

int app_http_post(const char *url, const char *body, char *out, int out_size)
{
    if (!out || out_size < 1)
        return -1;
    out[0] = '\0';
    HttpResp r;
    if (http_do("POST", url, body, NULL, (size_t)out_size + 4096, &r) != 0)
        return -1;
    int ret = -1;
    if (r.status >= 200 && r.status < 300) {
        size_t n = r.len < (size_t)out_size - 1 ? r.len : (size_t)out_size - 1;
        memcpy(out, r.body ? r.body : "", n);
        out[n] = '\0';
        ret = (int)n;
    }
    http_resp_free(&r);
    return ret;
}

int app_browser_get(const char *url, char *out, int out_size, char *final_url, int final_url_size)
{
    if (final_url && final_url_size > 0)
        final_url[0] = '\0';
    if (!out || out_size < 1)
        return -1;
    out[0] = '\0';
    HttpResp r;
    int old_wait = g_http_wait_s;
    g_http_wait_s = 40;
    int dr = http_do("GET", url, NULL, NULL, (size_t)out_size + 16384, &r);
    g_http_wait_s = old_wait;
    if (dr != 0)
        return -1;
    if (final_url && final_url_size > 0)
        snprintf(final_url, (size_t)final_url_size, "%s", r.final_url);
    int ret = -1;
    if (r.status >= 200 && r.status < 300) {
        size_t n = r.len < (size_t)out_size - 1 ? r.len : (size_t)out_size - 1;
        memcpy(out, r.body ? r.body : "", n);
        out[n] = '\0';
        ret = r.status;
    }
    http_resp_free(&r);
    return ret;
}

/* ---- Z-Library web cookie (proof of work) -------------------------------- */

static int zl_web_host(const char *h)
{
    return !strcasecmp(h, "z-lib.gd") || !strcasecmp(h, "z-lib.gl") || !strcasecmp(h, "z-library.ec") ||
           !strcasecmp(h, "zlib.bz") || !strcasecmp(h, "articles.sk");
}

/* SHA-1 of a short message (the challenge input is < 60 bytes). */
static void sha1_short(const unsigned char *msg, size_t len, unsigned char out[20])
{
    uint32_t h[5] = {0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u};
    unsigned char buf[128];
    if (len > 100)
        len = 100;
    memcpy(buf, msg, len);
    buf[len] = 0x80;
    size_t pad = ((len + 9 + 63) / 64) * 64;
    memset(buf + len + 1, 0, pad - len - 1);
    uint64_t bits = (uint64_t)len * 8;
    for (int i = 0; i < 8; i++)
        buf[pad - 1 - i] = (unsigned char)(bits >> (8 * i));
    for (size_t off = 0; off < pad; off += 64) {
        uint32_t w[80];
        for (int i = 0; i < 16; i++)
            w[i] = ((uint32_t)buf[off + i * 4] << 24) | ((uint32_t)buf[off + i * 4 + 1] << 16) |
                   ((uint32_t)buf[off + i * 4 + 2] << 8) | (uint32_t)buf[off + i * 4 + 3];
        for (int i = 16; i < 80; i++) {
            uint32_t t = w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16];
            w[i] = (t << 1) | (t >> 31);
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; i++) {
            uint32_t f, k;
            if (i < 20) {
                f = (b & c) | (~b & d);
                k = 0x5A827999u;
            } else if (i < 40) {
                f = b ^ c ^ d;
                k = 0x6ED9EBA1u;
            } else if (i < 60) {
                f = (b & c) | (b & d) | (c & d);
                k = 0x8F1BBCDCu;
            } else {
                f = b ^ c ^ d;
                k = 0xCA62C1D6u;
            }
            uint32_t t = ((a << 5) | (a >> 27)) + f + e + k + w[i];
            e = d;
            d = c;
            c = (b << 30) | (b >> 2);
            b = a;
            a = t;
        }
        h[0] += a;
        h[1] += b;
        h[2] += c;
        h[3] += d;
        h[4] += e;
    }
    for (int i = 0; i < 5; i++) {
        out[i * 4] = (unsigned char)(h[i] >> 24);
        out[i * 4 + 1] = (unsigned char)(h[i] >> 16);
        out[i * 4 + 2] = (unsigned char)(h[i] >> 8);
        out[i * 4 + 3] = (unsigned char)h[i];
    }
}

static char g_zl_web_ck[300];
static char g_zl_web_host[64];

/* The z-lib web pages answer 503 with a "Checking your browser" script until a
 * c_token cookie is sent. That cookie is <40-char hex token><n>, where the
 * SHA-1 of token+n has bytes [k]=0xB0 and [k+1]=0x0B (k = value of token[0]).
 * Returns 1 when the cookie is ready. */
static int zl_solve_web(const char *host)
{
    g_zl_web_ck[0] = '\0';
    g_zl_web_host[0] = '\0';
    char url[128];
    snprintf(url, sizeof(url), "https://%s/", host);
    char *raw = NULL;
    size_t rlen = 0;
    if (http_raw("GET", url, NULL, NULL, 32768, &raw, &rlen) != 0 || !raw)
        return 0;
    char bsrv[160] = "";
    const char *bc = strcasestr(raw, "\r\nset-cookie: bsrv=");
    if (bc) {
        bc += strlen("\r\nset-cookie: bsrv=");
        size_t i = 0;
        while (bc[i] && bc[i] != ';' && bc[i] != '\r' && bc[i] != '\n' && i + 6 < sizeof(bsrv)) {
            bsrv[i] = bc[i];
            i++;
        }
        bsrv[i] = '\0';
    }
    char tok[48] = "";
    for (const char *p = raw; *p && !tok[0]; p++) {
        int ok = 1;
        for (int i = 0; i < 40; i++)
            if (!((p[i] >= '0' && p[i] <= '9') || (p[i] >= 'A' && p[i] <= 'F'))) {
                ok = 0;
                break;
            }
        if (ok) {
            memcpy(tok, p, 40);
            tok[40] = '\0';
        }
    }
    int solved = 0;
    if (tok[0]) {
        int k = tok[0] <= '9' ? tok[0] - '0' : tok[0] - 'A' + 10;
        unsigned char d[20];
        for (unsigned i = 0; i < 4000000u; i++) {
            char msg[64];
            int l = snprintf(msg, sizeof(msg), "%s%u", tok, i);
            sha1_short((const unsigned char *)msg, (size_t)l, d);
            if (d[k] == 0xB0 && d[k + 1] == 0x0B) {
                if (bsrv[0])
                    snprintf(g_zl_web_ck, sizeof(g_zl_web_ck), "bsrv=%s; c_token=%s%u; c_time=0", bsrv, tok, i);
                else
                    snprintf(g_zl_web_ck, sizeof(g_zl_web_ck), "c_token=%s%u; c_time=0", tok, i);
                snprintf(g_zl_web_host, sizeof(g_zl_web_host), "%s", host);
                klog("zl: challenge solved %s k=%d i=%u", host, k, i);
                solved = 1;
                break;
            }
        }
    }
    if (!solved)
        klog("zl: challenge failed %s (tok=%d len=%u)", host, tok[0] != 0, (unsigned)rlen);
    free(raw);
    return solved;
}

int app_zl_api(const char *url, const char *method, const char *body, const char *cookies, char *out, int out_size)
{
    if (!out || out_size < 1)
        return -1;
    out[0] = '\0';
    g_http_deadline_hit = 0;
    const char *m = method && !strcasecmp(method, "POST") ? "POST" : "GET";
    char host[256], port[8], path[1024];
    int https = 0;
    int web = url_parse(url, &https, host, sizeof(host), port, sizeof(port), path, sizeof(path)) && zl_web_host(host) &&
              !strncmp(path, "/s/", 3);
    if (web && (!g_zl_web_ck[0] || strcasecmp(g_zl_web_host, host)))
        zl_solve_web(host);
    HttpResp r;
    int st = -1;
    for (int attempt = 0; attempt < 2; attempt++) {
        char ck[640];
        const char *wc = web ? g_zl_web_ck : "";
        if (wc[0] && cookies && cookies[0])
            snprintf(ck, sizeof(ck), "%s; %s", wc, cookies);
        else
            snprintf(ck, sizeof(ck), "%s%s", wc, cookies ? cookies : "");
        if (http_do(m, url, body, ck, (size_t)out_size + 8192, &r) != 0)
            return g_http_deadline_hit ? -2 : -1;
        if (web && r.status == 503 && r.body && strstr(r.body, "c_token") && attempt == 0) {
            http_resp_free(&r);
            if (!zl_solve_web(host))
                return g_http_deadline_hit ? -2 : -1;
            continue;
        }
        st = (int)r.status;
        break;
    }
    if (st < 0)
        return g_http_deadline_hit ? -2 : -1;
    size_t n = r.len < (size_t)out_size - 1 ? r.len : (size_t)out_size - 1;
    memcpy(out, r.body ? r.body : "", n);
    out[n] = '\0';
    http_resp_free(&r);
    return st;
}

int app_zl_download(const char *url, const char *file, const char *cookies, int *out_size)
{
    if (out_size)
        *out_size = 0;
    if (!file || !file[0] || strchr(file, '/') || strstr(file, "..") || file[0] == '.')
        return -1;
    HttpResp r;
    int old_wait = g_http_wait_s;
    g_http_wait_s = 240;
    int dr = http_do("GET", url, NULL, cookies, 64u * 1024u * 1024u, &r);
    g_http_wait_s = old_wait;
    if (dr != 0)
        return -1;
    int st = r.status;
    if (st == 200 && r.len > 0) {
        mkdir_p(OWN_LIB);
        char dest[512], tmp[560];
        snprintf(dest, sizeof(dest), "%s/%s", OWN_LIB, file);
        snprintf(tmp, sizeof(tmp), "%s.part", dest);
        FILE *f = fopen(tmp, "wb");
        if (f) {
            size_t w = fwrite(r.body, 1, r.len, f);
            int ok = (w == r.len) && (fflush(f) == 0);
            if (ok && fsync(fileno(f)) != 0)
                ok = 0;
            fclose(f);
            if (ok && rename(tmp, dest) == 0) {
                if (out_size)
                    *out_size = (int)r.len;
            } else {
                unlink(tmp);
                st = -1;
            }
        } else {
            st = -1;
        }
    }
    http_resp_free(&r);
    return st;
}

int app_image_fetch(const char *url, uint8_t *out, int out_w, int out_h)
{
    for (int attempt = 0; attempt < 2; attempt++) {
        HttpResp r;
        int old_wait = g_http_wait_s;
        g_http_wait_s = 40;
        int dr = http_do("GET", url, NULL, NULL, 6u * 1024u * 1024u, &r);
        g_http_wait_s = old_wait;
        if (dr != 0)
            return 0;
        int st = r.status;
        int ok = 0;
        if (st == 200 && r.len > 0)
            ok = decode_gray((const unsigned char *)r.body, r.len, out, out_w, out_h);
        http_resp_free(&r);
        if (ok)
            return 1;
        if (st != 429)
            return 0;
        usleep(600 * 1000);
    }
    return 0;
}

/* --------------------------------------------------------------- actions --- */

static void wifi_manager(void);
static int clock_try_sync(int first);
static void timebase_save(void);
static void wifi_kick_maybe(void);
static void load_wallpaper_for_action(const char *act);
static void show_screen_message(const char *msg);
static int run_argv(char *const argv[]);
static int run_argv_to(char *const argv[], int timeout_ms);
static void stock_handoff_prepare(void);

/* Saved Wi-Fi network (kept on the Kindle in /mnt/us/k4ui/wifi.txt). */
static char g_wifi_saved_ssid[96], g_wifi_saved_pw[80];
static pid_t g_wifi_conn_pid;
static uint32_t g_wifi_conn_last_ms;
static void wifi_creds_load(void);
static void wifi_maybe_reconnect(void);

/* USB transfer to a PC (drive mode): the user partition is exported through
 * the mass-storage gadget while k4ui waits, then the interface restarts. */
static int ov_next_event(int timeout_ms, int *code, int *val);

/* Switches the USB cable between the drive mode (PC sees /mnt/us) and the
 * network mode Revive uses by default. */
static int usb_module_loaded(const char *name)
{
    FILE *f = fopen("/proc/modules", "rb");
    if (!f)
        return -1;
    char line[256];
    size_t nl = strlen(name);
    int found = 0;
    while (fgets(line, sizeof(line), f)) {
        if (!strncmp(line, name, nl) && line[nl] == ' ')
            found = 1;
    }
    fclose(f);
    return found;
}

/* Runs a program and waits at most timeout_ms; returns its exit code,
 * -2 when it timed out (killed) and -1 when it could not run. */
static int run_argv_to(char *const argv[], int timeout_ms)
{
    pid_t pid = fork();
    if (pid < 0)
        return -1;
    if (pid == 0) {
        int dn = open("/dev/null", O_RDWR);
        if (dn >= 0) {
            dup2(dn, 0);
            dup2(dn, 1);
            dup2(dn, 2);
            if (dn > 2)
                close(dn);
        }
        execv(argv[0], argv);
        _exit(127);
    }
    int st = 0, waited = 0;
    for (;;) {
        pid_t r = waitpid(pid, &st, WNOHANG);
        if (r == pid)
            return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
        if (r < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (waited >= timeout_ms) {
            kill(pid, SIGKILL);
            waitpid(pid, &st, 0);
            return -2;
        }
        usleep(50000);
        waited += 50;
    }
}

static int usb_iface_down(void)
{
    if (access("/sys/class/net/usb0", F_OK) != 0) {
        klog("usb0 interface absent");
        return -2;
    }
    const char *paths[] = {"/sbin/ifconfig", "/usr/sbin/ifconfig", "/bin/ifconfig", "/usr/bin/ifconfig"};
    for (int i = 0; i < 4; i++) {
        if (access(paths[i], X_OK) == 0) {
            char *argv[] = {(char *)paths[i], "usb0", "down", NULL};
            int rc = run_argv_to(argv, 5000);
            klog("ifconfig usb0 down rc=%d", rc);
            return rc;
        }
    }
    klog("ifconfig not found");
    return -1;
}

/* ---- USB transfer to a PC (drive mode) ---------------------------------- */

static char g_usb_msgs[8192];

static void usb_msg(const char *fmt, ...)
{
    size_t l = strlen(g_usb_msgs);
    if (l + 200 >= sizeof(g_usb_msgs))
        return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_usb_msgs + l, sizeof(g_usb_msgs) - l, fmt, ap);
    va_end(ap);
    l = strlen(g_usb_msgs);
    if (l + 1 < sizeof(g_usb_msgs)) {
        g_usb_msgs[l] = '\n';
        g_usb_msgs[l + 1] = '\0';
    }
}

static pid_t proc_pid_by_name(const char *name)
{
    DIR *d = opendir("/proc");
    if (!d)
        return 0;
    struct dirent *de;
    pid_t found = 0;
    while (!found && (de = readdir(d)) != NULL) {
        if (de->d_name[0] < '0' || de->d_name[0] > '9')
            continue;
        char path[64], comm[32];
        snprintf(path, sizeof(path), "/proc/%s/comm", de->d_name);
        FILE *f = fopen(path, "rb");
        if (!f)
            continue;
        if (fgets(comm, sizeof(comm), f)) {
            size_t l = strlen(comm);
            while (l > 0 && (comm[l - 1] == '\n' || comm[l - 1] == '\r'))
                comm[--l] = '\0';
            if (!strcmp(comm, name))
                found = (pid_t)atoi(de->d_name);
        }
        fclose(f);
    }
    closedir(d);
    return found;
}

static int usb_lun_ok(const char *path, char *out, size_t n)
{
    if (access(path, F_OK) != 0)
        return 0;
    snprintf(out, n, "%s", path);
    return 1;
}

/* Finds the "file" attribute of the mass-storage gadget LUN 0. On the Kindle 4
 * (fw 4.1.x) it is /sys/devices/platform/fsl-usb2-udc/gadget/gadget-lun0/file:
 * the gadget child directory name varies, so every <udc>/gadget/<child>/file is
 * checked. */
static int usb_find_lun(char *out, size_t n)
{
    static const char *const fixed[] = {
        "/sys/devices/platform/fsl-usb2-udc/gadget/gadget-lun0/file",
        "/sys/devices/platform/fsl-usb2-udc/gadget/lun0/file",
        "/sys/devices/platform/fsl-usb2-udc.0/gadget/gadget-lun0/file",
        "/sys/devices/platform/fsl-usb2-udc.0/gadget/lun0/file",
        "/sys/devices/platform/arc_udc/gadget/gadget-lun0/file",
        "/sys/class/udc/fsl-usb2-udc/gadget/gadget-lun0/file",
    };
    for (size_t i = 0; i < sizeof(fixed) / sizeof(fixed[0]); i++)
        if (usb_lun_ok(fixed[i], out, n))
            return 1;
    static const char *const roots[] = {"/sys/devices/platform", "/sys/class/udc"};
    for (int r = 0; r < 2; r++) {
        DIR *d = opendir(roots[r]);
        if (!d)
            continue;
        struct dirent *de;
        while ((de = readdir(d)) != NULL) {
            if (de->d_name[0] == '.')
                continue;
            char g[400];
            snprintf(g, sizeof(g), "%s/%s/gadget", roots[r], de->d_name);
            DIR *gd = opendir(g);
            if (!gd)
                continue;
            struct dirent *ge;
            while ((ge = readdir(gd)) != NULL) {
                if (ge->d_name[0] == '.')
                    continue;
                char p[500];
                snprintf(p, sizeof(p), "%s/%s/file", g, ge->d_name);
                if (usb_lun_ok(p, out, n)) {
                    closedir(gd);
                    closedir(d);
                    return 1;
                }
            }
            closedir(gd);
        }
        closedir(d);
    }
    return 0;
}

/* Logs the names in a directory (for the USB failure diagnostics). */
static void usb_log_dir(const char *dir)
{
    DIR *d = opendir(dir);
    if (!d) {
        klog("usb: %s: absent", dir);
        return;
    }
    char buf[500];
    size_t o = 0;
    buf[0] = '\0';
    struct dirent *de;
    int cnt = 0;
    while ((de = readdir(d)) != NULL) {
        if (de->d_name[0] == '.')
            continue;
        size_t l = strlen(de->d_name);
        if (o + l + 2 >= sizeof(buf) || cnt >= 30)
            break;
        if (o)
            buf[o++] = ' ';
        memcpy(buf + o, de->d_name, l);
        o += l;
        buf[o] = '\0';
        cnt++;
    }
    closedir(d);
    klog("usb: %s: %s", dir, o ? buf : "(empty)");
}

/* Dumps the gadget state into the log when the export does not start. */
static void usb_log_state(const char *when)
{
    klog("usb: state [%s] ether=%d storage=%d", when, usb_module_loaded("g_ether"),
         usb_module_loaded("g_file_storage"));
    usb_log_dir("/sys/class/udc");
    usb_log_dir("/sys/devices/platform");
    DIR *d = opendir("/sys/devices/platform");
    if (!d)
        return;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (!strstr(de->d_name, "udc") && !strstr(de->d_name, "otg"))
            continue;
        char p[300], c[360];
        snprintf(p, sizeof(p), "/sys/devices/platform/%s", de->d_name);
        usb_log_dir(p);
        snprintf(c, sizeof(c), "%s/gadget", p);
        usb_log_dir(c);
        snprintf(c, sizeof(c), "%s/gadget/lun0", p);
        usb_log_dir(c);
    }
    closedir(d);
}

static int usb_rmmod(const char *mod)
{
    static const char *const P[] = {"/sbin/rmmod", "/usr/sbin/rmmod", "/bin/rmmod", "/usr/bin/rmmod"};
    for (int i = 0; i < 4; i++)
        if (access(P[i], X_OK) == 0) {
            char *av[] = {(char *)P[i], (char *)mod, NULL};
            return run_argv_to(av, 10000);
        }
    return -100;
}

static int usb_modprobe_storage(void)
{
    static const char *const P[] = {"/sbin/modprobe", "/usr/sbin/modprobe", "/bin/modprobe", "/usr/bin/modprobe"};
    for (int i = 0; i < 4; i++)
        if (access(P[i], X_OK) == 0) {
            char *av[] = {(char *)P[i], "g_file_storage", "removable=y", NULL};
            return run_argv_to(av, 15000);
        }
    return -100;
}

/* LUN attribute that exists and accepts writes (g_file_storage only allows
 * it when loaded with removable=y, as Kindle 4 USBNetwork does). */
static int usb_writable_lun(char *out, size_t n)
{
    char lun[256];
    if (!usb_find_lun(lun, sizeof(lun)))
        return 0;
    if (access(lun, W_OK) != 0)
        return 0;
    snprintf(out, n, "%s", lun);
    return 1;
}

static int usb_read_first_line(const char *path, char *out, size_t n);
static int usb_write_str(const char *path, const char *s);
static int usb_userstore_dev(char *out, size_t n);

/* True when the gadget LUN has a backing file (it is what the PC sees). */
static int usb_lun_exported(const char *lun, char *cur, size_t curn)
{
    cur[0] = '\0';
    if (!lun || !lun[0])
        return 0;
    usb_read_first_line(lun, cur, curn);
    return cur[0] != '\0';
}

/* Makes sure the gadget LUN exports the user partition. Some kernels leave the
 * "file" attribute empty: it is then set here to the image backing the loop
 * device of /mnt/base-us, or to that loop/block device itself. */
static int usb_lun_back(char *lun, size_t lunn, char *cur, size_t curn)
{
    lun[0] = '\0';
    if (usb_find_lun(lun, lunn) && usb_lun_exported(lun, cur, curn))
        return 1;
    char dev[300] = "";
    if (!usb_userstore_dev(dev, sizeof(dev))) {
        usb_msg("userstore not found");
        return 0;
    }
    if (!lun[0] && !usb_find_lun(lun, lunn)) {
        usb_msg("lun not found");
        return 0;
    }
    if (access(lun, W_OK) != 0) {
        usb_msg("lun not writable: %s", strerror(errno));
        return 0;
    }
    int rc = usb_write_str(lun, dev);
    usb_msg("set %s -> %s rc=%d", dev, lun, rc);
    for (int i = 0; i < 10; i++) {
        if (usb_lun_exported(lun, cur, curn))
            return 1;
        usleep(200000);
    }
    usb_msg("backing refused: %s", strerror(errno));
    return 0;
}

/* Exports the user store through the mass-storage gadget. First asks volumd
 * (same call as Kindle 4 USBNetwork) to load g_file_storage; if the kernel
 * leaves the LUN without a backing file, or if volumd does nothing, the backing
 * file is set directly and, as a last resort, g_file_storage is loaded here.
 * Returns 1 when the LUN exports a file. */
static int usb_ensure_storage(pid_t *volumd_stopped)
{
    *volumd_stopped = 0;
    char lun[256] = "", cur[300] = "";
    if (usb_lun_back(lun, sizeof(lun), cur, sizeof(cur))) {
        usb_msg("export already active: %s -> %s", lun, cur);
        return 1;
    }
    klog("usb: no export (ether=%d storage=%d), asking volumd", usb_module_loaded("g_ether"),
         usb_module_loaded("g_file_storage"));
    usb_log_state("before");
    usb_iface_down();
    char *prop[] = {"/usr/bin/lipc-set-prop", "-i", "com.lab126.volumd", "useUsbForNetwork", "0", NULL};
    int rc = run_argv_to(prop, 15000);
    klog("usb: volumd useUsbForNetwork 0 rc=%d", rc);
    int tried = 0;
    for (int i = 0; i < 50; i++) {
        lun[0] = '\0';
        if (usb_find_lun(lun, sizeof(lun))) {
            if (usb_lun_exported(lun, cur, sizeof(cur))) {
                usb_msg("exported after %.1fs: %s -> %s", (double)i * 0.4, lun, cur);
                return 1;
            }
            if (!tried && i >= 2) {
                tried = 1;
                lun[0] = '\0';
                if (usb_lun_back(lun, sizeof(lun), cur, sizeof(cur))) {
                    usb_msg("backing set after %.1fs: %s -> %s", (double)i * 0.4, lun, cur);
                    return 1;
                }
            }
        }
        if (i % 10 == 9)
            klog("usb: wait %ds ether=%d storage=%d", (i + 1) * 4 / 10, usb_module_loaded("g_ether"),
                 usb_module_loaded("g_file_storage"));
        usleep(400000);
    }
    klog("usb: volumd did not export; direct load");
    usb_log_state("after");
    {
        pid_t vp = proc_pid_by_name("volumd");
        if (vp > 0) {
            kill(vp, SIGSTOP);
            *volumd_stopped = vp;
        }
        usb_rmmod("g_ether");
        usb_rmmod("g_file_storage");
        int mrc = usb_modprobe_storage();
        klog("usb: modprobe g_file_storage removable=y rc=%d", mrc);
        lun[0] = '\0';
        for (int i = 0; i < 25 && !usb_find_lun(lun, sizeof(lun)); i++)
            usleep(200000);
        if (usb_lun_back(lun, sizeof(lun), cur, sizeof(cur))) {
            usb_msg("direct export: %s -> %s", lun, cur);
            return 1;
        }
    }
    klog("usb: no mass storage export");
    return 0;
}

static int usb_read_first_line(const char *path, char *out, size_t n)
{
    out[0] = '\0';
    FILE *f = fopen(path, "rb");
    if (!f)
        return 0;
    if (!fgets(out, (int)n, f))
        out[0] = '\0';
    fclose(f);
    size_t l = strlen(out);
    while (l > 0 && (out[l - 1] == '\n' || out[l - 1] == '\r' || out[l - 1] == ' '))
        out[--l] = '\0';
    return 1;
}

static int usb_write_str(const char *path, const char *s)
{
    int fd = open(path, O_WRONLY | O_TRUNC);
    if (fd < 0)
        fd = open(path, O_WRONLY);
    if (fd < 0)
        return -1;
    ssize_t w = write(fd, s, strlen(s));
    int rc = (w == (ssize_t)strlen(s)) ? 0 : -1;
    if (close(fd) != 0)
        rc = -1;
    return rc;
}

/* Reads source and filesystem type of a mount point in /proc/mounts. */
static int usb_mount_info(const char *mp, char *src, size_t sn, char *fst, size_t fn)
{
    FILE *f = fopen("/proc/mounts", "rb");
    if (!f)
        return 0;
    char line[512];
    int ok = 0;
    while (!ok && fgets(line, sizeof(line), f)) {
        char d[256], m[256], t[64], o[256];
        if (sscanf(line, "%255s %255s %63s %255s", d, m, t, o) == 4 && !strcmp(m, mp)) {
            snprintf(src, sn, "%s", d);
            snprintf(fst, fn, "%s", t);
            ok = 1;
        }
    }
    fclose(f);
    return ok;
}

/* File or block device exported to the PC as the Kindle drive. The user store
 * is the FAT image mounted at /mnt/base-us (fsp shows it case-insensitively
 * at /mnt/us); when it comes from a loop device, the gadget wants the image
 * file behind it, else the loop device (or block device) itself. */
static int usb_userstore_dev(char *out, size_t n)
{
    char src[256], fst[64];
    if (!usb_mount_info("/mnt/base-us", src, sizeof(src), fst, sizeof(fst))) {
        if (!usb_mount_info("/mnt/us", src, sizeof(src), fst, sizeof(fst)))
            return 0;
    }
    if (!strncmp(src, "/dev/loop", 9)) {
        /* The mounted loop device itself is the exact user store: export it. */
        if (access(src, F_OK) == 0) {
            snprintf(out, n, "%s", src);
            return 1;
        }
        /* /dev/loop/0 or /dev/loop0 -> sysfs block name loop0 */
        char bname[64], p[128], back[300];
        size_t o = 0;
        for (const char *s = src + 5; *s && o + 1 < sizeof(bname); s++)
            if (*s != '/')
                bname[o++] = *s;
        bname[o] = '\0';
        snprintf(p, sizeof(p), "/sys/block/%s/loop/backing_file", bname);
        if (usb_read_first_line(p, back, sizeof(back)) && back[0]) {
            if (back[0] == '/')
                snprintf(out, n, "%s", back);
            else
                snprintf(out, n, "/%s", back);
            if (out[0] && access(out, F_OK) == 0) {
                usb_msg("loop backing %s", out);
                return 1;
            }
            usb_msg("loop backing '%s' not found", out);
        } else {
            usb_msg("cannot read %s: %s", p, strerror(errno));
        }
        if (access(src, F_OK) == 0) {
            snprintf(out, n, "%s", src);
            return 1;
        }
        return 0;
    }
    if (strncmp(src, "/dev/", 5) != 0)
        return 0;
    snprintf(out, n, "%s", src);
    return access(out, F_OK) == 0;
}

/* The gadget "connected" flag tells a computer from a charger. known=0 when
 * the kernel does not expose it (the charging state is used then). */
static int usb_gadget_connected(const char *lun, int *known)
{
    *known = 0;
    char p[300], c[320];
    snprintf(p, sizeof(p), "%s", lun);
    char *s = strrchr(p, '/');
    if (!s)
        return 0;
    *s = '\0';
    s = strrchr(p, '/');
    if (!s)
        return 0;
    *s = '\0';
    snprintf(c, sizeof(c), "%s/connected", p);
    if (access(c, R_OK) != 0) {
        /* The fsl-usb2-udc driver puts "connected" on the device itself. */
        char *s2 = strrchr(p, '/');
        if (!s2)
            return 0;
        *s2 = '\0';
        snprintf(c, sizeof(c), "%s/connected", p);
    }
    if (access(c, R_OK) != 0)
        return 0;
    char v[16];
    if (!usb_read_first_line(c, v, sizeof(v)))
        return 0;
    *known = 1;
    return atoi(v) == 1;
}

static int usb_charging(void)
{
    return lipc_int("com.lab126.powerd", "isCharging") > 0 ? 1 : 0;
}

/* Full-screen instructions shown while the Kindle waits for the computer. */
static void usb_draw_screen(int active)
{
    if (!g_gfx)
        return;
    Gfx *g = g_gfx;
    gfx_clear(g, 255);
    gfx_text(g, F_BOLD, 36, 44, 128, 28, "Transfert USB");
    gfx_fill(g, 44, 148, 512, 2, 40);
    /* Kindle + cable pictogram. */
    gfx_frame(g, 216, 196, 168, 226, 3, 28);
    gfx_fill(g, 224, 204, 152, 194, 238);
    gfx_frame(g, 272, 250, 56, 40, 2, 120);
    gfx_fill(g, 298, 422, 4, 30, 28);
    gfx_fill(g, 300, 448, 58, 4, 28);
    gfx_frame(g, 356, 444, 20, 16, 2, 28);
    int y = 512;
    if (active) {
        gfx_text(g, F_BOLD, 26, 44, y, 28, "Connect\xC3\xA9 \xC3\xA0 l\xE2\x80\x99ordinateur");
        gfx_text(g, F_REG, 20, 44, y + 42, 60, "Copie tes livres dans le dossier Kindle.");
        gfx_text(g, F_REG, 20, 44, y + 74, 60, "\xC3\x89jecte la Kindle puis d\xC3\xA9branche le c\xC3\xA2ble");
        gfx_text(g, F_REG, 20, 44, y + 102, 60, "pour revenir \xC3\xA0 k4ui.");
    } else {
        gfx_text(g, F_BOLD, 26, 44, y, 28, "Branche le c\xC3\xA2ble USB au PC");
        gfx_text(g, F_REG, 20, 44, y + 42, 60, "L\xE2\x80\x99ordinateur affichera la Kindle comme une cl\xC3\xA9 USB.");
        gfx_text(g, F_REG, 20, 44, y + 74, 60, "D\xC3\xA9branche le c\xC3\xA2ble pour revenir \xC3\xA0 k4ui.");
    }
    gfx_text(g, F_REG, 15, 44, 762, 110,
             active ? "Appuie sur Retour pour finir." : "Puis appuie sur Retour pour finir.");
    fb_present(gfx_pixels(g), 1);
}

/* Shows the USB session log on the screen when the transfer could not start. */
static void usb_draw_diag(void)
{
    if (!g_gfx)
        return;
    Gfx *g = g_gfx;
    gfx_clear(g, 255);
    gfx_text(g, F_BOLD, 26, 24, 60, 28, "Transfert USB : \xC3\xA9" "chec");
    gfx_fill(g, 24, 76, 552, 2, 40);
    char buf[1024];
    snprintf(buf, sizeof(buf), "%s", g_usb_msgs);
    int y = 108;
    char *m = buf, *e;
    while (m && (e = strchr(m, '\n')) != NULL) {
        *e = '\0';
        if (m[0]) {
            gfx_text_ellipsis(g, F_REG, 14, 24, y, 552, 20, m);
            y += 24;
            if (y > 730)
                break;
        }
        m = e + 1;
    }
    gfx_text(g, F_REG, 13, 24, 770, 90, "Appuie sur Retour pour revenir.");
    fb_present(gfx_pixels(g), 1);
}

/* Exports the user partition to the USB gadget, waits for the copy on the PC,
 * then restarts k4ui in the same process (the supervisor sees no exit). */
static void usb_mode_run(void)
{
    if (!g_gfx)
        return;
    g_usb_msgs[0] = '\0';
    g_log_mem = 1; /* nothing may write to /mnt/us while the PC sees it */
    sync();
    usb_draw_screen(0);
    usb_msg("enter");
    pid_t vpid = 0;
    int have = usb_ensure_storage(&vpid);
    char lun[256] = "";
    if (have)
        have = usb_find_lun(lun, sizeof(lun));
    char cur0[300] = "";
    if (have)
        usb_read_first_line(lun, cur0, sizeof(cur0));
    int ok = have && cur0[0];
    usb_msg("lun %s", have ? lun : "not found");
    usb_msg("export %s", ok ? cur0 : "none");
    usb_msg("ether=%d storage=%d", usb_module_loaded("g_ether"), usb_module_loaded("g_file_storage"));
    {
        char src[256], fst[64];
        if (usb_mount_info("/mnt/us", src, sizeof(src), fst, sizeof(fst)))
            usb_msg("mount /mnt/us %s %s", src, fst);
        if (usb_mount_info("/mnt/base-us", src, sizeof(src), fst, sizeof(fst)))
            usb_msg("mount /mnt/base-us %s %s", src, fst);
        if (access("/sys/module/g_file_storage/parameters/removable", F_OK) == 0) {
            char rem[16];
            usb_read_first_line("/sys/module/g_file_storage/parameters/removable", rem, sizeof(rem));
            usb_msg("removable=%s", rem);
        }
    }
    usb_msg("lun=%s export=%s ok=%d", have ? lun : "none", cur0[0] ? cur0 : "none", ok);
    if (ok) {
        char *ps[] = {"/usr/bin/lipc-set-prop", "com.lab126.powerd", "preventScreenSaver", "1", NULL};
        run_argv_to(ps, 5000);
    }
    int ejected = 0;
    if (ok) {
        int cknown = 0, host = 0, gone = 0, shown = 0;
        uint32_t t0 = mono_ms();
        for (;;) {
            int code = 0, val = 0;
            int key = ov_next_event(450, &code, &val);
            int conn = usb_gadget_connected(lun, &cknown);
            if (!cknown)
                conn = usb_charging();
            if (conn) {
                host = 1;
                gone = 0;
            } else if (host) {
                gone++;
            }
            if (conn && !shown) {
                shown = 1;
                usb_draw_screen(1);
                usb_msg("host connected");
            }
            /* Back (158), Home (102) or Menu (139) ends the transfer. */
            if (key && val == 1 && (code == 158 || code == 102 || code == 139)) {
                usb_msg("finished by key");
                break;
            }
            char cur[300];
            usb_read_first_line(lun, cur, sizeof(cur));
            if (!cur[0] && mono_ms() - t0 > 2500) {
                ejected = 1;
                usb_msg("host ejected");
                break;
            }
            if (host && gone >= 2) {
                usb_msg("cable unplugged");
                break;
            }
            if (mono_ms() - t0 > 240000) {
                usb_msg("timeout 240 s");
                break;
            }
        }
        char cur[300];
        usb_read_first_line(lun, cur, sizeof(cur));
        if (cur[0] && usb_write_str(lun, "\n") != 0)
            usb_msg("release lun failed: %s", strerror(errno));
    }
    sync();
    usb_write_str("/proc/sys/vm/drop_caches", "3\n");
    if (vpid > 0)
        kill(vpid, SIGCONT);
    char *ps0[] = {"/usr/bin/lipc-set-prop", "com.lab126.powerd", "preventScreenSaver", "0", NULL};
    run_argv_to(ps0, 5000);
    usb_msg("end ok=%d eject=%d", ok, ejected);
    g_log_mem = 0;
    {
        char *m = g_usb_msgs, *e;
        while (m && (e = strchr(m, '\n')) != NULL) {
            *e = '\0';
            if (m[0])
                klog("usb: %s", m);
            m = e + 1;
        }
    }
    sync();
    if (!ok) {
        usb_draw_diag();
        uint32_t td = mono_ms();
        while (mono_ms() - td < 45000) {
            int c = 0, v = 0;
            if (ov_next_event(500, &c, &v) && v == 1)
                break;
        }
    }
    fflush(NULL);
    /* The user partition may be remounting: wait for the binary to come back. */
    for (int i = 0; i < 40 && access("/mnt/us/k4ui/bin/k4ui", X_OK) != 0; i++)
        usleep(250000);
    /* Start the interface again from scratch so new books from the PC show up. */
    char *av[] = {"k4ui", NULL};
    execv("/mnt/us/k4ui/bin/k4ui", av);
    klog("usb mode: restart failed: %s", strerror(errno));
}

/* True when a process with this comm name (cvm = Amazon's UI) is running. */
static int proc_has_name(const char *name)
{
    K4Dir *d = k4_opendir("/proc");
    if (!d)
        return 0;
    struct k4_dirent *de;
    int found = 0;
    while (!found && (de = k4_readdir(d)) != NULL) {
        const char *n = de->d_name;
        if (n[0] < '0' || n[0] > '9')
            continue;
        char path[64], comm[32];
        snprintf(path, sizeof(path), "/proc/%s/comm", n);
        FILE *f = fopen(path, "rb");
        if (!f)
            continue;
        if (fgets(comm, sizeof(comm), f)) {
            size_t l = strlen(comm);
            while (l > 0 && (comm[l - 1] == '\n' || comm[l - 1] == '\r'))
                comm[--l] = '\0';
            if (!strcmp(comm, name))
                found = 1;
        }
        fclose(f);
    }
    k4_closedir(d);
    return found;
}

/* Writes the e-ink driver defaults the Amazon UI expects. */
static void eink_defaults_stock(void)
{
    FILE *f = fopen(EINK_DIR "/override_upd_mode", "wb");
    if (f) {
        fputs("0", f);
        fclose(f);
    }
    f = fopen(EINK_DIR "/skip_buffers_equal", "wb");
    if (f) {
        fputs("1", f);
        fclose(f);
    }
}

/* Waits for a child with a time limit; returns its exit code, -2 on timeout. */
static int wait_child_to(pid_t pid, int timeout_ms)
{
    int st = 0, waited = 0;
    for (;;) {
        pid_t r = waitpid(pid, &st, WNOHANG);
        if (r == pid)
            return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
        if (r < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (waited >= timeout_ms) {
            kill(pid, SIGKILL);
            waitpid(pid, &st, 0);
            return -2;
        }
        usleep(50000);
        waited += 50;
    }
}

/* Prepares the return to Amazon's UI from k4ui itself, with time limits: the
 * supervisor repeats these steps after we exit, but a slow helper in it must
 * not leave the Kindle stuck on the hand-off screen. */
static void stock_handoff_prepare(void)
{
    klog("stock handoff: begin");
    if (unlink("/mnt/us/DONT_START_FRAMEWORK") == 0 || errno == ENOENT)
        klog("stock handoff: DONT_START_FRAMEWORK removed");
    else
        klog("stock handoff: cannot remove DONT_START_FRAMEWORK: %s", strerror(errno));
    /* Clear the framework crash-loop guard: after failed starts Amazon's UI
     * shows "Repair needed" until these counters are removed. */
    if (unlink("/var/local/system/.framework_reboots") == 0 || errno == ENOENT)
        klog("stock handoff: framework reboot counter cleared");
    if (unlink("/var/local/system/.framework_retries") == 0 || errno == ENOENT)
        klog("stock handoff: framework retry counter cleared");
    {
        pid_t vp = proc_pid_by_name("volumd");
        if (vp > 0)
            kill(vp, SIGCONT);
    }
    eink_defaults_stock();
    pid_t pid = fork();
    if (pid == 0) {
        int dn = open("/dev/null", O_RDWR);
        if (dn >= 0) {
            dup2(dn, 0);
            dup2(dn, 1);
            dup2(dn, 2);
            if (dn > 2)
                close(dn);
        }
        execl("/bin/sh", "sh", "/mnt/us/revive/bin/system.sh", "stock", (char *)NULL);
        _exit(127);
    }
    if (pid > 0) {
        int rc = wait_child_to(pid, 15000);
        if (rc == -2)
            klog("stock handoff: system.sh stock TIMEOUT (killed)");
        else
            klog("stock handoff: system.sh stock rc=%d", rc);
    }
    /* Start Amazon's UI after we exit unless the supervisor already did: the
     * helper waits in its own session, so it runs even when the hand-off in
     * revive-session is slow. */
    pid = fork();
    if (pid == 0) {
        setsid();
        /* Do not keep k4ui's screen, input or socket files open. */
        for (int fd = 3; fd < 64; fd++)
            close(fd);
        int dn = open("/dev/null", O_RDWR);
        if (dn >= 0) {
            dup2(dn, 0);
            dup2(dn, 1);
            dup2(dn, 2);
            if (dn > 2)
                close(dn);
        }
        int up = 0;
        for (int i = 0; i < 10 && !up; i++) {
            sleep(1);
            if (proc_has_name("cvm")) {
                up = 1;
                klog("stock handoff: framework already running");
            }
        }
        if (!up) {
            klog("stock handoff: starting framework from helper");
            pid_t fw = fork();
            if (fw == 0) {
                execl("/bin/sh", "sh", "/etc/init.d/framework", "start", (char *)NULL);
                _exit(127);
            }
            if (fw > 0)
                wait_child_to(fw, 20000);
            sleep(2);
            if (proc_has_name("cvm")) {
                /* Wake the UI and ask it to draw its home page. */
                int kd = open("/proc/keypad", O_WRONLY);
                if (kd >= 0) {
                    ssize_t w = write(kd, "send 102\n", 9);
                    (void)w;
                    close(kd);
                }
                klog("stock handoff: framework running");
            } else {
                klog("stock handoff: framework still not running");
            }
        }
        _exit(0);
    }
    klog("stock handoff: supervisor hand-off requested");
}

static void setup_mark_done(void)
{
    mkdir_p(OWN_DIR);
    FILE *f = fopen(SETUP_FLAG, "w");
    if (f) {
        fputs("1\n", f);
        fclose(f);
    }
    if (g_app)
        app_save(g_app);
}

static void handle_action(const char *act)
{
    if (!act || !act[0])
        return;
    if (!strcmp(act, "wifi:on")) {
        if (system("/usr/bin/lipc-set-prop -i com.lab126.cmd wirelessEnable 1 >/dev/null 2>&1") != 0)
            klog("wifi on failed");
        g_wifi_conn_last_ms = 0;
        g_clock_need_sync = 1;
        g_clock_tries = 0;
        g_status_refresh_due = 1;
    } else if (!strcmp(act, "wifi:off") || !strcmp(act, "airplane:on")) {
        if (system("/usr/bin/lipc-set-prop -i com.lab126.cmd wirelessEnable 0 >/dev/null 2>&1") != 0)
            klog("wifi off failed");
        g_status_refresh_due = 1;
    } else if (!strcmp(act, "refresh:full")) {
        g_force_full = 1;
    } else if (!strcmp(act, "setup:done")) {
        setup_mark_done();
    } else if (!strncmp(act, "wallpaper:", 10)) {
        load_wallpaper_for_action(act);
    } else if (!strcmp(act, "open:Wifi")) {
        wifi_manager();
        g_clock_need_sync = 1;
        g_clock_tries = 0;
        g_force_full = 1;
        g_status_refresh_due = 1;
    } else if (!strcmp(act, "usb:drive")) {
        klog("usb mode requested");
        if (g_app)
            app_save(g_app);
        timebase_save();
        sync();
        usb_mode_run();
    } else if (!strcmp(act, "usb:network")) {
        /* USB transfer is started from the menu when needed. */
    } else if (!strcmp(act, "sleep")) {
        if (g_app)
            app_save(g_app);
        timebase_save();
    } else if (!strcmp(act, "amazon-ui") || !strcmp(act, "disable-revive")) {
        if (g_app)
            app_save(g_app);
        timebase_save();
        if (!strcmp(act, "disable-revive")) {
            if (unlink("/var/local/revive/ENABLED") == 0 || errno == ENOENT)
                klog("Revive disabled (ENABLED removed)");
            else
                klog("cannot remove Revive ENABLED: %s", strerror(errno));
            show_screen_message("Revive d\xC3\xA9sactiv\xC3\xA9. D\xC3\xA9marrage de l\xE2\x80\x99interface Amazon\xE2\x80\xA6");
        } else {
            show_screen_message("D\xC3\xA9marrage de l\xE2\x80\x99interface Amazon\xE2\x80\xA6");
        }
        /* Do the hand-off work here with time limits, then ask the supervisor
         * to leave: its own copy of these steps can be slow on this firmware. */
        stock_handoff_prepare();
        if (write_next_json("{\"kind\":\"ReturnToStock\"}"))
            klog("handoff to stock UI");
        else
            klog("cannot write %s: %s", NEXT_JSON, strerror(errno));
        g_quit = 1;
    } else if (!strcmp(act, "reboot")) {
        if (g_app)
            app_save(g_app);
        timebase_save();
        klog("reboot requested");
        show_screen_message("Red\xC3\xA9marrage\xE2\x80\xA6");
        sync();
        if (reboot(RB_AUTOBOOT) != 0) {
            if (system("/sbin/shutdown -r now >/dev/null 2>&1") != 0 &&
                system("/usr/sbin/shutdown -r now >/dev/null 2>&1") != 0 &&
                system("/sbin/reboot >/dev/null 2>&1") != 0)
                klog("reboot command failed");
        }
    }
}

static void drain_actions(void)
{
    char act[256];
    while (g_app && app_take_action(g_app, act, sizeof(act)))
        handle_action(act);
}

/* ------------------------------------------------------------ wallpapers --- */

/* Low memory: one full-size image is decoded when it is shown, and small
 * thumbnails are made for the wallpaper list. No 30 MB picture cache. */
static char g_wp_dir[256];
static char g_wp_names[MAX_WALLPAPERS][96];
static int g_wp_n;
static uint8_t g_wp_cur[SCREEN_W * SCREEN_H];
static uint8_t g_wp_cur_alpha[SCREEN_W * SCREEN_H];
static int g_wp_cur_trans; /* 1 = the loaded wallpaper has transparent pixels */
static uint8_t g_wp_thumbs[MAX_WALLPAPERS][WP_THUMB_W * WP_THUMB_H];
static unsigned char g_wp_has_thumb[MAX_WALLPAPERS];
static int g_wp_loaded = -1;

static int is_image_name(const char *name)
{
    if (name[0] == '.')
        return 0;
    const char *dot = strrchr(name, '.');
    return dot && (!strcasecmp(dot, ".png") || !strcasecmp(dot, ".jpg") || !strcasecmp(dot, ".jpeg"));
}

/* Old Revive wallpapers replaced by the ReaderBackdrop pack (k4ui 1.3.2).
 * They are removed at start so only the new gallery stays in the folder; the
 * list holds the exact names of the former pack (plus the extra images that
 * shipped with the k4ui simulator set). Revive's rotation leftovers
 * (zzz-000000001.png ...) are removed too. */
static const char *const OBSOLETE_WALLPAPERS[] = {
    "black-cat-reading.png", "calvin-hobbes.png", "cat-on-books.png",
    "coco-reflection.png", "constellation-01-andromeda.png", "constellation-18-cassiopeia.png",
    "constellation-31-cygnus.png", "constellation-34-draco.png", "constellation-52-lyra.png",
    "constellation-60-orion.png", "constellation-62-pegasus.png", "constellation-83-ursa-major.png",
    "dont-panic.png", "ghibli-blend.png", "girl-reading.png", "hitori-kanako.png",
    "kanagawa-wave.png", "kira-bambooSketch.png", "kira-bear.png", "kira-lily.png",
    "kira-mapleLeaf.png", "kira-mountains.png", "kira-owl.png", "kira-penguin.png",
    "library-book-selection.png", "lighthugger.png", "looking-glass.png", "lost-in-a-book.png",
    "magic-001-ancestral-recall.png", "magic-004-avacyn-angel-of-hope.png",
    "magic-009-black-lotus.png", "magic-054-mox-emerald.png", "magic-072-shivan-dragon.png",
    "manga-cat.png", "me-and-my-cat.png", "octocat-0.png", "pokemon-004-charmander.png",
    "pokemon-006-charizard.png", "pokemon-025-pikachu.png", "pokemon-094-gengar.png",
    "pokemon-131-lapras.png", "pokemon-133-eevee.png", "pokemon-143-snorlax.png",
    "pokemon-150-mewtwo.png", "pokemon-151-mew.png", "prehistoric-010-apatosaurus-louisae.png",
    "prehistoric-044-dimorphodon-macronyx.png", "prehistoric-046-diplodocus-carnegii.png",
    "prehistoric-137-stegosaurus-stenops.png", "prehistoric-152-triceratops-horridus.png",
    "prehistoric-155-tyrannosaurus-rex.png", "prehistoric-160-velociraptor-mongoliensis.png",
    "reading-skeleton.png", "scp-001-scp-173.png", "scp-004-scp-096.png", "the-crow.png",
    "the-vibe.png", "ver-kitty-christmas.png", "witch-hat-atelier.png", "yuki.png",
    /* 1.3.2 ReaderBackdrop gallery: replaced by the smaller 22-image set of 1.3.3. */
    "rb-alchemical-scales.png", "rb-anglie-provincia.png", "rb-berserker-armor.png", "rb-castle-lake.png",
    "rb-castle-town.png", "rb-dark-flowers.png", "rb-death-woodcut.png", "rb-demon.png",
    "rb-dragon-engraving.png", "rb-durer-melencolia.png", "rb-durer-witch.png", "rb-engraving-dome.png",
    "rb-fish-skull-woman.png", "rb-forest-figure.png", "rb-fortified-city.png", "rb-gothic-vampire.png",
    "rb-hand-anatomy.png", "rb-hunter.png", "rb-knight-dragon.png", "rb-knight-engraving.png",
    "rb-lantern-woman.png", "rb-medieval-city.png", "rb-mermaid.png", "rb-octopus-book.png",
    "rb-old-books.png", "rb-owl.png", "rb-premonition.png", "rb-prison-arches.png",
    "rb-raven-snow.png", "rb-reader-card.png", "rb-reaper-tarot.png", "rb-roman-ruins.png",
    "rb-ship-waterfall.png", "rb-skull-anatomy.png", "rb-socrates.png", "rb-spine-anatomy.png",
    "rb-stag.png", "rb-tentacle-train.png", "rb-torso-anatomy.png", "rb-tree-city.png",
    "rb-witch-spires.png", "rb-wolves-moon.png", "rb-woman-sun.png",
    /* 1.3.3 22-image selection: replaced by the ReaderBackdrop home-page pack of 1.3.4. */
    "rb-castle-tower.png", "rb-cat-books.png", "rb-crow-books.png", "rb-dark-castle.png",
    "rb-death-tarot.png", "rb-durer-knight.png", "rb-hermit.png", "rb-knight-helmet.png",
    "rb-moon-tarot.png", "rb-raven.png", "rb-reader-tarot.png", "rb-skeleton-flowers.png",
    "rb-skeleton-rose.png", "rb-skull-border.png", "rb-skull-emblem.png", "rb-skull-paint.png",
    "rb-tower-tarot.png", "rb-tree-landscape.png", "rb-void-sovereign.png", "rb-warrior-army.png",
    "rb-warrior-demon.png", "rb-witch-moon.png",
};

static void remove_obsolete_wallpapers(void)
{
    static const char *const dirs[] = { REVIVE_WP, OWN_WP };
    for (int d = 0; d < 2; d++) {
        for (size_t i = 0; i < sizeof(OBSOLETE_WALLPAPERS) / sizeof(OBSOLETE_WALLPAPERS[0]); i++) {
            char path[512];
            snprintf(path, sizeof(path), "%s/%s", dirs[d], OBSOLETE_WALLPAPERS[i]);
            if (unlink(path) == 0)
                klog("old wallpaper removed: %s", path);
        }
    }
    K4Dir *d = k4_opendir(REVIVE_WP);
    if (!d)
        return;
    struct k4_dirent *de;
    while ((de = k4_readdir(d)) != NULL) {
        const char *n = de->d_name;
        if (strncmp(n, "zzz-", 4) != 0)
            continue;
        const char *p = n + 4;
        while (*p >= '0' && *p <= '9')
            p++;
        if (p == n + 4 || !is_image_name(p))
            continue;
        char path[512];
        snprintf(path, sizeof(path), "%s/%s", REVIVE_WP, n);
        if (unlink(path) == 0)
            klog("old wallpaper removed: %s", path);
    }
    k4_closedir(d);
}

static int scan_wallpaper_names(void)
{
    g_wp_n = 0;
    K4Dir *d = k4_opendir(g_wp_dir);
    if (!d) {
        klog("wallpaper folder %s: %s", g_wp_dir, strerror(errno));
        return 0;
    }
    char **names = NULL;
    int nn = 0, cap = 0;
    struct k4_dirent *de;
    while ((de = k4_readdir(d)) != NULL) {
        if (!is_image_name(de->d_name))
            continue;
        if (nn >= cap) {
            int nc = cap ? cap * 2 : 32;
            char **tmp = realloc(names, (size_t)nc * sizeof(char *));
            if (!tmp)
                break;
            names = tmp;
            cap = nc;
        }
        names[nn] = strdup(de->d_name);
        if (!names[nn])
            break;
        nn++;
    }
    k4_closedir(d);
    if (nn > 1)
        qsort(names, (size_t)nn, sizeof(char *), cmp_str);
    int count = 0;
    for (int i = 0; i < nn; i++) {
        if (count < MAX_WALLPAPERS)
            snprintf(g_wp_names[count++], sizeof(g_wp_names[0]), "%s", names[i]);
        free(names[i]);
    }
    free(names);
    g_wp_n = count;
    return count;
}

static int load_wallpaper_full(int idx)
{
    if (idx < 0 || idx >= g_wp_n)
        return 0;
    char full[512];
    snprintf(full, sizeof(full), "%s/%s", g_wp_dir, g_wp_names[idx]);
    int w = 0, h = 0, comp = 0;
    /* 4 channels: gray ink and the alpha plane of transparent PNG wallpapers. */
    unsigned char *img = stbi_load(full, &w, &h, &comp, 4);
    if (!img) {
        klog("wallpaper %s load failed: %s", g_wp_names[idx], stbi_failure_reason());
        g_wp_loaded = -1;
        g_wp_cur_trans = 0;
        return 0;
    }
    if (w != SCREEN_W || h != SCREEN_H) {
        klog("wallpaper %s skipped: %dx%d", g_wp_names[idx], w, h);
        stbi_image_free(img);
        g_wp_loaded = -1;
        g_wp_cur_trans = 0;
        return 0;
    }
    int trans = 0;
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        unsigned r = img[i * 4], g = img[i * 4 + 1], b = img[i * 4 + 2], a = img[i * 4 + 3];
        g_wp_cur[i] = (uint8_t)((299u * r + 587u * g + 114u * b + 500u) / 1000u);
        g_wp_cur_alpha[i] = (uint8_t)a;
        if (a < 250)
            trans = 1;
    }
    stbi_image_free(img);
    g_wp_cur_trans = trans;
    g_wp_loaded = idx;
    return 1;
}

static void load_wallpaper_for_action(const char *act)
{
    int idx = 0, tot = 0;
    if (sscanf(act, "wallpaper:%d/%d", &idx, &tot) != 2)
        return;
    if (idx < 1 || idx > g_wp_n)
        return;
    if (g_wp_loaded != idx - 1)
        load_wallpaper_full(idx - 1);
}

static int make_thumb(int idx)
{
    char full[512];
    snprintf(full, sizeof(full), "%s/%s", g_wp_dir, g_wp_names[idx]);
    int w = 0, h = 0, comp = 0;
    unsigned char *img = stbi_load(full, &w, &h, &comp, 4);
    if (!img || w <= 0 || h <= 0) {
        klog("wallpaper thumb %s failed: %s", g_wp_names[idx], stbi_failure_reason());
        if (img)
            stbi_image_free(img);
        return 0;
    }
    for (int y = 0; y < WP_THUMB_H; y++) {
        int sy = (y * h) / WP_THUMB_H;
        for (int x = 0; x < WP_THUMB_W; x++) {
            int sx = (x * w) / WP_THUMB_W;
            const unsigned char *p = img + ((size_t)sy * (size_t)w + (size_t)sx) * 4;
            unsigned lum = (299u * p[0] + 587u * p[1] + 114u * p[2] + 500u) / 1000u;
            unsigned a = p[3];
            /* Transparent paper is white on the thumbnail, like on the sleep screen. */
            g_wp_thumbs[idx][y * WP_THUMB_W + x] =
                (uint8_t)((lum * a + 255u * (255u - a) + 127u) / 255u);
        }
    }
    stbi_image_free(img);
    g_wp_has_thumb[idx] = 1;
    return 1;
}

int app_wallpapers_reload(const uint8_t **out, const uint8_t **thumbs, int max)
{
    int n = scan_wallpaper_names();
    memset(g_wp_has_thumb, 0, sizeof(g_wp_has_thumb));
    for (int i = 0; i < n && i < max; i++) {
        if (out)
            out[i] = g_wp_cur;
        if (thumbs)
            thumbs[i] = NULL;
    }
    for (int i = 0; i < n && i < max; i++) {
        if (make_thumb(i) && thumbs)
            thumbs[i] = g_wp_thumbs[i];
    }
    if (g_wp_loaded >= n)
        g_wp_loaded = -1;
    klog("wallpapers reloaded: %d in %s", n, g_wp_dir);
    return n > max ? max : n;
}

const uint8_t *app_wallpaper_alpha(int index)
{
    if (index < 0 || index >= g_wp_n || !g_wp_cur_trans || g_wp_loaded != index)
        return NULL;
    return g_wp_cur_alpha;
}

int app_wallpaper_list(char names[][64], int max)
{
    K4Dir *d = k4_opendir(OWN_FILES);
    if (!d)
        return 0;
    int n = 0;
    struct k4_dirent *de;
    while ((de = k4_readdir(d)) != NULL && n < max) {
        if (!is_image_name(de->d_name) || strlen(de->d_name) >= 64)
            continue;
        snprintf(names[n], 64, "%s", de->d_name);
        n++;
    }
    k4_closedir(d);
    if (n > 1)
        qsort(names, (size_t)n, 64, cmp_str);
    return n;
}

int app_wallpaper_find(const char *name)
{
    for (int i = 0; i < g_wp_n; i++)
        if (!strcmp(g_wp_names[i], name))
            return i;
    return -1;
}

int app_wallpaper_import(const char *name)
{
    if (!name || !name[0] || strchr(name, '/') || strstr(name, "..") || name[0] == '.')
        return 0;
    if (!is_image_name(name))
        return 0;
    char src[512], dst[512];
    snprintf(src, sizeof(src), "%s/%s", OWN_FILES, name);
    snprintf(dst, sizeof(dst), "%s/%s", g_wp_dir, name);
    FILE *in = fopen(src, "rb");
    if (!in)
        return 0;
    FILE *out = fopen(dst, "wb");
    if (!out) {
        fclose(in);
        return 0;
    }
    char buf[32768];
    size_t n;
    int ok = 1;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) {
            ok = 0;
            break;
        }
    }
    fclose(in);
    if (fclose(out) != 0)
        ok = 0;
    if (!ok)
        unlink(dst);
    return ok;
}

int app_wallpaper_delete(int index)
{
    if (index < 0 || index >= g_wp_n)
        return 0;
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", g_wp_dir, g_wp_names[index]);
    if (unlink(path) != 0)
        return 0;
    return 1;
}

/* ----------------------------------------------------------------- input --- */

static int g_in_fd[4] = {-1, -1, -1, -1};
static int g_in_n;
static int g_kbd_down;
static uint32_t g_kbd_down_ms;
static int g_kbd_hold_sent;
static int g_held_code;
static Key g_held_key;
static uint32_t g_held_since, g_held_last;

static int key_from_code(int code, Key *k)
{
    switch (code) {
    case 103: *k = KEY_UP; return 1;
    case 108: *k = KEY_DOWN; return 1;
    case 105: *k = KEY_LEFT; return 1;
    case 106: *k = KEY_RIGHT; return 1;
    case 194: case 28: *k = KEY_SELECT; return 1;
    case 158: *k = KEY_BACK; return 1;
    case 102: *k = KEY_HOME; return 1;
    case 139: *k = KEY_MENU; return 1;
    case 104: case 191: *k = KEY_PAGE_NEXT; return 1;
    case 193: case 109: *k = KEY_PAGE_PREV; return 1;
    case 29: *k = KEY_KEYBOARD; return 1;
    default: return 0;
    }
}

static void input_open(void)
{
    /* Keypad, five-way and volume keys; codes we do not know are ignored, so
     * opening the first four event devices also covers a swapped numbering. */
    for (int i = 0; i < 4; i++) {
        char dev[32];
        snprintf(dev, sizeof(dev), "/dev/input/event%d", i);
        int fd = open(dev, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd >= 0)
            g_in_fd[g_in_n++] = fd;
        else
            klog("open %s failed: %s", dev, strerror(errno));
    }
    if (g_in_n == 0)
        klog("no input device opened");
}

static void input_close(void)
{
    for (int i = 0; i < g_in_n; i++)
        if (g_in_fd[i] >= 0)
            close(g_in_fd[i]);
    g_in_n = 0;
}

/* Reads pending events; returns 1 when the app should redraw. */
static int input_read(void)
{
    int dirty = 0;
    for (int i = 0; i < g_in_n; i++) {
        struct input_event ev[32];
        for (;;) {
            ssize_t n = read(g_in_fd[i], ev, sizeof(ev));
            if (n <= 0)
                break;
            int cnt = (int)(n / (ssize_t)sizeof(ev[0]));
            for (int j = 0; j < cnt; j++) {
                if (ev[j].type != EV_KEY)
                    continue;
                int code = ev[j].code, val = ev[j].value;
                if (code == 29) {
                    if (val == 1) {
                        g_kbd_down = 1;
                        g_kbd_down_ms = mono_ms();
                        g_kbd_hold_sent = 0;
                        if (!g_sleeping) {
                            app_key(g_app, KEY_KEYBOARD);
                            drain_actions();
                            dirty = 1;
                        }
                    } else if (val == 0) {
                        g_kbd_down = 0;
                    }
                    continue;
                }
                if (val == 0) {
                    if (g_held_code == code)
                        g_held_code = 0;
                    continue;
                }
                if (val != 1)
                    continue;
                if (g_sleeping)
                    continue;
                Key k;
                if (key_from_code(code, &k)) {
                    app_key(g_app, k);
                    drain_actions();
                    dirty = 1;
                    if (k == KEY_UP || k == KEY_DOWN || k == KEY_LEFT || k == KEY_RIGHT ||
                        k == KEY_PAGE_PREV || k == KEY_PAGE_NEXT) {
                        g_held_code = code;
                        g_held_key = k;
                        g_held_since = g_held_last = mono_ms();
                    }
                }
            }
        }
    }
    if (g_sleeping || g_quit)
        return dirty;
    uint32_t now = mono_ms();
    if (g_kbd_down && !g_kbd_hold_sent && now - g_kbd_down_ms >= 700) {
        g_kbd_hold_sent = 1;
        app_key(g_app, KEY_KEYBOARD_HOLD);
        drain_actions();
        dirty = 1;
    }
    /* Held arrows and page buttons repeat after a short delay. */
    if (g_held_code && now - g_held_since >= 450 && now - g_held_last >= 130) {
        g_held_last = now;
        app_key(g_app, g_held_key);
        drain_actions();
        dirty = 1;
    }
    return dirty;
}

/* ----------------------------------------------------------- wifi UI ----- */

static int run_argv(char *const argv[])
{
    pid_t pid = fork();
    if (pid < 0)
        return -1;
    if (pid == 0) {
        int dn = open("/dev/null", O_WRONLY);
        if (dn >= 0) {
            dup2(dn, 1);
            dup2(dn, 2);
            if (dn > 2)
                close(dn);
        }
        execv(argv[0], argv);
        _exit(127);
    }
    int st = 0;
    while (waitpid(pid, &st, 0) < 0 && errno == EINTR)
        ;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

static int read_cmd_all(const char *cmd, char *out, size_t n)
{
    out[0] = '\0';
    FILE *f = popen(cmd, "r");
    if (!f)
        return 0;
    size_t len = fread(out, 1, n - 1, f);
    out[len] = '\0';
    pclose(f);
    return (int)len;
}

typedef struct {
    char essid[96];
    int secured;
    int known;
    int signal;
    int supported;
} WifiNet;

static WifiNet g_wnets[32];
static int g_wnets_n;
static char g_wifi_cur[96];

/* Saved network: SSID on the first line, password on the second line, in
 * /mnt/us/k4ui/wifi.txt on the Kindle. Nothing is written in the program. */
static void wifi_creds_load(void)
{
    g_wifi_saved_ssid[0] = '\0';
    g_wifi_saved_pw[0] = '\0';
    FILE *f = fopen(WIFI_CREDS, "rb");
    if (!f)
        return;
    char line[160];
    if (fgets(line, sizeof(line), f)) {
        size_t l = strlen(line);
        while (l > 0 && (line[l - 1] == '\n' || line[l - 1] == '\r'))
            line[--l] = '\0';
        snprintf(g_wifi_saved_ssid, sizeof(g_wifi_saved_ssid), "%s", line);
    }
    if (fgets(line, sizeof(line), f)) {
        size_t l = strlen(line);
        while (l > 0 && (line[l - 1] == '\n' || line[l - 1] == '\r'))
            line[--l] = '\0';
        snprintf(g_wifi_saved_pw, sizeof(g_wifi_saved_pw), "%s", line);
    }
    fclose(f);
    klog("wifi saved network: %s (password=%s)", g_wifi_saved_ssid[0] ? g_wifi_saved_ssid : "none",
         g_wifi_saved_pw[0] ? "yes" : "no");
}

static void wifi_creds_save(const char *essid, const char *pw)
{
    mkdir_p(OWN_DIR);
    char tmp[128];
    snprintf(tmp, sizeof(tmp), "%s.tmp", WIFI_CREDS);
    FILE *f = fopen(tmp, "wb");
    if (!f) {
        klog("wifi creds save failed: %s", strerror(errno));
        return;
    }
    fprintf(f, "%s\n%s\n", essid, pw ? pw : "");
    fflush(f);
    fsync(fileno(f));
    fclose(f);
    if (rename(tmp, WIFI_CREDS) < 0) {
        klog("wifi creds rename failed: %s", strerror(errno));
        unlink(tmp);
        return;
    }
    snprintf(g_wifi_saved_ssid, sizeof(g_wifi_saved_ssid), "%s", essid);
    snprintf(g_wifi_saved_pw, sizeof(g_wifi_saved_pw), "%s", pw ? pw : "");
    klog("wifi creds saved for %s", essid);
}

static void wifi_trim(char *s)
{
    char *p = s;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
        p++;
    if (p != s)
        memmove(s, p, strlen(p) + 1);
    size_t l = strlen(s);
    while (l > 0 && (s[l - 1] == ' ' || s[l - 1] == '\t' || s[l - 1] == '\r' || s[l - 1] == '\n'))
        s[--l] = '\0';
}

static void wifi_unquote(char *s, size_t n)
{
    if (s[0] != '"') {
        return;
    }
    size_t l = strlen(s);
    if (l > 0 && s[l - 1] == '"')
        s[--l] = '\0';
    char *r = s, *w = s;
    r++;
    while (*r) {
        if (*r == '\\' && r[1])
            r++;
        if ((size_t)(w - s) < n - 1)
            *w++ = *r;
        r++;
    }
    *w = '\0';
}

static void wifi_flush_net(WifiNet *cur)
{
    if (!cur->essid[0] || !cur->supported || g_wnets_n >= (int)(sizeof(g_wnets) / sizeof(g_wnets[0])))
        return;
    for (int i = 0; i < g_wnets_n; i++)
        if (!strcmp(g_wnets[i].essid, cur->essid))
            return;
    if (cur->signal < 1)
        cur->signal = 1;
    if (cur->signal > 4)
        cur->signal = 4;
    g_wnets[g_wnets_n++] = *cur;
}

static void wifi_parse_scan(const char *txt)
{
    g_wnets_n = 0;
    WifiNet cur;
    memset(&cur, 0, sizeof(cur));
    cur.signal = 3;
    cur.supported = 1;
    const char *p = txt;
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t len = e ? (size_t)(e - p) : strlen(p);
        char line[256];
        if (len >= sizeof(line))
            len = sizeof(line) - 1;
        memcpy(line, p, len);
        line[len] = '\0';
        p = e ? e + 1 : p + len;
        wifi_trim(line);
        if (!strncmp(line, "Hash Index", 10)) {
            wifi_flush_net(&cur);
            memset(&cur, 0, sizeof(cur));
            cur.signal = 3;
            cur.supported = 1;
            continue;
        }
        char *eq = strchr(line, '=');
        if (!eq)
            continue;
        *eq = '\0';
        char key[40], val[160];
        snprintf(key, sizeof(key), "%s", line);
        snprintf(val, sizeof(val), "%s", eq + 1);
        wifi_trim(key);
        wifi_trim(val);
        char rawval[160];
        snprintf(rawval, sizeof(rawval), "%s", val);
        wifi_unquote(val, sizeof(val));
        if (!strcmp(key, "essid"))
            snprintf(cur.essid, sizeof(cur.essid), "%s", val);
        else if (!strcmp(key, "secured"))
            cur.secured = !strcasecmp(val, "yes");
        else if (!strcmp(key, "known"))
            cur.known = !strcasecmp(val, "yes");
        else if (!strcmp(key, "supported"))
            cur.supported = strcasecmp(val, "no") != 0;
        else if (!strcmp(key, "signal")) {
            int sig = 3;
            const char *d = rawval;
            while (*d && (*d < '0' || *d > '9'))
                d++;
            if (*d)
                sig = atoi(d);
            else if (!strcasecmp(val, "high"))
                sig = 4;
            else if (!strcasecmp(val, "medium"))
                sig = 3;
            else if (!strcasecmp(val, "low"))
                sig = 2;
            cur.signal = sig;
        }
    }
    wifi_flush_net(&cur);
}

static void wifi_read_current(void)
{
    g_wifi_cur[0] = '\0';
    char st[32];
    lipc_str("com.lab126.wifid", "cmState", st, sizeof(st));
    if (strcasecmp(st, "CONNECTED"))
        return;
    static char buf[8192];
    read_cmd_all("/usr/bin/lipc-hash-prop -n com.lab126.wifid currentEssid 2>/dev/null", buf, sizeof(buf));
    const char *p = buf;
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t len = e ? (size_t)(e - p) : strlen(p);
        char line[256];
        if (len >= sizeof(line))
            len = sizeof(line) - 1;
        memcpy(line, p, len);
        line[len] = '\0';
        p = e ? e + 1 : p + len;
        wifi_trim(line);
        char *eq = strchr(line, '=');
        if (!eq)
            continue;
        *eq = '\0';
        wifi_trim(line);
        char val[160];
        snprintf(val, sizeof(val), "%s", eq + 1);
        wifi_trim(val);
        wifi_unquote(val, sizeof(val));
        if (!strcmp(line, "essid") && val[0]) {
            snprintf(g_wifi_cur, sizeof(g_wifi_cur), "%s", val);
            break;
        }
    }
}

static int wifi_wait_connected(int secs)
{
    char last[32] = "";
    for (int i = 0; i < secs * 4; i++) {
        char st[32];
        lipc_str("com.lab126.wifid", "cmState", st, sizeof(st));
        if (strcasecmp(st, last)) {
            snprintf(last, sizeof(last), "%s", st);
            klog("wifi cmState: %s", last);
        }
        if (!strcasecmp(st, "CONNECTED"))
            return 1;
        usleep(250000);
    }
    return 0;
}

static int wifi_scan_networks(void)
{
    char *argv_on[] = {"/usr/bin/lipc-set-prop", "-i", "com.lab126.cmd", "wirelessEnable", "1", NULL};
    run_argv(argv_on);
    /* A radio just switched on needs a few seconds before it answers. */
    for (int i = 0; i < 24; i++) {
        char st[32];
        lipc_str("com.lab126.wifid", "cmState", st, sizeof(st));
        if (st[0] && strcasecmp(st, "NA"))
            break;
        usleep(250000);
    }
    /* The scan starts a moment after the request (until then scanState is
     * still idle from the previous scan): wait to see "scanning", then its end. */
    uint32_t start = mono_ms(), last_trig = 0;
    int saw_scanning = 0;
    for (;;) {
        uint32_t now = mono_ms();
        if (last_trig == 0 || now - last_trig >= 4000) {
            char *argv_scan[] = {"/usr/bin/lipc-set-prop", "-s", "com.lab126.wifid", "scan", "", NULL};
            int rc = run_argv(argv_scan);
            klog("wifi scan trigger rc=%d", rc);
            last_trig = now;
        }
        usleep(400000);
        char st[32];
        lipc_str("com.lab126.wifid", "scanState", st, sizeof(st));
        int scanning = !strcasecmp(st, "scanning");
        if (scanning)
            saw_scanning = 1;
        if (saw_scanning && !scanning)
            break;
        now = mono_ms();
        if (!saw_scanning && now - start >= 6000)
            break;
        if (now - start >= 15000)
            break;
    }
    usleep(500000);
    static char buf[32768];
    read_cmd_all("/usr/bin/lipc-hash-prop -n com.lab126.wifid scanList 2>/dev/null", buf, sizeof(buf));
    wifi_parse_scan(buf);
    char st[32];
    lipc_str("com.lab126.wifid", "scanState", st, sizeof(st));
    klog("wifi scan: %d networks (scanState=%s saw=%d)", g_wnets_n, st, saw_scanning);
    return g_wnets_n;
}

static void wifi_delete_profile(const char *essid)
{
    char *argv[] = {"/usr/bin/lipc-set-prop", "-s", "com.lab126.wifid", "deleteProfile", (char *)essid, NULL};
    int rc = run_argv(argv);
    klog("deleteProfile %s rc=%d", essid, rc);
}

static void wifi_escape(const char *in, char *out, size_t n)
{
    size_t o = 0;
    for (const char *p = in; *p && o + 2 < n; p++) {
        if (*p == '\\' || *p == '"')
            out[o++] = '\\';
        out[o++] = *p;
    }
    out[o] = '\0';
}

static int wifi_create_profile(const char *essid, const char *psk)
{
    char e[192], p[192], prof[600];
    wifi_escape(essid, e, sizeof(e));
    if (psk && psk[0]) {
        wifi_escape(psk, p, sizeof(p));
        snprintf(prof, sizeof(prof),
                 "{ essid = \"%s\", secured = \"yes\", psk = \"%s\", store_nw_user_pref = (0) }\n", e, p);
    } else {
        snprintf(prof, sizeof(prof), "{ essid = \"%s\", secured = \"no\" }\n", e);
    }
    int fd[2];
    if (pipe(fd) < 0)
        return -1;
    pid_t pid = fork();
    if (pid < 0) {
        close(fd[0]);
        close(fd[1]);
        return -1;
    }
    if (pid == 0) {
        dup2(fd[0], 0);
        close(fd[0]);
        close(fd[1]);
        int dn = open("/dev/null", O_WRONLY);
        if (dn >= 0) {
            dup2(dn, 1);
            dup2(dn, 2);
            if (dn > 2)
                close(dn);
        }
        execl("/usr/bin/lipc-hash-prop", "lipc-hash-prop", "com.lab126.wifid", "createProfile", (char *)NULL);
        _exit(127);
    }
    close(fd[0]);
    ssize_t wr = write(fd[1], prof, strlen(prof));
    (void)wr;
    close(fd[1]);
    int st = 0;
    while (waitpid(pid, &st, 0) < 0 && errno == EINTR)
        ;
    int rc = WIFEXITED(st) ? WEXITSTATUS(st) : -1;
    klog("createProfile %s rc=%d", essid, rc);
    return rc;
}

static int wifi_do_connect(const char *essid, const char *psk)
{
    /* The radio must be on before the profile is sent. */
    char *argv_on[] = {"/usr/bin/lipc-set-prop", "-i", "com.lab126.cmd", "wirelessEnable", "1", NULL};
    int rcon = run_argv_to(argv_on, 5000);
    klog("wifi enable rc=%d", rcon);
    const char *pass = NULL;
    if (psk && psk[0]) {
        pass = psk;
        wifi_creds_save(essid, psk); /* kept on the Kindle for the next starts */
    } else if (g_wifi_saved_ssid[0] && !strcmp(g_wifi_saved_ssid, essid) && g_wifi_saved_pw[0]) {
        pass = g_wifi_saved_pw;
    }
    if (pass) {
        wifi_delete_profile(essid);
        int crc = wifi_create_profile(essid, pass);
        if (crc != 0)
            klog("createProfile failed for %s (rc=%d)", essid, crc);
    }
    char *argv[] = {"/usr/bin/lipc-set-prop", "-s", "com.lab126.wifid", "cmConnect", (char *)essid, NULL};
    int rc = run_argv_to(argv, 10000);
    klog("cmConnect %s rc=%d", essid, rc);
    int ok = wifi_wait_connected(45);
    if (ok) {
        snprintf(g_wifi_cur, sizeof(g_wifi_cur), "%s", essid);
        klog("wifi connected: %s", essid);
        g_status_refresh_due = 1;
    } else {
        char st[32];
        lipc_str("com.lab126.wifid", "cmState", st, sizeof(st));
        klog("wifi connect failed: %s state=%s", essid, st);
        if (pass)
            wifi_delete_profile(essid); /* a wrong password must not stay in wifid; ours is kept in wifi.txt */
    }
    return ok;
}

static void wifi_draw_header(const char *title, const char *right)
{
    Gfx *g = g_gfx;
    gfx_clear(g, 245);
    gfx_fill(g, 0, 0, SCREEN_W, 64, 25);
    gfx_text(g, F_BOLD, 26, 20, 43, 255, title);
    if (right && right[0]) {
        int w = gfx_text_w(g, F_REG, 16, right);
        gfx_text_ellipsis(g, F_REG, 16, SCREEN_W - 20 - w, 40, w, 220, right);
    }
}

static void wifi_draw_list(int sel, int top, const char *msg)
{
    Gfx *g = g_gfx;
    wifi_draw_header("Wi-Fi", g_wifi_cur[0] ? g_wifi_cur : "");
    if (msg && msg[0]) {
        gfx_text_ellipsis(g, F_BOLD, 18, 24, 100, SCREEN_W - 48, 30, msg);
    } else if (g_wifi_cur[0]) {
        char line[128];
        snprintf(line, sizeof(line), "Connect\xC3\xA9 : %s", g_wifi_cur);
        gfx_text_ellipsis(g, F_BOLD, 18, 24, 100, SCREEN_W - 48, 30, line);
    } else {
        gfx_text(g, F_REG, 18, 24, 100, 90, "Choisis un r\xC3\xA9seau \xC3\xA0 connecter");
    }
    int rows = 9;
    int y0 = 124, rh = 60;
    if (g_wnets_n == 0) {
        gfx_text(g, F_BOLD, 22, 40, 300, 60, "Aucun r\xC3\xA9seau trouv\xC3\xA9");
        gfx_text(g, F_REG, 18, 40, 340, 90, "Menu : relancer la recherche");
    }
    for (int r = 0; r < rows; r++) {
        int i = top + r;
        if (i >= g_wnets_n)
            break;
        int y = y0 + r * rh;
        int on = i == sel;
        uint8_t fg = on ? 255 : 25;
        uint8_t dim = on ? 190 : 105;
        if (on)
            gfx_fill(g, 0, y, SCREEN_W, rh - 2, 25);
        /* 4 signal bars. */
        int lvl = g_wnets[i].signal;
        if (lvl < 1)
            lvl = 1;
        if (lvl > 4)
            lvl = 4;
        for (int b = 0; b < 4; b++) {
            int bh = 5 + b * 4;
            int bx = 22 + b * 8;
            gfx_fill(g, bx, y + 42 - bh, 5, bh, b < lvl ? fg : dim);
        }
        gfx_text_ellipsis(g, F_BOLD, 21, 68, y + 39, 330, fg, g_wnets[i].essid);
        const char *tag;
        if (g_wifi_cur[0] && !strcmp(g_wnets[i].essid, g_wifi_cur))
            tag = "connect\xC3\xA9";
        else if (g_wnets[i].known)
            tag = "enregistr\xC3\xA9";
        else if (g_wnets[i].secured)
            tag = "s\xC3\xA9" "curis\xC3\xA9";
        else
            tag = "ouvert";
        int tw = gfx_text_w(g, F_REG, 16, tag);
        gfx_text(g, F_REG, 16, SCREEN_W - 20 - tw, y + 37, on ? fg : (g_wnets[i].known || (g_wifi_cur[0] && !strcmp(g_wnets[i].essid, g_wifi_cur)) ? 30 : 100), tag);
    }
    gfx_fill(g, 0, 700, SCREEN_W, 100, 228);
    gfx_fill(g, 0, 700, SCREEN_W, 2, 150);
    gfx_text(g, F_REG, 16, 20, 732, 40, "Haut/Bas : choisir   Select : connecter");
    gfx_text(g, F_REG, 16, 20, 760, 40, "Menu : relancer le scan   Retour : fermer");
    gfx_text(g, F_REG, 14, 20, 786, 110, "Windows / WPA : mot de passe au clavier");
}

static void ov_kb_char(int page, int row, int col, int shift, char *out, size_t n)
{
    static const char *const L[4] = {"1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm,.-"};
    static const char *const S[4] = {"1234567890", "!@#$%&*()/", ":;\"?+=_'.\\", "[]{}<>~^|`"};
    const char *const *rows = page ? S : L;
    char c = ' ';
    if (row >= 0 && row < 4 && col >= 0 && col < 10)
        c = rows[row][col];
    if (!page && shift && c >= 'a' && c <= 'z')
        c = (char)(c - 'a' + 'A');
    if (n > 0) {
        out[0] = c;
        out[1 < (int)n ? 1 : 0] = '\0';
    }
}

static void wifi_draw_password(const char *essid, const char *pw, const char *msg,
                               int kb_row, int kb_col, int kb_page, int kb_shift)
{
    Gfx *g = g_gfx;
    wifi_draw_header("Mot de passe Wi-Fi", "");
    gfx_text_ellipsis(g, F_BOLD, 21, 24, 92, SCREEN_W - 48, 25, essid);
    gfx_frame(g, 24, 112, SCREEN_W - 48, 62, 2, 25);
    /* The password is shown in clear so it can be checked before connecting. */
    char shown[100];
    size_t l = strlen(pw);
    if (l > 48)
        l = 48;
    snprintf(shown, sizeof(shown), "%.*s_", (int)l, pw);
    if (pw[0])
        gfx_text_ellipsis(g, F_BOLD, 22, 40, 152, SCREEN_W - 80, 20, shown);
    else
        gfx_text(g, F_REG, 20, 40, 150, 130, "Tape le mot de passe");
    if (msg && msg[0])
        gfx_text_ellipsis(g, F_BOLD, 17, 24, 190, SCREEN_W - 48, 30, msg);
    const int x0 = 12, y0 = 222, kw = 54, kh = 42, gap = 4, step = 58;
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 10; c++) {
            char ch[4];
            ov_kb_char(kb_page, r, c, kb_shift, ch, sizeof(ch));
            if (ch[0] == ' ')
                ch[0] = '_';
            int x = x0 + c * step, y = y0 + r * (kh + gap);
            int on = (kb_row == r && kb_col == c);
            if (on)
                gfx_fill(g, x, y, kw, kh, 25);
            else
                gfx_frame(g, x, y, kw, kh, 1, 150);
            int tw = gfx_text_w(g, F_BOLD, 21, ch);
            gfx_text(g, F_BOLD, 21, x + (kw - tw) / 2, y + 29, on ? 255 : 25, ch);
        }
    }
    int by = y0 + 4 * (kh + gap) + 6;
    const char *labels[5];
    labels[0] = kb_shift ? "MAJ" : "maj";
    labels[1] = kb_page ? "abc" : "?123";
    labels[2] = "Espace";
    labels[3] = "Eff.";
    labels[4] = "OK";
    const int bx[5] = {12, 104, 196, 426, 508};
    const int bw[5] = {86, 86, 224, 76, 80};
    for (int c = 0; c < 5; c++) {
        int on = (kb_row == 4 && kb_col == c);
        if (on)
            gfx_fill(g, bx[c], by, bw[c], 46, 25);
        else
            gfx_frame(g, bx[c], by, bw[c], 46, 1, 150);
        int tw = gfx_text_w(g, F_BOLD, 19, labels[c]);
        gfx_text(g, F_BOLD, 19, bx[c] + (bw[c] - tw) / 2, by + 30, on ? 255 : 25, labels[c]);
    }
    gfx_text(g, F_REG, 17, 24, 494, 50, "Fleches : choisir une touche");
    gfx_text(g, F_REG, 17, 24, 520, 50, "Select : taper    Menu : connecter");
    gfx_text(g, F_REG, 17, 24, 546, 50, "Retour : effacer puis annuler");
    gfx_fill(g, 0, 700, SCREEN_W, 100, 228);
    gfx_fill(g, 0, 700, SCREEN_W, 2, 150);
    gfx_text(g, F_REG, 15, 20, 738, 45, "Le mot de passe est affich\xC3\xA9 en clair.");
}

static void wifi_draw_wait(const char *title, const char *line)
{
    Gfx *g = g_gfx;
    gfx_clear(g, 245);
    gfx_text(g, F_BOLD, 30, 40, 340, 25, title);
    gfx_text_ellipsis(g, F_REG, 21, 40, 390, SCREEN_W - 80, 60, line);
}

static int ov_map_code(int code)
{
    switch (code) {
    case 103: return 1001;
    case 108: return 1002;
    case 105: return 1003;
    case 106: return 1004;
    case 194: case 28: return 1005;
    case 158: return 1006;
    case 139: return 1007;
    default: return 0;
    }
}

static int ov_char(int code, int shift, char *out)
{
    static const char *rows[] = {"1234567890-=", "qwertyuiop[]", "asdfghjkl;'", "zxcvbnm,./"};
    static const int starts[] = {2, 16, 30, 44};
    static const int ends[] = {13, 27, 41, 53};
    if (code == 57) {
        *out = ' ';
        return 1;
    }
    if (code == 43) {
        *out = '\\';
        return 1;
    }
    for (int r = 0; r < 4; r++) {
        if (code >= starts[r] && code <= ends[r]) {
            char c = rows[r][code - starts[r]];
            if (shift && c >= 'a' && c <= 'z')
                c = (char)(c - 'a' + 'A');
            *out = c;
            return 1;
        }
    }
    return 0;
}

/* Reads one raw key event for the overlay. Returns 0 on timeout. */
static int ov_next_event(int timeout_ms, int *code, int *val)
{
    struct pollfd pf[4];
    int npf = 0;
    for (int i = 0; i < g_in_n; i++) {
        pf[npf].fd = g_in_fd[i];
        pf[npf].events = POLLIN;
        pf[npf].revents = 0;
        npf++;
    }
    int pr = poll(pf, (nfds_t)npf, timeout_ms);
    if (pr <= 0)
        return 0;
    for (int i = 0; i < g_in_n; i++) {
        if (!(pf[i].revents & POLLIN))
            continue;
        struct input_event ev[16];
        ssize_t n = read(g_in_fd[i], ev, sizeof(ev));
        if (n <= 0)
            continue;
        int cnt = (int)(n / (ssize_t)sizeof(ev[0]));
        for (int j = 0; j < cnt; j++) {
            if (ev[j].type != EV_KEY)
                continue;
            *code = ev[j].code;
            *val = ev[j].value;
            return 1;
        }
    }
    return 0;
}

static void wifi_manager(void)
{
    if (!g_gfx)
        return;
    gfx_clear(g_gfx, 245);
    wifi_draw_wait("Wi-Fi", "Recherche des r\xC3\xA9seaux\xE2\x80\xA6");
    fb_present(gfx_pixels(g_gfx), 1);
    wifi_scan_networks();
    wifi_read_current();
    wifi_creds_load();
    int sel = 0, top = 0, dirty = 1;
    int state = 0; /* 0 list, 1 password */
    int shift = 0;
    int kb_row = 1, kb_col = 0, kb_page = 0, kb_shift = 0;
    char pw[80] = "", msg[128] = "", perr[128] = "";
    char essid[96] = "";
    int done = 0;
    while (!done) {
        if (g_sig_hup || g_sig_term || g_sig_sleep || g_sig_wake)
            break;
        if (dirty) {
            if (state == 0)
                wifi_draw_list(sel, top, msg);
            else
                wifi_draw_password(essid, pw, perr, kb_row, kb_col, kb_page, kb_shift);
            fb_present(gfx_pixels(g_gfx), 0);
            dirty = 0;
        }
        int code = 0, val = 0;
        if (!ov_next_event(250, &code, &val))
            continue;
        if (val != 1)
            continue;
        if (state == 1) {
            int k = ov_map_code(code);
            int submit = 0;
            if (code == 42 || code == 54) {
                shift = !shift;
                dirty = 1;
            } else if (k == 1001 || k == 1002 || k == 1003 || k == 1004) {
                int len = kb_row == 4 ? 5 : 10;
                if (k == 1001)
                    kb_row = kb_row == 0 ? 4 : kb_row - 1;
                else if (k == 1002)
                    kb_row = kb_row == 4 ? 0 : kb_row + 1;
                else if (k == 1003)
                    kb_col = kb_col == 0 ? len - 1 : kb_col - 1;
                else
                    kb_col = kb_col + 1 >= len ? 0 : kb_col + 1;
                int nlen = kb_row == 4 ? 5 : 10;
                if (kb_col >= nlen)
                    kb_col = nlen - 1;
                dirty = 1;
            } else if (k == 1006) { /* Back: erase one character, then leave */
                size_t l = strlen(pw);
                if (l > 0) {
                    pw[l - 1] = '\0';
                    perr[0] = '\0';
                } else {
                    state = 0;
                    perr[0] = '\0';
                }
                dirty = 1;
            } else if (code == 14) { /* physical Backspace */
                size_t l = strlen(pw);
                if (l > 0) {
                    pw[l - 1] = '\0';
                    perr[0] = '\0';
                    dirty = 1;
                }
            } else if (code == 104 || code == 191) { /* Page Next: space */
                size_t l = strlen(pw);
                if (l + 1 < sizeof(pw)) {
                    pw[l] = ' ';
                    pw[l + 1] = '\0';
                    perr[0] = '\0';
                    dirty = 1;
                }
            } else if (code == 193 || code == 109) { /* Page Prev: erase */
                size_t l = strlen(pw);
                if (l > 0) {
                    pw[l - 1] = '\0';
                    perr[0] = '\0';
                    dirty = 1;
                }
            } else if (code == 139) { /* Menu: connect */
                submit = 1;
            } else if (k == 1005) { /* Select on the on-screen keyboard */
                if (kb_row < 4) {
                    char ch[4];
                    ov_kb_char(kb_page, kb_row, kb_col, kb_shift, ch, sizeof(ch));
                    size_t l = strlen(pw);
                    if (l + 1 < sizeof(pw)) {
                        pw[l] = ch[0];
                        pw[l + 1] = '\0';
                        if (!kb_page && kb_shift && ch[0] >= 'A' && ch[0] <= 'Z')
                            kb_shift = 0;
                        perr[0] = '\0';
                        dirty = 1;
                    }
                } else if (kb_col == 0) {
                    kb_shift = !kb_shift;
                    dirty = 1;
                } else if (kb_col == 1) {
                    kb_page = !kb_page;
                    dirty = 1;
                } else if (kb_col == 2) {
                    size_t l = strlen(pw);
                    if (l + 1 < sizeof(pw)) {
                        pw[l] = ' ';
                        pw[l + 1] = '\0';
                        perr[0] = '\0';
                        dirty = 1;
                    }
                } else if (kb_col == 3) {
                    size_t l = strlen(pw);
                    if (l > 0) {
                        pw[l - 1] = '\0';
                        perr[0] = '\0';
                        dirty = 1;
                    }
                } else {
                    submit = 1;
                }
            } else {
                char c;
                if (ov_char(code, shift, &c) && strlen(pw) + 1 < sizeof(pw)) {
                    size_t l = strlen(pw);
                    pw[l] = c;
                    pw[l + 1] = '\0';
                    perr[0] = '\0';
                    dirty = 1;
                }
            }
            if (submit) {
                if (!pw[0]) {
                    snprintf(perr, sizeof(perr), "Entre le mot de passe.");
                    dirty = 1;
                    continue;
                }
                wifi_draw_wait("Connexion\xE2\x80\xA6", essid);
                fb_present(gfx_pixels(g_gfx), 0);
                if (wifi_do_connect(essid, pw)) {
                    done = 1;
                } else {
                    snprintf(perr, sizeof(perr), "Connexion impossible. V\xC3\xA9rifie le mot de passe.");
                    dirty = 1;
                }
            }
            continue;
        }
        int k = ov_map_code(code);
        if (k == 1001) {
            if (sel > 0)
                sel--;
            if (sel < top)
                top = sel;
            dirty = 1;
        } else if (k == 1002) {
            if (sel + 1 < g_wnets_n)
                sel++;
            if (sel >= top + 9)
                top = sel - 8;
            dirty = 1;
        } else if (k == 1006) {
            done = 1;
        } else if (k == 1007) {
            wifi_draw_wait("Wi-Fi", "Recherche des r\xC3\xA9seaux\xE2\x80\xA6");
            fb_present(gfx_pixels(g_gfx), 0);
            wifi_scan_networks();
            wifi_read_current();
            msg[0] = '\0';
            if (sel >= g_wnets_n)
                sel = g_wnets_n > 0 ? g_wnets_n - 1 : 0;
            if (top > sel)
                top = sel;
            dirty = 1;
        } else if (k == 1005) {
            if (g_wnets_n == 0)
                continue;
            WifiNet *n = &g_wnets[sel];
            if (n->secured && !n->known) {
                snprintf(essid, sizeof(essid), "%s", n->essid);
                if (g_wifi_saved_ssid[0] && !strcmp(g_wifi_saved_ssid, essid))
                    snprintf(pw, sizeof(pw), "%s", g_wifi_saved_pw);
                else
                    pw[0] = '\0';
                shift = 0;
                kb_row = 1;
                kb_col = 0;
                kb_page = 0;
                kb_shift = 0;
                perr[0] = '\0';
                state = 1;
                dirty = 1;
                continue;
            }
            wifi_draw_wait("Connexion\xE2\x80\xA6", n->essid);
            fb_present(gfx_pixels(g_gfx), 0);
            if (wifi_do_connect(n->essid, NULL)) {
                done = 1;
            } else {
                snprintf(msg, sizeof(msg), "Connexion impossible \xC3\xA0 %s", n->essid);
                dirty = 1;
            }
        }
    }
    g_force_full = 1;
}

static void wifi_auto_child(void);

/* After a request hung until its deadline (or when the clock sync child is
 * still waiting for its reply), the Wi-Fi link is probably stuck: toggling the
 * radio makes wifid connect again, which brings the link back in seconds. */
static void wifi_kick_maybe(void)
{
    if (g_wifi_conn_pid > 0 || g_wifi_kick_n >= 3)
        return;
    uint32_t ms = mono_ms();
    int need = g_wifi_kick;
    if (!need && g_clksync_pid > 0 && g_clksync_ms && ms - g_clksync_ms > 25000u) {
        need = 1;
        g_clksync_ms = ms;
    }
    if (!need)
        return;
    if (g_wifi_kick_ms && ms - g_wifi_kick_ms < 60000u)
        return;
    g_wifi_kick = 0;
    g_wifi_kick_ms = ms;
    if (!g_wifi_saved_ssid[0])
        return;
    g_wifi_kick_n++;
    klog("wifi kick %d: network stalled, the radio restarts", g_wifi_kick_n);
    pid_t pid = fork();
    if (pid == 0) {
        int dn = open("/dev/null", O_RDWR);
        if (dn >= 0) {
            dup2(dn, 0);
            dup2(dn, 1);
            dup2(dn, 2);
            if (dn > 2)
                close(dn);
        }
        signal(SIGALRM, SIG_DFL);
        char *off[] = {"/usr/bin/lipc-set-prop", "-i", "com.lab126.cmd", "wirelessEnable", "0", NULL};
        run_argv(off);
        sleep(2);
        wifi_auto_child();
        _exit(0);
    }
    if (pid > 0) {
        g_wifi_conn_pid = pid;
        g_wifi_conn_last_ms = ms;
    }
}

/* Reconnects to the saved network in the background (child process) so the
 * clock, weather and online library work after a restart without blocking keys. */
static void wifi_auto_child(void)
{
    char st[32] = "";
    lipc_str("com.lab126.wifid", "cmState", st, sizeof(st));
    if (!strcasecmp(st, "CONNECTED")) {
        klog("wifi auto: already connected");
        return;
    }
    klog("wifi auto: connecting to %s", g_wifi_saved_ssid);
    char *argv_on[] = {"/usr/bin/lipc-set-prop", "-i", "com.lab126.cmd", "wirelessEnable", "1", NULL};
    run_argv(argv_on);
    wifi_delete_profile(g_wifi_saved_ssid);
    wifi_create_profile(g_wifi_saved_ssid, g_wifi_saved_pw);
    char *argv[] = {"/usr/bin/lipc-set-prop", "-s", "com.lab126.wifid", "cmConnect", g_wifi_saved_ssid, NULL};
    int rc = run_argv(argv);
    klog("wifi auto: cmConnect rc=%d", rc);
    if (wifi_wait_connected(40))
        klog("wifi auto: connected to %s", g_wifi_saved_ssid);
    else
        klog("wifi auto: failed");
}

static void wifi_maybe_reconnect(void)
{
    if (g_wifi_conn_pid > 0) {
        int st = 0;
        if (waitpid(g_wifi_conn_pid, &st, WNOHANG) == g_wifi_conn_pid) {
            g_wifi_conn_pid = 0;
            g_clock_need_sync = 1;
            g_clock_tries = 0;
            g_last_status = 0;
            g_status_refresh_due = 1;
        }
        return;
    }
    if (!g_wifi_saved_ssid[0] || g_wifi_connected)
        return;
    uint32_t ms = mono_ms();
    if (g_wifi_conn_last_ms && ms - g_wifi_conn_last_ms < 45000u)
        return;
    if (lipc_int("com.lab126.cmd", "wirelessEnable") == 0) {
        g_wifi_conn_last_ms = ms; /* radio off: check again later */
        return;
    }
    g_wifi_conn_last_ms = ms;
    pid_t pid = fork();
    if (pid == 0) {
        int dn = open("/dev/null", O_RDWR);
        if (dn >= 0) {
            dup2(dn, 0);
            dup2(dn, 1);
            dup2(dn, 2);
            if (dn > 2)
                close(dn);
        }
        wifi_auto_child();
        _exit(0);
    }
    if (pid > 0)
        g_wifi_conn_pid = pid;
}

/* Displays a MOBI/AZW3 comic page by page with the built-in viewer. */
int app_open_comic(const char *file, int start_page, int *page_out, int *pages_out, int *seconds_out)
{
    if (page_out)
        *page_out = 0;
    if (pages_out)
        *pages_out = 0;
    if (seconds_out)
        *seconds_out = 0;
    if (!g_gfx || !file)
        return 0;
    static const char *const COMIC_EXTS[] = {"azw3", "azw", "mobi"};
    if (!has_ext(file, COMIC_EXTS, 3))
        return 0;
    char path[600];
    if (!resolve_book(file, path, sizeof(path)))
        return 0;
    static int recs[512];
    int np = mobi_comic_pages(path, recs, 512);
    if (np < 8)
        return 0;
    klog("comic open: %s (%d pages, start=%d)", path, np, start_page);
    int page = start_page < 0 ? 0 : start_page >= np ? np - 1 : start_page;
    int dirty = 1;
    time_t t0 = clock_now();
    uint8_t *px = gfx_pixels(g_gfx);
    while (!g_sig_hup && !g_sig_term && !g_sig_sleep && !g_sig_wake) {
        if (dirty) {
            memset(px, 255, (size_t)SCREEN_W * SCREEN_H);
            unsigned char *data = NULL;
            size_t dlen = 0;
            if (mobi_image_record(path, recs[page], &data, &dlen)) {
                int w = 0, h = 0, comp = 0;
                unsigned char *img = stbi_load_from_memory(data, (int)dlen, &w, &h, &comp, 1);
                if (img && w > 0 && h > 0) {
                    int dw = SCREEN_W, dh = (int)((long long)h * SCREEN_W / w);
                    if (dh > SCREEN_H) {
                        dh = SCREEN_H;
                        dw = (int)((long long)w * SCREEN_H / h);
                    }
                    if (dw > 0 && dh > 0) {
                        uint8_t *tmp = malloc((size_t)dw * (size_t)dh);
                        if (tmp) {
                            scale_gray(img, w, h, tmp, dw, dh);
                            int ox = (SCREEN_W - dw) / 2, oy = (SCREEN_H - dh) / 2;
                            for (int y = 0; y < dh; y++)
                                memcpy(px + (size_t)(oy + y) * SCREEN_W + ox, tmp + (size_t)y * dw, (size_t)dw);
                            free(tmp);
                        }
                    }
                }
                if (img)
                    stbi_image_free(img);
                free(data);
            }
            /* Small page counter in the bottom right corner. */
            char lbl[32];
            snprintf(lbl, sizeof(lbl), "%d / %d", page + 1, np);
            int tw = gfx_text_w(g_gfx, F_BOLD, 15, lbl);
            int bx = SCREEN_W - tw - 24, by = SCREEN_H - 30;
            gfx_fill(g_gfx, bx, by, tw + 16, 24, 245);
            gfx_frame(g_gfx, bx, by, tw + 16, 24, 1, 40);
            gfx_text(g_gfx, F_BOLD, 15, bx + 8, by + 17, 20, lbl);
            fb_present(px, 1);
            dirty = 0;
        }
        int code = 0, val = 0;
        if (!ov_next_event(500, &code, &val))
            continue;
        if (val != 1)
            continue;
        if (code == 158 || code == 102 || code == 139) {
            break;
        } else if (code == 104 || code == 191 || code == 106 || code == 108 || code == 194 || code == 28) {
            if (page + 1 < np) {
                page++;
                dirty = 1;
            }
        } else if (code == 193 || code == 109 || code == 105 || code == 103) {
            if (page > 0) {
                page--;
                dirty = 1;
            }
        }
    }
    int secs = (int)(clock_now() - t0);
    if (secs < 0)
        secs = 0;
    klog("comic close page=%d/%d (%ds)", page + 1, np, secs);
    if (page_out)
        *page_out = page;
    if (pages_out)
        *pages_out = np;
    if (seconds_out)
        *seconds_out = secs;
    g_force_full = 1;
    g_status_refresh_due = 1;
    return 1;
}

/* --------------------------------------------------------- clock sync ----- */

static int parse_http_date(const char *raw, time_t *out)
{
    if (!raw)
        return 0;
    const char *h = strcasestr(raw, "\r\nDate:");
    if (!h)
        return 0;
    h += 2;
    const char *e = strstr(h, "\r\n");
    if (!e)
        return 0;
    char line[160];
    size_t l = (size_t)(e - h);
    if (l >= sizeof(line))
        l = sizeof(line) - 1;
    memcpy(line, h, l);
    line[l] = '\0';
    char *v = strchr(line, ':');
    if (!v)
        return 0;
    v++;
    while (*v == ' ')
        v++;
    char wd[8], mon[8];
    int day, year, hh, mm, ss;
    if (sscanf(v, "%3s, %d %3s %d %d:%d:%d", wd, &day, mon, &year, &hh, &mm, &ss) != 7)
        return 0;
    static const char *M[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    int mi = -1;
    for (int i = 0; i < 12; i++)
        if (!strcasecmp(mon, M[i]))
            mi = i;
    if (mi < 0 || year < 2020 || year > 2100)
        return 0;
    struct tm tm;
    memset(&tm, 0, sizeof(tm));
    tm.tm_year = year - 1900;
    tm.tm_mon = mi;
    tm.tm_mday = day;
    tm.tm_hour = hh;
    tm.tm_min = mm;
    tm.tm_sec = ss;
    time_t t = timegm(&tm);
    if (t <= 0)
        return 0;
    *out = t;
    return 1;
}

/* On this Kindle time() often returns -1 (broken RTC) and a clock set with
 * settimeofday() does not hold. k4ui keeps its own time: last known epoch
 * plus the monotonic clock. */
static double mono_sec(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
        return -1;
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static time_t g_ck_base;
static double g_ck_mono;
static int g_ck_ok;

static void clock_learn(time_t v)
{
    double m = mono_sec();
    if (v < 1700000000 || m < 0)
        return;
    g_ck_base = v;
    g_ck_mono = m;
    g_ck_ok = 1;
}

static time_t clock_now(void)
{
    if (g_ck_ok) {
        double m = mono_sec();
        if (m >= 0 && m + 2 >= g_ck_mono)
            return (time_t)((double)g_ck_base + (m - g_ck_mono));
    }
    time_t t = time(NULL);
    return t >= 1700000000 ? t : 0;
}

#define TIMEBASE_FILE "/mnt/us/k4ui/timebase.txt"

static double uptime_sec(void)
{
    FILE *f = fopen("/proc/uptime", "rb");
    if (!f)
        return -1;
    double up = -1;
    if (fscanf(f, "%lf", &up) != 1)
        up = -1;
    fclose(f);
    return up;
}

/* Saves the known time with the uptime, so the next start can estimate the
 * date and hour even when the Kindle's own clock is back at 1970. */
static void timebase_save(void)
{
    time_t t = clock_now();
    double up = uptime_sec();
    if (t < 1700000000 || up < 0)
        return;
    char path[160], tmp[180];
    snprintf(tmp, sizeof(tmp), "%s.tmp", TIMEBASE_FILE);
    snprintf(path, sizeof(path), "%s", TIMEBASE_FILE);
    FILE *f = fopen(tmp, "wb");
    if (!f)
        return;
    fprintf(f, "%lld %.2f\n", (long long)t, up);
    fflush(f);
    fsync(fileno(f));
    fclose(f);
    if (rename(tmp, path) != 0)
        unlink(tmp);
}

static time_t timebase_load(void)
{
    FILE *f = fopen(TIMEBASE_FILE, "rb");
    if (!f)
        return 0;
    long long t = 0;
    double up = -1;
    int ok = fscanf(f, "%lld %lf", &t, &up) == 2;
    fclose(f);
    if (!ok || t < 1700000000LL || t > 4102444800LL)
        return 0;
    double now = uptime_sec();
    double extra = (now >= 0 && up >= 0 && now >= up) ? now - up : 0;
    time_t est = (time_t)((double)t + extra);
    klog("timebase: %lld + %.0fs -> %lld", t, extra, (long long)est);
    return est;
}

/* Sets the system clock with settimeofday and reads it back to check it.
 * The RTC is never written: on this Kindle both hwclock -w and an RTC_SET_TIME
 * ioctl reset the system clock to 1970. */
static int clock_set_unix(time_t v)
{
    struct timeval tv;
    tv.tv_sec = v;
    tv.tv_usec = 0;
    int rc = settimeofday(&tv, NULL);
    time_t chk = time(NULL);
    if (chk < v - 5 || chk > v + 5) {
        struct timespec ts;
        ts.tv_sec = v;
        ts.tv_nsec = 0;
        rc = clock_settime(CLOCK_REALTIME, &ts);
        chk = time(NULL);
    }
    int ok = chk >= v - 5 && chk <= v + 5;
    /* Even when the kernel time does not stick, keep the time ourselves. */
    if (v >= 1700000000) {
        clock_learn(v);
        timebase_save();
    }
    klog("set clock to %lld: %s (rc=%d, now=%lld, internal=%lld)", (long long)v, ok ? "ok" : "failed", rc,
         (long long)chk, (long long)clock_now());
    return ok;
}

#define CLKSYNC_FILE "/mnt/us/k4ui/clocksync.txt"

/* Applies the time found by the background clock sync. Returns 1 when the
 * clock was changed. */
static int clock_sync_apply(void)
{
    FILE *f = fopen(CLKSYNC_FILE, "rb");
    if (!f)
        return 0;
    long long v = 0;
    int ok = fscanf(f, "%lld", &v) == 1;
    fclose(f);
    unlink(CLKSYNC_FILE);
    if (!ok || v < 1700000000LL || v > 4102444800LL)
        return 0;
    g_clock_tries = 0;
    time_t want = (time_t)v;
    time_t now = clock_now();
    g_clock_synced = 1;
    if (!now || want > now + 60 || want < now - 60) {
        clock_set_unix(want);
        clock_learn(want);
        timebase_save();
        return 1;
    }
    klog("clock ok: %ld", (long)now);
    return 0;
}

/* Reads an HTTP Date header in a background child and writes the time to
 * CLKSYNC_FILE; the main loop applies it in clock_sync_apply. k4ui never waits
 * for the network: when the Wi-Fi link stalls after boot the rest stays usable
 * and the clock is corrected as soon as the reply arrives. */
static int clock_try_sync(int first)
{
    if (g_clksync_pid > 0) {
        int st = 0;
        if (waitpid(g_clksync_pid, &st, WNOHANG) == 0)
            return 0; /* the previous sync is still waiting for its reply */
        g_clksync_pid = 0;
    }
    if (!g_wifi_connected || g_clock_tries >= 3)
        return 0;
    static uint32_t last_ms;
    uint32_t ms = mono_ms();
    if (!g_clock_need_sync && !first && last_ms && ms - last_ms < 600000u)
        return 0;
    last_ms = ms;
    g_clock_need_sync = 0;
    g_clock_tries++;
    pid_t pid = fork();
    if (pid != 0) {
        if (pid > 0) {
            g_clksync_pid = pid;
            g_clksync_ms = ms;
        }
        return 0;
    }
    /* Child: try the small pages, write the Date and leave. */
    signal(SIGALRM, SIG_DFL);
    static const char *urls[] = {"http://example.com/", "http://neverssl.com/",
                                 "http://connectivitycheck.gstatic.com/generate_204"};
    int got = 0;
    time_t want = 0;
    for (int u = 0; u < 3 && !got; u++) {
        char *raw = NULL;
        size_t len = 0;
        int r = http_raw_direct("GET", urls[u], NULL, NULL, 60000, &raw, &len);
        if (!raw) {
            klog("clock sync: request failed (%d) %s", r, urls[u]);
            continue;
        }
        if (parse_http_date(raw, &want)) {
            got = 1;
        } else {
            klog("clock sync: no Date header in %s", urls[u]);
        }
        free(raw);
    }
    if (got && want >= 1700000000) {
        char tmp[160];
        snprintf(tmp, sizeof(tmp), "%s.tmp", CLKSYNC_FILE);
        FILE *f = fopen(tmp, "wb");
        if (f) {
            fprintf(f, "%lld\n", (long long)want);
            fflush(f);
            fsync(fileno(f));
            fclose(f);
            if (rename(tmp, CLKSYNC_FILE) != 0)
                unlink(tmp);
        }
    }
    _exit(0);
}

static void show_screen_message(const char *msg)
{
    if (!g_gfx)
        return;
    gfx_clear(g_gfx, 255);
    int px = 30;
    int w = gfx_text_w(g_gfx, F_BOLD, px, msg);
    if (w > SCREEN_W - 40)
        w = SCREEN_W - 40;
    gfx_text_ellipsis(g_gfx, F_BOLD, px, (SCREEN_W - w) / 2, 420, SCREEN_W - 40, 25, msg);
    fb_present(gfx_pixels(g_gfx), 1);
}

static void show_shutdown_screen(void)
{
    show_screen_message("Extinction\xE2\x80\xA6");
}

/* ------------------------------------------------------------------ main --- */

static void setup_timezone(void)
{
    char tz[128] = "";
    FILE *f = fopen("/mnt/us/revive/TZ", "rb");
    if (f) {
        if (fgets(tz, sizeof(tz), f)) {
            size_t l = strlen(tz);
            while (l > 0 && (tz[l - 1] == '\n' || tz[l - 1] == '\r' || tz[l - 1] == ' '))
                tz[--l] = '\0';
        }
        fclose(f);
    }
    if (!tz[0])
        snprintf(tz, sizeof(tz), "CET-1CEST,M3.5.0,M10.5.0/3");
    setenv("TZ", tz, 1);
    tzset();
}

/* At start: the current time if it looks right, else the saved timebase, and
 * the time the PC wrote in k4ui/clock.txt while copying files when newer. */
static void clock_init(void)
{
    time_t now = time(NULL);
    time_t best = now >= 1700000000 ? now : 0;
    time_t tb = timebase_load();
    if (tb > best + 30)
        best = tb;
    long long v = 0;
    FILE *f = fopen("/mnt/us/k4ui/clock.txt", "rb");
    if (f) {
        if (fscanf(f, "%lld", &v) != 1)
            v = 0;
        fclose(f);
        if (v >= 1700000000LL && v <= 4102444800LL && (time_t)v > best + 30) {
            klog("clock.txt: %lld", v);
            best = (time_t)v;
        }
    }
    if (best > 0) {
        clock_learn(best);
        if (best > now + 30 || best < now - 30)
            clock_set_unix(best);
        timebase_save();
        klog("clock: %lld (system=%lld)", (long long)clock_now(), (long long)now);
    }
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    mkdir_p(OWN_DIR);
    mkdir_p(OWN_LIB);
    mkdir_p(OWN_FILES);
    klog("k4ui start " K4UI_VERSION);
    signal(SIGPIPE, SIG_IGN);
    setup_timezone();
    clock_init();
    {
        time_t t0 = clock_now();
        struct tm lt;
        localtime_r(&t0, &lt);
        klog("system clock: %04d-%02d-%02d %02d:%02d:%02d TZ=%s (t=%lld)", lt.tm_year + 1900, lt.tm_mon + 1,
             lt.tm_mday, lt.tm_hour, lt.tm_min, lt.tm_sec, getenv("TZ") ? getenv("TZ") : "", (long long)t0);
    }

    /* revive-session starts home with the power signals blocked. */
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGUSR1);
    sigaddset(&set, SIGUSR2);
    sigaddset(&set, SIGHUP);
    sigaddset(&set, SIGTERM);
    sigaddset(&set, SIGINT);
    sigprocmask(SIG_UNBLOCK, &set, NULL);
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGUSR1, &sa, NULL);
    sigaction(SIGUSR2, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGALRM, &sa, NULL);

    if (access(REVIVE_WP, R_OK) == 0)
        snprintf(g_wp_dir, sizeof(g_wp_dir), "%s", REVIVE_WP);
    else {
        mkdir_p(OWN_WP);
        snprintf(g_wp_dir, sizeof(g_wp_dir), "%s", OWN_WP);
    }
    remove_obsolete_wallpapers();
    memset(g_wp_cur, 255, sizeof(g_wp_cur));
    g_wp_loaded = -1;

    g_gfx = gfx_create(FONT_DIR);
    if (!g_gfx)
        klog("gfx_create failed (fonts in %s?)", FONT_DIR);
    fb_open();
    input_open();

    AppModel model;
    memset(&model, 0, sizeof(model));
    static Book books[MAX_BOOKS];
    int nbooks = 0;
    scan_docs_dir(books, &nbooks, DOCS_DIR, "", 0);
    scan_own_library(books, &nbooks);
    apply_saved_order(books, nbooks);
    model.books = books;
    model.nbooks = nbooks;
    model.setup_done = access(SETUP_FLAG, F_OK) == 0 ? 1 : 0;
    g_last_status = 0;
    update_status(&model, 1);
    status_remember(&model);
    wifi_creds_load();
    scan_wallpaper_names();
    for (int i = 0; i < g_wp_n; i++)
        model.wallpapers[i] = g_wp_cur;
    model.n_wallpapers = g_wp_n;
    if (g_wp_n > 0)
        load_wallpaper_full(0); /* fallback image and early decode check */
    klog("local time: %s %s, battery %s, wifi=%d, setup_done=%d", model.time, model.date,
         model.battery, model.wifi, model.setup_done);
    klog("library: %d books, %d wallpapers in %s", nbooks, g_wp_n, g_wp_dir);
    klog("storage: library=%ld bytes, total=%ld Mo, free=%ld Mo", app_library_bytes(),
         app_storage_total_mb(), app_storage_free_mb());

    g_app = app_create(&model);
    if (!g_gfx || !g_app) {
        klog("startup failed");
        fb_restore();
        return 1;
    }
    uint32_t base = mono_ms();
    app_tick(g_app, 100000);
    draw_present(1);
    drain_actions();
    wifi_maybe_reconnect();
    if (g_wifi_connected)
        clock_try_sync(1); /* background: the home screen stays usable */

    time_t last_sec = clock_now();
    for (;;) {
        if (g_sig_hup && !g_sig_term) {
            klog("shutdown signal");
            if (g_app)
                app_save(g_app);
            show_shutdown_screen();
            break;
        }
        if (g_sig_term)
            break;
        if (g_sig_sleep) {
            g_sig_sleep = 0;
            if (!g_sleeping) {
                g_sleeping = 1;
                app_key(g_app, KEY_SLEEP);
                drain_actions();
                draw_present(0);
            }
        }
        if (g_sig_wake) {
            g_sig_wake = 0;
            g_clock_need_sync = 1; /* sleep time is lost in the monotonic clock */
            g_clock_tries = 0;
            if (g_sleeping) {
                g_sleeping = 0;
                app_key(g_app, KEY_SLEEP);
                drain_actions();
                draw_present(1);
            }
        }
        if (g_quit)
            break;

        int timeout = g_sleeping ? 400 : 150;
        struct pollfd pf[4];
        int npf = 0;
        for (int i = 0; i < g_in_n; i++) {
            pf[npf].fd = g_in_fd[i];
            pf[npf].events = POLLIN;
            pf[npf].revents = 0;
            npf++;
        }
        int pr = poll(pf, (nfds_t)npf, timeout);
        if (pr > 0 && !g_sleeping) {
            if (input_read()) {
                drain_actions();
                if (g_quit)
                    break;
                draw_present(0);
            }
        } else if (pr > 0 && g_sleeping) {
            /* Discard key presses while the screen shows the sleep wallpaper. */
            struct input_event ev[16];
            for (int i = 0; i < g_in_n; i++)
                while (read(g_in_fd[i], ev, sizeof(ev)) > 0)
                    ;
        }
        if (g_sleeping)
            continue;

        uint32_t now = 100000 + (mono_ms() - base);
        if (app_tick(g_app, now)) {
            drain_actions();
            if (g_quit)
                break;
            draw_present(0);
        }
        time_t sec = clock_now();
        static uint32_t last_tick_ms;
        uint32_t now_tick_ms = mono_ms();
        int tick_sec = sec != last_sec || (uint32_t)(now_tick_ms - last_tick_ms) >= 1000;
        if (tick_sec) {
            last_sec = sec;
            last_tick_ms = now_tick_ms;
        }
        if (tick_sec || g_status_refresh_due) {
            int force = g_status_refresh_due;
            g_status_refresh_due = 0;
            AppModel nm = model;
            update_status(&nm, force);
            if (force || status_differs(&nm)) {
                app_refresh_status(g_app, &nm);
                status_remember(&nm);
                draw_present(0);
            }
            if (tick_sec && clock_sync_apply()) {
                g_last_status = 0;
                update_status(&nm, 1);
                status_remember(&nm);
                app_refresh_status(g_app, &nm);
                draw_present(0);
            }
        }
        if (tick_sec) {
            static long long g_tb_last;
            long long nowsec = (long long)sec;
            wifi_maybe_reconnect();
            wifi_kick_maybe();
            clock_try_sync(0);
            if (nowsec - g_tb_last >= 60 || nowsec < g_tb_last) {
                g_tb_last = nowsec;
                timebase_save();
            }
        }
        if (g_quit)
            break;
    }

    if (g_app)
        app_save(g_app);
    timebase_save();
    klog("k4ui exit");
    app_destroy(g_app);
    fb_restore();
    input_close();
    gfx_destroy(g_gfx);
    if (g_ca_loaded)
        mbedtls_x509_crt_free(&g_ca);
    return 0;
}
