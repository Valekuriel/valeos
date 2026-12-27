/* ValeOS shell - flat, angular, dense. LVGL on fbdev with evdev pointer. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/un.h>
#include <unistd.h>
#include "lvgl.h"

#ifndef VALEOS_VERSION
#define VALEOS_VERSION "dev"
#endif

LV_FONT_DECLARE(valeos_font_14)
LV_FONT_DECLARE(valeos_font_16)
LV_FONT_DECLARE(valeos_font_20)
LV_FONT_DECLARE(valeos_font_24)
LV_FONT_DECLARE(valeos_font_28)

#define C_BG 0x1c1b19
#define C_PANEL 0x232120
#define C_LINE 0x3a3732
#define C_TEXT 0xe9e2d6
#define C_MUTED 0xa69d90
#define C_AMBER 0xd9a441
#define C_DARK 0x141312
#define C_RED 0xc4553d

#include "cursor_map.h"
#define CURSOR_W 12
#define CURSOR_H 18
static const lv_img_dsc_t cursor_img = {
    .header = {
        .cf = LV_IMG_CF_TRUE_COLOR_ALPHA,
        .always_zero = 0,
        .reserved = 0,
        .w = CURSOR_W,
        .h = CURSOR_H,
    },
    .data_size = sizeof(cursor_map),
    .data = cursor_map,
};

static int fb_fd = -1;
static uint8_t *fb_mem;
static struct fb_var_screeninfo vinfo;
static struct fb_fix_screeninfo finfo;
static size_t fb_size;
static lv_disp_draw_buf_t draw_buf;
static lv_color_t draw_buf_data[1024 * 768 / 4];
static lv_disp_drv_t disp_drv;
static lv_indev_drv_t indev_drv;
static int pointer_x = 512, pointer_y = 384, pointer_down = 0;
static int W = 1024, H = 768;
static lv_obj_t *page;
static lv_obj_t *cursor_obj;
static int cursor_x = -1, cursor_y = -1;
static char mode_text[64] = "LIVE-SYSTEM";
static lv_obj_t *confirm_text, *confirm_btn, *confirm_hint;
static char plan_id[64] = "";
char g_plan_msg[8192];
static void on_part_click(lv_event_t *e);

static void set_style(lv_obj_t *o, uint32_t bg, uint32_t border, int bw) {
    lv_obj_set_style_bg_color(o, lv_color_hex(bg), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(o, lv_color_hex(border), 0);
    lv_obj_set_style_border_width(o, bw, 0);
    lv_obj_set_style_radius(o, 0, 0);
    lv_obj_set_style_shadow_width(o, 0, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
}

static lv_obj_t *make_label(lv_obj_t *parent, const char *txt, int x, int y, int w, int h,
                            uint32_t color, const lv_font_t *font) {
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, txt);
    lv_obj_set_pos(l, x, y);
    if (w > 0) {
        lv_obj_set_width(l, w);
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    }
    if (h > 0) lv_obj_set_height(l, h);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_obj_set_style_text_font(l, font, 0);
    return l;
}

static lv_obj_t *make_btn(lv_obj_t *parent, const char *txt, int x, int y, int w, int h,
                          int primary, lv_event_cb_t cb, void *user) {
    lv_obj_t *b = lv_btn_create(parent);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    set_style(b, primary ? C_AMBER : C_PANEL, primary ? C_AMBER : C_LINE, 1);
    lv_obj_set_style_bg_color(b, lv_color_hex(0xe7b24f), LV_STATE_PRESSED);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_color(l, lv_color_hex(primary ? C_DARK : C_TEXT), 0);
    lv_obj_set_style_text_font(l, &valeos_font_16, 0);
    lv_obj_center(l);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);
    return b;
}

/* Home tiles: clear title with a smaller subtitle, both left aligned. */
static lv_obj_t *make_tile(lv_obj_t *parent, const char *title, const char *subtitle,
                           int x, int y, int w, int h, int primary, lv_event_cb_t cb, void *user) {
    lv_obj_t *b = lv_btn_create(parent);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    set_style(b, primary ? C_AMBER : C_PANEL, primary ? C_AMBER : C_LINE, 1);
    lv_obj_set_style_bg_color(b, lv_color_hex(0xe7b24f), LV_STATE_PRESSED);
    lv_obj_set_style_pad_left(b, 24, 0);
    lv_obj_set_style_pad_right(b, 24, 0);
    lv_obj_t *t = lv_label_create(b);
    lv_label_set_text(t, title);
    lv_obj_set_style_text_color(t, lv_color_hex(primary ? C_DARK : C_TEXT), 0);
    lv_obj_set_style_text_font(t, &valeos_font_20, 0);
    lv_obj_align(t, LV_ALIGN_TOP_LEFT, 24, 22);
    lv_obj_t *s = lv_label_create(b);
    lv_label_set_text(s, subtitle);
    lv_obj_set_width(s, w - 48);
    lv_label_set_long_mode(s, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(s, lv_color_hex(primary ? C_DARK : C_MUTED), 0);
    lv_obj_set_style_text_opa(s, primary ? LV_OPA_80 : LV_OPA_COVER, 0);
    lv_obj_set_style_text_font(s, &valeos_font_14, 0);
    lv_obj_align(s, LV_ALIGN_TOP_LEFT, 24, 57);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);
    return b;
}

