// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preview.h: the preview part. It draws the CLI's items in the frame's preview rectangle on the editor's ground. They
// go beside the text or alone over it, as the mode lays out the frame.
//
// Each item goes at its unscaled pixels times the frame's scale, less the CLI's scroll top. The items go from the first
// one that the CLI finds for the top to the first block below the rectangle. A thin thumb is at the right where the
// items pass the rectangle. The part passes the wheel and a press to the CLI (gui_preview.c)
#ifndef GUI_WINDOW_PREVIEW_H
#define GUI_WINDOW_PREVIEW_H
#include "../../../includes/window/frame.h"
#include "../../../includes/window/glyphs.h"
#include "../../../includes/window/palette.h"
#include "../../cli/src/preview/preview.h"
#include "../../cli/src/preview/preview_game.h"
#include "embed_dispatch_layout.h"

typedef struct GuiPreviewCfg GuiPreviewCfg;

// the sizes in unscaled pixels: a wheel row's scroll, and the scroll thumb's width, its least height and its gap from
// the rectangle's right. Also how far a block's mark is out from the block
#define GUI_PREVIEW_ROW 40
#define GUI_PREVIEW_THUMB 4
#define GUI_PREVIEW_THUMB_MIN 16
#define GUI_PREVIEW_THUMB_GAP 2
#define GUI_PREVIEW_MARK_OUT 4

// the preview drawn on `raster` in `frame`'s preview rectangle with `glyphs` in `palette`'s colors, nothing where the
// rectangle is empty
void gui_preview_draw(const GuiPreviewCfg *args);
// the wheel turned `rows` rows over it, down where positive, passed to the CLI's scroll. 1 where the top moved
int gui_preview_wheel(const GuiPreviewCfg *args);
// a press at x, y. Off the rectangle, nothing. On it, the CLI's answer to the press at the unscaled pixels from its top
// left, with where it goes into `open_out`. The target, CLI_PREVIEW_OPEN_NONE for none
unsigned int gui_preview_press(const GuiPreviewCfg *args);
struct GuiPreviewCfg
{
    GuiRaster *raster;
    GuiGlyphs *glyphs;
    const GuiPalette *palette;
    const GuiFrame *frame;
    int rows;
    int x;
    int y;
    CliPreviewOpen *open_out;
};

typedef struct
{
    void (*draw)(const GuiPreviewCfg *args);
    int (*wheel)(const GuiPreviewCfg *args);
    unsigned int (*press)(const GuiPreviewCfg *args);
} GuiPreviewNs;
EMBED_TABLE_LAYOUT(GuiPreviewNs, draw, wheel, press);
EMBED_TABLE_STORAGE GuiPreviewNs gui_preview EMBED_UNUSED = {
    .draw = gui_preview_draw,
    .wheel = gui_preview_wheel,
    .press = gui_preview_press,
};

typedef struct GuiPreviewImageCfg GuiPreviewImageCfg;

// The image `source` drawn into `place`, no further than `clip` and the clip of the raster. The call `row` reads each
// row of the source. Each pixel takes the nearest pixel of its source. It goes over the raster as the compositor puts
// a pixel with its colors multiplied by its alpha. A row of the source reads once for each row that it gives, and the
// rows that it gives share one sample
void gui_preview_image_draw(const GuiPreviewImageCfg *args);
struct GuiPreviewImageCfg
{
    GuiRaster *raster;
    GuiRect place;
    GuiRect clip;
    CliPreviewImage source;
    int (*row)(const CliPreviewImageCfg *args);
};

typedef struct
{
    void (*draw)(const GuiPreviewImageCfg *args);
} GuiPreviewImageNs;
EMBED_TABLE_LAYOUT(GuiPreviewImageNs, draw);
EMBED_TABLE_STORAGE GuiPreviewImageNs gui_preview_image EMBED_UNUSED = {
    .draw = gui_preview_image_draw,
};

#endif
