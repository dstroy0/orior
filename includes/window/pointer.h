// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pointer.h: the pointer that the window draws itself, a sprite of glass in place of the system's cursor. Each shape is
// a set of figures, each a polygon with rounded corners, in design units of one pixel at the scale of 100. A shape can
// be the figures of another, turned in eighths of a turn. The window bakes the sprites once into a sheet at its scale,
// in the pointer colors of the palette.
//
// A baked sprite is a body of tinted glass and a rim that goes from one color to the other across the shape. Also a
// glint inside the upper left of the rim, and a soft shadow below. Each edge blends smoothly into the pixels under it.
// The window bakes the sheet again only when the scale or a pointer color changes. It gives the baked picture to a
// surface of the pointer's own, which the system moves over the screen. A draw puts the picture over a raster
// (pointer.c)
#ifndef WINDOW_POINTER_H
#define WINDOW_POINTER_H
#include "../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "palette.h"

typedef struct PointerCfg PointerCfg;
typedef struct PointerPlaceCfg PointerPlaceCfg;
typedef struct PointerReadCfg PointerReadCfg;
typedef struct PointerRasterCfg PointerRasterCfg;
typedef struct PointerShapeCfg PointerShapeCfg;
typedef struct PointerHandCfg PointerHandCfg;

// The shapes:
//   - the arrow, and the text beam.
//   - the hand on a part that a press acts on.
//   - the four resize arrows: up and down, left and right, and the two diagonals.
//   - the compass of the glide at rest.
//   - the arrow with an hourglass while the window works.
//   - the compass with one of its eight arrows lit, the way that the glide goes. That is north, north east, east,
//     south east, south, south west, west or north west.
#define POINTER_ARROW 0u
#define POINTER_TEXT 1u
#define POINTER_HAND 2u
#define POINTER_RESIZE_NS 3u
#define POINTER_RESIZE_EW 4u
#define POINTER_RESIZE_NWSE 5u
#define POINTER_RESIZE_NESW 6u
#define POINTER_MOVE 7u
#define POINTER_BUSY 8u
#define POINTER_GLIDE_N 9u
#define POINTER_GLIDE_NE 10u
#define POINTER_GLIDE_E 11u
#define POINTER_GLIDE_SE 12u
#define POINTER_GLIDE_S 13u
#define POINTER_GLIDE_SW 14u
#define POINTER_GLIDE_W 15u
#define POINTER_GLIDE_NW 16u
#define POINTER_SHAPES 17u

// A sprite's largest side in design units. The least and the most scale of the bake of a sprite, in the percent of the
// window. The pixels of margin round a sprite for its smoothed edge and its shadow. The largest side of a baked sprite
// in pixels, and the pixels of its picture at most. The points a figure has at most and the figures a shape has at most
#define POINTER_SIDE_MAX 24u
#define POINTER_SCALE_LEAST 100
#define POINTER_SCALE_MOST 300
#define POINTER_MARGIN 3u
#define POINTER_PIXELS_MAX ((POINTER_SIDE_MAX * 3u) + (2u * POINTER_MARGIN))
#define POINTER_PICTURE_MAX (POINTER_PIXELS_MAX * POINTER_PIXELS_MAX)
#define POINTER_POINTS 12u
#define POINTER_FIGURES 9u
_Static_assert((POINTER_SCALE_MOST / SCALE_ONE) == 3,
               "POINTER_PIXELS_MAX holds a sprite at the most scale");

// A figure of a sprite: its points in design units, in order round its edge. Then the radius in design units that
// rounds its corners. The rounding grows the figure by the radius. A figure of one point is a disc of that radius
typedef struct
{
    unsigned int points;
    double corner;
    double point[POINTER_POINTS][2];
} PointerFigure;

// A sprite:
//   - its size in design units, and its hot point in them.
//   - the eighths of a turn that its figures turn by, round the center of the sprite.
//   - the place in the units of the figures that the center of the sprite shows.
//   - its figures.
//   - the lit figure, its body the color of the rim, 0 for none.
//   - the figures that the draw skips, a bit for each.
typedef struct
{
    double width;
    double height;
    double hot_x;
    double hot_y;
    unsigned int eighths;
    double center_x;
    double center_y;
    unsigned int figures;
    PointerFigure figure[POINTER_FIGURES];
    unsigned int lit;
    unsigned int hidden;
} PointerSprite;

// The sprites baked at one scale in the palette's pointer colors. Each shape is a picture of its rectangle, its margin
// with it, row after row of the rectangle's width. A pixel holds its color multiplied by its alpha, and the alpha it
// covers what is under it with. A draw puts this picture over the raster and computes no figure. `made` is 0 until the
// first bake. `bakes` counts the bakes: a reader of a picture compares the count to know when the picture changed
typedef struct
{
    int made;
    int scale;
    unsigned int bakes;
    Color shadow;
    Color line;
    Color line_end;
    Color glint;
    Color fill;
    Color pixels[POINTER_SHAPES][POINTER_PICTURE_MAX];
} PointerSheet;

