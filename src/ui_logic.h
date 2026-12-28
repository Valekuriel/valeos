/* Pure UI helpers shared by the ValeOS shell and host-side unit tests. */
#ifndef VALEOS_UI_LOGIC_H
#define VALEOS_UI_LOGIC_H

#include <stddef.h>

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

/* Format a clock value in 24h ("21:05") or 12h ("9:05 PM") mode. */
int ui_fmt_clock_mode(int hour, int minute, int use12h, char *out, size_t out_size);

/* Window snap edges. */
enum { UI_SNAP_NONE = 0, UI_SNAP_LEFT = 1, UI_SNAP_RIGHT = 2, UI_SNAP_MAX = 3 };

/* Snap a window rect to the left half, right half or full work area. */
void ui_snap_rect(int edge, int screen_w, int screen_h, int top_bar, int task_bar_height,
                  int *x, int *y, int *w, int *h);

/* Clamp a new window size while resizing from the bottom-right corner. */
void ui_resize_clamp(int *w, int *h, int x, int y, int screen_w, int screen_h,
                     int top_bar, int task_bar_height);

/* Move a grid selection (2 columns) with left/right/up/down. Returns -1 for none. */
int ui_grid_move(int current, int dx, int dy, int count);

/* Shell settings (background tone, wallpaper pattern, ambient animation,
 * 12h clock, accent colour). Pattern: 0 grid, 1 stripes, 2 blocks, 3 plain. */
typedef struct {
    int theme;
    int pattern;
    int anim;
    int clock12;
    unsigned accent;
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

void ui_settings_default(UiSettings *s);
int ui_settings_parse(const char *text, UiSettings *s);
void ui_settings_format(const UiSettings *s, char *out, size_t out_size);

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
 * Valid passwords: 4 to 64 printable ASCII characters, no spaces. */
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

/* 1 when pw has 4..64 printable characters and no spaces. */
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

#endif
