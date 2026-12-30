/* PC simulator for the Kindle 4 interface (Windows, Win32 + FreeType).
 *
 * Normal use:   k4ui-sim.exe [--fonts <folder>]
 *   Arrows = 5-way, Enter = Select, Backspace/Esc = Back, Tab = Menu, H = Home,
 *   1/2 (or PageUp/PageDown) = physical page buttons: previous/next page.
 *
 * Headless:     k4ui-sim.exe --shot out.pgm [--keys "down,down,select"] [--fonts <folder>]
 *   Applies the keys, writes the 600x800 gray screen as PGM, prints queued actions. */
#include <windows.h>
#include <winhttp.h>
#include <objbase.h>
#include <wincodec.h>

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <png.h>

#include "app.h"
#include "epub.h"
#include "gfx.h"

/* ---- small log file next to the exe: tells a crash from a normal close ---- */

static void sim_log(const char *text)
{
    char path[600];
    DWORD n = GetModuleFileNameA(NULL, path, sizeof(path));
    if (n == 0 || n >= sizeof(path))
        return;
    char *slash = strrchr(path, '\\');
    if (!slash)
        return;
    snprintf(slash + 1, sizeof(path) - (size_t)(slash + 1 - path), "k4ui-sim.log");
    FILE *f = fopen(path, "a");
    if (!f)
        return;
    if (fseek(f, 0, SEEK_END) == 0 && ftell(f) > 200000) {
        fclose(f);
        f = fopen(path, "w");
        if (!f)
            return;
    }
    fprintf(f, "%s\n", text);
    fclose(f);
}

static void sim_logf(const char *fmt, ...)
{
    char buf[2048];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    sim_log(buf);
}

static LONG WINAPI sim_crash(EXCEPTION_POINTERS *ep)
{
    sim_logf("CRASH code=0x%08lX addr=%p",
             ep && ep->ExceptionRecord ? (unsigned long)ep->ExceptionRecord->ExceptionCode : 0ul,
             ep && ep->ExceptionRecord ? ep->ExceptionRecord->ExceptionAddress : NULL);
    return EXCEPTION_EXECUTE_HANDLER;
}

static int file_exists(const char *p) { return GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES; }

/* Path relative to the exe folder (the app works from any working directory). */
static int exe_sibling(char *out, size_t n, const char *rel)
{
    char exe[MAX_PATH];
    DWORD len = GetModuleFileNameA(NULL, exe, sizeof(exe));
    if (len == 0 || len >= sizeof(exe))
        return 0;
    char *slash = strrchr(exe, '\\');
    if (!slash)
        return 0;
    *slash = '\0';
    char full[2048], norm[2048];
    snprintf(full, sizeof(full), "%s\\%s", exe, rel);
    if (!GetFullPathNameA(full, (DWORD)sizeof(norm), norm, NULL))
        return 0;
    if (!file_exists(norm))
        return 0;
    snprintf(out, n, "%s", norm);
    return 1;
}

/* ---- real library: EPUB and TXT files of the library folder ---- */

static Book g_sim_books[MAX_BOOKS];
static char g_sim_time[16];
static char g_sim_date[48];
static char g_sim_battery[16];

static int sim_name_cmp(const void *a, const void *b)
{
    return strcmp((const char *)a, (const char *)b);
}

/* Directory of the library: kindle/ui/library next to the build folder. */
static int sim_library_dir(char *out, size_t n)
{
    char exe[MAX_PATH];
    DWORD len = GetModuleFileNameA(NULL, exe, sizeof(exe));
    if (len == 0 || len >= sizeof(exe))
        return 0;
    char *slash = strrchr(exe, '\\');
    if (!slash)
        return 0;
    *slash = '\0';
    char full[2048], dir[2048];
    snprintf(full, sizeof(full), "%s\\..\\library", exe);
    if (!GetFullPathNameA(full, (DWORD)sizeof(dir), dir, NULL))
        return 0;
    CreateDirectoryA(dir, NULL);
    snprintf(out, n, "%s", dir);
    return 1;
}

/* Lists the EPUB and TXT files of the library folder; their title is the file
 * name until the saved metadata of a downloaded book replaces it. */
static int sim_scan_library(Book *out, int max)
{
    char dir[2048];
    if (!sim_library_dir(dir, sizeof(dir)))
        return 0;
    static char names[MAX_BOOKS][256];
    int n = 0;
    static const char *const EXT[2] = {"*.epub", "*.txt"};
    for (int e = 0; e < 2; e++) {
        char pattern[2200];
        snprintf(pattern, sizeof(pattern), "%s\\%s", dir, EXT[e]);
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA(pattern, &fd);
        if (h == INVALID_HANDLE_VALUE)
            continue;
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || n >= max)
                continue;
            int dup = 0;
            for (int i = 0; i < n; i++)
                if (!strcasecmp(names[i], fd.cFileName))
                    dup = 1;
            if (!dup)
                snprintf(names[n++], sizeof(names[0]), "%s", fd.cFileName);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    qsort(names, (size_t)n, sizeof(names[0]), sim_name_cmp);
    for (int i = 0; i < n; i++) {
        Book *b = &out[i];
        memset(b, 0, sizeof(*b));
        snprintf(b->file, sizeof(b->file), "%s", names[i]);
        snprintf(b->title, sizeof(b->title), "%s", names[i]);
        char *dot = strrchr(b->title, '.');
        if (dot && dot != b->title)
            *dot = '\0';
        /* Real EPUB metadata (title, author, language); file name as fallback. */
        size_t fl = strlen(names[i]);
        if (fl > 5 && !strcasecmp(names[i] + fl - 5, ".epub")) {
            char path[2400], mt[96], ma[64], ml[32];
            snprintf(path, sizeof(path), "%s\\%s", dir, names[i]);
            if (epub_meta(path, mt, sizeof(mt), ma, sizeof(ma), ml, sizeof(ml))) {
                if (mt[0])
                    snprintf(b->title, sizeof(b->title), "%s", mt);
                if (ma[0])
                    snprintf(b->author, sizeof(b->author), "%s", ma);
                if (ml[0] && !strncasecmp(ml, "en", 2))
                    b->english = 1;
            }
        }
        b->downloaded = 1;
        b->progress = 0;
    }
    return n;
}

