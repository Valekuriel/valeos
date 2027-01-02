/* Files app state (0.1.0-beta.3): one context per Files window.
 * The Files app can be open in two windows at the same time (WIN_FILES and
 * WIN_FILES2). All per-window values (path, listing, selection, viewer,
 * dialog, clipboard, drag) live in FilesWin; the two windows use flw[0] and
 * flw[1]. The UI code in ui_files.inc and ui_files_view.inc refers to the
 * names below; the macros map them to the context F, which the callbacks set
 * from the window that raised the event. Pure rules (paths, sort, selection,
 * drag decision) stay in ui_logic_files.c and are unit-tested. */
#ifndef VALEOS_UI_FILES_STATE_H
#define VALEOS_UI_FILES_STATE_H

#include "ui_logic.h"

#define FL_SIDE_W 176
#define FL_ROW_H 30
#define FL_LIST_Y 122
#define FL_SIDE_Y 92
#define FL_BAR_H 40
/* Clipboard, drag-and-drop and undo batch size (0.1.0-beta.14: 64 entries
 * instead of 16, so a multi-selection copy/cut really takes the whole
 * selection in usual folders). */
#define FL_CLIP_MAX 64
#define FL_SIDE_MAX 16
#define FL_DRIVES_MAX 8
/* Fixed entries 0..4 plus one per drive must fit into side_paths. */
typedef char fl_side_fit[(5 + FL_DRIVES_MAX <= FL_SIDE_MAX) ? 1 : -1];
#define FL_DRAG_THRESH 12
#define FL_VIEW_MAX 8192
#define FL_FILE_READ_MAX (8u * 1024u * 1024u)
/* Undo of move and copy actions (0.1.0-beta.4): a small stack of batches per
 * window; each batch holds the absolute source and target paths. */
#define FL_UNDO_MAX 16
#define FL_UNDO_DEPTH 3
/* Tabs per Files window (0.1.0-beta.20): each tab keeps its own path and
 * back/forward history; switching tabs does not drop the other tab's view. */
#define FL_TAB_MAX 4
#define FL_TAB_HIST 8
#define FL_TAB_H 30
typedef struct {
    char path[512];
    char back[FL_TAB_HIST][512];
    int nback;
    char fwd[FL_TAB_HIST][512];
    int nfwd;
} FlTab;
typedef struct {
    int copy; /* 0 = moved, 1 = copied (undo removes the target), 2 = moved to trash (undo moves back) */
    int n;
    char from[FL_UNDO_MAX][700];
    char to[FL_UNDO_MAX][700];
} FlUndoBatch;
/* Trash metadata for the listing (0.1.0-beta.7): original path and deletion
 * time per row, read from the trash index file when the trash is shown. */
#define FL_TRASH_META_MAX 128
#define FL_TRASH_ORIG 704
#define FL_TRASH_WHEN 32
/* Marker stored as user data on each Files window content object; the
 * callback helper walks up from the event target until it finds it. */
#define FL_CTX_MAGIC 0xF11E50

typedef struct {
    /* listing and navigation */
    char path[512];
    FlTab tabs[FL_TAB_MAX];
    int tab_n;
    int tab_cur;
    char back[24][512];
    int nback;
    char fwd[24][512];
    int nfwd;
    UiFileEntry entries[UI_FILE_MAX];
    int count;
    int trunc; /* folder has more entries than UI_FILE_MAX (0.1.0-beta.10) */
    UiSelection sel;
    int sort_key;
    int sort_desc;
    char search[128]; /* matches the 120-character search field */
    int recursive;
    char err[160];
    char status[160];
    int status_kind;
    /* sidebar and crumbs */
    char side_paths[FL_SIDE_MAX][240];
    int side_paths_n;
    char crumb_paths[16][512];
    /* widgets of the current page of this window */
    lv_obj_t *list, *ta_path, *ta_search, *input_ta, *dialog;
    /* Incremental selection update (0.1.0-beta.14): row buttons of the drawn
     * listing, their drawn selected state, the scroll position and the action
     * bar status label, so a selection change does not rebuild every row. */
    lv_obj_t *rows[UI_FILE_MAX];
    unsigned char rows_sel[UI_FILE_MAX];
    int rows_built;
    int scroll_y;
    lv_obj_t *status_lbl;
    int dialog_mode; /* 0 none, 1 new folder, 2 rename, 3 delete, 4 empty trash, 5 permissions */
    char pending[UI_FILE_NAME];
    char perm_mode[16];
    char perm_owner[64];
    char perm_group[64];
    char dialog_err[160];
    lv_obj_t *perm_owner_ta, *perm_group_ta;
    int kb_which; /* 0 none, 1 path field, 2 search field, 3 dialog input */
    /* viewer */
    int view; /* 0 list, 1 text, 2 image, 3 message */
    char view_name[UI_FILE_NAME];
    char view_msg[512];
    lv_obj_t *img_obj;
    lv_img_dsc_t img_dsc;
    lv_color_t *img_buf;
    UiImage img;      /* image shown in the viewer (after zoom and rotation) */
    UiImage img_src;  /* decoded image as read from the file (0.1.0-beta.8) */
    int img_valid;
    int img_src_valid;
    int img_zoom;     /* percent, 25..400 */
    int img_rot;      /* degrees clockwise, 0/90/180/270 */
    int view_idx;     /* list row of the image in the viewer, -1 = none */
    lv_obj_t *text_box; /* scroll box of the text viewer (0.1.0-beta.8) */
    char *text;
    int text_trunc;
    size_t text_bytes;
    /* text editor in the viewer (0.1.0-beta.21) */
    int edit;
    lv_obj_t *edit_ta;
    /* trash view: original place and deletion time per row */
    char trash_orig[FL_TRASH_META_MAX][FL_TRASH_ORIG];
    char trash_when[FL_TRASH_META_MAX][FL_TRASH_WHEN];
    long long trash_bytes; /* used space of the entries in the trash view */
    /* input state */
    int ctx_row;
    int kb_cur; /* row under the keyboard cursor, -1 = none */
    long click_ms;
    int click_row;
    /* drag and drop */
    int drag_row;
    int drag_active;
    int drag_dot;
    int drag_x, drag_y;
    /* undo stack: undo[0..undo_n-1], newest at undo_n-1 */
    FlUndoBatch undo[FL_UNDO_DEPTH];
    int undo_n;
} FilesWin;

