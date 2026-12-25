/* novadesk_test.c - offline test harness. Renders the exact same
 * scene-drawing and wm.h compositor code used on real hardware into
 * .ppm images, so the windowed UI (overlapping/draggable windows,
 * dock, Apps grid, Store) can be verified visually without a real
 * framebuffer device or mouse. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "scene.h"
#include "scene_files.h"
#include "scene_settings.h"
#include "scene_about.h"
#include "scene_store.h"
#include "scene_apps.h"
#include "wm.h"

static void write_ppm(const char *path, Canvas *c) {
    FILE *f = fopen(path, "wb");
    if (!f) { perror("fopen"); exit(1); }
    fprintf(f, "P6\n%d %d\n255\n", c->w, c->h);
    for (int i = 0; i < c->w * c->h; i++) {
        uint32_t p = c->pix[i];
        unsigned char rgb[3] = { (p >> 16) & 0xff, (p >> 8) & 0xff, p & 0xff };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

static FileBrowser g_fb;
static void make_synthetic_filebrowser(void) {
    strcpy(g_fb.cwd, "/root");
    g_fb.count = 0;
    strcpy(g_fb.entries[g_fb.count].name, "..");        g_fb.entries[g_fb.count++].kind = FB_DIR;
    strcpy(g_fb.entries[g_fb.count].name, "Pictures");  g_fb.entries[g_fb.count++].kind = FB_DIR;
    strcpy(g_fb.entries[g_fb.count].name, "sunset.bmp");g_fb.entries[g_fb.count++].kind = FB_IMAGE;
    strcpy(g_fb.entries[g_fb.count].name, "photo.jpg"); g_fb.entries[g_fb.count++].kind = FB_IMAGE;
    strcpy(g_fb.entries[g_fb.count].name, "myapp");     g_fb.entries[g_fb.count++].kind = FB_EXEC;
    strcpy(g_fb.entries[g_fb.count].name, "notes.txt"); g_fb.entries[g_fb.count++].kind = FB_OTHER;
    g_fb.page = 0;
}

/* mirrors novadesk.c's per-frame draw loop: desktop floor, then every
 * open window bottom-to-top, using a scratch content canvas. */
static void composite_frame(Canvas *c, Canvas *content, WM *wm, int mx, int my,
                            const Image *wallpaper) {
    NovaUiState dui = { .hot_icon = nova_hit_test(c->w, c->h, mx, my),
                         .clock = "09:41:07", .wallpaper = wallpaper };
    nova_draw_desktop(c, &dui);

    int order[WM_MAX_WINDOWS];
    int n = wm_sorted_open(wm, order);
    for (int oi = 0; oi < n; oi++) {
        WmWindow *w = &wm->win[order[oi]];
        content->w = w->content_w;
        content->h = w->content_h;
        int focused = (wm->focus_id == w->id);
        int hovering = (wm_hit_region(w, mx, my) == WM_HIT_CONTENT);
        int lx = mx - w->x, ly = my - w->y - WM_TITLEBAR_H;

        if (w->id == 0) { /* Files, listing submode for this harness */
            int hot_row = hovering ? files_hit_row(w->content_w, lx, ly, g_fb.count) : -1;
            FilesUiState ui = { .cursor_x = -1000, .cursor_y = -1000, .hot_row = hot_row, .status = NULL };
            nova_draw_files(content, &g_fb, &ui);
        } else if (w->id == 1) { /* Settings */
            SettingsUiState ui = { .cursor_x = -1000, .cursor_y = -1000,
                                    .network_line = "eth0: 192.168.1.23", .status = NULL };
            nova_draw_settings(content, &ui);
        } else if (w->id == 2) { /* About */
            nova_draw_about(content);
        } else if (w->id == 3) { /* Store */
            StoreUiState ui = { .cursor_x = -1000, .cursor_y = -1000, .status = NULL };
            nova_draw_store(content, &ui);
        } else if (w->id == 4) { /* Apps */
            int hot = hovering ? apps_hit(w->content_w, w->content_h, lx, ly) : -1;
            AppsUiState ui = { .cursor_x = -1000, .cursor_y = -1000, .hot = hot, .status = NULL };
            nova_draw_apps(content, &ui);
        }

        wm_draw_chrome(c, w, focused);
        wm_blit_content(c, content, w->x, w->y + WM_TITLEBAR_H);
    }

    c_line(c, mx - 6, my, mx + 6, my, 0xffffff);
    c_line(c, mx, my - 6, mx, my + 6, 0xffffff);
}

