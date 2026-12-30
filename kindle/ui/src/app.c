#include "app.h"

#include "lang.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <ctype.h>

/* ---- layout ---- */
#define TAB_Y 716   /* top of the tab bar; the content area ends here */
#define CONTENT_TOP 141     /* first list row: right under the heading line (y = 140) */
#define CONTENT_BOT TAB_Y   /* last list row reaches the tab bar */
#define CONTENT_H (CONTENT_BOT - CONTENT_TOP)
#define BODY_TOP 150
#define BOOK_ROW_H 94
#define BOOK_VIS 6
#define EVENT_ROW_H 94
#define EVENT_VIS 6
#define TASK_ROW_H 84
#define TASK_VIS 6
#define APP_ROW_H 78   /* smallest Apps list row */
#define APP_VIS 6      /* Apps grid: 6 tiles visible (2 columns x 3 rows) */
#define APPS_GRID_COLS 2
#define APPS_GRID_ROWS 3
#define APP_NOTES_MAX 16
#define APP_NOTE_LEN 160
#define APP_WX_DAYS 3
#define WX_PLACES_MAX 8   /* city matches offered after typing a city name */
#define RD_PICK_MAX 360
#define SET_ROW_H 68
#define TROPHY_VIS 8
#define MSTAT_MAX 36
#define TROPHY_ROW_H 68
#define CH_UNDO_MAX 24
#define TASK_MENU_ROWS 5
#define AGENDA_MENU_ROWS 3
#define BR_PAGE_TOP 196 /* first line under the browser address bar */
#define MAX_FOLDERS 6       /* folders in the library (grid still fits below them) */
#define FOLDER_ROW_H 56     /* folder row height above the grid */
#define FOLDER_VIS 8        /* rows of the folder book checklist */
#define BKF_VIS 6           /* rows of the book folder picker (above its two buttons) */

/* Online library list sources (App.zl_list). */
#define ZL_SRC_POPULAR 0
#define ZL_SRC_SEARCH 1
#define ZL_SRC_RECO 2    /* personalized recommendations from the account favorites */
#define ZL_SRC_LIBRARY 3 /* books saved in the Z-Library account (My Library) */
#define ZL_SRC_DOWNLOADS 4 /* download history of the Z-Library account */
#define BOOKS_GRID_COLS 3   /* covers per row in grid view */
#define RD_MARK_MAX 8       /* bookmarks, highlights or notes per book */
#define RD_LANG_COUNT 12    /* languages offered by the online translator */
#define RD_TR_CACHE 16      /* translated short texts kept in memory */
#define RD_XL_CACHE 12      /* translated chapters kept in memory */
#define RD_MAX_CHAPTERS 400 /* chapters of an opened EPUB/TXT book */
#define RD_DICT_CACHE 20    /* dictionary entries kept in memory */
#define RD_HIST_MAX 12      /* recent dictionary lookups */
#define RD_VOCAB_MAX 24     /* saved vocabulary words */
#define RD_XRAY_MAX 8       /* X-Ray entries computed from the book text */
#define RD_PAGE_WORDS 8     /* words of the page offered in the dictionary */
#define RD_STORE_BUF 1048576 /* save file: translations, dictionary, wiki, notes, vocabulary, position */

#define MAX_EVENTS 16
#define MAX_TASKS 16

#define ACTION_MAX 16
#define ACTION_LEN 160

/* ---- tabs ---- */
typedef enum {
    TAB_HOME = 0,
    TAB_BOOKS = 1,
    TAB_LIBRARY = 2,
    TAB_APPS = 3,
    TAB_SETTINGS = 4,
    TAB_COUNT = 5,
} TabId;

/* Sub screens: tab chooser, Home widget editor, Home and Mes livres customization,
 * the book checklist of a folder, the folder picker of a book and the Apps options. */
enum { SUB_NONE = 0, SUB_TABS = 1, SUB_WIDGETS = 2, SUB_CUSTOMIZE = 3, SUB_BOOKSCUST = 4, SUB_FOLDERBOOKS = 5,
       SUB_BOOKFOLDERS = 6, SUB_APPS_CUST = 7, SUB_APPS_VIS = 8, SUB_APPS_HELP = 9 };

/* Screen outside the tabs: a book, an app, the agenda, the tasks, the trophies
 * and the real apps (notes, calculator, clock, weather, browser, dictionary,
 * translator, Wikipedia, wallpapers, chess, sudoku, minesweeper, snake). */
enum { OPEN_NONE = 0, OPEN_BOOK = 1, OPEN_APP = 2, OPEN_AGENDA = 3, OPEN_TASKS = 4, OPEN_TROPHIES = 5,
       OPEN_NOTES = 6, OPEN_CALC = 7, OPEN_CLOCK = 8, OPEN_WEATHER = 9, OPEN_BROWSER = 10,
       OPEN_DICT = 11, OPEN_TRANSLATE = 12, OPEN_WIKI = 13, OPEN_WALLPAPER = 14, OPEN_CHESS = 15,
       OPEN_SUDOKU = 16, OPEN_MINES = 17, OPEN_SNAKE = 18 };

/* Reader menu screens (Menu button inside a book). RDM_CLOSED = reading. */
enum {
    RDM_CLOSED = 0, RDM_MAIN, RDM_GOTO, RDM_TOC, RDM_BOOKMARKS, RDM_NOTES, RDM_SEARCH,
    RDM_DICT, RDM_DICT_WORD, RDM_HISTORY, RDM_VOCAB, RDM_TRANSLATE, RDM_LANGS, RDM_XRAY,
    RDM_READSET, RDM_PROGRESS, RDM_SYNC, RDM_HELP, RDM_WIKI,
};

/* Language offered by the online translator: API code and native name. */
typedef struct {
    const char *code;
    const char *name;
} RdLang;

/* Memo of a translated short text (definition, word, gloss). */
typedef struct {
    char src[6], tgt[6];
    char *in, *out;
} RdTrMemo;

/* Chapter translated by the online translator and saved in the store. */
typedef struct {
    int kind;     /* 0 = French sample book, 1 = English sample book */
    int ch, lang; /* chapter and target language index */
    int provider; /* 1 Google, 2 MyMemory, 3 loaded from the save file */
    char *text;
} RdXlate;

/* Real dictionary entry returned by the online dictionary. */
typedef struct {
    char word[32], lang[6];
    char pos[24], phon[48];
    char def[900];     /* up to 3 definitions, one per line (Wiktionary data, English) */
    char example[260];
    char tr[900], tr_lang[6];   /* definitions in the main dictionary language */
    char tr2[900], tr2_lang[6]; /* definitions in the secondary dictionary language */
    char wtr[96], wtr_lang[6];  /* headword translated (Traduction setting) */
    char wtitle[64], wdesc[220], wext[1000]; /* Wikipedia summary fallback */
    int state;                  /* 1 found, 2 not found, 3 offline or network error */
    int wiki_state;             /* 0 not fetched, 1 found, 2 not found, 3 error */
    unsigned used;              /* last use stamp, for eviction */
} RdDict;

/* A word of the displayed page, with its box, for the word targeting cursor. */
typedef struct {
    char norm[32];
    int x, w, base, asc, desc, col, row;
} RdPickWord;

/* X-Ray entry computed from the book text. */
typedef struct {
    char word[32];
    char kind[16]; /* French key: Personnage or Terme */
    int count, chapter, off;
} RdXray;

/* One city match from the online geocoding, with its department or region. */
typedef struct {
    char name[64];
    char label[64];  /* "Saint-Étienne (Loire)" when a department is known */
    char detail[160]; /* "Loire · Auvergne-Rhône-Alpes · France" */
    double lat, lon;
} WxPlace;

/* Options menu (Menu button) on Mes livres: a folder row, a book, or the library
 * itself; on Apps: the Apps options menu. */
enum { MCTX_NONE = 0, MCTX_FOLDER = 1, MCTX_BOOK = 2, MCTX_LIBRARY = 3, MCTX_APPS = 4 };

/* Apps page entries. open = screen shown when the entry is chosen. */
typedef struct {
    const char *name;
    const char *desc;
    uint8_t open;
} AppEntry;

#define APP_COUNT 16
/* App indices in APPS (also used for display order and saved recent apps):
 * only the seven kept apps plus the browser, dictionary, translator, Wikipedia,
 * wallpaper manager and the four games. */
enum { APP_AGENDA = 0, APP_TACHES, APP_BLOC_NOTES, APP_CALC, APP_HORLOGE, APP_METEO, APP_TROPHIES,
       APP_BROWSER, APP_DICTIONARY, APP_TRANSLATOR, APP_WIKIPEDIA, APP_WALLPAPER, APP_CHESS, APP_SUDOKU,
       APP_MINES, APP_SNAKE };
static const AppEntry APPS[APP_COUNT] = {
    {"Agenda", "\xC3\x89" "v\xC3\xA9nements \xC3\xA0 venir", OPEN_AGENDA},
    {"T\xC3\xA2" "ches", "Liste de t\xC3\xA2" "ches", OPEN_TASKS},
    {"Bloc-notes", "Prendre des notes", OPEN_NOTES},
    {"Calculatrice", "Calculs simples", OPEN_CALC},
    {"Horloge", "Heure et minuteur", OPEN_CLOCK},
    {"M\xC3\xA9t\xC3\xA9o", "Pr\xC3\xA9visions", OPEN_WEATHER},
    {"Troph\xC3\xA9" "es", "Collection de troph\xC3\xA9" "es", OPEN_TROPHIES},
    {"Navigateur", "Web et recherche", OPEN_BROWSER},
    {"Dictionnaire", "D\xC3\xA9" "finitions en ligne", OPEN_DICT},
    {"Traducteur", "Traduire un texte", OPEN_TRANSLATE},
    {"Wikip\xC3\xA9" "dia", "Articles et recherche", OPEN_WIKI},
    {"Fonds d\xE2\x80\x99" "\xC3\xA9" "cran", "G\xC3\xA9rer les images de veille", OPEN_WALLPAPER},
    {"\xC3\x89" "checs", "Jouer contre l\xE2\x80\x99" "ordinateur", OPEN_CHESS},
    {"Sudoku", "Grilles de sudoku", OPEN_SUDOKU},
    {"D\xC3\xA9" "mineur", "D\xC3\xA9" "mineur classique", OPEN_MINES},
    {"Snake", "Le serpent classique", OPEN_SNAKE},
};

#define BR_URL_LEN 300      /* browser: URL buffer length */
#define BR_HIST_MAX 24      /* browser: back / forward history */
#define BR_LINKS_MAX 60     /* browser: links kept per page */
#define BR_LINE_MAX 600     /* wrapped lines kept for a text view */
#define SN_MAX 400          /* snake: longest possible body (20 x 20 grid) */

/* Widgets that can be added to the Home screen, in catalog order. */
enum { HW_AGENDA = 0, HW_TASKS, HW_NOTES, HW_WEATHER, HW_TROPHIES, HW_STORAGE, HW_BATTERY, HW_COUNT };
#define HOME_GRID_MAX_ROWS 16 /* rows available to the widget grid */
/* Rows of the Home customization menu ("Personnaliser"). */
enum { CUST_COVER = 0, CUST_WIDGETS, CUST_STATS, CUST_COUNT };
/* Rows of the Mes livres customization menu ("Personnaliser"). */
enum { BC_DURATION = 0, BC_COVER, BC_LAYOUT, BC_SORT, BC_FILTER, BC_COUNT };
/* Rows of the Apps customization menu ("Personnaliser"). */
enum { AC_ICONS = 0, AC_DESC, AC_LAYOUT, AC_SORT, AC_VISIBLE, AC_RESET, AC_COUNT };

/* Trophies (game layer): 32 badges based on the reading streak, pages read,
 * reading time, books, words, pages turned and annotations. */
enum { TM_STREAK = 0, TM_PAGES, TM_MINUTES, TM_STARTED, TM_FINISHED, TM_WORDS, TM_TURNS, TM_BOOKMARKS, TM_HIGHLIGHTS, TM_NOTES };
enum { TS_STREAK1 = 0, TS_STREAK, TS_PAGES, TS_MIN, TS_HOUR1, TS_HOURS, TS_STARTED1, TS_STARTED, TS_DONE1, TS_DONE, TS_WORDS, TS_TURNS, TS_BOOKMARK, TS_HIGHLIGHT, TS_NOTE };
typedef struct {
    uint8_t metric; /* value compared to target */
    uint8_t style;  /* how the name is written */
    uint32_t target;
} TrophyDef;

static const TrophyDef TROPHIES[] = {
    {TM_STREAK, TS_STREAK1, 1},   {TM_STREAK, TS_STREAK, 3},    {TM_STREAK, TS_STREAK, 7},
    {TM_STREAK, TS_STREAK, 14},   {TM_STREAK, TS_STREAK, 30},   {TM_STREAK, TS_STREAK, 50},
    {TM_STREAK, TS_STREAK, 100},  {TM_PAGES, TS_PAGES, 10},     {TM_PAGES, TS_PAGES, 100},
    {TM_PAGES, TS_PAGES, 500},    {TM_PAGES, TS_PAGES, 1000},   {TM_PAGES, TS_PAGES, 5000},
    {TM_MINUTES, TS_MIN, 10},     {TM_MINUTES, TS_HOUR1, 60},   {TM_MINUTES, TS_HOURS, 300},
    {TM_MINUTES, TS_HOURS, 600},  {TM_MINUTES, TS_HOURS, 1440}, {TM_STARTED, TS_STARTED1, 1},
    {TM_STARTED, TS_STARTED, 10}, {TM_FINISHED, TS_DONE1, 1},   {TM_FINISHED, TS_DONE, 5},
    {TM_FINISHED, TS_DONE, 10},   {TM_WORDS, TS_WORDS, 1000},   {TM_WORDS, TS_WORDS, 10000},
    {TM_WORDS, TS_WORDS, 100000}, {TM_WORDS, TS_WORDS, 1000000}, {TM_TURNS, TS_TURNS, 10},
    {TM_TURNS, TS_TURNS, 100},    {TM_TURNS, TS_TURNS, 1000},   {TM_BOOKMARKS, TS_BOOKMARK, 1},
    {TM_HIGHLIGHTS, TS_HIGHLIGHT, 1}, {TM_NOTES, TS_NOTE, 1},
};
#define TROPHY_COUNT ((int)(sizeof(TROPHIES) / sizeof(TROPHIES[0])))
#define HOME_SEL_NONE (-1) /* resting Home: nothing highlighted yet */
#define MENU_LINK_X 576    /* right edge of the "Menu / Options" text, top right of Home and Mes livres */
#define MENU_LINK_Y 104    /* baseline of that text */
#define HOME_SIDE_X 376    /* right column of Home: the streak / trophies card */
#define HOME_SIDE_W 196
#define HOME_STREAK_Y 140  /* top of the streak / trophies card, below the text */
#define HOME_STREAK_H 110
#define HOME_PAD 20              /* left/right margin of the Home page */
#define HOME_FRAME_Y 268         /* top of the reading frame (content coordinates) */
#define HOME_FRAME_H 286         /* reading frame height with the stats boxes */
#define HOME_FRAME_H_PLAIN 180   /* reading frame height without the stats boxes */
#define HOME_COLS 3              /* widgets per row on Home */
#define HOME_WIDGET_W 180
#define HOME_WIDGET_H 142
#define HOME_WIDGET_GAP 10
#define HOME_ROW_STEP (HOME_WIDGET_H + HOME_WIDGET_GAP)
#define HOME_TOP 48              /* top of the Home viewport (below the status bar) */
#define HOME_VIEW_H (TAB_Y - HOME_TOP)

static const char *WIDGET_NAMES[HW_COUNT] = {
    "Agenda", "T\xC3\xA2" "ches", "Notes", "M\xC3\xA9t\xC3\xA9o", "Troph\xC3\xA9" "es", "Stockage", "Batterie",
};

/* Cities offered by the setup and the "Lieu" setting (weather). */
static const char *CITIES[] = {
    "Paris", "Marseille", "Lyon", "Toulouse", "Nice", "Nantes", "Montpellier", "Strasbourg",
    "Bordeaux", "Lille", "Rennes", "Reims", "Toulon", "Grenoble", "Dijon", "Angers",
    "Gen\xC3\xA8" "ve", "Bruxelles", "Londres", "Berlin", "Madrid", "Rome", "Lisbonne",
    "Montr\xC3\xA9" "al", "New York", "Tokyo", "Dakar", "Casablanca", "Amsterdam", "Vienne",
    "Ottawa", "Moscou",
};
#define CITY_COUNT ((int)(sizeof(CITIES) / sizeof(CITIES[0])))

/* Time zone index (into TZ_OFF) of each city, same order as CITIES. */
static const int CITY_TZ[] = {
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 2, 3, 3, 3, 2, 1, 1, 6, 2, 2, 3, 3, 1, 5,
};

/* Languages offered by the Langue setting. */
static const char *LANGUAGES[] = {
    "Fran\xC3\xA7" "ais", "English", "Espa\xC3\xB1" "ol", "Deutsch", "Italiano", "Portugu\xC3\xAAs",
};
#define LANG_COUNT ((int)(sizeof(LANGUAGES) / sizeof(LANGUAGES[0])))

/* First-start setup steps. */
typedef enum {
    SETUP_WELCOME = 0,
    SETUP_LANG,
    SETUP_COUNTRY,
    SETUP_CITY,
    SETUP_NAME,
    SETUP_CLOCK,
    SETUP_DATEFMT,
    SETUP_THEME,
    SETUP_TEXTSIZE,
    SETUP_CONTRAST,
    SETUP_SLEEPROT,
    SETUP_END,
    SETUP_STEPS,
} SetupStep;
#define SETUP_VIS 5
#define SETUP_ROW_H 64

typedef enum {
    SORT_RECENT = 0,
    SORT_TITLE = 1,
    SORT_AUTHOR = 2,
} SortMode;

/* How often the sleep-screen wallpaper changes. */
typedef enum {
    WP_EVERY_SLEEP = 0,
    WP_DAILY = 1,
    WP_WEEKLY = 2,
    WP_FIXED = 3,
} WallpaperMode;

/* Number of recent wallpapers not shown again right away. */
#define WP_HIST 16

#define SET_VIS 8
#define CAT_ROW_H 84
#define CAT_VIS 6
#define SET_STATE_MAX 200

/* Every drawing color comes from here, so a dark theme is only another set of values. */
typedef struct {
    uint8_t bg;           /* page background (white in the light theme) */
    uint8_t ink;          /* main text, lines, fills (black in the light theme) */
    uint8_t sub;          /* secondary text: authors, values, dates */
    uint8_t muted;        /* small labels */
    uint8_t line;         /* thin separators */
    uint8_t head_line;    /* line under the page heading */
    uint8_t bar_bg;       /* status, tab bar and sleep bars */
    uint8_t track;        /* progress bar background */
    uint8_t sel_bg;       /* selected row background */
    uint8_t sel_ink;      /* selected row text */
    uint8_t sel_sub;      /* selected row secondary text */
    uint8_t sel_track;    /* progress bar background on a selected row */
    uint8_t thumb;        /* scrollbar */
    uint8_t wifi_off;     /* Wi-Fi icon when off */
} Theme;

static const Theme THEME_LIGHT = {
    .bg = 255, .ink = 0, .sub = 95, .muted = 40, .line = 200, .head_line = 180,
    .bar_bg = 238, .track = 212, .sel_bg = 0, .sel_ink = 255, .sel_sub = 198,
    .sel_track = 78, .thumb = 120, .wifi_off = 150,
};

static const Theme THEME_DARK = {
    .bg = 0, .ink = 255, .sub = 190, .muted = 210, .line = 60, .head_line = 85,
    .bar_bg = 28, .track = 72, .sel_bg = 255, .sel_ink = 0, .sel_sub = 70,
    .sel_track = 185, .thumb = 150, .wifi_off = 115,
};

/* One month of reading, kept for the Wrapped and the yearly Bilan. */
typedef struct {
    int year, month;   /* month 1..12 */
    int minutes;       /* reading time */
    int pages;         /* pages shown in the reader */
    int words;         /* words on those pages */
    int turns;         /* pages turned */
    int started;       /* books opened for the first time */
    int finished;      /* books finished (100 %) */
    int days;          /* distinct days with reading */
    int last_day;      /* day of month of the last reading day */
    int top_minutes;   /* minutes of the most read book this month */
    char top_title[96]; /* title of the most read book this month */
} MonthStat;

struct App {
    AppModel m;
    Book books[MAX_BOOKS];
    int base_books;        /* sample books given by the platform (downloaded ones follow) */
    int order[MAX_BOOKS]; /* library order after sorting */
    Event events[MAX_EVENTS];
    int nevents;
    Task tasks[MAX_TASKS];
    int ntasks;

    int tab;        /* current TabId */
    int sub;        /* SUB_TABS while choosing the visible tabs */
    int tab_on[TAB_COUNT];
    int sel;        /* selected row/card on the current page */
    int scroll;     /* first visible row of the current list, or Home scroll in pixels */
    int home_cover; /* Home reading frame shows the book cover */
    int home_stats; /* Home reading frame shows the four stats boxes */
    int lib_duration; /* Mes livres: show the reading duration of each book */
    /* Folders: names sorted A-Z; bit i of book_folders[b] = book b is in folder i. */
    char folders[MAX_FOLDERS][40];
    int n_folders;
    uint8_t book_folders[MAX_BOOKS];
    int lib_folder;      /* folder shown in Mes livres, -1 = the library list */
    char lib_query[48];  /* Mes livres search text, "" = no search */
    int folder_target;   /* folder edited in the checklist or renamed, -1 = none */
    uint8_t folder_marks[MAX_BOOKS]; /* books ticked in the folder checklist */
    int folder_book;     /* book edited in the folder picker, -1 = none */
    uint8_t folder_pick[MAX_FOLDERS]; /* folders ticked in the folder picker */
    int folder_sel;      /* Mes livres cursor saved while the folder picker is open */
    int folder_scroll;   /* Mes livres scroll saved while the folder picker is open */
    /* Game layer: reading streak, counters and unlocked trophies. */
    int streak;       /* consecutive reading days (today counted once read) */
    int read_today;   /* 1 once today's reading is counted */
    int rd_turns;     /* pages turned in the reader */
    int stat_bookmarks, stat_highlights, stat_notes;
    uint32_t trophy_bits[(TROPHY_COUNT + 31) / 32];
    int trophies_unlocked;
    int toast_trophy; /* the current toast is a trophy notification */
    uint8_t widgets[HW_COUNT]; /* active Home widget kinds, in reading order (row, then column) */
    int n_widgets;
    int8_t wg_col[HW_COUNT], wg_row[HW_COUNT]; /* grid cell of each widget kind */
    uint8_t wg_w[HW_COUNT], wg_h[HW_COUNT];    /* size in cells: 1..3 columns, 1..2 rows */
    uint8_t wg_opt[HW_COUNT];                  /* per-widget option: see key_widget_menu */
    int wg_menu_kind;  /* widget whose options window is open, -1 = none */
    int wg_menu_sel;
    int wg_move;       /* widget being moved on Home, -1 = none */
    int wg_move_col, wg_move_row; /* position before the move, for Back */
    SortMode sort;
    int wifi;
    int airplane;
    int tab_labels; /* show the tab names under the icons */
    int dark;       /* dark theme on/off */
    int contrast;   /* 0 soft, 1 normal, 2 strong */
    int set_cat;    /* settings category open, -1 = category list */
    int set_cat_sel;
    uint8_t set_state[SET_STATE_MAX];
    int open;       /* OPEN_NONE, OPEN_BOOK, OPEN_APP, OPEN_AGENDA, OPEN_TASKS, OPEN_TROPHIES */
    int open_sel;   /* selected row of the open agenda or tasks list */
    int open_scroll;
    char open_title[96];
    char open_chapter[64];

    int setup;      /* 1 while the first-start setup runs */
    int setup_step; /* SetupStep */
    int setup_sel;  /* highlighted choice in the current step */
    int setup_committed; /* choice already saved for the current step */
    char location[64];

    /* Regional and display state changed by settings. */
    int lang;       /* 0 = Français, 1 = English */
    int country;    /* index in COUNTRIES */
    int city;       /* index in CITIES */
    int city_custom; /* 1 = city typed on the keyboard for the weather */
    char user_name[32];
    /* Books removed from Mes livres whose file is in documents/ (k4ui never
     * deletes those files): their names stay here so they remain hidden. */
    char ignored[MAX_BOOKS][256];
    int n_ignored;

    /* Reading position and annotations. */
    int rd_chapter;
    int rd_page;
    int rd_total_pages; /* pages in the chapter, filled while drawing */
    int rd_refresh_count;
    /* Page markers are book-wide lists so several pages can be marked and
     * reached from the reader menu. */
    int rd_bm_n;
    int rd_bm_ch[RD_MARK_MAX], rd_bm_pg[RD_MARK_MAX];
    int rd_hl_n;
    int rd_hl_ch[RD_MARK_MAX], rd_hl_pg[RD_MARK_MAX];
    int rd_note_n;
    int rd_note_ch[RD_MARK_MAX], rd_note_pg[RD_MARK_MAX];
    char rd_notes[RD_MARK_MAX][80];
    int rd_saved_book, rd_saved_ch, rd_saved_pg; /* last position, for resume */
    char rd_last_word[32];
    /* Real date given by the platform (Agenda, Tasks, home, statistics). */
    int today_y, today_m, today_d;
    char rd_last_date[12]; /* yyyy-mm-dd of the last reading day, for the streak */
    /* Per-book reading position, progress and statistics. */
    int rd_last_book; /* last book opened, -1 = none */
    int rd_bk_ch[MAX_BOOKS], rd_bk_pg[MAX_BOOKS], rd_bk_pct[MAX_BOOKS];
    int bk_minutes[MAX_BOOKS];
    int stat_minutes, stat_pages, stat_words;
    int rd_clock_last, rd_read_ms; /* reading time accumulator */
    int rd_count_book, rd_count_ch, rd_count_pg; /* last page counted in stats */
    /* Real pagination of the open book (cached until layout changes). */
    int rd_pag_valid, rd_pag_book, rd_pag_total, rd_pag_lang;
    unsigned rd_pag_sig;
    int rd_pag_pages[RD_MAX_CHAPTERS];
    int rd_pag_before[RD_MAX_CHAPTERS + 1];
    /* Downloaded book (EPUB/TXT) loaded in the reader. */
    int dl_book;
    char **dl_ch;
    char **dl_title; /* optional chapter titles */
    int dl_ch_n;
    int rd_book_idx; /* book index being read */
    int rd_sess_ch, rd_sess_pg; /* page where the current reading session started */
    int rd_menu;        /* RDM_... screen open over the reader, RDM_CLOSED = none */
    int rd_menu_sel;
    int rd_menu_scroll;
    int rd_menu_back;   /* screen the dictionary word panel returns to */
    int rd_wiki_back;   /* screen the Wikipedia panel returns to */
    char rd_search[48]; /* in-book search query */
    int rd_jump_off;    /* byte offset to reach in the chapter, -1 = none */
    int rd_wordwise;    /* Word Wise glosses on/off */

    /* Online translation: target language, translated chapters, status. */
    int rd_xlate_lang;  /* target language index in RD_LANGS */
    int rd_xlate_err;   /* 1 = the last online translation failed */
    char rd_net_msg[96]; /* last online error or status key (French) */
    int rd_busy;        /* 1 while an online request runs */
    char rd_busy_msg[64];
    RdTrMemo rd_tr[RD_TR_CACHE];
    int rd_tr_n;
    RdXlate rd_xl[RD_XL_CACHE];
    int rd_xl_n;
    /* Real dictionary: online entries, search history, saved vocabulary. */
    RdDict rd_dc[RD_DICT_CACHE];
    int rd_dc_n;
    int rd_word_idx;    /* index in rd_dc of the word shown, -1 = none */
    unsigned rd_stamp;  /* use stamp for the dictionary cache */
    char rd_hist_w[RD_HIST_MAX][32], rd_hist_l[RD_HIST_MAX][6];
    int rd_hist_n;
    char rd_vocab_w[RD_VOCAB_MAX][32], rd_vocab_l[RD_VOCAB_MAX][6];
    int rd_vocab_n;
    /* Word Wise glosses and X-Ray entries built from the current book text. */
    char rd_ww_w[2][32], rd_ww_g[2][180];
    int rd_ww_n, rd_ww_err;
    RdXray rd_xr[RD_XRAY_MAX];
    int rd_xr_n;
    char rd_page_quote[220]; /* beginning of the current page, for sharing */
    /* Word targeting cursor on the reader page. */
    int rd_pick;       /* 1 while a word of the page is highlighted */
    int rd_pick_idx;   /* highlighted word in rd_pw */
    RdPickWord rd_pw[RD_PICK_MAX]; /* words of the displayed page and their boxes */
    int rd_pw_n;

    /* Apps page: display options, hidden apps, recent order and mini apps. */
    int apps_icons;   /* 1 = icons shown in the Apps list and grid */
    int apps_desc;    /* 1 = descriptions shown in the Apps list */
    int apps_layout;  /* 0 = list, 1 = grid */
    int apps_sort;    /* 0 = catalog order, 1 = A-Z, 2 = most recent first */
    unsigned apps_hidden; /* bit i set = app i hidden */
    int apps_recent[APP_COUNT];
    int apps_recent_n;
    int apps_view;    /* app opened last */
    int apps_vis_back; /* 1 = visible-apps checklist returns to Personnaliser */
    char app_notes[APP_NOTES_MAX][APP_NOTE_LEN];
    char app_note_titles[APP_NOTES_MAX][48];
    int app_notes_n, app_notes_sel, app_notes_cur, app_notes_view;
    int app_notes_menu, app_notes_menu_sel, note_edit_mode, note_nlines;
    char note_new_title[48];
    char calc_disp[24];
    double calc_acc;
    char calc_op;
    int calc_fresh, calc_err, calc_r, calc_c;
    int calc_menu, calc_menu_sel;
    int clk_run, clk_start, clk_acc, clk_sel, clk_tick;
    int clk_menu, clk_menu_sel;
    int wx_menu, wx_menu_sel;
    /* Agenda month/day view, tasks menu and date/time editor, reminders. */
    int ag_mode, ag_year, ag_month, ag_day;
    int ag_menu, ag_menu_sel, ag_ev_sel, ag_edit;
    int task_menu, task_menu_sel, task_edit, task_field;
    int task_ty, task_tm, task_td, task_th, task_tmin;
    int notif_open, notif_task;
    char notif_title[96];
    int trophy_menu, trophy_menu_sel;
    int trophy_view;   /* Trophies app: 0 = badges, 1 = Wrapped (month), 2 = Bilan (year) */
    int trophy_slide;  /* slide shown inside Wrapped (0..4) or Bilan (0..5) */
    int rename_book;   /* book being renamed on the keyboard, -1 = none */
    /* Monthly reading statistics for Wrapped and Bilan (last MSTAT_MAX months). */
    MonthStat mstat[MSTAT_MAX];
    int mstat_n;
    int m_top_min[MAX_BOOKS]; /* minutes per book in month m_top_ym */
    int m_top_ym;             /* year * 12 + month of m_top_min, 0 = none */
    int y_min[MAX_BOOKS];     /* minutes per book in year y_min_year (yearly Bilan) */
    int y_min_year;           /* year of y_min, 0 = none */
    int wx_state;     /* 0 = not fetched, 1 = forecast loaded, 2 = error */
    int wx_notfound;  /* 1 = the geocoding found no city of that name */
    char wx_city[64];
    double wx_temp, wx_max[APP_WX_DAYS], wx_min[APP_WX_DAYS];
    int wx_code, wx_daycode[APP_WX_DAYS];
    WxPlace wx_places[WX_PLACES_MAX]; /* city matches of the last search */
    int wx_places_n;
    int wx_pick_ctx;   /* 0 weather app, 1 settings, 2 setup, 3 Home widget */
    int wx_back_sel;   /* Home selection saved while choosing a city */
    double wx_lat, wx_lon; /* coordinates of the chosen city */
    int wx_has_coords; /* 1 = use wx_lat/wx_lon instead of geocoding a->location */
    char wx_query[64]; /* last typed city name, kept for a retry */
    /* Web browser app: page state, navigation history, links and scrolling. */
    int br_state;   /* 0 = start page, 1 = page loaded, 2 = error, 3 = search results */
    int br_mode;    /* 0 = page, 1 = links list, 2 = menu */
    int br_focus;   /* 1 = address bar focused, 0 = page or shortcut list */
    int br_res_valid, br_res_pos; /* search results kept behind the page history */
    char br_query[160]; /* last search text */
    char br_url[BR_URL_LEN];
    char br_title[128];
    char br_err[96];
    int br_sel, br_top, br_nlines;
    int br_links_n, br_links_sel, br_links_top;
    char br_link_text[BR_LINKS_MAX][80];
    char br_link_url[BR_LINKS_MAX][BR_URL_LEN];
    char br_hist[BR_HIST_MAX][BR_URL_LEN];
    int br_hist_n, br_hist_pos;
    int br_menu_sel;

    /* Dictionary app. */
    int dict_mode;  /* 0 = home, 1 = entry, 2 = history, 3 = vocabulary, 4 = languages, 5 = menu */
    int dict_lang;  /* language index in RD_LANGS */
    int dict_sel, dict_top, dict_nlines, dict_home_sel, dict_return;
    char dict_word[32];

    /* Translator app. */
    int tr_mode;    /* 0 = main, 1 = choose source, 2 = choose target, 3 = menu */
    int tr_src, tr_tgt; /* language indices in RD_LANGS */
    int tr_focus;    /* 0 source language, 1 target language, 2 text, 3 result */
    int tr_sel, tr_top, tr_nlines;
    char tr_in[200];
    char tr_out[2400];
    int tr_err;

    /* Wikipedia app. */
    int wiki_mode;  /* 0 = home, 1 = results, 2 = article, 3 = languages, 4 = menu */
    int wiki_lang;  /* language index in RD_LANGS */
    int wiki_sel, wiki_top, wiki_nlines, wiki_top_sel, wiki_return;
    int wiki_page, wiki_pages;
    int wiki_nresults;
    char wiki_query[64];
    char wiki_title[128];
    char wiki_titles[10][96];

    /* Wallpaper manager app. */
    int wp_app_sel, wp_app_top, wp_app_preview, wp_app_menu, wp_app_menu_sel;
    int wp_app_pick, wp_files_n, wp_files_sel, wp_files_top;
    char wp_files[16][64];

    /* Chess app. */
    int8_t ch_board[64]; /* +1..+6 white (player), -1..-6 black (computer) */
    uint8_t ch_castle;   /* 1 white kingside, 2 white queenside, 4 black kingside, 8 black queenside */
    int8_t ch_ep;        /* en passant target square, -1 = none */
    int ch_turn;         /* 0 = white (player), 1 = black (computer) */
    int ch_sel, ch_cur, ch_state, ch_check; /* state: 0 playing, 1 white wins, 2 black wins, 3 draw */
    int ch_menu, ch_menu_sel, ch_ready;
    int ch_depth, ch_show_moves, ch_undo_n;
    int8_t ch_undo_board[CH_UNDO_MAX][64];
    uint8_t ch_undo_castle[CH_UNDO_MAX];
    int8_t ch_undo_ep[CH_UNDO_MAX];

    /* Sudoku app. */
    uint8_t sd_given[81], sd_board[81], sd_sol[81];
    int sd_cur, sd_diff, sd_done, sd_ready, sd_menu, sd_menu_sel, sd_err;

    /* Minesweeper app. */
    uint8_t ms_mine[81], ms_open[81], ms_flag[81];
    int ms_cur, ms_started, ms_lost, ms_won, ms_flagmode, ms_menu, ms_menu_sel, ms_ready;

    /* Online library (Z-Library): catalog, search, detail and login. */
    int zl_list;   /* source: ZL_SRC_POPULAR (0), ZL_SRC_SEARCH, ZL_SRC_RECO, ZL_SRC_LIBRARY, ZL_SRC_DOWNLOADS */
    int zl_mode;   /* 0 = list, 1 = book detail, 2 = login form */
    int zl_menu, zl_menu_sel;
    int zl_sel, zl_top, zl_detail_sel, zl_desc_top; /* zl_sel = -1: search bar of the online library */
    int zl_loaded;
    int zl_err;         /* 0 ok, 1 network/server error, 2 no result, 3 login required or expired */
    int zl_pending_dl;  /* download to start once the login succeeds */
    int zl_pending_list; /* personalized list (ZL_SRC_RECO / LIBRARY / DOWNLOADS) to load after login, 0 = none */
    int zl_desc_lines;  /* wrapped lines of the detail description */
    int zl_login_sel;
    char zl_query[64];
    char zl_email[80], zl_pass[64], zl_cookie[200];
    char zl_uid[32], zl_key[64];

    /* Snake app. */
    int16_t sn_x[SN_MAX], sn_y[SN_MAX];
    int sn_len, sn_dir, sn_pend, sn_food_x, sn_food_y;
    int sn_score, sn_best, sn_state, sn_speed, sn_last, sn_menu, sn_menu_sel, sn_ready;

    int sleep_preview;  /* sleep screen preview from the settings */

    /* On-screen keyboard for the name, the notes and the folder names. */
    int kbd;
    int kbd_target; /* 0 name, 1 note, 2 folder, 3 search, 4 word, 5 note text, 6 Wikipedia, 7 city,
                     * 8 browser address/search, 9 dictionary word, 10 text to translate, 11 Wikipedia search */
    char kbd_buf[240];
    int kbd_row, kbd_col, kbd_shift;
    int kbd_page; /* 0 = letters, 1 = symbols, 2 = accents and special characters */

    /* Pickers for country, city, language, settings options, Mes livres options and city matches. */
    int picker; /* 0 none, 1 country, 2 city, 3 language, 4 option list, 5 Mes livres option, 6 city matches */
    int picker_row; /* settings row that opened the picker */
    int tz;         /* time zone index into TZ_OFF */
    int tz_custom;  /* 1 = typed city: use tz_custom_min for the clock */
    int tz_custom_min; /* UTC offset of the typed city, in minutes */

    const uint8_t *wallpapers[MAX_WALLPAPERS];
    const uint8_t *wp_thumbs[MAX_WALLPAPERS];
    int n_wallpapers;
    int wp_index;      /* -1 until the first sleep */
    WallpaperMode wp_mode;
    int wp_last_day;
    int wp_last_week;
    uint32_t rng;      /* random generator state for the wallpaper choice */
    int wp_hist[WP_HIST]; /* ring of the last wallpapers shown */
    int wp_hist_n;
    int wp_hist_pos;

    int menu_open;
    int menu_ctx;    /* MCTX_... */
    int menu_sel;
    int menu_folder; /* folder index shown in the folder options menu */
    int menu_book;   /* book index (in books[]) shown in the book options menu */
    int confirm;     /* 1 while the delete-book warning is shown */
    int confirm_sel; /* 0 = Annuler, 1 = Supprimer */
    int confirm_book;
    int sleeping;
    int boot_until;

    char toast[160];
    int toast_until;
    int now;
    int clk_base; /* a->now when the clock string was last refreshed */

    char actions[ACTION_MAX][ACTION_LEN];
    int action_head, action_tail;
};

static const Theme *theme(const App *a)
{
    static Theme t;
    t = a->dark ? THEME_DARK : THEME_LIGHT;
    if (a->contrast == 0) {
        /* Soft: secondary text and lines fade toward the background. */
        t.sub = (uint8_t)((t.sub + t.bg) / 2);
        t.muted = (uint8_t)((t.muted + t.bg) / 2);
        t.line = (uint8_t)((t.line + t.bg) / 2);
        t.head_line = (uint8_t)((t.head_line + t.bg) / 2);
    } else if (a->contrast == 2) {
        /* Strong: secondary text and lines get closer to the ink. */
        t.sub = (uint8_t)((t.sub + t.ink) / 2);
        t.muted = (uint8_t)((t.muted + t.ink) / 2);
        t.line = (uint8_t)((t.line + t.ink) / 2);
        t.head_line = (uint8_t)((t.head_line + t.ink) / 2);
    }
    return &t;
}

/* ---- helpers ---- */

static void queue_action(App *a, const char *msg)
{
    int next = (a->action_tail + 1) % ACTION_MAX;
    if (next == a->action_head)
        return; /* full: drop */
    snprintf(a->actions[a->action_tail], ACTION_LEN, "%s", msg);
    a->action_tail = next;
}

int app_take_action(App *a, char *out, int out_size)
{
    if (a->action_head == a->action_tail)
        return 0;
    snprintf(out, (size_t)out_size, "%s", a->actions[a->action_head]);
    a->action_head = (a->action_head + 1) % ACTION_MAX;
    return 1;
}

uint32_t app_now_ms(App *a) { return (uint32_t)a->now; }

static void toast(App *a, const char *text)
{
    snprintf(a->toast, sizeof(a->toast), "%s", text ? text : "");
    a->toast_until = a->now + 2400;
    a->toast_trophy = 0;
}

static const char *tab_name(int id)
{
    switch (id) {
    case TAB_HOME:
        return "accueil";
    case TAB_BOOKS:
        return "livres";
    case TAB_LIBRARY:
        return "bibliotheque";
    case TAB_APPS:
        return "apps";
    default:
        return "parametres";
    }
}

static int tab_locked(int id) { return id == TAB_HOME || id == TAB_SETTINGS; }

static int visible_count(const App *a)
{
    int n = 0;
    for (int i = 0; i < TAB_COUNT; i++)
        if (a->tab_on[i])
            n++;
    return n;
}

static int visible_nth(const App *a, int nth)
{
    for (int i = 0; i < TAB_COUNT; i++) {
        if (a->tab_on[i]) {
            if (nth == 0)
                return i;
            nth--;
        }
    }
    return TAB_HOME;
}

static void reset_page(App *a)
{
    a->sel = a->tab == TAB_HOME ? HOME_SEL_NONE : 0;
    a->scroll = 0;
    a->menu_open = 0;
    a->menu_ctx = MCTX_NONE;
    a->confirm = 0;
    a->confirm_book = -1;
    a->sub = SUB_NONE;
    a->lib_folder = -1;    /* Mes livres opens on the library list */
    a->lib_query[0] = '\0';
    a->folder_target = -1;
    a->folder_book = -1;
    a->wg_menu_kind = -1;
    a->wg_menu_sel = 0;
    a->wg_move = -1;
}

static void zl_ensure_loaded(App *a);

static void set_tab(App *a, int id)
{
    if (id < 0 || id >= TAB_COUNT || !a->tab_on[id])
        return;
    if (id == a->tab) {
        reset_page(a);
        return;
    }
    a->tab = id;
    reset_page(a);
    if (id == TAB_LIBRARY) {
        a->zl_mode = 0;
        a->zl_menu = 0;
        zl_ensure_loaded(a);
    }
    queue_action(a, tab_name(id));
}

/* Moves the selection inside a list of count rows, vis at a time. */
static void move_sel(int *sel, int *scroll, int count, int vis, int delta)
{
    if (count <= 0) {
        *sel = 0;
        *scroll = 0;
        return;
    }
    int s = *sel + delta;
    if (s < 0)
        s = 0;
    if (s >= count)
        s = count - 1;
    *sel = s;
    if (*sel < *scroll)
        *scroll = *sel;
    if (*sel >= *scroll + vis)
        *scroll = *sel - vis + 1;
    if (*scroll > count - vis)
        *scroll = count > vis ? count - vis : 0;
    if (*scroll < 0)
        *scroll = 0;
}

/* ---- books ---- */

static int compare_indices(const void *pa, const void *pb);
static App *g_sort_app;

static void rebuild_order(App *a)
{
    for (int i = 0; i < a->m.nbooks; i++)
        a->order[i] = i;
    if (a->sort != SORT_RECENT) {
        g_sort_app = a;
        qsort(a->order, (size_t)a->m.nbooks, sizeof(int), compare_indices);
    } else if (a->rd_last_book >= 0 && a->rd_last_book < a->m.nbooks) {
        /* Most recent sort: the last book opened comes first. */
        int k = 0;
        for (int i = 0; i < a->m.nbooks; i++) {
            if (a->order[i] == a->rd_last_book) {
                k = i;
                break;
            }
        }
        for (int i = k; i > 0; i--)
            a->order[i] = a->order[i - 1];
        a->order[0] = a->rd_last_book;
    }
}

static int compare_indices(const void *pa, const void *pb)
{
    int ia = *(const int *)pa;
    int ib = *(const int *)pb;
    const Book *ba = &g_sort_app->books[ia];
    const Book *bb = &g_sort_app->books[ib];
    int r;
    if (g_sort_app->sort == SORT_AUTHOR) {
        r = strcasecmp(ba->author, bb->author);
        if (r == 0)
            r = strcasecmp(ba->title, bb->title);
    } else {
        r = strcasecmp(ba->title, bb->title);
    }
    return r ? r : (ia - ib);
}

/* Books shown by the library page, after the sort and the library filters. */
static int build_book_list(App *a, int *out);
static int lib_nf(const App *a);
static int books_vis(const App *a);
static void library_clamp(App *a);
static void menu_close(App *a);
static void open_sub(App *a, int sub);

/* Book under the cursor on Mes livres; NULL on a folder row. */
static Book *selected_book(App *a)
{
    int list[MAX_BOOKS];
    int n = build_book_list(a, list);
    int nf = lib_nf(a);
    if (n <= 0 || a->sel < 1 + nf || a->sel >= 1 + nf + n)
        return NULL;
    return &a->books[list[a->sel - 1 - nf]];
}

/* ---- settings: categories, rows and their state ---- */

enum {
    CAT_GENERAL = 0,
    CAT_APPEARANCE,
    CAT_TABS,
    CAT_TEXT,
    CAT_EINK,
    CAT_SLEEP,
    CAT_READING,
    CAT_LIBRARY,
    CAT_DICT,
    CAT_NET,
    CAT_BATTERY,
    CAT_STORAGE,
    CAT_CLOUD,
    CAT_SYSTEM,
    CAT_ABOUT,
    CAT_COUNT,
};

/* Row positions inside each category. */
enum { G_NAME = 0, G_LANG, G_COUNTRY, G_CITY, G_DATE, G_DATEFMT, G_TIME, G_1224, G_TEMP, G_AMAZON, G_DISABLE };
enum { A_THEME = 0, A_FONT, A_TEXTSIZE, A_BOOT };
enum { T_TABS = 0, T_LABELS };
enum { X_SIZE = 0, X_DARK, X_BOLD, X_LSPACE, X_WSPACE, X_LINE, X_MARGH, X_MARGV, X_ALIGN, X_INDENT, X_HYPHEN };
enum { E_REFRESH = 0, E_FULL, E_PARTIAL, E_GHOST, E_CONTRAST };
enum { S_ROTATION = 0, S_COVER, S_CLOCK, S_DATE, S_BATTERY, S_NAME, S_PREVIEW };
enum { R_PAGENUM = 0, R_PCT, R_TIMECH, R_TIMEB, R_BAR, R_TITLE, R_CHAPTER, R_CHAPNAV, R_DIR, R_HAND, R_PAGES, R_ROTATION, R_RESUME };
enum { L_SORT = 0, L_COLLECTIONS, L_FOLDERS, L_TAGS, L_FAVORITES, L_FILTER, L_ADVSEARCH, L_HISTORY, L_DONE, L_UNREAD, L_REFRESH,
       L_COVERS, L_LAYOUT, L_COVERSIZE, L_NBOOKS };
enum { D_MAIN = 0, D_SECOND, D_TRANSLATE, D_HISTORY, D_VOCAB, D_HIGHLIGHT, D_NOTES, D_BOOKMARKS };
enum { N_WIFI = 0, N_AIRPLANE, N_AUTO, N_SAVED, N_IP, N_DNS, N_PROXY, N_USB };
enum { B_ECONOMY = 0, B_AUTOSLEEP, B_DELAY, B_AUTOOFF, B_LOWBATT, B_WIFIMGMT };
enum { ST_FREE = 0, ST_USED, ST_HIDDEN, ST_EXT, ST_SORT, ST_CLEAN, ST_FORMATS, ST_BACKUP, ST_RESTORE };
enum { CL_SYNC = 0, CL_PC, CL_FOLDER, CL_ADD, CL_DEMAND, CL_DROP, CL_CLOUD, CL_PAIR, CL_NOW, CL_MANAGE };
enum { SY_UPDATE = 0, SY_LOGS, SY_DEV, SY_REBOOT, SY_POWEROFF, SY_FACTORY };
enum { AB_MODEL = 0, AB_NAME, AB_SOFTWARE, AB_FIRMWARE, AB_KERNEL, AB_BUILD, AB_STORAGE, AB_MEMORY, AB_BATTERY, AB_UPTIME, AB_CREDITS };

#define SV(a, c, i) ((a)->set_state[set_base(c) + (i)])

typedef enum { SK_TOGGLE = 0, SK_VALUE, SK_ACTION, SK_INFO, SK_SUB } SetKind;

/* Settings with special behaviour (submenu, keyboard, dynamic value...). */
enum {
    LIV_NONE = 0,
    LIV_NAME,
    LIV_LANG,
    LIV_COUNTRY,
    LIV_CITY,
    LIV_DATE,
    LIV_TIME,
    LIV_BATTERY,
    LIV_TABS,
    LIV_PREVIEW,
        LIV_REFRESH_FULL,
    LIV_CREDITS,
    LIV_IP,
    LIV_ST_USED,
    LIV_ST_FREE,
    LIV_ST_TOTAL,
};

typedef struct {
    const char *label;
    uint8_t kind;
    uint8_t live;
    const char *const *opts;
    uint8_t nopts;
    uint8_t def;
    const char *info; /* static info text, or action id for SK_ACTION */
} SetItem;

typedef struct {
    const char *title;
    const char *desc;
    const SetItem *items;
    int count;
} SetCategory;

#define N_ITEMS(x) ((int)(sizeof(x) / sizeof((x)[0])))
#define TOGGLE(lbl, d)       { lbl, SK_TOGGLE, LIV_NONE, NULL, 0, (uint8_t)(d), NULL }
#define VALUE(lbl, o, d)     { lbl, SK_VALUE, LIV_NONE, o, (uint8_t)N_ITEMS(o), (uint8_t)(d), NULL }
#define LIVEV(lbl, lv)       { lbl, SK_VALUE, (uint8_t)(lv), NULL, 0, 0, NULL }
#define INFO(lbl, txt)       { lbl, SK_INFO, LIV_NONE, NULL, 0, 0, txt }
#define ACT(lbl, id)         { lbl, SK_ACTION, LIV_NONE, NULL, 0, 0, id }

/* Option lists. */
static const char *const OPT_DATEFMT[] = {"JJ/MM/AAAA", "AAAA-MM-JJ", "26 d\xC3\xA9" "c. 2026"};
static const char *const OPT_1224[] = {"24 h", "12 h"};
static const char *const OPT_TEMPUNIT[] = {"\xC2\xB0" "C", "\xC2\xB0" "F"};
static const char *const OPT_THEME[] = {"Clair", "Sombre"};
static const char *const OPT_FONT[] = {"Noto Serif", "Noto Sans", "Serif partout", "Italique"};
static const char *const OPT_SIZE[] = {"Petite", "Moyenne", "Grande"};
static const char *const OPT_BOOT[] = {"Revive", "Logo seul"};
static const char *const OPT_DARK10[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10"};
static const char *const OPT_SPACING[] = {"Serr\xC3\xA9", "Normal", "Large"};
static const char *const OPT_LINE[] = {"1,2", "1,4", "1,6"};
static const char *const OPT_MARGIN[] = {"Petites", "Moyennes", "Grandes"};
static const char *const OPT_ALIGN[] = {"Gauche", "Centr\xC3\xA9", "Justifi\xC3\xA9"};
static const char *const OPT_REFRESH_EVERY[] = {"5 pages", "10 pages", "20 pages", "Jamais"};
static const char *const OPT_CONTRAST[] = {"Doux", "Normal", "Fort"};
static const char *const OPT_LAYOUT[] = {"Liste", "Grille"};
static const char *const OPT_NBOOKS[] = {"4", "6", "8", "10"};
static const char *const OPT_SLEEPROT[] = {"Chaque veille", "Chaque jour", "Chaque semaine", "Fixe"};
static const char *const OPT_READDIR[] = {"Gauche vers droite", "Droite vers gauche"};
static const char *const OPT_HAND[] = {"Droitier", "Gaucher"};
static const char *const OPT_PAGES[] = {"Simple", "Double"};
static const char *const OPT_ROTATION[] = {"Portrait", "Paysage"};
static const char *const OPT_SORT[] = {"R\xC3\xA9" "cents", "Titre", "Auteur"};
static const char *const OPT_FILTER[] = {"Tous", "Non lus", "Termin\xC3\xA9s", "Favoris", "5 \xC3\xA9toiles", "4 \xC3\xA9toiles et +", "3 \xC3\xA9toiles et +"};

/* Mes livres menu rows that open a choice list: linked setting row and options. */
static int bc_setting_row(int bc_row)
{
    return bc_row == BC_LAYOUT ? L_LAYOUT : bc_row == BC_SORT ? L_SORT : L_FILTER;
}

static const char *const *bc_options(int bc_row)
{
    return bc_row == BC_LAYOUT ? OPT_LAYOUT : bc_row == BC_SORT ? OPT_SORT : OPT_FILTER;
}

static int bc_option_count(int bc_row)
{
    return bc_row == BC_LAYOUT ? 2 : bc_row == BC_SORT ? 3 : 7;
}
/* Definition languages: every language offered by the online translator. */
static const char *const OPT_DICT[] = {
    "Fran\xC3\xA7" "ais", "English", "Espa\xC3\xB1" "ol", "Deutsch", "Italiano", "Portugu\xC3\xAA" "s",
    "Nederlands", "Polski", "\xD0\xA0\xD1\x83\xD1\x81\xD1\x81\xD0\xBA\xD0\xB8\xD0\xB9", "\xE4\xB8\xAD\xE6\x96\x87", "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E",
    "\xD8\xA7\xD9\x84\xD8\xB9\xD8\xB1\xD8\xA8\xD9\x8A\xD8\xA9",
};
static const char *const OPT_DICT2[] = {
    "Aucun", "Fran\xC3\xA7" "ais", "English", "Espa\xC3\xB1" "ol", "Deutsch", "Italiano", "Portugu\xC3\xAA" "s",
    "Nederlands", "Polski", "\xD0\xA0\xD1\x83\xD1\x81\xD1\x81\xD0\xBA\xD0\xB8\xD0\xB9", "\xE4\xB8\xAD\xE6\x96\x87", "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E",
    "\xD8\xA7\xD9\x84\xD8\xB9\xD8\xB1\xD8\xA8\xD9\x8A\xD8\xA9",
};
static const char *const OPT_APPS_SORT[] = {"Par d\xC3\xA9" "faut", "A-Z", "R\xC3\xA9" "cents"};
static const char *const OPT_PROXY[] = {"D\xC3\xA9" "sactiv\xC3\xA9", "Automatique", "Manuel"};
static const char *const OPT_SLEEP_DELAY[] = {"1 min", "5 min", "10 min", "Jamais"};
static const char *const OPT_AUTOOFF[] = {"Jamais", "30 min", "1 h"};
static const char *const OPT_WIFIMGMT[] = {"Automatique", "Toujours", "Jamais"};
static const char *const OPT_FILESORT[] = {"Nom", "Date", "Taille", "Type"};
static const char *const OPT_FORMATS[] = {"Automatique", "EPUB", "PDF", "MOBI"};
static const char *const OPT_CLOUD_FOLDER[] = {"Cloud Revive", "Documents/Books", "T\xC3\xA9" "l\xC3\xA9" "chargements"};

/* Countries: time zone index and default temperature unit. */
typedef struct {
    const char *name;
    int tz;
    int temp_f;
} Country;

static const Country COUNTRIES[] = {
    {"France", 3, 0}, {"Belgique", 3, 0}, {"Suisse", 3, 0}, {"Luxembourg", 3, 0},
    {"Canada", 1, 0}, {"\xC3\x89" "tats-Unis", 1, 1}, {"Royaume-Uni", 2, 0}, {"Irlande", 2, 0},
    {"Espagne", 3, 0}, {"Portugal", 2, 0}, {"Italie", 3, 0}, {"Allemagne", 3, 0},
    {"Pays-Bas", 3, 0}, {"Su\xC3\xA8" "de", 3, 0}, {"Pologne", 3, 0}, {"Maroc", 3, 0},
    {"S\xC3\xA9" "n\xC3\xA9" "gal", 2, 0}, {"Japon", 6, 0}, {"Australie", 6, 0}, {"Br\xC3\xA9" "sil", 1, 0},
};
#define COUNTRY_COUNT N_ITEMS(COUNTRIES)

/* Time zone offsets in hours; a->tz indexes this table. */
static const int TZ_OFF[] = {-8, -5, 0, 1, 2, 3, 9};

static const SetItem ITEMS_GENERAL[] = {
    {"Votre nom", SK_ACTION, LIV_NAME, NULL, 0, 0, NULL},
    {"Langue", SK_SUB, LIV_LANG, NULL, 0, 0, NULL},
    {"Pays", SK_SUB, LIV_COUNTRY, NULL, 0, 0, NULL},
    {"Lieu", SK_SUB, LIV_CITY, NULL, 0, 0, NULL},
    LIVEV("Date", LIV_DATE),
    VALUE("Format de date", OPT_DATEFMT, 0),
    LIVEV("Heure", LIV_TIME),
    VALUE("Format 12/24 h", OPT_1224, 0),
    VALUE("Temp\xC3\xA9" "rature", OPT_TEMPUNIT, 0),
    ACT("Lancer l\xE2\x80\x99" "interface Amazon", "amazon-ui"),
    ACT("D\xC3\xA9" "sactiver Revive", "disable-revive"),
};

static const SetItem ITEMS_APPEARANCE[] = {
    VALUE("Th\xC3\xA8me", OPT_THEME, 0),
    VALUE("Police syst\xC3\xA8" "me", OPT_FONT, 0),
    VALUE("Taille du texte syst\xC3\xA8" "me", OPT_SIZE, 1),
    VALUE("Image de d\xC3\xA9" "marrage", OPT_BOOT, 0),
};

static const SetItem ITEMS_TABBAR[] = {
    {"Onglets visibles", SK_SUB, LIV_TABS, NULL, 0, 0, NULL},
    TOGGLE("Afficher les libell\xC3\xA9s", 1),
};

static const SetItem ITEMS_TEXT[] = {
    VALUE("Taille de police", OPT_SIZE, 1),
    VALUE("Noirceur du texte", OPT_DARK10, 9),
    TOGGLE("Gras", 0),
    VALUE("Espacement des caract\xC3\xA8res", OPT_SPACING, 1),
    VALUE("Espacement des mots", OPT_SPACING, 1),
    VALUE("Interligne", OPT_LINE, 1),
    VALUE("Marges horizontales", OPT_MARGIN, 1),
    VALUE("Marges verticales", OPT_MARGIN, 1),
    VALUE("Alignement", OPT_ALIGN, 2),
    TOGGLE("Indentation", 0),
    TOGGLE("C\xC3\xA9" "sure automatique", 0),
};

static const SetItem ITEMS_EINK[] = {
    VALUE("Rafra\xC3\xAE" "chir tous les", OPT_REFRESH_EVERY, 1),
    {"Rafra\xC3\xAE" "chissement complet", SK_ACTION, LIV_REFRESH_FULL, NULL, 0, 0, "refresh:full"},
    ACT("Rafra\xC3\xAE" "chissement partiel", "refresh:partial"),
    TOGGLE("R\xC3\xA9" "duction du ghosting", 0),
    VALUE("Contraste", OPT_CONTRAST, 1),
};

static const SetItem ITEMS_SLEEP[] = {
    VALUE("Rotation des images", OPT_SLEEPROT, 0),
    TOGGLE("Couverture du livre actuel", 0),
    TOGGLE("Horloge", 1),
    TOGGLE("Date", 1),
    TOGGLE("Pourcentage de batterie", 1),
    TOGGLE("Nom de l\xE2\x80\x99" "utilisateur", 0),
    {"Aper\xC3\xA7" "u de l\xE2\x80\x99" "\xC3\xA9" "cran de veille", SK_ACTION, LIV_PREVIEW, NULL, 0, 0, NULL},
};

static const SetItem ITEMS_READING[] = {
    TOGGLE("Num\xC3\xA9" "ro de page", 1),
    TOGGLE("Pourcentage de progression", 1),
    TOGGLE("Temps restant dans le chapitre", 0),
    TOGGLE("Temps restant dans le livre", 1),
    TOGGLE("Barre de progression", 1),
    TOGGLE("Affichage du titre", 1),
    TOGGLE("Affichage du chapitre", 1),
    TOGGLE("Navigation par chapitre", 1),
    VALUE("Sens de lecture", OPT_READDIR, 0),
    VALUE("Main dominante", OPT_HAND, 0),
    VALUE("Mise en page", OPT_PAGES, 0),
    VALUE("Rotation", OPT_ROTATION, 0),
    TOGGLE("Retour \xC3\xA0 la derni\xC3\xA8re position", 1),
};

static const SetItem ITEMS_LIBRARY[] = {
    VALUE("Tri des livres", OPT_SORT, 0),
    TOGGLE("Collections", 0),
    TOGGLE("Dossiers", 0),
    TOGGLE("Tags", 0),
    TOGGLE("Favoris", 0),
    VALUE("Filtre", OPT_FILTER, 0),
    TOGGLE("Recherche avanc\xC3\xA9" "e", 0),
    TOGGLE("Historique", 0),
    TOGGLE("Livres termin\xC3\xA9s", 1),
    TOGGLE("Livres non lus", 1),
    ACT("Actualisation de la biblioth\xC3\xA8que", "library:refresh"),
    TOGGLE("Afficher les couvertures", 1),
    VALUE("Disposition", OPT_LAYOUT, 0),
    VALUE("Taille des couvertures", OPT_SIZE, 1),
    VALUE("Nombre de livres affich\xC3\xA9s", OPT_NBOOKS, 1),
};

static const SetItem ITEMS_DICT[] = {
    VALUE("Dictionnaire principal", OPT_DICT, 0),
    VALUE("Dictionnaires secondaires", OPT_DICT2, 0),
    TOGGLE("Traduction", 0),
    TOGGLE("Historique des recherches", 1),
    TOGGLE("Vocabulaire sauvegard\xC3\xA9", 1),
    TOGGLE("Surlignage", 1),
    TOGGLE("Annotations", 1),
    TOGGLE("Signets", 1),
};

static const SetItem ITEMS_NET[] = {
    TOGGLE("Wi-Fi", 1),
    TOGGLE("Mode avion", 0),
    TOGGLE("Connexion automatique", 1),
    ACT("R\xC3\xA9" "seaux Wi-Fi", "open:Wifi"),
    {"Adresse IP", SK_INFO, LIV_IP, NULL, 0, 0, NULL},
    INFO("DNS", "Automatique"),
    VALUE("Proxy", OPT_PROXY, 0),
    ACT("Transfert USB (PC)", "usb:drive"),
};

static const SetItem ITEMS_BATTERY[] = {
    TOGGLE("Mode \xC3\xA9" "conomie d\xE2\x80\x99" "\xC3\xA9" "nergie", 0),
    TOGGLE("Veille automatique", 1),
    VALUE("D\xC3\xA9" "lai avant veille", OPT_SLEEP_DELAY, 1),
    VALUE("Arr\xC3\xAAt automatique", OPT_AUTOOFF, 0),
    TOGGLE("Alerte batterie faible", 1),
    VALUE("Gestion du Wi-Fi", OPT_WIFIMGMT, 0),
};

static const SetItem ITEMS_STORAGE[] = {
    LIVEV("Stockage disponible", LIV_ST_FREE),
    LIVEV("Stockage utilis\xC3\xA9", LIV_ST_USED),
    LIVEV("Capacit\xC3\xA9 de stockage", LIV_ST_TOTAL),
    TOGGLE("Afficher les fichiers cach\xC3\xA9s", 0),
    TOGGLE("Afficher les extensions", 1),
    VALUE("Tri des fichiers", OPT_FILESORT, 0),
    ACT("Nettoyage du stockage", "clean:storage"),
    VALUE("Gestion des formats", OPT_FORMATS, 0),
    ACT("Sauvegarde", "backup"),
    ACT("Restauration", "restore"),
};

/* Cloud options: Wi-Fi sync with a computer is planned, so the settings exist
 * now and the actions only announce it. */
static const SetItem ITEMS_CLOUD[] = {
    TOGGLE("Synchronisation Wi-Fi", 0),
    INFO("Ordinateur associ\xC3\xA9", "Aucun"),
    VALUE("Dossier de synchronisation", OPT_CLOUD_FOLDER, 0),
    TOGGLE("Ajouter des livres depuis l\xE2\x80\x99" "ordinateur", 1),
    TOGGLE("T\xC3\xA9" "l\xC3\xA9" "chargement \xC3\xA0 la demande", 1),
    TOGGLE("Supprimer de la liseuse apr\xC3\xA8s lecture", 0),
    INFO("Stockage cloud", "Illimit\xC3\xA9"),
    ACT("Associer un ordinateur", "cloud:pair"),
    ACT("Synchroniser maintenant", "cloud:sync"),
    ACT("G\xC3\xA9rer les livres du cloud", "cloud:manage"),
};

static const SetItem ITEMS_SYSTEM[] = {
    ACT("Mise \xC3\xA0 jour syst\xC3\xA8" "me", "update:system"),
    ACT("Journaux syst\xC3\xA8" "me", "open:Journaux"),
    TOGGLE("Mode d\xC3\xA9" "veloppeur", 0),
    ACT("Red\xC3\xA9" "marrer", "reboot"),
    ACT("\xC3\x89" "teindre", "poweroff"),
    ACT("R\xC3\xA9" "initialisation d\xE2\x80\x99" "usine", "factory-reset"),
};

static const SetItem ITEMS_ABOUT[] = {
    INFO("Mod\xC3\xA8le", "Kindle 4"),
    INFO("Nom de l\xE2\x80\x99" "appareil", "Kindle"),
    INFO("Version logicielle", "Revive 0.1"),
    INFO("Version du firmware", "4.1.4"),
    INFO("Version du noyau", "2.6.35"),
    INFO("Num\xC3\xA9" "ro de build", K4UI_VERSION),
    INFO("M\xC3\xA9" "moire disponible", "214 Mo"),
    LIVEV("Batterie", LIV_BATTERY),
    INFO("Temps de fonctionnement", "2 j 4 h"),
    {"Cr\xC3\xA9" "dits", SK_ACTION, LIV_CREDITS, NULL, 0, 0, NULL},
};

static const SetCategory SET_CATS[] = {
    {"G\xC3\xA9" "n\xC3\xA9" "ral", "Nom, langue, pays, heure, temp\xC3\xA9" "rature", ITEMS_GENERAL, N_ITEMS(ITEMS_GENERAL)},
    {"Apparence", "Th\xC3\xA8" "me, police, taille du texte", ITEMS_APPEARANCE, N_ITEMS(ITEMS_APPEARANCE)},
    {"Barre d\xE2\x80\x99" "onglets", "Onglets visibles et libell\xC3\xA9s", ITEMS_TABBAR, N_ITEMS(ITEMS_TABBAR)},
    {"Texte", "Lecture : police, marges, interligne", ITEMS_TEXT, N_ITEMS(ITEMS_TEXT)},
    {"\xC3\x89" "cran E-Ink", "Rafra\xC3\xAE" "chissement, contraste", ITEMS_EINK, N_ITEMS(ITEMS_EINK)},
    {"\xC3\x89" "cran de veille", "Images, horloge, batterie", ITEMS_SLEEP, N_ITEMS(ITEMS_SLEEP)},
    {"Lecture", "En-t\xC3\xAAte, progression, navigation", ITEMS_READING, N_ITEMS(ITEMS_READING)},
    {"Biblioth\xC3\xA8que", "Tri, collections, filtres", ITEMS_LIBRARY, N_ITEMS(ITEMS_LIBRARY)},
    {"Dictionnaires", "Dictionnaire, notes, signets", ITEMS_DICT, N_ITEMS(ITEMS_DICT)},
    {"Connectivit\xC3\xA9", "Wi-Fi, mode avion, r\xC3\xA9" "seau", ITEMS_NET, N_ITEMS(ITEMS_NET)},
    {"Batterie", "\xC3\x89" "conomie d\xE2\x80\x99" "\xC3\xA9" "nergie, veille", ITEMS_BATTERY, N_ITEMS(ITEMS_BATTERY)},
    {"Stockage", "Espace, fichiers, sauvegarde", ITEMS_STORAGE, N_ITEMS(ITEMS_STORAGE)},
    {"Cloud", "Synchronisation Wi-Fi, livres sur l\xE2\x80\x99" "ordinateur", ITEMS_CLOUD, N_ITEMS(ITEMS_CLOUD)},
    {"Syst\xC3\xA8" "me", "Applications, mises \xC3\xA0 jour, red\xC3\xA9" "marrer", ITEMS_SYSTEM, N_ITEMS(ITEMS_SYSTEM)},
    {"\xC3\x80 propos", "Appareil, versions, cr\xC3\xA9" "dits", ITEMS_ABOUT, N_ITEMS(ITEMS_ABOUT)},
};

#define SET_CAT_COUNT ((int)(sizeof(SET_CATS) / sizeof(SET_CATS[0])))

static void kbd_open(App *a, int target);
static void key_kbd(App *a, Key k);
static int cats_vis(void);
static void key_notes(App *a, Key k);
static void key_calc(App *a, Key k);
static void key_clock(App *a, Key k);
static void key_weather(App *a, Key k);
static void key_apps_cust(App *a, Key k);
static void key_apps_vis(App *a, Key k);
static void key_menu_apps(App *a, int choice);
static void wx_ensure(App *a);
static int wx_search_cities(App *a, const char *query);
static void wx_pick_place(App *a, int idx);
static int wx_icon_of(int code);
static void wx_fmt_temp(const App *a, double c, char *out, size_t n);
static int home_slot_of(const App *a, int kind);
static void home_ensure_visible(App *a, int sel);
static void fill_circle(Gfx *g, int cx, int cy, int r, uint8_t v);
static int home_cell_free(const App *a, int kind, int col, int row, int w, int h);
static void home_reorder(App *a);
static void draw_busy(App *a, Gfx *g);
static void rd_pick_key(App *a, Key k);
static void rd_wiki_open(App *a, const char *word, const char *lang, int back);
static void rd_anchor_here(App *a);
/* Online reader features: real translation, dictionary, Word Wise, X-Ray, save file. */
static void rd_store_load(App *a);
static void rd_store_save(App *a);
/* New apps: screens, initialisation and keyboard targets. */
static void key_browser(App *a, Key k);
static void draw_browser(App *a, Gfx *g);
static void browser_submit(App *a, const char *text);
static void key_dict_app(App *a, Key k);
static void draw_dict_app(App *a, Gfx *g);
static void dict_app_lookup(App *a, const char *text);
static void key_translate_app(App *a, Key k);
static void draw_translate_app(App *a, Gfx *g);
static void translate_app_run(App *a, const char *text);
static void key_wiki_app(App *a, Key k);
static void draw_wiki_app(App *a, Gfx *g);
static void wiki_app_search(App *a, const char *text);
static void key_library_online(App *a, Key k);
static void draw_library_online(App *a, Gfx *g);
static void zl_do_search(App *a, const char *text);
static void zl_try_login(App *a);
static void zl_refresh_list(App *a);
static void zl_ensure_loaded(App *a);
static void zl_add_current(App *a);
static void rd_dl_free(App *a);
static int rd_dl_load(App *a, int bi);
static int rd_nch(const App *a);
static void key_wallpaper_app(App *a, Key k);
static void draw_wallpaper_app(App *a, Gfx *g);
static void key_chess(App *a, Key k);
static void draw_chess(App *a, Gfx *g);
static void chess_new(App *a);
static void key_sudoku(App *a, Key k);
static void draw_sudoku(App *a, Gfx *g);
static void sudoku_new(App *a);
static void key_mines(App *a, Key k);
static void draw_mines(App *a, Gfx *g);
static void mines_new(App *a);
static void key_snake(App *a, Key k);
static void draw_snake(App *a, Gfx *g);
static void snake_new(App *a);
static int snake_tick(App *a, uint32_t now_ms);
static void rd_screen_open(App *a, int screen);
static void rd_word_norm(const char *in, char *out, size_t outn);
static void rd_strlcpy(char *dst, size_t n, const char *src);
static void gfx_line(Gfx *g, int x0, int y0, int x1, int y1, int t, uint8_t v);
static int agenda_day_events(const App *a, int y, int m, int d, int idxs[MAX_EVENTS]);
static int draw_wrapped_view(App *a, Gfx *g, const char *text, int px, int x, int y, int maxw, int line_h,
                             int vis, int top, int sel, int hl);
static void rd_after_chapter(App *a);
static void rd_dict_open(App *a, const char *word, const char *lang);
static void rd_ww_prepare(App *a);
static void rd_xray_build(App *a);
static const char *rd_chapter_text(const App *a, int ch);
static const char *rd_original_text(const App *a, int ch);
static int rd_xl_kind(const App *a);
static void rd_chapter_label(const App *a, int ch, char *out, size_t n);
static void rd_save_position(App *a);
static void setup_enter(App *a, int step);
static int pick_wallpaper(App *a);
static void open_sub(App *a, int sub);
static void library_set_sort(App *a, int v);
static void draw_chevron(Gfx *g, int x, int cy, uint8_t v);
static void open_trophies(App *a);
static void trophy_init(App *a);
static MonthStat *mstat_find(App *a, int y, int m, int create);
static MonthStat *mstat_cur(App *a);
static void mstat_roll(App *a);
static void mstat_sync_top(App *a);
static void mstat_add_minutes(App *a, int mins);
static void mstat_add_pages(App *a, int pages, int words);
static void mstat_add_turns(App *a, int turns);
static void mstat_add_started(App *a, int bi);
static void mstat_add_finished(App *a, int bi);
static void mstat_mark_day(App *a);
static void trophy_check(App *a);
static void draw_trophy_icon(Gfx *g, int cx, int cy, int r, uint8_t fg);
static void mark_read_today(App *a);

/* Translation shortcut (lang.c). */
static const char *T(const App *a, const char *fr)
{
    return tr_lang(a->lang, fr);
}

static int set_base(int cat);

/* Case-insensitive substring test used by the Mes livres search. */
static int lib_has_ci(const char *hay, const char *needle)
{
    if (!needle[0])
        return 1;
    size_t nl = strlen(needle);
    for (const char *p = hay; *p; p++) {
        size_t i = 0;
        while (i < nl && p[i] &&
               tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i]))
            i++;
        if (i == nl)
            return 1;
    }
    return 0;
}

/* Folder rows above the books: none inside a folder and none during a search. */
static int lib_nf(const App *a)
{
    return (a->lib_folder >= 0 || a->lib_query[0]) ? 0 : a->n_folders;
}

static int build_book_list(App *a, int *out)
{
    int n = 0;
    int flt = SV(a, CAT_LIBRARY, L_FILTER);
    int show_done = SV(a, CAT_LIBRARY, L_DONE);
    int show_unread = SV(a, CAT_LIBRARY, L_UNREAD);
    int searching = a->lib_query[0] != 0;
    for (int i = 0; i < a->m.nbooks; i++) {
        int bi = a->order[i];
        const Book *b = &a->books[bi];
        if (a->lib_folder >= 0) {
            if (!((a->book_folders[bi] >> a->lib_folder) & 1))
                continue; /* folder view: only the books inside */
        } else if (!searching && a->book_folders[bi]) {
            continue; /* filed books show inside their folders, not in the library list */
        }
        if (searching && !lib_has_ci(b->title, a->lib_query) && !lib_has_ci(b->author, a->lib_query))
            continue; /* search on the title and the author */
        if (flt == 1 && b->progress != 0)
            continue;
        if (flt == 2 && b->progress < 100)
            continue;
        if (flt == 3 && !b->favorite)
            continue;
        /* Star filters: 5 stars, 4 stars and up, 3 stars and up. */
        if (flt >= 4 && b->rating < (flt == 4 ? 5 : flt == 5 ? 4 : 3))
            continue;
        if (!show_done && b->progress >= 100)
            continue;
        if (!show_unread && b->progress == 0)
            continue;
        out[n++] = bi;
    }
    return n;
}

static const char *folder_name(const App *a, int fi)
{
    return fi >= 0 && fi < a->n_folders ? a->folders[fi] : "";
}

/* Folder index of a name (case-insensitive), or -1. */
static int folder_find(const App *a, const char *name)
{
    for (int i = 0; i < a->n_folders; i++)
        if (!strcasecmp(a->folders[i], name))
            return i;
    return -1;
}

/* Puts book bi in folder fi (in = 1) or takes it out (in = 0). */
static void book_set_folder(App *a, int bi, int fi, int in)
{
    if (bi < 0 || bi >= a->m.nbooks || fi < 0 || fi >= MAX_FOLDERS)
        return;
    if (in)
        a->book_folders[bi] |= (uint8_t)(1u << fi);
    else
        a->book_folders[bi] &= (uint8_t)~(1u << fi);
}

/* Folder names of a book joined with ", " ("" when the book is in no folder). */
static const char *book_folders_label(const App *a, const Book *b, char *out, size_t out_size)
{
    out[0] = '\0';
    if (b < a->books || b >= a->books + a->m.nbooks)
        return out;
    int bi = (int)(b - a->books);
    for (int fi = 0; fi < a->n_folders; fi++) {
        if (!((a->book_folders[bi] >> fi) & 1))
            continue;
        size_t len = strlen(out);
        snprintf(out + len, out_size - len, "%s%s", len ? ", " : "", a->folders[fi]);
    }
    return out;
}

/* Keeps the folder list sorted A-Z; book memberships and open indices follow the swaps. */
static void folders_resort(App *a)
{
    int changed = 1;
    while (changed) {
        changed = 0;
        for (int i = 0; i + 1 < a->n_folders; i++) {
            if (strcasecmp(a->folders[i], a->folders[i + 1]) <= 0)
                continue;
            char tmp[40];
            snprintf(tmp, sizeof(tmp), "%s", a->folders[i]);
            snprintf(a->folders[i], sizeof(a->folders[i]), "%s", a->folders[i + 1]);
            snprintf(a->folders[i + 1], sizeof(a->folders[i + 1]), "%s", tmp);
            uint8_t lo = (uint8_t)(1u << i), hi = (uint8_t)(1u << (i + 1));
            for (int b = 0; b < a->m.nbooks; b++) {
                uint8_t m = a->book_folders[b];
                if ((m & (lo | hi)) == lo)
                    a->book_folders[b] = (uint8_t)((m & ~lo) | hi);
                else if ((m & (lo | hi)) == hi)
                    a->book_folders[b] = (uint8_t)((m & ~hi) | lo);
            }
            if (a->lib_folder == i)
                a->lib_folder = i + 1;
            else if (a->lib_folder == i + 1)
                a->lib_folder = i;
            if (a->folder_target == i)
                a->folder_target = i + 1;
            else if (a->folder_target == i + 1)
                a->folder_target = i;
            if (a->menu_folder == i)
                a->menu_folder = i + 1;
            else if (a->menu_folder == i + 1)
                a->menu_folder = i;
            changed = 1;
        }
    }
}

/* Seeds the folder list and the book memberships from the books of the model. */
static void folders_init(App *a)
{
    a->n_folders = 0;
    for (int i = 0; i < a->m.nbooks; i++) {
        a->book_folders[i] = 0;
        const char *f = a->books[i].folder;
        if (!f || !f[0])
            continue;
        int seen = 0;
        for (int j = 0; j < a->n_folders; j++)
            if (!strcmp(a->folders[j], f))
                seen = 1;
        if (!seen && a->n_folders < MAX_FOLDERS)
            snprintf(a->folders[a->n_folders++], sizeof(a->folders[0]), "%s", f);
    }
    folders_resort(a);
    for (int i = 0; i < a->m.nbooks; i++) {
        const char *f = a->books[i].folder;
        int fi = f && f[0] ? folder_find(a, f) : -1;
        if (fi >= 0)
            book_set_folder(a, i, fi, 1);
    }
}

/* Adds a folder in A-Z order. Returns its index, -2 if the name exists, -1 if full. */
static int folder_add(App *a, const char *name)
{
    if (folder_find(a, name) >= 0)
        return -2;
    if (a->n_folders >= MAX_FOLDERS)
        return -1;
    snprintf(a->folders[a->n_folders], sizeof(a->folders[0]), "%s", name);
    a->n_folders++;
    folders_resort(a);
    return folder_find(a, name);
}

/* Deletes a folder; its books stay in the library (and in their other folders). */
static void folder_remove(App *a, int fi)
{
    if (fi < 0 || fi >= a->n_folders)
        return;
    uint8_t low = (uint8_t)((1u << fi) - 1);
    for (int i = 0; i < a->m.nbooks; i++) {
        uint8_t m = a->book_folders[i];
        a->book_folders[i] = (uint8_t)((m & low) | ((m >> (fi + 1)) << fi));
    }
    for (int j = fi; j < a->n_folders - 1; j++)
        snprintf(a->folders[j], sizeof(a->folders[j]), "%s", a->folders[j + 1]);
    a->n_folders--;
    a->folders[a->n_folders][0] = '\0';
    if (a->lib_folder == fi)
        a->lib_folder = -1;
    else if (a->lib_folder > fi)
        a->lib_folder--;
    if (a->folder_target == fi)
        a->folder_target = -1;
    else if (a->folder_target > fi)
        a->folder_target--;
    if (a->menu_folder == fi)
        a->menu_folder = -1;
    else if (a->menu_folder > fi)
        a->menu_folder--;
}

/* Takes every book out of a folder; the folder itself stays. */
static void folder_dissociate(App *a, int fi)
{
    for (int i = 0; i < a->m.nbooks; i++)
        book_set_folder(a, i, fi, 0);
}

/* Number of books inside a folder. */
static int folder_book_count(const App *a, int fi)
{
    int n = 0;
    for (int i = 0; i < a->m.nbooks; i++)
        if ((a->book_folders[i] >> fi) & 1)
            n++;
    return n;
}

/* Opens the checklist of a folder: ticked books are inside, Select toggles. */
static void folder_checklist_open(App *a, int fi)
{
    if (fi < 0 || fi >= a->n_folders)
        return;
    a->folder_target = fi;
    for (int i = 0; i < a->m.nbooks; i++)
        a->folder_marks[i] = (uint8_t)((a->book_folders[i] >> fi) & 1);
    a->sub = SUB_FOLDERBOOKS;
    a->sel = 0;
    a->scroll = 0;
}

/* Applies the checklist ticks: ticked books join the folder, unticked ones leave it. */
static void folder_save(App *a)
{
    int fi = a->folder_target;
    if (fi < 0 || fi >= a->n_folders) {
        a->folder_target = -1;
        return;
    }
    for (int i = 0; i < a->m.nbooks; i++)
        book_set_folder(a, i, fi, a->folder_marks[i] != 0);
    char msg[ACTION_LEN];
    snprintf(msg, sizeof(msg), "folder:%s (%d)", a->folders[fi], folder_book_count(a, fi));
    queue_action(a, msg);
    toast(a, T(a, "Dossier enregistr\xC3\xA9"));
    a->folder_target = -1;
    rd_store_save(a); /* folder placement is saved in the store */
}

/* Opens the folder picker of a book ("Ajouter au dossier"): Select ticks a folder. */
static void book_folders_open(App *a, int bi)
{
    if (bi < 0 || bi >= a->m.nbooks)
        return;
    if (a->n_folders <= 0) {
        toast(a, T(a, "Cr\xC3\xA9" "ez d\xE2\x80\x99" "abord un dossier"));
        return;
    }
    a->folder_book = bi;
    a->folder_sel = a->sel; /* restored on Back */
    a->folder_scroll = a->scroll;
    for (int fi = 0; fi < MAX_FOLDERS; fi++)
        a->folder_pick[fi] = (uint8_t)(fi < a->n_folders && ((a->book_folders[bi] >> fi) & 1));
    a->sub = SUB_BOOKFOLDERS;
    a->sel = 0;
    a->scroll = 0;
}

/* Applies the folder picker ticks: ticked folders hold the book, unticked ones drop it. */
static void book_folders_save(App *a)
{
    int bi = a->folder_book;
    a->folder_book = -1;
    if (bi < 0 || bi >= a->m.nbooks)
        return;
    uint8_t before = a->book_folders[bi];
    uint8_t after = 0;
    for (int fi = 0; fi < a->n_folders && fi < MAX_FOLDERS; fi++)
        if (a->folder_pick[fi])
            after |= (uint8_t)(1u << fi);
    a->book_folders[bi] = after;
    if (after == before)
        return;
    rd_store_save(a); /* folder placement is saved in the store */
    char title[96];
    snprintf(title, sizeof(title), "%s", a->books[bi].title);
    int count = 0;
    for (int fi = 0; fi < a->n_folders; fi++)
        if ((after >> fi) & 1)
            count++;
    char msg[ACTION_LEN];
    snprintf(msg, sizeof(msg), "book-folder:%s:%d", title, count);
    queue_action(a, msg);
    toast(a, T(a, after ? "Livre ajout\xC3\xA9 au dossier" : "Livre retir\xC3\xA9 du dossier"));
    library_clamp(a);
}

static int set_base(int cat)
{
    int b = 0;
    for (int c = 0; c < cat && c < SET_CAT_COUNT; c++)
        b += SET_CATS[c].count;
    return b;
}

static void settings_defaults(App *a)
{
    int base = 0;
    for (int c = 0; c < SET_CAT_COUNT; c++) {
        for (int i = 0; i < SET_CATS[c].count; i++) {
            if (base + i < SET_STATE_MAX)
                a->set_state[base + i] = SET_CATS[c].items[i].def;
        }
        base += SET_CATS[c].count;
    }
}

static int cat_tabs_row(const SetCategory *cat)
{
    for (int i = 0; i < cat->count; i++)
        if (cat->items[i].live == LIV_TABS)
            return i;
    return 0;
}

/* ---- clock, date and weather derived from the settings ---- */

static int parse_hhmm(const char *s)
{
    int h = 10, m = 42;
    if (s && sscanf(s, "%d:%d", &h, &m) != 2) {
        h = 10;
        m = 42;
    }
    return h * 60 + m;
}

/* Minutes since midnight after the time zone of the chosen place. */
static int minutes_now(const App *a)
{
    int mins;
    if (a->m.time_local) {
        mins = parse_hhmm(a->m.time); /* platform already gives local time */
    } else {
        int tz = a->tz;
        if (tz < 0 || tz >= (int)(sizeof(TZ_OFF) / sizeof(TZ_OFF[0])))
            tz = 3;
        mins = parse_hhmm(a->m.time) + (a->tz_custom ? a->tz_custom_min : TZ_OFF[tz] * 60);
    }
    if (a->now > a->clk_base)
        mins += (a->now - a->clk_base) / 60000; /* the clock moves forward with real time */
    return ((mins % 1440) + 1440) % 1440;
}

static void time_text(const App *a, char *out, size_t n)
{
    int mins = minutes_now(a);
    int h = mins / 60, m = mins % 60;
    if (SV(a, CAT_GENERAL, G_1224)) {
        const char *ap = h < 12 ? "AM" : "PM";
        int h12 = h % 12;
        if (h12 == 0)
            h12 = 12;
        snprintf(out, n, "%d:%02d %s", h12, m, ap);
    } else {
        snprintf(out, n, "%02d:%02d", h, m);
    }
}

static void date_text(const App *a, char *out, size_t n)
{
    static const char *MONTHS_FR[12] = {"janv.", "f\xC3\xA9" "v.", "mars", "avr.", "mai", "juin",
                                         "juil.", "ao\xC3\xBB" "t", "sept.", "oct.", "nov.", "d\xC3\xA9" "c."};
    static const char *MONTHS_EN[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    int d = a->today_d, mo = a->today_m, y = a->today_y;
    int fmt = SV(a, CAT_GENERAL, G_DATEFMT);
    if (fmt == 0)
        snprintf(out, n, "%02d/%02d/%04d", d, mo, y);
    else if (fmt == 1)
        snprintf(out, n, "%04d-%02d-%02d", y, mo, d);
    else if (a->lang == 1)
        snprintf(out, n, "%d %s %d", d, MONTHS_EN[mo - 1], y);
    else
        snprintf(out, n, "%d %s %d", d, MONTHS_FR[mo - 1], y);
}

/* ---- calendar helpers (Agenda, Tasks, reminders) ---- */
#define TODAY_YEAR (a->today_y)
#define TODAY_MONTH (a->today_m)
#define TODAY_DAY (a->today_d)

static int leap_year(int y)
{
    return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
}

static int month_days(int y, int m)
{
    static const int D[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m < 1)
        m = 1;
    if (m > 12)
        m = 12;
    return D[m - 1] + (m == 2 && leap_year(y));
}

/* Days since 1970-01-01 (Howard Hinnant's civil calendar algorithms). */
static long days_from_civil(int y, int m, int d)
{
    y -= m <= 2;
    long era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (unsigned)((153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1);
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (long)doe - 719468;
}

static void civil_from_days(long z, int *yy, int *mm, int *dd)
{
    z += 719468;
    long era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long y = (long)yoe + era * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    unsigned d = doy - (153 * mp + 2) / 5 + 1;
    unsigned m = mp + (mp < 10 ? 3 : -9);
    y += (m <= 2);
    *yy = (int)y;
    *mm = (int)m;
    *dd = (int)d;
}

static void date_move(int *y, int *m, int *d, int delta)
{
    civil_from_days(days_from_civil(*y, *m, *d) + delta, y, m, d);
}

/* 0 = Monday .. 6 = Sunday. */
static int weekday_mon(int y, int m, int d)
{
    long z = days_from_civil(y, m, d);
    int w = (int)((z + 4) % 7); /* 1970-01-01 was a Thursday */
    if (w < 0)
        w += 7;
    return (w + 6) % 7;
}

static const char *const MONTH_KEYS[12] = {
    "janvier", "f\xC3\xA9" "vrier", "mars", "avril", "mai", "juin", "juillet", "ao\xC3\xBB" "t",
    "septembre", "octobre", "novembre", "d\xC3\xA9" "cembre",
};
static const char *const WDAY_KEYS[7] = {"lun.", "mar.", "mer.", "jeu.", "ven.", "sam.", "dim."};

static void fmt_date_long(const App *a, int y, int m, int d, char *out, size_t n)
{
    if (m < 1)
        m = 1;
    if (m > 12)
        m = 12;
    snprintf(out, n, "%s %d %s %d", T(a, WDAY_KEYS[weekday_mon(y, m, d)]), d, T(a, MONTH_KEYS[m - 1]), y);
}

static void event_when(const App *a, Event *e)
{
    char hm[16] = "";
    if (e->hour >= 0)
        snprintf(hm, sizeof(hm), " %02d:%02d", e->hour, e->minute);
    long dd = days_from_civil(e->year, e->month, e->day) - days_from_civil(TODAY_YEAR, TODAY_MONTH, TODAY_DAY);
    if (dd == 0)
        snprintf(e->when, sizeof(e->when), "%s%s", T(a, "Aujourd’hui"), hm);
    else if (dd == 1)
        snprintf(e->when, sizeof(e->when), "%s%s", T(a, "Demain"), hm);
    else
        snprintf(e->when, sizeof(e->when), "%02d/%02d%s", e->day, e->month, hm);
}

/* Copies at most n-1 bytes of UTF-8 text without cutting a character. */
static void utf8_clip(char *dst, size_t n, const char *src)
{
    if (n == 0)
        return;
    size_t i = 0;
    while (src && src[i] && i + 1 < n)
        i++;
    if (src && src[i])
        while (i > 0 && ((unsigned char)src[i] & 0xC0) == 0x80)
            i--;
    if (i > 0 && src)
        memcpy(dst, src, i);
    dst[i] = '\0';
}

/* Weather of the chosen city: only the real forecast loaded by the Météo app
 * is shown; before the first fetch the bar shows "--" instead of invented data. */
static int weather_known(const App *a)
{
    return a->wx_state == 1 && !strcmp(a->wx_city, a->location);
}

static int weather_temp(const App *a)
{
    return weather_known(a) ? (int)lround(a->wx_temp) : 0;
}

static int weather_kind(const App *a)
{
    if (!weather_known(a))
        return WEATHER_CLOUD;
    return (a->wx_code == 0 || a->wx_code == 1) ? WEATHER_SUN : WEATHER_CLOUD;
}

static void temp_text(const App *a, char *out, size_t n)
{
    if (!weather_known(a)) {
        snprintf(out, n, "-- \xC2\xB0" "%s", SV(a, CAT_GENERAL, G_TEMP) == 1 ? "F" : "C");
        return;
    }
    int tc = weather_temp(a);
    if (SV(a, CAT_GENERAL, G_TEMP) == 1)
        snprintf(out, n, "%d \xC2\xB0" "F", tc * 9 / 5 + 32);
    else
        snprintf(out, n, "%d \xC2\xB0" "C", tc);
}

static void apply_city(App *a, int idx)
{
    if (idx < 0 || idx >= CITY_COUNT)
        idx = 0;
    a->city = idx;
    a->tz = CITY_TZ[idx];
    a->city_custom = 0;
    a->tz_custom = 0;
    a->wx_has_coords = 0;
    snprintf(a->location, sizeof(a->location), "%s", CITIES[idx]);
}

static void apply_country(App *a, int idx)
{
    if (idx < 0 || idx >= COUNTRY_COUNT)
        idx = 0;
    a->country = idx;
    a->tz = COUNTRIES[idx].tz;
    a->tz_custom = 0;
    SV(a, CAT_GENERAL, G_TEMP) = (uint8_t)COUNTRIES[idx].temp_f;
}

/* Storage shared by the Stockage rows and the chart: the total and the free
 * space come from the Kindle filesystem; the used space is the whole user
 * partition (total - free), the book files are a part of it. */
static int storage_reserved_mo(void) { return 1100 + 200; } /* system and apps */
static int storage_total_mo(const App *a)
{
    (void)a;
    long t = app_storage_total_mb();
    if (t <= 0)
        t = storage_reserved_mo() + 2048;
    return (int)t;
}
/* Real size of the book files (documents + our downloads). */
static int storage_books_mo(const App *a)
{
    (void)a;
    long bytes = app_library_bytes();
    if (bytes < 0)
        bytes = 0;
    return (int)((bytes + 524287) / 1048576); /* nearest MB */
}
/* Space used on the whole disk: total - free. */
static int storage_used_mo(const App *a)
{
    long f = app_storage_free_mb();
    if (f >= 0) {
        int u = storage_total_mo(a) - (int)f;
        if (u < 0)
            u = 0;
        int books = storage_books_mo(a);
        return u < books ? books : u;
    }
    return storage_books_mo(a) + storage_reserved_mo();
}
static int storage_free_mo(const App *a)
{
    long f = app_storage_free_mb();
    if (f >= 0) {
        int t = storage_total_mo(a);
        if (f > t)
            f = t;
        return (int)f;
    }
    int ff = storage_total_mo(a) - storage_reserved_mo() - storage_books_mo(a);
    return ff < 0 ? 0 : ff;
}
static void storage_go_text(int mo, char *out, size_t n)
{
    if (mo < 0)
        mo = 0;
    if (mo < 1000)
        snprintf(out, n, "%d Mo", mo);
    else
        snprintf(out, n, "%d,%d Go", mo / 1000, (mo % 1000) / 100);
}

/* Text shown on the right of a settings row. */
static void set_value_text(App *a, const SetItem *it, int cat, int idx, char *out, size_t n)
{
    out[0] = '\0';
    switch (it->live) {
    case LIV_ST_USED:
        storage_go_text(storage_used_mo(a), out, n);
        return;
    case LIV_ST_FREE:
        storage_go_text(storage_free_mo(a), out, n);
        return;
    case LIV_ST_TOTAL:
        storage_go_text(storage_total_mo(a), out, n);
        return;
    case LIV_NAME:
        snprintf(out, n, "%s", a->user_name[0] ? a->user_name : T(a, "Non d\xC3\xA9" "fini"));
        return;
    case LIV_LANG:
        snprintf(out, n, "%s", a->lang >= 0 && a->lang < LANG_COUNT ? LANGUAGES[a->lang] : "");
        return;
    case LIV_DATE:
        date_text(a, out, n);
        return;
    case LIV_TIME:
        time_text(a, out, n);
        return;
    case LIV_BATTERY:
        snprintf(out, n, "%s", a->m.battery ? a->m.battery : "");
        return;
    case LIV_COUNTRY:
        snprintf(out, n, "%s", a->country >= 0 && a->country < COUNTRY_COUNT ? T(a, COUNTRIES[a->country].name) : "");
        return;
    case LIV_CITY:
        snprintf(out, n, "%s", T(a, a->location));
        return;
    case LIV_TABS:
        snprintf(out, n, "%d / %d", visible_count(a), TAB_COUNT);
        return;
    case LIV_IP:
        snprintf(out, n, "%s", (a->wifi && !a->airplane && a->m.wifi && !a->m.airplane) ? T(a, "Connecté")
                                                                                     : T(a, "Hors ligne"));
        return;
    default:
        break;
    }
    int v = SV(a, cat, idx);
    if (it->opts && it->nopts > 0) {
        if (v < 0 || v >= it->nopts)
            v = 0;
        snprintf(out, n, "%s", T(a, it->opts[v]));
    }
}

static void setting_changed(App *a, int cat, int idx)
{
    int v = SV(a, cat, idx);
    int specific = 1;
    if (cat == CAT_GENERAL) {
        if (idx == G_LANG) {
            static const char *CODES[] = {"fr", "en", "es", "de", "it", "pt"};
            if (v < 0 || v >= LANG_COUNT)
                v = 0;
            a->lang = v;
            char msg[32];
            snprintf(msg, sizeof(msg), "lang:%s", CODES[v]);
            queue_action(a, msg);
            toast(a, LANGUAGES[v]);
        } else if (idx == G_COUNTRY) {
            apply_country(a, v);
        } else if (idx == G_CITY) {
            apply_city(a, v);
        }
        /* date format, 12/24 h, time zone and unit are read directly. */
    } else if (cat == CAT_APPEARANCE) {
        if (idx == A_THEME) {
            a->dark = v;
            queue_action(a, v ? "theme:dark" : "theme:light");
            toast(a, v ? T(a, "Th\xC3\xA8" "me sombre") : T(a, "Th\xC3\xA8" "me clair"));
        }
    } else if (cat == CAT_TABS) {
        if (idx == T_LABELS) {
            a->tab_labels = v;
            queue_action(a, v ? "tab-labels:on" : "tab-labels:off");
        }
    } else if (cat == CAT_LIBRARY) {
        if (idx == L_SORT) {
            library_set_sort(a, v);
            if (a->tab == TAB_BOOKS) {
                a->sel = 0;
                a->scroll = 0;
            }
        }
    } else if (cat == CAT_SLEEP) {
        if (idx == S_ROTATION) {
            a->wp_mode = (WallpaperMode)v;
            queue_action(a, v == WP_DAILY ? "wallpaper-mode:daily"
                             : v == WP_WEEKLY ? "wallpaper-mode:weekly"
                             : v == WP_FIXED ? "wallpaper-mode:fixed"
                             : "wallpaper-mode:every-sleep");
        }
    } else if (cat == CAT_EINK) {
        if (idx == E_CONTRAST) {
            a->contrast = v;
            queue_action(a, "contrast");
        } else {
            specific = 0;
        }
    } else if (cat == CAT_NET) {
        if (idx == N_WIFI) {
            a->wifi = v;
            if (v)
                a->airplane = 0;
            queue_action(a, v ? "wifi:on" : "wifi:off");
            toast(a, v ? T(a, "Wi-Fi activ\xC3\xA9") : T(a, "Wi-Fi d\xC3\xA9" "sactiv\xC3\xA9"));
        } else if (idx == N_AIRPLANE) {
            a->airplane = v;
            if (v) {
                a->wifi = 0;
                SV(a, CAT_NET, N_WIFI) = 0;
                queue_action(a, "wifi:off");
            }
            queue_action(a, v ? "airplane:on" : "airplane:off");
            toast(a, v ? T(a, "Mode avion activ\xC3\xA9") : T(a, "Mode avion d\xC3\xA9" "sactiv\xC3\xA9"));
        } else if (idx == N_USB) {
            queue_action(a, v ? "usb:drive" : "usb:network");
            toast(a, v ? T(a, "USB : branche le c\xC3\xA2ble au PC") : T(a, "Transfert USB d\xC3\xA9" "sactiv\xC3\xA9"));
        } else {
            specific = 0;
        }
    } else if (cat == CAT_BATTERY || cat == CAT_STORAGE || cat == CAT_CLOUD || cat == CAT_SYSTEM) {
        specific = 0;
    }
    /* Text, reading, home, sleep, e-ink and dictionary rows are read directly by the UI. */
    if (!specific) {
        char msg[96];
        snprintf(msg, sizeof(msg), "set:%d.%d=%d", cat, idx, v);
        queue_action(a, msg);
    }
}

static void act_setting(App *a, int cat, int idx)
{
    const SetItem *it = &SET_CATS[cat].items[idx];
    switch (it->kind) {
    case SK_INFO:
        return;
    case SK_VALUE: {
        /* Every value setting opens a submenu list; nothing changes on a simple click. */
        if (it->live != LIV_NONE)
            return;
        if (!it->opts || it->nopts <= 1)
            return;
        a->picker = 4;
        a->picker_row = idx;
        a->sel = SV(a, cat, idx);
        if (a->sel < 0 || a->sel >= it->nopts)
            a->sel = 0;
        a->scroll = 0;
        move_sel(&a->sel, &a->scroll, it->nopts, SET_VIS, 0);
        return;
    }
    case SK_TOGGLE: {
        SV(a, cat, idx) = (uint8_t)(!SV(a, cat, idx));
        setting_changed(a, cat, idx);
        rd_store_save(a);
        return;
    }
    case SK_SUB:
        a->picker_row = idx;
        if (it->live == LIV_TABS) {
            a->sub = SUB_TABS;
            a->sel = 0;
            a->scroll = 0;
        } else if (it->live == LIV_LANG) {
            a->picker = 3;
            a->sel = a->lang;
            a->scroll = 0;
            move_sel(&a->sel, &a->scroll, LANG_COUNT, SET_VIS, 0);
        } else if (it->live == LIV_COUNTRY) {
            a->picker = 1;
            a->sel = a->country;
            a->scroll = 0;
            move_sel(&a->sel, &a->scroll, COUNTRY_COUNT, SET_VIS, 0);
        } else if (it->live == LIV_CITY) {
            a->picker = 2;
            a->sel = a->city_custom ? 0 : a->city + 1; /* row 0 = "Autre ville…" */
            a->scroll = 0;
            move_sel(&a->sel, &a->scroll, CITY_COUNT + 1, SET_VIS, 0);
        }
        return;
    case SK_ACTION:
        if (it->live == LIV_NAME) {
            kbd_open(a, 0);
        } else if (it->live == LIV_PREVIEW) {
            if (a->wp_index < 0 && a->n_wallpapers > 0)
                a->wp_index = pick_wallpaper(a);
            a->sleep_preview = 1;
        } else if (it->live == LIV_REFRESH_FULL) {
            queue_action(a, "refresh:full");
            toast(a, T(a, "\xC3\x89" "cran rafra\xC3\xAE" "chi"));
        } else if (it->live == LIV_CREDITS) {
            toast(a, T(a, "Fonds d\xE2\x80\x99" "\xC3\xA9" "cran : Revive et eink-screens"));
        } else if (it->info) {
            if (!strncmp(it->info, "open:Wifi", 9) && (!a->wifi || a->airplane)) {
                a->wifi = 1;
                a->airplane = 0;
                SV(a, CAT_NET, N_WIFI) = 1;
                SV(a, CAT_NET, N_AIRPLANE) = 0;
                queue_action(a, "wifi:on");
                rd_store_save(a);
            }
            queue_action(a, it->info);
            if (!strncmp(it->info, "cloud:", 6))
                toast(a, T(a, "Fonction bient\xC3\xB4t disponible"));
            else
                toast(a, T(a, it->label));
        }
        return;
    }
}


/* ---- create ---- */

App *app_create(const AppModel *model)
{
    App *a = calloc(1, sizeof(*a));
    if (!a)
        return NULL;
    a->m = *model;
    int n = a->m.nbooks > MAX_BOOKS ? MAX_BOOKS : a->m.nbooks;
    a->m.nbooks = n;
    a->base_books = n;
    for (int i = 0; i < n; i++)
        a->books[i] = model->books[i];
    a->m.books = a->books;

    a->nevents = model->nevents > MAX_EVENTS ? MAX_EVENTS : model->nevents;
    for (int i = 0; i < a->nevents; i++) {
        a->events[i] = model->events[i];
        if (a->events[i].year == 0) {
            a->events[i].year = TODAY_YEAR;
            a->events[i].month = TODAY_MONTH;
            a->events[i].day = TODAY_DAY;
        }
    }
    a->m.events = a->events;
    a->m.nevents = a->nevents;

    a->ntasks = model->ntasks > MAX_TASKS ? MAX_TASKS : model->ntasks;
    for (int i = 0; i < a->ntasks; i++)
        a->tasks[i] = model->tasks[i];
    a->m.tasks = a->tasks;
    a->m.ntasks = a->ntasks;

    int nw = model->n_wallpapers > MAX_WALLPAPERS ? MAX_WALLPAPERS : model->n_wallpapers;
    a->m.n_wallpapers = nw;
    for (int i = 0; i < nw; i++) {
        a->wallpapers[i] = model->wallpapers[i];
        a->wp_thumbs[i] = model->wallpaper_thumbs[i];
    }
    a->n_wallpapers = nw;
    a->wp_index = -1;
    a->wp_mode = WP_EVERY_SLEEP;

    for (int i = 0; i < TAB_COUNT; i++)
        a->tab_on[i] = 1;
    a->tab = TAB_HOME;
    a->sel = HOME_SEL_NONE;
    a->setup = !model->setup_done;
    a->wifi = model->wifi;
    a->airplane = model->airplane;
    a->tab_labels = 1;
    a->set_cat = -1;
    for (int i = 0; i < HW_COUNT; i++) {
        a->wg_col[i] = (int8_t)(i % HOME_COLS);
        a->wg_row[i] = (int8_t)(i / HOME_COLS);
        a->wg_w[i] = 1;
        a->wg_h[i] = 1;
        a->widgets[i] = (uint8_t)i;
    }
    a->n_widgets = HW_COUNT;
    a->wg_opt[HW_AGENDA] = 2;    /* events shown on the Agenda widget */
    a->wg_opt[HW_TASKS] = 0;     /* 1 = also show done tasks */
    a->wg_opt[HW_NOTES] = 0;     /* 0 = reader notes, 1 = Bloc-notes */
    a->wg_opt[HW_WEATHER] = 0;
    a->wg_opt[HW_TROPHIES] = 0;  /* 1 = show the next trophy */
    a->wg_opt[HW_STORAGE] = 0;   /* 1 = free space as the big number */
    a->wg_opt[HW_BATTERY] = 1;   /* 1 = estimated autonomy in the footer */
    a->wg_menu_kind = -1;
    a->wg_move = -1;
    a->home_cover = 1;
    a->home_stats = 1;
    a->streak = model->streak > 0 ? model->streak : 0;
    a->rd_bm_n = 0;
    a->rd_hl_n = 0;
    a->rd_note_n = 0;
    a->rd_saved_book = -1;
    a->rd_last_book = -1;
    a->today_y = model->today_year > 0 ? model->today_year : 2026;
    a->today_m = model->today_month > 0 ? model->today_month : 12;
    a->today_d = model->today_day > 0 ? model->today_day : 26;
    a->dl_book = -1;
    a->tr_focus = 0;
    a->br_focus = 0;
    a->rd_sess_ch = 0;
    a->rd_sess_pg = 0;
    a->rd_menu_back = RDM_MAIN;
    a->rd_word_idx = -1;
    a->rd_jump_off = -1;
    a->rd_xlate_lang = 0;
    a->rd_pick = 0;
    a->apps_icons = 1;
    a->apps_desc = 1;
    a->apps_layout = 0;
    a->apps_sort = 0;
    a->apps_hidden = 0;
    a->apps_recent_n = 0;
    a->dict_lang = 0;
    a->tr_src = 0;
    a->tr_tgt = 1;
    a->wiki_lang = 0;
    a->ch_ep = -1;
    a->ch_sel = -1;
    a->sd_diff = 0;
    a->ms_cur = 40;
    a->sn_speed = 1;
    snprintf(a->calc_disp, sizeof(a->calc_disp), "0");
    a->calc_fresh = 1;
    a->clk_sel = 0;
    a->ag_mode = 0;
    a->ag_year = a->today_y;
    a->ag_month = a->today_m;
    a->ag_day = a->today_d;
    a->ag_edit = -1;
    a->ch_depth = 1; /* 0 easy, 1 medium, 2 hard */
    a->ch_show_moves = 1;
    a->ch_undo_n = 0;
    a->lib_folder = -1;
    a->folder_target = -1;
    a->rename_book = -1;
    a->folder_book = -1;
    a->menu_folder = -1;
    a->confirm_book = -1;
    folders_init(a);
    settings_defaults(a);
    a->contrast = SV(a, CAT_EINK, E_CONTRAST);
    SV(a, CAT_NET, N_WIFI) = (uint8_t)(model->wifi ? 1 : 0);
    SV(a, CAT_NET, N_AIRPLANE) = (uint8_t)(model->airplane ? 1 : 0);
    a->lang = 0;
    apply_country(a, 0);
    apply_city(a, 0);
    a->kbd_page = 0;
    a->sort = SORT_RECENT;
    a->now = 100000;
    a->clk_base = 100000;
    a->boot_until = a->now + 2500;
    a->rng = (uint32_t)time(NULL) ^ (uint32_t)(uintptr_t)a;
    if (a->rng == 0)
        a->rng = 0x9E3779B9u;
    rebuild_order(a);
    rd_store_load(a); /* saved translations, words, vocabulary, notes, agenda, tasks, position */
    trophy_init(a);   /* badges depend on the loaded counters and progress */
    for (int i = 0; i < a->nevents; i++)
        event_when(a, &a->events[i]);
    a->ag_edit = -1;
    if (a->setup)
        setup_enter(a, SETUP_WELCOME);
    return a;
}

void app_destroy(App *a)
{
    rd_dl_free(a);
    for (int i = 0; i < a->rd_xl_n; i++)
        free(a->rd_xl[i].text);
    for (int i = 0; i < a->rd_tr_n; i++) {
        free(a->rd_tr[i].in);
        free(a->rd_tr[i].out);
    }
    free(a);
}

/* ---- actions ---- */

/* Formats the built-in reader opens directly; other books (MOBI, AZW3, PDF,
 * FB2, DJVU, CBZ, Markdown) are handed to the platform reader (KOReader). */
static int rd_native_file(const char *file)
{
    const char *dot = strrchr(file ? file : "", '.');
    return dot && (!strcasecmp(dot, ".epub") || !strcasecmp(dot, ".txt") || !strcasecmp(dot, ".md") ||
                   !strcasecmp(dot, ".mobi") || !strcasecmp(dot, ".azw") || !strcasecmp(dot, ".azw3"));
}

/* True when the date comes from a real clock (not 1970 before the first sync). */
static int clock_ok(const App *a)
{
    return a->today_y >= 2020 && a->today_y <= 2100 && a->today_m >= 1 && a->today_m <= 12 && a->today_d >= 1 &&
           a->today_d <= 31;
}

/* Adds reading minutes to the per-book counter of the current year. */
static void ymin_add(App *a, int bi, int mins)
{
    if (!clock_ok(a) || bi < 0 || bi >= a->m.nbooks || mins <= 0)
        return;
    if (a->y_min_year != a->today_y) {
        memset(a->y_min, 0, sizeof(a->y_min));
        a->y_min_year = a->today_y;
    }
    a->y_min[bi] += mins;
}

static void open_book(App *a, Book *b)
{
    if (!b)
        return;
    int bi = (int)(b - a->books);
    int was_started = b->progress > 0;
    /* Comics (AZW3/MOBI full of page images) open in the built-in image viewer. */
    if (b->file[0]) {
        int cstart = 0;
        if (SV(a, CAT_READING, R_RESUME) && a->rd_bk_pg[bi] > 0)
            cstart = a->rd_bk_pg[bi];
        int cpage = 0, cpages = 0, csecs = 0;
        if (app_open_comic(b->file, cstart, &cpage, &cpages, &csecs)) {
            /* A comic is remembered like any book: last page, progress and time. */
            int old_pct = a->books[bi].progress;
            int pct = cpages > 0 ? (cpage + 1) * 100 / cpages : 100;
            if (pct > 100)
                pct = 100;
            int turned = cpage - cstart;
            if (turned < 0)
                turned = 0;
            a->rd_bk_ch[bi] = 0;
            a->rd_bk_pg[bi] = cpage;
            a->rd_bk_pct[bi] = pct;
            a->books[bi].progress = pct;
            a->books[bi].total_pages = cpages;
            snprintf(a->books[bi].chapter, sizeof(a->books[bi].chapter), "%s %d/%d", T(a, "Page"), cpage + 1,
                     cpages);
            a->rd_last_book = bi;
            if (SV(a, CAT_READING, R_RESUME)) {
                a->rd_saved_book = bi;
                a->rd_saved_ch = 0;
                a->rd_saved_pg = cpage;
            }
            a->rd_turns += turned;
            a->stat_pages += turned + 1;
            int mins = csecs / 60;
            if (mins > 0) {
                a->stat_minutes += mins;
                a->bk_minutes[bi] += mins;
                ymin_add(a, bi, mins);
                mstat_roll(a);
                a->m_top_min[bi] += mins;
                mstat_sync_top(a);
                mstat_add_minutes(a, mins);
            }
            mstat_add_turns(a, turned);
            mstat_add_pages(a, turned + 1, 0);
            if (!was_started)
                mstat_add_started(a, bi);
            if (old_pct < 100 && pct >= 100)
                mstat_add_finished(a, bi);
            mark_read_today(a);
            rebuild_order(a);
            rd_store_save(a);
            trophy_check(a);
            char text[160];
            snprintf(text, sizeof(text), T(a, "Page %d/%d enregistr\xC3\xA9" "e"), cpage + 1, cpages);
            toast(a, text);
            return;
        }
    }
    if (b->downloaded) {
        if (!rd_native_file(b->file) || !rd_dl_load(a, bi)) {
            toast(a, T(a, "Impossible de lire ce livre"));
            return;
        }
    } else if (a->dl_book >= 0) {
        rd_dl_free(a);
    }
    int prev_book = a->rd_book_idx;
    if (a->open == OPEN_BOOK && prev_book >= 0 && prev_book < a->m.nbooks && prev_book != bi)
        rd_save_position(a);
    a->open = OPEN_BOOK;
    a->rd_book_idx = bi;
    if (a->rd_book_idx != prev_book) {
        /* Bookmarks, highlights and notes belong to the book being read. */
        a->rd_bm_n = 0;
        a->rd_hl_n = 0;
        a->rd_note_n = 0;
    }
    a->rd_chapter = 0;
    a->rd_page = 0;
    int restored = 0;
    if (SV(a, CAT_READING, R_RESUME)) {
        if (a->rd_bk_ch[bi] > 0 || a->rd_bk_pg[bi] > 0 || a->rd_bk_pct[bi] > 0) {
            a->rd_chapter = a->rd_bk_ch[bi];
            a->rd_page = a->rd_bk_pg[bi];
            restored = 1;
        } else if (a->rd_saved_book == bi) {
            a->rd_chapter = a->rd_saved_ch;
            a->rd_page = a->rd_saved_pg;
            restored = 1;
        }
    }
    if (a->rd_chapter < 0 || a->rd_chapter >= rd_nch(a))
        a->rd_chapter = 0;
    if (a->rd_page < 0)
        a->rd_page = 0;
    if (restored && a->rd_bk_pct[bi] > 0)
        a->books[bi].progress = a->rd_bk_pct[bi];
    a->rd_last_book = bi;
    rebuild_order(a);
    a->rd_pag_valid = 0;
    a->rd_clock_last = a->now;
    /* Do not count the restored page again as a new page read. */
    a->rd_count_book = bi;
    a->rd_count_ch = a->rd_chapter;
    a->rd_count_pg = a->rd_page;
    /* The session triangle starts where the book is opened. */
    rd_anchor_here(a);
    a->rd_refresh_count = 0;
    a->rd_menu = RDM_CLOSED;
    a->rd_pick = 0;
    a->rd_menu_sel = 0;
    a->rd_menu_scroll = 0;
    a->rd_menu_back = RDM_MAIN;
    a->rd_jump_off = -1;
    snprintf(a->open_title, sizeof(a->open_title), "%s", b->title);
    rd_chapter_label(a, a->rd_chapter, a->open_chapter, sizeof(a->open_chapter));
    rd_after_chapter(a); /* online translation and Word Wise for the resumed chapter */
    char msg[ACTION_LEN];
    snprintf(msg, sizeof(msg), "open:%s", b->title);
    queue_action(a, msg);
    char text[160];
    snprintf(text, sizeof(text), T(a, "Ouverture de \xE2\x80\x9C%s\xE2\x80\x9D"), b->title);
    toast(a, text);
    if (!was_started)
        mstat_add_started(a, bi);
    mark_read_today(a);
    rd_store_save(a);   /* the last book read is written again on every opening */
    trophy_check(a);
}

static void act_open(App *a)
{
    open_book(a, selected_book(a));
}

/* Opens the selected item of Mes livres: a folder row or a book. */
static void library_open_sel(App *a)
{
    int nf = lib_nf(a);
    menu_close(a);
    if (a->sel == 0) {
        kbd_open(a, 22); /* search bar: type a title or an author */
        return;
    }
    if (a->sel > 0 && a->sel <= nf) {
        a->lib_folder = a->sel - 1;
        a->sel = 0;
        a->scroll = 0;
        return;
    }
    act_open(a);
}

/* Rows of covers visible at once in grid view. */
static int grid_rows_vis(const App *a)
{
    int rows = books_vis(a) / BOOKS_GRID_COLS;
    return rows < 1 ? 1 : rows;
}

/* First visible grid row: moves the scroll just enough to show row srow,
 * keeping whole rows aligned. */
static int grid_frow(int rows_total, int rows_vis, int srow, int frow)
{
    if (srow < frow)
        frow = srow;
    if (srow >= frow + rows_vis)
        frow = srow - rows_vis + 1;
    if (frow > rows_total - rows_vis)
        frow = rows_total - rows_vis;
    if (frow < 0)
        frow = 0;
    return frow;
}

/* Keeps the Mes livres selection inside the visible items and, in grid view,
 * on a row boundary. */
static void library_clamp(App *a)
{
    int list[MAX_BOOKS];
    int n = build_book_list(a, list);
    int nf = lib_nf(a);
    int total = 1 + nf + n; /* row 0 is the search bar */
    if (a->sel < 0)
        a->sel = 0;
    if (a->sel >= total)
        a->sel = total - 1;
    if (SV(a, CAT_LIBRARY, L_LAYOUT) == 1) {
        if (a->sel <= nf) {
            a->scroll = 0;
            return;
        }
        int cols = BOOKS_GRID_COLS;
        int frow = grid_frow((n + cols - 1) / cols, grid_rows_vis(a), (a->sel - 1 - nf) / cols, a->scroll / cols);
        a->scroll = frow * cols;
        return;
    }
    if (a->sel == 0 || nf + n <= 0) {
        a->sel = 0;
        a->scroll = 0;
        return;
    }
    int item = a->sel - 1;
    move_sel(&item, &a->scroll, nf + n, books_vis(a), 0);
    a->sel = item + 1;
}

/* Keeps the selection on a book of the list, else on the nearest visible row. */
static void library_select_book(App *a, int bi)
{
    int list[MAX_BOOKS];
    int n = build_book_list(a, list);
    int nf = lib_nf(a);
    for (int i = 0; i < n; i++)
        if (list[i] == bi) {
            a->sel = 1 + nf + i;
            break;
        }
    library_clamp(a);
}

/* Marks a book read (100) or unread (0); filters may then move it out of the list. */
static void mark_book(App *a, int bi, int progress, const char *toast_key)
{
    if (bi < 0 || bi >= a->m.nbooks)
        return;
    int old_pct = a->books[bi].progress;
    a->books[bi].progress = progress;
    if (progress == 100 && old_pct < 100)
        mstat_add_finished(a, bi);
    char msg[ACTION_LEN];
    snprintf(msg, sizeof(msg), "progress:%s:%d", a->books[bi].title, progress);
    queue_action(a, msg);
    toast(a, T(a, toast_key));
    library_select_book(a, bi);
    if (progress == 100)
        trophy_check(a);
}

/* A book of documents/ removed from Mes livres stays hidden after a restart:
 * the file is kept, only its name is written in the save. */
static int ignore_find(const App *a, const char *file)
{
    for (int i = 0; i < a->n_ignored; i++)
        if (!strcmp(a->ignored[i], file))
            return 1;
    return 0;
}

static void ignore_add(App *a, const char *file)
{
    if (!file || !file[0] || ignore_find(a, file) || a->n_ignored >= MAX_BOOKS)
        return;
    snprintf(a->ignored[a->n_ignored++], sizeof(a->ignored[0]), "%s", file);
}

/* Removes a book from the library and fixes the indices that followed it. */
static void book_remove(App *a, int bi)
{
    if (bi < 0 || bi >= a->m.nbooks)
        return;
    int n = a->m.nbooks;
    for (int i = bi; i < n - 1; i++) {
        a->books[i] = a->books[i + 1];
        a->book_folders[i] = a->book_folders[i + 1];
        a->rd_bk_ch[i] = a->rd_bk_ch[i + 1];
        a->rd_bk_pg[i] = a->rd_bk_pg[i + 1];
        a->rd_bk_pct[i] = a->rd_bk_pct[i + 1];
        a->bk_minutes[i] = a->bk_minutes[i + 1];
        a->m_top_min[i] = a->m_top_min[i + 1];
        a->y_min[i] = a->y_min[i + 1];
    }
    a->m.nbooks = n - 1;
    a->book_folders[n - 1] = 0;
    a->rd_bk_ch[n - 1] = a->rd_bk_pg[n - 1] = a->rd_bk_pct[n - 1] = 0;
    a->bk_minutes[n - 1] = 0;
    a->m_top_min[n - 1] = 0;
    a->y_min[n - 1] = 0;
    memset(&a->books[n - 1], 0, sizeof(a->books[n - 1]));
    if (a->rd_book_idx == bi) {
        a->rd_book_idx = -1;
        a->rd_bm_n = a->rd_hl_n = a->rd_note_n = 0;
    } else if (a->rd_book_idx > bi) {
        a->rd_book_idx--;
    }
    if (a->rd_saved_book == bi) {
        a->rd_saved_book = -1;
        a->rd_saved_ch = 0;
        a->rd_saved_pg = 0;
    } else if (a->rd_saved_book > bi) {
        a->rd_saved_book--;
    }
    if (a->rd_last_book == bi)
        a->rd_last_book = -1;
    else if (a->rd_last_book > bi)
        a->rd_last_book--;
    if (a->dl_book == bi)
        rd_dl_free(a);
    else if (a->dl_book > bi)
        a->dl_book--;
    rebuild_order(a);
}

/* ---- random wallpaper choice ---- */

static uint32_t rng_next(App *a)
{
    uint32_t x = a->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    a->rng = x ? x : 0x9E3779B9u;
    return a->rng;
}

static int wp_is_recent(const App *a, int idx, int window)
{
    for (int i = 0; i < window; i++) {
        int pos = (a->wp_hist_pos - 1 - i + WP_HIST) % WP_HIST;
        if (a->wp_hist[pos] == idx)
            return 1;
    }
    return 0;
}

/* Random wallpaper: any image not shown in the last WP_HIST sleeps. */
static int pick_wallpaper(App *a)
{
    int n = a->n_wallpapers;
    if (n <= 0)
        return -1;
    if (n == 1)
        return 0;
    int window = a->wp_hist_n;
    if (window > WP_HIST)
        window = WP_HIST;
    if (window > n - 1)
        window = n - 1;
    int idx = -1;
    for (int attempt = 0; attempt < 128 && idx < 0; attempt++) {
        int c = (int)(rng_next(a) % (uint32_t)n);
        if (!wp_is_recent(a, c, window))
            idx = c;
    }
    for (int step = 1; step <= n && idx < 0; step++) {
        int c = (a->wp_index + step) % n;
        if (c < 0)
            c += n;
        if (!wp_is_recent(a, c, window))
            idx = c;
    }
    if (idx < 0)
        idx = 0;
    a->wp_hist[a->wp_hist_pos] = idx;
    a->wp_hist_pos = (a->wp_hist_pos + 1) % WP_HIST;
    if (a->wp_hist_n < WP_HIST)
        a->wp_hist_n++;
    return idx;
}

/* Day counter for the daily/weekly wallpaper rotation: real date when the
 * clock is valid, so the rotation holds across restarts. */
static int wp_day_number(const App *a)
{
    if (a->today_y >= 2020 && a->today_y <= 2100 && a->today_m >= 1 && a->today_m <= 12 && a->today_d >= 1 &&
        a->today_d <= 31)
        return a->today_y * 372 + a->today_m * 31 + a->today_d;
    return a->now / 86400000;
}

static void choose_wallpaper(App *a)
{
    int n = a->n_wallpapers;
    if (n <= 0) {
        a->wp_index = -1;
        return;
    }
    int day = wp_day_number(a);
    int week = day / 7;
    int change = 0;
    switch (a->wp_mode) {
    case WP_EVERY_SLEEP:
        change = 1;
        break;
    case WP_DAILY:
        change = day != a->wp_last_day;
        break;
    case WP_WEEKLY:
        change = week != a->wp_last_week;
        break;
    default:
        change = 0;
        break;
    }
    if (a->wp_index < 0)
        change = 1;
    if (change) {
        int pick = pick_wallpaper(a);
        if (pick >= 0)
            a->wp_index = pick;
        a->wp_last_day = day;
        a->wp_last_week = week;
    }
    /* Always tell the platform which image to show: it decodes it only when
     * needed, and the chosen image may be kept between sleeps. */
    if (a->wp_index >= 0 && a->wp_index < n) {
        char msg[64];
        snprintf(msg, sizeof(msg), "wallpaper:%d/%d", a->wp_index + 1, n);
        queue_action(a, msg);
    }
}

/* ---- keys: pages ---- */

/* ---- star ratings, favorites and widget moving ---- */

/* Filled five-point star polygon (10 vertices, outer r, inner r * 0.42). */
static void draw_star_shape(Gfx *g, int cx, int cy, double r, uint8_t color)
{
    int xs[10], ys[10];
    double inner = r * 0.42;
    for (int i = 0; i < 10; i++) {
        double a = -1.5707963 + i * 0.6283185; /* start at the top */
        double rad = (i & 1) ? inner : r;
        xs[i] = cx + (int)(cos(a) * rad + (cos(a) < 0 ? -0.5 : 0.5));
        ys[i] = cy + (int)(sin(a) * rad + (sin(a) < 0 ? -0.5 : 0.5));
    }
    int ymin = ys[0], ymax = ys[0];
    for (int i = 1; i < 10; i++) {
        if (ys[i] < ymin) ymin = ys[i];
        if (ys[i] > ymax) ymax = ys[i];
    }
    for (int y = ymin; y <= ymax; y++) {
        double ix[10];
        int n = 0;
        for (int i = 0; i < 10; i++) {
            int j = (i + 1) % 10;
            int yi = ys[i], yj = ys[j];
            if ((yi <= y && yj > y) || (yj <= y && yi > y)) {
                double t = (double)(y - yi) / (double)(yj - yi);
                ix[n++] = xs[i] + t * (xs[j] - xs[i]);
            }
        }
        for (int i = 0; i < n; i++)
            for (int j = i + 1; j < n; j++)
                if (ix[j] < ix[i]) {
                    double tmp = ix[i];
                    ix[i] = ix[j];
                    ix[j] = tmp;
                }
        for (int i = 0; i + 1 < n; i += 2) {
            int x0 = (int)ceil(ix[i]);
            int x1 = (int)floor(ix[i + 1]);
            if (x1 >= x0)
                gfx_fill(g, x0, y, x1 - x0 + 1, 1, color);
        }
    }
}

/* Star: filled or outlined (smaller star in the background color inside). */
static void draw_star(Gfx *g, int cx, int cy, int r, int filled, uint8_t color, uint8_t bg)
{
    draw_star_shape(g, cx, cy, (double)r, color);
    if (!filled)
        draw_star_shape(g, cx, cy, (double)r * 0.58, bg);
}

/* Row of five rating stars; x is the left edge, cy the vertical center.
 * Returns the width used. */
static int draw_stars(Gfx *g, int x, int cy, int rating, int r, int step, uint8_t color, uint8_t bg)
{
    for (int i = 0; i < 5; i++)
        draw_star(g, x + r + i * step, cy, r, i < rating, color, bg);
    return 4 * step + 2 * r;
}

/* Filled heart (favorite mark) from the implicit heart curve
 * (x^2 + y^2 - 1)^3 - x^2 y^3 <= 0, fitted in a 2r x 2r box. */
static void draw_heart(Gfx *g, int cx, int cy, int r, uint8_t color)
{
    if (r < 1)
        return;
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            double x = dx / (double)r * 1.20;
            double y = 0.125 - 1.125 * (double)dy / (double)r;
            double q = x * x + y * y - 1.0;
            if (q * q * q - x * x * y * y * y <= 0.0)
                gfx_pixel(g, cx + dx, cy + dy, color);
        }
    }
}

/* Filled polygon (even-odd scanline) and its outline, for the chess pieces. */
static void fill_poly(Gfx *g, const int *px, const int *py, int n, uint8_t v)
{
    int ymin = py[0], ymax = py[0];
    for (int i = 1; i < n; i++) {
        if (py[i] < ymin)
            ymin = py[i];
        if (py[i] > ymax)
            ymax = py[i];
    }
    int xs[40];
    for (int y = ymin; y <= ymax; y++) {
        int cnt = 0;
        for (int i = 0; i < n; i++) {
            int j = (i + 1) % n;
            int y0 = py[i], y1 = py[j];
            if ((y0 <= y && y1 > y) || (y1 <= y && y0 > y)) {
                int x = px[i] + (int)((double)(y - y0) * (px[j] - px[i]) / (double)(y1 - y0));
                if (cnt < 40)
                    xs[cnt++] = x;
            }
        }
        for (int a = 1; a < cnt; a++) {
            int k = xs[a], b = a - 1;
            while (b >= 0 && xs[b] > k) {
                xs[b + 1] = xs[b];
                b--;
            }
            xs[b + 1] = k;
        }
        for (int a = 0; a + 1 < cnt; a += 2) {
            int x0 = xs[a], x1 = xs[a + 1];
            if (x1 >= x0)
                gfx_fill(g, x0, y, x1 - x0 + 1, 1, v);
        }
    }
}

static void stroke_poly(Gfx *g, const int *px, const int *py, int n, int t, uint8_t v)
{
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        gfx_line(g, px[i], py[i], px[j], py[j], t, v);
    }
}

/* Tries to move a widget one cell in direction (dc,dr): the next free cell in
 * that direction (blocking widgets are skipped when there is room further),
 * else a swap with the single widget blocking the next cell when it fits in
 * the old place. Returns 1 when the widget moved. */
static int home_move_step(App *a, int kind, int dc, int dr)
{
    int c = a->wg_col[kind], r = a->wg_row[kind], w = a->wg_w[kind], h = a->wg_h[kind];
    for (int nc = c + dc, nr = r + dr;; nc += dc, nr += dr) {
        if (nc < 0 || nc + w > HOME_COLS || nr < 0 || nr + h > HOME_GRID_MAX_ROWS)
            break;
        if (home_cell_free(a, kind, nc, nr, w, h)) {
            a->wg_col[kind] = (int8_t)nc;
            a->wg_row[kind] = (int8_t)nr;
            home_reorder(a);
            return 1;
        }
    }
    int tc = c + dc, tr = r + dr;
    if (tc < 0 || tr < 0 || tc + w > HOME_COLS || tr + h > HOME_GRID_MAX_ROWS)
        return 0;
    int blk = -1;
    for (int i = 0; i < a->n_widgets; i++) {
        int k = a->widgets[i];
        if (k == kind)
            continue;
        if (tc < a->wg_col[k] + a->wg_w[k] && tc + w > a->wg_col[k] &&
            tr < a->wg_row[k] + a->wg_h[k] && tr + h > a->wg_row[k]) {
            if (blk >= 0)
                return 0; /* several blockers: no swap */
            blk = k;
        }
    }
    if (blk < 0)
        return 0;
    for (int i = 0; i < a->n_widgets; i++) {
        int k = a->widgets[i];
        if (k == kind || k == blk)
            continue;
        if (c < a->wg_col[k] + a->wg_w[k] && c + a->wg_w[blk] > a->wg_col[k] &&
            r < a->wg_row[k] + a->wg_h[k] && r + a->wg_h[blk] > a->wg_row[k])
            return 0; /* the blocking widget does not fit where kind was */
    }
    a->wg_col[blk] = (int8_t)c;
    a->wg_row[blk] = (int8_t)r;
    a->wg_col[kind] = (int8_t)tc;
    a->wg_row[kind] = (int8_t)tr;
    home_reorder(a);
    return 1;
}

/* ---- options menu (Menu button on Mes livres) ---- */

static void menu_close(App *a)
{
    a->menu_open = 0;
    a->menu_ctx = MCTX_NONE;
}

static void menu_open_folder(App *a, int fi)
{
    if (fi < 0 || fi >= a->n_folders)
        return;
    a->menu_ctx = MCTX_FOLDER;
    a->menu_folder = fi;
    a->menu_open = 1;
    a->menu_sel = 0;
}

static void menu_open_book(App *a, int bi)
{
    if (bi < 0 || bi >= a->m.nbooks)
        return;
    a->menu_ctx = MCTX_BOOK;
    a->menu_book = bi;
    a->menu_open = 1;
    a->menu_sel = 0;
}

/* Menu of the library itself, when there is no item to act on. */
static void menu_open_library(App *a)
{
    a->menu_ctx = MCTX_LIBRARY;
    a->menu_open = 1;
    a->menu_sel = 0;
}

/* Number of entries of the options menu. */
static int menu_item_count(const App *a)
{
    switch (a->menu_ctx) {
    case MCTX_FOLDER:
        return 7;
    case MCTX_BOOK:
        return 11;
    case MCTX_LIBRARY:
        return 2;
    case MCTX_APPS:
        return 6;
    default:
        return 0;
    }
}

/* Label (French key for T()) of menu entry i, in display order. */
static const char *menu_item(const App *a, int i)
{
    static const char *const FOLDER[] = {
        "Personnaliser", "Ouvrir le dossier", "Ajouter des livres",
        "Dissocier le dossier", "Supprimer", "Renommer", "Cr\xC3\xA9" "er un dossier",
    };
    static const char *const BOOK[] = {
        "Personnaliser", "Ouvrir", "Renommer", "Modifier l’auteur", "Ajouter au dossier", "Favori", "Note",
        "Marquer comme lu", "Marquer comme non lu", "Supprimer le livre", "Cr\xC3\xA9" "er un dossier",
    };
    static const char *const LIBRARY[] = {
        "Personnaliser", "Cr\xC3\xA9" "er un dossier",
    };
    static const char *const APPS_MENU[] = {
        "Personnaliser", "Applications visibles", "Afficher les ic\xC3\xB4nes", "Trier les applications",
        "Actualiser les applications", "Aide",
    };
    if (a->menu_ctx == MCTX_FOLDER && i >= 0 && i < (int)(sizeof(FOLDER) / sizeof(FOLDER[0])))
        return FOLDER[i];
    if (a->menu_ctx == MCTX_BOOK && i >= 0 && i < (int)(sizeof(BOOK) / sizeof(BOOK[0])))
        return BOOK[i];
    if (a->menu_ctx == MCTX_LIBRARY && i >= 0 && i < (int)(sizeof(LIBRARY) / sizeof(LIBRARY[0])))
        return LIBRARY[i];
    if (a->menu_ctx == MCTX_APPS && i >= 0 && i < (int)(sizeof(APPS_MENU) / sizeof(APPS_MENU[0])))
        return APPS_MENU[i];
    return "";
}

/* Opens the folder-name keyboard to create a new folder (from the options menu). */
static void folder_create_start(App *a)
{
    a->folder_target = -1;
    kbd_open(a, 2);
}

static void key_menu_folder(App *a, int choice)
{
    int fi = a->menu_folder;
    if (fi < 0 || fi >= a->n_folders) {
        menu_close(a);
        return;
    }
    char name[40];
    snprintf(name, sizeof(name), "%s", a->folders[fi]);
    menu_close(a);
    char msg[ACTION_LEN];
    switch (choice) {
    case 0: /* Personnaliser: the Mes livres customization menu */
        a->sel = 0;
        open_sub(a, SUB_BOOKSCUST);
        break;
    case 1: /* Ouvrir le dossier */
        a->lib_folder = fi;
        a->sel = 0;
        a->scroll = 0;
        break;
    case 2: /* Ajouter des livres */
        folder_checklist_open(a, fi);
        break;
    case 3: /* Dissocier le dossier: every book leaves, the folder stays */
        folder_dissociate(a, fi);
        rd_store_save(a);
        snprintf(msg, sizeof(msg), "folder-dissociate:%s", name);
        queue_action(a, msg);
        toast(a, T(a, "Dossier dissoci\xC3\xA9"));
        library_clamp(a);
        break;
    case 4: /* Supprimer: the books leave the folder and the folder is deleted */
        folder_remove(a, fi);
        rd_store_save(a);
        snprintf(msg, sizeof(msg), "folder-delete:%s", name);
        queue_action(a, msg);
        toast(a, T(a, "Dossier supprim\xC3\xA9"));
        if (a->lib_folder < 0 && a->n_folders > 0 && a->sel > a->n_folders)
            a->sel = a->n_folders; /* deleted the last folder: stay on the one above */
        library_clamp(a);
        break;
    case 5: /* Renommer */
        a->folder_target = fi;
        kbd_open(a, 2);
        break;
    default: /* Cr\xC3\xA9" "er un dossier */
        folder_create_start(a);
        break;
    }
}

static void key_menu_book(App *a, int choice)
{
    int bi = a->menu_book;
    if (bi < 0 || bi >= a->m.nbooks) {
        menu_close(a);
        return;
    }
    if (choice == 5 || choice == 6) {
        /* Favorite and star rating: the menu stays open so both can be set in a row. */
        Book *b = &a->books[bi];
        char msg[ACTION_LEN];
        if (choice == 5) {
            b->favorite = !b->favorite;
            snprintf(msg, sizeof(msg), "book-favorite:%s:%s", b->title, b->favorite ? "on" : "off");
            queue_action(a, msg);
            toast(a, T(a, b->favorite ? "Ajout\xC3\xA9 aux favoris" : "Retir\xC3\xA9 des favoris"));
        } else {
            b->rating = b->rating >= 5 ? 0 : b->rating + 1;
            snprintf(msg, sizeof(msg), "book-rate:%s:%d", b->title, b->rating);
            queue_action(a, msg);
            if (b->rating > 0) {
                char txt[48];
                snprintf(txt, sizeof(txt), T(a, "Note : %d/5"), b->rating);
                toast(a, txt);
            } else {
                toast(a, T(a, "Non not\xC3\xA9"));
            }
        }
        rd_store_save(a);
        library_clamp(a);
        return;
    }
    menu_close(a);
    switch (choice) {
    case 0: /* Personnaliser: the Mes livres customization menu */
        a->sel = 0;
        open_sub(a, SUB_BOOKSCUST);
        break;
    case 1: /* Ouvrir */
        open_book(a, &a->books[bi]);
        break;
    case 2: /* Renommer: new display title, the file itself is not touched */
        a->rename_book = bi;
        kbd_open(a, 20);
        break;
    case 3: /* Modifier l’auteur : nom affiché seulement, le fichier n’est pas touché */
        a->rename_book = bi;
        kbd_open(a, 21);
        break;
    case 4: /* Ajouter au dossier: tick one or more folders */
        book_folders_open(a, bi);
        break;
    case 9: /* Supprimer le livre: a warning asks for confirmation first */
        a->confirm = 1;
        a->confirm_sel = 0;
        a->confirm_book = bi;
        a->toast[0] = '\0';
        a->toast_until = 0;
        break;
    case 7: /* Marquer comme lu */
        mark_book(a, bi, 100, "Marqu\xC3\xA9 comme lu");
        break;
    case 8: /* Marquer comme non lu */
        mark_book(a, bi, 0, "Marqu\xC3\xA9 comme non lu");
        break;
    default: /* Cr\xC3\xA9" "er un dossier */
        folder_create_start(a);
        break;
    }
}

/* Delete-book warning: Annuler (left, default) or Supprimer (right). */
static void key_confirm(App *a, Key k)
{
    if (k == KEY_LEFT || k == KEY_RIGHT || k == KEY_UP || k == KEY_DOWN) {
        a->confirm_sel = !a->confirm_sel;
    } else if (k == KEY_BACK || k == KEY_MENU) {
        a->confirm = 0;
        a->confirm_book = -1;
    } else if (k == KEY_SELECT) {
        int bi = a->confirm_book;
        int del = a->confirm_sel == 1;
        a->confirm = 0;
        a->confirm_book = -1;
        if (del && bi >= 0 && bi < a->m.nbooks) {
            char title[96];
            snprintf(title, sizeof(title), "%s", a->books[bi].title);
            if (a->books[bi].downloaded && a->books[bi].file[0]) {
                app_library_delete(a->books[bi].file);
            } else if (a->books[bi].file[0]) {
                ignore_add(a, a->books[bi].file); /* documents/ file: hidden for good */
            }
            book_remove(a, bi);
            rd_store_save(a);
            char msg[ACTION_LEN];
            snprintf(msg, sizeof(msg), "delete:%s", title);
            queue_action(a, msg);
            toast(a, T(a, "Livre supprim\xC3\xA9"));
            library_clamp(a);
        }
    }
}

static void key_menu(App *a, Key k)
{
    int count = menu_item_count(a);
    if (count <= 0) {
        menu_close(a);
        return;
    }
    if (a->menu_sel < 0 || a->menu_sel >= count)
        a->menu_sel = 0;
    if (k == KEY_UP)
        a->menu_sel = (a->menu_sel + count - 1) % count;
    else if (k == KEY_DOWN)
        a->menu_sel = (a->menu_sel + 1) % count;
    else if (k == KEY_BACK || k == KEY_MENU)
        menu_close(a);
    else if (k == KEY_SELECT) {
        int choice = a->menu_sel;
        if (a->menu_ctx == MCTX_FOLDER) {
            key_menu_folder(a, choice);
        } else if (a->menu_ctx == MCTX_BOOK) {
            key_menu_book(a, choice);
        } else if (a->menu_ctx == MCTX_LIBRARY) {
            menu_close(a);
            if (choice == 0) {
                a->sel = 0;
                open_sub(a, SUB_BOOKSCUST);
            } else {
                folder_create_start(a);
            }
        } else if (a->menu_ctx == MCTX_APPS) {
            key_menu_apps(a, choice);
        }
    }
}

/* Folder picker of a book ("Ajouter au dossier"): tick one or more folders,
 * then Select "Ajouter" to save or "Annuler" (or Back) to cancel. */
static void key_book_folders(App *a, Key k)
{
    int nf = a->n_folders;
    if (nf <= 0) {
        a->sub = SUB_NONE;
        a->folder_book = -1;
        return;
    }
    int total = nf + 2; /* folders, then the Ajouter (nf) and Annuler (nf + 1) buttons */
    if (a->sel < 0 || a->sel >= total)
        a->sel = 0;
    if (k == KEY_UP) {
        if (a->sel > 0)
            a->sel--;
    } else if (k == KEY_DOWN) {
        if (a->sel < total - 1)
            a->sel++;
    } else if (k == KEY_LEFT) {
        if (a->sel == nf)
            a->sel = nf + 1; /* Ajouter (right) -> Annuler (left) */
    } else if (k == KEY_RIGHT) {
        if (a->sel == nf + 1)
            a->sel = nf; /* Annuler (left) -> Ajouter (right) */
    } else if (k == KEY_SELECT && a->sel < nf) {
        a->folder_pick[a->sel] = (uint8_t)!a->folder_pick[a->sel];
    } else if ((k == KEY_SELECT && a->sel == nf) || k == KEY_BACK) {
        int bi = a->folder_book; /* book edited in the picker */
        if (k == KEY_SELECT) {
            book_folders_save(a); /* Ajouter */
        } else {
            a->folder_book = -1; /* Back cancels, like Annuler */
        }
        a->sub = SUB_NONE;
        /* Back on Mes livres: restore the cursor, on the edited book if it is still listed. */
        a->sel = a->folder_sel;
        a->scroll = a->folder_scroll;
        if (k == KEY_SELECT)
            library_select_book(a, bi);
        else
            library_clamp(a);
    } else if (k == KEY_SELECT) {
        /* Annuler: drop the ticks and go back to Mes livres. */
        a->sub = SUB_NONE;
        a->folder_book = -1;
        a->sel = a->folder_sel;
        a->scroll = a->folder_scroll;
        library_clamp(a);
    }
}

/* Opens the options menu for the Mes livres item under the cursor (or for the
 * open folder / the library itself when nothing is under the cursor). */
static void library_menu_open(App *a)
{
    int list[MAX_BOOKS];
    int n = build_book_list(a, list);
    int nf = lib_nf(a);
    int total = 1 + nf + n; /* row 0 is the search bar */
    if (a->sel < 0 || a->sel >= total)
        a->sel = 0;
    if (a->sel == 0 && a->lib_folder >= 0 && n == 0)
        menu_open_folder(a, a->lib_folder); /* empty folder: folder options */
    else if (a->sel == 0)
        menu_open_library(a); /* search bar or empty library: library options */
    else if (a->sel <= nf)
        menu_open_folder(a, a->sel - 1);
    else
        menu_open_book(a, list[a->sel - 1 - nf]);
}

/* Opens the agenda or the tasks as an app: full screen, Back brings the page back. */
static void open_agenda_tasks(App *a, const AppEntry *ap)
{
    a->open = ap->open;
    a->open_sel = 0;
    a->open_scroll = 0;
    a->menu_open = 0;
    if (ap->open == OPEN_AGENDA) {
        a->ag_mode = 0;
        a->ag_menu = 0;
        a->ag_menu_sel = 0;
        a->ag_edit = -1;
    } else {
        a->task_menu = 0;
        a->task_menu_sel = 0;
        a->task_edit = 0;
    }
    snprintf(a->open_title, sizeof(a->open_title), "%s", T(a, ap->name));
    a->open_chapter[0] = '\0';
    char msg[ACTION_LEN];
    snprintf(msg, sizeof(msg), "app:%s", ap->name);
    queue_action(a, msg);
}

/* Active Home widgets, in display order (top row first, then left to right). */
static void home_widgets(const App *a, int kinds[HW_COUNT])
{
    int n = a->n_widgets;
    if (n < 0)
        n = 0;
    if (n > HW_COUNT)
        n = HW_COUNT;
    for (int i = 0; i < n; i++)
        kinds[i] = a->widgets[i];
}

/* The Home page scrolls vertically (like a web page) when its content is taller
 * than the screen: the reading frame, then the free widget grid. */
static int home_widget_count(const App *a)
{
    int n = a->n_widgets;
    if (n < 0)
        return 0;
    return n > HW_COUNT ? HW_COUNT : n;
}

/* Selection slots on Home: the reading frame (0), the widgets (1..count) and
 * the streak card (top right, below the plain "Menu · Options" text), besides
 * HOME_SEL_NONE at rest. */
static int home_streak_slot(int count) { return 1 + count; }

static int home_frame_h(const App *a) { return a->home_stats ? HOME_FRAME_H : HOME_FRAME_H_PLAIN; }

static int home_widgets_y(const App *a) { return HOME_FRAME_Y + home_frame_h(a) + 12; }

/* Sorts the active widgets by grid position: top row first, then left to right. */
static void home_reorder(App *a)
{
    for (int i = 1; i < a->n_widgets; i++) {
        uint8_t k = a->widgets[i];
        int j = i - 1;
        while (j >= 0 && (a->wg_row[a->widgets[j]] > a->wg_row[k] ||
                          (a->wg_row[a->widgets[j]] == a->wg_row[k] &&
                           a->wg_col[a->widgets[j]] > a->wg_col[k]))) {
            a->widgets[j + 1] = a->widgets[j];
            j--;
        }
        a->widgets[j + 1] = k;
    }
}

static int home_active(const App *a, int kind)
{
    for (int i = 0; i < a->n_widgets; i++)
        if (a->widgets[i] == kind)
            return 1;
    return 0;
}

/* Home selection slot of a widget kind (1 + index in widgets[]). */
static int home_slot_of(const App *a, int kind)
{
    for (int i = 0; i < a->n_widgets; i++)
        if (a->widgets[i] == kind)
            return i + 1;
    return 1;
}

/* Grid rows used by the active widgets. */
static int home_rows(const App *a)
{
    int rows = 0;
    for (int i = 0; i < a->n_widgets; i++) {
        int k = a->widgets[i];
        int r = a->wg_row[k] + a->wg_h[k];
        if (r > rows)
            rows = r;
    }
    return rows;
}

/* Box of a widget kind in Home content pixels (x, y, width, height). */
static void home_widget_box(const App *a, int kind, int *x, int *y, int *w, int *h)
{
    int gap = HOME_WIDGET_GAP;
    *x = HOME_PAD + a->wg_col[kind] * (HOME_WIDGET_W + gap);
    *y = home_widgets_y(a) + a->wg_row[kind] * HOME_ROW_STEP;
    *w = a->wg_w[kind] * HOME_WIDGET_W + (a->wg_w[kind] - 1) * gap;
    *h = a->wg_h[kind] * HOME_WIDGET_H + (a->wg_h[kind] - 1) * gap;
}

/* Full height of the Home content, in pixels; TAB_Y is the visible viewport. */
static int home_content_h(const App *a)
{
    int rows = home_rows(a);
    int bottom = rows > 0 ? home_widgets_y(a) + rows * HOME_ROW_STEP - HOME_WIDGET_GAP
                          : HOME_FRAME_Y + home_frame_h(a);
    int need = bottom + 8;
    return need > TAB_Y ? need : TAB_Y;
}

static int home_max_scroll(const App *a)
{
    int m = home_content_h(a) - TAB_Y;
    return m > 0 ? m : 0;
}

/* Scrolls Home just enough to show the selected item (frame and streak card
 * sit at the top of the page, widgets scroll in from below). */
static void home_ensure_visible(App *a, int sel)
{
    int maxs = home_max_scroll(a);
    int count = home_widget_count(a);
    if (sel <= 0 || sel > count) {
        a->scroll = 0;
    } else {
        int x, wy, w, h;
        home_widget_box(a, a->widgets[sel - 1], &x, &wy, &w, &h);
        int s = a->scroll;
        if (wy < HOME_TOP + s + 6)
            s = wy - HOME_TOP - 6;
        if (wy + h > HOME_TOP + HOME_VIEW_H + s - 6)
            s = wy + h + 6 - HOME_TOP - HOME_VIEW_H;
        if (s < 0)
            s = 0;
        if (s > maxs)
            s = maxs;
        a->scroll = s;
    }
    if (a->scroll > maxs)
        a->scroll = maxs;
    if (a->scroll < 0)
        a->scroll = 0;
}

/* 1 when widget kind can sit at col,row with size w,h (other widgets block). */
static int home_cell_free(const App *a, int kind, int col, int row, int w, int h)
{
    if (col < 0 || row < 0 || col + w > HOME_COLS || row + h > HOME_GRID_MAX_ROWS)
        return 0;
    for (int i = 0; i < a->n_widgets; i++) {
        int k = a->widgets[i];
        if (k == kind)
            continue;
        if (col < a->wg_col[k] + a->wg_w[k] && col + w > a->wg_col[k] &&
            row < a->wg_row[k] + a->wg_h[k] && row + h > a->wg_row[k])
            return 0;
    }
    return 1;
}

/* First free spot of size w,h on the grid (top to bottom, left to right). */
static int home_find_spot(const App *a, int kind, int w, int h, int *out_col, int *out_row)
{
    for (int r = 0; r + h <= HOME_GRID_MAX_ROWS; r++)
        for (int c = 0; c + w <= HOME_COLS; c++)
            if (home_cell_free(a, kind, c, r, w, h)) {
                *out_col = c;
                *out_row = r;
                return 1;
            }
    return 0;
}

/* Resizes a widget: keeps its cell when the new size fits, else moves it to
 * the first free spot. Returns 0 when there is no room. */
static int home_resize(App *a, int kind, int nw, int nh)
{
    if (nw < 1)
        nw = 1;
    if (nw > HOME_COLS)
        nw = HOME_COLS;
    if (nh < 1)
        nh = 1;
    if (nh > 2)
        nh = 2;
    int c = a->wg_col[kind], r = a->wg_row[kind];
    if (!home_cell_free(a, kind, c, r, nw, nh)) {
        /* Not room in place: nearest free spot, so the widget stays close. */
        int bc = -1, br = -1, best = 0;
        for (int rr = 0; rr + nh <= HOME_GRID_MAX_ROWS; rr++)
            for (int cc = 0; cc + nw <= HOME_COLS; cc++) {
                if (!home_cell_free(a, kind, cc, rr, nw, nh))
                    continue;
                int dx = cc > c ? cc - c : c - cc;
                int dy = rr > r ? rr - r : r - rr;
                if (bc < 0 || dx + dy < best) {
                    bc = cc;
                    br = rr;
                    best = dx + dy;
                }
            }
        if (bc < 0)
            return 0;
        c = bc;
        r = br;
    }
    a->wg_col[kind] = (int8_t)c;
    a->wg_row[kind] = (int8_t)r;
    a->wg_w[kind] = (uint8_t)nw;
    a->wg_h[kind] = (uint8_t)nh;
    home_reorder(a);
    return 1;
}

/* Adds a widget at the first free cell (keeps its last size when it fits). */
static int home_widget_add(App *a, int kind)
{
    if (home_active(a, kind) || a->n_widgets >= HW_COUNT)
        return 0;
    if (a->wg_w[kind] < 1 || a->wg_w[kind] > HOME_COLS)
        a->wg_w[kind] = 1;
    if (a->wg_h[kind] < 1 || a->wg_h[kind] > 2)
        a->wg_h[kind] = 1;
    int c = 0, r = 0;
    if (!home_find_spot(a, kind, a->wg_w[kind], a->wg_h[kind], &c, &r)) {
        a->wg_w[kind] = 1;
        a->wg_h[kind] = 1;
        if (!home_find_spot(a, kind, 1, 1, &c, &r))
            return 0;
    }
    a->wg_col[kind] = (int8_t)c;
    a->wg_row[kind] = (int8_t)r;
    a->widgets[a->n_widgets++] = (uint8_t)kind;
    home_reorder(a);
    return 1;
}

static void home_widget_remove(App *a, int kind)
{
    int w = 0;
    for (int i = 0; i < a->n_widgets; i++)
        if (a->widgets[i] != kind)
            a->widgets[w++] = a->widgets[i];
    a->n_widgets = w;
}

/* Widget editor rows always keep the catalog order, so adding or removing a
 * widget never moves the other rows. */
static int widget_editor_kind(int row) { return row >= 0 && row < HW_COUNT ? row : -1; }

/* Tells the platform the new Home widget list: "widgets:agenda,taches,...". */
static void queue_widgets_action(App *a)
{
    static const char *IDS[HW_COUNT] = {"agenda", "taches", "notes", "meteo", "trophes", "stockage", "batterie"};
    char msg[ACTION_LEN];
    int len = snprintf(msg, sizeof(msg), "widgets:");
    if (a->n_widgets == 0)
        snprintf(msg + len, sizeof(msg) - (size_t)len, "none");
    for (int i = 0; i < a->n_widgets && len < (int)sizeof(msg); i++) {
        len += snprintf(msg + len, sizeof(msg) - (size_t)len, "%s%s", i ? "," : "", IDS[a->widgets[i]]);
        if (len > (int)sizeof(msg) - 1)
            len = (int)sizeof(msg) - 1;
    }
    rd_store_save(a); /* widget layout and options are kept across restarts */
    queue_action(a, msg);
}

/* Book of the Home reading frame: the last book opened (even finished, so the
 * memory of yesterday's book stays visible), else the first in progress. */
static Book *home_book(App *a)
{
    if (a->rd_last_book >= 0 && a->rd_last_book < a->m.nbooks)
        return &a->books[a->rd_last_book];
    if (a->rd_saved_book >= 0 && a->rd_saved_book < a->m.nbooks) {
        Book *b = &a->books[a->rd_saved_book];
        if (b->progress > 0 && b->progress < 100)
            return b;
    }
    for (int i = 0; i < a->m.nbooks; i++) {
        Book *b = &a->books[a->order[i]];
        if (b->progress > 0 && b->progress < 100)
            return b;
    }
    return NULL;
}

/* Opens the Trophies app (from Apps or from the streak card on Home). */
static void open_trophies(App *a)
{
    a->open = OPEN_TROPHIES;
    a->open_sel = 0;
    a->open_scroll = 0;
    a->trophy_view = 0;
    a->trophy_slide = 0;
    a->trophy_menu = 0;
    a->menu_open = 0;
    snprintf(a->open_title, sizeof(a->open_title), "%s", T(a, "Troph\xC3\xA9" "es"));
    a->open_chapter[0] = '\0';
    queue_action(a, "app:Troph\xC3\xA9" "es");
}

/* Opens one of the Apps page entries for real: every app has its own screen. */
static void open_app_idx(App *a, int idx)
{
    if (idx < 0 || idx >= APP_COUNT)
        return;
    a->apps_view = idx;
    int pos = -1;
    for (int i = 0; i < a->apps_recent_n; i++)
        if (a->apps_recent[i] == idx)
            pos = i;
    if (pos < 0) {
        if (a->apps_recent_n < APP_COUNT)
            a->apps_recent_n++;
        pos = a->apps_recent_n - 1;
    }
    for (int i = pos; i > 0; i--)
        a->apps_recent[i] = a->apps_recent[i - 1];
    a->apps_recent[0] = idx;

    if (idx == APP_AGENDA || idx == APP_TACHES) {
        open_agenda_tasks(a, &APPS[idx]);
        return;
    }
    if (idx == APP_TROPHIES) {
        open_trophies(a);
        return;
    }
    a->menu_open = 0;
    a->open_scroll = 0;
    a->open_chapter[0] = '\0';
    snprintf(a->open_title, sizeof(a->open_title), "%s", T(a, APPS[idx].name));
    if (idx == APP_BLOC_NOTES) {
        a->open = OPEN_NOTES;
        a->app_notes_sel = 0;
        a->app_notes_view = 0;
        a->app_notes_cur = 0;
        a->app_notes_menu = 0;
    } else if (idx == APP_CALC) {
        a->open = OPEN_CALC;
    } else if (idx == APP_HORLOGE) {
        a->open = OPEN_CLOCK;
        a->clk_sel = 0;
    } else if (idx == APP_METEO) {
        a->open = OPEN_WEATHER;
        wx_ensure(a);
    } else if (idx == APP_BROWSER) {
        a->open = OPEN_BROWSER;
        a->br_mode = 0;
    } else if (idx == APP_DICTIONARY) {
        a->open = OPEN_DICT;
        a->dict_mode = a->dict_word[0] ? 1 : 0;
        a->dict_top = 0;
    } else if (idx == APP_TRANSLATOR) {
        a->open = OPEN_TRANSLATE;
        a->tr_mode = 0;
        a->menu_open = 0;
    } else if (idx == APP_WIKIPEDIA) {
        a->open = OPEN_WIKI;
        a->wiki_mode = 0;
    } else if (idx == APP_WALLPAPER) {
        a->open = OPEN_WALLPAPER;
        a->wp_app_preview = 0;
        a->wp_app_menu = 0;
    } else if (idx == APP_CHESS) {
        a->open = OPEN_CHESS;
        if (!a->ch_ready)
            chess_new(a);
    } else if (idx == APP_SUDOKU) {
        a->open = OPEN_SUDOKU;
        if (!a->sd_ready)
            sudoku_new(a);
    } else if (idx == APP_MINES) {
        a->open = OPEN_MINES;
        if (!a->ms_ready)
            mines_new(a);
    } else if (idx == APP_SNAKE) {
        a->open = OPEN_SNAKE;
        if (!a->sn_ready)
            snake_new(a);
    } else {
        a->open = OPEN_APP;
    }
    char msg[ACTION_LEN];
    snprintf(msg, sizeof(msg), "app:%s", APPS[idx].name);
    queue_action(a, msg);
    char text[160];
    snprintf(text, sizeof(text), T(a, "Ouverture de \xE2\x80\x9C%s\xE2\x80\x9D"), T(a, APPS[idx].name));
    toast(a, text);
}

static void open_app_entry(App *a, const AppEntry *ap)
{
    open_app_idx(a, (int)(ap - APPS));
}

static int books_vis(const App *a)
{
    static const int V[4] = {4, 6, 8, 10};
    int v = SV(a, CAT_LIBRARY, L_NBOOKS);
    return v >= 0 && v < 4 ? V[v] : 6;
}

/* Opens the app or screen behind a Home widget. */
static void home_widget_open(App *a, int kind)
{
    switch (kind) {
    case HW_AGENDA:
        open_agenda_tasks(a, &APPS[APP_AGENDA]);
        break;
    case HW_TASKS:
        open_agenda_tasks(a, &APPS[APP_TACHES]);
        break;
    case HW_NOTES:
        if (a->wg_opt[HW_NOTES] & 1) {
            open_app_idx(a, APP_BLOC_NOTES);
        } else {
            /* Recent notes: the note lives in the reader. */
            Book *pick = home_book(a);
            if (pick)
                open_book(a, pick);
            else
                open_app_idx(a, APP_BLOC_NOTES);
        }
        break;
    case HW_WEATHER:
        open_app_entry(a, &APPS[APP_METEO]);
        break;
    case HW_TROPHIES:
        open_trophies(a);
        break;
    case HW_STORAGE:
        set_tab(a, TAB_SETTINGS);
        a->set_cat_sel = CAT_STORAGE;
        a->set_cat = CAT_STORAGE;
        a->sel = 0;
        a->scroll = 0;
        break;
    default: /* HW_BATTERY: the battery settings category */
        set_tab(a, TAB_SETTINGS);
        a->set_cat_sel = CAT_BATTERY;
        a->set_cat = CAT_BATTERY;
        a->sel = 0;
        a->scroll = 0;
        break;
    }
}

/* Opens a Home sub-screen (customize menu or widget editor) with a fresh selection. */
static void open_sub(App *a, int sub)
{
    a->sub = sub;
    a->sel = 0;
    a->scroll = 0;
    a->menu_open = 0;
}

/* Home selection slot of the widget nearest to kind in a direction (0 = none). */
static int home_neighbor(const App *a, int kind, Key k)
{
    int cx, cy, cw, ch;
    home_widget_box(a, kind, &cx, &cy, &cw, &ch);
    int ccx = cx + cw / 2, ccy = cy + ch / 2;
    int best = -1, best_score = 0;
    for (int i = 0; i < a->n_widgets; i++) {
        int k2 = a->widgets[i];
        if (k2 == kind)
            continue;
        int x2, y2, w2, h2;
        home_widget_box(a, k2, &x2, &y2, &w2, &h2);
        int dx = x2 + w2 / 2 - ccx, dy = y2 + h2 / 2 - ccy;
        int primary, secondary, score;
        if (k == KEY_RIGHT) {
            if (dx <= 8)
                continue;
            primary = dx;
            secondary = dy < 0 ? -dy : dy;
        } else if (k == KEY_LEFT) {
            if (dx >= -8)
                continue;
            primary = -dx;
            secondary = dy < 0 ? -dy : dy;
        } else if (k == KEY_DOWN) {
            if (dy <= 8)
                continue;
            primary = dy;
            secondary = dx < 0 ? -dx : dx;
        } else {
            if (dy >= -8)
                continue;
            primary = -dy;
            secondary = dx < 0 ? -dx : dx;
        }
        score = primary + 2 * secondary;
        if (best < 0 || score < best_score) {
            best = i;
            best_score = score;
        }
    }
    return best >= 0 ? best + 1 : 0;
}

/* Home selection on its single scrolling page: the reading frame (0), the
 * widgets (1..count, moved with all four arrows on the free grid) and the
 * streak card (top right, 1 + count). The "Menu · Options" text is a plain
 * hint. Menu on a widget opens its own options; elsewhere it opens
 * Personnaliser l'accueil (a window over Home). HOME_SEL_NONE is the resting
 * Home (no highlight). */
static void key_home(App *a, Key k)
{
    /* Move mode: arrows move the widget cell by cell, Select drops it, Back cancels. */
    if (a->wg_move >= 0) {
        int kind = a->wg_move;
        if (k == KEY_LEFT || k == KEY_RIGHT || k == KEY_UP || k == KEY_DOWN) {
            int dc = k == KEY_RIGHT ? 1 : k == KEY_LEFT ? -1 : 0;
            int dr = k == KEY_DOWN ? 1 : k == KEY_UP ? -1 : 0;
            if (home_move_step(a, kind, dc, dr)) {
                a->sel = home_slot_of(a, kind);
                home_ensure_visible(a, a->sel);
            }
        } else if (k == KEY_SELECT) {
            a->wg_move = -1;
            toast(a, T(a, "Widget d\xC3\xA9" "plac\xC3\xA9"));
            queue_widgets_action(a);
        } else if (k == KEY_BACK || k == KEY_MENU) {
            a->wg_col[kind] = (int8_t)a->wg_move_col;
            a->wg_row[kind] = (int8_t)a->wg_move_row;
            a->wg_move = -1;
            home_reorder(a);
            a->sel = home_slot_of(a, kind);
            home_ensure_visible(a, a->sel);
            rd_store_save(a);
        }
        return;
    }
    int kinds[HW_COUNT];
    home_widgets(a, kinds);
    int count = home_widget_count(a);
    int streak = home_streak_slot(count);
    if (a->sel < HOME_SEL_NONE || a->sel > streak)
        a->sel = HOME_SEL_NONE;
    int none = a->sel == HOME_SEL_NONE;
    int old = a->sel;

    if (k == KEY_MENU) {
        if (!none && a->sel >= 1 && a->sel <= count) {
            /* Options of the focused widget: size, placement and its own options. */
            a->wg_menu_kind = kinds[a->sel - 1];
            a->wg_menu_sel = 0;
            return;
        }
        open_sub(a, SUB_CUSTOMIZE); /* window over Home: Personnaliser l'accueil */
        return;
    }
    if (k == KEY_UP) {
        if (none)
            a->sel = 0; /* resting Home -> reading frame */
        else if (a->sel == 0)
            a->sel = streak; /* frame -> streak card */
        else if (a->sel >= 1 && a->sel <= count) {
            int n = home_neighbor(a, kinds[a->sel - 1], KEY_UP);
            a->sel = n > 0 ? n : 0; /* nothing above: back to the frame */
        }
    } else if (k == KEY_DOWN) {
        if (none || a->sel == 0) {
            if (a->sel == 0 && count > 0)
                a->sel = 1; /* frame -> first widget in reading order */
            else
                a->sel = 0; /* resting Home -> frame */
        } else if (a->sel == streak) {
            a->sel = 0; /* streak card -> frame */
        } else if (a->sel >= 1 && a->sel <= count) {
            int n = home_neighbor(a, kinds[a->sel - 1], KEY_DOWN);
            if (n > 0)
                a->sel = n;
        }
    } else if (k == KEY_LEFT) {
        if (a->sel >= 1 && a->sel <= count) {
            int n = home_neighbor(a, kinds[a->sel - 1], KEY_LEFT);
            if (n > 0)
                a->sel = n;
        }
    } else if (k == KEY_RIGHT) {
        if (a->sel >= 1 && a->sel <= count) {
            int n = home_neighbor(a, kinds[a->sel - 1], KEY_RIGHT);
            if (n > 0)
                a->sel = n;
        }
    } else if (k == KEY_SELECT) {
        if (a->sel == streak) {
            open_trophies(a);
        } else if (none || a->sel == 0) {
            /* Reading frame (or resting Home): reopen the book being read, else go to "Mes livres". */
            Book *pick = home_book(a);
            if (pick)
                open_book(a, pick);
            else
                set_tab(a, TAB_BOOKS);
        } else if (a->sel >= 1 && a->sel <= count) {
            home_widget_open(a, kinds[a->sel - 1]);
        }
    } else if (k == KEY_BACK) {
        if (!none)
            a->sel = HOME_SEL_NONE; /* back to the resting Home */
        else if (a->scroll > 0)
            a->scroll = 0; /* already resting: back to the top of the page */
    }
    if (a->sel != old)
        home_ensure_visible(a, a->sel);
}

/* ---- per-widget options window (Menu on a focused Home widget) ---- */

#define WG_MENU_ROWS 6

static const char *widget_menu_label(const App *a, int kind, int row)
{
    switch (row) {
    case 0:
        return T(a, "Largeur");
    case 1:
        return T(a, "Hauteur");
    case 2:
        switch (kind) {
        case HW_AGENDA: return T(a, "\xC3\x89v\xC3\xA9nements affich\xC3\xA9s");
        case HW_TASKS: return T(a, "T\xC3\xA2" "ches termin\xC3\xA9" "es");
        case HW_NOTES: return T(a, "Source");
        case HW_WEATHER: return T(a, "Changer de ville\xE2\x80\xA6");
        case HW_TROPHIES: return T(a, "Prochain troph\xC3\xA9" "e");
        case HW_STORAGE: return T(a, "Espace libre");
        default: return T(a, "Autonomie");
        }
    case 3:
        return T(a, "D\xC3\xA9" "placer");
    case 4:
        return T(a, "Retirer de l\xE2\x80\x99" "accueil");
    default:
        return T(a, "Personnaliser l\xE2\x80\x99" "accueil");
    }
}

/* Right-hand value of a widget option row ("" for action rows). */
static void widget_menu_value(const App *a, int kind, int row, char *out, size_t n)
{
    out[0] = '\0';
    if (row == 0) {
        int w = a->wg_w[kind];
        snprintf(out, n, "%d %s", w, T(a, w > 1 ? "colonnes" : "colonne"));
    } else if (row == 1) {
        int h = a->wg_h[kind];
        snprintf(out, n, "%d %s", h, T(a, h > 1 ? "lignes" : "ligne"));
    } else if (row == 2) {
        switch (kind) {
        case HW_AGENDA: snprintf(out, n, "%d", (int)a->wg_opt[HW_AGENDA]); break;
        case HW_TASKS: snprintf(out, n, "%s", T(a, (a->wg_opt[HW_TASKS] & 1) ? "Affich\xC3\xA9" : "Masqu\xC3\xA9")); break;
        case HW_NOTES: snprintf(out, n, "%s", T(a, (a->wg_opt[HW_NOTES] & 1) ? "Bloc-notes" : "Notes de lecture")); break;
        case HW_WEATHER: break;
        case HW_TROPHIES: snprintf(out, n, "%s", T(a, (a->wg_opt[HW_TROPHIES] & 1) ? "Affich\xC3\xA9" : "Masqu\xC3\xA9")); break;
        case HW_STORAGE: snprintf(out, n, "%s", T(a, (a->wg_opt[HW_STORAGE] & 1) ? "Affich\xC3\xA9" : "Masqu\xC3\xA9")); break;
        default: snprintf(out, n, "%s", T(a, (a->wg_opt[HW_BATTERY] & 1) ? "Affich\xC3\xA9" : "Masqu\xC3\xA9")); break;
        }
    }
}

static void widget_menu_close(App *a)
{
    a->wg_menu_kind = -1;
    a->wg_menu_sel = 0;
}

static void key_widget_menu(App *a, Key k)
{
    int kind = a->wg_menu_kind;
    if (kind < 0 || kind >= HW_COUNT) {
        widget_menu_close(a);
        return;
    }
    if (k == KEY_UP) {
        a->wg_menu_sel = (a->wg_menu_sel + WG_MENU_ROWS - 1) % WG_MENU_ROWS;
    } else if (k == KEY_DOWN) {
        a->wg_menu_sel = (a->wg_menu_sel + 1) % WG_MENU_ROWS;
    } else if (k == KEY_BACK || k == KEY_MENU) {
        widget_menu_close(a);
    } else if (k == KEY_SELECT) {
        int row = a->wg_menu_sel;
        if (row == 0) {
            int nw = a->wg_w[kind] % HOME_COLS + 1; /* 1 -> 2 -> 3 -> 1 */
            if (home_resize(a, kind, nw, a->wg_h[kind])) {
                a->sel = home_slot_of(a, kind);
                home_ensure_visible(a, a->sel);
                queue_widgets_action(a);
            } else {
                toast(a, T(a, "Pas de place"));
            }
        } else if (row == 1) {
            int nh = a->wg_h[kind] == 1 ? 2 : 1;
            if (home_resize(a, kind, a->wg_w[kind], nh)) {
                a->sel = home_slot_of(a, kind);
                home_ensure_visible(a, a->sel);
                queue_widgets_action(a);
            } else {
                toast(a, T(a, "Pas de place"));
            }
        } else if (row == 2) {
            switch (kind) {
            case HW_AGENDA: {
                int v = (int)a->wg_opt[HW_AGENDA];
                a->wg_opt[HW_AGENDA] = (uint8_t)(v >= 3 ? 1 : v + 1);
                break;
            }
            case HW_TASKS: a->wg_opt[HW_TASKS] ^= 1; break;
            case HW_NOTES: a->wg_opt[HW_NOTES] ^= 1; break;
            case HW_WEATHER:
                /* Ask for a new city; Home returns here after the choice. */
                a->wx_back_sel = a->sel;
                widget_menu_close(a);
                kbd_open(a, 7);
                break;
            case HW_TROPHIES: a->wg_opt[HW_TROPHIES] ^= 1; break;
            case HW_STORAGE: a->wg_opt[HW_STORAGE] ^= 1; break;
            default: a->wg_opt[HW_BATTERY] ^= 1; break;
            }
        } else if (row == 3) {
            /* Move mode: the arrows move the widget on the Home grid. */
            widget_menu_close(a);
            a->wg_move = kind;
            a->wg_move_col = a->wg_col[kind];
            a->wg_move_row = a->wg_row[kind];
            a->sel = home_slot_of(a, kind);
            home_ensure_visible(a, a->sel);
        } else if (row == 4) {
            widget_menu_close(a);
            home_widget_remove(a, kind);
            a->sel = HOME_SEL_NONE;
            a->scroll = 0;
            queue_widgets_action(a);
            toast(a, T(a, "Widget retir\xC3\xA9"));
        } else {
            /* Personnaliser l'accueil: the customization window, even from a widget. */
            widget_menu_close(a);
            open_sub(a, SUB_CUSTOMIZE);
        }
    }
}

/* Widget editor (row "Widgets" of the Home customization window): add or remove
 * the widgets of the catalog. Size and placement are set from each widget's
 * own options on Home. */
static void key_widgets(App *a, Key k)
{
    if (a->sel < 0 || a->sel >= HW_COUNT)
        a->sel = 0;
    int kind = widget_editor_kind(a->sel);
    if (k == KEY_UP) {
        if (a->sel > 0)
            a->sel--;
    } else if (k == KEY_DOWN) {
        if (a->sel < HW_COUNT - 1)
            a->sel++;
    } else if (k == KEY_SELECT && kind >= 0) {
        if (home_active(a, kind)) {
            home_widget_remove(a, kind);
            toast(a, T(a, "Widget retir\xC3\xA9"));
        } else if (home_widget_add(a, kind)) {
            toast(a, T(a, "Widget ajout\xC3\xA9"));
        } else {
            toast(a, T(a, "Pas de place"));
        }
        queue_widgets_action(a);
    } else if (k == KEY_BACK) {
        a->sub = SUB_CUSTOMIZE;
        a->sel = CUST_WIDGETS;
        a->scroll = 0;
    }
}

/* Home customization window: display options plus the widget editor. */
static void key_customize(App *a, Key k)
{
    if (a->sel < 0 || a->sel >= CUST_COUNT)
        a->sel = 0;
    if (k == KEY_UP) {
        if (a->sel > 0)
            a->sel--;
    } else if (k == KEY_DOWN) {
        if (a->sel < CUST_COUNT - 1)
            a->sel++;
    } else if (k == KEY_SELECT) {
        if (a->sel == CUST_COVER) {
            a->home_cover = !a->home_cover;
            rd_store_save(a);
        } else if (a->sel == CUST_WIDGETS) {
            open_sub(a, SUB_WIDGETS);
        } else if (a->sel == CUST_STATS) {
            a->home_stats = !a->home_stats;
            rd_store_save(a);
        }
    } else if (k == KEY_BACK || k == KEY_MENU) {
        a->sub = SUB_NONE;
        a->sel = HOME_SEL_NONE;
        a->scroll = 0;
    }
}

/* Applies a sort change from the Mes livres menu (same effect as the Settings row). */
static void library_set_sort(App *a, int v)
{
    SV(a, CAT_LIBRARY, L_SORT) = (uint8_t)v;
    a->sort = (SortMode)v;
    rebuild_order(a);
    rd_store_save(a);
    queue_action(a, v == SORT_TITLE ? "sort:title" : v == SORT_AUTHOR ? "sort:author" : "sort:recent");
}

/* Mes livres customization menu: duration, covers, layout, sort and filter.
 * Toggle rows flip on Select, choice rows open a submenu. */
static void key_books_customize(App *a, Key k)
{
    if (a->sel < 0 || a->sel >= BC_COUNT)
        a->sel = 0;
    if (k == KEY_UP) {
        if (a->sel > 0)
            a->sel--;
    } else if (k == KEY_DOWN) {
        if (a->sel < BC_COUNT - 1)
            a->sel++;
    } else if (k == KEY_SELECT) {
        if (a->sel == BC_DURATION) {
            a->lib_duration = !a->lib_duration;
            rd_store_save(a);
        } else if (a->sel == BC_COVER) {
            SV(a, CAT_LIBRARY, L_COVERS) = (uint8_t)!SV(a, CAT_LIBRARY, L_COVERS);
            rd_store_save(a);
        } else if (a->sel == BC_LAYOUT || a->sel == BC_SORT || a->sel == BC_FILTER) {
            /* Choice rows open a submenu with the options. */
            int cur = SV(a, CAT_LIBRARY, bc_setting_row(a->sel));
            a->picker = 5;
            a->picker_row = a->sel;
            a->sel = cur < 0 || cur >= bc_option_count(a->sel) ? 0 : cur;
            a->scroll = 0;
        }
    } else if (k == KEY_BACK) {
        a->sub = SUB_NONE;
        a->sel = 0;
        a->scroll = 0;
    }
}

/* Folder checklist ("Ajouter des livres"): tick the books to put in the folder. */
static void key_folder_books(App *a, Key k)
{
    int n = a->m.nbooks;
    if (a->sel < 0 || a->sel >= n)
        a->sel = 0;
    if (k == KEY_UP) {
        move_sel(&a->sel, &a->scroll, n, FOLDER_VIS, -1);
    } else if (k == KEY_DOWN) {
        move_sel(&a->sel, &a->scroll, n, FOLDER_VIS, 1);
    } else if (k == KEY_SELECT && a->sel >= 0 && a->sel < n) {
        int bi = a->order[a->sel]; /* books are listed in the library order */
        a->folder_marks[bi] = (uint8_t)!a->folder_marks[bi];
    } else if (k == KEY_BACK) {
        int fi = a->folder_target;
        folder_save(a);
        a->sub = SUB_NONE;
        if (a->lib_folder >= 0)
            a->sel = 0; /* back inside the open folder */
        else if (fi >= 0 && fi < a->n_folders)
            a->sel = 1 + fi; /* back on the folder row, after the search bar */
        a->scroll = 0;
        library_clamp(a);
    }
}

/* Back on Mes livres: closes the folder view first, then returns to Home. */
static void library_back(App *a)
{
    if (a->lib_query[0]) {
        a->lib_query[0] = '\0'; /* Back first clears the search */
        a->sel = 0;
        a->scroll = 0;
    } else if (a->lib_folder >= 0) {
        a->lib_folder = -1; /* folder view -> all books */
        a->sel = 0;
        a->scroll = 0;
    } else {
        set_tab(a, TAB_HOME);
    }
}

static void key_books(App *a, Key k)
{
    int list[MAX_BOOKS];
    int n = build_book_list(a, list);
    int vis = books_vis(a);
    int grid = SV(a, CAT_LIBRARY, L_LAYOUT) == 1;
    int nf = lib_nf(a);
    int total = 1 + nf + n; /* row 0 is the search bar, then folders and books */

    if (a->sel < 0)
        a->sel = 0;
    if (a->sel >= total)
        a->sel = total - 1;

    if (!grid) {
        /* List: the search bar is row 0, then folder rows and the books. */
        int nitems = nf + n;
        if (k == KEY_UP) {
            if (a->sel == 1) {
                a->sel = 0; /* up from the first row: search bar */
                a->scroll = 0;
            } else if (a->sel > 1) {
                int item = a->sel - 1;
                move_sel(&item, &a->scroll, nitems, vis, -1);
                a->sel = item + 1;
            }
        } else if (k == KEY_DOWN) {
            if (a->sel == 0) {
                if (nitems > 0)
                    a->sel = 1;
            } else {
                int item = a->sel - 1;
                move_sel(&item, &a->scroll, nitems, vis, 1);
                a->sel = item + 1;
            }
        } else if (k == KEY_SELECT) {
            library_open_sel(a);
        } else if (k == KEY_MENU) {
            library_menu_open(a);
        } else if (k == KEY_BACK) {
            library_back(a);
        }
        return;
    }

    /* Grid: search bar on top, then folder rows, then three columns of covers. */
    if (a->sel == 0) {
        if (k == KEY_DOWN) {
            if (nf > 0)
                a->sel = 1;
            else if (n > 0) {
                a->sel = 1 + nf; /* first book of the grid */
                a->scroll = 0;
            }
        } else if (k == KEY_SELECT) {
            library_open_sel(a);
        } else if (k == KEY_MENU) {
            library_menu_open(a);
        } else if (k == KEY_BACK) {
            library_back(a);
        }
        return;
    }
    if (a->sel <= nf) {
        /* Folder rows span the whole width. */
        if (k == KEY_UP) {
            a->sel--;
        } else if (k == KEY_DOWN) {
            if (a->sel < nf)
                a->sel++;
            else if (n > 0) {
                a->sel = 1 + nf; /* first book of the grid */
                a->scroll = 0;
            }
        } else if (k == KEY_SELECT) {
            library_open_sel(a);
        } else if (k == KEY_MENU) {
            menu_open_folder(a, a->sel - 1);
        } else if (k == KEY_BACK) {
            library_back(a);
        }
        return;
    }

    /* A book cell is selected: all four arrows move on the grid. */
    int cols = BOOKS_GRID_COLS;
    int bi = a->sel - 1 - nf;
    if (bi < 0)
        bi = 0;
    if (bi >= n)
        bi = n - 1;
    int row = bi / cols;
    int col = bi % cols;
    int last_row = (n + cols - 1) / cols;
    int rows_vis = grid_rows_vis(a);
    int frow = a->scroll / cols;
    if (k == KEY_LEFT) {
        if (col > 0)
            bi--; /* cover on the left */
    } else if (k == KEY_RIGHT) {
        if (col < cols - 1 && bi + 1 < n)
            bi++; /* cover on the right */
    } else if (k == KEY_UP) {
        if (row > frow)
            bi -= cols; /* row above */
        else if (frow > 0) {
            bi = (frow - 1) * cols + col; /* scroll up one row */
        } else if (nf > 0) {
            a->sel = nf; /* top of the grid -> last folder row */
            return;
        } else {
            a->sel = 0; /* top of the grid -> search bar */
            a->scroll = 0;
            return;
        }
    } else if (k == KEY_DOWN) {
        int target = bi + cols; /* next row, same column */
        if (target >= n && row + 1 < last_row)
            target = n - 1; /* last row is shorter: take its last book */
        if (target < n && target / cols > row)
            bi = target;
    } else if (k == KEY_SELECT) {
        library_open_sel(a);
        return;
    } else if (k == KEY_MENU) {
        menu_open_book(a, list[bi]);
        return;
    } else if (k == KEY_BACK) {
        library_back(a);
        return;
    }
    a->sel = 1 + nf + bi;
    /* Keep the selected row visible, with the scroll on a row boundary. */
    frow = grid_frow(last_row, rows_vis, bi / cols, a->scroll / cols);
    a->scroll = frow * cols;
}

/* ---- Apps page: visible list, sorting, layout and options ---- */

static void apps_defaults(App *a)
{
    a->apps_icons = 1;
    a->apps_desc = 1;
    a->apps_layout = 0;
    a->apps_sort = 0;
    a->apps_hidden = 0;
    a->sel = 0;
    a->scroll = 0;
}

/* Apps visible on the page, in display order. */
static int apps_build(const App *a, int *out)
{
    int n = 0;
    if (a->apps_sort == 2) {
        for (int i = 0; i < a->apps_recent_n; i++) {
            int id = a->apps_recent[i];
            if (id < 0 || id >= APP_COUNT || ((a->apps_hidden >> id) & 1u))
                continue;
            int dup = 0;
            for (int j = 0; j < n; j++)
                if (out[j] == id)
                    dup = 1;
            if (!dup)
                out[n++] = id;
        }
        for (int i = 0; i < APP_COUNT; i++)
            if (!((a->apps_hidden >> i) & 1u)) {
                int seen = 0;
                for (int j = 0; j < n; j++)
                    if (out[j] == i)
                        seen = 1;
                if (!seen)
                    out[n++] = i;
            }
        return n;
    }
    for (int i = 0; i < APP_COUNT; i++)
        if (!((a->apps_hidden >> i) & 1u))
            out[n++] = i;
    if (a->apps_sort == 1) {
        for (int i = 1; i < n; i++) {
            int v = out[i];
            int j = i - 1;
            while (j >= 0 && strcasecmp(T(a, APPS[out[j]].name), T(a, APPS[v].name)) > 0) {
                out[j + 1] = out[j];
                j--;
            }
            out[j + 1] = v;
        }
    }
    return n;
}

static int apps_count_visible(const App *a)
{
    int n = 0;
    for (int i = 0; i < APP_COUNT; i++)
        if (!((a->apps_hidden >> i) & 1u))
            n++;
    return n;
}

/* Rows of the Apps list or tiles of the grid shown at once. */
static int apps_vis(const App *a)
{
    if (a->apps_layout == 1)
        return APP_VIS;
    int v = CONTENT_H / APP_ROW_H;
    if (v < 1)
        v = 1;
    if (v > APP_COUNT)
        v = APP_COUNT;
    return v;
}

/* Keeps the Apps cursor on a visible app. */
static void apps_clamp(App *a)
{
    int list[APP_COUNT];
    int n = apps_build(a, list);
    if (n <= 0) {
        a->sel = 0;
        a->scroll = 0;
        return;
    }
    if (a->sel < 0)
        a->sel = 0;
    if (a->sel >= n)
        a->sel = n - 1;
    move_sel(&a->sel, &a->scroll, n, apps_vis(a), 0);
}

static void menu_open_apps(App *a)
{
    a->menu_ctx = MCTX_APPS;
    a->menu_open = 1;
    a->menu_sel = 0;
}

/* Number of rows of the visible-apps checklist. */
static int appsvis_vis(void)
{
    int v = CONTENT_H / 70;
    if (v < 1)
        v = 1;
    if (v > 8)
        v = 8;
    return v;
}

/* Checklist of the apps shown on the Apps page (SUB_APPS_VIS). */
static void key_apps_vis(App *a, Key k)
{
    int vis = appsvis_vis();
    if (a->sel < 0)
        a->sel = 0;
    if (a->sel >= APP_COUNT)
        a->sel = APP_COUNT - 1;
    if (k == KEY_UP)
        move_sel(&a->sel, &a->scroll, APP_COUNT, vis, -1);
    else if (k == KEY_DOWN)
        move_sel(&a->sel, &a->scroll, APP_COUNT, vis, 1);
    else if (k == KEY_SELECT && a->sel >= 0 && a->sel < APP_COUNT) {
        unsigned bit = 1u << a->sel;
        int shown = !(a->apps_hidden & bit);
        if (shown && apps_count_visible(a) <= 1) {
            toast(a, T(a, "Au moins une application visible"));
            return;
        }
        a->apps_hidden ^= bit;
        char msg[ACTION_LEN];
        snprintf(msg, sizeof(msg), "app-visible:%s:%s", APPS[a->sel].name, shown ? "off" : "on");
        queue_action(a, msg);
        rd_store_save(a);
        toast(a, shown ? T(a, "Application masqu\xC3\xA9" "e") : T(a, "Application affich\xC3\xA9" "e"));
        apps_clamp(a);
    } else if (k == KEY_BACK) {
        if (a->apps_vis_back) {
            a->sub = SUB_APPS_CUST;
            a->sel = AC_VISIBLE;
        } else {
            a->sub = SUB_NONE;
            a->sel = 0;
        }
        a->scroll = 0;
    }
}

/* Apps customization menu (SUB_APPS_CUST). */
static void key_apps_cust(App *a, Key k)
{
    if (a->sel < 0 || a->sel >= AC_COUNT)
        a->sel = 0;
    if (k == KEY_UP) {
        if (a->sel > 0)
            a->sel--;
    } else if (k == KEY_DOWN) {
        if (a->sel < AC_COUNT - 1)
            a->sel++;
    } else if (k == KEY_SELECT) {
        if (a->sel == AC_ICONS) {
            a->apps_icons = !a->apps_icons;
            queue_action(a, a->apps_icons ? "app-icons:on" : "app-icons:off");
            toast(a, T(a, a->apps_icons ? "Ic\xC3\xB4nes affich\xC3\xA9" "es" : "Ic\xC3\xB4nes masqu\xC3\xA9" "es"));
        } else if (a->sel == AC_DESC) {
            a->apps_desc = !a->apps_desc;
            queue_action(a, a->apps_desc ? "app-desc:on" : "app-desc:off");
            toast(a, T(a, a->apps_desc ? "Descriptions affich\xC3\xA9" "es" : "Descriptions masqu\xC3\xA9" "es"));
        } else if (a->sel == AC_LAYOUT) {
            a->apps_layout = !a->apps_layout;
            queue_action(a, a->apps_layout ? "app-layout:grid" : "app-layout:list");
            toast(a, T(a, a->apps_layout ? "Grille" : "Liste"));
        } else if (a->sel == AC_SORT) {
            a->apps_sort = (a->apps_sort + 1) % 3;
            char msg[64];
            snprintf(msg, sizeof(msg), "app-sort:%d", a->apps_sort);
            queue_action(a, msg);
            rd_store_save(a);
            toast(a, T(a, OPT_APPS_SORT[a->apps_sort]));
        } else if (a->sel == AC_VISIBLE) {
            a->sub = SUB_APPS_VIS;
            a->apps_vis_back = 1;
            a->sel = 0;
            a->scroll = 0;
        } else if (a->sel == AC_RESET) {
            apps_defaults(a);
            queue_action(a, "apps:reset");
            toast(a, T(a, "Applications r\xC3\xA9" "initialis\xC3\xA9" "es"));
        }
        rd_store_save(a);
    } else if (k == KEY_BACK) {
        a->sub = SUB_NONE;
        a->sel = 0;
        a->scroll = 0;
    }
}

/* Options of the Apps page (MCTX_APPS). */
static void key_menu_apps(App *a, int choice)
{
    menu_close(a);
    if (choice == 0) {
        a->sel = 0;
        a->scroll = 0;
        open_sub(a, SUB_APPS_CUST);
    } else if (choice == 1) {
        a->sub = SUB_APPS_VIS;
        a->apps_vis_back = 0;
        a->sel = 0;
        a->scroll = 0;
    } else if (choice == 2) {
        a->apps_icons = !a->apps_icons;
        queue_action(a, a->apps_icons ? "app-icons:on" : "app-icons:off");
        rd_store_save(a);
        toast(a, T(a, a->apps_icons ? "Ic\xC3\xB4nes affich\xC3\xA9" "es" : "Ic\xC3\xB4nes masqu\xC3\xA9" "es"));
    } else if (choice == 3) {
        a->apps_sort = (a->apps_sort + 1) % 3;
        a->sel = 0;
        a->scroll = 0;
        char msg[64];
        snprintf(msg, sizeof(msg), "app-sort:%d", a->apps_sort);
        queue_action(a, msg);
        rd_store_save(a);
        toast(a, T(a, OPT_APPS_SORT[a->apps_sort]));
    } else if (choice == 4) {
        /* Refresh apps: reload the live weather data when a city is set. */
        a->wx_state = 0;
        if (a->location[0])
            wx_ensure(a);
        queue_action(a, "apps:refresh");
        toast(a, T(a, "Applications actualis\xC3\xA9" "es"));
    } else {
        open_sub(a, SUB_APPS_HELP);
    }
}

static void key_apps(App *a, Key k)
{
    int list[APP_COUNT];
    int n = apps_build(a, list);
    int vis = apps_vis(a);
    int grid = a->apps_layout == 1;
    if (n <= 0) {
        a->sel = 0;
        a->scroll = 0;
        if (k == KEY_MENU)
            menu_open_apps(a);
        else if (k == KEY_BACK)
            set_tab(a, TAB_HOME);
        return;
    }
    if (a->sel < 0)
        a->sel = 0;
    if (a->sel >= n)
        a->sel = n - 1;
    if (k == KEY_UP)
        move_sel(&a->sel, &a->scroll, n, vis, grid ? -APPS_GRID_COLS : -1);
    else if (k == KEY_DOWN)
        move_sel(&a->sel, &a->scroll, n, vis, grid ? APPS_GRID_COLS : 1);
    else if (k == KEY_LEFT && grid) {
        if (a->sel > 0)
            a->sel--;
    } else if (k == KEY_RIGHT && grid) {
        if (a->sel + 1 < n)
            a->sel++;
    } else if (k == KEY_SELECT)
        open_app_idx(a, list[a->sel]);
    else if (k == KEY_MENU)
        menu_open_apps(a);
    else if (k == KEY_BACK)
        set_tab(a, TAB_HOME);
    move_sel(&a->sel, &a->scroll, n, vis, 0);
}

/* ---- Agenda: month grid, then a day view with its events ---- */

static void agenda_page_month(App *a, int dir)
{
    a->ag_month += dir;
    if (a->ag_month < 1) {
        a->ag_month = 12;
        a->ag_year--;
    } else if (a->ag_month > 12) {
        a->ag_month = 1;
        a->ag_year++;
    }
    int md = month_days(a->ag_year, a->ag_month);
    if (a->ag_day > md)
        a->ag_day = md;
    if (a->ag_day < 1)
        a->ag_day = 1;
    a->ag_ev_sel = 0;
}

static void agenda_add_event(App *a)
{
    a->ag_edit = -1;
    kbd_open(a, 14);
}

static int agenda_delete_selected(App *a)
{
    int ids[MAX_EVENTS];
    int n = agenda_day_events(a, a->ag_year, a->ag_month, a->ag_day, ids);
    if (a->ag_ev_sel < 0 || a->ag_ev_sel >= n)
        return 0;
    int ei = ids[a->ag_ev_sel];
    for (int i = ei; i < a->nevents - 1; i++)
        a->events[i] = a->events[i + 1];
    a->nevents--;
    if (a->ag_ev_sel >= n - 1 && a->ag_ev_sel > 0)
        a->ag_ev_sel--;
    rd_store_save(a);
    queue_action(a, "agenda:delete");
    toast(a, T(a, "Événement supprimé"));
    return 1;
}

static void key_agenda(App *a, Key k)
{
    if (a->ag_menu) {
        if (k == KEY_UP)
            a->ag_menu_sel = (a->ag_menu_sel + AGENDA_MENU_ROWS - 1) % AGENDA_MENU_ROWS;
        else if (k == KEY_DOWN)
            a->ag_menu_sel = (a->ag_menu_sel + 1) % AGENDA_MENU_ROWS;
        else if (k == KEY_BACK || k == KEY_MENU)
            a->ag_menu = 0;
        else if (k == KEY_SELECT) {
            int m = a->ag_menu_sel;
            a->ag_menu = 0;
            a->ag_menu_sel = 0;
            if (m == 0) {
                agenda_add_event(a);
            } else if (a->ag_mode == 1) {
                if (m == 1) {
                    if (!agenda_delete_selected(a))
                        toast(a, T(a, "Aucun événement"));
                } else {
                    a->ag_mode = 0;
                    a->ag_ev_sel = 0;
                }
            } else {
                if (m == 1) {
                    a->ag_year = TODAY_YEAR;
                    a->ag_month = TODAY_MONTH;
                    a->ag_day = TODAY_DAY;
                } else {
                    a->open = OPEN_NONE;
                    queue_action(a, "close");
                }
            }
        }
        return;
    }
    if (a->ag_mode == 0) {
        /* Month grid: arrows move the day, page keys change the month. */
        if (k == KEY_PAGE_PREV) {
            agenda_page_month(a, -1);
        } else if (k == KEY_PAGE_NEXT) {
            agenda_page_month(a, 1);
        } else if (k == KEY_LEFT) {
            date_move(&a->ag_year, &a->ag_month, &a->ag_day, -1);
            a->ag_ev_sel = 0;
        } else if (k == KEY_RIGHT) {
            date_move(&a->ag_year, &a->ag_month, &a->ag_day, 1);
            a->ag_ev_sel = 0;
        } else if (k == KEY_UP) {
            date_move(&a->ag_year, &a->ag_month, &a->ag_day, -7);
            a->ag_ev_sel = 0;
        } else if (k == KEY_DOWN) {
            date_move(&a->ag_year, &a->ag_month, &a->ag_day, 7);
            a->ag_ev_sel = 0;
        } else if (k == KEY_SELECT) {
            a->ag_mode = 1;
            a->ag_ev_sel = 0;
            a->ag_menu = 0;
        } else if (k == KEY_MENU) {
            a->ag_menu = 1;
            a->ag_menu_sel = 0;
        } else if (k == KEY_BACK) {
            a->open = OPEN_NONE;
            queue_action(a, "close");
        }
        return;
    }
    /* Day view: events of the selected day, plus the add row. */
    int ids[MAX_EVENTS];
    int n = agenda_day_events(a, a->ag_year, a->ag_month, a->ag_day, ids);
    int total = n + 1;
    if (a->ag_ev_sel < 0)
        a->ag_ev_sel = 0;
    if (a->ag_ev_sel >= total)
        a->ag_ev_sel = total - 1;
    if (k == KEY_UP) {
        if (a->ag_ev_sel > 0)
            a->ag_ev_sel--;
    } else if (k == KEY_DOWN) {
        if (a->ag_ev_sel + 1 < total)
            a->ag_ev_sel++;
    } else if (k == KEY_LEFT || k == KEY_RIGHT || k == KEY_PAGE_PREV || k == KEY_PAGE_NEXT) {
        int dir = (k == KEY_LEFT || k == KEY_PAGE_PREV) ? -1 : 1;
        date_move(&a->ag_year, &a->ag_month, &a->ag_day, dir);
        a->ag_ev_sel = 0;
    } else if (k == KEY_SELECT) {
        if (a->ag_ev_sel < n) {
            a->ag_edit = ids[a->ag_ev_sel];
            kbd_open(a, 14);
        } else {
            agenda_add_event(a);
        }
    } else if (k == KEY_MENU) {
        a->ag_menu = 1;
        a->ag_menu_sel = 0;
    } else if (k == KEY_BACK) {
        a->ag_mode = 0;
        a->ag_ev_sel = 0;
        a->ag_menu = 0;
    }
}

/* ---- Tasks: list, add row, menu and date/time editor ---- */

static void task_open_editor(App *a)
{
    if (a->open_sel < 0 || a->open_sel >= a->ntasks) {
        toast(a, T(a, "Sélectionnez une tâche"));
        return;
    }
    Task *tk = &a->tasks[a->open_sel];
    if (tk->year > 0) {
        a->task_ty = tk->year;
        a->task_tm = tk->month;
        a->task_td = tk->day;
        a->task_th = tk->hour < 0 ? 9 : tk->hour;
        a->task_tmin = tk->minute;
    } else {
        a->task_ty = TODAY_YEAR;
        a->task_tm = TODAY_MONTH;
        a->task_td = TODAY_DAY;
        int mins = minutes_now(a);
        a->task_th = (mins / 60 + 1) % 24;
        a->task_tmin = 0;
    }
    a->task_edit = 1;
    a->task_field = 0;
    a->task_menu = 0;
}

static void key_tasks(App *a, Key k)
{
    if (a->task_edit) {
        if (k == KEY_LEFT) {
            a->task_field = (a->task_field + 4) % 5;
            return;
        }
        if (k == KEY_RIGHT) {
            a->task_field = (a->task_field + 1) % 5;
            return;
        }
        if (k == KEY_BACK) {
            a->task_edit = 0;
            return;
        }
        if (k == KEY_UP || k == KEY_DOWN) {
            int d = k == KEY_UP ? -1 : 1;
            int md = month_days(a->task_ty, a->task_tm);
            if (a->task_field == 0) {
                a->task_td += d;
                if (a->task_td < 1)
                    a->task_td = md;
                if (a->task_td > md)
                    a->task_td = 1;
            } else if (a->task_field == 1) {
                a->task_tm += d;
                if (a->task_tm < 1)
                    a->task_tm = 12;
                if (a->task_tm > 12)
                    a->task_tm = 1;
                md = month_days(a->task_ty, a->task_tm);
                if (a->task_td > md)
                    a->task_td = md;
            } else if (a->task_field == 2) {
                a->task_ty += d;
                if (a->task_ty < 2024)
                    a->task_ty = 2030;
                if (a->task_ty > 2030)
                    a->task_ty = 2024;
                md = month_days(a->task_ty, a->task_tm);
                if (a->task_td > md)
                    a->task_td = md;
            } else if (a->task_field == 3) {
                a->task_th = (a->task_th + d + 24) % 24;
            } else {
                int mi = (a->task_tmin + d * 5 + 60) % 60;
                a->task_tmin = mi;
            }
            return;
        }
        if (k == KEY_SELECT && a->open_sel >= 0 && a->open_sel < a->ntasks) {
            Task *tk = &a->tasks[a->open_sel];
            tk->year = a->task_ty;
            tk->month = a->task_tm;
            tk->day = a->task_td;
            tk->hour = a->task_th;
            tk->minute = a->task_tmin;
            tk->notif = 1;
            tk->notified = 0;
            a->task_edit = 0;
            rd_store_save(a);
            queue_action(a, "task:schedule");
            toast(a, T(a, "Notification programmée"));
        }
        return;
    }
    if (a->task_menu) {
        if (k == KEY_UP)
            a->task_menu_sel = (a->task_menu_sel + TASK_MENU_ROWS - 1) % TASK_MENU_ROWS;
        else if (k == KEY_DOWN)
            a->task_menu_sel = (a->task_menu_sel + 1) % TASK_MENU_ROWS;
        else if (k == KEY_BACK || k == KEY_MENU)
            a->task_menu = 0;
        else if (k == KEY_SELECT) {
            int m = a->task_menu_sel;
            a->task_menu = 0;
            a->task_menu_sel = 0;
            if (m == 0) {
                kbd_open(a, 15);
            } else if (m == 1) {
                task_open_editor(a);
            } else if (m == 2) {
                if (a->open_sel < 0 || a->open_sel >= a->ntasks) {
                    toast(a, T(a, "Sélectionnez une tâche"));
                } else {
                    Task *tk = &a->tasks[a->open_sel];
                    if (!tk->notif) {
                        if (tk->year == 0) {
                            toast(a, T(a, "Choisissez d’abord une date"));
                            return;
                        }
                        tk->notif = 1;
                        tk->notified = 0;
                        toast(a, T(a, "Notification activée"));
                    } else {
                        tk->notif = 0;
                        tk->notified = 0;
                        toast(a, T(a, "Notification désactivée"));
                    }
                    rd_store_save(a);
                    queue_action(a, tk->notif ? "task:notify-on" : "task:notify-off");
                }
            } else if (m == 3) {
                if (a->open_sel < 0 || a->open_sel >= a->ntasks) {
                    toast(a, T(a, "Sélectionnez une tâche"));
                } else {
                    for (int i = a->open_sel; i < a->ntasks - 1; i++)
                        a->tasks[i] = a->tasks[i + 1];
                    a->ntasks--;
                    if (a->open_sel >= a->ntasks && a->open_sel > 0)
                        a->open_sel--;
                    rd_store_save(a);
                    queue_action(a, "task:delete");
                    toast(a, T(a, "Tâche supprimée"));
                }
            }
        }
        return;
    }
    int total = a->ntasks + 1; /* last row: add a task */
    if (a->open_sel < 0)
        a->open_sel = 0;
    if (a->open_sel >= total)
        a->open_sel = total - 1;
    if (k == KEY_UP) {
        if (a->open_sel > 0)
            a->open_sel--;
    } else if (k == KEY_DOWN) {
        if (a->open_sel + 1 < total)
            a->open_sel++;
    } else if (k == KEY_PAGE_PREV) {
        a->open_sel -= TASK_VIS;
        if (a->open_sel < 0)
            a->open_sel = 0;
    } else if (k == KEY_PAGE_NEXT) {
        a->open_sel += TASK_VIS;
        if (a->open_sel >= total)
            a->open_sel = total - 1;
    } else if (k == KEY_SELECT) {
        if (a->open_sel < a->ntasks) {
            Task *tk = &a->tasks[a->open_sel];
            tk->done = !tk->done;
            char msg[ACTION_LEN];
            snprintf(msg, sizeof(msg), "task:%s:%s", tk->title, tk->done ? "done" : "undone");
            queue_action(a, msg);
            toast(a, T(a, tk->done ? "Tâche terminée" : "Tâche rouverte"));
            rd_store_save(a);
        } else {
            kbd_open(a, 15);
        }
    } else if (k == KEY_MENU) {
        a->task_menu = 1;
        a->task_menu_sel = 0;
    } else if (k == KEY_BACK) {
        a->open = OPEN_NONE;
        queue_action(a, "close");
    }
    a->open_scroll = a->open_sel >= TASK_VIS ? a->open_sel - TASK_VIS + 1 : 0;
}

/* Trophies: badge list, Wrapped (current month) and Bilan (year). Left/Right
 * switch between the three views, Back returns to the list then closes. */
static void key_trophies(App *a, Key k)
{
    if (a->trophy_menu) {
        if (k == KEY_UP || k == KEY_DOWN)
            a->trophy_menu_sel = !a->trophy_menu_sel;
        else if (k == KEY_BACK || k == KEY_MENU)
            a->trophy_menu = 0;
        else if (k == KEY_SELECT) {
            int m = a->trophy_menu_sel;
            a->trophy_menu = 0;
            a->trophy_menu_sel = 0;
            if (m == 0) {
                a->open = OPEN_NONE;
                queue_action(a, "close");
            }
        }
        return;
    }
    if (k == KEY_MENU) {
        a->trophy_menu = 1;
        a->trophy_menu_sel = 0;
        return;
    }
    if (a->trophy_view != 0) {
        /* Wrapped and Bilan are slide decks: page buttons and arrows flip slides. */
        int n = a->trophy_view == 1 ? 5 : 6;
        if (a->trophy_slide < 0 || a->trophy_slide >= n)
            a->trophy_slide = 0;
        if (k == KEY_BACK) {
            a->trophy_view = 0;
            a->trophy_slide = 0;
        } else if (k == KEY_RIGHT || k == KEY_PAGE_NEXT) {
            if (a->trophy_slide + 1 < n)
                a->trophy_slide++;
            else if (a->trophy_view == 1) {
                a->trophy_view = 2;
                a->trophy_slide = 0;
            }
        } else if (k == KEY_LEFT || k == KEY_PAGE_PREV) {
            if (a->trophy_slide > 0)
                a->trophy_slide--;
            else if (a->trophy_view == 2) {
                a->trophy_view = 1;
                a->trophy_slide = 4;
            } else {
                a->trophy_view = 0;
                a->trophy_slide = 0;
            }
        }
        return;
    }
    if (k == KEY_LEFT || k == KEY_RIGHT) {
        int dir = k == KEY_RIGHT ? 1 : -1;
        a->trophy_view = (a->trophy_view + dir + 3) % 3;
        a->trophy_slide = 0;
        return;
    }
    if (k == KEY_BACK) {
        a->open = OPEN_NONE;
        queue_action(a, "close");
        return;
    }
    if (k == KEY_UP)
        move_sel(&a->open_sel, &a->open_scroll, TROPHY_COUNT, TROPHY_VIS, -1);
    else if (k == KEY_DOWN)
        move_sel(&a->open_sel, &a->open_scroll, TROPHY_COUNT, TROPHY_VIS, 1);
    else if (k == KEY_PAGE_PREV)
        move_sel(&a->open_sel, &a->open_scroll, TROPHY_COUNT, TROPHY_VIS, -TROPHY_VIS);
    else if (k == KEY_PAGE_NEXT)
        move_sel(&a->open_sel, &a->open_scroll, TROPHY_COUNT, TROPHY_VIS, TROPHY_VIS);
}

static int cat_vis(int cat);

static void key_settings(App *a, Key k)
{
    if (a->set_cat < 0) {
        /* Category list. */
        if (k == KEY_UP)
            move_sel(&a->sel, &a->scroll, SET_CAT_COUNT, cats_vis(), -1);
        else if (k == KEY_DOWN)
            move_sel(&a->sel, &a->scroll, SET_CAT_COUNT, cats_vis(), 1);
        else if (k == KEY_SELECT && a->sel >= 0 && a->sel < SET_CAT_COUNT) {
            a->set_cat_sel = a->sel;
            a->set_cat = a->sel;
            a->sel = 0;
            a->scroll = 0;
        }
        return;
    }
    const SetCategory *cat = &SET_CATS[a->set_cat];
    int vis = cat_vis(a->set_cat);
    if (a->kbd && vis > 4)
        vis = 4;
    if (k == KEY_UP)
        move_sel(&a->sel, &a->scroll, cat->count, vis, -1);
    else if (k == KEY_DOWN)
        move_sel(&a->sel, &a->scroll, cat->count, vis, 1);
    else if (k == KEY_SELECT && a->sel >= 0 && a->sel < cat->count)
        act_setting(a, a->set_cat, a->sel);
    else if (k == KEY_BACK) {
        a->set_cat = -1;
        a->sel = a->set_cat_sel;
        a->scroll = 0;
        move_sel(&a->sel, &a->scroll, SET_CAT_COUNT, cats_vis(), 0);
    }
}

static void key_tabs_chooser(App *a, Key k)
{
    if (k == KEY_UP) {
        if (a->sel > 0)
            a->sel--;
    } else if (k == KEY_DOWN) {
        if (a->sel < TAB_COUNT - 1)
            a->sel++;
    } else if (k == KEY_SELECT) {
        int id = a->sel;
        if (tab_locked(id)) {
            toast(a, T(a, "Onglet obligatoire"));
            return;
        }
        a->tab_on[id] = !a->tab_on[id];
        char msg[64];
        snprintf(msg, sizeof(msg), "tab-%s:%s", tab_name(id), a->tab_on[id] ? "on" : "off");
        queue_action(a, msg);
        rd_store_save(a);
        toast(a, a->tab_on[id] ? T(a, "Onglet affich\xC3\xA9") : T(a, "Onglet masqu\xC3\xA9"));
    } else if (k == KEY_BACK) {
        a->sub = SUB_NONE;
        if (a->set_cat >= 0 && a->set_cat < SET_CAT_COUNT) {
            a->sel = cat_tabs_row(&SET_CATS[a->set_cat]);
            a->scroll = 0;
        }
    }
}

/* ---- first-start setup: steps, choices and preview ---- */

/* Number of choices of a setup step (0 for the welcome, name and summary steps). */
static int setup_list_count(int step)
{
    switch (step) {
    case SETUP_LANG:
        return LANG_COUNT;
    case SETUP_COUNTRY:
        return COUNTRY_COUNT;
    case SETUP_CITY:
        return CITY_COUNT + 1; /* row 0 = "Autre ville…", then the listed cities */
    case SETUP_CLOCK:
        return (int)N_ITEMS(OPT_1224);
    case SETUP_DATEFMT:
        return (int)N_ITEMS(OPT_DATEFMT);
    case SETUP_THEME:
        return (int)N_ITEMS(OPT_THEME);
    case SETUP_TEXTSIZE:
        return (int)N_ITEMS(OPT_SIZE);
    case SETUP_CONTRAST:
        return (int)N_ITEMS(OPT_CONTRAST);
    case SETUP_SLEEPROT:
        return (int)N_ITEMS(OPT_SLEEPROT);
    default:
        return 0;
    }
}

static const char *setup_list_label(const App *a, int step, int idx)
{
    switch (step) {
    case SETUP_LANG:
        return idx >= 0 && idx < LANG_COUNT ? LANGUAGES[idx] : "";
    case SETUP_COUNTRY:
        return idx >= 0 && idx < COUNTRY_COUNT ? T(a, COUNTRIES[idx].name) : "";
    case SETUP_CITY:
        if (idx == 0)
            return T(a, "Autre ville…");
        return idx > 0 && idx <= CITY_COUNT ? T(a, CITIES[idx - 1]) : "";
    case SETUP_CLOCK:
        return T(a, OPT_1224[idx & 1]);
    case SETUP_DATEFMT:
        return T(a, OPT_DATEFMT[idx % 3]);
    case SETUP_THEME:
        return T(a, OPT_THEME[idx & 1]);
    case SETUP_TEXTSIZE:
        return T(a, OPT_SIZE[idx % 3]);
    case SETUP_CONTRAST:
        return T(a, OPT_CONTRAST[idx % 3]);
    case SETUP_SLEEPROT:
        return T(a, OPT_SLEEPROT[idx & 3]);
    default:
        return "";
    }
}

/* Second line of a choice (only the theme choices have one). */
static const char *setup_list_desc(const App *a, int step, int idx)
{
    if (step == SETUP_THEME)
        return T(a, idx == 0 ? "Fond blanc, texte noir" : "Fond noir, texte blanc");
    return NULL;
}

/* Value already saved for a setup step. */
static int setup_get(const App *a, int step)
{
    switch (step) {
    case SETUP_LANG:
        return SV(a, CAT_GENERAL, G_LANG);
    case SETUP_COUNTRY:
        return SV(a, CAT_GENERAL, G_COUNTRY);
    case SETUP_CITY:
        return a->city_custom ? 0 : a->city + 1;
    case SETUP_CLOCK:
        return SV(a, CAT_GENERAL, G_1224);
    case SETUP_DATEFMT:
        return SV(a, CAT_GENERAL, G_DATEFMT);
    case SETUP_THEME:
        return SV(a, CAT_APPEARANCE, A_THEME);
    case SETUP_TEXTSIZE:
        return SV(a, CAT_APPEARANCE, A_TEXTSIZE);
    case SETUP_CONTRAST:
        return SV(a, CAT_EINK, E_CONTRAST);
    case SETUP_SLEEPROT:
        return SV(a, CAT_SLEEP, S_ROTATION);
    default:
        return 0;
    }
}

/* Shows a pending choice right away: language, theme, text size and contrast. */
static void setup_preview(App *a, int step, int v)
{
    switch (step) {
    case SETUP_LANG:
        a->lang = v;
        break;
    case SETUP_THEME:
        a->dark = v;
        break;
    case SETUP_TEXTSIZE:
        SV(a, CAT_APPEARANCE, A_TEXTSIZE) = (uint8_t)v;
        break;
    case SETUP_CONTRAST:
        a->contrast = v;
        break;
    default:
        break;
    }
}

/* Saves the choice of a setup step. */
static void setup_commit(App *a, int step, int v)
{
    switch (step) {
    case SETUP_LANG:
        SV(a, CAT_GENERAL, G_LANG) = (uint8_t)v;
        a->lang = v;
        break;
    case SETUP_COUNTRY:
        SV(a, CAT_GENERAL, G_COUNTRY) = (uint8_t)v;
        apply_country(a, v);
        break;
    case SETUP_CITY:
        if (v > 0) {
            SV(a, CAT_GENERAL, G_CITY) = (uint8_t)(v - 1);
            apply_city(a, v - 1);
        }
        break;
    case SETUP_CLOCK:
        SV(a, CAT_GENERAL, G_1224) = (uint8_t)v;
        break;
    case SETUP_DATEFMT:
        SV(a, CAT_GENERAL, G_DATEFMT) = (uint8_t)v;
        break;
    case SETUP_THEME:
        SV(a, CAT_APPEARANCE, A_THEME) = (uint8_t)v;
        a->dark = v;
        break;
    case SETUP_TEXTSIZE:
        SV(a, CAT_APPEARANCE, A_TEXTSIZE) = (uint8_t)v;
        break;
    case SETUP_CONTRAST:
        SV(a, CAT_EINK, E_CONTRAST) = (uint8_t)v;
        a->contrast = v;
        break;
    case SETUP_SLEEPROT:
        SV(a, CAT_SLEEP, S_ROTATION) = (uint8_t)v;
        a->wp_mode = (WallpaperMode)v;
        break;
    default:
        break;
    }
}

/* Opens a setup step: puts the cursor on the saved choice and scrolls to it. */
static void setup_enter(App *a, int step)
{
    if (step < 0)
        step = 0;
    if (step >= SETUP_STEPS)
        step = SETUP_STEPS - 1;
    a->setup_step = step;
    a->setup_sel = 0;
    a->scroll = 0;
    int count = setup_list_count(step);
    if (count > 0) {
        int v = setup_get(a, step);
        if (v < 0 || v >= count)
            v = 0;
        a->setup_sel = v;
        a->setup_committed = v;
        move_sel(&a->setup_sel, &a->scroll, count, SETUP_VIS, 0);
        setup_preview(a, step, v);
    }
}

/* Last step: keeps every choice, tells the platform and opens the home page. */
static void setup_finish(App *a)
{
    static const char *LANG_CODES[] = {"fr", "en", "es", "de", "it", "pt"};
    char msg[96];
    a->setup = 0;
    rd_store_save(a);
    queue_action(a, "setup:done");
    int lang = SV(a, CAT_GENERAL, G_LANG);
    if (lang >= 0 && lang < LANG_COUNT) {
        a->lang = lang;
        snprintf(msg, sizeof(msg), "lang:%s", LANG_CODES[lang]);
        queue_action(a, msg);
    }
    snprintf(msg, sizeof(msg), "location:%s", a->location);
    queue_action(a, msg);
    int th = SV(a, CAT_APPEARANCE, A_THEME);
    a->dark = th;
    queue_action(a, th ? "theme:dark" : "theme:light");
    queue_action(a, "contrast");
    int rot = SV(a, CAT_SLEEP, S_ROTATION);
    queue_action(a, rot == WP_DAILY ? "wallpaper-mode:daily"
                     : rot == WP_WEEKLY ? "wallpaper-mode:weekly"
                     : rot == WP_FIXED ? "wallpaper-mode:fixed"
                     : "wallpaper-mode:every-sleep");
    a->tab = TAB_HOME;
    reset_page(a);
}

/* First-start setup: welcome, language, country, place, name, time, date, theme,
 * text size, contrast, sleep rotation and summary. */
static void key_setup(App *a, Key k)
{
    int step = a->setup_step;
    if (a->kbd) {
        key_kbd(a, k);
        return;
    }
    if (step == SETUP_WELCOME) {
        if (k == KEY_SELECT || k == KEY_RIGHT)
            setup_enter(a, SETUP_LANG);
        return;
    }
    if (step == SETUP_NAME) {
        /* Row 0 opens the keyboard, row 1 goes on. */
        if (k == KEY_UP || k == KEY_DOWN) {
            a->setup_sel = a->setup_sel == 0 ? 1 : 0;
        } else if (k == KEY_SELECT || k == KEY_RIGHT) {
            if (a->setup_sel == 0)
                kbd_open(a, 0);
            else
                setup_enter(a, SETUP_CLOCK);
        } else if (k == KEY_BACK) {
            setup_enter(a, SETUP_CITY);
        }
        return;
    }
    if (step == SETUP_END) {
        if (k == KEY_SELECT || k == KEY_RIGHT)
            setup_finish(a);
        else if (k == KEY_BACK)
            setup_enter(a, SETUP_SLEEPROT);
        return;
    }
    int count = setup_list_count(step);
    if (k == KEY_UP || k == KEY_DOWN) {
        move_sel(&a->setup_sel, &a->scroll, count, SETUP_VIS, k == KEY_UP ? -1 : 1);
        setup_preview(a, step, a->setup_sel);
    } else if (k == KEY_SELECT || k == KEY_RIGHT) {
        if (step == SETUP_CITY && a->setup_sel == 0) {
            kbd_open(a, 7); /* "Autre ville…": type the city name */
            return;
        }
        setup_commit(a, step, a->setup_sel);
        setup_enter(a, step + 1);
    } else if (k == KEY_BACK) {
        setup_preview(a, step, a->setup_committed); /* cancels the preview */
        setup_enter(a, step - 1);
    }
}

/* ---- on-screen keyboard ---- */

#define KBD_ROWS 5
#define KBD_PAGE_COUNT 3
/* Row 0: digits. Rows 1..3: letters (page 0), symbols (page 1) or accents and special
 * characters (page 2). Row 4: special keys. */
static const char *KBD_DIGITS[10] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"};
static const char *KBD_PAGES[KBD_PAGE_COUNT][3][10] = {
    {
        {"a", "z", "e", "r", "t", "y", "u", "i", "o", "p"},
        {"q", "s", "d", "f", "g", "h", "j", "k", "l", "m"},
        {"w", "x", "c", "v", "b", "n", "\xC3\xA9", "\xC3\xA8", "\xC3\xA7", "\xC3\xA0"},
    },
    {
        {"!", "\"", "#", "$", "%", "&", "'", "(", ")", "*"},
        {",", ".", "?", ":", ";", "-", "_", "=", "+", "/"},
        {"{", "}", "[", "]", "<", ">", "|", "\\", "~", "^"},
    },
    {
        /* à â ä ç é è ê ë î ï */
        {"\xC3\xA0", "\xC3\xA2", "\xC3\xA4", "\xC3\xA7", "\xC3\xA9", "\xC3\xA8", "\xC3\xAA", "\xC3\xAB", "\xC3\xAE", "\xC3\xAF"},
        /* ô ö œ ù û ü ÿ ñ ß @ */
        {"\xC3\xB4", "\xC3\xB6", "\xC5\x93", "\xC3\xB9", "\xC3\xBB", "\xC3\xBC", "\xC3\xBF", "\xC3\xB1", "\xC3\x9F", "@"},
        /* € £ ¥ § ° µ « » ± × */
        {"\xE2\x82\xAC", "\xC2\xA3", "\xC2\xA5", "\xC2\xA7", "\xC2\xB0", "\xC2\xB5", "\xC2\xAB", "\xC2\xBB", "\xC2\xB1", "\xC3\x97"},
    },
};

/* Uppercase form of an accented letter, or NULL when there is none. */
static const char *kbd_upper(const char *s)
{
    static const char *const MAP[][2] = {
        {"\xC3\xA0", "\xC3\x80"}, {"\xC3\xA2", "\xC3\x82"}, {"\xC3\xA4", "\xC3\x84"}, {"\xC3\xA7", "\xC3\x87"},
        {"\xC3\xA9", "\xC3\x89"}, {"\xC3\xA8", "\xC3\x88"}, {"\xC3\xAA", "\xC3\x8A"}, {"\xC3\xAB", "\xC3\x8B"},
        {"\xC3\xAE", "\xC3\x8E"}, {"\xC3\xAF", "\xC3\x8F"}, {"\xC3\xB4", "\xC3\x94"}, {"\xC3\xB6", "\xC3\x96"},
        {"\xC5\x93", "\xC5\x92"}, {"\xC3\xB9", "\xC3\x99"}, {"\xC3\xBB", "\xC3\x9B"}, {"\xC3\xBC", "\xC3\x9C"},
        {"\xC3\xBF", "\xC5\xB8"}, {"\xC3\xB1", "\xC3\x91"},
    };
    for (size_t i = 0; i < sizeof(MAP) / sizeof(MAP[0]); i++)
        if (!strcmp(MAP[i][0], s))
            return MAP[i][1];
    return NULL;
}

/* Character on a key of rows 1..3 in the current page, after Shift. */
static const char *kbd_key_char(const App *a, int row, int col, char *up)
{
    const char *kch = KBD_PAGES[a->kbd_page][row - 1][col];
    if (!a->kbd_shift)
        return kch;
    if (kch[0] >= 'a' && kch[0] <= 'z' && kch[1] == 0) {
        up[0] = (char)(kch[0] - 'a' + 'A');
        up[1] = '\0';
        return up;
    }
    const char *u = kbd_upper(kch);
    return u ? u : kch;
}

/* ---- book-wide page markers: bookmarks, highlights and notes ---- */

static int rd_mark_find(const int *ch, const int *pg, int n, int c, int p)
{
    for (int i = 0; i < n; i++)
        if (ch[i] == c && pg[i] == p)
            return i;
    return -1;
}

/* Adds a page to a marker list, kept in reading order (chapter, then page). */
static void rd_mark_add(int *ch, int *pg, int *n, int c, int p)
{
    int i = *n;
    if (i >= RD_MARK_MAX)
        return;
    while (i > 0 && (ch[i - 1] > c || (ch[i - 1] == c && pg[i - 1] > p))) {
        ch[i] = ch[i - 1];
        pg[i] = pg[i - 1];
        i--;
    }
    ch[i] = c;
    pg[i] = p;
    (*n)++;
}

static void rd_mark_remove(int *ch, int *pg, int *n, int at)
{
    if (at < 0 || at >= *n)
        return;
    for (int i = at; i < *n - 1; i++) {
        ch[i] = ch[i + 1];
        pg[i] = pg[i + 1];
    }
    (*n)--;
}

static int rd_note_find(const App *a, int c, int p)
{
    for (int i = 0; i < a->rd_note_n; i++)
        if (a->rd_note_ch[i] == c && a->rd_note_pg[i] == p)
            return i;
    return -1;
}

static void rd_note_remove(App *a, int at)
{
    if (at < 0 || at >= a->rd_note_n)
        return;
    for (int i = at; i < a->rd_note_n - 1; i++) {
        a->rd_note_ch[i] = a->rd_note_ch[i + 1];
        a->rd_note_pg[i] = a->rd_note_pg[i + 1];
        memcpy(a->rd_notes[i], a->rd_notes[i + 1], sizeof(a->rd_notes[i]));
    }
    a->rd_note_n--;
    a->rd_notes[a->rd_note_n][0] = '\0';
}

/* ---- shared helpers for the keyboard-driven edits of the apps ---- */

static void trim_spaces(char *s)
{
    char *b = s;
    while (*b == ' ' || *b == '\t')
        b++;
    if (b != s)
        memmove(s, b, strlen(b) + 1);
    size_t l = strlen(s);
    while (l > 0 && (s[l - 1] == ' ' || s[l - 1] == '\t'))
        s[--l] = '\0';
}

/* Event indices of one day, in the order of the agenda (indices into events[]). */
static int agenda_day_events(const App *a, int y, int m, int d, int idxs[MAX_EVENTS])
{
    int n = 0;
    for (int i = 0; i < a->nevents && n < MAX_EVENTS; i++)
        if (a->events[i].year == y && a->events[i].month == m && a->events[i].day == d)
            idxs[n++] = i;
    return n;
}

static void notes_set_title(App *a, int i, const char *title)
{
    if (i < 0 || i >= a->app_notes_n)
        return;
    char t[48];
    utf8_clip(t, sizeof(t), title ? title : "");
    if (!t[0]) {
        utf8_clip(t, 40, a->app_notes[i]);
        if (!t[0])
            snprintf(t, sizeof(t), "%s", T(a, "Note"));
    }
    snprintf(a->app_note_titles[i], sizeof(a->app_note_titles[0]), "%s", t);
}

/* Keyboard target 12: note title or content (note_edit_mode 1/2 edit, 3 new title). */
static void note_kbd_commit(App *a)
{
    char buf[240];
    snprintf(buf, sizeof(buf), "%s", a->kbd_buf);
    trim_spaces(buf);
    int mode = a->note_edit_mode;
    if (mode == 3) {
        if (!buf[0]) {
            toast(a, T(a, "Titre vide"));
            return;
        }
        snprintf(a->note_new_title, sizeof(a->note_new_title), "%s", buf);
        kbd_open(a, 5); /* chain into the content of the new note */
        return;
    }
    if (a->app_notes_cur < 0 || a->app_notes_cur >= a->app_notes_n)
        return;
    if (mode == 1) {
        if (!buf[0]) {
            toast(a, T(a, "Titre vide"));
            return;
        }
        notes_set_title(a, a->app_notes_cur, buf);
        rd_store_save(a);
        toast(a, T(a, "Titre modifié"));
    } else if (mode == 2) {
        snprintf(a->app_notes[a->app_notes_cur], sizeof(a->app_notes[0]), "%s", buf);
        notes_set_title(a, a->app_notes_cur, a->app_note_titles[a->app_notes_cur]);
        rd_store_save(a);
        toast(a, T(a, "Note enregistrée"));
    }
}

/* Keyboard target 14: new event on the selected day, or rename ag_edit. */
static void event_kbd_commit(App *a)
{
    char title[96];
    snprintf(title, sizeof(title), "%s", a->kbd_buf);
    trim_spaces(title);
    if (!title[0]) {
        toast(a, T(a, "Titre vide"));
        return;
    }
    if (a->ag_edit >= 0 && a->ag_edit < a->nevents) {
        Event *e = &a->events[a->ag_edit];
        snprintf(e->title, sizeof(e->title), "%s", title);
        event_when(a, e);
        queue_action(a, "agenda:edit");
        toast(a, T(a, "Événement modifié"));
    } else if (a->nevents >= MAX_EVENTS) {
        toast(a, T(a, "Agenda plein"));
        return;
    } else {
        Event *e = &a->events[a->nevents++];
        memset(e, 0, sizeof(*e));
        snprintf(e->title, sizeof(e->title), "%s", title);
        e->year = a->ag_year;
        e->month = a->ag_month;
        e->day = a->ag_day;
        e->hour = 9;
        e->minute = 0;
        event_when(a, e);
        queue_action(a, "agenda:add");
        toast(a, T(a, "Événement ajouté"));
    }
    a->ag_edit = -1;
    rd_store_save(a);
    if (a->ag_mode == 1) {
        int ids[MAX_EVENTS];
        int n = agenda_day_events(a, a->ag_year, a->ag_month, a->ag_day, ids);
        if (a->ag_ev_sel > n)
            a->ag_ev_sel = n;
    }
}

/* Keyboard target 15: append a new task without a date. */
static void task_kbd_commit(App *a)
{
    char title[96];
    snprintf(title, sizeof(title), "%s", a->kbd_buf);
    trim_spaces(title);
    if (!title[0]) {
        toast(a, T(a, "Tâche vide"));
        return;
    }
    if (a->ntasks >= MAX_TASKS) {
        toast(a, T(a, "Liste de tâches pleine"));
        return;
    }
    Task *tk = &a->tasks[a->ntasks++];
    memset(tk, 0, sizeof(*tk));
    snprintf(tk->title, sizeof(tk->title), "%s", title);
    tk->hour = -1;
    a->open_sel = a->ntasks - 1;
    rd_store_save(a);
    queue_action(a, "task:add");
    toast(a, T(a, "Tâche ajoutée"));
}

static void kbd_open(App *a, int target)
{
    a->kbd = 1;
    a->kbd_target = target;
    a->kbd_row = 0;
    a->kbd_col = 0;
    a->kbd_shift = 0;
    a->kbd_page = 0;
    if (target == 0)
        snprintf(a->kbd_buf, sizeof(a->kbd_buf), "%s", a->user_name);
    else if (target == 7)
        a->kbd_buf[0] = '\0'; /* new city name: start empty, never append to the old one */
    else if (target == 8) {
        if (a->br_state == 3 && a->br_query[0])
            snprintf(a->kbd_buf, sizeof(a->kbd_buf), "%s", a->br_query);
        else if (a->br_state != 0 && a->br_url[0])
            snprintf(a->kbd_buf, sizeof(a->kbd_buf), "%s", a->br_url);
        else
            a->kbd_buf[0] = '\0';
    }
    else if (target == 1) {
        int ni = rd_note_find(a, a->rd_chapter, a->rd_page);
        snprintf(a->kbd_buf, sizeof(a->kbd_buf), "%s", ni >= 0 ? a->rd_notes[ni] : "");
    }
    else if (target == 3)
        snprintf(a->kbd_buf, sizeof(a->kbd_buf), "%s", a->rd_search);
    else if (target == 12) {
        if (a->note_edit_mode == 1 && a->app_notes_cur >= 0 && a->app_notes_cur < a->app_notes_n)
            snprintf(a->kbd_buf, sizeof(a->kbd_buf), "%s", a->app_note_titles[a->app_notes_cur]);
        else if (a->note_edit_mode == 2 && a->app_notes_cur >= 0 && a->app_notes_cur < a->app_notes_n)
            snprintf(a->kbd_buf, sizeof(a->kbd_buf), "%s", a->app_notes[a->app_notes_cur]);
        else
            a->kbd_buf[0] = '\0';
    } else if (target == 14) {
        if (a->ag_edit >= 0 && a->ag_edit < a->nevents)
            snprintf(a->kbd_buf, sizeof(a->kbd_buf), "%s", a->events[a->ag_edit].title);
        else
            a->kbd_buf[0] = '\0';
    }
    else if (target == 17)
        snprintf(a->kbd_buf, sizeof(a->kbd_buf), "%s", a->zl_email);
    else if (target == 18)
        snprintf(a->kbd_buf, sizeof(a->kbd_buf), "%s", a->zl_pass);
    else if (target == 19)
        snprintf(a->kbd_buf, sizeof(a->kbd_buf), "%s", a->zl_cookie);
    else if (target == 10)
        snprintf(a->kbd_buf, sizeof(a->kbd_buf), "%s", a->tr_in);
    else if (target == 20) {
        int bi = a->rename_book;
        snprintf(a->kbd_buf, sizeof(a->kbd_buf), "%s", bi >= 0 && bi < a->m.nbooks ? a->books[bi].title : "");
    }
    else if (target == 21) {
        int bi = a->rename_book;
        snprintf(a->kbd_buf, sizeof(a->kbd_buf), "%s", bi >= 0 && bi < a->m.nbooks ? a->books[bi].author : "");
    }
    else if (target == 22)
        snprintf(a->kbd_buf, sizeof(a->kbd_buf), "%s", a->lib_query);
    else if (target == 16)
        snprintf(a->kbd_buf, sizeof(a->kbd_buf), "%s", a->zl_list == ZL_SRC_SEARCH ? a->zl_query : "");
    else if ((target >= 4 && target <= 6) || (target >= 8 && target <= 19))
        a->kbd_buf[0] = '\0';
    else if (a->folder_target >= 0)
        snprintf(a->kbd_buf, sizeof(a->kbd_buf), "%s", folder_name(a, a->folder_target));
    else
        snprintf(a->kbd_buf, sizeof(a->kbd_buf), "%s", T(a, "Mon dossier"));
}

static void kbd_commit(App *a)
{
    if (a->kbd_target == 0) {
        snprintf(a->user_name, sizeof(a->user_name), "%.*s", (int)sizeof(a->user_name) - 1, a->kbd_buf);
        rd_store_save(a); /* the name is kept in the save */
        char msg[80];
        snprintf(msg, sizeof(msg), "name:%s", a->user_name);
        queue_action(a, msg);
        toast(a, a->user_name[0] ? T(a, "Nom enregistr\xC3\xA9") : T(a, "Nom effac\xC3\xA9"));
    } else if (a->kbd_target == 1) {
        int ni = rd_note_find(a, a->rd_chapter, a->rd_page);
        if (a->kbd_buf[0]) {
            if (ni >= 0) {
                snprintf(a->rd_notes[ni], sizeof(a->rd_notes[ni]), "%s", a->kbd_buf);
            } else if (a->rd_note_n < RD_MARK_MAX) {
                snprintf(a->rd_notes[a->rd_note_n], sizeof(a->rd_notes[0]), "%s", a->kbd_buf);
                a->rd_note_ch[a->rd_note_n] = a->rd_chapter;
                a->rd_note_pg[a->rd_note_n] = a->rd_page;
                a->rd_note_n++;
            }
            queue_action(a, "note:save");
            toast(a, T(a, "Note enregistr\xC3\xA9" "e"));
            a->stat_notes++;
            trophy_check(a);
        } else {
            rd_note_remove(a, ni);
            toast(a, T(a, "Note effac\xC3\xA9" "e"));
        }
    } else if (a->kbd_target == 3) {
        /* In-book search: keep the trimmed query and show the results panel. */
        char q[48];
        snprintf(q, sizeof(q), "%s", a->kbd_buf);
        char *s = q;
        while (*s == ' ')
            s++;
        size_t len = strlen(s);
        while (len > 0 && s[len - 1] == ' ')
            s[--len] = '\0';
        snprintf(a->rd_search, sizeof(a->rd_search), "%s", s);
        a->rd_menu = RDM_SEARCH;
        a->rd_menu_scroll = 0;
        a->rd_menu_sel = s[0] ? 1 : 0; /* first result when there is one */
        if (s[0]) {
            char msg[96];
            snprintf(msg, sizeof(msg), "search:%s", s);
            queue_action(a, msg);
        }
    } else if (a->kbd_target == 4) {
        /* Dictionary: look up the typed word in the language of the text. */
        char w[32];
        rd_word_norm(a->kbd_buf, w, sizeof(w));
        if (w[0]) {
            a->rd_menu_back = RDM_DICT;
            rd_dict_open(a, w, NULL); /* language of the text on screen */
            rd_screen_open(a, RDM_DICT_WORD);
        }
    } else if (a->kbd_target == 5) {
        /* Notes app: content of the new note, created with the title typed before. */
        char note[APP_NOTE_LEN];
        snprintf(note, sizeof(note), "%s", a->kbd_buf);
        trim_spaces(note);
        if (!note[0] && !a->note_new_title[0]) {
            toast(a, T(a, "Note vide"));
        } else if (a->app_notes_n >= APP_NOTES_MAX) {
            toast(a, T(a, "Bloc-notes plein"));
        } else {
            for (int i = a->app_notes_n; i > 0; i--) {
                snprintf(a->app_notes[i], sizeof(a->app_notes[0]), "%s", a->app_notes[i - 1]);
                snprintf(a->app_note_titles[i], sizeof(a->app_note_titles[0]), "%s", a->app_note_titles[i - 1]);
            }
            snprintf(a->app_notes[0], sizeof(a->app_notes[0]), "%s", note);
            a->app_note_titles[0][0] = '\0';
            notes_set_title(a, 0, a->note_new_title);
            a->note_new_title[0] = '\0';
            a->app_notes_n++;
            a->app_notes_sel = 1;
            a->app_notes_view = 0;
            a->open_scroll = 0;
            rd_store_save(a);
            queue_action(a, "notes:save");
            toast(a, T(a, "Note enregistrée"));
        }
        a->kbd = 0;
        return;
    } else if (a->kbd_target == 12) {
        note_kbd_commit(a);
        if (a->kbd_target == 5)
            return; /* keyboard stays open for the content of the new note */
        a->kbd = 0;
        return;
    } else if (a->kbd_target == 14) {
        event_kbd_commit(a);
        a->kbd = 0;
        return;
    } else if (a->kbd_target == 15) {
        task_kbd_commit(a);
        a->kbd = 0;
        return;
    } else if (a->kbd_target == 6) {
        /* Wikipedia search from the reader: summary of the typed word. */
        char w[32];
        rd_word_norm(a->kbd_buf, w, sizeof(w));
        if (w[0])
            rd_wiki_open(a, w, NULL, RDM_DICT);
        a->kbd = 0;
        return;
    } else if (a->kbd_target == 7) {
        /* Weather city: trim the typed name, show every matching city with its
         * department or region, then let the user pick the right one. */
        char city[sizeof(a->kbd_buf)];
        snprintf(city, sizeof(city), "%s", a->kbd_buf);
        char *s = city;
        while (*s == ' ')
            s++;
        if (s != city)
            memmove(city, s, strlen(s) + 1);
        size_t cl = strlen(city);
        while (cl > 0 && city[cl - 1] == ' ')
            city[--cl] = '\0';
        a->kbd = 0;
        if (!city[0]) {
            toast(a, T(a, "Ville vide"));
            return;
        }
        snprintf(a->wx_query, sizeof(a->wx_query), "%s", city);
        int found = wx_search_cities(a, city);
        if (found < 0) {
            toast(a, T(a, found == -2 ? "Hors ligne : activez le Wi-Fi" : "Connexion impossible"));
            return;
        }
        if (found == 0) {
            toast(a, T(a, "Ville introuvable"));
            return;
        }
        if (a->setup)
            a->wx_pick_ctx = 2;
        else if (a->open == OPEN_WEATHER)
            a->wx_pick_ctx = 0;
        else if (a->tab == TAB_SETTINGS && a->set_cat == CAT_GENERAL)
            a->wx_pick_ctx = 1;
        else
            a->wx_pick_ctx = 3;
        if (a->wx_pick_ctx == 3)
            a->wx_back_sel = a->sel;
        a->toast[0] = '\0';
        a->picker = 6;
        a->sel = 0;
        a->scroll = 0;
        return;
    } else if (a->kbd_target == 8) {
        browser_submit(a, a->kbd_buf);
        a->kbd = 0;
        return;
    } else if (a->kbd_target == 9) {
        dict_app_lookup(a, a->kbd_buf);
        a->kbd = 0;
        return;
    } else if (a->kbd_target == 10) {
        translate_app_run(a, a->kbd_buf);
        a->tr_focus = 2;
        a->kbd = 0;
        return;
    } else if (a->kbd_target == 11) {
        wiki_app_search(a, a->kbd_buf);
        a->kbd = 0;
        return;
    } else if (a->kbd_target == 16) {
        zl_do_search(a, a->kbd_buf);
        a->kbd = 0;
        return;
    } else if (a->kbd_target >= 17 && a->kbd_target <= 19) {
        char *dst = a->kbd_target == 17 ? a->zl_email : a->kbd_target == 18 ? a->zl_pass : a->zl_cookie;
        size_t dn = a->kbd_target == 17 ? sizeof(a->zl_email) : a->kbd_target == 18 ? sizeof(a->zl_pass) : sizeof(a->zl_cookie);
        snprintf(dst, dn, "%s", a->kbd_buf);
        if (a->kbd_target == 17 || a->kbd_target == 18)
            rd_store_save(a); /* online-library login saved on the device only */
        a->kbd = 0;
        return;
    } else if (a->kbd_target == 20) {
        /* Rename a book: only the display title changes, the file is not touched. */
        int bi = a->rename_book;
        char title[96];
        snprintf(title, sizeof(title), "%s", a->kbd_buf);
        char *s = title;
        while (*s == ' ')
            s++;
        if (s != title)
            memmove(title, s, strlen(s) + 1);
        size_t len = strlen(title);
        while (len > 0 && title[len - 1] == ' ')
            title[--len] = '\0';
        if (bi >= 0 && bi < a->m.nbooks) {
            if (!title[0]) {
                toast(a, T(a, "Titre vide"));
            } else {
                snprintf(a->books[bi].title, sizeof(a->books[bi].title), "%s", title);
                if (a->rd_book_idx == bi)
                    snprintf(a->open_title, sizeof(a->open_title), "%s", title);
                mstat_sync_top(a);
                rebuild_order(a);
                rd_store_save(a);
                toast(a, T(a, "Livre renomm\xC3\xA9"));
                if (a->tab == TAB_BOOKS && a->sub == SUB_NONE)
                    library_clamp(a);
            }
        }
    } else if (a->kbd_target == 21) {
        /* Author of a book: only the display name changes, the file is not touched. */
        int bi = a->rename_book;
        char author[64];
        snprintf(author, sizeof(author), "%s", a->kbd_buf);
        trim_spaces(author);
        if (bi >= 0 && bi < a->m.nbooks) {
            if (!author[0]) {
                toast(a, T(a, "Auteur vide"));
            } else {
                snprintf(a->books[bi].author, sizeof(a->books[bi].author), "%s", author);
                rebuild_order(a);
                rd_store_save(a);
                toast(a, T(a, "Auteur modifi\xC3\xA9"));
                if (a->tab == TAB_BOOKS && a->sub == SUB_NONE)
                    library_clamp(a);
            }
        }
    } else if (a->kbd_target == 22) {
        /* Mes livres search: trim the query, then show the matching books. */
        char q[48];
        snprintf(q, sizeof(q), "%s", a->kbd_buf);
        trim_spaces(q);
        snprintf(a->lib_query, sizeof(a->lib_query), "%s", q);
        a->sel = 1; /* first result under the search bar */
        a->scroll = 0;
        if (a->tab == TAB_BOOKS && a->sub == SUB_NONE)
            library_clamp(a);
    } else {
        /* Folder name: create a new folder, or rename the one being edited. The
         * books are chosen later from the folder options menu. */
        char name[40];
        snprintf(name, sizeof(name), "%s", a->kbd_buf);
        char *s = name;
        while (*s == ' ')
            s++;
        if (s != name)
            memmove(name, s, strlen(s) + 1);
        size_t len = strlen(name);
        while (len > 0 && name[len - 1] == ' ')
            name[--len] = '\0';
        int target = a->folder_target;
        a->folder_target = -1;
        char msg[ACTION_LEN];
        if (!name[0]) {
            toast(a, T(a, "Nom vide"));
        } else if (target >= 0 && target < a->n_folders) {
            int dup = folder_find(a, name);
            if (dup >= 0 && dup != target) {
                toast(a, T(a, "Ce dossier existe d\xC3\xA9" "j\xC3\xA0"));
            } else {
                snprintf(a->folders[target], sizeof(a->folders[target]), "%s", name);
                folders_resort(a);
                rd_store_save(a); /* folder names are saved in the store */
                snprintf(msg, sizeof(msg), "folder-rename:%s", name);
                queue_action(a, msg);
                toast(a, T(a, "Dossier renomm\xC3\xA9"));
                int nfi = folder_find(a, name);
                if (a->sub == SUB_NONE && a->tab == TAB_BOOKS) {
                    if (a->lib_folder < 0 && nfi >= 0)
                        a->sel = 1 + nfi;
                    library_clamp(a);
                }
            }
        } else {
            int fi = folder_add(a, name);
            if (fi == -2) {
                toast(a, T(a, "Ce dossier existe d\xC3\xA9" "j\xC3\xA0"));
            } else if (fi < 0) {
                toast(a, T(a, "Trop de dossiers"));
            } else {
                rd_store_save(a); /* folder names are saved in the store */
                snprintf(msg, sizeof(msg), "folder-add:%s", name);
                queue_action(a, msg);
                toast(a, T(a, "Dossier cr\xC3\xA9" "\xC3\xA9"));
                if (a->sub == SUB_NONE && a->tab == TAB_BOOKS) {
                    a->lib_folder = -1; /* back to the library list, on the new folder */
                    a->sel = 1 + fi;
                    a->scroll = 0;
                    library_clamp(a);
                }
            }
        }
    }
    a->rename_book = -1;
    a->kbd = 0;
    if (a->setup && a->kbd_target == 0)
        setup_enter(a, a->setup_step + 1); /* name saved: next setup step */
}

static void kbd_put(App *a, const char *kch)
{
    if (strlen(a->kbd_buf) + strlen(kch) < sizeof(a->kbd_buf))
        strcat(a->kbd_buf, kch);
}

/* Row 4 of the keyboard has 5 wide keys (Maj, 123, Espace, Effacer, OK) laid
 * out on the same 20..580 grid as the 10 keys of rows 0..3 (x = 20 + c * 56,
 * 52 px wide). Up and Down use these real widths so the cursor lands on the
 * wide key that is really above or below the current key. */
static const int KBD_WIDE_X[5] = {20, 114, 208, 384, 496};
static const int KBD_WIDE_W[5] = {94, 94, 176, 112, 84};

/* Wide key of row 4 under a column of rows 0..3 (largest overlap). */
static int kbd_wide_col(int col)
{
    int lx = 20 + col * 56 + 2, lw = 52;
    int best = 0, bestov = -1, bestd = 1000000;
    for (int i = 0; i < 5; i++) {
        int wx = KBD_WIDE_X[i] + 2, ww = KBD_WIDE_W[i] - 4;
        int lo = lx > wx ? lx : wx;
        int hi = lx + lw < wx + ww ? lx + lw : wx + ww;
        int ov = hi - lo;
        if (ov < 0)
            ov = 0;
        int d = (lx + lw / 2) - (wx + ww / 2);
        if (d < 0)
            d = -d;
        if (ov > bestov || (ov == bestov && d < bestd)) {
            bestov = ov;
            bestd = d;
            best = i;
        }
    }
    return best;
}

/* Column of rows 0..3 above a wide key of row 4: the closest letter key that
 * sits over that wide key (Maj -> 1st, 123 -> 3rd, Espace -> 5th, Effacer ->
 * 8th, OK -> last). */
static int kbd_letter_col(int wide)
{
    int wx = KBD_WIDE_X[wide] + 2, ww = KBD_WIDE_W[wide] - 4;
    int wc = wx + ww / 2;
    int best = 0, bestd = 1000000;
    for (int c = 0; c < 10; c++) {
        int cx = 20 + c * 56 + 2 + 26;
        if (cx < wx || cx >= wx + ww)
            continue;
        int d = cx - wc;
        if (d < 0)
            d = -d;
        if (d < bestd) {
            bestd = d;
            best = c;
        }
    }
    return best;
}

static void key_kbd(App *a, Key k)
{
    int row = a->kbd_row;
    int cols = row < 4 ? 10 : 5;
    if (k == KEY_UP) {
        if (row > 0) {
            if (row == 4)
                a->kbd_col = kbd_letter_col(a->kbd_col);
            row--;
        }
    } else if (k == KEY_DOWN) {
        if (row < KBD_ROWS - 1) {
            if (row == 3)
                a->kbd_col = kbd_wide_col(a->kbd_col);
            row++;
        }
    } else if (k == KEY_LEFT) {
        a->kbd_col = (a->kbd_col + cols - 1) % cols;
    } else if (k == KEY_RIGHT) {
        a->kbd_col = (a->kbd_col + 1) % cols;
    } else if (k == KEY_KEYBOARD) {
        /* Same as the page key of row 4: next keyboard page. */
        a->kbd_page = (a->kbd_page + 1) % KBD_PAGE_COUNT;
        return;
    } else if (k == KEY_KEYBOARD_HOLD) {
        a->kbd = 0; /* keyboard button held: close the keyboard */
        if (a->kbd_target == 2)
            a->folder_target = -1; /* folder rename cancelled */
        if (a->kbd_target == 20 || a->kbd_target == 21)
            a->rename_book = -1; /* book rename cancelled */
        return;
    } else if (k == KEY_BACK) {
        a->kbd = 0;
        if (a->kbd_target == 2)
            a->folder_target = -1; /* folder rename cancelled */
        if (a->kbd_target == 20 || a->kbd_target == 21)
            a->rename_book = -1; /* book rename cancelled */
        return;
    } else if (k == KEY_SELECT) {
        if (row == 0) {
            kbd_put(a, KBD_DIGITS[a->kbd_col]);
        } else if (row <= 3) {
            char up[4];
            kbd_put(a, kbd_key_char(a, row, a->kbd_col, up));
        } else {
            switch (a->kbd_col) {
            case 0:
                a->kbd_shift = !a->kbd_shift;
                break;
            case 1:
                a->kbd_page = (a->kbd_page + 1) % KBD_PAGE_COUNT;
                break;
            case 2:
                kbd_put(a, " ");
                break;
            case 3: {
                size_t len = strlen(a->kbd_buf);
                if (len > 0) {
                    len--;
                    while (len > 0 && ((unsigned char)a->kbd_buf[len] & 0xC0) == 0x80)
                        len--;
                    a->kbd_buf[len] = '\0';
                }
                break;
            }
            default:
                kbd_commit(a);
                break;
            }
        }
        return;
    } else {
        return;
    }
    cols = row < 4 ? 10 : 5;
    if (a->kbd_col >= cols)
        a->kbd_col = cols - 1;
    a->kbd_row = row;
}

/* ---- pickers: country, city, language and option lists ---- */

/* Visible rows of a settings category (5 when a panel is shown under the rows). */
static int cat_vis(int cat)
{
    if (cat == CAT_TEXT || cat == CAT_STORAGE)
        return 5;
    return SET_VIS;
}

/* Visible rows of the settings category list: fill the space under the heading. */
static int cats_vis(void)
{
    int v = CONTENT_H / 78;
    return v < 1 ? 1 : v;
}

static int picker_count(const App *a)
{
    switch (a->picker) {
    case 1:
        return COUNTRY_COUNT;
    case 2:
        return CITY_COUNT + 1; /* "Autre ville…" first */
    case 3:
        return LANG_COUNT;
    case 4:
        if (a->set_cat < 0 || a->set_cat >= SET_CAT_COUNT)
            return 0;
        if (a->picker_row < 0 || a->picker_row >= SET_CATS[a->set_cat].count)
            return 0;
        return SET_CATS[a->set_cat].items[a->picker_row].nopts;
    case 5: /* Mes livres menu: Forme, Tri or Filtre */
        if (a->picker_row == BC_LAYOUT || a->picker_row == BC_SORT || a->picker_row == BC_FILTER)
            return bc_option_count(a->picker_row);
        return 0;
    case 6: /* city matches of a typed city name */
        return a->wx_places_n;
    default:
        return 0;
    }
}

static void picker_close(App *a)
{
    int p = a->picker;
    a->picker = 0;
    if (p == 6) {
        /* City matches cancelled: back where the search started. */
        if (a->wx_pick_ctx == 1 && a->set_cat >= 0 && a->set_cat < SET_CAT_COUNT) {
            a->sel = a->picker_row;
            a->scroll = 0;
            move_sel(&a->sel, &a->scroll, SET_CATS[a->set_cat].count, cat_vis(a->set_cat), 0);
        } else if (a->wx_pick_ctx == 2) {
            a->scroll = 0; /* back on the Lieu step of the setup */
        } else if (a->wx_pick_ctx == 3) {
            a->sel = a->wx_back_sel;
            home_ensure_visible(a, a->sel);
        }
        return;
    }
    if (p >= 1 && p <= 4 && a->set_cat >= 0 && a->set_cat < SET_CAT_COUNT) {
        int vis = cat_vis(a->set_cat);
        a->sel = a->picker_row;
        if (a->sel < 0 || a->sel >= SET_CATS[a->set_cat].count)
            a->sel = 0;
        a->scroll = 0;
        move_sel(&a->sel, &a->scroll, SET_CATS[a->set_cat].count, vis, 0);
    } else if (p == 5) {
        a->sel = a->picker_row; /* back on the Mes livres menu row */
        a->scroll = 0;
    }
}

static void key_picker(App *a, Key k)
{
    int count = picker_count(a);
    int vis = SET_VIS;
    if (k == KEY_UP) {
        move_sel(&a->sel, &a->scroll, count, vis, -1);
    } else if (k == KEY_DOWN) {
        move_sel(&a->sel, &a->scroll, count, vis, 1);
    } else if (k == KEY_SELECT && a->sel >= 0 && a->sel < count) {
        int p = a->picker;
        if (p == 1) {
            SV(a, CAT_GENERAL, G_COUNTRY) = (uint8_t)a->sel;
            setting_changed(a, CAT_GENERAL, G_COUNTRY);
            rd_store_save(a);
            toast(a, T(a, COUNTRIES[a->country].name));
        } else if (p == 2) {
            if (a->sel == 0) {
                /* "Autre ville…": type the real city name on the keyboard. */
                picker_close(a);
                kbd_open(a, 7);
                return;
            }
            int ci = a->sel - 1;
            SV(a, CAT_GENERAL, G_CITY) = (uint8_t)ci;
            setting_changed(a, CAT_GENERAL, G_CITY);
            rd_store_save(a);
            char msg[96];
            snprintf(msg, sizeof(msg), "location:%s", a->location);
            queue_action(a, msg);
            toast(a, T(a, a->location));
        } else if (p == 3) {
            SV(a, CAT_GENERAL, G_LANG) = (uint8_t)a->sel;
            setting_changed(a, CAT_GENERAL, G_LANG);
            rd_store_save(a);
        } else if (p == 4 && a->set_cat >= 0 && a->set_cat < SET_CAT_COUNT) {
            const SetItem *it = &SET_CATS[a->set_cat].items[a->picker_row];
            SV(a, a->set_cat, a->picker_row) = (uint8_t)a->sel;
            setting_changed(a, a->set_cat, a->picker_row);
            rd_store_save(a);
            if (it->opts && a->sel < it->nopts)
                toast(a, T(a, it->opts[a->sel]));
        } else if (p == 5 && (a->picker_row == BC_LAYOUT || a->picker_row == BC_SORT || a->picker_row == BC_FILTER)) {
            int row = bc_setting_row(a->picker_row);
            if (a->picker_row == BC_SORT) {
                library_set_sort(a, a->sel);
            } else {
                SV(a, CAT_LIBRARY, row) = (uint8_t)a->sel;
                rd_store_save(a);
            }
            toast(a, T(a, bc_options(a->picker_row)[a->sel]));
        } else if (p == 6) {
            wx_pick_place(a, a->sel);
            return;
        }
        picker_close(a);
    } else if (k == KEY_BACK) {
        picker_close(a);
    }
}

/* ---- reader: sample chapters, page turns and annotations ---- */

#define RD_CHAPTERS 3
#define RD_TOPBAR_H 34          /* compact reader top bar: 32 px of content, 2 px ink line */
/* French sample book: three chapters, each long enough for several pages, so
 * the chapter dots on the progress bar mark chapters and never every page. */
static const char *CHAPTER_TEXT[RD_CHAPTERS] = {
    "Le soir tombait doucement sur la ville. Dans la chambre, une lampe éclairait un livre ouvert sur la table. Chaque page semblait garder la chaleur de la journée qui venait de finir.\n\n"
    "Il aimait ce moment où le temps ralentit. Loin du bruit, il lisait quelques lignes, puis levait les yeux vers la fenêtre. La nuit descendait sur les toits, calme et régulière.\n\n"
    "Un mot attira son attention. Il relut la phrase deux fois, comme on écoute une musique. Le sens du texte lui parut alors plus clair, et il tourna la page avec précaution, heureux de continuer.\n\n"
    "Dehors, la rue s'était vidée peu à peu. On entendait seulement le pas d'un passant pressé et le clic lointain d'une porte que l'on refermait. En face, deux fenêtres s'allumèrent, puis une troisième, comme des réponses à sa lampe.\n\n"
    "Il se souvint des livres de son enfance, ceux qu'il lisait sous les couvertures à la lueur d'une torche. Les mêmes phrases simples, les mêmes histoires, et déjà cette impression d'être ailleurs. Le temps passait plus vite dès qu'il ouvrait un roman.\n\n"
    "Sa main reposa sur la tranche du livre. Le papier était doux, un peu usé aux coins. Sur la page de garde, une main inconnue avait écrit une date, quinze ans plus tôt. Qui avait lu ces lignes avant lui ? Qu'en avait-il retenu ?\n\n"
    "Cette pensée le fit sourire. Lire, c'était partager un silence avec des inconnus. Chaque lecteur apportait sa propre lumière, et le texte, lui, restait le même, patient, prêt à se laisser découvrir encore.\n\n"
    "La lampe grésilla doucement. Il rapprocha le livre de son visage, suivant les lignes du bout des doigts pour ne pas perdre sa place. Une horloge sonna quelque part dans la maison : dix heures, peut-être onze.\n\n"
    "Il se leva, ouvrit la fenêtre. L'air frais entra dans la chambre et fit frémir les rideaux. En bas, la ville respirait lentement, avec ses lumières rares et ses toits mouillés. Il resta un moment à écouter le silence.\n\n"
    "Puis il revint à sa chaise. Il nota une phrase dans un petit carnet posé près de la lampe, referma le livre en marquant la page d'un signe discret et éteignit la lumière. Demain, il reprendrait sa lecture exactement là où il l'avait laissée.",
    "Le matin suivant, la mer était grise et lisse. Sur la plage, personne ne marchait encore. Il ouvrit son livre et respira l'air salé.\n\n"
    "Les mots défilaient sous ses yeux avec une étrange douceur. Il pensa à toutes les histoires que ces pages avaient déjà portées, et à celles qui restaient à découvrir.\n\n"
    "Le vent se leva, apportant l'odeur du large. Il ferma le livre un instant, regarda l'horizon, puis reprit sa lecture. Le temps passait sans qu'il le remarque. Chaque page était une petite porte ouverte sur un autre lieu.\n\n"
    "Au loin, quelques barques se balançaient près du port. Leurs voiles pâles ressemblaient à des ailes posées sur l'eau. Un vieux pêcheur rangeait ses filets en sifflant, indifférent au froid.\n\n"
    "Il marcha jusqu'à la jetée. Les planches craquaient sous ses pas. Il s'assit au bord, les jambes dans le vide, et laissa le livre ouvert sur ses genoux. Une mouette tournoyait au-dessus de lui, curieuse.\n\n"
    "La mer lui rappelait un voyage ancien, une traversée de nuit vers une île dont il avait oublié le nom. Sur le pont, il lisait déjà, bercé par le roulis. Les phrases prenaient alors le rythme des vagues.\n\n"
    "Il chercha dans le livre une phrase qui dirait cela : la mer, le matin, et le silence. Il la trouva presque par hasard, au milieu d'un paragraphe, et la relut plusieurs fois. Elle disait simplement que l'eau garde la mémoire du ciel.\n\n"
    "Le soleil montait derrière les nuages. La plage reprenait des couleurs : le sable plus clair, les galets plus nets, l'écume plus blanche. Il sortit son carnet et recopia la phrase, en ajoutant la date et le lieu.\n\n"
    "Quelques enfants arrivèrent en courant, poursuivis par un chien. Leurs cris firent fuir les mouettes. Il sourit, referma son livre et resta encore un moment face à l'horizon. La journée promettait d'être belle.\n\n"
    "Quand il reprit le chemin de la maison, le vent tourna les premières pages du livre. Il les retint d'une main, sans se presser. Il avait tout son temps : le chapitre l'attendait, patient, et la mer continuait de respirer derrière lui.\n\n"
    "Dans l'escalier, il croisa une voisine qui portait un panier de légumes. Elle lui demanda si le livre était bon. Il répondit que oui, et qu'il y avait dans ces pages quelque chose de la mer elle-même. Elle rit, puis monta chez elle.",
    "Le soir revint, et avec lui le silence. La lampe éclairait de nouveau la table et le fauteuil. Il s'installa, ouvrit le livre à la dernière page lue et sourit.\n\n"
    "Il restait peu de chapitres, mais assez pour une belle soirée. Les phrases défilaient, simples et justes. De temps en temps, il s'arrêtait pour noter une idée sur un carnet.\n\n"
    "Quand il referma le livre, la nuit était bien avancée. Il éteignit la lampe, et le silence de la maison l'enveloppa comme une couverture.\n\n"
    "Dehors, il pleuvait à peine. Les gouttes tapaient doucement aux vitres, avec un bruit régulier qui ressemblait à celui d'une horloge. Il resta dans le fauteuil, les yeux fermés, à repenser aux dernières pages.\n\n"
    "Sur les étagères, les autres livres attendaient leur tour. Certains étaient neufs, d'autres cornés, d'autres encore annotés d'une écriture fine. Chacun gardait le souvenir d'une soirée, d'un voyage, d'une saison.\n\n"
    "Il ouvrit son carnet et relut les phrases notées au fil des jours. Mises bout à bout, elles racontaient une autre histoire, plus courte, plus secrète : celle de sa propre lecture.\n\n"
    "Une pensée lui vint : les livres ne finissent jamais vraiment. On les referme, on les range, puis un soir on les rouvre, et une phrase oubliée reprend tout son sens. Le temps a passé, et pourtant rien n'a bougé.\n\n"
    "Il se leva pour ranger le livre sur l'étagère, à côté de ceux qu'il aimait le plus. Ses doigts s'attardèrent sur la couverture usée. Il promit de revenir bientôt vers ce chapitre, comme on revient vers un ami.\n\n"
    "La pluie s'arrêta. Un mince rayon de lune traversa les nuages et dessina un rectangle pâle sur le parquet. Il éteignit la dernière lampe du salon et monta se coucher, l'esprit calme.\n\n"
    "Dans la chambre, avant de dormir, il ouvrit un dernier livre, juste pour quelques lignes. Ses yeux se fermèrent au milieu d'une phrase. Le livre glissa doucement sur les draps, et la nuit continua son histoire.\n\n"
    "Demain, il choisirait un nouveau roman. Il y aurait d'autres pages, d'autres personnages, d'autres matins. Mais ce soir, il gardait encore en lui la voix du livre qu'il venait de terminer, et cela suffisait à son bonheur.",
};

/* English sample book ("Pride and Prejudice" in the library): original text. */
static const char *CHAPTER_TEXT_EN[RD_CHAPTERS] = {
    "The evening was falling softly over the town. In the room, a lamp lit an open book on the table. Every page seemed to keep the warmth of the day that had just ended.\n\n"
    "He loved this moment when time slows down. Far from the noise, he read a few lines, then looked up at the window. Night was settling on the roofs, calm and steady.\n\n"
    "One word caught his attention. He read the sentence twice, as one listens to music. The meaning of the text became clearer, and he turned the page carefully, happy to go on.\n\n"
    "Outside, the street had slowly become empty. Only the steps of a late walker and the distant click of a closing door could be heard. Across the way, two windows lit up, then a third, like answers to his lamp.\n\n"
    "He remembered the books of his childhood, read under the blankets by the light of a torch. The same simple sentences, the same stories, and already this feeling of being elsewhere. Time went faster as soon as he opened a novel.\n\n"
    "His hand rested on the edge of the book. The paper was soft, a little worn at the corners. On the first page, an unknown hand had written a date, fifteen years before. Who had read these lines before him? What had they kept of them?\n\n"
    "The thought made him smile. Reading was sharing a silence with strangers. Every reader brought their own light, and the text stayed the same, patient, ready to be discovered again.\n\n"
    "The lamp hissed gently. He brought the book closer to his face, following the lines with his fingertips so as not to lose his place. A clock struck somewhere in the house: ten, perhaps eleven.\n\n"
    "He stood up and opened the window. Fresh air came into the room and made the curtains move. Below, the town breathed slowly, with its few lights and its wet roofs. He stayed a moment listening to the silence.\n\n"
    "Then he went back to his chair. He wrote a sentence in a small notebook near the lamp, closed the book with a careful mark on the page and turned off the light. Tomorrow he would resume his reading exactly where he had left it.",
    "The next morning the sea was grey and smooth. On the beach, nobody was walking yet. He opened his book and breathed the salty air.\n\n"
    "The words passed before his eyes with a strange gentleness. He thought of all the stories these pages had already carried, and of those still to be discovered.\n\n"
    "The wind rose, bringing the smell of the open sea. He closed the book for a moment, looked at the horizon, then went back to his reading. Time passed without his noticing. Every page was a small door open to another place.\n\n"
    "In the distance, a few boats rocked near the harbour. Their pale sails looked like wings resting on the water. An old fisherman was folding his nets and whistling, indifferent to the cold.\n\n"
    "He walked to the pier. The planks creaked under his steps. He sat at the edge, his legs hanging over the water, and left the book open on his knees. A seagull circled above him, curious.\n\n"
    "The sea reminded him of an old journey, a night crossing to an island whose name he had forgotten. On deck he was already reading, rocked by the swell. The sentences took on the rhythm of the waves.\n\n"
    "He looked in the book for a sentence that would say this: the sea, the morning, and the silence. He found it almost by chance, in the middle of a paragraph, and read it several times. It simply said that water keeps the memory of the sky.\n\n"
    "The sun rose behind the clouds. The beach took on colour again: lighter sand, sharper stones, whiter foam. He took out his notebook and copied the sentence, adding the date and the place.\n\n"
    "A few children came running, chased by a dog. Their cries made the seagulls fly away. He smiled, closed his book and stayed a moment longer facing the horizon. The day promised to be beautiful.\n\n"
    "When he walked back home, the wind turned the first pages of the book. He held them with one hand, without hurrying. He had all the time in the world: the chapter was waiting, patient, and the sea kept breathing behind him.",
    "Evening came again, and with it the silence. The lamp lit the table and the armchair once more. He sat down, opened the book at the last page he had read and smiled.\n\n"
    "Only a few chapters were left, but enough for a fine evening. The sentences passed, simple and true. From time to time he stopped to write an idea in a notebook.\n\n"
    "When he closed the book, the night was well advanced. He turned off the lamp, and the silence of the house wrapped around him like a blanket.\n\n"
    "Outside, it was barely raining. Drops tapped softly on the windows, with a steady sound like a clock. He stayed in the armchair, eyes closed, thinking about the last pages.\n\n"
    "On the shelves, the other books waited their turn. Some were new, others dog-eared, others annotated in a fine hand. Each kept the memory of an evening, a journey, a season.\n\n"
    "He opened his notebook and read again the sentences noted over the days. Put end to end, they told another story, shorter and more secret: the story of his own reading.\n\n"
    "A thought came to him: books never really end. You close them, put them away, then one evening you open them again, and a forgotten sentence makes sense once more. Time has passed, and yet nothing has moved.\n\n"
    "He stood up to put the book on the shelf, next to those he loved most. His fingers lingered on the worn cover. He promised to come back soon to this chapter, as one returns to a friend.\n\n"
    "The rain stopped. A thin ray of moonlight crossed the clouds and drew a pale rectangle on the floor. He turned off the last lamp in the room and went up to bed, his mind calm.\n\n"
    "In his room, before sleeping, he opened one last book, just for a few lines. His eyes closed in the middle of a sentence. The book slipped gently onto the sheets, and the night went on with its story.",
};

/* 1 when the open book is the English sample book. */
static int rd_book_english(const App *a)
{
    return a->rd_book_idx >= 0 && a->rd_book_idx < a->m.nbooks && a->books[a->rd_book_idx].english;
}

/* Cache key of the translated chapters: 0/1 for the sample texts, 2 + book
 * index for a real EPUB/TXT book of the library. */
static int rd_xl_kind(const App *a)
{
    if (a->rd_book_idx >= 0 && a->rd_book_idx < a->m.nbooks && a->books[a->rd_book_idx].downloaded)
        return 2 + a->rd_book_idx;
    return rd_book_english(a) ? 1 : 0;
}

/* Languages offered by the online translator. Names are native labels shown as-is. */
static const RdLang RD_LANGS[RD_LANG_COUNT] = {
    {"fr", "Français"}, {"en", "English"}, {"es", "Español"}, {"de", "Deutsch"},
    {"it", "Italiano"}, {"pt", "Português"}, {"nl", "Nederlands"}, {"pl", "Polski"},
    {"ru", "Русский"}, {"zh-CN", "中文"}, {"ja", "日本語"}, {"ar", "العربية"},
};

static int rd_lang_index(const char *code)
{
    for (int i = 0; i < RD_LANG_COUNT; i++)
        if (!strcmp(RD_LANGS[i].code, code))
            return i;
    return 0;
}

static const char *rd_lang_label(const char *code)
{
    return RD_LANGS[rd_lang_index(code)].name;
}

/* Language of the book as printed: 0 = French sample, 1 = English sample. */
static int rd_base_lang(const App *a)
{
    return rd_book_english(a) ? 1 : 0;
}

/* Online features need Wi-Fi on and airplane mode off, both in the app setting
 * and in the radio state reported by the platform. */
static int rd_online(const App *a)
{
    return a->wifi && !a->airplane && a->m.wifi && !a->m.airplane;
}

/* Common words skipped when words or X-Ray entries are picked from the text. */
static const char *const RD_STOP[] = {
    "les", "des", "une", "dans", "pour", "que", "qui", "sur", "par", "avec", "plus", "mais",
    "comme", "tout", "tous", "toute", "toutes", "cette", "ces", "son", "ses", "leur", "leurs",
    "nous", "vous", "elle", "elles", "ils", "était", "étaient", "avait", "avaient", "être",
    "avoir", "fait", "faire", "sans", "sous", "vers", "entre", "quand", "alors", "aussi",
    "encore", "très", "bien", "peu", "même", "mêmes", "autre", "autres", "deux", "trois",
    "chaque", "depuis", "devant", "derrière", "après", "avant", "pendant", "chez", "lui",
    "moi", "toi", "eux", "dont", "ici", "quelque", "quelques", "ainsi", "pourtant", "donc",
    "alors", "autour", "aurait", "furent", "alla", "allait", "venir", "venait", "puis", "encore",
    "the", "and", "that", "with", "from", "this", "they", "were", "been", "have", "has",
    "had", "her", "his", "she", "him", "its", "their", "there", "then", "than", "them",
    "into", "over", "when", "what", "which", "who", "will", "would", "could", "should",
    "about", "after", "before", "again", "once", "only", "very", "some", "such", "more",
    "most", "other", "also", "just", "like", "well", "back", "down", "out", "off", "for",
    "not", "but", "was", "are", "all", "any", "can", "did", "how", "too", "our", "you",
    "your", "one", "little", "every", "seemed", "still", "where", "while", "through",
};

/* Length of the UTF-8 character at p and whether it belongs to a word. */
static int rd_tok_char(const unsigned char *p, int *adv)
{
    unsigned char c = p[0];
    if (c == 0xE2 && p[1] == 0x80 && (p[2] == 0x99 || p[2] == 0x98 || p[2] == 0x94 || p[2] == 0x93)) {
        *adv = 3; /* curly apostrophes and dashes separate words */
        return 0;
    }
    if (c < 0x80) {
        *adv = 1;
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    }
    if ((c & 0xE0) == 0xC0)
        *adv = 2;
    else if ((c & 0xF0) == 0xE0)
        *adv = 3;
    else if ((c & 0xF8) == 0xF0)
        *adv = 4;
    else
        *adv = 1;
    return 1;
}

/* Next word of the text (ASCII letters lowercased, accents kept): length or 0. */
static int rd_word_next(const char *text, int *pos, char *out, size_t outn)
{
    int i = *pos;
    if (!text || outn < 2)
        return 0;
    for (;;) {
        while (text[i]) {
            int adv;
            if (rd_tok_char((const unsigned char *)text + i, &adv))
                break;
            i += adv;
        }
        if (!text[i])
            break;
        int len = 0, alpha = 0, digit = 0;
        while (text[i]) {
            int adv;
            if (!rd_tok_char((const unsigned char *)text + i, &adv))
                break;
            unsigned char c = (unsigned char)text[i];
            if (len + adv <= 31) {
                if (adv == 1 && c >= 'A' && c <= 'Z')
                    out[len++] = (char)(c + 32);
                else
                    for (int k = 0; k < adv; k++)
                        out[len++] = text[i + k];
            }
            if (adv == 1 && c >= '0' && c <= '9')
                digit = 1;
            else
                alpha = 1;
            i += adv;
        }
        *pos = i;
        if (digit || !alpha || len < 2)
            continue;
        out[len] = '\0';
        return len;
    }
    *pos = i;
    return 0;
}

static int rd_is_stop(const char *w)
{
    for (int i = 0; i < (int)(sizeof(RD_STOP) / sizeof(RD_STOP[0])); i++)
        if (!strcmp(RD_STOP[i], w))
            return 1;
    return 0;
}

/* Distinct significant words of a text, in order of appearance. */
static int rd_collect_words(const char *text, char out[][32], int max, int minlen)
{
    int n = 0, pos = 0;
    char w[32];
    if (!text)
        return 0;
    while (n < max && rd_word_next(text, &pos, w, sizeof(w)) > 0) {
        if ((int)strlen(w) < minlen || rd_is_stop(w))
            continue;
        int dup = 0;
        for (int i = 0; i < n; i++)
            if (!strcmp(out[i], w)) {
                dup = 1;
                break;
            }
        if (dup)
            continue;
        snprintf(out[n], 32, "%s", w);
        n++;
    }
    return n;
}

static void rd_url_encode(const char *in, char *out, size_t outn)
{
    static const char hex[] = "0123456789ABCDEF";
    size_t o = 0;
    for (const unsigned char *p = (const unsigned char *)in; *p && o + 4 < outn; p++) {
        unsigned char c = *p;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
            c == '_' || c == '.' || c == '~') {
            out[o++] = (char)c;
        } else {
            out[o++] = '%';
            out[o++] = hex[c >> 4];
            out[o++] = hex[c & 15];
        }
    }
    out[o] = '\0';
}

/* Converts the numeric and named HTML entities returned by some translators. */
static void rd_html_unescape(const char *in, char *out, size_t outn)
{
    size_t o = 0;
    for (const char *p = in; *p && o + 5 < outn;) {
        if (*p == '&') {
            if (!strncmp(p, "&quot;", 6)) { out[o++] = '"'; p += 6; continue; }
            if (!strncmp(p, "&amp;", 5)) { out[o++] = '&'; p += 5; continue; }
            if (!strncmp(p, "&lt;", 4)) { out[o++] = '<'; p += 4; continue; }
            if (!strncmp(p, "&gt;", 4)) { out[o++] = '>'; p += 4; continue; }
            if (!strncmp(p, "&#39;", 5)) { out[o++] = '\''; p += 5; continue; }
            if (!strncmp(p, "&apos;", 6)) { out[o++] = '\''; p += 6; continue; }
            {
                /* Common named entities used by French and English web pages. */
                static const char *const NAMED[][2] = {
                    {"nbsp", " "}, {"eacute", "\xC3\xA9"}, {"egrave", "\xC3\xA8"}, {"ecirc", "\xC3\xAA"},
                    {"agrave", "\xC3\xA0"}, {"acirc", "\xC3\xA2"}, {"ccedil", "\xC3\xA7"}, {"ugrave", "\xC3\xB9"},
                    {"ucirc", "\xC3\xBB"}, {"icirc", "\xC3\xAE"}, {"ocirc", "\xC3\xB4"}, {"uuml", "\xC3\xBC"},
                    {"ouml", "\xC3\xB6"}, {"auml", "\xC3\xA4"}, {"euml", "\xC3\xAB"}, {"iuml", "\xC3\xAF"},
                    {"ntilde", "\xC3\xB1"}, {"rsquo", "\xE2\x80\x99"}, {"lsquo", "\xE2\x80\x98"},
                    {"ldquo", "\xE2\x80\x9C"}, {"rdquo", "\xE2\x80\x9D"}, {"laquo", "\xC2\xAB"},
                    {"raquo", "\xC2\xBB"}, {"mdash", "\xE2\x80\x94"}, {"ndash", "\xE2\x80\x93"},
                    {"hellip", "\xE2\x80\xA6"}, {"euro", "\xE2\x82\xAC"}, {"deg", "\xC2\xB0"},
                    {"middot", "\xC2\xB7"}, {"copy", "\xC2\xA9"}, {"reg", "\xC2\xAE"},
                    {"trade", "\xE2\x84\xA2"}, {"times", "\xC3\x97"}, {"divide", "\xC3\xB7"},
                    {"oelig", "\xC5\x93"}, {"OElig", "\xC5\x92"}, {"szlig", "\xC3\x9F"},
                };
                char en[16];
                int el = 0;
                const char *q = p + 1;
                while (*q && *q != ';' && el < 15 && ((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z') || (*q >= '0' && *q <= '9')))
                    en[el++] = *q++;
                if (*q == ';' && el > 0) {
                    en[el] = '\0';
                    for (size_t i = 0; i < sizeof(NAMED) / sizeof(NAMED[0]); i++) {
                        if (strcmp(en, NAMED[i][0]) != 0)
                            continue;
                        size_t vl = strlen(NAMED[i][1]);
                        if (o + vl + 2 >= outn)
                            break;
                        memcpy(out + o, NAMED[i][1], vl);
                        o += vl;
                        p = q + 1;
                        goto next_char;
                    }
                }
            }
            if (p[1] == '#') {
                unsigned cp = 0;
                const char *q = p + 2;
                if (*q == 'x' || *q == 'X') {
                    q++;
                    while ((*q >= '0' && *q <= '9') || (*q >= 'a' && *q <= 'f') || (*q >= 'A' && *q <= 'F')) {
                        int dv = *q <= '9' ? *q - '0' : (*q >= 'a' ? *q - 'a' + 10 : *q - 'A' + 10);
                        cp = cp * 16 + (unsigned)dv;
                        if (cp > 0x10FFFF)
                            cp = 0x10FFFF;
                        q++;
                    }
                } else {
                    while (*q >= '0' && *q <= '9') {
                        cp = cp * 10 + (unsigned)(*q - '0');
                        q++;
                    }
                }
                if (*q == ';' && cp > 0 && cp < 0x110000) {
                    if (cp < 0x80) {
                        out[o++] = (char)cp;
                    } else if (cp < 0x800) {
                        out[o++] = (char)(0xC0 | (cp >> 6));
                        out[o++] = (char)(0x80 | (cp & 0x3F));
                    } else if (cp < 0x10000) {
                        out[o++] = (char)(0xE0 | (cp >> 12));
                        out[o++] = (char)(0x80 | ((cp >> 6) & 0x3F));
                        out[o++] = (char)(0x80 | (cp & 0x3F));
                    } else {
                        out[o++] = (char)(0xF0 | (cp >> 18));
                        out[o++] = (char)(0x80 | ((cp >> 12) & 0x3F));
                        out[o++] = (char)(0x80 | ((cp >> 6) & 0x3F));
                        out[o++] = (char)(0x80 | (cp & 0x3F));
                    }
                    p = q + 1;
                    continue;
                }
            }
        }
        out[o++] = *p++;
    next_char:;
    }
    out[o] = '\0';
}

/* ---- minimal JSON reading for the translator and dictionary responses ---- */

/* Returns the opening quote of the string value of "key": in a JSON text. */
static const char *rd_json_str_at(const char *json, const char *key)
{
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    size_t pl = strlen(pat);
    const char *p = json;
    while ((p = strstr(p, pat)) != NULL) {
        const char *q = p + pl;
        while (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n')
            q++;
        if (*q == ':') {
            q++;
            while (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n')
                q++;
            if (*q == '"')
                return q;
        }
        p += pl;
    }
    return NULL;
}

/* Decodes the JSON string starting at the opening quote; returns 1 when non-empty. */
static int rd_json_decode(const char *q, char *out, size_t outn)
{
    size_t o = 0;
    if (outn > 0)
        out[0] = '\0';
    if (!q || *q != '"' || outn < 2)
        return 0;
    q++;
    while (*q && *q != '"') {
        unsigned char c = (unsigned char)*q++;
        if (c == '\\') {
            char e = *q++;
            if (e == 'n')
                c = '\n';
            else if (e == 't')
                c = '\t';
            else if (e == 'r')
                c = '\r';
            else if (e == 'b' || e == 'f')
                continue;
            else if (e == 'u') {
                unsigned cp = 0;
                for (int i = 0; i < 4 && *q; i++) {
                    char h = *q++;
                    cp <<= 4;
                    if (h >= '0' && h <= '9')
                        cp |= (unsigned)(h - '0');
                    else if (h >= 'a' && h <= 'f')
                        cp |= (unsigned)(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F')
                        cp |= (unsigned)(h - 'A' + 10);
                }
                if (cp >= 0xD800 && cp <= 0xDBFF && q[0] == '\\' && q[1] == 'u') {
                    q += 2;
                    unsigned lo = 0;
                    for (int i = 0; i < 4 && *q; i++) {
                        char h = *q++;
                        lo <<= 4;
                        if (h >= '0' && h <= '9')
                            lo |= (unsigned)(h - '0');
                        else if (h >= 'a' && h <= 'f')
                            lo |= (unsigned)(h - 'a' + 10);
                        else if (h >= 'A' && h <= 'F')
                            lo |= (unsigned)(h - 'A' + 10);
                    }
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                }
                if (cp == 0 || cp > 0x10FFFF)
                    continue;
                if (cp < 0x80) {
                    if (o + 2 >= outn)
                        break;
                    out[o++] = (char)cp;
                } else if (cp < 0x800) {
                    if (o + 3 >= outn)
                        break;
                    out[o++] = (char)(0xC0 | (cp >> 6));
                    out[o++] = (char)(0x80 | (cp & 0x3F));
                } else if (cp < 0x10000) {
                    if (o + 4 >= outn)
                        break;
                    out[o++] = (char)(0xE0 | (cp >> 12));
                    out[o++] = (char)(0x80 | ((cp >> 6) & 0x3F));
                    out[o++] = (char)(0x80 | (cp & 0x3F));
                } else {
                    if (o + 5 >= outn)
                        break;
                    out[o++] = (char)(0xF0 | (cp >> 18));
                    out[o++] = (char)(0x80 | ((cp >> 12) & 0x3F));
                    out[o++] = (char)(0x80 | ((cp >> 6) & 0x3F));
                    out[o++] = (char)(0x80 | (cp & 0x3F));
                }
                continue;
            } else {
                c = (unsigned char)e;
            }
        }
        if (o + 1 >= outn)
            break;
        out[o++] = (char)c;
    }
    out[o] = '\0';
    return o > 0;
}

static int rd_json_str(const char *json, const char *key, char *out, size_t outn)
{
    return rd_json_decode(rd_json_str_at(json, key), out, outn);
}

/* ---- online translator: Google Translate first, MyMemory as fallback ---- */

/* Network scratch buffers: one request runs at a time, on the UI thread. */
static char rd_http_buf[48000];
static char rd_enc_buf[14000];
static char rd_form_buf[16000];

/* Translates text with a real online translator. Returns 1 on success and sets
 * provider: 1 = Google Translate, 2 = MyMemory. */
/* One Google Translate request (<= 4000 bytes of text): appends the translated
 * sentences to out. Returns 1 and adds the copied length on success. */
static int rd_google_once(const char *text, const char *src, const char *tgt, char *out, size_t outn, size_t *olen)
{
    size_t tl = strlen(text);
    if (tl == 0 || tl * 3 + 32 >= sizeof(rd_enc_buf))
        return 0;
    rd_url_encode(text, rd_enc_buf, sizeof(rd_enc_buf));
    char url[256];
    snprintf(url, sizeof(url),
             "https://translate.googleapis.com/translate_a/single?client=at&sl=%s&tl=%s&dt=t&dj=1", src, tgt);
    snprintf(rd_form_buf, sizeof(rd_form_buf), "q=%s", rd_enc_buf);
    int r = app_http_post(url, rd_form_buf, rd_http_buf, sizeof(rd_http_buf));
    if (r < 0)
        return 0;
    const char *p = strstr(rd_http_buf, "\"sentences\"");
    size_t before = *olen;
    size_t o = *olen;
    while (p && (p = strstr(p, "\"trans\"")) != NULL) {
        const char *q = p + 7;
        while (*q == ' ' || *q == ':' || *q == '\t' || *q == '\r' || *q == '\n')
            q++;
        char part[1200];
        if (rd_json_decode(q, part, sizeof(part))) {
            size_t pl = strlen(part);
            if (o + pl + 1 < outn) {
                memcpy(out + o, part, pl);
                o += pl;
                out[o] = '\0';
            }
        }
        p = q;
    }
    *olen = o;
    return o > before;
}

/* Translates text with Google Translate, cutting long chapters into pieces at
 * line breaks (or spaces) of at most 3000 UTF-8 bytes. Returns 1 on success. */
static int rd_google_translate(const char *text, const char *src, const char *tgt, char *out, size_t outn)
{
    size_t tl = strlen(text), pos = 0, olen = 0;
    if (outn < 2)
        return 0;
    out[0] = '\0';
    while (pos < tl) {
        size_t end = tl;
        if (tl - pos > 3000) {
            end = pos + 3000;
            while (end > pos + 200 && ((unsigned char)text[end] & 0xC0) == 0x80)
                end--;
            size_t cut = end;
            while (cut > pos + 500 && text[cut] != '\n' && text[cut] != ' ')
                cut--;
            if (cut > pos + 500)
                end = cut + (text[cut] == '\n' ? 1 : 0);
        }
        char chunk[3600];
        size_t clen = end - pos;
        if (clen >= sizeof(chunk))
            clen = sizeof(chunk) - 1;
        memcpy(chunk, text + pos, clen);
        chunk[clen] = '\0';
        if (!rd_google_once(chunk, src, tgt, out, outn, &olen))
            return 0;
        pos += clen;
        /* The remainder of a long chapter still needs room in the output. */
        if (olen + 64 >= outn)
            break;
    }
    return olen > 0;
}

static int rd_net_translate(const char *text, const char *src, const char *tgt, char *out, size_t outn, int *provider)
{
    if (outn < 1)
        return 0;
    out[0] = '\0';
    size_t tl = strlen(text);
    /* Google Translate (web endpoint used by browser tools, no key). */
    if (tl > 0 && rd_google_translate(text, src, tgt, out, outn)) {
        *provider = 1;
        return 1;
    }
    out[0] = '\0';
    /* MyMemory: 500 bytes per request, cut at a space or a line break. */
    size_t pos = 0, o = 0;
    int any = 0;
    while (pos < tl) {
        size_t end = tl;
        if (tl - pos > 480) {
            end = pos + 480;
            while (end > pos + 200 && ((unsigned char)text[end] & 0xC0) == 0x80)
                end--; /* UTF-8 boundary */
            size_t cut = end;
            while (cut > pos + 200 && text[cut] != ' ' && text[cut] != '\n')
                cut--;
            if (cut > pos + 200)
                end = cut + 1;
        }
        size_t clen = end - pos;
        if (clen > 600)
            clen = 600;
        char chunk[640];
        memcpy(chunk, text + pos, clen);
        chunk[clen] = '\0';
        pos = end;
        char enc[1900];
        rd_url_encode(chunk, enc, sizeof(enc));
        char url[2300];
        snprintf(url, sizeof(url), "https://api.mymemory.translated.net/get?q=%s&langpair=%s%%7C%s", enc, src, tgt);
        int r = app_http_get(url, rd_http_buf, sizeof(rd_http_buf));
        char part[4096];
        if (r < 0 || !rd_json_str(rd_http_buf, "translatedText", part, sizeof(part)))
            return 0;
        if (!strncmp(part, "MYMEMORY WARNING", 16) || !strncmp(part, "PLEASE SELECT", 13))
            return 0;
        char clean[4096];
        rd_html_unescape(part, clean, sizeof(clean));
        size_t pl = strlen(clean);
        if (pl > 0 && o + pl + 2 < outn) {
            memcpy(out + o, clean, pl);
            o += pl;
            out[o] = '\0';
            any = 1;
        }
        if (clean[pl > 0 ? pl - 1 : 0] != '\n' && o + 1 < outn) {
            out[o++] = ' ';
            out[o] = '\0';
        }
    }
    while (o > 0 && out[o - 1] == ' ')
        out[--o] = '\0';
    if (any) {
        *provider = 2;
        return 1;
    }
    return 0;
}

static void rd_busy_begin(App *a, const char *msg)
{
    a->rd_busy = 1;
    snprintf(a->rd_busy_msg, sizeof(a->rd_busy_msg), "%s", msg);
    app_flush();
}

static void rd_busy_end(App *a)
{
    a->rd_busy = 0;
}

/* ---- translated chapters (memory + save file) and short-text memo ---- */

static RdXlate *rd_xl_find(const App *a, int kind, int ch, int lang)
{
    for (int i = 0; i < a->rd_xl_n; i++)
        if (a->rd_xl[i].kind == kind && a->rd_xl[i].ch == ch && a->rd_xl[i].lang == lang)
            return (RdXlate *)&a->rd_xl[i];
    return NULL;
}

static void rd_xl_store(App *a, int kind, int ch, int lang, int provider, const char *text)
{
    RdXlate *x = rd_xl_find(a, kind, ch, lang);
    if (!x) {
        if (a->rd_xl_n >= RD_XL_CACHE) {
            free(a->rd_xl[0].text);
            memmove(&a->rd_xl[0], &a->rd_xl[1], sizeof(a->rd_xl[0]) * (size_t)(a->rd_xl_n - 1));
            a->rd_xl_n--;
        }
        x = &a->rd_xl[a->rd_xl_n++];
        memset(x, 0, sizeof(*x));
        x->kind = kind;
        x->ch = ch;
        x->lang = lang;
    }
    x->provider = provider;
    free(x->text);
    size_t n = strlen(text);
    x->text = malloc(n + 1);
    if (x->text)
        memcpy(x->text, text, n + 1);
}

static const char *rd_tr_find(const App *a, const char *src, const char *tgt, const char *in)
{
    for (int i = 0; i < a->rd_tr_n; i++)
        if (!strcmp(a->rd_tr[i].src, src) && !strcmp(a->rd_tr[i].tgt, tgt) && a->rd_tr[i].in &&
            !strcmp(a->rd_tr[i].in, in))
            return a->rd_tr[i].out;
    return NULL;
}

static void rd_tr_add(App *a, const char *src, const char *tgt, const char *in, const char *out)
{
    int at = -1;
    for (int i = 0; i < a->rd_tr_n; i++)
        if (!strcmp(a->rd_tr[i].src, src) && !strcmp(a->rd_tr[i].tgt, tgt) && a->rd_tr[i].in &&
            !strcmp(a->rd_tr[i].in, in)) {
            at = i;
            break;
        }
    if (at < 0) {
        if (a->rd_tr_n >= RD_TR_CACHE) {
            free(a->rd_tr[0].in);
            free(a->rd_tr[0].out);
            memmove(&a->rd_tr[0], &a->rd_tr[1], sizeof(a->rd_tr[0]) * (size_t)(a->rd_tr_n - 1));
            a->rd_tr_n--;
        }
        at = a->rd_tr_n++;
        memset(&a->rd_tr[at], 0, sizeof(a->rd_tr[at]));
        snprintf(a->rd_tr[at].src, sizeof(a->rd_tr[at].src), "%s", src);
        snprintf(a->rd_tr[at].tgt, sizeof(a->rd_tr[at].tgt), "%s", tgt);
        size_t il = strlen(in);
        a->rd_tr[at].in = malloc(il + 1);
        if (a->rd_tr[at].in)
            memcpy(a->rd_tr[at].in, in, il + 1);
    } else {
        free(a->rd_tr[at].out);
        a->rd_tr[at].out = NULL;
    }
    size_t ol = strlen(out);
    a->rd_tr[at].out = malloc(ol + 1);
    if (a->rd_tr[at].out)
        memcpy(a->rd_tr[at].out, out, ol + 1);
}

/* Translates a short text (a definition or a word) through the memo cache. */
static int rd_translate_cached(App *a, const char *text, const char *src, const char *tgt, char *out, size_t outn)
{
    if (outn < 1)
        return 0;
    out[0] = '\0';
    if (!text || !text[0])
        return 0;
    if (!strcmp(src, tgt)) {
        rd_strlcpy(out, outn, text);
        return 1;
    }
    const char *hit = rd_tr_find(a, src, tgt, text);
    if (hit) {
        rd_strlcpy(out, outn, hit);
        return 1;
    }
    if (!rd_online(a) || strlen(text) > 3800)
        return 0;
    static char tmp[2048];
    int prov = 0;
    if (!rd_net_translate(text, src, tgt, tmp, sizeof(tmp), &prov))
        return 0;
    rd_tr_add(a, src, tgt, text, tmp);
    rd_strlcpy(out, outn, tmp);
    return 1;
}

/* Translation is shown when the mode is on and the target differs from the book. */
static int rd_xlate_active(const App *a)
{
    return SV(a, CAT_DICT, D_TRANSLATE) && a->rd_xlate_lang != rd_base_lang(a);
}

/* Fetches and saves the online translation of one chapter when it is missing. */
static void rd_xlate_ensure(App *a, int ch)
{
    if (!rd_xlate_active(a))
        return;
    int kind = rd_xl_kind(a);
    if (rd_xl_find(a, kind, ch, a->rd_xlate_lang)) {
        a->rd_xlate_err = 0;
        return;
    }
    if (!rd_online(a)) {
        a->rd_xlate_err = 1;
        snprintf(a->rd_net_msg, sizeof(a->rd_net_msg), "%s", "Hors ligne : activez le Wi-Fi");
        return;
    }
    const char *text = rd_original_text(a, ch);
    size_t tl = text ? strlen(text) : 0;
    if (tl == 0) {
        a->rd_xlate_err = 1;
        snprintf(a->rd_net_msg, sizeof(a->rd_net_msg), "%s", "Texte vide");
        return;
    }
    size_t cap = tl * 2 + 8192;
    if (cap < 8192)
        cap = 8192;
    if (cap > 260000)
        cap = 260000;
    char *out = malloc(cap);
    if (!out) {
        a->rd_xlate_err = 1;
        return;
    }
    out[0] = '\0';
    rd_busy_begin(a, T(a, "Traduction en cours…"));
    int prov = 0;
    const char *src = RD_LANGS[rd_base_lang(a)].code;
    const char *tgt = RD_LANGS[a->rd_xlate_lang].code;
    int ok = rd_net_translate(text, src, tgt, out, cap, &prov);
    rd_busy_end(a);
    if (ok && out[0]) {
        rd_xl_store(a, kind, ch, a->rd_xlate_lang, prov, out);
        a->rd_xlate_err = 0;
        a->rd_net_msg[0] = '\0';
        a->rd_pag_valid = 0; /* the translated text can paginate differently */
        rd_store_save(a);
    } else {
        a->rd_xlate_err = 1;
        snprintf(a->rd_net_msg, sizeof(a->rd_net_msg), "%s", "Connexion impossible");
    }
    free(out);
}

/* ---- save file: translations, dictionary, memo, vocabulary, position ---- */

typedef struct {
    char *p;
    size_t len, max;
} RdBuf;

static void rd_buf_raw(RdBuf *b, const char *s)
{
    size_t n = strlen(s);
    if (b->len + n + 1 >= b->max) {
        n = b->max > b->len + 1 ? b->max - b->len - 1 : 0;
        b->p[b->max - 1] = '\0';
    }
    if (n > 0)
        memcpy(b->p + b->len, s, n);
    b->len += n;
    b->p[b->len] = '\0';
}

static void rd_buf_ch(RdBuf *b, char c)
{
    char s[2] = {c, '\0'};
    rd_buf_raw(b, s);
}

/* Appends text with the store escapes: \\ \n \p (pipe). */
static void rd_buf_esc(RdBuf *b, const char *s)
{
    if (!s)
        return;
    for (const char *p = s; *p; p++) {
        if (*p == '\\')
            rd_buf_raw(b, "\\\\");
        else if (*p == '\n')
            rd_buf_raw(b, "\\n");
        else if (*p == '\r')
            continue;
        else if (*p == '|')
            rd_buf_raw(b, "\\p");
        else
            rd_buf_ch(b, *p);
    }
}

static void rd_unesc(const char *in, char *out, size_t outn)
{
    size_t o = 0;
    for (const char *p = in; *p && o + 1 < outn; p++) {
        if (*p == '\\' && p[1]) {
            p++;
            if (*p == 'n')
                out[o++] = '\n';
            else if (*p == 'p')
                out[o++] = '|';
            else
                out[o++] = *p;
        } else {
            out[o++] = *p;
        }
    }
    out[o] = '\0';
}

/* Bounded string copy without the snprintf overlap warnings. */
static void rd_strlcpy(char *dst, size_t n, const char *src)
{
    size_t i = 0;
    if (n == 0)
        return;
    for (; src && src[i] && i + 1 < n; i++)
        dst[i] = src[i];
    dst[i] = '\0';
}

/* Splits a store line on '|' in place; returns the field count. */
static int rd_split(char *line, char **f, int maxf)
{
    int n = 0;
    char *p = line;
    while (n < maxf) {
        f[n++] = p;
        char *b = strchr(p, '|');
        if (!b)
            break;
        *b = '\0';
        p = b + 1;
    }
    return n;
}

/* ---- monthly statistics for the Wrapped and the yearly Bilan ---- */

/* Finds (or creates) the month entry; the oldest month is replaced when full. */
static MonthStat *mstat_find(App *a, int y, int m, int create)
{
    for (int i = 0; i < a->mstat_n; i++)
        if (a->mstat[i].year == y && a->mstat[i].month == m)
            return &a->mstat[i];
    if (!create)
        return NULL;
    int slot;
    if (a->mstat_n < MSTAT_MAX) {
        slot = a->mstat_n++;
    } else {
        int oi = 0, oym = a->mstat[0].year * 12 + a->mstat[0].month;
        for (int i = 1; i < a->mstat_n; i++) {
            int ym = a->mstat[i].year * 12 + a->mstat[i].month;
            if (ym < oym) {
                oym = ym;
                oi = i;
            }
        }
        slot = oi;
    }
    memset(&a->mstat[slot], 0, sizeof(a->mstat[slot]));
    a->mstat[slot].year = y;
    a->mstat[slot].month = m;
    return &a->mstat[slot];
}

static MonthStat *mstat_cur(App *a)
{
    if (!clock_ok(a))
        return NULL;
    return mstat_find(a, a->today_y, a->today_m, 1);
}

/* New month: the per-book minutes of the month start again from zero. */
static void mstat_roll(App *a)
{
    if (!clock_ok(a))
        return;
    int ym = a->today_y * 12 + a->today_m;
    if (a->m_top_ym != ym) {
        memset(a->m_top_min, 0, sizeof(a->m_top_min));
        a->m_top_ym = ym;
    }
}

/* Refreshes the most read book of the current month from m_top_min. */
static void mstat_sync_top(App *a)
{
    MonthStat *c = mstat_cur(a);
    if (!c)
        return;
    int best = -1;
    for (int i = 0; i < a->m.nbooks; i++)
        if (a->m_top_min[i] > 0 && (best < 0 || a->m_top_min[i] > a->m_top_min[best]))
            best = i;
    if (best >= 0) {
        c->top_minutes = a->m_top_min[best];
        snprintf(c->top_title, sizeof(c->top_title), "%s", a->books[best].title);
    }
}

static void mstat_add_minutes(App *a, int mins)
{
    MonthStat *c = mins > 0 ? mstat_cur(a) : NULL;
    if (c)
        c->minutes += mins;
}

static void mstat_add_pages(App *a, int pages, int words)
{
    MonthStat *c = pages > 0 ? mstat_cur(a) : NULL;
    if (!c)
        return;
    c->pages += pages;
    c->words += words;
}

static void mstat_add_turns(App *a, int turns)
{
    MonthStat *c = turns > 0 ? mstat_cur(a) : NULL;
    if (c)
        c->turns += turns;
}

static void mstat_add_started(App *a, int bi)
{
    (void)bi;
    MonthStat *c = mstat_cur(a);
    if (c)
        c->started++;
}

static void mstat_add_finished(App *a, int bi)
{
    (void)bi;
    MonthStat *c = mstat_cur(a);
    if (c)
        c->finished++;
}

/* Counts a distinct reading day in the current month. */
static void mstat_mark_day(App *a)
{
    MonthStat *c = mstat_cur(a);
    if (c && c->last_day != a->today_d) {
        c->days++;
        c->last_day = a->today_d;
    }
}

/* Finds a downloaded book by its file name (case-insensitive). */
static int book_at_file(const App *a, const char *file)
{
    if (!file || !file[0])
        return -1;
    for (int i = 0; i < a->m.nbooks; i++)
        if (a->books[i].file[0] && !strcasecmp(a->books[i].file, file))
            return i;
    return -1;
}

/* Writes translated chapters, dictionary entries, translated definitions,
 * vocabulary, search history, target language and reading position. */
static void rd_store_save(App *a)
{
    static char store[RD_STORE_BUF];
    RdBuf b = {store, 0, sizeof(store)};
    store[0] = '\0';
    char line[160];
    rd_buf_raw(&b, "Y|4\n"); /* store format version: per-book records keyed by file name */
    snprintf(line, sizeof(line), "L|%d\n", a->rd_xlate_lang);
    rd_buf_raw(&b, line);
    if (a->user_name[0]) {
        rd_buf_raw(&b, "U|");
        rd_buf_esc(&b, a->user_name);
        rd_buf_ch(&b, '\n');
    }
    if (a->city_custom && a->wx_has_coords) {
        /* Typed city: label, coordinates and clock offset are kept. */
        snprintf(line, sizeof(line), "O|%.5f|%.5f|%d|%d|", a->wx_lat, a->wx_lon, a->tz_custom ? 1 : 0,
                 a->tz_custom_min);
        rd_buf_raw(&b, line);
        rd_buf_esc(&b, a->location);
        rd_buf_ch(&b, '\n');
    }
    for (int i = 0; i < a->n_ignored; i++) {
        rd_buf_raw(&b, "I|");
        rd_buf_esc(&b, a->ignored[i]);
        rd_buf_ch(&b, '\n');
    }
    if ((a->zl_uid[0] && a->zl_key[0]) || a->zl_email[0] || a->zl_pass[0]) {
        /* The online-library login stays on the Kindle only, never in the code. */
        rd_buf_raw(&b, "ZL|");
        rd_buf_esc(&b, a->zl_uid);
        rd_buf_ch(&b, '|');
        rd_buf_esc(&b, a->zl_key);
        rd_buf_ch(&b, '|');
        rd_buf_esc(&b, a->zl_email);
        rd_buf_ch(&b, '|');
        rd_buf_esc(&b, a->zl_pass);
        rd_buf_ch(&b, '\n');
    }
    for (int i = 0; i < a->m.nbooks; i++) {
        if (!a->books[i].file[0])
            continue;
        rd_buf_raw(&b, "Z|");
        rd_buf_esc(&b, a->books[i].file);
        rd_buf_ch(&b, '|');
        snprintf(line, sizeof(line), "%d|", a->books[i].english ? 1 : 0);
        rd_buf_raw(&b, line);
        rd_buf_esc(&b, a->books[i].title);
        rd_buf_ch(&b, '|');
        rd_buf_esc(&b, a->books[i].author);
        rd_buf_ch(&b, '\n');
    }
    /* Library folders: each name once, then the folders of every filed book. */
    for (int fi = 0; fi < a->n_folders && fi < MAX_FOLDERS; fi++) {
        rd_buf_raw(&b, "F|");
        rd_buf_esc(&b, a->folders[fi]);
        rd_buf_ch(&b, '\n');
    }
    for (int i = 0; i < a->m.nbooks; i++) {
        if (!a->books[i].file[0] || !a->book_folders[i])
            continue;
        rd_buf_raw(&b, "G|");
        rd_buf_esc(&b, a->books[i].file);
        snprintf(line, sizeof(line), "|%d\n", a->book_folders[i]);
        rd_buf_raw(&b, line);
    }
    /* Records below are keyed by file name, not by list index, so the reading
     * memory survives a new book, a deletion or a different sort order. */
    int lb = a->rd_last_book >= 0 && a->rd_last_book < a->m.nbooks ? a->rd_last_book : a->rd_saved_book;
    if (lb >= 0 && lb < a->m.nbooks && a->books[lb].file[0]) {
        rd_buf_raw(&b, "w|");
        rd_buf_esc(&b, a->books[lb].file);
        rd_buf_ch(&b, '\n');
        rd_buf_raw(&b, "p|");
        rd_buf_esc(&b, a->books[lb].file);
        snprintf(line, sizeof(line), "|%d|%d\n", a->rd_bk_ch[lb], a->rd_bk_pg[lb]);
        rd_buf_raw(&b, line);
    }
    for (int i = 0; i < a->m.nbooks; i++) {
        if (!a->books[i].file[0] || (!a->books[i].favorite && a->books[i].rating == 0))
            continue;
        rd_buf_raw(&b, "b|");
        rd_buf_esc(&b, a->books[i].file);
        snprintf(line, sizeof(line), "|%d|%d\n", a->books[i].favorite ? 1 : 0, a->books[i].rating);
        rd_buf_raw(&b, line);
    }
    /* Per-book reading position, progress and page count. */
    for (int i = 0; i < a->m.nbooks; i++) {
        if (!a->books[i].file[0])
            continue;
        if (a->rd_bk_ch[i] == 0 && a->rd_bk_pg[i] == 0 && a->rd_bk_pct[i] == 0 && a->books[i].total_pages == 0 &&
            a->books[i].progress == 0)
            continue;
        rd_buf_raw(&b, "r|");
        rd_buf_esc(&b, a->books[i].file);
        snprintf(line, sizeof(line), "|%d|%d|%d|%d\n", a->rd_bk_ch[i], a->rd_bk_pg[i], a->rd_bk_pct[i],
                 a->books[i].total_pages);
        rd_buf_raw(&b, line);
    }
    /* Real reading statistics and streak. */
    snprintf(line, sizeof(line), "X|%d|%d|%d|%d|%s\n", a->stat_minutes, a->stat_pages, a->stat_words, a->streak,
             a->rd_last_date[0] ? a->rd_last_date : "-");
    rd_buf_raw(&b, line);
    for (int i = 0; i < a->m.nbooks; i++) {
        if (!a->books[i].file[0] || a->bk_minutes[i] <= 0)
            continue;
        rd_buf_raw(&b, "j|");
        rd_buf_esc(&b, a->books[i].file);
        snprintf(line, sizeof(line), "|%d\n", a->bk_minutes[i]);
        rd_buf_raw(&b, line);
    }
    /* Minutes per book of the current year (Bilan book of the year). */
    if (a->y_min_year >= 2020) {
        for (int i = 0; i < a->m.nbooks; i++) {
            if (!a->books[i].file[0] || a->y_min[i] <= 0)
                continue;
            snprintf(line, sizeof(line), "n|%d|", a->y_min_year);
            rd_buf_raw(&b, line);
            rd_buf_esc(&b, a->books[i].file);
            snprintf(line, sizeof(line), "|%d\n", a->y_min[i]);
            rd_buf_raw(&b, line);
        }
    }
    /* Monthly statistics (Wrapped) and the books most read this month. */
    mstat_roll(a);
    for (int i = 0; i < a->mstat_n; i++) {
        MonthStat *ms = &a->mstat[i];
        if (ms->year < 2020 || ms->month < 1 || ms->month > 12)
            continue;
        snprintf(line, sizeof(line), "s|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|", ms->year, ms->month, ms->minutes, ms->pages,
                 ms->words, ms->turns, ms->started, ms->finished, ms->days, ms->last_day, ms->top_minutes);
        rd_buf_raw(&b, line);
        rd_buf_esc(&b, ms->top_title);
        rd_buf_ch(&b, '\n');
    }
    if (a->m_top_ym >= 2020 * 12 + 1) {
        int ky = (a->m_top_ym - 1) / 12, km = a->m_top_ym - ky * 12;
        for (int i = 0; i < a->m.nbooks; i++) {
            if (!a->books[i].file[0] || a->m_top_min[i] <= 0)
                continue;
            snprintf(line, sizeof(line), "k|%d|%d|", ky, km);
            rd_buf_raw(&b, line);
            rd_buf_esc(&b, a->books[i].file);
            snprintf(line, sizeof(line), "|%d\n", a->m_top_min[i]);
            rd_buf_raw(&b, line);
        }
    }
    /* All settings: Wi-Fi, translation, theme, reading layout, library options... */
    for (int i = 0; i < SET_STATE_MAX; i++) {
        snprintf(line, sizeof(line), "C|%d|%d\n", i, a->set_state[i]);
        rd_buf_raw(&b, line);
    }
    /* Home widgets: all sizes and options of the catalog, plus the active list. */
    snprintf(line, sizeof(line), "q|N|%d\n", a->n_widgets);
    rd_buf_raw(&b, line);
    for (int k = 0; k < HW_COUNT; k++) {
        snprintf(line, sizeof(line), "q|%d|%d|%d|%d|%d|%d|%d\n", k, a->wg_col[k], a->wg_row[k], a->wg_w[k],
                 a->wg_h[k], a->wg_opt[k], home_active(a, k) ? 1 : 0);
        rd_buf_raw(&b, line);
    }
    /* Home, Mes livres and Apps display options. */
    snprintf(line, sizeof(line), "d|%d|%d|%d|%d|%d|%d|%d|%u\n", a->home_cover ? 1 : 0, a->home_stats ? 1 : 0,
             a->lib_duration ? 1 : 0, a->apps_icons ? 1 : 0, a->apps_desc ? 1 : 0, a->apps_layout ? 1 : 0,
             a->apps_sort, a->apps_hidden);
    rd_buf_raw(&b, line);
    /* Dictionary, translator, Wikipedia, games options. */
    snprintf(line, sizeof(line), "e|%d|%d|%d|%d|%d|%d|%d|%d|%d\n", a->dict_lang, a->tr_src, a->tr_tgt, a->wiki_lang,
             a->ch_depth, a->ch_show_moves ? 1 : 0, a->sn_speed, a->sn_best, a->sd_diff);
    rd_buf_raw(&b, line);
    /* Visible tabs and recent apps. */
    {
        unsigned mask = 0;
        for (int i = 0; i < TAB_COUNT; i++)
            if (a->tab_on[i])
                mask |= 1u << i;
        snprintf(line, sizeof(line), "t|%u\n", mask);
        rd_buf_raw(&b, line);
    }
    if (a->apps_recent_n > 0) {
        rd_buf_raw(&b, "a|");
        for (int i = 0; i < a->apps_recent_n && i < APP_COUNT; i++) {
            snprintf(line, sizeof(line), "%s%d", i ? "|" : "", a->apps_recent[i]);
            rd_buf_raw(&b, line);
        }
        rd_buf_ch(&b, '\n');
    }
    /* Wallpaper shown, rotation markers and recent history. */
    snprintf(line, sizeof(line), "y|%d|%d|%d|%d|%d", a->wp_index, a->wp_last_day, a->wp_last_week, a->wp_hist_n,
             a->wp_hist_pos);
    rd_buf_raw(&b, line);
    for (int i = 0; i < WP_HIST; i++) {
        snprintf(line, sizeof(line), "|%d", a->wp_hist[i]);
        rd_buf_raw(&b, line);
    }
    rd_buf_ch(&b, '\n');
    /* Agenda and tasks: a marker lets an emptied list stay empty after a restart. */
    rd_buf_raw(&b, "A|\n");
    for (int i = 0; i < a->nevents; i++) {
        Event *e = &a->events[i];
        snprintf(line, sizeof(line), "E|%d|%d|%d|%d|%d|", e->year, e->month, e->day, e->hour, e->minute);
        rd_buf_raw(&b, line);
        rd_buf_esc(&b, e->title);
        rd_buf_ch(&b, '\n');
    }
    rd_buf_raw(&b, "Q|\n");
    for (int i = 0; i < a->ntasks; i++) {
        Task *tk = &a->tasks[i];
        rd_buf_raw(&b, "K|");
        rd_buf_esc(&b, tk->title);
        snprintf(line, sizeof(line), "|%d|%d|%d|%d|%d|%d|%d\n", tk->done ? 1 : 0, tk->year, tk->month, tk->day,
                 tk->hour, tk->minute, (tk->notif ? 1 : 0) | (tk->notified ? 2 : 0));
        rd_buf_raw(&b, line);
    }
    /* Each record is written whole or not at all: keep room for the longest one
     * and for the dictionary, history, notes and agenda records that follow. */
    const size_t store_limit = sizeof(store) - 40000;
    for (int i = 0; i < a->rd_xl_n && a->rd_xl[i].text; i++) {
        size_t need = strlen(a->rd_xl[i].text) * 2 + 64;
        if (b.len + need > sizeof(store) - 180000)
            continue; /* chapter translation too large for the store: kept in memory */
        snprintf(line, sizeof(line), "T|%d|%d|%d|%d|", a->rd_xl[i].kind, a->rd_xl[i].ch, a->rd_xl[i].lang,
                 a->rd_xl[i].provider);
        rd_buf_raw(&b, line);
        rd_buf_esc(&b, a->rd_xl[i].text);
        rd_buf_ch(&b, '\n');
    }
    for (int i = 0; i < a->rd_dc_n; i++) {
        RdDict *d = &a->rd_dc[i];
        if (d->state != 1 || b.len > store_limit)
            continue;
        rd_buf_raw(&b, "D|");
        rd_buf_esc(&b, d->lang);
        rd_buf_ch(&b, '|');
        rd_buf_esc(&b, d->word);
        rd_buf_ch(&b, '|');
        rd_buf_esc(&b, d->pos);
        rd_buf_ch(&b, '|');
        rd_buf_esc(&b, d->phon);
        rd_buf_ch(&b, '|');
        rd_buf_esc(&b, d->def);
        rd_buf_ch(&b, '|');
        rd_buf_esc(&b, d->example);
        rd_buf_ch(&b, '\n');
    }
    for (int i = 0; i < a->rd_dc_n; i++) {
        RdDict *d = &a->rd_dc[i];
        if (d->wiki_state != 1 || b.len > store_limit)
            continue;
        rd_buf_raw(&b, "W|");
        rd_buf_esc(&b, d->lang);
        rd_buf_ch(&b, '|');
        rd_buf_esc(&b, d->word);
        rd_buf_ch(&b, '|');
        rd_buf_esc(&b, d->wtitle);
        rd_buf_ch(&b, '|');
        rd_buf_esc(&b, d->wdesc);
        rd_buf_ch(&b, '|');
        rd_buf_esc(&b, d->wext);
        rd_buf_ch(&b, '\n');
    }
    for (int i = 0; i < a->app_notes_n && b.len <= store_limit; i++) {
        rd_buf_raw(&b, "N|");
        rd_buf_esc(&b, a->app_note_titles[i]);
        rd_buf_ch(&b, '|');
        rd_buf_esc(&b, a->app_notes[i]);
        rd_buf_ch(&b, '\n');
    }
    for (int i = 0; i < a->rd_tr_n; i++) {
        if (!a->rd_tr[i].in || !a->rd_tr[i].out || b.len > store_limit)
            continue;
        rd_buf_raw(&b, "M|");
        rd_buf_esc(&b, a->rd_tr[i].src);
        rd_buf_ch(&b, '|');
        rd_buf_esc(&b, a->rd_tr[i].tgt);
        rd_buf_ch(&b, '|');
        rd_buf_esc(&b, a->rd_tr[i].in);
        rd_buf_ch(&b, '|');
        rd_buf_esc(&b, a->rd_tr[i].out);
        rd_buf_ch(&b, '\n');
    }
    for (int i = 0; i < a->rd_hist_n && b.len <= store_limit; i++) {
        rd_buf_raw(&b, "H|");
        rd_buf_esc(&b, a->rd_hist_l[i]);
        rd_buf_ch(&b, '|');
        rd_buf_esc(&b, a->rd_hist_w[i]);
        rd_buf_ch(&b, '\n');
    }
    for (int i = 0; i < a->rd_vocab_n && b.len <= store_limit; i++) {
        rd_buf_raw(&b, "V|");
        rd_buf_esc(&b, a->rd_vocab_l[i]);
        rd_buf_ch(&b, '|');
        rd_buf_esc(&b, a->rd_vocab_w[i]);
        rd_buf_ch(&b, '\n');
    }
    app_store_put(store);
}

/* Old saves carried the demo events and tasks of the first mock-up; they are
 * dropped once during migration so the real lists start empty. */
static int legacy_demo_title(const char *t)
{
    static const char *const DEMO[] = {"ner chez L", "Appeler maman", "Rendez-vous dentiste", "jeuner avec Tom",
                                        "Virement loyer", "la famille", "Rendre les livres", "Finir le chapitre 4",
                                        "Acheter du pain", "server un billet de train", "Sauvegarder la Kindle"};
    for (int i = 0; i < (int)(sizeof(DEMO) / sizeof(DEMO[0])); i++)
        if (strstr(t, DEMO[i]))
            return 1;
    return 0;
}

/* Loads the save file written by rd_store_save. */
static void rd_store_load(App *a)
{
    static char store[RD_STORE_BUF];
    if (app_store_get(store, sizeof(store)) <= 0)
        return;
    int version = 1; /* old saves had no Y line: sample books came before the downloaded ones */
    int had_c = 0;
    int folders_seen = 0;
    int widgets_seen = 0;
    int have_loc = 0, loc_tz = 0, loc_tzmin = 0;
    double loc_lat = 0, loc_lon = 0;
    char loc_label[64] = "";
    int z_old[64], z_new[64], nz = 0;
    char *p = store;
    while (*p) {
        char *e = strchr(p, '\n');
        if (e)
            *e = '\0';
        if ((p[0] && p[1] == '|') || (p[0] == 'Z' && p[1] == 'L' && p[2] == '|')) {
            char *f[32];
            int nf = rd_split(p, f, 32);
            /* Old indices of downloaded books started after the 17 sample books; map them. */
            int legacy = version < 2;
            int map_bi = -1;
            if (p[0] == 'Y' && nf >= 2) {
                version = atoi(f[1]);
            } else if (p[0] == 'L' && nf >= 2) {
                int v = atoi(f[1]);
                if (v >= 0 && v < RD_LANG_COUNT)
                    a->rd_xlate_lang = v;
            } else if (p[0] == 'Z' && p[1] == 'L' && nf >= 3) {
                rd_unesc(f[1], a->zl_uid, sizeof(a->zl_uid));
                rd_unesc(f[2], a->zl_key, sizeof(a->zl_key));
                if (nf >= 5) {
                    rd_unesc(f[3], a->zl_email, sizeof(a->zl_email));
                    rd_unesc(f[4], a->zl_pass, sizeof(a->zl_pass));
                }
            } else if (p[0] == 'Z' && nf >= 5) {
                char zf[256], zt[96], za[64];
                rd_unesc(f[1], zf, sizeof(zf));
                rd_unesc(f[3], zt, sizeof(zt));
                rd_unesc(f[4], za, sizeof(za));
                int at = -1;
                for (int i = 0; i < a->m.nbooks; i++)
                    if (!strcasecmp(a->books[i].file, zf)) {
                        at = i;
                        break;
                    }
                /* Metadata records never create a book: only files present in
                 * the library folder are listed. */
                if (at >= 0) {
                    if (zt[0])
                        snprintf(a->books[at].title, sizeof(a->books[at].title), "%s", zt);
                    if (za[0])
                        snprintf(a->books[at].author, sizeof(a->books[at].author), "%s", za);
                    a->books[at].english = atoi(f[2]) != 0;
                    if (legacy && nz < 64) {
                        z_old[nz] = 17 + nz;
                        z_new[nz] = at;
                        nz++;
                    }
                }
            } else if (p[0] == 'U' && nf >= 2) {
                rd_unesc(f[1], a->user_name, sizeof(a->user_name));
            } else if (p[0] == 'O' && nf >= 6) {
                loc_lat = atof(f[1]);
                loc_lon = atof(f[2]);
                loc_tz = atoi(f[3]);
                loc_tzmin = atoi(f[4]);
                rd_unesc(f[5], loc_label, sizeof(loc_label));
                have_loc = loc_label[0] != '\0';
            } else if (p[0] == 'I' && nf >= 2) {
                char ig[256];
                rd_unesc(f[1], ig, sizeof(ig));
                ignore_add(a, ig);
            } else if (p[0] == 'F' && nf >= 2) {
                /* Library folders saved by k4ui: the first F| line replaces the model folders. */
                if (!folders_seen) {
                    folders_seen = 1;
                    a->n_folders = 0;
                    memset(a->book_folders, 0, sizeof(a->book_folders));
                }
                if (a->n_folders < MAX_FOLDERS)
                    rd_unesc(f[1], a->folders[a->n_folders++], sizeof(a->folders[0]));
            } else if (p[0] == 'G' && nf >= 3) {
                /* Folders of one book, keyed by its file name. */
                char gf[256];
                rd_unesc(f[1], gf, sizeof(gf));
                int at = book_at_file(a, gf);
                int mask = atoi(f[2]);
                if (at >= 0)
                    a->book_folders[at] = (uint8_t)(mask & ((1 << MAX_FOLDERS) - 1));
            } else if (p[0] == 'w' && nf >= 2 && !legacy) {
                char wf[256];
                rd_unesc(f[1], wf, sizeof(wf));
                int at = book_at_file(a, wf);
                if (at >= 0) {
                    a->rd_last_book = at;
                    a->rd_saved_book = at;
                    a->rd_saved_ch = a->rd_bk_ch[at];
                    a->rd_saved_pg = a->rd_bk_pg[at];
                }
            } else if (p[0] == 'p' && nf >= 4) {
                char pf[256];
                rd_unesc(f[1], pf, sizeof(pf));
                int at = book_at_file(a, pf);
                int ch = atoi(f[2]), pg = atoi(f[3]);
                if (at >= 0 && ch >= 0 && pg >= 0) {
                    a->rd_last_book = at;
                    a->rd_saved_book = at;
                    a->rd_saved_ch = ch;
                    a->rd_saved_pg = pg;
                    if (a->rd_bk_ch[at] == 0 && a->rd_bk_pg[at] == 0 && a->rd_bk_pct[at] == 0 &&
                        a->books[at].progress == 0) {
                        a->rd_bk_ch[at] = ch;
                        a->rd_bk_pg[at] = pg;
                        a->rd_bk_pct[at] = 1; /* position known, real % computed on open */
                        a->books[at].progress = 1;
                    }
                }
            } else if (p[0] == 'b' && nf >= 4) {
                char bf[256];
                rd_unesc(f[1], bf, sizeof(bf));
                int at = book_at_file(a, bf);
                int rt = atoi(f[3]);
                if (at >= 0) {
                    a->books[at].favorite = atoi(f[2]) != 0;
                    a->books[at].rating = rt < 0 ? 0 : rt > 5 ? 5 : rt;
                }
            } else if (p[0] == 'r' && nf >= 6) {
                char rf[256];
                rd_unesc(f[1], rf, sizeof(rf));
                int at = book_at_file(a, rf);
                int ch = atoi(f[2]), pg = atoi(f[3]), pc = atoi(f[4]), tp = atoi(f[5]);
                if (at >= 0) {
                    a->rd_bk_ch[at] = ch < 0 ? 0 : ch;
                    a->rd_bk_pg[at] = pg < 0 ? 0 : pg;
                    a->rd_bk_pct[at] = pc < 0 ? 0 : pc > 100 ? 100 : pc;
                    if (tp > 0)
                        a->books[at].total_pages = tp;
                    a->books[at].progress = a->rd_bk_pct[at];
                    if (a->rd_last_book == at && SV(a, CAT_READING, R_RESUME)) {
                        a->rd_saved_book = at;
                        a->rd_saved_ch = a->rd_bk_ch[at];
                        a->rd_saved_pg = a->rd_bk_pg[at];
                    }
                }
            } else if (p[0] == 'j' && nf >= 3) {
                char jf[256];
                rd_unesc(f[1], jf, sizeof(jf));
                int at = book_at_file(a, jf);
                if (at >= 0)
                    a->bk_minutes[at] = atoi(f[2]) < 0 ? 0 : atoi(f[2]);
            } else if (p[0] == 'n' && nf >= 4) {
                int ny = atoi(f[1]), mins = atoi(f[3]);
                char nf2[256];
                rd_unesc(f[2], nf2, sizeof(nf2));
                int at = book_at_file(a, nf2);
                if (ny >= 2020 && ny <= 2100 && at >= 0 && mins > 0) {
                    if (a->y_min_year != ny) {
                        memset(a->y_min, 0, sizeof(a->y_min));
                        a->y_min_year = ny;
                    }
                    a->y_min[at] = mins;
                }
            } else if (p[0] == 'k' && nf >= 5) {
                int ky = atoi(f[1]), km = atoi(f[2]);
                char kf[256];
                rd_unesc(f[3], kf, sizeof(kf));
                int at = book_at_file(a, kf);
                int mins = atoi(f[4]);
                if (ky >= 2020 && ky <= 2100 && km >= 1 && km <= 12 && at >= 0 && mins > 0 && ky == a->today_y &&
                    km == a->today_m) {
                    a->m_top_ym = ky * 12 + km;
                    a->m_top_min[at] = mins;
                }
            } else if (p[0] == 's' && nf >= 12) {
                int sy = atoi(f[1]), sm = atoi(f[2]);
                if (sy >= 2000 && sy <= 2100 && sm >= 1 && sm <= 12) {
                    MonthStat *ms = mstat_find(a, sy, sm, 1);
                    ms->minutes = atoi(f[3]) < 0 ? 0 : atoi(f[3]);
                    ms->pages = atoi(f[4]) < 0 ? 0 : atoi(f[4]);
                    ms->words = atoi(f[5]) < 0 ? 0 : atoi(f[5]);
                    ms->turns = atoi(f[6]) < 0 ? 0 : atoi(f[6]);
                    ms->started = atoi(f[7]) < 0 ? 0 : atoi(f[7]);
                    ms->finished = atoi(f[8]) < 0 ? 0 : atoi(f[8]);
                    ms->days = atoi(f[9]) < 0 ? 0 : atoi(f[9]);
                    ms->last_day = atoi(f[10]);
                    ms->top_minutes = atoi(f[11]) < 0 ? 0 : atoi(f[11]);
                    if (nf >= 13)
                        rd_unesc(f[12], ms->top_title, sizeof(ms->top_title));
                }
            } else if ((p[0] == 'P' || p[0] == 'B' || p[0] == 'R' || p[0] == 'J') && nf >= 2) {
                int bk = atoi(f[1]);
                if (legacy) {
                    map_bi = -1;
                    for (int i = 0; i < nz; i++)
                        if (z_old[i] == bk)
                            map_bi = z_new[i];
                    if (p[0] != 'B' && map_bi < 0)
                        continue;
                    if (p[0] == 'B')
                        continue; /* favourites of the old sample books are dropped */
                    bk = map_bi;
                }
                if (p[0] == 'P' && nf >= 4) {
                    int ch = atoi(f[2]), pg = atoi(f[3]);
                    if (bk >= 0 && bk < a->m.nbooks && ch >= 0 && pg >= 0) {
                        a->rd_last_book = bk;
                        a->rd_saved_book = bk;
                        a->rd_saved_ch = ch;
                        a->rd_saved_pg = pg;
                        if (legacy) {
                            a->rd_bk_ch[bk] = ch;
                            a->rd_bk_pg[bk] = pg;
                            a->rd_bk_pct[bk] = 1; /* position known, real % computed on open */
                            a->books[bk].progress = 1;
                        }
                    }
                } else if (p[0] == 'B' && nf >= 4) {
                    int rt = atoi(f[3]);
                    if (bk >= 0 && bk < a->m.nbooks) {
                        a->books[bk].favorite = atoi(f[2]) != 0;
                        a->books[bk].rating = rt < 0 ? 0 : rt > 5 ? 5 : rt;
                    }
                } else if (p[0] == 'R' && nf >= 6 && !legacy) {
                    int ch = atoi(f[2]), pg = atoi(f[3]), pc = atoi(f[4]), tp = atoi(f[5]);
                    if (bk >= 0 && bk < a->m.nbooks) {
                        a->rd_bk_ch[bk] = ch < 0 ? 0 : ch;
                        a->rd_bk_pg[bk] = pg < 0 ? 0 : pg;
                        a->rd_bk_pct[bk] = pc < 0 ? 0 : pc > 100 ? 100 : pc;
                        if (tp > 0)
                            a->books[bk].total_pages = tp;
                        a->books[bk].progress = a->rd_bk_pct[bk];
                        if (a->rd_last_book == bk && SV(a, CAT_READING, R_RESUME)) {
                            a->rd_saved_book = bk;
                            a->rd_saved_ch = a->rd_bk_ch[bk];
                            a->rd_saved_pg = a->rd_bk_pg[bk];
                        }
                    }
                } else if (p[0] == 'J' && nf >= 3 && !legacy) {
                    if (bk >= 0 && bk < a->m.nbooks)
                        a->bk_minutes[bk] = atoi(f[2]) < 0 ? 0 : atoi(f[2]);
                }
            } else if (p[0] == 'C' && nf >= 3) {
                int si = atoi(f[1]), sv = atoi(f[2]);
                if (si >= 0 && si < SET_STATE_MAX && sv >= 0 && sv <= 255) {
                    a->set_state[si] = (uint8_t)sv;
                    had_c = 1;
                }
            } else if (p[0] == 'X' && nf >= 6) {
                a->stat_minutes = atoi(f[1]) < 0 ? 0 : atoi(f[1]);
                a->stat_pages = atoi(f[2]) < 0 ? 0 : atoi(f[2]);
                a->stat_words = atoi(f[3]) < 0 ? 0 : atoi(f[3]);
                a->streak = atoi(f[4]) < 0 ? 0 : atoi(f[4]);
                if (strcmp(f[5], "-") != 0) {
                    int xy = 0, xm = 0, xd = 0;
                    if (sscanf(f[5], "%d-%d-%d", &xy, &xm, &xd) == 3 && xy >= 2020) {
                        rd_strlcpy(a->rd_last_date, sizeof(a->rd_last_date), f[5]);
                        char today[16];
                        snprintf(today, sizeof(today), "%04d-%02d-%02d", a->today_y, a->today_m, a->today_d);
                        if (!strcmp(a->rd_last_date, today))
                            a->read_today = 1; /* streak already counted today */
                    } else {
                        a->rd_last_date[0] = '\0';
                        a->streak = 0; /* date written while the clock was wrong */
                    }
                }
            } else if (p[0] == 'T' && nf >= 6) {
                int kind = atoi(f[1]), ch = atoi(f[2]), lang = atoi(f[3]), prov = atoi(f[4]);
                if (kind >= 0 && kind < 2 + MAX_BOOKS && ch >= 0 && ch < RD_MAX_CHAPTERS &&
                    lang >= 0 && lang < RD_LANG_COUNT && f[5][0]) {
                    size_t tlen = strlen(f[5]) + 1;
                    char *txt = malloc(tlen + 1);
                    if (txt) {
                        rd_unesc(f[5], txt, tlen);
                        rd_xl_store(a, kind, ch, lang, prov == 1 || prov == 2 ? prov : 3, txt);
                        free(txt);
                    }
                }
            } else if (p[0] == 'D' && nf >= 7) {
                char lg[8], w[32], pos[24], ph[48], def[900], ex[260];
                rd_unesc(f[1], lg, sizeof(lg));
                rd_unesc(f[2], w, sizeof(w));
                rd_unesc(f[3], pos, sizeof(pos));
                rd_unesc(f[4], ph, sizeof(ph));
                rd_unesc(f[5], def, sizeof(def));
                rd_unesc(f[6], ex, sizeof(ex));
                int dup = 0;
                for (int i = 0; i < a->rd_dc_n; i++)
                    if (!strcmp(a->rd_dc[i].word, w) && !strcmp(a->rd_dc[i].lang, lg))
                        dup = 1;
                if (w[0] && def[0] && !dup && a->rd_dc_n < RD_DICT_CACHE) {
                    RdDict *d = &a->rd_dc[a->rd_dc_n++];
                    memset(d, 0, sizeof(*d));
                    rd_strlcpy(d->word, sizeof(d->word), w);
                    rd_strlcpy(d->lang, sizeof(d->lang), lg);
                    snprintf(d->pos, sizeof(d->pos), "%s", pos);
                    snprintf(d->phon, sizeof(d->phon), "%s", ph);
                    snprintf(d->def, sizeof(d->def), "%s", def);
                    snprintf(d->example, sizeof(d->example), "%s", ex);
                    d->state = 1;
                    d->used = ++a->rd_stamp;
                }
            } else if (p[0] == 'W' && nf >= 6) {
                char lg[8], w[32], wt[64], wd[220], we[1000];
                rd_unesc(f[1], lg, sizeof(lg));
                rd_unesc(f[2], w, sizeof(w));
                rd_unesc(f[3], wt, sizeof(wt));
                rd_unesc(f[4], wd, sizeof(wd));
                rd_unesc(f[5], we, sizeof(we));
                if (w[0] && (wt[0] || we[0])) {
                    int di = -1;
                    for (int i = 0; i < a->rd_dc_n; i++)
                        if (!strcmp(a->rd_dc[i].word, w) && !strcmp(a->rd_dc[i].lang, lg))
                            di = i;
                    if (di < 0 && a->rd_dc_n < RD_DICT_CACHE) {
                        di = a->rd_dc_n++;
                        memset(&a->rd_dc[di], 0, sizeof(a->rd_dc[di]));
                        rd_strlcpy(a->rd_dc[di].word, sizeof(a->rd_dc[di].word), w);
                        rd_strlcpy(a->rd_dc[di].lang, sizeof(a->rd_dc[di].lang), lg);
                        a->rd_dc[di].used = ++a->rd_stamp;
                    }
                    if (di >= 0) {
                        RdDict *d = &a->rd_dc[di];
                        snprintf(d->wtitle, sizeof(d->wtitle), "%s", wt);
                        snprintf(d->wdesc, sizeof(d->wdesc), "%s", wd);
                        snprintf(d->wext, sizeof(d->wext), "%s", we);
                        d->wiki_state = 1;
                    }
                }
            } else if (p[0] == 'A' && nf >= 1) {
                a->nevents = 0; /* agenda saved, possibly empty */
            } else if (p[0] == 'E' && nf >= 7 && a->nevents < MAX_EVENTS) {
                char et[96];
                rd_unesc(f[6], et, sizeof(et));
                if (legacy && legacy_demo_title(et)) {
                    /* demo event of the old mock-up: skipped */
                } else {
                    Event *e = &a->events[a->nevents++];
                    memset(e, 0, sizeof(*e));
                    e->year = atoi(f[1]);
                    e->month = atoi(f[2]);
                    e->day = atoi(f[3]);
                    e->hour = atoi(f[4]);
                    e->minute = atoi(f[5]);
                    snprintf(e->title, sizeof(e->title), "%s", et);
                    event_when(a, e);
                }
            } else if (p[0] == 'Q' && nf >= 1) {
                a->ntasks = 0; /* tasks saved, possibly empty */
            } else if (p[0] == 'K' && nf >= 9 && a->ntasks < MAX_TASKS) {
                char kt[96];
                rd_unesc(f[1], kt, sizeof(kt));
                if (!(legacy && legacy_demo_title(kt))) { /* demo tasks of the old mock-up are skipped */
                    Task *tk = &a->tasks[a->ntasks++];
                    memset(tk, 0, sizeof(*tk));
                    snprintf(tk->title, sizeof(tk->title), "%s", kt);
                    tk->done = atoi(f[2]) != 0;
                    tk->year = atoi(f[3]);
                    tk->month = atoi(f[4]);
                    tk->day = atoi(f[5]);
                    tk->hour = atoi(f[6]);
                    tk->minute = atoi(f[7]);
                    int fl = atoi(f[8]);
                    tk->notif = fl & 1;
                    tk->notified = (fl >> 1) & 1;
                }
            } else if (p[0] == 'N' && nf >= 2 && a->app_notes_n < APP_NOTES_MAX) {
                char note[APP_NOTE_LEN], title[48] = "";
                if (nf >= 3) {
                    rd_unesc(f[1], title, sizeof(title));
                    rd_unesc(f[2], note, sizeof(note));
                } else {
                    rd_unesc(f[1], note, sizeof(note));
                }
                if (note[0] || title[0]) {
                    if (!title[0]) {
                        utf8_clip(title, 40, note);
                        if (!title[0])
                            snprintf(title, sizeof(title), "%s", T(a, "Note"));
                    }
                    snprintf(a->app_note_titles[a->app_notes_n], sizeof(a->app_note_titles[0]), "%s", title);
                    snprintf(a->app_notes[a->app_notes_n], sizeof(a->app_notes[0]), "%s", note);
                    a->app_notes_n++;
                }
            } else if (p[0] == 'M' && nf >= 5) {
                char src[8], tgt[8], in[512], out[2048];
                rd_unesc(f[1], src, sizeof(src));
                rd_unesc(f[2], tgt, sizeof(tgt));
                rd_unesc(f[3], in, sizeof(in));
                rd_unesc(f[4], out, sizeof(out));
                if (in[0] && out[0] && !rd_tr_find(a, src, tgt, in) && a->rd_tr_n < RD_TR_CACHE)
                    rd_tr_add(a, src, tgt, in, out);
            } else if (p[0] == 'H' && nf >= 3 && a->rd_hist_n < RD_HIST_MAX) {
                char lg[8], w[32];
                rd_unesc(f[1], lg, sizeof(lg));
                rd_unesc(f[2], w, sizeof(w));
                if (w[0]) {
                    rd_strlcpy(a->rd_hist_l[a->rd_hist_n], sizeof(a->rd_hist_l[0]), lg);
                    rd_strlcpy(a->rd_hist_w[a->rd_hist_n], sizeof(a->rd_hist_w[0]), w);
                    a->rd_hist_n++;
                }
            } else if (p[0] == 'V' && nf >= 3 && a->rd_vocab_n < RD_VOCAB_MAX) {
                char lg[8], w[32];
                rd_unesc(f[1], lg, sizeof(lg));
                rd_unesc(f[2], w, sizeof(w));
                if (w[0]) {
                    rd_strlcpy(a->rd_vocab_l[a->rd_vocab_n], sizeof(a->rd_vocab_l[0]), lg);
                    rd_strlcpy(a->rd_vocab_w[a->rd_vocab_n], sizeof(a->rd_vocab_w[0]), w);
                    a->rd_vocab_n++;
                }
            } else if (p[0] == 'q' && nf >= 3) {
                if (f[1][0] == 'N' && f[1][1] == '\0') {
                    /* Widget layout: the active list is rebuilt from the records below. */
                    a->n_widgets = 0;
                    widgets_seen = 1;
                } else if (nf >= 8) {
                    int k = atoi(f[1]), c = atoi(f[2]), r = atoi(f[3]), w = atoi(f[4]), h = atoi(f[5]);
                    int o = atoi(f[6]), act = atoi(f[7]) != 0;
                    if (k >= 0 && k < HW_COUNT) {
                        if (w < 1) w = 1;
                        if (w > HOME_COLS) w = HOME_COLS;
                        if (h < 1) h = 1;
                        if (h > 2) h = 2;
                        if (c < 0) c = 0;
                        if (c + w > HOME_COLS) c = HOME_COLS - w;
                        if (r < 0) r = 0;
                        if (r + h > HOME_GRID_MAX_ROWS) r = HOME_GRID_MAX_ROWS - h;
                        a->wg_col[k] = (int8_t)c;
                        a->wg_row[k] = (int8_t)r;
                        a->wg_w[k] = (uint8_t)w;
                        a->wg_h[k] = (uint8_t)h;
                        a->wg_opt[k] = (uint8_t)(o < 0 ? 0 : o > 255 ? 255 : o);
                        if (act && !home_active(a, k) && a->n_widgets < HW_COUNT) {
                            if (!home_cell_free(a, k, c, r, w, h)) {
                                int nc = 0, nr = 0;
                                if (!home_find_spot(a, k, w, h, &nc, &nr)) {
                                    w = 1;
                                    h = 1;
                                    if (!home_find_spot(a, k, 1, 1, &nc, &nr))
                                        continue;
                                    a->wg_w[k] = 1;
                                    a->wg_h[k] = 1;
                                }
                                a->wg_col[k] = (int8_t)nc;
                                a->wg_row[k] = (int8_t)nr;
                            }
                            a->widgets[a->n_widgets++] = (uint8_t)k;
                        }
                    }
                }
            } else if (p[0] == 'd' && nf >= 9) {
                a->home_cover = atoi(f[1]) != 0;
                a->home_stats = atoi(f[2]) != 0;
                a->lib_duration = atoi(f[3]) != 0;
                a->apps_icons = atoi(f[4]) != 0;
                a->apps_desc = atoi(f[5]) != 0;
                a->apps_layout = atoi(f[6]) != 0;
                int as = atoi(f[7]);
                a->apps_sort = as < 0 ? 0 : as > 2 ? 2 : as;
                a->apps_hidden = (unsigned)strtoul(f[8], NULL, 10);
            } else if (p[0] == 'e' && nf >= 10) {
                int v;
                v = atoi(f[1]);
                if (v >= 0 && v < RD_LANG_COUNT) a->dict_lang = v;
                v = atoi(f[2]);
                if (v >= 0 && v < RD_LANG_COUNT) a->tr_src = v;
                v = atoi(f[3]);
                if (v >= 0 && v < RD_LANG_COUNT) a->tr_tgt = v;
                v = atoi(f[4]);
                if (v >= 0 && v < RD_LANG_COUNT) a->wiki_lang = v;
                v = atoi(f[5]);
                if (v >= 0 && v < 3) a->ch_depth = v;
                a->ch_show_moves = atoi(f[6]) != 0;
                v = atoi(f[7]);
                if (v >= 0 && v < 3) a->sn_speed = v;
                v = atoi(f[8]);
                a->sn_best = v < 0 ? 0 : v;
                v = atoi(f[9]);
                if (v >= 0 && v < 3) a->sd_diff = v;
            } else if (p[0] == 't' && nf >= 2) {
                unsigned long mask = strtoul(f[1], NULL, 10);
                for (int i = 0; i < TAB_COUNT; i++)
                    a->tab_on[i] = tab_locked(i) ? 1 : (int)((mask >> i) & 1u);
            } else if (p[0] == 'a' && nf >= 2) {
                a->apps_recent_n = 0;
                for (int i = 1; i < nf && a->apps_recent_n < APP_COUNT; i++) {
                    int idx = atoi(f[i]);
                    int dup = 0;
                    for (int j = 0; j < a->apps_recent_n; j++)
                        if (a->apps_recent[j] == idx)
                            dup = 1;
                    if (idx >= 0 && idx < APP_COUNT && !dup)
                        a->apps_recent[a->apps_recent_n++] = idx;
                }
            } else if (p[0] == 'y' && nf >= 6) {
                int wi = atoi(f[1]);
                a->wp_index = (wi >= 0 && wi < a->n_wallpapers) ? wi : -1;
                a->wp_last_day = atoi(f[2]);
                a->wp_last_week = atoi(f[3]);
                int hn = atoi(f[4]);
                if (hn < 0) hn = 0;
                if (hn > WP_HIST) hn = WP_HIST;
                a->wp_hist_n = hn;
                int hp = atoi(f[5]);
                if (hp < 0 || hp >= WP_HIST) hp = 0;
                a->wp_hist_pos = hp;
                for (int i = 0; i < WP_HIST; i++) {
                    int v = 6 + i < nf ? atoi(f[6 + i]) : 0;
                    a->wp_hist[i] = (v >= 0 && v < a->n_wallpapers) ? v : 0;
                }
            }
        }
        if (!e)
            break;
        p = e + 1;
    }
    if (widgets_seen)
        home_reorder(a); /* saved widgets keep their reading order (row, then column) */
    if (folders_seen)
        folders_resort(a); /* folder rows and book bits stay in A-Z order */
    mstat_roll(a);
    {
        int any = 0;
        for (int i = 0; i < a->m.nbooks; i++)
            if (a->m_top_min[i] > 0)
                any = 1;
        if (any)
            mstat_sync_top(a);
    }
    if (had_c) {
        /* Apply the saved settings to the state derived from them. */
        int lang = SV(a, CAT_GENERAL, G_LANG);
        a->lang = (lang >= 0 && lang < LANG_COUNT) ? lang : 0;
        uint8_t temp_unit = SV(a, CAT_GENERAL, G_TEMP);
        apply_country(a, SV(a, CAT_GENERAL, G_COUNTRY) % COUNTRY_COUNT);
        apply_city(a, SV(a, CAT_GENERAL, G_CITY) % CITY_COUNT);
        SV(a, CAT_GENERAL, G_TEMP) = temp_unit;
        a->dark = SV(a, CAT_APPEARANCE, A_THEME) ? 1 : 0;
        a->contrast = SV(a, CAT_EINK, E_CONTRAST);
        a->tab_labels = SV(a, CAT_TABS, T_LABELS) ? 1 : 0;
        a->wp_mode = (WallpaperMode)SV(a, CAT_SLEEP, S_ROTATION);
        a->wifi = SV(a, CAT_NET, N_WIFI) ? 1 : 0;
        a->airplane = SV(a, CAT_NET, N_AIRPLANE) ? 1 : 0;
        int srt = SV(a, CAT_LIBRARY, L_SORT);
        a->sort = (srt >= 0 && srt <= SORT_AUTHOR) ? srt : SORT_RECENT;
        a->rd_pag_valid = 0;
        if (have_loc) {
            /* Typed city saved earlier: restore it with its coordinates. */
            a->city_custom = 1;
            a->wx_has_coords = 1;
            a->wx_lat = loc_lat;
            a->wx_lon = loc_lon;
            a->tz_custom = loc_tz ? 1 : 0;
            a->tz_custom_min = loc_tzmin;
            snprintf(a->location, sizeof(a->location), "%s", loc_label);
        }
    }
    if (a->n_ignored > 0) {
        /* Books removed from Mes livres stay hidden. */
        for (int i = a->m.nbooks - 1; i >= 0; i--)
            if (a->books[i].file[0] && ignore_find(a, a->books[i].file))
                book_remove(a, i);
    }
    if (a->m.nbooks > a->base_books || a->rd_last_book >= 0)
        rebuild_order(a);
}

/* Number of chapters of the book open in the reader. */
static int rd_nch(const App *a)
{
    if (a->dl_book >= 0 && a->dl_book == a->rd_book_idx && a->dl_ch && a->dl_ch_n > 0)
        return a->dl_ch_n;
    return RD_CHAPTERS;
}

static void rd_dl_free(App *a)
{
    if (a->dl_ch)
        app_book_free(a->dl_ch, a->dl_ch_n);
    if (a->dl_title)
        app_book_free(a->dl_title, a->dl_ch_n);
    a->dl_ch = NULL;
    a->dl_title = NULL;
    a->dl_ch_n = 0;
    a->dl_book = -1;
}

static int rd_dl_load(App *a, int bi)
{
    if (bi < 0 || bi >= a->m.nbooks || !a->books[bi].downloaded)
        return 0;
    if (a->dl_book == bi && a->dl_ch && a->dl_ch_n > 0)
        return 1;
    rd_dl_free(a);
    char **ch = NULL, **ti = NULL;
    int n = 0;
    if (!app_book_load(a->books[bi].file, &ch, &ti, &n) || n <= 0) {
        if (ch)
            app_book_free(ch, n);
        if (ti)
            app_book_free(ti, n);
        return 0;
    }
    if (n > RD_MAX_CHAPTERS) /* the EPUB loader never returns more, keep arrays safe */
        n = RD_MAX_CHAPTERS;
    a->dl_ch = ch;
    a->dl_title = ti;
    a->dl_ch_n = n;
    a->dl_book = bi;
    a->rd_pag_valid = 0;
    return 1;
}

/* Original text of a chapter (before any online translation). */
static const char *rd_original_text(const App *a, int ch)
{
    if (a->dl_book >= 0 && a->dl_book == a->rd_book_idx && a->dl_ch && a->dl_ch_n > 0) {
        if (ch < 0)
            ch = 0;
        if (ch >= a->dl_ch_n)
            ch = a->dl_ch_n - 1;
        return a->dl_ch[ch] ? a->dl_ch[ch] : "";
    }
    if (ch < 0 || ch >= RD_CHAPTERS)
        ch = 0;
    return rd_book_english(a) ? CHAPTER_TEXT_EN[ch] : CHAPTER_TEXT[ch];
}

/* Text of a chapter as shown in the reader: the online translation when the
 * translation mode is on and that chapter is saved, else the original text. */
static const char *rd_chapter_text(const App *a, int ch)
{
    const char *orig = rd_original_text(a, ch);
    if (rd_xlate_active(a)) {
        int kind = rd_xl_kind(a);
        int cc = ch;
        if (kind >= 2) {
            if (cc < 0)
                cc = 0;
            if (a->dl_ch_n > 0 && cc >= a->dl_ch_n)
                cc = a->dl_ch_n - 1;
        } else if (cc < 0 || cc >= RD_CHAPTERS) {
            cc = 0;
        }
        const RdXlate *x = rd_xl_find(a, kind, cc, a->rd_xlate_lang);
        if (x && x->text)
            return x->text;
    }
    return orig;
}

/* Language index (in RD_LANGS) of the text shown on screen. */
static int rd_text_lang(const App *a)
{
    if (rd_xlate_active(a)) {
        const RdXlate *x = rd_xl_find(a, rd_xl_kind(a), a->rd_chapter, a->rd_xlate_lang);
        if (x && x->text)
            return a->rd_xlate_lang;
    }
    return rd_base_lang(a);
}

/* Display name of a chapter: its title when the book has one, else Chapitre N. */
static void rd_chapter_label(const App *a, int ch, char *out, size_t n)
{
    if (out && n == 0)
        return;
    if (a->dl_book >= 0 && a->dl_book == a->rd_book_idx && a->dl_title && ch >= 0 && ch < a->dl_ch_n) {
        const char *t = a->dl_title[ch];
        if (t && t[0]) {
            snprintf(out, n, "%s", t);
            return;
        }
    }
    snprintf(out, n, "%s %d", T(a, "Chapitre"), ch + 1);
}

/* Remembers the position and progress of the open book for resume and Home. */
static void rd_save_position(App *a)
{
    if (a->rd_book_idx < 0 || a->rd_book_idx >= a->m.nbooks)
        return;
    int bi = a->rd_book_idx;
    a->rd_bk_ch[bi] = a->rd_chapter;
    a->rd_bk_pg[bi] = a->rd_page;
    a->rd_last_book = bi;
    if (SV(a, CAT_READING, R_RESUME)) {
        a->rd_saved_book = bi;
        a->rd_saved_ch = a->rd_chapter;
        a->rd_saved_pg = a->rd_page;
    }
    rd_chapter_label(a, a->rd_chapter, a->books[bi].chapter, sizeof(a->books[bi].chapter));
}

/* Starts a new reading session from the current page: the session triangle
 * moves here (on opening, on sleep and when leaving the book). */
static void rd_anchor_here(App *a)
{
    a->rd_sess_ch = a->rd_chapter;
    a->rd_sess_pg = a->rd_page;
}

static void rd_sync_chapter(App *a)
{
    rd_chapter_label(a, a->rd_chapter, a->open_chapter, sizeof(a->open_chapter));
    rd_after_chapter(a); /* fetch the real translation and Word Wise of the new chapter */
}

static void close_reader(App *a)
{
    rd_save_position(a);
    rd_store_save(a);
    a->rd_pag_valid = 0;
    /* Leaving the book ends the reading session: the triangle moves here. */
    rd_anchor_here(a);
    a->open = OPEN_NONE;
    a->rd_menu = RDM_CLOSED;
    a->rd_pick = 0;
    a->rd_menu_sel = 0;
    a->rd_menu_scroll = 0;
    a->rd_jump_off = -1;
    a->kbd = 0;
    queue_action(a, "close");
}

static void rd_full_refresh(App *a)
{
    a->rd_refresh_count = 0;
    queue_action(a, "refresh:full");
}

static void rd_turn(App *a, int dir)
{
    int pages = a->rd_total_pages > 0 ? a->rd_total_pages : 1;
    if (dir > 0) {
        if (a->rd_page + 1 < pages) {
            a->rd_page++;
        } else if (a->rd_chapter < rd_nch(a) - 1) {
            a->rd_chapter++;
            a->rd_page = 0;
            rd_sync_chapter(a);
            queue_action(a, "refresh:partial");
            if (SV(a, CAT_EINK, E_GHOST))
                rd_full_refresh(a);
        } else {
            return;
        }
    } else {
        if (a->rd_page > 0) {
            a->rd_page--;
        } else if (a->rd_chapter > 0) {
            a->rd_chapter--;
            a->rd_page = 9999; /* clamped to the last page while drawing */
            rd_sync_chapter(a);
            queue_action(a, "refresh:partial");
            if (SV(a, CAT_EINK, E_GHOST))
                rd_full_refresh(a);
        } else {
            return;
        }
    }
    /* A page turned counts as reading: today's streak starts and trophies advance. */
    mark_read_today(a);
    a->rd_turns++;
    mstat_add_turns(a, 1);
    rd_save_position(a);
    rd_store_save(a);
    trophy_check(a);
    static const int EVERY[4] = {5, 10, 20, 0};
    int every = EVERY[SV(a, CAT_EINK, E_REFRESH) & 3];
    a->rd_refresh_count++;
    if (every > 0 && a->rd_refresh_count >= every)
        rd_full_refresh(a);
}

static void rd_jump_chapter(App *a, int dir)
{
    int ch = a->rd_chapter + dir;
    if (ch < 0 || ch >= rd_nch(a))
        return;
    a->rd_chapter = ch;
    a->rd_page = 0;
    rd_save_position(a);
    rd_store_save(a);
    rd_sync_chapter(a);
    queue_action(a, "refresh:partial");
    if (SV(a, CAT_EINK, E_GHOST))
        rd_full_refresh(a);
}

/* Reader menu (Menu button in a book): its screens, row builder and key
 * handling live with the reader drawing code below. */
static void rd_menu_key(App *a, Key k);

static void key_reader(App *a, Key k)
{
    if (a->rd_menu != RDM_CLOSED) {
        rd_menu_key(a, k);
        return;
    }
    if (a->rd_pick) {
        rd_pick_key(a, k);
        return;
    }
    if (k == KEY_MENU) {
        /* The Menu button opens the complete reader menu. */
        a->rd_menu = RDM_MAIN;
        a->rd_menu_sel = 0;
        a->rd_menu_scroll = 0;
        return;
    }
    if (k == KEY_SELECT || k == KEY_KEYBOARD) {
        /* Target a word of the page, then look it up in the dictionary. */
        a->rd_pick = 1;
        a->rd_pick_idx = 0;
        return;
    }
    int dir = 1;
    if (SV(a, CAT_READING, R_DIR) == 1)
        dir = -dir; /* right to left: Left goes forward */
    if (SV(a, CAT_READING, R_HAND) == 1)
        dir = -dir; /* left handed: page keys are swapped */
    /* Only the physical page buttons turn pages; Left/Right never change page. */
    if (k == KEY_PAGE_NEXT) {
        rd_turn(a, dir);
    } else if (k == KEY_PAGE_PREV) {
        rd_turn(a, -dir);
    } else if (k == KEY_DOWN) {
        if (SV(a, CAT_READING, R_CHAPNAV))
            rd_jump_chapter(a, 1);
        else
            rd_turn(a, dir);
    } else if (k == KEY_UP) {
        if (SV(a, CAT_READING, R_CHAPNAV))
            rd_jump_chapter(a, -1);
        else
            rd_turn(a, -dir);
    }
}

/* Physical page buttons on a menu screen: change tab. Left/Right never change
 * the menu page. */
static void menu_page(App *a, int dir)
{
    if (a->sub != SUB_NONE || a->menu_open || a->confirm || a->picker)
        return;
    int n = visible_count(a);
    int pos = 0;
    for (int i = 0; i < n; i++)
        if (visible_nth(a, i) == a->tab) {
            pos = i;
            break;
        }
    int id = visible_nth(a, (pos + dir + n) % n);
    set_tab(a, id);
}

void app_key(App *a, Key key)
{
    if (a->boot_until) {
        a->boot_until = 0;
        return;
    }
    if (a->sleeping) {
        a->sleeping = 0;
        queue_action(a, "wake");
        return;
    }
    if (key == KEY_SLEEP) {
        if (a->open == OPEN_BOOK) {
            /* Going to sleep ends the reading session: the triangle moves here. */
            rd_anchor_here(a);
        }
        a->sleeping = 1;
        a->rd_pick = 0;
        a->menu_open = 0;
        a->confirm = 0;
        a->confirm_book = -1;
        a->kbd = 0;
        a->picker = 0;
        a->wg_menu_kind = -1;
        a->wg_move = -1;
        a->sleep_preview = 0;
        choose_wallpaper(a);
        queue_action(a, "sleep");
        return;
    }
    if (a->setup) {
        if (a->picker == 6) {
            key_picker(a, key); /* city matches picked during the setup */
            return;
        }
        key_setup(a, key);
        return;
    }
    if (a->kbd) {
        key_kbd(a, key);
        return;
    }
    if (a->notif_open) {
        if (key == KEY_SELECT || key == KEY_BACK || key == KEY_MENU)
            a->notif_open = 0;
        return;
    }
    if (a->sleep_preview) {
        if (key == KEY_BACK || key == KEY_SELECT || key == KEY_HOME)
            a->sleep_preview = 0;
        return;
    }
    if (a->picker) {
        key_picker(a, key);
        return;
    }
    if (a->open == OPEN_BOOK) {
        /* Back closes the reader menu first; with no menu open it leaves the book. */
        if (key == KEY_HOME || (key == KEY_BACK && a->rd_menu == RDM_CLOSED)) {
            int home = key == KEY_HOME;
            close_reader(a);
            if (home)
                set_tab(a, TAB_HOME);
            return;
        }
        key_reader(a, key);
        return;
    }
    if (a->open >= OPEN_NOTES && a->open <= OPEN_SNAKE) {
        if (key == KEY_HOME) {
            a->open = OPEN_NONE;
            set_tab(a, TAB_HOME);
            queue_action(a, "close");
            return;
        }
        switch (a->open) {
        case OPEN_NOTES: key_notes(a, key); break;
        case OPEN_CALC: key_calc(a, key); break;
        case OPEN_CLOCK: key_clock(a, key); break;
        case OPEN_WEATHER: key_weather(a, key); break;
        case OPEN_BROWSER: key_browser(a, key); break;
        case OPEN_DICT: key_dict_app(a, key); break;
        case OPEN_TRANSLATE: key_translate_app(a, key); break;
        case OPEN_WIKI: key_wiki_app(a, key); break;
        case OPEN_WALLPAPER: key_wallpaper_app(a, key); break;
        case OPEN_CHESS: key_chess(a, key); break;
        case OPEN_SUDOKU: key_sudoku(a, key); break;
        case OPEN_MINES: key_mines(a, key); break;
        default: key_snake(a, key); break;
        }
        return;
    }
    if (a->open == OPEN_APP) {
        if (key == KEY_BACK || key == KEY_LEFT || key == KEY_RIGHT) {
            a->open = OPEN_NONE;
            queue_action(a, "close");
        } else if (key == KEY_HOME) {
            a->open = OPEN_NONE;
            set_tab(a, TAB_HOME);
            queue_action(a, "close");
        }
        return;
    }
    if (a->open == OPEN_TROPHIES) {
        if (key == KEY_HOME) {
            a->open = OPEN_NONE;
            set_tab(a, TAB_HOME);
            queue_action(a, "close");
        } else {
            key_trophies(a, key);
        }
        return;
    }
    if (a->open == OPEN_AGENDA || a->open == OPEN_TASKS) {
        if (key == KEY_HOME) {
            a->open = OPEN_NONE;
            set_tab(a, TAB_HOME);
            queue_action(a, "close");
        } else if (a->open == OPEN_AGENDA) {
            key_agenda(a, key);
        } else {
            key_tasks(a, key);
        }
        return;
    }
    if (a->confirm) {
        key_confirm(a, key);
        return;
    }
    if (a->menu_open) {
        key_menu(a, key);
        return;
    }
    if (a->wg_menu_kind >= 0) {
        key_widget_menu(a, key);
        return;
    }
    if (key == KEY_KEYBOARD) {
        queue_action(a, "keyboard");
        toast(a, T(a, "Clavier : ouvrez \xE2\x80\x9C" "Votre nom\xE2\x80\x9D dans les r\xC3\xA9" "glages"));
        return;
    }
    if (key == KEY_HOME) {
        set_tab(a, TAB_HOME);
        return;
    }
    if (key == KEY_PAGE_PREV || key == KEY_PAGE_NEXT) {
        menu_page(a, key == KEY_PAGE_NEXT ? 1 : -1);
        return;
    }
    if (a->sub == SUB_TABS) {
        key_tabs_chooser(a, key);
        return;
    }
    if (a->sub == SUB_WIDGETS) {
        key_widgets(a, key);
        return;
    }
    if (a->sub == SUB_CUSTOMIZE) {
        key_customize(a, key);
        return;
    }
    if (a->sub == SUB_BOOKSCUST) {
        key_books_customize(a, key);
        return;
    }
    if (a->sub == SUB_FOLDERBOOKS) {
        key_folder_books(a, key);
        return;
    }
    if (a->sub == SUB_BOOKFOLDERS) {
        key_book_folders(a, key);
        return;
    }
    if (a->sub == SUB_APPS_CUST) {
        key_apps_cust(a, key);
        return;
    }
    if (a->sub == SUB_APPS_VIS) {
        key_apps_vis(a, key);
        return;
    }
    if (a->sub == SUB_APPS_HELP) {
        if (key == KEY_BACK || key == KEY_SELECT || key == KEY_MENU)
            open_sub(a, SUB_NONE);
        return;
    }
    switch (a->tab) {
    case TAB_HOME:
        key_home(a, key);
        break;
    case TAB_BOOKS:
        key_books(a, key);
        break;
    case TAB_LIBRARY:
        key_library_online(a, key);
        break;
    case TAB_APPS:
        key_apps(a, key);
        break;
    default:
        key_settings(a, key);
        break;
    }
}

int app_tick(App *a, uint32_t now_ms)
{
    int changed = 0;
    a->now = (int)now_ms;
    /* Reading time: counted only while a book is open and the reader is awake. */
    if (a->open == OPEN_BOOK && !a->sleeping && a->setup == 0) {
        if (a->rd_clock_last > 0) {
            int dt = (int)now_ms - a->rd_clock_last;
            if (dt > 0 && dt < 5000) {
                a->rd_read_ms += dt;
                if (a->rd_read_ms >= 60000) {
                    int mins = a->rd_read_ms / 60000;
                    a->rd_read_ms -= mins * 60000;
                    a->stat_minutes += mins;
                    if (a->rd_book_idx >= 0 && a->rd_book_idx < a->m.nbooks) {
                        a->bk_minutes[a->rd_book_idx] += mins;
                        ymin_add(a, a->rd_book_idx, mins);
                        mstat_roll(a);
                        a->m_top_min[a->rd_book_idx] += mins;
                        mstat_sync_top(a);
                    }
                    mstat_add_minutes(a, mins);
                    changed = 1;
                }
            }
        }
        a->rd_clock_last = (int)now_ms;
    } else {
        a->rd_clock_last = 0;
    }
    if (a->boot_until && now_ms >= (uint32_t)a->boot_until) {
        a->boot_until = 0;
        changed = 1;
    }
    if (a->boot_until) {
        static int last_phase = -1;
        int phase = (a->now / 350) % 4;
        if (phase != last_phase) {
            last_phase = phase;
            changed = 1;
        }
    }
    if (a->clk_run) {
        int tenths = (a->clk_acc + (a->now - a->clk_start)) / 100;
        if (tenths != a->clk_tick) {
            a->clk_tick = tenths;
            changed = 1;
        }
    }
    if (a->toast_until && now_ms >= (uint32_t)a->toast_until) {
        a->toast_until = 0;
        a->toast[0] = '\0';
        a->toast_trophy = 0;
        changed = 1;
    }
    if (a->open == OPEN_SNAKE && snake_tick(a, now_ms))
        changed = 1;
    /* Task reminders: opened once when a dated task with a notification is due. */
    if (!a->notif_open) {
        int mins = minutes_now(a);
        for (int i = 0; i < a->ntasks; i++) {
            Task *tk = &a->tasks[i];
            if (!tk->notif || tk->notified || tk->done || tk->year == 0)
                continue;
            if (tk->year != TODAY_YEAR || tk->month != TODAY_MONTH || tk->day != TODAY_DAY)
                continue;
            if (tk->hour * 60 + tk->minute > mins)
                continue;
            tk->notified = 1;
            a->notif_open = 1;
            a->notif_task = i;
            snprintf(a->notif_title, sizeof(a->notif_title), "%s", tk->title);
            changed = 1;
            queue_action(a, "task:due");
            rd_store_save(a);
            break;
        }
    }
    return changed;
}

/* ---- drawing primitives on top of gfx ---- */

static void fill_circle(Gfx *g, int cx, int cy, int r, uint8_t v)
{
    for (int dy = -r; dy <= r; dy++) {
        int half = (int)(sqrtf((float)(r * r - dy * dy)) + 0.5f);
        gfx_fill(g, cx - half, cy + dy, half * 2 + 1, 1, v);
    }
}

static void gfx_line(Gfx *g, int x0, int y0, int x1, int y1, int t, uint8_t v)
{
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    int ox = -(t - 1) / 2, oy = -(t - 1) / 2;
    for (;;) {
        gfx_fill(g, x0 + ox, y0 + oy, t, t, v);
        if (x0 == x1 && y0 == y1)
            break;
        int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

static void draw_check(Gfx *g, int x, int y, int size, int checked, uint8_t fg, uint8_t bg)
{
    gfx_fill(g, x, y, size, size, bg);
    gfx_frame(g, x, y, size, size, 2, fg);
    if (checked) {
        int u = size / 10;
        if (u < 1)
            u = 1;
        gfx_line(g, x + size * 22 / 100, y + size * 50 / 100, x + size * 42 / 100,
                 y + size * 70 / 100, u + 1, fg);
        gfx_line(g, x + size * 42 / 100, y + size * 70 / 100, x + size * 78 / 100,
                 y + size * 30 / 100, u + 1, fg);
    }
}

/* 8 directions (cos, sin), used by the gear and sun icons. */
static const float D8[8][2] = {
    {1, 0}, {0.7071f, 0.7071f}, {0, 1}, {-0.7071f, 0.7071f},
    {-1, 0}, {-0.7071f, -0.7071f}, {0, -1}, {0.7071f, -0.7071f},
};

/* Tab icons, drawn in a 24x24 box around (cx, cy). fg on bg. */
static void draw_tab_icon(Gfx *g, int id, int cx, int cy, uint8_t fg, uint8_t bg)
{
    /* Every icon uses the same 2 px outline style inside the 24x24 box. */
    switch (id) {
    case TAB_HOME:
        /* House: symmetric roof chevron + walls, 2 px outline. */
        for (int dy = 0; dy <= 10; dy++) {
            gfx_fill(g, cx - dy - 1, cy - 11 + dy, 2, 1, fg);
            gfx_fill(g, cx + dy, cy - 11 + dy, 2, 1, fg);
        }
        gfx_frame(g, cx - 8, cy - 1, 17, 13, 2, fg);
        break;
    case TAB_BOOKS:
        /* Open book: rectangle, spine line, two text lines per half. */
        gfx_frame(g, cx - 11, cy - 8, 22, 18, 2, fg);
        gfx_fill(g, cx - 1, cy - 8, 2, 18, fg);
        gfx_fill(g, cx - 8, cy - 2, 5, 2, fg);
        gfx_fill(g, cx + 3, cy - 2, 5, 2, fg);
        gfx_fill(g, cx - 8, cy + 3, 5, 2, fg);
        gfx_fill(g, cx + 3, cy + 3, 5, 2, fg);
        break;
    case TAB_LIBRARY:
        /* Download arrow above a tray: online library. */
        gfx_line(g, cx, cy - 10, cx, cy + 1, 2, fg);
        gfx_line(g, cx - 6, cy - 4, cx, cy + 2, 2, fg);
        gfx_line(g, cx + 6, cy - 4, cx, cy + 2, 2, fg);
        gfx_line(g, cx - 9, cy + 4, cx - 9, cy + 9, 2, fg);
        gfx_line(g, cx + 9, cy + 4, cx + 9, cy + 9, 2, fg);
        gfx_line(g, cx - 9, cy + 9, cx + 9, cy + 9, 2, fg);
        break;
    case TAB_APPS:
        /* Grid of four squares, 2 px outline. */
        gfx_frame(g, cx - 10, cy - 10, 8, 8, 2, fg);
        gfx_frame(g, cx + 2, cy - 10, 8, 8, 2, fg);
        gfx_frame(g, cx - 10, cy + 2, 8, 8, 2, fg);
        gfx_frame(g, cx + 2, cy + 2, 8, 8, 2, fg);
        break;
    case TAB_SETTINGS: {
        /* Gear outline: 8 teeth, ring, empty centre. */
        for (int k = 0; k < 8; k++) {
            int x0 = cx + (int)lroundf(D8[k][0] * 6.5f);
            int y0 = cy + (int)lroundf(D8[k][1] * 6.5f);
            int x1 = cx + (int)lroundf(D8[k][0] * 10.5f);
            int y1 = cy + (int)lroundf(D8[k][1] * 10.5f);
            gfx_line(g, x0, y0, x1, y1, 3, fg);
        }
        fill_circle(g, cx, cy, 8, fg);
        fill_circle(g, cx, cy, 6, bg);
        break;
    }
    default:
        break;
    }
}

/* Draws text letter by letter with extra spacing (used for the REVIVE mark). */
static void text_tracked(Gfx *g, FontStyle style, int px, int x, int baseline, uint8_t color,
                         const char *text, int track)
{
    for (const char *p = text; *p; p++) {
        char ch[2] = {*p, '\0'};
        x += gfx_text(g, style, px, x, baseline, color, ch) + track;
    }
}

/* Weather icon for the top bar, 2 px outline style: sun, cloud or moon. */
static void draw_weather_icon(Gfx *g, int kind, int cx, int cy, uint8_t fg, uint8_t bg)
{
    if (kind == WEATHER_CLOUD) {
        /* Cloud: three circles and a flat base, hollowed out to an outline. */
        fill_circle(g, cx - 6, cy + 1, 5, fg);
        fill_circle(g, cx - 1, cy - 1, 7, fg);
        fill_circle(g, cx + 5, cy + 1, 5, fg);
        gfx_fill(g, cx - 6, cy + 1, 12, 6, fg);
        fill_circle(g, cx - 6, cy + 1, 3, bg);
        fill_circle(g, cx - 1, cy - 1, 5, bg);
        fill_circle(g, cx + 5, cy + 1, 3, bg);
        gfx_fill(g, cx - 5, cy + 1, 10, 4, bg);
    } else if (kind == WEATHER_MOON) {
        /* Crescent: outer circle arc + inner cutout arc. */
        gfx_arc(g, cx, cy, 8, 49, 311, 2, fg);
        gfx_arc(g, cx + 6, cy, 7, 96, 264, 2, fg);
    } else {
        /* Sun: ring and 8 rays. */
        gfx_arc(g, cx, cy, 5, 0, 360, 2, fg);
        for (int k = 0; k < 8; k++) {
            int x0 = cx + (int)lroundf(D8[k][0] * 7.5f);
            int y0 = cy + (int)lroundf(D8[k][1] * 7.5f);
            int x1 = cx + (int)lroundf(D8[k][0] * 10.5f);
            int y1 = cy + (int)lroundf(D8[k][1] * 10.5f);
            gfx_line(g, x0, y0, x1, y1, 2, fg);
        }
    }
}

/* Top bar: left = REVIVE or the open book (title + chapter) / app name;
 * right = Wi-Fi bars (crossed when off), battery icon, time. */
/* Small filled triangle pointing down, tip at (cx, tip_y). */
static void draw_tri_down(Gfx *g, int cx, int tip_y, int half_w, int h, uint8_t color)
{
    for (int r = 0; r < h; r++) {
        int half = half_w * r / h;
        gfx_fill(g, cx - half, tip_y - r, half * 2 + 1, 1, color);
    }
}

/* Compact reader top bar: no weather, Wi-Fi, battery or clock; only the book
 * title and the chapter, centered. */
static void draw_reader_bar(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    gfx_fill(g, 0, 0, SCREEN_W, RD_TOPBAR_H - 2, t->bg);
    gfx_fill(g, 0, RD_TOPBAR_H - 2, SCREEN_W, 2, t->ink);
    int show_title = SV(a, CAT_READING, R_TITLE);
    int show_chap = a->open_chapter[0] && SV(a, CAT_READING, R_CHAPTER);
    int xlate = rd_xlate_active(a) &&
                rd_xl_find(a, rd_xl_kind(a), a->rd_chapter, a->rd_xlate_lang) != NULL;
    int cx = xlate ? (SCREEN_W - 44) / 2 : SCREEN_W / 2;
    int maxw = xlate ? SCREEN_W - 44 - 24 : SCREEN_W - 32;
    if (show_title && show_chap) {
        int w = gfx_text_w(g, F_BOLD, 15, a->open_title);
        gfx_text_ellipsis(g, F_BOLD, 15, cx - (w < maxw ? w : maxw) / 2, 15, maxw, t->ink, a->open_title);
        w = gfx_text_w(g, F_REG, 11, a->open_chapter);
        gfx_text_ellipsis(g, F_REG, 11, cx - (w < maxw ? w : maxw) / 2, 29, maxw, t->sub, a->open_chapter);
    } else if (show_title) {
        int w = gfx_text_w(g, F_BOLD, 15, a->open_title);
        gfx_text_ellipsis(g, F_BOLD, 15, cx - (w < maxw ? w : maxw) / 2, 22, maxw, t->ink, a->open_title);
    } else if (show_chap) {
        int w = gfx_text_w(g, F_REG, 14, a->open_chapter);
        gfx_text_ellipsis(g, F_REG, 14, cx - (w < maxw ? w : maxw) / 2, 22, maxw, t->sub, a->open_chapter);
    } else {
        int lw = gfx_text_w(g, F_BOLD, 13, "REVIVE") + 2 * 5;
        text_tracked(g, F_BOLD, 13, cx - lw / 2, 21, t->sub, "REVIVE", 2);
    }
    if (xlate) {
        /* Small badge: two-letter code of the language the text is translated to. */
        const char *code = RD_LANGS[a->rd_xlate_lang].code;
        char badge[3] = {code[0], code[1], '\0'};
        if (badge[0] >= 'a' && badge[0] <= 'z')
            badge[0] = (char)(badge[0] - 32);
        if (badge[1] >= 'a' && badge[1] <= 'z')
            badge[1] = (char)(badge[1] - 32);
        int bx = SCREEN_W - 40, by = 8;
        gfx_frame(g, bx, by, 26, 17, 1, t->sub);
        int lw = gfx_text_w(g, F_BOLD, 10, badge);
        gfx_text(g, F_BOLD, 10, bx + (26 - lw) / 2, by + 13, t->sub, badge);
    }
}

static void draw_status(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    AppModel *m = &a->m;
    if (a->open == OPEN_BOOK) {
        draw_reader_bar(a, g);
        return;
    }
    gfx_fill(g, 0, 0, SCREEN_W, 46, t->bg);
    gfx_fill(g, 0, 46, SCREEN_W, 2, t->ink);

    /* On Home the top bar is minimal: only Wi-Fi and battery, on the right. */
    int home_bar = a->tab == TAB_HOME && a->open == OPEN_NONE && a->sub == SUB_NONE && !a->picker;
    int bw = 35, bh = 17;
    int bx, by = 14;
    if (home_bar) {
        bx = SCREEN_W - 24 - (bw + 2);
    } else {
        /* Time, far right (time zone and 12/24 h setting applied). */
        char time_buf[32];
        time_text(a, time_buf, sizeof(time_buf));
        int tw = gfx_text_w(g, F_BOLD, 22, time_buf);
        int tx = SCREEN_W - 24 - tw;
        gfx_text(g, F_BOLD, 22, tx, 32, t->ink, time_buf);
        bx = tx - 14 - bw;
    }
    /* Battery icon, left of the time (far right on Home). */
    gfx_frame(g, bx, by, 34, bh, 2, t->ink);
    gfx_fill(g, bx + 34, by + 5, 3, 7, t->ink);
    {
        int pct = m->battery_pct;
        if (pct < 0)
            pct = 0;
        if (pct > 100)
            pct = 100;
        int fw = 26 * pct / 100;
        if (fw > 0)
            gfx_fill(g, bx + 4, by + 4, fw, 9, t->ink);
    }
    if (m->charging) {
        /* Charging: bold lightning bolt on a cleared box inside the outline,
         * with the charge level still visible on the left. */
        int qx = bx + 16, qy = by + 3, qw = 16, qh = 11;
        gfx_fill(g, qx, qy, qw, qh, t->bg);
        int cx = qx + qw / 2, top = qy + 1, mid = qy + 5, bot = qy + qh - 1;
        gfx_line(g, cx + 3, top, cx - 3, mid, 2, t->ink);
        gfx_line(g, cx - 3, mid, cx + 3, mid, 2, t->ink);
        gfx_line(g, cx + 3, mid, cx - 2, bot, 2, t->ink);
    }

    /* Wi-Fi: 4 bars, lit up to wifi_bars; all crossed when Wi-Fi is off (airplane mode). */
    int wx = bx - 16 - 24;
    int wb = 32;
    static const int bar_h[4] = {5, 8, 11, 14};
    int net = a->wifi && !a->airplane;
    int bars = net ? m->wifi_bars : 0;
    if (bars < 0)
        bars = 0;
    if (bars > 4)
        bars = 4;
    for (int i = 0; i < 4; i++) {
        uint8_t c = i < bars ? t->ink : t->track;
        if (!net)
            c = t->wifi_off;
        gfx_fill(g, wx + i * 6, wb - bar_h[i], 4, bar_h[i], c);
    }
    if (!net)
        gfx_line(g, wx - 3, wb - 15, wx + 24, wb + 2, 2, t->ink);
    if (home_bar)
        return;

    /* Weather: icon (sun, cloud or moon) + temperature, left of the Wi-Fi icon. */
    char temp_buf[24];
    temp_text(a, temp_buf, sizeof(temp_buf));
    int tt_w = gfx_text_w(g, F_BOLD, 18, temp_buf);
    int ttx = wx - 14 - tt_w;
    gfx_text(g, F_BOLD, 18, ttx, 31, t->ink, temp_buf);
    int icx = ttx - 10 - 12;
    draw_weather_icon(g, weather_kind(a), icx, 22, t->ink, t->bg);
    int left_limit = icx - 12;

    /* Left side: REVIVE on menus; book title + chapter, or app name, when open. */
    int maxw = left_limit - 14 - 24;
    int show_title = a->open != OPEN_BOOK || SV(a, CAT_READING, R_TITLE);
    int show_chap = a->open == OPEN_BOOK && a->open_chapter[0] && SV(a, CAT_READING, R_CHAPTER);
    if (a->open == OPEN_NONE || (a->open == OPEN_BOOK && !show_title && !show_chap)) {
        text_tracked(g, F_BOLD, 21, 24, 32, t->ink, "REVIVE", 2);
    } else if (show_chap) {
        /* Shrink title and chapter so the full title fits when possible. */
        static const int TSZ[5] = {20, 18, 16, 14, 13};
        static const int CSZ[5] = {15, 14, 13, 12, 11};
        int avail = left_limit - 8 - 24;
        int title_px = TSZ[4], chap_px = CSZ[4];
        int cw = 0;
        if (show_title) {
            for (int i = 0; i < 5; i++) {
                int tw2 = gfx_text_w(g, F_BOLD, TSZ[i], a->open_title);
                int cw2 = gfx_text_w(g, F_REG, CSZ[i], a->open_chapter);
                if (tw2 + 14 + cw2 <= avail) {
                    title_px = TSZ[i];
                    chap_px = CSZ[i];
                    cw = cw2;
                    break;
                }
            }
            if (cw == 0) {
                /* Still too long: keep the chapter and cut the title. */
                cw = gfx_text_w(g, F_REG, chap_px, a->open_chapter);
                if (cw > avail / 2)
                    cw = avail / 2;
            }
        } else {
            cw = gfx_text_w(g, F_REG, CSZ[4], a->open_chapter);
        }
        int used = show_title
                       ? gfx_text_ellipsis(g, F_BOLD, title_px, 24, 31, avail - cw - 14, t->ink, a->open_title)
                       : 0;
        int dotx = 24 + used + 5;
        int cx2 = 24 + used + (show_title ? 14 : 0);
        int rem = left_limit - 8 - cx2;
        if (rem > 40) {
            if (show_title)
                gfx_fill(g, dotx, 25, 3, 3, t->sub);
            gfx_text_ellipsis(g, F_REG, show_title ? chap_px : 18, cx2, 31, rem, show_title ? t->sub : t->ink,
                              a->open_chapter);
        }
    } else if (show_title) {
        int tpx = 20;
        static const int TSZ2[5] = {20, 18, 16, 14, 13};
        for (int i = 0; i < 5; i++) {
            if (gfx_text_w(g, F_BOLD, TSZ2[i], a->open_title) <= maxw) {
                tpx = TSZ2[i];
                break;
            }
            tpx = TSZ2[i];
        }
        gfx_text_ellipsis(g, F_BOLD, tpx, 24, 31, maxw, t->ink, a->open_title);
    } else {
        text_tracked(g, F_BOLD, 21, 24, 32, t->ink, "REVIVE", 2);
    }
}

static void draw_heading(App *a, Gfx *g, const char *title, const char *subtitle)
{
    const Theme *t = theme(a);
    FontStyle hs = SV(a, CAT_APPEARANCE, A_FONT) == 0 ? F_SERIF : F_BOLD;
    gfx_fill(g, 0, 48, SCREEN_W, 102, t->bg);
    /* Without a subtitle, the title sits alone in the middle of the heading band. */
    gfx_text_ellipsis(g, hs, 34, 24, subtitle ? 98 : 106, 552, t->ink, T(a, title));
    if (subtitle)
        gfx_text_ellipsis(g, F_REG, 16, 24, 128, 552, t->sub, T(a, subtitle));
    gfx_fill(g, 0, 140, SCREEN_W, 1, t->head_line);
}

/* Heading with a translated title and an already display-ready subtitle (URL,
 * formatted values, native language names): the subtitle is never translated. */
static void draw_heading_plain(App *a, Gfx *g, const char *title, const char *subtitle)
{
    const Theme *t = theme(a);
    FontStyle hs = SV(a, CAT_APPEARANCE, A_FONT) == 0 ? F_SERIF : F_BOLD;
    gfx_fill(g, 0, 48, SCREEN_W, 102, t->bg);
    gfx_text_ellipsis(g, hs, 34, 24, subtitle ? 98 : 106, 552, t->ink, T(a, title));
    if (subtitle)
        gfx_text_ellipsis(g, F_REG, 16, 24, 128, 552, t->sub, subtitle);
    gfx_fill(g, 0, 140, SCREEN_W, 1, t->head_line);
}

/* Heading whose title is raw data (folder names are never translated). */
static void draw_heading_raw(App *a, Gfx *g, const char *title, const char *subtitle, int title_w)
{
    const Theme *t = theme(a);
    FontStyle hs = SV(a, CAT_APPEARANCE, A_FONT) == 0 ? F_SERIF : F_BOLD;
    gfx_fill(g, 0, 48, SCREEN_W, 102, t->bg);
    gfx_text_ellipsis(g, hs, 34, 24, subtitle ? 98 : 106, title_w, t->ink, title);
    if (subtitle)
        gfx_text_ellipsis(g, F_REG, 16, 24, 128, 552, t->sub, T(a, subtitle));
    gfx_fill(g, 0, 140, SCREEN_W, 1, t->head_line);
}

static void draw_tabbar(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int n = visible_count(a);
    int cell = SCREEN_W / n;
    gfx_fill(g, 0, TAB_Y, SCREEN_W, 2, t->ink);
    gfx_fill(g, 0, TAB_Y + 2, SCREEN_W, SCREEN_H - TAB_Y - 2, t->bar_bg);

    static const char *labels[TAB_COUNT] = {
        "Accueil", "Mes livres", "Biblioth\xC3\xA8que", "Apps", "Param\xC3\xA8tres",
    };
    for (int i = 0; i < n; i++) {
        int id = visible_nth(a, i);
        int sel = id == a->tab;
        int x0 = i * cell;
        int w = (i == n - 1) ? SCREEN_W - x0 : cell;
        uint8_t fg = sel ? t->sel_ink : t->ink;
        uint8_t bg = sel ? t->sel_bg : t->bar_bg;
        if (sel)
            gfx_fill(g, x0, TAB_Y + 2, w, SCREEN_H - TAB_Y - 2, bg);
        int cx = x0 + w / 2;
        int icon_y = a->tab_labels ? TAB_Y + 33 : TAB_Y + 2 + (SCREEN_H - TAB_Y - 2) / 2;
        draw_tab_icon(g, id, cx, icon_y, fg, bg);

        if (a->tab_labels) {
            const char *label = T(a, labels[id]);
            int lw = gfx_text_w(g, sel ? F_BOLD : F_REG, 13, label);
            gfx_text(g, sel ? F_BOLD : F_REG, 13, cx - lw / 2, TAB_Y + 74, fg, label);
        }
    }
}

static void draw_scrollbar(const Theme *t, Gfx *g, int scroll, int count, int vis, int top, int bottom)
{
    if (count <= vis)
        return;
    int y0 = top + 4;
    int track = (bottom - top) - 8;
    int thumb = track * vis / count;
    if (thumb < 28)
        thumb = 28;
    int max_scroll = count - vis;
    int ty = y0 + (track - thumb) * scroll / max_scroll;
    gfx_fill(g, 590, ty, 4, thumb, t->thumb);
}

/* ---- page: Accueil ---- */

static void draw_search_bar(App *a, Gfx *g, int y)
{
    const Theme *t = theme(a);
    int sel = a->sel == 0; /* row 0 of Mes livres */
    uint8_t bg = sel ? t->sel_bg : t->bg;
    uint8_t ink = sel ? t->sel_ink : t->ink;
    gfx_fill(g, 24, y, 552, 42, bg);
    gfx_frame(g, 24, y, 552, 42, 2, sel ? t->sel_ink : t->sub);
    if (a->lib_query[0]) {
        char line[96];
        snprintf(line, sizeof(line), "%s : %s", T(a, "Recherche"), a->lib_query);
        gfx_text_ellipsis(g, F_BOLD, 17, 42, y + 28, 516, ink, line);
    } else {
        gfx_text(g, F_REG, 17, 42, y + 28, sel ? t->sel_sub : t->muted, T(a, "Rechercher\xE2\x80\xA6"));
    }
}

/* Filled rounded rectangle: outer shape in 'stroke', inner shape in 'fill'. */
static void draw_round_rect(Gfx *g, int x, int y, int w, int h, int r, int thickness, uint8_t stroke, uint8_t fill)
{
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 1 && thickness <= 0)
            break;
        int px = pass == 0 ? x : x + thickness;
        int py = pass == 0 ? y : y + thickness;
        int pw = pass == 0 ? w : w - 2 * thickness;
        int ph = pass == 0 ? h : h - 2 * thickness;
        int pr = pass == 0 ? r : r - thickness;
        uint8_t color = pass == 0 ? stroke : fill;
        if (pw <= 0 || ph <= 0)
            continue;
        if (pr < 0)
            pr = 0;
        if (pr * 2 > pw)
            pr = pw / 2;
        if (pr * 2 > ph)
            pr = ph / 2;
        for (int row = 0; row < ph; row++) {
            int dy = row < ph / 2 ? row : ph - 1 - row;
            int inset = 0;
            if (dy < pr) {
                int d = pr - dy;
                inset = pr - (int)lroundf(sqrtf((float)(pr * pr - d * d)));
            }
            gfx_fill(g, px + inset, py + row, pw - 2 * inset, 1, color);
        }
    }
}

/* Word-wrapped text, top-left at x,y. Returns the number of lines used. */
static int draw_wrap(Gfx *g, FontStyle style, int px, int x, int y, int maxw, int line_h, int max_lines,
                     uint8_t color, const char *text)
{
    const char *p = text;
    int line = 0;
    int asc = gfx_ascent(g, style, px);
    while (p && *p && line < max_lines) {
        while (*p == ' ')
            p++;
        if (!*p)
            break;
        int n = (int)strlen(p);
        char buf[160];
        int len = 0, fit = 0, cut = -1, hyphen = -1;
        while (len < n) {
            unsigned char c = (unsigned char)p[len];
            int step = 1;
            if (c >= 0xC0 && c < 0xE0)
                step = 2;
            else if (c >= 0xE0 && c < 0xF0)
                step = 3;
            else if (c >= 0xF0)
                step = 4;
            if (len + step > n)
                step = n - len;
            if (len + step > (int)sizeof(buf) - 1)
                break;
            memcpy(buf, p, (size_t)(len + step));
            buf[len + step] = '\0';
            if (gfx_text_w(g, style, px, buf) > maxw)
                break;
            if (p[len] == ' ')
                cut = len;
            else if (p[len] == '-')
                hyphen = len;
            len += step;
            fit = len;
        }
        if (fit == 0) {
            gfx_text_ellipsis(g, style, px, x, y + line * line_h + asc, maxw, color, p);
            return line + 1;
        }
        int more = p[fit] != '\0';
        int take = fit;
        if (more && cut > 0)
            take = cut;
        else if (more && hyphen > 0)
            take = hyphen + 1;
        if (line == max_lines - 1 && more) {
            gfx_text_ellipsis(g, style, px, x, y + line * line_h + asc, maxw, color, p);
            return line + 1;
        }
        memcpy(buf, p, (size_t)take);
        buf[take] = '\0';
        gfx_text(g, style, px, x, y + line * line_h + asc, color, buf);
        p += take;
        while (*p == ' ')
            p++;
        line++;
    }
    return line;
}

/* Reading model kept for the settings; real statistics use rd_sec_per_page. */
static int reading_minutes(int pct) { return pct * 3 / 2; }

/* Average reading speed: seconds per page measured from the real statistics,
 * 30 s by default until the reader has some history. */
static int rd_sec_per_page(const App *a)
{
    if (a->stat_minutes > 0 && a->stat_pages > 0) {
        int s = a->stat_minutes * 60 / a->stat_pages;
        if (s < 8)
            s = 8;
        if (s > 240)
            s = 240;
        return s;
    }
    return 30;
}

/* Number of words in a line of text (spaces separate words). */
static int rd_words_count(const char *s)
{
    int n = 0, in = 0;
    for (const char *p = s; p && *p; p++) {
        int sp = (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r');
        if (sp) {
            in = 0;
        } else if (!in) {
            in = 1;
            n++;
        }
    }
    return n;
}

static void fmt_duration(const App *a, int mins, char *out, size_t n)
{
    if (mins < 0)
        mins = 0;
    int h = mins / 60, m = mins % 60;
    if (h <= 0)
        snprintf(out, n, "%d %s", mins, T(a, "min"));
    else if (m == 0)
        snprintf(out, n, "%d h", h);
    else
        snprintf(out, n, "%d h %02d", h, m);
}

static void fmt_count(int v, char *out, size_t n)
{
    if (v >= 1000)
        snprintf(out, n, "%d %03d", v / 1000, v % 1000);
    else
        snprintf(out, n, "%d", v);
}

/* ---- trophies: reading streak, counters and unlocked badges ---- */

static uint32_t trophy_value(const App *a, int metric)
{
    int total_pct = 0, started = 0, finished = 0;
    for (int i = 0; i < a->m.nbooks; i++) {
        int p = a->books[i].progress;
        if (p < 0)
            p = 0;
        if (p > 100)
            p = 100;
        total_pct += p;
        if (p > 0)
            started++;
        if (p >= 100)
            finished++;
    }
    switch (metric) {
    case TM_STREAK: return (uint32_t)a->streak;
    case TM_PAGES: return (uint32_t)a->stat_pages;
    case TM_MINUTES: return (uint32_t)a->stat_minutes;
    case TM_STARTED: return (uint32_t)started;
    case TM_FINISHED: return (uint32_t)finished;
    case TM_WORDS: return (uint32_t)a->stat_words;
    case TM_TURNS: return (uint32_t)a->rd_turns;
    case TM_BOOKMARKS: return (uint32_t)a->stat_bookmarks;
    case TM_HIGHLIGHTS: return (uint32_t)a->stat_highlights;
    case TM_NOTES: return (uint32_t)a->stat_notes;
    default: return 0;
    }
}

static int trophy_unlocked(const App *a, int idx)
{
    return (a->trophy_bits[idx >> 5] >> (idx & 31)) & 1u;
}

static int trophy_earned(const App *a, int idx)
{
    const TrophyDef *d = &TROPHIES[idx];
    return (int)trophy_value(a, d->metric) >= (int)d->target;
}

/* Formats a trophy goal ("500", "1 000", "1 000 000"). */
static void trophy_num(uint32_t v, char *out, size_t n)
{
    if (v >= 1000000)
        snprintf(out, n, "%u %03u %03u", (unsigned)(v / 1000000), (unsigned)((v / 1000) % 1000),
                 (unsigned)(v % 1000));
    else
        fmt_count((int)v, out, n);
}

static void trophy_name(const App *a, int idx, char *out, size_t n)
{
    const TrophyDef *d = &TROPHIES[idx];
    char num[24];
    switch (d->style) {
    case TS_STREAK1: snprintf(out, n, "%s", T(a, "1 jour d\xE2\x80\x99" "affil\xC3\xA9" "e")); return;
    case TS_HOUR1: snprintf(out, n, "%s", T(a, "1 heure de lecture")); return;
    case TS_STARTED1: snprintf(out, n, "%s", T(a, "Premier livre ouvert")); return;
    case TS_DONE1: snprintf(out, n, "%s", T(a, "Premier livre termin\xC3\xA9")); return;
    case TS_BOOKMARK: snprintf(out, n, "%s", T(a, "Premier signet")); return;
    case TS_HIGHLIGHT: snprintf(out, n, "%s", T(a, "Premier surlignage")); return;
    case TS_NOTE: snprintf(out, n, "%s", T(a, "Premi\xC3\xA8re note")); return;
    default: break;
    }
    trophy_num(d->target, num, sizeof(num));
    const char *unit;
    switch (d->style) {
    case TS_STREAK: unit = "jours d\xE2\x80\x99" "affil\xC3\xA9" "e"; break;
    case TS_PAGES: unit = "pages lues"; break;
    case TS_MIN: unit = "minutes de lecture"; break;
    case TS_HOURS: unit = "heures de lecture"; break;
    case TS_STARTED: unit = "livres ouverts"; break;
    case TS_DONE: unit = "livres termin\xC3\xA9s"; break;
    case TS_WORDS: unit = "mots lus"; break;
    case TS_TURNS: unit = "pages tourn\xC3\xA9" "es"; break;
    default: unit = ""; break;
    }
    snprintf(out, n, "%s %s", num, T(a, unit));
}

static const char *trophy_group(int metric)
{
    switch (metric) {
    case TM_STREAK: return "S\xC3\xA9rie";
    case TM_PAGES: return "Pages lues";
    case TM_MINUTES: return "Temps de lecture";
    case TM_STARTED:
    case TM_FINISHED: return "Livres";
    case TM_WORDS: return "Mots lus";
    case TM_TURNS: return "Pages tourn\xC3\xA9" "es";
    default: return "Annotations";
    }
}

/* Unlocks every trophy whose goal is already reached, without notification. */
static void trophy_init(App *a)
{
    a->trophies_unlocked = 0;
    memset(a->trophy_bits, 0, sizeof(a->trophy_bits));
    for (int i = 0; i < TROPHY_COUNT; i++) {
        if (trophy_earned(a, i)) {
            a->trophy_bits[i >> 5] |= 1u << (i & 31);
            a->trophies_unlocked++;
        }
    }
}

/* Unlocks the trophies whose goal is reached; new ones pop a notification. */
static void trophy_check(App *a)
{
    int fresh = 0, first = -1;
    for (int i = 0; i < TROPHY_COUNT; i++) {
        if (trophy_unlocked(a, i) || !trophy_earned(a, i))
            continue;
        a->trophy_bits[i >> 5] |= 1u << (i & 31);
        a->trophies_unlocked++;
        fresh++;
        if (first < 0)
            first = i;
        char msg[32];
        snprintf(msg, sizeof(msg), "trophy:%d", i);
        queue_action(a, msg);
    }
    if (fresh == 0)
        return;
    char text[160];
    if (fresh == 1) {
        char name[96];
        trophy_name(a, first, name, sizeof(name));
        snprintf(text, sizeof(text), T(a, "Troph\xC3\xA9" "e d\xC3\xA9" "bloqu\xC3\xA9 : %s"), name);
    } else {
        snprintf(text, sizeof(text), T(a, "%d troph\xC3\xA9" "es d\xC3\xA9" "bloqu\xC3\xA9s"), fresh);
    }
    toast(a, text);
    a->toast_trophy = 1;
    a->toast_until = a->now + 4200; /* a bit longer than a normal toast */
}

/* Counts today's reading once: the streak goes up on the first page read, and
 * restarts at 1 after a day without reading. */
static void mark_read_today(App *a)
{
    if (!clock_ok(a))
        return;
    char today[16];
    snprintf(today, sizeof(today), "%04d-%02d-%02d", a->today_y, a->today_m, a->today_d);
    if (!strcmp(a->rd_last_date, today)) {
        a->read_today = 1;
        return;
    }
    int y = 0, m = 0, d = 0, consecutive = 0;
    if (a->rd_last_date[0] && sscanf(a->rd_last_date, "%d-%d-%d", &y, &m, &d) == 3)
        consecutive = (days_from_civil(a->today_y, a->today_m, a->today_d) - days_from_civil(y, m, d)) == 1;
    if (a->read_today && !a->rd_last_date[0])
        return; /* already counted today in this session */
    a->streak = consecutive ? a->streak + 1 : 1;
    a->read_today = 1;
    snprintf(a->rd_last_date, sizeof(a->rd_last_date), "%s", today);
    mstat_mark_day(a); /* Wrapped / Bilan: one more reading day this month */
    char msg[32];
    snprintf(msg, sizeof(msg), "streak:%d", a->streak);
    queue_action(a, msg);
}

/* ---- real EPUB covers: decoded once per book, drawn scaled in lists and Home ---- */
#define COVER_W 84
#define COVER_H 120

typedef struct {
    char file[256];
    int state; /* 0 = not tried, 1 = cover available, -1 = no cover */
    uint8_t px[COVER_W * COVER_H];
} CoverCache;
static CoverCache g_cov[MAX_BOOKS];

static int book_cover_state(App *a, const Book *b)
{
    if (!b || !b->downloaded || !b->file[0])
        return -1;
    int bi = (int)(b - a->books);
    if (bi < 0 || bi >= MAX_BOOKS)
        return -1;
    CoverCache *c = &g_cov[bi];
    if (c->state != 0 && !strcmp(c->file, b->file))
        return c->state;
    memset(c, 0, sizeof(*c));
    snprintf(c->file, sizeof(c->file), "%s", b->file);
    c->state = app_book_cover(b->file, c->px, COVER_W, COVER_H) ? 1 : -1;
    return c->state;
}

/* Draws the real cover of the book when it has one; returns 1 when drawn. */
static int draw_book_cover_img(App *a, Gfx *g, const Book *b, int x, int y, int w, int h, uint8_t fg, uint8_t bg)
{
    if (w < 8 || h < 8 || book_cover_state(a, b) != 1)
        return 0;
    int bi = (int)(b - a->books);
    const uint8_t *px = g_cov[bi].px;
    gfx_fill(g, x, y, w, h, bg);
    for (int ry = 0; ry < h; ry++) {
        int sy = ry * COVER_H / h;
        if (sy >= COVER_H)
            sy = COVER_H - 1;
        for (int rx = 0; rx < w; rx++) {
            int sx = rx * COVER_W / w;
            if (sx >= COVER_W)
                sx = COVER_W - 1;
            if (px[sy * COVER_W + sx] < 150)
                gfx_fill(g, x + rx, y + ry, 1, 1, fg);
        }
    }
    gfx_frame(g, x, y, w, h, 2, fg);
    gfx_fill(g, x + 4, y + 2, 2, h - 4, fg);
    return 1;
}

/* Big cover of the reading frame: real cover, or border, spine, wrapped title. */
static void draw_home_cover(App *a, Gfx *g, const Book *b, int x, int y, int w, int h, uint8_t fg, uint8_t bg,
                            uint8_t sub)
{
    if (b && draw_book_cover_img(a, g, b, x, y, w, h, fg, bg))
        return;
    gfx_fill(g, x, y, w, h, bg);
    gfx_frame(g, x, y, w, h, 3, fg);
    if (!b || !b->title[0]) {
        gfx_fill(g, x + 14, y + 22, w - 28, 3, fg);
        gfx_fill(g, x + 14, y + 31, w - 46, 3, fg);
        return;
    }
    gfx_fill(g, x + 8, y + 3, 2, h - 6, fg);
    draw_wrap(g, F_SERIF, 12, x + 16, y + 14, w - 28, 16, 5, fg, b->title);
    gfx_fill(g, x + 16, y + h - 38, w - 28, 1, fg);
    gfx_text_ellipsis(g, F_REG, 10, x + 14, y + h - 20, w - 22, sub, b->author);
}

/* One stat box: value on top, label below. */
static void draw_home_stat(Gfx *g, const Theme *t, int x, int y, int w, int h, int selected, const char *value,
                           const char *label)
{
    uint8_t ink = selected ? t->sel_ink : t->ink;
    uint8_t sub = selected ? t->sel_sub : t->sub;
    uint8_t bg = selected ? t->sel_bg : t->bar_bg;
    uint8_t ring = selected ? t->sel_track : t->track;
    draw_round_rect(g, x, y, w, h, 10, 1, ring, bg);
    int vw = gfx_text_w(g, F_BOLD, 21, value);
    if (vw > w - 10)
        gfx_text_ellipsis(g, F_BOLD, 21, x + 6, y + 37, w - 12, ink, value);
    else
        gfx_text(g, F_BOLD, 21, x + (w - vw) / 2, y + 37, ink, value);
    int lw = gfx_text_w(g, F_REG, 13, label);
    if (lw > w - 8)
        gfx_text_ellipsis(g, F_REG, 13, x + 5, y + 61, w - 10, sub, label);
    else
        gfx_text(g, F_REG, 13, x + (w - lw) / 2, y + 61, sub, label);
}

/* Battery icon of the Batterie widget: outline, tip, charge level and a bold
 * lightning bolt on a cleared box while charging (bg = widget background). */
static void draw_batt_icon(Gfx *g, int x, int y, int w, int h, int pct, int charging, uint8_t fg, uint8_t bg)
{
    gfx_frame(g, x, y, w, h, 2, fg);
    gfx_fill(g, x + w, y + h / 4, 3, h / 2, fg);
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    int iw = (w - 8) * pct / 100;
    if (iw > 0) gfx_fill(g, x + 4, y + 4, iw, h - 8, fg);
    if (charging) {
        /* Clear the box inside the outline (never the frame) and draw the bolt. */
        int qw = 20, qx = x + 20, qy = y + 4, qh = 14;
        gfx_fill(g, qx, qy, qw, qh, bg);
        int cx = qx + qw / 2, top = qy + 1, mid = qy + 7, bot = qy + qh - 1;
        gfx_line(g, cx + 4, top, cx - 4, mid, 3, fg);
        gfx_line(g, cx - 4, mid, cx + 5, mid, 3, fg);
        gfx_line(g, cx + 5, mid, cx - 3, bot, 3, fg);
    }
}

/* One Home widget, drawn in a rounded box; the content follows its size. */
static void draw_home_widget(App *a, Gfx *g, int kind, int x, int y, int w, int h, int selected)
{
    const Theme *t = theme(a);
    uint8_t ink = selected ? t->sel_ink : t->ink;
    uint8_t sub = selected ? t->sel_sub : t->sub;
    uint8_t bg = selected ? t->sel_bg : t->bar_bg;
    uint8_t ring = selected ? t->sel_bg : t->line;
    uint8_t track = selected ? t->sel_track : t->track;
    draw_round_rect(g, x, y, w, h, 14, 1, ring, bg);
    int tx = x + 14, tw = w - 28, top = y + 12;
    int tall = h >= 240;
    int big = (w >= 300 || tall) ? 34 : 30;

    if (kind == HW_WEATHER) {
        static const char *DAYS[APP_WX_DAYS] = {"Aujourd'hui", "Demain", "Après-demain"};
        gfx_text_ellipsis(g, F_BOLD, 12, tx, top + 14, tw, sub, T(a, "MÉTÉO"));
        int wk = weather_kind(a);
        draw_weather_icon(g, wk, x + w - 30, top + 42, ink, bg);
        char tmp[24];
        temp_text(a, tmp, sizeof(tmp));
        gfx_text(g, F_BOLD, big, tx, top + (tall ? 66 : 60), ink, tmp);
        gfx_text_ellipsis(g, F_REG, 14, tx, top + (tall ? 90 : 84), tw, sub, T(a, a->location));
        int loaded = a->wx_state == 1 && !strcmp(a->wx_city, a->location);
        if (w >= 300 && !tall && loaded) {
            /* Wide card: current weather on the left, 3-day forecast on the right. */
            int left_w = tw * 46 / 100;
            draw_weather_icon(g, wk, tx + left_w - 16, top + 48, ink, bg);
            gfx_text_ellipsis(g, F_REG, 13, tx, top + 82, left_w - 4, sub, T(a, a->location));
            gfx_text_ellipsis(g, F_REG, 12, tx, y + h - 12, left_w - 4, sub,
                              T(a, wk == WEATHER_SUN ? "Ensoleillé" : wk == WEATHER_CLOUD ? "Nuageux" : "Ciel clair"));
            int rx = tx + left_w + 8, rw = tw - left_w - 8;
            gfx_fill(g, rx - 4, top + 8, 1, h - 34, selected ? t->sel_track : t->line);
            int row_h = (h - 30) / APP_WX_DAYS;
            if (row_h > 36) row_h = 36;
            int unit_f = SV(a, CAT_GENERAL, G_TEMP) == 1;
            for (int i = 0; i < APP_WX_DAYS; i++) {
                int ry = top + 8 + i * row_h;
                draw_weather_icon(g, wx_icon_of(a->wx_daycode[i]), rx + 9, ry + row_h / 2 - 2, ink, bg);
                gfx_text_ellipsis(g, F_REG, 12, rx + 22, ry + row_h / 2 + 3, rw - 22 - 58, ink, T(a, DAYS[i]));
                int hi = (int)lround(a->wx_max[i]), lo = (int)lround(a->wx_min[i]);
                if (unit_f) {
                    hi = hi * 9 / 5 + 32;
                    lo = lo * 9 / 5 + 32;
                }
                char both[24];
                snprintf(both, sizeof(both), "%d/%d°%c", hi, lo, unit_f ? 'F' : 'C');
                int bw = gfx_text_w(g, F_BOLD, 12, both);
                gfx_text(g, F_BOLD, 12, x + w - 14 - bw, ry + row_h / 2 + 3, ink, both);
            }
        } else if (tall && loaded) {
            /* Tall card: 3-day forecast rows, one per block. */
            int fy = top + 116;
            int row_h = (y + h - 14 - fy) / APP_WX_DAYS;
            if (row_h > 56) row_h = 56;
            for (int i = 0; i < APP_WX_DAYS; i++) {
                int ry = fy + i * row_h;
                draw_weather_icon(g, wx_icon_of(a->wx_daycode[i]), tx + 9, ry + 16, ink, bg);
                gfx_text_ellipsis(g, F_REG, 14, tx + 28, ry + 21, tw - 120, ink, T(a, DAYS[i]));
                char hi[24], lo[24], both[56];
                wx_fmt_temp(a, a->wx_max[i], hi, sizeof(hi));
                wx_fmt_temp(a, a->wx_min[i], lo, sizeof(lo));
                snprintf(both, sizeof(both), "%s  %s", hi, lo);
                int bw = gfx_text_w(g, F_BOLD, 14, both);
                gfx_text(g, F_BOLD, 14, x + w - 14 - bw, ry + 21, ink, both);
                if (i < APP_WX_DAYS - 1)
                    gfx_fill(g, tx, ry + row_h - 2, tw, 1, selected ? t->sel_track : t->line);
            }
        } else {
            gfx_text_ellipsis(g, F_REG, 12, tx, y + h - 12, tw, sub,
                              T(a, wk == WEATHER_SUN ? "Ensoleillé" : wk == WEATHER_CLOUD ? "Nuageux" : "Ciel clair"));
        }
        return;
    }
    if (kind == HW_BATTERY) {
        gfx_text_ellipsis(g, F_BOLD, 12, tx, top + 14, tw, sub, T(a, "BATTERIE"));
        int pct = a->m.battery_pct;
        if (pct < 0) pct = 0;
        if (pct > 100) pct = 100;
        draw_batt_icon(g, x + w - 58, top + 16, 44, 22, pct, a->m.charging, ink, bg);
        char num[16], foot[64];
        snprintf(num, sizeof(num), "%d %%", pct);
        gfx_text(g, F_BOLD, big, tx, top + (tall ? 68 : 60), ink, num);
        int by = top + (tall ? 92 : 76);
        draw_round_rect(g, tx, by, tw, 8, 4, 0, track, track);
        int fw = tw * pct / 100;
        if (fw > 0) {
            if (fw < 8) fw = 8;
            draw_round_rect(g, tx, by, fw, 8, 4, 0, ink, ink);
        }
        int days = pct * 28 / 100;
        if (days < 1) days = 1;
        if (a->m.charging)
            snprintf(foot, sizeof(foot), "%s", T(a, "En charge"));
        else if (a->wg_opt[HW_BATTERY] & 1)
            snprintf(foot, sizeof(foot), "≈ %d %s", days, T(a, days > 1 ? "jours" : "jour"));
        else
            snprintf(foot, sizeof(foot), "%s", T(a, (a->wifi && !a->airplane) ? "Wi-Fi activé" : "Hors ligne"));
        gfx_text_ellipsis(g, F_REG, 12, tx, y + h - 12, tw, sub, foot);
        if (tall) {
            int ly = by + 34;
            gfx_fill(g, tx, ly - 12, tw, 1, selected ? t->sel_track : t->line);
            gfx_text_ellipsis(g, F_REG, 14, tx, ly + 8, tw, sub, T(a, a->m.charging ? "En charge" : "Sur batterie"));
            gfx_text_ellipsis(g, F_REG, 14, tx, ly + 34, tw, sub,
                              T(a, (a->wifi && !a->airplane) ? "Wi-Fi activé" : "Hors ligne"));
            const char *al = T(a, "Autonomie");
            char av[32];
            snprintf(av, sizeof(av), "≈ %d %s", days, T(a, days > 1 ? "jours" : "jour"));
            int avw = gfx_text_w(g, F_REG, 14, av);
            gfx_text_ellipsis(g, F_REG, 14, tx, ly + 60, tw - avw - 8, sub, al);
            gfx_text(g, F_REG, 14, x + w - 14 - avw, ly + 60, ink, av);
        }
        return;
    }
    if (kind == HW_TROPHIES) {
        gfx_text_ellipsis(g, F_BOLD, 12, tx, top + 14, tw, sub, T(a, "TROPHÉES"));
        draw_trophy_icon(g, x + w - 28, top + 26, 12, ink);
        char cnt[32];
        snprintf(cnt, sizeof(cnt), "%d/%d", a->trophies_unlocked, TROPHY_COUNT);
        gfx_text(g, F_BOLD, big, tx, top + (tall ? 68 : 60), ink, cnt);
        int by = top + (tall ? 92 : 76);
        draw_round_rect(g, tx, by, tw, 8, 4, 0, track, track);
        int fw = TROPHY_COUNT > 0 ? tw * a->trophies_unlocked / TROPHY_COUNT : 0;
        if (fw > 0) {
            if (fw < 8) fw = 8;
            draw_round_rect(g, tx, by, fw, 8, 4, 0, ink, ink);
        }
        char name[96] = "";
        if (a->wg_opt[HW_TROPHIES] & 1) {
            /* Next objective: the locked trophy closest to its goal. */
            int best = -1;
            double best_ratio = -1.0;
            for (int i = 0; i < TROPHY_COUNT; i++) {
                if (trophy_unlocked(a, i)) continue;
                double ratio = (double)trophy_value(a, TROPHIES[i].metric) / (double)TROPHIES[i].target;
                if (ratio > best_ratio) {
                    best_ratio = ratio;
                    best = i;
                }
            }
            if (best >= 0)
                trophy_name(a, best, name, sizeof(name));
            else
                snprintf(name, sizeof(name), "%s", T(a, "Tous les trophées débloqués"));
        } else {
            int last = -1;
            for (int i = TROPHY_COUNT - 1; i >= 0; i--)
                if (trophy_unlocked(a, i)) {
                    last = i;
                    break;
                }
            if (last >= 0)
                trophy_name(a, last, name, sizeof(name));
            else
                snprintf(name, sizeof(name), "%s", T(a, "Aucun trophée"));
        }
        gfx_text_ellipsis(g, F_REG, 12, tx, y + h - 12, tw, sub, name);
        if (tall) {
            int ly = by + 34;
            gfx_fill(g, tx, ly - 12, tw, 1, selected ? t->sel_track : t->line);
            gfx_text_ellipsis(g, F_BOLD, 12, tx, ly + 8, tw, sub, T(a, "Prochains objectifs"));
            int shown = 0;
            for (int i = 0; i < TROPHY_COUNT && shown < 3; i++) {
                if (trophy_unlocked(a, i)) continue;
                char nm[96];
                trophy_name(a, i, nm, sizeof(nm));
                draw_trophy_icon(g, tx + 8, ly + 36 + shown * 30, 6, sub);
                gfx_text_ellipsis(g, F_REG, 14, tx + 24, ly + 41 + shown * 30, tw - 24, ink, nm);
                shown++;
            }
            if (shown == 0)
                gfx_text_ellipsis(g, F_REG, 14, tx, ly + 36, tw, sub, T(a, "Tous les trophées débloqués"));
        }
        return;
    }
    if (kind == HW_STORAGE) {
        gfx_text_ellipsis(g, F_BOLD, 12, tx, top + 14, tw, sub, T(a, "STOCKAGE"));
        char used[24], freeb[24], foot[64], line[80];
        int umo = storage_used_mo(a), fmo = storage_free_mo(a);
        storage_go_text(umo, used, sizeof(used));
        storage_go_text(fmo, freeb, sizeof(freeb));
        int show_free = a->wg_opt[HW_STORAGE] & 1;
        gfx_text(g, F_BOLD, big, tx, top + (tall ? 68 : 60), ink, show_free ? freeb : used);
        int by = top + (tall ? 92 : 76);
        draw_round_rect(g, tx, by, tw, 8, 4, 0, track, track);
        int total = umo + fmo;
        int fw = total > 0 ? tw * umo / total : 0;
        if (fw > 0) {
            if (fw < 8) fw = 8;
            draw_round_rect(g, tx, by, fw, 8, 4, 0, ink, ink);
        }
        if (show_free)
            snprintf(foot, sizeof(foot), T(a, "%s utilisés"), used);
        else
            snprintf(foot, sizeof(foot), T(a, "%s libres"), freeb);
        gfx_text_ellipsis(g, F_REG, 12, tx, y + h - 12, tw, sub, foot);
        if (tall) {
            int ly = by + 34;
            gfx_fill(g, tx, ly - 12, tw, 1, selected ? t->sel_track : t->line);
            snprintf(line, sizeof(line), "%s : %s", T(a, "Utilisé"), used);
            gfx_text_ellipsis(g, F_REG, 14, tx, ly + 8, tw, sub, line);
            snprintf(line, sizeof(line), "%s : %s", T(a, "Libre"), freeb);
            gfx_text_ellipsis(g, F_REG, 14, tx, ly + 34, tw, sub, line);
            char totb[24];
            storage_go_text(storage_total_mo(a), totb, sizeof(totb));
            snprintf(line, sizeof(line), "%s · %d %s", totb, a->m.nbooks,
                     T(a, a->m.nbooks > 1 ? "livres" : "livre"));
            gfx_text_ellipsis(g, F_REG, 14, tx, ly + 60, tw, sub, line);
        }
        return;
    }
    if (kind == HW_NOTES) {
        int bloc = a->wg_opt[HW_NOTES] & 1;
        gfx_text_ellipsis(g, F_BOLD, 12, tx, top + 14, tw, sub, T(a, "NOTES"));
        if (bloc) {
            if (a->app_notes_n > 0) {
                draw_wrap(g, F_REG, 15, tx, top + 24, tw, 18, tall ? 7 : 3, ink, a->app_notes[0]);
                char ref[64];
                snprintf(ref, sizeof(ref), "%s · %d %s", T(a, "Bloc-notes"), a->app_notes_n,
                         T(a, a->app_notes_n > 1 ? "notes" : "note"));
                gfx_text_ellipsis(g, F_REG, 12, tx, y + h - 12, tw, sub, ref);
            } else {
                int used = draw_wrap(g, F_BOLD, 15, tx, top + 26, tw, 19, 2, ink, T(a, "Aucune note"));
                draw_wrap(g, F_REG, 13, tx, top + 26 + used * 19 + 4, tw, 17, 2, sub, T(a, "Ajoutez une note dans le bloc-notes"));
            }
        } else if (a->rd_note_n > 0) {
            int last = a->rd_note_n - 1;
            draw_wrap(g, F_REG, 15, tx, top + 24, tw, 18, tall ? 7 : 3, ink, a->rd_notes[last]);
            char ref[64];
            snprintf(ref, sizeof(ref), "%s %d · %s %d", T(a, "Chapitre"), a->rd_note_ch[last] + 1,
                     T(a, "Page"), a->rd_note_pg[last] + 1);
            gfx_text_ellipsis(g, F_REG, 12, tx, y + h - 12, tw, sub, ref);
        } else {
            int used = draw_wrap(g, F_BOLD, 15, tx, top + 26, tw, 19, 2, ink, T(a, "Aucune note récente"));
            draw_wrap(g, F_REG, 13, tx, top + 26 + used * 19 + 4, tw, 17, 2, sub, T(a, "Ajoutez une note pendant la lecture"));
        }
        return;
    }
    if (kind == HW_TASKS) {
        gfx_text_ellipsis(g, F_BOLD, 12, tx, top + 14, tw, sub, T(a, "TÂCHES"));
        int show_done = a->wg_opt[HW_TASKS] & 1;
        int pending = 0;
        for (int i = 0; i < a->ntasks; i++)
            if (!a->tasks[i].done) pending++;
        int wide = w >= 300 && !tall;
        int colw = wide ? (tw - 6 - 16) / 2 : tw;
        int ndone = 0;
        for (int i = 0; i < a->ntasks; i++)
            if (a->tasks[i].done) ndone++;
        int nvis = pending + (show_done ? ndone : 0);
        if (nvis > (wide ? 6 : (tall ? 5 : 2)))
            nvis = wide ? 6 : (tall ? 5 : 2);
        int percol = wide ? (nvis + 1) / 2 : (tall ? 5 : 2);
        if (percol < 1) percol = 1;
        int step = tall ? 38 : 25;
        int shown = 0;
        for (int i = 0; i < a->ntasks && shown < percol * (wide ? 2 : 1); i++) {
            if (a->tasks[i].done && !show_done) continue;
            int cc = wide ? shown / percol : 0, rr = wide ? shown % percol : shown;
            int cx0 = tx + cc * (colw + 22), ly = top + 26 + rr * step;
            if (a->tasks[i].done) {
                /* Done task: filled box with a tick in the card colour. */
                gfx_fill(g, cx0, ly + 2, 14, 14, sub);
                gfx_line(g, cx0 + 3, ly + 9, cx0 + 6, ly + 12, 2, bg);
                gfx_line(g, cx0 + 6, ly + 12, cx0 + 11, ly + 5, 2, bg);
                gfx_text_ellipsis(g, F_REG, tall ? 15 : 14, cx0 + 22, ly + (tall ? 17 : 15), colw - 22, sub, a->tasks[i].title);
            } else {
                gfx_frame(g, cx0, ly + 1, 14, 14, 2, sub);
                gfx_text_ellipsis(g, F_REG, tall ? 15 : 14, cx0 + 22, ly + (tall ? 17 : 15), colw - 22, ink, a->tasks[i].title);
            }
            shown++;
        }
        if (shown == 0 && a->ntasks == 0) {
            draw_wrap(g, F_BOLD, 16, tx, top + 26, tw, 19, 2, ink, T(a, "Aucune tâche en attente"));
        } else if (shown == 0) {
            int used = draw_wrap(g, F_BOLD, 16, tx, top + 26, tw, 19, 2, ink, T(a, "Tout est fait"));
            draw_wrap(g, F_REG, 13, tx, top + 26 + used * 19 + 4, tw, 17, 2, sub, T(a, "Aucune tâche en attente"));
        } else {
            char cnt[64];
            snprintf(cnt, sizeof(cnt), "%d %s", pending,
                     T(a, pending > 1 ? "tâches à faire" : "tâche à faire"));
            gfx_text_ellipsis(g, F_REG, 12, tx, y + h - 12, tw, sub, cnt);
        }
        return;
    }
    /* HW_AGENDA */
    gfx_text_ellipsis(g, F_BOLD, 12, tx, top + 14, tw, sub, T(a, "AGENDA"));
    if (a->nevents > 0) {
        int wide = w >= 300 && !tall;
        int want = a->wg_opt[HW_AGENDA];
        if (want < 1) want = 1;
        if (want > 3) want = 3;
        if (tall && want < 5) want += 2;
        if (wide && want < 4) want += 2;
        int shown = 0;
        if (wide) {
            /* Wide card: events in two columns of two rows. */
            int colw = (tw - 18) / 2;
            for (int i = 0; i < a->nevents && shown < want; i++) {
                int cx0 = tx + (shown / 2) * (colw + 18);
                int ly = top + 22 + (shown % 2) * 44;
                gfx_text_ellipsis(g, F_BOLD, 14, cx0, ly + 16, colw, ink, a->events[i].title);
                gfx_text_ellipsis(g, F_REG, 12, cx0, ly + 34, colw, sub, a->events[i].when);
                shown++;
            }
        } else if (tall) {
            /* Tall single-column card: up to five events, one per block. */
            int ly = top + 22;
            for (int i = 0; i < a->nevents && shown < want; i++) {
                gfx_text_ellipsis(g, F_BOLD, 16, tx, ly + 18, tw, ink, a->events[i].title);
                gfx_text_ellipsis(g, F_REG, 12, tx, ly + 34, tw, sub, a->events[i].when);
                ly += 46;
                shown++;
            }
        } else {
            /* Small 1x1 card: compact rows so 1, 2 or 3 events fit cleanly. */
            int nfit = want >= 3 ? 3 : want;
            int step = nfit >= 3 ? 25 : 33;
            int ly = top + (nfit >= 3 ? 17 : 21);
            for (int i = 0; i < a->nevents && shown < nfit; i++) {
                gfx_text_ellipsis(g, F_BOLD, nfit >= 3 ? 12 : 13, tx, ly + 12, tw, ink, a->events[i].title);
                gfx_text_ellipsis(g, F_REG, nfit >= 3 ? 10 : 11, tx, ly + (nfit >= 3 ? 23 : 26), tw, sub, a->events[i].when);
                ly += step;
                shown++;
            }
        }
        if (a->nevents > 1) {
            char cnt[64];
            snprintf(cnt, sizeof(cnt), "%d %s", a->nevents,
                     T(a, a->nevents > 1 ? "événements à venir" : "événement à venir"));
            gfx_text_ellipsis(g, F_REG, 12, tx, y + h - 12, tw, sub, cnt);
        }
    } else {
        int used = draw_wrap(g, F_BOLD, 16, tx, top + 26, tw, 19, 2, ink, T(a, "Rien de prévu"));
        draw_wrap(g, F_REG, 13, tx, top + 26 + used * 19 + 4, tw, 17, 2, sub, T(a, "Aucun événement à venir"));
    }
}

/* Flame icon for the reading streak (radius r around cx, cy). */
static void draw_flame_icon(Gfx *g, int cx, int cy, int r, uint8_t fg, uint8_t bg)
{
    for (int y = -r; y <= r; y++) {
        float fy = (float)y / (float)r; /* -1 top, +1 bottom */
        float half;
        if (fy < 0.15f)
            half = 0.72f * (fy + 1.0f) / 1.15f;          /* pointed top */
        else if (fy < 0.8f)
            half = 0.72f - 0.32f * (fy - 0.15f) / 0.65f; /* round belly */
        else
            half = 0.32f * (1.0f - (fy - 0.8f) / 0.2f); /* rounded bottom */
        if (half <= 0.02f)
            continue;
        int lean = (int)(-0.25f * fy * (float)r);
        int w = (int)(half * (float)r + 0.5f);
        gfx_fill(g, cx + lean - w, cy + y, w * 2 + 1, 1, fg);
        /* Inner cut: a small drop in the card colour. */
        if (fy > 0.05f && fy < 0.72f) {
            float t = (fy - 0.05f) / 0.67f;
            int iw = (int)(0.28f * (float)r * sinf(3.14159f * t) + 0.5f);
            if (iw > 0)
                gfx_fill(g, cx + lean + r / 5 - iw, cy + y, iw * 2 + 1, 1, bg);
        }
    }
}

/* Trophy cup icon (radius r around cx, cy): bowl, two handles, stem and base. */
static void draw_trophy_icon(Gfx *g, int cx, int cy, int r, uint8_t fg)
{
    int u = r >= 10 ? 2 : 1; /* bar thickness */
    int bw = r * 11 / 10;    /* bowl half-width at the top */
    int top = cy - r;
    int bowl_h = r * 11 / 10;
    /* Handles: small squared loops on both sides of the bowl. */
    int hw = r * 5 / 10 + 1;
    int hy = top + r / 5;
    int hh = bowl_h * 5 / 10;
    for (int side = -1; side <= 1; side += 2) {
        int x0 = cx + side * (bw - u + 1);
        int x1 = cx + side * (bw + hw);
        int xa = x0 < x1 ? x0 : x1, xb = x0 < x1 ? x1 : x0;
        gfx_fill(g, xa, hy, xb - xa + u, u, fg);
        gfx_fill(g, xa, hy + hh - u, xb - xa + u, u, fg);
        gfx_fill(g, side < 0 ? xa : xb - u + 1, hy, u, hh, fg);
    }
    /* Bowl: solid, narrowing towards the stem. */
    for (int y = 0; y < bowl_h; y++) {
        float t = (float)y / (float)(bowl_h - 1);
        int half = (int)((float)bw * (1.0f - 0.72f * t * t));
        gfx_fill(g, cx - half, top + y, half * 2 + 1, 1, fg);
    }
    /* Stem and base. */
    int sw = r >= 10 ? 4 : 2;
    int stem_h = r / 3 + 1;
    gfx_fill(g, cx - sw / 2, top + bowl_h, sw, stem_h, fg);
    int by = top + bowl_h + stem_h;
    int b1 = r * 4 / 10 + 1;
    int b2 = r * 7 / 10 + 1;
    gfx_fill(g, cx - b1, by, b1 * 2 + 1, 1, fg);
    gfx_fill(g, cx - b2, cy + r - u + 1, b2 * 2 + 1, u, fg);
}

/* "Menu · Options" plain text, top right on Home and Mes livres. It is only a
 * hint: it never takes focus and Select does nothing on it. The Menu key opens
 * the options menu (Personnaliser on Home). */
static void draw_menu_link(App *a, Gfx *g, int base)
{
    const Theme *t = theme(a);
    const char *label = T(a, "Menu \xC2\xB7 Options");
    int tw = gfx_text_w(g, F_BOLD, 16, label);
    gfx_text(g, F_BOLD, 16, MENU_LINK_X - tw, base, t->ink, label);
}

/* Streak / trophies card on Home, below the customize text: the reading
 * streak (flame + days) on top, the unlocked trophies below. */
static void draw_home_streak(App *a, Gfx *g, int selected, int oy)
{
    const Theme *t = theme(a);
    int x = HOME_SIDE_X, y = HOME_STREAK_Y + oy, w = HOME_SIDE_W, h = HOME_STREAK_H;
    uint8_t bg = selected ? t->sel_bg : t->bar_bg;
    uint8_t fg = selected ? t->sel_ink : t->ink;
    uint8_t sub = selected ? t->sel_sub : t->sub;
    draw_round_rect(g, x, y, w, h, 12, selected ? 2 : 1, selected ? t->sel_bg : t->line, bg);
    gfx_text(g, F_BOLD, 12, x + 18, y + 24, sub, T(a, "S\xC3\x89RIE"));
    draw_flame_icon(g, x + 32, y + 54, 13, fg, bg);
    char num[16];
    snprintf(num, sizeof(num), "%d", a->streak);
    gfx_text(g, F_BOLD, 34, x + 54, y + 66, fg, num);
    int nw = gfx_text_w(g, F_BOLD, 34, num);
    gfx_text(g, F_REG, 14, x + 54 + nw + 8, y + 64, sub, T(a, a->streak > 1 ? "jours" : "jour"));
    gfx_fill(g, x + 18, y + 80, w - 36, 1, selected ? t->sel_track : t->line);
    draw_trophy_icon(g, x + 32, y + 95, 9, fg);
    char tr[48];
    snprintf(tr, sizeof(tr), "%d/%d %s", a->trophies_unlocked, TROPHY_COUNT, T(a, "troph\xC3\xA9" "es"));
    gfx_text_ellipsis(g, F_BOLD, 14, x + 54, y + 100, w - 62, fg, tr);
}

static void draw_home(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    const AppModel *m = &a->m;
    int oy = -a->scroll; /* content offset: the whole page scrolls */
    int ch = home_content_h(a);
    gfx_fill(g, 0, HOME_TOP, SCREEN_W, HOME_VIEW_H, t->bg);

    /* Top third, on the left: big clock, date and greeting (or the widgets title). */
    FontStyle hs = SV(a, CAT_APPEARANCE, A_FONT) == 0 ? F_SERIF : F_BOLD;
    char time_buf[32];
    time_text(a, time_buf, sizeof(time_buf));
    gfx_text(g, F_BOLD, 64, 28, 138 + oy, t->ink, time_buf);
    char date_buf[48];
    date_text(a, date_buf, sizeof(date_buf));
    gfx_text_ellipsis(g, F_REG, 21, 30, 176 + oy, 330, t->sub, date_buf);

    int kinds[HW_COUNT];
    home_widgets(a, kinds);
    int count = home_widget_count(a);
    draw_home_streak(a, g, a->sub != SUB_CUSTOMIZE && a->sel == home_streak_slot(count), oy);
    draw_menu_link(a, g, MENU_LINK_Y + oy);

    int hour = minutes_now(a) / 60;
    const char *greet;
    if (hour >= 22 || hour < 5)
        greet = T(a, "Bonne nuit");
    else if (hour < 12)
        greet = T(a, a->user_name[0] ? "Bonjour" : "Bon matin");
    else
        greet = T(a, "Bonjour");
    char greeting[128];
    if (a->user_name[0])
        snprintf(greeting, sizeof(greeting), "%s, %s", greet, a->user_name);
    else
        snprintf(greeting, sizeof(greeting), "%s", greet);
    gfx_text_ellipsis(g, hs, 34, 28, 240 + oy, 330, t->ink, greeting);

    /* Rounded reading frame: cover, "Continue reading", progress and four stats.
     * At rest its outline is the same gray as the widget cards; focused, the
     * whole frame fills black like a selected widget. */
    Book *pick = home_book(a);
    int sel0 = a->sub != SUB_CUSTOMIZE && a->sel == 0;
    int fy = HOME_FRAME_Y + oy;
    uint8_t ink = sel0 ? t->sel_ink : t->ink;
    uint8_t sub = sel0 ? t->sel_sub : t->sub;
    uint8_t track = sel0 ? t->sel_track : t->track;
    draw_round_rect(g, HOME_PAD, fy, 560, home_frame_h(a), 22, sel0 ? 3 : 2, sel0 ? t->sel_bg : t->line,
                    sel0 ? t->sel_bg : t->bg);

    if (a->home_cover)
        draw_home_cover(a, g, pick, 38, 284 + oy, 108, 152, ink, sel0 ? t->sel_bg : t->bar_bg, sub);

    int cx = a->home_cover ? 162 : 38, cw = a->home_cover ? 402 : 524;
    gfx_text(g, F_BOLD, 15, cx, 298 + oy, sub, T(a, "Continuer \xC3\xA0 lire"));
    gfx_text_ellipsis(g, hs, 25, cx, 332 + oy, cw, ink, pick ? pick->title : T(a, "Choisir un livre"));
    gfx_text_ellipsis(g, F_REG, 17, cx, 358 + oy, cw, sub,
                      pick ? pick->author : T(a, "Aucun livre en cours de lecture"));
    int pct = pick ? pick->progress : 0;
    if (pct < 0)
        pct = 0;
    if (pct > 100)
        pct = 100;
    draw_round_rect(g, cx, 374 + oy, cw, 8, 4, 0, track, track);
    if (pct > 0) {
        int fw = cw * pct / 100;
        if (fw < 8)
            fw = 8;
        draw_round_rect(g, cx, 374 + oy, fw, 8, 4, 0, ink, ink);
    }
    char pct_buf[16];
    snprintf(pct_buf, sizeof(pct_buf), "%d %%", pct);
    gfx_text(g, F_BOLD, 18, cx, 406 + oy, ink, pct_buf);
    if (pick) {
        char tb[24], buf[64];
        int rem = 0;
        if (pick->total_pages > 0)
            rem = ((pick->total_pages * (100 - pct) / 100) * rd_sec_per_page(a) + 59) / 60;
        fmt_duration(a, rem, tb, sizeof(tb));
        snprintf(buf, sizeof(buf), T(a, rem <= 1 ? "%s restante" : "%s restantes"), tb);
        int rw = gfx_text_w(g, F_REG, 15, buf);
        gfx_text(g, F_REG, 15, cx + cw - rw, 406 + oy, sub, buf);
    }

    if (a->home_stats) {
        /* Four statistics boxes: reading time, pages read, words read and the
         * pages left in the book shown above. */
        int total_pct = 0;
        for (int i = 0; i < m->nbooks; i++) {
            int p = a->books[i].progress;
            if (p < 0)
                p = 0;
            if (p > 100)
                p = 100;
            total_pct += p;
        }
        char val[4][24];
        (void)total_pct;
        fmt_duration(a, a->stat_minutes, val[0], sizeof(val[0]));
        fmt_count(a->stat_pages, val[1], sizeof(val[1]));
        fmt_count(a->stat_words, val[2], sizeof(val[2]));
        if (pick && pick->total_pages > 0) {
            int leftp = pick->total_pages * (100 - pct) / 100;
            if (leftp < 0)
                leftp = 0;
            snprintf(val[3], sizeof(val[3]), "%d", leftp);
        } else {
            snprintf(val[3], sizeof(val[3]), "\xE2\x80\x94");
        }
        static const char *stat_labels[4] = {"Temps de lecture", "Pages lues", "Mots lus", "Pages restantes"};
        for (int i = 0; i < 4; i++)
            draw_home_stat(g, t, 38 + i * 133, 452 + oy, 123, 84, sel0, val[i], T(a, stat_labels[i]));
    }

    /* Widgets on their free grid, with their own width and height; the
     * selection (or the widget being moved) is drawn on the widget. In the
     * customize window the page below stays at rest (no selection). */
    int nosel = a->sub == SUB_CUSTOMIZE;
    for (int i = 0; i < count; i++) {
        int kind = kinds[i];
        int wx, gy, bw, bh;
        home_widget_box(a, kind, &wx, &gy, &bw, &bh);
        int sy = gy + oy;
        if (sy + bh < HOME_TOP || sy > TAB_Y)
            continue;
        int selected = !nosel && a->sel == i + 1;
        if (selected)
            draw_round_rect(g, wx - 2, sy - 2, bw + 4, bh + 4, 16, 1, t->sel_bg, t->sel_bg);
        draw_home_widget(a, g, kind, wx, sy, bw, bh, selected);
    }
    if (a->wg_move >= 0) {
        /* Move mode hint: the widget is dropped with Select, Back puts it back. */
        const char *hint = T(a, "Flèches : déplacer · Select : poser · Retour : annuler");
        int hw = gfx_text_w(g, F_REG, 13, hint);
        draw_round_rect(g, SCREEN_W / 2 - hw / 2 - 12, TAB_Y - 42, hw + 24, 28, 8, 1, t->sel_bg, t->sel_bg);
        gfx_text(g, F_REG, 13, SCREEN_W / 2 - hw / 2, TAB_Y - 22, t->sel_ink, hint);
    }

    /* Thin scrollbar on the right when the page continues below the screen. */
    draw_scrollbar(t, g, a->scroll, ch - HOME_TOP, HOME_VIEW_H, HOME_TOP, TAB_Y - 2);

    /* Redraw the top bar over the content that scrolled under it. */
    if (a->scroll > 0) {
        gfx_fill(g, 0, 0, SCREEN_W, HOME_TOP, t->bg);
        draw_status(a, g);
    }
}

/* ---- page: Mes livres ---- */

static void draw_cover(Gfx *g, int x, int y, int w, int h, uint8_t fg, uint8_t bg)
{
    gfx_fill(g, x, y, w, h, bg);
    gfx_frame(g, x, y, w, h, 2, fg);
    gfx_fill(g, x + 5, y + 7, w - 10, 2, fg);
    gfx_fill(g, x + 5, y + 12, w - 16, 2, fg);
}

/* Folder icon: tab on the top left, body below (filled silhouette). */
static void draw_folder_icon(Gfx *g, int x, int y, int w, int h, uint8_t fg)
{
    int tab_w = w * 45 / 100, tab_h = h * 28 / 100;
    if (tab_h < 3)
        tab_h = 3;
    gfx_fill(g, x, y, tab_w, tab_h + 2, fg);
    gfx_fill(g, x, y + tab_h, w, h - tab_h, fg);
}

/* Folder row of Mes livres: folder icon on the left, name, book count on the right. */
static void draw_folder_row(App *a, Gfx *g, int y, int row_h, const char *name, int count, int selected)
{
    const Theme *t = theme(a);
    uint8_t bg = selected ? t->sel_bg : t->bg;
    uint8_t ink = selected ? t->sel_ink : t->ink;
    uint8_t sub = selected ? t->sel_sub : t->sub;
    gfx_fill(g, 0, y, SCREEN_W, row_h, bg);
    int fw = 38, fh = 28;
    if (row_h < 60) {
        fw = 30;
        fh = 22;
    }
    draw_folder_icon(g, 26, y + (row_h - fh) / 2, fw, fh, ink);
    int base = y + row_h / 2 + 7;
    char cnt[48];
    snprintf(cnt, sizeof(cnt), "%d %s", count, T(a, count > 1 ? "livres" : "livre"));
    int cw = gfx_text_w(g, F_REG, 15, cnt);
    gfx_text(g, F_REG, 15, 572 - cw, base, sub, cnt);
    int tx = row_h < 60 ? 68 : 78;
    int tw = 572 - cw - 20 - tx;
    if (tw < 80)
        tw = 80;
    gfx_text_ellipsis(g, F_BOLD, row_h < 60 ? 19 : 21, tx, base, tw, ink, name);
    if (!selected)
        gfx_fill(g, 0, y + row_h - 1, SCREEN_W, 1, t->line);
}

static void draw_book_row(App *a, Gfx *g, int y, int row_h, const Book *b, int selected)
{
    const Theme *t = theme(a);
    uint8_t bg = selected ? t->sel_bg : t->bg;
    uint8_t ink = selected ? t->sel_ink : t->ink;
    uint8_t sub = selected ? t->sel_sub : t->sub;
    int covers = SV(a, CAT_LIBRARY, L_COVERS);
    int small = row_h < 80;

    gfx_fill(g, 0, y, SCREEN_W, row_h, bg);
    int tx = 28;
    if (covers) {
        static const int CW[3] = {32, 40, 48};
        int cw = CW[(SV(a, CAT_LIBRARY, L_COVERSIZE) & 3) % 3];
        int ch = cw * 7 / 5;
        if (ch > row_h - 8)
            ch = row_h - 8;
        if (ch > 16) {
            if (!draw_book_cover_img(a, g, b, 24, y + (row_h - ch) / 2, cw, ch, ink, bg))
                draw_cover(g, 24, y + (row_h - ch) / 2, cw, ch, ink, bg);
            tx = 24 + cw + 14;
        }
    }
    int title_base = small ? y + row_h / 2 + 1 : y + row_h / 2 - 6;
    int author_base = small ? y + row_h - 8 : y + row_h / 2 + 20;
    /* Right of the title: progress and, when enabled, reading duration. */
    char right[48];
    int bi = (int)(b - a->books);
    int spent = (bi >= 0 && bi < MAX_BOOKS) ? a->bk_minutes[bi] : 0;
    if (a->lib_duration && spent > 0) {
        char dur[24];
        fmt_duration(a, spent, dur, sizeof(dur));
        snprintf(right, sizeof(right), "%d %% \xC2\xB7 %s", b->progress, dur);
    } else {
        snprintf(right, sizeof(right), "%d %%", b->progress);
    }
    int pw = gfx_text_w(g, F_REG, 15, right);
    gfx_text(g, F_REG, 15, 572 - pw, title_base, sub, right);
    int tmax = 572 - pw - 14 - tx;
    if (tmax > 400)
        tmax = 400;
    if (tmax < 80)
        tmax = 80;
    gfx_text_ellipsis(g, F_BOLD, small ? 18 : 21, tx, title_base, tmax, ink, b->title);
    int stars_abs = 572 - (4 * (small ? 11 : 16) + 2 * (small ? 4 : 6));
    int atmax = stars_abs - (b->favorite ? 18 : 6) - tx;
    if (small && atmax < tmax)
        tmax = atmax;
    gfx_text_ellipsis(g, F_REG, small ? 13 : 16, tx, author_base, tmax, ink, b->author);
    if (small) {
        /* Compact star rating on the bottom line of a short row. */
        int sy = author_base - 4;
        if (b->favorite)
            draw_heart(g, stars_abs - 10, sy, 5, ink);
        draw_stars(g, stars_abs, sy, b->rating, 4, 11, ink, bg);
    }

    if (!small) {
        /* Star rating and favorite heart on the bottom line, under the progress bar. */
        int sy = y + row_h - 16;
        int sw = 4 * 16 + 2 * 6;
        int sx = 572 - sw;
        if (b->favorite)
            draw_heart(g, sx - 15, sy, 7, ink);
        draw_stars(g, sx, sy, b->rating, 6, 16, ink, bg);
        int bx = 452, by = y + row_h / 2 + 10, bw = 120, bh = 6;
        gfx_fill(g, bx, by, bw, bh, selected ? t->sel_track : t->track);
        int fw = bw * b->progress / 100;
        if (fw > 0)
            gfx_fill(g, bx, by, fw, bh, ink);

        /* Library badges: collection, folder, tags, favorite. */
        char badges[128] = "";
        int any = 0;
        if (SV(a, CAT_LIBRARY, L_COLLECTIONS) && b->collection) {
            snprintf(badges + strlen(badges), sizeof(badges) - strlen(badges), "%s%s",
                     any ? " \xC2\xB7 " : "", b->collection);
            any = 1;
        }
        char fnames[80];
        book_folders_label(a, b, fnames, sizeof(fnames));
        if (SV(a, CAT_LIBRARY, L_FOLDERS) && fnames[0]) {
            snprintf(badges + strlen(badges), sizeof(badges) - strlen(badges), "%s%s",
                     any ? " \xC2\xB7 " : "", fnames);
            any = 1;
        }
        if (SV(a, CAT_LIBRARY, L_TAGS) && b->tags) {
            snprintf(badges + strlen(badges), sizeof(badges) - strlen(badges), "%s%s",
                     any ? " \xC2\xB7 " : "", b->tags);
            any = 1;
        }
        if (SV(a, CAT_LIBRARY, L_FAVORITES) && b->favorite) {
            snprintf(badges + strlen(badges), sizeof(badges) - strlen(badges), "%s%s",
                     any ? " \xC2\xB7 " : "", T(a, "Favori"));
            any = 1;
        }
        if (any) {
            int bw = sx - 22 - tx;
            if (bw > 120)
                gfx_text_ellipsis(g, F_REG, 13, tx, y + row_h - 12, bw, sub, badges);
        }
    }
    if (!selected)
        gfx_fill(g, 0, y + row_h - 1, SCREEN_W, 1, t->line);
}

static void draw_books(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    char sub[96];
    int list[MAX_BOOKS];
    int n = build_book_list(a, list);
    int vis = books_vis(a);
    int grid = SV(a, CAT_LIBRARY, L_LAYOUT) == 1;
    int nf = lib_nf(a);
    int nitems = nf + n; /* folders, then books; the search bar is row 0 */

    int flt = SV(a, CAT_LIBRARY, L_FILTER);
    if (a->lib_folder >= 0) {
        /* Inside a folder: the heading takes the folder name. */
        snprintf(sub, sizeof(sub), "%d %s", n, T(a, n > 1 ? "livres" : "livre"));
        draw_heading_raw(a, g, folder_name(a, a->lib_folder), sub, 340);
    } else {
        if (a->lib_query[0])
            snprintf(sub, sizeof(sub), "%d %s \xC2\xB7 %s", n, T(a, n > 1 ? "livres" : "livre"), T(a, "Recherche"));
        else if (flt > 0 && flt < (int)N_ITEMS(OPT_FILTER))
            snprintf(sub, sizeof(sub), "%d %s \xC2\xB7 %s", n, T(a, n > 1 ? "livres" : "livre"),
                     T(a, OPT_FILTER[flt]));
        else
            snprintf(sub, sizeof(sub), "%d %s", a->m.nbooks, T(a, a->m.nbooks > 1 ? "livres" : "livre"));
        draw_heading(a, g, "Mes livres", sub);
    }
    draw_menu_link(a, g, MENU_LINK_Y);

    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    draw_search_bar(a, g, CONTENT_TOP + 4); /* always available on Mes livres */
    int top = CONTENT_TOP + 54;
    if (SV(a, CAT_LIBRARY, L_HISTORY)) {
        const char *last = "";
        if (a->rd_saved_book >= 0 && a->rd_saved_book < a->m.nbooks)
            last = a->books[a->rd_saved_book].title;
        else {
            for (int i = 0; i < a->m.nbooks; i++)
                if (a->books[a->order[i]].progress > 0 && a->books[a->order[i]].progress < 100) {
                    last = a->books[a->order[i]].title;
                    break;
                }
        }
        char line[160];
        snprintf(line, sizeof(line), "%s : %s", T(a, "Dernier lu"), last[0] ? last : "-");
        gfx_text_ellipsis(g, F_REG, 15, 24, top + 20, 552, t->sub, line);
        top += 32;
    }
    if (nitems == 0) {
        const char *msg;
        if (a->lib_query[0])
            msg = T(a, "Aucun livre trouv\xC3\xA9.");
        else if (a->lib_folder >= 0)
            msg = T(a, "Aucun livre dans ce dossier.");
        else
            msg = T(a, "Aucun livre trouv\xC3\xA9 dans documents.");
        gfx_text(g, F_REG, 18, 28, top + 50, t->sub, msg);
        return;
    }

    int bottom = CONTENT_BOT;
    if (grid) {
        /* Grid: folder rows on top, then 3 covers per row. */
        int cols = BOOKS_GRID_COLS;
        int gtop = top;
        if (nf > 0) {
            /* Compact folder rows when there are many, so the grid keeps room. */
            int frh = nf > 4 ? 44 : FOLDER_ROW_H;
            for (int i = 0; i < nf; i++)
                draw_folder_row(a, g, top + i * frh, frh, a->folders[i], folder_book_count(a, i), a->sel == 1 + i);
            gtop = top + nf * frh;
        }
        int rows = (vis + cols - 1) / cols;
        int cell_w = SCREEN_W / cols;
        int cell_h = (bottom - gtop) / rows;
        static const int CH[3] = {100, 130, 160};
        int ch = CH[SV(a, CAT_LIBRARY, L_COVERSIZE) % 3];
        int extra = 15 + (a->lib_duration ? 17 : 0);
        if (ch > cell_h - 44 - extra)
            ch = cell_h - 44 - extra;
        int cw = ch * 5 / 7;
        for (int cell = 0; cell < vis; cell++) {
            int idx = a->scroll + cell;
            if (idx >= n)
                break;
            const Book *b = &a->books[list[idx]];
            int r = cell / cols, c = cell % cols;
            int cx = c * cell_w + cell_w / 2;
            int cy = gtop + r * cell_h;
            int selected = a->sel == 1 + nf + idx;
            uint8_t bg = selected ? t->sel_bg : t->bg;
            uint8_t ink = selected ? t->sel_ink : t->ink;
            uint8_t subc = selected ? t->sel_sub : t->sub;
            if (selected)
                gfx_fill(g, c * cell_w + 2, cy + 2, cell_w - 4, cell_h - 4, bg);
            if (!draw_book_cover_img(a, g, b, cx - cw / 2, cy + (cell_h - ch - 26 - extra) / 2, cw, ch, ink, bg))
                draw_cover(g, cx - cw / 2, cy + (cell_h - ch - 26 - extra) / 2, cw, ch, ink, bg);
            int ty = cy + (cell_h - ch - 26 - extra) / 2 + ch + 20;
            int tw_avail = cell_w - 16;
            gfx_text_ellipsis(g, F_REG, 13, c * cell_w + 8, ty, tw_avail, ink, b->title);
            draw_stars(g, c * cell_w + 8, ty + 13, b->rating, 4, 11, ink, bg);
            if (b->favorite)
                draw_heart(g, c * cell_w + cell_w - 20, ty + 13, 6, ink);
            if (a->lib_duration && a->bk_minutes[list[idx]] > 0) {
                char dur[24];
                fmt_duration(a, a->bk_minutes[list[idx]], dur, sizeof(dur));
                gfx_text_ellipsis(g, F_REG, 12, c * cell_w + 8, ty + 32, tw_avail, subc, dur);
            }
            if (selected)
                gfx_frame(g, c * cell_w + 2, cy + 2, cell_w - 4, cell_h - 4, 2, subc);
        }
        int last_row = (n + cols - 1) / cols;
        draw_scrollbar(t, g, a->scroll / cols, last_row, grid_rows_vis(a), gtop, bottom);
        return;
    }

    /* List: folder rows first, then the books. Rows keep the height of a full
     * list page, so a few folders never stretch over the whole screen. */
    int fit = vis;
    int row_h = (bottom - top) / fit;
    for (int row = 0; row < fit; row++) {
        int idx = a->scroll + row;
        if (idx >= nitems)
            break;
        int y = top + row * row_h;
        int selrow = a->sel == 1 + idx;
        if (idx < nf)
            draw_folder_row(a, g, y, row_h, a->folders[idx], folder_book_count(a, idx), selrow);
        else
            draw_book_row(a, g, y, row_h, &a->books[list[idx - nf]], selrow);
    }
    draw_scrollbar(t, g, a->scroll, nitems, fit, top, bottom);
}

/* Mes livres customization menu: duration, covers, layout, sort and filter. */
static void draw_books_customize(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    draw_heading(a, g, "Personnaliser mes livres", "Select : modifier \xC2\xB7 Retour : mes livres");
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    static const char *labels[BC_COUNT] = {"Afficher la dur\xC3\xA9" "e", "Afficher la couverture", "Forme", "Tri", "Filtre"};
    for (int i = 0; i < BC_COUNT; i++) {
        int y = CONTENT_TOP + i * CONTENT_H / BC_COUNT;
        int h = CONTENT_TOP + (i + 1) * CONTENT_H / BC_COUNT - y;
        int mid = y + h / 2;
        int selected = i == a->sel;
        uint8_t bg = selected ? t->sel_bg : t->bg;
        uint8_t ink = selected ? t->sel_ink : t->ink;
        uint8_t subc = selected ? t->sel_sub : t->sub;
        gfx_fill(g, 0, y, SCREEN_W, h, bg);
        if (i == BC_DURATION || i == BC_COVER) {
            int on = i == BC_DURATION ? a->lib_duration : SV(a, CAT_LIBRARY, L_COVERS);
            gfx_text_ellipsis(g, F_BOLD, 19, 28, mid + 7, 490, ink, T(a, labels[i]));
            draw_check(g, 546, mid - 13, 26, on, ink, bg);
        } else {
            /* Choice rows end with a chevron: Select opens a submenu. */
            const char *val = NULL;
            if (i == BC_LAYOUT || i == BC_SORT || i == BC_FILTER)
                val = T(a, bc_options(i)[SV(a, CAT_LIBRARY, bc_setting_row(i)) % bc_option_count(i)]);
            int vw = val ? gfx_text_w(g, F_REG, 17, val) : 0;
            int lw = 544 - vw - (val ? 18 : 0) - 14 - 28;
            if (lw < 80)
                lw = 80;
            gfx_text_ellipsis(g, F_BOLD, 19, 28, mid + 7, lw, ink, T(a, labels[i]));
            if (val)
                gfx_text(g, F_REG, 17, 544 - vw, mid + 7, subc, val);
            draw_chevron(g, 556, mid, subc);
        }
        if (!selected)
            gfx_fill(g, 0, y + h - 1, SCREEN_W, 1, t->line);
    }
}

/* Folder checklist ("Ajouter des livres"): tick the books to put in the folder. */
static void draw_folder_books(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    draw_heading_raw(a, g, folder_name(a, a->folder_target), "Select : cocher \xC2\xB7 Retour : enregistrer", 552);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    for (int row = 0; row < FOLDER_VIS; row++) {
        int idx = a->scroll + row;
        if (idx >= a->m.nbooks)
            break;
        int bi = a->order[idx]; /* same order as the library */
        const Book *b = &a->books[bi];
        int y = CONTENT_TOP + row * CONTENT_H / FOLDER_VIS;
        int h = CONTENT_TOP + (row + 1) * CONTENT_H / FOLDER_VIS - y;
        int mid = y + h / 2;
        int selected = idx == a->sel;
        uint8_t bg = selected ? t->sel_bg : t->bg;
        uint8_t ink = selected ? t->sel_ink : t->ink;
        uint8_t subc = selected ? t->sel_sub : t->sub;
        gfx_fill(g, 0, y, SCREEN_W, h, bg);
        draw_check(g, 28, mid - 13, 26, a->folder_marks[bi], ink, bg);
        gfx_text_ellipsis(g, F_BOLD, 19, 70, mid - 3, 500, ink, b->title);
        gfx_text_ellipsis(g, F_REG, 14, 70, mid + 19, 500, subc, b->author);
        if (!selected)
            gfx_fill(g, 0, y + h - 1, SCREEN_W, 1, t->line);
    }
    draw_scrollbar(t, g, a->scroll, a->m.nbooks, FOLDER_VIS, CONTENT_TOP, CONTENT_BOT);
}

/* Folder picker of a book ("Ajouter au dossier"): tick one or more folders;
 * the Annuler and Ajouter buttons sit below the list. */
static void draw_book_folders(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    const char *title = a->folder_book >= 0 && a->folder_book < a->m.nbooks ? a->books[a->folder_book].title : "";
    int nf = a->n_folders;
    draw_heading_raw(a, g, title, "Select : cocher", 552);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, TAB_Y - CONTENT_TOP, t->bg);
    int list_bot = 610;
    for (int row = 0; row < BKF_VIS; row++) {
        int idx = a->scroll + row;
        if (idx >= nf)
            break;
        int y = CONTENT_TOP + row * (list_bot - CONTENT_TOP) / BKF_VIS;
        int h = CONTENT_TOP + (row + 1) * (list_bot - CONTENT_TOP) / BKF_VIS - y;
        int mid = y + h / 2;
        int selected = idx == a->sel;
        uint8_t bg = selected ? t->sel_bg : t->bg;
        uint8_t ink = selected ? t->sel_ink : t->ink;
        uint8_t subc = selected ? t->sel_sub : t->sub;
        gfx_fill(g, 0, y, SCREEN_W, h, bg);
        draw_check(g, 28, mid - 13, 26, a->folder_pick[idx] != 0, ink, bg);
        draw_folder_icon(g, 74, mid - 13, 34, 26, ink);
        gfx_text_ellipsis(g, F_BOLD, 20, 124, mid + 7, 360, ink, a->folders[idx]);
        char cnt[48];
        int n = folder_book_count(a, idx);
        snprintf(cnt, sizeof(cnt), "%d %s", n, T(a, n > 1 ? "livres" : "livre"));
        int cw = gfx_text_w(g, F_REG, 15, cnt);
        gfx_text(g, F_REG, 15, 572 - cw, mid + 7, subc, cnt);
        if (!selected)
            gfx_fill(g, 0, y + h - 1, SCREEN_W, 1, t->line);
    }
    /* Action buttons: Annuler (left, nf + 1) and Ajouter (right, nf). */
    int bw = 264, bh = 56, by = 624;
    static const char *labels[2] = {"Annuler", "Ajouter"};
    for (int i = 0; i < 2; i++) {
        int bx = 24 + i * (bw + 24);
        int selected = a->sel == nf + (i == 0 ? 1 : 0);
        uint8_t bg = selected ? t->sel_bg : t->bar_bg;
        uint8_t fg = selected ? t->sel_ink : t->ink;
        draw_round_rect(g, bx, by, bw, bh, 12, selected ? 2 : 1, selected ? t->sel_bg : t->line, bg);
        const char *lbl = T(a, labels[i]);
        int tw = gfx_text_w(g, F_BOLD, 19, lbl);
        gfx_text(g, F_BOLD, 19, bx + (bw - tw) / 2, by + bh / 2 + 7, fg, lbl);
    }
}

/* ---- page: Apps ---- */

/* App icons, 2 px outline style in a 24x24 box around (cx, cy). */
static void draw_app_icon(Gfx *g, int id, int cx, int cy, uint8_t fg, uint8_t bg)
{
    switch (id) {
    case APP_AGENDA:
        gfx_frame(g, cx - 10, cy - 8, 20, 18, 2, fg);
        gfx_fill(g, cx - 6, cy - 11, 2, 6, fg);
        gfx_fill(g, cx + 4, cy - 11, 2, 6, fg);
        gfx_fill(g, cx - 10, cy - 3, 20, 2, fg);
        for (int r = 0; r < 2; r++)
            for (int c = 0; c < 3; c++)
                gfx_fill(g, cx - 6 + c * 5, cy + 2 + r * 5, 2, 2, fg);
        break;
    case APP_TACHES:
        for (int r = 0; r < 3; r++) {
            gfx_frame(g, cx - 10, cy - 8 + r * 7, 6, 6, 2, fg);
            gfx_fill(g, cx, cy - 5 + r * 7, 10, 2, fg);
        }
        break;
    case APP_BLOC_NOTES:
        gfx_frame(g, cx - 8, cy - 10, 16, 20, 2, fg);
        gfx_fill(g, cx - 4, cy - 5, 8, 2, fg);
        gfx_fill(g, cx - 4, cy, 8, 2, fg);
        gfx_fill(g, cx - 4, cy + 5, 5, 2, fg);
        break;
    case APP_CALC:
        gfx_frame(g, cx - 8, cy - 10, 16, 20, 2, fg);
        gfx_fill(g, cx - 5, cy - 7, 10, 4, fg);
        gfx_fill(g, cx - 5, cy, 3, 3, fg);
        gfx_fill(g, cx + 2, cy, 3, 3, fg);
        gfx_fill(g, cx - 5, cy + 5, 3, 3, fg);
        gfx_fill(g, cx + 2, cy + 5, 3, 3, fg);
        break;
    case APP_HORLOGE:
        gfx_arc(g, cx, cy, 10, 0, 360, 2, fg);
        gfx_fill(g, cx - 1, cy - 6, 2, 7, fg);
        gfx_fill(g, cx, cy - 1, 6, 2, fg);
        break;
    case APP_METEO:
        draw_weather_icon(g, WEATHER_SUN, cx, cy, fg, bg);
        break;
    case APP_BROWSER: /* globe: circle, equator and meridian */
        gfx_arc(g, cx, cy, 10, 0, 360, 2, fg);
        gfx_fill(g, cx - 10, cy - 1, 20, 2, fg);
        gfx_fill(g, cx - 1, cy - 10, 2, 20, fg);
        gfx_arc(g, cx, cy, 5, 0, 360, 1, fg);
        break;
    case APP_DICTIONARY: { /* book with the letter A */
        gfx_frame(g, cx - 9, cy - 10, 18, 20, 2, fg);
        gfx_fill(g, cx - 6, cy - 8, 2, 16, fg);
        int aw = gfx_text_w(g, F_BOLD, 13, "A");
        gfx_text(g, F_BOLD, 13, cx + 2 - aw / 2, cy + 5, fg, "A");
        break;
    }
    case APP_TRANSLATOR: { /* two boxes and a swap arrow */
        gfx_frame(g, cx - 12, cy - 10, 11, 9, 2, fg);
        gfx_frame(g, cx + 1, cy + 1, 11, 9, 2, fg);
        int aw = gfx_text_w(g, F_BOLD, 8, "A");
        gfx_text(g, F_BOLD, 8, cx - 7 - aw / 2, cy - 3, fg, "A");
        int bw = gfx_text_w(g, F_BOLD, 8, "B");
        gfx_text(g, F_BOLD, 8, cx + 6 - bw / 2, cy + 8, fg, "B");
        gfx_line(g, cx - 9, cy + 2, cx - 2, cy + 2, 2, fg);
        gfx_line(g, cx + 2, cy - 2, cx + 9, cy - 2, 2, fg);
        break;
    }
    case APP_WIKIPEDIA: {
        int ww = gfx_text_w(g, F_SERIF, 22, "W");
        gfx_text(g, F_SERIF, 22, cx - ww / 2, cy + 8, fg, "W");
        break;
    }
    case APP_WALLPAPER: /* framed picture: mountains and sun */
        gfx_frame(g, cx - 11, cy - 9, 22, 18, 2, fg);
        gfx_line(g, cx - 8, cy + 6, cx - 2, cy - 2, 2, fg);
        gfx_line(g, cx - 2, cy - 2, cx + 2, cy + 3, 2, fg);
        gfx_line(g, cx + 2, cy + 3, cx + 5, cy - 1, 2, fg);
        gfx_line(g, cx + 5, cy - 1, cx + 8, cy + 6, 2, fg);
        fill_circle(g, cx + 5, cy - 5, 2, fg);
        break;
    case APP_CHESS: /* king: cross, head, body, base */
        gfx_fill(g, cx - 1, cy - 12, 2, 6, fg);
        gfx_fill(g, cx - 3, cy - 10, 6, 2, fg);
        fill_circle(g, cx, cy - 3, 4, fg);
        for (int i = 0; i < 7; i++)
            gfx_fill(g, cx - 4 - i / 2, cy + 1 + i, 8 + i, 1, fg);
        gfx_fill(g, cx - 8, cy + 8, 16, 3, fg);
        break;
    case APP_SUDOKU: /* 3 x 3 grid */
        gfx_frame(g, cx - 10, cy - 10, 20, 20, 2, fg);
        gfx_fill(g, cx - 3, cy - 9, 1, 18, fg);
        gfx_fill(g, cx + 2, cy - 9, 1, 18, fg);
        gfx_fill(g, cx - 9, cy - 3, 18, 1, fg);
        gfx_fill(g, cx - 9, cy + 2, 18, 1, fg);
        break;
    case APP_MINES: { /* mine with spikes */
        gfx_line(g, cx - 9, cy, cx + 9, cy, 2, fg);
        gfx_line(g, cx, cy - 9, cx, cy + 9, 2, fg);
        gfx_line(g, cx - 6, cy - 6, cx + 6, cy + 6, 2, fg);
        gfx_line(g, cx - 6, cy + 6, cx + 6, cy - 6, 2, fg);
        fill_circle(g, cx, cy, 6, fg);
        fill_circle(g, cx - 2, cy - 2, 1, bg);
        break;
    }
    case APP_SNAKE: /* snake dots and food */
        fill_circle(g, cx - 8, cy + 5, 3, fg);
        fill_circle(g, cx - 4, cy + 1, 3, fg);
        fill_circle(g, cx, cy - 3, 3, fg);
        fill_circle(g, cx + 4, cy - 7, 3, fg);
        fill_circle(g, cx + 7, cy + 5, 3, fg);
        break;
    default:
        draw_trophy_icon(g, cx, cy - 1, 11, fg);
        break;
    }
}

static void draw_apps(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    char sub[64];
    int list[APP_COUNT];
    int n = apps_build(a, list);
    int vis = apps_vis(a);
    snprintf(sub, sizeof(sub), "%d %s", n, T(a, n > 1 ? "applications" : "application"));
    draw_heading(a, g, "Apps", sub);
    draw_menu_link(a, g, MENU_LINK_Y);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    if (n <= 0) {
        gfx_text(g, F_REG, 18, 28, CONTENT_TOP + 50, t->sub, T(a, "Aucune application"));
        return;
    }
    if (a->sel < 0)
        a->sel = 0;
    if (a->sel >= n)
        a->sel = n - 1;
    if (a->apps_layout == 1) {
        /* Grid: 2 columns of tiles with a large icon, the name and the description. */
        int cell_w = (SCREEN_W - 2 * 24 - (APPS_GRID_COLS - 1) * 16) / APPS_GRID_COLS;
        int cell_h = (CONTENT_H - (APPS_GRID_ROWS - 1) * 10) / APPS_GRID_ROWS;
        for (int cell = 0; cell < vis; cell++) {
            int idx = a->scroll + cell;
            if (idx >= n)
                break;
            int id = list[idx];
            int r = cell / APPS_GRID_COLS, c = cell % APPS_GRID_COLS;
            int x = 24 + c * (cell_w + 16);
            int y = CONTENT_TOP + r * (cell_h + 10);
            int selected = idx == a->sel;
            uint8_t bg = selected ? t->sel_bg : t->bar_bg;
            uint8_t ink = selected ? t->sel_ink : t->ink;
            uint8_t subc = selected ? t->sel_sub : t->sub;
            draw_round_rect(g, x, y, cell_w, cell_h, 12, selected ? 2 : 1, selected ? t->sel_bg : t->line, bg);
            int cx = x + cell_w / 2;
            draw_app_icon(g, id, cx, y + cell_h / 2 - 34, ink, bg);
            const char *name = T(a, APPS[id].name);
            int nw = gfx_text_w(g, F_BOLD, 20, name);
            if (nw > cell_w - 20)
                gfx_text_ellipsis(g, F_BOLD, 20, x + 10, y + cell_h / 2 + 22, cell_w - 20, ink, name);
            else
                gfx_text(g, F_BOLD, 20, cx - nw / 2, y + cell_h / 2 + 22, ink, name);
            if (a->apps_desc) {
                const char *desc = T(a, APPS[id].desc);
                int dw = gfx_text_w(g, F_REG, 14, desc);
                if (dw > cell_w - 20)
                    gfx_text_ellipsis(g, F_REG, 14, x + 10, y + cell_h / 2 + 46, cell_w - 20, subc, desc);
                else
                    gfx_text(g, F_REG, 14, cx - dw / 2, y + cell_h / 2 + 46, subc, desc);
            }
        }
        draw_scrollbar(t, g, a->scroll, n, vis, CONTENT_TOP, CONTENT_BOT);
        return;
    }
    for (int row = 0; row < vis; row++) {
        int idx = a->scroll + row;
        if (idx >= n)
            break;
        int id = list[idx];
        int y = CONTENT_TOP + row * CONTENT_H / vis;
        int h = CONTENT_TOP + (row + 1) * CONTENT_H / vis - y;
        int mid = y + h / 2;
        int selected = idx == a->sel;
        uint8_t bg = selected ? t->sel_bg : t->bg;
        uint8_t ink = selected ? t->sel_ink : t->ink;
        uint8_t subc = selected ? t->sel_sub : t->sub;
        gfx_fill(g, 0, y, SCREEN_W, h, bg);
        int tx = 28;
        if (a->apps_icons) {
            draw_app_icon(g, id, 48, mid, ink, bg);
            tx = 88;
        }
        if (a->apps_desc) {
            gfx_text_ellipsis(g, F_BOLD, 21, tx, mid - 4, 460, ink, T(a, APPS[id].name));
            gfx_text_ellipsis(g, F_REG, 16, tx, mid + 21, 460, subc, T(a, APPS[id].desc));
        } else {
            gfx_text_ellipsis(g, F_BOLD, 21, tx, mid + 7, 460, ink, T(a, APPS[id].name));
        }
        draw_chevron(g, 556, mid, subc);
        if (!selected)
            gfx_fill(g, 0, y + h - 1, SCREEN_W, 1, t->line);
    }
    draw_scrollbar(t, g, a->scroll, n, vis, CONTENT_TOP, CONTENT_BOT);
}

/* Help screen of the Apps menu (SUB_APPS_HELP): gestures and tips. */
static void draw_apps_help(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    static const char *const rows[6][2] = {
        {"Ouvrir une application", "Select : ouvrir · Menu : options"},
        {"Personnaliser l’affichage", "Icônes, descriptions, liste ou grille"},
        {"Choisir les applications visibles", "Menu · Options › Applications visibles"},
        {"Trier les applications", "Par défaut, A-Z ou Récents"},
        {"Applications en ligne", "Navigateur, Dictionnaire, Traducteur, Wikipédia : Wi-Fi requis"},
        {"Réinitialiser", "Restaure l’ordre et l’affichage par défaut"},
    };
    draw_heading(a, g, "Aide", "Astuces et gestes de la page Apps");
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    for (int i = 0; i < 6; i++) {
        int y = CONTENT_TOP + i * CONTENT_H / 6;
        int h = CONTENT_TOP + (i + 1) * CONTENT_H / 6 - y;
        int mid = y + h / 2;
        gfx_text_ellipsis(g, F_BOLD, 19, 28, mid - 4, 540, t->ink, T(a, rows[i][0]));
        gfx_text_ellipsis(g, F_REG, 15, 28, mid + 20, 540, t->sub, T(a, rows[i][1]));
        if (i < 5)
            gfx_fill(g, 0, y + h - 1, SCREEN_W, 1, t->line);
    }
}

/* Apps customization menu ("Personnaliser"): icons, descriptions, layout, sort,
 * visible apps and reset. */
static void draw_apps_cust(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    draw_heading(a, g, "Personnaliser les applications", "Select : modifier \xC2\xB7 Retour : applications");
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    static const char *labels[AC_COUNT] = {
        "Afficher les ic\xC3\xB4nes", "Afficher les descriptions", "Disposition", "Tri",
        "Applications visibles", "R\xC3\xA9initialiser les applications",
    };
    for (int i = 0; i < AC_COUNT; i++) {
        int y = CONTENT_TOP + i * CONTENT_H / AC_COUNT;
        int h = CONTENT_TOP + (i + 1) * CONTENT_H / AC_COUNT - y;
        int mid = y + h / 2;
        int selected = i == a->sel;
        uint8_t bg = selected ? t->sel_bg : t->bg;
        uint8_t ink = selected ? t->sel_ink : t->ink;
        uint8_t subc = selected ? t->sel_sub : t->sub;
        gfx_fill(g, 0, y, SCREEN_W, h, bg);
        if (i == AC_ICONS || i == AC_DESC) {
            int on = i == AC_ICONS ? a->apps_icons : a->apps_desc;
            gfx_text_ellipsis(g, F_BOLD, 19, 28, mid + 7, 490, ink, T(a, labels[i]));
            draw_check(g, 546, mid - 13, 26, on, ink, bg);
        } else if (i == AC_LAYOUT || i == AC_SORT) {
            const char *val = i == AC_LAYOUT ? T(a, a->apps_layout ? "Grille" : "Liste")
                                             : T(a, OPT_APPS_SORT[a->apps_sort % 3]);
            int vw = gfx_text_w(g, F_REG, 17, val);
            gfx_text_ellipsis(g, F_BOLD, 19, 28, mid + 7, 544 - vw - 28, ink, T(a, labels[i]));
            gfx_text(g, F_REG, 17, 572 - vw, mid + 7, subc, val);
        } else if (i == AC_VISIBLE) {
            char cnt[24];
            snprintf(cnt, sizeof(cnt), "%d / %d", apps_count_visible(a), APP_COUNT);
            int vw = gfx_text_w(g, F_REG, 17, cnt);
            gfx_text_ellipsis(g, F_BOLD, 19, 28, mid + 7, 544 - vw - 28, ink, T(a, labels[i]));
            gfx_text(g, F_REG, 17, 544 - vw, mid + 7, subc, cnt);
            draw_chevron(g, 556, mid, subc);
        } else {
            gfx_text_ellipsis(g, F_BOLD, 19, 28, mid + 7, 520, ink, T(a, labels[i]));
        }
        if (!selected)
            gfx_fill(g, 0, y + h - 1, SCREEN_W, 1, t->line);
    }
}

/* Checklist of the apps shown on the Apps page (SUB_APPS_VIS). */
static void draw_apps_vis(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    draw_heading(a, g, "Applications visibles", "Select : afficher ou masquer l\xE2\x80\x99" "application");
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    int vis = appsvis_vis();
    for (int row = 0; row < vis; row++) {
        int id = a->scroll + row;
        if (id >= APP_COUNT)
            break;
        int y = CONTENT_TOP + row * CONTENT_H / vis;
        int h = CONTENT_TOP + (row + 1) * CONTENT_H / vis - y;
        int mid = y + h / 2;
        int selected = id == a->sel;
        int on = !((a->apps_hidden >> id) & 1u);
        uint8_t bg = selected ? t->sel_bg : t->bg;
        uint8_t ink = selected ? t->sel_ink : t->ink;
        uint8_t subc = selected ? t->sel_sub : t->sub;
        gfx_fill(g, 0, y, SCREEN_W, h, bg);
        draw_check(g, 28, mid - 13, 26, on, ink, bg);
        draw_app_icon(g, id, 92, mid, ink, bg);
        gfx_text_ellipsis(g, F_BOLD, 20, 124, mid + 7, 360, ink, T(a, APPS[id].name));
        const char *val = T(a, on ? "Affich\xC3\xA9" "e" : "Masqu\xC3\xA9" "e");
        int vw = gfx_text_w(g, F_REG, 16, val);
        gfx_text(g, F_REG, 16, 572 - vw, mid + 7, subc, val);
        if (!selected)
            gfx_fill(g, 0, y + h - 1, SCREEN_W, 1, t->line);
    }
    draw_scrollbar(t, g, a->scroll, APP_COUNT, vis, CONTENT_TOP, CONTENT_BOT);
}

/* ---- real mini apps: bloc-notes, calculatrice, horloge, météo, morpion ---- */

/* Busy box shown before a blocking online request (weather refresh). */
static void draw_busy(App *a, Gfx *g)
{
    if (!a->rd_busy)
        return;
    const Theme *t = theme(a);
    gfx_fill(g, 70, 360, 460, 76, t->bg);
    gfx_frame(g, 70, 360, 460, 76, 2, t->ink);
    int bw = gfx_text_w(g, F_BOLD, 19, a->rd_busy_msg);
    if (bw > 430)
        gfx_text_ellipsis(g, F_BOLD, 19, 94, 406, 412, t->ink, a->rd_busy_msg);
    else
        gfx_text(g, F_BOLD, 19, (SCREEN_W - bw) / 2, 406, t->ink, a->rd_busy_msg);
}

/* ---- Bloc-notes: list of notes and note viewer ---- */

#define NOTE_ROW_H 56

static void notes_delete(App *a, int at)
{
    if (at < 0 || at >= a->app_notes_n)
        return;
    for (int i = at; i < a->app_notes_n - 1; i++) {
        snprintf(a->app_notes[i], sizeof(a->app_notes[0]), "%s", a->app_notes[i + 1]);
        snprintf(a->app_note_titles[i], sizeof(a->app_note_titles[0]), "%s", a->app_note_titles[i + 1]);
    }
    a->app_notes_n--;
    a->app_notes[a->app_notes_n][0] = '\0';
    a->app_note_titles[a->app_notes_n][0] = '\0';
    rd_store_save(a);
    queue_action(a, "notes:delete");
    toast(a, T(a, "Note supprimée"));
}

static void notes_new_start(App *a)
{
    a->note_edit_mode = 3;
    a->note_new_title[0] = '\0';
    kbd_open(a, 12);
}

static void notes_edit_title(App *a)
{
    if (a->app_notes_cur >= 0 && a->app_notes_cur < a->app_notes_n) {
        a->note_edit_mode = 1;
        kbd_open(a, 12);
    }
}

static void notes_edit_content(App *a)
{
    if (a->app_notes_cur >= 0 && a->app_notes_cur < a->app_notes_n) {
        a->note_edit_mode = 2;
        kbd_open(a, 12);
    }
}

static void key_notes(App *a, Key k)
{
    if (a->app_notes_menu) {
        int rows = a->app_notes_view ? 4 : 5;
        if (k == KEY_UP)
            a->app_notes_menu_sel = (a->app_notes_menu_sel + rows - 1) % rows;
        else if (k == KEY_DOWN)
            a->app_notes_menu_sel = (a->app_notes_menu_sel + 1) % rows;
        else if (k == KEY_BACK || k == KEY_MENU)
            a->app_notes_menu = 0;
        else if (k == KEY_SELECT) {
            int m = a->app_notes_menu_sel;
            a->app_notes_menu = 0;
            if (!a->app_notes_view) {
                int has = a->app_notes_sel > 0 && a->app_notes_sel <= a->app_notes_n;
                if (m == 0) {
                    notes_new_start(a);
                } else if (m == 1) {
                    if (has) {
                        a->app_notes_cur = a->app_notes_sel - 1;
                        a->app_notes_view = 1;
                        a->open_scroll = 0;
                    }
                } else if (m == 2) {
                    if (has) {
                        a->app_notes_cur = a->app_notes_sel - 1;
                        notes_edit_title(a);
                    } else {
                        toast(a, T(a, "Sélectionnez une note"));
                    }
                } else if (m == 3) {
                    if (has) {
                        notes_delete(a, a->app_notes_sel - 1);
                        a->app_notes_sel = 0;
                        a->open_scroll = 0;
                    } else {
                        toast(a, T(a, "Sélectionnez une note"));
                    }
                }
            } else {
                if (m == 0) {
                    notes_edit_title(a);
                } else if (m == 1) {
                    notes_edit_content(a);
                } else if (m == 2) {
                    int at = a->app_notes_cur;
                    a->app_notes_view = 0;
                    a->app_notes_sel = 0;
                    a->open_scroll = 0;
                    notes_delete(a, at);
                }
            }
        }
        return;
    }
    if (a->app_notes_view) {
        if (k == KEY_BACK) {
            a->app_notes_view = 0;
            /* Cursor on the note that was open, after the "Nouvelle note" row. */
            if (a->app_notes_cur + 1 < 1 + a->app_notes_n)
                a->app_notes_sel = a->app_notes_cur + 1;
            a->open_scroll = 0;
            return;
        }
        if (k == KEY_SELECT || k == KEY_MENU) {
            a->app_notes_menu = 2;
            a->app_notes_menu_sel = 0;
            return;
        }
        if (k == KEY_UP && a->open_scroll > 0)
            a->open_scroll--;
        else if (k == KEY_DOWN && a->open_scroll + 15 < a->note_nlines)
            a->open_scroll++;
        else if (k == KEY_PAGE_PREV) {
            a->open_scroll -= 15;
            if (a->open_scroll < 0)
                a->open_scroll = 0;
        } else if (k == KEY_PAGE_NEXT) {
            if (a->open_scroll + 15 < a->note_nlines)
                a->open_scroll += 15;
        }
        return;
    }
    int total = 1 + a->app_notes_n;
    int vis = 7;
    if (k == KEY_BACK) {
        a->open = OPEN_NONE;
        queue_action(a, "close");
        return;
    }
    if (a->app_notes_sel < 0)
        a->app_notes_sel = 0;
    if (a->app_notes_sel >= total)
        a->app_notes_sel = total - 1;
    if (k == KEY_UP)
        move_sel(&a->app_notes_sel, &a->open_scroll, total, vis, -1);
    else if (k == KEY_DOWN)
        move_sel(&a->app_notes_sel, &a->open_scroll, total, vis, 1);
    else if (k == KEY_PAGE_PREV)
        move_sel(&a->app_notes_sel, &a->open_scroll, total, vis, -vis);
    else if (k == KEY_PAGE_NEXT)
        move_sel(&a->app_notes_sel, &a->open_scroll, total, vis, vis);
    else if (k == KEY_SELECT) {
        if (a->app_notes_sel == 0) {
            notes_new_start(a);
        } else {
            a->app_notes_cur = a->app_notes_sel - 1;
            a->app_notes_view = 1;
            a->open_scroll = 0;
        }
    } else if (k == KEY_MENU) {
        a->app_notes_menu = 1;
        a->app_notes_menu_sel = 0;
    }
}

static void draw_notes_menu(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int viewing = a->app_notes_menu == 2;
    int rows = viewing ? 4 : 5;
    static const char *const LBL_LIST[5] = {"Nouvelle note", "Ouvrir", "Renommer", "Supprimer la note", "Retour"};
    static const char *const LBL_VIEW[4] = {"Modifier le titre", "Modifier le contenu", "Supprimer la note", "Retour"};
    int x = 80, w = 440, header = 58, item_h = 48, pad = 14;
    int h = header + rows * item_h + pad;
    int y = (TAB_Y - h) / 2 + 20;
    gfx_fill(g, x, y, w, h, t->bg);
    gfx_frame(g, x, y, w, h, 3, t->ink);
    gfx_text(g, F_BOLD, 20, x + 24, y + 38, t->ink, T(a, "Bloc-notes"));
    gfx_fill(g, x + 16, y + header - 4, w - 32, 1, t->ink);
    for (int i = 0; i < rows; i++) {
        int iy = y + header + i * item_h;
        int sel = i == a->app_notes_menu_sel;
        if (sel)
            gfx_fill(g, x + 3, iy + 2, w - 6, item_h - 4, t->sel_bg);
        gfx_text_ellipsis(g, F_REG, 19, x + 24, iy + 31, w - 48, sel ? t->sel_ink : t->ink,
                          T(a, viewing ? LBL_VIEW[i] : LBL_LIST[i]));
    }
}

static void draw_notes(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    char sub[64];
    int viewing = a->app_notes_view && a->app_notes_cur >= 0 && a->app_notes_cur < a->app_notes_n;
    if (viewing)
        snprintf(sub, sizeof(sub), "%s %d / %d", T(a, "Note"), a->app_notes_cur + 1, a->app_notes_n);
    else
        snprintf(sub, sizeof(sub), "%d %s", a->app_notes_n, T(a, a->app_notes_n > 1 ? "notes" : "note"));
    draw_heading_plain(a, g, "Bloc-notes", sub);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_BOT - CONTENT_TOP, t->bg);
    if (viewing) {
        gfx_text_ellipsis(g, F_BOLD, 25, 28, CONTENT_TOP + 38, 544, t->ink, a->app_note_titles[a->app_notes_cur]);
        gfx_fill(g, 24, CONTENT_TOP + 52, 552, 1, t->line);
        int n = draw_wrapped_view(a, g, a->app_notes[a->app_notes_cur], 19, 28, CONTENT_TOP + 72, 544, 28, 15,
                                  a->open_scroll, 0, 0);
        a->note_nlines = n;
        if (a->open_scroll > n - 1 && n > 0)
            a->open_scroll = n - 1;
        if (a->open_scroll < 0)
            a->open_scroll = 0;
        draw_scrollbar(t, g, a->open_scroll, n, 15, CONTENT_TOP + 68, CONTENT_BOT - 8);
        if (a->app_notes_menu)
            draw_notes_menu(a, g);
        return;
    }
    int total = 1 + a->app_notes_n;
    int vis = 7;
    if (a->app_notes_sel < 0)
        a->app_notes_sel = 0;
    if (a->app_notes_sel >= total)
        a->app_notes_sel = total - 1;
    move_sel(&a->app_notes_sel, &a->open_scroll, total, vis, 0);
    for (int row = 0; row < vis; row++) {
        int idx = a->open_scroll + row;
        if (idx >= total)
            break;
        int y = CONTENT_TOP + row * CONTENT_H / vis;
        int h = CONTENT_TOP + (row + 1) * CONTENT_H / vis - y;
        int mid = y + h / 2;
        int sel = idx == a->app_notes_sel;
        uint8_t bg = sel ? t->sel_bg : t->bg;
        uint8_t ink = sel ? t->sel_ink : t->ink;
        uint8_t subc = sel ? t->sel_sub : t->sub;
        gfx_fill(g, 0, y, SCREEN_W, h, bg);
        if (idx == 0) {
            draw_round_rect(g, 30, mid - 13, 26, 26, 4, 2, ink, bg);
            gfx_fill(g, 36, mid - 1, 14, 2, ink);
            gfx_fill(g, 42, mid - 7, 2, 14, ink);
            gfx_text(g, F_BOLD, 20, 72, mid + 7, ink, T(a, "Nouvelle note…"));
            draw_chevron(g, 556, mid, subc);
        } else {
            int ni = idx - 1;
            gfx_text_ellipsis(g, F_BOLD, 19, 28, mid - 2, 500, ink, a->app_note_titles[ni]);
            gfx_text_ellipsis(g, F_REG, 14, 28, mid + 20, 500, subc, a->app_notes[ni]);
            draw_chevron(g, 556, mid, subc);
        }
        if (!sel)
            gfx_fill(g, 0, y + h - 1, SCREEN_W, 1, t->line);
    }
    if (a->app_notes_n == 0)
        gfx_text(g, F_REG, 17, 28, CONTENT_TOP + 76, t->sub, T(a, "Aucune note"));
    draw_scrollbar(t, g, a->open_scroll, total, vis, CONTENT_TOP, CONTENT_BOT);
    if (a->app_notes_menu)
        draw_notes_menu(a, g);
}

/* ---- Calculatrice: 4x5 keypad with a real evaluation engine ---- */

static const char *const CALC_KEYS[5][4] = {
    {"C", "DEL", "%", "/"},
    {"7", "8", "9", "*"},
    {"4", "5", "6", "-"},
    {"1", "2", "3", "+"},
    {"0", ".", "+/-", "="},
};

/* Computes calc_acc <op> the value shown, stores the result in calc_acc and displays it. */
static void calc_apply(App *a)
{
    double v = atof(a->calc_disp);
    double res = a->calc_acc;
    if (a->calc_op == '+')
        res = a->calc_acc + v;
    else if (a->calc_op == '-')
        res = a->calc_acc - v;
    else if (a->calc_op == '*')
        res = a->calc_acc * v;
    else if (a->calc_op == '/') {
        if (v == 0.0) {
            a->calc_err = 1;
            a->calc_op = 0;
            a->calc_fresh = 1;
            snprintf(a->calc_disp, sizeof(a->calc_disp), "%s", T(a, "Erreur"));
            return;
        }
        res = a->calc_acc / v;
    }
    if (fabs(res) < 1e-12)
        res = 0.0; /* no negative zero */
    a->calc_acc = res;
    if (fabs(res) < 1e15 && fabs(res - (double)(long long)llround(res)) < 1e-9)
        snprintf(a->calc_disp, sizeof(a->calc_disp), "%lld", (long long)llround(res));
    else
        snprintf(a->calc_disp, sizeof(a->calc_disp), "%.10g", res);
}

/* Appends a digit or a decimal point to the calculator display. */
static void calc_put(App *a, const char *s)
{
    if (strlen(a->calc_disp) + strlen(s) < sizeof(a->calc_disp))
        strcat(a->calc_disp, s);
}

#define CALC_MENU_ROWS 3

static void calc_clear(App *a)
{
    snprintf(a->calc_disp, sizeof(a->calc_disp), "%s", "0");
    a->calc_acc = 0;
    a->calc_op = 0;
    a->calc_fresh = 1;
    a->calc_err = 0;
}

static void key_calc(App *a, Key k)
{
    if (a->calc_menu) {
        if (k == KEY_UP)
            a->calc_menu_sel = (a->calc_menu_sel + CALC_MENU_ROWS - 1) % CALC_MENU_ROWS;
        else if (k == KEY_DOWN)
            a->calc_menu_sel = (a->calc_menu_sel + 1) % CALC_MENU_ROWS;
        else if (k == KEY_BACK || k == KEY_MENU)
            a->calc_menu = 0;
        else if (k == KEY_SELECT) {
            int m = a->calc_menu_sel;
            a->calc_menu = 0;
            a->calc_menu_sel = 0;
            if (m == 0) {
                app_set_clipboard(a->calc_disp);
                queue_action(a, "calc:copy");
                toast(a, T(a, "Résultat copié"));
            } else if (m == 1) {
                calc_clear(a);
                queue_action(a, "calc:clear");
            }
        }
        return;
    }
    if (k == KEY_MENU) {
        a->calc_menu = 1;
        a->calc_menu_sel = 0;
        return;
    }
    if (k == KEY_UP) {
        if (a->calc_r > 0)
            a->calc_r--;
        return;
    }
    if (k == KEY_DOWN) {
        if (a->calc_r < 4)
            a->calc_r++;
        return;
    }
    if (k == KEY_LEFT) {
        if (a->calc_c > 0)
            a->calc_c--;
        return;
    }
    if (k == KEY_RIGHT) {
        if (a->calc_c < 3)
            a->calc_c++;
        return;
    }
    if (k == KEY_BACK) {
        a->open = OPEN_NONE;
        queue_action(a, "close");
        return;
    }
    if (k != KEY_SELECT)
        return;
    const char *key = CALC_KEYS[a->calc_r][a->calc_c];
    if (!strcmp(key, "C")) {
        snprintf(a->calc_disp, sizeof(a->calc_disp), "%s", "0");
        a->calc_acc = 0;
        a->calc_op = 0;
        a->calc_fresh = 1;
        a->calc_err = 0;
    } else if (!strcmp(key, "DEL")) {
        if (a->calc_err) {
            snprintf(a->calc_disp, sizeof(a->calc_disp), "%s", "0");
            a->calc_err = 0;
            a->calc_fresh = 1;
            return;
        }
        size_t len = strlen(a->calc_disp);
        if (a->calc_fresh) {
            snprintf(a->calc_disp, sizeof(a->calc_disp), "%s", "0");
        } else if (len > 1) {
            a->calc_disp[len - 1] = '\0';
            if (!strcmp(a->calc_disp, "-") || !strcmp(a->calc_disp, "0"))
                snprintf(a->calc_disp, sizeof(a->calc_disp), "%s", "0");
        } else {
            snprintf(a->calc_disp, sizeof(a->calc_disp), "%s", "0");
        }
    } else if (!strcmp(key, "+/-")) {
        if (!a->calc_err && strcmp(a->calc_disp, "0") != 0) {
            if (a->calc_disp[0] == '-') {
                memmove(a->calc_disp, a->calc_disp + 1, strlen(a->calc_disp));
            } else if (strlen(a->calc_disp) + 1 < sizeof(a->calc_disp)) {
                memmove(a->calc_disp + 1, a->calc_disp, strlen(a->calc_disp) + 1);
                a->calc_disp[0] = '-';
            }
        }
    } else if (!strcmp(key, "%")) {
        if (!a->calc_err) {
            double v = atof(a->calc_disp) / 100.0;
            snprintf(a->calc_disp, sizeof(a->calc_disp), "%.10g", v);
            a->calc_fresh = 1;
        }
    } else if (!strcmp(key, "+") || !strcmp(key, "-") || !strcmp(key, "*") || !strcmp(key, "/")) {
        if (a->calc_err) {
            snprintf(a->calc_disp, sizeof(a->calc_disp), "%s", "0");
            a->calc_err = 0;
            a->calc_acc = 0;
            a->calc_fresh = 1;
        }
        if (a->calc_op && !a->calc_fresh) {
            calc_apply(a);
            if (a->calc_err)
                return;
        } else {
            a->calc_acc = atof(a->calc_disp);
        }
        a->calc_op = key[0];
        a->calc_fresh = 1;
    } else if (!strcmp(key, "=")) {
        if (a->calc_op && !a->calc_err) {
            calc_apply(a);
            if (!a->calc_err)
                a->calc_op = 0;
            a->calc_fresh = 1;
        }
    } else {
        /* digit or decimal point */
        if (a->calc_err || a->calc_fresh) {
            a->calc_err = 0;
            if (key[0] == '.')
                snprintf(a->calc_disp, sizeof(a->calc_disp), "%s", "0.");
            else
                snprintf(a->calc_disp, sizeof(a->calc_disp), "%s", key);
            a->calc_fresh = 0;
            return;
        }
        if (key[0] == '.') {
            if (!strchr(a->calc_disp, '.'))
                calc_put(a, ".");
        } else {
            calc_put(a, key);
        }
    }
}

static void draw_calc(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    draw_heading(a, g, "Calculatrice", "Select : valider · Retour : fermer");
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    draw_round_rect(g, 24, CONTENT_TOP + 10, 552, 92, 10, 2, t->line, t->bar_bg);
    int dw = gfx_text_w(g, F_BOLD, 34, a->calc_disp);
    if (dw > 516)
        gfx_text_ellipsis(g, F_BOLD, 34, 42, CONTENT_TOP + 72, 516, t->ink, a->calc_disp);
    else
        gfx_text(g, F_BOLD, 34, 558 - dw, CONTENT_TOP + 72, t->ink, a->calc_disp);
    int gy = CONTENT_TOP + 114, gh = CONTENT_BOT - gy;
    int gap = 8;
    int kh = (gh - 4 * gap) / 5;
    int kw = (552 - 3 * gap) / 4;
    for (int r = 0; r < 5; r++) {
        for (int c = 0; c < 4; c++) {
            int x = 24 + c * (kw + gap);
            int y = gy + r * (kh + gap);
            int sel = r == a->calc_r && c == a->calc_c;
            const char *lbl = CALC_KEYS[r][c];
            int eq = !strcmp(lbl, "=");
            uint8_t fill = eq ? t->ink : t->bar_bg;
            uint8_t ink = eq ? t->bg : t->ink;
            if (sel) {
                fill = t->sel_bg;
                ink = t->sel_ink;
            }
            draw_round_rect(g, x, y, kw, kh, 10, 2, sel ? t->sel_bg : t->line, fill);
            int lw = gfx_text_w(g, F_BOLD, 24, lbl);
            gfx_text(g, F_BOLD, 24, x + (kw - lw) / 2, y + kh / 2 + 9, ink, lbl);
        }
    }
    if (a->calc_menu) {
        int x = 100, w = 400, header = 58, item_h = 48, pad = 14;
        int h = header + CALC_MENU_ROWS * item_h + pad, y = (TAB_Y - h) / 2 + 20;
        gfx_fill(g, x, y, w, h, t->bg);
        gfx_frame(g, x, y, w, h, 3, t->ink);
        gfx_text(g, F_BOLD, 20, x + 24, y + 38, t->ink, T(a, "Calculatrice"));
        gfx_fill(g, x + 16, y + header - 4, w - 32, 1, t->ink);
        static const char *const LBL[CALC_MENU_ROWS] = {"Copier le résultat", "Effacer (C)", "Retour"};
        for (int i = 0; i < CALC_MENU_ROWS; i++) {
            int iy = y + header + i * item_h;
            int sel = i == a->calc_menu_sel;
            if (sel)
                gfx_fill(g, x + 3, iy + 2, w - 6, item_h - 4, t->sel_bg);
            gfx_text_ellipsis(g, F_REG, 19, x + 24, iy + 31, w - 48, sel ? t->sel_ink : t->ink, T(a, LBL[i]));
        }
    }
}

/* ---- Horloge plein écran : grande heure et date, sans barre du haut ---- */

#define CLK_MENU_ROWS 2

static void key_clock(App *a, Key k)
{
    if (a->clk_menu) {
        if (k == KEY_UP || k == KEY_DOWN)
            a->clk_menu_sel = !a->clk_menu_sel;
        else if (k == KEY_BACK || k == KEY_MENU)
            a->clk_menu = 0;
        else if (k == KEY_SELECT) {
            int m = a->clk_menu_sel;
            if (m == 0) {
                SV(a, CAT_GENERAL, G_1224) = (uint8_t)!SV(a, CAT_GENERAL, G_1224);
                char msg[48];
                snprintf(msg, sizeof(msg), "set:%d.%d=%d", CAT_GENERAL, G_1224, SV(a, CAT_GENERAL, G_1224));
                queue_action(a, msg);
                toast(a, T(a, SV(a, CAT_GENERAL, G_1224) ? "Format 12 h" : "Format 24 h"));
            } else {
                a->clk_menu = 0;
            }
        }
        return;
    }
    if (k == KEY_BACK) {
        a->open = OPEN_NONE;
        queue_action(a, "close");
        return;
    }
    if (k == KEY_MENU) {
        a->clk_menu = 1;
        a->clk_menu_sel = 0;
    }
}

static void draw_clock(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    char tb[32], db[96];
    time_text(a, tb, sizeof(tb));
    fmt_date_long(a, TODAY_YEAR, TODAY_MONTH, TODAY_DAY, db, sizeof(db));
    /* Nothing else on screen: no status bar, no tabs, no heading. */
    gfx_fill(g, 0, 0, SCREEN_W, SCREEN_H, t->bg);
    int px = 150;
    while (px > 48 && gfx_text_w(g, F_BOLD, px, tb) > 540)
        px -= 6;
    int tw = gfx_text_w(g, F_BOLD, px, tb);
    int asc = gfx_ascent(g, F_BOLD, px);
    gfx_text(g, F_BOLD, px, (SCREEN_W - tw) / 2, 292 + asc / 2, t->ink, tb);
    gfx_fill(g, 180, 482, 240, 2, t->line);
    int dpx = 30;
    while (dpx > 16 && gfx_text_w(g, F_REG, dpx, db) > 552)
        dpx -= 2;
    int dw = gfx_text_w(g, F_REG, dpx, db);
    gfx_text(g, F_REG, dpx, (SCREEN_W - dw) / 2, 540, t->sub, db);
    if (a->clk_menu) {
        int x = 120, w = 360, header = 58, item_h = 48, pad = 14;
        int h = header + CLK_MENU_ROWS * item_h + pad, y = (TAB_Y - h) / 2 + 20;
        gfx_fill(g, x, y, w, h, t->bg);
        gfx_frame(g, x, y, w, h, 3, t->ink);
        gfx_text(g, F_BOLD, 20, x + 24, y + 38, t->ink, T(a, "Horloge"));
        gfx_fill(g, x + 16, y + header - 4, w - 32, 1, t->ink);
        for (int i = 0; i < CLK_MENU_ROWS; i++) {
            int iy = y + header + i * item_h;
            int sel = i == a->clk_menu_sel;
            if (sel)
                gfx_fill(g, x + 3, iy + 2, w - 6, item_h - 4, t->sel_bg);
            uint8_t ink = sel ? t->sel_ink : t->ink;
            uint8_t subc = sel ? t->sel_sub : t->sub;
            const char *lbl = T(a, i == 0 ? "Format 12/24 h" : "Retour");
            const char *val = i == 0 ? T(a, SV(a, CAT_GENERAL, G_1224) ? "12 h" : "24 h") : "";
            int vw = val[0] ? gfx_text_w(g, F_REG, 17, val) : 0;
            gfx_text_ellipsis(g, F_REG, 19, x + 24, iy + 31, w - 48 - (vw ? vw + 14 : 0), ink, lbl);
            if (vw)
                gfx_text(g, F_REG, 17, x + w - 24 - vw, iy + 31, subc, val);
        }
    }
}

/* ---- Météo: real forecast from Open-Meteo (geocoding + 3-day forecast) ---- */

/* First numeric value of "key": in a JSON text. */
static int wx_json_num(const char *json, const char *key, double *out)
{
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    size_t pl = strlen(pat);
    const char *p = json;
    while ((p = strstr(p, pat)) != NULL) {
        const char *q = p + pl;
        while (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n')
            q++;
        if (*q == ':') {
            q++;
            while (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n')
                q++;
            char *end = NULL;
            double v = strtod(q, &end);
            if (end != q) {
                *out = v;
                return 1;
            }
        }
        p += pl;
    }
    return 0;
}

/* Numbers of the array value of "key": in a JSON text (skips non-array matches). */
static int wx_json_arr(const char *json, const char *key, double *out, int max)
{
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    size_t pl = strlen(pat);
    const char *p = json;
    while ((p = strstr(p, pat)) != NULL) {
        const char *q = p + pl;
        while (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n')
            q++;
        if (*q == ':') {
            q++;
            while (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n')
                q++;
            if (*q != '[') {
                p += pl;
                continue;
            }
            q++;
            int n = 0;
            while (*q && *q != ']' && n < max) {
                while (*q == ' ' || *q == ',' || *q == '\t' || *q == '\r' || *q == '\n')
                    q++;
                if (*q == ']' || !*q)
                    break;
                char *end = NULL;
                double v = strtod(q, &end);
                if (end == q)
                    break;
                out[n++] = v;
                q = end;
            }
            return n;
        }
        p += pl;
    }
    return 0;
}

/* Copies the next {...} JSON object of p into out (strings aware); returns the
 * position after it, or NULL when there is no complete object left. */
static const char *wx_json_object(const char *p, char *out, size_t outn)
{
    while (*p && *p != '{')
        p++;
    if (!*p)
        return NULL;
    int depth = 0, in_str = 0, esc = 0;
    size_t o = 0;
    for (; *p; p++) {
        char c = *p;
        if (in_str) {
            if (esc)
                esc = 0;
            else if (c == '\\')
                esc = 1;
            else if (c == '"')
                in_str = 0;
        } else if (c == '"') {
            in_str = 1;
        } else if (c == '{') {
            depth++;
        } else if (c == '}') {
            depth--;
            if (depth == 0) {
                if (o + 1 < outn)
                    out[o++] = c;
                p++;
                break;
            }
        }
        if (o + 1 < outn)
            out[o++] = c;
    }
    if (depth != 0)
        return NULL;
    out[o] = '\0';
    return p;
}

/* Adds a part to the detail line of a city, once, with " · " separators. */
static void wx_detail_add(char *detail, size_t n, const char *part, const char *name)
{
    if (!part || !part[0] || strcmp(part, name) == 0)
        return;
    if (strstr(detail, part))
        return;
    size_t len = strlen(detail);
    if (len + 1 >= n)
        return;
    snprintf(detail + len, n - len, "%s%s", len ? " · " : "", part);
}

/* Searches every city of that name: Open-Meteo geocoding gives up to 8 matches
 * with their department (admin2), region (admin1) and country. Returns the
 * count, 0 when no city matches, -2 offline, -1 network error. */
static int wx_search_cities(App *a, const char *query)
{
    a->wx_places_n = 0;
    if (!rd_online(a))
        return -2;
    char q[128], url[420];
    rd_url_encode(query, q, sizeof(q));
    snprintf(url, sizeof(url),
             "https://geocoding-api.open-meteo.com/v1/search?name=%s&count=%d&language=fr&format=json",
             q, WX_PLACES_MAX);
    rd_busy_begin(a, T(a, "Recherche de la ville…"));
    int r = app_http_get(url, rd_http_buf, sizeof(rd_http_buf));
    int n = 0;
    if (r >= 0) {
        const char *res = strstr(rd_http_buf, "\"results\"");
        const char *p = res ? strchr(res, '[') : NULL;
        if (p) {
            p++;
            while (n < WX_PLACES_MAX) {
                char obj[2048];
                const char *next = wx_json_object(p, obj, sizeof(obj));
                if (!next)
                    break;
                p = next;
                WxPlace *pl = &a->wx_places[n];
                memset(pl, 0, sizeof(*pl));
                if (!rd_json_str(obj, "name", pl->name, sizeof(pl->name)) || !pl->name[0])
                    continue;
                if (!wx_json_num(obj, "latitude", &pl->lat) || !wx_json_num(obj, "longitude", &pl->lon))
                    continue;
                char admin1[64] = "", admin2[64] = "", admin3[64] = "", country[64] = "";
                rd_json_str(obj, "admin1", admin1, sizeof(admin1));
                rd_json_str(obj, "admin2", admin2, sizeof(admin2));
                rd_json_str(obj, "admin3", admin3, sizeof(admin3));
                rd_json_str(obj, "country", country, sizeof(country));
                /* Label: city name, then the department (admin2) when it differs. */
                if (admin2[0] && strcmp(admin2, pl->name) != 0)
                    snprintf(pl->label, sizeof(pl->label), "%s (%s)", pl->name, admin2);
                else
                    snprintf(pl->label, sizeof(pl->label), "%s", pl->name);
                /* Detail: department, region (or district), country, without repeats. */
                wx_detail_add(pl->detail, sizeof(pl->detail), admin2, pl->name);
                wx_detail_add(pl->detail, sizeof(pl->detail), admin1, pl->name);
                if (strcmp(admin3, admin1) != 0)
                    wx_detail_add(pl->detail, sizeof(pl->detail), admin3, pl->name);
                wx_detail_add(pl->detail, sizeof(pl->detail), country, pl->name);
                n++;
            }
        }
    }
    a->wx_places_n = n;
    rd_busy_end(a);
    return r < 0 ? -1 : n;
}

/* Applies the city picked in the match list and returns to the calling screen. */
static void wx_pick_place(App *a, int idx)
{
    if (idx < 0 || idx >= a->wx_places_n)
        return;
    WxPlace pl = a->wx_places[idx];
    int ctx = a->wx_pick_ctx;
    a->picker = 0;
    a->city_custom = 1;
    a->tz_custom = 0;
    a->wx_state = 0;
    a->wx_city[0] = '\0';
    a->wx_lat = pl.lat;
    a->wx_lon = pl.lon;
    a->wx_has_coords = 1;
    a->wx_query[0] = '\0';
    snprintf(a->location, sizeof(a->location), "%s", pl.label);
    rd_store_save(a); /* typed city kept with its coordinates */
    char msg[ACTION_LEN];
    snprintf(msg, sizeof(msg), "location:%s", a->location);
    queue_action(a, msg);
    if (ctx == 2) {
        /* Setup: the city is saved, go on to the name step. */
        a->setup_sel = 0;
        a->scroll = 0;
        setup_enter(a, SETUP_NAME);
        return;
    }
    if (ctx == 1 && a->set_cat >= 0 && a->set_cat < SET_CAT_COUNT) {
        /* Settings: back on the "Lieu" row of the open category. */
        a->sel = a->picker_row;
        a->scroll = 0;
        move_sel(&a->sel, &a->scroll, SET_CATS[a->set_cat].count, cat_vis(a->set_cat), 0);
    } else if (ctx == 3) {
        a->sel = a->wx_back_sel; /* Home: back on the widget */
        home_ensure_visible(a, a->sel);
    }
    /* Load the forecast now when online; the chosen city stays saved otherwise. */
    wx_ensure(a);
    if (a->wx_state == 1) {
        queue_action(a, "weather:refresh");
        toast(a, T(a, "Météo actualisée"));
    } else if (ctx == 0) {
        toast(a, T(a, "Connexion impossible"));
    } else {
        toast(a, T(a, "Ville enregistrée"));
    }
}

/* Downloads the real weather of a->location: Open-Meteo geocoding gives the
 * latitude and longitude (or the chosen city already has them), the forecast
 * API gives now, max, min and sky code. */
static void wx_ensure(App *a)
{
    if (a->wx_state == 1 && !strcmp(a->wx_city, a->location))
        return;
    snprintf(a->wx_city, sizeof(a->wx_city), "%s", a->location);
    a->wx_state = 0;
    a->wx_notfound = 0;
    if (!rd_online(a)) {
        a->wx_state = 2;
        return;
    }
    char url[360];
    rd_busy_begin(a, T(a, "Météo en cours…"));
    double lat = 0, lon = 0;
    if (a->wx_has_coords) {
        lat = a->wx_lat;
        lon = a->wx_lon;
    } else {
        char q[128];
        rd_url_encode(a->location, q, sizeof(q));
        snprintf(url, sizeof(url),
                 "https://geocoding-api.open-meteo.com/v1/search?name=%s&count=1&language=fr&format=json", q);
        int r = app_http_get(url, rd_http_buf, sizeof(rd_http_buf));
        if (r < 0) {
            a->wx_state = 2;
            rd_busy_end(a);
            return;
        }
        if (!wx_json_num(rd_http_buf, "latitude", &lat) || !wx_json_num(rd_http_buf, "longitude", &lon)) {
            a->wx_state = 2;
            a->wx_notfound = 1; /* no city of that name */
            rd_busy_end(a);
            return;
        }
    }
    snprintf(url, sizeof(url),
             "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
             "&current=temperature_2m,weather_code"
             "&daily=weather_code,temperature_2m_max,temperature_2m_min"
             "&forecast_days=%d&timezone=auto",
             lat, lon, APP_WX_DAYS);
    int r = app_http_get(url, rd_http_buf, sizeof(rd_http_buf));
    double cur = 0, code = 0;
    double mx[APP_WX_DAYS], mn[APP_WX_DAYS], dc[APP_WX_DAYS];
    int ok = r >= 0 && wx_json_num(rd_http_buf, "temperature_2m", &cur) &&
             wx_json_num(rd_http_buf, "weather_code", &code);
    int n1 = ok ? wx_json_arr(rd_http_buf, "temperature_2m_max", mx, APP_WX_DAYS) : 0;
    int n2 = ok ? wx_json_arr(rd_http_buf, "temperature_2m_min", mn, APP_WX_DAYS) : 0;
    int n3 = ok ? wx_json_arr(rd_http_buf, "weather_code", dc, APP_WX_DAYS) : 0;
    if (!ok || n1 <= 0 || n2 <= 0) {
        a->wx_state = 2;
        rd_busy_end(a);
        return;
    }
    a->wx_temp = cur;
    a->wx_code = (int)lround(code);
    /* Typed city: the forecast API gives its UTC offset, so the clock follows. */
    double offs = 0;
    if (a->city_custom && wx_json_num(rd_http_buf, "utc_offset_seconds", &offs)) {
        a->tz_custom_min = (int)lround(offs / 60.0);
        a->tz_custom = 1;
    }
    for (int i = 0; i < APP_WX_DAYS; i++) {
        a->wx_max[i] = i < n1 ? mx[i] : cur;
        a->wx_min[i] = i < n2 ? mn[i] : cur;
        a->wx_daycode[i] = i < n3 ? (int)lround(dc[i]) : a->wx_code;
    }
    a->wx_state = 1;
    rd_busy_end(a);
}

/* French description key and icon of a WMO weather code. */
static const char *wx_desc_key(int code)
{
    if (code == 0)
        return "Ciel dégagé";
    if (code == 1)
        return "Principalement dégagé";
    if (code == 2)
        return "Partiellement nuageux";
    if (code == 3)
        return "Couvert";
    if (code == 45 || code == 48)
        return "Brouillard";
    if (code == 51 || code == 53 || code == 55 || code == 56 || code == 57)
        return "Bruine";
    if (code == 61 || code == 63 || code == 65 || code == 66 || code == 67)
        return "Pluie";
    if (code == 71 || code == 73 || code == 75 || code == 77)
        return "Neige";
    if (code == 80 || code == 81 || code == 82)
        return "Averses";
    if (code == 85 || code == 86)
        return "Averses de neige";
    if (code >= 95)
        return "Orage";
    return "Variable";
}

static int wx_icon_of(int code)
{
    return (code == 0 || code == 1) ? WEATHER_SUN : WEATHER_CLOUD;
}

/* Temperature with the chosen unit (°C or °F). */
static void wx_fmt_temp(const App *a, double c, char *out, size_t n)
{
    int v = (int)lround(c);
    if (SV(a, CAT_GENERAL, G_TEMP) == 1)
        snprintf(out, n, "%d °F", v * 9 / 5 + 32);
    else
        snprintf(out, n, "%d °C", v);
}

static void weather_refresh(App *a)
{
    a->wx_state = 0;
    wx_ensure(a);
    if (a->wx_state == 1) {
        queue_action(a, "weather:refresh");
        toast(a, T(a, "Météo actualisée"));
    } else {
        toast(a, T(a, a->wx_notfound ? "Ville introuvable" : "Connexion impossible"));
    }
}

#define WX_MENU_ROWS 3

static void key_weather(App *a, Key k)
{
    if (a->wx_menu) {
        if (k == KEY_UP)
            a->wx_menu_sel = (a->wx_menu_sel + WX_MENU_ROWS - 1) % WX_MENU_ROWS;
        else if (k == KEY_DOWN)
            a->wx_menu_sel = (a->wx_menu_sel + 1) % WX_MENU_ROWS;
        else if (k == KEY_BACK || k == KEY_MENU)
            a->wx_menu = 0;
        else if (k == KEY_SELECT) {
            int m = a->wx_menu_sel;
            a->wx_menu = 0;
            a->wx_menu_sel = 0;
            if (m == 0)
                kbd_open(a, 7); /* type the real city for the forecast */
            else if (m == 1)
                weather_refresh(a);
        }
        return;
    }
    if (k == KEY_BACK) {
        a->open = OPEN_NONE;
        queue_action(a, "close");
        return;
    }
    if (k == KEY_MENU) {
        a->wx_menu = 1;
        a->wx_menu_sel = 0;
        return;
    }
    if (k == KEY_SELECT)
        weather_refresh(a);
}

static void draw_weather_menu(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int x = 80, w = 440, header = 58, item_h = 48, pad = 14;
    int h = header + WX_MENU_ROWS * item_h + pad, y = (TAB_Y - h) / 2 + 20;
    gfx_fill(g, x, y, w, h, t->bg);
    gfx_frame(g, x, y, w, h, 3, t->ink);
    gfx_text(g, F_BOLD, 20, x + 24, y + 38, t->ink, T(a, "Météo"));
    gfx_fill(g, x + 16, y + header - 4, w - 32, 1, t->ink);
    static const char *const LBL[WX_MENU_ROWS] = {"Changer de ville…", "Actualiser", "Retour"};
    for (int i = 0; i < WX_MENU_ROWS; i++) {
        int iy = y + header + i * item_h;
        int sel = i == a->wx_menu_sel;
        if (sel)
            gfx_fill(g, x + 3, iy + 2, w - 6, item_h - 4, t->sel_bg);
        gfx_text_ellipsis(g, F_REG, 19, x + 24, iy + 31, w - 48, sel ? t->sel_ink : t->ink, T(a, LBL[i]));
    }
}

static void draw_weather(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    draw_heading_plain(a, g, "Météo", a->location);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    if (a->wx_state != 1) {
        const char *msg = a->wx_state == 2
                              ? T(a, a->wx_notfound ? "Ville introuvable" : "Connexion impossible")
                              : T(a, "Météo en cours…");
        int mw = gfx_text_w(g, F_REG, 20, msg);
        gfx_text(g, F_REG, 20, (SCREEN_W - mw) / 2, CONTENT_TOP + 120, t->sub, msg);
        if (a->wx_menu)
            draw_weather_menu(a, g);
        return;
    }
    /* Current conditions card. */
    draw_round_rect(g, 24, CONTENT_TOP + 12, 552, 156, 14, 2, t->line, t->bar_bg);
    draw_weather_icon(g, wx_icon_of(a->wx_code), 96, CONTENT_TOP + 84, t->ink, t->bar_bg);
    char temp[24];
    wx_fmt_temp(a, a->wx_temp, temp, sizeof(temp));
    gfx_text(g, F_BOLD, 54, 156, CONTENT_TOP + 82, t->ink, temp);
    gfx_text_ellipsis(g, F_BOLD, 20, 156, CONTENT_TOP + 116, 400, t->ink, T(a, wx_desc_key(a->wx_code)));
    gfx_text_ellipsis(g, F_REG, 15, 156, CONTENT_TOP + 142, 400, t->sub, T(a, a->location));

    /* 3-day forecast: three cards filling the width. */
    static const char *DAY_LABELS[APP_WX_DAYS] = {"Aujourd'hui", "Demain", "Après-demain"};
    int gap = 10;
    int cw = (552 - (APP_WX_DAYS - 1) * gap) / APP_WX_DAYS;
    int fy = CONTENT_TOP + 190;
    for (int i = 0; i < APP_WX_DAYS; i++) {
        int x = 24 + i * (cw + gap);
        draw_round_rect(g, x, fy, cw, 230, 12, 2, t->line, t->bg);
        gfx_text_ellipsis(g, F_BOLD, 15, x + 12, fy + 32, cw - 24, t->ink, T(a, DAY_LABELS[i % APP_WX_DAYS]));
        draw_weather_icon(g, wx_icon_of(a->wx_daycode[i]), x + cw / 2, fy + 78, t->ink, t->bg);
        char hi[24], lo[24];
        wx_fmt_temp(a, a->wx_max[i], hi, sizeof(hi));
        wx_fmt_temp(a, a->wx_min[i], lo, sizeof(lo));
        int hw2 = gfx_text_w(g, F_BOLD, 21, hi);
        int lw2 = gfx_text_w(g, F_REG, 17, lo);
        int hx = x + (cw - (hw2 + 8 + lw2)) / 2;
        gfx_text(g, F_BOLD, 21, hx, fy + 130, t->ink, hi);
        gfx_text(g, F_REG, 17, hx + hw2 + 8, fy + 130, t->sub, lo);
        const char *d = T(a, wx_desc_key(a->wx_daycode[i]));
        int dw = gfx_text_w(g, F_REG, 14, d);
        if (dw > cw - 16)
            gfx_text_ellipsis(g, F_REG, 14, x + 10, fy + 166, cw - 20, t->sub, d);
        else
            gfx_text(g, F_REG, 14, x + (cw - dw) / 2, fy + 166, t->sub, d);
    }
    if (a->wx_menu)
        draw_weather_menu(a, g);
}

/* ---- page: Agenda ---- */

static void draw_agenda_menu(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int x = 70, w = 460, header = 58, item_h = 48, pad = 14;
    int h = header + AGENDA_MENU_ROWS * item_h + pad;
    int y = (TAB_Y - h) / 2 + 20;
    gfx_fill(g, x, y, w, h, t->bg);
    gfx_frame(g, x, y, w, h, 3, t->ink);
    gfx_text(g, F_BOLD, 20, x + 24, y + 38, t->ink, T(a, "Agenda"));
    gfx_fill(g, x + 16, y + header - 4, w - 32, 1, t->ink);
    const char *lbl[AGENDA_MENU_ROWS];
    if (a->ag_mode == 0) {
        lbl[0] = T(a, "Ajouter un événement");
        lbl[1] = T(a, "Aujourd’hui");
        lbl[2] = T(a, "Fermer");
    } else {
        lbl[0] = T(a, "Ajouter un événement");
        lbl[1] = T(a, "Supprimer l’événement");
        lbl[2] = T(a, "Retour au mois");
    }
    for (int i = 0; i < AGENDA_MENU_ROWS; i++) {
        int iy = y + header + i * item_h;
        int sel = i == a->ag_menu_sel;
        if (sel)
            gfx_fill(g, x + 3, iy + 2, w - 6, item_h - 4, t->sel_bg);
        gfx_text_ellipsis(g, F_REG, 19, x + 24, iy + 31, w - 48, sel ? t->sel_ink : t->ink, lbl[i]);
    }
}

static void draw_agenda(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    if (a->ag_mode == 0) {
        char sub[96];
        int m = a->ag_month;
        if (m < 1)
            m = 1;
        if (m > 12)
            m = 12;
        snprintf(sub, sizeof(sub), "%s %d", T(a, MONTH_KEYS[m - 1]), a->ag_year);
        draw_heading_plain(a, g, "Agenda", sub);
        gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_BOT - CONTENT_TOP, t->bg);
        int x0 = 10, col_w = 83;
        int hy = CONTENT_TOP + 16;
        for (int c = 0; c < 7; c++) {
            const char *wd = T(a, WDAY_KEYS[c]);
            int ww = gfx_text_w(g, F_BOLD, 13, wd);
            gfx_text(g, F_BOLD, 13, x0 + c * col_w + (col_w - ww) / 2, hy, t->sub, wd);
        }
        int gy = CONTENT_TOP + 26, row_h = 88;
        long first = days_from_civil(a->ag_year, a->ag_month, 1);
        int wd1 = weekday_mon(a->ag_year, a->ag_month, 1);
        for (int cell = 0; cell < 42; cell++) {
            long z = first - wd1 + cell;
            int cy, cm, cd;
            civil_from_days(z, &cy, &cm, &cd);
            int r = cell / 7, c = cell % 7;
            int x = x0 + c * col_w, y = gy + r * row_h;
            int in_month = cy == a->ag_year && cm == a->ag_month;
            int sel = cy == a->ag_year && cm == a->ag_month && cd == a->ag_day;
            int today = cy == TODAY_YEAR && cm == TODAY_MONTH && cd == TODAY_DAY;
            uint8_t bg = sel ? t->sel_bg : in_month ? t->bg : t->bar_bg;
            uint8_t ink = sel ? t->sel_ink : in_month ? t->ink : t->muted;
            uint8_t subc = sel ? t->sel_sub : t->sub;
            gfx_fill(g, x + 1, y + 1, col_w - 2, row_h - 2, bg);
            char num[8];
            snprintf(num, sizeof(num), "%d", cd);
            gfx_text(g, (today || sel) ? F_BOLD : F_REG, 15, x + 6, y + 20, ink, num);
            if (today && !sel)
                fill_circle(g, x + col_w - 12, y + 15, 4, t->ink);
            int ids[MAX_EVENTS];
            int n = agenda_day_events(a, cy, cm, cd, ids);
            for (int k = 0; k < n && k < 2; k++)
                gfx_text_ellipsis(g, F_REG, 10, x + 6, y + 38 + k * 15, col_w - 12, ink,
                                  a->events[ids[k]].title);
            if (n > 2) {
                char more[8];
                snprintf(more, sizeof(more), "+%d", n - 2);
                gfx_text(g, F_BOLD, 10, x + 6, y + 68, subc, more);
            }
            gfx_frame(g, x, y, col_w, row_h, 1, t->line);
        }
        if (a->ag_menu)
            draw_agenda_menu(a, g);
        return;
    }
    char longd[96];
    fmt_date_long(a, a->ag_year, a->ag_month, a->ag_day, longd, sizeof(longd));
    draw_heading_plain(a, g, "Agenda", longd);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_BOT - CONTENT_TOP, t->bg);
    int ids[MAX_EVENTS];
    int n = agenda_day_events(a, a->ag_year, a->ag_month, a->ag_day, ids);
    int total = n + 1;
    int vis = 6, row_h = (CONTENT_BOT - CONTENT_TOP) / vis;
    if (a->ag_ev_sel < 0)
        a->ag_ev_sel = 0;
    if (a->ag_ev_sel >= total)
        a->ag_ev_sel = total - 1;
    a->open_scroll = a->ag_ev_sel >= vis ? a->ag_ev_sel - vis + 1 : 0;
    for (int row = 0; row < vis; row++) {
        int idx = a->open_scroll + row;
        if (idx >= total)
            break;
        int y = CONTENT_TOP + row * row_h, mid = y + row_h / 2;
        int sel = idx == a->ag_ev_sel;
        uint8_t bg = sel ? t->sel_bg : t->bg;
        uint8_t ink = sel ? t->sel_ink : t->ink;
        uint8_t subc = sel ? t->sel_sub : t->sub;
        gfx_fill(g, 0, y, SCREEN_W, row_h, bg);
        if (idx < n) {
            Event *e = &a->events[ids[idx]];
            char hm[16];
            if (e->hour >= 0)
                snprintf(hm, sizeof(hm), "%02d:%02d", e->hour, e->minute);
            else
                snprintf(hm, sizeof(hm), "%s", T(a, "Journée"));
            gfx_fill(g, 20, y + 18, 4, row_h - 36, ink);
            gfx_text(g, F_BOLD, 16, 36, y + 36, subc, hm);
            gfx_text_ellipsis(g, F_BOLD, 22, 36, y + 68, 520, ink, e->title);
        } else {
            gfx_text(g, F_BOLD, 20, 28, mid + 7, ink, T(a, "Ajouter un événement…"));
            draw_chevron(g, 556, mid, subc);
            if (n == 0)
                gfx_text_ellipsis(g, F_REG, 15, 28, y + row_h + 46, 544, t->sub,
                                  T(a, "Aucun événement ce jour"));
        }
        if (!sel)
            gfx_fill(g, 0, y + row_h - 1, SCREEN_W, 1, t->line);
    }
    draw_scrollbar(t, g, a->open_scroll, total, vis, CONTENT_TOP, CONTENT_BOT);
    if (a->ag_menu)
        draw_agenda_menu(a, g);
}

/* ---- page: Tâches ---- */

static void draw_task_editor(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    char title[96] = "";
    if (a->open_sel >= 0 && a->open_sel < a->ntasks)
        snprintf(title, sizeof(title), "%s", a->tasks[a->open_sel].title);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_BOT - CONTENT_TOP, t->bg);
    gfx_text_ellipsis(g, F_BOLD, 23, 28, CONTENT_TOP + 42, 544, t->ink, T(a, "Date et heure"));
    gfx_text_ellipsis(g, F_REG, 16, 28, CONTENT_TOP + 72, 544, t->sub, title);
    static const char *const FL[5] = {"Jour", "Mois", "Année", "Heure", "Minute"};
    int vals[5] = {a->task_td, a->task_tm, a->task_ty, a->task_th, a->task_tmin};
    int bw = 100, gap = 12, by = CONTENT_TOP + 108, bh = 100;
    for (int i = 0; i < 5; i++) {
        int x = 28 + i * (bw + gap);
        int sel = a->task_field == i;
        uint8_t bg = sel ? t->sel_bg : t->bar_bg;
        uint8_t ink = sel ? t->sel_ink : t->ink;
        uint8_t subc = sel ? t->sel_sub : t->sub;
        draw_round_rect(g, x, by, bw, bh, 10, 2, sel ? t->sel_bg : t->line, bg);
        int lw = gfx_text_w(g, F_REG, 13, T(a, FL[i]));
        gfx_text(g, F_REG, 13, x + (bw - lw) / 2, by + 26, subc, T(a, FL[i]));
        char vb[16];
        snprintf(vb, sizeof(vb), i == 2 ? "%04d" : "%02d", vals[i]);
        int vw = gfx_text_w(g, F_BOLD, 30, vb);
        gfx_text(g, F_BOLD, 30, x + (bw - vw) / 2, by + 74, ink, vb);
        int cx = x + bw / 2;
        gfx_line(g, cx - 5, by + 40, cx, by + 35, 2, subc);
        gfx_line(g, cx, by + 35, cx + 5, by + 40, 2, subc);
        gfx_line(g, cx - 5, by + bh - 14, cx, by + bh - 9, 2, subc);
        gfx_line(g, cx, by + bh - 9, cx + 5, by + bh - 14, 2, subc);
    }
    char prev[160];
    snprintf(prev, sizeof(prev), "%s %02d/%02d/%04d %02d:%02d", T(a, "Rappel le"), a->task_td, a->task_tm,
             a->task_ty, a->task_th, a->task_tmin);
    gfx_text_ellipsis(g, F_BOLD, 19, 28, by + bh + 54, 544, t->ink, prev);
    gfx_text_ellipsis(g, F_REG, 15, 28, by + bh + 86, 544, t->sub,
                      T(a, "Une notification s’affichera à cette heure."));
}

static void draw_tasks_menu(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int x = 70, w = 460, header = 58, item_h = 48, pad = 14;
    int h = header + TASK_MENU_ROWS * item_h + pad;
    int y = (TAB_Y - h) / 2 + 20;
    gfx_fill(g, x, y, w, h, t->bg);
    gfx_frame(g, x, y, w, h, 3, t->ink);
    gfx_text(g, F_BOLD, 20, x + 24, y + 38, t->ink, T(a, "Tâches"));
    gfx_fill(g, x + 16, y + header - 4, w - 32, 1, t->ink);
    static const char *const LBL[TASK_MENU_ROWS] = {"Ajouter une tâche", "Date et heure", "Notification",
                                                    "Supprimer la tâche", "Retour"};
    int has = a->open_sel >= 0 && a->open_sel < a->ntasks;
    for (int i = 0; i < TASK_MENU_ROWS; i++) {
        int iy = y + header + i * item_h;
        int sel = i == a->task_menu_sel;
        if (sel)
            gfx_fill(g, x + 3, iy + 2, w - 6, item_h - 4, t->sel_bg);
        uint8_t ink = sel ? t->sel_ink : t->ink;
        uint8_t subc = sel ? t->sel_sub : t->sub;
        const char *val = "";
        if (i == 2 && has)
            val = T(a, a->tasks[a->open_sel].notif ? "Oui" : "Non");
        else if (i == 1 && has && a->tasks[a->open_sel].year > 0)
            val = T(a, "Modifiée");
        int vw = val[0] ? gfx_text_w(g, F_REG, 17, val) : 0;
        gfx_text_ellipsis(g, F_REG, 19, x + 24, iy + 31, w - 48 - (vw ? vw + 14 : 0), ink, T(a, LBL[i]));
        if (vw)
            gfx_text(g, F_REG, 17, x + w - 24 - vw, iy + 31, subc, val);
    }
}

static void draw_tasks(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int done = 0;
    for (int i = 0; i < a->ntasks; i++)
        if (a->tasks[i].done)
            done++;
    char sub[96];
    snprintf(sub, sizeof(sub), "%d %s %d %s", done, T(a, "sur"), a->ntasks,
             T(a, a->ntasks > 1 ? "terminées" : "terminée"));
    draw_heading_plain(a, g, "Tâches", sub);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_BOT - CONTENT_TOP, t->bg);
    if (a->task_edit) {
        draw_task_editor(a, g);
        return;
    }
    int total = a->ntasks + 1;
    int vis = TASK_VIS, row_h = (CONTENT_BOT - CONTENT_TOP) / vis;
    if (a->open_sel < 0)
        a->open_sel = 0;
    if (a->open_sel >= total)
        a->open_sel = total - 1;
    a->open_scroll = a->open_sel >= vis ? a->open_sel - vis + 1 : 0;
    for (int row = 0; row < vis; row++) {
        int idx = a->open_scroll + row;
        if (idx >= total)
            break;
        Task *tk = idx < a->ntasks ? &a->tasks[idx] : NULL;
        int y = CONTENT_TOP + row * row_h, mid = y + row_h / 2;
        int selected = idx == a->open_sel;
        uint8_t bg = selected ? t->sel_bg : t->bg;
        uint8_t ink = selected ? t->sel_ink : t->ink;
        uint8_t subc = selected ? t->sel_sub : t->sub;
        gfx_fill(g, 0, y, SCREEN_W, row_h, bg);
        if (tk) {
            draw_check(g, 28, mid - 13, 26, tk->done, ink, bg);
            uint8_t tc = tk->done ? subc : ink;
            int tw = gfx_text_ellipsis(g, F_REG, 20, 68, y + 38, 500, tc, tk->title);
            if (tk->done)
                gfx_fill(g, 66, y + 30, tw + 4, 2, tc);
            char info[120];
            if (tk->year > 0) {
                snprintf(info, sizeof(info), "%s %02d/%02d/%04d %02d:%02d", T(a, "Rappel le"), tk->day, tk->month,
                         tk->year, tk->hour, tk->minute);
                if (tk->notif) {
                    size_t l = strlen(info);
                    snprintf(info + l, sizeof(info) - l, " · %s", T(a, "Notification"));
                }
            } else {
                snprintf(info, sizeof(info), "%s", T(a, "Sans date"));
            }
            gfx_text_ellipsis(g, F_REG, 14, 68, y + 64, 500, subc, info);
        } else {
            draw_round_rect(g, 30, mid - 13, 26, 26, 4, 2, ink, bg);
            gfx_fill(g, 36, mid - 1, 14, 2, ink);
            gfx_fill(g, 42, mid - 7, 2, 14, ink);
            gfx_text(g, F_BOLD, 20, 72, mid + 7, ink, T(a, "Ajouter une tâche…"));
        }
        if (!selected)
            gfx_fill(g, 0, y + row_h - 1, SCREEN_W, 1, t->line);
    }
    draw_scrollbar(t, g, a->open_scroll, total, vis, CONTENT_TOP, CONTENT_BOT);
    if (a->task_menu)
        draw_tasks_menu(a, g);
}

/* ---- Trophies app: badges, monthly Wrapped and yearly Bilan ---- */

static const char *month_name(const App *a, int m)
{
    static const char *const FR[12] = {"janvier", "f\xC3\xA9" "vrier", "mars", "avril", "mai", "juin", "juillet",
                                       "ao\xC3\xBB" "t", "septembre", "octobre", "novembre", "d\xC3\xA9" "cembre"};
    static const char *const EN[12] = {"January", "February", "March", "April", "May", "June", "July",
                                       "August", "September", "October", "November", "December"};
    if (m < 1 || m > 12)
        return "";
    return a->lang == 1 ? EN[m - 1] : FR[m - 1];
}

/* Tab strip of the Trophies app: Trophées | Wrapped | Bilan. */
static void draw_trophy_tabs(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    static const char *const NAMES[3] = {"Troph\xC3\xA9" "es", "Wrapped", "Bilan"};
    int y = CONTENT_TOP, h = 42, w = SCREEN_W / 3;
    for (int i = 0; i < 3; i++) {
        int x = i * w;
        int on = a->trophy_view == i;
        gfx_fill(g, x, y, w, h, on ? t->sel_bg : t->bg);
        if (!on)
            gfx_fill(g, x, y + h - 1, w, 1, t->line);
        int tw = gfx_text_w(g, F_BOLD, 17, T(a, NAMES[i]));
        gfx_text(g, F_BOLD, 17, x + (w - tw) / 2, y + 28, on ? t->sel_ink : t->ink, T(a, NAMES[i]));
    }
    gfx_fill(g, 0, y + h, SCREEN_W, 1, t->ink);
}

/* Big value box at the top of Wrapped and Bilan. */
static void draw_wrap_hero(Gfx *g, const Theme *t, int y, const char *big, const char *small)
{
    draw_round_rect(g, 24, y, SCREEN_W - 48, 100, 14, 1, t->ink, t->bar_bg);
    int bw = gfx_text_w(g, F_BOLD, 44, big);
    if (bw > SCREEN_W - 96)
        gfx_text_ellipsis(g, F_BOLD, 44, 44, y + 54, SCREEN_W - 88, t->ink, big);
    else
        gfx_text(g, F_BOLD, 44, (SCREEN_W - bw) / 2, y + 54, t->ink, big);
    int sw = gfx_text_w(g, F_REG, 16, small);
    if (sw > SCREEN_W - 96)
        gfx_text_ellipsis(g, F_REG, 16, 44, y + 82, SCREEN_W - 88, t->sub, small);
    else
        gfx_text(g, F_REG, 16, (SCREEN_W - sw) / 2, y + 82, t->sub, small);
}

/* Highlighted book or month box ("kicker" small label, title, footer line). */
static void draw_wrap_card(Gfx *g, const Theme *t, int y, int h, const char *kicker, const char *title, const char *foot)
{
    draw_round_rect(g, 24, y, SCREEN_W - 48, h, 12, 1, t->ink, t->bg);
    gfx_text_ellipsis(g, F_BOLD, 12, 44, y + 20, SCREEN_W - 88, t->sub, kicker);
    gfx_text_ellipsis(g, F_BOLD, 21, 44, y + 45, SCREEN_W - 88, t->ink, title);
    if (foot && foot[0])
        gfx_text_ellipsis(g, F_REG, 14, 44, y + h - 10, SCREEN_W - 88, t->sub, foot);
}

/* One "label ..... value" row of Wrapped / Bilan (step 42 px between rows). */
static void draw_stat_row(Gfx *g, const Theme *t, int x, int y, int w, const char *label, const char *value)
{
    gfx_text_ellipsis(g, F_REG, 18, x + 12, y + 28, w - 190, t->ink, label);
    int vw = gfx_text_w(g, F_BOLD, 19, value);
    gfx_text(g, F_BOLD, 19, x + w - 12 - vw, y + 28, t->ink, value);
    gfx_fill(g, x + 12, y + 42, w - 24, 1, t->line);
}

/* Wrapped of the current month: updates itself every month. */
static void draw_wrapped(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    MonthStat *ms = mstat_find(a, a->today_y, a->today_m, 0);
    char sub[64];
    snprintf(sub, sizeof(sub), "%s %d", month_name(a, a->today_m), a->today_y);
    draw_heading_plain(a, g, "Wrapped", sub);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_BOT - CONTENT_TOP, t->bg);
    draw_trophy_tabs(a, g);
    int minutes = ms ? ms->minutes : 0, pages = ms ? ms->pages : 0, words = ms ? ms->words : 0;
    int turns = ms ? ms->turns : 0, started = ms ? ms->started : 0, finished = ms ? ms->finished : 0;
    int days = ms ? ms->days : 0;
    char dur[32], s1[80], num[24], val[24];
    fmt_duration(a, minutes, dur, sizeof(dur));
    snprintf(s1, sizeof(s1), "%s %s", T(a, "de lecture en"), month_name(a, a->today_m));
    draw_wrap_hero(g, t, 192, dur, s1);
    if (ms && ms->top_title[0]) {
        char foot[64], td[32];
        fmt_duration(a, ms->top_minutes, td, sizeof(td));
        snprintf(foot, sizeof(foot), "%s %s", td, T(a, "de lecture ce mois-ci"));
        draw_wrap_card(g, t, 304, 88, T(a, "LIVRE DU MOIS"), ms->top_title, foot);
    } else {
        draw_wrap_card(g, t, 304, 88, T(a, "LIVRE DU MOIS"), T(a, "Aucun livre ce mois-ci"),
                       T(a, "Ouvre un livre pour remplir ton Wrapped"));
    }
    int y = 404, w = SCREEN_W - 48;
    fmt_count(pages, num, sizeof(num));
    draw_stat_row(g, t, 24, y, w, T(a, "Pages lues"), num);
    fmt_count(words, num, sizeof(num));
    draw_stat_row(g, t, 24, y + 42, w, T(a, "Mots lus"), num);
    fmt_count(turns, num, sizeof(num));
    draw_stat_row(g, t, 24, y + 84, w, T(a, "Pages tourn\xC3\xA9" "es"), num);
    snprintf(val, sizeof(val), "%d", started);
    draw_stat_row(g, t, 24, y + 126, w, T(a, "Livres commenc\xC3\xA9s"), val);
    snprintf(val, sizeof(val), "%d", finished);
    draw_stat_row(g, t, 24, y + 168, w, T(a, "Livres termin\xC3\xA9s"), val);
    snprintf(val, sizeof(val), "%d", days);
    draw_stat_row(g, t, 24, y + 210, w, T(a, "Jours de lecture"), val);
    gfx_text_ellipsis(g, F_REG, 13, 24, 704, SCREEN_W - 48, t->sub,
                      T(a, "Mis \xC3\xA0 jour chaque mois : un nouveau Wrapped commence le 1er."));
}

/* Yearly Bilan: totals of the year, best month and most read book. */
static void draw_bilan(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int year = a->today_y, has = 0;
    for (int i = 0; i < a->mstat_n; i++)
        if (a->mstat[i].year == year && (a->mstat[i].minutes > 0 || a->mstat[i].pages > 0))
            has = 1;
    if (!has) {
        int prev = 0;
        for (int i = 0; i < a->mstat_n; i++)
            if (a->mstat[i].year < year && a->mstat[i].year > prev && a->mstat[i].minutes > 0)
                prev = a->mstat[i].year;
        if (prev > 0)
            year = prev;
    }
    char sub[96];
    if (year == a->today_y)
        snprintf(sub, sizeof(sub), "%d", year);
    else
        snprintf(sub, sizeof(sub), "%d \xC2\xB7 %s", year, T(a, "ann\xC3\xA9" "e pr\xC3\xA9" "c\xC3\xA9" "dente"));
    draw_heading_plain(a, g, "Bilan", sub);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_BOT - CONTENT_TOP, t->bg);
    draw_trophy_tabs(a, g);
    int minutes = 0, pages = 0, words = 0, turns = 0, started = 0, finished = 0, days = 0;
    MonthStat *bm = NULL;
    for (int i = 0; i < a->mstat_n; i++) {
        MonthStat *ms = &a->mstat[i];
        if (ms->year != year)
            continue;
        minutes += ms->minutes;
        pages += ms->pages;
        words += ms->words;
        turns += ms->turns;
        started += ms->started;
        finished += ms->finished;
        days += ms->days;
        if (!bm || ms->minutes > bm->minutes || (ms->minutes == bm->minutes && ms->pages > bm->pages))
            bm = ms;
    }
    char dur[32], s1[80], num[24], val[24];
    fmt_duration(a, minutes, dur, sizeof(dur));
    snprintf(s1, sizeof(s1), "%s %d", T(a, "de lecture en"), year);
    draw_wrap_hero(g, t, 192, dur, s1);
    if (minutes <= 0 && pages <= 0) {
        gfx_text_ellipsis(g, F_REG, 18, 24, 352, SCREEN_W - 48, t->sub,
                          T(a, "Ton bilan annuel se remplit au fil de tes lectures."));
        return;
    }
    int y = 300, w = SCREEN_W - 48;
    snprintf(val, sizeof(val), "%d", finished);
    draw_stat_row(g, t, 24, y, w, T(a, "Livres termin\xC3\xA9s"), val);
    snprintf(val, sizeof(val), "%d", started);
    draw_stat_row(g, t, 24, y + 42, w, T(a, "Livres commenc\xC3\xA9s"), val);
    fmt_count(pages, num, sizeof(num));
    draw_stat_row(g, t, 24, y + 84, w, T(a, "Pages lues"), num);
    snprintf(val, sizeof(val), "%d", days);
    draw_stat_row(g, t, 24, y + 126, w, T(a, "Jours de lecture"), val);
    fmt_count(turns, num, sizeof(num));
    draw_stat_row(g, t, 24, y + 168, w, T(a, "Pages tourn\xC3\xA9" "es"), num);
    fmt_count(words, num, sizeof(num));
    draw_stat_row(g, t, 24, y + 210, w, T(a, "Mots lus"), num);
    char msub[64], mfoot[80], md[32];
    if (bm && bm->minutes > 0) {
        snprintf(msub, sizeof(msub), "%s %d", month_name(a, bm->month), bm->year);
        fmt_duration(a, bm->minutes, md, sizeof(md));
        snprintf(mfoot, sizeof(mfoot), "%s %s", md, T(a, "de lecture"));
        draw_wrap_card(g, t, 558, 68, T(a, "MEILLEUR MOIS"), msub, mfoot);
    } else {
        draw_wrap_card(g, t, 558, 68, T(a, "MEILLEUR MOIS"), "-", "");
    }
    int top = -1;
    for (int i = 0; i < a->m.nbooks; i++)
        if (a->bk_minutes[i] > 0 && (top < 0 || a->bk_minutes[i] > a->bk_minutes[top]))
            top = i;
    if (top >= 0) {
        fmt_duration(a, a->bk_minutes[top], md, sizeof(md));
        snprintf(mfoot, sizeof(mfoot), "%s %s", md, T(a, "de lecture"));
        draw_wrap_card(g, t, 634, 74, T(a, "LIVRE LE PLUS LU"), a->books[top].title, mfoot);
    } else {
        draw_wrap_card(g, t, 634, 74, T(a, "LIVRE LE PLUS LU"), "-", "");
    }
}

/* ---- Wrapped and Bilan as slide decks (like a presentation) -------------- */

#define BCOV_W 150
#define BCOV_H 210
typedef struct {
    char file[256];
    int state; /* 0 = not tried, 1 = cover available, -1 = no cover */
    uint8_t px[BCOV_W * BCOV_H];
} BigCover;
static BigCover g_bcov[3];
static int g_bcov_next;

static int big_cover_state(App *a, const Book *b)
{
    if (!b || !b->downloaded || !b->file[0])
        return -1;
    for (int i = 0; i < 3; i++)
        if (g_bcov[i].state != 0 && !strcmp(g_bcov[i].file, b->file))
            return g_bcov[i].state;
    int slot = -1;
    for (int i = 0; i < 3; i++)
        if (g_bcov[i].state == 0) {
            slot = i;
            break;
        }
    if (slot < 0) {
        slot = g_bcov_next;
        g_bcov_next = (g_bcov_next + 1) % 3;
    }
    BigCover *c = &g_bcov[slot];
    memset(c, 0, sizeof(*c));
    snprintf(c->file, sizeof(c->file), "%s", b->file);
    c->state = app_book_cover(b->file, c->px, BCOV_W, BCOV_H) ? 1 : -1;
    return c->state;
}

/* Draws the real cover at a big size (cached); returns 1 when drawn. */
static int draw_big_cover(App *a, Gfx *g, const Book *b, int x, int y, int w, int h, uint8_t fg, uint8_t bg)
{
    if (w < 8 || h < 8 || big_cover_state(a, b) != 1)
        return 0;
    const uint8_t *px = NULL;
    for (int i = 0; i < 3; i++)
        if (g_bcov[i].state == 1 && !strcmp(g_bcov[i].file, b->file))
            px = g_bcov[i].px;
    if (!px)
        return 0;
    gfx_fill(g, x, y, w, h, bg);
    for (int ry = 0; ry < h; ry++) {
        int sy = ry * BCOV_H / h;
        if (sy >= BCOV_H)
            sy = BCOV_H - 1;
        for (int rx = 0; rx < w; rx++) {
            int sx = rx * BCOV_W / w;
            if (sx >= BCOV_W)
                sx = BCOV_W - 1;
            if (px[sy * BCOV_W + sx] < 150)
                gfx_fill(g, x + rx, y + ry, 1, 1, fg);
        }
    }
    gfx_frame(g, x, y, w, h, 3, fg);
    gfx_fill(g, x + 5, y + 2, 2, h - 4, fg);
    return 1;
}

/* Book cover for the posters: real cover or a drawn book with the title. */
static void draw_poster_cover(App *a, Gfx *g, const Book *b, int x, int y, int w, int h, uint8_t fg, uint8_t bg)
{
    if (b && draw_big_cover(a, g, b, x, y, w, h, fg, bg))
        return;
    gfx_fill(g, x, y, w, h, bg);
    gfx_frame(g, x, y, w, h, 3, fg);
    if (!b || !b->title[0]) {
        const char *q = "?";
        int qw = gfx_text_w(g, F_SERIF, 64, q);
        gfx_text(g, F_SERIF, 64, x + (w - qw) / 2, y + h / 2 + 22, fg, q);
        return;
    }
    gfx_fill(g, x + 9, y + 4, 3, h - 8, fg);
    draw_wrap(g, F_SERIF, 17, x + 21, y + 28, w - 34, 22, 7, fg, b->title);
    gfx_fill(g, x + 20, y + h - 48, w - 36, 1, fg);
    gfx_text_ellipsis(g, F_REG, 13, x + 18, y + h - 24, w - 32, fg, b->author);
}

static int book_at_title(const App *a, const char *title)
{
    if (!title || !title[0])
        return -1;
    for (int i = 0; i < a->m.nbooks; i++)
        if (a->books[i].title[0] && !strcasecmp(a->books[i].title, title))
            return i;
    return -1;
}

static void deck_kicker(App *a, Gfx *g, int y, const char *text)
{
    const Theme *t = theme(a);
    const char *s = T(a, text);
    int w = gfx_text_w(g, F_BOLD, 14, s);
    if (w > SCREEN_W - 48)
        gfx_text_ellipsis(g, F_BOLD, 14, 24, y, SCREEN_W - 48, t->sub, s);
    else
        gfx_text(g, F_BOLD, 14, (SCREEN_W - w) / 2, y, t->sub, s);
}

static void deck_center(Gfx *g, FontStyle fs, int px, int y, uint8_t color, const char *s)
{
    int w = gfx_text_w(g, fs, px, s);
    if (w > SCREEN_W - 48)
        gfx_text_ellipsis(g, fs, px, 24, y, SCREEN_W - 48, color, s);
    else
        gfx_text(g, fs, px, (SCREEN_W - w) / 2, y, color, s);
}

static void deck_footer(App *a, Gfx *g, int n, int cur)
{
    const Theme *t = theme(a);
    int y = 700, gap = 22, total = (n - 1) * gap;
    int x0 = (SCREEN_W - total) / 2;
    for (int i = 0; i < n; i++) {
        int cx = x0 + i * gap;
        if (i == cur)
            gfx_fill(g, cx - 5, y - 5, 11, 11, t->ink);
        else
            gfx_frame(g, cx - 3, y - 3, 7, 7, 1, t->sub);
    }
    gfx_text(g, F_REG, 12, 26, y + 4, t->sub, T(a, "Boutons pages"));
    char pg[16];
    snprintf(pg, sizeof(pg), "%d/%d", cur + 1, n);
    gfx_text(g, F_BOLD, 14, SCREEN_W - 66, y + 4, t->sub, pg);
}

static void deck_card(Gfx *g, const Theme *t, int x, int y, int w, int h, const char *value, const char *label)
{
    draw_round_rect(g, x, y, w, h, 14, 1, t->track, t->bar_bg);
    if (gfx_text_w(g, F_BOLD, 40, value) > w - 20)
        gfx_text_ellipsis(g, F_BOLD, 40, x + 10, y + h / 2 + 6, w - 20, t->ink, value);
    else {
        int vw = gfx_text_w(g, F_BOLD, 40, value);
        gfx_text(g, F_BOLD, 40, x + (w - vw) / 2, y + h / 2 + 6, t->ink, value);
    }
    if (gfx_text_w(g, F_REG, 14, label) > w - 16)
        gfx_text_ellipsis(g, F_REG, 14, x + 8, y + h - 12, w - 16, t->sub, label);
    else {
        int lw = gfx_text_w(g, F_REG, 14, label);
        gfx_text(g, F_REG, 14, x + (w - lw) / 2, y + h - 12, t->sub, label);
    }
}

static void deck_bar(Gfx *g, const Theme *t, int x, int y, int w, int h, int pct)
{
    if (pct < 0)
        pct = 0;
    if (pct > 100)
        pct = 100;
    gfx_fill(g, x, y, w, h, t->track);
    if (pct > 0)
        gfx_fill(g, x, y, w * pct / 100, h, t->ink);
}

/* Month shown by the Wrapped: the current month, or the latest month with
 * reading data when the current one is still empty. */
static MonthStat *wrapped_pick_month(App *a, int *py, int *pm)
{
    int ok = clock_ok(a);
    int y = ok ? a->today_y : 0, m = ok ? a->today_m : 0;
    MonthStat *ms = ok ? mstat_find(a, y, m, 0) : NULL;
    int cur_has = ms && (ms->minutes > 0 || ms->pages > 0 || ms->turns > 0 || ms->started > 0 || ms->finished > 0);
    if (!cur_has) {
        MonthStat *best = NULL;
        for (int i = 0; i < a->mstat_n; i++) {
            MonthStat *c = &a->mstat[i];
            if (c->year < 2020 || c->year > 2100 || c->month < 1 || c->month > 12)
                continue;
            if (c->minutes <= 0 && c->pages <= 0 && c->turns <= 0)
                continue;
            if (ok && c->year * 12 + c->month > y * 12 + m)
                continue;
            if (!best || c->year * 12 + c->month > best->year * 12 + best->month)
                best = c;
        }
        if (best) {
            ms = best;
            y = best->year;
            m = best->month;
        }
    }
    *py = y;
    *pm = m;
    return ms;
}

static void wrapped_top3(App *a, int y, int m, int *ids, int *mins)
{
    ids[0] = ids[1] = ids[2] = -1;
    mins[0] = mins[1] = mins[2] = 0;
    if (a->m_top_ym != y * 12 + m)
        return;
    for (int i = 0; i < a->m.nbooks; i++) {
        int v = a->m_top_min[i];
        if (v <= 0)
            continue;
        for (int k = 0; k < 3; k++) {
            if (v > mins[k]) {
                for (int j = 2; j > k; j--) {
                    mins[j] = mins[j - 1];
                    ids[j] = ids[j - 1];
                }
                mins[k] = v;
                ids[k] = i;
                break;
            }
        }
    }
}

static void month_cap(const App *a, int m, char *out, size_t n)
{
    const char *mn = month_name(a, m);
    size_t ml = strlen(mn);
    if (ml >= n)
        ml = n - 1;
    memcpy(out, mn, ml);
    out[ml] = '\0';
    if (out[0] >= 'a' && out[0] <= 'z')
        out[0] = (char)(out[0] - 'a' + 'A');
}

/* Wrapped of the month, 5 slides: poster, time, pages, book of the month, top 3. */
static void draw_wrapped_deck(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int y = a->today_y, m = a->today_m;
    MonthStat *ms = wrapped_pick_month(a, &y, &m);
    int valid = y >= 2020 && y <= 2100 && m >= 1 && m <= 12;
    char sub[96];
    if (valid)
        snprintf(sub, sizeof(sub), "%s %d", month_name(a, m), y);
    else
        snprintf(sub, sizeof(sub), "%s", T(a, "aucune donn\xC3\xA9" "e"));
    draw_heading_plain(a, g, "Wrapped", sub);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_BOT - CONTENT_TOP, t->bg);
    draw_trophy_tabs(a, g);
    int sl = a->trophy_slide;
    if (sl < 0 || sl >= 5)
        sl = 0;
    int minutes = ms ? ms->minutes : 0, pages = ms ? ms->pages : 0, words = ms ? ms->words : 0;
    int turns = ms ? ms->turns : 0, finished = ms ? ms->finished : 0;
    int days = ms ? ms->days : 0;
    char dur[32], val[24], lab[96], line[128];
    fmt_duration(a, minutes, dur, sizeof(dur));
    int top = ms && ms->top_title[0] ? book_at_title(a, ms->top_title) : -1;
    const Book *tb = top >= 0 ? &a->books[top] : NULL;

    if (sl == 0) {
        deck_kicker(a, g, 214, "WRAPPED");
        if (valid) {
            char mc[48];
            month_cap(a, m, mc, sizeof(mc));
            snprintf(lab, sizeof(lab), "%s %d", mc, y);
            deck_center(g, F_BOLD, 46, 276, t->ink, lab);
        } else {
            deck_center(g, F_BOLD, 46, 276, t->ink, "Wrapped");
        }
        draw_poster_cover(a, g, tb, (SCREEN_W - BCOV_W) / 2, 298, BCOV_W, BCOV_H, t->ink, t->bar_bg);
        if (tb) {
            deck_center(g, F_BOLD, 21, 542, t->ink, tb->title);
            if (tb->author[0])
                deck_center(g, F_REG, 15, 566, t->sub, tb->author);
        } else {
            deck_center(g, F_BOLD, 20, 542, t->sub, T(a, "Aucun livre ce mois-ci"));
            deck_center(g, F_REG, 15, 566, t->sub, T(a, "Ouvre un livre pour remplir ton Wrapped"));
        }
        deck_center(g, F_BOLD, 36, 628, t->ink, dur);
        snprintf(lab, sizeof(lab), "%s %s", T(a, "de lecture en"), valid ? month_name(a, m) : "");
        deck_center(g, F_REG, 15, 650, t->sub, lab);
    } else if (sl == 1) {
        deck_kicker(a, g, 214, "TEMPS DE LECTURE");
        gfx_text(g, F_BOLD, 52, 30, 292, t->ink, dur);
        snprintf(lab, sizeof(lab), "%s %d", T(a, "de lecture en"), y);
        gfx_text(g, F_REG, 16, 30, 322, t->sub, lab);
        int cw = 262, chh = 104, x1 = 28, x2 = 310, y1 = 354, y2 = 474;
        snprintf(val, sizeof(val), "%d", days);
        deck_card(g, t, x1, y1, cw, chh, val, T(a, "Jours de lecture"));
        fmt_duration(a, days > 0 ? minutes / days : 0, val, sizeof(val));
        deck_card(g, t, x2, y1, cw, chh, val, T(a, "Moyenne par jour"));
        snprintf(val, sizeof(val), "%d", a->streak);
        deck_card(g, t, x1, y2, cw, chh, val, T(a, "S\xC3\xA9" "rie (jours)"));
        snprintf(val, sizeof(val), "%d", finished);
        deck_card(g, t, x2, y2, cw, chh, val, T(a, "Livres termin\xC3\xA9" "s"));
    } else if (sl == 2) {
        deck_kicker(a, g, 214, "PAGES & MOTS");
        int cw = SCREEN_W - 56, x = 28, chh = 112;
        fmt_count(pages, val, sizeof(val));
        deck_card(g, t, x, 250, cw, chh, val, T(a, "Pages lues"));
        fmt_count(words, val, sizeof(val));
        deck_card(g, t, x, 380, cw, chh, val, T(a, "Mots lus"));
        fmt_count(turns, val, sizeof(val));
        deck_card(g, t, x, 510, cw, chh, val, T(a, "Pages tourn\xC3\xA9" "es"));
    } else if (sl == 3) {
        deck_kicker(a, g, 214, "LIVRE DU MOIS");
        draw_poster_cover(a, g, tb, (SCREEN_W - BCOV_W) / 2, 246, BCOV_W, BCOV_H, t->ink, t->bar_bg);
        if (tb) {
            deck_center(g, F_BOLD, 25, 500, t->ink, tb->title);
            if (tb->author[0])
                deck_center(g, F_REG, 16, 526, t->sub, tb->author);
            fmt_duration(a, ms ? ms->top_minutes : 0, dur, sizeof(dur));
            snprintf(line, sizeof(line), "%s %s", dur, T(a, "de lecture"));
            deck_center(g, F_BOLD, 24, 578, t->ink, line);
            int pct = tb->progress;
            if (pct < 0)
                pct = 0;
            if (pct > 100)
                pct = 100;
            deck_bar(g, t, 40, 606, SCREEN_W - 80, 12, pct);
            snprintf(line, sizeof(line), "%s : %d %%", T(a, "Progression"), pct);
            deck_center(g, F_REG, 14, 644, t->sub, line);
        } else {
            deck_center(g, F_BOLD, 22, 480, t->sub, T(a, "Aucun livre ce mois-ci"));
        }
    } else {
        deck_kicker(a, g, 214, "TOP 3 LIVRES DU MOIS");
        int ids[3], tmins[3];
        wrapped_top3(a, y, m, ids, tmins);
        if (ids[0] < 0 && ms && ms->top_title[0]) {
            ids[0] = book_at_title(a, ms->top_title);
            tmins[0] = ms->top_minutes;
        }
        if (ids[0] < 0) {
            deck_center(g, F_REG, 18, 380, t->sub, T(a, "Pas encore assez de lecture ce mois-ci"));
        } else {
            for (int r = 0; r < 3; r++) {
                if (r > 0 && ids[r] < 0)
                    break;
                const Book *b = ids[r] >= 0 ? &a->books[ids[r]] : NULL;
                int ry = 238 + r * 148;
                draw_home_cover(a, g, b, 32, ry, 84, 118, t->ink, t->bar_bg, t->sub);
                char rk[8];
                snprintf(rk, sizeof(rk), "%d", r + 1);
                gfx_text(g, F_BOLD, 44, 128, ry + 74, t->ink, rk);
                gfx_text_ellipsis(g, F_BOLD, 20, 178, ry + 34, SCREEN_W - 200, t->ink, b ? b->title : "");
                if (b)
                    gfx_text_ellipsis(g, F_REG, 14, 178, ry + 58, SCREEN_W - 200, t->sub, b->author);
                fmt_duration(a, tmins[r], dur, sizeof(dur));
                gfx_text(g, F_BOLD, 17, 178, ry + 88, t->ink, dur);
                int pct = tmins[0] > 0 ? tmins[r] * 100 / tmins[0] : 0;
                deck_bar(g, t, 178, ry + 100, SCREEN_W - 220, 8, pct);
            }
        }
    }
    deck_footer(a, g, 5, sl);
}

typedef struct {
    int year, minutes, pages, words, turns, started, finished, days, months_active;
    MonthStat *best;
} BilanData;

static void bilan_compute(App *a, BilanData *d)
{
    memset(d, 0, sizeof(*d));
    int ok = clock_ok(a);
    int year = ok ? a->today_y : 0;
    int has = 0;
    for (int i = 0; i < a->mstat_n; i++) {
        MonthStat *ms = &a->mstat[i];
        if (ms->year == year && ms->year >= 2020 &&
            (ms->minutes > 0 || ms->pages > 0 || ms->turns > 0 || ms->started > 0))
            has = 1;
    }
    if (!has) {
        int prev = 0;
        for (int i = 0; i < a->mstat_n; i++) {
            MonthStat *ms = &a->mstat[i];
            if (ms->year >= 2020 && ms->year < year && ms->year > prev &&
                (ms->minutes > 0 || ms->pages > 0 || ms->turns > 0))
                prev = ms->year;
        }
        if (prev > 0)
            year = prev;
        else if (year < 2020) {
            for (int i = 0; i < a->mstat_n; i++)
                if (a->mstat[i].year >= 2020 && a->mstat[i].year > year)
                    year = a->mstat[i].year;
        }
    }
    d->year = year;
    for (int i = 0; i < a->mstat_n; i++) {
        MonthStat *ms = &a->mstat[i];
        if (year < 2020 || ms->year != year)
            continue;
        d->minutes += ms->minutes;
        d->pages += ms->pages;
        d->words += ms->words;
        d->turns += ms->turns;
        d->started += ms->started;
        d->finished += ms->finished;
        d->days += ms->days;
        if (ms->minutes > 0 || ms->pages > 0)
            d->months_active++;
        if (!d->best || ms->minutes > d->best->minutes ||
            (ms->minutes == d->best->minutes && ms->pages > d->best->pages))
            d->best = ms;
    }
    if (d->best && d->best->minutes <= 0 && d->best->pages <= 0)
        d->best = NULL;
}

static int bilan_top_book(App *a, int year, int *out_mins)
{
    int top = -1;
    *out_mins = 0;
    if (year >= 2020 && a->y_min_year == year) {
        for (int i = 0; i < a->m.nbooks; i++)
            if (a->y_min[i] > 0 && (top < 0 || a->y_min[i] > a->y_min[top]))
                top = i;
        if (top >= 0) {
            *out_mins = a->y_min[top];
            return top;
        }
    }
    /* No per-year minutes yet: most read book overall. */
    for (int i = 0; i < a->m.nbooks; i++)
        if (a->bk_minutes[i] > 0 && (top < 0 || a->bk_minutes[i] > a->bk_minutes[top]))
            top = i;
    if (top >= 0)
        *out_mins = a->bk_minutes[top];
    return top;
}

/* Yearly Bilan, 6 slides: poster, time, books, best month, chart, book of the year. */
static void draw_bilan_deck(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    BilanData d;
    bilan_compute(a, &d);
    int year = d.year;
    int yvalid = year >= 2020 && year <= 2100;
    char sub[96], ybuf[16];
    if (yvalid)
        snprintf(ybuf, sizeof(ybuf), "%d", year);
    else
        snprintf(ybuf, sizeof(ybuf), "-");
    if (yvalid && year == a->today_y)
        snprintf(sub, sizeof(sub), "%d", year);
    else if (yvalid)
        snprintf(sub, sizeof(sub), "%d \xC2\xB7 %s", year, T(a, "ann\xC3\xA9" "e pr\xC3\xA9" "c\xC3\xA9" "dente"));
    else
        snprintf(sub, sizeof(sub), "%s", T(a, "aucune donn\xC3\xA9" "e"));
    draw_heading_plain(a, g, "Bilan", sub);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_BOT - CONTENT_TOP, t->bg);
    draw_trophy_tabs(a, g);
    int sl = a->trophy_slide;
    if (sl < 0 || sl >= 6)
        sl = 0;
    char dur[32], val[24], lab[96], line[128];
    fmt_duration(a, d.minutes, dur, sizeof(dur));
    int ymins = 0;
    int top = bilan_top_book(a, year, &ymins);
    const Book *tb = top >= 0 ? &a->books[top] : NULL;
    int has_data = d.minutes > 0 || d.pages > 0 || d.turns > 0 || d.started > 0 || d.finished > 0;

    if (sl == 0) {
        deck_kicker(a, g, 214, "BILAN ANNUEL");
        deck_center(g, F_BOLD, 64, 280, t->ink, ybuf);
        draw_poster_cover(a, g, tb, (SCREEN_W - BCOV_W) / 2, 300, BCOV_W, BCOV_H, t->ink, t->bar_bg);
        if (tb) {
            deck_center(g, F_BOLD, 21, 544, t->ink, tb->title);
            if (tb->author[0])
                deck_center(g, F_REG, 15, 568, t->sub, tb->author);
        } else if (has_data) {
            deck_center(g, F_REG, 18, 544, t->sub, T(a, "Ton bilan annuel se remplit au fil de tes lectures."));
        } else {
            deck_center(g, F_BOLD, 20, 536, t->sub, T(a, "Aucune lecture enregistr\xC3\xA9" "e"));
            deck_center(g, F_REG, 15, 560, t->sub, T(a, "Ouvre un livre pour remplir ton Bilan"));
        }
        deck_center(g, F_BOLD, 34, 626, t->ink, dur);
        snprintf(lab, sizeof(lab), "%s %s", T(a, "de lecture en"), yvalid ? ybuf : "");
        deck_center(g, F_REG, 15, 648, t->sub, lab);
    } else if (sl == 1) {
        deck_kicker(a, g, 214, "TEMPS DE LECTURE");
        gfx_text(g, F_BOLD, 50, 30, 290, t->ink, dur);
        snprintf(lab, sizeof(lab), "%s %s", T(a, "de lecture en"), ybuf);
        gfx_text(g, F_REG, 16, 30, 320, t->sub, lab);
        int cw = 262, chh = 104, x1 = 28, x2 = 310, y1 = 352, y2 = 472;
        snprintf(val, sizeof(val), "%d", d.months_active);
        deck_card(g, t, x1, y1, cw, chh, val, T(a, "Mois actifs"));
        snprintf(val, sizeof(val), "%d", d.days);
        deck_card(g, t, x2, y1, cw, chh, val, T(a, "Jours de lecture"));
        fmt_duration(a, d.months_active > 0 ? d.minutes / d.months_active : 0, val, sizeof(val));
        deck_card(g, t, x1, y2, cw, chh, val, T(a, "Moyenne par mois"));
        snprintf(val, sizeof(val), "%d", a->streak);
        deck_card(g, t, x2, y2, cw, chh, val, T(a, "S\xC3\xA9" "rie (jours)"));
    } else if (sl == 2) {
        deck_kicker(a, g, 214, "LIVRES & PAGES");
        int cw = 262, chh = 132, x1 = 28, x2 = 310, y1 = 250, y2 = 398;
        snprintf(val, sizeof(val), "%d", d.finished);
        deck_card(g, t, x1, y1, cw, chh, val, T(a, "Livres termin\xC3\xA9" "s"));
        snprintf(val, sizeof(val), "%d", d.started);
        deck_card(g, t, x2, y1, cw, chh, val, T(a, "Livres commenc\xC3\xA9" "s"));
        fmt_count(d.pages, val, sizeof(val));
        deck_card(g, t, x1, y2, cw, chh, val, T(a, "Pages lues"));
        fmt_count(d.words, val, sizeof(val));
        deck_card(g, t, x2, y2, cw, chh, val, T(a, "Mots lus"));
        fmt_count(d.turns, val, sizeof(val));
        snprintf(line, sizeof(line), "%s : %s", T(a, "Pages tourn\xC3\xA9" "es"), val);
        deck_center(g, F_REG, 16, 580, t->sub, line);
    } else if (sl == 3) {
        deck_kicker(a, g, 214, "MEILLEUR MOIS");
        if (d.best) {
            char mc[48];
            month_cap(a, d.best->month, mc, sizeof(mc));
            deck_center(g, F_BOLD, 46, 282, t->ink, mc);
            snprintf(lab, sizeof(lab), "%s %d", month_name(a, d.best->month), year);
            deck_center(g, F_REG, 16, 306, t->sub, lab);
            fmt_duration(a, d.best->minutes, dur, sizeof(dur));
            snprintf(line, sizeof(line), "%s %s", dur, T(a, "de lecture"));
            deck_center(g, F_BOLD, 26, 352, t->ink, line);
            int mb = book_at_title(a, d.best->top_title);
            const Book *bb = mb >= 0 ? &a->books[mb] : NULL;
            draw_poster_cover(a, g, bb, (SCREEN_W - 130) / 2, 380, 130, 182, t->ink, t->bar_bg);
            if (bb)
                deck_center(g, F_BOLD, 20, 594, t->ink, bb->title);
            else if (d.best->top_title[0])
                deck_center(g, F_BOLD, 20, 594, t->ink, d.best->top_title);
        } else {
            deck_center(g, F_REG, 18, 380, t->sub, T(a, "Aucune lecture enregistr\xC3\xA9" "e"));
        }
    } else if (sl == 4) {
        deck_kicker(a, g, 212, "12 MOIS DE LECTURE");
        deck_center(g, F_REG, 15, 236, t->sub, ybuf);
        int vals[12], mx = 0;
        for (int m = 1; m <= 12; m++) {
            MonthStat *ms = yvalid ? mstat_find(a, year, m, 0) : NULL;
            vals[m - 1] = ms ? ms->minutes : 0;
            if (vals[m - 1] > mx)
                mx = vals[m - 1];
        }
        int base = 636, topy = 270, maxh = base - topy;
        int step = 44, bw = 30, x0 = (SCREEN_W - step * 12 + (step - bw)) / 2;
        static const char *const MI[12] = {"J", "F", "M", "A", "M", "J", "J", "A", "S", "O", "N", "D"};
        gfx_fill(g, x0 - 8, base, step * 12, 2, t->line);
        for (int i = 0; i < 12; i++) {
            int bx = x0 + i * step;
            int bh = (mx > 0 && vals[i] > 0) ? vals[i] * maxh / mx : 0;
            if (bh < 3 && vals[i] > 0)
                bh = 3;
            if (bh > 0)
                gfx_fill(g, bx, base - bh, bw, bh, t->ink);
            int on = d.best && d.best->month == i + 1 && vals[i] > 0;
            gfx_text(g, F_BOLD, 13, bx + (bw - gfx_text_w(g, F_BOLD, 13, MI[i])) / 2, base + 22,
                     on ? t->ink : t->sub, MI[i]);
        }
        if (d.best && mx > 0) {
            fmt_duration(a, d.best->minutes, dur, sizeof(dur));
            snprintf(line, sizeof(line), "%s : %s", T(a, "Meilleur mois"), dur);
            deck_center(g, F_BOLD, 16, 680, t->ink, line);
        } else {
            deck_center(g, F_REG, 16, 680, t->sub, T(a, "Aucune lecture enregistr\xC3\xA9" "e"));
        }
    } else {
        deck_kicker(a, g, 214, "LIVRE DE L'ANN\xC3\x89" "E");
        draw_poster_cover(a, g, tb, (SCREEN_W - BCOV_W) / 2, 246, BCOV_W, BCOV_H, t->ink, t->bar_bg);
        if (tb) {
            deck_center(g, F_BOLD, 25, 502, t->ink, tb->title);
            if (tb->author[0])
                deck_center(g, F_REG, 16, 528, t->sub, tb->author);
            fmt_duration(a, ymins, dur, sizeof(dur));
            snprintf(line, sizeof(line), "%s %s %s", dur, T(a, "de lecture en"), ybuf);
            deck_center(g, F_BOLD, 24, 584, t->ink, line);
            int pct = tb->progress;
            if (pct < 0)
                pct = 0;
            if (pct > 100)
                pct = 100;
            deck_bar(g, t, 40, 610, SCREEN_W - 80, 12, pct);
            snprintf(line, sizeof(line), "%s : %d %%", T(a, "Progression"), pct);
            deck_center(g, F_REG, 14, 646, t->sub, line);
        } else {
            deck_center(g, F_BOLD, 22, 500, t->sub, T(a, "Aucune lecture enregistr\xC3\xA9" "e"));
        }
    }
    deck_footer(a, g, 6, sl);
}

static void draw_trophies(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    if (a->trophy_view == 1) {
        draw_wrapped_deck(a, g);
        return;
    }
    if (a->trophy_view == 2) {
        draw_bilan_deck(a, g);
        return;
    }
    char sub[64];
    snprintf(sub, sizeof(sub), "%d / %d %s", a->trophies_unlocked, TROPHY_COUNT, T(a, "débloqués"));
    draw_heading_plain(a, g, "Trophées", sub);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_BOT - CONTENT_TOP, t->bg);
    draw_trophy_tabs(a, g);
    int top = CONTENT_TOP + 44;
    int row_h = (CONTENT_BOT - top) / TROPHY_VIS;
    for (int row = 0; row < TROPHY_VIS; row++) {
        int idx = a->open_scroll + row;
        if (idx >= TROPHY_COUNT)
            break;
        const TrophyDef *d = &TROPHIES[idx];
        int y = top + row * row_h;
        int selected = idx == a->open_sel;
        int un = trophy_unlocked(a, idx);
        uint8_t bg = selected ? t->sel_bg : t->bg;
        uint8_t ink = selected ? t->sel_ink : t->ink;
        uint8_t subc = selected ? t->sel_sub : t->sub;
        gfx_fill(g, 0, y, SCREEN_W, row_h, bg);
        draw_trophy_icon(g, 40, y + row_h / 2, 11, un ? ink : subc);
        char name[96];
        trophy_name(a, idx, name, sizeof(name));
        gfx_text_ellipsis(g, F_BOLD, 19, 76, y + 32, 340, un ? ink : subc, name);
        if (un) {
            const char *st = T(a, "Débloqué");
            int sw = gfx_text_w(g, F_BOLD, 14, st);
            gfx_text(g, F_BOLD, 14, 572 - sw, y + 32, ink, st);
        } else {
            char cur[24], goal[24], prog[64];
            trophy_num(trophy_value(a, d->metric), cur, sizeof(cur));
            trophy_num(d->target, goal, sizeof(goal));
            snprintf(prog, sizeof(prog), "%s / %s", cur, goal);
            int pw = gfx_text_w(g, F_REG, 14, prog);
            gfx_text(g, F_REG, 14, 572 - pw, y + 32, subc, prog);
        }
        gfx_text_ellipsis(g, F_REG, 13, 76, y + 54, 480, subc, T(a, trophy_group(d->metric)));
        if (!selected)
            gfx_fill(g, 0, y + row_h - 1, SCREEN_W, 1, t->line);
    }
    draw_scrollbar(t, g, a->open_scroll, TROPHY_COUNT, TROPHY_VIS, top, CONTENT_BOT);
    if (a->trophy_menu) {
        int x = 120, w = 360, header = 58, item_h = 48, pad = 14;
        int h = header + 2 * item_h + pad, y = (TAB_Y - h) / 2 + 20;
        gfx_fill(g, x, y, w, h, t->bg);
        gfx_frame(g, x, y, w, h, 3, t->ink);
        gfx_text(g, F_BOLD, 20, x + 24, y + 38, t->ink, T(a, "Trophées"));
        gfx_fill(g, x + 16, y + header - 4, w - 32, 1, t->ink);
        static const char *const LBL[2] = {"Fermer", "Retour"};
        for (int i = 0; i < 2; i++) {
            int iy = y + header + i * item_h;
            int sel = i == a->trophy_menu_sel;
            if (sel)
                gfx_fill(g, x + 3, iy + 2, w - 6, item_h - 4, t->sel_bg);
            gfx_text_ellipsis(g, F_REG, 19, x + 24, iy + 31, w - 48, sel ? t->sel_ink : t->ink, T(a, LBL[i]));
        }
    }
}

/* ---- page: Réglages ---- */

static void draw_chevron(Gfx *g, int x, int cy, uint8_t v)
{
    gfx_line(g, x, cy - 7, x + 7, cy, 2, v);
    gfx_line(g, x + 7, cy, x, cy + 7, 2, v);
}

static void draw_setting_panel(App *a, Gfx *g, int cat);

static void draw_setting_items(App *a, Gfx *g, const SetCategory *cat)
{
    const Theme *t = theme(a);
    int vis = cat_vis(a->set_cat);
    if (a->kbd && vis > 4)
        vis = 4; /* the keyboard covers the rest: show only complete rows above it */
    draw_heading(a, g, cat->title, NULL);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    int rows_bot = (a->set_cat == CAT_TEXT || a->set_cat == CAT_STORAGE) ? 492 : CONTENT_BOT;
    if (a->kbd)
        rows_bot = 446;

    for (int row = 0; row < vis; row++) {
        int idx = a->scroll + row;
        if (idx >= cat->count)
            break;
        const SetItem *it = &cat->items[idx];
        int y = CONTENT_TOP + row * (rows_bot - CONTENT_TOP) / vis;
        int h = CONTENT_TOP + (row + 1) * (rows_bot - CONTENT_TOP) / vis - y;
        int mid = y + h / 2;
        int selected = idx == a->sel;
        uint8_t bg = selected ? t->sel_bg : t->bg;
        uint8_t ink = selected ? t->sel_ink : t->ink;
        uint8_t subc = selected ? t->sel_sub : t->sub;
        gfx_fill(g, 0, y, SCREEN_W, h, bg);

        char buf[96];
        buf[0] = '\0';
        int has_chevron = it->kind == SK_ACTION || it->kind == SK_SUB ||
                          (it->kind == SK_VALUE && it->live == LIV_NONE && it->opts && it->nopts > 1);
        int text_right = has_chevron ? 544 : 572;
        if (it->kind == SK_VALUE || it->kind == SK_SUB || it->live == LIV_IP || it->live == LIV_NAME)
            set_value_text(a, it, a->set_cat, idx, buf, sizeof(buf));
        else if (it->kind == SK_INFO)
            snprintf(buf, sizeof(buf), "%s", it->info ? T(a, it->info) : "");
        int vw = buf[0] ? gfx_text_w(g, F_REG, 17, buf) : 0;
        int label_max = (it->kind == SK_TOGGLE ? 546 : (vw > 0 ? text_right - vw - 18 : text_right)) - 14 - 28;
        gfx_text_ellipsis(g, F_BOLD, 19, 28, mid + 7, label_max, ink, T(a, it->label));

        if (it->kind == SK_TOGGLE) {
            draw_check(g, 546, mid - 13, 26, SV(a, a->set_cat, idx) ? 1 : 0, ink, bg);
        } else if (vw > 0) {
            gfx_text(g, F_REG, 17, text_right - vw, mid + 7, subc, buf);
        }
        if (has_chevron)
            draw_chevron(g, 556, mid, subc);
        if (!selected)
            gfx_fill(g, 0, y + h - 1, SCREEN_W, 1, t->line);
    }
    draw_scrollbar(t, g, a->scroll, cat->count, vis, CONTENT_TOP, rows_bot);
    if (a->kbd) {
        /* Hide the rows under the keyboard so nothing is cut in half. */
        gfx_fill(g, 0, 446, SCREEN_W, TAB_Y - 446, t->bg);
    } else if (a->set_cat == CAT_TEXT || a->set_cat == CAT_STORAGE) {
        draw_setting_panel(a, g, a->set_cat);
    }
}

/* Settings: category list, or the rows of the open category. */
static void draw_settings(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    if (a->set_cat >= 0 && a->set_cat < SET_CAT_COUNT) {
        draw_setting_items(a, g, &SET_CATS[a->set_cat]);
        return;
    }
    draw_heading(a, g, "R\xC3\xA9" "glages", NULL);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    int vis = cats_vis();
    for (int row = 0; row < vis; row++) {
        int idx = a->scroll + row;
        if (idx >= SET_CAT_COUNT)
            break;
        const SetCategory *cat = &SET_CATS[idx];
        int y = CONTENT_TOP + row * CONTENT_H / vis;
        int h = CONTENT_TOP + (row + 1) * CONTENT_H / vis - y;
        int mid = y + h / 2;
        int selected = idx == a->sel;
        uint8_t bg = selected ? t->sel_bg : t->bg;
        uint8_t ink = selected ? t->sel_ink : t->ink;
        uint8_t subc = selected ? t->sel_sub : t->sub;
        gfx_fill(g, 0, y, SCREEN_W, h, bg);
        gfx_text_ellipsis(g, F_BOLD, 21, 28, mid - 5, 500, ink, T(a, cat->title));
        gfx_text_ellipsis(g, F_REG, 15, 28, mid + 19, 500, subc, T(a, cat->desc));
        draw_chevron(g, 556, mid, subc);
        if (!selected)
            gfx_fill(g, 0, y + h - 1, SCREEN_W, 1, t->line);
    }
    draw_scrollbar(t, g, a->scroll, SET_CAT_COUNT, vis, CONTENT_TOP, CONTENT_BOT);
}

static void draw_tabs_chooser(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    draw_heading(a, g, "Onglets visibles", "Select : afficher ou masquer l\xE2\x80\x99" "onglet");

    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    static const char *names[TAB_COUNT] = {
        "Accueil", "Mes livres", "Biblioth\xC3\xA8que", "Apps", "Param\xC3\xA8tres",
    };
    for (int i = 0; i < TAB_COUNT; i++) {
        int y = CONTENT_TOP + i * CONTENT_H / TAB_COUNT;
        int h = CONTENT_TOP + (i + 1) * CONTENT_H / TAB_COUNT - y;
        int mid = y + h / 2;
        int selected = i == a->sel;
        uint8_t bg = selected ? t->sel_bg : t->bg;
        uint8_t ink = selected ? t->sel_ink : t->ink;
        uint8_t subc = selected ? t->sel_sub : t->sub;
        gfx_fill(g, 0, y, SCREEN_W, h, bg);
        draw_check(g, 28, mid - 13, 26, a->tab_on[i], ink, bg);
        gfx_text(g, F_BOLD, 20, 68, mid + 7, ink, T(a, names[i]));
        const char *value = tab_locked(i) ? T(a, "Toujours") : (a->tab_on[i] ? T(a, "Affich\xC3\xA9") : T(a, "Masqu\xC3\xA9"));
        int vw = gfx_text_w(g, F_REG, 18, value);
        gfx_text(g, F_REG, 18, 572 - vw, mid + 7, subc, value);
        if (!selected)
            gfx_fill(g, 0, y + h - 1, SCREEN_W, 1, t->line);
    }
}

/* Widget editor: rows keep the catalog order, so a widget always stays at the
 * same place in the list; Select adds or removes it. */
static void draw_widgets_editor(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    draw_heading(a, g, "Widgets de l’accueil", "Select : ajouter/retirer · Retour : personnaliser");

    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    int vis = HW_COUNT > 7 ? 7 : HW_COUNT;
    for (int i = 0; i < vis; i++) {
        int kind = widget_editor_kind(i);
        if (kind < 0)
            break;
        int y = CONTENT_TOP + i * CONTENT_H / vis;
        int h = CONTENT_TOP + (i + 1) * CONTENT_H / vis - y;
        int mid = y + h / 2;
        int active = home_active(a, kind);
        int selected = i == a->sel;
        uint8_t bg = selected ? t->sel_bg : t->bg;
        uint8_t ink = selected ? t->sel_ink : t->ink;
        uint8_t subc = selected ? t->sel_sub : t->sub;
        gfx_fill(g, 0, y, SCREEN_W, h, bg);
        if (active) {
            draw_check(g, 28, mid - 13, 26, 1, ink, bg);
        } else {
            /* Outlined box with a plus sign: Select adds the widget. */
            gfx_frame(g, 28, mid - 13, 26, 26, 2, subc);
            gfx_fill(g, 38, mid - 1, 6, 2, subc);
            gfx_fill(g, 40, mid - 3, 2, 6, subc);
        }
        gfx_text_ellipsis(g, F_BOLD, 20, 68, mid + 7, 350, ink, T(a, WIDGET_NAMES[kind]));
        const char *value = T(a, active ? "Retirer" : "Ajouter");
        int vw = gfx_text_w(g, F_REG, 18, value);
        gfx_text(g, F_REG, 18, 572 - vw, mid + 7, subc, value);
        if (!selected)
            gfx_fill(g, 0, y + h - 1, SCREEN_W, 1, t->line);
    }
}

/* Home customization window ("Personnaliser l'accueil"): drawn over the Home
 * page as a framed window, like the Options window of Mes livres. */
static void draw_customize(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int x = 90, w = 460;
    int header = 58, item_h = 56, pad = 14;
    int h = header + CUST_COUNT * item_h + pad;
    int y = (TAB_Y - h) / 2 + 20;
    gfx_fill(g, x, y, w, h, t->bg);
    gfx_frame(g, x, y, w, h, 3, t->ink);
    gfx_text_ellipsis(g, F_BOLD, 21, x + 24, y + 38, w - 48, t->ink, T(a, "Personnaliser l’accueil"));
    gfx_fill(g, x + 16, y + header - 4, w - 32, 1, t->ink);
    static const char *labels[CUST_COUNT] = {"Afficher la couverture", "Widgets", "Statistiques"};
    for (int i = 0; i < CUST_COUNT; i++) {
        int iy = y + header + i * item_h;
        int mid = iy + item_h / 2;
        int selected = i == a->sel;
        if (selected)
            gfx_fill(g, x + 3, iy + 2, w - 6, item_h - 4, t->sel_bg);
        uint8_t ink = selected ? t->sel_ink : t->ink;
        uint8_t subc = selected ? t->sel_sub : t->sub;
        if (i == CUST_WIDGETS) {
            char cnt[24];
            snprintf(cnt, sizeof(cnt), "%d / %d", a->n_widgets, HW_COUNT);
            int cw = gfx_text_w(g, F_REG, 17, cnt);
            gfx_text_ellipsis(g, F_BOLD, 19, x + 24, mid + 7, w - 48 - cw - 40, ink, T(a, labels[i]));
            gfx_text(g, F_REG, 17, x + w - 24 - 14 - cw, mid + 7, subc, cnt);
            draw_chevron(g, x + w - 26, mid, subc);
        } else {
            int on = i == CUST_COVER ? a->home_cover : a->home_stats;
            const char *value = T(a, on ? "Affiché" : "Masqué");
            int vw = gfx_text_w(g, F_REG, 17, value);
            gfx_text_ellipsis(g, F_BOLD, 19, x + 24, mid + 7, w - 48 - vw - 46, ink, T(a, labels[i]));
            gfx_text(g, F_REG, 17, x + w - 24 - vw, mid + 7, subc, value);
            draw_check(g, x + w - 24 - vw - 40, mid - 13, 26, on, ink, selected ? t->sel_bg : t->bg);
        }
    }
}

/* Options window of the focused Home widget: size, placement, its own option,
 * move mode and remove from Home. */
static void draw_widget_menu(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int kind = a->wg_menu_kind;
    if (kind < 0 || kind >= HW_COUNT)
        return;
    int x = 100, w = 440;
    int header = 58, item_h = 52, pad = 14;
    int h = header + WG_MENU_ROWS * item_h + pad;
    int y = (TAB_Y - h) / 2 + 20;
    gfx_fill(g, x, y, w, h, t->bg);
    gfx_frame(g, x, y, w, h, 3, t->ink);
    gfx_text_ellipsis(g, F_BOLD, 20, x + 24, y + 38, w - 48, t->ink, T(a, WIDGET_NAMES[kind]));
    gfx_fill(g, x + 16, y + header - 4, w - 32, 1, t->ink);
    for (int i = 0; i < WG_MENU_ROWS; i++) {
        int iy = y + header + i * item_h;
        int sel = i == a->wg_menu_sel;
        if (sel)
            gfx_fill(g, x + 3, iy + 2, w - 6, item_h - 4, t->sel_bg);
        uint8_t ink = sel ? t->sel_ink : t->ink;
        uint8_t subc = sel ? t->sel_sub : t->sub;
        char val[48];
        widget_menu_value(a, kind, i, val, sizeof(val));
        int vw = val[0] ? gfx_text_w(g, F_REG, 17, val) : 0;
        gfx_text_ellipsis(g, F_BOLD, 19, x + 24, iy + 34, w - 48 - vw - (vw ? 16 : 0), ink,
                          widget_menu_label(a, kind, i));
        if (val[0])
            gfx_text(g, F_REG, 17, x + w - 24 - vw, iy + 34, subc, val);
    }
}

static void draw_menu(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int count = menu_item_count(a);
    if (count <= 0)
        return;
    int x = 100, w = 400;
    int header = 58, item_h = 50, pad = 14;
    int h = header + count * item_h + pad;
    int y = (TAB_Y - h) / 2 + 20;

    gfx_fill(g, x, y, w, h, t->bg);
    gfx_frame(g, x, y, w, h, 3, t->ink);
    gfx_text(g, F_BOLD, 20, x + 24, y + 38, t->ink, T(a, "Options"));
    gfx_fill(g, x + 16, y + header - 4, w - 32, 1, t->ink);

    for (int i = 0; i < count; i++) {
        int iy = y + header + i * item_h;
        int sel = i == a->menu_sel;
        if (sel)
            gfx_fill(g, x + 3, iy + 2, w - 6, item_h - 4, t->sel_bg);
        uint8_t ink = sel ? t->sel_ink : t->ink;
        uint8_t subc = sel ? t->sel_sub : t->sub;
        int lmax = w - 48;
        if (a->menu_ctx == MCTX_BOOK && i == 5) {
            const char *v = T(a, a->books[a->menu_book].favorite ? "Oui" : "Non");
            int vw = gfx_text_w(g, F_REG, 17, v);
            gfx_text(g, F_REG, 17, x + w - 24 - vw, iy + 33, subc, v);
            lmax -= vw + 16;
        } else if (a->menu_ctx == MCTX_BOOK && i == 6) {
            int sw = 4 * 15 + 2 * 5;
            draw_stars(g, x + w - 24 - sw, iy + item_h / 2, a->books[a->menu_book].rating, 5, 15, ink,
                       sel ? t->sel_bg : t->bg);
            lmax -= sw + 16;
        }
        gfx_text_ellipsis(g, F_REG, 20, x + 24, iy + 33, lmax, ink, T(a, menu_item(a, i)));
    }
}

/* Warning shown before a book is deleted: Annuler on the left, Supprimer on the right. */
static void draw_confirm(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int x = 56, y = 210, w = 488, h = 252;
    gfx_fill(g, x, y, w, h, t->bg);
    gfx_frame(g, x, y, w, h, 3, t->ink);
    gfx_text_ellipsis(g, F_BOLD, 22, x + 24, y + 44, w - 48, t->ink, T(a, "Supprimer le livre ?"));
    gfx_fill(g, x + 16, y + 58, w - 32, 1, t->ink);
    const char *title = a->confirm_book >= 0 && a->confirm_book < a->m.nbooks ? a->books[a->confirm_book].title : "";
    gfx_text_ellipsis(g, F_BOLD, 19, x + 24, y + 92, w - 48, t->ink, title);
    gfx_text_ellipsis(g, F_REG, 16, x + 24, y + 124, w - 48, t->sub, T(a, "Le livre sera retir\xC3\xA9 de la biblioth\xC3\xA8que."));
    gfx_text_ellipsis(g, F_REG, 16, x + 24, y + 148, w - 48, t->sub, T(a, "Cette action est d\xC3\xA9" "finitive."));
    static const char *labels[2] = {"Annuler", "Supprimer"};
    int bw = (w - 48 - 16) / 2, by = y + 174, bh = 52;
    for (int i = 0; i < 2; i++) {
        int bx = x + 24 + i * (bw + 16);
        int sel = a->confirm_sel == i;
        uint8_t bg = sel ? t->sel_bg : t->bg;
        uint8_t fg = sel ? t->sel_ink : t->ink;
        gfx_fill(g, bx, by, bw, bh, bg);
        gfx_frame(g, bx, by, bw, bh, 2, fg);
        int tw = gfx_text_w(g, F_BOLD, 19, T(a, labels[i]));
        gfx_text(g, F_BOLD, 19, bx + (bw - tw) / 2, by + 34, fg, T(a, labels[i]));
    }
}

/* Reminder window shown over every screen when a task reaches its date and time. */
static void draw_notif(App *a, Gfx *g)
{
    if (!a->notif_open)
        return;
    const Theme *t = theme(a);
    int x = 40, w = 520, h = 208, y = 200;
    gfx_fill(g, x, y, w, h, t->bg);
    gfx_frame(g, x, y, w, h, 3, t->ink);
    /* bell icon on the left of the title */
    int bx = x + 42, by = y + 40;
    fill_circle(g, bx, by + 4, 10, t->ink);
    gfx_fill(g, bx - 12, by + 14, 24, 3, t->ink);
    fill_circle(g, bx, by + 19, 3, t->ink);
    gfx_fill(g, bx - 2, by - 12, 4, 4, t->ink);
    gfx_text(g, F_BOLD, 22, x + 72, y + 49, t->ink, T(a, "Rappel"));
    gfx_fill(g, x + 16, y + 66, w - 32, 1, t->ink);
    gfx_text_ellipsis(g, F_BOLD, 21, x + 24, y + 108, w - 48, t->ink, a->notif_title);
    gfx_text_ellipsis(g, F_REG, 16, x + 24, y + 136, w - 48, t->sub, T(a, "C’est l’heure de cette tâche."));
    gfx_fill(g, x + 24, y + 152, w - 48, 38, t->sel_bg);
    const char *lbl = T(a, "Select : fermer");
    int lw = gfx_text_w(g, F_BOLD, 16, lbl);
    gfx_text(g, F_BOLD, 16, x + (w - lw) / 2, y + 177, t->sel_ink, lbl);
}

static void draw_toast(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    if (a->toast[0]) {
        int icon = a->toast_trophy ? 34 : 0; /* room for the trophy cup */
        int tw = gfx_text_w(g, F_REG, 17, a->toast);
        int w = tw + 40 + icon;
        if (w > SCREEN_W - 24)
            w = SCREEN_W - 24;
        int h = 46;
        int x = (SCREEN_W - w) / 2;
        int y = TAB_Y - h - 12;
        gfx_fill(g, x, y, w, h, t->ink);
        gfx_frame(g, x, y, w, h, 1, t->bg);
        if (a->toast_trophy)
            draw_trophy_icon(g, x + 26, y + 20, 9, t->bg);
        gfx_text_ellipsis(g, F_REG, 17, x + 20 + icon, y + 30, w - 40 - icon + 2, t->bg, a->toast);
    }
    draw_notif(a, g);
}

/* ---- pickers: country, city, language and option lists ---- */

static void draw_setup_radio(Gfx *g, int cx, int cy, int on, uint8_t fg);

static const char *picker_heading_title(const App *a)
{
    switch (a->picker) {
    case 1:
        return T(a, "Pays");
    case 2:
        return T(a, "Lieu");
    case 3:
        return T(a, "Langue");
    case 5:
        return T(a, a->picker_row == BC_LAYOUT ? "Forme" : a->picker_row == BC_SORT ? "Tri" : "Filtre");
    default:
        if (a->set_cat >= 0 && a->set_cat < SET_CAT_COUNT && a->picker_row >= 0 &&
            a->picker_row < SET_CATS[a->set_cat].count)
            return T(a, SET_CATS[a->set_cat].items[a->picker_row].label);
        return "";
    }
}

static const char *picker_heading_sub(const App *a)
{
    switch (a->picker) {
    case 1:
        return T(a, "Choisir le pays");
    case 2:
        return T(a, "Choisir le lieu pour la m\xC3\xA9" "t\xC3\xA9o");
    case 3:
        return T(a, "Choisir la langue");
    case 5:
        return T(a, "Personnaliser mes livres");
    default:
        if (a->set_cat >= 0 && a->set_cat < SET_CAT_COUNT)
            return T(a, SET_CATS[a->set_cat].title);
        return "";
    }
}

static void draw_picker(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    draw_heading(a, g, picker_heading_title(a), picker_heading_sub(a));
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    int count = picker_count(a);
    int vis = SET_VIS;
    int cur = -1;
    const SetItem *it = NULL;
    if (a->picker == 1)
        cur = a->country;
    else if (a->picker == 2)
        cur = a->city_custom ? 0 : a->city + 1;
    else if (a->picker == 3)
        cur = a->lang;
    else if (a->picker == 4 && a->set_cat >= 0 && a->set_cat < SET_CAT_COUNT &&
             a->picker_row >= 0 && a->picker_row < SET_CATS[a->set_cat].count) {
        it = &SET_CATS[a->set_cat].items[a->picker_row];
        cur = SV(a, a->set_cat, a->picker_row);
    } else if (a->picker == 5) {
        cur = SV(a, CAT_LIBRARY, bc_setting_row(a->picker_row));
    }
    for (int row = 0; row < vis; row++) {
        int idx = a->scroll + row;
        if (idx >= count)
            break;
        int y = CONTENT_TOP + row * CONTENT_H / vis;
        int h = CONTENT_TOP + (row + 1) * CONTENT_H / vis - y;
        int mid = y + h / 2;
        int selected = idx == a->sel;
        uint8_t bg = selected ? t->sel_bg : t->bg;
        uint8_t ink = selected ? t->sel_ink : t->ink;
        gfx_fill(g, 0, y, SCREEN_W, h, bg);
        const char *name = "";
        if (a->picker == 1)
            name = T(a, COUNTRIES[idx].name);
        else if (a->picker == 2)
            name = idx == 0 ? T(a, "Autre ville…") : T(a, CITIES[idx - 1]);
        else if (a->picker == 3)
            name = LANGUAGES[idx];
        else if (it && it->opts)
            name = T(a, it->opts[idx]);
        else if (a->picker == 5 && (a->picker_row == BC_LAYOUT || a->picker_row == BC_SORT || a->picker_row == BC_FILTER))
            name = T(a, bc_options(a->picker_row)[idx]);
        gfx_text_ellipsis(g, idx == cur ? F_BOLD : F_REG, 21, 28, mid + 7, 500, ink, name);
        draw_setup_radio(g, 548, mid, idx == cur, ink);
        if (!selected)
            gfx_fill(g, 0, y + h - 1, SCREEN_W, 1, t->line);
    }
    draw_scrollbar(t, g, a->scroll, count, vis, CONTENT_TOP, CONTENT_BOT);
    if (a->toast[0])
        draw_toast(a, g);
}

/* City matches after typing a city name (picker 6): each row shows the city and
 * its department / region / country, so the right city is easy to recognize. */
static void draw_city_picker(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    draw_heading(a, g, "Lieu", "Choisissez votre ville");
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    int count = a->wx_places_n;
    int vis = SET_VIS;
    for (int row = 0; row < vis; row++) {
        int idx = a->scroll + row;
        if (idx >= count)
            break;
        int y = CONTENT_TOP + row * CONTENT_H / vis;
        int h = CONTENT_TOP + (row + 1) * CONTENT_H / vis - y;
        int mid = y + h / 2;
        int selected = idx == a->sel;
        uint8_t bg = selected ? t->sel_bg : t->bg;
        uint8_t ink = selected ? t->sel_ink : t->ink;
        uint8_t subc = selected ? t->sel_sub : t->sub;
        gfx_fill(g, 0, y, SCREEN_W, h, bg);
        const WxPlace *pl = &a->wx_places[idx];
        gfx_text_ellipsis(g, F_BOLD, 21, 28, mid - 3, 540, ink, pl->label);
        gfx_text_ellipsis(g, F_REG, 14, 28, mid + 21, 540, subc, pl->detail);
        if (!selected)
            gfx_fill(g, 0, y + h - 1, SCREEN_W, 1, t->line);
    }
    draw_scrollbar(t, g, a->scroll, count, vis, CONTENT_TOP, CONTENT_BOT);
}

/* ---- on-screen keyboard ---- */

static void draw_kbd(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    gfx_fill(g, 0, 446, SCREEN_W, 354, t->bg);
    gfx_fill(g, 0, 446, SCREEN_W, 2, t->ink);
    gfx_text(g, F_BOLD, 15, 24, 470, t->sub,
             T(a, a->kbd_target == 0 ? "Votre nom" : a->kbd_target == 1 ? "Note" :
                     a->kbd_target == 3 ? "Recherche" : a->kbd_target == 4 ? "Mot à rechercher" :
                     a->kbd_target == 5 ? "Nouvelle note" : a->kbd_target == 6 ? "Recherche Wikipédia" :
                     a->kbd_target == 7 ? "Votre ville" : a->kbd_target == 8 ? "Adresse ou recherche" :
                     a->kbd_target == 9 ? "Mot à rechercher" : a->kbd_target == 10 ? "Texte à traduire" :
                     a->kbd_target == 11 ? "Recherche Wikipédia" :
                     a->kbd_target == 14 ? "Titre de l’événement" :
                     a->kbd_target == 15 ? "Titre de la tâche" :
                     a->kbd_target == 20 ? "Titre du livre" :
                     a->kbd_target == 21 ? "Nom de l’auteur" :
                     a->kbd_target == 16 || a->kbd_target == 22 ? "Rechercher un livre" :
                                           "Nom du dossier"));
    gfx_frame(g, 20, 478, 560, 40, 2, t->ink);
    char shown[100];
    snprintf(shown, sizeof(shown), "%s_", a->kbd_buf);
    gfx_text_ellipsis(g, F_REG, 19, 34, 505, 536, t->ink, shown);

    int y0 = 526, kh = 44, gap = 4;
    for (int r = 0; r < KBD_ROWS; r++) {
        int y = y0 + r * (kh + gap);
        if (r < 4) {
            for (int c = 0; c < 10; c++) {
                int x = 20 + c * 56;
                int sel = a->kbd_row == r && a->kbd_col == c;
                uint8_t bg = sel ? t->sel_bg : t->bg;
                uint8_t ink = sel ? t->sel_ink : t->ink;
                gfx_fill(g, x + 2, y + 2, 52, kh - 4, bg);
                gfx_frame(g, x + 2, y + 2, 52, kh - 4, 2, ink);
                char up[4];
                const char *kch = r == 0 ? KBD_DIGITS[c] : kbd_key_char(a, r, c, up);
                int kw = gfx_text_w(g, F_BOLD, 17, kch);
                gfx_text(g, F_BOLD, 17, x + 28 - kw / 2, y + 30, ink, kch);
            }
        } else {
            for (int c = 0; c < 5; c++) {
                int x = KBD_WIDE_X[c], wsw = KBD_WIDE_W[c];
                int sel = a->kbd_row == r && a->kbd_col == c;
                uint8_t bg = sel ? t->sel_bg : t->bg;
                uint8_t ink = sel ? t->sel_ink : t->ink;
                gfx_fill(g, x + 2, y + 2, wsw - 4, kh - 4, bg);
                gfx_frame(g, x + 2, y + 2, wsw - 4, kh - 4, 2, ink);
                const char *lbl;
                if (c == 0)
                    lbl = a->kbd_shift ? "MAJ" : T(a, "Maj");
                else if (c == 1) {
                    static const char *PAGE_LABELS[KBD_PAGE_COUNT] = {"?123", "\xC3\xA0\xC3\xA9\xC3\xBC", "abc"};
                    lbl = PAGE_LABELS[a->kbd_page];
                }
                else if (c == 2)
                    lbl = T(a, "Espace");
                else if (c == 3)
                    lbl = T(a, "Effacer");
                else
                    lbl = T(a, "OK");
                int lw = gfx_text_w(g, F_BOLD, 16, lbl);
                gfx_text(g, F_BOLD, 16, x + wsw / 2 - lw / 2, y + 28, ink, lbl);
            }
        }
    }
}

/* ---- first-start setup ---- */

static void draw_setup_radio(Gfx *g, int cx, int cy, int on, uint8_t fg)
{
    gfx_arc(g, cx, cy, 9, 0, 360, 2, fg);
    if (on)
        fill_circle(g, cx, cy, 4, fg);
}

static void draw_setup_button(App *a, const Theme *t, Gfx *g, int y, const char *label)
{
    gfx_fill(g, 60, y, 480, 68, t->ink);
    int w = gfx_text_w(g, F_BOLD, 22, T(a, label));
    gfx_text(g, F_BOLD, 22, (SCREEN_W - w) / 2, y + 43, t->bg, T(a, label));
}

static const char *setup_title(int step)
{
    switch (step) {
    case SETUP_WELCOME:
        return "Bienvenue";
    case SETUP_LANG:
        return "Langue";
    case SETUP_COUNTRY:
        return "Pays";
    case SETUP_CITY:
        return "Lieu";
    case SETUP_NAME:
        return "Votre nom";
    case SETUP_CLOCK:
        return "Heure";
    case SETUP_DATEFMT:
        return "Date";
    case SETUP_THEME:
        return "Th\xC3\xA8me";
    case SETUP_TEXTSIZE:
        return "Taille du texte";
    case SETUP_CONTRAST:
        return "Contraste";
    case SETUP_SLEEPROT:
        return "\xC3\x89" "cran de veille";
    default:
        return "Tout est pr\xC3\xAAt";
    }
}

static const char *setup_sub(int step)
{
    switch (step) {
    case SETUP_WELCOME:
        return "Premier d\xC3\xA9" "marrage de Revive";
    case SETUP_LANG:
        return "Langue de l\xE2\x80\x99" "interface";
    case SETUP_COUNTRY:
        return "R\xC3\xA9gion et unit\xC3\xA9 de temp\xC3\xA9rature";
    case SETUP_CITY:
        return "Pour la m\xC3\xA9" "t\xC3\xA9o de la barre du haut";
    case SETUP_NAME:
        return "Le nom affich\xC3\xA9 sur l\xE2\x80\x99" "accueil";
    case SETUP_CLOCK:
        return "Format d\xE2\x80\x99" "affichage de l\xE2\x80\x99" "heure";
    case SETUP_DATEFMT:
        return "Format d\xE2\x80\x99" "affichage de la date";
    case SETUP_THEME:
        return "Apparence de l\xE2\x80\x99" "interface";
    case SETUP_TEXTSIZE:
        return "Taille du texte de l\xE2\x80\x99" "interface";
    case SETUP_CONTRAST:
        return "Contraste des textes secondaires";
    case SETUP_SLEEPROT:
        return "Rotation des images";
    default:
        return "Revive est configur\xC3\xA9";
    }
}

/* Setup step with a list of choices: radio rows, the highlighted one is the pending choice. */
static void draw_setup_list(App *a, Gfx *g, int step)
{
    const Theme *t = theme(a);
    int top = 176;
    int count = setup_list_count(step);
    for (int row = 0; row < SETUP_VIS; row++) {
        int idx = a->scroll + row;
        if (idx >= count)
            break;
        int ry = top + row * SETUP_ROW_H;
        int selected = idx == a->setup_sel;
        uint8_t bg = selected ? t->sel_bg : t->bg;
        uint8_t ink = selected ? t->sel_ink : t->ink;
        uint8_t subc = selected ? t->sel_sub : t->sub;
        gfx_fill(g, 0, ry, SCREEN_W, SETUP_ROW_H, bg);
        const char *desc = setup_list_desc(a, step, idx);
        gfx_text_ellipsis(g, selected ? F_BOLD : F_REG, 21, 28, desc ? ry + 29 : ry + 41, 486, ink,
                          setup_list_label(a, step, idx));
        if (desc)
            gfx_text_ellipsis(g, F_REG, 14, 28, ry + 51, 486, subc, desc);
        draw_setup_radio(g, 548, ry + SETUP_ROW_H / 2, selected, ink);
        if (!selected)
            gfx_fill(g, 0, ry + SETUP_ROW_H - 1, SCREEN_W, 1, t->line);
    }
    draw_scrollbar(t, g, a->scroll, count, SETUP_VIS, top, top + SETUP_VIS * SETUP_ROW_H);
}

/* Name step: the name in a box, then "enter my name" or "continue". */
static void draw_setup_name(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int has = a->user_name[0] != 0;
    gfx_frame(g, 24, 186, SCREEN_W - 48, 58, 2, t->ink);
    gfx_text_ellipsis(g, has ? F_BOLD : F_REG, 22, 40, 223, SCREEN_W - 80, has ? t->ink : t->muted,
                      has ? a->user_name : T(a, "Aucun nom"));
    const char *rows[2] = {has ? "Modifier le nom" : "\xC3\x89" "crire mon nom", "Continuer"};
    for (int i = 0; i < 2; i++) {
        int ry = 282 + i * SETUP_ROW_H;
        int selected = a->setup_sel == i;
        uint8_t bg = selected ? t->sel_bg : t->bg;
        uint8_t ink = selected ? t->sel_ink : t->ink;
        gfx_fill(g, 0, ry, SCREEN_W, SETUP_ROW_H, bg);
        gfx_text(g, selected ? F_BOLD : F_REG, 21, 28, ry + 41, ink, T(a, rows[i]));
        draw_setup_radio(g, 548, ry + SETUP_ROW_H / 2, selected, ink);
        if (!selected)
            gfx_fill(g, 0, ry + SETUP_ROW_H - 1, SCREEN_W, 1, t->line);
    }
}

/* Last step: summary of every choice made during the setup. */
static void draw_setup_end(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    static const char *labels[10] = {
        "Langue", "Pays", "Lieu", "Nom", "Heure", "Date", "Th\xC3\xA8me",
        "Taille du texte", "Contraste", "Rotation des images",
    };
    char vals[10][64];
    snprintf(vals[0], sizeof(vals[0]), "%s", a->lang >= 0 && a->lang < LANG_COUNT ? LANGUAGES[a->lang] : "");
    snprintf(vals[1], sizeof(vals[1]), "%s",
             a->country >= 0 && a->country < COUNTRY_COUNT ? T(a, COUNTRIES[a->country].name) : "");
    snprintf(vals[2], sizeof(vals[2]), "%s", T(a, a->location));
    snprintf(vals[3], sizeof(vals[3]), "%s", a->user_name[0] ? a->user_name : T(a, "Non d\xC3\xA9" "fini"));
    snprintf(vals[4], sizeof(vals[4]), "%s", T(a, OPT_1224[SV(a, CAT_GENERAL, G_1224) & 1]));
    snprintf(vals[5], sizeof(vals[5]), "%s", T(a, OPT_DATEFMT[SV(a, CAT_GENERAL, G_DATEFMT) % 3]));
    snprintf(vals[6], sizeof(vals[6]), "%s", T(a, OPT_THEME[SV(a, CAT_APPEARANCE, A_THEME) & 1]));
    snprintf(vals[7], sizeof(vals[7]), "%s", T(a, OPT_SIZE[SV(a, CAT_APPEARANCE, A_TEXTSIZE) % 3]));
    snprintf(vals[8], sizeof(vals[8]), "%s", T(a, OPT_CONTRAST[SV(a, CAT_EINK, E_CONTRAST) % 3]));
    snprintf(vals[9], sizeof(vals[9]), "%s", T(a, OPT_SLEEPROT[SV(a, CAT_SLEEP, S_ROTATION) & 3]));
    int y = 174;
    for (int i = 0; i < 10; i++) {
        const char *label = T(a, labels[i]);
        int base = y + 29;
        int lw = gfx_text(g, F_BOLD, 17, 28, base, t->ink, label);
        int maxv = 572 - 16 - (28 + lw + 12);
        int vw = gfx_text_w(g, F_REG, 17, vals[i]);
        if (vw > maxv)
            vw = maxv;
        gfx_text_ellipsis(g, F_REG, 17, 572 - vw, base, maxv, t->sub, vals[i]);
        gfx_fill(g, 28, y + 43, SCREEN_W - 56, 1, t->line);
        y += 44;
    }
    draw_setup_button(a, t, g, 634, "Terminer");
}

static void draw_setup(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int step = a->setup_step;
    if (step < 0 || step >= SETUP_STEPS)
        step = 0;

    gfx_fill(g, 0, 0, SCREEN_W, SCREEN_H, t->bg);

    text_tracked(g, F_BOLD, 18, 24, 52, t->ink, "REVIVE", 2);
    char progress[48];
    snprintf(progress, sizeof(progress), "%s %d %s %d", T(a, "\xC3\x89" "tape"), step + 1, T(a, "sur"),
             SETUP_STEPS);
    int sw = gfx_text_w(g, F_REG, 15, progress);
    gfx_text(g, F_REG, 15, SCREEN_W - 24 - sw, 52, t->sub, progress);
    gfx_fill(g, 24, 66, SCREEN_W - 48, 1, t->head_line);

    FontStyle hs = SV(a, CAT_APPEARANCE, A_FONT) == 0 ? F_SERIF : F_BOLD;
    gfx_text_ellipsis(g, hs, 34, 24, 110, 552, t->ink, T(a, setup_title(step)));
    gfx_text_ellipsis(g, F_REG, 16, 24, 140, 552, t->sub, T(a, setup_sub(step)));
    gfx_fill(g, 0, 160, SCREEN_W, 1, t->head_line);
    /* Progress bar: one more segment for every step done. */
    gfx_fill(g, 0, 163, SCREEN_W, 3, t->track);
    gfx_fill(g, 0, 163, SCREEN_W * (step + 1) / SETUP_STEPS, 3, t->ink);

    if (step == SETUP_WELCOME) {
        gfx_text(g, F_REG, 19, 24, 208, t->ink,
                 T(a, "Quelques r\xC3\xA9" "glages rapides avant de commencer."));
        static const char *next[6] = {
            "Langue et pays",
            "Lieu pour la m\xC3\xA9" "t\xC3\xA9o",
            "Votre nom",
            "Heure et date",
            "Th\xC3\xA8me et taille du texte",
            "\xC3\x89" "cran de veille et contraste",
        };
        for (int i = 0; i < 6; i++) {
            int y = 264 + i * 42;
            gfx_fill(g, 30, y - 7, 4, 4, t->sub);
            gfx_text(g, F_REG, 18, 48, y, t->ink, T(a, next[i]));
        }
        draw_setup_button(a, t, g, 540, "Commencer");
    } else if (step == SETUP_NAME) {
        draw_setup_name(a, g);
    } else if (step == SETUP_END) {
        draw_setup_end(a, g);
    } else {
        draw_setup_list(a, g, step);
    }

    const char *hint;
    if (step == SETUP_WELCOME)
        hint = T(a, "Select : commencer");
    else if (step == SETUP_END)
        hint = T(a, "Select : terminer \xC2\xB7 Retour : modifier");
    else
        hint = T(a, "Haut/Bas : choisir \xC2\xB7 Select : valider \xC2\xB7 Retour : revenir");
    int hw = gfx_text_w(g, F_REG, 15, hint);
    gfx_text(g, F_REG, 15, (SCREEN_W - hw) / 2, 766, t->muted, hint);
}

/* ---- app screen (placeholder) ---- */

static void draw_app_open(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    draw_heading(a, g, a->open_title, "Application");
    gfx_fill(g, 0, 148, SCREEN_W, TAB_Y - 148, t->bg);
    gfx_text(g, F_REG, 18, 28, 200, t->sub, T(a, "Cette application n\xE2\x80\x99" "est pas encore branch\xC3\xA9" "e."));
    gfx_text(g, F_REG, 16, 28, 238, t->sub, T(a, "Retour : fermer"));
}

/* ---- reader ---- */

#define RD_MAXLINES 16000
#define RD_LINE_LEN 160

typedef struct {
    char text[RD_LINE_LEN];
    int w;
    int indent;
    int last; /* last line of a paragraph (no justification) */
    int off;  /* byte offset of the line start in the chapter text */
} RdLine;

static int utf8_len(unsigned char c)
{
    if (c < 0x80)
        return 1;
    if ((c >> 5) == 6)
        return 2;
    if ((c >> 4) == 14)
        return 3;
    if ((c >> 3) == 30)
        return 4;
    return 1;
}

static int rd_measure(Gfx *g, int style, int px, const char *s, int ls)
{
    int w = 0;
    const char *p = s;
    while (*p) {
        int n = utf8_len((unsigned char)*p);
        char b[8];
        if (n > 7)
            n = 7;
        memcpy(b, p, (size_t)n);
        b[n] = '\0';
        w += gfx_text_w(g, style, px, b) + ls;
        p += n;
    }
    return w - ls;
}

static int rd_draw_run(Gfx *g, int style, int px, uint8_t color, int x, int base, const char *s, int ls,
                       int extra_space)
{
    int pen = x;
    const char *p = s;
    while (*p) {
        int n = utf8_len((unsigned char)*p);
        char b[8];
        if (n > 7)
            n = 7;
        memcpy(b, p, (size_t)n);
        b[n] = '\0';
        pen += gfx_text(g, style, px, pen, base, color, b) + ls;
        if (b[0] == ' ')
            pen += extra_space;
        p += n;
    }
    return pen - x;
}

static int rd_style_of(const App *a)
{
    return SV(a, CAT_TEXT, X_BOLD) ? F_SERIF : F_SERIF_R;
}

static int rd_size_px(const App *a)
{
    static const int SZ[3] = {16, 20, 24};
    int v = SV(a, CAT_TEXT, X_SIZE);
    return SZ[v >= 0 && v < 3 ? v : 1];
}

static int rd_letter_space(const App *a)
{
    static const int LS[3] = {0, 1, 3};
    int v = SV(a, CAT_TEXT, X_LSPACE);
    return LS[v >= 0 && v < 3 ? v : 1];
}

static int rd_word_space(const App *a)
{
    static const int WS[3] = {0, 3, 8};
    int v = SV(a, CAT_TEXT, X_WSPACE);
    return WS[v >= 0 && v < 3 ? v : 1];
}

static int rd_line_h(const App *a, int px)
{
    static const float M[3] = {1.3f, 1.55f, 1.8f};
    int v = SV(a, CAT_TEXT, X_LINE);
    return (int)((float)px * M[v >= 0 && v < 3 ? v : 1] + 0.5f);
}

static int rd_margin_h(const App *a)
{
    static const int MH[3] = {28, 48, 72};
    int v = SV(a, CAT_TEXT, X_MARGH);
    return MH[v >= 0 && v < 3 ? v : 1];
}

static int rd_margin_v(const App *a)
{
    static const int MV[3] = {16, 36, 56};
    int v = SV(a, CAT_TEXT, X_MARGV);
    return MV[v >= 0 && v < 3 ? v : 1];
}

static uint8_t rd_text_color(const App *a)
{
    int d = SV(a, CAT_TEXT, X_DARK);
    if (d < 1)
        d = 1;
    if (d > 10)
        d = 10;
    return a->dark ? (uint8_t)(80 + d * 17) : (uint8_t)(200 - d * 20);
}

static const char *TEXT_PREVIEW =
    "Le soir tombait doucement sur la ville. Dans la chambre, une lampe \xC3\xA9" "clairait un livre ouvert. "
    "Chaque page gardait la chaleur de la journ\xC3\xA9" "e. Il aimait ce moment o\xC3\xB9 le temps ralentit.";

static void draw_text_preview(App *a, Gfx *g, int x, int y, int w, int h)
{
    const Theme *t = theme(a);
    int style = rd_style_of(a);
    int px = rd_size_px(a);
    int ls = rd_letter_space(a);
    int lh = rd_line_h(a, px);
    int indent_on = SV(a, CAT_TEXT, X_INDENT);
    int align = SV(a, CAT_TEXT, X_ALIGN);
    uint8_t col = rd_text_color(a);
    int pad = 16;
    gfx_frame(g, x, y, w, h, 2, t->head_line);
    int avail = w - 2 * pad;
    int maxlines = (h - 2 * pad) / lh;
    if (maxlines < 1)
        maxlines = 1;
    int base = y + pad + gfx_ascent(g, style, px);
    const char *p = TEXT_PREVIEW;
    int n = 0;
    int first = 1;
    while (*p && n < maxlines) {
        int indent = first && indent_on ? 20 : 0;
        int limit = avail - indent;
        int lw = 0;
        char line[160];
        line[0] = '\0';
        while (*p) {
            while (*p == ' ')
                p++;
            if (!*p)
                break;
            const char *we = p;
            while (*we && *we != ' ')
                we++;
            char word[64];
            int wl = (int)(we - p);
            if (wl > 60)
                wl = 60;
            memcpy(word, p, (size_t)wl);
            word[wl] = '\0';
            int ww = rd_measure(g, style, px, word, ls);
            int need = lw == 0 ? ww : lw + gfx_text_w(g, style, px, " ") + ww;
            if (need > limit) {
                if (lw == 0) {
                    strcpy(line, word);
                    lw = ww;
                    p = we;
                }
                break;
            }
            if (lw > 0)
                strcat(line, " ");
            strcat(line, word);
            lw = need;
            p = we;
        }
        if (line[0]) {
            int dx = x + pad + indent;
            if (align == 1 && lw < limit)
                dx = x + pad + (avail - lw) / 2;
            if (lw > limit)
                gfx_text_ellipsis(g, style, px, dx, base, limit, col, line);
            else
                gfx_text(g, style, px, dx, base, col, line);
            base += lh;
            n++;
            first = 0;
        } else {
            break;
        }
    }
}

static void draw_storage_chart(App *a, Gfx *g, int x, int y, int w, int h)
{
    const Theme *t = theme(a);
    gfx_frame(g, x, y, w, h, 2, t->head_line);
    char title[80], totb[24];
    int total = storage_total_mo(a);
    storage_go_text(total, totb, sizeof(totb));
    snprintf(title, sizeof(title), "%s \xC2\xB7 %s", T(a, "Stockage"), totb);
    gfx_text(g, F_BOLD, 17, x + 18, y + 28, t->ink, title);

    int bar_x = x + 18, bar_y = y + 40, bar_w = w - 36, bar_h = 44;
    int books_mo = storage_books_mo(a);
    int free_mo = storage_free_mo(a);
    int sys_mo = total - free_mo - books_mo;
    if (sys_mo < 0)
        sys_mo = 0;
    if (books_mo > total)
        books_mo = total;
    if (free_mo > total)
        free_mo = total;
    if (total < 1)
        total = 1;
    int w_books = bar_w * books_mo / total;
    int w_sys = bar_w * sys_mo / total;
    int w_free = bar_w - w_books - w_sys;
    if (w_free < 0)
        w_free = 0;
    gfx_fill(g, bar_x, bar_y, w_books, bar_h, t->ink);
    gfx_fill(g, bar_x + w_books, bar_y, w_sys, bar_h, t->muted);
    gfx_fill(g, bar_x + w_books + w_sys, bar_y, w_free, bar_h, t->track);
    gfx_frame(g, bar_x, bar_y, bar_w, bar_h, 2, t->ink);

    const char *labels[3];
    int mos[3];
    uint8_t grays[3];
    labels[0] = T(a, "Livres");
    mos[0] = books_mo;
    grays[0] = t->ink;
    labels[1] = T(a, "Syst\xC3\xA8me");
    mos[1] = sys_mo;
    grays[1] = t->muted;
    labels[2] = T(a, "Libre");
    mos[2] = free_mo;
    grays[2] = t->track;
    for (int i = 0; i < 3; i++) {
        int col = i % 2;
        int row = i / 2;
        int lx = x + 18 + col * (w / 2 - 6);
        int ly = y + 112 + row * 30;
        gfx_fill(g, lx, ly - 11, 14, 14, grays[i]);
        gfx_frame(g, lx, ly - 11, 14, 14, 1, t->ink);
        char txt[64], amount[24];
        storage_go_text(mos[i], amount, sizeof(amount));
        snprintf(txt, sizeof(txt), "%s %s", labels[i], amount);
        gfx_text_ellipsis(g, F_REG, 15, lx + 22, ly, w / 2 - 34, t->ink, txt);
    }
    char tot[96], usedb[24], freeb[24];
    int used_mo = books_mo + sys_mo;
    storage_go_text(used_mo, usedb, sizeof(usedb));
    storage_go_text(free_mo, freeb, sizeof(freeb));
    snprintf(tot, sizeof(tot), "%s %s \xC2\xB7 %s %s", T(a, "Utilis\xC3\xA9"), usedb, T(a, "Libre"), freeb);
    gfx_text_ellipsis(g, F_REG, 15, x + 18, y + 184, w - 36, t->sub, tot);
}

/* Panel shown under the rows of the Texte and Stockage categories. */
static void draw_setting_panel(App *a, Gfx *g, int cat)
{
    if (cat == CAT_TEXT)
        draw_text_preview(a, g, 20, 492, SCREEN_W - 40, 224);
    else if (cat == CAT_STORAGE)
        draw_storage_chart(a, g, 20, 492, SCREEN_W - 40, 224);
}

/* Wraps the current chapter into lines of the given width. Returns the line count. */
static int rd_layout_text(const char *base, App *a, Gfx *g, RdLine *lines, int maxlines, int width, int style, int px,
                          int ls, int ws, int indent_on)
{
    const char *p = base;
    int n = 0;
    int space_w = gfx_text_w(g, style, px, " ") + ls + ws;
    int hyphen = SV(a, CAT_TEXT, X_HYPHEN);
    static char para[2048];
    while (*p && n < maxlines) {
        const char *pe = strchr(p, '\n');
        int full = pe ? (int)(pe - p) : (int)strlen(p);
        int plen = full;
        int chunked = 0;
        if (plen > (int)sizeof(para) - 1) {
            /* Very long paragraph: lay out in 2 KB chunks cut at a space so no
             * text is ever skipped. */
            chunked = 1;
            plen = (int)sizeof(para) - 1;
            while (plen > 0 && p[plen] != ' ' && p[plen] != '\t')
                plen--;
            if (plen <= 0)
                plen = (int)sizeof(para) - 1;
        }
        memcpy(para, p, (size_t)plen);
        para[plen] = '\0';
        if (plen > 0) {
            char *q = para;
            int first = (p == base || p[-1] == '\n') ? 1 : 0;
            while (*q && n < maxlines) {
                while (*q == ' ')
                    q++;
                if (!*q)
                    break;
                int line_off = (int)(p - base) + (int)(q - para);
                int indent = (first && indent_on) ? 24 : 0;
                int avail = width - indent;
                char line[RD_LINE_LEN];
                line[0] = '\0';
                int lw = 0;
                int last = 1;
                while (*q) {
                    while (*q == ' ')
                        q++;
                    if (!*q)
                        break;
                    char *we = q;
                    while (*we && *we != ' ')
                        we++;
                    int wl = (int)(we - q);
                    if (wl > RD_LINE_LEN - 2)
                        wl = RD_LINE_LEN - 2;
                    char word[RD_LINE_LEN];
                    memcpy(word, q, (size_t)wl);
                    word[wl] = '\0';
                    int ww = rd_measure(g, style, px, word, ls);
                    if (lw == 0) {
                        if (ww <= avail || wl <= 2 || !hyphen) {
                            if (ww <= avail) {
                                strcpy(line, word);
                                lw = ww;
                                q += ((int)(we - q) > wl) ? (int)(we - q) : (int)(we - q);
                                q = we;
                            } else {
                                /* too long even with hyphenation off */
                                strncat(line, word, RD_LINE_LEN - 2);
                                lw = ww;
                                q = we;
                                last = 0;
                                break;
                            }
                        } else {
                            /* hyphenate the word */
                            int fit = wl - 1;
                            char piece[RD_LINE_LEN];
                            while (fit > 1) {
                                memcpy(piece, word, (size_t)fit);
                                piece[fit] = '-';
                                piece[fit + 1] = '\0';
                                if (rd_measure(g, style, px, piece, ls) <= avail)
                                    break;
                                fit--;
                            }
                            if (fit > 1) {
                                strcpy(line, piece);
                                lw = rd_measure(g, style, px, piece, ls);
                                memmove(q, q + fit, strlen(q + fit) + 1);
                                last = 0;
                                break;
                            }
                            strncat(line, word, RD_LINE_LEN - 2);
                            lw = ww;
                            q = we;
                            last = 0;
                            break;
                        }
                    } else if (lw + space_w + ww <= avail) {
                        strcat(line, " ");
                        strcat(line, word);
                        lw += space_w + ww;
                        q = we;
                    } else {
                        if (hyphen && wl > 2) {
                            int fit = wl - 1;
                            char piece[RD_LINE_LEN];
                            while (fit > 1) {
                                memcpy(piece, word, (size_t)fit);
                                piece[fit] = '-';
                                piece[fit + 1] = '\0';
                                if (lw + space_w + rd_measure(g, style, px, piece, ls) <= avail)
                                    break;
                                fit--;
                            }
                            if (fit > 1) {
                                strcat(line, " ");
                                strcat(line, piece);
                                lw += space_w + rd_measure(g, style, px, piece, ls);
                                memmove(q, q + fit, strlen(q + fit) + 1);
                                last = 0;
                                break;
                            }
                        }
                        last = 0;
                        break;
                    }
                }
                if (line[0]) {
                    lines[n].indent = indent;
                    lines[n].w = lw;
                    lines[n].last = last;
                    lines[n].off = line_off;
                    snprintf(lines[n].text, sizeof(lines[n].text), "%s", line);
                    n++;
                }
                first = 0;
            }
        }
        if (chunked) {
            p += plen;
            continue;
        }
        if (!pe)
            break;
        p = pe;
        while (*p == '\n')
            p++;
    }
    return n;
}

static int rd_count_spaces(const char *s)
{
    int n = 0;
    for (; *s; s++)
        if (*s == ' ')
            n++;
    return n;
}

/* ---- reader menu screens (Menu button inside a book) ---- */

#define RD_LIST_TOP 112
#define RD_LIST_ROW 54
#define RD_LIST_VIS 12
#define RD_SEARCH_MAX 12
#define RD_ROWS_MAX 24

typedef struct {
    char label[128];
    char value[64];
} RdRow;

/* Main reader menu entries, in display order. */
enum {
    RMI_GOTO = 0, RMI_TOC, RMI_BOOKMARKS, RMI_NOTES, RMI_SEARCH, RMI_DICT, RMI_TRANSLATE,
    RMI_XRAY, RMI_WORDWISE, RMI_VOCAB, RMI_READSET, RMI_PROGRESS, RMI_SYNC, RMI_REFRESH,
    RMI_HELP, RMI_CLOSE, RMI_COUNT
};

/* Rows of the "Paramètres de lecture" panel. */
enum {
    RRS_SIZE = 0, RRS_LINE, RRS_MARGH, RRS_MARGV, RRS_ALIGN, RRS_BOLD, RRS_HYPHEN,
    RRS_PAGES, RRS_ROT, RRS_THEME, RRS_DIR, RRS_HAND, RRS_COUNT
};


/* Reader chapters use the same layout with the current chapter text. */
static int rd_layout(App *a, Gfx *g, RdLine *lines, int maxlines, int width, int style, int px, int ls, int ws,
                     int indent_on)
{
    return rd_layout_text(rd_chapter_text(a, a->rd_chapter), a, g, lines, maxlines, width, style, px, ls, ws, indent_on);
}

static int rd_lower(int c)
{
    if (c >= 'A' && c <= 'Z')
        return c - 'A' + 'a';
    return c;
}

static int rd_is_word_char(unsigned char c)
{
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c >= 0x80;
}

/* Finds needle in hay (ASCII case-insensitive) from byte offset 'from'.
 * whole = 1 only returns matches that start and end on word boundaries. */
static int rd_find_ci(const char *hay, const char *needle, int from, int whole)
{
    int nl = (int)strlen(needle);
    if (nl <= 0)
        return -1;
    int hl = (int)strlen(hay);
    for (int i = from; i + nl <= hl; i++) {
        int ok = 1;
        for (int j = 0; j < nl; j++)
            if (rd_lower((unsigned char)hay[i + j]) != rd_lower((unsigned char)needle[j])) {
                ok = 0;
                break;
            }
        if (!ok)
            continue;
        if (whole) {
            if (i > 0 && rd_is_word_char((unsigned char)hay[i - 1]))
                continue;
            if (i + nl < hl && rd_is_word_char((unsigned char)hay[i + nl]))
                continue;
        }
        return i;
    }
    return -1;
}

/* ---- real dictionary: online lookups, saved vocabulary and history ---- */

/* Trims a word to its first token and lowercases ASCII letters. */
static void rd_word_norm(const char *in, char *out, size_t outn)
{
    int pos = 0;
    char w[32];
    if (outn > 0)
        out[0] = '\0';
    if (!in)
        return;
    if (rd_word_next(in, &pos, w, sizeof(w)) > 0)
        snprintf(out, outn, "%s", w);
}

static int rd_dict_find(const App *a, const char *word, const char *lang)
{
    for (int i = 0; i < a->rd_dc_n; i++)
        if (!strcmp(a->rd_dc[i].word, word) && !strcmp(a->rd_dc[i].lang, lang))
            return i;
    return -1;
}

/* Finds or creates the cache slot of a word; evicts the least recently used one. */
static int rd_dict_slot(App *a, const char *word, const char *lang)
{
    int idx = rd_dict_find(a, word, lang);
    if (idx >= 0) {
        a->rd_dc[idx].used = ++a->rd_stamp;
        return idx;
    }
    if (a->rd_dc_n < RD_DICT_CACHE) {
        idx = a->rd_dc_n++;
    } else {
        idx = 0;
        for (int i = 1; i < a->rd_dc_n; i++)
            if (a->rd_dc[i].used < a->rd_dc[idx].used)
                idx = i;
        if (idx == a->rd_word_idx)
            idx = (idx + 1) % a->rd_dc_n;
    }
    RdDict *d = &a->rd_dc[idx];
    memset(d, 0, sizeof(*d));
    snprintf(d->word, sizeof(d->word), "%s", word);
    snprintf(d->lang, sizeof(d->lang), "%s", lang);
    d->used = ++a->rd_stamp;
    return idx;
}

/* API code of a language: zh-CN is served as zh by the dictionary and Wikipedia. */
static const char *rd_api_code(const char *lang)
{
    if (lang && (!strcmp(lang, "zh-CN") || !strcmp(lang, "zh")))
        return "zh";
    return lang ? lang : "fr";
}

/* Removes HTML tags and entities from a string (Wikipedia extracts can hold
 * <span> or &amp;). */
static void rd_strip_html(const char *in, char *out, size_t outn)
{
    size_t o = 0;
    if (outn > 0)
        out[0] = '\0';
    if (!in)
        return;
    for (const char *p = in; *p && o + 1 < outn;) {
        if (*p == '<') {
            const char *e = strchr(p, '>');
            if (!e)
                break;
            p = e + 1;
            continue;
        }
        out[o++] = *p++;
    }
    out[o] = '\0';
    char tmp[1200];
    rd_html_unescape(out, tmp, sizeof(tmp));
    snprintf(out, outn, "%s", tmp);
}

/* Appends line to dst when dst is not empty and short enough. */
static void rd_def_add(char *dst, size_t n, const char *line)
{
    size_t l = strlen(dst);
    if (l + 2 >= n || !line || !line[0])
        return;
    snprintf(dst + l, n - l, "%s%s", l ? "\n" : "", line);
}

/* Downloads an entry from freedictionaryapi.com: 1 found, 2 not found, 3 error.
 * Fills the part of speech, the IPA pronunciation, up to 3 definitions (one per
 * line) and the first example sentence. */
static int rd_dict_fetch(RdDict *d)
{
    char url[300], wenc[128];
    rd_url_encode(d->word, wenc, sizeof(wenc));
    snprintf(url, sizeof(url), "https://freedictionaryapi.com/api/v1/entries/%s/%s", rd_api_code(d->lang), wenc);
    int r = app_http_get(url, rd_http_buf, sizeof(rd_http_buf));
    if (r == -2)
        return 2;
    if (r < 0)
        return 3;
    const char *entries = strstr(rd_http_buf, "\"entries\"");
    const char *p = entries ? entries : rd_http_buf;
    if (!rd_json_str(p, "partOfSpeech", d->pos, sizeof(d->pos)))
        return 2; /* the API answers with an empty "entries" list for unknown words */
    const char *senses = strstr(p, "\"senses\"");
    const char *tq = rd_json_str_at(p, "text");
    if (tq && (!senses || tq < senses))
        rd_json_decode(tq, d->phon, sizeof(d->phon));
    d->def[0] = '\0';
    char buf[400];
    const char *q = senses ? senses : p;
    int found = 0;
    for (int i = 0; i < 3; i++) {
        const char *dq = strstr(q, "\"definition\"");
        if (!dq)
            break;
        if (!rd_json_str(dq, "definition", buf, sizeof(buf)))
            break;
        rd_def_add(d->def, sizeof(d->def), buf);
        if (!found) {
            found = 1;
            /* Example of the first sense: the first string of its "examples" array. */
            const char *ex = strstr(dq, "\"examples\"");
            const char *nd = strstr(dq + 12, "\"definition\"");
            if (ex && (!nd || ex < nd)) {
                const char *br = strchr(ex, '[');
                if (br) {
                    const char *qs = strchr(br, '"');
                    const char *rb = strchr(br, ']');
                    if (qs && (!rb || qs < rb))
                        rd_json_decode(qs, d->example, sizeof(d->example));
                }
            }
        }
        q = dq + 12;
    }
    if (!d->def[0])
        return 2;
    return 1;
}

/* Fetches the Wikipedia summary of the word in its language: 1 found, 2 not
 * found (no page), 3 offline or network error. */
static int rd_wiki_fetch(RdDict *d)
{
    char url[360], wenc[160];
    rd_url_encode(d->word, wenc, sizeof(wenc));
    snprintf(url, sizeof(url), "https://%s.wikipedia.org/api/rest_v1/page/summary/%s", rd_api_code(d->lang), wenc);
    int r = app_http_get(url, rd_http_buf, sizeof(rd_http_buf));
    if (r == -2)
        return 2;
    if (r < 0)
        return 3;
    d->wtitle[0] = d->wdesc[0] = d->wext[0] = '\0';
    if (!rd_json_str(rd_http_buf, "extract", d->wext, sizeof(d->wext)) &&
        !rd_json_str(rd_http_buf, "description", d->wdesc, sizeof(d->wdesc)))
        return 2;
    rd_json_str(rd_http_buf, "title", d->wtitle, sizeof(d->wtitle));
    rd_json_str(rd_http_buf, "description", d->wdesc, sizeof(d->wdesc));
    if (!d->wtitle[0])
        snprintf(d->wtitle, sizeof(d->wtitle), "%s", d->word);
    char clean[1000];
    rd_strip_html(d->wext, clean, sizeof(clean));
    snprintf(d->wext, sizeof(d->wext), "%s", clean);
    rd_strip_html(d->wdesc, clean, sizeof(clean));
    snprintf(d->wdesc, sizeof(d->wdesc), "%s", clean);
    return 1;
}

/* Makes sure the Wikipedia summary of the word is loaded: 1 found, 2 no page,
 * 3 offline or network error. */
static int rd_wiki_ensure(App *a, const char *word, const char *lang)
{
    int idx = rd_dict_slot(a, word, lang);
    RdDict *d = &a->rd_dc[idx];
    if (d->wiki_state == 1 && (d->wtitle[0] || d->wext[0]))
        return 1;
    if (d->wiki_state == 2)
        return 2;
    if (!rd_online(a))
        return 3;
    rd_busy_begin(a, T(a, "Recherche sur Wikipédia…"));
    d->wiki_state = rd_wiki_fetch(d);
    rd_busy_end(a);
    if (d->wiki_state == 1)
        rd_store_save(a);
    return d->wiki_state;
}

/* Opens the Wikipedia summary panel for a word. */
static void rd_wiki_open(App *a, const char *word, const char *lang, int back)
{
    char w[32];
    rd_word_norm(word, w, sizeof(w));
    if (!w[0])
        return;
    if (!lang || !lang[0])
        lang = RD_LANGS[rd_text_lang(a)].code;
    int st = rd_wiki_ensure(a, w, lang);
    a->rd_word_idx = rd_dict_slot(a, w, lang);
    a->rd_wiki_back = back;
    snprintf(a->rd_last_word, sizeof(a->rd_last_word), "%s", w);
    if (st == 3)
        snprintf(a->rd_net_msg, sizeof(a->rd_net_msg), "%s", "Hors ligne : activez le Wi-Fi");
    rd_screen_open(a, RDM_WIKI);
}

/* Fills the definition in the main and secondary dictionary languages and the
 * translated headword (Traduction setting) from the memo or the online translator. */
static void rd_dict_translate(App *a, RdDict *d)
{
    if (d->state != 1)
        return;
    const char *main = RD_LANGS[SV(a, CAT_DICT, D_MAIN) % RD_LANG_COUNT].code;
    d->tr[0] = '\0';
    d->tr_lang[0] = '\0';
    if (!strcmp(main, "en")) {
        rd_strlcpy(d->tr, sizeof(d->tr), d->def);
        rd_strlcpy(d->tr_lang, sizeof(d->tr_lang), "en");
    } else if (rd_translate_cached(a, d->def, "en", main, d->tr, sizeof(d->tr))) {
        snprintf(d->tr_lang, sizeof(d->tr_lang), "%s", main);
    }
    d->tr2[0] = '\0';
    d->tr2_lang[0] = '\0';
    int sec = SV(a, CAT_DICT, D_SECOND);
    if (sec > 0) {
        const char *s2 = RD_LANGS[(sec - 1) % RD_LANG_COUNT].code;
        if (strcmp(s2, main) != 0) {
            if (!strcmp(s2, "en")) {
                rd_strlcpy(d->tr2, sizeof(d->tr2), d->def);
                rd_strlcpy(d->tr2_lang, sizeof(d->tr2_lang), "en");
            } else if (rd_translate_cached(a, d->def, "en", s2, d->tr2, sizeof(d->tr2))) {
                snprintf(d->tr2_lang, sizeof(d->tr2_lang), "%s", s2);
            }
        }
    }
    d->wtr[0] = '\0';
    d->wtr_lang[0] = '\0';
    if (SV(a, CAT_DICT, D_TRANSLATE)) {
        const char *tgt = strcmp(d->lang, main) != 0 ? main : (strcmp(main, "fr") == 0 ? "en" : "fr");
        if (strcmp(tgt, d->lang) != 0 && rd_translate_cached(a, d->word, d->lang, tgt, d->wtr, sizeof(d->wtr)))
            snprintf(d->wtr_lang, sizeof(d->wtr_lang), "%s", tgt);
    }
}

/* Looks up a word in the cache or online. Returns its index in rd_dc.
 * When the dictionary has no entry, the Wikipedia summary is fetched as fallback. */
static int rd_dict_ensure(App *a, const char *word, const char *lang)
{
    int idx = rd_dict_slot(a, word, lang);
    RdDict *d = &a->rd_dc[idx];
    if (d->state != 1 && d->state != 2) {
        if (!rd_online(a)) {
            d->state = 3;
            snprintf(a->rd_net_msg, sizeof(a->rd_net_msg), "%s", "Hors ligne : activez le Wi-Fi");
            return idx;
        }
        rd_busy_begin(a, T(a, "Recherche du mot…"));
        d->state = rd_dict_fetch(d);
        rd_busy_end(a);
        if (d->state == 2) {
            snprintf(a->rd_net_msg, sizeof(a->rd_net_msg), "%s", "Mot introuvable");
            /* Not in the dictionary: try Wikipedia in the same language. */
            rd_wiki_ensure(a, word, lang);
            rd_store_save(a);
            return idx;
        }
        if (d->state != 1) {
            snprintf(a->rd_net_msg, sizeof(a->rd_net_msg), "%s", "Connexion impossible");
            return idx;
        }
        a->rd_net_msg[0] = '\0';
    }
    if (d->state == 1) {
        const char *main = RD_LANGS[SV(a, CAT_DICT, D_MAIN) % RD_LANG_COUNT].code;
        int need = !d->tr_lang[0] || strcmp(d->tr_lang, main) != 0;
        if (!need && SV(a, CAT_DICT, D_SECOND) > 0) {
            const char *s2 = RD_LANGS[(SV(a, CAT_DICT, D_SECOND) - 1) % RD_LANG_COUNT].code;
            if (strcmp(s2, main) != 0 && strcmp(d->tr2_lang, s2) != 0)
                need = 1;
        }
        if (!need && SV(a, CAT_DICT, D_TRANSLATE) && !d->wtr_lang[0])
            need = 1;
        if (need) {
            rd_busy_begin(a, T(a, "Traduction en cours…"));
            rd_dict_translate(a, d);
            rd_busy_end(a);
        }
        rd_store_save(a);
    }
    return idx;
}

/* Opens the dictionary on a word and records it in the search history. */
static void rd_dict_open(App *a, const char *word, const char *lang)
{
    char w[32];
    rd_word_norm(word, w, sizeof(w));
    if (!w[0])
        return;
    if (!lang || !lang[0])
        lang = RD_LANGS[rd_text_lang(a)].code;
    a->rd_word_idx = rd_dict_ensure(a, w, lang);
    snprintf(a->rd_last_word, sizeof(a->rd_last_word), "%s", w);
    if (SV(a, CAT_DICT, D_HISTORY)) {
        int pos = -1;
        for (int i = 0; i < a->rd_hist_n; i++)
            if (!strcmp(a->rd_hist_w[i], w) && !strcmp(a->rd_hist_l[i], lang)) {
                pos = i;
                break;
            }
        if (pos >= 0) {
            for (int i = pos; i > 0; i--) {
                snprintf(a->rd_hist_w[i], sizeof(a->rd_hist_w[0]), "%s", a->rd_hist_w[i - 1]);
                snprintf(a->rd_hist_l[i], sizeof(a->rd_hist_l[0]), "%s", a->rd_hist_l[i - 1]);
            }
        } else {
            int nn = a->rd_hist_n + 1;
            if (nn > RD_HIST_MAX)
                nn = RD_HIST_MAX;
            for (int i = nn - 1; i > 0; i--) {
                snprintf(a->rd_hist_w[i], sizeof(a->rd_hist_w[0]), "%s", a->rd_hist_w[i - 1]);
                snprintf(a->rd_hist_l[i], sizeof(a->rd_hist_l[0]), "%s", a->rd_hist_l[i - 1]);
            }
            a->rd_hist_n = nn;
        }
        snprintf(a->rd_hist_w[0], sizeof(a->rd_hist_w[0]), "%s", w);
        snprintf(a->rd_hist_l[0], sizeof(a->rd_hist_l[0]), "%s", lang);
        queue_action(a, "dict:lookup");
    }
    rd_store_save(a);
}

static int rd_vocab_find(const App *a, const char *word, const char *lang)
{
    for (int i = 0; i < a->rd_vocab_n; i++)
        if (!strcmp(a->rd_vocab_w[i], word) && !strcmp(a->rd_vocab_l[i], lang))
            return i;
    return -1;
}

/* Adds or removes a word from the saved vocabulary; returns 1 when added. */
static int rd_vocab_toggle(App *a, const char *word, const char *lang)
{
    int at = rd_vocab_find(a, word, lang);
    if (at >= 0) {
        for (int i = at; i < a->rd_vocab_n - 1; i++) {
            snprintf(a->rd_vocab_w[i], sizeof(a->rd_vocab_w[0]), "%s", a->rd_vocab_w[i + 1]);
            snprintf(a->rd_vocab_l[i], sizeof(a->rd_vocab_l[0]), "%s", a->rd_vocab_l[i + 1]);
        }
        a->rd_vocab_n--;
        return 0;
    }
    if (a->rd_vocab_n >= RD_VOCAB_MAX)
        return 0;
    rd_strlcpy(a->rd_vocab_w[a->rd_vocab_n], sizeof(a->rd_vocab_w[0]), word);
    rd_strlcpy(a->rd_vocab_l[a->rd_vocab_n], sizeof(a->rd_vocab_l[0]), lang);
    a->rd_vocab_n++;
    return 1;
}

/* Words offered by the dictionary for the text being read. */
static int rd_page_words(const App *a, char out[][32], int max)
{
    return rd_collect_words(rd_chapter_text(a, a->rd_chapter), out, max, 4);
}

/* Word Wise: picks long words of the chapter (4 tries at most) and fetches
 * their real definitions for the gloss strip. */
static void rd_ww_prepare(App *a)
{
    a->rd_ww_n = 0;
    a->rd_ww_err = 0;
    if (!a->rd_wordwise)
        return;
    int lang = rd_text_lang(a);
    char cand[24][32];
    int nc = rd_collect_words(rd_chapter_text(a, a->rd_chapter), cand, 24, 6);
    int tried[24] = {0};
    const char *lc = RD_LANGS[lang].code;
    for (int attempt = 0; attempt < 4 && a->rd_ww_n < 2; attempt++) {
        int best = -1;
        for (int i = 0; i < nc; i++) {
            if (tried[i])
                continue;
            if (best < 0 || strlen(cand[i]) > strlen(cand[best]))
                best = i;
        }
        if (best < 0)
            break;
        tried[best] = 1;
        int idx = rd_dict_ensure(a, cand[best], lc);
        RdDict *d = &a->rd_dc[idx];
        if (d->state != 1) {
            if (d->state == 3) {
                a->rd_ww_err = 1;
                break; /* network down: do not try the other words */
            }
            continue;
        }
        const char *gloss = d->tr_lang[0] ? d->tr : d->def;
        snprintf(a->rd_ww_w[a->rd_ww_n], sizeof(a->rd_ww_w[0]), "%s", cand[best]);
        snprintf(a->rd_ww_g[a->rd_ww_n], sizeof(a->rd_ww_g[0]), "%s", gloss);
        a->rd_ww_n++;
    }
    rd_store_save(a);
}

/* Called when the reader opens a chapter: real translation and Word Wise. */
static void rd_after_chapter(App *a)
{
    rd_xlate_ensure(a, a->rd_chapter);
    rd_ww_prepare(a);
}

/* X-Ray: most frequent significant words of the displayed text, with the
 * chapter and offset of their first appearance so a row jumps to them. */
static void rd_xray_build(App *a)
{
    typedef struct {
        char w[32];
        int count, ch, off, cap;
    } XrTmp;
    static XrTmp tab[64];
    int nt = 0;
    for (int c = 0; c < RD_CHAPTERS; c++) {
        const char *text = rd_chapter_text(a, c);
        int tlen = (int)strlen(text);
        int pos = 0;
        char w[32];
        while (rd_word_next(text, &pos, w, sizeof(w)) > 0) {
            int wl = (int)strlen(w);
            if (wl < 4 || rd_is_stop(w))
                continue;
            int off = pos - wl;
            if (off < 0 || off >= tlen)
                continue;
            unsigned char f = (unsigned char)text[off];
            int upper = (f >= 'A' && f <= 'Z') ||
                        (f == 0xC3 && off + 1 < tlen && (unsigned char)text[off + 1] >= 0x80 &&
                         (unsigned char)text[off + 1] <= 0x9E);
            int k = off - 1, nl = 0;
            while (k >= 0 && (text[k] == ' ' || text[k] == '\t' || text[k] == '\n' || text[k] == '\r')) {
                if (text[k] == '\n')
                    nl = 1;
                k--;
            }
            int sent_start = k < 0 || nl || text[k] == '.' || text[k] == '!' || text[k] == '?' || text[k] == '"';
            int at = -1;
            for (int i = 0; i < nt; i++)
                if (!strcmp(tab[i].w, w)) {
                    at = i;
                    break;
                }
            if (at < 0) {
                if (nt >= 64)
                    continue;
                at = nt++;
                memset(&tab[at], 0, sizeof(tab[at]));
                snprintf(tab[at].w, sizeof(tab[at].w), "%s", w);
                tab[at].ch = c;
                tab[at].off = off;
            }
            tab[at].count++;
            if (upper && !sent_start)
                tab[at].cap = 1;
        }
    }
    int order[64];
    for (int i = 0; i < nt; i++)
        order[i] = i;
    for (int i = 0; i < nt; i++)
        for (int j = i + 1; j < nt; j++)
            if (tab[order[j]].count > tab[order[i]].count) {
                int sw = order[i];
                order[i] = order[j];
                order[j] = sw;
            }
    a->rd_xr_n = 0;
    for (int i = 0; i < nt && a->rd_xr_n < RD_XRAY_MAX; i++) {
        int t = order[i];
        if (tab[t].count < 2 && i >= 4)
            break;
        RdXray *x = &a->rd_xr[a->rd_xr_n++];
        snprintf(x->word, sizeof(x->word), "%s", tab[t].w);
        snprintf(x->kind, sizeof(x->kind), "%s", tab[t].cap ? "Personnage" : "Terme");
        x->count = tab[t].count;
        x->chapter = tab[t].ch;
        x->off = tab[t].off;
    }
}

static void rd_screen_open(App *a, int screen)
{
    a->rd_menu = screen;
    a->rd_menu_sel = 0;
    a->rd_menu_scroll = 0;
}

static void rd_screen_close(App *a)
{
    a->rd_menu = RDM_CLOSED;
    a->rd_menu_sel = 0;
    a->rd_menu_scroll = 0;
    a->rd_menu_back = RDM_MAIN;
}

/* Jumps to a chapter and page, leaving the menu (page 9999 = last page). */
static void rd_goto(App *a, int ch, int pg)
{
    if (ch < 0)
        ch = 0;
    if (ch >= rd_nch(a))
        ch = rd_nch(a) - 1;
    if (pg < 0)
        pg = 0;
    a->rd_chapter = ch;
    a->rd_page = pg;
    a->rd_jump_off = -1;
    a->rd_menu = RDM_CLOSED;
    a->rd_pick = 0;
    a->rd_menu_sel = 0;
    a->rd_menu_scroll = 0;
    rd_save_position(a);
    rd_store_save(a);
    rd_sync_chapter(a);
    queue_action(a, "refresh:partial");
    if (SV(a, CAT_EINK, E_GHOST))
        rd_full_refresh(a);
}

/* ---- reading settings shown inside the reader menu ---- */

static const char *rd_readset_label(int row)
{
    switch (row) {
    case RRS_SIZE: return "Taille de police";
    case RRS_LINE: return "Interligne";
    case RRS_MARGH: return "Marges horizontales";
    case RRS_MARGV: return "Marges verticales";
    case RRS_ALIGN: return "Alignement";
    case RRS_BOLD: return "Gras";
    case RRS_HYPHEN: return "Césure automatique";
    case RRS_PAGES: return "Mise en page";
    case RRS_ROT: return "Rotation";
    case RRS_THEME: return "Thème";
    case RRS_DIR: return "Sens de lecture";
    default: return "Main dominante";
    }
}

static void rd_readset_get(const App *a, int row, int *cat, int *idx, int *count)
{
    (void)a;
    switch (row) {
    case RRS_SIZE: *cat = CAT_TEXT; *idx = X_SIZE; *count = 3; break;
    case RRS_LINE: *cat = CAT_TEXT; *idx = X_LINE; *count = 3; break;
    case RRS_MARGH: *cat = CAT_TEXT; *idx = X_MARGH; *count = 3; break;
    case RRS_MARGV: *cat = CAT_TEXT; *idx = X_MARGV; *count = 3; break;
    case RRS_ALIGN: *cat = CAT_TEXT; *idx = X_ALIGN; *count = 3; break;
    case RRS_BOLD: *cat = CAT_TEXT; *idx = X_BOLD; *count = 2; break;
    case RRS_HYPHEN: *cat = CAT_TEXT; *idx = X_HYPHEN; *count = 2; break;
    case RRS_PAGES: *cat = CAT_READING; *idx = R_PAGES; *count = 2; break;
    case RRS_ROT: *cat = CAT_READING; *idx = R_ROTATION; *count = 2; break;
    case RRS_THEME: *cat = CAT_APPEARANCE; *idx = A_THEME; *count = 2; break;
    case RRS_DIR: *cat = CAT_READING; *idx = R_DIR; *count = 2; break;
    default: *cat = CAT_READING; *idx = R_HAND; *count = 2; break;
    }
}

static const char *const *rd_readset_opts(int row)
{
    switch (row) {
    case RRS_SIZE: return OPT_SIZE;
    case RRS_LINE: return OPT_LINE;
    case RRS_MARGH: case RRS_MARGV: return OPT_MARGIN;
    case RRS_ALIGN: return OPT_ALIGN;
    case RRS_PAGES: return OPT_PAGES;
    case RRS_ROT: return OPT_ROTATION;
    case RRS_THEME: return OPT_THEME;
    case RRS_DIR: return OPT_READDIR;
    case RRS_HAND: return OPT_HAND;
    default: return NULL;
    }
}

static void rd_readset_value(const App *a, int row, char *out, size_t n)
{
    int cat, idx, count;
    rd_readset_get(a, row, &cat, &idx, &count);
    int v = SV(a, cat, idx);
    if (v < 0 || v >= count)
        v = 0;
    const char *const *opts = rd_readset_opts(row);
    if (opts)
        snprintf(out, n, "%s", T(a, opts[v]));
    else
        snprintf(out, n, "%s", T(a, v ? "Activé" : "Désactivé"));
}

/* Changes one reading setting and reports it to the platform. */
static void rd_readset_step(App *a, int row, int delta)
{
    int cat, idx, count;
    rd_readset_get(a, row, &cat, &idx, &count);
    int v = SV(a, cat, idx);
    if (v < 0 || v >= count)
        v = 0;
    v = (v + delta + count) % count;
    SV(a, cat, idx) = (uint8_t)v;
    char msg[96];
    snprintf(msg, sizeof(msg), "set:%d.%d=%d", cat, idx, v);
    queue_action(a, msg);
    if (cat == CAT_APPEARANCE && idx == A_THEME)
        setting_changed(a, cat, idx);
    else {
        char val[48];
        rd_readset_value(a, row, val, sizeof(val));
        toast(a, val);
    }
    queue_action(a, "refresh:partial");
}

static int rd_row_add(RdRow *rows, int n, int max, const char *label, const char *value)
{
    if (n >= max)
        return n;
    snprintf(rows[n].label, sizeof(rows[n].label), "%.127s", label ? label : "");
    snprintf(rows[n].value, sizeof(rows[n].value), "%.63s", value ? value : "");
    return n + 1;
}

/* Builds the rows of a list-style reader menu screen. */
static int rd_rows_build(App *a, int screen, RdRow *rows, int max)
{
    int n = 0;
    if (screen == RDM_MAIN) {
        static const char *labels[RMI_COUNT] = {
            "Aller à…", "Table des matières", "Signets", "Notes et surlignages",
            "Recherche dans le livre", "Dictionnaire", "Traduction", "X-Ray", "Word Wise",
            "Vocabulaire", "Paramètres de lecture", "Progression de lecture",
            "Partager et synchroniser", "Rafraîchir l’écran", "Aide", "Fermer le livre",
        };
        for (int i = 0; i < RMI_COUNT && n < max; i++) {
            const char *val = "";
            char vb[48];
            if (i == RMI_DICT) {
                val = rd_lang_label(RD_LANGS[SV(a, CAT_DICT, D_MAIN) % RD_LANG_COUNT].code);
            } else if (i == RMI_TRANSLATE) {
                val = rd_xlate_active(a) ? RD_LANGS[a->rd_xlate_lang].name : T(a, "Désactivé");
            } else if (i == RMI_WORDWISE) {
                val = T(a, a->rd_wordwise ? "Activé" : "Désactivé");
            } else if (i == RMI_VOCAB) {
                snprintf(vb, sizeof(vb), "%d", a->rd_vocab_n);
                val = vb;
            }
            n = rd_row_add(rows, n, max, T(a, labels[i]), val);
        }
        return n;
    }
    if (screen == RDM_GOTO) {
        static const char *labels[] = {
            "Couverture", "Table des matières", "Début du livre", "Dernière position lue",
            "Chapitre précédent", "Chapitre suivant", "Fin du livre",
        };
        for (int i = 0; i < 7 && n < max; i++)
            n = rd_row_add(rows, n, max, T(a, labels[i]), "");
        return n;
    }
    if (screen == RDM_TOC) {
        n = rd_row_add(rows, n, max, T(a, "Couverture"), "");
        for (int c = 0; c < rd_nch(a) && n < max; c++) {
            char lbl[128];
            rd_chapter_label(a, c, lbl, sizeof(lbl));
            n = rd_row_add(rows, n, max, lbl, "");
        }
        return n;
    }
    if (screen == RDM_BOOKMARKS) {
        if (!SV(a, CAT_DICT, D_BOOKMARKS)) {
            n = rd_row_add(rows, n, max, T(a, "Signets désactivés"), "");
            return n;
        }
        int here = rd_mark_find(a->rd_bm_ch, a->rd_bm_pg, a->rd_bm_n, a->rd_chapter, a->rd_page) >= 0;
        n = rd_row_add(rows, n, max, T(a, here ? "Retirer le signet" : "Ajouter un signet"), "");
        for (int i = 0; i < a->rd_bm_n && n < max; i++) {
            char lbl[96];
            snprintf(lbl, sizeof(lbl), "%s %d · %s %d", T(a, "Chapitre"), a->rd_bm_ch[i] + 1,
                     T(a, "Page"), a->rd_bm_pg[i] + 1);
            n = rd_row_add(rows, n, max, lbl, "");
        }
        return n;
    }
    if (screen == RDM_NOTES) {
        int hl_on = SV(a, CAT_DICT, D_HIGHLIGHT);
        int nt_on = SV(a, CAT_DICT, D_NOTES);
        if (hl_on) {
            int here = rd_mark_find(a->rd_hl_ch, a->rd_hl_pg, a->rd_hl_n, a->rd_chapter, a->rd_page) >= 0;
            n = rd_row_add(rows, n, max, T(a, here ? "Retirer le surlignage" : "Surligner la page"), "");
        } else {
            n = rd_row_add(rows, n, max, T(a, "Surlignage désactivé"), "");
        }
        if (nt_on) {
            int has = rd_note_find(a, a->rd_chapter, a->rd_page) >= 0;
            n = rd_row_add(rows, n, max, T(a, has ? "Modifier la note" : "Ajouter une note"), "");
        } else {
            n = rd_row_add(rows, n, max, T(a, "Notes désactivées"), "");
        }
        if (hl_on) {
            for (int i = 0; i < a->rd_hl_n && n < max; i++) {
                char lbl[80], ref[80];
                snprintf(lbl, sizeof(lbl), "%s", T(a, "Surlignage"));
                snprintf(ref, sizeof(ref), "%s %d · %s %d", T(a, "Chapitre"), a->rd_hl_ch[i] + 1,
                         T(a, "Page"), a->rd_hl_pg[i] + 1);
                n = rd_row_add(rows, n, max, lbl, ref);
            }
        }
        if (nt_on) {
            for (int i = 0; i < a->rd_note_n && n < max; i++) {
                char lbl[160], ref[80];
                snprintf(lbl, sizeof(lbl), "%s : %s", T(a, "Note"), a->rd_notes[i]);
                snprintf(ref, sizeof(ref), "%s %d · %s %d", T(a, "Chapitre"), a->rd_note_ch[i] + 1,
                         T(a, "Page"), a->rd_note_pg[i] + 1);
                n = rd_row_add(rows, n, max, lbl, ref);
            }
        }
        return n;
    }
    if (screen == RDM_DICT) {
        /* Target on the page, free lookup, Wikipedia, then the real words of the text. */
        if (n < max)
            n = rd_row_add(rows, n, max, T(a, "Choisir un mot sur la page"), "");
        if (n < max)
            n = rd_row_add(rows, n, max, T(a, "Rechercher un mot…"), "");
        if (n < max)
            n = rd_row_add(rows, n, max, T(a, "Rechercher sur Wikipédia…"), "");
        char words[RD_PAGE_WORDS][32];
        int nw = rd_page_words(a, words, RD_PAGE_WORDS);
        for (int i = 0; i < nw && n < max; i++)
            n = rd_row_add(rows, n, max, words[i], "");
        if (SV(a, CAT_DICT, D_HISTORY) && n < max)
            n = rd_row_add(rows, n, max, T(a, "Historique des recherches"), "");
        if (SV(a, CAT_DICT, D_VOCAB) && n < max) {
            char cnt[24];
            snprintf(cnt, sizeof(cnt), "%d", a->rd_vocab_n);
            n = rd_row_add(rows, n, max, T(a, "Vocabulaire sauvegardé"), cnt);
        }
        return n;
    }
    if (screen == RDM_HISTORY) {
        if (a->rd_hist_n <= 0)
            return rd_row_add(rows, n, max, T(a, "Aucune recherche"), "");
        for (int i = 0; i < a->rd_hist_n && n < max; i++)
            n = rd_row_add(rows, n, max, a->rd_hist_w[i], rd_lang_label(a->rd_hist_l[i]));
        return n;
    }
    if (screen == RDM_VOCAB) {
        for (int i = 0; i < a->rd_vocab_n && n < max; i++)
            n = rd_row_add(rows, n, max, a->rd_vocab_w[i], rd_lang_label(a->rd_vocab_l[i]));
        if (a->rd_vocab_n == 0)
            n = rd_row_add(rows, n, max, T(a, "Aucun mot sauvegardé"), "");
        return n;
    }
    if (screen == RDM_XRAY) {
        for (int i = 0; i < a->rd_xr_n && n < max; i++) {
            char val[64];
            snprintf(val, sizeof(val), "%s · x%d", T(a, a->rd_xr[i].kind), a->rd_xr[i].count);
            n = rd_row_add(rows, n, max, a->rd_xr[i].word, val);
        }
        if (a->rd_xr_n == 0)
            n = rd_row_add(rows, n, max, T(a, "Aucune entrée"), "");
        return n;
    }
    if (screen == RDM_READSET) {
        for (int i = 0; i < RRS_COUNT && n < max; i++) {
            char val[48];
            rd_readset_value(a, i, val, sizeof(val));
            n = rd_row_add(rows, n, max, T(a, rd_readset_label(i)), val);
        }
        return n;
    }
    if (screen == RDM_TRANSLATE) {
        n = rd_row_add(rows, n, max, T(a, "Traduction"), T(a, rd_xlate_active(a) ? "Activé" : "Désactivé"));
        n = rd_row_add(rows, n, max, T(a, "Langue cible"), RD_LANGS[a->rd_xlate_lang].name);
        n = rd_row_add(rows, n, max, T(a, "Langue du livre"), RD_LANGS[rd_base_lang(a)].name);
        return n;
    }
    if (screen == RDM_LANGS) {
        for (int i = 0; i < RD_LANG_COUNT && n < max; i++)
            n = rd_row_add(rows, n, max, RD_LANGS[i].name, i == a->rd_xlate_lang ? T(a, "Actuelle") : "");
        return n;
    }
    if (screen == RDM_SYNC) {
        static const char *labels[] = {
            "Synchroniser la position de lecture", "Partager la progression", "Partager une citation",
        };
        for (int i = 0; i < 3 && n < max; i++)
            n = rd_row_add(rows, n, max, T(a, labels[i]), "");
        return n;
    }
    return 0;
}

/* Select on a row of a list-style reader menu screen. */
static void rd_rows_select(App *a, int screen, int sel)
{
    if (screen == RDM_MAIN) {
        switch (sel) {
        case RMI_GOTO:
            rd_screen_open(a, RDM_GOTO);
            break;
        case RMI_TOC:
            rd_screen_open(a, RDM_TOC);
            a->rd_menu_sel = a->rd_chapter + 1;
            break;
        case RMI_BOOKMARKS:
            rd_screen_open(a, RDM_BOOKMARKS);
            break;
        case RMI_NOTES:
            rd_screen_open(a, RDM_NOTES);
            break;
        case RMI_SEARCH:
            rd_screen_open(a, RDM_SEARCH);
            kbd_open(a, 3);
            break;
        case RMI_DICT:
            rd_screen_open(a, RDM_DICT);
            break;
        case RMI_TRANSLATE:
            rd_screen_open(a, RDM_TRANSLATE);
            break;
        case RMI_XRAY:
            rd_xray_build(a); /* real entries built from the book text */
            rd_screen_open(a, RDM_XRAY);
            break;
        case RMI_WORDWISE:
            a->rd_wordwise = !a->rd_wordwise;
            queue_action(a, a->rd_wordwise ? "wordwise:on" : "wordwise:off");
            rd_ww_prepare(a); /* real definitions of two words of the chapter */
            toast(a, T(a, a->rd_wordwise ? "Word Wise activé" : "Word Wise désactivé"));
            break;
        case RMI_VOCAB:
            rd_screen_open(a, RDM_VOCAB);
            break;
        case RMI_READSET:
            rd_screen_open(a, RDM_READSET);
            break;
        case RMI_PROGRESS:
            rd_screen_open(a, RDM_PROGRESS);
            break;
        case RMI_SYNC:
            rd_screen_open(a, RDM_SYNC);
            break;
        case RMI_REFRESH:
            rd_full_refresh(a);
            toast(a, T(a, "Écran rafraîchi"));
            rd_screen_close(a);
            break;
        case RMI_HELP:
            rd_screen_open(a, RDM_HELP);
            break;
        case RMI_CLOSE:
            close_reader(a);
            break;
        default:
            break;
        }
        return;
    }
    if (screen == RDM_GOTO) {
        if (sel == 0 || sel == 2) {
            rd_goto(a, 0, 0);
        } else if (sel == 1) {
            rd_screen_open(a, RDM_TOC);
            a->rd_menu_sel = a->rd_chapter + 1;
        } else if (sel == 3) {
            int bi = a->rd_book_idx;
            if (SV(a, CAT_READING, R_RESUME) && bi >= 0 && bi < a->m.nbooks &&
                (a->rd_bk_ch[bi] > 0 || a->rd_bk_pg[bi] > 0 || a->rd_bk_pct[bi] > 0)) {
                int ch = a->rd_bk_ch[bi], pg = a->rd_bk_pg[bi];
                if (ch < 0 || ch >= rd_nch(a))
                    ch = 0;
                if (pg < 0)
                    pg = 0;
                rd_goto(a, ch, pg);
            } else if (SV(a, CAT_READING, R_RESUME) && a->rd_saved_book == a->rd_book_idx) {
                int ch = a->rd_saved_ch, pg = a->rd_saved_pg;
                if (ch < 0 || ch >= rd_nch(a))
                    ch = 0;
                if (pg < 0)
                    pg = 0;
                rd_goto(a, ch, pg);
            } else {
                toast(a, T(a, "Aucune position enregistrée"));
            }
        } else if (sel == 4) {
            if (a->rd_chapter > 0)
                rd_goto(a, a->rd_chapter - 1, 0);
            else
                toast(a, T(a, "Premier chapitre"));
        } else if (sel == 5) {
            if (a->rd_chapter + 1 < rd_nch(a))
                rd_goto(a, a->rd_chapter + 1, 0);
            else
                toast(a, T(a, "Dernier chapitre"));
        } else if (sel == 6) {
            rd_goto(a, rd_nch(a) - 1, 9999);
        }
        return;
    }
    if (screen == RDM_TOC) {
        if (sel == 0)
            rd_goto(a, 0, 0);
        else if (sel >= 1 && sel <= rd_nch(a))
            rd_goto(a, sel - 1, 0);
        return;
    }
    if (screen == RDM_BOOKMARKS) {
        if (!SV(a, CAT_DICT, D_BOOKMARKS))
            return;
        if (sel == 0) {
            int at = rd_mark_find(a->rd_bm_ch, a->rd_bm_pg, a->rd_bm_n, a->rd_chapter, a->rd_page);
            if (at >= 0) {
                rd_mark_remove(a->rd_bm_ch, a->rd_bm_pg, &a->rd_bm_n, at);
                toast(a, T(a, "Signet retiré"));
            } else if (a->rd_bm_n < RD_MARK_MAX) {
                rd_mark_add(a->rd_bm_ch, a->rd_bm_pg, &a->rd_bm_n, a->rd_chapter, a->rd_page);
                toast(a, T(a, "Signet ajouté"));
                a->stat_bookmarks++;
                trophy_check(a);
            }
        } else if (sel >= 1 && sel <= a->rd_bm_n) {
            rd_goto(a, a->rd_bm_ch[sel - 1], a->rd_bm_pg[sel - 1]);
        }
        return;
    }
    if (screen == RDM_NOTES) {
        int hl_on = SV(a, CAT_DICT, D_HIGHLIGHT);
        int nt_on = SV(a, CAT_DICT, D_NOTES);
        if (hl_on && sel == 0) {
            int at = rd_mark_find(a->rd_hl_ch, a->rd_hl_pg, a->rd_hl_n, a->rd_chapter, a->rd_page);
            if (at >= 0) {
                rd_mark_remove(a->rd_hl_ch, a->rd_hl_pg, &a->rd_hl_n, at);
                toast(a, T(a, "Surlignage retiré"));
            } else if (a->rd_hl_n < RD_MARK_MAX) {
                rd_mark_add(a->rd_hl_ch, a->rd_hl_pg, &a->rd_hl_n, a->rd_chapter, a->rd_page);
                toast(a, T(a, "Page surlignée"));
                a->stat_highlights++;
                trophy_check(a);
            }
            return;
        }
        if (nt_on && sel == 1) {
            kbd_open(a, 1); /* the notes panel stays open behind the keyboard */
            return;
        }
        int nh = hl_on ? a->rd_hl_n : 0;
        if (sel >= 2 && sel < 2 + nh) {
            rd_goto(a, a->rd_hl_ch[sel - 2], a->rd_hl_pg[sel - 2]);
        } else if (nt_on && sel >= 2 + nh && sel < 2 + nh + a->rd_note_n) {
            int ni = sel - 2 - nh;
            rd_goto(a, a->rd_note_ch[ni], a->rd_note_pg[ni]);
        }
        return;
    }
    if (screen == RDM_DICT) {
        char words[RD_PAGE_WORDS][32];
        int nw = rd_page_words(a, words, RD_PAGE_WORDS);
        int has_hist = SV(a, CAT_DICT, D_HISTORY) ? 1 : 0;
        int has_vocab = SV(a, CAT_DICT, D_VOCAB) ? 1 : 0;
        if (sel == 0) {
            /* Target a word directly on the reader page. */
            a->rd_menu = RDM_CLOSED;
            a->rd_menu_sel = 0;
            a->rd_menu_scroll = 0;
            a->rd_pick = 1;
            a->rd_pick_idx = 0;
        } else if (sel == 1) {
            kbd_open(a, 4); /* type any word to look it up */
        } else if (sel == 2) {
            kbd_open(a, 6); /* type any word and read its Wikipedia summary */
        } else if (sel >= 3 && sel <= 2 + nw) {
            a->rd_menu_back = RDM_DICT;
            rd_dict_open(a, words[sel - 3], RD_LANGS[rd_text_lang(a)].code);
            rd_screen_open(a, RDM_DICT_WORD);
        } else if (has_hist && sel == 3 + nw) {
            rd_screen_open(a, RDM_HISTORY);
        } else if (has_vocab && sel == 3 + nw + has_hist) {
            rd_screen_open(a, RDM_VOCAB);
        }
        return;
    }
    if (screen == RDM_HISTORY) {
        if (sel >= 0 && sel < a->rd_hist_n) {
            a->rd_menu_back = RDM_HISTORY;
            rd_dict_open(a, a->rd_hist_w[sel], a->rd_hist_l[sel]);
            rd_screen_open(a, RDM_DICT_WORD);
        }
        return;
    }
    if (screen == RDM_VOCAB) {
        if (sel >= 0 && sel < a->rd_vocab_n) {
            a->rd_menu_back = RDM_VOCAB;
            rd_dict_open(a, a->rd_vocab_w[sel], a->rd_vocab_l[sel]);
            rd_screen_open(a, RDM_DICT_WORD);
        }
        return;
    }
    if (screen == RDM_XRAY) {
        if (sel >= 0 && sel < a->rd_xr_n) {
            RdXray *x = &a->rd_xr[sel];
            char msg[160];
            snprintf(msg, sizeof(msg), "X-Ray : %s · x%d", x->word, x->count);
            rd_goto(a, x->chapter, 0);
            /* Text may have been translated by rd_goto: find the term in the text now shown. */
            int off = rd_find_ci(rd_chapter_text(a, x->chapter), x->word, 0, 1);
            a->rd_jump_off = off >= 0 ? off : -1;
            queue_action(a, "refresh:partial");
            toast(a, msg);
        }
        return;
    }
    if (screen == RDM_SYNC) {
        if (sel == 0) {
            /* Real sync: reading position saved with vocabulary and saved words. */
            a->rd_saved_book = a->rd_book_idx;
            a->rd_saved_ch = a->rd_chapter;
            a->rd_saved_pg = a->rd_page;
            rd_store_save(a);
            queue_action(a, "sync:position");
            toast(a, T(a, "Position synchronisée"));
        } else if (sel == 1) {
            /* Real share: the progress is copied to the system clipboard. */
            int pages = a->rd_total_pages > 0 ? a->rd_total_pages : 1;
            int pct = pages > 1 ? (a->rd_chapter * 100 + (a->rd_page + 1) * 100 / pages) / rd_nch(a)
                                : (a->rd_chapter * 100 + 100) / rd_nch(a);
            if (pct > 100)
                pct = 100;
            char text[320];
            snprintf(text, sizeof(text), "%s — %s %d · %s %d — %d %%", a->open_title, T(a, "Chapitre"),
                     a->rd_chapter + 1, T(a, "Page"), a->rd_page + 1, pct);
            app_set_clipboard(text);
            queue_action(a, "share:progress");
            toast(a, T(a, "Progression partagée"));
        } else if (sel == 2) {
            /* Real share: the beginning of the page is copied to the clipboard. */
            char text[480];
            if (!a->rd_page_quote[0]) {
                const char *t0 = rd_chapter_text(a, a->rd_chapter);
                snprintf(a->rd_page_quote, sizeof(a->rd_page_quote), "%.200s", t0);
            }
            snprintf(text, sizeof(text), "%s — %s\n« %s »", a->open_title, a->open_chapter, a->rd_page_quote);
            app_set_clipboard(text);
            queue_action(a, "share:quote");
            toast(a, T(a, "Citation partagée"));
        }
        return;
    }
    if (screen == RDM_TRANSLATE) {
        if (sel == 0) {
            int on = !rd_xlate_active(a);
            if (on) {
                if (a->rd_xlate_lang == rd_base_lang(a))
                    a->rd_xlate_lang = rd_base_lang(a) == 0 ? 1 : 0;
                SV(a, CAT_DICT, D_TRANSLATE) = 1;
                a->rd_xlate_err = 0;
                a->rd_net_msg[0] = '\0';
                rd_xlate_ensure(a, a->rd_chapter); /* real online translation */
                if (a->rd_xlate_err) {
                    SV(a, CAT_DICT, D_TRANSLATE) = 0;
                    toast(a, T(a, a->rd_net_msg[0] ? a->rd_net_msg : "Connexion impossible"));
                } else {
                    char buf[96];
                    snprintf(buf, sizeof(buf), "%s : %s", T(a, "Traduction"), RD_LANGS[a->rd_xlate_lang].name);
                    toast(a, buf);
                }
            } else {
                SV(a, CAT_DICT, D_TRANSLATE) = 0;
                toast(a, T(a, "Désactivé"));
            }
            rd_ww_prepare(a);
            rd_store_save(a);
            char msg[96];
            snprintf(msg, sizeof(msg), "set:%d.%d=%d", CAT_DICT, D_TRANSLATE, SV(a, CAT_DICT, D_TRANSLATE));
            queue_action(a, msg);
            queue_action(a, "refresh:partial");
            if (SV(a, CAT_EINK, E_GHOST))
                rd_full_refresh(a);
        } else if (sel == 1) {
            rd_screen_open(a, RDM_LANGS);
            a->rd_menu_sel = a->rd_xlate_lang;
            a->rd_menu_scroll = 0;
        }
        return;
    }
    if (screen == RDM_LANGS) {
        if (sel >= 0 && sel < RD_LANG_COUNT) {
            a->rd_xlate_lang = sel;
            if (rd_base_lang(a) == sel)
                SV(a, CAT_DICT, D_TRANSLATE) = 0; /* same language as the book: original text */
            if (SV(a, CAT_DICT, D_TRANSLATE)) {
                a->rd_xlate_err = 0;
                a->rd_net_msg[0] = '\0';
                rd_xlate_ensure(a, a->rd_chapter);
                if (a->rd_xlate_err) {
                    SV(a, CAT_DICT, D_TRANSLATE) = 0;
                    toast(a, T(a, a->rd_net_msg[0] ? a->rd_net_msg : "Connexion impossible"));
                }
            }
            rd_ww_prepare(a);
            rd_store_save(a);
            queue_action(a, "refresh:partial");
            if (SV(a, CAT_EINK, E_GHOST))
                rd_full_refresh(a);
        }
        rd_screen_open(a, RDM_TRANSLATE);
        a->rd_menu_sel = 1;
        return;
    }
}

/* ---- in-book search ---- */

typedef struct {
    int ch;
    int off;
} RdHit;

static int rd_search_scan(const App *a, RdHit *hits, int max)
{
    int n = 0;
    const char *q = a->rd_search;
    if (!q[0])
        return 0;
    for (int c = 0; c < rd_nch(a) && n < max; c++) {
        const char *text = rd_chapter_text(a, c);
        int from = 0;
        while (n < max) {
            int off = rd_find_ci(text, q, from, 1);
            if (off < 0)
                break;
            hits[n].ch = c;
            hits[n].off = off;
            n++;
            from = off + 1;
        }
    }
    return n;
}

/* Short extract of the line around a match, clipped on UTF-8 boundaries. */
static void rd_search_snippet(const App *a, int ch, int off, char *out, size_t n)
{
    const char *text = rd_chapter_text(a, ch);
    int len = (int)strlen(text);
    if (off < 0)
        off = 0;
    if (off > len)
        off = len;
    int ls = off, le = off;
    while (ls > 0 && text[ls - 1] != '\n')
        ls--;
    while (le < len && text[le] != '\n')
        le++;
    int start = ls, end = le;
    if (end - start > 46) {
        start = off - 14;
        if (start < ls)
            start = ls;
        end = start + 46;
        if (end > le) {
            end = le;
            start = end - 46;
            if (start < ls)
                start = ls;
        }
    }
    while (start < end && ((unsigned char)text[start] & 0xC0) == 0x80)
        start++;
    while (end > start && ((unsigned char)text[end] & 0xC0) == 0x80)
        end--;
    int bl = 0;
    if (start > ls && n > 8) {
        out[bl++] = '.';
        out[bl++] = '.';
        out[bl++] = '.';
    }
    int cnt = end - start;
    if (cnt > (int)n - bl - 4)
        cnt = (int)n - bl - 4;
    if (cnt < 0)
        cnt = 0;
    memcpy(out + bl, text + start, (size_t)cnt);
    bl += cnt;
    if (end < le && bl + 3 < (int)n) {
        out[bl++] = '.';
        out[bl++] = '.';
        out[bl++] = '.';
    }
    out[bl] = '\0';
}

static int rd_list_screen(int s)
{
    return s == RDM_MAIN || s == RDM_GOTO || s == RDM_TOC || s == RDM_BOOKMARKS || s == RDM_NOTES ||
           s == RDM_DICT || s == RDM_HISTORY || s == RDM_VOCAB || s == RDM_XRAY || s == RDM_READSET ||
           s == RDM_TRANSLATE || s == RDM_LANGS || s == RDM_SYNC;
}

/* Keys while a reader menu screen is open. */
static void rd_menu_key(App *a, Key k)
{
    int s = a->rd_menu;
    if (s == RDM_DICT_WORD && k == KEY_MENU) {
        /* Menu in the word panel opens the Wikipedia summary of that word. */
        RdDict *cur = (a->rd_word_idx >= 0 && a->rd_word_idx < a->rd_dc_n) ? &a->rd_dc[a->rd_word_idx] : NULL;
        if (cur)
            rd_wiki_open(a, cur->word, cur->lang, RDM_DICT_WORD);
        return;
    }
    if (k == KEY_MENU) { /* Menu closes the whole reader menu */
        rd_screen_close(a);
        return;
    }
    if (s == RDM_WIKI) {
        if (k == KEY_BACK || k == KEY_SELECT)
            rd_screen_open(a, a->rd_wiki_back ? a->rd_wiki_back : RDM_DICT);
        return;
    }
    if (rd_list_screen(s)) {
        RdRow rows[RD_ROWS_MAX];
        int n = rd_rows_build(a, s, rows, RD_ROWS_MAX);
        if (n <= 0)
            return;
        if (a->rd_menu_sel < 0)
            a->rd_menu_sel = 0;
        if (a->rd_menu_sel >= n)
            a->rd_menu_sel = n - 1;
        move_sel(&a->rd_menu_sel, &a->rd_menu_scroll, n, RD_LIST_VIS, 0);
        if (k == KEY_UP) {
            move_sel(&a->rd_menu_sel, &a->rd_menu_scroll, n, RD_LIST_VIS, -1);
        } else if (k == KEY_DOWN) {
            move_sel(&a->rd_menu_sel, &a->rd_menu_scroll, n, RD_LIST_VIS, 1);
        } else if (s == RDM_READSET && (k == KEY_LEFT || k == KEY_RIGHT)) {
            rd_readset_step(a, a->rd_menu_sel, k == KEY_RIGHT ? 1 : -1);
        } else if (s == RDM_DICT_WORD && (k == KEY_LEFT || k == KEY_RIGHT)) {
            rd_screen_open(a, a->rd_menu_back ? a->rd_menu_back : RDM_DICT);
            if (a->rd_menu == RDM_DICT) {
                char wds[RD_PAGE_WORDS][32];
                int nw = rd_page_words(a, wds, RD_PAGE_WORDS);
                a->rd_menu_sel = 0;
                move_sel(&a->rd_menu_sel, &a->rd_menu_scroll, 3 + nw, RD_LIST_VIS, 0);
            }
        } else if (k == KEY_SELECT) {
            if (s == RDM_READSET)
                rd_readset_step(a, a->rd_menu_sel, 1);
            else
                rd_rows_select(a, s, a->rd_menu_sel);
        } else if (k == KEY_BACK) {
            if (s == RDM_MAIN)
                rd_screen_close(a);
            else
                rd_screen_open(a, RDM_MAIN);
        }
        return;
    }
    switch (s) {
    case RDM_SEARCH: {
        RdHit hits[RD_SEARCH_MAX];
        int nh = rd_search_scan(a, hits, RD_SEARCH_MAX);
        int total = 1 + nh;
        if (a->rd_menu_sel < 0)
            a->rd_menu_sel = 0;
        if (a->rd_menu_sel >= total)
            a->rd_menu_sel = total - 1;
        move_sel(&a->rd_menu_sel, &a->rd_menu_scroll, total, RD_LIST_VIS, 0);
        if (k == KEY_UP) {
            move_sel(&a->rd_menu_sel, &a->rd_menu_scroll, total, RD_LIST_VIS, -1);
        } else if (k == KEY_DOWN) {
            move_sel(&a->rd_menu_sel, &a->rd_menu_scroll, total, RD_LIST_VIS, 1);
        } else if (k == KEY_SELECT) {
            if (a->rd_menu_sel == 0) {
                kbd_open(a, 3); /* change the search query */
            } else {
                int hi = a->rd_menu_sel - 1;
                if (hi >= 0 && hi < nh) {
                    a->rd_chapter = hits[hi].ch;
                    a->rd_page = 0;
                    a->rd_jump_off = hits[hi].off;
                    rd_sync_chapter(a);
                    a->rd_menu = RDM_CLOSED;
                    a->rd_menu_sel = 0;
                    a->rd_menu_scroll = 0;
                    queue_action(a, "refresh:partial");
                    if (SV(a, CAT_EINK, E_GHOST))
                        rd_full_refresh(a);
                }
            }
        } else if (k == KEY_BACK) {
            rd_screen_open(a, RDM_MAIN);
        }
        break;
    }
    case RDM_DICT_WORD: {
        if (k == KEY_UP || k == KEY_DOWN) {
            char words[RD_PAGE_WORDS][32];
            int nw = rd_page_words(a, words, RD_PAGE_WORDS);
            RdDict *cur = (a->rd_word_idx >= 0 && a->rd_word_idx < a->rd_dc_n) ? &a->rd_dc[a->rd_word_idx] : NULL;
            int pos = -1;
            for (int i = 0; i < nw && cur; i++)
                if (!strcmp(words[i], cur->word)) {
                    pos = i;
                    break;
                }
            if (nw > 0) {
                if (pos < 0)
                    pos = 0;
                else
                    pos = (pos + (k == KEY_DOWN ? 1 : -1) + nw) % nw;
                a->rd_menu_back = RDM_DICT;
                rd_dict_open(a, words[pos], RD_LANGS[rd_text_lang(a)].code);
            }
        } else if (k == KEY_SELECT) {
            RdDict *d = (a->rd_word_idx >= 0 && a->rd_word_idx < a->rd_dc_n) ? &a->rd_dc[a->rd_word_idx] : NULL;
            if (SV(a, CAT_DICT, D_VOCAB) && d && (d->state == 1 || d->wiki_state == 1)) {
                int added = rd_vocab_toggle(a, d->word, d->lang);
                rd_store_save(a);
                if (added) {
                    queue_action(a, "vocab:save");
                    toast(a, T(a, "Mot sauvegardé"));
                } else {
                    queue_action(a, "vocab:remove");
                    toast(a, T(a, "Mot retiré"));
                }
            } else {
                rd_screen_open(a, a->rd_menu_back);
            }
        } else if (k == KEY_BACK) {
            int back = a->rd_menu_back;
            rd_screen_open(a, back);
            if (back == RDM_DICT) {
                char words[RD_PAGE_WORDS][32];
                int nw = rd_page_words(a, words, RD_PAGE_WORDS);
                int n = 3 + nw + (SV(a, CAT_DICT, D_HISTORY) ? 1 : 0) + (SV(a, CAT_DICT, D_VOCAB) ? 1 : 0);
                a->rd_menu_sel = 0;
                move_sel(&a->rd_menu_sel, &a->rd_menu_scroll, n, RD_LIST_VIS, 0);
            }
        }
        break;
    }
    case RDM_PROGRESS:
    case RDM_HELP:
        if (k == KEY_BACK || k == KEY_SELECT)
            rd_screen_open(a, RDM_MAIN);
        break;
    default:
        rd_screen_close(a);
        break;
    }
}

/* Keys while a word of the page is highlighted: arrows move the highlight to a
 * neighbour word, Select opens the dictionary on it, Back cancels. */
static void rd_pick_key(App *a, Key k)
{
    int n = a->rd_pw_n;
    if (a->rd_pick_idx < 0)
        a->rd_pick_idx = 0;
    if (a->rd_pick_idx >= n)
        a->rd_pick_idx = n > 0 ? n - 1 : 0;
    if (k == KEY_BACK || k == KEY_KEYBOARD || k == KEY_KEYBOARD_HOLD) {
        a->rd_pick = 0;
        return;
    }
    if (k == KEY_MENU) {
        a->rd_pick = 0;
        a->rd_menu = RDM_MAIN;
        a->rd_menu_sel = 0;
        a->rd_menu_scroll = 0;
        return;
    }
    if (k == KEY_PAGE_NEXT || k == KEY_PAGE_PREV) {
        a->rd_pick = 0;
        int dir = 1;
        if (SV(a, CAT_READING, R_DIR) == 1)
            dir = -dir;
        if (SV(a, CAT_READING, R_HAND) == 1)
            dir = -dir;
        rd_turn(a, k == KEY_PAGE_NEXT ? dir : -dir);
        a->rd_pick = 1;
        a->rd_pick_idx = 0;
        return;
    }
    if (n <= 0)
        return;
    const RdPickWord *cur = &a->rd_pw[a->rd_pick_idx];
    int best = -1;
    if (k == KEY_SELECT) {
        char w[32];
        snprintf(w, sizeof(w), "%s", cur->norm);
        a->rd_pick = 0;
        if (w[0]) {
            a->rd_menu_back = RDM_DICT;
            rd_dict_open(a, w, RD_LANGS[rd_text_lang(a)].code);
            rd_screen_open(a, RDM_DICT_WORD);
        }
        return;
    }
    if (k == KEY_LEFT || k == KEY_RIGHT) {
        /* Neighbour word on the same line. */
        for (int i = 0; i < n; i++) {
            const RdPickWord *w = &a->rd_pw[i];
            if (w->row != cur->row)
                continue;
            if (k == KEY_RIGHT && w->x >= cur->x + cur->w) {
                if (best < 0 || w->x < a->rd_pw[best].x)
                    best = i;
            } else if (k == KEY_LEFT && w->x + w->w <= cur->x) {
                if (best < 0 || w->x > a->rd_pw[best].x)
                    best = i;
            }
        }
    } else if (k == KEY_UP || k == KEY_DOWN) {
        /* Nearest line in that direction, then the word nearest to the cursor centre. */
        int dr = k == KEY_DOWN ? 1 : -1;
        int cx = cur->x + cur->w / 2;
        int best_score = 1 << 30;
        for (int i = 0; i < n; i++) {
            const RdPickWord *w = &a->rd_pw[i];
            int rd = dr > 0 ? w->row - cur->row : cur->row - w->row;
            if (rd <= 0)
                continue;
            int dx = abs((w->x + w->w / 2) - cx);
            int score = rd * 2000 + dx;
            if (score < best_score) {
                best_score = score;
                best = i;
            }
        }
    }
    if (best >= 0)
        a->rd_pick_idx = best;
}

static void draw_reader_rows(App *a, Gfx *g, const char *title, const char *sub, const char *hint, RdRow *rows, int n)
{
    const Theme *t = theme(a);
    gfx_fill(g, 0, RD_TOPBAR_H, SCREEN_W, SCREEN_H - RD_TOPBAR_H, t->bg);
    gfx_text_ellipsis(g, F_BOLD, 26, 24, 74, 552, t->ink, title);
    if (sub && sub[0])
        gfx_text_ellipsis(g, F_REG, 15, 24, 98, 552, t->sub, sub);
    gfx_fill(g, 0, 108, SCREEN_W, 1, t->head_line);
    int nrow = n > 0 ? n : 1;
    if (a->rd_menu_sel < 0)
        a->rd_menu_sel = 0;
    if (a->rd_menu_sel >= nrow)
        a->rd_menu_sel = nrow - 1;
    move_sel(&a->rd_menu_sel, &a->rd_menu_scroll, nrow, RD_LIST_VIS, 0);
    for (int r = 0; r < RD_LIST_VIS; r++) {
        int idx = a->rd_menu_scroll + r;
        if (idx >= nrow)
            break;
        int y = RD_LIST_TOP + r * RD_LIST_ROW;
        int sel = idx == a->rd_menu_sel;
        uint8_t bg = sel ? t->sel_bg : t->bg;
        uint8_t ink = sel ? t->sel_ink : t->ink;
        uint8_t subc = sel ? t->sel_sub : t->sub;
        gfx_fill(g, 0, y, SCREEN_W, RD_LIST_ROW, bg);
        int vw = 0;
        if (rows[idx].value[0]) {
            int vmax = 240;
            vw = gfx_text_w(g, F_REG, 15, rows[idx].value);
            if (vw > vmax)
                vw = vmax;
            gfx_text_ellipsis(g, F_REG, 15, 576 - vw, y + 34, vmax, subc, rows[idx].value);
            vw += 18;
        }
        int lmax = 576 - 24 - vw;
        if (lmax < 60)
            lmax = 60;
        gfx_text_ellipsis(g, sel ? F_BOLD : F_REG, 20, 24, y + 34, lmax, ink, rows[idx].label);
        if (!sel)
            gfx_fill(g, 0, y + RD_LIST_ROW - 1, SCREEN_W, 1, t->line);
    }
    draw_scrollbar(t, g, a->rd_menu_scroll, nrow, RD_LIST_VIS, RD_LIST_TOP, RD_LIST_TOP + RD_LIST_VIS * RD_LIST_ROW);
    if (hint && hint[0]) {
        int hw = gfx_text_w(g, F_REG, 14, hint);
        gfx_text(g, F_REG, 14, (SCREEN_W - hw) / 2, 784, t->muted, hint);
    }
}

static void draw_reader_search(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    gfx_fill(g, 0, RD_TOPBAR_H, SCREEN_W, SCREEN_H - RD_TOPBAR_H, t->bg);
    gfx_text(g, F_BOLD, 26, 24, 74, t->ink, T(a, "Recherche dans le livre"));
    char sub[160];
    snprintf(sub, sizeof(sub), "%s : %s", T(a, "Livre"), a->open_title);
    gfx_text_ellipsis(g, F_REG, 15, 24, 98, 552, t->sub, sub);
    gfx_fill(g, 0, 108, SCREEN_W, 1, t->head_line);
    RdHit hits[RD_SEARCH_MAX];
    int nh = rd_search_scan(a, hits, RD_SEARCH_MAX);
    int total = 1 + nh;
    if (a->rd_menu_sel < 0)
        a->rd_menu_sel = 0;
    if (a->rd_menu_sel >= total)
        a->rd_menu_sel = total - 1;
    move_sel(&a->rd_menu_sel, &a->rd_menu_scroll, total, RD_LIST_VIS, 0);
    for (int r = 0; r < RD_LIST_VIS; r++) {
        int idx = a->rd_menu_scroll + r;
        if (idx >= total)
            break;
        int y = RD_LIST_TOP + r * RD_LIST_ROW;
        int sel = idx == a->rd_menu_sel;
        uint8_t bg = sel ? t->sel_bg : t->bg;
        uint8_t ink = sel ? t->sel_ink : t->ink;
        uint8_t subc = sel ? t->sel_sub : t->sub;
        gfx_fill(g, 0, y, SCREEN_W, RD_LIST_ROW, bg);
        if (idx == 0) {
            char q[96];
            if (a->rd_search[0])
                snprintf(q, sizeof(q), "%s : %s", T(a, "Rechercher"), a->rd_search);
            else
                snprintf(q, sizeof(q), "%s…", T(a, "Rechercher"));
            gfx_text_ellipsis(g, sel ? F_BOLD : F_REG, 20, 24, y + 34, 470, ink, q);
            gfx_text(g, F_REG, 14, 576 - gfx_text_w(g, F_REG, 14, T(a, "Select")), y + 34, subc, T(a, "Select"));
        } else {
            int hi = idx - 1;
            char snip[96], chlbl[32];
            rd_search_snippet(a, hits[hi].ch, hits[hi].off, snip, sizeof(snip));
            snprintf(chlbl, sizeof(chlbl), "%s %d", T(a, "Chapitre"), hits[hi].ch + 1);
            int cw = gfx_text_w(g, F_REG, 14, chlbl);
            gfx_text(g, F_REG, 14, 576 - cw, y + 34, subc, chlbl);
            gfx_text_ellipsis(g, sel ? F_BOLD : F_REG, 17, 24, y + 34, 576 - 24 - cw - 12, ink, snip);
        }
        if (!sel)
            gfx_fill(g, 0, y + RD_LIST_ROW - 1, SCREEN_W, 1, t->line);
    }
    if (a->rd_search[0] && nh == 0)
        gfx_text(g, F_REG, 17, 24, RD_LIST_TOP + RD_LIST_ROW + 30, t->sub, T(a, "Aucun résultat"));
    draw_scrollbar(t, g, a->rd_menu_scroll, total, RD_LIST_VIS, RD_LIST_TOP, RD_LIST_TOP + RD_LIST_VIS * RD_LIST_ROW);
    const char *hint = T(a, "Select : modifier · Retour : fermer");
    int hw = gfx_text_w(g, F_REG, 14, hint);
    gfx_text(g, F_REG, 14, (SCREEN_W - hw) / 2, 784, t->muted, hint);
}

/* Draws text whose '\n' separated paragraphs are each wrapped, up to max_lines. */
static int draw_wrap_lines(Gfx *g, int px, int x, int y, int maxw, int line_h, int max_lines, uint8_t color,
                           const char *text)
{
    int used = 0;
    const char *p = text;
    while (*p && used < max_lines) {
        const char *e = strchr(p, '\n');
        char para[900];
        int pl = e ? (int)(e - p) : (int)strlen(p);
        if (pl > (int)sizeof(para) - 1)
            pl = (int)sizeof(para) - 1;
        memcpy(para, p, (size_t)pl);
        para[pl] = '\0';
        if (pl > 0)
            used += draw_wrap(g, F_REG, px, x, y + used * line_h, maxw, line_h, max_lines - used, color, para);
        p = e ? e + 1 : p + pl;
    }
    return used;
}

/* Wikipedia summary panel (RDM_WIKI): title, description and extract of the word. */
static void draw_reader_wiki(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    gfx_fill(g, 0, RD_TOPBAR_H, SCREEN_W, SCREEN_H - RD_TOPBAR_H, t->bg);
    gfx_text(g, F_BOLD, 26, 24, 74, t->ink, "Wikipédia");
    const RdDict *d = (a->rd_word_idx >= 0 && a->rd_word_idx < a->rd_dc_n) ? &a->rd_dc[a->rd_word_idx] : NULL;
    char sub[160];
    if (d)
        snprintf(sub, sizeof(sub), "%s · %s", d->word, rd_lang_label(d->lang));
    else
        sub[0] = '\0';
    gfx_text_ellipsis(g, F_REG, 15, 24, 98, 552, t->sub, sub);
    gfx_fill(g, 0, 108, SCREEN_W, 1, t->head_line);
    if (!d) {
        gfx_text(g, F_REG, 19, 24, 200, t->sub, T(a, "Aucune page Wikipédia"));
    } else if (d->wiki_state == 1) {
        gfx_text_ellipsis(g, F_BOLD, 32, 24, 164, 552, t->ink, d->wtitle[0] ? d->wtitle : d->word);
        int y = 196;
        if (d->wdesc[0]) {
            int used = draw_wrap(g, F_REG, 17, 24, y + 4, 552, 23, 2, t->sub, d->wdesc);
            y += 14 + used * 23;
        }
        gfx_fill(g, 24, y + 4, 552, 1, t->line);
        y += 26;
        if (d->wext[0])
            draw_wrap_lines(g, 19, 24, y, 552, 27, 17, t->ink, d->wext);
        else
            gfx_text(g, F_REG, 18, 24, y, t->sub, T(a, "Aucune page Wikipédia"));
    } else {
        gfx_text_ellipsis(g, F_BOLD, 32, 24, 164, 552, t->ink, d->word);
        const char *msg = d->wiki_state == 3 ? T(a, "Connexion impossible") : T(a, "Aucune page Wikipédia");
        gfx_text_ellipsis(g, F_REG, 19, 24, 220, 552, t->sub, msg);
    }
    const char *hint = T(a, "Select : retour · Menu : fermer");
    int hw = gfx_text_w(g, F_REG, 14, hint);
    gfx_text(g, F_REG, 14, (SCREEN_W - hw) / 2, 784, t->muted, hint);
}

static void draw_reader_word(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    gfx_fill(g, 0, RD_TOPBAR_H, SCREEN_W, SCREEN_H - RD_TOPBAR_H, t->bg);
    gfx_text(g, F_BOLD, 26, 24, 74, t->ink, T(a, "Dictionnaire"));
    int main = SV(a, CAT_DICT, D_MAIN) % RD_LANG_COUNT;
    const char *main_code = RD_LANGS[main].code;
    int idx = a->rd_word_idx;
    const RdDict *d = (idx >= 0 && idx < a->rd_dc_n) ? &a->rd_dc[idx] : NULL;
    char sub[160];
    if (d)
        snprintf(sub, sizeof(sub), "%s · %s", rd_lang_label(main_code), rd_lang_label(d->lang));
    else
        snprintf(sub, sizeof(sub), "%s", rd_lang_label(main_code));
    gfx_text_ellipsis(g, F_REG, 15, 24, 98, 552, t->sub, sub);
    gfx_fill(g, 0, 108, SCREEN_W, 1, t->head_line);
    if (!d) {
        gfx_text(g, F_REG, 19, 24, 200, t->sub, T(a, "Aucun mot"));
    } else if (d->state == 3) {
        gfx_text_ellipsis(g, F_BOLD, 32, 24, 164, 552, t->ink, d->word);
        gfx_text_ellipsis(g, F_REG, 19, 24, 220, 552, t->sub,
                          T(a, a->rd_net_msg[0] ? a->rd_net_msg : "Hors ligne : activez le Wi-Fi"));
    } else if (d->state == 2) {
        gfx_text_ellipsis(g, F_BOLD, 32, 24, 164, 552, t->ink, d->word);
        if (d->wiki_state == 1) {
            /* Not in the dictionary: the Wikipedia summary is shown inline. */
            gfx_text_ellipsis(g, F_REG, 16, 24, 192, 552, t->sub,
                              T(a, "Mot absent du dictionnaire · Wikipédia"));
            gfx_fill(g, 24, 204, 552, 1, t->line);
            int y = 236;
            if (d->wtitle[0] && strcasecmp(d->wtitle, d->word) != 0) {
                gfx_text_ellipsis(g, F_BOLD, 22, 24, y, 552, t->ink, d->wtitle);
                y += 28;
            }
            if (d->wdesc[0]) {
                int used = draw_wrap(g, F_REG, 17, 24, y, 552, 23, 2, t->sub, d->wdesc);
                y += used * 23 + 6;
            }
            if (d->wext[0])
                draw_wrap_lines(g, 19, 24, y + 12, 552, 26, 13, t->ink, d->wext);
            else
                gfx_text(g, F_REG, 18, 24, y + 14, t->sub, T(a, "Aucune page Wikipédia"));
        } else if (d->wiki_state == 3) {
            gfx_text_ellipsis(g, F_REG, 19, 24, 220, 552, t->sub, T(a, "Mot introuvable · Wikipédia hors ligne"));
        } else {
            gfx_text_ellipsis(g, F_REG, 19, 24, 220, 552, t->sub, T(a, "Mot introuvable"));
            gfx_text_ellipsis(g, F_REG, 16, 24, 254, 552, t->sub, T(a, "Menu : chercher sur Wikipédia"));
        }
    } else {
        /* Headword, pronunciation and part of speech from the online dictionary. */
        gfx_text_ellipsis(g, F_BOLD, 34, 24, 164, 552, t->ink, d->word);
        char meta[160] = "";
        if (d->phon[0])
            snprintf(meta, sizeof(meta), "%s", d->phon);
        if (d->pos[0]) {
            size_t ml = strlen(meta);
            snprintf(meta + ml, sizeof(meta) - ml, "%s%s", ml ? " · " : "", d->pos);
        }
        if (meta[0])
            gfx_text_ellipsis(g, F_REG, 16, 24, 190, 552, t->sub, meta);
        gfx_fill(g, 24, 202, 552, 1, t->line);
        int y = 232;
        /* Definition in the main dictionary language (translated when needed). */
        const char *def = d->tr_lang[0] ? d->tr : d->def;
        const char *dlbl = rd_lang_label(d->tr_lang[0] ? d->tr_lang : "en");
        if (def[0]) {
            gfx_text(g, F_BOLD, 14, 24, y, t->sub, dlbl);
            int used = draw_wrap_lines(g, 19, 24, y + 26, 552, 25, 6, t->ink, def);
            y += 34 + used * 25 + 8;
        }
        /* Example sentence given by the dictionary. */
        if (d->example[0] && y < 500) {
            gfx_text(g, F_BOLD, 14, 24, y, t->sub, T(a, "Exemple"));
            int used = draw_wrap(g, F_REG, 16, 24, y + 22, 552, 21, 2, t->sub, d->example);
            y += 28 + used * 21 + 8;
        }
        /* Secondary dictionary language. */
        int sec = SV(a, CAT_DICT, D_SECOND);
        if (sec > 0 && d->tr2_lang[0] && y < 560) {
            gfx_text(g, F_BOLD, 14, 24, y, t->sub, rd_lang_label(d->tr2_lang));
            int used = draw_wrap_lines(g, 17, 24, y + 23, 552, 22, 3, t->ink, d->tr2);
            y += 30 + used * 22 + 8;
        }
        /* Translation of the headword (Traduction setting). */
        if (SV(a, CAT_DICT, D_TRANSLATE) && y < 620) {
            char buf[200];
            if (d->wtr_lang[0])
                snprintf(buf, sizeof(buf), "%s (%s) : %s", T(a, "Traduction"), rd_lang_label(d->wtr_lang), d->wtr);
            else
                snprintf(buf, sizeof(buf), "%s : %s", T(a, "Traduction"), T(a, "Connexion impossible"));
            gfx_text_ellipsis(g, F_REG, 17, 24, y, 552, t->ink, buf);
        }
    }
    if (SV(a, CAT_DICT, D_HISTORY) && a->rd_last_word[0]) {
        char buf[96];
        snprintf(buf, sizeof(buf), "%s : %s", T(a, "Dernière recherche"), a->rd_last_word);
        gfx_text_ellipsis(g, F_REG, 15, 24, 700, 552, t->sub, buf);
    }
    if (SV(a, CAT_DICT, D_VOCAB)) {
        int saved = d && rd_vocab_find(a, d->word, d->lang) >= 0;
        char buf[220];
        snprintf(buf, sizeof(buf), "%s : %d · %s", T(a, "Vocabulaire sauvegardé"), a->rd_vocab_n,
                 T(a, saved ? "Select : retirer du vocabulaire" : "Select : ajouter au vocabulaire"));
        gfx_text_ellipsis(g, F_REG, 15, 24, 724, 552, t->sub, buf);
    }
    const char *hint = T(a, "Haut/Bas : changer de mot · Menu : Wikipédia · Retour : fermer");
    int hw = gfx_text_w(g, F_REG, 14, hint);
    if (hw > SCREEN_W - 16)
        gfx_text_ellipsis(g, F_REG, 14, 8, 784, SCREEN_W - 16, t->muted, hint);
    else
        gfx_text(g, F_REG, 14, (SCREEN_W - hw) / 2, 784, t->muted, hint);
}


static void draw_reader_progress(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int pages = a->rd_total_pages > 0 ? a->rd_total_pages : 1;
    int nch = rd_nch(a);
    if (nch > RD_MAX_CHAPTERS)
        nch = RD_MAX_CHAPTERS;
    if (nch < 1)
        nch = 1;
    int total_pages = a->rd_pag_total > 0 ? a->rd_pag_total : pages;
    int gpage = a->rd_pag_before[a->rd_chapter] + a->rd_page + 1;
    if (gpage > total_pages)
        gpage = total_pages;
    if (gpage < 1)
        gpage = 1;
    int pct = total_pages > 0 ? gpage * 100 / total_pages : 0;
    if (pct > 100)
        pct = 100;
    gfx_fill(g, 0, RD_TOPBAR_H, SCREEN_W, SCREEN_H - RD_TOPBAR_H, t->bg);
    gfx_text(g, F_BOLD, 26, 24, 74, t->ink, T(a, "Progression de lecture"));
    char sub[200];
    snprintf(sub, sizeof(sub), "%s · %s", a->open_title, a->open_chapter);
    gfx_text_ellipsis(g, F_REG, 15, 24, 98, 552, t->sub, sub);
    gfx_fill(g, 0, 108, SCREEN_W, 1, t->head_line);
    char big[16];
    snprintf(big, sizeof(big), "%d %%", pct);
    gfx_text(g, F_BOLD, 54, 24, 190, t->ink, big);
    int bx = 24, bw = 552, bh = 10, by = 222;
    gfx_fill(g, bx, by, bw, bh, t->bg);
    gfx_frame(g, bx, by, bw, bh, 1, t->ink);
    int fw = (bw - 2) * pct / 100;
    if (fw > 0)
        gfx_fill(g, bx + 1, by + 1, fw, bh - 2, t->ink);
    int fill_end = bx + 1 + fw;
    for (int c = 1; c < nch; c++) {
        int cp = total_pages > 0 ? a->rd_pag_before[c] * 100 / total_pages : 0;
        int dx = bx + 1 + (bw - 2) * cp / 100;
        int read = a->rd_pag_before[c] < gpage;
        if (read && dx > fill_end - 4)
            dx = fill_end - 4;
        if (!read && dx < fill_end + 4)
            dx = fill_end + 4;
        if (dx > bx + bw - 4)
            dx = bx + bw - 4;
        fill_circle(g, dx, by + bh / 2, 2, read ? t->bg : t->ink);
    }
    int spg = a->rd_sess_pg;
    if (spg > pages - 1)
        spg = pages - 1;
    if (spg < 0)
        spg = 0;
    int sch = a->rd_sess_ch;
    if (sch < 0 || sch >= nch)
        sch = 0;
    int apct = total_pages > 0 ? (a->rd_pag_before[sch] + spg + 1) * 100 / total_pages : 0;
    if (apct > pct)
        apct = pct;
    int ax = bx + 1 + (bw - 2) * apct / 100;
    if (ax < bx + 6)
        ax = bx + 6;
    if (ax > bx + bw - 7)
        ax = bx + bw - 7;
    draw_tri_down(g, ax, by - 3, 5, 6, t->ink);
    int y = 300;
    char line[200];
    int left_book = total_pages - gpage;
    if (left_book < 0)
        left_book = 0;
    int left_ch = pages - a->rd_page - 1;
    if (left_ch < 0)
        left_ch = 0;
    char tb[24], tc[24], el[24];
    int secp = rd_sec_per_page(a);
    fmt_duration(a, (left_book * secp + 59) / 60, tb, sizeof(tb));
    fmt_duration(a, (left_ch * secp + 59) / 60, tc, sizeof(tc));
    int spent = (a->rd_book_idx >= 0 && a->rd_book_idx < MAX_BOOKS) ? a->bk_minutes[a->rd_book_idx] : 0;
    fmt_duration(a, spent, el, sizeof(el));
    snprintf(line, sizeof(line), "%s : %d / %d", T(a, "Chapitre"), a->rd_chapter + 1, nch);
    gfx_text(g, F_REG, 18, 24, y, t->ink, line);
    y += 40;
    snprintf(line, sizeof(line), "%s : %d / %d", T(a, "Page"), gpage, total_pages);
    gfx_text(g, F_REG, 18, 24, y, t->ink, line);
    y += 40;
    snprintf(line, sizeof(line), "%s : %d %%", T(a, "Progression"), pct);
    gfx_text(g, F_REG, 18, 24, y, t->ink, line);
    y += 40;
    snprintf(line, sizeof(line), "%s : %s", T(a, "Temps restant dans le livre"), tb);
    gfx_text_ellipsis(g, F_REG, 18, 24, y, 552, t->ink, line);
    y += 40;
    snprintf(line, sizeof(line), "%s : %s", T(a, "Temps restant dans le chapitre"), tc);
    gfx_text_ellipsis(g, F_REG, 18, 24, y, 552, t->ink, line);
    y += 40;
    snprintf(line, sizeof(line), "%s : %s", T(a, "Temps de lecture"), el);
    gfx_text_ellipsis(g, F_REG, 18, 24, y, 552, t->sub, line);
    const char *hint = T(a, "Retour : fermer");
    int hw = gfx_text_w(g, F_REG, 14, hint);
    gfx_text(g, F_REG, 14, (SCREEN_W - hw) / 2, 784, t->muted, hint);
}

static void draw_reader_help(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    gfx_fill(g, 0, RD_TOPBAR_H, SCREEN_W, SCREEN_H - RD_TOPBAR_H, t->bg);
    gfx_text(g, F_BOLD, 26, 24, 74, t->ink, T(a, "Aide"));
    gfx_text_ellipsis(g, F_REG, 15, 24, 98, 552, t->sub, a->open_title);
    gfx_fill(g, 0, 108, SCREEN_W, 1, t->head_line);
    static const char *lines[] = {
        "1 / 2 : page précédente ou suivante",
        "Haut / Bas : chapitre précédent ou suivant",
        "Menu : ouvrir ou fermer ce menu",
        "Select : valider",
        "Select : choisir un mot sur la page",
        "Retour : fermer le menu ou le livre",
        "R : Accueil",
        "S : veille",
        "E : clavier",
    };
    int y = 164;
    for (int i = 0; i < (int)(sizeof(lines) / sizeof(lines[0])); i++) {
        gfx_fill(g, 28, y - 7, 4, 4, t->sub);
        gfx_text_ellipsis(g, F_REG, 19, 46, y, 530, t->ink, T(a, lines[i]));
        y += 54;
    }
    const char *hint = T(a, "Retour : fermer");
    int hw = gfx_text_w(g, F_REG, 14, hint);
    gfx_text(g, F_REG, 14, (SCREEN_W - hw) / 2, 784, t->muted, hint);
}

static void draw_reader_overlay(App *a, Gfx *g)
{
    int s = a->rd_menu;
    if (rd_list_screen(s)) {
        RdRow rows[RD_ROWS_MAX];
        int n = rd_rows_build(a, s, rows, RD_ROWS_MAX);
        const char *title = "", *sub = "";
        char subbuf[200];
        const char *hint = T(a, "Haut/Bas : choisir · Select : ouvrir · Retour : fermer");
        switch (s) {
        case RDM_MAIN:
            title = T(a, "Menu");
            snprintf(subbuf, sizeof(subbuf), "%s · %s", a->open_title, a->open_chapter);
            sub = subbuf;
            break;
        case RDM_GOTO: title = T(a, "Aller à…"); sub = a->open_chapter; break;
        case RDM_TOC: title = T(a, "Table des matières"); sub = a->open_title; break;
        case RDM_BOOKMARKS: title = T(a, "Signets"); break;
        case RDM_NOTES: title = T(a, "Notes et surlignages"); break;
        case RDM_DICT:
            title = T(a, "Dictionnaire");
            sub = rd_lang_label(RD_LANGS[SV(a, CAT_DICT, D_MAIN) % RD_LANG_COUNT].code);
            hint = T(a, "Select : ouvrir · Retour : fermer");
            break;
        case RDM_HISTORY: title = T(a, "Historique des recherches"); break;
        case RDM_VOCAB: title = T(a, "Vocabulaire"); sub = T(a, "Vocabulaire sauvegardé"); break;
        case RDM_XRAY:
            title = "X-Ray";
            sub = T(a, "Termes marquants du livre");
            if (a->rd_menu_sel >= 0 && a->rd_menu_sel < a->rd_xr_n) {
                snprintf(subbuf, sizeof(subbuf), "%s · x%d · %s %d", T(a, a->rd_xr[a->rd_menu_sel].kind),
                         a->rd_xr[a->rd_menu_sel].count, T(a, "Chapitre"), a->rd_xr[a->rd_menu_sel].chapter + 1);
                sub = subbuf;
            }
            break;
        case RDM_READSET:
            title = T(a, "Paramètres de lecture");
            hint = T(a, "Gauche/Droite : modifier · Retour : fermer");
            break;
        case RDM_TRANSLATE: {
            title = T(a, "Traduction");
            const char *st;
            if (!SV(a, CAT_DICT, D_TRANSLATE))
                st = T(a, "Activez la traduction pour lire le livre dans une autre langue");
            else if (a->rd_xlate_err && a->rd_net_msg[0])
                st = T(a, a->rd_net_msg);
            else {
                const RdXlate *x = rd_xl_find(a, rd_xl_kind(a), a->rd_chapter, a->rd_xlate_lang);
                if (x) {
                    snprintf(subbuf, sizeof(subbuf), "%s : %s", T(a, "Traduit par"),
                             x->provider == 2 ? "MyMemory" : "Google");
                    st = subbuf;
                } else if (a->rd_xlate_lang == rd_base_lang(a))
                    st = T(a, "Le livre est déjà dans cette langue");
                else
                    st = T(a, "Hors ligne : activez le Wi-Fi");
            }
            sub = st;
            hint = T(a, "Select : modifier · Retour : fermer");
            break;
        }
        case RDM_LANGS:
            title = T(a, "Langue cible");
            hint = T(a, "Select : modifier · Retour : fermer");
            break;
        case RDM_SYNC: title = T(a, "Partager et synchroniser"); break;
        default: break;
        }
        draw_reader_rows(a, g, title, sub, hint, rows, n);
        return;
    }
    switch (s) {
    case RDM_SEARCH: draw_reader_search(a, g); break;
    case RDM_DICT_WORD: draw_reader_word(a, g); break;
    case RDM_WIKI: draw_reader_wiki(a, g); break;
    case RDM_PROGRESS: draw_reader_progress(a, g); break;
    case RDM_HELP: draw_reader_help(a, g); break;
    default: break;
    }
}


static void draw_reader(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    AppModel *m = &a->m;

    int style = rd_style_of(a);
    int px = rd_size_px(a);
    int ls = rd_letter_space(a);
    int ws = rd_word_space(a);
    int lh = rd_line_h(a, px);
    int mh = rd_margin_h(a);
    int mv = rd_margin_v(a);
    int landscape = SV(a, CAT_READING, R_ROTATION) == 1;
    int cols = SV(a, CAT_READING, R_PAGES) == 1 ? 2 : 1;
    uint8_t color = rd_text_color(a);

    gfx_fill(g, 0, RD_TOPBAR_H, SCREEN_W, SCREEN_H - RD_TOPBAR_H, t->bg);

    /* The footer always keeps its 44 px; Word Wise adds a gloss strip above it. */
    int footer_h = 44;
    int rd_y = RD_TOPBAR_H + 4; /* top of the reader area, below the compact bar */
    int ww_h = a->rd_wordwise ? 64 : 0;
    int top = rd_y + mv;
    int bottom = 800 - footer_h - mv - ww_h;
    int x0 = mh;
    int content_w = SCREEN_W - 2 * mh;
    if (landscape) {
        /* Landscape rotation: a wide, short text band in the middle of the screen. */
        x0 = 20;
        content_w = SCREEN_W - 40;
        top = 250;
        bottom = 550 - ww_h;
    }
    int gutter = 28;
    int col_w = (content_w - (cols - 1) * gutter) / cols;
    if (col_w < 80)
        col_w = 80;
    static RdLine lines[RD_MAXLINES];
    static RdLine scratch[RD_MAXLINES]; /* pagination pass of the other chapters */
    int lines_per_col = (bottom - top) / lh;
    if (lines_per_col < 1)
        lines_per_col = 1;
    int per_page = lines_per_col * cols;
    int indent_on = SV(a, CAT_TEXT, X_INDENT);
    int xl_on = rd_xlate_active(a) ? a->rd_xlate_lang + 1 : 0;
    unsigned sig = (unsigned)style | ((unsigned)px << 3) | ((unsigned)ls << 9) | ((unsigned)ws << 12) |
                   ((unsigned)indent_on << 15) | ((unsigned)per_page << 16) | ((unsigned)col_w << 24) |
                   ((unsigned)xl_on << 29) | ((unsigned)(cols == 2) << 31);
    int nch = rd_nch(a);
    if (nch > RD_MAX_CHAPTERS)
        nch = RD_MAX_CHAPTERS;
    if (nch < 1)
        nch = 1;
    int fresh = !a->rd_pag_valid || a->rd_pag_book != a->rd_book_idx || a->rd_pag_sig != sig ||
                a->rd_pag_lang != (xl_on ? a->rd_xlate_lang : -1);
    if (a->rd_chapter >= nch)
        a->rd_chapter = nch - 1;
    if (fresh) {
        /* Paginate every other chapter of the book once: real page counts and
         * chapter positions on the progress bar. */
        for (int c = 0; c < nch; c++) {
            if (c == a->rd_chapter)
                continue;
            int nl = rd_layout_text(rd_chapter_text(a, c), a, g, scratch, RD_MAXLINES, col_w, style, px, ls, ws,
                                    indent_on);
            int pg = (nl + per_page - 1) / per_page;
            if (pg < 1)
                pg = 1;
            a->rd_pag_pages[c] = pg;
        }
        a->rd_pag_book = a->rd_book_idx;
        a->rd_pag_sig = sig;
        a->rd_pag_lang = xl_on ? a->rd_xlate_lang : -1;
    }
    int nlines = rd_layout_text(rd_chapter_text(a, a->rd_chapter), a, g, lines, RD_MAXLINES, col_w, style, px, ls, ws,
                                indent_on);
    int pages = (nlines + per_page - 1) / per_page;
    if (pages < 1)
        pages = 1;
    if (fresh || a->rd_pag_pages[a->rd_chapter] != pages) {
        a->rd_pag_pages[a->rd_chapter] = pages;
        int total = 0;
        for (int c = 0; c < nch; c++) {
            int pg = a->rd_pag_pages[c] > 0 ? a->rd_pag_pages[c] : 1;
            a->rd_pag_before[c] = total;
            total += pg;
        }
        a->rd_pag_before[nch] = total;
        a->rd_pag_total = total;
        a->rd_pag_valid = 1;
    }
    a->rd_total_pages = pages;
    if (a->rd_jump_off >= 0) {
        /* Search result: reach the page that holds the matching byte offset. */
        int target = a->rd_jump_off;
        int li = 0;
        for (int i = 0; i < nlines; i++) {
            if (lines[i].off <= target)
                li = i;
            else
                break;
        }
        a->rd_page = li / per_page;
        a->rd_jump_off = -1;
    }
    if (a->rd_page > pages - 1)
        a->rd_page = pages - 1;
    if (a->rd_page < 0)
        a->rd_page = 0;

    /* Real position in the whole book: page number, percentage, per-book memory. */
    int total_pages = a->rd_pag_total > 0 ? a->rd_pag_total : pages;
    int gpage = a->rd_pag_before[a->rd_chapter] + a->rd_page + 1;
    if (gpage > total_pages)
        gpage = total_pages;
    if (gpage < 1)
        gpage = 1;
    int pct = total_pages > 0 ? gpage * 100 / total_pages : 0;
    if (pct > 100)
        pct = 100;
    int bi = a->rd_book_idx;
    int meta_changed = 0;
    if (bi >= 0 && bi < a->m.nbooks) {
        int old_pct = a->books[bi].progress;
        if (a->books[bi].progress != pct || a->books[bi].total_pages != total_pages)
            meta_changed = 1;
        a->rd_bk_ch[bi] = a->rd_chapter;
        a->rd_bk_pg[bi] = a->rd_page;
        a->rd_bk_pct[bi] = pct;
        a->books[bi].progress = pct;
        if (old_pct < 100 && pct >= 100)
            mstat_add_finished(a, bi);
        a->books[bi].total_pages = total_pages;
        if (a->rd_saved_book == bi && SV(a, CAT_READING, R_RESUME)) {
            a->rd_saved_ch = a->rd_chapter;
            a->rd_saved_pg = a->rd_page;
        }
    }
    a->rd_last_book = bi;
    if (meta_changed)
        rd_store_save(a); /* real page count and percentage are known now */
    /* Count the words of each page actually shown, once (the page restored on
     * opening was already counted when it was first read). */
    if (bi != a->rd_count_book || a->rd_chapter != a->rd_count_ch || a->rd_page != a->rd_count_pg) {
        int pg_start = a->rd_page * per_page;
        int end = pg_start + per_page;
        if (end > nlines)
            end = nlines;
        int words = 0;
        for (int i = pg_start; i < end; i++)
            words += rd_words_count(lines[i].text);
        a->rd_count_book = bi;
        a->rd_count_ch = a->rd_chapter;
        a->rd_count_pg = a->rd_page;
        a->stat_pages++;
        a->stat_words += words;
        mstat_add_pages(a, 1, words);
    }

    /* Highlighted page: vertical bar in the left margin. */
    if (rd_mark_find(a->rd_hl_ch, a->rd_hl_pg, a->rd_hl_n, a->rd_chapter, a->rd_page) >= 0) {
        int bx = mh - 16 > 4 ? mh - 16 : 4;
        gfx_fill(g, bx, rd_y + 4, 5, 800 - footer_h - 16 - (rd_y + 4), t->sub);
    }

    int start = a->rd_page * per_page;
    /* First lines of the page: kept for the real "Partager une citation" action. */
    a->rd_page_quote[0] = '\0';
    if (start < nlines) {
        size_t ql = (size_t)snprintf(a->rd_page_quote, sizeof(a->rd_page_quote), "%s", lines[start].text);
        if (start + 1 < nlines && ql + strlen(lines[start + 1].text) + 2 < sizeof(a->rd_page_quote)) {
            a->rd_page_quote[ql] = ' ';
            snprintf(a->rd_page_quote + ql + 1, sizeof(a->rd_page_quote) - ql - 1, "%s", lines[start + 1].text);
        }
    }
    a->rd_pw_n = 0;
    for (int c = 0; c < cols; c++) {
        int col_x = x0 + c * (col_w + gutter);
        for (int r = 0; r < lines_per_col; r++) {
            int li = start + c * lines_per_col + r;
            if (li >= nlines)
                break;
            RdLine *ln = &lines[li];
            int avail = col_w - (ln->indent ? 24 : 0);
            int lx = col_x + (ln->indent ? 24 : 0);
            int base = top + r * lh + px;
            if (a->kbd && base + 6 > 440)
                break; /* do not draw lines under the note keyboard */
            int align = SV(a, CAT_TEXT, X_ALIGN);
            int extra = 0;
            if (align == 1) {
                lx += (avail - ln->w) / 2;
            } else if (align == 2 && !ln->last) {
                int sp = rd_count_spaces(ln->text);
                if (sp > 0 && ln->w < avail)
                    extra = (avail - ln->w) / sp;
            }
            int just = align == 2 && !ln->last && extra > 0;
            int space_adv = gfx_text_w(g, style, px, " ") + ls + (just ? ws + extra : 0);
            /* Draw word by word: the word boxes give the target cursor its positions. */
            int pen = lx;
            const char *p = ln->text;
            while (*p) {
                const char *e = strchr(p, ' ');
                int wl = e ? (int)(e - p) : (int)strlen(p);
                if (wl > RD_LINE_LEN - 1)
                    wl = RD_LINE_LEN - 1;
                if (wl > 0) {
                    char b[RD_LINE_LEN];
                    memcpy(b, p, (size_t)wl);
                    b[wl] = '\0';
                    if (a->rd_pick && a->rd_pw_n < RD_PICK_MAX) {
                        char nw[32];
                        rd_word_norm(b, nw, sizeof(nw));
                        if (nw[0]) {
                            RdPickWord *pw = &a->rd_pw[a->rd_pw_n++];
                            snprintf(pw->norm, sizeof(pw->norm), "%s", nw);
                            pw->x = pen;
                            pw->w = rd_measure(g, style, px, b, ls);
                            pw->base = base;
                            pw->asc = (px * 3) / 4;
                            pw->desc = px / 4;
                            pw->col = c;
                            pw->row = li;
                        }
                    }
                    pen += rd_draw_run(g, style, px, color, pen, base, b, ls, 0);
                }
                p = e ? e + 1 : p + wl;
                if (e)
                    pen += space_adv;
            }
        }
    }

    /* Word targeting: frame and underline around the highlighted word. */
    if (a->rd_pick && !a->kbd) {
        if (a->rd_pw_n <= 0) {
            a->rd_pick_idx = 0;
        } else {
            if (a->rd_pick_idx < 0)
                a->rd_pick_idx = 0;
            if (a->rd_pick_idx >= a->rd_pw_n)
                a->rd_pick_idx = a->rd_pw_n - 1;
            const RdPickWord *pw = &a->rd_pw[a->rd_pick_idx];
            int bx = pw->x - 4, by = pw->base - pw->asc - 3, bw = pw->w + 8, bh = pw->asc + pw->desc + 6;
            gfx_frame(g, bx, by, bw, bh, 2, t->ink);
            gfx_fill(g, bx, by + bh + 2, bw, 3, t->ink);
        }
    }

    /* Page markers: bookmark and note. */
    if (rd_mark_find(a->rd_bm_ch, a->rd_bm_pg, a->rd_bm_n, a->rd_chapter, a->rd_page) >= 0) {
        int bx = SCREEN_W - mh + 2;
        if (bx > SCREEN_W - 14)
            bx = SCREEN_W - 14;
        gfx_fill(g, bx, rd_y + 2, 10, 16, t->ink);
        gfx_fill(g, bx + 3, rd_y + 14, 4, 4, t->bg);
    }
    if (rd_note_find(a, a->rd_chapter, a->rd_page) >= 0) {
        int bx = 8;
        gfx_frame(g, bx, rd_y + 22, 10, 12, 2, t->sub);
        gfx_fill(g, bx + 2, rd_y + 26, 6, 2, t->sub);
    }

    /* Word Wise: real definitions of two words of the chapter, fetched online. */
    if (a->rd_wordwise && !a->kbd) {
        int wy = 800 - footer_h - 64;
        gfx_fill(g, 24, wy, SCREEN_W - 48, 1, t->line);
        gfx_text(g, F_BOLD, 11, 24, wy + 16, t->muted, "Word Wise");
        const char *wmsg = NULL;
        if (a->rd_ww_n == 0)
            wmsg = T(a, a->rd_ww_err ? "Wi-Fi requis pour les définitions" : "Aucune définition disponible");
        if (wmsg) {
            gfx_text_ellipsis(g, F_REG, 13, 24, wy + 36, SCREEN_W - 48, t->sub, wmsg);
        } else {
            for (int i = 0; i < a->rd_ww_n && i < 2; i++) {
                char buf[220];
                snprintf(buf, sizeof(buf), "%s : %s", a->rd_ww_w[i], a->rd_ww_g[i]);
                gfx_text_ellipsis(g, F_REG, 13, 24, wy + 32 + i * 17, SCREEN_W - 48, t->ink, buf);
            }
        }
    }

    /* Footer: full-width progress bar near the bottom (white, thin black
     * outline, black read fill), chapter dots on it, session triangle above
     * it; page number left, time left middle, percentage right. */
    if (!a->kbd && !a->rd_pick) {
        /* pct is the real percentage of the whole book, computed above. */
        int fbase = 800 - 36;
        int bx = 6, bw = SCREEN_W - 12, bh = 8, by = 800 - 12 - bh;
        if (SV(a, CAT_READING, R_BAR)) {
            gfx_fill(g, bx, by, bw, bh, t->bg);
            gfx_frame(g, bx, by, bw, bh, 1, t->ink);
            int fw = (bw - 2) * pct / 100;
            if (fw > 0)
                gfx_fill(g, bx + 1, by + 1, fw, bh - 2, t->ink);
            /* Chapter starts: black dot in the unread part, white dot on the black fill;
             * the dot stays fully inside its part when it sits on the fill edge. */
            int fill_end = bx + 1 + fw;
            for (int c = 1; c < nch; c++) {
                /* Chapter starts at their real page position in the book. */
                int cp = total_pages > 0 ? a->rd_pag_before[c] * 100 / total_pages : 0;
                int dx = bx + 1 + (bw - 2) * cp / 100;
                int read = a->rd_pag_before[c] < gpage;
                if (read && dx > fill_end - 4)
                    dx = fill_end - 4;
                if (!read && dx < fill_end + 4)
                    dx = fill_end + 4;
                if (dx > bx + bw - 4)
                    dx = bx + bw - 4;
                fill_circle(g, dx, by + bh / 2, 2, read ? t->bg : t->ink);
            }
            /* Session marker: a small triangle above the bar at the page where the
             * session started (opening, sleep or leaving the book). It stays put
             * while reading; clamped to the current progress when going back. */
            int spg = a->rd_sess_pg;
            if (spg > pages - 1)
                spg = pages - 1;
            if (spg < 0)
                spg = 0;
            int sch = a->rd_sess_ch;
            if (sch < 0 || sch >= nch)
                sch = 0;
            int apct = total_pages > 0 ? (a->rd_pag_before[sch] + spg + 1) * 100 / total_pages : 0;
            if (apct > pct)
                apct = pct;
            if (apct < 0)
                apct = 0;
            int ax = bx + 1 + (bw - 2) * apct / 100;
            if (ax < bx + 6)
                ax = bx + 6;
            if (ax > bx + bw - 7)
                ax = bx + bw - 7;
            draw_tri_down(g, ax, by - 2, 5, 6, t->ink);
        }
        if (SV(a, CAT_READING, R_PAGENUM)) {
            char buf[48];
            snprintf(buf, sizeof(buf), "%s %d / %d", T(a, "Page"), gpage, total_pages);
            gfx_text(g, F_REG, 15, bx, fbase, t->sub, buf);
        }
        /* Middle: average time per page times the pages left (after the current
         * one). "Temps restant dans le livre" and "Temps restant dans le chapitre"
         * in Settings > Lecture choose what is shown; both off hides the line. */
        int show_ch = SV(a, CAT_READING, R_TIMECH);
        int show_bk = SV(a, CAT_READING, R_TIMEB);
        int left_book = total_pages - gpage;
        if (left_book < 0)
            left_book = 0;
        int left_ch = pages - a->rd_page - 1;
        if (left_ch < 0)
            left_ch = 0;
        if ((show_ch || show_bk) && total_pages > 0) {
            int secp = rd_sec_per_page(a);
            int book_min = (left_book * secp + 59) / 60;
            int ch_min = (left_ch * secp + 59) / 60;
            char tb[24], tc[24], pb[64], pc[64], buf[160];
            fmt_duration(a, book_min, tb, sizeof(tb));
            fmt_duration(a, ch_min, tc, sizeof(tc));
            snprintf(pb, sizeof(pb), T(a, "il reste %s"), tb);
            snprintf(pc, sizeof(pc), T(a, "il reste %s"), tc);
            if (show_ch && show_bk)
                snprintf(buf, sizeof(buf), "%s · %s · %s · %s", T(a, "Chapitre"), pc, T(a, "Livre"), pb);
            else if (show_ch)
                snprintf(buf, sizeof(buf), "%s · %s", T(a, "Chapitre"), pc);
            else
                snprintf(buf, sizeof(buf), "%s", pb);
            int maxw = 440;
            int w = gfx_text_w(g, F_REG, 15, buf);
            int tw = w < maxw ? w : maxw;
            gfx_text_ellipsis(g, F_REG, 15, (SCREEN_W - tw) / 2, fbase, maxw, t->sub, buf);
        }
        if (SV(a, CAT_READING, R_PCT)) {
            char buf[16];
            snprintf(buf, sizeof(buf), "%d %%", pct);
            int w = gfx_text_w(g, F_BOLD, 16, buf);
            gfx_text(g, F_BOLD, 16, bx + bw - w, fbase, t->ink, buf);
        }
    }

    /* While a word is targeted, the footer shows the picking help instead. */
    if (a->rd_pick && a->rd_menu == RDM_CLOSED && !a->kbd) {
        gfx_fill(g, 0, 800 - 44, SCREEN_W, 44, t->bar_bg);
        gfx_fill(g, 0, 800 - 44, SCREEN_W, 1, t->line);
        const char *ph = T(a, "Gauche/Droite/Haut/Bas : choisir un mot \xC2\xB7 Select : dictionnaire \xC2\xB7 Retour : annuler");
        int phw = gfx_text_w(g, F_REG, 14, ph);
        if (phw > SCREEN_W - 16)
            gfx_text_ellipsis(g, F_REG, 14, 8, 800 - 17, SCREEN_W - 16, t->ink, ph);
        else
            gfx_text(g, F_REG, 14, (SCREEN_W - phw) / 2, 800 - 17, t->ink, ph);
    }

    /* Overlays. */
    if (a->rd_menu != RDM_CLOSED)
        draw_reader_overlay(a, g);
    /* Busy box shown before a blocking online request (translation, dictionary). */
    if (a->rd_busy) {
        gfx_fill(g, 70, 360, 460, 76, t->bg);
        gfx_frame(g, 70, 360, 460, 76, 2, t->ink);
        int bw = gfx_text_w(g, F_BOLD, 19, a->rd_busy_msg);
        if (bw > 430)
            gfx_text_ellipsis(g, F_BOLD, 19, 94, 406, 412, t->ink, a->rd_busy_msg);
        else
            gfx_text(g, F_BOLD, 19, (SCREEN_W - bw) / 2, 406, t->ink, a->rd_busy_msg);
    }
    (void)m;
}

/* ==== New apps: shared text tools, web browser, dictionary, translator,
 * Wikipedia, wallpaper manager and games. ==== */

static int wrap_off[BR_LINE_MAX], wrap_len[BR_LINE_MAX];

/* Word-wraps text at font px so each line fits maxw pixels. Explicit newlines
 * and blank lines are kept. Fills offs/lens (byte offsets in text); returns the
 * line count (<= max_lines). */
static int text_wrap(Gfx *g, FontStyle style, int px, const char *text, int maxw, int max_lines,
                     int *offs, int *lens)
{
    int n = 0;
    const char *p = text ? text : "";
    int space_w = gfx_text_w(g, style, px, " ");
    while (*p && n < max_lines) {
        const char *nl = strchr(p, '\n');
        const char *end = nl ? nl : p + strlen(p);
        if (end == p) {
            offs[n] = (int)(p - text);
            lens[n] = 0;
            n++;
            p = nl ? nl + 1 : end;
            continue;
        }
        const char *s = p;
        while (s < end && n < max_lines) {
            while (s < end && *s == ' ')
                s++;
            if (s >= end)
                break;
            const char *line_start = s;
            const char *line_end = s;
            int width = 0;
            const char *cur = s;
            while (cur < end) {
                const char *ws = cur;
                while (cur < end && *cur != ' ')
                    cur++;
                int wl = (int)(cur - ws);
                if (wl == 0) {
                    cur++;
                    continue;
                }
                char wb[200];
                int copy = wl > 199 ? 199 : wl;
                memcpy(wb, ws, (size_t)copy);
                wb[copy] = '\0';
                int ww = gfx_text_w(g, style, px, wb);
                int need = width == 0 ? ww : width + space_w + ww;
                if (width > 0 && need > maxw)
                    break;
                if (width == 0 && ww > maxw) {
                    /* Single long word: hard split at the last byte that fits. */
                    int fit = copy;
                    while (fit > 1) {
                        wb[fit] = '\0';
                        if (gfx_text_w(g, style, px, wb) <= maxw)
                            break;
                        fit--;
                        while (fit > 1 && ((unsigned char)wb[fit] & 0xC0) == 0x80)
                            fit--;
                    }
                    if (fit < 1)
                        fit = 1;
                    line_end = ws + fit;
                    cur = line_end;
                    break;
                }
                width = need;
                line_end = cur;
                while (cur < end && *cur == ' ')
                    cur++;
                if (cur >= end)
                    break;
            }
            if (line_end <= line_start) {
                line_end = line_start + 1;
                while (line_end < end && ((unsigned char)*line_end & 0xC0) == 0x80)
                    line_end++;
            }
            offs[n] = (int)(line_start - text);
            lens[n] = (int)(line_end - line_start);
            n++;
            s = line_end;
        }
        p = nl ? nl + 1 : end;
    }
    return n;
}

/* Copies wrapped line idx into out (the caller just ran text_wrap). */
static void text_line(char *out, size_t n, const char *text, int idx)
{
    if (n == 0)
        return;
    out[0] = '\0';
    if (idx < 0 || idx >= BR_LINE_MAX)
        return;
    int l = wrap_len[idx];
    if (l > (int)n - 1)
        l = (int)n - 1;
    if (l > 0)
        memcpy(out, text + wrap_off[idx], (size_t)l);
    out[l] = '\0';
}

/* Draws a scrollable wrapped text; selected line highlighted when hl >= 0.
 * Returns the number of lines produced. */
static int draw_wrapped_view(App *a, Gfx *g, const char *text, int px, int x, int y, int maxw, int line_h,
                             int vis, int top, int sel, int hl)
{
    const Theme *t = theme(a);
    int n = text_wrap(g, F_REG, px, text, maxw, BR_LINE_MAX, wrap_off, wrap_len);
    for (int row = 0; row < vis; row++) {
        int idx = top + row;
        if (idx >= n)
            break;
        int by = y + row * line_h;
        int on = hl && idx == sel;
        uint8_t ink = t->ink;
        if (on) {
            gfx_fill(g, x - 10, by - 3, maxw + 20, line_h, t->sel_bg);
            ink = t->sel_ink;
        }
        char buf[520];
        text_line(buf, sizeof(buf), text, idx);
        if (buf[0])
            gfx_text_ellipsis(g, F_REG, px, x, by + px, maxw, ink, buf);
    }
    return n;
}

/* ---- web browser app ---- */

#define BR_RAW_MAX 800000
#define BR_TEXT_MAX 60000
#define BR_VIS 19
#define BR_LINE_H 27
#define BR_MENU_ROWS 7

static char br_raw[BR_RAW_MAX];   /* downloaded HTML */
static char br_conv[BR_RAW_MAX];  /* Latin-1 page converted to UTF-8 */

/* Rich page layout: paragraphs with basic CSS colours, headings, lists, rules
 * and pictures fetched from the page. */
#define BR_BLK_MAX 800
#define BR_BTEXT_MAX 60000
#define BR_IMG_MAX 4
#define BR_IMG_W 288
#define BR_IMG_H 192
#define BR_CSS_MAX 6000
typedef struct {
    uint8_t kind;    /* 0 = paragraph, 1 = image, 2 = rule, 3 = dropped */
    uint8_t bold, align, indent, px;
    int16_t fg, bg;  /* -1 = inherited, 0..255 = grey level */
    int16_t img;
    int off, len;
} BrBlk;
static BrBlk br_blk[BR_BLK_MAX];
static int br_nblk;
static char br_btext[BR_BTEXT_MAX];
static int br_btext_n;
static uint8_t br_img_data[BR_IMG_MAX][BR_IMG_W * BR_IMG_H];
static uint8_t br_img_ok[BR_IMG_MAX];
static char br_img_url[BR_IMG_MAX][BR_URL_LEN];
static char br_img_alt[BR_IMG_MAX][120];
static int br_img_n;
static int br_css_bg, br_css_fg;      /* CSS body colours as grey levels, -1 = none */
static char br_css[BR_CSS_MAX];
static int br_css_n;
static char br_cur[6000];             /* current paragraph while parsing */
static int br_cur_n;
static uint8_t br_p_px, br_p_bold, br_p_align, br_p_indent;
static int br_p_fg, br_p_bg;

static void br_trim(char *s)
{
    char *b = s;
    while (*b == ' ' || *b == '\t' || *b == '\r' || *b == '\n')
        b++;
    if (b != s)
        memmove(s, b, strlen(b) + 1);
    size_t l = strlen(s);
    while (l > 0 && (s[l - 1] == ' ' || s[l - 1] == '\t' || s[l - 1] == '\r' || s[l - 1] == '\n'))
        s[--l] = '\0';
}

/* Builds the URL to open: a full URL is kept, a host name gets https://, and
 * words become a Google search (the basic HTML version, no JavaScript). */
static void br_build_url(const char *typed, char *out, size_t n)
{
    char t[256];
    snprintf(t, sizeof(t), "%s", typed ? typed : "");
    br_trim(t);
    out[0] = '\0';
    if (!t[0])
        return;
    if (!strncasecmp(t, "http://", 7) || !strncasecmp(t, "https://", 8)) {
        snprintf(out, n, "%s", t);
        return;
    }
    int has_space = 0;
    for (const char *p = t; *p; p++)
        if (*p == ' ' || *p == '\t')
            has_space = 1;
    if (!has_space && (strchr(t, '.') || strchr(t, ':'))) {
        snprintf(out, n, "https://%s", t);
        return;
    }
    char enc[768];
    rd_url_encode(t, enc, sizeof(enc));
    snprintf(out, n, "https://www.bing.com/search?format=rss&q=%s&setlang=fr&cc=FR", enc);
}

/* Resolves a link found in a page against the page URL. */
static void br_resolve(const char *base, const char *href, char *out, size_t n)
{
    out[0] = '\0';
    char tmp[BR_URL_LEN * 2], h[BR_URL_LEN];
    rd_html_unescape(href ? href : "", tmp, sizeof(tmp));
    snprintf(h, sizeof(h), "%s", tmp);
    br_trim(h);
    if (!h[0] || h[0] == '#')
        return;
    if (!strncasecmp(h, "javascript:", 11) || !strncasecmp(h, "mailto:", 7) || !strncasecmp(h, "tel:", 4) ||
        !strncasecmp(h, "data:", 5) || !strncasecmp(h, "sms:", 4))
        return;
    if (!strncasecmp(h, "http://", 7) || !strncasecmp(h, "https://", 8)) {
        snprintf(out, n, "%s", h);
        return;
    }
    const char *scheme_end = strstr(base, "://");
    if (!scheme_end)
        return;
    const char *host_start = scheme_end + 3;
    const char *host_end = host_start;
    while (*host_end && *host_end != '/' && *host_end != '?' && *host_end != '#')
        host_end++;
    if (h[0] == '/' && h[1] == '/')
        snprintf(out, n, "https:%s", h);
    else if (h[0] == '/') {
        snprintf(out, n, "%.*s%s", (int)(host_end - base), base, h);
    } else {
        const char *last_slash = NULL;
        for (const char *q = host_end; *q && *q != '?' && *q != '#'; q++)
            if (*q == '/')
                last_slash = q;
        const char *dir_end = last_slash ? last_slash + 1 : host_end;
        snprintf(out, n, "%.*s%s", (int)(dir_end - base), base, h);
    }
}

/* Appends one character to dst, first flushing pending newlines / spaces. */
static void br_emit_flush(char *dst, size_t n, size_t *o, int *pnl, int *psp)
{
    if (*pnl > 0) {
        while (*o > 0 && dst[*o - 1] == ' ')
            (*o)--;
        if (*o > 0) {
            int have = 0;
            for (size_t k = *o; k > 0 && dst[k - 1] == '\n'; k--)
                have++;
            int need = *pnl - have;
            for (int k = 0; k < need && *o + 1 < n; k++)
                dst[(*o)++] = '\n';
        }
        *pnl = 0;
        *psp = 0;
    } else if (*psp > 0) {
        if (*o > 0 && dst[*o - 1] != '\n' && dst[*o - 1] != ' ' && *o + 1 < n)
            dst[(*o)++] = ' ';
        *psp = 0;
    }
    dst[*o] = '\0';
}

static void br_emit_ch(char *dst, size_t n, size_t *o, int *pnl, int *psp, char c)
{
    br_emit_flush(dst, n, o, pnl, psp);
    if (*o + 1 < n) {
        dst[(*o)++] = c;
        dst[*o] = '\0';
    }
}

static void br_emit_str(char *dst, size_t n, size_t *o, int *pnl, int *psp, const char *s)
{
    while (*s)
        br_emit_ch(dst, n, o, pnl, psp, *s++);
}

static int br_ws(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f'; }

/* Reads attribute name of an opening tag into out; returns 1 when found. */
static int br_attr(const char *tag, const char *name, char *out, size_t n)
{
    size_t nl = strlen(name);
    const char *p = tag;
    while (*p) {
        if (!br_ws(*p)) {
            p++;
            continue;
        }
        while (br_ws(*p))
            p++;
        if (!*p)
            break;
        if (strncasecmp(p, name, nl) == 0) {
            const char *q = p + nl;
            while (br_ws(*q))
                q++;
            if (*q == '=') {
                q++;
                while (br_ws(*q))
                    q++;
                char quote = 0;
                if (*q == '"' || *q == '\'') {
                    quote = *q++;
                }
                const char *e = q;
                if (quote) {
                    while (*e && *e != quote)
                        e++;
                } else {
                    while (*e && !br_ws(*e) && *e != '>')
                        e++;
                }
                size_t len = (size_t)(e - q);
                if (len >= n)
                    len = n - 1;
                memcpy(out, q, len);
                out[len] = '\0';
                return 1;
            }
        }
        while (*p && !br_ws(*p))
            p++;
    }
    return 0;
}

/* Tags that start a new visual block (1) or a new paragraph (2). */
static int br_block_level(const char *name)
{
    static const char *const P2[] = {"p", "h1", "h2", "h3", "h4", "h5", "h6", "blockquote", "pre", "ul", "ol", "table"};
    static const char *const P1[] = {"div", "li", "tr", "dt", "dd", "section", "article", "header", "footer",
                                     "nav", "aside", "figure", "figcaption", "form", "main"};
    for (size_t i = 0; i < sizeof(P2) / sizeof(P2[0]); i++)
        if (!strcmp(name, P2[i]))
            return 2;
    for (size_t i = 0; i < sizeof(P1) / sizeof(P1[0]); i++)
        if (!strcmp(name, P1[i]))
            return 1;
    return 0;
}

/* Extracts one RSS field (<tag>text</tag>) inside [s, end), cleaned of tags and extra spaces. */
static int rss_field(const char *s, const char *end, const char *tag, char *out, size_t n)
{
    out[0] = '\0';
    char open[24], close[24];
    snprintf(open, sizeof(open), "<%s", tag);
    snprintf(close, sizeof(close), "</%s>", tag);
    const char *p = s;
    for (;;) {
        p = strstr(p, open);
        if (!p || p >= end)
            return 0;
        const char *after = p + strlen(open);
        if (*after == '>' || *after == ' ')
            break;
        p = after;
    }
    const char *gt = strchr(p, '>');
    if (!gt || gt >= end)
        return 0;
    const char *e = strstr(gt + 1, close);
    if (!e || e > end)
        return 0;
    size_t len = (size_t)(e - (gt + 1));
    if (len > 1100)
        len = 1100;
    char raw[1104], dec[1104];
    memcpy(raw, gt + 1, len);
    raw[len] = '\0';
    rd_html_unescape(raw, dec, sizeof(dec));
    /* Drop inline HTML tags left in the description. */
    size_t w = 0;
    int intag = 0, sp = 0;
    for (const char *q = dec; *q && w + 1 < n; q++) {
        char c = *q;
        if (c == '<') {
            intag = 1;
            continue;
        }
        if (c == '>' && intag) {
            intag = 0;
            continue;
        }
        if (intag)
            continue;
        if (br_ws(c)) {
            sp = 1;
            continue;
        }
        if (sp && w > 0 && w + 1 < n)
            out[w++] = ' ';
        sp = 0;
        out[w++] = c;
    }
    out[w] = '\0';
    return w > 0;
}

/* Structured web search results (Bing RSS): title, site, URL and snippet. */
#define BR_RES_MAX 16
typedef struct {
    char title[160], url[BR_URL_LEN], site[64], snip[300];
} BrResult;
static BrResult br_results[BR_RES_MAX];
static int br_nres;

static void br_site_of(const char *url, char *out, size_t n)
{
    out[0] = '\0';
    const char *p = strstr(url, "://");
    p = p ? p + 3 : url;
    if (!strncasecmp(p, "www.", 4))
        p += 4;
    size_t o = 0;
    while (*p && *p != '/' && *p != '?' && *p != '#' && o + 1 < n)
        out[o++] = *p++;
    out[o] = '\0';
}

/* Parses an RSS feed (Bing search results) into the result cards. */
static void br_parse_rss(const char *input, App *a)
{
    (void)a;
    br_nres = 0;
    const char *p = input;
    while ((p = strstr(p, "<item")) != NULL && br_nres < BR_RES_MAX) {
        const char *end = strstr(p, "</item>");
        if (!end)
            break;
        char title[200] = "", link[BR_URL_LEN] = "", desc[700] = "";
        rss_field(p, end, "title", title, sizeof(title));
        rss_field(p, end, "link", link, sizeof(link));
        rss_field(p, end, "description", desc, sizeof(desc));
        br_trim(title);
        br_trim(link);
        if (title[0] && link[0] && !strncasecmp(link, "http", 4)) {
            BrResult *r = &br_results[br_nres++];
            memset(r, 0, sizeof(*r));
            utf8_clip(r->title, 158, title);
            snprintf(r->url, sizeof(r->url), "%s", link);
            br_site_of(link, r->site, sizeof(r->site));
            utf8_clip(r->snip, 290, desc);
        }
        p = end + 7;
    }
}

static int br_hexval(int c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

static const char *br_find_ci(const char *hay, const char *needle)
{
    size_t nl = strlen(needle);
    if (!nl || !hay)
        return NULL;
    for (const char *p = hay; *p; p++) {
        size_t i = 0;
        while (i < nl && p[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i]))
            i++;
        if (i == nl)
            return p;
    }
    return NULL;
}

/* Converts a CSS colour (#rgb, #rrggbb, rgb() or a common name) to a grey level. */
static int br_css_grey(const char *v, int *out)
{
    while (*v == ' ' || *v == '\t')
        v++;
    if (*v == '#') {
        v++;
        int d[6], n = 0, h;
        while (n < 6 && (h = br_hexval((unsigned char)v[n])) >= 0) {
            d[n] = h;
            n++;
        }
        if (n == 3) {
            int r = d[0] * 17, g = d[1] * 17, b = d[2] * 17;
            *out = (r * 30 + g * 59 + b * 11) / 100;
            return 1;
        }
        if (n >= 6) {
            int r = d[0] * 16 + d[1], g = d[2] * 16 + d[3], b = d[4] * 16 + d[5];
            *out = (r * 30 + g * 59 + b * 11) / 100;
            return 1;
        }
        return 0;
    }
    if (!strncasecmp(v, "rgb(", 4)) {
        int r = 0, g = 0, b = 0;
        if (sscanf(v + 4, "%d , %d , %d", &r, &g, &b) == 3 || sscanf(v + 4, "%d,%d,%d", &r, &g, &b) == 3) {
            if (r < 0)
                r = 0;
            else if (r > 255)
                r = 255;
            if (g < 0)
                g = 0;
            else if (g > 255)
                g = 255;
            if (b < 0)
                b = 0;
            else if (b > 255)
                b = 255;
            *out = (r * 30 + g * 59 + b * 11) / 100;
            return 1;
        }
        return 0;
    }
    static const struct { const char *name; int grey; } NAMES[] = {
        {"black", 10}, {"white", 250}, {"gray", 128}, {"grey", 128}, {"silver", 192}, {"lightgray", 215},
        {"lightgrey", 215}, {"darkgray", 75}, {"darkgrey", 75}, {"red", 95}, {"darkred", 60}, {"maroon", 65},
        {"green", 110}, {"darkgreen", 70}, {"lime", 200}, {"blue", 75}, {"navy", 50}, {"teal", 90},
        {"aqua", 190}, {"cyan", 190}, {"yellow", 225}, {"olive", 105}, {"orange", 165}, {"purple", 80},
        {"fuchsia", 150}, {"magenta", 150}, {"beige", 235}, {"ivory", 250}, {"brown", 80}, {"pink", 205},
    };
    char nm[24];
    int i = 0;
    while (v[i] && isalpha((unsigned char)v[i]) && i < 23) {
        nm[i] = (char)tolower((unsigned char)v[i]);
        i++;
    }
    nm[i] = '\0';
    for (size_t k = 0; k < sizeof(NAMES) / sizeof(NAMES[0]); k++)
        if (!strcmp(nm, NAMES[k].name)) {
            *out = NAMES[k].grey;
            return 1;
        }
    return 0;
}

/* Applies color / background declarations of a CSS fragment to fg / bg. */
static void br_css_decls(const char *decl, int *fg, int *bg)
{
    const char *p = decl;
    while (p && *p) {
        const char *colon = strchr(p, ':');
        if (!colon)
            break;
        const char *end = strchr(colon, ';');
        if (!end)
            end = colon + strlen(colon);
        char prop[32];
        int pi = 0;
        for (const char *q = p; q < colon && pi < 31; q++)
            if (!isspace((unsigned char)*q))
                prop[pi++] = (char)tolower((unsigned char)*q);
        prop[pi] = '\0';
        int g = -1;
        if (br_css_grey(colon + 1, &g)) {
            if (!strcmp(prop, "color")) {
                if (fg)
                    *fg = g;
            } else if (!strcmp(prop, "background") || !strcmp(prop, "background-color")) {
                if (bg)
                    *bg = g;
            }
        }
        p = *end ? end + 1 : end;
    }
}

/* Extracts one CSS property value from a style attribute. */
static int br_style_value(const char *decl, const char *prop, char *out, size_t n)
{
    const char *p = decl;
    while (p && *p) {
        while (*p == ' ' || *p == ';')
            p++;
        const char *colon = strchr(p, ':');
        if (!colon)
            break;
        char nm[32];
        int ni = 0;
        for (const char *q = p; q < colon && ni < 31; q++)
            if (!isspace((unsigned char)*q))
                nm[ni++] = (char)tolower((unsigned char)*q);
        nm[ni] = '\0';
        const char *end = strchr(colon, ';');
        if (!end)
            end = colon + strlen(colon);
        if (!strcmp(nm, prop)) {
            const char *v = colon + 1;
            while (v < end && (*v == ' ' || *v == '\t'))
                v++;
            size_t vl = (size_t)(end - v);
            while (vl > 0 && (v[vl - 1] == ' ' || v[vl - 1] == '\t'))
                vl--;
            if (vl >= n)
                vl = n - 1;
            memcpy(out, v, vl);
            out[vl] = '\0';
            return 1;
        }
        p = *end ? end + 1 : end;
    }
    if (n)
        out[0] = '\0';
    return 0;
}

/* Reads body colours from the collected <style> text. */
static void br_css_scan(void)
{
    br_css_bg = -1;
    br_css_fg = -1;
    if (br_css_n <= 0)
        return;
    br_css[br_css_n] = '\0';
    const char *p = br_css;
    int body_bg = -1, body_fg = -1, main_bg = -1;
    while (*p) {
        const char *ob = strchr(p, '{');
        if (!ob)
            break;
        const char *cb = strchr(ob, '}');
        if (!cb)
            cb = ob + strlen(ob);
        char sel[160];
        int si = 0;
        for (const char *q = p; q < ob && si < 159; q++)
            sel[si++] = (char)tolower((unsigned char)*q);
        sel[si] = '\0';
        char decl[600];
        int di = 0;
        for (const char *q = ob + 1; q < cb && di < 599; q++)
            decl[di++] = *q;
        decl[di] = '\0';
        int fg = -1, bg = -1;
        br_css_decls(decl, &fg, &bg);
        int is_body = strstr(sel, "body") || strstr(sel, ":root");
        if (is_body) {
            if (bg >= 0 && body_bg < 0)
                body_bg = bg;
            if (fg >= 0 && body_fg < 0)
                body_fg = fg;
        } else if (bg >= 0 && main_bg < 0 &&
                   (strstr(sel, "main") || strstr(sel, "article") || strstr(sel, "content") ||
                    strstr(sel, "container") || strstr(sel, "wrapper"))) {
            main_bg = bg;
        }
        p = cb + 1;
    }
    if (body_bg >= 0)
        br_css_bg = body_bg;
    else if (main_bg >= 0)
        br_css_bg = main_bg;
    if (body_fg >= 0)
        br_css_fg = body_fg;
    if (br_css_bg >= 245)
        br_css_bg = -1; /* plain white: keep the theme */
    if (br_css_bg >= 0 && br_css_fg < 0 && br_css_bg < 110)
        br_css_fg = 235;
    if (br_css_bg >= 0 && br_css_fg >= 0 && br_css_bg >= 110 && br_css_fg > 180)
        br_css_fg = 20;
}

static void br_para_reset(void)
{
    br_cur[0] = '\0';
    br_cur_n = 0;
    br_p_px = 16;
    br_p_bold = 0;
    br_p_align = 0;
    br_p_indent = 0;
    br_p_fg = -1;
    br_p_bg = -1;
}

static void br_cur_addc(char c)
{
    if (br_cur_n + 1 < (int)sizeof(br_cur)) {
        br_cur[br_cur_n++] = c;
        br_cur[br_cur_n] = '\0';
    }
}

static void br_cur_space(void)
{
    if (br_cur_n == 0)
        return;
    char last = br_cur[br_cur_n - 1];
    if (last == ' ' || last == '\n')
        return;
    br_cur_addc(' ');
}

static void br_para_flush(void)
{
    int start = 0;
    while (br_cur_n > 0 && (br_cur[br_cur_n - 1] == ' ' || br_cur[br_cur_n - 1] == '\n'))
        br_cur[--br_cur_n] = '\0';
    while (start < br_cur_n && (br_cur[start] == ' ' || br_cur[start] == '\n'))
        start++;
    int len = br_cur_n - start;
    if (len > 0 && br_nblk < BR_BLK_MAX && br_btext_n + len + 4 < BR_BTEXT_MAX) {
        BrBlk *b = &br_blk[br_nblk++];
        memset(b, 0, sizeof(*b));
        b->kind = 0;
        b->bold = br_p_bold;
        b->align = br_p_align;
        b->indent = br_p_indent;
        b->px = br_p_px;
        b->fg = (int16_t)br_p_fg;
        b->bg = (int16_t)br_p_bg;
        b->off = br_btext_n;
        memcpy(br_btext + br_btext_n, br_cur + start, (size_t)len);
        br_btext_n += len;
        /* Two newlines give a blank row between paragraphs; short rows and list items stay tight. */
        int extra = (br_p_indent || len < 48) ? 1 : 2;
        br_btext[br_btext_n++] = '\n';
        if (extra == 2)
            br_btext[br_btext_n++] = '\n';
        br_btext[br_btext_n] = '\0';
        b->len = len + extra;
    }
    br_para_reset();
}

static int br_is_block_tag(const char *name)
{
    if (!strcmp(name, "td") || !strcmp(name, "th") || !strcmp(name, "body") || !strcmp(name, "html") ||
        !strcmp(name, "caption") || !strcmp(name, "center"))
        return 1;
    return br_block_level(name) > 0;
}

/* True when w appears as a whole name token (delimited by non-letters), so
 * "logo.png" is skipped but "biologie.jpg" or "iconographie.png" is kept. */
static int br_has_token(const char *s, const char *w)
{
    size_t wl = strlen(w);
    const char *p = s;
    while ((p = strstr(p, w)) != NULL) {
        char before = p > s ? p[-1] : '/';
        char after = p[wl];
        if (!isalnum((unsigned char)before) && !isalnum((unsigned char)after))
            return 1;
        p += wl;
    }
    return 0;
}

static void br_img_add(const char *src, const char *alt)
{
    if (br_nblk >= BR_BLK_MAX || br_img_n >= BR_IMG_MAX)
        return;
    size_t sl = strlen(src);
    if (sl < 5 || sl >= BR_URL_LEN)
        return;
    if (!strncasecmp(src, "data:", 5) || !strncasecmp(src, "javascript:", 11) || !strncasecmp(src, "about:", 6))
        return;
    char low[BR_URL_LEN];
    size_t k = 0;
    for (; src[k] && k + 1 < sizeof(low); k++)
        low[k] = (char)tolower((unsigned char)src[k]);
    low[k] = '\0';
    if (strstr(low, ".svg") || strstr(low, "pixel") || strstr(low, "spacer") || strstr(low, "1x1") ||
        strstr(low, "doubleclick") || strstr(low, "adserver") || strstr(low, "analytics") ||
        strstr(low, "favicon") || strstr(low, "tracking") || strstr(low, "blank.gif") ||
        br_has_token(low, "icon") || br_has_token(low, "logo") || br_has_token(low, "wordmark") ||
        br_has_token(low, "tagline") || br_has_token(low, "sprite") || br_has_token(low, "button") ||
        br_has_token(low, "badge") || strstr(low, "/static/") || strstr(low, "load.php"))
        return;
    int idx = br_img_n++;
    snprintf(br_img_url[idx], sizeof(br_img_url[idx]), "%s", src);
    snprintf(br_img_alt[idx], sizeof(br_img_alt[idx]), "%s", alt ? alt : "");
    br_img_ok[idx] = 0;
    BrBlk *b = &br_blk[br_nblk++];
    memset(b, 0, sizeof(*b));
    b->kind = 1;
    b->img = (int16_t)idx;
    b->fg = -1;
    b->bg = -1;
}

/* Turns an HTML page into styled blocks (headings, lists, rules, pictures) and
 * the link list used by the Links screen. */
static void br_parse_html(const char *input, const char *base, App *a)
{
    br_nblk = 0;
    br_btext_n = 0;
    br_btext[0] = '\0';
    br_img_n = 0;
    br_css_n = 0;
    br_css[0] = '\0';
    br_css_bg = -1;
    br_css_fg = -1;
    br_para_reset();
    const char *html = input;
    char head[1024];
    int hl = 0;
    for (const char *q = input; *q && q < input + 2048 && hl < (int)sizeof(head) - 1; q++)
        head[hl++] = (char)tolower((unsigned char)*q);
    head[hl] = '\0';
    int latin = strstr(head, "charset=iso-8859-1") || strstr(head, "charset=latin1") ||
                strstr(head, "charset=windows-1252") || strstr(head, "charset=iso-8859-15");
    if (latin) {
        static const uint16_t cp1252[32] = {
            0x20AC, 0, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0, 0x017D, 0,
            0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0, 0x017E, 0x0178,
        };
        size_t o = 0;
        for (const unsigned char *q = (const unsigned char *)input; *q && o + 5 < sizeof(br_conv); q++) {
            unsigned cp = *q;
            if (cp < 0x80) {
                br_conv[o++] = (char)cp;
                continue;
            }
            if (cp < 0xA0) {
                cp = cp1252[cp - 0x80];
                if (!cp)
                    continue;
            }
            if (cp < 0x800) {
                br_conv[o++] = (char)(0xC0 | (cp >> 6));
                br_conv[o++] = (char)(0x80 | (cp & 0x3F));
            } else {
                br_conv[o++] = (char)(0xE0 | (cp >> 12));
                br_conv[o++] = (char)(0x80 | ((cp >> 6) & 0x3F));
                br_conv[o++] = (char)(0x80 | (cp & 0x3F));
            }
        }
        br_conv[o] = '\0';
        html = br_conv;
    }
    char title[160] = "";
    size_t to = 0;
    int in_title = 0;
    int in_a = 0, a_start = 0;
    char a_href[BR_URL_LEN] = "", a_alt[120] = "";
    int body_inline_bg = -1, body_inline_fg = -1;
    const char *p = html;
    while (*p) {
        if (*p != '<') {
            const char *lt = strchr(p, '<');
            if (!lt)
                lt = p + strlen(p);
            if (in_title) {
                for (const char *q = p; q < lt; q++) {
                    char c = *q;
                    if (br_ws(c)) {
                        if (to > 0 && to < sizeof(title) - 1 && title[to - 1] != ' ')
                            title[to++] = ' ';
                    } else if (to < sizeof(title) - 1) {
                        title[to++] = c;
                    }
                }
                title[to] = '\0';
            } else {
                const char *q = p;
                while (q < lt) {
                    unsigned char c = (unsigned char)*q;
                    if (c == '&') {
                        const char *semi = q + 1;
                        while (semi < lt && *semi != ';' && semi - q < 12 && !br_ws(*semi) && *semi != '<')
                            semi++;
                        if (semi < lt && *semi == ';' && semi - q <= 10) {
                            char ent[16], dec[8];
                            int el = (int)(semi - q + 1);
                            if (el > (int)sizeof(ent) - 1)
                                el = (int)sizeof(ent) - 1;
                            memcpy(ent, q, (size_t)el);
                            ent[el] = '\0';
                            rd_html_unescape(ent, dec, sizeof(dec));
                            if (!strcmp(ent, "&nbsp;")) {
                                br_cur_space();
                            } else {
                                for (char *d = dec; *d; d++) {
                                    if (*d == '\n' || *d == ' ' || *d == '\t')
                                        br_cur_space();
                                    else
                                        br_cur_addc(*d);
                                }
                            }
                            q = semi + 1;
                            continue;
                        }
                    }
                    if (c == 0xC2 && q + 1 < lt && (unsigned char)q[1] == 0xA0) {
                        br_cur_space();
                        q += 2;
                        continue;
                    }
                    if (br_ws((char)c)) {
                        br_cur_space();
                        q++;
                        continue;
                    }
                    br_cur_addc((char)c);
                    q++;
                }
            }
            p = lt;
            if (!*p)
                break;
        }
        if (!strncmp(p, "<!--", 4)) {
            const char *e = strstr(p + 4, "-->");
            p = e ? e + 3 : p + strlen(p);
            continue;
        }
        if (p[1] == '!' || p[1] == '?') {
            const char *e = strchr(p, '>');
            p = e ? e + 1 : p + strlen(p);
            continue;
        }
        int closing = p[1] == '/';
        const char *t = p + (closing ? 2 : 1);
        char name[16];
        int nl = 0;
        while (*t && isalnum((unsigned char)*t) && nl < 15) {
            name[nl++] = (char)tolower((unsigned char)*t);
            t++;
        }
        name[nl] = '\0';
        /* Find the end of the tag, ignoring '>' inside quoted attribute values
         * (Wikimedia puts JSON with tags in data-mw attributes). */
        const char *gt = t;
        int qc = 0;
        while (*gt) {
            char cc = *gt;
            if (qc) {
                if (cc == qc)
                    qc = 0;
            } else if (cc == '"' || cc == '\'') {
                qc = cc;
            } else if (cc == '>') {
                break;
            }
            gt++;
        }
        if (!*gt)
            break;
        char tagbuf[512];
        int tbl = (int)(gt - t);
        if (tbl > (int)sizeof(tagbuf) - 1)
            tbl = (int)sizeof(tagbuf) - 1;
        memcpy(tagbuf, t, (size_t)tbl);
        tagbuf[tbl] = '\0';
        p = gt + 1;
        if (in_title) {
            if (closing && !strcmp(name, "title")) {
                in_title = 0;
                while (to > 0 && title[to - 1] == ' ')
                    title[--to] = '\0';
            }
            continue;
        }
        if (!closing && !strcmp(name, "style")) {
            const char *e = p;
            while ((e = strchr(e, '<')) != NULL) {
                if (!strncasecmp(e, "</style", 7))
                    break;
                e++;
            }
            if (e) {
                int n = (int)(e - p);
                if (n > BR_CSS_MAX - 1 - br_css_n)
                    n = BR_CSS_MAX - 1 - br_css_n;
                if (n > 0) {
                    memcpy(br_css + br_css_n, p, (size_t)n);
                    br_css_n += n;
                    br_css[br_css_n] = '\0';
                }
                const char *g2 = strchr(e, '>');
                p = g2 ? g2 + 1 : e + strlen(e);
            } else {
                p += strlen(p);
            }
            continue;
        }
        if (!closing && (!strcmp(name, "script") || !strcmp(name, "noscript") || !strcmp(name, "svg") ||
                         !strcmp(name, "template"))) {
            char close[24];
            snprintf(close, sizeof(close), "</%s", name);
            const char *e = p;
            while ((e = strchr(e, '<')) != NULL) {
                if (!strncasecmp(e, close, strlen(close)))
                    break;
                e++;
            }
            if (e) {
                const char *g2 = strchr(e, '>');
                p = g2 ? g2 + 1 : e + strlen(e);
            } else {
                p += strlen(p);
            }
            continue;
        }
        /* Page chrome (site header, menus, buttons, forms): not article text. */
        if (!closing && (!strcmp(name, "header") || !strcmp(name, "nav") || !strcmp(name, "footer") ||
                         !strcmp(name, "button") || !strcmp(name, "form") || !strcmp(name, "select") ||
                         !strcmp(name, "textarea") || !strcmp(name, "aside") ||
                         (!strcmp(name, "a") && (strstr(tagbuf, "mw-jump-link") ||
                                                   strstr(tagbuf, "mw-ref") || strstr(tagbuf, "cite_note") ||
                                                   strstr(tagbuf, "cite_ref"))) ||
                         (!strcmp(name, "sup") && strstr(tagbuf, "reference")))) {
            size_t nlen = strlen(name);
            int depth = 1;
            const char *e = p;
            while ((e = strchr(e, '<')) != NULL) {
                if (!strncasecmp(e, "</", 2) && e[2] && !strncasecmp(e + 2, name, nlen) &&
                    (e[2 + nlen] == '>' || br_ws(e[2 + nlen]))) {
                    if (--depth == 0)
                        break;
                    e++;
                    continue;
                }
                if (e[1] && !strncasecmp(e + 1, name, nlen) &&
                    (e[1 + nlen] == '>' || br_ws(e[1 + nlen]))) {
                    depth++;
                }
                e++;
            }
            if (e) {
                const char *g2 = strchr(e, '>');
                p = g2 ? g2 + 1 : e + strlen(e);
            } else {
                p += strlen(p);
            }
            continue;
        }
        if (closing) {
            if (!strcmp(name, "a") && in_a) {
                char lt[80];
                int ll = 0;
                for (int k = a_start; k < br_cur_n && ll < (int)sizeof(lt) - 1; k++) {
                    char c = br_cur[k];
                    lt[ll++] = (c == '\n' || c == '\t') ? ' ' : c;
                }
                lt[ll] = '\0';
                br_trim(lt);
                if (!lt[0])
                    snprintf(lt, sizeof(lt), "%s", a_alt[0] ? a_alt : T(a, "lien"));
                char resolved[BR_URL_LEN];
                br_resolve(base, a_href, resolved, sizeof(resolved));
                if (resolved[0] && a->br_links_n < BR_LINKS_MAX) {
                    int idx = a->br_links_n++;
                    snprintf(a->br_link_text[idx], sizeof(a->br_link_text[idx]), "%.70s", lt);
                    snprintf(a->br_link_url[idx], sizeof(a->br_link_url[idx]), "%s", resolved);
                }
                in_a = 0;
                a_href[0] = '\0';
                a_alt[0] = '\0';
                continue;
            }
            if (br_is_block_tag(name))
                br_para_flush();
            continue;
        }
        if (!strcmp(name, "title")) {
            in_title = 1;
            to = 0;
            title[0] = '\0';
            continue;
        }
        if (!strcmp(name, "a")) {
            char hr[BR_URL_LEN];
            if (!in_a && br_attr(tagbuf, "href", hr, sizeof(hr))) {
                char res[BR_URL_LEN];
                br_resolve(base, hr, res, sizeof(res));
                if (res[0]) {
                    in_a = 1;
                    a_start = br_cur_n;
                    snprintf(a_href, sizeof(a_href), "%s", hr);
                    a_alt[0] = '\0';
                }
            }
            continue;
        }
        if (!strcmp(name, "img")) {
            char src[BR_URL_LEN] = "", alt[120] = "", wh[16];
            if (!br_attr(tagbuf, "src", src, sizeof(src)))
                br_attr(tagbuf, "data-src", src, sizeof(src));
            br_attr(tagbuf, "alt", alt, sizeof(alt));
            int small = 0;
            if (br_attr(tagbuf, "width", wh, sizeof(wh)) && atoi(wh) > 0 && atoi(wh) < 70)
                small = 1;
            if (br_attr(tagbuf, "height", wh, sizeof(wh)) && atoi(wh) > 0 && atoi(wh) < 70)
                small = 1;
            if (src[0] && !small && strncasecmp(src, "data:", 5) != 0) {
                if (in_a && !a_alt[0] && alt[0])
                    snprintf(a_alt, sizeof(a_alt), "%s", alt);
                {
                    /* Pictures are usually wrapped in a link: keep them anyway. */
                    char res[BR_URL_LEN], clean[BR_URL_LEN], altdec[120];
                    br_resolve(base, src, res, sizeof(res));
                    rd_html_unescape(res, clean, sizeof(clean));
                    rd_html_unescape(alt, altdec, sizeof(altdec));
                    if (clean[0]) {
                        br_para_flush();
                        br_img_add(clean, altdec);
                    }
                }
            }
            continue;
        }
        if (!strcmp(name, "br")) {
            if (br_cur_n + 1 < (int)sizeof(br_cur)) {
                br_cur[br_cur_n++] = '\n';
                br_cur[br_cur_n] = '\0';
            }
            continue;
        }
        if (!strcmp(name, "hr")) {
            br_para_flush();
            if (br_nblk < BR_BLK_MAX) {
                BrBlk *b = &br_blk[br_nblk++];
                memset(b, 0, sizeof(*b));
                b->kind = 2;
                b->fg = -1;
                b->bg = -1;
            }
            continue;
        }
        if (!strcmp(name, "b") || !strcmp(name, "strong"))
            continue;
        if (br_is_block_tag(name)) {
            br_para_flush();
            char sty[300], val[64];
            int has_style = br_attr(tagbuf, "style", sty, sizeof(sty));
            int fg = -1, bg = -1;
            if (!strcmp(name, "h1")) {
                br_p_px = 28;
                br_p_bold = 1;
            } else if (!strcmp(name, "h2")) {
                br_p_px = 24;
                br_p_bold = 1;
            } else if (!strcmp(name, "h3") || !strcmp(name, "h4") || !strcmp(name, "h5") || !strcmp(name, "h6")) {
                br_p_px = 20;
                br_p_bold = 1;
            } else if (!strcmp(name, "pre")) {
                br_p_px = 14;
            } else if (!strcmp(name, "li")) {
                br_p_indent = 14;
                br_cur_addc((char)0xE2);
                br_cur_addc((char)0x80);
                br_cur_addc((char)0xA2);
                br_cur_addc(' ');
            } else if (!strcmp(name, "blockquote")) {
                br_p_indent = 16;
                if (br_p_bg < 0)
                    br_p_bg = 225;
            } else if (!strcmp(name, "th")) {
                br_p_bold = 1;
            } else if (!strcmp(name, "center")) {
                br_p_align = 1;
            }
            if (has_style) {
                br_css_decls(sty, &fg, &bg);
                if (fg >= 0)
                    br_p_fg = fg;
                if (bg >= 0)
                    br_p_bg = bg;
                if (br_style_value(sty, "text-align", val, sizeof(val))) {
                    if (br_find_ci(val, "center"))
                        br_p_align = 1;
                    else if (br_find_ci(val, "right"))
                        br_p_align = 2;
                }
                const char *fw = br_find_ci(sty, "font-weight");
                if (br_p_px == 16 && fw && (br_find_ci(fw, "bold") || br_find_ci(fw, "700") || br_find_ci(fw, "600")))
                    br_p_bold = 1;
                if (br_p_px == 16) {
                    const char *fs = br_find_ci(sty, "font-size");
                    const char *c = fs ? strchr(fs, ':') : NULL;
                    if (c) {
                        int sz = atoi(c + 1);
                        if (sz >= 12 && sz <= 40)
                            br_p_px = (uint8_t)sz;
                    }
                }
            }
            if (br_attr(tagbuf, "align", val, sizeof(val))) {
                if (br_find_ci(val, "center"))
                    br_p_align = 1;
                else if (br_find_ci(val, "right"))
                    br_p_align = 2;
            }
            if (!strcmp(name, "body") || !strcmp(name, "html")) {
                if (br_attr(tagbuf, "bgcolor", val, sizeof(val))) {
                    int g = -1;
                    if (br_css_grey(val, &g)) {
                        body_inline_bg = g;
                        br_p_bg = g;
                    }
                }
                if (br_attr(tagbuf, "text", val, sizeof(val))) {
                    int g = -1;
                    if (br_css_grey(val, &g)) {
                        body_inline_fg = g;
                        br_p_fg = g;
                    }
                }
                if (has_style && body_inline_bg < 0 && bg >= 0)
                    body_inline_bg = bg;
                if (has_style && body_inline_fg < 0 && fg >= 0)
                    body_inline_fg = fg;
            }
            continue;
        }
        if (!strcmp(name, "span") || !strcmp(name, "font")) {
            char sty[300];
            if (br_attr(tagbuf, "style", sty, sizeof(sty))) {
                int fg = -1, bg = -1;
                br_css_decls(sty, &fg, &bg);
                if (fg >= 0)
                    br_p_fg = fg;
                if (bg >= 0)
                    br_p_bg = bg;
            }
            if (!strcmp(name, "font")) {
                char col[40];
                if (br_attr(tagbuf, "color", col, sizeof(col))) {
                    int g = -1;
                    if (br_css_grey(col, &g))
                        br_p_fg = g;
                }
            }
            continue;
        }
    }
    br_para_flush();
    br_css_scan();
    if (br_css_bg < 0 && body_inline_bg >= 0 && body_inline_bg < 245)
        br_css_bg = body_inline_bg;
    if (br_css_fg < 0 && body_inline_fg >= 0)
        br_css_fg = body_inline_fg;
    if (br_css_bg >= 0 && br_css_fg < 0 && br_css_bg < 110)
        br_css_fg = 235;
    /* Fetch the page pictures (limited, grayscale, at display size). */
    for (int i = 0; i < br_img_n; i++)
        br_img_ok[i] = br_img_url[i][0] ? (uint8_t)app_image_fetch(br_img_url[i], br_img_data[i], BR_IMG_W, BR_IMG_H) : 0;
    /* A picture that could not be loaded keeps its place as its alt caption. */
    for (int bi = 0; bi < br_nblk; bi++) {
        BrBlk *b = &br_blk[bi];
        if (b->kind != 1 || b->img < 0 || b->img >= br_img_n || br_img_ok[b->img])
            continue;
        const char *alt = br_img_alt[b->img];
        if (!alt[0] || br_btext_n + (int)strlen(alt) + 16 >= BR_BTEXT_MAX)
            continue;
        int w = snprintf(br_btext + br_btext_n, (size_t)(BR_BTEXT_MAX - br_btext_n), "[Image : %s]\n\n", alt);
        if (w <= 0 || br_btext_n + w >= BR_BTEXT_MAX)
            continue;
        b->kind = 0;
        b->img = 0;
        b->px = 15;
        b->fg = -1;
        b->bg = -1;
        b->off = br_btext_n;
        b->len = w;
        br_btext_n += w;
    }
    if (br_nblk == 0 && br_nblk < BR_BLK_MAX) {
        BrBlk *b = &br_blk[br_nblk++];
        memset(b, 0, sizeof(*b));
        b->kind = 0;
        b->fg = -1;
        b->bg = -1;
        b->px = 16;
        b->off = 0;
        snprintf(br_btext, sizeof(br_btext), "%s\n\n", T(a, "(Page sans texte)"));
        br_btext_n = (int)strlen(br_btext);
        b->len = br_btext_n;
    }
    char clean[200];
    rd_html_unescape(title, clean, sizeof(clean));
    br_trim(clean);
    if (clean[0]) {
        snprintf(a->br_title, sizeof(a->br_title), "%s", clean);
    } else {
        const char *hs = strstr(base, "://");
        hs = hs ? hs + 3 : base;
        size_t i = 0;
        while (hs[i] && hs[i] != '/' && hs[i] != '?' && i + 1 < sizeof(a->br_title))
            i++;
        memcpy(a->br_title, hs, i);
        a->br_title[i] = '\0';
    }
}

/* Loads a URL into the browser view (no history change). */
static void br_load(App *a, const char *url)
{
    a->br_focus = 0;
    a->br_sel = a->br_top = 0;
    a->br_links_sel = a->br_links_top = 0;
    a->br_mode = 0;
    a->br_nlines = 0;
    if (!url || !url[0]) {
        a->br_state = 0;
        a->br_url[0] = '\0';
        a->br_title[0] = '\0';
        a->br_links_n = 0;
        return;
    }
    snprintf(a->br_url, sizeof(a->br_url), "%s", url);
    if (!rd_online(a)) {
        a->br_state = 2;
        a->br_links_n = 0;
        snprintf(a->br_err, sizeof(a->br_err), "%s", T(a, "Hors ligne : activez le Wi-Fi"));
        return;
    }
    rd_busy_begin(a, T(a, "Chargement de la page…"));
    char final[BR_URL_LEN] = "";
    int st = app_browser_get(url, br_raw, (int)sizeof(br_raw), final, (int)sizeof(final));
    const char *gq = strstr(url, "google.com/search?q=");
    int consent = strstr(final, "consent.google.") != NULL || strstr(br_raw, "consent.google.") != NULL ||
                  strstr(final, "/consent") != NULL || strstr(br_raw, "Before you continue") != NULL;
    if (((st < 200 || st >= 300) || consent) && gq) {
        /* Google refused (consent wall, block): try Bing, then Mojeek. */
        char fb[BR_URL_LEN];
        const char *qs = gq + strlen("google.com/search?");
        snprintf(fb, sizeof(fb), "https://www.bing.com/search?format=rss&%s", qs);
        final[0] = '\0';
        st = app_browser_get(fb, br_raw, (int)sizeof(br_raw), final, (int)sizeof(final));
        if (!(st >= 200 && st < 300 && final[0])) {
            snprintf(fb, sizeof(fb), "https://www.mojeek.com/search?%s", qs);
            final[0] = '\0';
            st = app_browser_get(fb, br_raw, (int)sizeof(br_raw), final, (int)sizeof(final));
        }
        if (st >= 200 && st < 300 && final[0])
            snprintf(a->br_url, sizeof(a->br_url), "%s", final);
    }
    rd_busy_end(a);
    if (st >= 200 && st < 300) {
        if (final[0])
            snprintf(a->br_url, sizeof(a->br_url), "%s", final);
        if (strstr(br_raw, "<rss") || strstr(br_raw, "<RSS") || strstr(a->br_url, "format=rss")) {
            br_parse_rss(br_raw, a);
            snprintf(a->br_title, sizeof(a->br_title), "%s", T(a, "Résultats de recherche"));
            a->br_state = 3;
            a->br_sel = 0;
            a->br_top = 0;
        } else {
            br_parse_html(br_raw, a->br_url, a);
            a->br_state = 1;
        }
        char msg[ACTION_LEN];
        snprintf(msg, sizeof(msg), "browser:%.140s", a->br_url);
        queue_action(a, msg);
    } else {
        a->br_state = 2;
        a->br_links_n = 0;
        if (st > 0)
            snprintf(a->br_err, sizeof(a->br_err), "HTTP %d", st);
        else
            snprintf(a->br_err, sizeof(a->br_err), "%s", T(a, "Connexion impossible"));
    }
}

/* Navigates to url; push adds it to the back / forward history. */
static void br_go(App *a, const char *url, int push)
{
    if (!url || !url[0]) {
        br_load(a, "");
        return;
    }
    if (push) {
        if (a->br_hist_pos + 1 < a->br_hist_n)
            a->br_hist_n = a->br_hist_pos + 1;
        if (a->br_hist_n < BR_HIST_MAX) {
            snprintf(a->br_hist[a->br_hist_n], BR_URL_LEN, "%s", url);
            a->br_hist_pos = a->br_hist_n++;
        } else {
            for (int i = 0; i < BR_HIST_MAX - 1; i++)
                memcpy(a->br_hist[i], a->br_hist[i + 1], BR_URL_LEN);
            snprintf(a->br_hist[BR_HIST_MAX - 1], BR_URL_LEN, "%s", url);
            a->br_hist_pos = BR_HIST_MAX - 1;
        }
    }
    br_load(a, url);
    if (push && a->br_hist_pos >= 0 && a->br_url[0])
        snprintf(a->br_hist[a->br_hist_pos], BR_URL_LEN, "%s", a->br_url);
}

static int br_back(App *a)
{
    if (a->br_hist_pos > 0) {
        a->br_hist_pos--;
        br_load(a, a->br_hist[a->br_hist_pos]);
        return 1;
    }
    return 0;
}

static void br_fwd(App *a)
{
    if (a->br_hist_pos + 1 < a->br_hist_n) {
        a->br_hist_pos++;
        br_load(a, a->br_hist[a->br_hist_pos]);
    }
}

/* Address bar: turns the typed text into a URL or a search and opens it. */
static void browser_submit(App *a, const char *text)
{
    char url[BR_URL_LEN];
    char q[sizeof(a->br_query)];
    snprintf(q, sizeof(q), "%s", text ? text : "");
    br_trim(q);
    snprintf(a->br_query, sizeof(a->br_query), "%s", q);
    br_build_url(text, url, sizeof(url));
    if (!url[0]) {
        toast(a, T(a, "Adresse vide"));
        return;
    }
    a->br_focus = 0;
    br_go(a, url, 1);
}

static const char *br_menu_label(int row)
{
    switch (row) {
    case 0: return "Adresse ou recherche…";
    case 1: return "Accueil";
    case 2: return "Précédent";
    case 3: return "Suivant";
    case 4: return "Actualiser";
    case 5: return "Liens de la page";
    default: return "Quitter";
    }
}

static void key_browser(App *a, Key k)
{
    if (a->br_mode == 1) { /* links list */
        int n = a->br_links_n;
        if (k == KEY_UP)
            move_sel(&a->br_links_sel, &a->br_links_top, n, 8, -1);
        else if (k == KEY_DOWN)
            move_sel(&a->br_links_sel, &a->br_links_top, n, 8, 1);
        else if (k == KEY_PAGE_PREV)
            move_sel(&a->br_links_sel, &a->br_links_top, n, 8, -8);
        else if (k == KEY_PAGE_NEXT)
            move_sel(&a->br_links_sel, &a->br_links_top, n, 8, 8);
        else if (k == KEY_SELECT && n > 0) {
            int sel = a->br_links_sel < n ? a->br_links_sel : 0;
            a->br_mode = 0;
            br_go(a, a->br_link_url[sel], 1);
        } else if (k == KEY_BACK || k == KEY_MENU) {
            a->br_mode = 0;
        }
        return;
    }
    if (a->br_mode == 2) { /* browser menu */
        if (k == KEY_UP)
            a->br_menu_sel = (a->br_menu_sel + BR_MENU_ROWS - 1) % BR_MENU_ROWS;
        else if (k == KEY_DOWN)
            a->br_menu_sel = (a->br_menu_sel + 1) % BR_MENU_ROWS;
        else if (k == KEY_BACK || k == KEY_MENU)
            a->br_mode = 0;
        else if (k == KEY_SELECT) {
            int m = a->br_menu_sel;
            a->br_mode = 0;
            if (m == 0) {
                kbd_open(a, 8);
            } else if (m == 1) {
                br_load(a, "");
            } else if (m == 2) {
                br_back(a);
            } else if (m == 3) {
                br_fwd(a);
            } else if (m == 4) {
                if (a->br_url[0] && a->br_state != 0)
                    br_load(a, a->br_url);
                else
                    toast(a, T(a, "Aucune page"));
            } else if (m == 5) {
                if (a->br_state == 1 && a->br_links_n > 0) {
                    a->br_mode = 1;
                    a->br_links_sel = 0;
                    a->br_links_top = 0;
                } else {
                    toast(a, T(a, "Aucun lien"));
                }
            } else {
                a->open = OPEN_NONE;
                queue_action(a, "close");
            }
        }
        return;
    }

    /* The address bar takes the focus first: Up from the first item, Down to
     * leave it. Select opens the keyboard with the current address or query. */
    if (a->br_focus) {
        if (k == KEY_DOWN) {
            a->br_focus = 0;
            if (a->br_state == 0 || a->br_state == 3)
                a->br_sel = 0;
        } else if (k == KEY_SELECT) {
            kbd_open(a, 8);
        } else if (k == KEY_MENU) {
            a->br_mode = 2;
            a->br_menu_sel = 0;
        } else if (k == KEY_BACK) {
            if (a->br_state == 0) {
                a->open = OPEN_NONE;
                queue_action(a, "close");
            } else {
                a->br_focus = 0;
            }
        } else if (k == KEY_LEFT) {
            br_back(a);
        } else if (k == KEY_RIGHT) {
            br_fwd(a);
        }
        return;
    }

    if (a->br_state == 0) {
        /* Home page: selectable shortcuts; Up on the first one reaches the bar. */
        if (k == KEY_UP) {
            if (a->br_sel > 0)
                a->br_sel--;
            else
                a->br_focus = 1;
        } else if (k == KEY_DOWN && a->br_sel < 3) {
            a->br_sel++;
        } else if (k == KEY_SELECT) {
            int m = a->br_sel;
            if (m == 0)
                kbd_open(a, 8);
            else if (m == 1)
                br_go(a, "https://fr.wikipedia.org/", 1);
            else if (m == 2)
                br_go(a, "https://lite.duckduckgo.com/lite/", 1);
            else
                br_go(a, "https://example.com/", 1);
        } else if (k == KEY_MENU) {
            a->br_mode = 2;
            a->br_menu_sel = 0;
        } else if (k == KEY_BACK) {
            a->open = OPEN_NONE;
            queue_action(a, "close");
        }
        return;
    }

    if (a->br_state == 3) {
        /* Search results: cards browsed with Up / Down. */
        if (k == KEY_UP) {
            if (a->br_sel > 0) {
                a->br_sel--;
                if (a->br_sel < a->br_top)
                    a->br_top = a->br_sel;
            } else {
                a->br_focus = 1;
            }
        } else if (k == KEY_DOWN) {
            if (a->br_sel + 1 < br_nres) {
                a->br_sel++;
                if (a->br_sel >= a->br_top + 4)
                    a->br_top = a->br_sel - 3;
            }
        } else if (k == KEY_PAGE_PREV) {
            a->br_sel -= 4;
            if (a->br_sel < 0)
                a->br_sel = 0;
            if (a->br_top > a->br_sel)
                a->br_top = a->br_sel;
        } else if (k == KEY_PAGE_NEXT) {
            a->br_sel += 4;
            if (a->br_sel >= br_nres)
                a->br_sel = br_nres > 0 ? br_nres - 1 : 0;
            if (a->br_sel >= a->br_top + 4)
                a->br_top = a->br_sel - 3;
        } else if (k == KEY_SELECT) {
            if (br_nres > 0 && a->br_sel >= 0 && a->br_sel < br_nres)
                br_go(a, br_results[a->br_sel].url, 1);
            else
                kbd_open(a, 8);
        } else if (k == KEY_MENU) {
            a->br_mode = 2;
            a->br_menu_sel = 0;
        } else if (k == KEY_LEFT) {
            br_back(a);
        } else if (k == KEY_RIGHT) {
            br_fwd(a);
        } else if (k == KEY_BACK) {
            if (!br_back(a))
                br_load(a, "");
        }
        return;
    }

    /* Loaded page or error: scrolling text. Up on the first line reaches the bar. */
    if (k == KEY_UP) {
        if (a->br_sel <= 0 && a->br_top <= 0)
            a->br_focus = 1;
        else
            move_sel(&a->br_sel, &a->br_top, a->br_nlines > 0 ? a->br_nlines : 1, BR_VIS, -1);
    } else if (k == KEY_DOWN) {
        if (a->br_nlines > 0)
            move_sel(&a->br_sel, &a->br_top, a->br_nlines, BR_VIS, 1);
    } else if (k == KEY_PAGE_PREV) {
        if (a->br_nlines > 0)
            move_sel(&a->br_sel, &a->br_top, a->br_nlines, BR_VIS, -BR_VIS);
    } else if (k == KEY_PAGE_NEXT) {
        if (a->br_nlines > 0)
            move_sel(&a->br_sel, &a->br_top, a->br_nlines, BR_VIS, BR_VIS);
    } else if (k == KEY_SELECT) {
        if (a->br_state == 1 && a->br_links_n > 0) {
            a->br_mode = 1;
            a->br_links_sel = 0;
            a->br_links_top = 0;
        } else {
            kbd_open(a, 8);
        }
    } else if (k == KEY_MENU) {
        a->br_mode = 2;
        a->br_menu_sel = 0;
    } else if (k == KEY_LEFT) {
        br_back(a);
    } else if (k == KEY_RIGHT) {
        br_fwd(a);
    } else if (k == KEY_BACK) {
        if (!br_back(a)) {
            if (a->br_state == 0) {
                a->open = OPEN_NONE;
                queue_action(a, "close");
            } else {
                br_load(a, "");
            }
        }
    }
}

static void br_draw_bar(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int bx = 16, by = 146, bw = 568, bh = 40;
    if (a->br_focus)
        draw_round_rect(g, bx, by, bw, bh, 20, 2, t->sel_bg, t->sel_bg);
    else
        draw_round_rect(g, bx, by, bw, bh, 20, 2, t->line, t->bar_bg);
    uint8_t ic = a->br_focus ? t->sel_sub : t->sub;
    fill_circle(g, bx + 22, by + 18, 7, ic);
    fill_circle(g, bx + 22, by + 18, 4, a->br_focus ? t->sel_bg : t->bar_bg);
    gfx_fill(g, bx + 26, by + 23, 8, 2, ic);
    const char *txt = T(a, "Rechercher ou saisir une adresse");
    uint8_t col = a->br_focus ? t->sel_sub : t->sub;
    if (a->br_state == 3 && a->br_query[0]) {
        txt = a->br_query;
        col = a->br_focus ? t->sel_ink : t->ink;
    } else if ((a->br_state == 1 || a->br_state == 2) && a->br_url[0]) {
        txt = a->br_url;
        col = a->br_focus ? t->sel_ink : t->ink;
    }
    gfx_text_ellipsis(g, F_REG, 15, bx + 40, by + 26, bw - 58, col, txt);
    if (a->br_focus) {
        /* Caret marks the focused address bar. */
        int tw = gfx_text_w(g, F_REG, 15, "");
        (void)tw;
        gfx_fill(g, bx + 6, by + 8, 2, bh - 16, t->sel_ink);
    }
}

static void br_draw_menu(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int x = 100, w = 400, header = 58, item_h = 46, pad = 14;
    int h = header + BR_MENU_ROWS * item_h + pad, y = (TAB_Y - h) / 2 + 20;
    gfx_fill(g, x, y, w, h, t->bg);
    gfx_frame(g, x, y, w, h, 3, t->ink);
    gfx_text(g, F_BOLD, 20, x + 24, y + 38, t->ink, T(a, "Navigateur"));
    gfx_fill(g, x + 16, y + header - 4, w - 32, 1, t->ink);
    for (int i = 0; i < BR_MENU_ROWS; i++) {
        int iy = y + header + i * item_h;
        int sel = i == a->br_menu_sel;
        if (sel)
            gfx_fill(g, x + 3, iy + 2, w - 6, item_h - 4, t->sel_bg);
        gfx_text_ellipsis(g, F_REG, 19, x + 24, iy + 30, w - 48, sel ? t->sel_ink : t->ink,
                          T(a, br_menu_label(i)));
    }
}

/* Search results as readable cards: site, title and snippet, selected in black. */
static void br_draw_results(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int top = BR_PAGE_TOP, row_h = 130, vis = 4;
    if (br_nres == 0) {
        const char *m = T(a, "Aucun résultat");
        const char *m2 = T(a, "Essayez d’autres mots-clés");
        gfx_text(g, F_BOLD, 20, (SCREEN_W - gfx_text_w(g, F_BOLD, 20, m)) / 2, 380, t->ink, m);
        gfx_text(g, F_REG, 15, (SCREEN_W - gfx_text_w(g, F_REG, 15, m2)) / 2, 410, t->sub, m2);
        return;
    }
    for (int row = 0; row < vis; row++) {
        int idx = a->br_top + row;
        if (idx >= br_nres)
            break;
        int y = top + row * row_h;
        int sel = idx == a->br_sel && !a->br_focus;
        if (sel)
            draw_round_rect(g, 12, y + 5, 576, 120, 12, 2, t->sel_bg, t->sel_bg);
        else
            draw_round_rect(g, 12, y + 5, 576, 120, 12, 2, t->line, t->bg);
        uint8_t ink = sel ? t->sel_ink : t->ink;
        uint8_t subc = sel ? t->sel_sub : t->sub;
        const BrResult *r = &br_results[idx];
        char site[80];
        snprintf(site, sizeof(site), "%s", r->site[0] ? r->site : r->url);
        /* Tiny globe icon in front of the site name. */
        int gx = 34, gy = y + 27;
        fill_circle(g, gx, gy, 7, subc);
        fill_circle(g, gx, gy, 5, sel ? t->sel_bg : t->bg);
        gfx_fill(g, gx - 5, gy - 1, 10, 2, subc);
        gfx_fill(g, gx - 1, gy - 5, 2, 10, subc);
        gfx_text_ellipsis(g, F_BOLD, 13, 48, y + 32, 480, subc, site);
        draw_wrap(g, F_BOLD, 18, 28, y + 58, 536, 22, 2, ink, r->title);
        if (r->snip[0])
            draw_wrap(g, F_REG, 15, 28, y + 100, 536, 18, 1, subc, r->snip);
    }
    draw_scrollbar(t, g, a->br_top, br_nres, vis, top, CONTENT_BOT);
}

/* Draws the rich page: wrapped paragraphs with CSS colours, headings, rules
 * and pictures, scrolled by rows like the old text view. */
static void br_draw_page(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int top = BR_PAGE_TOP;
    int vis = BR_VIS, lh = BR_LINE_H;
    int page_bot = top + vis * lh;
    uint8_t bg = t->bg, fg = t->ink;
    if (br_css_bg >= 0) {
        bg = (uint8_t)br_css_bg;
        fg = br_css_fg >= 0 ? (uint8_t)br_css_fg : (bg < 110 ? 235 : 15);
        gfx_fill(g, 0, top - 6, SCREEN_W, page_bot - top + 12, bg);
    }
    int row = 0;
    for (int bi = 0; bi < br_nblk; bi++) {
        BrBlk *b = &br_blk[bi];
        if (b->kind == 3)
            continue;
        if (b->kind == 2) {
            if (row >= a->br_top && row < a->br_top + vis) {
                int y = top + (row - a->br_top) * lh + lh / 2;
                gfx_fill(g, 24, y, 552, 1, t->line);
            }
            row++;
            continue;
        }
        if (b->kind == 1) {
            int idx = b->img;
            if (idx < 0 || idx >= br_img_n || !br_img_ok[idx])
                continue;
            int iw = BR_IMG_W, ih = BR_IMG_H;
            int rows = (ih + lh - 1) / lh;
            int y0 = top + (row - a->br_top) * lh;
            if (y0 + ih > top && y0 < page_bot) {
                int skip = y0 < top ? top - y0 : 0;
                int h = ih - skip;
                if (y0 + skip + h > page_bot)
                    h = page_bot - (y0 + skip);
                int x = (SCREEN_W - iw) / 2;
                if (h > 0) {
                    gfx_frame(g, x - 1, y0 + skip - 1, iw + 2, h + 2, 1, t->sub);
                    gfx_blit(g, x, y0 + skip, iw, h, br_img_data[idx] + skip * iw, iw, h);
                }
            }
            row += rows + 1; /* a blank row under the picture */
            continue;
        }
        /* Each block is a slice of br_btext: terminate it while wrapping. */
        int boff = b->off;
        int blen = b->len;
        if (boff < 0 || boff >= br_btext_n)
            continue;
        if (blen < 0 || boff + blen > br_btext_n)
            blen = br_btext_n - boff;
        const char *text = br_btext + boff;
        char saved = br_btext[boff + blen];
        br_btext[boff + blen] = '\0';
        FontStyle f = b->bold ? F_BOLD : F_REG;
        int px = b->px > 0 ? b->px : 16;
        int indent = b->indent;
        int maxw = 544 - indent;
        int n = text_wrap(g, f, px, text, maxw, BR_LINE_MAX, wrap_off, wrap_len);
        br_btext[boff + blen] = saved;
        uint8_t pfg = fg;
        if (b->fg >= 0)
            pfg = (uint8_t)b->fg;
        int has_bg = 0;
        uint8_t pbg = bg;
        if (b->bg >= 0 && (br_css_bg < 0 || b->bg != br_css_bg)) {
            has_bg = 1;
            pbg = (uint8_t)b->bg;
            if (b->fg < 0 && pbg < 110)
                pfg = 235;
        }
        for (int li = 0; li < n; li++) {
            int y = top + (row - a->br_top) * lh;
            if (row >= a->br_top && row < a->br_top + vis) {
                if (has_bg)
                    gfx_fill(g, 16, y, 568, lh, pbg);
                char buf[520];
                text_line(buf, sizeof(buf), text, li);
                if (buf[0]) {
                    int x = 24 + indent;
                    if (b->align == 1)
                        x = (SCREEN_W - gfx_text_w(g, f, px, buf)) / 2;
                    else if (b->align == 2)
                        x = SCREEN_W - 24 - gfx_text_w(g, f, px, buf);
                    int ty = y + px + (lh > px ? (lh - px) / 2 : 0) - 2;
                    gfx_text_ellipsis(g, f, px, x, ty, maxw, pfg, buf);
                }
            }
            row++;
        }
    }
    if (row <= 0) {
        const char *msg = T(a, "Page sans texte");
        gfx_text(g, F_REG, 16, 24, top + 28, fg, msg);
        row = 1;
    }
    a->br_nlines = row;
    if (a->br_top > row - 1)
        a->br_top = row > 0 ? row - 1 : 0;
    if (a->br_top < 0)
        a->br_top = 0;
    if (a->br_sel > row - 1)
        a->br_sel = row > 0 ? row - 1 : 0;
    if (row > vis)
        draw_scrollbar(t, g, a->br_top, row, vis, top + 4, page_bot - 8);
}

static void draw_browser(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    char sub[180] = "";
    if (a->br_state == 3 && a->br_query[0])
        snprintf(sub, sizeof(sub), "%s \xC2\xAB %s \xC2\xBB", T(a, "Recherche"), a->br_query);
    else if (a->br_state == 1 && a->br_title[0])
        snprintf(sub, sizeof(sub), "%s", a->br_title);
    else if ((a->br_state == 1 || a->br_state == 2) && a->br_url[0])
        snprintf(sub, sizeof(sub), "%s", a->br_url);
    else
        snprintf(sub, sizeof(sub), "%s", T(a, "Recherche et sites web"));
    draw_heading_plain(a, g, "Navigateur", sub);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    br_draw_bar(a, g);

    if (a->br_mode == 1) {
        /* Links of the page, numbered like the [n] marks in the text. */
        int vis = 8;
        for (int row = 0; row < vis; row++) {
            int idx = a->br_links_top + row;
            if (idx >= a->br_links_n)
                break;
            int y = BR_PAGE_TOP + row * 64;
            int mid = y + 32;
            int sel = idx == a->br_links_sel;
            uint8_t bg = sel ? t->sel_bg : t->bg;
            uint8_t ink = sel ? t->sel_ink : t->ink;
            uint8_t subc = sel ? t->sel_sub : t->sub;
            gfx_fill(g, 0, y, SCREEN_W, 64, bg);
            fill_circle(g, 32, mid, 14, sel ? t->sel_sub : t->line);
            fill_circle(g, 32, mid, 12, sel ? t->sel_bg : t->bg);
            char num[8];
            snprintf(num, sizeof(num), "%d", idx + 1);
            int nw = gfx_text_w(g, F_BOLD, 15, num);
            gfx_text(g, F_BOLD, 15, 32 - nw / 2, mid + 5, ink, num);
            gfx_text_ellipsis(g, F_BOLD, 18, 58, mid - 2, 520, ink, a->br_link_text[idx]);
            gfx_text_ellipsis(g, F_REG, 13, 58, mid + 20, 520, subc, a->br_link_url[idx]);
            if (!sel)
                gfx_fill(g, 24, y + 63, SCREEN_W - 48, 1, t->line);
        }
        draw_scrollbar(t, g, a->br_links_top, a->br_links_n, vis, BR_PAGE_TOP, CONTENT_BOT);
        return;
    }

    if (a->br_state == 0) {
        /* Home page: a clean list of shortcuts. */
        static const char *const NAMES[4] = {"Rechercher sur le Web…", "Wikipédia", "DuckDuckGo", "Example.com"};
        static const char *const URLS[4] = {"", "fr.wikipedia.org", "lite.duckduckgo.com", "example.com"};
        static const char ICON[4] = {'G', 'W', 'D', 'E'};
        gfx_text(g, F_BOLD, 14, 24, BR_PAGE_TOP + 4, t->sub, T(a, "Raccourcis"));
        for (int i = 0; i < 4; i++) {
            int y = BR_PAGE_TOP + 14 + i * 106;
            int sel = i == a->br_sel && !a->br_focus;
            if (sel)
                draw_round_rect(g, 20, y, 560, 94, 14, 2, t->sel_bg, t->sel_bg);
            else
                draw_round_rect(g, 20, y, 560, 94, 14, 2, t->line, t->bg);
            uint8_t ink = sel ? t->sel_ink : t->ink;
            uint8_t subc = sel ? t->sel_sub : t->sub;
            uint8_t tile = sel ? t->sel_sub : t->line;
            draw_round_rect(g, 36, y + 21, 52, 52, 12, 2, tile, sel ? t->sel_bg : t->bar_bg);
            if (i == 0) {
                fill_circle(g, 60, y + 44, 9, ink);
                fill_circle(g, 60, y + 44, 6, sel ? t->sel_bg : t->bar_bg);
                gfx_fill(g, 64, y + 50, 10, 2, ink);
            } else {
                char ic[2] = {ICON[i], 0};
                int iw = gfx_text_w(g, F_BOLD, 26, ic);
                gfx_text(g, F_BOLD, 26, 62 - iw / 2, y + 56, ink, ic);
            }
            gfx_text_ellipsis(g, F_BOLD, 20, 106, y + 40, 430, ink, T(a, NAMES[i]));
            if (URLS[i][0])
                gfx_text_ellipsis(g, F_REG, 14, 106, y + 66, 430, subc, URLS[i]);
            else
                gfx_text_ellipsis(g, F_REG, 14, 106, y + 66, 430, subc, T(a, "Mots-clés ou adresse web"));
        }
        if (a->br_mode == 2)
            br_draw_menu(a, g);
        return;
    }

    if (a->br_state == 3) {
        br_draw_results(a, g);
        if (a->br_mode == 2)
            br_draw_menu(a, g);
        return;
    }

    /* Page or error text. */
    if (a->br_state == 1) {
        br_draw_page(a, g);
    } else {
        char err_buf[700];
        snprintf(err_buf, sizeof(err_buf), "%s\n\n%s\n\n%s", T(a, "Impossible de charger la page."), a->br_err, a->br_url);
        int n = draw_wrapped_view(a, g, err_buf, 16, 24, BR_PAGE_TOP + 6, 544, BR_LINE_H, BR_VIS, a->br_top, a->br_sel, 1);
        a->br_nlines = n;
        if (a->br_sel >= n && n > 0)
            a->br_sel = n - 1;
        draw_scrollbar(t, g, a->br_top, n, BR_VIS, BR_PAGE_TOP + 4, CONTENT_BOT - 8);
    }
    if (a->br_mode == 2)
        br_draw_menu(a, g);
}


/* ---- dictionary app ---- */

static char dict_text[9000];

static void dict_app_lookup(App *a, const char *text)
{
    char w[32];
    rd_word_norm(text ? text : "", w, sizeof(w));
    if (!w[0]) {
        toast(a, T(a, "Aucun mot"));
        return;
    }
    snprintf(a->dict_word, sizeof(a->dict_word), "%s", w);
    a->dict_mode = 1;
    a->dict_top = 0;
    a->dict_sel = 0;
    a->dict_nlines = 0;
    const char *lang = RD_LANGS[a->dict_lang % RD_LANG_COUNT].code;
    rd_dict_open(a, w, lang);
    const RdDict *d = (a->rd_word_idx >= 0 && a->rd_word_idx < a->rd_dc_n) ? &a->rd_dc[a->rd_word_idx] : NULL;
    if (d && d->state == 3)
        toast(a, T(a, "Connexion impossible"));
    else if (d && d->state == 2 && d->wiki_state != 1)
        toast(a, T(a, d->wiki_state == 3 ? "Wikipédia hors ligne" : "Mot introuvable"));
}

static void dict_build_text(App *a, char *out, size_t n)
{
    out[0] = '\0';
    if (a->rd_word_idx < 0 || a->rd_word_idx >= a->rd_dc_n)
        return;
    const RdDict *d = &a->rd_dc[a->rd_word_idx];
    if (d->state == 1) {
        size_t l = 0;
        if (d->def[0])
            l += (size_t)snprintf(out + l, n - l, "%s", d->def);
        if (d->example[0] && l + 12 < n)
            l += (size_t)snprintf(out + l, n - l, "\n\n%s %s", T(a, "Ex. :"), d->example);
        if (d->tr[0] && strcmp(d->tr, d->def) != 0 && l + 32 < n) {
            char head[64];
            snprintf(head, sizeof(head), T(a, "Traduction (%s)"), rd_lang_label(d->tr_lang));
            l += (size_t)snprintf(out + l, n - l, "\n\n%s\n%s", head, d->tr);
        }
    } else if (d->state == 2) {
        if (d->wiki_state == 1) {
            size_t l = 0;
            if (d->wtitle[0])
                l += (size_t)snprintf(out + l, n - l, "%s\n\n", d->wtitle);
            if (d->wdesc[0] && l + 4 < n)
                l += (size_t)snprintf(out + l, n - l, "%s\n\n", d->wdesc);
            if (d->wext[0] && l + 4 < n)
                snprintf(out + l, n - l, "%s", d->wext);
        } else {
            snprintf(out, n, "%s", T(a, d->wiki_state == 3 ? "Wikipédia hors ligne" : "Mot introuvable"));
        }
    } else {
        snprintf(out, n, "%s\n\n%s", T(a, "Connexion impossible"), T(a, "Activez le Wi-Fi dans les réglages."));
    }
}

static void draw_word_list(App *a, Gfx *g, const char (*words)[32], const char (*langs)[6], int n, int vis,
                           const char *empty_key)
{
    const Theme *t = theme(a);
    for (int row = 0; row < vis; row++) {
        int idx = a->dict_top + row;
        if (idx >= n)
            break;
        int y = CONTENT_TOP + row * CONTENT_H / vis;
        int h = CONTENT_TOP + (row + 1) * CONTENT_H / vis - y;
        int mid = y + h / 2;
        int sel = idx == a->dict_sel;
        uint8_t bg = sel ? t->sel_bg : t->bg;
        uint8_t ink = sel ? t->sel_ink : t->ink;
        uint8_t subc = sel ? t->sel_sub : t->sub;
        gfx_fill(g, 0, y, SCREEN_W, h, bg);
        gfx_text_ellipsis(g, F_BOLD, 22, 28, mid, 420, ink, words[idx]);
        gfx_text_ellipsis(g, F_REG, 15, 440, mid, 128, subc, rd_lang_label(langs[idx]));
        draw_chevron(g, 556, mid, subc);
        if (!sel)
            gfx_fill(g, 0, y + h - 1, SCREEN_W, 1, t->line);
    }
    draw_scrollbar(t, g, a->dict_top, n, vis, CONTENT_TOP, CONTENT_BOT);
    if (n == 0) {
        int tw = gfx_text_w(g, F_REG, 18, T(a, empty_key));
        gfx_text(g, F_REG, 18, (SCREEN_W - tw) / 2, CONTENT_TOP + 80, t->sub, T(a, empty_key));
    }
}

static void draw_lang_list(App *a, Gfx *g, const char *title, int cur)
{
    const Theme *t = theme(a);
    draw_heading(a, g, title, NULL);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    int vis = 8;
    for (int row = 0; row < vis; row++) {
        int idx = a->dict_top + row;
        if (idx >= RD_LANG_COUNT)
            break;
        int y = CONTENT_TOP + row * CONTENT_H / vis;
        int h = CONTENT_TOP + (row + 1) * CONTENT_H / vis - y;
        int mid = y + h / 2;
        int sel = idx == a->dict_sel;
        uint8_t bg = sel ? t->sel_bg : t->bg;
        uint8_t ink = sel ? t->sel_ink : t->ink;
        gfx_fill(g, 0, y, SCREEN_W, h, bg);
        gfx_text_ellipsis(g, idx == cur ? F_BOLD : F_REG, 21, 28, mid + 7, 470, ink, RD_LANGS[idx].name);
        if (idx == cur)
            draw_check(g, 534, mid - 13, 26, 1, ink, bg);
        if (!sel)
            gfx_fill(g, 0, y + h - 1, SCREEN_W, 1, t->line);
    }
    draw_scrollbar(t, g, a->dict_top, RD_LANG_COUNT, vis, CONTENT_TOP, CONTENT_BOT);
    if (a->toast[0])
        draw_toast(a, g);
}

#define DICT_MENU_ROWS 6

static void draw_dict_menu(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int x = 80, w = 440, header = 58, item_h = 48, pad = 14;
    int h = header + DICT_MENU_ROWS * item_h + pad;
    int y = (TAB_Y - h) / 2 + 20;
    gfx_fill(g, x, y, w, h, t->bg);
    gfx_frame(g, x, y, w, h, 3, t->ink);
    gfx_text(g, F_BOLD, 20, x + 24, y + 38, t->ink, T(a, "Dictionnaire"));
    gfx_fill(g, x + 16, y + header - 4, w - 32, 1, t->ink);
    int saved = 0;
    if (a->dict_word[0]) {
        saved = rd_vocab_find(a, a->dict_word, RD_LANGS[a->dict_lang % RD_LANG_COUNT].code) >= 0;
    }
    for (int i = 0; i < DICT_MENU_ROWS; i++) {
        int iy = y + header + i * item_h;
        int sel = i == a->dict_sel;
        if (sel)
            gfx_fill(g, x + 3, iy + 2, w - 6, item_h - 4, t->sel_bg);
        uint8_t ink = sel ? t->sel_ink : t->ink;
        uint8_t subc = sel ? t->sel_sub : t->sub;
        const char *lbl;
        if (i == 0) lbl = T(a, "Rechercher un mot…");
        else if (i == 1) lbl = T(a, "Langue");
        else if (i == 2) lbl = T(a, "Historique");
        else if (i == 3) lbl = T(a, "Vocabulaire");
        else if (i == 4) lbl = T(a, saved ? "Retirer du vocabulaire" : "Ajouter au vocabulaire");
        else lbl = T(a, "Retour");
        int vw = 0;
        const char *val = i == 1 ? RD_LANGS[a->dict_lang % RD_LANG_COUNT].name : "";
        if (val[0])
            vw = gfx_text_w(g, F_REG, 17, val);
        gfx_text_ellipsis(g, F_REG, 19, x + 24, iy + 31, w - 48 - (vw ? vw + 14 : 0), ink, lbl);
        if (vw)
            gfx_text(g, F_REG, 17, x + w - 24 - vw, iy + 31, subc, val);
    }
}

static void key_dict_app(App *a, Key k)
{
    if (a->dict_mode == 5) { /* menu */
        if (k == KEY_UP)
            a->dict_sel = (a->dict_sel + DICT_MENU_ROWS - 1) % DICT_MENU_ROWS;
        else if (k == KEY_DOWN)
            a->dict_sel = (a->dict_sel + 1) % DICT_MENU_ROWS;
        else if (k == KEY_BACK || k == KEY_MENU) {
            a->dict_mode = a->dict_return;
        } else if (k == KEY_SELECT) {
            int m = a->dict_sel;
            a->dict_sel = 0;
            a->dict_top = 0;
            if (m == 0) {
                a->dict_mode = a->dict_return;
                kbd_open(a, 9);
            } else if (m == 1) {
                a->dict_mode = 4;
                a->dict_sel = a->dict_lang % RD_LANG_COUNT;
                a->dict_top = a->dict_sel >= 8 ? a->dict_sel - 7 : 0;
            } else if (m == 2) {
                a->dict_mode = 2;
            } else if (m == 3) {
                a->dict_mode = 3;
            } else if (m == 4) {
                if (a->dict_word[0]) {
                    const char *lang = RD_LANGS[a->dict_lang % RD_LANG_COUNT].code;
                    int added = rd_vocab_toggle(a, a->dict_word, lang);
                    rd_store_save(a);
                    toast(a, T(a, added ? "Ajouté au vocabulaire" : "Retiré du vocabulaire"));
                    queue_action(a, added ? "vocab:add" : "vocab:remove");
                    a->dict_mode = a->dict_return;
                } else {
                    a->dict_mode = a->dict_return;
                }
            } else {
                a->dict_mode = a->dict_return;
            }
        }
        return;
    }
    if (a->dict_mode == 4) { /* language list */
        int vis = 8;
        if (k == KEY_UP)
            move_sel(&a->dict_sel, &a->dict_top, RD_LANG_COUNT, vis, -1);
        else if (k == KEY_DOWN)
            move_sel(&a->dict_sel, &a->dict_top, RD_LANG_COUNT, vis, 1);
        else if (k == KEY_SELECT && a->dict_sel >= 0 && a->dict_sel < RD_LANG_COUNT) {
            a->dict_lang = a->dict_sel;
            rd_store_save(a);
            toast(a, RD_LANGS[a->dict_lang].name);
            if (a->dict_word[0]) {
                a->rd_word_idx = rd_dict_ensure(a, a->dict_word, RD_LANGS[a->dict_lang].code);
                a->dict_nlines = 0;
                queue_action(a, "dict:lookup");
            }
            a->dict_mode = 5;
            a->dict_sel = 0;
            a->dict_top = 0;
        } else if (k == KEY_BACK) {
            a->dict_mode = 5;
            a->dict_sel = 0;
            a->dict_top = 0;
        }
        return;
    }
    if (a->dict_mode == 2 || a->dict_mode == 3) { /* history / vocabulary */
        int hist = a->dict_mode == 2;
        int n = hist ? a->rd_hist_n : a->rd_vocab_n;
        int vis = 7;
        if (k == KEY_UP)
            move_sel(&a->dict_sel, &a->dict_top, n, vis, -1);
        else if (k == KEY_DOWN)
            move_sel(&a->dict_sel, &a->dict_top, n, vis, 1);
        else if (k == KEY_SELECT && n > 0 && a->dict_sel >= 0 && a->dict_sel < n) {
            char w[32], lg[6];
            snprintf(w, sizeof(w), "%s", hist ? a->rd_hist_w[a->dict_sel] : a->rd_vocab_w[a->dict_sel]);
            snprintf(lg, sizeof(lg), "%s", hist ? a->rd_hist_l[a->dict_sel] : a->rd_vocab_l[a->dict_sel]);
            a->dict_lang = rd_lang_index(lg);
            snprintf(a->dict_word, sizeof(a->dict_word), "%s", w);
            a->dict_mode = 1;
            a->dict_sel = 0;
            a->dict_top = 0;
            a->dict_nlines = 0;
            a->rd_word_idx = rd_dict_ensure(a, w, lg);
            queue_action(a, "dict:lookup");
        } else if (k == KEY_BACK) {
            a->dict_mode = 0;
            a->dict_sel = 0;
            a->dict_top = 0;
        }
        return;
    }
    if (a->dict_mode == 1) { /* entry */
        if (k == KEY_UP) {
            if (a->dict_top > 0)
                a->dict_top--;
        } else if (k == KEY_DOWN) {
            if (a->dict_top + 16 < a->dict_nlines)
                a->dict_top++;
        } else if (k == KEY_PAGE_PREV) {
            a->dict_top -= 16;
            if (a->dict_top < 0)
                a->dict_top = 0;
        } else if (k == KEY_PAGE_NEXT) {
            if (a->dict_top + 16 < a->dict_nlines)
                a->dict_top += 16;
        } else if (k == KEY_SELECT) {
            kbd_open(a, 9);
        } else if (k == KEY_MENU) {
            a->dict_mode = 5;
            a->dict_sel = 0;
            a->dict_return = 1;
        } else if (k == KEY_BACK) {
            a->dict_mode = 0;
            a->dict_top = 0;
            a->dict_home_sel = 0;
        }
        return;
    }
    /* home: four selectable rows. */
    if (k == KEY_UP) {
        if (a->dict_home_sel > 0)
            a->dict_home_sel--;
    } else if (k == KEY_DOWN) {
        if (a->dict_home_sel < 3)
            a->dict_home_sel++;
    } else if (k == KEY_SELECT) {
        int h = a->dict_home_sel;
        if (h == 0) {
            kbd_open(a, 9);
        } else if (h == 1) {
            a->dict_mode = 4;
            a->dict_sel = a->dict_lang % RD_LANG_COUNT;
            a->dict_top = a->dict_sel >= 8 ? a->dict_sel - 7 : 0;
        } else if (h == 2) {
            a->dict_mode = 2;
            a->dict_sel = 0;
            a->dict_top = 0;
        } else {
            a->dict_mode = 3;
            a->dict_sel = 0;
            a->dict_top = 0;
        }
    } else if (k == KEY_MENU) {
        a->dict_mode = 5;
        a->dict_sel = 0;
        a->dict_return = 0;
    } else if (k == KEY_BACK) {
        a->open = OPEN_NONE;
        queue_action(a, "close");
    }
}

static void draw_dict_app(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    if (a->dict_mode == 4) {
        draw_lang_list(a, g, "Langue", a->dict_lang % RD_LANG_COUNT);
        return;
    }
    draw_heading_plain(a, g, "Dictionnaire", RD_LANGS[a->dict_lang % RD_LANG_COUNT].name);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    if (a->dict_mode == 2) {
        draw_word_list(a, g, (const char (*)[32])a->rd_hist_w, (const char (*)[6])a->rd_hist_l, a->rd_hist_n, 7,
                       "Aucun mot recherché");
        return;
    }
    if (a->dict_mode == 3) {
        draw_word_list(a, g, (const char (*)[32])a->rd_vocab_w, (const char (*)[6])a->rd_vocab_l, a->rd_vocab_n, 7,
                       "Aucun mot sauvegardé");
        return;
    }
    int dm = a->dict_mode == 5 ? a->dict_return : a->dict_mode;
    if (dm == 0) {
        int sel = a->dict_home_sel;
        int y = CONTENT_TOP + 8;
        if (sel == 0)
            draw_round_rect(g, 20, y, 560, 88, 14, 2, t->sel_bg, t->sel_bg);
        else
            draw_round_rect(g, 20, y, 560, 88, 14, 2, t->line, t->bar_bg);
        uint8_t ink = sel == 0 ? t->sel_ink : t->ink;
        uint8_t subc = sel == 0 ? t->sel_sub : t->sub;
        fill_circle(g, 56, y + 44, 11, ink);
        fill_circle(g, 56, y + 44, 7, sel == 0 ? t->sel_bg : t->bar_bg);
        gfx_fill(g, 61, y + 51, 12, 3, ink);
        gfx_text_ellipsis(g, F_BOLD, 21, 88, y + 40, 424, ink, T(a, "Rechercher un mot"));
        gfx_text_ellipsis(g, F_REG, 14, 88, y + 65, 424, subc, T(a, "Définitions en ligne et résumé Wikipédia."));
        draw_chevron(g, 554, y + 44, subc);
        static const char *const NAMES[3] = {"Langue", "Historique", "Vocabulaire"};
        char vals[3][32];
        snprintf(vals[0], sizeof(vals[0]), "%s", RD_LANGS[a->dict_lang % RD_LANG_COUNT].name);
        snprintf(vals[1], sizeof(vals[1]), "%d", a->rd_hist_n);
        snprintf(vals[2], sizeof(vals[2]), "%d", a->rd_vocab_n);
        for (int i = 0; i < 3; i++) {
            int ry = y + 102 + i * 78;
            int rs = sel == i + 1;
            if (rs)
                draw_round_rect(g, 20, ry, 560, 68, 12, 2, t->sel_bg, t->sel_bg);
            else
                draw_round_rect(g, 20, ry, 560, 68, 12, 2, t->line, t->bg);
            uint8_t i1 = rs ? t->sel_ink : t->ink;
            uint8_t i2 = rs ? t->sel_sub : t->sub;
            gfx_text_ellipsis(g, F_BOLD, 19, 36, ry + 42, 300, i1, T(a, NAMES[i]));
            int vw = gfx_text_w(g, F_REG, 16, vals[i]);
            gfx_text(g, F_REG, 16, 556 - vw, ry + 42, i2, vals[i]);
        }
        if (a->dict_mode == 5)
            draw_dict_menu(a, g);
        return;
    }
    /* entry */
    const RdDict *d = (a->rd_word_idx >= 0 && a->rd_word_idx < a->rd_dc_n) ? &a->rd_dc[a->rd_word_idx] : NULL;
    gfx_text_ellipsis(g, F_BOLD, 32, 24, 172, 552, t->ink, d ? d->word : a->dict_word);
    char sub[96] = "";
    if (d && d->state == 1) {
        size_t l = 0;
        if (d->pos[0])
            l += (size_t)snprintf(sub + l, sizeof(sub) - l, "%s", d->pos);
        if (d->phon[0] && l + 4 < sizeof(sub))
            l += (size_t)snprintf(sub + l, sizeof(sub) - l, "%s[%s]", l ? " · " : "", d->phon);
        if (l + 4 < sizeof(sub)) {
            const char *ln = RD_LANGS[a->dict_lang % RD_LANG_COUNT].name;
            snprintf(sub + l, sizeof(sub) - l, "%s%s", l ? " · " : "", ln);
        }
    }
    if (!sub[0])
        snprintf(sub, sizeof(sub), "%s", RD_LANGS[a->dict_lang % RD_LANG_COUNT].name);
    gfx_text_ellipsis(g, F_REG, 15, 24, 196, 552, t->sub, sub);
    gfx_fill(g, 24, 204, 552, 1, t->line);
    dict_build_text(a, dict_text, sizeof(dict_text));
    int n = draw_wrapped_view(a, g, dict_text, 17, 24, 214, 544, 27, 16, a->dict_top, 0, 0);
    a->dict_nlines = n;
    if (a->dict_top > n - 1 && n > 0)
        a->dict_top = n - 1;
    if (a->dict_top < 0)
        a->dict_top = 0;
    draw_scrollbar(t, g, a->dict_top, n, 16, 210, CONTENT_BOT - 8);
    if (a->dict_mode == 5)
        draw_dict_menu(a, g);
}

/* ---- translator app ---- */

#define TR_MENU_ROWS 6

static void translate_app_run(App *a, const char *text)
{
    char in[200];
    snprintf(in, sizeof(in), "%s", text ? text : "");
    br_trim(in);
    if (!in[0]) {
        toast(a, T(a, "Texte vide"));
        return;
    }
    snprintf(a->tr_in, sizeof(a->tr_in), "%s", in);
    a->tr_out[0] = '\0';
    a->tr_err = 0;
    a->tr_top = 0;
    a->tr_nlines = 0;
    if (a->tr_src == a->tr_tgt) {
        snprintf(a->tr_out, sizeof(a->tr_out), "%s", a->tr_in);
        return;
    }
    if (!rd_online(a)) {
        a->tr_err = 1;
        toast(a, T(a, "Hors ligne : activez le Wi-Fi"));
        return;
    }
    rd_busy_begin(a, T(a, "Traduction en cours…"));
    int provider = 0;
    int ok = rd_net_translate(a->tr_in, RD_LANGS[a->tr_src % RD_LANG_COUNT].code,
                              RD_LANGS[a->tr_tgt % RD_LANG_COUNT].code, a->tr_out, sizeof(a->tr_out), &provider);
    rd_busy_end(a);
    if (!ok) {
        a->tr_err = 1;
        a->tr_out[0] = '\0';
        toast(a, T(a, "Traduction impossible"));
    } else {
        queue_action(a, "translate:done");
    }
}

static void draw_tr_menu(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int x = 70, w = 460, header = 58, item_h = 48, pad = 14;
    int h = header + TR_MENU_ROWS * item_h + pad;
    int y = (TAB_Y - h) / 2 + 20;
    gfx_fill(g, x, y, w, h, t->bg);
    gfx_frame(g, x, y, w, h, 3, t->ink);
    gfx_text(g, F_BOLD, 20, x + 24, y + 38, t->ink, T(a, "Traducteur"));
    gfx_fill(g, x + 16, y + header - 4, w - 32, 1, t->ink);
    for (int i = 0; i < TR_MENU_ROWS; i++) {
        int iy = y + header + i * item_h;
        int sel = i == a->tr_sel;
        if (sel)
            gfx_fill(g, x + 3, iy + 2, w - 6, item_h - 4, t->sel_bg);
        uint8_t ink = sel ? t->sel_ink : t->ink;
        uint8_t subc = sel ? t->sel_sub : t->sub;
        static const char *const LBL[TR_MENU_ROWS] = {"Saisir un texte…", "Langue source", "Langue cible",
                                                      "Inverser les langues", "Effacer le texte", "Retour"};
        const char *val = i == 1 ? RD_LANGS[a->tr_src % RD_LANG_COUNT].name
                          : i == 2 ? RD_LANGS[a->tr_tgt % RD_LANG_COUNT].name : "";
        int vw = val[0] ? gfx_text_w(g, F_REG, 17, val) : 0;
        gfx_text_ellipsis(g, F_REG, 19, x + 24, iy + 31, w - 48 - (vw ? vw + 14 : 0), ink, T(a, LBL[i]));
        if (vw)
            gfx_text(g, F_REG, 17, x + w - 24 - vw, iy + 31, subc, val);
    }
}

static void key_translate_app(App *a, Key k)
{
    if (a->tr_mode == 3) { /* menu */
        if (k == KEY_UP)
            a->tr_sel = (a->tr_sel + TR_MENU_ROWS - 1) % TR_MENU_ROWS;
        else if (k == KEY_DOWN)
            a->tr_sel = (a->tr_sel + 1) % TR_MENU_ROWS;
        else if (k == KEY_BACK || k == KEY_MENU) {
            a->tr_mode = 0;
            a->tr_sel = 0;
        } else if (k == KEY_SELECT) {
            int m = a->tr_sel;
            a->tr_sel = 0;
            if (m == 0) {
                a->tr_mode = 0;
                a->tr_focus = 2;
                kbd_open(a, 10);
            } else if (m == 1) {
                a->tr_mode = 1;
                a->tr_sel = a->tr_src;
                a->tr_top = a->tr_sel >= 8 ? a->tr_sel - 7 : 0;
            } else if (m == 2) {
                a->tr_mode = 2;
                a->tr_sel = a->tr_tgt;
                a->tr_top = a->tr_sel >= 8 ? a->tr_sel - 7 : 0;
            } else if (m == 3) {
                int sw = a->tr_src;
                a->tr_src = a->tr_tgt;
                a->tr_tgt = sw;
                rd_store_save(a);
                a->tr_mode = 0;
                if (a->tr_in[0])
                    translate_app_run(a, a->tr_in);
            } else if (m == 4) {
                a->tr_in[0] = '\0';
                a->tr_out[0] = '\0';
                a->tr_err = 0;
                a->tr_top = 0;
                a->tr_mode = 0;
            } else {
                a->tr_mode = 0;
            }
        }
        return;
    }
    if (a->tr_mode == 1 || a->tr_mode == 2) { /* language list */
        int vis = 8;
        int which = a->tr_mode;
        if (k == KEY_UP)
            move_sel(&a->tr_sel, &a->tr_top, RD_LANG_COUNT, vis, -1);
        else if (k == KEY_DOWN)
            move_sel(&a->tr_sel, &a->tr_top, RD_LANG_COUNT, vis, 1);
        else if (k == KEY_SELECT && a->tr_sel >= 0 && a->tr_sel < RD_LANG_COUNT) {
            if (which == 1)
                a->tr_src = a->tr_sel;
            else
                a->tr_tgt = a->tr_sel;
            rd_store_save(a);
            toast(a, RD_LANGS[a->tr_sel].name);
            a->tr_mode = 0;
            a->tr_focus = which == 1 ? 0 : 1;
            a->tr_sel = 0;
            if (a->tr_in[0])
                translate_app_run(a, a->tr_in);
        } else if (k == KEY_BACK) {
            a->tr_mode = 0;
            a->tr_sel = 0;
            a->tr_top = 0;
        }
        return;
    }
    /* Main screen: Up / Down moves the focus between the four zones:
     * source language, target language, source text and translation.
     * Left / Right never change a language: Select opens the language list. */
    if (a->tr_focus < 0 || a->tr_focus > 3)
        a->tr_focus = 0;
    if (k == KEY_UP) {
        if (a->tr_focus > 0)
            a->tr_focus--;
    } else if (k == KEY_DOWN) {
        if (a->tr_focus < 3)
            a->tr_focus++;
    } else if (k == KEY_LEFT || k == KEY_RIGHT) {
        /* Navigation stays intact: a side press on a language chip does nothing. */
        return;
    } else if (k == KEY_SELECT) {
        if (a->tr_focus == 0) {
            a->tr_mode = 1;
            a->tr_sel = a->tr_src;
            a->tr_top = a->tr_sel >= 8 ? a->tr_sel - 7 : 0;
        } else if (a->tr_focus == 1) {
            a->tr_mode = 2;
            a->tr_sel = a->tr_tgt;
            a->tr_top = a->tr_sel >= 8 ? a->tr_sel - 7 : 0;
        } else if (a->tr_focus == 2) {
            kbd_open(a, 10);
        } else if (a->tr_out[0]) {
            app_set_clipboard(a->tr_out);
            toast(a, T(a, "Traduction copiée"));
            queue_action(a, "translate:copy");
        } else {
            toast(a, T(a, "Aucune traduction"));
        }
    } else if (k == KEY_MENU) {
        a->tr_mode = 3;
        a->tr_sel = 0;
    } else if (k == KEY_PAGE_PREV) {
        a->tr_top -= 13;
        if (a->tr_top < 0)
            a->tr_top = 0;
    } else if (k == KEY_PAGE_NEXT) {
        if (a->tr_top + 13 < a->tr_nlines)
            a->tr_top += 13;
    } else if (k == KEY_BACK) {
        a->open = OPEN_NONE;
        queue_action(a, "close");
    }
}

static void draw_translate_app(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    if (a->tr_mode == 1 || a->tr_mode == 2) {
        int saved_lang = a->dict_lang, saved_sel = a->dict_sel, saved_top = a->dict_top;
        a->dict_lang = a->tr_mode == 1 ? a->tr_src : a->tr_tgt;
        a->dict_sel = a->tr_sel;
        a->dict_top = a->tr_top;
        draw_lang_list(a, g, a->tr_mode == 1 ? "Langue source" : "Langue cible", a->dict_lang);
        a->dict_lang = saved_lang;
        a->dict_sel = saved_sel;
        a->dict_top = saved_top;
        return;
    }
    int f = a->tr_focus < 0 || a->tr_focus > 3 ? 0 : a->tr_focus;
    char sub[96];
    snprintf(sub, sizeof(sub), "%s > %s", RD_LANGS[a->tr_src % RD_LANG_COUNT].name,
             RD_LANGS[a->tr_tgt % RD_LANG_COUNT].name);
    draw_heading_plain(a, g, "Traducteur", sub);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    /* Two language chips; the focused one is inverted in black. */
    char chip[96];
    for (int i = 0; i < 2; i++) {
        int cx = i == 0 ? 16 : 314, cw = 270;
        int on = f == i;
        if (on)
            draw_round_rect(g, cx, CONTENT_TOP + 4, cw, 42, 21, 2, t->sel_bg, t->sel_bg);
        else
            draw_round_rect(g, cx, CONTENT_TOP + 4, cw, 42, 21, 2, t->line, t->bar_bg);
        snprintf(chip, sizeof(chip), "%s : %s", T(a, i == 0 ? "Source" : "Cible"),
                 RD_LANGS[(i == 0 ? a->tr_src : a->tr_tgt) % RD_LANG_COUNT].name);
        gfx_text_ellipsis(g, F_BOLD, 16, cx + 18, CONTENT_TOP + 31, cw - 36, on ? t->sel_ink : t->ink, chip);
    }
    /* Source text box, outlined in black when focused. */
    int sf = f == 2;
    draw_round_rect(g, 24, CONTENT_TOP + 54, 552, 94, 10, sf ? 3 : 2, sf ? t->sel_bg : t->line, t->bar_bg);
    if (a->tr_in[0]) {
        draw_wrapped_view(a, g, a->tr_in, 16, 38, CONTENT_TOP + 59, 524, 24, 3, 0, 0, 0);
    } else {
        gfx_text_ellipsis(g, F_REG, 17, 38, CONTENT_TOP + 106, 524, sf ? t->ink : t->sub, T(a, "Texte à traduire"));
    }
    /* Down arrow between the boxes. */
    int ax = SCREEN_W / 2, ay = CONTENT_TOP + 154;
    gfx_fill(g, ax - 1, ay, 2, 16, t->ink);
    gfx_line(g, ax - 7, ay + 9, ax, ay + 16, 2, t->ink);
    gfx_line(g, ax + 7, ay + 9, ax, ay + 16, 2, t->ink);
    /* Result box, outlined in black when focused. */
    int rf = f == 3;
    draw_round_rect(g, 24, CONTENT_TOP + 176, 552, 386, 10, rf ? 3 : 2, rf ? t->sel_bg : t->line, t->bg);
    if (a->tr_out[0]) {
        int n = draw_wrapped_view(a, g, a->tr_out, 17, 38, CONTENT_TOP + 183, 524, 26, 13, a->tr_top, 0, 0);
        a->tr_nlines = n;
        if (a->tr_top > n - 1 && n > 0)
            a->tr_top = n - 1;
    } else {
        const char *msg = a->tr_err ? T(a, "Traduction impossible") : T(a, "La traduction apparaîtra ici.");
        gfx_text_ellipsis(g, F_REG, 17, 38, CONTENT_TOP + 250, 524, t->sub, msg);
        a->tr_nlines = 0;
    }
    if (a->tr_nlines > 13)
        draw_scrollbar(t, g, a->tr_top, a->tr_nlines, 13, CONTENT_TOP + 180, CONTENT_BOT - 10);
    if (a->tr_mode == 3)
        draw_tr_menu(a, g);
}


/* ---- Wikipedia app ---- */

#define WIKI_MENU_ROWS 4

static char wiki_buf[48000];
static char wiki_text[24000];

static void wiki_app_search(App *a, const char *text)
{
    char q[64];
    snprintf(q, sizeof(q), "%s", text ? text : "");
    br_trim(q);
    if (!q[0]) {
        toast(a, T(a, "Recherche vide"));
        return;
    }
    snprintf(a->wiki_query, sizeof(a->wiki_query), "%s", q);
    if (!rd_online(a)) {
        toast(a, T(a, "Hors ligne : activez le Wi-Fi"));
        return;
    }
    rd_busy_begin(a, T(a, "Recherche sur Wikipédia…"));
    char enc[256], url[512];
    rd_url_encode(q, enc, sizeof(enc));
    snprintf(url, sizeof(url),
             "https://%s.wikipedia.org/w/api.php?action=query&list=search&srsearch=%s&srlimit=8&format=json&utf8=1",
             rd_api_code(RD_LANGS[a->wiki_lang % RD_LANG_COUNT].code), enc);
    int r = app_http_get(url, wiki_buf, (int)sizeof(wiki_buf));
    rd_busy_end(a);
    if (r < 0) {
        toast(a, T(a, "Connexion impossible"));
        return;
    }
    int n = 0;
    const char *p = wiki_buf;
    while (n < 10) {
        const char *tq = rd_json_str_at(p, "title");
        if (!tq)
            break;
        char tbuf[96];
        if (rd_json_decode(tq, tbuf, sizeof(tbuf))) {
            br_trim(tbuf);
            if (tbuf[0])
                snprintf(a->wiki_titles[n++], sizeof(a->wiki_titles[0]), "%s", tbuf);
        }
        p = tq + 1;
    }
    a->wiki_nresults = n;
    if (n == 0) {
        toast(a, T(a, "Aucun résultat"));
        a->wiki_mode = 0;
        return;
    }
    a->wiki_mode = 1;
    a->wiki_sel = 0;
    a->wiki_top = 0;
    a->wiki_top_sel = 0;
    queue_action(a, "wiki:search");
}

static void wiki_open_article(App *a, int idx)
{
    if (idx < 0 || idx >= a->wiki_nresults)
        return;
    if (!rd_online(a)) {
        toast(a, T(a, "Hors ligne : activez le Wi-Fi"));
        return;
    }
    char enc[256], url[512];
    rd_url_encode(a->wiki_titles[idx], enc, sizeof(enc));
    snprintf(url, sizeof(url),
             "https://%s.wikipedia.org/w/api.php?action=query&prop=extracts&explaintext=1&redirects=1&titles=%s&format=json&utf8=1",
             rd_api_code(RD_LANGS[a->wiki_lang % RD_LANG_COUNT].code), enc);
    rd_busy_begin(a, T(a, "Chargement de l'article…"));
    int r = app_http_get(url, wiki_buf, (int)sizeof(wiki_buf));
    rd_busy_end(a);
    if (r < 0) {
        toast(a, T(a, "Connexion impossible"));
        return;
    }
    wiki_text[0] = '\0';
    const char *ex = rd_json_str_at(wiki_buf, "extract");
    if (ex)
        rd_json_decode(ex, wiki_text, sizeof(wiki_text));
    br_trim(wiki_text);
    if (!wiki_text[0]) {
        toast(a, T(a, "Aucune page Wikipédia"));
        return;
    }
    snprintf(a->wiki_title, sizeof(a->wiki_title), "%s", a->wiki_titles[idx]);
    a->wiki_mode = 2;
    a->wiki_top = 0;
    a->wiki_nlines = 0;
    a->wiki_page = 0;
    a->wiki_pages = 0;
    queue_action(a, "wiki:article");
}

static void draw_wiki_menu(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int x = 90, w = 420, header = 58, item_h = 48, pad = 14;
    int h = header + WIKI_MENU_ROWS * item_h + pad;
    int y = (TAB_Y - h) / 2 + 20;
    gfx_fill(g, x, y, w, h, t->bg);
    gfx_frame(g, x, y, w, h, 3, t->ink);
    gfx_text(g, F_BOLD, 20, x + 24, y + 38, t->ink, T(a, "Wikipédia"));
    gfx_fill(g, x + 16, y + header - 4, w - 32, 1, t->ink);
    static const char *const LBL[WIKI_MENU_ROWS] = {"Rechercher un article…", "Langue", "Accueil", "Retour"};
    for (int i = 0; i < WIKI_MENU_ROWS; i++) {
        int iy = y + header + i * item_h;
        int sel = i == a->wiki_sel;
        if (sel)
            gfx_fill(g, x + 3, iy + 2, w - 6, item_h - 4, t->sel_bg);
        uint8_t ink = sel ? t->sel_ink : t->ink;
        uint8_t subc = sel ? t->sel_sub : t->sub;
        const char *val = i == 1 ? RD_LANGS[a->wiki_lang % RD_LANG_COUNT].name : "";
        int vw = val[0] ? gfx_text_w(g, F_REG, 17, val) : 0;
        gfx_text_ellipsis(g, F_REG, 19, x + 24, iy + 31, w - 48 - (vw ? vw + 14 : 0), ink, T(a, LBL[i]));
        if (vw)
            gfx_text(g, F_REG, 17, x + w - 24 - vw, iy + 31, subc, val);
    }
}

static void key_wiki_app(App *a, Key k)
{
    if (a->wiki_mode == 4) { /* menu */
        if (k == KEY_UP)
            a->wiki_sel = (a->wiki_sel + WIKI_MENU_ROWS - 1) % WIKI_MENU_ROWS;
        else if (k == KEY_DOWN)
            a->wiki_sel = (a->wiki_sel + 1) % WIKI_MENU_ROWS;
        else if (k == KEY_BACK || k == KEY_MENU) {
            a->wiki_mode = a->wiki_return;
            a->wiki_sel = 0;
        } else if (k == KEY_SELECT) {
            int m = a->wiki_sel;
            a->wiki_sel = 0;
            if (m == 0) {
                a->wiki_mode = a->wiki_return;
                kbd_open(a, 11);
            } else if (m == 1) {
                a->wiki_mode = 3;
                a->wiki_sel = a->wiki_lang % RD_LANG_COUNT;
                a->wiki_top = a->wiki_sel >= 8 ? a->wiki_sel - 7 : 0;
            } else if (m == 2) {
                a->wiki_mode = 0;
            } else {
                a->wiki_mode = a->wiki_return;
            }
        }
        return;
    }
    if (a->wiki_mode == 3) { /* language list */
        int vis = 8;
        if (k == KEY_UP)
            move_sel(&a->wiki_sel, &a->wiki_top, RD_LANG_COUNT, vis, -1);
        else if (k == KEY_DOWN)
            move_sel(&a->wiki_sel, &a->wiki_top, RD_LANG_COUNT, vis, 1);
        else if (k == KEY_SELECT && a->wiki_sel >= 0 && a->wiki_sel < RD_LANG_COUNT) {
            a->wiki_lang = a->wiki_sel;
            rd_store_save(a);
            toast(a, RD_LANGS[a->wiki_lang].name);
            a->wiki_mode = a->wiki_return < 0 ? 0 : 4;
            a->wiki_return = 0;
            a->wiki_sel = 0;
            a->wiki_top = 0;
        } else if (k == KEY_BACK) {
            a->wiki_mode = a->wiki_return < 0 ? 0 : 4;
            a->wiki_return = 0;
            a->wiki_sel = 0;
            a->wiki_top = 0;
        }
        return;
    }
    if (a->wiki_mode == 2) { /* article */
        if (k == KEY_UP) {
            if (a->wiki_top > 0)
                a->wiki_top--;
        } else if (k == KEY_DOWN) {
            if (a->wiki_top + 19 < a->wiki_nlines)
                a->wiki_top++;
        } else if (k == KEY_PAGE_PREV) {
            a->wiki_top -= 19;
            if (a->wiki_top < 0)
                a->wiki_top = 0;
        } else if (k == KEY_PAGE_NEXT) {
            if (a->wiki_top + 19 < a->wiki_nlines)
                a->wiki_top += 19;
        } else if (k == KEY_SELECT) {
            kbd_open(a, 11);
        } else if (k == KEY_MENU) {
            a->wiki_return = 2;
            a->wiki_mode = 4;
            a->wiki_sel = 0;
        } else if (k == KEY_BACK) {
            a->wiki_mode = a->wiki_nresults > 0 ? 1 : 0;
            a->wiki_top = 0;
        }
        return;
    }
    if (a->wiki_mode == 1) { /* results */
        int vis = 7;
        if (k == KEY_UP)
            move_sel(&a->wiki_sel, &a->wiki_top, a->wiki_nresults, vis, -1);
        else if (k == KEY_DOWN)
            move_sel(&a->wiki_sel, &a->wiki_top, a->wiki_nresults, vis, 1);
        else if (k == KEY_PAGE_PREV)
            move_sel(&a->wiki_sel, &a->wiki_top, a->wiki_nresults, vis, -vis);
        else if (k == KEY_PAGE_NEXT)
            move_sel(&a->wiki_sel, &a->wiki_top, a->wiki_nresults, vis, vis);
        else if (k == KEY_SELECT)
            wiki_open_article(a, a->wiki_sel);
        else if (k == KEY_MENU) {
            a->wiki_return = 1;
            a->wiki_mode = 4;
            a->wiki_sel = 0;
        } else if (k == KEY_BACK) {
            a->wiki_mode = 0;
        }
        return;
    }
    /* home: two selectable rows (search and language). */
    if (k == KEY_UP || k == KEY_DOWN) {
        a->wiki_sel = !a->wiki_sel;
    } else if (k == KEY_SELECT) {
        if (a->wiki_sel == 0) {
            kbd_open(a, 11);
        } else {
            a->wiki_return = -1;
            a->wiki_mode = 3;
            a->wiki_sel = a->wiki_lang % RD_LANG_COUNT;
            a->wiki_top = a->wiki_sel >= 8 ? a->wiki_sel - 7 : 0;
        }
    } else if (k == KEY_MENU) {
        a->wiki_return = 0;
        a->wiki_mode = 4;
        a->wiki_sel = 0;
    } else if (k == KEY_BACK) {
        a->open = OPEN_NONE;
        queue_action(a, "close");
    }
}

static void draw_wiki_app(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    if (a->wiki_mode == 3) {
        int saved_lang = a->dict_lang, saved_sel = a->dict_sel, saved_top = a->dict_top;
        a->dict_lang = a->wiki_lang % RD_LANG_COUNT;
        a->dict_sel = a->wiki_sel;
        a->dict_top = a->wiki_top;
        draw_lang_list(a, g, "Wikipédia", a->dict_lang);
        a->dict_lang = saved_lang;
        a->dict_sel = saved_sel;
        a->dict_top = saved_top;
        return;
    }
    int wm = a->wiki_mode == 4 ? a->wiki_return : a->wiki_mode;
    const char *lang = RD_LANGS[a->wiki_lang % RD_LANG_COUNT].name;
    if (wm == 2) {
        draw_heading_raw(a, g, a->wiki_title, lang, 552);
        gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
        int n = draw_wrapped_view(a, g, wiki_text, 16, 24, CONTENT_TOP + 4, 544, 26, 19, a->wiki_top, 0, 0);
        a->wiki_nlines = n;
        if (a->wiki_top > n - 1 && n > 0)
            a->wiki_top = n - 1;
        draw_scrollbar(t, g, a->wiki_top, n, 19, CONTENT_TOP + 4, CONTENT_BOT - 8);
        if (a->wiki_mode == 4)
            draw_wiki_menu(a, g);
        return;
    }
    draw_heading_plain(a, g, "Wikipédia", lang);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    if (wm == 1) {
        char line[160];
        snprintf(line, sizeof(line), "%s %s", T(a, "Résultats pour"), a->wiki_query);
        gfx_text_ellipsis(g, F_REG, 15, 24, CONTENT_TOP + 20, 552, t->sub, line);
        int vis = 7;
        int top = CONTENT_TOP + 36;
        for (int row = 0; row < vis; row++) {
            int idx = a->wiki_top + row;
            if (idx >= a->wiki_nresults)
                break;
            int y = top + row * (CONTENT_BOT - top) / vis;
            int h = top + (row + 1) * (CONTENT_BOT - top) / vis - y;
            int mid = y + h / 2;
            int sel = idx == a->wiki_sel && a->wiki_mode != 4;
            uint8_t bg = sel ? t->sel_bg : t->bg;
            uint8_t ink = sel ? t->sel_ink : t->ink;
            uint8_t subc = sel ? t->sel_sub : t->sub;
            gfx_fill(g, 0, y, SCREEN_W, h, bg);
            char num[16];
            snprintf(num, sizeof(num), "%d", idx + 1);
            fill_circle(g, 34, mid, 14, sel ? t->sel_sub : t->line);
            fill_circle(g, 34, mid, 12, sel ? t->sel_bg : t->bg);
            gfx_text(g, F_BOLD, 14, 34 - gfx_text_w(g, F_BOLD, 14, num) / 2, mid + 5, ink, num);
            gfx_text_ellipsis(g, F_BOLD, 20, 60, mid + 7, 470, ink, a->wiki_titles[idx]);
            draw_chevron(g, 556, mid, subc);
            if (!sel)
                gfx_fill(g, 24, y + h - 1, SCREEN_W - 48, 1, t->line);
        }
        draw_scrollbar(t, g, a->wiki_top, a->wiki_nresults, vis, top, CONTENT_BOT);
        if (a->wiki_mode == 4)
            draw_wiki_menu(a, g);
        return;
    }
    /* home: search card and language row. */
    int sel = a->wiki_sel;
    int y = CONTENT_TOP + 14;
    if (sel == 0)
        draw_round_rect(g, 20, y, 560, 104, 14, 2, t->sel_bg, t->sel_bg);
    else
        draw_round_rect(g, 20, y, 560, 104, 14, 2, t->line, t->bar_bg);
    uint8_t ink = sel == 0 ? t->sel_ink : t->ink;
    uint8_t subc = sel == 0 ? t->sel_sub : t->sub;
    draw_round_rect(g, 36, y + 24, 56, 56, 12, 2, ink, sel == 0 ? t->sel_bg : t->bar_bg);
    int ww = gfx_text_w(g, F_SERIF, 34, "W");
    gfx_text(g, F_SERIF, 34, 64 - ww / 2, y + 62, ink, "W");
    gfx_text_ellipsis(g, F_BOLD, 21, 108, y + 44, 424, ink, T(a, "Rechercher un article…"));
    gfx_text_ellipsis(g, F_REG, 14, 108, y + 68, 424, subc, T(a, "Articles et résumés Wikipédia"));
    draw_chevron(g, 554, y + 52, subc);
    int ly = y + 120;
    int ls = sel == 1;
    if (ls)
        draw_round_rect(g, 20, ly, 560, 72, 14, 2, t->sel_bg, t->sel_bg);
    else
        draw_round_rect(g, 20, ly, 560, 72, 14, 2, t->line, t->bg);
    uint8_t i1 = ls ? t->sel_ink : t->ink;
    uint8_t i2 = ls ? t->sel_sub : t->sub;
    gfx_text_ellipsis(g, F_BOLD, 19, 36, ly + 44, 280, i1, T(a, "Langue"));
    int lw = gfx_text_w(g, F_REG, 17, lang);
    gfx_text(g, F_REG, 17, 556 - lw, ly + 44, i2, lang);
    if (a->wiki_mode == 4)
        draw_wiki_menu(a, g);
}

/* ==== Bibliothèque en ligne : Z-Library (EAPI) ==== */

#define ZL_MAX 12
#define ZL_VIS 5
#define ZL_THUMB_W 56
#define ZL_THUMB_H 80
#define ZL_COVER_W 220
#define ZL_COVER_H 316

typedef struct {
    char id[16], hash[64], title[200], author[110], cover[420], ext[10], lang[28], dl[200];
    char desc[6000];
    int year, pages;
} ZlBook;

static const char *const ZL_DOMAINS[] = {
    "https://z-lib.gd", "https://z-lib.gl", "https://z-library.ec", "https://zlib.bz", "https://articles.sk",
};
#define ZL_NDOMAINS ((int)(sizeof(ZL_DOMAINS) / sizeof(ZL_DOMAINS[0])))

static ZlBook zl_books[ZL_MAX];
static int zl_n;
static uint8_t zl_thumbs[ZL_MAX][ZL_THUMB_W * ZL_THUMB_H];
static uint8_t zl_thumb_tried[ZL_MAX];
static ZlBook zl_detail;
static int zl_detail_valid;
static uint8_t zl_cover_bmp[ZL_COVER_W * ZL_COVER_H];
static char zl_cover_loaded[420];
static int zl_cover_ok;
static char zl_dom[64] = "https://z-lib.gd";
static char zl_resp[140000];

static void zl_build_cookies(const App *a, char *out, size_t n)
{
    if (a->zl_uid[0] && a->zl_key[0])
        snprintf(out, n, "remix_userid=%s; remix_userkey=%s", a->zl_uid, a->zl_key);
    else
        out[0] = '\0';
}

/* Strips HTML tags and decodes entities from a Z-Library description. */
static void zl_plain_text(const char *in, char *out, size_t n)
{
    if (n == 0)
        return;
    out[0] = '\0';
    if (!in)
        return;
    static char tmp[8000];
    rd_html_unescape(in, tmp, sizeof(tmp));
    size_t o = 0;
    int in_tag = 0, space = 0;
    for (const char *p = tmp; *p && o + 2 < n; p++) {
        unsigned char c = (unsigned char)*p;
        if (c == '<') {
            if (!strncasecmp(p, "<br", 3) || !strncasecmp(p, "</p", 3) || !strncasecmp(p, "</div", 5))
                space = 2;
            in_tag = 1;
            continue;
        }
        if (in_tag) {
            if (c == '>')
                in_tag = 0;
            continue;
        }
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            if (o > 0 && out[o - 1] != ' ' && out[o - 1] != '\n')
                space = 1;
            continue;
        }
        if (space == 2) {
            if (o > 0 && out[o - 1] != '\n' && o + 2 < n)
                out[o++] = '\n';
        } else if (space == 1) {
            if (o > 0 && out[o - 1] != ' ' && out[o - 1] != '\n' && o + 2 < n)
                out[o++] = ' ';
        }
        space = 0;
        out[o++] = (char)c;
    }
    while (o > 0 && (out[o - 1] == ' ' || out[o - 1] == '\n'))
        o--;
    out[o] = '\0';
}

static int zl_json_num(const char *json, const char *key, double *out)
{
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    size_t pl = strlen(pat);
    const char *p = json;
    while ((p = strstr(p, pat)) != NULL) {
        const char *q = p + pl;
        while (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n')
            q++;
        if (*q == ':') {
            q++;
            while (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n')
                q++;
            if ((*q >= '0' && *q <= '9') || *q == '-') {
                if (out)
                    *out = strtod(q, NULL);
                return 1;
            }
        }
        p += pl;
    }
    return 0;
}

/* Reads one JSON book object into b. Returns 1 when it has an id and a title. */
static int zl_parse_book(const char *obj, ZlBook *b)
{
    memset(b, 0, sizeof(*b));
    double v = 0;
    if (zl_json_num(obj, "id", &v))
        snprintf(b->id, sizeof(b->id), "%.0f", v);
    char raw[8000];
    if (rd_json_str(obj, "hash", raw, sizeof(raw)))
        snprintf(b->hash, sizeof(b->hash), "%s", raw);
    if (!b->hash[0] && rd_json_str(obj, "url", raw, sizeof(raw))) {
        /* Recommendations and PAPI lists give the page URL (/book/<hash>/...). */
        const char *h = strstr(raw, "/book/");
        if (h) {
            h += 6;
            size_t o = 0;
            while (h[o] && h[o] != '/' && o + 1 < sizeof(b->hash)) {
                b->hash[o] = h[o];
                o++;
            }
            b->hash[o] = '\0';
        }
    }
    if (rd_json_str(obj, "title", raw, sizeof(raw))) {
        char dec[400];
        rd_html_unescape(raw, dec, sizeof(dec));
        snprintf(b->title, sizeof(b->title), "%s", dec);
    }
    if (rd_json_str(obj, "author", raw, sizeof(raw))) {
        char dec[300];
        rd_html_unescape(raw, dec, sizeof(dec));
        snprintf(b->author, sizeof(b->author), "%s", dec);
    }
    if (rd_json_str(obj, "cover", raw, sizeof(raw)))
        snprintf(b->cover, sizeof(b->cover), "%s", raw);
    if (rd_json_str(obj, "extension", raw, sizeof(raw))) {
        size_t o = 0;
        for (const char *p = raw; *p && o + 1 < sizeof(b->ext); p++)
            if (isalnum((unsigned char)*p))
                b->ext[o++] = (char)tolower((unsigned char)*p);
        b->ext[o] = '\0';
    }
    if (rd_json_str(obj, "language", raw, sizeof(raw)))
        snprintf(b->lang, sizeof(b->lang), "%s", raw);
    if (rd_json_str(obj, "dl", raw, sizeof(raw)))
        snprintf(b->dl, sizeof(b->dl), "%s", raw);
    if (rd_json_str(obj, "description", raw, sizeof(raw)))
        zl_plain_text(raw, b->desc, sizeof(b->desc));
    if (zl_json_num(obj, "year", &v))
        b->year = (int)v;
    if (zl_json_num(obj, "pages", &v))
        b->pages = (int)v;
    return b->id[0] && b->title[0];
}

/* Parses the "books": [ ... ] array of a list response. */
static int zl_parse_books(const char *json)
{
    zl_n = 0;
    memset(zl_thumb_tried, 0, sizeof(zl_thumb_tried));
    const char *p = strstr(json, "\"books\"");
    if (!p)
        return 0;
    p = strchr(p, '[');
    if (!p)
        return 0;
    while (zl_n < ZL_MAX && (p = strchr(p, '{')) != NULL) {
        const char *e = p;
        int depth = 0, instr = 0, esc = 0;
        for (; *e; e++) {
            char c = *e;
            if (instr) {
                if (esc)
                    esc = 0;
                else if (c == '\\')
                    esc = 1;
                else if (c == '"')
                    instr = 0;
            } else if (c == '"') {
                instr = 1;
            } else if (c == '{') {
                depth++;
            } else if (c == '}') {
                depth--;
                if (depth == 0) {
                    e++;
                    break;
                }
            }
        }
        int len = (int)(e - p);
        if (len <= 1 || len >= 16000)
            break;
        char obj[16000];
        memcpy(obj, p, (size_t)len);
        obj[len] = '\0';
        if (!zl_parse_book(obj, &zl_books[zl_n]))
            break;
        zl_n++;
        p = e;
        if (!*p)
            break;
    }
    return zl_n;
}

/* Reads the value of an attribute (name="...") inside an HTML fragment. */
static int zl_html_attr(const char *s, const char *name, char *out, size_t n)
{
    char pat[40];
    snprintf(pat, sizeof(pat), "%s=\"", name);
    const char *p = strstr(s, pat);
    if (!p) {
        out[0] = '\0';
        return 0;
    }
    p += strlen(pat);
    const char *e = strchr(p, '"');
    size_t l = e ? (size_t)(e - p) : strlen(p);
    if (l >= n)
        l = n - 1;
    memcpy(out, p, l);
    out[l] = '\0';
    return 1;
}

/* Reads the text of <div slot="...">text</div> inside an HTML fragment. */
static void zl_html_slot(const char *s, const char *slot, char *out, size_t n)
{
    char pat[40];
    snprintf(pat, sizeof(pat), "<div slot=\"%s\">", slot);
    const char *p = strstr(s, pat);
    if (!p || !(p = strstr(p, ">"))) {
        out[0] = '\0';
        return;
    }
    p++;
    const char *e = strstr(p, "</div>");
    if (!e) {
        out[0] = '\0';
        return;
    }
    char raw[500];
    size_t l = (size_t)(e - p);
    if (l >= sizeof(raw))
        l = sizeof(raw) - 1;
    memcpy(raw, p, l);
    raw[l] = '\0';
    rd_html_unescape(raw, out, n);
}

/* Parses the z-bookcard elements of the Z-Library web search page (/s/<query>).
 * The JSON search API refuses anonymous calls; the web page does not. The
 * href "/book/<hash>/<slug>.html" gives the hash used by the detail call. */
static int zl_parse_web(const char *html)
{
    zl_n = 0;
    memset(zl_thumb_tried, 0, sizeof(zl_thumb_tried));
    const char *p = html;
    while (zl_n < ZL_MAX && (p = strstr(p, "<z-bookcard")) != NULL) {
        const char *e = strstr(p, "</z-bookcard>");
        if (!e)
            break;
        char card[4096];
        size_t l = (size_t)(e - p);
        if (l >= sizeof(card))
            l = sizeof(card) - 1;
        memcpy(card, p, l);
        card[l] = '\0';
        p = e + strlen("</z-bookcard>");
        ZlBook *b = &zl_books[zl_n];
        memset(b, 0, sizeof(*b));
        zl_html_attr(card, "id", b->id, sizeof(b->id));
        char tmp[600];
        if (zl_html_attr(card, "extension", tmp, sizeof(tmp))) {
            size_t o = 0;
            for (const char *c = tmp; *c && o + 1 < sizeof(b->ext); c++)
                if (isalnum((unsigned char)*c))
                    b->ext[o++] = (char)tolower((unsigned char)*c);
            b->ext[o] = '\0';
        }
        if (zl_html_attr(card, "language", tmp, sizeof(tmp)))
            snprintf(b->lang, sizeof(b->lang), "%s", tmp);
        if (zl_html_attr(card, "year", tmp, sizeof(tmp)))
            b->year = atoi(tmp);
        if (zl_html_attr(card, "download", tmp, sizeof(tmp)))
            snprintf(b->dl, sizeof(b->dl), "%s", tmp);
        if (zl_html_attr(card, "data-src", tmp, sizeof(tmp)))
            snprintf(b->cover, sizeof(b->cover), "%s", tmp);
        if (zl_html_attr(card, "href", tmp, sizeof(tmp))) {
            const char *h = strstr(tmp, "/book/");
            if (h) {
                h += 6;
                size_t o = 0;
                while (h[o] && h[o] != '/' && o + 1 < sizeof(b->hash)) {
                    b->hash[o] = h[o];
                    o++;
                }
                b->hash[o] = '\0';
            }
        }
        char title[400] = "", author[300] = "";
        zl_html_slot(card, "title", title, sizeof(title));
        zl_html_slot(card, "author", author, sizeof(author));
        snprintf(b->title, sizeof(b->title), "%s", title);
        snprintf(b->author, sizeof(b->author), "%s", author);
        if (b->id[0] && b->title[0])
            zl_n++;
    }
    return zl_n;
}

/* Finds the page hash of one book id in a Z-Library web search page. PAPI lists
 * (favorites, downloads) only carry the numeric id, while the detail API call
 * needs the hash from the /book/<hash>/... link. */
static int zl_web_hash_for_id(const char *html, const char *id, char *out, size_t n)
{
    out[0] = '\0';
    const char *p = html;
    while (id[0] && (p = strstr(p, "<z-bookcard")) != NULL) {
        const char *e = strstr(p, "</z-bookcard>");
        if (!e)
            break;
        char card[4096];
        size_t l = (size_t)(e - p);
        if (l >= sizeof(card))
            l = sizeof(card) - 1;
        memcpy(card, p, l);
        card[l] = '\0';
        char cid[32] = "", href[400] = "";
        zl_html_attr(card, "id", cid, sizeof(cid));
        if (!strcmp(cid, id) && zl_html_attr(card, "href", href, sizeof(href))) {
            const char *h = strstr(href, "/book/");
            if (h) {
                h += 6;
                size_t o = 0;
                while (h[o] && h[o] != '/' && o + 1 < n) {
                    out[o] = h[o];
                    o++;
                }
                out[o] = '\0';
                return out[0] != '\0';
            }
        }
        p = e;
    }
    return 0;
}

/* Collects the numeric ids of the "books" array in a PAPI list response and
 * builds the JSON body {"bookIds":[...]} used by the recommendation call. */
static int zl_ids_body(const char *json, char *out, size_t outn, int max)
{
    char ids[700];
    size_t o = 0;
    ids[0] = '\0';
    int count = 0;
    const char *p = strstr(json, "\"books\"");
    if (p)
        p = strchr(p, '[');
    if (p)
        p++;
    while (p && count < max) {
        while (*p && *p != '{' && *p != ']')
            p++;
        if (*p != '{')
            break;
        const char *e = p;
        int depth = 0, instr = 0, esc = 0;
        for (; *e; e++) {
            char c = *e;
            if (instr) {
                if (esc)
                    esc = 0;
                else if (c == '\\')
                    esc = 1;
                else if (c == '"')
                    instr = 0;
            } else if (c == '"') {
                instr = 1;
            } else if (c == '{') {
                depth++;
            } else if (c == '}') {
                depth--;
                if (depth == 0) {
                    e++;
                    break;
                }
            }
        }
        int len = (int)(e - p);
        if (len <= 1 || len >= 16000)
            break;
        char obj[16000];
        memcpy(obj, p, (size_t)len);
        obj[len] = '\0';
        double v = 0;
        if (zl_json_num(obj, "id", &v) && v > 0) {
            char num[32];
            int nl = snprintf(num, sizeof(num), "%s%.0f", count ? "," : "", v);
            if (nl > 0 && o + (size_t)nl + 1 < sizeof(ids)) {
                memcpy(ids + o, num, (size_t)nl);
                o += (size_t)nl;
                ids[o] = '\0';
                count++;
            }
        }
        p = e;
        if (!*p)
            break;
    }
    snprintf(out, outn, "{\"bookIds\":[%s]}", ids);
    return count;
}

/* Calls the Z-Library API, trying the mirror domains in order. Returns the HTTP
 * status (200 with a JSON body on success, 401/403 when login is refused). */
static int zl_api_app(const App *a, const char *path, const char *method, const char *body, char *out, int outn)
{
    char cookies[256];
    zl_build_cookies(a, cookies, sizeof(cookies));
    int last = -1;
    for (int i = 0; i < ZL_NDOMAINS; i++) {
        char url[512];
        snprintf(url, sizeof(url), "%s%s", ZL_DOMAINS[i], path);
        int st = app_zl_api(url, method, body, cookies, out, outn);
        if (st == -2)
            return -1; /* deadline hit: the network is stalled, do not wait on every mirror */
        if (st <= 0)
            continue;
        last = st;
        if (st == 200) {
            snprintf(zl_dom, sizeof(zl_dom), "%s", ZL_DOMAINS[i]);
            return 200;
        }
        if (st == 401 || st == 403 || st == 404 || st == 429)
            return st;
    }
    return last;
}

static void zl_refresh_list(App *a)
{
    char path[640];
    zl_n = 0;
    a->zl_sel = 0;
    a->zl_top = 0;
    rd_busy_begin(a, T(a, "Chargement des livres…"));
    app_flush();
    int st = -1;
    if (a->zl_list == ZL_SRC_SEARCH) {
        char q[200];
        rd_url_encode(a->zl_query, q, sizeof(q));
        snprintf(path, sizeof(path), "/s/%s", q);
        st = zl_api_app(a, path, "GET", NULL, zl_resp, (int)sizeof(zl_resp));
    } else if (a->zl_list == ZL_SRC_RECO || a->zl_list == ZL_SRC_LIBRARY || a->zl_list == ZL_SRC_DOWNLOADS) {
        const char *seed = a->zl_list == ZL_SRC_LIBRARY     ? "/papi/user/related_books/favorites/50"
                         : a->zl_list == ZL_SRC_DOWNLOADS ? "/papi/user/related_books/download_history/50"
                                                          : "/papi/user/related_books/favorites/50";
        st = zl_api_app(a, seed, "GET", NULL, zl_resp, (int)sizeof(zl_resp));
        if (a->zl_list == ZL_SRC_RECO && st == 200) {
            char body[900];
            int nids = zl_ids_body(zl_resp, body, sizeof(body), 50);
            if (nids == 0) {
                /* No favorite yet: the download history seeds the selection. */
                st = zl_api_app(a, "/papi/user/related_books/download_history/50", "GET", NULL, zl_resp,
                                (int)sizeof(zl_resp));
                if (st == 200)
                    nids = zl_ids_body(zl_resp, body, sizeof(body), 50);
            }
            if (nids > 0)
                st = zl_api_app(a, "/papi/book/recommended/mosaic/30", "POST", body, zl_resp, (int)sizeof(zl_resp));
        }
    } else {
        snprintf(path, sizeof(path), "/eapi/book/most-popular?limit=%d&page=1", ZL_MAX);
        st = zl_api_app(a, path, "GET", NULL, zl_resp, (int)sizeof(zl_resp));
    }
    rd_busy_end(a);
    a->zl_loaded = 1;
    int got = 0;
    if (st == 200) {
        got = zl_parse_books(zl_resp);
        if (got <= 0 && (a->zl_list == ZL_SRC_POPULAR || a->zl_list == ZL_SRC_SEARCH))
            got = zl_parse_web(zl_resp);
    }
    if (st == 200 && got > 0) {
        a->zl_err = 0;
    } else if (st == 401 || st == 403) {
        /* Expired session: forget it so the menu asks for a new login. */
        a->zl_uid[0] = '\0';
        a->zl_key[0] = '\0';
        a->zl_cookie[0] = '\0';
        rd_store_save(a);
        a->zl_err = 3;
    } else {
        a->zl_err = st == 200 ? 2 : 1;
    }
    a->zl_sel = 0;
    a->zl_top = 0;
}

static void zl_ensure_loaded(App *a)
{
    if (!a->zl_loaded)
        zl_refresh_list(a);
}

static void zl_do_search(App *a, const char *text)
{
    char q[64];
    snprintf(q, sizeof(q), "%s", text ? text : "");
    char *s = q;
    while (*s == ' ')
        s++;
    if (s != q)
        memmove(q, s, strlen(s) + 1);
    size_t l = strlen(q);
    while (l > 0 && q[l - 1] == ' ')
        q[--l] = '\0';
    if (!q[0]) {
        toast(a, T(a, "Entrez un titre ou un auteur"));
        return;
    }
    snprintf(a->zl_query, sizeof(a->zl_query), "%s", q);
    a->zl_list = ZL_SRC_SEARCH;
    a->zl_loaded = 0;
    a->zl_mode = 0;
    a->zl_menu = 0;
    a->zl_pending_list = 0;
    zl_refresh_list(a);
}

/* Opens the detail screen of the selected book and fetches its full record. */
static void zl_open_detail(App *a)
{
    if (a->zl_sel < 0 || a->zl_sel >= zl_n)
        return;
    zl_detail = zl_books[a->zl_sel];
    zl_detail_valid = 1;
    if (!zl_detail.hash[0] && zl_detail.id[0]) {
        /* Favorites and downloads lists only carry the numeric id: find the page
         * hash of this book through the web search page, then call the API. */
        char q[240], spath[320];
        rd_url_encode(zl_detail.title, q, sizeof(q));
        snprintf(spath, sizeof(spath), "/s/%s", q);
        rd_busy_begin(a, T(a, "Chargement de la fiche…"));
        app_flush();
        int ws = zl_api_app(a, spath, "GET", NULL, zl_resp, (int)sizeof(zl_resp));
        if (ws == 200)
            zl_web_hash_for_id(zl_resp, zl_detail.id, zl_detail.hash, sizeof(zl_detail.hash));
        rd_busy_end(a);
    }
    if (!zl_detail.hash[0]) {
        zl_detail_valid = 0;
        toast(a, T(a, "Fiche indisponible"));
        return;
    }
    char path[160], alt[160] = "";
    if (strlen(zl_detail.hash) != 6) {
        /* Web search and recommendations carry the short page hash
         * (/book/<hash>/...): the API takes it alone and gives the full record
         * with the download hash. */
        snprintf(path, sizeof(path), "/eapi/book/%s", zl_detail.hash);
        if (zl_detail.id[0])
            snprintf(alt, sizeof(alt), "/eapi/book/%s/%s", zl_detail.id, zl_detail.hash);
    } else {
        snprintf(path, sizeof(path), "/eapi/book/%s/%s", zl_detail.id, zl_detail.hash);
        snprintf(alt, sizeof(alt), "/eapi/book/%s", zl_detail.hash);
    }
    rd_busy_begin(a, T(a, "Chargement de la fiche…"));
    app_flush();
    int st = zl_api_app(a, path, "GET", NULL, zl_resp, (int)sizeof(zl_resp));
    if (st != 200 && alt[0])
        st = zl_api_app(a, alt, "GET", NULL, zl_resp, (int)sizeof(zl_resp));
    rd_busy_end(a);
    if (st == 200) {
        const char *b = strstr(zl_resp, "\"book\"");
        if (b) {
            const char *ob = strchr(b, '{');
            if (ob) {
                ZlBook d;
                if (zl_parse_book(ob, &d)) {
                    if (!d.desc[0])
                        snprintf(d.desc, sizeof(d.desc), "%s", zl_detail.desc);
                    if (!d.cover[0])
                        snprintf(d.cover, sizeof(d.cover), "%s", zl_detail.cover);
                    if (!d.ext[0])
                        snprintf(d.ext, sizeof(d.ext), "%s", zl_detail.ext);
                    if (!d.lang[0])
                        snprintf(d.lang, sizeof(d.lang), "%s", zl_detail.lang);
                    if (!d.desc[0] && zl_detail.desc[0])
                        snprintf(d.desc, sizeof(d.desc), "%s", zl_detail.desc);
                    zl_detail = d;
                }
            }
        }
    }
    a->zl_mode = 1;
    a->zl_detail_sel = 0;
    a->zl_desc_top = 0;
    a->zl_desc_lines = 0;
}

static int zl_ext_ok(const char *ext)
{
    return !strcasecmp(ext, "epub") || !strcasecmp(ext, "txt");
}

static void zl_file_name(const ZlBook *b, char *out, size_t n)
{
    char id[16];
    size_t o = 0;
    for (const char *p = b->id; *p && o + 1 < sizeof(id); p++)
        if (*p >= '0' && *p <= '9')
            id[o++] = *p;
    id[o] = '\0';
    if (!id[0])
        snprintf(id, sizeof(id), "book");
    snprintf(out, n, "zl_%s.%s", id, b->ext[0] ? b->ext : "epub");
}

static int zl_find_downloaded(const App *a, const char *file)
{
    for (int i = 0; i < a->m.nbooks; i++)
        if (a->books[i].downloaded && !strcmp(a->books[i].file, file))
            return i;
    return -1;
}

static void zl_parse_cookie_string(App *a)
{
    const char *p = a->zl_cookie;
    const char *u = strstr(p, "remix_userid=");
    const char *k = strstr(p, "remix_userkey=");
    if (u && k) {
        char uid[32], key[64];
        size_t i = 0;
        u += 13;
        while (*u && *u != ';' && *u != ' ' && i + 1 < sizeof(uid))
            uid[i++] = *u++;
        uid[i] = '\0';
        i = 0;
        k += 14;
        while (*k && *k != ';' && *k != ' ' && i + 1 < sizeof(key))
            key[i++] = *k++;
        key[i] = '\0';
        if (uid[0] && key[0]) {
            snprintf(a->zl_uid, sizeof(a->zl_uid), "%s", uid);
            snprintf(a->zl_key, sizeof(a->zl_key), "%s", key);
            snprintf(a->zl_cookie, sizeof(a->zl_cookie), "remix_userid=%s; remix_userkey=%s", uid, key);
        }
    }
}

static void zl_after_login(App *a)
{
    snprintf(a->zl_cookie, sizeof(a->zl_cookie), "remix_userid=%s; remix_userkey=%s", a->zl_uid, a->zl_key);
    rd_store_save(a);
    toast(a, T(a, "Connexion réussie"));
    if (a->zl_pending_list) {
        /* Login asked by a personalized list: load it now. */
        int src = a->zl_pending_list;
        a->zl_pending_list = 0;
        a->zl_pending_dl = 0;
        a->zl_list = src;
        a->zl_loaded = 0;
        a->zl_mode = 0;
        zl_refresh_list(a);
        return;
    }
    a->zl_mode = 1;
    if (a->zl_pending_dl) {
        a->zl_pending_dl = 0;
        zl_add_current(a);
    }
}

static void zl_try_login(App *a)
{
    if (a->zl_cookie[0]) {
        zl_parse_cookie_string(a);
        if (a->zl_uid[0] && a->zl_key[0]) {
            zl_after_login(a);
            return;
        }
        toast(a, T(a, "Cookie invalide"));
        return;
    }
    if (!a->zl_email[0] || !a->zl_pass[0]) {
        toast(a, T(a, "Entrez votre e-mail et votre mot de passe"));
        return;
    }
    rd_store_save(a); /* the typed login stays on the Kindle for the next start */
    char e[240], p[240], body[560];
    rd_url_encode(a->zl_email, e, sizeof(e));
    rd_url_encode(a->zl_pass, p, sizeof(p));
    snprintf(body, sizeof(body), "email=%s&password=%s", e, p);
    rd_busy_begin(a, T(a, "Connexion en cours…"));
    app_flush();
    int st = zl_api_app(a, "/eapi/user/login", "POST", body, zl_resp, (int)sizeof(zl_resp));
    rd_busy_end(a);
    if (st == 200) {
        char key[64] = "", err[128] = "";
        rd_json_str(zl_resp, "remix_userkey", key, sizeof(key));
        double uid = 0;
        int has_uid = zl_json_num(zl_resp, "remix_userid", &uid);
        if (!has_uid)
            has_uid = zl_json_num(zl_resp, "id", &uid);
        if (key[0] && has_uid && uid > 0) {
            snprintf(a->zl_uid, sizeof(a->zl_uid), "%.0f", uid);
            snprintf(a->zl_key, sizeof(a->zl_key), "%s", key);
            zl_after_login(a);
            return;
        }
        if (rd_json_str(zl_resp, "error", err, sizeof(err)) && err[0])
            toast(a, err);
        else
            toast(a, T(a, "Connexion impossible"));
    } else {
        toast(a, T(a, "Connexion impossible"));
    }
}

/* Adds the book shown on the detail screen to Mes livres, or opens it when it
 * is already there. Asks for a Z-Library login first when no session exists. */
static void zl_add_current(App *a)
{
    if (!zl_detail_valid)
        return;
    char fname[64];
    zl_file_name(&zl_detail, fname, sizeof(fname));
    int have = zl_find_downloaded(a, fname);
    if (have >= 0) {
        a->zl_mode = 0;
        open_book(a, &a->books[have]);
        return;
    }
    if (!zl_ext_ok(zl_detail.ext)) {
        toast(a, T(a, "Format non pris en charge (EPUB ou TXT)"));
        return;
    }
    if (!a->zl_uid[0] || !a->zl_key[0]) {
        a->zl_pending_dl = 1;
        a->zl_mode = 2;
        a->zl_login_sel = 0;
        return;
    }
    char cookies[256];
    zl_build_cookies(a, cookies, sizeof(cookies));
    /* The EAPI file endpoint gives a fresh download link for this session; the
     * old /dl/ link kept in the book record is refused with HTTP 503. */
    char url[1400] = "";
    if (zl_detail.id[0] && zl_detail.hash[0]) {
        char path[200];
        snprintf(path, sizeof(path), "/eapi/book/%s/%s/file", zl_detail.id, zl_detail.hash);
        rd_busy_begin(a, T(a, "Préparation du téléchargement…"));
        app_flush();
        int fs = zl_api_app(a, path, "GET", NULL, zl_resp, (int)sizeof(zl_resp));
        rd_busy_end(a);
        if (fs == 401 || fs == 403 || fs == 503) {
            a->zl_uid[0] = '\0';
            a->zl_key[0] = '\0';
            a->zl_cookie[0] = '\0';
            rd_store_save(a);
            a->zl_pending_dl = 1;
            a->zl_mode = 2;
            a->zl_login_sel = 0;
            toast(a, T(a, "Connexion Z-Library requise ou expirée"));
            return;
        }
        if (fs == 200) {
            /* The signed download link is long (file name + signature): keep room. */
            char raw[1400] = "";
            if (rd_json_str(zl_resp, "downloadLink", raw, sizeof(raw)))
                br_trim(raw);
            if (raw[0]) {
                snprintf(url, sizeof(url), "%s", raw);
            } else {
                /* HTTP 200 with success:0 (daily limit, book unavailable): the
                 * session is fine, so do not fall back to the old /dl/ link. */
                char err[180] = "";
                if (rd_json_str(zl_resp, "error", err, sizeof(err)) && err[0])
                    toast(a, err);
                else
                    toast(a, T(a, "Téléchargement indisponible pour ce livre"));
                return;
            }
        } else if (fs > 0) {
            toast(a, T(a, "Téléchargement impossible"));
            return;
        }
    }
    if (!url[0] && zl_detail.dl[0]) {
        if (!strncmp(zl_detail.dl, "http", 4))
            snprintf(url, sizeof(url), "%s", zl_detail.dl);
        else
            snprintf(url, sizeof(url), "%s%s", zl_dom, zl_detail.dl);
    }
    if (!url[0]) {
        toast(a, T(a, "Téléchargement indisponible pour ce livre"));
        return;
    }
    if (url[0] == '/') {
        char full[460];
        snprintf(full, sizeof(full), "%s%s", zl_dom, url);
        snprintf(url, sizeof(url), "%s", full);
    }
    /* Send the session cookies only to the Z-Library mirror itself. */
    char dh[96], zh[96];
    br_site_of(url, dh, sizeof(dh));
    br_site_of(zl_dom, zh, sizeof(zh));
    char dlcookies[256] = "";
    if (!strcasecmp(dh, zh))
        snprintf(dlcookies, sizeof(dlcookies), "%s", cookies);
    int sz = 0;
    rd_busy_begin(a, T(a, "Téléchargement en cours…"));
    app_flush();
    int st = app_zl_download(url, fname, dlcookies, &sz);
    rd_busy_end(a);
    if (st == 200 && sz > 500) {
        if (a->m.nbooks >= MAX_BOOKS) {
            app_library_delete(fname);
            toast(a, T(a, "Bibliothèque pleine"));
            return;
        }
        char **ch = NULL;
        int cn = 0;
        if (!app_book_load(fname, &ch, NULL, &cn) || cn <= 0) {
            app_library_delete(fname);
            toast(a, T(a, "Fichier illisible"));
            return;
        }
        app_book_free(ch, cn);
        Book *nb = &a->books[a->m.nbooks];
        memset(nb, 0, sizeof(*nb));
        snprintf(nb->file, sizeof(nb->file), "%s", fname);
        snprintf(nb->title, sizeof(nb->title), "%s", zl_detail.title);
        snprintf(nb->author, sizeof(nb->author), "%s", zl_detail.author[0] ? zl_detail.author : T(a, "Auteur inconnu"));
        nb->english = !strcasecmp(zl_detail.lang, "english");
        nb->downloaded = 1;
        a->m.nbooks++;
        rebuild_order(a);
        rd_store_save(a);
        toast(a, T(a, "Livre ajouté à Mes livres"));
    } else if (st == 401 || st == 403 || st == 503) {
        toast(a, T(a, "Connexion Z-Library requise ou expirée"));
    } else {
        toast(a, T(a, "Téléchargement impossible"));
    }
}

static void zl_open_login(App *a)
{
    a->zl_pending_dl = 0;
    a->zl_pending_list = 0;
    a->zl_mode = 2;
    a->zl_login_sel = 0;
}

static void zl_logout(App *a)
{
    a->zl_uid[0] = '\0';
    a->zl_key[0] = '\0';
    a->zl_cookie[0] = '\0';
    a->zl_pending_list = 0;
    rd_store_save(a);
    if (a->zl_list != ZL_SRC_POPULAR) {
        /* Personalized lists need the account: back to the popular books. */
        a->zl_list = ZL_SRC_POPULAR;
        a->zl_loaded = 0;
        zl_refresh_list(a);
    }
    toast(a, T(a, "Déconnecté"));
}

/* Draws a small placeholder book when a cover image could not be loaded. */
static void draw_zl_cover_ph(Gfx *g, int x, int y, int w, int h, uint8_t ink, uint8_t bg)
{
    gfx_frame(g, x, y, w, h, 1, ink);
    if (w > 20 && h > 20)
        gfx_fill(g, x + w / 7, y, 2, h, ink);
    fill_circle(g, x + w / 2 + 3, y + h / 2, w > 60 ? 10 : 5, ink);
    fill_circle(g, x + w / 2 + 3, y + h / 2, w > 60 ? 8 : 3, bg);
}

static void draw_zl_menu(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    char items[7][48];
    snprintf(items[0], sizeof(items[0]), "%s", T(a, "Livres populaires"));
    snprintf(items[1], sizeof(items[1]), "%s", T(a, "Recommandations"));
    snprintf(items[2], sizeof(items[2]), "%s", T(a, "Ma bibliothèque"));
    snprintf(items[3], sizeof(items[3]), "%s", T(a, "Téléchargements"));
    snprintf(items[4], sizeof(items[4]), "%s", T(a, "Rechercher un livre"));
    snprintf(items[5], sizeof(items[5]), "%s", T(a, (a->zl_uid[0] && a->zl_key[0]) ? "Se déconnecter" : "Se connecter"));
    snprintf(items[6], sizeof(items[6]), "%s", T(a, "Retour"));
    int x = 50, w = 500, header = 54, item_h = 48, pad = 14;
    int h = header + 7 * item_h + pad;
    int y = (TAB_Y - h) / 2 + 10;
    gfx_fill(g, x, y, w, h, t->bg);
    gfx_frame(g, x, y, w, h, 3, t->ink);
    gfx_text(g, F_BOLD, 20, x + 24, y + 36, t->ink, T(a, "Bibliothèque"));
    gfx_fill(g, x + 16, y + header - 4, w - 32, 1, t->ink);
    for (int i = 0; i < 7; i++) {
        int iy = y + header + i * item_h;
        int sel = i == a->zl_menu_sel;
        if (sel)
            gfx_fill(g, x + 3, iy + 2, w - 6, item_h - 4, t->sel_bg);
        gfx_text_ellipsis(g, sel ? F_BOLD : F_REG, 19, x + 24, iy + 31, w - 48, sel ? t->sel_ink : t->ink,
                          items[i]);
    }
}

static void draw_library_online(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    if (a->zl_mode == 2) {
        draw_heading_plain(a, g, "Connexion", "Compte Z-Library");
        gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
        draw_wrap(g, F_REG, 15, 24, CONTENT_TOP + 22, 552, 22, 3, t->sub,
                  T(a, "Connectez-vous pour télécharger des livres. Le compte Z-Library est gratuit."));
        static const char *lbl[3] = {"E-mail", "Mot de passe", "Cookie (remix_userid, remix_userkey)"};
        const char *val[3] = {a->zl_email, a->zl_pass, a->zl_cookie};
        const char *ph[3] = {"Votre e-mail", "Votre mot de passe", "remix_userid=…; remix_userkey=…"};
        int ys[3] = {CONTENT_TOP + 96, CONTENT_TOP + 186, CONTENT_TOP + 276};
        int hs[3] = {48, 48, 72};
        for (int i = 0; i < 3; i++) {
            int sel = a->zl_login_sel == i;
            gfx_text(g, F_BOLD, 15, 24, ys[i] - 8, t->ink, T(a, lbl[i]));
            if (sel)
                draw_round_rect(g, 20, ys[i], 560, hs[i], 10, 2, t->sel_bg, t->sel_bg);
            else
                draw_round_rect(g, 20, ys[i], 560, hs[i], 10, 2, t->line, t->bar_bg);
            uint8_t ink = sel ? t->sel_ink : t->ink;
            uint8_t sub = sel ? t->sel_sub : t->muted;
            if (i == 1 && val[i][0]) {
                char mask[80];
                size_t vl = strlen(val[i]);
                if (vl > 26)
                    vl = 26;
                size_t o = 0;
                for (size_t k = 0; k < vl && o + 4 < sizeof(mask); k++)
                    o += (size_t)snprintf(mask + o, sizeof(mask) - o, "\xE2\x80\xA2");
                mask[o] = '\0';
                gfx_text_ellipsis(g, F_REG, 17, 36, ys[i] + (i == 2 ? 30 : 31), 528, ink, mask);
            } else if (val[i][0]) {
                int nlines = i == 2 && strlen(val[i]) > 70 ? 2 : 1;
                if (nlines == 1)
                    gfx_text_ellipsis(g, F_REG, 17, 36, ys[i] + 31, 528, ink, val[i]);
                else
                    draw_wrap(g, F_REG, 15, 36, ys[i] + 26, 528, 20, 2, ink, val[i]);
            } else {
                gfx_text_ellipsis(g, F_REG, 17, 36, ys[i] + (i == 2 ? 30 : 31), 528, sub, T(a, ph[i]));
            }
        }
        int by = CONTENT_TOP + 376;
        int bsel = a->zl_login_sel == 3;
        draw_round_rect(g, 20, by, 560, 52, 10, 2, t->sel_bg, bsel ? t->sel_bg : t->bar_bg);
        uint8_t bink = bsel ? t->sel_ink : t->ink;
        const char *bt = T(a, "Se connecter");
        gfx_text(g, F_BOLD, 19, 300 - gfx_text_w(g, F_BOLD, 19, bt) / 2, by + 34, bink, bt);
        int b2 = by + 68;
        int rsel = a->zl_login_sel == 4;
        draw_round_rect(g, 20, b2, 560, 48, 10, 2, rsel ? t->sel_bg : t->line, rsel ? t->sel_bg : t->bg);
        uint8_t rink = rsel ? t->sel_ink : t->ink;
        const char *rt = T(a, "Retour");
        gfx_text(g, F_REG, 18, 300 - gfx_text_w(g, F_REG, 18, rt) / 2, b2 + 31, rink, rt);
        if (a->zl_menu)
            draw_zl_menu(a, g);
        return;
    }
    if (a->zl_mode == 1 && zl_detail_valid) {
        draw_heading_plain(a, g, "Bibliothèque", "Fiche du livre");
        gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
        /* Big cover on the left. */
        int cx = 24, cy = 156, cw = 176, ch = 252;
        if (strcmp(zl_cover_loaded, zl_detail.cover) != 0) {
            snprintf(zl_cover_loaded, sizeof(zl_cover_loaded), "%s", zl_detail.cover);
            zl_cover_ok = 0;
            if (zl_detail.cover[0] && app_image_fetch(zl_detail.cover, zl_cover_bmp, ZL_COVER_W, ZL_COVER_H))
                zl_cover_ok = 1;
        }
        if (zl_cover_ok) {
            gfx_frame(g, cx - 1, cy - 1, cw + 2, ch + 2, 2, t->ink);
            gfx_blit(g, cx, cy, cw, ch, zl_cover_bmp, ZL_COVER_W, ZL_COVER_H);
        } else {
            draw_zl_cover_ph(g, cx, cy, cw, ch, t->ink, t->bar_bg);
        }
        /* Title, author and metadata on the right. */
        int tx = 218, tw = 358;
        int ty = 162;
        int tl = draw_wrap(g, F_BOLD, 21, tx, ty, tw, 26, 3, t->ink, zl_detail.title);
        int ay = ty + tl * 26 + 12;
        if (zl_detail.author[0])
            draw_wrap(g, F_REG, 16, tx, ay, tw, 21, 2, t->sub, zl_detail.author);
        int my = ay + 52;
        char meta[128];
        if (zl_detail.year > 0) {
            snprintf(meta, sizeof(meta), "%d", zl_detail.year);
            gfx_text(g, F_REG, 15, tx, my, t->sub, meta);
            my += 24;
        }
        if (zl_detail.lang[0]) {
            gfx_text_ellipsis(g, F_REG, 15, tx, my, tw, t->sub, zl_detail.lang);
            my += 24;
        }
        if (zl_detail.pages > 0) {
            char up[16], met2[96];
            size_t uo = 0;
            for (const char *p = zl_detail.ext; *p && uo + 1 < sizeof(up); p++)
                up[uo++] = (char)toupper((unsigned char)*p);
            up[uo] = '\0';
            snprintf(met2, sizeof(met2), "%s%s%d %s", up, up[0] ? " \xC2\xB7 " : "", zl_detail.pages, T(a, "pages"));
            gfx_text_ellipsis(g, F_REG, 15, tx, my, tw, t->sub, met2);
        } else if (zl_detail.ext[0]) {
            char up[16];
            size_t uo = 0;
            for (const char *p = zl_detail.ext; *p && uo + 1 < sizeof(up); p++)
                up[uo++] = (char)toupper((unsigned char)*p);
            up[uo] = '\0';
            gfx_text(g, F_REG, 15, tx, my, t->sub, up);
        }
        /* Description, scrollable with Up / Down. */
        gfx_fill(g, 24, 420, 552, 1, t->head_line);
        gfx_text(g, F_BOLD, 15, 24, 442, t->ink, T(a, "Description"));
        const char *desc = zl_detail.desc[0] ? zl_detail.desc : T(a, "Aucune description disponible.");
        int n = text_wrap(g, F_REG, 16, desc, 536, BR_LINE_MAX, wrap_off, wrap_len);
        a->zl_desc_lines = n;
        int dvis = 6, dtop = a->zl_desc_top;
        if (dtop > n - dvis)
            dtop = n - dvis;
        if (dtop < 0)
            dtop = 0;
        for (int r = 0; r < dvis; r++) {
            int idx = dtop + r;
            if (idx >= n)
                break;
            char line[520];
            text_line(line, sizeof(line), desc, idx);
            if (line[0])
                gfx_text_ellipsis(g, F_REG, 16, 24, 466 + r * 23, 536, t->ink, line);
        }
        if (n > dvis)
            draw_scrollbar(t, g, dtop, n, dvis, 450, 606);
        /* Two buttons: add/read and back. Left / Right moves the focus. */
        int fname_ok = 0;
        char fname[64];
        zl_file_name(&zl_detail, fname, sizeof(fname));
        fname_ok = zl_find_downloaded(a, fname) >= 0;
        int b0 = a->zl_detail_sel == 0, b1 = a->zl_detail_sel == 1;
        int by = 622, bh = 52;
        draw_round_rect(g, 20, by, 356, bh, 10, 2, t->sel_bg, b0 ? t->sel_bg : t->bar_bg);
        draw_round_rect(g, 392, by, 188, bh, 10, 2, b1 ? t->sel_bg : t->line, b1 ? t->sel_bg : t->bar_bg);
        const char *l0 = T(a, fname_ok ? "Lire le livre" : "Ajouter à la bibliothèque");
        const char *l1 = T(a, "Retour");
        gfx_text_ellipsis(g, F_BOLD, 18, 30, by + 33, 336, b0 ? t->sel_ink : t->ink, l0);
        gfx_text(g, F_BOLD, 18, 486 - gfx_text_w(g, F_BOLD, 18, l1) / 2, by + 33, b1 ? t->sel_ink : t->ink, l1);
        return;
    }

    /* List screen: heading, search bar and book rows with covers. */
    char sub[140];
    if (a->zl_list == ZL_SRC_SEARCH)
        snprintf(sub, sizeof(sub), "Z-Library \xC2\xB7 \xC2\xAB %s \xC2\xBB", a->zl_query);
    else if (a->zl_list == ZL_SRC_RECO)
        snprintf(sub, sizeof(sub), "Z-Library \xC2\xB7 %s", T(a, "Recommandations"));
    else if (a->zl_list == ZL_SRC_LIBRARY)
        snprintf(sub, sizeof(sub), "Z-Library \xC2\xB7 %s", T(a, "Ma bibliothèque"));
    else if (a->zl_list == ZL_SRC_DOWNLOADS)
        snprintf(sub, sizeof(sub), "Z-Library \xC2\xB7 %s", T(a, "Téléchargements"));
    else
        snprintf(sub, sizeof(sub), "Z-Library \xC2\xB7 %s", T(a, "Livres populaires"));
    draw_heading_plain(a, g, "Bibliothèque", sub);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    int sy = 150, sh = 42;
    int sfocus = a->zl_sel < 0 || (a->kbd && a->kbd_target == 16);
    if (sfocus)
        draw_round_rect(g, 20, sy, 560, sh, 9, 2, t->sel_bg, t->sel_bg);
    else
        draw_round_rect(g, 20, sy, 560, sh, 9, 2, t->line, t->bar_bg);
    uint8_t sink = sfocus ? t->sel_ink : t->ink;
    uint8_t ssub = sfocus ? t->sel_sub : t->muted;
    fill_circle(g, 44, sy + 19, 7, ssub);
    fill_circle(g, 44, sy + 19, 5, sfocus ? t->sel_bg : t->bar_bg);
    gfx_line(g, 49, sy + 25, 55, sy + 31, 2, ssub);
    if (a->zl_query[0] && a->zl_list == ZL_SRC_SEARCH)
        gfx_text_ellipsis(g, F_REG, 17, 68, sy + 27, 500, sink, a->zl_query);
    else
        gfx_text_ellipsis(g, F_REG, 17, 68, sy + 27, 500, ssub, T(a, "Rechercher un livre, un auteur…"));
    int top = 200, row_h = (TAB_Y - top) / ZL_VIS;
    if (a->zl_err) {
        const char *m = T(a, "Impossible de charger les livres");
        const char *m2 = T(a, "Vérifiez la connexion Wi-Fi puis réessayez");
        if (a->zl_err == 3) {
            m = T(a, "Connexion Z-Library requise");
            m2 = T(a, "Ouvrez le menu puis « Se connecter »");
        } else if (a->zl_err == 2 && a->zl_list == ZL_SRC_RECO) {
            m = T(a, "Aucune recommandation pour l’instant");
            m2 = T(a, "Ajoutez des livres à votre bibliothèque Z-Library");
        } else if (a->zl_err == 2 && a->zl_list == ZL_SRC_LIBRARY) {
            m = T(a, "Votre bibliothèque Z-Library est vide");
            m2 = T(a, "Ajoutez des livres depuis le site Z-Library");
        } else if (a->zl_err == 2 && a->zl_list == ZL_SRC_DOWNLOADS) {
            m = T(a, "Aucun téléchargement Z-Library");
            m2 = T(a, "Téléchargez un livre depuis la Bibliothèque");
        } else if (a->zl_err == 2) {
            m = T(a, "Aucun livre trouvé");
            m2 = T(a, "Essayez un autre titre ou auteur");
        }
        int mw = gfx_text_w(g, F_BOLD, 20, m);
        gfx_text(g, F_BOLD, 20, (SCREEN_W - mw) / 2, 380, t->ink, m);
        mw = gfx_text_w(g, F_REG, 15, m2);
        gfx_text(g, F_REG, 15, (SCREEN_W - mw) / 2, 410, t->sub, m2);
    } else if (!a->zl_loaded) {
        const char *m = T(a, "Chargement des livres…");
        int mw = gfx_text_w(g, F_BOLD, 20, m);
        gfx_text(g, F_BOLD, 20, (SCREEN_W - mw) / 2, 380, t->ink, m);
    }
    for (int r = 0; r < ZL_VIS; r++) {
        int idx = a->zl_top + r;
        if (idx >= zl_n)
            break;
        if (!zl_thumb_tried[idx]) {
            zl_thumb_tried[idx] = 1;
            if (zl_books[idx].cover[0])
                app_image_fetch(zl_books[idx].cover, zl_thumbs[idx], ZL_THUMB_W, ZL_THUMB_H);
        }
        int y = top + r * row_h;
        int sel = idx == a->zl_sel;
        uint8_t bg = sel ? t->sel_bg : t->bg;
        uint8_t ink = sel ? t->sel_ink : t->ink;
        uint8_t subc = sel ? t->sel_sub : t->sub;
        gfx_fill(g, 0, y, SCREEN_W, row_h, bg);
        int ix = 18, iy = y + 9, iw = 56, ih = 80;
        if (zl_thumbs[idx][0] || zl_thumbs[idx][ZL_THUMB_W * ZL_THUMB_H / 2])
            gfx_blit(g, ix, iy, iw, ih, zl_thumbs[idx], ZL_THUMB_W, ZL_THUMB_H);
        else
            draw_zl_cover_ph(g, ix, iy, iw, ih, ink, bg);
        gfx_frame(g, ix - 1, iy - 1, iw + 2, ih + 2, 1, sel ? t->sel_sub : t->line);
        gfx_text_ellipsis(g, F_BOLD, 19, 92, y + 36, 470, ink, zl_books[idx].title);
        if (zl_books[idx].author[0])
            gfx_text_ellipsis(g, F_REG, 15, 92, y + 60, 470, subc, zl_books[idx].author);
        char info[96];
        snprintf(info, sizeof(info), "%s%s%s", zl_books[idx].lang[0] ? zl_books[idx].lang : "",
                 zl_books[idx].ext[0] ? " \xC2\xB7 " : "", zl_books[idx].ext[0] ? zl_books[idx].ext : "");
        if (info[0])
            gfx_text_ellipsis(g, F_REG, 13, 92, y + 82, 470, subc, info);
        draw_chevron(g, 556, y + row_h / 2, subc);
        if (!sel)
            gfx_fill(g, 18, y + row_h - 1, SCREEN_W - 18, 1, t->line);
    }
    draw_scrollbar(t, g, a->zl_top, zl_n, ZL_VIS, top, CONTENT_BOT);
    if (a->zl_menu)
        draw_zl_menu(a, g);
}

static void key_library_online(App *a, Key k)
{
    if (a->zl_menu) {
        if (k == KEY_UP && a->zl_menu_sel > 0)
            a->zl_menu_sel--;
        else if (k == KEY_DOWN && a->zl_menu_sel < 6)
            a->zl_menu_sel++;
        else if (k == KEY_SELECT) {
            int c = a->zl_menu_sel;
            a->zl_menu = 0;
            if (c == 0) {
                a->zl_list = ZL_SRC_POPULAR;
                a->zl_loaded = 0;
                a->zl_mode = 0;
                zl_refresh_list(a);
            } else if (c >= 1 && c <= 3) {
                int src = c == 1 ? ZL_SRC_RECO : c == 2 ? ZL_SRC_LIBRARY : ZL_SRC_DOWNLOADS;
                a->zl_mode = 0;
                if (!a->zl_uid[0] || !a->zl_key[0]) {
                    /* Personalized list: log in first, then load the list. */
                    a->zl_pending_list = src;
                    a->zl_pending_dl = 0;
                    a->zl_mode = 2;
                    a->zl_login_sel = 0;
                } else {
                    a->zl_list = src;
                    a->zl_loaded = 0;
                    zl_refresh_list(a);
                }
            } else if (c == 4) {
                kbd_open(a, 16);
            } else if (c == 5) {
                if (a->zl_uid[0] && a->zl_key[0])
                    zl_logout(a);
                else
                    zl_open_login(a);
            }
        } else if (k == KEY_BACK || k == KEY_MENU)
            a->zl_menu = 0;
        return;
    }
    if (a->zl_mode == 2) {
        if (k == KEY_UP && a->zl_login_sel > 0)
            a->zl_login_sel--;
        else if (k == KEY_DOWN && a->zl_login_sel < 4)
            a->zl_login_sel++;
        else if (k == KEY_SELECT) {
            if (a->zl_login_sel == 0)
                kbd_open(a, 17);
            else if (a->zl_login_sel == 1)
                kbd_open(a, 18);
            else if (a->zl_login_sel == 2)
                kbd_open(a, 19);
            else if (a->zl_login_sel == 3)
                zl_try_login(a);
            else {
                a->zl_pending_dl = 0;
                a->zl_mode = a->zl_pending_list ? 0 : 1;
                a->zl_pending_list = 0;
            }
        } else if (k == KEY_BACK) {
            a->zl_pending_dl = 0;
            a->zl_mode = a->zl_pending_list ? 0 : 1;
            a->zl_pending_list = 0;
        }
        return;
    }
    if (a->zl_mode == 1) {
        if (k == KEY_UP) {
            if (a->zl_desc_top > 0)
                a->zl_desc_top--;
        } else if (k == KEY_DOWN) {
            if (a->zl_desc_top + 6 < a->zl_desc_lines)
                a->zl_desc_top++;
        } else if (k == KEY_LEFT || k == KEY_RIGHT) {
            a->zl_detail_sel = !a->zl_detail_sel;
        } else if (k == KEY_SELECT) {
            if (a->zl_detail_sel == 0)
                zl_add_current(a);
            else
                a->zl_mode = 0;
        } else if (k == KEY_BACK) {
            a->zl_mode = 0;
        }
        return;
    }
    if (k == KEY_UP) {
        if (a->zl_sel > 0) {
            a->zl_sel--;
            if (a->zl_sel < a->zl_top)
                a->zl_top = a->zl_sel;
        } else {
            a->zl_sel = -1; /* top of the list: the search bar */
        }
    } else if (k == KEY_DOWN) {
        if (a->zl_sel < 0) {
            a->zl_sel = 0; /* search bar -> first book */
            a->zl_top = 0;
        } else {
            if (a->zl_sel + 1 < zl_n)
                a->zl_sel++;
            if (a->zl_sel >= a->zl_top + ZL_VIS)
                a->zl_top = a->zl_sel - ZL_VIS + 1;
        }
    } else if (k == KEY_SELECT) {
        if (a->zl_sel < 0)
            kbd_open(a, 16); /* search bar: type a title or an author */
        else if (a->zl_err == 3) {
            /* Session expired / not logged in: ask for the login right away. */
            a->zl_pending_list = a->zl_list;
            a->zl_pending_dl = 0;
            a->zl_mode = 2;
            a->zl_login_sel = 0;
        } else if (zl_n > 0)
            zl_open_detail(a);
    } else if (k == KEY_MENU) {
        a->zl_menu = 1;
        a->zl_menu_sel = a->zl_list == ZL_SRC_RECO ? 1 : a->zl_list == ZL_SRC_LIBRARY ? 2
                          : a->zl_list == ZL_SRC_DOWNLOADS ? 3 : a->zl_list == ZL_SRC_SEARCH ? 4 : 0;
    } else if (k == KEY_RIGHT) {
        kbd_open(a, 16);
    } else if (k == KEY_BACK) {
        if (a->zl_list != ZL_SRC_POPULAR) {
            a->zl_list = ZL_SRC_POPULAR;
            a->zl_loaded = 0;
            zl_refresh_list(a);
        } else if (a->zl_sel < 0) {
            a->zl_sel = 0;
        }
    }
}

/* ---- wallpaper manager app ---- */

#define WP_MENU_ROWS 9

static const char *wp_mode_key(int mode)
{
    return mode == WP_DAILY ? "Chaque jour" : mode == WP_WEEKLY ? "Chaque semaine"
         : mode == WP_FIXED ? "Fixe" : "Chaque veille";
}

static void wp_set_mode(App *a, int mode)
{
    a->wp_mode = (WallpaperMode)mode;
    SV(a, CAT_SLEEP, S_ROTATION) = (uint8_t)mode;
    rd_store_save(a);
    queue_action(a, mode == WP_DAILY ? "wallpaper-mode:daily" : mode == WP_WEEKLY ? "wallpaper-mode:weekly"
                      : mode == WP_FIXED ? "wallpaper-mode:fixed" : "wallpaper-mode:every-sleep");
    toast(a, T(a, wp_mode_key(mode)));
}

static void draw_wp_menu(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int x = 50, w = 500, header = 58, item_h = 46, pad = 14;
    int h = header + WP_MENU_ROWS * item_h + pad;
    int y = (TAB_Y - h) / 2 + 20;
    gfx_fill(g, x, y, w, h, t->bg);
    gfx_frame(g, x, y, w, h, 3, t->ink);
    gfx_text(g, F_BOLD, 20, x + 24, y + 38, t->ink, T(a, "Fonds d’écran"));
    gfx_fill(g, x + 16, y + header - 4, w - 32, 1, t->ink);
    static const char *const LBL[WP_MENU_ROWS] = {"Mode", "Horloge", "Date", "Pourcentage de batterie",
                                                  "Nom de l’utilisateur", "Aperçu de l’écran de veille",
                                                  "Supprimer l’image", "Ajouter depuis les fichiers", "Retour"};
    int toggle[WP_MENU_ROWS] = {-1, S_CLOCK, S_DATE, S_BATTERY, S_NAME, -1, -1, -1, -1};
    for (int i = 0; i < WP_MENU_ROWS; i++) {
        int iy = y + header + i * item_h;
        int sel = i == a->wp_app_menu_sel;
        if (sel)
            gfx_fill(g, x + 3, iy + 2, w - 6, item_h - 4, t->sel_bg);
        uint8_t ink = sel ? t->sel_ink : t->ink;
        uint8_t subc = sel ? t->sel_sub : t->sub;
        uint8_t bg = sel ? t->sel_bg : t->bg;
        if (toggle[i] >= 0) {
            gfx_text_ellipsis(g, F_BOLD, 18, x + 22, iy + 30, w - 90, ink, T(a, LBL[i]));
            draw_check(g, x + w - 44, iy + item_h / 2 - 13, 26, SV(a, CAT_SLEEP, toggle[i]) ? 1 : 0, ink, bg);
        } else if (i == 0) {
            const char *v = T(a, wp_mode_key(a->wp_mode));
            int vw = gfx_text_w(g, F_REG, 17, v);
            gfx_text_ellipsis(g, F_BOLD, 18, x + 22, iy + 30, w - 60 - vw - 12, ink, T(a, LBL[i]));
            gfx_text(g, F_REG, 17, x + w - 22 - vw, iy + 30, subc, v);
        } else {
            gfx_text_ellipsis(g, F_BOLD, 18, x + 22, iy + 30, w - 44, ink, T(a, LBL[i]));
        }
    }
}

static void wp_sync_list(App *a)
{
    for (int i = 0; i < MAX_WALLPAPERS; i++) {
        a->wallpapers[i] = NULL;
        a->wp_thumbs[i] = NULL;
        a->m.wallpapers[i] = NULL;
        a->m.wallpaper_thumbs[i] = NULL;
    }
    int n = app_wallpapers_reload(a->wallpapers, a->wp_thumbs, MAX_WALLPAPERS);
    if (n > MAX_WALLPAPERS)
        n = MAX_WALLPAPERS;
    for (int i = 0; i < n; i++) {
        a->m.wallpapers[i] = a->wallpapers[i];
        a->m.wallpaper_thumbs[i] = a->wp_thumbs[i];
    }
    a->n_wallpapers = n;
    a->m.n_wallpapers = n;
    if (a->wp_app_sel >= n)
        a->wp_app_sel = n > 0 ? n - 1 : 0;
    if (a->wp_app_sel < 0)
        a->wp_app_sel = 0;
    if (a->wp_index >= n)
        a->wp_index = -1;
}

static int wp_delete_current(App *a)
{
    int n = a->n_wallpapers;
    int idx = a->wp_app_sel;
    if (n <= 0 || idx < 0 || idx >= n)
        return 0;
    if (!app_wallpaper_delete(idx)) {
        toast(a, T(a, "Suppression impossible"));
        return 0;
    }
    if (a->wp_index == idx)
        a->wp_index = -1;
    else if (a->wp_index > idx)
        a->wp_index--;
    wp_sync_list(a);
    a->wp_app_menu = 0;
    a->wp_app_preview = 0;
    toast(a, T(a, "Fond d’écran supprimé"));
    queue_action(a, "wallpaper:delete");
    return 1;
}

static void wp_open_picker(App *a)
{
    char names[16][64];
    int n = app_wallpaper_list(names, 16);
    a->wp_app_menu = 0;
    a->wp_files_n = 0;
    a->wp_files_sel = 0;
    a->wp_files_top = 0;
    for (int i = 0; i < n && i < 16; i++)
        snprintf(a->wp_files[i], sizeof(a->wp_files[i]), "%s", names[i]);
    a->wp_files_n = n > 16 ? 16 : n;
    if (a->wp_files_n <= 0) {
        toast(a, T(a, "Aucune image dans le dossier files"));
        return;
    }
    a->wp_app_pick = 1;
}

static int wp_import_current(App *a)
{
    if (a->wp_files_n <= 0 || a->wp_files_sel < 0 || a->wp_files_sel >= a->wp_files_n)
        return 0;
    if (!app_wallpaper_import(a->wp_files[a->wp_files_sel])) {
        toast(a, T(a, "Import impossible"));
        return 0;
    }
    const char *imported = a->wp_files[a->wp_files_sel];
    int old = a->n_wallpapers;
    wp_sync_list(a);
    int idx = app_wallpaper_find(imported);
    if (idx >= 0)
        a->wp_app_sel = idx;
    else if (a->n_wallpapers > old)
        a->wp_app_sel = a->n_wallpapers - 1;
    a->wp_app_pick = 0;
    toast(a, T(a, "Fond d’écran ajouté"));
    queue_action(a, "wallpaper:add");
    return 1;
}

static void key_wallpaper_app(App *a, Key k)
{
    int n = a->n_wallpapers;
    if (a->wp_app_pick) {
        int vis = 7;
        if (k == KEY_UP)
            move_sel(&a->wp_files_sel, &a->wp_files_top, a->wp_files_n, vis, -1);
        else if (k == KEY_DOWN)
            move_sel(&a->wp_files_sel, &a->wp_files_top, a->wp_files_n, vis, 1);
        else if (k == KEY_SELECT)
            wp_import_current(a);
        else if (k == KEY_BACK || k == KEY_MENU)
            a->wp_app_pick = 0;
        return;
    }
    if (a->wp_app_sel < 0)
        a->wp_app_sel = 0;
    if (a->wp_app_sel >= n && n > 0)
        a->wp_app_sel = n - 1;
    if (a->wp_app_menu) {
        if (k == KEY_UP)
            a->wp_app_menu_sel = (a->wp_app_menu_sel + WP_MENU_ROWS - 1) % WP_MENU_ROWS;
        else if (k == KEY_DOWN)
            a->wp_app_menu_sel = (a->wp_app_menu_sel + 1) % WP_MENU_ROWS;
        else if (k == KEY_BACK || k == KEY_MENU) {
            a->wp_app_menu = 0;
        } else if (k == KEY_SELECT) {
            int m = a->wp_app_menu_sel;
            if (m == 0) {
                wp_set_mode(a, (a->wp_mode + 1) % 4);
            } else if (m >= 1 && m <= 4) {
                int row = m == 1 ? S_CLOCK : m == 2 ? S_DATE : m == 3 ? S_BATTERY : S_NAME;
                SV(a, CAT_SLEEP, row) = (uint8_t)!SV(a, CAT_SLEEP, row);
                char msg[48];
                snprintf(msg, sizeof(msg), "set:%d.%d=%d", CAT_SLEEP, row, SV(a, CAT_SLEEP, row));
                queue_action(a, msg);
                rd_store_save(a);
            } else if (m == 5) {
                if (n > 0)
                    a->wp_index = a->wp_app_sel;
                a->wp_app_menu = 0;
                a->sleep_preview = 1;
                rd_store_save(a);
                if (a->wp_index >= 0) {
                    char wmsg[64];
                    snprintf(wmsg, sizeof(wmsg), "wallpaper:%d/%d", a->wp_index + 1, n);
                    queue_action(a, wmsg);
                }
                queue_action(a, "sleep-preview");
            } else if (m == 6) {
                wp_delete_current(a);
                return;
            } else if (m == 7) {
                wp_open_picker(a);
                return;
            } else {
                a->wp_app_menu = 0;
            }
        }
        return;
    }
    if (a->wp_app_preview) {
        if (k == KEY_LEFT && a->wp_app_sel > 0) {
            a->wp_app_sel--;
            a->wp_index = a->wp_app_sel;
            char wmsg[64];
            snprintf(wmsg, sizeof(wmsg), "wallpaper:%d/%d", a->wp_index + 1, n);
            queue_action(a, wmsg);
        } else if (k == KEY_RIGHT && a->wp_app_sel + 1 < n) {
            a->wp_app_sel++;
            a->wp_index = a->wp_app_sel;
            char wmsg[64];
            snprintf(wmsg, sizeof(wmsg), "wallpaper:%d/%d", a->wp_index + 1, n);
            queue_action(a, wmsg);
        } else if (k == KEY_SELECT && n > 0) {
            a->wp_index = a->wp_app_sel;
            char msg[64];
            snprintf(msg, sizeof(msg), "wallpaper:%d/%d", a->wp_index + 1, n);
            queue_action(a, msg);
            rd_store_save(a);
            toast(a, T(a, "Fond d’écran défini"));
        } else if (k == KEY_MENU) {
            a->wp_app_menu = 1;
            a->wp_app_menu_sel = 0;
        } else if (k == KEY_BACK) {
            a->wp_app_preview = 0;
        }
        return;
    }
    int cols = 2;
    if (k == KEY_LEFT && a->wp_app_sel > 0)
        a->wp_app_sel--;
    else if (k == KEY_RIGHT && a->wp_app_sel + 1 < n)
        a->wp_app_sel++;
    else if (k == KEY_UP) {
        if (a->wp_app_sel >= cols)
            a->wp_app_sel -= cols;
    } else if (k == KEY_DOWN) {
        if (a->wp_app_sel + cols < n)
            a->wp_app_sel += cols;
    } else if (k == KEY_PAGE_PREV) {
        a->wp_app_sel -= 6;
        if (a->wp_app_sel < 0)
            a->wp_app_sel = 0;
    } else if (k == KEY_PAGE_NEXT) {
        a->wp_app_sel += 6;
        if (a->wp_app_sel >= n)
            a->wp_app_sel = n > 0 ? n - 1 : 0;
    } else if (k == KEY_SELECT && n > 0) {
        a->wp_app_preview = 1;
        a->wp_index = a->wp_app_sel;
        char wmsg[64];
        snprintf(wmsg, sizeof(wmsg), "wallpaper:%d/%d", a->wp_index + 1, n);
        queue_action(a, wmsg);
    } else if (k == KEY_MENU) {
        a->wp_app_menu = 1;
        a->wp_app_menu_sel = 0;
    } else if (k == KEY_BACK) {
        a->open = OPEN_NONE;
        queue_action(a, "close");
    }
}

static void draw_wallpaper_app(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int n = a->n_wallpapers;
    if (a->wp_app_pick) {
        draw_heading_plain(a, g, "Ajouter depuis les fichiers", "Dossier files · PNG 600×800");
        gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
        int vis = 7;
        for (int row = 0; row < vis; row++) {
            int idx = a->wp_files_top + row;
            if (idx >= a->wp_files_n)
                break;
            int y = CONTENT_TOP + row * 80;
            int sel = idx == a->wp_files_sel;
            uint8_t ink = sel ? t->sel_ink : t->ink;
            uint8_t subc = sel ? t->sel_sub : t->sub;
            if (sel)
                gfx_fill(g, 0, y, SCREEN_W, 80, t->sel_bg);
            draw_round_rect(g, 24, y + 18, 40, 46, 6, 2, ink, sel ? t->sel_bg : t->bar_bg);
            gfx_fill(g, 32, y + 42, 24, 2, ink);
            gfx_fill(g, 32, y + 49, 16, 2, ink);
            gfx_text_ellipsis(g, F_BOLD, 19, 80, y + 36, 450, ink, a->wp_files[idx]);
            gfx_text_ellipsis(g, F_REG, 13, 80, y + 60, 450, subc, T(a, "PNG 600×800"));
            draw_chevron(g, 560, y + 40, subc);
            if (!sel)
                gfx_fill(g, 0, y + 79, SCREEN_W, 1, t->line);
        }
        draw_scrollbar(t, g, a->wp_files_top, a->wp_files_n, vis, CONTENT_TOP, CONTENT_BOT);
        return;
    }
    if (a->wp_app_preview) {
        int idx = a->wp_app_sel;
        if (idx < 0)
            idx = 0;
        if (idx >= n)
            idx = n - 1;
        gfx_fill(g, 0, 0, SCREEN_W, SCREEN_H, t->bg);
        if (n > 0 && a->wallpapers[idx]) {
            const uint8_t *alpha = app_wallpaper_alpha(idx);
            if (alpha)
                gfx_blit_alpha(g, 0, 0, SCREEN_W, SCREEN_H, a->wallpapers[idx], alpha, SCREEN_W, SCREEN_H);
            else
                gfx_blit(g, 0, 0, SCREEN_W, SCREEN_H, a->wallpapers[idx], SCREEN_W, SCREEN_H);
        }
        gfx_fill(g, 0, 0, SCREEN_W, 36, t->ink);
        char bar[160];
        snprintf(bar, sizeof(bar), T(a, "Fond d’écran %d/%d · Select : définir · Menu : options"), idx + 1, n);
        gfx_text_ellipsis(g, F_REG, 14, 14, 24, 572, t->bg, bar);
        if (a->wp_app_menu)
            draw_wp_menu(a, g);
        return;
    }
    char sub[128];
    snprintf(sub, sizeof(sub), "%d %s · %s · %s", n, T(a, n > 1 ? "images" : "image"), T(a, wp_mode_key(a->wp_mode)),
             a->wp_index >= 0 ? T(a, "Choisi") : T(a, "Aléatoire"));
    draw_heading_plain(a, g, "Fonds d’écran", sub);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    if (n <= 0) {
        const char *msg = T(a, "Aucune image de veille");
        int w = gfx_text_w(g, F_REG, 18, msg);
        gfx_text(g, F_REG, 18, (SCREEN_W - w) / 2, CONTENT_TOP + 80, t->sub, msg);
        if (a->wp_app_menu)
            draw_wp_menu(a, g);
        return;
    }
    int per = 6, cols = 2, rows = 3;
    if (a->wp_app_sel < 0)
        a->wp_app_sel = 0;
    if (a->wp_app_sel >= n)
        a->wp_app_sel = n - 1;
    int page = (a->wp_app_sel / per) * per;
    int cell_w = SCREEN_W / cols;
    int cell_h = CONTENT_H / rows;
    int cw = 123, chh = 164;
    for (int cell = 0; cell < per; cell++) {
        int idx = page + cell;
        if (idx >= n)
            break;
        int r = cell / cols, c = cell % cols;
        int x = c * cell_w, y = CONTENT_TOP + r * cell_h;
        int selected = idx == a->wp_app_sel;
        uint8_t bg = selected ? t->sel_bg : t->bg;
        uint8_t ink = selected ? t->sel_ink : t->ink;
        uint8_t subc = selected ? t->sel_sub : t->sub;
        if (selected)
            gfx_fill(g, x + 2, y + 2, cell_w - 4, cell_h - 4, bg);
        int cx = x + cell_w / 2;
        int ty = y + 4;
        if (a->wp_thumbs[idx]) {
            gfx_blit(g, cx - cw / 2, ty, cw, chh, a->wp_thumbs[idx], WP_THUMB_W, WP_THUMB_H);
            gfx_frame(g, cx - cw / 2, ty, cw, chh, 1, selected ? ink : t->line);
        } else if (a->wallpapers[idx]) {
            const uint8_t *alpha = app_wallpaper_alpha(idx);
            if (alpha) {
                gfx_fill(g, cx - cw / 2, ty, cw, chh, t->bg);
                gfx_blit_alpha(g, cx - cw / 2, ty, cw, chh, a->wallpapers[idx], alpha, SCREEN_W, SCREEN_H);
            } else {
                gfx_blit(g, cx - cw / 2, ty, cw, chh, a->wallpapers[idx], SCREEN_W, SCREEN_H);
            }
            gfx_frame(g, cx - cw / 2, ty, cw, chh, 1, selected ? ink : t->line);
        }
        char lbl[64];
        if (idx == a->wp_index)
            snprintf(lbl, sizeof(lbl), "%d / %d · %s", idx + 1, n, T(a, "Actuel"));
        else
            snprintf(lbl, sizeof(lbl), "%d / %d", idx + 1, n);
        int lw = gfx_text_w(g, F_REG, 14, lbl);
        gfx_text(g, F_REG, 14, cx - lw / 2, ty + chh + 17, subc, lbl);
        if (selected)
            gfx_frame(g, x + 2, y + 2, cell_w - 4, cell_h - 4, 2, subc);
    }
    if (a->wp_app_menu)
        draw_wp_menu(a, g);
}

/* ---- snake app ---- */

#define SN_COLS 20
#define SN_ROWS 20
#define SN_CELL 24

static const int SN_INTERVAL[3] = {260, 180, 120};
static const char *const OPT_SNAKE_SPEED[] = {"Lente", "Normale", "Rapide"};

static int sn_occupied(const App *a, int x, int y)
{
    for (int i = 0; i < a->sn_len; i++)
        if (a->sn_x[i] == x && a->sn_y[i] == y)
            return 1;
    return 0;
}

static void sn_place_food(App *a)
{
    for (int t = 0; t < 400; t++) {
        int x = (int)(rng_next(a) % SN_COLS), y = (int)(rng_next(a) % SN_ROWS);
        if (!sn_occupied(a, x, y)) {
            a->sn_food_x = x;
            a->sn_food_y = y;
            return;
        }
    }
    a->sn_food_x = 0;
    a->sn_food_y = 0;
    for (int y = 0; y < SN_ROWS; y++)
        for (int x = 0; x < SN_COLS; x++)
            if (!sn_occupied(a, x, y)) {
                a->sn_food_x = x;
                a->sn_food_y = y;
                return;
            }
}

static void snake_new(App *a)
{
    a->sn_len = 3;
    for (int i = 0; i < 3; i++) {
        a->sn_x[i] = (int16_t)(10 - i);
        a->sn_y[i] = 10;
    }
    a->sn_dir = 0; /* right */
    a->sn_pend = 0;
    a->sn_score = 0;
    a->sn_state = 0; /* ready */
    a->sn_ready = 1;
    a->sn_menu = 0;
    a->sn_last = a->now;
    sn_place_food(a);
}

static void sn_gameover(App *a)
{
    a->sn_state = 2;
    if (a->sn_score > a->sn_best)
        a->sn_best = a->sn_score;
    queue_action(a, "snake:over");
    toast(a, T(a, "Partie terminée"));
}

static int snake_step(App *a)
{
    static const int DX[4] = {1, 0, -1, 0}, DY[4] = {0, 1, 0, -1};
    if (a->sn_pend != a->sn_dir && (a->sn_pend + 2) % 4 != a->sn_dir)
        a->sn_dir = a->sn_pend;
    int hx = a->sn_x[0] + DX[a->sn_dir], hy = a->sn_y[0] + DY[a->sn_dir];
    if (hx < 0 || hx >= SN_COLS || hy < 0 || hy >= SN_ROWS) {
        sn_gameover(a);
        return 1;
    }
    int eat = hx == a->sn_food_x && hy == a->sn_food_y;
    int limit = eat ? a->sn_len : a->sn_len - 1;
    for (int i = 0; i < limit; i++)
        if (a->sn_x[i] == hx && a->sn_y[i] == hy) {
            sn_gameover(a);
            return 1;
        }
    int keep = a->sn_len;
    if (eat && keep >= SN_MAX) {
        /* Safety net: the body never grows past its array. */
        a->sn_score++;
        if (a->sn_score > a->sn_best)
            a->sn_best = a->sn_score;
        a->sn_state = 3;
        queue_action(a, "snake:win");
        toast(a, T(a, "Gagné !"));
        return 1;
    }
    if (eat)
        a->sn_len = keep + 1;
    int move_n = eat ? keep : keep - 1;
    if (move_n > SN_MAX - 1)
        move_n = SN_MAX - 1;
    if (move_n > 0) {
        memmove(&a->sn_x[1], &a->sn_x[0], (size_t)move_n * sizeof(a->sn_x[0]));
        memmove(&a->sn_y[1], &a->sn_y[0], (size_t)move_n * sizeof(a->sn_y[0]));
    }
    a->sn_x[0] = (int16_t)hx;
    a->sn_y[0] = (int16_t)hy;
    if (eat) {
        a->sn_score++;
        if (a->sn_score > a->sn_best)
            a->sn_best = a->sn_score;
        if (a->sn_len >= SN_MAX) {
            /* Full board: the snake wins. */
            a->sn_state = 3;
            queue_action(a, "snake:win");
            toast(a, T(a, "Gagné !"));
            return 1;
        }
        sn_place_food(a);
        queue_action(a, "snake:eat");
    }
    return 1;
}

static int snake_tick(App *a, uint32_t now_ms)
{
    if (!a->sn_ready || a->sn_state != 1 || a->sn_menu)
        return 0;
    int sp = a->sn_speed;
    if (sp < 0 || sp > 2)
        sp = 1;
    if ((int)(now_ms - (uint32_t)a->sn_last) < SN_INTERVAL[sp])
        return 0;
    a->sn_last = (int)now_ms;
    return snake_step(a);
}

static void key_snake(App *a, Key k)
{
    if (a->sn_menu) {
        if (k == KEY_UP)
            a->sn_menu_sel = (a->sn_menu_sel + 2) % 3;
        else if (k == KEY_DOWN)
            a->sn_menu_sel = (a->sn_menu_sel + 1) % 3;
        else if (k == KEY_BACK || k == KEY_MENU) {
            a->sn_menu = 0;
        } else if (k == KEY_SELECT) {
            int m = a->sn_menu_sel;
            if (m == 0) {
                snake_new(a);
                a->sn_state = 1;
                a->sn_last = a->now;
                queue_action(a, "snake:new");
            } else if (m == 1) {
                a->sn_speed = (a->sn_speed + 1) % 3;
                toast(a, T(a, OPT_SNAKE_SPEED[a->sn_speed]));
                queue_action(a, "snake:speed");
                rd_store_save(a);
            } else {
                a->sn_menu = 0;
            }
        }
        return;
    }
    if (k == KEY_MENU) {
        a->sn_menu = 1;
        a->sn_menu_sel = 0;
        return;
    }
    if (k == KEY_BACK) {
        a->open = OPEN_NONE;
        queue_action(a, "close");
        return;
    }
    if (k == KEY_SELECT) {
        if (a->sn_state != 1) {
            snake_new(a);
            a->sn_state = 1;
            a->sn_last = a->now;
            queue_action(a, "snake:start");
        }
        return;
    }
    if (a->sn_state != 1)
        return;
    int dir = -1;
    if (k == KEY_RIGHT) dir = 0;
    else if (k == KEY_DOWN) dir = 1;
    else if (k == KEY_LEFT) dir = 2;
    else if (k == KEY_UP) dir = 3;
    if (dir >= 0 && dir != a->sn_dir && (dir + 2) % 4 != a->sn_dir)
        a->sn_pend = dir;
}

static void draw_snake(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    char sub[64];
    snprintf(sub, sizeof(sub), "%s %d · %s %d", T(a, "Score"), a->sn_score, T(a, "Record"), a->sn_best);
    draw_heading_plain(a, g, "Snake", sub);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    int x0 = (SCREEN_W - SN_COLS * SN_CELL) / 2;
    int y0 = 152;
    draw_round_rect(g, x0 - 6, y0 - 6, SN_COLS * SN_CELL + 12, SN_ROWS * SN_CELL + 12, 10, 2, t->line, t->bar_bg);
    /* food */
    int fx = x0 + a->sn_food_x * SN_CELL + SN_CELL / 2;
    int fy = y0 + a->sn_food_y * SN_CELL + SN_CELL / 2;
    fill_circle(g, fx, fy, 8, t->ink);
    gfx_line(g, fx + 2, fy - 8, fx + 8, fy - 13, 2, t->ink);
    /* snake body */
    for (int i = a->sn_len - 1; i >= 0; i--) {
        int sx = x0 + a->sn_x[i] * SN_CELL;
        int sy = y0 + a->sn_y[i] * SN_CELL;
        draw_round_rect(g, sx + 2, sy + 2, SN_CELL - 4, SN_CELL - 4, 6, 0, t->ink, t->ink);
        if (i == 0) {
            int hx = sx + SN_CELL / 2, hy = sy + SN_CELL / 2;
            gfx_fill(g, hx - 6, hy - 4, 4, 4, t->bar_bg);
            gfx_fill(g, hx + 2, hy - 4, 4, 4, t->bar_bg);
        }
    }
    if (a->sn_state != 1) {
        int bx = 150, by = 370;
        gfx_fill(g, bx, by, 300, 92, t->bg);
        gfx_frame(g, bx, by, 300, 92, 2, t->ink);
        const char *m1 = a->sn_state == 3 ? T(a, "Gagné !") : a->sn_state == 2 ? T(a, "Partie terminée") : T(a, "Snake");
        const char *m2 = a->sn_state != 0 ? T(a, "Select : rejouer") : T(a, "Select : démarrer");
        int w1 = gfx_text_w(g, F_BOLD, 22, m1);
        int w2 = gfx_text_w(g, F_REG, 16, m2);
        gfx_text(g, F_BOLD, 22, bx + (300 - w1) / 2, by + 40, t->ink, m1);
        gfx_text(g, F_REG, 16, bx + (300 - w2) / 2, by + 70, t->sub, m2);
    }
    if (a->sn_menu) {
        int x = 100, w = 400, header = 58, item_h = 48, pad = 14;
        int h = header + 3 * item_h + pad;
        int y = (TAB_Y - h) / 2 + 20;
        gfx_fill(g, x, y, w, h, t->bg);
        gfx_frame(g, x, y, w, h, 3, t->ink);
        gfx_text(g, F_BOLD, 20, x + 24, y + 38, t->ink, T(a, "Snake"));
        gfx_fill(g, x + 16, y + header - 4, w - 32, 1, t->ink);
        static const char *const LBL[3] = {"Nouvelle partie", "Vitesse", "Retour"};
        for (int i = 0; i < 3; i++) {
            int iy = y + header + i * item_h;
            int sel = i == a->sn_menu_sel;
            if (sel)
                gfx_fill(g, x + 3, iy + 2, w - 6, item_h - 4, t->sel_bg);
            uint8_t ink = sel ? t->sel_ink : t->ink;
            uint8_t subc = sel ? t->sel_sub : t->sub;
            const char *val = i == 1 ? T(a, OPT_SNAKE_SPEED[a->sn_speed % 3]) : "";
            int vw = val[0] ? gfx_text_w(g, F_REG, 17, val) : 0;
            gfx_text_ellipsis(g, F_REG, 19, x + 24, iy + 31, w - 48 - (vw ? vw + 14 : 0), ink, T(a, LBL[i]));
            if (vw)
                gfx_text(g, F_REG, 17, x + w - 24 - vw, iy + 31, subc, val);
        }
    }
}

/* ---- sudoku app ---- */

static const char *const OPT_SD_DIFF[] = {"Facile", "Moyen", "Difficile"};

static int sd_box_ok(const uint8_t *b, int idx, int v)
{
    int r = idx / 9, c = idx % 9;
    for (int i = 0; i < 9; i++) {
        if (b[r * 9 + i] == v || b[i * 9 + c] == v)
            return 0;
    }
    int br = (r / 3) * 3, bc = (c / 3) * 3;
    for (int rr = br; rr < br + 3; rr++)
        for (int cc = bc; cc < bc + 3; cc++)
            if (b[rr * 9 + cc] == v)
                return 0;
    return 1;
}

static int sd_count(uint8_t *b, int limit)
{
    int idx = -1;
    for (int i = 0; i < 81; i++)
        if (!b[i]) {
            idx = i;
            break;
        }
    if (idx < 0)
        return 1;
    int cnt = 0;
    for (int v = 1; v <= 9 && cnt < limit; v++) {
        if (!sd_box_ok(b, idx, v))
            continue;
        b[idx] = (uint8_t)v;
        cnt += sd_count(b, limit - cnt);
        b[idx] = 0;
    }
    return cnt;
}

static void sd_shuffle(int *arr, int n, App *a)
{
    for (int i = n - 1; i > 0; i--) {
        int j = (int)(rng_next(a) % (uint32_t)(i + 1));
        int tmp = arr[i];
        arr[i] = arr[j];
        arr[j] = tmp;
    }
}

static void sudoku_new(App *a)
{
    int g[81];
    for (int r = 0; r < 9; r++)
        for (int c = 0; c < 9; c++)
            g[r * 9 + c] = (r * 3 + r / 3 + c) % 9;
    int perm[9];
    for (int i = 0; i < 9; i++)
        perm[i] = i;
    sd_shuffle(perm, 9, a);
    for (int i = 0; i < 81; i++)
        g[i] = perm[g[i]] + 1;
    int rowmap[9], colmap[9];
    int bands[3] = {0, 1, 2}, stacks[3] = {0, 1, 2};
    sd_shuffle(bands, 3, a);
    sd_shuffle(stacks, 3, a);
    for (int b = 0; b < 3; b++) {
        int rows[3] = {0, 1, 2};
        sd_shuffle(rows, 3, a);
        for (int k = 0; k < 3; k++)
            rowmap[b * 3 + k] = bands[b] * 3 + rows[k];
    }
    for (int s = 0; s < 3; s++) {
        int cols[3] = {0, 1, 2};
        sd_shuffle(cols, 3, a);
        for (int k = 0; k < 3; k++)
            colmap[s * 3 + k] = stacks[s] * 3 + cols[k];
    }
    uint8_t sol[81];
    for (int r = 0; r < 9; r++)
        for (int c = 0; c < 9; c++)
            sol[r * 9 + c] = (uint8_t)g[rowmap[r] * 9 + colmap[c]];
    memcpy(a->sd_sol, sol, 81);
    memcpy(a->sd_board, sol, 81);
    for (int i = 0; i < 81; i++)
        a->sd_given[i] = 1;
    int order[81];
    for (int i = 0; i < 81; i++)
        order[i] = i;
    sd_shuffle(order, 81, a);
    int diff = a->sd_diff;
    if (diff < 0 || diff > 2)
        diff = 1;
    int remove = diff == 0 ? 40 : diff == 1 ? 47 : 52;
    int removed = 0;
    for (int k = 0; k < 81 && removed < remove; k++) {
        int i = order[k];
        uint8_t keep = a->sd_board[i];
        a->sd_board[i] = 0;
        if (sd_count(a->sd_board, 2) != 1) {
            a->sd_board[i] = keep;
            continue;
        }
        a->sd_given[i] = 0;
        removed++;
    }
    a->sd_cur = 0;
    for (int i = 0; i < 81; i++)
        if (!a->sd_given[i]) {
            a->sd_cur = i;
            break;
        }
    a->sd_done = 0;
    a->sd_err = 0;
    a->sd_ready = 1;
    a->sd_menu = 0;
    queue_action(a, "sudoku:new");
}

#define SD_MENU_ROWS 5

static void key_sudoku(App *a, Key k)
{
    if (a->sd_menu) {
        if (k == KEY_UP)
            a->sd_menu_sel = (a->sd_menu_sel + SD_MENU_ROWS - 1) % SD_MENU_ROWS;
        else if (k == KEY_DOWN)
            a->sd_menu_sel = (a->sd_menu_sel + 1) % SD_MENU_ROWS;
        else if (k == KEY_BACK || k == KEY_MENU) {
            a->sd_menu = 0;
        } else if (k == KEY_SELECT) {
            int m = a->sd_menu_sel;
            a->sd_menu = 0;
            a->sd_menu_sel = 0;
            if (m == 0) {
                sudoku_new(a);
                toast(a, T(a, "À vous de jouer"));
            } else if (m == 1) {
                a->sd_diff = (a->sd_diff + 1) % 3;
                sudoku_new(a);
                rd_store_save(a);
                toast(a, T(a, OPT_SD_DIFF[a->sd_diff]));
                queue_action(a, "sudoku:diff");
            } else if (m == 2) {
                int wrong = 0;
                for (int i = 0; i < 81; i++)
                    if (a->sd_board[i] && a->sd_board[i] != a->sd_sol[i])
                        wrong = 1;
                a->sd_err = wrong;
                toast(a, T(a, wrong ? "Erreur dans la grille" : "Aucune erreur"));
            } else if (m == 3) {
                int i = a->sd_cur;
                if (i >= 0 && i < 81 && !a->sd_given[i] && a->sd_board[i]) {
                    a->sd_board[i] = 0;
                    a->sd_err = 0;
                    a->sd_done = 0;
                } else if (i >= 0 && i < 81 && a->sd_given[i]) {
                    toast(a, T(a, "Case fixe"));
                }
            }
        }
        return;
    }
    if (k == KEY_BACK) {
        a->open = OPEN_NONE;
        queue_action(a, "close");
        return;
    }
    if (k == KEY_MENU) {
        a->sd_menu = 1;
        a->sd_menu_sel = 0;
        return;
    }
    int r = a->sd_cur / 9, c = a->sd_cur % 9;
    if (k == KEY_UP && r > 0) r--;
    else if (k == KEY_DOWN && r < 8) r++;
    else if (k == KEY_LEFT && c > 0) c--;
    else if (k == KEY_RIGHT && c < 8) c++;
    else if (k == KEY_SELECT) {
        if (a->sd_done) {
            sudoku_new(a);
            toast(a, T(a, "À vous de jouer"));
            return;
        }
        int i = a->sd_cur;
        if (!a->sd_given[i]) {
            int v = a->sd_board[i];
            a->sd_board[i] = (uint8_t)(v >= 9 ? 0 : v + 1);
            a->sd_err = 0;
            int full = 1;
            for (int j = 0; j < 81; j++)
                if (a->sd_board[j] != a->sd_sol[j]) {
                    full = 0;
                    break;
                }
            if (full) {
                a->sd_done = 1;
                queue_action(a, "sudoku:win");
                toast(a, T(a, "Grille terminée !"));
            }
        }
    }
    a->sd_cur = r * 9 + c;
}

static void draw_sudoku(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int diff = a->sd_diff;
    if (diff < 0 || diff > 2)
        diff = 1;
    char sub[96];
    snprintf(sub, sizeof(sub), "%s · %s", T(a, OPT_SD_DIFF[diff]), T(a, a->sd_done ? "Terminée" : "En cours"));
    draw_heading_plain(a, g, "Sudoku", sub);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    int x0 = 48, y0 = 152, cell = 56;
    int cr = a->sd_cur / 9, cc = a->sd_cur % 9;
    int curval = (a->sd_cur >= 0 && a->sd_cur < 81) ? a->sd_board[a->sd_cur] : 0;
    for (int i = 0; i < 81; i++) {
        int r = i / 9, c = i % 9;
        int x = x0 + c * cell, y = y0 + r * cell;
        int cur = i == a->sd_cur;
        int peer = !cur && (r == cr || c == cc || (r / 3 == cr / 3 && c / 3 == cc / 3));
        if (cur)
            gfx_fill(g, x, y, cell, cell, t->sel_bg);
        else if (peer)
            gfx_fill(g, x, y, cell, cell, t->bar_bg);
        if (curval && !cur && a->sd_board[i] == curval)
            gfx_fill(g, x, y, cell, cell, t->track);
        int v = a->sd_board[i];
        if (v) {
            char s[2] = {(char)('0' + v), 0};
            uint8_t fg = cur ? t->sel_ink : t->ink;
            int w = gfx_text_w(g, a->sd_given[i] ? F_BOLD : F_REG, 28, s);
            gfx_text(g, a->sd_given[i] ? F_BOLD : F_REG, 28, x + (cell - w) / 2, y + cell / 2 + 10, fg, s);
        }
    }
    for (int i = 0; i <= 9; i++) {
        int lw = (i % 3 == 0) ? 3 : 1;
        uint8_t lc = (i % 3 == 0) ? t->ink : t->line;
        gfx_fill(g, x0 - 2, y0 + i * cell - (lw - 1) / 2, 9 * cell + 4, lw, lc);
        gfx_fill(g, x0 + i * cell - (lw - 1) / 2, y0 - 2, lw, 9 * cell + 4, lc);
    }
    if (a->sd_done) {
        const char *m = T(a, "Grille terminée !");
        int w = gfx_text_w(g, F_BOLD, 19, m);
        gfx_text(g, F_BOLD, 19, (SCREEN_W - w) / 2, 690, t->ink, m);
    } else if (a->sd_err) {
        const char *m = T(a, "Erreur dans la grille");
        int w = gfx_text_w(g, F_BOLD, 19, m);
        gfx_text(g, F_BOLD, 19, (SCREEN_W - w) / 2, 690, t->ink, m);
    }
    if (a->sd_menu) {
        int x = 100, w = 400, header = 58, item_h = 48, pad = 14;
        int h = header + SD_MENU_ROWS * item_h + pad;
        int y = (TAB_Y - h) / 2 + 20;
        gfx_fill(g, x, y, w, h, t->bg);
        gfx_frame(g, x, y, w, h, 3, t->ink);
        gfx_text(g, F_BOLD, 20, x + 24, y + 38, t->ink, T(a, "Sudoku"));
        gfx_fill(g, x + 16, y + header - 4, w - 32, 1, t->ink);
        static const char *const LBL[SD_MENU_ROWS] = {"Nouvelle partie", "Difficulté", "Vérifier", "Effacer la case", "Retour"};
        for (int i = 0; i < SD_MENU_ROWS; i++) {
            int iy = y + header + i * item_h;
            int sel = i == a->sd_menu_sel;
            if (sel)
                gfx_fill(g, x + 3, iy + 2, w - 6, item_h - 4, t->sel_bg);
            uint8_t ink = sel ? t->sel_ink : t->ink;
            uint8_t subc = sel ? t->sel_sub : t->sub;
            const char *val = i == 1 ? T(a, OPT_SD_DIFF[diff]) : "";
            int vw = val[0] ? gfx_text_w(g, F_REG, 17, val) : 0;
            gfx_text_ellipsis(g, F_REG, 19, x + 24, iy + 31, w - 48 - (vw ? vw + 14 : 0), ink, T(a, LBL[i]));
            if (vw)
                gfx_text(g, F_REG, 17, x + w - 24 - vw, iy + 31, subc, val);
        }
    }
}

/* ---- minesweeper app ---- */

static int ms_neighbor(const App *a, int idx)
{
    int r = idx / 9, c = idx % 9, cnt = 0;
    for (int dr = -1; dr <= 1; dr++)
        for (int dc = -1; dc <= 1; dc++) {
            if (!dr && !dc)
                continue;
            int nr = r + dr, nc = c + dc;
            if (nr < 0 || nr >= 9 || nc < 0 || nc >= 9)
                continue;
            if (a->ms_mine[nr * 9 + nc])
                cnt++;
        }
    return cnt;
}

static void mines_new(App *a)
{
    memset(a->ms_mine, 0, sizeof(a->ms_mine));
    memset(a->ms_open, 0, sizeof(a->ms_open));
    memset(a->ms_flag, 0, sizeof(a->ms_flag));
    a->ms_cur = 40;
    a->ms_started = 0;
    a->ms_lost = 0;
    a->ms_won = 0;
    a->ms_menu = 0;
    a->ms_menu_sel = 0;
    a->ms_ready = 1;
}

static void ms_place(App *a, int safe)
{
    int sr = safe / 9, sc = safe % 9, placed = 0, guard = 0;
    while (placed < 10 && guard++ < 4000) {
        int i = (int)(rng_next(a) % 81);
        int r = i / 9, c = i % 9;
        if (abs(r - sr) <= 1 && abs(c - sc) <= 1)
            continue;
        if (a->ms_mine[i])
            continue;
        a->ms_mine[i] = 1;
        placed++;
    }
    a->ms_started = 1;
}

static void ms_check_win(App *a)
{
    int opened = 0;
    for (int i = 0; i < 81; i++)
        if (a->ms_open[i] && !a->ms_mine[i])
            opened++;
    if (opened == 71 && !a->ms_lost) {
        a->ms_won = 1;
        queue_action(a, "mines:win");
        toast(a, T(a, "Gagné !"));
    }
}

static void ms_reveal(App *a, int idx)
{
    if (a->ms_lost || a->ms_won || a->ms_open[idx] || a->ms_flag[idx])
        return;
    if (!a->ms_started)
        ms_place(a, idx);
    a->ms_open[idx] = 1;
    if (a->ms_mine[idx]) {
        a->ms_lost = 1;
        for (int i = 0; i < 81; i++)
            if (a->ms_mine[i])
                a->ms_open[i] = 1;
        queue_action(a, "mines:lose");
        toast(a, T(a, "Mine ! Perdu"));
        return;
    }
    if (ms_neighbor(a, idx) == 0) {
        int queue[81], qh = 0, qt = 0;
        queue[qt++] = idx;
        while (qh < qt) {
            int cur = queue[qh++];
            int r = cur / 9, c = cur % 9;
            for (int dr = -1; dr <= 1; dr++)
                for (int dc = -1; dc <= 1; dc++) {
                    if (!dr && !dc)
                        continue;
                    int nr = r + dr, nc = c + dc;
                    if (nr < 0 || nr >= 9 || nc < 0 || nc >= 9)
                        continue;
                    int ni = nr * 9 + nc;
                    if (a->ms_open[ni] || a->ms_flag[ni] || a->ms_mine[ni])
                        continue;
                    a->ms_open[ni] = 1;
                    if (ms_neighbor(a, ni) == 0)
                        queue[qt++] = ni;
                }
        }
    }
    ms_check_win(a);
}

static void key_mines(App *a, Key k)
{
    if (a->ms_menu) {
        if (k == KEY_UP)
            a->ms_menu_sel = (a->ms_menu_sel + 2) % 3;
        else if (k == KEY_DOWN)
            a->ms_menu_sel = (a->ms_menu_sel + 1) % 3;
        else if (k == KEY_BACK || k == KEY_MENU) {
            a->ms_menu = 0;
        } else if (k == KEY_SELECT) {
            int m = a->ms_menu_sel;
            if (m == 0) {
                mines_new(a);
                queue_action(a, "mines:new");
            } else if (m == 1) {
                a->ms_flagmode = !a->ms_flagmode;
                toast(a, T(a, a->ms_flagmode ? "Mode drapeau" : "Mode ouvrir"));
                queue_action(a, a->ms_flagmode ? "mines:flag-mode" : "mines:open-mode");
                a->ms_menu = 0;
            } else {
                a->ms_menu = 0;
            }
        }
        return;
    }
    if (k == KEY_BACK) {
        a->open = OPEN_NONE;
        queue_action(a, "close");
        return;
    }
    if (k == KEY_MENU) {
        a->ms_menu = 1;
        a->ms_menu_sel = 0;
        return;
    }
    if (a->ms_lost || a->ms_won) {
        if (k == KEY_SELECT) {
            mines_new(a);
            queue_action(a, "mines:new");
        }
        return;
    }
    int r = a->ms_cur / 9, c = a->ms_cur % 9;
    if (k == KEY_UP && r > 0) r--;
    else if (k == KEY_DOWN && r < 8) r++;
    else if (k == KEY_LEFT && c > 0) c--;
    else if (k == KEY_RIGHT && c < 8) c++;
    else if (k == KEY_SELECT) {
        int i = a->ms_cur;
        if (a->ms_flagmode) {
            if (!a->ms_open[i]) {
                a->ms_flag[i] = !a->ms_flag[i];
                queue_action(a, a->ms_flag[i] ? "mines:flag" : "mines:unflag");
                int flags = 0;
                for (int j = 0; j < 81; j++)
                    flags += a->ms_flag[j] ? 1 : 0;
                if (flags == 10) {
                    int good = 1;
                    for (int j = 0; j < 81; j++)
                        if (a->ms_mine[j] != a->ms_flag[j]) {
                            good = 0;
                            break;
                        }
                    if (good) {
                        a->ms_won = 1;
                        queue_action(a, "mines:win");
                        toast(a, T(a, "Gagné !"));
                    }
                }
            }
        } else {
            ms_reveal(a, i);
        }
    }
    a->ms_cur = r * 9 + c;
}

static void draw_mines(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    int flags = 0;
    for (int i = 0; i < 81; i++)
        flags += a->ms_flag[i] ? 1 : 0;
    char sub[96];
    snprintf(sub, sizeof(sub), "10 %s · %d %s · %s", T(a, "mines"), flags, T(a, flags > 1 ? "drapeaux" : "drapeau"),
             T(a, a->ms_flagmode ? "Drapeau" : "Ouvrir"));
    draw_heading_plain(a, g, "Démineur", sub);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    int x0 = 57, y0 = 152, cell = 54;
    for (int i = 0; i < 81; i++) {
        int r = i / 9, c = i % 9;
        int x = x0 + c * cell, y = y0 + r * cell;
        int cur = i == a->ms_cur;
        int open = a->ms_open[i];
        /* Closed cells are clearly darker, with a raised bevel. */
        uint8_t bg = cur ? t->sel_bg : open ? t->bg : t->track;
        uint8_t ink = cur ? t->sel_ink : t->ink;
        gfx_fill(g, x, y, cell, cell, bg);
        if (!open && !cur) {
            gfx_fill(g, x, y, cell, 2, t->line);
            gfx_fill(g, x, y, 2, cell, t->line);
            gfx_fill(g, x, y + cell - 2, cell, 2, t->sub);
            gfx_fill(g, x + cell - 2, y, 2, cell, t->sub);
        }
        int cx = x + cell / 2, cy = y + cell / 2;
        if (open) {
            if (a->ms_mine[i]) {
                fill_circle(g, cx, cy, 9, ink);
                gfx_line(g, cx - 13, cy, cx + 13, cy, 2, ink);
                gfx_line(g, cx, cy - 13, cx, cy + 13, 2, ink);
                gfx_line(g, cx - 9, cy - 9, cx + 9, cy + 9, 2, ink);
                gfx_line(g, cx - 9, cy + 9, cx + 9, cy - 9, 2, ink);
            } else {
                int n = ms_neighbor(a, i);
                if (n > 0) {
                    char s[2] = {(char)('0' + n), 0};
                    int w = gfx_text_w(g, F_BOLD, 24, s);
                    gfx_text(g, F_BOLD, 24, cx - w / 2, cy + 9, ink, s);
                }
            }
        } else if (a->ms_flag[i]) {
            gfx_fill(g, cx - 4, cy - 11, 2, 21, ink);
            for (int dy = 0; dy < 10; dy++)
                gfx_fill(g, cx - 2, cy - 11 + dy, 12 - dy, 1, ink);
            gfx_fill(g, cx - 8, cy + 10, 9, 2, ink);
        }
    }
    for (int i = 0; i <= 9; i++) {
        gfx_fill(g, x0 + i * cell, y0, 1, 9 * cell, t->line);
        gfx_fill(g, x0, y0 + i * cell, 9 * cell, 1, t->line);
    }
    for (int i = 0; i <= 9; i += 3) {
        gfx_fill(g, x0 + i * cell - 1, y0, 3, 9 * cell, t->ink);
        gfx_fill(g, x0, y0 + i * cell - 1, 9 * cell, 3, t->ink);
    }
    if (a->ms_lost || a->ms_won) {
        int by = 648;
        draw_round_rect(g, 70, by, 460, 92, 14, 2, t->ink, t->bg);
        const char *m1 = a->ms_lost ? T(a, "Mine ! Perdu") : T(a, "Gagné !");
        const char *m2 = T(a, "Select : rejouer");
        int w1 = gfx_text_w(g, F_BOLD, 24, m1);
        int w2 = gfx_text_w(g, F_REG, 16, m2);
        gfx_text(g, F_BOLD, 24, (SCREEN_W - w1) / 2, by + 42, t->ink, m1);
        gfx_text(g, F_REG, 16, (SCREEN_W - w2) / 2, by + 72, t->sub, m2);
    }
    if (a->ms_menu) {
        int x = 100, w = 400, header = 58, item_h = 48, pad = 14;
        int h = header + 3 * item_h + pad;
        int y = (TAB_Y - h) / 2 + 20;
        gfx_fill(g, x, y, w, h, t->bg);
        gfx_frame(g, x, y, w, h, 3, t->ink);
        gfx_text(g, F_BOLD, 20, x + 24, y + 38, t->ink, T(a, "Démineur"));
        gfx_fill(g, x + 16, y + header - 4, w - 32, 1, t->ink);
        const char *lbl[3];
        lbl[0] = T(a, "Nouvelle partie");
        lbl[1] = T(a, a->ms_flagmode ? "Mode ouvrir" : "Mode drapeau");
        lbl[2] = T(a, "Retour");
        for (int i = 0; i < 3; i++) {
            int iy = y + header + i * item_h;
            int sel = i == a->ms_menu_sel;
            if (sel)
                gfx_fill(g, x + 3, iy + 2, w - 6, item_h - 4, t->sel_bg);
            gfx_text_ellipsis(g, F_REG, 19, x + 24, iy + 31, w - 48, sel ? t->sel_ink : t->ink, lbl[i]);
        }
    }
}

/* ---- chess app ---- */

/* Piece codes: +1..+6 white pawn, knight, bishop, rook, queen, king; negative for black. */
typedef struct { int8_t from, to; } ChMove;
static const char *const OPT_CH_DIFF[] = {"Facile", "Moyen", "Difficile"};

static void chess_new(App *a)
{
    static const int8_t START[64] = {
        -4, -2, -3, -5, -6, -3, -2, -4,
        -1, -1, -1, -1, -1, -1, -1, -1,
         0,  0,  0,  0,  0,  0,  0,  0,
         0,  0,  0,  0,  0,  0,  0,  0,
         0,  0,  0,  0,  0,  0,  0,  0,
         0,  0,  0,  0,  0,  0,  0,  0,
         1,  1,  1,  1,  1,  1,  1,  1,
         4,  2,  3,  5,  6,  3,  2,  4,
    };
    memcpy(a->ch_board, START, 64);
    a->ch_castle = 15;
    a->ch_ep = -1;
    a->ch_turn = 0; /* white = player */
    a->ch_sel = -1;
    a->ch_cur = 52; /* e2 */
    a->ch_state = 0;
    a->ch_check = 0;
    a->ch_menu = 0;
    a->ch_menu_sel = 0;
    a->ch_undo_n = 0;
    a->ch_ready = 1;
}

static int ch_attacked(const int8_t *b, int sq, int att)
{
    int r = sq / 8, c = sq % 8;
    int pr = att > 0 ? r + 1 : r - 1;
    if (pr >= 0 && pr < 8) {
        if (c > 0 && b[pr * 8 + c - 1] == att)
            return 1;
        if (c < 7 && b[pr * 8 + c + 1] == att)
            return 1;
    }
    static const int KN[8][2] = {{-2, -1}, {-2, 1}, {-1, -2}, {-1, 2}, {1, -2}, {1, 2}, {2, -1}, {2, 1}};
    for (int i = 0; i < 8; i++) {
        int nr = r + KN[i][0], nc = c + KN[i][1];
        if (nr >= 0 && nr < 8 && nc >= 0 && nc < 8 && b[nr * 8 + nc] == att * 2)
            return 1;
    }
    for (int dr = -1; dr <= 1; dr++)
        for (int dc = -1; dc <= 1; dc++) {
            if (!dr && !dc)
                continue;
            int nr = r + dr, nc = c + dc;
            if (nr >= 0 && nr < 8 && nc >= 0 && nc < 8 && b[nr * 8 + nc] == att * 6)
                return 1;
        }
    static const int RD[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    for (int i = 0; i < 4; i++)
        for (int s = 1; s < 8; s++) {
            int nr = r + RD[i][0] * s, nc = c + RD[i][1] * s;
            if (nr < 0 || nr >= 8 || nc < 0 || nc >= 8)
                break;
            int p = b[nr * 8 + nc];
            if (!p)
                continue;
            if (p == att * 4 || p == att * 5)
                return 1;
            break;
        }
    static const int BD[4][2] = {{-1, -1}, {-1, 1}, {1, -1}, {1, 1}};
    for (int i = 0; i < 4; i++)
        for (int s = 1; s < 8; s++) {
            int nr = r + BD[i][0] * s, nc = c + BD[i][1] * s;
            if (nr < 0 || nr >= 8 || nc < 0 || nc >= 8)
                break;
            int p = b[nr * 8 + nc];
            if (!p)
                continue;
            if (p == att * 3 || p == att * 5)
                return 1;
            break;
        }
    return 0;
}

static int ch_king_sq(const int8_t *b, int black)
{
    int k = black ? -6 : 6;
    for (int i = 0; i < 64; i++)
        if (b[i] == k)
            return i;
    return -1;
}

static int ch_in_check(const int8_t *b, int black)
{
    int k = ch_king_sq(b, black);
    if (k < 0)
        return 0;
    return ch_attacked(b, k, black ? 1 : -1);
}

static void ch_add(ChMove *out, int *n, int max, int from, int to)
{
    if (*n < max) {
        out[*n].from = (int8_t)from;
        out[*n].to = (int8_t)to;
        (*n)++;
    }
}

static int ch_gen(const int8_t *b, uint8_t castle, int ep, int black, ChMove *out, int max)
{
    int n = 0;
    int sign = black ? -1 : 1;
    for (int i = 0; i < 64; i++) {
        int p = b[i];
        if (!p || (p > 0 ? 1 : -1) != sign)
            continue;
        int t = p > 0 ? p : -p;
        int r = i / 8, c = i % 8;
        if (t == 1) {
            int dir = black ? 1 : -1;
            int nr = r + dir;
            if (nr >= 0 && nr < 8) {
                int ni = nr * 8 + c;
                if (!b[ni]) {
                    ch_add(out, &n, max, i, ni);
                    int start = black ? 1 : 6;
                    if (r == start) {
                        int nr2 = r + 2 * dir;
                        if (nr2 >= 0 && nr2 < 8 && !b[nr2 * 8 + c])
                            ch_add(out, &n, max, i, nr2 * 8 + c);
                    }
                }
                for (int dc = -1; dc <= 1; dc += 2) {
                    int nc = c + dc;
                    if (nc < 0 || nc > 7)
                        continue;
                    int ci = nr * 8 + nc;
                    if (b[ci] * sign < 0)
                        ch_add(out, &n, max, i, ci);
                    else if (ci == ep && !b[ci])
                        ch_add(out, &n, max, i, ci);
                }
            }
        } else if (t == 2) {
            static const int KN[8][2] = {{-2, -1}, {-2, 1}, {-1, -2}, {-1, 2}, {1, -2}, {1, 2}, {2, -1}, {2, 1}};
            for (int k = 0; k < 8; k++) {
                int nr = r + KN[k][0], nc = c + KN[k][1];
                if (nr < 0 || nr >= 8 || nc < 0 || nc >= 8)
                    continue;
                int ni = nr * 8 + nc;
                if (!b[ni] || b[ni] * sign < 0)
                    ch_add(out, &n, max, i, ni);
            }
        } else if (t == 3 || t == 4 || t == 5) {
            static const int ALL[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {-1, 1}, {1, -1}, {1, 1}};
            int d0 = t == 3 ? 4 : 0, d1 = t == 4 ? 4 : 8;
            for (int d = d0; d < d1; d++)
                for (int s = 1; s < 8; s++) {
                    int nr = r + ALL[d][0] * s, nc = c + ALL[d][1] * s;
                    if (nr < 0 || nr >= 8 || nc < 0 || nc >= 8)
                        break;
                    int ni = nr * 8 + nc;
                    if (!b[ni]) {
                        ch_add(out, &n, max, i, ni);
                        continue;
                    }
                    if (b[ni] * sign < 0)
                        ch_add(out, &n, max, i, ni);
                    break;
                }
        } else if (t == 6) {
            for (int dr = -1; dr <= 1; dr++)
                for (int dc = -1; dc <= 1; dc++) {
                    if (!dr && !dc)
                        continue;
                    int nr = r + dr, nc = c + dc;
                    if (nr < 0 || nr >= 8 || nc < 0 || nc >= 8)
                        continue;
                    int ni = nr * 8 + nc;
                    if (!b[ni] || b[ni] * sign < 0)
                        ch_add(out, &n, max, i, ni);
                }
            int opp = black ? 1 : -1;
            if (!black) {
                if ((castle & 1) && b[60] == 6 && !b[61] && !b[62] && b[63] == 4 && !ch_attacked(b, 60, opp) &&
                    !ch_attacked(b, 61, opp) && !ch_attacked(b, 62, opp))
                    ch_add(out, &n, max, 60, 62);
                if ((castle & 2) && b[60] == 6 && !b[59] && !b[58] && !b[57] && b[56] == 4 &&
                    !ch_attacked(b, 60, opp) && !ch_attacked(b, 59, opp) && !ch_attacked(b, 58, opp))
                    ch_add(out, &n, max, 60, 58);
            } else {
                if ((castle & 4) && b[4] == -6 && !b[5] && !b[6] && b[7] == -4 && !ch_attacked(b, 4, opp) &&
                    !ch_attacked(b, 5, opp) && !ch_attacked(b, 6, opp))
                    ch_add(out, &n, max, 4, 6);
                if ((castle & 8) && b[4] == -6 && !b[3] && !b[2] && !b[1] && b[0] == -4 &&
                    !ch_attacked(b, 4, opp) && !ch_attacked(b, 3, opp) && !ch_attacked(b, 2, opp))
                    ch_add(out, &n, max, 4, 2);
            }
        }
    }
    return n;
}

static void ch_apply(int8_t *b, uint8_t *castle, int8_t *ep, ChMove m, int black)
{
    int sign = black ? -1 : 1;
    int p = b[m.from], cap = b[m.to];
    int fr = m.from / 8, fc = m.from % 8, tr = m.to / 8, tc = m.to % 8;
    int t = p > 0 ? p : -p;
    b[m.to] = (int8_t)p;
    b[m.from] = 0;
    if (t == 1 && tc != fc && cap == 0)
        b[fr * 8 + tc] = 0; /* en passant */
    if (t == 1 && (tr == 0 || tr == 7))
        b[m.to] = (int8_t)(5 * sign); /* promotion to queen */
    if (t == 6 && (tc - fc == 2 || fc - tc == 2)) {
        if (tc == 6) {
            b[fr * 8 + 5] = (int8_t)(4 * sign);
            b[fr * 8 + 7] = 0;
        } else if (tc == 2) {
            b[fr * 8 + 3] = (int8_t)(4 * sign);
            b[fr * 8 + 0] = 0;
        }
    }
    if (t == 6)
        *castle &= (uint8_t)~(black ? (4 | 8) : (1 | 2));
    if (m.from == 63 || m.to == 63)
        *castle &= (uint8_t)~1;
    if (m.from == 56 || m.to == 56)
        *castle &= (uint8_t)~2;
    if (m.from == 7 || m.to == 7)
        *castle &= (uint8_t)~4;
    if (m.from == 0 || m.to == 0)
        *castle &= (uint8_t)~8;
    *ep = -1;
    if (t == 1 && (tr - fr == 2 || fr - tr == 2))
        *ep = (int8_t)(((fr + tr) / 2) * 8 + fc);
}

static int ch_move_legal(const int8_t *b, uint8_t castle, int ep, ChMove m, int black)
{
    int8_t nb[64];
    memcpy(nb, b, 64);
    uint8_t nc = castle;
    int8_t ne = ep;
    ch_apply(nb, &nc, &ne, m, black);
    int k = ch_king_sq(nb, black);
    if (k < 0)
        return 0;
    return !ch_attacked(nb, k, black ? 1 : -1);
}

static int ch_legal_moves(const int8_t *b, uint8_t castle, int ep, int black, ChMove *out, int max)
{
    ChMove tmp[256];
    int n = ch_gen(b, castle, ep, black, tmp, 256);
    int m = 0;
    for (int i = 0; i < n && m < max; i++)
        if (ch_move_legal(b, castle, ep, tmp[i], black))
            out[m++] = tmp[i];
    return m;
}

static int ch_eval(const int8_t *b)
{
    int score = 0;
    for (int i = 0; i < 64; i++) {
        int p = b[i];
        if (!p)
            continue;
        int t = p > 0 ? p : -p;
        int sgn = p > 0 ? 1 : -1;
        int val = t == 1 ? 100 : t == 2 ? 320 : t == 3 ? 330 : t == 4 ? 500 : t == 5 ? 900 : 0;
        int r = i / 8, c = i % 8;
        int pos = 0;
        if (t == 1) {
            int adv = p > 0 ? 6 - r : r - 1;
            pos = adv * 8;
        } else if (t == 2 || t == 3 || t == 4 || t == 5) {
            int cd = abs(c * 2 - 7) + abs(r * 2 - 7);
            int k = t == 2 ? 2 : t == 3 ? 1 : t == 4 ? 0 : 1;
            pos = (14 - cd) * k;
        }
        score += sgn * (val + pos);
    }
    return score;
}

static int ch_search(const int8_t *b, uint8_t castle, int ep, int black, int depth, int alpha, int beta)
{
    ChMove mv[256];
    int n = ch_legal_moves(b, castle, ep, black, mv, 256);
    if (n == 0)
        return ch_in_check(b, black) ? (-30000 - depth) : 0;
    if (depth <= 0)
        return black ? -ch_eval(b) : ch_eval(b);
    int keys[256], order[256];
    for (int i = 0; i < n; i++) {
        int cap = b[mv[i].to];
        int capv = cap ? (cap < 0 ? -cap : cap) : 0;
        int fromv = b[mv[i].from] < 0 ? -b[mv[i].from] : b[mv[i].from];
        keys[i] = cap ? capv * 10 - fromv : 0;
        order[i] = i;
    }
    for (int i = 1; i < n; i++) {
        int oi = order[i], kk = keys[oi], j = i - 1;
        while (j >= 0 && keys[order[j]] < kk) {
            order[j + 1] = order[j];
            j--;
        }
        order[j + 1] = oi;
    }
    int best = -100000;
    for (int k = 0; k < n; k++) {
        ChMove m = mv[order[k]];
        int8_t nb[64];
        memcpy(nb, b, 64);
        uint8_t nc = castle;
        int8_t ne = ep;
        ch_apply(nb, &nc, &ne, m, black);
        int sc = -ch_search(nb, nc, ne, !black, depth - 1, -beta, -alpha);
        if (sc > best)
            best = sc;
        if (best > alpha)
            alpha = best;
        if (alpha >= beta)
            break;
    }
    return best;
}

static int ch_ai_pick(App *a, ChMove *out)
{
    ChMove mv[256];
    int n = ch_legal_moves(a->ch_board, a->ch_castle, a->ch_ep, 1, mv, 256);
    if (n <= 0)
        return 0;
    int depth = a->ch_depth == 0 ? 1 : a->ch_depth == 2 ? 3 : 2;
    int best = -100000, bi = 0;
    for (int i = 0; i < n; i++) {
        int8_t nb[64];
        memcpy(nb, a->ch_board, 64);
        uint8_t nc = a->ch_castle;
        int8_t ne = a->ch_ep;
        ch_apply(nb, &nc, &ne, mv[i], 1);
        int sc = -ch_search(nb, nc, ne, 0, depth, -100000, best == -100000 ? 100000 : -best);
        if (sc > best) {
            best = sc;
            bi = i;
        }
    }
    *out = mv[bi];
    return 1;
}

static void chess_status(App *a)
{
    int side = a->ch_turn;
    ChMove mv[256];
    int n = ch_legal_moves(a->ch_board, a->ch_castle, a->ch_ep, side, mv, 256);
    a->ch_check = ch_in_check(a->ch_board, side);
    if (n == 0) {
        if (a->ch_check)
            a->ch_state = side == 0 ? 2 : 1;
        else
            a->ch_state = 3;
        queue_action(a, a->ch_state == 1 ? "chess:win" : a->ch_state == 2 ? "chess:lose" : "chess:draw");
        toast(a, T(a, a->ch_state == 1 ? "Vous gagnez !" : a->ch_state == 2 ? "L'ordinateur gagne" : "Pat : match nul"));
    }
}

static void ch_push_undo(App *a)
{
    int k;
    if (a->ch_undo_n < CH_UNDO_MAX) {
        k = a->ch_undo_n++;
    } else {
        for (int i = 0; i < CH_UNDO_MAX - 1; i++) {
            memcpy(a->ch_undo_board[i], a->ch_undo_board[i + 1], 64);
            a->ch_undo_castle[i] = a->ch_undo_castle[i + 1];
            a->ch_undo_ep[i] = a->ch_undo_ep[i + 1];
        }
        k = CH_UNDO_MAX - 1;
    }
    memcpy(a->ch_undo_board[k], a->ch_board, 64);
    a->ch_undo_castle[k] = a->ch_castle;
    a->ch_undo_ep[k] = a->ch_ep;
}

static int ch_undo(App *a)
{
    if (a->ch_undo_n <= 0)
        return 0;
    int k = --a->ch_undo_n;
    memcpy(a->ch_board, a->ch_undo_board[k], 64);
    a->ch_castle = a->ch_undo_castle[k];
    a->ch_ep = a->ch_undo_ep[k];
    a->ch_turn = 0;
    a->ch_sel = -1;
    a->ch_state = 0;
    a->ch_check = 0;
    a->ch_menu = 0;
    queue_action(a, "chess:undo");
    toast(a, T(a, "Coup annulé"));
    return 1;
}

static void chess_player_move(App *a, ChMove m)
{
    ch_push_undo(a);
    ch_apply(a->ch_board, &a->ch_castle, &a->ch_ep, m, 0);
    a->ch_turn = 1;
    a->ch_sel = -1;
    chess_status(a);
    if (a->ch_state != 0)
        return;
    ChMove ai;
    if (ch_ai_pick(a, &ai)) {
        ch_apply(a->ch_board, &a->ch_castle, &a->ch_ep, ai, 1);
        a->ch_turn = 0;
        queue_action(a, "chess:move");
        chess_status(a);
    }
}

#define CH_MENU_ROWS 5

static void key_chess(App *a, Key k)
{
    if (a->ch_menu) {
        if (k == KEY_UP)
            a->ch_menu_sel = (a->ch_menu_sel + CH_MENU_ROWS - 1) % CH_MENU_ROWS;
        else if (k == KEY_DOWN)
            a->ch_menu_sel = (a->ch_menu_sel + 1) % CH_MENU_ROWS;
        else if ((k == KEY_LEFT || k == KEY_RIGHT) && a->ch_menu_sel == 1) {
            a->ch_depth = (a->ch_depth + (k == KEY_RIGHT ? 1 : 2)) % 3;
            rd_store_save(a);
            toast(a, T(a, OPT_CH_DIFF[a->ch_depth]));
            queue_action(a, "chess:level");
        } else if (k == KEY_BACK || k == KEY_MENU) {
            a->ch_menu = 0;
        } else if (k == KEY_SELECT) {
            int m = a->ch_menu_sel;
            a->ch_menu_sel = 0;
            if (m == 0) {
                chess_new(a);
                queue_action(a, "chess:new");
                toast(a, T(a, "À vous de jouer"));
            } else if (m == 1) {
                a->ch_depth = (a->ch_depth + 1) % 3;
                rd_store_save(a);
                a->ch_menu = 0;
                toast(a, T(a, OPT_CH_DIFF[a->ch_depth]));
                queue_action(a, "chess:level");
            } else if (m == 2) {
                if (!ch_undo(a)) {
                    a->ch_menu = 0;
                    toast(a, T(a, "Aucun coup à annuler"));
                }
            } else if (m == 3) {
                a->ch_show_moves = !a->ch_show_moves;
                rd_store_save(a);
                a->ch_menu = 0;
                toast(a, T(a, a->ch_show_moves ? "Coups légaux affichés" : "Coups légaux masqués"));
                queue_action(a, "chess:moves");
            } else {
                a->ch_menu = 0;
            }
        }
        return;
    }
    if (k == KEY_MENU) {
        a->ch_menu = 1;
        a->ch_menu_sel = 0;
        return;
    }
    if (k == KEY_BACK) {
        if (a->ch_sel >= 0) {
            a->ch_sel = -1;
            return;
        }
        a->open = OPEN_NONE;
        queue_action(a, "close");
        return;
    }
    int r = a->ch_cur / 8, c = a->ch_cur % 8;
    if (k == KEY_UP && r > 0) r--;
    else if (k == KEY_DOWN && r < 7) r++;
    else if (k == KEY_LEFT && c > 0) c--;
    else if (k == KEY_RIGHT && c < 7) c++;
    else if (k == KEY_SELECT) {
        if (a->ch_state != 0) {
            chess_new(a);
            queue_action(a, "chess:new");
            toast(a, T(a, "À vous de jouer"));
            return;
        }
        int sq = a->ch_cur;
        if (a->ch_sel >= 0) {
            ChMove mv[256];
            int n = ch_legal_moves(a->ch_board, a->ch_castle, a->ch_ep, 0, mv, 256);
            int found = 0;
            for (int i = 0; i < n; i++)
                if (mv[i].from == a->ch_sel && mv[i].to == sq) {
                    chess_player_move(a, mv[i]);
                    found = 1;
                    break;
                }
            if (!found) {
                if (a->ch_board[sq] > 0 && a->ch_turn == 0)
                    a->ch_sel = sq;
                else
                    a->ch_sel = -1;
            }
        } else if (a->ch_board[sq] > 0) {
            a->ch_sel = sq;
        }
    }
    a->ch_cur = r * 8 + c;
}

/* Vector chess pieces: coordinates in a -22..22 box, scaled to fit the square.
 * White pieces are hollow (background fill + ink outline), black pieces solid. */
static void ch_shape(Gfx *g, int cx, int cy, double s, const int *p, int n, uint8_t fill, uint8_t line)
{
    int px[40], py[40];
    if (n > 40)
        n = 40;
    for (int i = 0; i < n; i++) {
        px[i] = cx + (int)lround(p[2 * i] * s);
        py[i] = cy + (int)lround(p[2 * i + 1] * s);
    }
    fill_poly(g, px, py, n, fill);
    stroke_poly(g, px, py, n, 2, line);
}

static void ch_box(Gfx *g, int cx, int cy, double s, int x0, int y0, int x1, int y1, uint8_t fill, uint8_t line)
{
    int p[] = {x0, y0, x1, y0, x1, y1, x0, y1};
    ch_shape(g, cx, cy, s, p, 4, fill, line);
}

static void ch_poly(Gfx *g, int cx, int cy, double s, const int *p, int n, uint8_t fill, uint8_t line)
{
    ch_shape(g, cx, cy, s, p, n, fill, line);
}

static void ch_disc(Gfx *g, int cx, int cy, double s, int x, int y, int r, uint8_t fill, uint8_t line)
{
    int px = cx + (int)lround(x * s), py = cy + (int)lround(y * s), pr = (int)lround(r * s);
    if (pr < 1)
        pr = 1;
    fill_circle(g, px, py, pr, fill);
    if (line != fill)
        gfx_arc(g, px, py, pr, 0, 360, 2, line);
}

static void ch_draw_piece(Gfx *g, int p, int cx, int cy, int rad, uint8_t fg, uint8_t bg)
{
    int t = p > 0 ? p : -p;
    double s = rad / 22.0;
    uint8_t fill = p > 0 ? bg : fg;
    uint8_t line = fg;
    uint8_t det = p > 0 ? fg : bg;
    /* Shared foot. */
    ch_box(g, cx, cy, s, -15, 15, 15, 21, fill, line);
    switch (t) {
    case 1: { /* pawn */
        static const int b[] = {-7, -2, 7, -2, 11, 10, 9, 15, -9, 15, -11, 10};
        ch_poly(g, cx, cy, s, b, 6, fill, line);
        ch_disc(g, cx, cy, s, 0, -10, 7, fill, line);
        gfx_fill(g, cx - (int)lround(8 * s), cy + (int)lround(4 * s), (int)lround(16 * s), 2, det);
        break;
    }
    case 2: { /* knight */
        static const int b[] = {-12, 15, -8, 8, -10, 2, -7, -6, -12, -11, -5, -11, -1, -18,
                                3, -11, 10, -7, 13, -3, 11, 1, 6, -1, 4, 5, 8, 11, 9, 15};
        ch_poly(g, cx, cy, s, b, 15, fill, line);
        ch_disc(g, cx, cy, s, 2, -7, 2, det, det);
        gfx_fill(g, cx + (int)lround(-6 * s), cy + (int)lround(-6 * s), 2, (int)lround(11 * s), det);
        break;
    }
    case 3: { /* bishop */
        static const int b[] = {-9, 2, 9, 2, 12, 15, -12, 15};
        ch_poly(g, cx, cy, s, b, 4, fill, line);
        ch_disc(g, cx, cy, s, 0, -6, 8, fill, line);
        static const int tip[] = {-3, -13, 3, -13, 0, -20};
        ch_poly(g, cx, cy, s, tip, 3, fill, line);
        ch_disc(g, cx, cy, s, 0, -20, 2, fill, line);
        gfx_fill(g, cx + (int)lround(2 * s), cy + (int)lround(-11 * s), 2, (int)lround(8 * s), det);
        break;
    }
    case 4: { /* rook */
        ch_box(g, cx, cy, s, -13, -21, -7, -13, fill, line);
        ch_box(g, cx, cy, s, -3, -21, 3, -13, fill, line);
        ch_box(g, cx, cy, s, 7, -21, 13, -13, fill, line);
        ch_box(g, cx, cy, s, -14, -13, 14, -8, fill, line);
        static const int b[] = {-9, -8, 9, -8, 11, 2, 12, 15, -12, 15, -11, 2};
        ch_poly(g, cx, cy, s, b, 6, fill, line);
        gfx_fill(g, cx - (int)lround(10 * s), cy + (int)lround(2 * s), (int)lround(20 * s), 2, det);
        break;
    }
    case 5: { /* queen */
        static const int b[] = {-14, 2, -13, -9, -7, -3, 0, -14, 7, -3, 13, -9, 14, 2};
        ch_poly(g, cx, cy, s, b, 7, fill, line);
        ch_disc(g, cx, cy, s, -13, -11, 2, fill, line);
        ch_disc(g, cx, cy, s, 0, -16, 3, fill, line);
        ch_disc(g, cx, cy, s, 13, -11, 2, fill, line);
        static const int body[] = {-12, 2, 12, 2, 14, 15, -14, 15};
        ch_poly(g, cx, cy, s, body, 4, fill, line);
        gfx_fill(g, cx - (int)lround(12 * s), cy + (int)lround(5 * s), (int)lround(24 * s), 2, det);
        break;
    }
    default: { /* king */
        ch_box(g, cx, cy, s, -3, -22, 3, -11, fill, line);
        ch_box(g, cx, cy, s, -8, -19, 8, -15, fill, line);
        static const int crown[] = {-12, -4, -8, 1, 0, -6, 8, 1, 12, -4, 13, 5, -13, 5};
        ch_poly(g, cx, cy, s, crown, 7, fill, line);
        static const int body[] = {-11, 5, 11, 5, 14, 15, -14, 15};
        ch_poly(g, cx, cy, s, body, 4, fill, line);
        gfx_fill(g, cx - (int)lround(11 * s), cy + (int)lround(8 * s), (int)lround(22 * s), 2, det);
        break;
    }
    }
}

static void draw_chess(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    const char *sub;
    if (a->ch_state == 1) sub = T(a, "Vous gagnez !");
    else if (a->ch_state == 2) sub = T(a, "L'ordinateur gagne");
    else if (a->ch_state == 3) sub = T(a, "Pat : match nul");
    else if (a->ch_check) sub = T(a, "Échec !");
    else sub = T(a, "À vous de jouer");
    draw_heading_plain(a, g, "Échecs", sub);
    gfx_fill(g, 0, CONTENT_TOP, SCREEN_W, CONTENT_H, t->bg);
    int x0 = 48, y0 = 152, cell = 64;
    for (int i = 0; i < 64; i++) {
        int r = i / 8, c = i % 8;
        int x = x0 + c * cell, y = y0 + r * cell;
        int cur = i == a->ch_cur && a->ch_state == 0;
        uint8_t sbg = ((r + c) & 1) ? t->track : t->bg;
        uint8_t fg = t->ink;
        if (cur) {
            sbg = t->sel_bg;
            fg = t->sel_ink;
        }
        gfx_fill(g, x, y, cell, cell, sbg);
        if (a->ch_board[i])
            ch_draw_piece(g, a->ch_board[i], x + cell / 2, y + cell / 2, 24, fg, sbg);
    }
    if (a->ch_sel >= 0) {
        int r = a->ch_sel / 8, c = a->ch_sel % 8;
        gfx_frame(g, x0 + c * cell + 2, y0 + r * cell + 2, cell - 4, cell - 4, 3, t->ink);
    }
    if (a->ch_sel >= 0 && a->ch_state == 0 && a->ch_turn == 0 && a->ch_show_moves) {
        ChMove mv[256];
        int n = ch_legal_moves(a->ch_board, a->ch_castle, a->ch_ep, 0, mv, 256);
        for (int i = 0; i < n; i++) {
            if (mv[i].from != a->ch_sel)
                continue;
            int tr = mv[i].to / 8, tc = mv[i].to % 8;
            int cx = x0 + tc * cell + cell / 2, cy = y0 + tr * cell + cell / 2;
            if (a->ch_board[mv[i].to])
                gfx_arc(g, cx, cy, 27, 0, 360, 4, t->ink);
            else
                fill_circle(g, cx, cy, 7, t->ink);
        }
    }
    gfx_frame(g, x0 - 2, y0 - 2, 8 * cell + 4, 8 * cell + 4, 2, t->ink);
    static const char *const FILES = "abcdefgh";
    for (int c = 0; c < 8; c++) {
        char f[2] = {FILES[c], 0};
        int w = gfx_text_w(g, F_REG, 12, f);
        gfx_text(g, F_REG, 12, x0 + c * cell + cell / 2 - w / 2, y0 + 8 * cell + 16, t->muted, f);
    }
    for (int r = 0; r < 8; r++) {
        char rk[2] = {(char)('8' - r), 0};
        gfx_text(g, F_REG, 12, 20, y0 + r * cell + cell / 2 + 4, t->muted, rk);
    }
    if (a->ch_menu) {
        int x = 80, w = 440, header = 58, item_h = 48, pad = 14;
        int h = header + CH_MENU_ROWS * item_h + pad;
        int y = (TAB_Y - h) / 2 + 20;
        gfx_fill(g, x, y, w, h, t->bg);
        gfx_frame(g, x, y, w, h, 3, t->ink);
        gfx_text(g, F_BOLD, 20, x + 24, y + 38, t->ink, T(a, "Échecs"));
        gfx_fill(g, x + 16, y + header - 4, w - 32, 1, t->ink);
        static const char *const LBL[CH_MENU_ROWS] = {"Nouvelle partie", "Difficulté", "Annuler le coup", "Coups légaux", "Retour"};
        for (int i = 0; i < CH_MENU_ROWS; i++) {
            int iy = y + header + i * item_h;
            int sel = i == a->ch_menu_sel;
            if (sel)
                gfx_fill(g, x + 3, iy + 2, w - 6, item_h - 4, t->sel_bg);
            uint8_t ink = sel ? t->sel_ink : t->ink;
            uint8_t subc = sel ? t->sel_sub : t->sub;
            const char *val = i == 1 ? T(a, OPT_CH_DIFF[a->ch_depth % 3])
                            : i == 3 ? T(a, a->ch_show_moves ? "Oui" : "Non") : "";
            int vw = val[0] ? gfx_text_w(g, F_REG, 17, val) : 0;
            gfx_text_ellipsis(g, F_REG, 19, x + 24, iy + 31, w - 48 - (vw ? vw + 14 : 0), ink, T(a, LBL[i]));
            if (vw)
                gfx_text(g, F_REG, 17, x + w - 24 - vw, iy + 31, subc, val);
        }
    }
}

static void draw_boot(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    gfx_clear(g, t->bg);
    int logo_only = SV(a, CAT_APPEARANCE, A_BOOT) == 1;
    FontStyle hs = SV(a, CAT_APPEARANCE, A_FONT) == 0 ? F_SERIF : F_BOLD;

    const char *name = "Revive";
    int w = gfx_text_w(g, hs, 68, name);
    gfx_text(g, hs, 68, (SCREEN_W - w) / 2, 372, t->ink, name);
    gfx_fill(g, (SCREEN_W - 60) / 2, 398, 60, 3, t->ink);
    if (!logo_only) {
        const char *tag = T(a, "Pour Kindle 4");
        w = gfx_text_w(g, F_REG, 20, tag);
        gfx_text(g, F_REG, 20, (SCREEN_W - w) / 2, 438, t->sub, tag);
    }

    static const char *dots_text[4] = {
        "Chargement", "Chargement.", "Chargement..", "Chargement...",
    };
    int phase = (a->now / 350) % 4;
    w = gfx_text_w(g, F_REG, 17, dots_text[phase]);
    gfx_text(g, F_REG, 17, (SCREEN_W - w) / 2, 716, t->sub, dots_text[phase]);

    if (!logo_only) {
        const char *foot = T(a, "Interface maison \xE2\x80\x94 version " K4UI_VERSION);
        w = gfx_text_w(g, F_REG, 14, foot);
        gfx_text(g, F_REG, 14, (SCREEN_W - w) / 2, 770, t->muted, foot);
    }
}

static void draw_sleep(App *a, Gfx *g)
{
    const Theme *t = theme(a);
    AppModel *m = &a->m;

    gfx_clear(g, t->bg);
    int cover_mode = SV(a, CAT_SLEEP, S_COVER);
    int drew_cover = 0;
    if (cover_mode) {
        const Book *b = NULL;
        if (a->rd_book_idx >= 0 && a->rd_book_idx < a->m.nbooks)
            b = &a->books[a->rd_book_idx];
        else {
            for (int i = 0; i < a->m.nbooks && !b; i++) {
                const Book *bb = &a->books[a->order[i]];
                if (bb->progress > 0 && bb->progress < 100)
                    b = bb;
            }
        }
        if (b && b->title[0]) {
            int w = 300, h = 440, x = (SCREEN_W - w) / 2, y = 110;
            gfx_frame(g, x, y, w, h, 3, t->ink);
            gfx_fill(g, x + 24, y + 26, 60, 4, t->ink);
            gfx_text_ellipsis(g, F_SERIF, 28, x + 24, y + 86, w - 48, t->ink, b->title);
            gfx_text_ellipsis(g, F_REG, 17, x + 24, y + 122, w - 48, t->sub, b->author);
            gfx_fill(g, x + 24, y + h - 46, w - 48, 2, t->line);
            gfx_text(g, F_REG, 15, x + 24, y + h - 20, t->sub, "Revive");
            drew_cover = 1;
        }
    }
    if (!drew_cover) {
        int has_wp = a->wp_index >= 0 && a->wp_index < a->n_wallpapers && a->wallpapers[a->wp_index] != NULL;
        if (has_wp) {
            const uint8_t *alpha = app_wallpaper_alpha(a->wp_index);
            if (alpha && a->sleeping && a->open == OPEN_BOOK && a->rd_book_idx >= 0) {
                /* Transparent wallpaper: the page of the open book stays visible behind the drawing. */
                draw_status(a, g);
                draw_reader(a, g);
            }
            if (alpha)
                gfx_blit_alpha(g, 0, 0, SCREEN_W, SCREEN_H, a->wallpapers[a->wp_index], alpha, SCREEN_W, SCREEN_H);
            else
                gfx_blit(g, 0, 0, SCREEN_W, SCREEN_H, a->wallpapers[a->wp_index], SCREEN_W, SCREEN_H);
        } else {
            int w = gfx_text_w(g, F_SERIF, 34, T(a, "Veille"));
            gfx_text(g, F_SERIF, 34, (SCREEN_W - w) / 2, 390, t->ink, T(a, "Veille"));
            const char *hint = T(a, "Appuie sur une touche pour r\xC3\xA9" "veiller");
            w = gfx_text_w(g, F_REG, 16, hint);
            gfx_text(g, F_REG, 16, (SCREEN_W - w) / 2, 432, t->sub, hint);
        }
    }

    /* Bottom bar, full width: Revive on the left; optional items on the right. */
    int base = 769;
    gfx_fill(g, 0, 726, SCREEN_W, 1, t->line);
    gfx_fill(g, 0, 727, SCREEN_W, 73, t->bar_bg);
    int lw = gfx_text(g, F_SERIF, 22, 24, base, t->ink, "Revive");
    if (SV(a, CAT_SLEEP, S_NAME) && a->user_name[0])
        gfx_text_ellipsis(g, F_REG, 15, 24 + lw + 12, base, t->sub, 160, a->user_name);

    int cur = SCREEN_W - 24;
    int dot_x[4];
    int ndots = 0;
    if (SV(a, CAT_SLEEP, S_BATTERY) && m->battery && m->battery[0]) {
        int w = gfx_text_w(g, F_REG, 16, m->battery);
        cur -= w;
        gfx_text(g, F_REG, 16, cur, base, t->sub, m->battery);
        cur -= 16;
        dot_x[ndots++] = cur + 5;
    }
    if (SV(a, CAT_SLEEP, S_CLOCK)) {
        char tb[32];
        time_text(a, tb, sizeof(tb));
        int w = gfx_text_w(g, F_BOLD, 18, tb);
        cur -= w;
        gfx_text(g, F_BOLD, 18, cur, base, t->ink, tb);
        cur -= 16;
        dot_x[ndots++] = cur + 5;
    }
    if (SV(a, CAT_SLEEP, S_DATE)) {
        char db[48];
        date_text(a, db, sizeof(db));
        int w = gfx_text_w(g, F_REG, 16, db);
        cur -= w;
        gfx_text(g, F_REG, 16, cur, base, t->sub, db);
        cur -= 16;
        dot_x[ndots++] = cur + 5;
    }
    const char *state = T(a, "En veille");
    int sw = gfx_text_w(g, F_REG, 16, state);
    cur -= sw;
    gfx_text(g, F_REG, 16, cur, base, t->sub, state);
    for (int i = 0; i < ndots; i++)
        gfx_fill(g, dot_x[i], base - 5, 3, 3, t->sub);
}

void app_draw(App *a, Gfx *g)
{
    static const int PCT[3] = {85, 100, 115};
    int ts = SV(a, CAT_APPEARANCE, A_TEXTSIZE);
    gfx_set_text_scale(g, ts >= 0 && ts < 3 ? PCT[ts] : 100);
    gfx_set_font_family(g, SV(a, CAT_APPEARANCE, A_FONT));

    if (a->boot_until) {
        draw_boot(a, g);
        return;
    }
    if (a->sleeping || a->sleep_preview) {
        draw_sleep(a, g);
        if (a->sleep_preview && !a->sleeping) {
            gfx_fill(g, 0, 0, SCREEN_W, 34, ((const Theme *)theme(a))->ink);
            const char *hint = T(a, "Aper\xC3\xA7" "u de l\xE2\x80\x99" "\xC3\xA9" "cran de veille \xC2\xB7 Retour : fermer");
            int w = gfx_text_w(g, F_REG, 15, hint);
            gfx_text(g, F_REG, 15, (SCREEN_W - w) / 2, 23, theme(a)->bg, hint);
        }
        return;
    }
    if (a->setup) {
        if (a->picker == 6) {
            gfx_fill(g, 0, 0, SCREEN_W, SCREEN_H, theme(a)->bg);
            draw_city_picker(a, g);
            draw_toast(a, g);
            return;
        }
        draw_setup(a, g);
        draw_toast(a, g);
        if (a->kbd)
            draw_kbd(a, g);
        return;
    }
    if (a->open == OPEN_CLOCK) {
        draw_clock(a, g);
        draw_toast(a, g);
        return;
    }
    gfx_clear(g, theme(a)->bg);
    draw_status(a, g);
    if (a->picker) {
        /* Pickers (city matches, lists) cover the whole screen, even over an app. */
        if (a->picker == 6)
            draw_city_picker(a, g);
        else
            draw_picker(a, g);
        draw_tabbar(a, g);
        draw_toast(a, g);
        return;
    }
    if (a->open == OPEN_BOOK) {
        draw_reader(a, g);
        draw_toast(a, g);
        if (a->kbd)
            draw_kbd(a, g);
        return;
    }
    if (a->open >= OPEN_NOTES && a->open <= OPEN_SNAKE) {
        switch (a->open) {
        case OPEN_NOTES: draw_notes(a, g); break;
        case OPEN_CALC: draw_calc(a, g); break;
        case OPEN_CLOCK: draw_clock(a, g); break;
        case OPEN_WEATHER: draw_weather(a, g); break;
        case OPEN_BROWSER: draw_browser(a, g); break;
        case OPEN_DICT: draw_dict_app(a, g); break;
        case OPEN_TRANSLATE: draw_translate_app(a, g); break;
        case OPEN_WIKI: draw_wiki_app(a, g); break;
        case OPEN_WALLPAPER: draw_wallpaper_app(a, g); break;
        case OPEN_CHESS: draw_chess(a, g); break;
        case OPEN_SUDOKU: draw_sudoku(a, g); break;
        case OPEN_MINES: draw_mines(a, g); break;
        default: draw_snake(a, g); break;
        }
        draw_toast(a, g);
        draw_busy(a, g);
        if (a->kbd)
            draw_kbd(a, g);
        return;
    }
    if (a->open == OPEN_APP) {
        draw_app_open(a, g);
        draw_toast(a, g);
        return;
    }
    if (a->open == OPEN_AGENDA) {
        draw_agenda(a, g);
        draw_toast(a, g);
        if (a->kbd)
            draw_kbd(a, g);
        return;
    }
    if (a->open == OPEN_TASKS) {
        draw_tasks(a, g);
        draw_toast(a, g);
        if (a->kbd)
            draw_kbd(a, g);
        return;
    }
    if (a->open == OPEN_TROPHIES) {
        draw_trophies(a, g);
        draw_toast(a, g);
        return;
    }
    if (a->sub == SUB_TABS)
        draw_tabs_chooser(a, g);
    else if (a->sub == SUB_CUSTOMIZE)
        draw_home(a, g); /* the customize window is drawn over Home below */
    else if (a->sub == SUB_WIDGETS)
        draw_widgets_editor(a, g);
    else if (a->sub == SUB_FOLDERBOOKS)
        draw_folder_books(a, g);
    else if (a->sub == SUB_BOOKFOLDERS)
        draw_book_folders(a, g);
    else if (a->sub == SUB_BOOKSCUST)
        draw_books_customize(a, g);
    else if (a->sub == SUB_APPS_CUST)
        draw_apps_cust(a, g);
    else if (a->sub == SUB_APPS_VIS)
        draw_apps_vis(a, g);
    else if (a->sub == SUB_APPS_HELP)
        draw_apps_help(a, g);
    else {
        switch (a->tab) {
        case TAB_HOME:
            draw_home(a, g);
            break;
        case TAB_BOOKS:
            draw_books(a, g);
            break;
        case TAB_LIBRARY:
            draw_library_online(a, g);
            break;
        case TAB_APPS:
            draw_apps(a, g);
            break;
        default:
            draw_settings(a, g);
            break;
        }
    }
    draw_tabbar(a, g);
    if (a->menu_open)
        draw_menu(a, g);
    if (a->sub == SUB_CUSTOMIZE)
        draw_customize(a, g);
    if (a->wg_menu_kind >= 0)
        draw_widget_menu(a, g);
    if (a->confirm)
        draw_confirm(a, g);
    draw_toast(a, g);
    draw_busy(a, g);
    if (a->kbd)
        draw_kbd(a, g);
}

void app_refresh_status(App *a, const AppModel *m)
{
    if (!a || !m)
        return;
    a->m.time = m->time;
    a->m.date = m->date;
    a->m.battery = m->battery;
    a->m.battery_pct = m->battery_pct;
    a->m.charging = m->charging;
    a->m.wifi = m->wifi;
    a->m.wifi_bars = m->wifi_bars;
    a->m.airplane = m->airplane;
    a->m.today_year = m->today_year;
    a->m.today_month = m->today_month;
    a->m.today_day = m->today_day;
    if (m->today_year > 0) {
        /* The platform date may change after a clock sync: follow it. */
        int day_changed = a->today_y != m->today_year || a->today_m != m->today_month ||
                          a->today_d != m->today_day;
        a->today_y = m->today_year;
        if (m->today_month > 0)
            a->today_m = m->today_month;
        if (m->today_day > 0)
            a->today_d = m->today_day;
        if (day_changed)
            mstat_roll(a);
    }
    a->m.time_local = m->time_local;
    a->clk_base = a->now;
}

void app_save(App *a)
{
    if (a)
        rd_store_save(a);
}