/* Real disk space used by the book files of the library folder. */
long app_library_bytes(void)
{
    char dir[2048];
    if (!sim_library_dir(dir, sizeof(dir)))
        return 0;
    long total = 0;
    static const char *const EXT[2] = {"*.epub", "*.txt"};
    for (int e = 0; e < 2; e++) {
        char pattern[2200];
        snprintf(pattern, sizeof(pattern), "%s\\%s", dir, EXT[e]);
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA(pattern, &fd);
        if (h == INVALID_HANDLE_VALUE)
            continue;
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                total += ((long)fd.nFileSizeHigh << 32) | (long)fd.nFileSizeLow;
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    return total;
}

long app_storage_total_mb(void)
{
    char dir[2048];
    if (!sim_library_dir(dir, sizeof(dir)))
        return 0;
    ULARGE_INTEGER avail, total, freeb;
    if (!GetDiskFreeSpaceExA(dir, &avail, &total, &freeb))
        return 0;
    return (long)(total.QuadPart / (1024ULL * 1024ULL));
}

long app_storage_free_mb(void)
{
    char dir[2048];
    if (!sim_library_dir(dir, sizeof(dir)))
        return -1;
    ULARGE_INTEGER avail, total, freeb;
    if (!GetDiskFreeSpaceExA(dir, &avail, &total, &freeb))
        return -1;
    return (long)(avail.QuadPart / (1024ULL * 1024ULL));
}

static AppModel sim_model(void)
{
    AppModel m;
    memset(&m, 0, sizeof(m));
    /* Real local date and UTC time: the app adds the time zone chosen in Settings. */
    SYSTEMTIME local, utc;
    GetLocalTime(&local);
    GetSystemTime(&utc);
    snprintf(g_sim_time, sizeof(g_sim_time), "%02d:%02d", utc.wHour, utc.wMinute);
    snprintf(g_sim_date, sizeof(g_sim_date), "%02d/%02d/%04d", local.wDay, local.wMonth, local.wYear);
    m.time = g_sim_time;
    m.date = g_sim_date;
    m.today_year = local.wYear;
    m.today_month = local.wMonth;
    m.today_day = local.wDay;
    /* Real battery level when the PC reports one. */
    SYSTEM_POWER_STATUS ps;
    memset(&ps, 0, sizeof(ps));
    int pct = 78, charging = 0;
    if (GetSystemPowerStatus(&ps) && ps.BatteryLifePercent != 255) {
        pct = ps.BatteryLifePercent;
        charging = ps.ACLineStatus == 1 ? 1 : 0;
    }
    snprintf(g_sim_battery, sizeof(g_sim_battery), "%d %%", pct);
    m.battery = g_sim_battery;
    m.battery_pct = pct;
    m.charging = charging;
    m.wifi = 1;
    m.wifi_bars = 3;
    m.setup_done = 0; /* first start: show the setup */
    m.streak = 0;
    m.nbooks = sim_scan_library(g_sim_books, MAX_BOOKS);
    m.books = g_sim_books;
    m.events = NULL;
    m.nevents = 0;
    m.tasks = NULL;
    m.ntasks = 0;
    return m;
}

/* ---- wallpapers (PNG, 600x800, 8-bit gray) ---- */

/* Decodes a 600x800 PNG to gray pixels; *alpha_out receives the alpha plane
 * when the image has transparent pixels (NULL for an opaque image). */
static uint8_t *load_gray_png(const char *path, uint8_t **alpha_out)
{
    if (alpha_out)
        *alpha_out = NULL;
    png_image img;
    memset(&img, 0, sizeof(img));
    img.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&img, path))
        return NULL;
    if (img.width != SCREEN_W || img.height != SCREEN_H) {
        png_image_free(&img);
        return NULL;
    }
    img.format = PNG_FORMAT_RGBA;
    uint8_t *rgba = malloc((size_t)PNG_IMAGE_SIZE(img));
    if (!rgba || !png_image_finish_read(&img, NULL, rgba, 0, NULL)) {
        free(rgba);
        png_image_free(&img);
        return NULL;
    }
    png_image_free(&img);
    uint8_t *gray = malloc((size_t)SCREEN_W * SCREEN_H);
    uint8_t *alpha = malloc((size_t)SCREEN_W * SCREEN_H);
    if (!gray || !alpha) {
        free(gray);
        free(alpha);
        free(rgba);
        return NULL;
    }
    int trans = 0;
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        unsigned r = rgba[i * 4], g = rgba[i * 4 + 1], b = rgba[i * 4 + 2], a = rgba[i * 4 + 3];
        gray[i] = (uint8_t)((299u * r + 587u * g + 114u * b + 500u) / 1000u);
        alpha[i] = (uint8_t)a;
        if (a < 250)
            trans = 1;
    }
    free(rgba);
    if (trans) {
        if (alpha_out)
            *alpha_out = alpha;
        else
            free(alpha);
    } else {
        free(alpha);
    }
    return gray;
}

/* Current wallpaper registry: folder, file names and decoded pixels, in step
 * with the app list so wallpapers can be deleted, imported and rescanned. */
static char g_wp_dir[2048] = "kindle/ui/wallpapers";
static uint8_t *g_wp_px[MAX_WALLPAPERS];
static uint8_t *g_wp_alpha[MAX_WALLPAPERS]; /* alpha plane or NULL (opaque) */
static char g_wp_names[MAX_WALLPAPERS][260];
static int g_wp_n;

static int name_cmp(const void *a, const void *b)
{
    return strcmp((const char *)a, (const char *)b);
}

