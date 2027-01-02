/* Pure UI helpers shared by the ValeOS shell and host-side unit tests. */
#ifndef VALEOS_UI_LOGIC_H
#define VALEOS_UI_LOGIC_H

#include <stddef.h>
#include <stdint.h>

/* Case-insensitive text match; folds German umlauts and sharp s for search. */
int ui_text_matches(const char *text, const char *query);

/* Return the number of apps that match query and write their indices in order. */
int ui_filter_apps(const char *const *names, int count, const char *query, int *out_indices);

/* Format a clock value into "HH:MM". Returns 0 on success, -1 on bad input. */
int ui_fmt_clock(int hour, int minute, char *out, size_t out_size);

/* German short weekday name: 0 = So, 1 = Mo, ... 6 = Sa. */
const char *ui_weekday_short(int weekday);

/* Clamp a window position so its title bar stays inside the work area. */
void ui_clamp_window(int *x, int *y, int w, int h, int screen_w, int screen_h,
                     int top_bar, int task_bar_height);

/* Default window rectangle for a screen (with margin around the window). */
void ui_window_rect(int screen_w, int screen_h, int top_bar, int task_bar_height,
                    int *x, int *y, int *w, int *h);

/* Saved window geometry (0.1.0-beta.14): size and position per program.
 * Settings value: "x,y,w,h,max". valid = 1 after a successful parse. */
typedef struct {
    int x, y, w, h;
    int maximized;
    int valid;
} UiWinGeom;

/* Parse "x,y,w,h,max" into g (strict: no trailing text, w/h >= 420x260,
 * max 0 or 1). Returns 1 on success, 0 and g zeroed otherwise. */
int ui_geom_parse(const char *text, UiWinGeom *g);
/* Format g as "x,y,w,h,max". Returns the length, 0 for an invalid geometry. */
int ui_geom_format(const UiWinGeom *g, char *out, size_t out_size);
/* Fit a saved geometry into the work area of a (possibly different) screen:
 * clamp the size to the screen (min 420x260) and the position with
 * ui_clamp_window. Keeps the maximized flag. */
void ui_geom_fit(UiWinGeom *g, int screen_w, int screen_h, int top_bar, int task_bar_height);

/* Volume after a settings code (0.1.0-beta.14): 1000 steps up by 10, -1000
 * steps down by 10, any other code sets the value directly. Always 0..100. */
int ui_volume_value(int volume, int code);

/* New vertical scroll position that makes the row (rows row_h high, row
 * starting at row * row_h) fully visible in a view of view_h pixels
 * (0.1.0-beta.14). The scroll position stays when the row is already fully
 * visible; the result is never negative. */
int ui_scroll_follow(int row, int row_h, int view_h, int scroll_y);

/* Progress text of a multi-entry file operation (0.1.0-beta.14):
 * "Kopiere 12/80: name", cut to out_size. Returns the written length, 0 for
 * bad arguments (no verb, total < 2, done outside 1..total). */
int ui_op_progress_text(const char *verb, int done, int total, const char *name,
                        char *out, size_t out_size);

/* Label of the drop-target hint while a Files row is dragged
 * (0.1.0-beta.14): "Kopieren nach Bilder" or "Verschieben nach /".
 * Returns the written length, 0 for bad arguments. */
int ui_drop_label(int copy, const char *target, char *out, size_t out_size);

/* Row picked in the search results (0.1.0-beta.14). kb_cur is the keyboard
 * cursor, first_sel the first selected row (both -1 when none), count the
 * number of hits. dir: 0 = Enter (open), -1 = Up, +1 = Down. Returns the row
 * 0..count-1, or -1 when there are no hits. */
int ui_search_row(int kb_cur, int first_sel, int count, int dir);

/* Format a clock value in 24h ("21:05") or 12h ("9:05 PM") mode. */
int ui_fmt_clock_mode(int hour, int minute, int use12h, char *out, size_t out_size);

/* Window snap edges. The four quarter edges fill one corner of the work area
 * (0.1.0-beta.11). */
enum {
    UI_SNAP_NONE = 0, UI_SNAP_LEFT = 1, UI_SNAP_RIGHT = 2, UI_SNAP_MAX = 3,
    UI_SNAP_TL = 4, UI_SNAP_TR = 5, UI_SNAP_BL = 6, UI_SNAP_BR = 7
};

/* 1 when edge is one of the quarter snaps. */
int ui_snap_is_quarter(int edge);
/* Short German name of a snap target for the drag preview ("Links", "Viertel oben links", ...). */
const char *ui_snap_name(int edge);

/* Snap a window rect to the left half, right half, full work area or a quarter. */
void ui_snap_rect(int edge, int screen_w, int screen_h, int top_bar, int task_bar_height,
                  int *x, int *y, int *w, int *h);

/* Clamp a new window size while resizing from the bottom-right corner. */
void ui_resize_clamp(int *w, int *h, int x, int y, int screen_w, int screen_h,
                     int top_bar, int task_bar_height);

/* Move a grid selection (2 columns) with left/right/up/down. Returns -1 for none. */
int ui_grid_move(int current, int dx, int dy, int count);

