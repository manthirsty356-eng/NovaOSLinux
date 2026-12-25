/*
 * scene.h - the NOVA OS desktop background: wallpaper/gradient,
 * wordmark, and a bottom dock bar of small icons. Shared, pixel-for-
 * pixel, between the real fbdev program (novadesk.c) and the offline
 * test harness (novadesk_test.c) so what you verify in the .ppm/.png
 * preview is exactly what boots on real/emulated hardware.
 *
 * Windows themselves (Files/Settings/About/Store/Apps) are composited
 * on top of this background by wm.h + novadesk.c - this file only
 * draws the desktop floor and the dock used to launch/raise them.
 */
#ifndef NOVA_SCENE_H
#define NOVA_SCENE_H

#include <math.h>
#include "render.h"
#include "image.h"

#define COL_BG_TOP   0x1b2a4a
#define COL_BG_BOT   0x0a1020
#define COL_TASKBAR  0x10182c
#define COL_ACCENT   0x4fd1ff
#define COL_TEXT     0xe8f4ff
#define COL_ICON     0x24324f
#define COL_ICON_HOT 0x35496e
#define COL_ICON_BORDER 0x4fd1ff

/* dock icon order / "which" values, shared with the Apps launcher
 * grid (scene_apps.h) and novadesk.c's launch_action() dispatch */
#define NOVA_ICON_COUNT 8
#define NOVA_WHICH_TERMINAL 0
#define NOVA_WHICH_FILES    1
#define NOVA_WHICH_BROWSER  2
#define NOVA_WHICH_SETTINGS 3
#define NOVA_WHICH_STORE    4
#define NOVA_WHICH_APPS     5
#define NOVA_WHICH_ABOUT    6
#define NOVA_WHICH_POWER    7

#define DOCK_H 60

typedef struct {
    int x, y, w, h;
    const char *label;
} NovaIcon;

static inline void nova_layout_dock(int screen_w, int screen_h, NovaIcon out[NOVA_ICON_COUNT]) {
    int iw = 56, ih = 44, gap = 14;
    int total = iw * NOVA_ICON_COUNT + gap * (NOVA_ICON_COUNT - 1);
    int startx = (screen_w - total) / 2;
    int y = screen_h - DOCK_H + (DOCK_H - ih) / 2;
    static const char *labels[NOVA_ICON_COUNT] = {
        "TERMINAL", "FILES", "BROWSER", "SETTINGS", "STORE", "APPS", "ABOUT", "POWER OFF"
    };
    for (int i = 0; i < NOVA_ICON_COUNT; i++) {
        out[i].x = startx + i * (iw + gap);
        out[i].y = y;
        out[i].w = iw;
        out[i].h = ih;
        out[i].label = labels[i];
    }
}

/* draws one of eight simple glyph-icons made purely of lines/circles,
 * no font needed - reused at both dock size and the bigger Apps-grid
 * size, so it centers on the icon box rather than assuming one size */