static void header(const char *section) {
    lv_obj_t *h = lv_obj_create(page);
    lv_obj_set_pos(h, 0, 0);
    lv_obj_set_size(h, W, 64);
    set_style(h, C_PANEL, C_LINE, 1);
    lv_obj_clear_flag(h, LV_OBJ_FLAG_SCROLLABLE);
    make_label(h, "VALEOS", 28, 14, 0, 0, C_AMBER, &valeos_font_28);
    make_label(h, section, 170, 22, 0, 0, C_TEXT, &valeos_font_20);
    make_label(h, mode_text, W - 290, 23, 260, 0, C_MUTED, &valeos_font_14);
}

static lv_obj_t *new_page(const char *section) {
    if (page) lv_obj_del(page);
    page = lv_obj_create(lv_scr_act());
    lv_obj_set_pos(page, 0, 0);
    lv_obj_set_size(page, W, H);
    set_style(page, C_BG, C_BG, 0);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    header(section);
    return page;
}

static void footer(const char *text) {
    lv_obj_t *f = lv_obj_create(page);
    lv_obj_set_pos(f, 0, H - 36);
    lv_obj_set_size(f, W, 36);
    set_style(f, C_PANEL, C_LINE, 1);
    lv_obj_clear_flag(f, LV_OBJ_FLAG_SCROLLABLE);
    make_label(f, text, 28, 10, W - 56, 0, C_MUTED, &valeos_font_14);
}

/* ---------- daemon ---------- */
static char *ask(const char *req) {
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return strdup("ERR|Dienst nicht erreichbar\n");
    struct sockaddr_un a;
    memset(&a, 0, sizeof(a));
    a.sun_family = AF_UNIX;
    strncpy(a.sun_path, "/run/valeos.sock", sizeof(a.sun_path) - 1);
    if (connect(fd, (struct sockaddr *)&a, sizeof(a)) < 0) {
        close(fd);
        return strdup("ERR|Plattendienst nicht erreichbar\n");
    }
    (void)!write(fd, req, strlen(req));
    (void)!write(fd, "\n", 1);
    size_t cap = 65536, len = 0;
    char *buf = malloc(cap);
    for (;;) {
        if (len + 4096 > cap) {
            cap *= 2;
            char *nb = realloc(buf, cap);
            if (!nb) break;
            buf = nb;
        }
        ssize_t n = read(fd, buf + len, cap - len - 1);
        if (n <= 0) break;
        len += (size_t)n;
    }
    buf[len] = 0;
    close(fd);
    return buf;
}

static void act_reboot(lv_event_t *e) { (void)e; free(ask("REBOOT")); }
static void act_poweroff(lv_event_t *e) { (void)e; free(ask("POWEROFF")); }