/* Shell settings (background tone, wallpaper pattern, ambient animation,
 * 12h clock, accent colour, taskbar position, clock seconds, notification
 * tone, idle screen lock, language, display user name).
 * Pattern: 0 grid, 1 stripes, 2 blocks, 3 plain. */
#define UI_USER_MAX 20
typedef struct {
    int theme;
    int pattern;
    int anim;
    int clock12;
    unsigned accent;
    int taskbar_top;   /* 0 taskbar at the bottom, 1 taskbar at the top */
    int taskbar_size;  /* 0 small (40 px), 1 medium (48 px), 2 large (60 px) */
    int taskbar_show_start;  /* 1 = Start button visible on the taskbar */
    int taskbar_show_status; /* 1 = network status text visible */
    int taskbar_show_bell;   /* 1 = notification bell visible */
    int taskbar_show_clock;  /* 1 = clock button visible */
    int taskbar_autohide;    /* 1 = taskbar hides, reveal strip at the edge */
    int notify_allowed; /* 1 notifications and toasts are allowed, 0 they are dropped */
    int show_seconds;  /* clock shows seconds */
    int sound;         /* notification tone on/off */
    int volume;        /* tone volume 0..100 */
    int muted;         /* 1 = muted in the top bar (volume value is kept) */
    int net_on;        /* 1 = network connection on (quick panel switch) */
    int timeout_min;   /* lock the screen after this many idle minutes; 0 = off */
    int lang;          /* 0 German, 1 English */
    int update_check;  /* 1 = automatic GitHub update check (opt-in privacy switch) */
    int update_channel; /* 0 stable, 1 beta (includes pre-releases) */
    int net_services;  /* 1 = network/time services allowed (opt-in privacy switch) */
    int telemetry;     /* 1 = telemetry/crash reports allowed (none sent yet, opt-in) */
    int store_online;  /* 1 = App-Store network access allowed (opt-in) */
    char user[UI_USER_MAX + 1]; /* display user name */
} UiSettings;

/* Default accent: amber #d9a441. */
#define UI_ACCENT_DEFAULT 0xd9a441u
#define UI_ACCENT_LIGHT_DEFAULT 0xe2ba70u

/* Return a lighter variant of an RGB accent for hover/pressed states. */
unsigned ui_accent_light(unsigned rgb);

/* Perceived brightness of an RGB colour (0..255, integer weighted). */
int ui_accent_luma(unsigned rgb);

/* Make an RGB accent bright enough for dark text on top (keeps hue, mixes
 * toward white when needed). Always returns a readable accent. */
unsigned ui_accent_readable(unsigned rgb);

/* Theme mode: 0 dark, 1 light, 2 automatic by the clock. Returns 1 when the
 * theme is light at the given hour (7..18 light, 19..6 dark in auto mode). */
int ui_theme_light(int theme, int hour);

/* Taskbar height in pixels for the taskbar size setting (0/1/2 -> 40/48/60). */
int ui_taskbar_height(int size);

/* Recent apps list: move app to the front (MRU) and cap the list at max.
 * Returns the new count. */
#define UI_RECENT_MAX 3
int ui_recent_push(int *list, int count, int max, int app);

/* 1 when name is 1..UI_USER_MAX characters: letters, digits, dot, dash, underscore. */
int ui_user_valid(const char *name);
void ui_settings_default(UiSettings *s);
int ui_settings_parse(const char *text, UiSettings *s);
void ui_settings_format(const UiSettings *s, char *out, size_t out_size);

/* Clock with optional seconds in 24h ("21:05:09") or 12h ("9:05:09 PM") mode. */
int ui_fmt_clock_ex(int hour, int minute, int second, int use12h, int with_seconds,
                    char *out, size_t out_size);

/* Weekday short name in German (0) or English (1): 0 = Sunday .. 6 = Saturday. */
const char *ui_weekday_short_lang(int weekday, int lang);

/* Date line like "Mo, 28.12.2026" (German) or "Mon, 28.12.2026" (English). */
int ui_fmt_date(int weekday, int day, int month, int year, int lang, char *out, size_t out_size);

/* Work area below the bars: y offset and height. With the taskbar on top the
 * status bar moves under it, so the free height stays the same. */
void ui_work_area(int screen_h, int taskbar_top, int top_bar, int task_bar_height,
                  int *work_y, int *work_h);

/* 1 when the idle timeout is on and the last input is at least timeout_min old. */
int ui_idle_expired(long last_activity_ms, long now_ms, int timeout_min);

/* Network state change: 1 = connected, -1 = disconnected, 0 = no change. */
int ui_net_transition(int was_up, int is_up);

/* Update notice text for a new version. Returns 1 and fills out when old_version
 * is non-empty and differs from new_version; 0 otherwise. */
int ui_update_notice(const char *old_version, const char *new_version, char *out, size_t out_size);

/* ---------- notifications ----------
 * Pure store for the notification centre. Newest entry is index 0; the oldest
 * entry is dropped when the list is full. kind: 0 info, 1 success, 2 error. */
#define UI_NOTIFY_MAX 20
#define UI_NOTIFY_APP 24
#define UI_NOTIFY_TITLE 48
#define UI_NOTIFY_BODY 160

typedef struct {
    int used;
    int unread;
    int kind;
    int hhmm;        /* minutes since midnight, for the time on the entry */
    char app[UI_NOTIFY_APP];
    char title[UI_NOTIFY_TITLE];
    char body[UI_NOTIFY_BODY];
} UiNotice;