/* Scans g_wp_dir, decodes every valid 600x800 PNG and refreshes the registry. */
static int wallpapers_scan(void)
{
    for (int i = 0; i < g_wp_n; i++) {
        free(g_wp_px[i]);
        free(g_wp_alpha[i]);
        g_wp_px[i] = NULL;
        g_wp_alpha[i] = NULL;
    }
    g_wp_n = 0;
    char pattern[2200];
    snprintf(pattern, sizeof(pattern), "%s/*.png", g_wp_dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    static char names[MAX_WALLPAPERS][260];
    int n = 0;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && n < MAX_WALLPAPERS)
            snprintf(names[n++], sizeof(names[0]), "%s", fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    /* Same order on every run. */
    qsort(names, (size_t)n, sizeof(names[0]), name_cmp);
    for (int i = 0; i < n && g_wp_n < MAX_WALLPAPERS; i++) {
        char path[2400];
        snprintf(path, sizeof(path), "%.2047s/%.259s", g_wp_dir, names[i]);
        uint8_t *al = NULL;
        uint8_t *px = load_gray_png(path, &al);
        if (!px)
            continue;
        snprintf(g_wp_names[g_wp_n], sizeof(g_wp_names[0]), "%s", names[i]);
        g_wp_px[g_wp_n] = px;
        g_wp_alpha[g_wp_n] = al;
        g_wp_n++;
    }
    return g_wp_n;
}

static void load_wallpapers(const char *dir, AppModel *m)
{
    snprintf(g_wp_dir, sizeof(g_wp_dir), "%s", dir);
    int loaded = wallpapers_scan();
    for (int i = 0; i < loaded; i++)
        m->wallpapers[i] = g_wp_px[i];
    m->n_wallpapers = loaded;
    printf("wallpapers: %d\n", loaded);
}

const uint8_t *app_wallpaper_alpha(int index)
{
    if (index < 0 || index >= g_wp_n)
        return NULL;
    return g_wp_alpha[index];
}

int app_wallpapers_reload(const uint8_t **out, const uint8_t **thumbs, int max)
{
    int n = wallpapers_scan();
    if (n > max)
        n = max;
    for (int i = 0; i < n; i++) {
        out[i] = g_wp_px[i];
        if (thumbs)
            thumbs[i] = NULL;
    }
    return n;
}

/* Import folder: sibling "files" folder next to the wallpaper folder. */
static void wp_files_dir(char *out, size_t n)
{
    snprintf(out, n, "%s/../files", g_wp_dir);
}

int app_wallpaper_find(const char *name)
{
    for (int i = 0; i < g_wp_n; i++)
        if (!strcmp(g_wp_names[i], name))
            return i;
    return -1;
}

int app_wallpaper_list(char names[][64], int max)
{
    char dir[2200];
    wp_files_dir(dir, sizeof(dir));
    char pattern[2400];
    snprintf(pattern, sizeof(pattern), "%s/*.png", dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    static char tmp[64][260];
    int n = 0;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && n < 64)
            snprintf(tmp[n++], sizeof(tmp[0]), "%s", fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    qsort(tmp, (size_t)n, sizeof(tmp[0]), name_cmp);
    if (n > max)
        n = max;
    for (int i = 0; i < n; i++)
        snprintf(names[i], 64, "%s", tmp[i]);
    return n;
}

int app_wallpaper_import(const char *name)
{
    if (!name || !name[0] || strchr(name, '/') || strchr(name, '\\') || strstr(name, ".."))
        return 0;
    char dir[2200], src[2600], dst[2600];
    wp_files_dir(dir, sizeof(dir));
    snprintf(src, sizeof(src), "%s/%.120s", dir, name);
    snprintf(dst, sizeof(dst), "%s/%.120s", g_wp_dir, name);
    return CopyFileA(src, dst, FALSE) ? 1 : 0;
}

int app_wallpaper_delete(int index)
{
    if (index < 0 || index >= g_wp_n)
        return 0;
    char path[2600];
    snprintf(path, sizeof(path), "%s/%.259s", g_wp_dir, g_wp_names[index]);
    return DeleteFileA(path) ? 1 : 0;
}

static void print_actions(App *a)
{
    char act[160];
    while (app_take_action(a, act, sizeof(act)))
        printf("action: %s\n", act);
}

/* ---- platform services: HTTP (WinHTTP), save file, clipboard, repaint ---- */

static HWND g_sim_hwnd;

void app_flush(void)
{
    if (g_sim_hwnd) {
        InvalidateRect(g_sim_hwnd, NULL, FALSE);
        UpdateWindow(g_sim_hwnd);
    }
}

/* One HTTP request; writes a NUL-terminated body. Returns body length on HTTP 200,
 * -2 on HTTP 404, -1 on any network or HTTP error. */
static int http_once(const wchar_t *verb, const char *url, const char *body, char *out, int out_size)
{
    if (out_size < 1)
        return -1;
    out[0] = '\0';
    if (strlen(url) > 1900)
        return -1;
    wchar_t wurl[2048];
    if (MultiByteToWideChar(CP_UTF8, 0, url, -1, wurl, 2048) <= 0)
        return -1;
    URL_COMPONENTS uc;
    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    wchar_t scheme[16], host[256], path[1024], extra[1024];
    uc.lpszScheme = scheme;
    uc.dwSchemeLength = 16;
    uc.lpszHostName = host;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 1024;
    uc.lpszExtraInfo = extra;
    uc.dwExtraInfoLength = 1024;
    if (!WinHttpCrackUrl(wurl, 0, 0, &uc))
        return -1;
    extra[uc.dwExtraInfoLength < 1024 ? uc.dwExtraInfoLength : 1023] = L'\0';
    path[uc.dwUrlPathLength < 1024 ? uc.dwUrlPathLength : 1023] = L'\0';
    host[uc.dwHostNameLength < 256 ? uc.dwHostNameLength : 255] = L'\0';
    if (extra[0] == L'?' && wcslen(path) + wcslen(extra) < 1020)
        wcscat(path, extra);
    if (uc.nPort == 0)
        uc.nPort = uc.nScheme == INTERNET_SCHEME_HTTPS ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT;
    int rc = -1;
    HINTERNET ses = WinHttpOpen(L"K4ReadSim/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses)
        return -1;
    WinHttpSetTimeouts(ses, 2500, 2500, 3000, 5000);
    HINTERNET con = WinHttpConnect(ses, host, uc.nPort, 0);
    HINTERNET req = NULL;
    if (con)
        req = WinHttpOpenRequest(con, verb, path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                 uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (req) {
        const wchar_t *hdr = body ? L"Content-Type: application/x-www-form-urlencoded\r\nAccept: application/json\r\n"
                                  : L"Accept: application/json\r\n";
        DWORD blen = body ? (DWORD)strlen(body) : 0;
        BOOL ok = WinHttpSendRequest(req, hdr, (DWORD)-1, body ? (LPVOID)body : WINHTTP_NO_REQUEST_DATA, blen, blen, 0);
        if (ok && WinHttpReceiveResponse(req, NULL)) {
            DWORD status = 0, sl = sizeof(status);
            WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                WINHTTP_HEADER_NAME_BY_INDEX, &status, &sl, WINHTTP_NO_HEADER_INDEX);
            DWORD total = 0;
            for (;;) {
                DWORD avail = 0;
                if (!WinHttpQueryDataAvailable(req, &avail) || avail == 0)
                    break;
                if ((int)total + (int)avail >= out_size) {
                    avail = (DWORD)(out_size - 1 - (int)total);
                    if (avail == 0)
                        break;
                    WinHttpReadData(req, out + total, avail, &avail);
                    total = (DWORD)out_size - 1;
                    break;
                }
                DWORD got = 0;
                if (!WinHttpReadData(req, out + total, avail, &got) || got == 0)
                    break;
                total += got;
            }
            out[total] = '\0';
            if (status == 200)
                rc = (int)total;
            else if (status == 404)
                rc = -2;
        }
    }
    if (req)
        WinHttpCloseHandle(req);
    if (con)
        WinHttpCloseHandle(con);
    WinHttpCloseHandle(ses);
    return rc;
}

int app_http_get(const char *url, char *out, int out_size)
{
    return http_once(L"GET", url, NULL, out, out_size);
}

int app_http_post(const char *url, const char *body, char *out, int out_size)
{
    return http_once(L"POST", url, body, out, out_size);
}

/* Browser GET: opens any http:// or https:// page with a browser user agent,
 * follows redirects and reports the final URL. Returns the HTTP status (2xx on
 * success) or -1 on a network error. */
int app_browser_get(const char *url, char *out, int out_size, char *final_url, int final_url_size)
{
    if (final_url && final_url_size > 0)
        final_url[0] = '\0';
    if (out_size < 1)
        return -1;
    out[0] = '\0';
    if (!url || strlen(url) > 1900)
        return -1;
    wchar_t wurl[2048];
    if (MultiByteToWideChar(CP_UTF8, 0, url, -1, wurl, 2048) <= 0)
        return -1;
    URL_COMPONENTS uc;
    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    wchar_t scheme[16], host[256], path[1024], extra[1024];
    uc.lpszScheme = scheme;
    uc.dwSchemeLength = 16;
    uc.lpszHostName = host;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 1024;
    uc.lpszExtraInfo = extra;
    uc.dwExtraInfoLength = 1024;
    if (!WinHttpCrackUrl(wurl, 0, 0, &uc))
        return -1;
    extra[uc.dwExtraInfoLength < 1024 ? uc.dwExtraInfoLength : 1023] = L'\0';
    path[uc.dwUrlPathLength < 1024 ? uc.dwUrlPathLength : 1023] = L'\0';
    host[uc.dwHostNameLength < 256 ? uc.dwHostNameLength : 255] = L'\0';
    if (extra[0] && wcslen(path) + wcslen(extra) < 1020)
        wcscat(path, extra);
    if (uc.nPort == 0)
        uc.nPort = uc.nScheme == INTERNET_SCHEME_HTTPS ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT;
    int rc = -1;
    HINTERNET ses = WinHttpOpen(L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) "
                                L"Chrome/124.0.0.0 Safari/537.36",
                                WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses)
        return -1;
    WinHttpSetTimeouts(ses, 4000, 4000, 8000, 12000);
    HINTERNET con = WinHttpConnect(ses, host, uc.nPort, 0);
    HINTERNET req = NULL;
    if (con)
        req = WinHttpOpenRequest(con, L"GET", path[0] ? path : L"/", NULL, WINHTTP_NO_REFERER,
                                 WINHTTP_DEFAULT_ACCEPT_TYPES,
                                 uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (req) {
        DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
        WinHttpSetOption(req, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy));
        DWORD protos = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_1 |
                       WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
#ifdef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
        protos |= WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
#endif
        WinHttpSetOption(req, WINHTTP_OPTION_SECURE_PROTOCOLS, &protos, sizeof(protos));
        /* Like e-reader browsers: accept sites with small certificate problems. */
        DWORD secflags = SECURITY_FLAG_IGNORE_UNKNOWN_CA | SECURITY_FLAG_IGNORE_CERT_WRONG_USAGE |
                         SECURITY_FLAG_IGNORE_CERT_CN_INVALID | SECURITY_FLAG_IGNORE_CERT_DATE_INVALID;
        WinHttpSetOption(req, WINHTTP_OPTION_SECURITY_FLAGS, &secflags, sizeof(secflags));
        const wchar_t *hdr =
            L"Accept: text/html,application/xhtml+xml,application/xml;q=0.9,text/plain;q=0.8,*/*;q=0.7\r\n"
            L"Accept-Language: fr-FR,fr;q=0.9,en;q=0.8\r\nConnection: close\r\n";
        BOOL ok = WinHttpSendRequest(req, hdr, (DWORD)-1, WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
        if (ok && WinHttpReceiveResponse(req, NULL)) {
            DWORD status = 0, sl = sizeof(status);
            WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                WINHTTP_HEADER_NAME_BY_INDEX, &status, &sl, WINHTTP_NO_HEADER_INDEX);
            if (final_url && final_url_size > 0) {
                wchar_t wfinal[2048];
                DWORD fl = (DWORD)sizeof(wfinal);
                if (WinHttpQueryOption(req, WINHTTP_OPTION_URL, wfinal, &fl)) {
                    wfinal[2047] = L'\0';
                    WideCharToMultiByte(CP_UTF8, 0, wfinal, -1, final_url, final_url_size, NULL, NULL);
                    final_url[final_url_size - 1] = '\0';
                }
            }
            DWORD total = 0;
            for (;;) {
                DWORD avail = 0;
                if (!WinHttpQueryDataAvailable(req, &avail) || avail == 0)
                    break;
                if ((int)total + (int)avail >= out_size) {
                    avail = (DWORD)(out_size - 1 - (int)total);
                    if (avail == 0)
                        break;
                    DWORD got = 0;
                    WinHttpReadData(req, out + total, avail, &got);
                    total += got;
                    break;
                }
                DWORD got = 0;
                if (!WinHttpReadData(req, out + total, avail, &got) || got == 0)
                    break;
                total += got;
            }
            out[total] = '\0';
            rc = (int)status;
        }
    }
    if (req)
        WinHttpCloseHandle(req);
    if (con)
        WinHttpCloseHandle(con);
    WinHttpCloseHandle(ses);
    return rc;
}

/* ---- online library: Z-Library EAPI, cover images and downloaded books ---- */

/* Full path of a library file: kindle/ui/library next to the build folder. */
static int library_path(const char *file, char *out, size_t n, int create_dir)
{
    char exe[MAX_PATH];
    DWORD len = GetModuleFileNameA(NULL, exe, sizeof(exe));
    if (len == 0 || len >= sizeof(exe))
        return 0;
    char *slash = strrchr(exe, '\\');
    if (!slash)
        return 0;
    *slash = '\0';
    char full[2048], dir[2048];
    snprintf(full, sizeof(full), "%s\\..\\library", exe);
    if (!GetFullPathNameA(full, (DWORD)sizeof(dir), dir, NULL))
        return 0;
    if (create_dir)
        CreateDirectoryA(dir, NULL);
    const char *base = file;
    for (const char *p = file; *p; p++)
        if (*p == '\\' || *p == '/')
            base = p + 1;
    if (!base[0])
        return 0;
    snprintf(out, n, "%s\\%s", dir, base);
    return 1;
}

/* GET a URL with WinHTTP and keep the raw body in a malloc'd buffer.
 * Returns the HTTP status or -1 on a network error. */
static int wget_binary(const char *url, const wchar_t *ua, int max_bytes, unsigned char **out, size_t *outlen)
{
    *out = NULL;
    *outlen = 0;
    if (!url || strlen(url) > 1900)
        return -1;
    wchar_t wurl[2048];
    if (MultiByteToWideChar(CP_UTF8, 0, url, -1, wurl, 2048) <= 0)
        return -1;
    URL_COMPONENTS uc;
    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    wchar_t scheme[16], host[256], path[2048], extra[2048];
    uc.lpszScheme = scheme;
    uc.dwSchemeLength = 16;
    uc.lpszHostName = host;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 2048;
    uc.lpszExtraInfo = extra;
    uc.dwExtraInfoLength = 2048;
    if (!WinHttpCrackUrl(wurl, 0, 0, &uc))
        return -1;
    extra[uc.dwExtraInfoLength < 2048 ? uc.dwExtraInfoLength : 2047] = L'\0';
    path[uc.dwUrlPathLength < 2048 ? uc.dwUrlPathLength : 2047] = L'\0';
    host[uc.dwHostNameLength < 256 ? uc.dwHostNameLength : 255] = L'\0';
    if (extra[0] && wcslen(path) + wcslen(extra) < 2044)
        wcscat(path, extra);
    if (uc.nPort == 0)
        uc.nPort = uc.nScheme == INTERNET_SCHEME_HTTPS ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT;
    int status = -1;
    HINTERNET ses = WinHttpOpen(ua, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses)
        return -1;
    WinHttpSetTimeouts(ses, 6000, 6000, 10000, 15000);
    HINTERNET con = WinHttpConnect(ses, host, uc.nPort, 0);
    HINTERNET req = NULL;
    if (con)
        req = WinHttpOpenRequest(con, L"GET", path[0] ? path : L"/", NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                 uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (req) {
        DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
        WinHttpSetOption(req, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy));
        DWORD protos = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_1 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
#ifdef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
        protos |= WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
#endif
        WinHttpSetOption(req, WINHTTP_OPTION_SECURE_PROTOCOLS, &protos, sizeof(protos));
        DWORD secflags = SECURITY_FLAG_IGNORE_UNKNOWN_CA | SECURITY_FLAG_IGNORE_CERT_WRONG_USAGE |
                         SECURITY_FLAG_IGNORE_CERT_CN_INVALID | SECURITY_FLAG_IGNORE_CERT_DATE_INVALID;
        WinHttpSetOption(req, WINHTTP_OPTION_SECURITY_FLAGS, &secflags, sizeof(secflags));
        const wchar_t *hdr = L"Accept: */*\r\nAccept-Language: fr-FR,fr;q=0.9,en;q=0.8\r\nConnection: close\r\n";
        BOOL ok = WinHttpSendRequest(req, hdr, (DWORD)-1, WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
        if (ok && WinHttpReceiveResponse(req, NULL)) {
            DWORD st = 0, sl = sizeof(st);
            WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                WINHTTP_HEADER_NAME_BY_INDEX, &st, &sl, WINHTTP_NO_HEADER_INDEX);
            status = (int)st;
            if (status >= 200 && status < 300) {
                unsigned char *buf = NULL;
                size_t total = 0, cap = 0;
                int fail = 0;
                for (;;) {
                    DWORD avail = 0;
                    if (!WinHttpQueryDataAvailable(req, &avail) || avail == 0)
                        break;
                    if (total + avail > (size_t)max_bytes) {
                        fail = 1;
                        break;
                    }
                    if (total + avail + 1 > cap) {
                        size_t ncap = cap ? cap * 2 : 65536;
                        while (ncap < total + avail + 1)
                            ncap *= 2;
                        if (ncap > (size_t)max_bytes + 1)
                            ncap = (size_t)max_bytes + 1;
                        unsigned char *nb = realloc(buf, ncap);
                        if (!nb) {
                            fail = 1;
                            break;
                        }
                        buf = nb;
                        cap = ncap;
                    }
                    DWORD got = 0;
                    if (!WinHttpReadData(req, buf + total, avail, &got) || got == 0)
                        break;
                    total += got;
                }
                if (fail) {
                    free(buf);
                    status = -1;
                } else {
                    if (!buf)
                        buf = malloc(1);
                    if (buf) {
                        buf[total] = 0;
                        *out = buf;
                        *outlen = total;
                    }
                }
            }
        }
    }
    if (req)
        WinHttpCloseHandle(req);
    if (con)
        WinHttpCloseHandle(con);
    WinHttpCloseHandle(ses);
    return status;
}

/* Z-Library EAPI request: the "source: android" header is required for search. */
int app_zl_api(const char *url, const char *method, const char *body, const char *cookies, char *out, int out_size)
{
    if (out_size < 1)
        return -1;
    out[0] = '\0';
    if (!url || strlen(url) > 1900)
        return -1;
    wchar_t wurl[2048];
    if (MultiByteToWideChar(CP_UTF8, 0, url, -1, wurl, 2048) <= 0)
        return -1;
    URL_COMPONENTS uc;
    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    wchar_t scheme[16], host[256], path[2048], extra[2048];
    uc.lpszScheme = scheme;
    uc.dwSchemeLength = 16;
    uc.lpszHostName = host;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 2048;
    uc.lpszExtraInfo = extra;
    uc.dwExtraInfoLength = 2048;
    if (!WinHttpCrackUrl(wurl, 0, 0, &uc))
        return -1;
    extra[uc.dwExtraInfoLength < 2048 ? uc.dwExtraInfoLength : 2047] = L'\0';
    path[uc.dwUrlPathLength < 2048 ? uc.dwUrlPathLength : 2047] = L'\0';
    host[uc.dwHostNameLength < 256 ? uc.dwHostNameLength : 255] = L'\0';
    if (extra[0] && wcslen(path) + wcslen(extra) < 2044)
        wcscat(path, extra);
    if (uc.nPort == 0)
        uc.nPort = uc.nScheme == INTERNET_SCHEME_HTTPS ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT;
    int is_post = method && !strcmp(method, "POST");
    wchar_t hdr[1536];
    wcscpy(hdr, L"Accept: application/json\r\nsource: android\r\nConnection: close\r\n");
    if (is_post)
        wcscat(hdr, body && body[0] == '{' ? L"Content-Type: application/json\r\n"
                                           : L"Content-Type: application/x-www-form-urlencoded\r\n");
    if (cookies && cookies[0]) {
        wchar_t wc[512];
        if (MultiByteToWideChar(CP_UTF8, 0, cookies, -1, wc, 512) > 0) {
            wc[500] = L'\0';
            wcscat(hdr, L"Cookie: ");
            wcscat(hdr, wc);
            wcscat(hdr, L"\r\n");
        }
    }
    int status = -1;
    HINTERNET ses = WinHttpOpen(L"okhttp/4.9.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses)
        return -1;
    WinHttpSetTimeouts(ses, 5000, 5000, 8000, 15000);
    HINTERNET con = WinHttpConnect(ses, host, uc.nPort, 0);
    HINTERNET req = NULL;
    if (con)
        req = WinHttpOpenRequest(con, is_post ? L"POST" : L"GET", path[0] ? path : L"/", NULL, WINHTTP_NO_REFERER,
                                 WINHTTP_DEFAULT_ACCEPT_TYPES,
                                 uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (req) {
        DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
        WinHttpSetOption(req, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy));
        DWORD protos = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_1 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
#ifdef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
        protos |= WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
#endif
        WinHttpSetOption(req, WINHTTP_OPTION_SECURE_PROTOCOLS, &protos, sizeof(protos));
        DWORD secflags = SECURITY_FLAG_IGNORE_UNKNOWN_CA | SECURITY_FLAG_IGNORE_CERT_WRONG_USAGE |
                         SECURITY_FLAG_IGNORE_CERT_CN_INVALID | SECURITY_FLAG_IGNORE_CERT_DATE_INVALID;
        WinHttpSetOption(req, WINHTTP_OPTION_SECURITY_FLAGS, &secflags, sizeof(secflags));
        DWORD blen = body ? (DWORD)strlen(body) : 0;
        BOOL ok = WinHttpSendRequest(req, hdr, (DWORD)-1, body ? (LPVOID)body : WINHTTP_NO_REQUEST_DATA, blen, blen, 0);
        if (ok && WinHttpReceiveResponse(req, NULL)) {
            DWORD st = 0, sl = sizeof(st);
            if (WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                    WINHTTP_HEADER_NAME_BY_INDEX, &st, &sl, WINHTTP_NO_HEADER_INDEX))
                status = (int)st;
            DWORD total = 0;
            for (;;) {
                DWORD avail = 0;
                if (!WinHttpQueryDataAvailable(req, &avail) || avail == 0)
                    break;
                if ((int)total + (int)avail >= out_size) {
                    avail = (DWORD)(out_size - 1 - (int)total);
                    if (avail == 0)
                        break;
                    DWORD got = 0;
                    if (!WinHttpReadData(req, out + total, avail, &got) || got == 0)
                        break;
                    total += got;
                    break;
                }
                DWORD got = 0;
                if (!WinHttpReadData(req, out + total, avail, &got) || got == 0)
                    break;
                total += got;
            }
            out[total] = '\0';
        }
    }
    if (req)
        WinHttpCloseHandle(req);
    if (con)
        WinHttpCloseHandle(con);
    WinHttpCloseHandle(ses);
    return status;
}

/* Streams a book file into the library folder. Returns the HTTP status. */
int app_zl_download(const char *url, const char *file, const char *cookies, int *out_size)
{
    static int depth = 0;
    if (out_size)
        *out_size = 0;
    if (!url || strlen(url) > 1900 || depth > 5)
        return -1;
    char dest[2048];
    if (!library_path(file, dest, sizeof(dest), 1))
        return -1;
    wchar_t wurl[2048];
    if (MultiByteToWideChar(CP_UTF8, 0, url, -1, wurl, 2048) <= 0)
        return -1;
    URL_COMPONENTS uc;
    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    wchar_t scheme[16], host[256], path[2048], extra[2048];
    uc.lpszScheme = scheme;
    uc.dwSchemeLength = 16;
    uc.lpszHostName = host;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 2048;
    uc.lpszExtraInfo = extra;
    uc.dwExtraInfoLength = 2048;
    if (!WinHttpCrackUrl(wurl, 0, 0, &uc))
        return -1;
    extra[uc.dwExtraInfoLength < 2048 ? uc.dwExtraInfoLength : 2047] = L'\0';
    path[uc.dwUrlPathLength < 2048 ? uc.dwUrlPathLength : 2047] = L'\0';
    host[uc.dwHostNameLength < 256 ? uc.dwHostNameLength : 255] = L'\0';
    if (extra[0] && wcslen(path) + wcslen(extra) < 2044)
        wcscat(path, extra);
    if (uc.nPort == 0)
        uc.nPort = uc.nScheme == INTERNET_SCHEME_HTTPS ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT;
    int status = -1;
    HINTERNET ses = WinHttpOpen(L"okhttp/4.9.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses)
        return -1;
    WinHttpSetTimeouts(ses, 6000, 6000, 10000, 30000);
    HINTERNET con = WinHttpConnect(ses, host, uc.nPort, 0);
    HINTERNET req = NULL;
    if (con)
        req = WinHttpOpenRequest(con, L"GET", path[0] ? path : L"/", NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                 uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    char redirect[2048] = "";
    if (req) {
        DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
        WinHttpSetOption(req, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy));
        DWORD protos = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_1 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
#ifdef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
        protos |= WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
#endif
        WinHttpSetOption(req, WINHTTP_OPTION_SECURE_PROTOCOLS, &protos, sizeof(protos));
        DWORD secflags = SECURITY_FLAG_IGNORE_UNKNOWN_CA | SECURITY_FLAG_IGNORE_CERT_WRONG_USAGE |
                         SECURITY_FLAG_IGNORE_CERT_CN_INVALID | SECURITY_FLAG_IGNORE_CERT_DATE_INVALID;
        WinHttpSetOption(req, WINHTTP_OPTION_SECURITY_FLAGS, &secflags, sizeof(secflags));
        wchar_t hdr[700];
        wcscpy(hdr, L"Accept: */*\r\nConnection: close\r\n");
        if (cookies && cookies[0]) {
            wchar_t wc[512];
            if (MultiByteToWideChar(CP_UTF8, 0, cookies, -1, wc, 512) > 0) {
                wc[500] = L'\0';
                wcscat(hdr, L"Cookie: ");
                wcscat(hdr, wc);
                wcscat(hdr, L"\r\n");
            }
        }
        BOOL ok = WinHttpSendRequest(req, hdr, (DWORD)-1, WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
        if (ok && WinHttpReceiveResponse(req, NULL)) {
            DWORD st = 0, sl = sizeof(st);
            if (WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                    WINHTTP_HEADER_NAME_BY_INDEX, &st, &sl, WINHTTP_NO_HEADER_INDEX))
                status = (int)st;
            if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308) {
                wchar_t wloc[2048];
                DWORD wl = sizeof(wloc);
                if (WinHttpQueryHeaders(req, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, wloc, &wl,
                                        WINHTTP_NO_HEADER_INDEX)) {
                    char loc[2048];
                    if (WideCharToMultiByte(CP_UTF8, 0, wloc, -1, loc, sizeof(loc), NULL, NULL) > 0) {
                        if (!strncmp(loc, "http", 4)) {
                            snprintf(redirect, sizeof(redirect), "%s", loc);
                        } else if (loc[0] == '/') {
                            const char *p = strstr(url, "://");
                            p = p ? p + 3 : url;
                            const char *q = strchr(p, '/');
                            int bl = q ? (int)(q - url) : (int)strlen(url);
                            snprintf(redirect, sizeof(redirect), "%.*s%s", bl, url, loc);
                        } else {
                            const char *q = strrchr(url, '/');
                            int bl = q && q > url + 8 ? (int)(q - url + 1) : (int)strlen(url);
                            snprintf(redirect, sizeof(redirect), "%.*s%s", bl, url, loc);
                        }
                    }
                }
                status = -1;
            } else if (status == 200) {
                FILE *f = fopen(dest, "wb");
                if (!f) {
                    status = -1;
                } else {
                    int total = 0, fail = 0;
                    for (;;) {
                        DWORD avail = 0;
                        if (!WinHttpQueryDataAvailable(req, &avail) || avail == 0)
                            break;
                        if (avail > 65536)
                            avail = 65536;
                        unsigned char buf[65536];
                        DWORD got = 0;
                        if (!WinHttpReadData(req, buf, avail, &got) || got == 0)
                            break;
                        if (fwrite(buf, 1, got, f) != got || total + (int)got > 80 * 1024 * 1024) {
                            fail = 1;
                            break;
                        }
                        total += (int)got;
                    }
                    fclose(f);
                    if (fail) {
                        DeleteFileA(dest);
                        status = -1;
                    } else if (out_size) {
                        *out_size = total;
                    }
                }
            }
        }
    }
    if (req)
        WinHttpCloseHandle(req);
    if (con)
        WinHttpCloseHandle(con);
    WinHttpCloseHandle(ses);
    if (redirect[0]) {
        /* Keep the session cookies on the same mirror (no scheme downgrade);
         * drop them when the redirect leaves it, e.g. to a CDN link. */
        char chost[256], rhost[256];
        chost[0] = rhost[0] = '\0';
        WideCharToMultiByte(CP_UTF8, 0, host, -1, chost, sizeof(chost), NULL, NULL);
        const char *hp = strstr(redirect, "://");
        hp = hp ? hp + 3 : redirect;
        size_t ri = 0;
        while (*hp && *hp != '/' && *hp != ':' && *hp != '?' && ri + 1 < sizeof(rhost)) {
            char c = *hp++;
            rhost[ri++] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
        }
        rhost[ri] = '\0';
        for (char *q = chost; *q; q++)
            if (*q >= 'A' && *q <= 'Z')
                *q = (char)(*q + 32);
        const char *keep = "";
        if (cookies && cookies[0] && rhost[0] && !strcasecmp(rhost, chost) &&
            !(uc.nScheme == INTERNET_SCHEME_HTTPS && !strncmp(redirect, "http://", 7)))
            keep = cookies;
        depth++;
        int r = app_zl_download(redirect, file, keep, out_size);
        depth--;
        return r;
    }
    return status;
}

/* Decodes an image with WIC and resizes it to a grayscale e-ink bitmap. */
static int wic_gray(const unsigned char *data, size_t len, uint8_t *out, int ow, int oh)
{
    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    int ini = (hr == S_OK || hr == S_FALSE);
    IWICImagingFactory *fac = NULL;
    IWICStream *st = NULL;
    IWICBitmapDecoder *dec = NULL;
    IWICBitmapFrameDecode *fr = NULL;
    IWICBitmapScaler *sc = NULL;
    IWICFormatConverter *conv = NULL;
    int ok = 0;
    hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&fac);
    if (SUCCEEDED(hr))
        hr = fac->lpVtbl->CreateStream(fac, &st);
    if (SUCCEEDED(hr))
        hr = st->lpVtbl->InitializeFromMemory(st, (BYTE *)data, (DWORD)len);
    if (SUCCEEDED(hr))
        hr = fac->lpVtbl->CreateDecoderFromStream(fac, (IStream *)st, NULL, WICDecodeMetadataCacheOnLoad, &dec);
    if (SUCCEEDED(hr))
        hr = dec->lpVtbl->GetFrame(dec, 0, &fr);
    if (SUCCEEDED(hr))
        hr = fac->lpVtbl->CreateBitmapScaler(fac, &sc);
    if (SUCCEEDED(hr))
        hr = sc->lpVtbl->Initialize(sc, (IWICBitmapSource *)fr, (UINT)ow, (UINT)oh, WICBitmapInterpolationModeFant);
    if (SUCCEEDED(hr))
        hr = fac->lpVtbl->CreateFormatConverter(fac, &conv);
    if (SUCCEEDED(hr))
        hr = conv->lpVtbl->Initialize(conv, (IWICBitmapSource *)sc, &GUID_WICPixelFormat8bppGray,
                                      WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeMedianCut);
    if (SUCCEEDED(hr))
        hr = conv->lpVtbl->CopyPixels(conv, NULL, (UINT)ow, (UINT)(ow * oh), out);
    if (SUCCEEDED(hr))
        ok = 1;
    if (conv)
        conv->lpVtbl->Release(conv);
    if (sc)
        sc->lpVtbl->Release(sc);
    if (fr)
        fr->lpVtbl->Release(fr);
    if (dec)
        dec->lpVtbl->Release(dec);
    if (st)
        st->lpVtbl->Release(st);
    if (fac)
        fac->lpVtbl->Release(fac);
    if (ini)
        CoUninitialize();
    return ok;
}

int app_image_fetch(const char *url, uint8_t *out, int out_w, int out_h)
{
    unsigned char *data = NULL;
    size_t len = 0;
    int st = 0;
    for (int attempt = 0; attempt < 2; attempt++) {
        free(data);
        data = NULL;
        len = 0;
        st = wget_binary(url, L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) "
                                  L"Chrome/124.0.0.0 Safari/537.36",
                             3 * 1024 * 1024, &data, &len);
        if (st != 429)
            break;
        Sleep(900); /* rate limited: wait a little, then try once more */
    }
    if (st < 200 || st >= 300 || !data) {
        free(data);
        return 0;
    }
    int ok = wic_gray(data, len, out, out_w, out_h);
    free(data);
    return ok;
}

