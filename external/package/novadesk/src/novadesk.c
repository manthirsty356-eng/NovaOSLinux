/*
 * novadesk - the NOVA OS Linux Edition graphical desktop.
 *
 * Draws straight to the Linux framebuffer (/dev/fb0) - no X11/Wayland
 * needed, so it builds and boots with nothing more than glibc and the
 * kernel's own vesafb/simplefb/efifb driver (all of which QEMU/Limbo's
 * emulated VGA satisfies). Runs as the console app on tty1; the real
 * NOVA shell (novash) lives on tty2 and the "Terminal" dock icon here
 * just switches to it with VT_ACTIVATE.
 *
 * Real multi-window desktop (wm.h): Files, Settings, About, Store and
 * Apps each open as their own draggable, closable window that floats
 * over the desktop - click a titlebar to move a window, the red X to
 * close it, anywhere else on a window to raise/focus it. A bottom
 * dock launches/raises each one; the "Apps" icon opens a bigger
 * icon+label grid of the same launcher (closer to a phone/tablet-style
 * app grid). "Browser" is the one exception: it launches links(1) as
 * a full-screen takeover rather than a window, since compositing
 * another program's own framebuffer output into a sub-rectangle isn't
 * something a hand-rolled compositor like this one can do.
 *
 * The "Files" window doubles as a small file manager: browse
 * directories, run any file with the executable bit set (the Linux
 * equivalent of double-clicking a program in a file manager - NOVA OS
 * Linux Edition runs native Linux ELF binaries, not Windows .exe
 * files, since that's what a Linux kernel actually executes), and
 * pick an image to preview and set as the desktop wallpaper. BMP loads
 * directly; any other image format (jpg/png/gif/...) is converted to
 * BMP first by shelling out to /usr/bin/img2wallpaper (netpbm under
 * the hood) - see that script and image.h for why.
 *
 * "Settings" shows the current network address (via getifaddrs(),
 * net_info.h - no external ip/ifconfig command needed), a manual
 * "Renew Network" button (re-runs dhcpcd), and a shortcut straight
 * into the bundled default wallpapers under /root/Pictures/defaults
 * (opens the same Files window, since picking a wallpaper there works
 * identically either way). "Store" is a visual catalog of the apps
 * that actually ship in this build - there's no package manager
 * behind it, it just reports what's really installed.
 *
 * Input: a PS/2-style mouse at /dev/input/mice (QEMU's default mouse,
 * always present once any mouse driver is loaded). Left click only;
 * clicks fire on the press edge (not every frame the button is held),
 * which is also what makes titlebar dragging possible.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <linux/fb.h>
#include <linux/vt.h>
#include <linux/kd.h>

#include "scene.h"
#include "scene_files.h"
#include "scene_settings.h"
#include "scene_about.h"
#include "scene_store.h"
#include "scene_apps.h"
#include "net_info.h"
#include "wm.h"

#define WALLPAPER_PATH "/root/.novadesk_wallpaper.bmp"
#define CONVERT_TMP    "/tmp/novadesk_preview.bmp"
#define FILES_ROOT     "/root"
#define DEFAULTS_DIR   "/root/Pictures/defaults"

enum { WIN_FILES = 0, WIN_SETTINGS = 1, WIN_ABOUT = 2, WIN_STORE = 3, WIN_APPS = 4 };

#define FILES_W    640
#define FILES_H    460
#define SETTINGS_W 460
#define SETTINGS_H 340
#define ABOUT_W    420
#define ABOUT_H    160
#define STORE_W    640
#define STORE_H    460
#define APPS_W     520
#define APPS_H     300

/* reused as a scratch buffer for whichever window's content is being
 * drawn this frame/pass - big enough for the largest window above */
#define CONTENT_MAX_W 640
#define CONTENT_MAX_H 480

typedef struct {
    int fd;
    uint8_t *base;
    size_t size;
    struct fb_var_screeninfo vinfo;
    struct fb_fix_screeninfo finfo;
} FbDevice;

static int fb_open(FbDevice *fb, const char *path) {
    fb->fd = open(path, O_RDWR);
    if (fb->fd < 0) { perror("open fb"); return -1; }
    if (ioctl(fb->fd, FBIOGET_VSCREENINFO, &fb->vinfo) < 0) { perror("FBIOGET_VSCREENINFO"); return -1; }
    if (ioctl(fb->fd, FBIOGET_FSCREENINFO, &fb->finfo) < 0) { perror("FBIOGET_FSCREENINFO"); return -1; }
    fb->size = (size_t)fb->finfo.smem_len;
    fb->base = mmap(NULL, fb->size, PROT_READ | PROT_WRITE, MAP_SHARED, fb->fd, 0);
    if (fb->base == MAP_FAILED) { perror("mmap fb"); return -1; }
    return 0;
}

