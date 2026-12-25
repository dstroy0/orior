// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// glass.h: a pane of glass over the lattice, as the page lays out the bar, the side_menu, the status bar and the
// control pane. The tint of the ink is as thick as the bar opacity, with a fine grain over it. The tile of the grain
// anchors to the window as the page's fixed attachment does, and the pane has round corners (glass.c)
#ifndef GLASS_H
#define GLASS_H
#include "../raster/raster.h"
#include "embed_dispatch_layout.h"

typedef struct GlassRasterCfg GlassRasterCfg;
typedef struct GlassCfg GlassCfg;
typedef struct GlassButtonCfg GlassButtonCfg;

// the grain's tile, its side in pixels, as the page's SVG tile is. The noise's base frequency in cells a pixel and
// its octaves; the seed of the noise; and the max of the grain's alpha, 0.07 of white
#define GRAIN_TILE 180u
#define GRAIN_FREQUENCY 0.85
#define GRAIN_OCTAVES 2u
#define GRAIN_SEED 4099u
#define GRAIN_ALPHA 0.07

// the share of the tint of the glass that a pane positions when it slides in over the glass. The bar, the side_menu,
// the status bar and the pane of the controls each read a little thinner than the sheet about the work
#define PANE_SHARE 0.82f

// the grain: each pixel of the tile is the alpha of white there, 0 to GRAIN_ALPHA of 255, row after row. The call
// makes it once from the seeded noise, the same every time
const unsigned char *glass_grain(void);
// the glass's tint as a pane positions it: the same ink at PANE_SHARE of the tint's alpha
Color glass_pane_tint(const GlassCfg *args);
// the table that every frame lies on: the `background_fill` raster of the lattice, or `color` where no raster has the
// size of the window. The tint of the glass goes over it, and the grain over that
Under glass_table(const GlassCfg *args);
// a pane drawn over `rect`, with its corners rounded by `radius`. The tint `tint` goes over what is there. Then the
// grain goes over it inside the corners, one pixel of the tile for each pixel of the raster
void glass_draw(const GlassRasterCfg *args);
// A button as a pane of glass: `rect` rounded by `radius`, with `tint` over what is there and the grain over the tint.
// Its lip is a line of `lip`, `lip_width` pixels wide, round it inside its edge. A button at rest takes the button
// glass of the palette and its line. A button pointed, pressed or on takes the colors that its part names
void glass_button_draw(const GlassButtonCfg *args);
struct GlassButtonCfg
{
    Raster *raster;
    Rect rect;
    unsigned int radius;
    Color tint;
    Color grain;
    Color lip;
    int lip_width;
};
struct GlassRasterCfg
{
    Raster *raster;
    Rect rect;
    unsigned int radius;
    Color tint;
    Color grain;
};

struct GlassCfg
{
    Color glass;
    const Raster *background_fill;
    Color color;
    Color grain;
};

typedef struct
{
    Color (*pane_tint)(const GlassCfg *args);
    Under (*table)(const GlassCfg *args);
} GlassNs;
EMBED_TABLE_LAYOUT(GlassNs, pane_tint, table);
EMBED_TABLE_STORAGE GlassNs glass_glass EMBED_UNUSED = {
    .pane_tint = glass_pane_tint,
    .table = glass_table,
};

typedef struct
{
    void (*draw)(const GlassButtonCfg *args);
} GlassButtonNs;
EMBED_TABLE_LAYOUT(GlassButtonNs, draw);
EMBED_TABLE_STORAGE GlassButtonNs glass_button EMBED_UNUSED = {
    .draw = glass_button_draw,
};

typedef struct
{
    void (*draw)(const GlassRasterCfg *args);
} GlassRasterNs;
EMBED_TABLE_LAYOUT(GlassRasterNs, draw);
EMBED_TABLE_STORAGE GlassRasterNs glass_raster EMBED_UNUSED = {
    .draw = glass_draw,
};

#endif