int app_book_load(const char *file, char ***chapters, char ***titles, int *count)
{
    char path[2048];
    if (!library_path(file, path, sizeof(path), 1))
        return 0;
    return epub_load_book(path, chapters, titles, count) > 0;
}

void app_book_free(char **chapters, int count)
{
    epub_free(chapters, count);
}

int app_book_cover(const char *file, uint8_t *out, int out_w, int out_h)
{
    char path[2048];
    if (!library_path(file, path, sizeof(path), 0))
        return 0;
    unsigned char *img = NULL;
    size_t len = 0;
    if (!epub_cover(path, &img, &len))
        return 0;
    int ok = wic_gray(img, len, out, out_w, out_h);
    free(img);
    return ok;
}

void app_library_delete(const char *file)
{
    char path[2048];
    if (library_path(file, path, sizeof(path), 0))
        DeleteFileA(path);
}

int app_open_comic(const char *file, int start_page, int *page_out, int *pages_out, int *seconds_out)
{
    (void)file;
    (void)start_page;
    if (page_out)
        *page_out = 0;
    if (pages_out)
        *pages_out = 0;
    if (seconds_out)
        *seconds_out = 0;
    return 0;
}

int app_open_external(const char *file)
{
    (void)file;
    return 0; /* the simulator opens only EPUB and TXT with its built-in reader */
}