/* Convert a canvas (0x00RRGGBB per pixel) into the real pixel format
 * described by vinfo, generically - handles 16/24/32bpp and whatever
 * R/G/B bit offsets the driver reports, instead of assuming XRGB8888. */
static void fb_blit(FbDevice *fb, Canvas *c) {
    int bypp = fb->vinfo.bits_per_pixel / 8;
    int line_len = fb->finfo.line_length;
    int w = (int)fb->vinfo.xres < c->w ? (int)fb->vinfo.xres : c->w;
    int h = (int)fb->vinfo.yres < c->h ? (int)fb->vinfo.yres : c->h;

    for (int y = 0; y < h; y++) {
        uint8_t *row = fb->base + (size_t)y * line_len;
        for (int x = 0; x < w; x++) {
            uint32_t px = c->pix[y * c->w + x];
            uint8_t r = (px >> 16) & 0xff, g = (px >> 8) & 0xff, b = px & 0xff;
            uint32_t packed =
                ((uint32_t)(r >> (8 - fb->vinfo.red.length))   << fb->vinfo.red.offset) |
                ((uint32_t)(g >> (8 - fb->vinfo.green.length)) << fb->vinfo.green.offset) |
                ((uint32_t)(b >> (8 - fb->vinfo.blue.length))  << fb->vinfo.blue.offset);
            uint8_t *p = row + (size_t)x * bypp;
            for (int k = 0; k < bypp; k++) p[k] = (packed >> (8 * k)) & 0xff;
        }
    }
}

static void get_clock(char *buf, size_t n) {
    time_t t = time(NULL);
    struct tm tmv;
    localtime_r(&t, &tmv);
    snprintf(buf, n, "%02d:%02d:%02d", tmv.tm_hour, tmv.tm_min, tmv.tm_sec);
}

static void switch_to_vt(int vt) {
    int fd = open("/dev/tty0", O_RDWR);
    if (fd < 0) { perror("open /dev/tty0"); return; }
    ioctl(fd, VT_ACTIVATE, vt);
    ioctl(fd, VT_WAITACTIVE, vt);
    close(fd);
}

static void do_poweroff(void) {
    sync();
    pid_t pid = fork();
    if (pid == 0) { execlp("poweroff", "poweroff", (char *)NULL); _exit(127); }
    waitpid(pid, NULL, 0);
}

/* runs argv[0] in the foreground on this same console and waits for
 * it to exit - the GUI equivalent of double-clicking a program.
 * novadesk simply stops drawing while the child owns the screen. */
static int run_foreground_argv(char *const argv[]) {
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        execvp(argv[0], argv);
        _exit(127);
    }
    int status = 0;
    waitpid(pid, &status, 0);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static int run_foreground(const char *path) {
    char *const argv[] = { (char *)path, NULL };
    return run_foreground_argv(argv);
}

/* launches links(1) in its framebuffer graphics mode (-g), right over
 * novadesk's own console - the "Browser" dock icon. If links isn't
 * installed (BR2_PACKAGE_LINKS not enabled), this just fails and
 * novadesk resumes the desktop, same as any other missing program. */
static int run_browser(void) {
    char *const argv[] = { (char *)"links", (char *)"-g", (char *)"http://example.com", NULL };
    return run_foreground_argv(argv);
}

/* makes sure `src` ends up as a BMP file the loader can read: if it's
 * already named *.bmp, uses it as-is; otherwise shells out to
 * img2wallpaper (netpbm) to convert it. Writes the usable path into
 * out_path. Returns 1 on success, 0 on failure. */
static int ensure_bmp(const char *src, char *out_path, size_t out_n) {
    if (fb__is_bmp_ext(src)) {
        snprintf(out_path, out_n, "%s", src);
        return 1;
    }
    pid_t pid = fork();
    if (pid < 0) return 0;
    if (pid == 0) {
        execl("/usr/bin/img2wallpaper", "img2wallpaper", src, CONVERT_TMP, (char *)NULL);
        _exit(127);
    }
    int status = 0;
    waitpid(pid, &status, 0);
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) return 0;
    snprintf(out_path, out_n, "%s", CONVERT_TMP);
    return 1;
}

