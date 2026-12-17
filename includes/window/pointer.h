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
#ifndef GUI_WINDOW_POINTER_H
#define GUI_WINDOW_POINTER_H
#include "../raster/raster.h"
#include "embed_dispatch_layout.h"
#include "palette.h"

typedef struct GuiPointerCfg GuiPointerCfg;
typedef struct GuiPointerPlaceCfg GuiPointerPlaceCfg;
typedef struct GuiPointerReadCfg GuiPointerReadCfg;
typedef struct GuiPointerRasterCfg GuiPointerRasterCfg;
typedef struct GuiPointerShapeCfg GuiPointerShapeCfg;
typedef struct GuiPointerHandCfg GuiPointerHandCfg;

// The shapes:
//   - the arrow, and the text beam.
//   - the hand on a part that a press acts on.
//   - the four resize arrows: up and down, left and right, and the two diagonals.
//   - the compass of the glide at rest.
//   - the arrow with an hourglass while the window works.
//   - the compass with one of its eight arrows lit, the way that the glide goes. That is north, north east, east,
//     south east, south, south west, west or north west.
#define GUI_POINTER_ARROW 0u
#define GUI_POINTER_TEXT 1u
#define GUI_POINTER_HAND 2u
#define GUI_POINTER_RESIZE_NS 3u
#define GUI_POINTER_RESIZE_EW 4u
#define GUI_POINTER_RESIZE_NWSE 5u
#define GUI_POINTER_RESIZE_NESW 6u
#define GUI_POINTER_MOVE 7u
#define GUI_POINTER_BUSY 8u
#define GUI_POINTER_GLIDE_N 9u
#define GUI_POINTER_GLIDE_NE 10u
#define GUI_POINTER_GLIDE_E 11u
#define GUI_POINTER_GLIDE_SE 12u
#define GUI_POINTER_GLIDE_S 13u
#define GUI_POINTER_GLIDE_SW 14u
#define GUI_POINTER_GLIDE_W 15u
#define GUI_POINTER_GLIDE_NW 16u
#define GUI_POINTER_SHAPES 17u

// A sprite's largest side in design units. The least and the most scale of the bake of a sprite, in the percent of the
// window. The pixels of margin round a sprite for its smoothed edge and its shadow. The largest side of a baked sprite
// in pixels, and the pixels of its picture at most. The points a figure has at most and the figures a shape has at most
#define GUI_POINTER_SIDE_MAX 24u
#define GUI_POINTER_SCALE_LEAST 100
#define GUI_POINTER_SCALE_MOST 300
#define GUI_POINTER_MARGIN 3u
#define GUI_POINTER_PIXELS_MAX ((GUI_POINTER_SIDE_MAX * 3u) + (2u * GUI_POINTER_MARGIN))
#define GUI_POINTER_PICTURE_MAX (GUI_POINTER_PIXELS_MAX * GUI_POINTER_PIXELS_MAX)
#define GUI_POINTER_POINTS 12u
#define GUI_POINTER_FIGURES 9u
_Static_assert((GUI_POINTER_SCALE_MOST / GUI_SCALE_ONE) == 3,
               "GUI_POINTER_PIXELS_MAX holds a sprite at the most scale");

// A figure of a sprite: its points in design units, in order round its edge. Then the radius in design units that
// rounds its corners. The rounding grows the figure by the radius. A figure of one point is a disc of that radius
typedef struct
{
    unsigned int points;
    double corner;
    double point[GUI_POINTER_POINTS][2];
} GuiPointerFigure;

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
    GuiPointerFigure figure[GUI_POINTER_FIGURES];
    unsigned int lit;
    unsigned int hidden;
} GuiPointerSprite;

// The sprites baked at one scale in the palette's pointer colors. Each shape is a picture of its rectangle, its margin
// with it, row after row of the rectangle's width. A pixel holds its color multiplied by its alpha, and the alpha it
// covers what is under it with. A draw puts this picture over the raster and computes no figure. `made` is 0 until the
// first bake. `bakes` counts the bakes: a reader of a picture compares the count to know when the picture changed
typedef struct
{
    int made;
    int scale;
    unsigned int bakes;
    GuiColor shadow;
    GuiColor line;
    GuiColor line_end;
    GuiColor glint;
    GuiColor fill;
    GuiColor pixels[GUI_POINTER_SHAPES][GUI_POINTER_PICTURE_MAX];
} GuiPointerSheet;

// The pointer: where its hot point is in the client's pixels, its shape, whether it is on the window, and its sprites
// baked
typedef struct
{
    int x;
    int y;
    unsigned int shape;
    int shown;
    GuiPointerSheet sheet;
} GuiPointer;