static int save_file_path(char *out, size_t n)
{
    char exe[MAX_PATH];
    DWORD len = GetModuleFileNameA(NULL, exe, sizeof(exe));
    if (len == 0 || len >= sizeof(exe))
        return 0;
    char *slash = strrchr(exe, '\\');
    if (!slash)
        return 0;
    snprintf(out, n, "%.*sk4ui-sim.save", (int)(slash + 1 - exe), exe);
    return 1;
}

int app_store_get(char *out, int out_size)
{
    if (out_size < 1)
        return -1;
    out[0] = '\0';
    char path[MAX_PATH + 32];
    if (!save_file_path(path, sizeof(path)))
        return -1;
    FILE *f = fopen(path, "rb");
    if (!f)
        return -1;
    size_t n = fread(out, 1, (size_t)out_size - 1, f);
    fclose(f);
    out[n] = '\0';
    return (int)n;
}

int app_store_put(const char *text)
{
    char path[MAX_PATH + 32], tmp[MAX_PATH + 48];
    if (!save_file_path(path, sizeof(path)))
        return 0;
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f)
        return 0;
    size_t n = strlen(text);
    int ok = fwrite(text, 1, n, f) == n;
    if (fflush(f) != 0)
        ok = 0;
    fclose(f);
    if (ok) {
        /* Atomic replace: a crash during the write never corrupts the save. */
        if (!MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            DeleteFileA(path);
            ok = MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING) != 0;
        }
    }
    if (!ok)
        DeleteFileA(tmp);
    return ok;
}