/* shared by the dock and the Apps-grid window: both hand novadesk a
 * "which" value (NOVA_WHICH_*) and this does the actual launch/raise. */
static void launch_action(int which, WM *wm, FileBrowser *fbs, const char **files_status,
                           int *files_submode, char *network_line, const char **settings_status) {
    switch (which) {
    case NOVA_WHICH_TERMINAL:
        switch_to_vt(2);
        break;
    case NOVA_WHICH_FILES:
        if (wm_open_or_raise(wm, WIN_FILES, "Files", 90, 70, FILES_W, FILES_H)) {
            fb_load_dir(fbs, FILES_ROOT);
            *files_status = NULL;
            *files_submode = 0;
        }
        break;
    case NOVA_WHICH_BROWSER:
        run_browser();
        break;
    case NOVA_WHICH_SETTINGS:
        if (wm_open_or_raise(wm, WIN_SETTINGS, "Settings", 140, 110, SETTINGS_W, SETTINGS_H)) {
            net_get_primary_ipv4(network_line, 128);
            *settings_status = NULL;
        }
        break;
    case NOVA_WHICH_STORE:
        wm_open_or_raise(wm, WIN_STORE, "Store", 160, 90, STORE_W, STORE_H);
        break;
    case NOVA_WHICH_APPS:
        wm_open_or_raise(wm, WIN_APPS, "Apps", 260, 130, APPS_W, APPS_H);
        break;
    case NOVA_WHICH_ABOUT:
        wm_open_or_raise(wm, WIN_ABOUT, "About", 200, 160, ABOUT_W, ABOUT_H);
        break;
    case NOVA_WHICH_POWER:
        do_poweroff();
        break;
    }
}