static FilesWin flw[2];

/* One clipboard shared by both Files windows (0.1.0-beta.14): copy or cut in
 * "Dateien" and paste in "Dateien 2". Before, each window had its own
 * clipboard, so pasting into the other window said "Zwischenablage leer". */
typedef struct {
    char paths[FL_CLIP_MAX][700];
    int n;
    int cut;
} UiClipboard;
static UiClipboard fl_clipboard;
static FilesWin *F; /* context used by the code below; never NULL after init */
static char fl_drives[FL_DRIVES_MAX][200];
static int fl_drives_n;

#define fl_path (F->path)
#define fl_tabs (F->tabs)
#define fl_tab_n (F->tab_n)
#define fl_tab_cur (F->tab_cur)
#define fl_back (F->back)
#define fl_nback (F->nback)
#define fl_fwd (F->fwd)
#define fl_nfwd (F->nfwd)
#define fl_entries (F->entries)
#define fl_count (F->count)
#define fl_trunc (F->trunc)
#define fl_sel (F->sel)
#define fl_sort_key (F->sort_key)
#define fl_sort_desc (F->sort_desc)
#define fl_search (F->search)
#define fl_recursive (F->recursive)
#define fl_err (F->err)
#define fl_status (F->status)
#define fl_status_kind (F->status_kind)
#define fl_clip (fl_clipboard.paths)
#define fl_clip_n (fl_clipboard.n)
#define fl_clip_cut (fl_clipboard.cut)
#define fl_side_paths (F->side_paths)
#define fl_side_paths_n (F->side_paths_n)
#define fl_list (F->list)
#define fl_rows (F->rows)
#define fl_rows_sel (F->rows_sel)
#define fl_rows_built (F->rows_built)
#define fl_scroll_y (F->scroll_y)
#define fl_status_lbl (F->status_lbl)
#define fl_ta_path (F->ta_path)
#define fl_ta_search (F->ta_search)
#define fl_input_ta (F->input_ta)
#define fl_dialog (F->dialog)
#define fl_dialog_mode (F->dialog_mode)
#define fl_pending (F->pending)
#define fl_perm_mode (F->perm_mode)
#define fl_perm_owner (F->perm_owner)
#define fl_perm_group (F->perm_group)
#define fl_dialog_err (F->dialog_err)
#define fl_perm_owner_ta (F->perm_owner_ta)
#define fl_perm_group_ta (F->perm_group_ta)
#define fl_kb_which (F->kb_which)
#define fl_view (F->view)
#define fl_view_name (F->view_name)
#define fl_view_msg (F->view_msg)
#define fl_img_obj (F->img_obj)
#define fl_img_dsc (F->img_dsc)
#define fl_img_buf (F->img_buf)
#define fl_img (F->img)
#define fl_img_valid (F->img_valid)
#define fl_img_src (F->img_src)
#define fl_img_src_valid (F->img_src_valid)
#define fl_img_zoom (F->img_zoom)
#define fl_img_rot (F->img_rot)
#define fl_view_idx (F->view_idx)
#define fl_text_box (F->text_box)
#define fl_text (F->text)
#define fl_text_trunc (F->text_trunc)
#define fl_text_bytes (F->text_bytes)
#define fl_edit (F->edit)
#define fl_edit_ta (F->edit_ta)
#define fl_trash_orig (F->trash_orig)
#define fl_trash_when (F->trash_when)
#define fl_trash_bytes (F->trash_bytes)
#define fl_ctx_row (F->ctx_row)
#define fl_kb_cur (F->kb_cur)
#define fl_click_ms (F->click_ms)
#define fl_click_row (F->click_row)
#define fl_drag_row (F->drag_row)
#define fl_drag_active (F->drag_active)
#define fl_drag_dot (F->drag_dot)
#define fl_drag_x (F->drag_x)
#define fl_drag_y (F->drag_y)
#define fl_undo (F->undo)
#define fl_undo_n (F->undo_n)

/* Window ids of the two Files windows; defined in ui.c (enum). */
static int files_ctx_of_window(int id);
static int files_win_of_ctx(int k);

#endif