static inline void nova_draw_glyph(Canvas *c, const NovaIcon *ic, int which) {
    int cx = ic->x + ic->w / 2;
    int cy = ic->y + ic->h / 2;
    switch (which) {
    case NOVA_WHICH_TERMINAL: /* ">_" */
        c_line(c, cx - 14, cy - 6, cx - 4, cy, COL_ACCENT);
        c_line(c, cx - 14, cy + 6, cx - 4, cy, COL_ACCENT);
        c_line(c, cx, cy + 7, cx + 14, cy + 7, COL_ACCENT);
        break;
    case NOVA_WHICH_FILES: /* a simple folder shape */
        c_fill_rect(c, cx - 14, cy - 2, 28, 16, COL_ACCENT);
        c_fill_rect(c, cx - 14, cy - 8, 11, 6, COL_ACCENT);
        break;
    case NOVA_WHICH_BROWSER: /* a globe - circle + equator + one meridian */
        c_circle(c, cx, cy, 12, COL_ACCENT);
        c_line(c, cx - 12, cy, cx + 12, cy, COL_ACCENT);
        c_line(c, cx, cy - 12, cx, cy + 12, COL_ACCENT);
        c_circle(c, cx, cy, 6, COL_ACCENT);
        break;
    case NOVA_WHICH_SETTINGS: { /* a gear - ring with 8 short radial teeth */
        c_circle(c, cx, cy, 8, COL_ACCENT);
        c_circle(c, cx, cy, 3, COL_ACCENT);
        for (int t = 0; t < 8; t++) {
            double ang = t * 3.14159265358979323846 / 4.0;
            int x0 = cx + (int)(9 * cos(ang));
            int y0 = cy + (int)(9 * sin(ang));
            int x1 = cx + (int)(14 * cos(ang));
            int y1 = cy + (int)(14 * sin(ang));
            c_line(c, x0, y0, x1, y1, COL_ACCENT);
        }
        break;
    }
    case NOVA_WHICH_STORE: /* a shopping bag: body + two handle strokes */
        c_fill_rect(c, cx - 12, cy - 6, 24, 18, COL_ACCENT);
        c_line(c, cx - 7, cy - 6, cx - 7, cy - 13, COL_ACCENT);
        c_line(c, cx + 7, cy - 6, cx + 7, cy - 13, COL_ACCENT);
        c_line(c, cx - 7, cy - 13, cx + 7, cy - 13, COL_ACCENT);
        break;
    case NOVA_WHICH_APPS: /* a 2x2 grid of small squares */
        c_fill_rect(c, cx - 11, cy - 11, 9, 9, COL_ACCENT);
        c_fill_rect(c, cx + 2,  cy - 11, 9, 9, COL_ACCENT);
        c_fill_rect(c, cx - 11, cy + 2,  9, 9, COL_ACCENT);
        c_fill_rect(c, cx + 2,  cy + 2,  9, 9, COL_ACCENT);
        break;
    case NOVA_WHICH_ABOUT: /* circle with a dot + stem ("i") */
        c_circle(c, cx, cy, 12, COL_ACCENT);
        c_fill_rect(c, cx - 2, cy - 6, 4, 4, COL_ACCENT);
        c_fill_rect(c, cx - 2, cy - 1, 4, 9, COL_ACCENT);
        break;
    case NOVA_WHICH_POWER: /* circle with a gap + vertical tick */
        c_circle(c, cx, cy, 12, COL_ACCENT);
        c_fill_rect(c, cx - 8, cy - 2, 5, 5, 0x000000); /* punch a gap at top-left */
        c_fill_rect(c, cx - 1, cy - 15, 3, 12, COL_ACCENT);
        break;
    }
}

typedef struct {
    int hot_icon;        /* -1 if none, else dock index under the cursor */
    const char *clock;   /* "HH:MM:SS", NULL to hide */
    const Image *wallpaper; /* NULL = default gradient; else fills the screen */
} NovaUiState;

static inline void nova_draw_desktop(Canvas *c, const NovaUiState *ui) {
    if (ui->wallpaper)
        image_blit_scaled(c, ui->wallpaper, 0, 0, c->w, c->h);
    else
        c_vgradient(c, 0, 0, c->w, c->h, COL_BG_TOP, COL_BG_BOT);

    /* wordmark, top-left - reuses the same NOVA OS identity as novash's banner */
    c_text(c, 24, 24, 3, COL_TEXT, "NOVA OS");
    c_text(c, 24, 50, 2, COL_ACCENT, "LINUX EDITION");

    /* dock bar */
    c_fill_rect(c, 0, c->h - DOCK_H, c->w, DOCK_H, COL_TASKBAR);
    c_line(c, 0, c->h - DOCK_H, c->w, c->h - DOCK_H, COL_ICON_BORDER);

    NovaIcon icons[NOVA_ICON_COUNT];
    nova_layout_dock(c->w, c->h, icons);
    for (int i = 0; i < NOVA_ICON_COUNT; i++) {
        uint32_t fill = (ui->hot_icon == i) ? COL_ICON_HOT : COL_ICON;
        c_fill_rect(c, icons[i].x, icons[i].y, icons[i].w, icons[i].h, fill);
        c_rect_outline(c, icons[i].x, icons[i].y, icons[i].w, icons[i].h, COL_ICON_BORDER);
        nova_draw_glyph(c, &icons[i], i);
    }

    if (ui->clock) {
        int tw = c_text_width(ui->clock, 2);
        c_text(c, c->w - tw - 16, c->h - DOCK_H / 2 - 7, 2, COL_ACCENT, ui->clock);
    }
}

/* dock-icon index ("which" value) under (x,y), or -1 */
static inline int nova_hit_test(int screen_w, int screen_h, int x, int y) {
    NovaIcon icons[NOVA_ICON_COUNT];
    nova_layout_dock(screen_w, screen_h, icons);
    for (int i = 0; i < NOVA_ICON_COUNT; i++) {
        if (x >= icons[i].x && x < icons[i].x + icons[i].w &&
            y >= icons[i].y && y < icons[i].y + icons[i].h)
            return i;
    }
    return -1;
}

#endif
