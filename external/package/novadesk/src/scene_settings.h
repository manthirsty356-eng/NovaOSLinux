/*
 * scene_settings.h - drawing + hit-testing for novadesk's "Settings"
 * screen: current network status, a manual "renew network" action,
 * and a shortcut into the bundled default wallpapers.
 */
#ifndef NOVA_SCENE_SETTINGS_H
#define NOVA_SCENE_SETTINGS_H

#include "render.h"
#include "scene.h"
#include "scene_files.h" /* reuses NovaRect / files_back_button layout + point_in() */

static inline NovaRect settings_renew_button(void)      { return (NovaRect){120, 120, 220, 44}; }
static inline NovaRect settings_wallpapers_button(void) { return (NovaRect){120, 190, 220, 44}; }

typedef struct {
    int cursor_x, cursor_y;
    const char *network_line; /* e.g. "eth0: 192.168.1.23" or "no network" */
    const char *status;       /* optional one-line message, e.g. "renewing..." */
} SettingsUiState;

static inline void nova_draw_settings(Canvas *c, const SettingsUiState *ui) {
    c_fill(c, 0x0a1020);

    NovaRect back = files_back_button();
    c_fill_rect(c, back.x, back.y, back.w, back.h, COL_ICON);
    c_rect_outline(c, back.x, back.y, back.w, back.h, COL_ICON_BORDER);
    c_text(c, back.x + 10, back.y + 10, 1, COL_TEXT, "BACK");

    c_text(c, 115, 18, 1, COL_ACCENT, "SETTINGS");
    c_line(c, 0, FILES_TOPBAR_H, c->w, FILES_TOPBAR_H, COL_ICON_BORDER);

    c_text(c, 120, 90, 1, COL_TEXT, "NETWORK:");
    c_text(c, 120 + c_text_width("NETWORK:", 1) + 8, 90, 1, COL_ACCENT,
           ui->network_line ? ui->network_line : "UNKNOWN");

    NovaRect renew = settings_renew_button();
    c_fill_rect(c, renew.x, renew.y, renew.w, renew.h, COL_ICON);
    c_rect_outline(c, renew.x, renew.y, renew.w, renew.h, COL_ICON_BORDER);
    c_text(c, renew.x + 14, renew.y + 16, 1, COL_TEXT, "RENEW NETWORK");

    NovaRect wall = settings_wallpapers_button();
    c_fill_rect(c, wall.x, wall.y, wall.w, wall.h, COL_ICON);
    c_rect_outline(c, wall.x, wall.y, wall.w, wall.h, COL_ICON_BORDER);
    c_text(c, wall.x + 14, wall.y + 16, 1, COL_TEXT, "DEFAULT WALLPAPERS");

    if (ui->status)
        c_text(c, 120, 260, 1, 0xffd166, ui->status);

    int mx = ui->cursor_x, my = ui->cursor_y;
    c_line(c, mx - 6, my, mx + 6, my, 0xffffff);
    c_line(c, mx, my - 6, mx, my + 6, 0xffffff);
}

#endif