// The pointer: where its hot point is in the client's pixels, its shape, whether it is on the window, and its sprites
// baked
typedef struct
{
    int x;
    int y;
    unsigned int shape;
    int shown;
    PointerSheet sheet;
} Pointer;

// the pointer made off the window, its sheet not baked
void pointer_init(const PointerCfg *args);
// the pointer put at x, y in `shape`, on the window or off it: 1 where any of them changed
int pointer_place(const PointerPlaceCfg *args);
// the sprite of `shape`, the arrow's for a shape not known
const PointerSprite *pointer_sprite(const PointerShapeCfg *args);
// the scale of the bake of a sprite for `scale`, the percent of the window. It is the scale clamped to
// POINTER_SCALE_LEAST to POINTER_SCALE_MOST
int pointer_scale(const PointerReadCfg *args);
// the rectangle the sprite covers at its place at `scale`, its shadow with it: empty where the pointer is off the
// window
Rect pointer_rect(const PointerReadCfg *args);
// The picture of the shape of the pointer at `scale` in the pointer colors of the palette. Where the scale or a color
// of the sheet is not that of the palette, the code first bakes the sheet. The picture is row after row of the width of
// pointer_rect's rectangle at the same scale
const Color *pointer_picture(const PointerRasterCfg *args);
// The sprite drawn over `raster` at its place: the rectangle drawn on the raster. A pointer off the window draws
// nothing, and the rectangle is then empty. A raster with a clip has each write cut to it
Rect pointer_draw(const PointerRasterCfg *args);

struct PointerCfg
{
    Pointer *pointer;
};

struct PointerPlaceCfg
{
    Pointer *pointer;
    int x;
    int y;
    unsigned int shape;
    int shown;
};

struct PointerReadCfg
{
    const Pointer *pointer_read;
    int scale;
};

struct PointerRasterCfg
{
    Pointer *pointer;
    Raster *raster;
    const Palette *palette;
    int scale;
};

struct PointerShapeCfg
{
    unsigned int shape;
};

// The sprite of a hand, a pointer beside the own pointer of the window. It is the sprite of `shape`, baked at `scale`,
// the percent of the window, into `picture`, which holds POINTER_PICTURE_MAX colors.
// It takes the pointer colors of the palette, but for the fill, which is `fill`, the mark of the hand. Then the
// rectangle that the sprite of `shape` covers with its hot point at x, y at `scale`
void pointer_hand_bake(const PointerHandCfg *args);
Rect pointer_hand_rect(const PointerHandCfg *args);
struct PointerHandCfg
{
    unsigned int shape;
    int scale;
    const Palette *palette;
    Color fill;
    Color *picture;
    int x;
    int y;
};
typedef struct
{
    void (*bake)(const PointerHandCfg *args);
    Rect (*rect)(const PointerHandCfg *args);
} PointerHandNs;
EMBED_TABLE_LAYOUT(PointerHandNs, bake, rect);
EMBED_TABLE_STORAGE PointerHandNs pointer_hand EMBED_UNUSED = {
    .bake = pointer_hand_bake,
    .rect = pointer_hand_rect,
};

typedef struct
{
    void (*init)(const PointerCfg *args);
} PointerNs;
EMBED_TABLE_LAYOUT(PointerNs, init);
EMBED_TABLE_STORAGE PointerNs window_pointer EMBED_UNUSED = {
    .init = pointer_init,
};

typedef struct
{
    int (*place)(const PointerPlaceCfg *args);
} PointerPlaceNs;
EMBED_TABLE_LAYOUT(PointerPlaceNs, place);
EMBED_TABLE_STORAGE PointerPlaceNs pointer_place_table EMBED_UNUSED = {
    .place = pointer_place,
};

typedef struct
{
    const PointerSprite *(*sprite)(const PointerShapeCfg *args);
} PointerShapeNs;
EMBED_TABLE_LAYOUT(PointerShapeNs, sprite);
EMBED_TABLE_STORAGE PointerShapeNs pointer_shapes EMBED_UNUSED = {
    .sprite = pointer_sprite,
};

typedef struct
{
    int (*scale)(const PointerReadCfg *args);
    Rect (*rect)(const PointerReadCfg *args);
} PointerReadNs;
EMBED_TABLE_LAYOUT(PointerReadNs, scale, rect);
EMBED_TABLE_STORAGE PointerReadNs window_pointer_read EMBED_UNUSED = {
    .scale = pointer_scale,
    .rect = pointer_rect,
};

typedef struct
{
    const Color *(*picture)(const PointerRasterCfg *args);
    Rect (*draw)(const PointerRasterCfg *args);
} PointerRasterNs;
EMBED_TABLE_LAYOUT(PointerRasterNs, picture, draw);
EMBED_TABLE_STORAGE PointerRasterNs pointer_raster EMBED_UNUSED = {
    .picture = pointer_picture,
    .draw = pointer_draw,
};

#endif
