/* Interface state and drawing for the Kindle 4 home screen. No platform code here:
 * the simulator and, later, the Kindle provide keys, clock and data. */
#ifndef APP_H
#define APP_H

#include <stdint.h>

#include "gfx.h"

#define K4UI_VERSION "1.3.1"
#define MAX_BOOKS 96
#define MAX_WALLPAPERS 96
#define WP_THUMB_W 123
#define WP_THUMB_H 164

typedef struct {
    char title[96];
    char author[64];
    char chapter[64]; /* current chapter, e.g. "Chapitre 7" */
    int progress;     /* 0..100 */
    const char *collection; /* may be NULL */
    const char *folder;     /* may be NULL */
    const char *tags;       /* may be NULL */
    int favorite;
    int english;            /* 1 = book text in English (translation mode can turn it to French) */
    int rating;             /* 0..5 stars given by the reader, 0 = not rated */
    int downloaded;         /* 1 = EPUB/TXT file added from the online library */
    char file[256];         /* file name inside kindle/ui/library when downloaded */
    int total_pages;        /* last known page count of the book, 0 = unknown */
} Book;

typedef struct {
    char when[48]; /* "Aujourd'hui 18:30" (display label, kept up to date) */
    char title[96];
    int year, month, day; /* month 1..12; day 1..31 */
    int hour, minute;     /* -1 hour = all day */
} Event;

typedef struct {
    char title[96];
    int done;
    int year, month, day; /* 0 = no date set */
    int hour, minute;
    int notif;            /* 1 = remind the reader at that date and time */
    int notified;         /* reminder already shown */
} Task;

/* Weather icon on the top bar. */
typedef enum {
    WEATHER_SUN = 0,
    WEATHER_CLOUD = 1,
    WEATHER_MOON = 2,
} WeatherKind;

/* What the platform knows: status bar values and the library. */
typedef struct {
    const char *time;   /* "10:42" */
    const char *date;   /* "ven. 26 déc." */
    const char *battery; /* "78 %" */
    int battery_pct;    /* 0..100, fills the icon */
    int charging;
    int wifi;      /* 0 = Wi-Fi off (crossed icon), 1 = on */
    int wifi_bars; /* 0..4 lit bars of the Wi-Fi icon */
    int airplane;  /* 1 = airplane mode: Wi-Fi icon crossed */
    int time_local; /* 1 = time is already local time: no time zone is added */
    int setup_done;          /* 0 = first start: show the setup */
    int streak;              /* reading days in a row before today */
    int today_year, today_month, today_day; /* local date given by the platform */
    const Book *books;
    int nbooks;
    const Event *events;
    int nevents;
    const Task *tasks;
    int ntasks;
    /* Sleep-screen wallpapers: each points to SCREEN_W * SCREEN_H gray pixels. */
    const uint8_t *wallpapers[MAX_WALLPAPERS];
    /* Optional WP_THUMB_W x WP_THUMB_H thumbnails for the wallpaper list (may be NULL). */
    const uint8_t *wallpaper_thumbs[MAX_WALLPAPERS];
    int n_wallpapers;
} AppModel;

/* Kindle 4 buttons: 5-way, Back, Menu, Keyboard, Home, and the physical page buttons. */
typedef enum {
    KEY_UP,
    KEY_DOWN,
    KEY_LEFT,
    KEY_RIGHT,
    KEY_SELECT,
    KEY_BACK,
    KEY_KEYBOARD,
    KEY_KEYBOARD_HOLD, /* keyboard button held down */
    KEY_MENU,
    KEY_HOME,
    KEY_SLEEP,
    KEY_PAGE_PREV,
    KEY_PAGE_NEXT,
} Key;

typedef struct App App;

App *app_create(const AppModel *model);
void app_destroy(App *a);
void app_key(App *a, Key key);
/* Advances timers (toast). Returns 1 when something on screen changed. */
int app_tick(App *a, uint32_t now_ms);
uint32_t app_now_ms(App *a);
void app_draw(App *a, Gfx *g);

/* Actions the platform must carry out (the simulator prints them; the Kindle will
 * open KOReader or run a command). Returns 1 and copies the text when one is ready. */
int app_take_action(App *a, char *out, int out_size);