typedef struct {
    UiNotice n[UI_NOTIFY_MAX];
    int count;
    int dnd;         /* 1 = Do Not Disturb: collect only, no toast */
} UiNotifyCenter;

void ui_notify_init(UiNotifyCenter *c);
/* Add one notification. Returns 1 when a toast should be shown (DND off), else 0. */
int ui_notify_push(UiNotifyCenter *c, const char *app, const char *title, const char *body,
                   int kind, int hhmm);
int ui_notify_dismiss(UiNotifyCenter *c, int idx);
void ui_notify_clear(UiNotifyCenter *c);
void ui_notify_mark_read(UiNotifyCenter *c, int idx);
int ui_notify_unread(const UiNotifyCenter *c);
void ui_notify_set_dnd(UiNotifyCenter *c, int on);

/* ---------- password change ---------- */
enum {
    UI_PWCHANGE_OK = 0,
    UI_PWCHANGE_OLD_WRONG = 1,
    UI_PWCHANGE_INVALID = 2,
    UI_PWCHANGE_MISMATCH = 3,
    UI_PWCHANGE_NO_RECORD = 4,
    UI_PWCHANGE_SAME = 5
};
/* Validate a password change against the login.conf text. */
int ui_password_change_check(const char *conf_text, const char *old_pw, const char *new_pw,
                             const char *repeat);

/* ---------- ambient background dots ----------
 * Six flat squares drift slowly over the work area and bounce off its edges
 * (no wrap-around). Integer-only and deterministic, so the motion can be
 * unit-tested. size is the edge length of one dot in pixels. */
#define UI_ANIM_DOTS 6

typedef struct {
    int x, y;
    int dx, dy;
} UiDot;

/* Place count dots evenly inside width x height and give them a slow
 * direction. Positions stay within [0, width-size] x [0, height-size]. */
void ui_anim_init(UiDot *dots, int count, int width, int height, int size);

/* Advance every dot by one pixel step and reflect it at the work-area edges. */
void ui_anim_step(UiDot *dots, int count, int width, int height, int size);

/* ---------- login password and lockout ----------
 * The password comes from the installation and is stored only as a salted
 * iterated SHA-256 hash in /etc/valeos/login.conf:
 *   valeos-pw-v1 <16 hex salt> <64 hex hash>
 * Valid passwords: policy minimum (default 4) to 64 printable ASCII
 * characters, no spaces. Existing login records stay checkable from 4. */
#define UI_PW_MIN 4
#define UI_PW_MAX 64
#define UI_PW_ITER 4096
#define UI_LOCKOUT_MAX_TRIES 3
#define UI_LOCKOUT_MS 15000

typedef struct {
    char salt[17];
    char hash[65];
} UiPasswordRecord;

typedef struct {
    int fails;
    long locked_until_ms;
} UiLockout;

/* 1 when salt is exactly 16 lowercase hex characters. */
int ui_password_salt_valid(const char *salt);

/* Policy minimum (4..64) for new passwords; loaded from security-policy.conf. */
int ui_password_min_length(void);
/* Parse password_min_length from policy text. Returns 4..64 or 0 if invalid. */
int ui_password_parse_min_length(const char *text);
/* Set the minimum for new passwords. Returns 1 when accepted (4..64). */
int ui_password_set_min_length(int min);

/* 1 when pw has policy minimum..64 printable characters and no spaces. */
int ui_password_valid(const char *pw);

/* Mask pw with one '*' per character into out (always NUL-terminated). */
void ui_password_mask(const char *pw, char *out, size_t out_size);

/* Iterated salted SHA-256 as 64 lowercase hex characters. Returns 0 on success. */
int ui_password_hash(const char *pw, const char *salt, char *out, size_t out_size);

/* Build a complete login.conf line for pw (0 on success). */
int ui_password_make_record(const char *pw, const char *salt, char *out, size_t out_size);

/* Parse a login.conf line. Returns 0 when the record is valid, -1 otherwise. */
int ui_password_parse(const char *text, UiPasswordRecord *rec);

/* Check pw against the login.conf text: 1 match, 0 wrong, -1 no valid record. */
int ui_password_check(const char *pw, const char *conf_text);

void ui_lockout_reset(UiLockout *l);
long ui_lockout_ms_left(const UiLockout *l, long now_ms);
int ui_lockout_is_locked(const UiLockout *l, long now_ms);
int ui_lockout_tries_left(const UiLockout *l, long now_ms);

/* Count one wrong try. Returns the lockout duration in ms when this try
 * triggers (or extends) the lockout, otherwise 0. */
int ui_lockout_fail(UiLockout *l, long now_ms);

/* ---------- window manager ----------
 * Pure state for open windows: z-order, the active window, the MRU list used
 * by Alt+Tab, minimize/restore, snap, move and resize. Integer only, so all
 * rules can be unit-tested on the host. */
#define UI_WIN_MAX 12

/* A double click on a title bar within this many milliseconds toggles maximize. */
#define UI_DOUBLE_CLICK_MS 600

/* Resize edges for ui_wm_resize. */
enum { UI_RESIZE_LEFT = 1, UI_RESIZE_RIGHT = 2, UI_RESIZE_TOP = 4, UI_RESIZE_BOTTOM = 8 };