// the pointer made off the window, its sheet not baked
void gui_pointer_init(const GuiPointerCfg *args);
// the pointer put at x, y in `shape`, on the window or off it: 1 where any of them changed
int gui_pointer_place(const GuiPointerPlaceCfg *args);
// the sprite of `shape`, the arrow's for a shape not known
const GuiPointerSprite *gui_pointer_sprite(const GuiPointerShapeCfg *args);
// the scale of the bake of a sprite for `scale`, the percent of the window. It is the scale clamped to
// GUI_POINTER_SCALE_LEAST to GUI_POINTER_SCALE_MOST
int gui_pointer_scale(const GuiPointerReadCfg *args);
// the rectangle the sprite covers at its place at `scale`, its shadow with it: empty where the pointer is off the
// window
GuiRect gui_pointer_rect(const GuiPointerReadCfg *args);
// The picture of the shape of the pointer at `scale` in the pointer colors of the palette. Where the scale or a color
// of the sheet is not that of the palette, the code first bakes the sheet. The picture is row after row of the width of
// gui_pointer_rect's rectangle at the same scale
const GuiColor *gui_pointer_picture(const GuiPointerRasterCfg *args);
// The sprite drawn over `raster` at its place: the rectangle drawn on the raster. A pointer off the window draws
// nothing, and the rectangle is then empty. A raster with a clip has each write cut to it
GuiRect gui_pointer_draw(const GuiPointerRasterCfg *args);

struct GuiPointerCfg
{
    GuiPointer *pointer;
};

struct GuiPointerPlaceCfg
{
    GuiPointer *pointer;
    int x;
    int y;
    unsigned int shape;
    int shown;
};

struct GuiPointerReadCfg
{
    const GuiPointer *pointer_read;
    int scale;
};

struct GuiPointerRasterCfg
{
    GuiPointer *pointer;
    GuiRaster *raster;
    const GuiPalette *palette;
    int scale;
};

struct GuiPointerShapeCfg
{
    unsigned int shape;
};

// The sprite of a hand, a pointer beside the own pointer of the window. It is the sprite of `shape`, baked at `scale`,
// the percent of the window, into `picture`, which holds GUI_POINTER_PICTURE_MAX colors.
// It takes the pointer colors of the palette, but for the fill, which is `fill`, the mark of the hand. Then the
// rectangle that the sprite of `shape` covers with its hot point at x, y at `scale`
void gui_pointer_hand_bake(const GuiPointerHandCfg *args);
GuiRect gui_pointer_hand_rect(const GuiPointerHandCfg *args);
struct GuiPointerHandCfg
{
    unsigned int shape;
    int scale;
    const GuiPalette *palette;
    GuiColor fill;
    GuiColor *picture;
    int x;
    int y;
};
typedef struct
{
    void (*bake)(const GuiPointerHandCfg *args);
    GuiRect (*rect)(const GuiPointerHandCfg *args);
} GuiPointerHandNs;
EMBED_TABLE_LAYOUT(GuiPointerHandNs, bake, rect);
EMBED_TABLE_STORAGE GuiPointerHandNs gui_pointer_hand EMBED_UNUSED = {
    .bake = gui_pointer_hand_bake,
    .rect = gui_pointer_hand_rect,
};

typedef struct
{
    void (*init)(const GuiPointerCfg *args);
} GuiPointerNs;
EMBED_TABLE_LAYOUT(GuiPointerNs, init);
EMBED_TABLE_STORAGE GuiPointerNs gui_pointer EMBED_UNUSED = {
    .init = gui_pointer_init,
};

typedef struct
{
    int (*place)(const GuiPointerPlaceCfg *args);
} GuiPointerPlaceNs;
EMBED_TABLE_LAYOUT(GuiPointerPlaceNs, place);
EMBED_TABLE_STORAGE GuiPointerPlaceNs gui_pointer_place_table EMBED_UNUSED = {
    .place = gui_pointer_place,
};

typedef struct
{
    const GuiPointerSprite *(*sprite)(const GuiPointerShapeCfg *args);
} GuiPointerShapeNs;
EMBED_TABLE_LAYOUT(GuiPointerShapeNs, sprite);
EMBED_TABLE_STORAGE GuiPointerShapeNs gui_pointer_shape EMBED_UNUSED = {
    .sprite = gui_pointer_sprite,
};

typedef struct
{
    int (*scale)(const GuiPointerReadCfg *args);
    GuiRect (*rect)(const GuiPointerReadCfg *args);
} GuiPointerReadNs;
EMBED_TABLE_LAYOUT(GuiPointerReadNs, scale, rect);
EMBED_TABLE_STORAGE GuiPointerReadNs gui_pointer_read EMBED_UNUSED = {
    .scale = gui_pointer_scale,
    .rect = gui_pointer_rect,
};

typedef struct
{
    const GuiColor *(*picture)(const GuiPointerRasterCfg *args);
    GuiRect (*draw)(const GuiPointerRasterCfg *args);
} GuiPointerRasterNs;
EMBED_TABLE_LAYOUT(GuiPointerRasterNs, picture, draw);
EMBED_TABLE_STORAGE GuiPointerRasterNs gui_pointer_raster EMBED_UNUSED = {
    .picture = gui_pointer_picture,
    .draw = gui_pointer_draw,
};

#endif
