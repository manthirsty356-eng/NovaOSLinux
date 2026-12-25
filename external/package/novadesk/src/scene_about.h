/*
 * scene_about.h - the "About" window: a small static info panel.
 * Nothing clickable inside it; it only closes via its titlebar X.
 */
#ifndef NOVA_SCENE_ABOUT_H
#define NOVA_SCENE_ABOUT_H

#include "render.h"
#include "scene.h"

static inline void nova_draw_about(Canvas *c) {
    c_fill(c, 0x0e1830);
    c_text(c, 20, 18, 2, COL_ACCENT, "NOVA OS");
    c_text(c, 20, 48, 1, COL_TEXT, "LINUX EDITION - x86 (Buildroot)");
    c_text(c, 20, 70, 1, COL_TEXT, "Windowed desktop: novadesk + wm.h");
    c_text(c, 20, 92, 1, COL_TEXT, "Shell: novash");
    c_text(c, 20, 124, 1, 0x9aa7b8, "Drag a titlebar to move a window.");
    c_text(c, 20, 142, 1, 0x9aa7b8, "Click the red X to close one.");
}

#endif
