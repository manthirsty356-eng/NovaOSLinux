/*
 * scene_store.h - the "Store" window: a visual catalog of NOVA OS's
 * own apps, styled like an app-store grid. There's no package manager
 * behind it (a minimal Buildroot image has nothing to fetch packages
 * from at runtime) - clicking a card just reports whether that app is
 * already included in this build, in keeping with the rest of the
 * project's "never claim a feature works without evidence" ethos
 * (see novash's `status` command).
 */
#ifndef NOVA_SCENE_STORE_H
#define NOVA_SCENE_STORE_H

#include "render.h"
#include "scene.h"
#include "scene_files.h" /* NovaRect / point_in() */

#define STORE_CARD_COUNT 6

typedef struct { const char *label; int available; } StoreEntry;

static inline const StoreEntry *store_catalog(void) {
    static const StoreEntry cat[STORE_CARD_COUNT] = {
        { "TERMINAL", 1 }, { "FILES", 1 }, { "BROWSER", 1 },
        { "SETTINGS", 1 }, { "GALLERY", 0 }, { "MUSIC PLAYER", 0 },
    };
    return cat;
}

static inline NovaRect store_card_rect(int cw, int i) {
    int cols = 3, cardw = 170, cardh = 150, gapx = 20, gapy = 20;
    int totalw = cols * cardw + (cols - 1) * gapx;
    int startx = (cw - totalw) / 2;
    int col = i % cols, row = i / cols;
    return (NovaRect){ startx + col * (cardw + gapx), 50 + row * (cardh + gapy), cardw, cardh };
}

typedef struct { int cursor_x, cursor_y; const char *status; } StoreUiState;

static inline void nova_draw_store(Canvas *c, const StoreUiState *ui) {
    c_fill(c, 0x0e1830);
    c_text(c, 16, 14, 1, COL_ACCENT, "STORE");
    c_line(c, 0, 40, c->w, 40, COL_ICON_BORDER);

    const StoreEntry *cat = store_catalog();
    for (int i = 0; i < STORE_CARD_COUNT; i++) {
        NovaRect r = store_card_rect(c->w, i);
        c_fill_rect(c, r.x, r.y, r.w, r.h, COL_ICON);
        c_rect_outline(c, r.x, r.y, r.w, r.h, COL_ICON_BORDER);
        c_circle(c, r.x + r.w / 2, r.y + 44, 20, COL_ACCENT);
        int tw = c_text_width(cat[i].label, 1);
        c_text(c, r.x + (r.w - tw) / 2, r.y + 82, 1, COL_TEXT, cat[i].label);
        const char *tag = cat[i].available ? "INSTALLED" : "COMING SOON";
        int tw2 = c_text_width(tag, 1);
        c_text(c, r.x + (r.w - tw2) / 2, r.y + 106, 1,
               cat[i].available ? 0x6fd66f : 0x9aa7b8, tag);
    }

    if (ui->status) c_text(c, 16, c->h - 20, 1, 0xffd166, ui->status);
}

/* catalog index under (x,y) within the Store content area, or -1 */
static inline int store_hit(int cw, int x, int y) {
    for (int i = 0; i < STORE_CARD_COUNT; i++) {
        NovaRect r = store_card_rect(cw, i);
        if (point_in(r, x, y)) return i;
    }
    return -1;
}

#endif