static void show_disks(void);
static void show_system(void);
static void show_confirm(void);
static void show_result(const char *ok, const char *msg);
static void to_disks(lv_event_t *e);
static void to_home(lv_event_t *e);
static void act_install(lv_event_t *e) { (void)e; show_disks(); }
static void act_system(lv_event_t *e) { (void)e; show_system(); }

/* ---------- home ---------- */
static void show_home(void) {
    new_page("SYSTEM");
    make_label(page, "ValeOS ist bereit.", 32, 92, 700, 0, C_TEXT, &valeos_font_28);
    make_label(page, "Linux-Kernel, eigene Oberfläche, sichere Installation.", 32, 132, 760, 0,
               C_MUTED, &valeos_font_16);
    make_tile(page, "ValeOS installieren", "Partition löschen, Platz nutzen",
              32, 186, 460, 110, 1, act_install, NULL);
    make_tile(page, "Laufwerke ansehen", "Platten und Partitionen prüfen",
              508, 186, 460, 110, 0, act_install, NULL);
    make_tile(page, "App-Store", "Flathub · folgt als nächstes Stück",
              32, 312, 460, 110, 0, NULL, NULL);
    make_tile(page, "System", "Version, Kernel und Speicher",
              508, 312, 460, 110, 0, act_system, NULL);
    make_label(page, "Hinweis: Secure Boot muss aus sein. Windows-Partitionen sind geschützt.",
               32, 446, W - 64, 0, C_MUTED, &valeos_font_14);
    make_label(page, "Installation löscht die gewählte Partition und alle Daten darauf.",
               32, 466, W - 64, 0, C_TEXT, &valeos_font_14);
    make_btn(page, "Neu starten", 32, H - 96, 220, 48, 0, act_reboot, NULL);
    make_btn(page, "Ausschalten", 268, H - 96, 220, 48, 0, act_poweroff, NULL);
    footer("ValeOS " VALEOS_VERSION "  ·  keine Telemetrie  ·  kein Ubuntu-Desktop");
}

/* ---------- system ---------- */
static void show_system(void) {
    new_page("SYSTEM");
    char buf[2048];
    int n = 0;
    n += snprintf(buf + n, sizeof(buf) - n, "Version:      ValeOS " VALEOS_VERSION "\nModus:        %s\n", mode_text);
    FILE *f = fopen("/proc/version", "r");
    if (f) {
        char line[512] = {0};
        if (fgets(line, sizeof(line), f))
            n += snprintf(buf + n, sizeof(buf) - n, "Kernel:       %s", line);
        fclose(f);
    }
    long mem = 0;
    f = fopen("/proc/meminfo", "r");
    if (f) {
        char k[64];
        long v;
        while (fscanf(f, "%63s %ld kB\n", k, &v) == 2) {
            if (!strcmp(k, "MemTotal:")) { mem = v; break; }
        }
        fclose(f);
    }
    n += snprintf(buf + n, sizeof(buf) - n, "Arbeitsspeicher: %ld MiB\nFirmware:     %s\n",
                  mem / 1024, access("/sys/firmware/efi", F_OK) == 0 ? "UEFI" : "BIOS");
    n += snprintf(buf + n, sizeof(buf) - n,
                  "\nOberfläche:   eigener C-Code, LVGL, Framebuffer\n"
                  "Platten:      libparted im root-Dienst valeosd\n"
                  "Start:        GRUB 2 für UEFI und BIOS\n"
                  "Netz/Store:   Treiber und TLS vorbereitet; Flathub folgt\n");
    make_label(page, "Systemübersicht", 32, 92, 800, 0, C_TEXT, &valeos_font_28);
    make_label(page, buf, 32, 146, W - 64, 420, C_TEXT, &valeos_font_16);
    make_btn(page, "Zurück", 32, H - 96, 220, 48, 0, to_home, NULL);
    footer("System");
}

/* ---------- disk scan ---------- */
typedef struct {
    char disk[128], psize[64], fstype[64], plabel[128], puuid[128], ppath[256];
    char pname[64], pstart[32], pend[32], pclass[32], preason[160];
} Part;
static Part parts[64];
static int nparts = 0;
typedef struct { char path[128], model[128], size[64], pttype[32]; } Disk;
static Disk disks[16];
static int ndisks = 0;
static char scan_note[512] = "";

