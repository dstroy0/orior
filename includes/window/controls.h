// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// controls.h: the three window controls at the right end of the top menu: minimize, maximize and close. Each control
// is a bead of water over its glyph on the table alone, with no pane and no shadow under them. Also the control that
// the pointer is on (controls.c)
#ifndef GUI_WINDOW_CONTROLS_H
#define GUI_WINDOW_CONTROLS_H
#include "button.h"
#include "embed_dispatch_layout.h"
#include "frame.h"
#include "palette.h"

typedef struct GuiControlsRasterCfg GuiControlsRasterCfg;
typedef struct GuiControlsCfg GuiControlsCfg;

// the controls, left to right, and none; and a control's glyph's box in the page's pixels
#define GUI_CONTROL_MINIMIZE 0u
#define GUI_CONTROL_MAXIMIZE 1u
#define GUI_CONTROL_CLOSE 2u
#define GUI_CONTROL_NONE 3u
#define GUI_CONTROL_GLYPH 14
// A control's bead is as wide as a tool of the top menu. It bends what is under it evenly out to two thirds of its side
_Static_assert((3 * GUI_CONTROL_GLYPH) <= (2 * GUI_TOP_MENU_TOOL),
               "GUI_CONTROL_GLYPH passes two thirds of GUI_TOP_MENU_TOOL, where the bead bends the glyph's edges");

// The controls drawn at `time_ms`: the three controls in the controls rectangle of the frame, each its glyph under
// its bead. Nothing goes under the beads. The atlas of the beads sits at the rest places of the controls. The call
// bakes the frames of a control the first time that it draws the control. Where the frame hides the controls, it draws
// none
void gui_controls_draw(const GuiControlsRasterCfg *args);
// The control the pointer at x, y is on, GUI_CONTROL_NONE off them all, and the rectangle of the control `which`. A
// hidden control's rectangle has no width
unsigned int gui_controls_hit(const GuiControlsCfg *args);
GuiRect gui_control_rect(const GuiControlsCfg *args);

struct GuiControlsRasterCfg
{
    GuiRaster *raster;
    const GuiPalette *palette;
    const GuiFrame *frame;
    GuiButtons *buttons;
    unsigned long long time_ms;
};

struct GuiControlsCfg
{
    const GuiFrame *frame;
    int x;
    int y;
    unsigned int which;
};

typedef struct
{
    void (*draw)(const GuiControlsRasterCfg *args);
} GuiControlsRasterNs;
EMBED_TABLE_LAYOUT(GuiControlsRasterNs, draw);
EMBED_TABLE_STORAGE GuiControlsRasterNs gui_controls_raster EMBED_UNUSED = {
    .draw = gui_controls_draw,
};

typedef struct
{
    unsigned int (*hit)(const GuiControlsCfg *args);
    GuiRect (*rect)(const GuiControlsCfg *args);
} GuiControlsNs;
EMBED_TABLE_LAYOUT(GuiControlsNs, hit, rect);
EMBED_TABLE_STORAGE GuiControlsNs gui_controls EMBED_UNUSED = {
    .hit = gui_controls_hit,
    .rect = gui_control_rect,
};

#endif