/* Online services and local store, provided by the platform. The simulator uses
 * WinHTTP, a save file next to the exe and the Windows clipboard. */
/* HTTP GET: returns the body length (>= 0) on success, -2 for HTTP 404, -1 on error. */
int app_http_get(const char *url, char *out, int out_size);
/* Web browser GET: follows redirects, accepts any web page (HTML, text).
 * Returns the HTTP status (200..299) or -1 on a network error; final_url receives
 * the URL after redirects. */
int app_browser_get(const char *url, char *out, int out_size, char *final_url, int final_url_size);
/* HTTP POST of a form body: returns the body length (>= 0) on success, -1 on error. */
int app_http_post(const char *url, const char *body, char *out, int out_size);
/* Repaints the screen now when a window exists (shows a busy message before a request). */
void app_flush(void);
/* Reads the save file (translations, dictionary, vocabulary, position); returns bytes or -1. */
int app_store_get(char *out, int out_size);
/* Replaces the save file; returns 1 when written. */
int app_store_put(const char *text);
/* Copies UTF-8 text to the clipboard. */
void app_set_clipboard(const char *text);

/* Wallpaper manager: lists PNG files ready to import, copies one into the
 * wallpaper folder, deletes a wallpaper by its current index, and rescans the
 * folder (filling out with the new image pointers). */
int app_wallpaper_list(char names[][64], int max);
int app_wallpaper_find(const char *name);
int app_wallpaper_import(const char *name);
int app_wallpaper_delete(int index);
int app_wallpapers_reload(const uint8_t **out, const uint8_t **thumbs, int max);
/* Alpha plane of a wallpaper with transparent pixels (600x800), or NULL when
 * the image is opaque. Only the currently loaded wallpaper has one on Kindle. */
const uint8_t *app_wallpaper_alpha(int index);

/* Online library (Z-Library API) and downloaded books. */
/* JSON request: method "GET" or "POST"; body is a form body or NULL; cookies
 * are "remix_userid=...; remix_userkey=..." or empty. Returns the HTTP status,
 * -1 on a network error or -2 when the request hung until the deadline; out
 * receives the NUL-terminated response body. */
int app_zl_api(const char *url, const char *method, const char *body, const char *cookies, char *out, int out_size);
/* Downloads a file into the library folder under the given base name.
 * Returns the HTTP status or -1; out_size receives the written byte count. */
int app_zl_download(const char *url, const char *file, const char *cookies, int *out_size);
/* Fetches an image URL and decodes it as grayscale out_w x out_h pixels.
 * Returns 1 on success. */
int app_image_fetch(const char *url, uint8_t *out, int out_w, int out_h);
/* Loads a downloaded book (EPUB or TXT) from the library folder, with one
 * optional title per chapter. */
int app_book_load(const char *file, char ***chapters, char ***titles, int *count);
void app_book_free(char **chapters, int count);
/* Decodes the cover image inside an EPUB as grayscale out_w x out_h pixels.
 * Returns 1 on success. */
int app_book_cover(const char *file, uint8_t *out, int out_w, int out_h);
/* Removes a downloaded book file from the library folder. */
void app_library_delete(const char *file);
/* Total size in bytes of the book files stored in the library folder. */
long app_library_bytes(void);
/* Real size and free space of the user storage (/mnt/us), in mebibytes. */
long app_storage_total_mb(void);
long app_storage_free_mb(void);
/* Opens a book the built-in reader cannot read (MOBI, AZW3, PDF...) with the
 * platform reader. Returns 1 when the platform took over the hand-off. */
int app_open_external(const char *file);
/* Shows a comic (AZW3/MOBI with images) page by page in the built-in viewer.
 * start_page is the page to show first (0-based). Returns 1 when the file is a
 * comic and was displayed; page_out receives the page reached when closed,
 * pages_out the total page count and seconds_out the time spent reading. */
int app_open_comic(const char *file, int start_page, int *page_out, int *pages_out, int *seconds_out);
/* Refreshes the clock, battery and Wi-Fi status from the platform. */
void app_refresh_status(App *a, const AppModel *m);
/* Writes the current state to the save file now. */
void app_save(App *a);

#endif