void app_set_clipboard(const char *text)
{
    if (!text || !text[0])
        return;
    int wl = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
    if (wl <= 0)
        return;
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (SIZE_T)wl * sizeof(wchar_t));
    if (!h)
        return;
    wchar_t *dst = (wchar_t *)GlobalLock(h);
    if (!dst) {
        GlobalFree(h);
        return;
    }
    MultiByteToWideChar(CP_UTF8, 0, text, -1, dst, wl);
    GlobalUnlock(h);
    if (OpenClipboard(g_sim_hwnd)) {
        EmptyClipboard();
        if (!SetClipboardData(CF_UNICODETEXT, h))
            GlobalFree(h);
        CloseClipboard();
    } else {
        GlobalFree(h);
    }
}

static int key_from_name(const char *s, Key *k)
{
    if (!strcmp(s, "up")) *k = KEY_UP;
    else if (!strcmp(s, "down")) *k = KEY_DOWN;
    else if (!strcmp(s, "left")) *k = KEY_LEFT;
    else if (!strcmp(s, "right")) *k = KEY_RIGHT;
    else if (!strcmp(s, "select")) *k = KEY_SELECT;
    else if (!strcmp(s, "back") || !strcmp(s, "z")) *k = KEY_BACK;
    else if (!strcmp(s, "keyboard") || !strcmp(s, "e")) *k = KEY_KEYBOARD;
    else if (!strcmp(s, "keyboard_hold")) *k = KEY_KEYBOARD_HOLD;
    else if (!strcmp(s, "menu") || !strcmp(s, "m")) *k = KEY_MENU;
    else if (!strcmp(s, "home") || !strcmp(s, "r")) *k = KEY_HOME;
    else if (!strcmp(s, "sleep") || !strcmp(s, "s")) *k = KEY_SLEEP;
    else if (!strcmp(s, "prev") || !strcmp(s, "pgup") || !strcmp(s, "1")) *k = KEY_PAGE_PREV;
    else if (!strcmp(s, "next") || !strcmp(s, "pgdn") || !strcmp(s, "2")) *k = KEY_PAGE_NEXT;
    else return 0;
    return 1;
}