typedef struct { int x, y, w, h; } UiRect;

typedef struct {
    int exists;
    int minimized;
    int maximized;   /* fills the work area (Snap MAX) */
    int snap;        /* 0 none, UI_SNAP_LEFT, UI_SNAP_RIGHT */
    UiRect cur;      /* visible rectangle */
    UiRect restore;  /* rectangle restored from snap/maximize */
} UiWinState;

typedef struct {
    UiWinState w[UI_WIN_MAX];
    int z[UI_WIN_MAX];      /* bottom to top */
    int nz;
    int active;             /* -1 = no active window */
    int mru[UI_WIN_MAX];    /* most recent first (Alt+Tab order) */
    int nmru;
} UiWinMan;

typedef struct { int open; int idx; } UiAltTab;

void ui_wm_init(UiWinMan *m);
/* Create window id with rectangle r and make it active (or focus it if it exists). */
int ui_wm_open(UiWinMan *m, int id, UiRect r);
void ui_wm_close(UiWinMan *m, int id);
/* Bring a window to the front, unminimize it and make it active. */
void ui_wm_focus(UiWinMan *m, int id);
/* Hide a window; a different window becomes active (or none). */
void ui_wm_minimize(UiWinMan *m, int id);
void ui_wm_minimize_all(UiWinMan *m);
/* Taskbar button click: minimized -> restore, active -> minimize, else focus. */
void ui_wm_task_click(UiWinMan *m, int id);
/* Snap to half/full work area (edge: UI_SNAP_LEFT/RIGHT/MAX) or restore (UI_SNAP_NONE). */
void ui_wm_snap(UiWinMan *m, int id, int edge, int screen_w, int screen_h,
                int top_bar, int task_bar_height);
/* Drag a window by (dx, dy); stays inside the work area. Snapped/maximized windows do not move. */
void ui_wm_move(UiWinMan *m, int id, int dx, int dy, int screen_w, int screen_h,
                int top_bar, int task_bar_height);
/* Resize from the given edges by (dx, dy); keeps the minimum size and the work area. */
void ui_wm_resize(UiWinMan *m, int id, int edges, int dx, int dy, int screen_w, int screen_h,
                  int top_bar, int task_bar_height);
/* Snap edge for a title-bar drag released at pointer position, or UI_SNAP_NONE. */
int ui_wm_drop_edge(int pointer_x, int pointer_y, int screen_w, int top_bar);
/* Same with the full screen and taskbar geometry: near a screen corner the
 * quarters win over the edge halves (0.1.0-beta.11). */
int ui_wm_drop_edge_ex(int pointer_x, int pointer_y, int screen_w, int screen_h, int top_bar,
                       int task_bar_height);
/* Topmost visible window under (x, y), walking the z-order from top to bottom.
 * Returns the window id, or -1 when no window is there. */
int ui_wm_top_at(const UiWinMan *m, int x, int y);

/* Alt+Tab: begin marks the current window, next moves through the MRU list,
 * commit focuses the selection and cancel leaves everything as it was. */
void ui_alt_tab_begin(const UiWinMan *m, UiAltTab *at);
void ui_alt_tab_next(const UiWinMan *m, UiAltTab *at, int dir);
int ui_alt_tab_selected(const UiWinMan *m, const UiAltTab *at);
int ui_alt_tab_commit(UiWinMan *m, UiAltTab *at);
void ui_alt_tab_cancel(UiAltTab *at);

/* Search entries for the start menu: an application name or a settings page,
 * each with extra keywords (space separated). A hit matches name or keywords. */
typedef struct { const char *name; const char *keywords; } UiSearchItem;
int ui_filter_items(const UiSearchItem *items, int count, const char *query, int *out_indices);

/* ---------- files app (0.5.2) ---------- */
#define UI_FILE_MAX 512
#define UI_FILE_NAME 160
typedef struct {
    char name[UI_FILE_NAME]; /* base name, or relative path "Sub/Datei.txt" for search results */
    int is_dir;
    long long size;          /* bytes; 0 for directories */
    long mtime;              /* Unix time */
    unsigned mode;           /* st_mode permissions and type (0.1.0-beta.20) */
    unsigned uid;            /* owner id */
    unsigned gid;            /* group id */
} UiFileEntry;

/* Format permission bits as "rwxr-xr-x" (mode & 0777, 9 chars + NUL). */
void ui_perm_format(unsigned mode, char out[10]);
/* Parse octal permissions "644" or "0644" (1..4 octal digits, max 07777). */
int ui_perm_parse(const char *text, unsigned *mode);
/* Parse a numeric id or a non-negative decimal uid/gid; returns 0 on success. */
int ui_id_parse(const char *text, unsigned *id);

enum { UI_SORT_NAME = 0, UI_SORT_SIZE = 1, UI_SORT_DATE = 2 };
/* Sort entries: directories always before files; inside each group by key
 * (NAME: case-insensitive, umlauts folded, byte-compare fallback; SIZE; DATE).
 * desc reverses the order inside each group. Returns 0. */
int ui_files_sort(UiFileEntry *e, int n, int key, int desc);

