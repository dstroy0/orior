// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// signature.h: the parameter info panel, as the panels over the editor carry it (servers/servers.h). The label goes in
// a box over the cursor's row in the code face. The parameter that the cursor's argument answers goes in the type's
// color, underlined. The parameters that differ from their arguments, as the tree's check finds, go underlined in the
// fail color. The documentation goes under it. The panels decide when the call asks for it and when it goes
// (signature.c)
#ifndef GUI_WINDOW_SIGNATURE_H
#define GUI_WINDOW_SIGNATURE_H
#include "../../../includes/window/panel.h"
#include "../../../includes/text/edits.h"
#include "embed_dispatch_layout.h"

typedef struct GuiSignatureRasterCfg GuiSignatureRasterCfg;
typedef struct GuiSignatureXCfg GuiSignatureXCfg;
typedef struct GuiSignatureCfg GuiSignatureCfg;

// the box's max width and height in unscaled pixels, 40rem by 12rem, and its padding down and across. Also the gap
// between the label and the documentation
#define GUI_SIGNATURE_WIDTH 640
#define GUI_SIGNATURE_HEIGHT 192
#define GUI_SIGNATURE_PAD_Y 5
#define GUI_SIGNATURE_PAD_X 10
#define GUI_SIGNATURE_GAP 4

// The signature: the shown panel, NULL for none. The panels own it, and the call only reads it. Also the box's
// rectangle where the call drew it last
typedef struct
{
    const CliSignaturePanel *panel;
    GuiRect rect;
} GuiSignature;

// a signature that shows nothing
void gui_signature_init(const GuiSignatureCfg *args);
// whether the pixel at x, y is in the box displayed
int gui_signature_holds(const GuiSignatureXCfg *args);
// the box drawn over the row of the cell `anchor`, the cursor's, inside `bounds` at `scale`. It goes below the row
// where the room above is too small. The label goes in the code face, and the active parameter in the type's color,
// underlined. The parameters that differ go underlined in the fail color, and the documentation as Markdown under it.
// The call records the rectangle
void gui_signature_draw(const GuiSignatureRasterCfg *args);
struct GuiSignatureRasterCfg
{
    GuiSignature *signature;
    GuiRaster *raster;
    GuiGlyphs *glyphs;
    const GuiPalette *palette;
    GuiRect anchor;
    GuiRect bounds;
    int scale;
};

struct GuiSignatureXCfg
{
    const GuiSignature *signature_read;
    int x;
    int y;
};

struct GuiSignatureCfg
{
    GuiSignature *signature;
};

typedef struct
{
    void (*init)(const GuiSignatureCfg *args);
} GuiSignatureNs;
EMBED_TABLE_LAYOUT(GuiSignatureNs, init);
EMBED_TABLE_STORAGE GuiSignatureNs gui_signature EMBED_UNUSED = {
    .init = gui_signature_init,
};

typedef struct
{
    int (*holds)(const GuiSignatureXCfg *args);
} GuiSignatureXNs;
EMBED_TABLE_LAYOUT(GuiSignatureXNs, holds);
EMBED_TABLE_STORAGE GuiSignatureXNs gui_signature_x EMBED_UNUSED = {
    .holds = gui_signature_holds,
};

typedef struct
{
    void (*draw)(const GuiSignatureRasterCfg *args);
} GuiSignatureRasterNs;
EMBED_TABLE_LAYOUT(GuiSignatureRasterNs, draw);
EMBED_TABLE_STORAGE GuiSignatureRasterNs gui_signature_raster EMBED_UNUSED = {
    .draw = gui_signature_draw,
};

#endif
