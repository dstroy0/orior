// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// controls.h: the three window controls at the right end of the top menu: minimize, maximize and close. Each control
// is a bead of water over its glyph on the table alone, with no pane and no shadow under them. Also the control that
// the pointer is on (controls.c)
#ifndef WINDOW_CONTROLS_H
#define WINDOW_CONTROLS_H
#include "button.h"
#include "embed_dispatch_layout.h"
#include "frame.h"
#include "palette.h"

typedef struct ControlsRasterCfg ControlsRasterCfg;
typedef struct ControlsCfg ControlsCfg;

// the controls, left to right, and none; and a control's glyph's box in the page's pixels
#define CONTROL_MINIMIZE 0u
#define CONTROL_MAXIMIZE 1u
#define CONTROL_CLOSE 2u
#define CONTROL_NONE 3u
#define CONTROL_GLYPH 14
// A control's bead is as wide as a tool of the top menu. It bends what is under it evenly out to two thirds of its side
_Static_assert((3 * CONTROL_GLYPH) <= (2 * TOP_MENU_TOOL),
               "CONTROL_GLYPH passes two thirds of TOP_MENU_TOOL, where the bead bends the glyph's edges");

// The controls drawn at `time_ms`: the three controls in the controls rectangle of the frame, each its glyph under
// its bead. Nothing goes under the beads. The atlas of the beads sits at the rest places of the controls. The call
// bakes the frames of a control the first time that it draws the control. Where the frame hides the controls, it draws
// none
void controls_draw(const ControlsRasterCfg *args);
// The control the pointer at x, y is on, CONTROL_NONE off them all, and the rectangle of the control `which`. A
// hidden control's rectangle has no width
unsigned int controls_hit(const ControlsCfg *args);
Rect controls_rect(const ControlsCfg *args);

struct ControlsRasterCfg
{
    Raster *raster;
    const Palette *palette;
    const WindowFrame *frame;
    Buttons *buttons;
    unsigned long long time_ms;
};

struct ControlsCfg
{
    const WindowFrame *frame;
    int x;
    int y;
    unsigned int which;
};

typedef struct
{
    void (*draw)(const ControlsRasterCfg *args);
} ControlsRasterNs;
EMBED_TABLE_LAYOUT(ControlsRasterNs, draw);
EMBED_TABLE_STORAGE ControlsRasterNs controls_raster EMBED_UNUSED = {
    .draw = controls_draw,
};

typedef struct
{
    unsigned int (*hit)(const ControlsCfg *args);
    Rect (*rect)(const ControlsCfg *args);
} ControlsNs;
EMBED_TABLE_LAYOUT(ControlsNs, hit, rect);
EMBED_TABLE_STORAGE ControlsNs window_controls EMBED_UNUSED = {
    .hit = controls_hit,
    .rect = controls_rect,
};

#endif
