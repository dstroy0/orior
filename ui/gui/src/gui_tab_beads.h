// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_tab_beads.h: the beads of water under the tabs of the editor. A press sinks the bead of its tab, and the release
// lets each bead go, with those of the bar and of the strip (gui_tab_beads.c)
#ifndef GUI_TAB_BEADS_H
#define GUI_TAB_BEADS_H
#include "window_internal.h"

typedef struct GuiTabBeadsCfg GuiTabBeadsCfg;

// the tab `at` of a press, and the frame of the window. A draw takes the raster and the palette too
struct GuiTabBeadsCfg
{
    unsigned int at;
    const WindowFrame *frame;
    Raster *raster;
    const Palette *palette;
};

const Buttons *gui_tab_beads_state(void);
// each bead at rest and none baked, as the window begins and as it ends
void gui_tab_beads_clear(void);
// the tabs drawn with their beads: 1 where a bead waits for a later frame
int gui_tab_beads_draw(const GuiTabBeadsCfg *args);
// the bead of the tab `at` pressed
void gui_tab_beads_press(const GuiTabBeadsCfg *args);
// each pressed bead of the strip, of the bar and of the tabs let go
void gui_tab_beads_release(const GuiTabBeadsCfg *args);

typedef struct
{
    const Buttons *(*state)(void);
    void (*clear)(void);
    int (*draw)(const GuiTabBeadsCfg *args);
    void (*press)(const GuiTabBeadsCfg *args);
    void (*release)(const GuiTabBeadsCfg *args);
} GuiTabBeadsNs;
EMBED_TABLE_LAYOUT(GuiTabBeadsNs, state, clear, draw, press, release);
EMBED_TABLE_STORAGE GuiTabBeadsNs gui_tab_beads EMBED_UNUSED = {
    .state = gui_tab_beads_state,
    .clear = gui_tab_beads_clear,
    .draw = gui_tab_beads_draw,
    .press = gui_tab_beads_press,
    .release = gui_tab_beads_release,
};

#endif
