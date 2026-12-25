/*
 * wm.h - a tiny generic window compositor for novadesk.
 *
 * Gives novadesk real overlapping, draggable, closable windows instead
 * of one full-screen "mode" at a time: each app (Files, Settings,
 * About, Store, Apps launcher) owns a small Canvas-sized content area;
 * this file only knows about position/z-order/chrome, not what's
 * drawn inside - novadesk.c decides that per window id.
 *
 * Deliberately NOT a full X11/Wayland-style compositor: no resizing,
 * no minimize/maximize, no clipping of one window's content by
 * another on top of it (each window's content is drawn into its own
 * small off-screen Canvas first, so overlap only matters for the
 * final blit order - see wm_blit_content). That's enough to give a
 * real multi-window desktop without reinventing a full windowing
 * system from scratch in a minimal Buildroot image.
 */
#ifndef NOVA_WM_H
#define NOVA_WM_H

#include <stdio.h>
#include <string.h>
#include "render.h"

#define WM_TITLEBAR_H   28
#define WM_CLOSE_SZ     18
#define WM_MAX_WINDOWS  8

#define COL_WIN_TITLEBAR        0x18223a
#define COL_WIN_TITLEBAR_FOCUS  0x223254
#define COL_WIN_BORDER          0x3a4a6e
#define COL_WIN_CLOSE           0xe05a5a
#define COL_WIN_CLOSE_X         0xffffff

typedef struct {
    int id;              /* caller-assigned, e.g. an enum value */
    char title[32];
    int x, y;             /* top-left of the titlebar (whole window) */
    int content_w, content_h;
    int z;                /* higher drawn later = on top */
    int open;
} WmWindow;

typedef struct {
    WmWindow win[WM_MAX_WINDOWS];
    int count;
    int next_z;
    int drag_id;          /* -1 if not dragging */
    int drag_dx, drag_dy; /* mouse offset from window origin at drag start */
    int focus_id;         /* -1 if none */
} WM;

static inline void wm_init(WM *wm) {
    memset(wm, 0, sizeof(*wm));
    wm->next_z = 1;
    wm->drag_id = -1;
    wm->focus_id = -1;
}

static inline WmWindow *wm_find(WM *wm, int id) {
    for (int i = 0; i < wm->count; i++)
        if (wm->win[i].id == id) return &wm->win[i];
    return NULL;
}

static inline void wm_raise(WM *wm, int id) {
    WmWindow *w = wm_find(wm, id);
    if (!w) return;
    w->z = wm->next_z++;
    wm->focus_id = id;
}

/* Registers+opens a window at the given default rect the first time
 * it's requested; on every later call it just raises/focuses whatever
 * window already exists at id, keeping its current position (e.g.
 * after the user dragged it) and whatever content-state the caller
 * tracks separately (e.g. which directory Files is showing).
 * Returns 1 if this was a FRESH open (caller should (re)initialize
 * its content), 0 if it merely raised an already-known window. */
static inline int wm_open_or_raise(WM *wm, int id, const char *title,
                                    int x, int y, int cw, int ch) {
    WmWindow *w = wm_find(wm, id);
    if (w) {
        int fresh = !w->open;
        w->open = 1;
        wm_raise(wm, id);
        return fresh;
    }
    if (wm->count >= WM_MAX_WINDOWS) return 0;
    w = &wm->win[wm->count++];
    w->id = id;
    snprintf(w->title, sizeof(w->title), "%s", title);
    w->x = x; w->y = y;
    w->content_w = cw; w->content_h = ch;
    w->open = 1;
    wm_raise(wm, id);
    return 1;
}

static inline void wm_close(WM *wm, int id) {
    WmWindow *w = wm_find(wm, id);
    if (w) w->open = 0;
    if (wm->focus_id == id) wm->focus_id = -1;
    if (wm->drag_id == id) wm->drag_id = -1;
}

/* topmost OPEN window (titlebar+content rect) under (x,y), or NULL */
static inline WmWindow *wm_topmost_hit(WM *wm, int x, int y) {
    WmWindow *best = NULL;
    for (int i = 0; i < wm->count; i++) {
        WmWindow *w = &wm->win[i];
        if (!w->open) continue;
        int wh = WM_TITLEBAR_H + w->content_h;
        if (x >= w->x && x < w->x + w->content_w && y >= w->y && y < w->y + wh) {
            if (!best || w->z > best->z) best = w;
        }
    }
    return best;
}

