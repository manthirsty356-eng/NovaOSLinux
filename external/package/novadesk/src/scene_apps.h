/*
 * scene_apps.h - the "Apps" launcher window: a bigger grid of the
 * same icons as the dock (minus Apps itself, since launching the
 * launcher from inside itself makes no sense), each with a text
 * label underneath - closer to a traditional app-grid launcher than
 * the dock's small icon-only row.
 */
#ifndef NOVA_SCENE_APPS_H
#define NOVA_SCENE_APPS_H

#include "render.h"
#include "scene.h"

#define APPS_GRID_COUNT 7
#define APPS_GRID_COLS  4

typedef struct { int x, y, w, h; int which; const char *label; } AppsIcon;

static inline void apps_layout(int cw, int ch, AppsIcon out[APPS_GRID_COUNT]) {
    static const int which[APPS_GRID_COUNT] = {
        NOVA_WHICH_TERMINAL, NOVA_WHICH_FILES, NOVA_WHICH_BROWSER, NOVA_WHICH_SETTINGS,
        NOVA_WHICH_STORE, NOVA_WHICH_ABOUT, NOVA_WHICH_POWER
    };
    static const char *labels[APPS_GRID_COUNT] = {
        "TERMINAL", "FILES", "BROWSER", "SETTINGS", "STORE", "ABOUT", "POWER OFF"
    };
    int cols = APPS_GRID_COLS, rows = (APPS_GRID_COUNT + cols - 1) / cols;
    int cellw = cw / cols, cellh = ch / rows;
    int iw = 70, ih = 56;
    for (int i = 0; i < APPS_GRID_COUNT; i++) {
        int col = i % cols, row = i / cols;
        int ccx = col * cellw + cellw / 2;
        int ccy = row * cellh + cellh / 2;
        out[i].x = ccx - iw / 2;
        out[i].y = ccy - ih / 2 - 8;
        out[i].w = iw;
        out[i].h = ih;
        out[i].which = which[i];
        out[i].label = labels[i];
    }
}

typedef struct { int cursor_x, cursor_y; int hot; const char *status; } AppsUiState;

static inline void nova_draw_apps(Canvas *c, const AppsUiState *ui) {
    c_fill(c, 0x0e1830);
    c_text(c, 16, 14, 1, COL_ACCENT, "APPS");
    c_line(c, 0, 40, c->w, 40, COL_ICON_BORDER);

    AppsIcon icons[APPS_GRID_COUNT];
    apps_layout(c->w, c->h - 40, icons);
    for (int i = 0; i < APPS_GRID_COUNT; i++) {
        AppsIcon *ic = &icons[i];
        int y = ic->y + 40; /* offset below the header line */
        uint32_t fill = (ui->hot == ic->which) ? COL_ICON_HOT : COL_ICON;
        c_fill_rect(c, ic->x, y, ic->w, ic->h, fill);
        c_rect_outline(c, ic->x, y, ic->w, ic->h, COL_ICON_BORDER);
        NovaIcon tmp = { ic->x, y, ic->w, ic->h, ic->label };
        nova_draw_glyph(c, &tmp, ic->which);
        int tw = c_text_width(ic->label, 1);
        c_text(c, ic->x + (ic->w - tw) / 2, y + ic->h + 6, 1, 0xdfe8f5, ic->label);
    }

    if (ui->status) c_text(c, 16, c->h - 20, 1, 0xffd166, ui->status);
}

/* "which" value of the icon under (x,y) within the Apps content area, or -1 */
static inline int apps_hit(int cw, int ch, int x, int y) {
    AppsIcon icons[APPS_GRID_COUNT];
    apps_layout(cw, ch - 40, icons);
    int ly = y - 40;
    for (int i = 0; i < APPS_GRID_COUNT; i++) {
        if (x >= icons[i].x && x < icons[i].x + icons[i].w &&
            ly >= icons[i].y && ly < icons[i].y + icons[i].h + 20)
            return icons[i].which;
    }
    return -1;
}

#endif