int main(void) {
    FbDevice fb;
    if (fb_open(&fb, "/dev/fb0") < 0) {
        fprintf(stderr, "novadesk: no usable /dev/fb0 - is vesafb/simplefb enabled?\n");
        return 1;
    }

    Canvas c;
    c.w = (int)fb.vinfo.xres;
    c.h = (int)fb.vinfo.yres;
    c.pix = malloc((size_t)c.w * c.h * sizeof(uint32_t));
    if (!c.pix) { fprintf(stderr, "novadesk: out of memory for %dx%d canvas\n", c.w, c.h); return 1; }

    Canvas content;
    content.pix = malloc((size_t)CONTENT_MAX_W * CONTENT_MAX_H * sizeof(uint32_t));
    if (!content.pix) { fprintf(stderr, "novadesk: out of memory for content canvas\n"); return 1; }

    int mouse_fd = open("/dev/input/mice", O_RDONLY | O_NONBLOCK);
    if (mouse_fd < 0) perror("open /dev/input/mice (continuing without mouse)");

    int mx = c.w / 2, my = c.h / 2;
    int prev_left = 0;
    int tick = 0;

    WM wm;
    wm_init(&wm);

    Image wallpaper;
    int have_wallpaper = image_load_bmp(WALLPAPER_PATH, &wallpaper);

    FileBrowser fb_state;
    memset(&fb_state, 0, sizeof(fb_state));
    const char *files_status = NULL;
    int files_submode = 0; /* 0 = listing, 1 = image preview - both inside the Files window */

    Image preview_img;
    int have_preview = 0;
    char preview_name[256] = {0};
    char preview_src_path[1024] = {0};
    const char *preview_status = NULL;

    char network_line[128] = {0};
    const char *settings_status = NULL;
    const char *store_status = NULL;

    for (;;) {
        if (mouse_fd >= 0) {
            unsigned char pkt[3];
            while (read(mouse_fd, pkt, 3) == 3) {
                int dx = pkt[1] - ((pkt[0] << 4) & 0x100);
                int dy = pkt[2] - ((pkt[0] << 3) & 0x100);
                mx += dx;
                my -= dy; /* PS/2 Y is inverted relative to screen Y */
                if (mx < 0) mx = 0;
                if (mx >= c.w) mx = c.w - 1;
                if (my < 0) my = 0;
                if (my >= c.h) my = c.h - 1;

                int left_button = pkt[0] & 0x01;
                int edge_down = left_button && !prev_left;
                int edge_up = !left_button && prev_left;
                prev_left = left_button;

                if (wm.drag_id >= 0) {
                    if (left_button) wm_drag_to(&wm, mx, my, c.w, c.h);
                    if (edge_up) wm_end_drag(&wm);
                    continue;
                }
                if (!edge_down) continue;

                WmWindow *hitw = wm_topmost_hit(&wm, mx, my);
                if (!hitw) {
                    int hit = nova_hit_test(c.w, c.h, mx, my);
                    if (hit >= 0)
                        launch_action(hit, &wm, &fb_state, &files_status, &files_submode,
                                      network_line, &settings_status);
                    continue;
                }

                WmHitRegion reg = wm_hit_region(hitw, mx, my);
                if (reg == WM_HIT_CLOSE) {
                    if (hitw->id == WIN_FILES && files_submode == 1 && have_preview) {
                        image_free(&preview_img);
                        have_preview = 0;
                    }
                    wm_close(&wm, hitw->id);
                    continue;
                }
                if (reg == WM_HIT_TITLEBAR) {
                    wm_raise(&wm, hitw->id);
                    wm_begin_drag(&wm, hitw->id, mx, my);
                    continue;
                }
                if (reg != WM_HIT_CONTENT) continue;

                wm_raise(&wm, hitw->id);
                int lx = mx - hitw->x;
                int ly = my - hitw->y - WM_TITLEBAR_H;

                if (hitw->id == WIN_FILES) {
                    if (files_submode == 0) {
                        NovaRect back = files_back_button();
                        if (point_in(back, lx, ly)) { wm_close(&wm, WIN_FILES); continue; }

                        int pages = (fb_state.count + FB_PAGE_SIZE - 1) / FB_PAGE_SIZE;
                        if (pages > 1) {
                            NovaRect prevb = files_prev_button(FILES_H);
                            NovaRect nextb = files_next_button(FILES_W, FILES_H);
                            if (point_in(prevb, lx, ly)) { if (fb_state.page > 0) fb_state.page--; continue; }
                            if (point_in(nextb, lx, ly)) { if (fb_state.page < pages - 1) fb_state.page++; continue; }
                        }

                        int first = fb_state.page * FB_PAGE_SIZE;
                        int last = first + FB_PAGE_SIZE;
                        if (last > fb_state.count) last = fb_state.count;
                        int row = files_hit_row(FILES_W, lx, ly, last - first);
                        if (row >= 0) {
                            int idx = first + row;
                            FbEntryKind kind = fb_state.entries[idx].kind;
                            if (kind == FB_DIR) {
                                fb_enter(&fb_state, idx);
                                files_status = NULL;
                            } else if (kind == FB_EXEC) {
                                char path[2048];
                                fb_full_path(&fb_state, idx, path, sizeof(path));
                                run_foreground(path);
                            } else if (kind == FB_IMAGE) {
                                fb_full_path(&fb_state, idx, preview_src_path, sizeof(preview_src_path));
                                snprintf(preview_name, sizeof(preview_name), "%s", fb_state.entries[idx].name);
                                char usable[1024];
                                if (ensure_bmp(preview_src_path, usable, sizeof(usable)) &&
                                    image_load_bmp(usable, &preview_img)) {
                                    have_preview = 1;
                                    preview_status = NULL;
                                } else {
                                    have_preview = 0;
                                    preview_status = "could not decode/convert this image";
                                }
                                files_submode = 1;
                            } else {
                                files_status = "not an image or a runnable file";
                            }
                        }
                    } else { /* files_submode == 1: previewing an image */
                        NovaRect back = files_back_button();
                        if (point_in(back, lx, ly)) {
                            if (have_preview) { image_free(&preview_img); have_preview = 0; }
                            files_submode = 0;
                            continue;
                        }
                        NovaRect setw = preview_setwall_button(FILES_W, FILES_H);
                        if (have_preview && point_in(setw, lx, ly)) {
                            /* the wallpaper always covers the real screen, not the window */
                            Canvas scaled = { .w = c.w, .h = c.h,
                                              .pix = malloc((size_t)c.w * c.h * sizeof(uint32_t)) };
                            image_blit_scaled(&scaled, &preview_img, 0, 0, c.w, c.h);
                            if (image_save_bmp(WALLPAPER_PATH, &scaled)) {
                                if (have_wallpaper) image_free(&wallpaper);
                                wallpaper.w = scaled.w;
                                wallpaper.h = scaled.h;
                                wallpaper.pix = scaled.pix; /* hand ownership to wallpaper */
                                have_wallpaper = 1;
                                preview_status = "wallpaper set";
                            } else {
                                free(scaled.pix);
                                preview_status = "failed to save wallpaper";
                            }
                        }
                    }
                } else if (hitw->id == WIN_SETTINGS) {
                    NovaRect back = files_back_button();
                    if (point_in(back, lx, ly)) { wm_close(&wm, WIN_SETTINGS); continue; }

                    NovaRect renew = settings_renew_button();
                    if (point_in(renew, lx, ly)) {
                        char *const argv[] = { (char *)"dhcpcd", (char *)"-n", NULL };
                        run_foreground_argv(argv);
                        net_get_primary_ipv4(network_line, sizeof(network_line));
                        settings_status = "renewed";
                        continue;
                    }

                    NovaRect wall = settings_wallpapers_button();
                    if (point_in(wall, lx, ly)) {
                        wm_open_or_raise(&wm, WIN_FILES, "Files", 90, 70, FILES_W, FILES_H);
                        fb_load_dir(&fb_state, DEFAULTS_DIR);
                        files_submode = 0;
                        files_status = NULL;
                    }
                } else if (hitw->id == WIN_STORE) {
                    int idx = store_hit(STORE_W, lx, ly);
                    if (idx >= 0) {
                        store_status = store_catalog()[idx].available
                            ? "already included in this build"
                            : "not implemented in this build";
                    }
                } else if (hitw->id == WIN_APPS) {
                    int which = apps_hit(APPS_W, APPS_H, lx, ly);
                    if (which >= 0)
                        launch_action(which, &wm, &fb_state, &files_status, &files_submode,
                                      network_line, &settings_status);
                }
                /* WIN_ABOUT: nothing clickable in its content */
            }
        }

        /* --- draw: desktop floor, then every open window bottom-to-top --- */
        char clock[16];
        get_clock(clock, sizeof(clock));
        NovaUiState dui = {
            .hot_icon = nova_hit_test(c.w, c.h, mx, my),
            .clock = clock,
            .wallpaper = have_wallpaper ? &wallpaper : NULL,
        };
        nova_draw_desktop(&c, &dui);

        int order[WM_MAX_WINDOWS];
        int norder = wm_sorted_open(&wm, order);
        for (int oi = 0; oi < norder; oi++) {
            WmWindow *w = &wm.win[order[oi]];
            content.w = w->content_w;
            content.h = w->content_h;
            int focused = (wm.focus_id == w->id);
            int hovering_content = (wm_hit_region(w, mx, my) == WM_HIT_CONTENT);
            int lx = mx - w->x, ly = my - w->y - WM_TITLEBAR_H;

            if (w->id == WIN_FILES) {
                if (files_submode == 0) {
                    int first = fb_state.page * FB_PAGE_SIZE;
                    int last = first + FB_PAGE_SIZE;
                    if (last > fb_state.count) last = fb_state.count;
                    int hot_row = hovering_content ? files_hit_row(FILES_W, lx, ly, last - first) : -1;
                    FilesUiState ui = { .cursor_x = -1000, .cursor_y = -1000, .hot_row = hot_row, .status = files_status };
                    nova_draw_files(&content, &fb_state, &ui);
                } else {
                    PreviewUiState ui = { .thumb = have_preview ? &preview_img : NULL,
                                           .filename = preview_name, .status = preview_status };
                    nova_draw_preview(&content, &ui);
                }
            } else if (w->id == WIN_SETTINGS) {
                SettingsUiState ui = { .cursor_x = -1000, .cursor_y = -1000,
                                        .network_line = network_line, .status = settings_status };
                nova_draw_settings(&content, &ui);
            } else if (w->id == WIN_ABOUT) {
                nova_draw_about(&content);
            } else if (w->id == WIN_STORE) {
                StoreUiState ui = { .cursor_x = -1000, .cursor_y = -1000, .status = store_status };
                nova_draw_store(&content, &ui);
            } else if (w->id == WIN_APPS) {
                int hot = hovering_content ? apps_hit(APPS_W, APPS_H, lx, ly) : -1;
                AppsUiState ui = { .cursor_x = -1000, .cursor_y = -1000, .hot = hot, .status = NULL };
                nova_draw_apps(&content, &ui);
            }

            wm_draw_chrome(&c, w, focused);
            wm_blit_content(&c, &content, w->x, w->y + WM_TITLEBAR_H);
        }

        /* cursor last, always on top of every window */
        c_line(&c, mx - 6, my, mx + 6, my, 0xffffff);
        c_line(&c, mx, my - 6, mx, my + 6, 0xffffff);

        fb_blit(&fb, &c);
        tick++;
        (void)tick;
        usleep(100000); /* ~10 fps: plenty for a static-ish desktop, light on CPU */
    }

    return 0;
}