static void parse_scan(const char *data) {
    nparts = 0;
    ndisks = 0;
    scan_note[0] = 0;
    char *copy = strdup(data ? data : "");
    char *save = NULL;
    for (char *line = strtok_r(copy, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        char *f[16] = {0};
        int nf = 0;
        char *p = line;
        while (nf < 16) {
            f[nf++] = p;
            char *q = strchr(p, '|');
            if (!q) break;
            *q = 0;
            p = q + 1;
        }
        if (!strcmp(f[0], "DISK") && nf >= 6 && ndisks < 16) {
            snprintf(disks[ndisks].path, sizeof(disks[ndisks].path), "%s", f[1]);
            snprintf(disks[ndisks].model, sizeof(disks[ndisks].model), "%s", f[2]);
            snprintf(disks[ndisks].size, sizeof(disks[ndisks].size), "%s", f[3]);
            snprintf(disks[ndisks].pttype, sizeof(disks[ndisks].pttype), "%s", f[4]);
            snprintf(mode_text, sizeof(mode_text), "%s", !strcmp(f[5], "uefi") ? "LIVE | UEFI" : "LIVE | BIOS");
            ndisks++;
        } else if (!strcmp(f[0], "PART") && nf >= 12 && nparts < 64) {
            Part *x = &parts[nparts++];
            memset(x, 0, sizeof(*x));
            snprintf(x->ppath, sizeof(x->ppath), "%s", f[1]);
            snprintf(x->pname, sizeof(x->pname), "%s", f[2]);
            snprintf(x->psize, sizeof(x->psize), "%s", f[3]);
            snprintf(x->fstype, sizeof(x->fstype), "%s", f[4]);
            snprintf(x->plabel, sizeof(x->plabel), "%s", f[5]);
            snprintf(x->puuid, sizeof(x->puuid), "%s", f[6]);
            snprintf(x->pstart, sizeof(x->pstart), "%s", f[7]);
            snprintf(x->pend, sizeof(x->pend), "%s", f[8]);
            snprintf(x->pclass, sizeof(x->pclass), "%s", f[9]);
            snprintf(x->preason, sizeof(x->preason), "%s", f[10]);
            snprintf(x->disk, sizeof(x->disk), "%s", f[11]);
        } else if (!strcmp(f[0], "NOTE")) {
            snprintf(scan_note, sizeof(scan_note), "%s", f[1]);
        }
    }
    free(copy);
}

static void human_size(const char *s, char *out, size_t n) {
    double v = atof(s);
    const char *u = "B";
    if (v >= 1024.0 * 1024 * 1024) { v /= 1024.0 * 1024 * 1024; u = "GiB"; }
    else if (v >= 1024.0 * 1024) { v /= 1024.0 * 1024; u = "MiB"; }
    else if (v >= 1024.0) { v /= 1024.0; u = "KiB"; }
    snprintf(out, n, "%.1f %s", v, u);
}

static void show_disks(void) {
    char *r = ask("SCAN");
    parse_scan(r);
    new_page("LAUFWERKE");
    if (ndisks == 0) {
        make_label(page, "Kein geeignetes Laufwerk gefunden.", 32, 110, W - 64, 0, C_TEXT, &valeos_font_20);
        make_label(page,
                   scan_note[0] ? scan_note
                                : "Zielplatte braucht mindestens 8 GiB und eine Partition, die gelöscht werden darf.",
                   32, 150, W - 64, 80, C_MUTED, &valeos_font_16);
        make_btn(page, "Zurück", 32, H - 96, 220, 48, 0, to_home, NULL);
        footer("Nur lesend. Es wurde nichts geändert.");
        free(r);
        return;
    }
    char sub[512], hs[64];
    human_size(disks[0].size, hs, sizeof(hs));
    snprintf(sub, sizeof(sub), "%s  |  %s  |  %s  |  %s", disks[0].path, disks[0].model, hs,
             disks[0].pttype[0] ? disks[0].pttype : "keine Partitionstabelle");
    make_label(page, "Partition wählen", 32, 84, 600, 0, C_TEXT, &valeos_font_28);
    make_label(page, sub, 32, 124, W - 64, 0, C_MUTED, &valeos_font_14);
    int y = 164;
    for (int i = 0; i < nparts && y < H - 150; i++) {
        Part *p = &parts[i];
        if (strcmp(p->disk, disks[0].path)) continue;
        int deletable = !strcmp(p->pclass, "confirm");
        lv_obj_t *row = lv_obj_create(page);
        lv_obj_set_pos(row, 32, y);
        lv_obj_set_size(row, W - 64, 58);
        set_style(row, C_PANEL, C_LINE, 1);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        char line1[512], line2[512], sh[64];
        human_size(p->psize, sh, sizeof(sh));
        snprintf(line1, sizeof(line1), "%s  |  %s  |  %s", p->pname, sh,
                 p->fstype[0] ? p->fstype : "unformatiert");
        snprintf(line2, sizeof(line2), "%s  |  %s", deletable ? "LÖSCHBAR" : "GESCHÜTZT", p->preason);
        make_label(row, line1, 16, 8, 520, 0, C_TEXT, &valeos_font_16);
        make_label(row, line2, 16, 32, 520, 0, deletable ? C_AMBER : C_MUTED, &valeos_font_14);
        if (deletable) make_btn(row, "LÖSCHEN", W - 64 - 180, 10, 164, 38, 1, on_part_click, (void *)(intptr_t)i);
        else make_label(row, "GESCHÜTZT", W - 64 - 170, 20, 154, 0, C_MUTED, &valeos_font_14);
        y += 66;
    }
    if (y == 164) make_label(page, "Keine Partitionen auf diesem Laufwerk.", 32, y, W - 64, 0, C_MUTED, &valeos_font_16);
    make_btn(page, "Zurück", 32, H - 92, 220, 48, 0, to_home, NULL);
    footer("Geschützt: ESP, Windows-System, Recovery, BitLocker, RAID/LVM, unbekannt.");
    free(r);
}

static void on_part_click(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (idx < 0 || idx >= nparts) return;
    Part *p = &parts[idx];
    char req[512];
    snprintf(req, sizeof(req), "PLAN %s %s", p->disk, p->pname);
    char *r = ask(req);
    if (!strncmp(r, "OK|", 3)) {
        char *cp = strdup(r), *s = NULL;
        char *id = strtok_r(cp + 3, "|\n", &s);
        if (id) snprintf(plan_id, sizeof(plan_id), "%s", id);
        else plan_id[0] = 0;
        free(cp);
        char *nl = strchr(r, '\n');
        snprintf(g_plan_msg, sizeof(g_plan_msg), "%s", nl ? nl + 1 : r);
        free(r);
        show_confirm();
    } else {
        show_result("0", r + (strncmp(r, "ERR|", 4) == 0 ? 4 : 0));
        free(r);
    }
}

/* ---------- confirm ---------- */
static void on_key(lv_event_t *e) {
    const char *ch = (const char *)lv_event_get_user_data(e);
    const char *cur = lv_textarea_get_text(confirm_text);
    char buf[64];
    snprintf(buf, sizeof(buf), "%s", cur);
    if (!strcmp(ch, "<-")) {
        size_t n = strlen(buf);
        if (n) buf[n - 1] = 0;
    } else if (!strcmp(ch, "CLR")) {
        buf[0] = 0;
    } else if (strlen(buf) < 24) {
        strncat(buf, ch, sizeof(buf) - strlen(buf) - 1);
    }
    lv_textarea_set_text(confirm_text, buf);
    if (!strcmp(buf, "LOESCHEN")) {
        lv_obj_clear_state(confirm_btn, LV_STATE_DISABLED);
        lv_obj_set_style_bg_color(confirm_btn, lv_color_hex(C_AMBER), 0);
        lv_label_set_text(confirm_hint, "Bestätigt. Der nächste Klick löscht die Partition endgültig.");
    } else {
        lv_obj_add_state(confirm_btn, LV_STATE_DISABLED);
        lv_obj_set_style_bg_color(confirm_btn, lv_color_hex(C_LINE), 0);
        lv_label_set_text(confirm_hint, "Tippe LOESCHEN über die Tasten. Die Partition wird dabei endgültig gelöscht.");
    }
}

static void on_commit(lv_event_t *e) {
    (void)e;
    const char *tok = lv_textarea_get_text(confirm_text);
    if (strcmp(tok, "LOESCHEN")) return;
    char req[256];
    snprintf(req, sizeof(req), "COMMIT %s %s", plan_id, tok);
    new_page("INSTALLATION");
    make_label(page, "ValeOS wird installiert.", 32, 100, W - 64, 0, C_TEXT, &valeos_font_28);
    make_label(page,
               "Sicherung der Partitionstabelle, Partition löschen, ValeOS anlegen, Startdateien schreiben.\n"
               "Dieser Schritt kann einige Minuten dauern. Nicht ausschalten.",
               32, 148, W - 64, 100, C_MUTED, &valeos_font_16);
    if (page) lv_refr_now(NULL);
    char *r = ask(req);
    if (!strncmp(r, "OK|", 3)) show_result("1", r + 3);
    else show_result("0", r + (strncmp(r, "ERR|", 4) == 0 ? 4 : 0));
    free(r);
}

static void show_confirm(void) {
    new_page("BESTÄTIGUNG");
    make_label(page, "Partition löschen und ValeOS installieren", 32, 82, W - 64, 0, C_TEXT, &valeos_font_24);
    lv_obj_t *box = lv_obj_create(page);
    lv_obj_set_pos(box, 32, 122);
    lv_obj_set_size(box, W - 64, 190);
    set_style(box, C_PANEL, C_LINE, 1);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    make_label(box, g_plan_msg, 16, 16, W - 110, 160, C_TEXT, &valeos_font_14);
    make_label(page, "Tippe LOESCHEN:", 32, 328, 400, 0, C_TEXT, &valeos_font_16);
    confirm_text = lv_textarea_create(page);
    lv_obj_set_pos(confirm_text, 32, 356);
    lv_obj_set_size(confirm_text, 360, 48);
    set_style(confirm_text, C_BG, C_AMBER, 1);
    lv_obj_set_style_text_color(confirm_text, lv_color_hex(C_TEXT), 0);
    lv_obj_set_style_text_font(confirm_text, &valeos_font_20, 0);
    lv_textarea_set_one_line(confirm_text, true);
    lv_textarea_set_max_length(confirm_text, 20);
    lv_textarea_set_text(confirm_text, "");
    confirm_hint = make_label(page, "Tippe LOESCHEN. Die Partition wird endgültig gelöscht.",
                              416, 356, W - 448, 60, C_MUTED, &valeos_font_14);
    confirm_btn = make_btn(page, "LOESCHEN & INSTALLIEREN", 32, 420, 360, 52, 1, on_commit, NULL);
    lv_obj_add_state(confirm_btn, LV_STATE_DISABLED);
    lv_obj_set_style_bg_color(confirm_btn, lv_color_hex(C_LINE), 0);
    make_btn(page, "Abbrechen", 408, 420, 180, 52, 0, to_disks, NULL);
    const char *keys[] = {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N",
                          "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z", "<-", "CLR"};
    for (int i = 0; i < 28; i++) {
        int col = i % 14;
        int row = i / 14;
        make_btn(page, keys[i], 32 + col * 64, 494 + row * 46, 58, 40, 0, on_key, (void *)keys[i]);
    }
    footer("Sicherung der Partitionstabelle wird vorher angelegt. Gelöschte Dateien sind nicht darin.");
}

/* ---------- result ---------- */
static void show_result(const char *ok, const char *msg) {
    int good = ok && ok[0] == '1';
    new_page(good ? "FERTIG" : "FEHLER");
    make_label(page, good ? "ValeOS ist installiert." : "Installation nicht abgeschlossen.",
               32, 96, W - 64, 0, good ? C_TEXT : C_RED, &valeos_font_28);
    lv_obj_t *box = lv_obj_create(page);
    lv_obj_set_pos(box, 32, 152);
    lv_obj_set_size(box, W - 64, 380);
    set_style(box, C_PANEL, C_LINE, 1);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    make_label(box, msg && msg[0] ? msg : "(keine Ausgabe)", 18, 16, W - 104, 350, C_TEXT, &valeos_font_16);
    if (good) make_btn(page, "Neu starten", 32, H - 100, 280, 52, 1, act_reboot, NULL);
    make_btn(page, good ? "Startseite" : "Zurück", good ? 332 : 32, H - 100, 220, 52, 0,
             good ? to_home : to_disks, NULL);
    footer(good ? "ISO entfernen bzw. als Zweitmedium lassen. Im Bootmenü erscheint Windows, falls erkannt."
                : "Sicherung der Partitionstabelle liegt auf der ESP oder im RAM.");
}

static void to_disks(lv_event_t *e) { (void)e; show_disks(); }
static void to_home(lv_event_t *e) { (void)e; show_home(); }

/* ---------- display + input ---------- */
static void fb_fill(uint32_t rgb) {
    if (!fb_mem) return;
    for (int y = 0; y < H; y++) {
        uint8_t *row = fb_mem + (size_t)y * finfo.line_length;
        if (vinfo.bits_per_pixel == 16) {
            uint16_t r = (rgb >> 19) & 0x1f, g = (rgb >> 10) & 0x3f, b = (rgb >> 3) & 0x1f;
            uint16_t px = (uint16_t)((r << 11) | (g << 5) | b);
            for (int x = 0; x < W; x++) ((uint16_t *)row)[x] = px;
        } else {
            uint32_t px = rgb & 0xffffff;
            for (int x = 0; x < W; x++) ((uint32_t *)row)[x] = px;
        }
    }
}

static void flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p) {
    (void)drv;
    if (!fb_mem) { lv_disp_flush_ready(&disp_drv); return; }
    int w = area->x2 - area->x1 + 1;
    int x1 = area->x1 < 0 ? 0 : area->x1;
    int x2 = area->x2 >= W ? W - 1 : area->x2;
    int y1 = area->y1 < 0 ? 0 : area->y1;
    int y2 = area->y2 >= H ? H - 1 : area->y2;
    for (int y = y1; y <= y2; y++) {
        uint8_t *dst = fb_mem + (size_t)y * finfo.line_length + (size_t)x1 * (vinfo.bits_per_pixel / 8);
        lv_color_t *src = color_p + (size_t)(y - area->y1) * w;
        for (int x = x1; x <= x2; x++) {
            uint32_t c = lv_color_to32(src[x - area->x1]);
            if (vinfo.bits_per_pixel == 16) {
                uint16_t r = (c >> 19) & 0x1f, g = (c >> 10) & 0x3f, b = (c >> 3) & 0x1f;
                ((uint16_t *)dst)[x - x1] = (uint16_t)((r << 11) | (g << 5) | b);
            } else {
                ((uint32_t *)dst)[x - x1] = c & 0xffffff;
            }
        }
    }
    lv_disp_flush_ready(&disp_drv);
}