int main(int argc, char **argv) {
    int w = 1024, h = 768;
    Canvas c; c.w = w; c.h = h;
    c.pix = malloc((size_t)w * h * sizeof(uint32_t));
    Canvas content;
    content.pix = malloc((size_t)640 * 480 * sizeof(uint32_t));

    make_synthetic_filebrowser();

    NovaIcon dock[NOVA_ICON_COUNT];
    nova_layout_dock(w, h, dock);

    /* Scene 1: idle desktop, no windows open, dock visible, clock shown */
    WM wm1; wm_init(&wm1);
    composite_frame(&c, &content, &wm1, 500, 300, NULL);
    write_ppm("novadesk_idle.ppm", &c);

    /* Scene 2: hovering the Terminal dock icon */
    composite_frame(&c, &content, &wm1,
                     dock[NOVA_WHICH_TERMINAL].x + dock[NOVA_WHICH_TERMINAL].w / 2,
                     dock[NOVA_WHICH_TERMINAL].y + dock[NOVA_WHICH_TERMINAL].h / 2,
                     NULL);
    write_ppm("novadesk_hover_terminal.ppm", &c);

    /* Scene 3: About window open (and focused) */
    WM wm3; wm_init(&wm3);
    wm_open_or_raise(&wm3, 2, "About", 200, 160, 420, 160);
    composite_frame(&c, &content, &wm3, 210, 170, NULL);
    write_ppm("novadesk_about.ppm", &c);

    /* Scene 3b: hovering the Browser dock icon */
    composite_frame(&c, &content, &wm1,
                     dock[NOVA_WHICH_BROWSER].x + dock[NOVA_WHICH_BROWSER].w / 2,
                     dock[NOVA_WHICH_BROWSER].y + dock[NOVA_WHICH_BROWSER].h / 2,
                     NULL);
    write_ppm("novadesk_hover_browser.ppm", &c);

    /* Scene 3c: hovering the Settings dock icon */
    composite_frame(&c, &content, &wm1,
                     dock[NOVA_WHICH_SETTINGS].x + dock[NOVA_WHICH_SETTINGS].w / 2,
                     dock[NOVA_WHICH_SETTINGS].y + dock[NOVA_WHICH_SETTINGS].h / 2,
                     NULL);
    write_ppm("novadesk_hover_settings.ppm", &c);

    /* Scene 4: Files window alone, open at its default position */
    WM wm4; wm_init(&wm4);
    wm_open_or_raise(&wm4, 0, "Files", 90, 70, 640, 460);
    composite_frame(&c, &content, &wm4, 100, 70 + WM_TITLEBAR_H + 42, NULL);
    write_ppm("novadesk_files.ppm", &c);

    /* Scene 5: image preview "window" content, using the real BMP
     * loaded earlier, rendered straight (not composited) so this also
     * doubles as an end-to-end check of image.h through the preview UI */
    Image thumb;
    int have_thumb = image_load_bmp("/tmp/sample24.bmp", &thumb);
    PreviewUiState pui = { .thumb = have_thumb ? &thumb : NULL,
                            .filename = "sample24.bmp", .status = NULL };
    content.w = 640; content.h = 460;
    nova_draw_preview(&content, &pui);
    write_ppm("novadesk_preview.ppm", &content);
    if (have_thumb) image_free(&thumb);

    /* Scene 6: Settings window alone */
    WM wm6; wm_init(&wm6);
    wm_open_or_raise(&wm6, 1, "Settings", 140, 110, 460, 340);
    composite_frame(&c, &content, &wm6, 300, 150, NULL);
    write_ppm("novadesk_settings.ppm", &c);

    /* Scene 7: a real *windowed desktop* shot - Files, Settings and
     * Store all open and overlapping (one of them dragged away from
     * its default spot, proving the compositor/chrome math works for
     * an arbitrary window position, not just the default layout),
     * with Store raised/focused on top */
    WM wm7; wm_init(&wm7);
    wm_open_or_raise(&wm7, 0, "Files", 60, 60, 640, 460);
    wm_open_or_raise(&wm7, 1, "Settings", 560, 140, 460, 340);
    wm7.win[1].x = 520; wm7.win[1].y = 260; /* simulate "after a drag" */
    wm_open_or_raise(&wm7, 3, "Store", 300, 90, 640, 460);
    composite_frame(&c, &content, &wm7, 560, 280, NULL);
    write_ppm("novadesk_windows.ppm", &c);

    /* Scene 8: Apps launcher grid, hovering the Store icon */
    WM wm8; wm_init(&wm8);
    wm_open_or_raise(&wm8, 4, "Apps", 260, 130, 520, 300);
    int hx = 260 + 1 * (520 / 4) + 35, hy = 130 + WM_TITLEBAR_H + 40 + (300 - 40) / 4 / 2;
    composite_frame(&c, &content, &wm8, hx, hy, NULL);
    write_ppm("novadesk_apps.ppm", &c);

    printf("wrote novadesk_{idle,hover_terminal,about,hover_browser,hover_settings,"
           "files,preview,settings,windows,apps}.ppm (%dx%d)\n", w, h);
    (void)argc; (void)argv;
    return 0;
}
