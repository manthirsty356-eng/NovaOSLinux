/*
 * scene_files.h - drawing + hit-testing for novadesk's "Files" and
 * image-preview screens. Companion to scene.h (the desktop screen);
 * kept in its own header so each screen stays easy to reason about.
 */
#ifndef NOVA_SCENE_FILES_H
#define NOVA_SCENE_FILES_H

#include "render.h"
#include "scene.h"
#include "image.h"
#include "filebrowser.h"

#define FILES_TOPBAR_H 50
#define FILES_ROW_H    40
#define FILES_ROW_X    20
#define FILES_ROW_Y0   (FILES_TOPBAR_H + 10)

typedef struct { int x, y, w, h; } NovaRect;

static inline NovaRect files_back_button(void) { return (NovaRect){10, 8, 90, 34}; }
static inline NovaRect files_prev_button(int screen_h) { return (NovaRect){10, screen_h - 44, 90, 34}; }
static inline NovaRect files_next_button(int screen_w, int screen_h) {
    return (NovaRect){screen_w - 100, screen_h - 44, 90, 34};
}

static inline int point_in(NovaRect r, int x, int y) {
    return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

/* draws one of four tiny glyph icons inline with a file-list row */
static inline void files_draw_kind_glyph(Canvas *c, int x, int y, FbEntryKind kind) {
    switch (kind) {
    case FB_DIR:
        c_fill_rect(c, x, y + 6, 24, 16, 0xd8a33c);
        c_fill_rect(c, x, y + 2, 10, 6, 0xd8a33c);
        break;
    case FB_EXEC:
        c_line(c, x + 2, y + 4, x + 2, y + 20, 0x6fd66f);
        c_line(c, x + 2, y + 4, x + 18, y + 12, 0x6fd66f);
        c_line(c, x + 2, y + 20, x + 18, y + 12, 0x6fd66f);
        break;
    case FB_IMAGE:
        c_rect_outline(c, x, y + 2, 22, 18, COL_ACCENT);
        c_circle(c, x + 7, y + 8, 2, COL_ACCENT);
        c_line(c, x + 2, y + 18, x + 10, y + 10, COL_ACCENT);
        c_line(c, x + 10, y + 10, x + 20, y + 19, COL_ACCENT);
        break;
    default:
        c_rect_outline(c, x + 2, y + 2, 18, 18, 0x9aa7b8);
        break;
    }
}

typedef struct {
    int cursor_x, cursor_y;
    int hot_row;    /* row index on the CURRENT page under the cursor, or -1 */
    const char *status; /* optional one-line message, e.g. an error */
} FilesUiState;

static inline void nova_draw_files(Canvas *c, const FileBrowser *fb, const FilesUiState *ui) {
    c_fill(c, 0x0a1020);

    NovaRect back = files_back_button();
    c_fill_rect(c, back.x, back.y, back.w, back.h, COL_ICON);
    c_rect_outline(c, back.x, back.y, back.w, back.h, COL_ICON_BORDER);
    c_text(c, back.x + 10, back.y + 10, 1, COL_TEXT, "BACK");

    c_text(c, 115, 18, 1, COL_ACCENT, "FILES:");
    c_text(c, 115 + c_text_width("FILES:", 1) + 8, 18, 1, COL_TEXT, fb->cwd);
    c_line(c, 0, FILES_TOPBAR_H, c->w, FILES_TOPBAR_H, COL_ICON_BORDER);

    int first = fb->page * FB_PAGE_SIZE;
    int last = first + FB_PAGE_SIZE;
    if (last > fb->count) last = fb->count;

    int row_y = FILES_ROW_Y0;
    for (int i = first; i < last; i++, row_y += FILES_ROW_H) {
        int on_row = (i - first);
        if (ui->hot_row == on_row)
            c_fill_rect(c, 0, row_y - 4, c->w, FILES_ROW_H, 0x16233b);
        files_draw_kind_glyph(c, FILES_ROW_X, row_y, fb->entries[i].kind);
        c_text(c, FILES_ROW_X + 34, row_y + 6, 1, COL_TEXT, fb->entries[i].name);
    }

    if (fb->count == 0)
        c_text(c, FILES_ROW_X, FILES_ROW_Y0, 1, 0x9aa7b8, "(EMPTY)");

    int pages = (fb->count + FB_PAGE_SIZE - 1) / FB_PAGE_SIZE;
    if (pages > 1) {
        NovaRect prev = files_prev_button(c->h);
        NovaRect next = files_next_button(c->w, c->h);
        c_fill_rect(c, prev.x, prev.y, prev.w, prev.h, COL_ICON);
        c_rect_outline(c, prev.x, prev.y, prev.w, prev.h, COL_ICON_BORDER);
        c_text(c, prev.x + 18, prev.y + 10, 1, COL_TEXT, "PREV");
        c_fill_rect(c, next.x, next.y, next.w, next.h, COL_ICON);
        c_rect_outline(c, next.x, next.y, next.w, next.h, COL_ICON_BORDER);
        c_text(c, next.x + 18, next.y + 10, 1, COL_TEXT, "NEXT");
    }

    if (ui->status)
        c_text(c, FILES_ROW_X, c->h - 44, 1, 0xffd166, ui->status);

    int mx = ui->cursor_x, my = ui->cursor_y;
    c_line(c, mx - 6, my, mx + 6, my, 0xffffff);
    c_line(c, mx, my - 6, mx, my + 6, 0xffffff);
}

/* row index (0-based within the current page) under (x,y), or -1 */
static inline int files_hit_row(int screen_w, int x, int y, int rows_on_page) {
    (void)screen_w; (void)x;
    if (y < FILES_ROW_Y0) return -1;
    int row = (y - FILES_ROW_Y0) / FILES_ROW_H;
    if (row < 0 || row >= rows_on_page) return -1;
    return row;
}

/* --- image preview / "set as wallpaper" screen --- */

typedef struct {
    const Image *thumb;  /* may be NULL if the file couldn't be decoded/converted */
    const char *filename;
    const char *status;
} PreviewUiState;

static inline NovaRect preview_setwall_button(int screen_w, int screen_h) {
    return (NovaRect){screen_w / 2 - 110, screen_h - 90, 220, 44};
}

static inline void nova_draw_preview(Canvas *c, const PreviewUiState *ui) {
    c_fill(c, 0x0a1020);

    NovaRect back = files_back_button();
    c_fill_rect(c, back.x, back.y, back.w, back.h, COL_ICON);
    c_rect_outline(c, back.x, back.y, back.w, back.h, COL_ICON_BORDER);
    c_text(c, back.x + 10, back.y + 10, 1, COL_TEXT, "BACK");

    c_text(c, 115, 18, 1, COL_ACCENT, "PREVIEW:");
    c_text(c, 115 + c_text_width("PREVIEW:", 1) + 8, 18, 1, COL_TEXT, ui->filename);
    c_line(c, 0, FILES_TOPBAR_H, c->w, FILES_TOPBAR_H, COL_ICON_BORDER);

    int box_w = c->w - 160, box_h = c->h - 260;
    int box_x = 80, box_y = 80;
    c_rect_outline(c, box_x, box_y, box_w, box_h, COL_ICON_BORDER);
    if (ui->thumb) {
        image_blit_scaled(c, ui->thumb, box_x + 2, box_y + 2, box_w - 4, box_h - 4);
    } else {
        c_text(c, box_x + 20, box_y + box_h / 2, 1, 0x9aa7b8, "COULD NOT BE DECODED");
    }

    NovaRect setw = preview_setwall_button(c->w, c->h);
    c_fill_rect(c, setw.x, setw.y, setw.w, setw.h, ui->thumb ? COL_ICON_HOT : COL_ICON);
    c_rect_outline(c, setw.x, setw.y, setw.w, setw.h, COL_ICON_BORDER);
    c_text(c, setw.x + 20, setw.y + 16, 1, COL_TEXT, "SET AS WALLPAPER");

    if (ui->status)
        c_text(c, box_x, c->h - 30, 1, 0xffd166, ui->status);
}

#endif