/* Human readable size: "512 B", "1,5 KiB", "2,3 MiB", "1,2 GiB", "3,4 TiB"
 * (1024 steps, one decimal from KiB on, German decimal comma, negative = "0 B"). */
void ui_files_size(long long bytes, char *out, size_t n);

/* Local time as "28.12.2026 08:15" (localtime_r). */
void ui_files_time(long mtime, char *out, size_t n);

/* 1 when the query is empty or is a case-insensitive substring of text,
 * with German umlauts folded (ä→a, ö→o, ü→u, ß→ss; also for the query). */
int ui_files_matches(const char *text, const char *query);

/* Filter entries for the search field. Without recursive the base name is
 * matched; with recursive the whole stored path (entry name) is matched, so
 * "Projekte/Rezept.txt" matches both "rezept" and "projekte". Copies kept
 * entries to out (at most max) and returns the kept count. query "" keeps all. */
int ui_files_filter(const UiFileEntry *in, int n, const char *query, int recursive,
                    UiFileEntry *out, int max);

/* Normalise an absolute path: collapse "//", drop ".", resolve ".." against the
 * parent (never above "/"), no trailing slash except root "/". Returns 0, or -1
 * when the input is NULL, does not start with '/', or does not fit in out. */
int ui_path_normalize(const char *in, char *out, size_t n);

/* Join a directory and a single name ("/a" + "b" -> "/a/b", "/" + "b" -> "/b").
 * Returns -1 when name is not valid (ui_name_valid) or the result is too long. */
int ui_path_join(const char *dir, const char *name, char *out, size_t n);
/* Join a directory and a relative path of one or more valid names
 * ("/a" + "Sub/Datei.txt" -> "/a/Sub/Datei.txt"). Used for search results
 * whose stored name carries the relative path. Every segment must pass
 * ui_name_valid, and the result must stay inside dir. Returns 0, or -1. */
int ui_path_join_rel(const char *dir, const char *rel, char *out, size_t n);

/* Target path for renaming an entry of a listing (0.1.0-beta.9). old_name is
 * the name as shown in the list; a hit of the recursive search carries a
 * relative name ("Projekte/Datei"), so the new name stays in that subfolder.
 * Returns 0, or -1 for an invalid name or a result that is too long. */
int ui_rename_target(const char *dir, const char *old_name, const char *new_name, char *out, size_t n);
/* Drag and drop decision for dropping entries from src_dir into dst_dir:
 * 0 = same folder (nothing happens), 1 = move, 2 = copy (copy != 0),
 * -1 = invalid input. out_dir (size n) gets the normalized destination. */
int ui_dnd_plan(const char *src_dir, const char *dst_dir, int copy, char *out_dir, size_t n);

/* Parent directory of an absolute path ("/a/b" -> "/a", "/a" -> "/", "/" -> "/").
 * Always NUL-terminated; if out is too small, writes "/". */
void ui_path_parent(const char *path, char *out, size_t n);

/* Last path component ("/a/b" -> "b"); a trailing slash stays on the pointer
 * ("/a/" -> "a/"), "/" and "" return "". Pointer into path. */
const char *ui_path_base(const char *path);

/* 1 for a valid file name: 1..100 bytes, not "." or "..", no '/', no control
 * characters (< 0x20 or 0x7f). */
int ui_name_valid(const char *name);

/* 1 when the (normalised) path is a writable location for the Files app:
 * equal to or below /home, /root, /tmp, /var/tmp, /srv, /mnt, /media or
 * /run/media. System folders such as /etc, /bin, /usr, /boot, /proc are 0. */
int ui_files_writable(const char *path);

/* 1 when the path may be shown/read by the Files app: everything except /proc,
 * /sys and /dev, and /run is only readable for /run/media (and below). */
int ui_files_readable(const char *path);

#define UI_SEL_MAX 512
typedef struct {
    int n;                        /* number of rows */
    int anchor;                   /* shift-click anchor, -1 = none */
    unsigned char on[UI_SEL_MAX]; /* 1 = selected */
} UiSelection;

/* Multi-selection model. click: plain = select only idx; ctrl = toggle idx;
 * ctrl+shift = add range anchor..idx; shift = replace selection with range
 * anchor..idx (anchor unchanged, or idx when no valid anchor). anchor becomes
 * idx for plain and ctrl clicks. idx out of range or n > UI_SEL_MAX is ignored. */
void ui_sel_clear(UiSelection *s, int n);
void ui_sel_click(UiSelection *s, int idx, int ctrl, int shift);
int ui_sel_count(const UiSelection *s);
int ui_sel_has(const UiSelection *s, int idx);
void ui_sel_select_all(UiSelection *s);
/* Keyboard navigation in a list: row the next key moves to. act is UI_KBD_UP,
 * UI_KBD_DOWN, UI_KBD_HOME or UI_KBD_END; cur is the current row or -1 when
 * none is current. Up from -1 goes to the last row, Down/Home to the first,
 * End to the last. Up/Down stop at the ends. n <= 0 returns -1. */
enum { UI_KBD_UP = 1, UI_KBD_DOWN, UI_KBD_HOME, UI_KBD_END };
int ui_kb_step(int cur, int n, int act);
/* Carry a selection over to a new listing: rows keep their state when an
 * entry with the same name exists in new_e; the anchor follows its entry.
 * old_n and new_n are the row counts of the old and new listing. Returns the
 * number of rows selected in the new listing. */
