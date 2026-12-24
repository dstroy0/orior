// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_ground.h: the paint of a window's grounds on a thread of their own. A ground ticks on the window's thread, its
// paint runs on the grounds' thread, and the window's thread shows the paint as it ends (window_ground.c)
#ifndef GUI_WINDOW_GROUND_H
#define GUI_WINDOW_GROUND_H
#include "../../../includes/window/ground.h"
#include "../../../includes/window/palette.h"
#include "embed_dispatch_layout.h"

typedef struct GuiGroundCfg GuiGroundCfg;

// The call that wakes the window's thread, set as the window starts. The end of a paint calls it. NULL wakes nothing
void gui_ground_waking(void (*woken)(void));

// The ground `ground` ticked on the window's thread with the colors of `palette`. A ground whose clock reached its next
// draw sends a paint to the grounds' thread. A ground with no next raster draws on the window's thread. The result is 1
// where the ground shows a new drawing
int gui_ground_tick(const GuiGroundCfg *args);
// The paint of `ground` shown where it ended. The result is 1 where it showed, and the window then owes a frame
int gui_ground_shown(const GuiGroundCfg *args);
// The paint of `ground` ended, or taken back before it began. The window's thread waits for a paint that runs. The
// window then lays the ground out, gives it back or lets it go
void gui_ground_settled(const GuiGroundCfg *args);
struct GuiGroundCfg
{
    Background *ground;
    const Palette *palette;
};

typedef struct
{
    int (*tick)(const GuiGroundCfg *args);
    int (*shown)(const GuiGroundCfg *args);
    void (*settled)(const GuiGroundCfg *args);
} GuiGroundNs;
EMBED_TABLE_LAYOUT(GuiGroundNs, tick, shown, settled);
EMBED_TABLE_STORAGE GuiGroundNs gui_ground EMBED_UNUSED = {
    .tick = gui_ground_tick,
    .shown = gui_ground_shown,
    .settled = gui_ground_settled,
};

#endif
