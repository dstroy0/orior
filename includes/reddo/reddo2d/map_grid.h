// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// map_grid.h: the grid of a map, in the geometry of Tiled. A map is orthogonal, isometric, staggered or hexagonal. Its
// grid gives the place of the box of each cell, and the size of the room.
//
// A line is a run of cells at one height, the upper line first. The cells of a line go to the right, and one step in
// the gids of a layer goes from each to the next. A walk of the lines is thus the order of the draw.
//
// The polygon of a cell is its box with each corner cut. It is a diamond, a hexagon, or the whole box. The grid finds
// the cell of a place, and tells whether a box lies over a cell. It also gives each side of a cell with the cell past
// that side. Each place is in 16.16 from the top left of the room, and no call takes memory (map_grid.c)
#ifndef REDDO2D_MAP_GRID_H
#define REDDO2D_MAP_GRID_H
#include "../physics/physics.h"
#include "embed_dispatch_layout.h"
#include "map.h"

// The sides of a cell, in this order: upper left, left, lower left, bottom, lower right, right, upper right, top
#define REDDO2D_GRID_SIDES 8u

// The form of the grid of a map, in 16.16. It holds the sides of the box of a cell and the cut of each corner of that
// box. `cell_pitch` is the way from a cell to the next on its line, and `line_pitch` the way from a line to the next.
// Then it holds the count of the lines. Last is the size of the room, which can pass the range of 16.16 before the
// world checks it
typedef struct
{
    embed_i32 cell_width;
    embed_i32 cell_height;
    embed_i32 cut_x;
    embed_i32 cut_y;
    embed_i32 cell_pitch;
    embed_i32 line_pitch;
    unsigned int lines;
    embed_i64 width;
    embed_i64 height;
} Reddo2dGridForm;

// A line of cells at one height. It holds the top left of the box of its first cell in 16.16, and the place of that
// cell in the gids of a layer. Then it holds the step from a cell to the next in those gids, and the count of the cells
typedef struct
{
    embed_i32 x;
    embed_i32 y;
    unsigned int first;
    int step;
    unsigned int count;
} Reddo2dGridLine;

// A side of a cell, with the outside of the cell at the right of its way. Then the cell past it, which can lie outside
// the map
typedef struct
{
    embed_i32 x0;
    embed_i32 y0;
    embed_i32 x1;
    embed_i32 y1;
    int column;
    int row;
} Reddo2dGridSide;

typedef struct Reddo2dGridCfg Reddo2dGridCfg;

// The form of the grid of `map_read` into `form_out`. The map has a cell, and a side of a tile is 1 to 4096 pixels. A
// tile 1 pixel wide or high can give a staggered cell with no width or no height. No other call takes that form, and
// the read of a map refuses it
void reddo2d_grid_formed(const Reddo2dGridCfg *args);
// The line `line` of the grid of `map_read` with the form `form_read`, into `line_out`. A line has a count of 0 where a
// map of one column has no cell on it. The line is below the lines of the form
void reddo2d_grid_line(const Reddo2dGridCfg *args);
// the top left of the box of the cell `column`, `row` of `map_read` into `x_out` and `y_out`
void reddo2d_grid_placed(const Reddo2dGridCfg *args);
// The cell of `map_read` whose polygon holds the place `x`, `y`, into `column_out` and `row_out`. A place on a slanted
// edge goes to the cell of the upper line. The answer is 1, or 0 where no cell holds the place
int reddo2d_grid_found(const Reddo2dGridCfg *args);
// Whether the box `box` lies over a part of the polygon of the cell whose box starts at `x`, `y`, 1 or 0. The box has
// an area. A box that meets an edge of the polygon alone does not lie over it
int reddo2d_grid_touched(const Reddo2dGridCfg *args);
// The side `side` of the cell `column`, `row` of `map_read` into `side_out`. The answer is 1, or 0 for a side with no
// length
int reddo2d_grid_sided(const Reddo2dGridCfg *args);
// The place in the room of the place `x`, `y` of an object in the file of `map_read`, into `x_out` and `y_out`. An
// isometric map gives the place of an object along the axes of its cells. The height of a tile is one step of a cell on
// each axis. Each other map gives the place in the pixels of the room. The answer is 1, or 0 for a place in the room
// past 16.16
int reddo2d_grid_projected(const Reddo2dGridCfg *args);

struct Reddo2dGridCfg
{
    const Reddo2dMap *map_read;
    const Reddo2dGridForm *form_read;
    Reddo2dGridForm *form_out;
    unsigned int line;
    Reddo2dGridLine *line_out;
    unsigned int column;
    unsigned int row;
    embed_i32 x;
    embed_i32 y;
    embed_i32 *x_out;
    embed_i32 *y_out;
    unsigned int *column_out;
    unsigned int *row_out;
    const PhysicsBox *box;
    unsigned int side;
    Reddo2dGridSide *side_out;
};

typedef struct
{
    void (*formed)(const Reddo2dGridCfg *args);
    void (*line)(const Reddo2dGridCfg *args);
    void (*placed)(const Reddo2dGridCfg *args);
    int (*found)(const Reddo2dGridCfg *args);
    int (*touched)(const Reddo2dGridCfg *args);
    int (*sided)(const Reddo2dGridCfg *args);
    int (*projected)(const Reddo2dGridCfg *args);
} Reddo2dGridNs;
EMBED_TABLE_LAYOUT(Reddo2dGridNs, formed, line, placed, found, touched, sided, projected);
EMBED_TABLE_STORAGE Reddo2dGridNs reddo2d_grid EMBED_UNUSED = {
    .formed = reddo2d_grid_formed,
    .line = reddo2d_grid_line,
    .placed = reddo2d_grid_placed,
    .found = reddo2d_grid_found,
    .touched = reddo2d_grid_touched,
    .sided = reddo2d_grid_sided,
    .projected = reddo2d_grid_projected,
};

#endif