int ui_sel_remap(UiSelection *s, const UiFileEntry *old_e, int old_n,
                 const UiFileEntry *new_e, int new_n);

/* 1 when moving the entries of the folder src_dir into dst_dir would move a
 * folder into itself or into one of its subfolders. Both paths are
 * normalised; invalid or NULL paths return 0. */
int ui_move_into_self(const char *src_dir, const char *dst_dir);

/* Free name inside the trash folder: "name", then "name (2)", "name (3)" ...
 * For files with an extension the extension stays at the end ("bild (2).bmp").
 * taken is the list of names already present in the trash. Truncates to fit. */
void ui_trash_name(const char *name, const char *const *taken, int ntaken, char *out, size_t n);

/* Trash metadata (0.1.0-beta.7): one record per line, "name<TAB>original path<TAB>deleted at".
 * ui_trash_meta_format writes one line without a trailing newline; tabs and line
 * breaks in the fields become spaces so the record stays one line. Returns 0, or
 * -1 when the buffer is too small or an argument is missing. ui_trash_meta_split
 * reads one line back: the name, the original path and the deletion time (epoch
 * seconds, 0 when missing). Missing fields stay empty. Returns 0 on a valid record
 * with a name, -1 when the name is missing. */
int ui_trash_meta_format(const char *name, const char *orig, long when, char *out, size_t n);
int ui_trash_meta_split(const char *line, char *name, size_t nn, char *orig, size_t no, long *when);

/* Permanently deleting needs a clear question (0.1.0-beta.7). Returns the title
 * and the message for an entry deleted for good: one named entry, or count
 * entries in the trash or in a folder. Both texts say that this cannot be undone. */
void ui_trash_perm_text(const char *name, int count, char *title, size_t tn, char *msg, size_t mn);

/* 1 when data looks like text: no NUL byte in the first 512 bytes and at most
 * 30 % of those bytes are non-printable (allowed: tab, LF, CR, >= 0x20 except 0x7f). */
int ui_files_is_text(const unsigned char *data, size_t n);

/* Copy at most min(n, max_bytes) bytes of data into out (NUL-terminated, at most
 * out_size-1 bytes). Never cuts a UTF-8 sequence in the middle (backs off
 * trailing continuation bytes). *truncated = 1 when bytes were left out. */
void ui_text_clip(const char *data, size_t n, char *out, size_t out_size, size_t max_bytes, int *truncated);

typedef struct { int w, h; unsigned char *rgb; } UiImage; /* rgb = w*h*3 bytes, R,G,B */
void ui_image_free(UiImage *img);
/* Decode a binary PPM (P6, maxval 1..255, '#' comments allowed) or an
 * uncompressed BMP (24 or 32 bpp, bottom-up or top-down, 4-byte row padding).
 * Returns 0 and fills out (rgb = malloc), or -1 for unsupported/corrupt data
 * (e.g. PNG), zero size, or more than 16 million pixels. */
int ui_image_decode(const unsigned char *data, size_t n, UiImage *out);
/* Nearest-neighbour scale so the image fits into max_w x max_h; never
 * upscales (small images are copied unchanged). Returns 0, out->rgb = malloc. */
int ui_image_fit(const UiImage *src, int max_w, int max_h, UiImage *out);

/* ---------- 0.1.0-beta.8 helpers ---------- */

/* Trash size line for the trash view: "Papierkorb leer" for no entries, else
 * "N Eintrag/Eintraege · X belegt" with the used space from ui_files_size.
 * Returns 0, or -1 when out is missing or empty. */
int ui_trash_size_text(int count, long long bytes, char *out, size_t n);

/* Place a context menu of size w x h at (x, y) so it stays fully on screen:
 * at least 8 px from the left/right edge, 8 px above task_y and 4 px below
 * work_top. Writes the clamped position to out_x/out_y. */
void ui_ctx_place(int x, int y, int w, int h, int screen_w, int task_y, int work_top,
                  int *out_x, int *out_y);

/* Render a decoded image for the viewer: rotate (rot degrees clockwise, one of
 * 0/90/180/270), zoom (percent, 10..800; small images get bigger too) and fit
 * into max_w x max_h with nearest-neighbour sampling. Returns 0 and fills out
 * (rgb = malloc), or -1 for invalid input or too many pixels. */
int ui_image_render(const UiImage *src, int rot, int zoom_pct, int max_w, int max_h, UiImage *out);

/* ---------- 0.1.0-beta.12: top bar, quick panel, calendar ---------- */

/* Network snapshot for the top bar. The shell fills it from /sys, /proc and
 * wireless ioctls; the formatting helpers below are pure and unit-tested. */
enum { UI_NET_NONE = 0, UI_NET_LAN = 1, UI_NET_WIFI = 2 };
typedef struct {
    int kind;       /* UI_NET_NONE, UI_NET_LAN or UI_NET_WIFI */
    int enabled;    /* 0 = switched off in the quick panel */
    int up;         /* link or connection is up */
    char iface[16]; /* interface name, e.g. "eth0" or "wlan0" */
    char ssid[33];  /* Wi-Fi network name when known */
    int signal;     /* 0..100 for Wi-Fi, -1 when unknown or LAN */
} UiNetInfo;

