/*
 * render.h - tiny generic 2D drawing primitives shared between the
 * real framebuffer target (novadesk.c) and the offline test harness
 * (novadesk_test.c, which renders to a .ppm file so the UI can be
 * visually verified without real display hardware).
 *
 * Canvas stores pixels as plain 32-bit 0xRRGGBB (top byte unused);
 * each backend converts to the real pixel format when it blits.
 */
#ifndef NOVA_RENDER_H
#define NOVA_RENDER_H

#include <stdint.h>
#include <string.h>
#include "novafont.h"

typedef struct {
    uint32_t *pix;   /* w*h, 0x00RRGGBB per pixel */
    int w, h;
} Canvas;

static inline void c_set(Canvas *c, int x, int y, uint32_t color) {
    if (x < 0 || y < 0 || x >= c->w || y >= c->h) return;
    c->pix[y * c->w + x] = color;
}

static inline void c_fill_rect(Canvas *c, int x, int y, int w, int h, uint32_t color) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            c_set(c, i, j, color);
}

static inline void c_fill(Canvas *c, uint32_t color) {
    c_fill_rect(c, 0, 0, c->w, c->h, color);
}

/* vertical gradient between two colors, used for the desktop backdrop */
static inline void c_vgradient(Canvas *c, int x, int y, int w, int h,
                                uint32_t top, uint32_t bot) {
    int tr = (top >> 16) & 0xff, tg = (top >> 8) & 0xff, tb = top & 0xff;
    int br = (bot >> 16) & 0xff, bg = (bot >> 8) & 0xff, bb = bot & 0xff;
    for (int j = 0; j < h; j++) {
        int r = tr + (br - tr) * j / (h > 1 ? h - 1 : 1);
        int g = tg + (bg - tg) * j / (h > 1 ? h - 1 : 1);
        int b = tb + (bb - tb) * j / (h > 1 ? h - 1 : 1);
        uint32_t row = ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
        for (int i = 0; i < w; i++) c_set(c, x + i, y + j, row);
    }
}

static inline void c_line(Canvas *c, int x0, int y0, int x1, int y1, uint32_t color) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1;
    int sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0;
    int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        c_set(c, x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static inline void c_rect_outline(Canvas *c, int x, int y, int w, int h, uint32_t color) {
    c_line(c, x, y, x + w - 1, y, color);
    c_line(c, x, y + h - 1, x + w - 1, y + h - 1, color);
    c_line(c, x, y, x, y + h - 1, color);
    c_line(c, x + w - 1, y, x + w - 1, y + h - 1, color);
}

static inline void c_circle(Canvas *c, int cx, int cy, int r, uint32_t color) {
    int x = r, y = 0, err = 0;
    while (x >= y) {
        c_set(c, cx + x, cy + y, color); c_set(c, cx + y, cy + x, color);
        c_set(c, cx - y, cy + x, color); c_set(c, cx - x, cy + y, color);
        c_set(c, cx - x, cy - y, color); c_set(c, cx - y, cy - x, color);
        c_set(c, cx + y, cy - x, color); c_set(c, cx + x, cy - y, color);
        y++;
        if (err <= 0) { err += 2 * y + 1; }
        if (err > 0)  { x--; err -= 2 * x + 1; }
    }
}

static inline void c_char(Canvas *c, int x, int y, int scale, uint32_t color, char ch) {
    const uint8_t *g = novafont_lookup(ch);
    for (int row = 0; row < FONT_H; row++) {
        uint8_t bits = g[row];
        for (int col = 0; col < FONT_W; col++) {
            if (bits & (1 << (FONT_W - 1 - col)))
                c_fill_rect(c, x + col * scale, y + row * scale, scale, scale, color);
        }
    }
}

static inline void c_text(Canvas *c, int x, int y, int scale, uint32_t color, const char *s) {
    int cx = x;
    for (; *s; s++) {
        c_char(c, cx, y, scale, color, *s);
        cx += (FONT_W + 1) * scale;
    }
}

static inline int c_text_width(const char *s, int scale) {
    int n = 0;
    for (; *s; s++) n++;
    return n * (FONT_W + 1) * scale;
}

#endif