typedef enum { WM_HIT_NONE, WM_HIT_TITLEBAR, WM_HIT_CLOSE, WM_HIT_CONTENT } WmHitRegion;

static inline WmHitRegion wm_hit_region(const WmWindow *w, int x, int y) {
    if (y >= w->y && y < w->y + WM_TITLEBAR_H) {
        int cx0 = w->x + w->content_w - WM_CLOSE_SZ - 6;
        if (x >= cx0 && x < cx0 + WM_CLOSE_SZ && y >= w->y + 5 && y < w->y + 5 + WM_CLOSE_SZ)
            return WM_HIT_CLOSE;
        return WM_HIT_TITLEBAR;
    }
    if (y >= w->y + WM_TITLEBAR_H && y < w->y + WM_TITLEBAR_H + w->content_h &&
        x >= w->x && x < w->x + w->content_w)
        return WM_HIT_CONTENT;
    return WM_HIT_NONE;
}

static inline void wm_begin_drag(WM *wm, int id, int mx, int my) {
    WmWindow *w = wm_find(wm, id);
    if (!w) return;
    wm->drag_id = id;
    wm->drag_dx = mx - w->x;
    wm->drag_dy = my - w->y;
}

static inline void wm_drag_to(WM *wm, int mx, int my, int screen_w, int screen_h) {
    if (wm->drag_id < 0) return;
    WmWindow *w = wm_find(wm, wm->drag_id);
    if (!w) return;
    int nx = mx - wm->drag_dx;
    int ny = my - wm->drag_dy;
    /* keep enough of the window on screen that it's never lost */
    if (nx < -(w->content_w - 40)) nx = -(w->content_w - 40);
    if (nx > screen_w - 40) nx = screen_w - 40;
    if (ny < 0) ny = 0;
    if (ny > screen_h - WM_TITLEBAR_H) ny = screen_h - WM_TITLEBAR_H;
    w->x = nx; w->y = ny;
}

static inline void wm_end_drag(WM *wm) { wm->drag_id = -1; }

/* open windows, sorted ascending by z (bottom-to-top draw order);
 * returns how many were written into out[] (capacity WM_MAX_WINDOWS). */
static inline int wm_sorted_open(WM *wm, int out[WM_MAX_WINDOWS]) {
    int n = 0;
    for (int i = 0; i < wm->count; i++) if (wm->win[i].open) out[n++] = i;
    for (int i = 1; i < n; i++) {
        int key = out[i];
        int keyz = wm->win[key].z;
        int j = i - 1;
        while (j >= 0 && wm->win[out[j]].z > keyz) { out[j + 1] = out[j]; j--; }
        out[j + 1] = key;
    }
    return n;
}

static inline void wm_draw_chrome(Canvas *c, const WmWindow *w, int focused) {
    int wh = WM_TITLEBAR_H + w->content_h;
    c_fill_rect(c, w->x, w->y, w->content_w, WM_TITLEBAR_H,
                focused ? COL_WIN_TITLEBAR_FOCUS : COL_WIN_TITLEBAR);
    c_text(c, w->x + 10, w->y + 9, 1, 0xe8f4ff, w->title);
    int cx0 = w->x + w->content_w - WM_CLOSE_SZ - 6;
    int cy0 = w->y + 5;
    c_fill_rect(c, cx0, cy0, WM_CLOSE_SZ, WM_CLOSE_SZ, COL_WIN_CLOSE);
    c_line(c, cx0 + 4, cy0 + 4, cx0 + WM_CLOSE_SZ - 4, cy0 + WM_CLOSE_SZ - 4, COL_WIN_CLOSE_X);
    c_line(c, cx0 + WM_CLOSE_SZ - 4, cy0 + 4, cx0 + 4, cy0 + WM_CLOSE_SZ - 4, COL_WIN_CLOSE_X);
    c_rect_outline(c, w->x, w->y, w->content_w, wh, COL_WIN_BORDER);
}

/* copies a content-sized canvas into dst at (dx,dy), clipped. */
static inline void wm_blit_content(Canvas *dst, const Canvas *src, int dx, int dy) {
    for (int y = 0; y < src->h; y++) {
        int ty = dy + y;
        if (ty < 0 || ty >= dst->h) continue;
        for (int x = 0; x < src->w; x++) {
            int tx = dx + x;
            if (tx < 0 || tx >= dst->w) continue;
            dst->pix[(size_t)ty * dst->w + tx] = src->pix[(size_t)y * src->w + x];
        }
    }
}

#endif