/* Signal bars 0..4 for a quality value 0..100. */
int ui_net_signal_bars(int quality);
/* One-line network status: "WLAN Heimat 80%", "LAN verbunden", "LAN getrennt",
 * "WLAN getrennt", "Netz aus" or "Kein Netz" (English variants for lang=1). */
void ui_net_line(const UiNetInfo *n, int lang, char *out, size_t out_size);
/* Short second line: "Signal 80%", "Kein Kabel angeschlossen",
 * "Nicht verbunden", "Kein Netzwerkanschluss gefunden" or "" for LAN up. */
void ui_net_hint(const UiNetInfo *n, int lang, char *out, size_t out_size);
/* Effective volume: 0 when muted, else volume clamped to 0..100. */
int ui_volume_effective(int volume, int muted);

/* ---------- network settings area (Settings > Netzwerk) ---------- */

#define UI_NET_NET_MAX 16
#define UI_NET_SSID_MAX 65
typedef struct {
    char ssid[UI_NET_SSID_MAX];
    int signal;    /* 0..100 */
    int secure;    /* 1 = password needed */
    int saved;     /* 1 = stored in wpa_supplicant.conf */
    int connected; /* 1 = currently connected */
} UiWifiNet;

typedef struct {
    int wifi_present;
    int wifi_enabled;
    int wifi_connected;
    char wifi_iface[16];
    char wifi_ssid[UI_NET_SSID_MAX];
    int wifi_signal;       /* 0..100, -1 when unknown */
    char lan_iface[16];
    int lan_up;
    char lan_ip[64];
    char lan_method[16];   /* "dhcp", "static" or "none" */
    int fields;            /* number of recognised key=value lines */
} UiNetStatus;

/* Parse the text protocol of valeos-network.sh (status/scan): key=value lines,
 * ERR<TAB>code lines, NET<TAB>ssid<TAB>signal<TAB>secure<TAB>saved<TAB>connected
 * and SAVED<TAB>ssid lines. Unknown lines are ignored. */
int ui_net_status_parse(const char *text, UiNetStatus *out);
int ui_net_scan_parse(const char *text, UiWifiNet *out, int max);
int ui_net_saved_parse(const char *text, char (*out)[UI_NET_SSID_MAX], int max);
/* Code of the first ERR<TAB>code line into out (empty string when none). */
void ui_net_reply_error(const char *text, char *out, size_t out_size);
/* Clear message for a script error code (German for lang=0, English for 1). */
void ui_net_error_text(const char *code, int lang, char *out, size_t out_size);
/* LAN card line: "LAN (Kabel) · DHCP · IP 10.0.2.15", "LAN (Kabel) · Getrennt"
 * or "Kein LAN-Adapter gefunden." (English variants for lang=1). */
void ui_net_lan_line(const UiNetStatus *s, int lang, char *out, size_t out_size);
/* Wi-Fi line: "Verbunden mit Heimnetz (78 %)", "WLAN getrennt",
 * "WLAN ist ausgeschaltet." or "Kein WLAN-Modul gefunden." */
void ui_net_wifi_line(const UiNetStatus *s, int lang, char *out, size_t out_size);
/* Password check for a WLAN connection: 0 = ok, 1 = too short (8..63),
 * 2 = too long, 3 = control characters. Empty is ok for an open network. */
int ui_net_password_check(const char *password, int secure);
/* Map a network script snapshot to the top-bar network info. */
void ui_net_status_apply(const UiNetStatus *s, int net_on, UiNetInfo *info);

/* Calendar month math, Monday = first column (0..6). */
int ui_cal_days_in_month(int year, int month);
int ui_cal_first_weekday(int year, int month);
int ui_cal_month_step(int year, int month, int delta, int *out_year, int *out_month);

/* ---------- 0.1.0-beta.21: screenshot ---------- */
/* Filename "Bildschirmfoto-YYYYMMDD-HHMMSS.ppm" for a timestamp in local
 * time. Returns 0 on success, -1 on bad input or a too small buffer. */
int ui_screenshot_name(long now_s, char *out, size_t out_size);
/* Convert a raw framebuffer (16, 24 or 32 bpp, with channel offsets/bits from
 * the framebuffer info) into packed 24-bit RGB rows. Returns 0 on success,
 * -1 on bad arguments or a stride smaller than one row. */
int ui_fb_to_rgb(const uint8_t *fb, int w, int h, int line_len, int bpp,
                 int r_off, int g_off, int b_off, int r_bits, int g_bits, int b_bits,
                 uint8_t *rgb);
const char *ui_month_name(int month, int lang);

/* ---------- 0.1.0-beta.13: taskbar preview, grouping, window state ---------- */

/* Group id for taskbar grouping: the second Files window (files2_id) shares
 * the group of the first one (files_id); every other window is its own group. */
int ui_win_group(int win_id, int files_id, int files2_id);
/* Collect the existing windows of the same group as win_id, top of the
 * z-order first. Returns the number written to out (at most max). */