static int evfds[16];
static int nev = 0;
static void scan_evdev(void) {
    glob_t g;
    if (glob("/dev/input/event*", 0, NULL, &g) != 0) return;
    for (size_t i = 0; i < g.gl_pathc && nev < 16; i++) {
        int fd = open(g.gl_pathv[i], O_RDONLY | O_NONBLOCK);
        if (fd >= 0) evfds[nev++] = fd;
    }
    globfree(&g);
    fprintf(stderr, "valeos-shell: evdev %d devices\n", nev);
}

static void cursor_init(void) {
    cursor_obj = lv_img_create(lv_layer_top());
    lv_img_set_src(cursor_obj, &cursor_img);
    lv_obj_clear_flag(cursor_obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(cursor_obj, LV_OBJ_FLAG_SCROLLABLE);
}

static void cursor_update(void) {
    if (!cursor_obj) return;
    int cx = pointer_x;
    int cy = pointer_y;
    if (cx > W - CURSOR_W) cx = W - CURSOR_W;
    if (cy > H - CURSOR_H) cy = H - CURSOR_H;
    if (cx < 0) cx = 0;
    if (cy < 0) cy = 0;
    if (cx != cursor_x || cy != cursor_y) {
        lv_obj_set_pos(cursor_obj, cx, cy);
        cursor_x = cx;
        cursor_y = cy;
    }
}

static void read_evdev(void) {
    if (nev == 0) scan_evdev();
    for (int i = 0; i < nev; i++) {
        struct input_event ev;
        while (read(evfds[i], &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
            if (ev.type == EV_ABS) {
                if (ev.code == ABS_X || ev.code == ABS_MT_POSITION_X)
                    pointer_x = (int)((long)ev.value * W / 32767);
                else if (ev.code == ABS_Y || ev.code == ABS_MT_POSITION_Y)
                    pointer_y = (int)((long)ev.value * H / 32767);
            } else if (ev.type == EV_REL) {
                if (ev.code == REL_X) pointer_x += ev.value;
                else if (ev.code == REL_Y) pointer_y += ev.value;
            } else if (ev.type == EV_KEY && (ev.code == BTN_LEFT || ev.code == BTN_TOUCH)) {
                pointer_down = ev.value ? 1 : 0;
            } else if (ev.type == EV_SYN) {
                if (pointer_x < 0) pointer_x = 0;
                if (pointer_x >= W) pointer_x = W - 1;
                if (pointer_y < 0) pointer_y = 0;
                if (pointer_y >= H) pointer_y = H - 1;
            }
        }
    }
    cursor_update();
}

static void pointer_read_cb(lv_indev_drv_t *drv, lv_indev_data_t *data) {
    (void)drv;
    read_evdev();
    data->point.x = pointer_x;
    data->point.y = pointer_y;
    data->state = pointer_down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static int fb_open_dev(void) {
    fb_fd = open("/dev/fb0", O_RDWR);
    if (fb_fd < 0) {
        fprintf(stderr, "valeos-shell: /dev/fb0 fehlt: %s\n", strerror(errno));
        return -1;
    }
    if (ioctl(fb_fd, FBIOGET_VSCREENINFO, &vinfo) < 0 ||
        ioctl(fb_fd, FBIOGET_FSCREENINFO, &finfo) < 0) {
        perror("fb ioctl");
        return -1;
    }
    W = (int)vinfo.xres;
    H = (int)vinfo.yres;
    if (W < 1 || H < 1) { W = 1024; H = 768; }
    fb_size = (size_t)finfo.line_length * (size_t)vinfo.yres;
    fb_mem = mmap(NULL, fb_size, PROT_READ | PROT_WRITE, MAP_SHARED, fb_fd, 0);
    if (fb_mem == MAP_FAILED) {
        fb_mem = NULL;
        perror("mmap fb");
        return -1;
    }
    return 0;
}

int main(int argc, char **argv) {
    if (fb_open_dev() != 0) return 1;
    if (argc > 1 && !strcmp(argv[1], "--fill-bg")) {
        /* Paint the UI background early so the boot screen does not flash black. */
        fb_fill(C_BG);
        munmap(fb_mem, fb_size);
        close(fb_fd);
        return 0;
    }
    fprintf(stderr, "valeos-shell: fb %dx%d %dbpp\n", W, H, vinfo.bits_per_pixel);
    if (access("/etc/valeos/install.json", F_OK) == 0) snprintf(mode_text, sizeof(mode_text), "INSTALLIERT");
    pointer_x = W / 2;
    pointer_y = H / 2;
    lv_init();
    lv_disp_draw_buf_init(&draw_buf, draw_buf_data, NULL, sizeof(draw_buf_data) / sizeof(lv_color_t));
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = (lv_coord_t)W;
    disp_drv.ver_res = (lv_coord_t)H;
    disp_drv.flush_cb = flush_cb;
    disp_drv.draw_buf = &draw_buf;
    lv_disp_drv_register(&disp_drv);
    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = pointer_read_cb;
    lv_indev_drv_register(&indev_drv);
    scan_evdev();
    cursor_init();
    cursor_update();
    show_home();
    for (;;) {
        uint32_t idle = lv_timer_handler();
        usleep((idle > 10 ? 10 : idle) * 1000);
    }
    return 0;
}