static int write_pgm(const char *path, const uint8_t *px)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return 0;
    fprintf(f, "P5\n%d %d\n255\n", SCREEN_W, SCREEN_H);
    fwrite(px, 1, (size_t)SCREEN_W * SCREEN_H, f);
    fclose(f);
    return 1;
}

/* ---- Win32 window ---- */

typedef struct {
    App *app;
    Gfx *gfx;
    DWORD clock_base;
} Sim;

static int map_vk(WPARAM vk, int repeat)
{
    switch (vk) {
    case VK_UP: return KEY_UP;
    case VK_DOWN: return KEY_DOWN;
    case VK_LEFT: return KEY_LEFT;
    case VK_RIGHT: return KEY_RIGHT;
    case VK_RETURN:
    case VK_SPACE:
        return repeat ? -1 : KEY_SELECT;
    case 'Z':
        return repeat ? -1 : KEY_BACK;
    case 'E':
        return repeat ? KEY_KEYBOARD_HOLD : KEY_KEYBOARD;
    case 'M':
        return repeat ? -1 : KEY_MENU;
    case 'R':
        return repeat ? -1 : KEY_HOME;
    case 'S':
        return repeat ? -1 : KEY_SLEEP;
    case VK_BACK:
    case VK_ESCAPE:
        return repeat ? -1 : KEY_BACK;
    case VK_TAB:
        return repeat ? -1 : KEY_MENU;
    case 'H':
        return repeat ? -1 : KEY_HOME;
    case VK_PRIOR:
    case '1': /* the "&" key on AZERTY */
    case VK_NUMPAD1:
        return KEY_PAGE_PREV;
    case VK_NEXT:
    case '2': /* the "é" key on AZERTY */
    case VK_NUMPAD2:
        return KEY_PAGE_NEXT;
    default:
        return -1;
    }
}