int ui_task_group(const UiWinMan *m, int win_id, int files_id, int files2_id, int *out, int max);
/* State flags of one window: 0 = not open, 4 = open, +1 active, +2 minimized. */
int ui_win_state_flags(const UiWinMan *m, int id);
/* Place the taskbar preview panel near a window button: centred over the
 * button, clamped 8 px inside the screen; above the taskbar at the bottom,
 * below the top bar when the taskbar is on top. */
void ui_preview_place(int btn_x, int btn_w, int panel_w, int panel_h, int screen_w, int screen_h,
                      int taskbar_top, int top_h, int task_h, int *x, int *y);

/* ---------- 0.1.0-beta.14: partition table restore, taskbar button width ---------- */

#define UI_RESTORE_MAX 8
typedef struct {
    char name[80];   /* backup id, e.g. "sda-20261229T120000Z" */
    char disk[64];   /* whole disk, e.g. "/dev/sda" */
    char time[24];   /* UTC stamp YYYYMMDDTHHMMSSZ from the backup meta */
    long long sectors;
    int source;      /* 0 = RAM (/run/valeos/backups), 1 = system (/var/lib/valeos/backups) */
} UiBackup;

/* Parse the reply of the daemon BACKUPS command: lines "BK|name|disk|time|
 * sectors|source" after "OK|". Malformed lines are skipped and a name is
 * listed once (the first line wins). Returns the number of backups written
 * to out (0..max), or 0 for an ERR reply, NULL input or empty out. */
int ui_backup_parse(const char *reply, UiBackup *out, int max);
/* "20261229T120000Z" -> "29.12.2026, 12:00 UTC". An invalid stamp is copied
 * unchanged. Returns 0, or -1 when out is NULL or too small. */
int ui_backup_when(const char *stamp, char *out, size_t n);
/* 1 when the typed word is the restore confirmation token. */
int ui_restore_token_ok(const char *token);
/* Remove the last UTF-8 character from a NUL-terminated string in place: the
 * trailing continuation bytes (10xxxxxx) and the lead byte before them. ASCII
 * loses one byte. Returns the new length (0 for NULL or an empty string). */
int ui_text_backspace(char *buf);
/* Format an uptime in seconds for the system overview (0.1.0-beta.14):
 * "< 1 min", "59 min", "2 h 05 min" or "3 d 04 h". Language-neutral units.
 * Negative values count as 0. Returns the written length (NUL not counted). */
int ui_format_uptime(long seconds, char *out, size_t out_size);
/* Width of one taskbar window button: 200 px, shrinks (6 px gap, down to 40
 * px) so `count` buttons fit between the Start button (x = 96) and the
 * status area (x = win_w - 430). */
int ui_taskbar_btn_width(int count, int win_w);

/* ---------- 0.1.0-beta.14: notes app helpers ---------- */

#define UI_NOTE_NAME_MAX 64

/* Clean a note title into a safe file name base: trim spaces, dots and dashes
 * at both ends, map control characters and / \ : * ? " < > | to one dash
 * (runs collapsed), collapse spaces, cap at out_size-1 bytes without cutting
 * a UTF-8 sequence. An empty result becomes "Notiz". Returns the length. */
size_t ui_note_name(const char *in, char *out, size_t out_size);

/* Number of words in a text: runs of non-whitespace bytes (space, tab, CR, LF,
 * form feed, vertical tab). UTF-8 bytes count as part of a word. */
int ui_note_words(const char *text);

/* Status line of the notes window: "N Wort/Wörter · M Zeichen · state" with
 * state 0 = gespeichert, 1 = ungespeichert, 2 = neu. Returns the written
 * length (0 on bad arguments). */
int ui_note_status_text(int words, int chars, int state, char *out, size_t out_size);

/* ---------- 0.1.0-beta.23: new file names ---------- */

/* Candidate name for a new file: n=1 gives "<base><ext>", n>=2 gives
 * "<base> <n><ext>" (e.g. "Neue Datei.txt", "Neue Datei 2.txt"). Returns the
 * length or 0 when the arguments are bad or the output is too small. */
size_t ui_new_file_name(const char *base, const char *ext, int n, char *out, size_t out_size);

/* ---------- 0.1.0-beta.22: calculator in the start search, text clipboard ---------- */

#define UI_CLIP_MAX 4096

/* Evaluate a short arithmetic expression for the start search. Accepts
 * numbers with '.' or ',' as decimal separator, the binary operators + - * /
 * and ^ (power), postfix % (divide by 100) and parentheses; a leading or
 * trailing '=' is ignored. `comma` selects ',' as decimal separator in the
 * result. Returns 1 and writes the formatted result (integers without
 * decimals, otherwise up to six trimmed decimals) when the input is a valid
 * expression that uses at least one operator, stays inside (-1e12, 1e12) and
 * has no division by zero. Returns 0 otherwise (out is cleared). */
int ui_calc_eval(const char *expr, int comma, char *out, size_t outn);
/* Copy a text into a single-line clipboard entry: CR is dropped, LF and TAB
 * become one space, and the text is cut to cap-1 bytes without splitting a
 * UTF-8 sequence. Returns the stored length; clip is "" for NULL. */
size_t ui_clip_take(char *clip, size_t cap, const char *text);
/* Bytes of `add` that fit into `room` bytes without splitting a UTF-8
 * sequence (0 for NULL or no room). */
size_t ui_text_fit(const char *add, size_t room);

#endif