static void present(HWND hwnd, Sim *sim)
{
    Gfx *g = sim->gfx;
    app_draw(sim->app, g); /* redraw the whole screen before each paint */
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    /* 32-bit DIB: no palette involved, so gray values always show as gray. */
    static uint32_t dib[SCREEN_W * SCREEN_H];
    const uint8_t *px = gfx_pixels(g);
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        uint32_t v = px[i];
        dib[i] = (v << 16) | (v << 8) | v;
    }
    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = SCREEN_W;
    bi.bmiHeader.biHeight = -SCREEN_H; /* top-down */
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    SetDIBitsToDevice(dc, 0, 0, SCREEN_W, SCREEN_H, 0, 0, 0, SCREEN_H, dib, &bi, DIB_RGB_COLORS);
    EndPaint(hwnd, &ps);
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    Sim *sim = (Sim *)GetWindowLongPtr(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_PAINT:
        if (sim)
            present(hwnd, sim);
        return 0;
    case WM_KEYDOWN:
        if (sim) {
            int repeat = (lp & (1 << 30)) != 0;
            int k = map_vk(wp, repeat);
            if (k >= 0) {
                app_key(sim->app, (Key)k);
                print_actions(sim->app);
                InvalidateRect(hwnd, NULL, FALSE);
                UpdateWindow(hwnd);
            }
        }
        return 0;
    case WM_TIMER:
        if (sim && app_tick(sim->app, sim->clock_base ? GetTickCount() - sim->clock_base : 100000)) {
            InvalidateRect(hwnd, NULL, FALSE);
            UpdateWindow(hwnd);
        }
        return 0;
    case WM_ERASEBKGND:
        return 0;
    case WM_DESTROY:
        g_sim_hwnd = NULL;
        sim_log("window closed");
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int main(int argc, char **argv)
{
    static char fonts_buf[2048], wp_buf[2048];
    const char *fonts = "kindle/usb/koreader/fonts/noto";
    const char *wp_dir = "kindle/ui/wallpapers";
    const char *shot = NULL;
    const char *keys = NULL;
    int keep_boot = 0;
    int no_setup = 0;
    int fonts_given = 0, wp_given = 0;
    SetUnhandledExceptionFilter(sim_crash);
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--fonts") && i + 1 < argc) {
            fonts = argv[++i];
            fonts_given = 1;
        } else if (!strcmp(argv[i], "--wallpapers") && i + 1 < argc) {
            wp_dir = argv[++i];
            wp_given = 1;
        }
        else if (!strcmp(argv[i], "--shot") && i + 1 < argc)
            shot = argv[++i];
        else if (!strcmp(argv[i], "--keys") && i + 1 < argc)
            keys = argv[++i];
        else if (!strcmp(argv[i], "--boot"))
            keep_boot = 1;
        else if (!strcmp(argv[i], "--no-setup"))
            no_setup = 1;
    }

    /* When started from another folder (shortcut, Explorer), find fonts and
     * wallpapers next to the project instead of relative to the cwd. */
    if (!fonts_given && !file_exists(fonts) &&
        exe_sibling(fonts_buf, sizeof(fonts_buf), "..\\..\\..\\kindle\\usb\\koreader\\fonts\\noto"))
        fonts = fonts_buf;
    if (!wp_given && !file_exists(wp_dir) &&
        exe_sibling(wp_buf, sizeof(wp_buf), "..\\..\\..\\kindle\\ui\\wallpapers"))
        wp_dir = wp_buf;
    Gfx *gfx = gfx_create(fonts);
    AppModel model = sim_model();
    if (no_setup)
        model.setup_done = 1;
    load_wallpapers(wp_dir, &model);
    App *app = app_create(&model);
    if (!gfx || !app) {
        fprintf(stderr, "out of memory\n");
        return 1;
    }
    app_tick(app, 100000);

    if (shot) {
        if (!keep_boot)
            app_tick(app, 103000); /* skip the boot screen in screenshots */
        if (keys) {
            char buf[4096];
            snprintf(buf, sizeof(buf), "%s", keys);
            char *tok = strtok(buf, ",");
            while (tok) {
                Key k;
                if (key_from_name(tok, &k)) {
                    app_key(app, k);
                    app_draw(app, gfx); /* refresh the screen state (word boxes...) */
                }
                tok = strtok(NULL, ",");
            }
        }
        app_draw(app, gfx);
        print_actions(app);
        int ok = write_pgm(shot, gfx_pixels(gfx));
        if (!ok) {
            fprintf(stderr, "cannot write %s\n", shot);
            return 1;
        }
        printf("wrote %s\n", shot);
        gfx_destroy(gfx);
        app_destroy(app);
        return 0;
    }

    {
        char cwd[1024] = "";
        GetCurrentDirectoryA(sizeof(cwd) < 1024 ? sizeof(cwd) : 1024, cwd);
        sim_logf("start cwd=%s fonts=%s wallpapers=%s", cwd, fonts, wp_dir);
    }
    HINSTANCE inst = GetModuleHandle(NULL);
    SetProcessDPIAware(); /* 1 pixel = 1 pixel on scaled displays */
    WNDCLASSW wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = L"K4UISim";
    wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
    RegisterClassW(&wc);

    RECT rc = {0, 0, SCREEN_W, SCREEN_H};
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRect(&rc, style, FALSE);
    /* Short enough to stay readable in the 600 px title bar: the page keys come first. */
    const wchar_t *title =
        L"Kindle 4 - 1/2 ou PgPrec/PgSuiv : pages \xC2\xB7 Z : Retour \xC2\xB7 R : Maison";
    HWND hwnd = CreateWindowW(L"K4UISim", title, style, CW_USEDEFAULT, CW_USEDEFAULT,
                              rc.right - rc.left, rc.bottom - rc.top, NULL, NULL, inst, NULL);
    if (!hwnd) {
        fprintf(stderr, "cannot create window\n");
        return 1;
    }
    g_sim_hwnd = hwnd;
    static Sim sim;
    sim.app = app;
    sim.gfx = gfx;
    sim.clock_base = GetTickCount() - 100000; /* app time follows the real clock */
    SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR)&sim);
    SetTimer(hwnd, 1, 100, NULL);
    ShowWindow(hwnd, SW_SHOWNORMAL);
    UpdateWindow(hwnd);
    sim_logf("window shown wallpapers=%d", model.n_wallpapers);

    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    sim_log("exit normal");
    gfx_destroy(gfx);
    app_destroy(app);
    return 0;
}
