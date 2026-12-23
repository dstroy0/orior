// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// map_grid.c: the four grids of Tiled behind one form. An isometric line goes up to the right: its next cell is one
// column more and one row less. A line of a stagger on x has each second column, and two lines make a row. Each other
// line is a row of the map.
//
// A staggered map moves each second row to the right by half a cell, or each second column down by half a cell. A
// hexagonal map is a staggered map with a straight side in its cell. Tiled divides the sides of their tiles in whole
// pixels, and a grid here does the same. An isometric grid divides in 16.16
#include "map_grid.h"

// The kinds of a cell for the cells past its sides. A square is a cell of an orthogonal map, and a diamond one of an
// isometric map. The next two are the rows of a stagger on y: a row at its place, then a row that moves. The last two
// are the columns of a stagger on x: a column at its place, then a column that moves
#define GRID_SQUARE 0u
#define GRID_DIAMOND 1u
#define GRID_ROWS 2u
#define GRID_COLUMNS 4u
#define GRID_PLACES 6u

// The step in columns and in rows to the cell past each side, 0 and 0 for a side with no length in that grid
static const signed char s_grid_steps[GRID_PLACES][REDDO2D_GRID_SIDES][2] = {
    {{0, 0}, {-1, 0}, {0, 0}, {0, 1}, {0, 0}, {1, 0}, {0, 0}, {0, -1}},
    {{-1, 0}, {0, 0}, {0, 1}, {0, 0}, {1, 0}, {0, 0}, {0, -1}, {0, 0}},
    {{-1, -1}, {-1, 0}, {-1, 1}, {0, 0}, {0, 1}, {1, 0}, {0, -1}, {0, 0}},
    {{0, -1}, {-1, 0}, {0, 1}, {0, 0}, {1, 1}, {1, 0}, {1, -1}, {0, 0}},
    {{-1, -1}, {0, 0}, {-1, 0}, {0, 1}, {1, 0}, {0, 0}, {1, -1}, {0, -1}},
    {{-1, 0}, {0, 0}, {-1, 1}, {0, 1}, {1, 1}, {0, 0}, {1, 0}, {0, -1}},
};

// 1 where the row or the column `index` of a staggered map moves, else 0
static unsigned int grid_moved(const Reddo2dMap *map, unsigned int index)
{
    return (index & 1u) ^ map->stagger_even;
}

// whether each second row or column of `map` moves, as in a staggered or hexagonal map
static int grid_staggers(const Reddo2dMap *map)
{
    return (map->orientation == REDDO2D_MAP_STAGGERED) || (map->orientation == REDDO2D_MAP_HEXAGONAL);
}

// The form of a staggered map. A side longer than its tile gives a cut below 0. The polygon then has a cut of 0, and
// the ways between the cells keep the number of Tiled
static Reddo2dGridForm grid_staggered(const Reddo2dMap *map)
{
    // a side of a tile is 4096 at most, and a size of a map 65535 at most
    const int side = (map->orientation == REDDO2D_MAP_HEXAGONAL) ? (int)map->hex_side : 0;
    const int across = map->stagger_x != 0u;
    const int side_x = across ? side : 0;
    const int side_y = side - side_x;
    const int off_x = ((int)map->tile_width - side_x) / 2;
    const int off_y = ((int)map->tile_height - side_y) / 2;
    const int column = off_x + side_x;
    const int row = off_y + side_y;
    const unsigned int moving = across ? map->width : map->height;
    const embed_i64 moved = ((moving > 1u) || (map->stagger_even != 0u)) ? 1 : 0;
    Reddo2dGridForm form = {.cell_width = REDDO2D_FIXED(column + off_x),
                            .cell_height = REDDO2D_FIXED(row + off_y),
                            .cut_x = REDDO2D_FIXED((off_x > 0) ? off_x : 0),
                            .cut_y = REDDO2D_FIXED((off_y > 0) ? off_y : 0),
                            .cell_pitch = REDDO2D_FIXED(across ? (2 * column) : (column + off_x)),
                            .line_pitch = REDDO2D_FIXED(row),
                            .lines = across ? (2u * map->height) : map->height};
    form.width = across ? (((embed_i64)map->width * REDDO2D_FIXED(column)) + REDDO2D_FIXED(off_x))
                        : (((embed_i64)map->width * form.cell_width) + (moved * REDDO2D_FIXED(column)));
    form.height = across ? (((embed_i64)map->height * form.cell_height) + (moved * REDDO2D_FIXED(row)))
                         : (((embed_i64)map->height * REDDO2D_FIXED(row)) + REDDO2D_FIXED(off_y));
    return form;
}

void reddo2d_grid_formed(const Reddo2dGridCfg *args)
{
    const Reddo2dMap *const map = args->map_read;
    // a side of a tile is 4096 at most, which 16.16 holds
    const embed_i32 wide = REDDO2D_FIXED(map->tile_width);
    const embed_i32 high = REDDO2D_FIXED(map->tile_height);
    if (grid_staggers(map))
    {
        *args->form_out = grid_staggered(map);
        return;
    }
    if (map->orientation == REDDO2D_MAP_ISOMETRIC)
    {
        const embed_i64 sides = (embed_i64)map->width + map->height;
        *args->form_out = (Reddo2dGridForm){.cell_width = wide,
                                            .cell_height = high,
                                            .cut_x = wide / 2,
                                            .cut_y = high / 2,
                                            .cell_pitch = wide,
                                            .line_pitch = high / 2,
                                            .lines = map->width + map->height - 1u,
                                            .width = sides * (wide / 2),
                                            .height = sides * (high / 2)};
        return;
    }
    *args->form_out = (Reddo2dGridForm){.cell_width = wide,
                                        .cell_height = high,
                                        .cell_pitch = wide,
                                        .line_pitch = high,
                                        .lines = map->height,
                                        .width = (embed_i64)map->width * wide,
                                        .height = (embed_i64)map->height * high};
}

void reddo2d_grid_line(const Reddo2dGridCfg *args)
{
    const Reddo2dMap *const map = args->map_read;
    const Reddo2dGridForm *const form = args->form_read;
    const unsigned int line = args->line;
    // a room is 32767 pixels at most, and a place in it holds in 16.16. A width is 65535 at most
    const embed_i32 y = (embed_i32)line * form->line_pitch;
    if (map->orientation == REDDO2D_MAP_ISOMETRIC)
    {
        const unsigned int last = map->height - 1u;
        const unsigned int column = (line > last) ? (line - last) : 0u;
        const unsigned int row = line - column;
        const unsigned int end = (line < map->width) ? line : (map->width - 1u);
        *args->line_out = (Reddo2dGridLine){.x = (embed_i32)(column + last - row) * form->cut_x,
                                            .y = y,
                                            .first = (row * map->width) + column,
                                            .step = 1 - (int)map->width,
                                            .count = end - column + 1u};
        return;
    }
    const int staggered = grid_staggers(map);
    if (staggered && (map->stagger_x != 0u))
    {
        const unsigned int column = (line & 1u) ^ map->stagger_even;
        *args->line_out = (Reddo2dGridLine){.x = (embed_i32)column * (form->cell_pitch / 2),
                                            .y = y,
                                            .first = ((line >> 1u) * map->width) + column,
                                            .step = 2,
                                            .count = ((map->width - column) + 1u) / 2u};
        return;
    }
    const int moved = staggered && (grid_moved(map, line) != 0u);
    *args->line_out = (Reddo2dGridLine){
        .x = moved ? (form->cell_pitch / 2) : 0, .y = y, .first = line * map->width, .step = 1, .count = map->width};
}

// the top left of the box of the cell `column`, `row` of `map` into `x` and `y`
static void grid_place(const Reddo2dMap *map, const Reddo2dGridForm *form, unsigned int column, unsigned int row,
                       embed_i32 *x, embed_i32 *y)
{
    // a cell of the map is inside the room, and a place in the room holds in 16.16
    const embed_i32 across = (embed_i32)column;
    const embed_i32 down = (embed_i32)row;
    if (map->orientation == REDDO2D_MAP_ISOMETRIC)
    {
        *x = (embed_i32)(column + (map->height - 1u) - row) * form->cut_x;
        *y = (across + down) * form->cut_y;
        return;
    }
    const int staggered = grid_staggers(map);
    if (staggered && (map->stagger_x != 0u))
    {
        *x = across * (form->cell_pitch / 2);
        *y = (down * form->cell_height) + ((grid_moved(map, column) != 0u) ? form->line_pitch : 0);
        return;
    }
    const int moved = staggered && (grid_moved(map, row) != 0u);
    *x = (across * form->cell_pitch) + (moved ? (form->cell_pitch / 2) : 0);
    *y = down * form->line_pitch;
}

void reddo2d_grid_placed(const Reddo2dGridCfg *args)
{
    grid_place(args->map_read, args->form_read, args->column, args->row, args->x_out, args->y_out);
}

int reddo2d_grid_projected(const Reddo2dGridCfg *args)
{
    const Reddo2dGridForm *const form = args->form_read;
    if (args->map_read->orientation != REDDO2D_MAP_ISOMETRIC)
    {
        *args->x_out = args->x;
        *args->y_out = args->y;
        return 1;
    }
    // A step of a tile along the columns goes right and down by the cuts, and one along the rows goes left and down.
    // The difference is below 2^32 and a cut is 2^27 at most, and thus the product holds in 64 bits
    const embed_i64 across = (((embed_i64)args->x - args->y) * form->cut_x) / form->cell_height;
    // the top corner of the cell 0, 0 has half a tile to its left for each row
    const embed_i64 x = across + ((embed_i64)args->map_read->height * form->cut_x);
    if ((x < -2147483648LL) || (x > 2147483647LL))
    {
        return 0;
    }
    // the mean of two places of 32 bits, and a place that the test above keeps inside them
    *args->x_out = (embed_i32)x;
    *args->y_out = (embed_i32)(((embed_i64)args->x + args->y) / 2);
    return 1;
}

// The way from the place `way` into a box side of `size` to the nearer end of that side
static embed_i64 grid_near(embed_i32 way, embed_i32 size)
{
    return ((size - way) < way) ? (size - way) : way;
}

int reddo2d_grid_found(const Reddo2dGridCfg *args)
{
    const Reddo2dMap *const map = args->map_read;
    const Reddo2dGridForm *const form = args->form_read;
    const embed_i32 y = args->y;
    if ((args->x < 0) || (y < 0))
    {
        return 0;
    }
    // the lines whose boxes hold the height of the place, and an int holds the count of the lines
    const embed_i32 first = (y < form->cell_height) ? 0 : (((y - form->cell_height) / form->line_pitch) + 1);
    const embed_i32 reached = y / form->line_pitch;
    const embed_i32 last = (reached < (embed_i32)form->lines) ? reached : ((embed_i32)form->lines - 1);
    const embed_i64 cut = (embed_i64)form->cut_x * form->cut_y;
    for (embed_i32 line = first; line <= last; line += 1)
    {
        Reddo2dGridLine row;
        // a line from 0 to the last one
        EMBED_CALL(reddo2d_grid.line, Reddo2dGridCfg, .map_read = map, .form_read = form, .line = (unsigned int)line,
                   .line_out = &row);
        const embed_i32 way = args->x - row.x;
        const embed_i32 cell = (way < 0) ? -1 : (way / form->cell_pitch);
        const embed_i32 way_x = way - (cell * form->cell_pitch);
        // a count of a line is 65535 at most
        if ((cell < 0) || (cell >= (embed_i32)row.count) || (way_x >= form->cell_width))
        {
            continue;
        }
        const embed_i64 near_x = grid_near(way_x, form->cell_width);
        const embed_i64 near_y = grid_near(y - row.y, form->cell_height);
        if (((near_x * form->cut_y) + (near_y * form->cut_x)) >= cut)
        {
            // a place inside the gids of a layer, as the cell is on the line
            const unsigned int place = (unsigned int)((embed_i32)row.first + (cell * row.step));
            *args->column_out = place % map->width;
            *args->row_out = place / map->width;
            return 1;
        }
    }
    return 0;
}

int reddo2d_grid_touched(const Reddo2dGridCfg *args)
{
    const Reddo2dGridForm *const form = args->form_read;
    const PhysicsBox *const box = args->box;
    // how far the box goes into the cell from each side of the box of the cell
    const embed_i64 left = (embed_i64)box->right - args->x;
    const embed_i64 top = (embed_i64)box->bottom - args->y;
    const embed_i64 right = ((embed_i64)args->x + form->cell_width) - box->left;
    const embed_i64 bottom = ((embed_i64)args->y + form->cell_height) - box->top;
    // a cut is 2^27 at most and a way is below 2^33, and the sum of two products holds in 64 bits
    const embed_i64 cut = (embed_i64)form->cut_x * form->cut_y;
    const int boxed = (left > 0) && (top > 0) && (right > 0) && (bottom > 0);
    const int uppers =
        (((left * form->cut_y) + (top * form->cut_x)) > cut) && (((right * form->cut_y) + (top * form->cut_x)) > cut);
    const int lowers = (((left * form->cut_y) + (bottom * form->cut_x)) > cut) &&
                       (((right * form->cut_y) + (bottom * form->cut_x)) > cut);
    // a cell with no cut is its box
    return boxed && ((cut == 0) || (uppers && lowers));
}

// the row of s_grid_steps of the cell `column`, `row` of `map`
static unsigned int grid_steps(const Reddo2dMap *map, unsigned int column, unsigned int row)
{
    if (grid_staggers(map))
    {
        return (map->stagger_x != 0u) ? (GRID_COLUMNS + grid_moved(map, column)) : (GRID_ROWS + grid_moved(map, row));
    }
    return (map->orientation == REDDO2D_MAP_ISOMETRIC) ? GRID_DIAMOND : GRID_SQUARE;
}

int reddo2d_grid_sided(const Reddo2dGridCfg *args)
{
    const Reddo2dGridForm *const form = args->form_read;
    const embed_i32 wide = form->cell_width;
    const embed_i32 high = form->cell_height;
    // the corners of the polygon from its top left, down the left side and round. The side `s` starts at the corner `s`
    const embed_i32 corners[REDDO2D_GRID_SIDES][2] = {
        {form->cut_x, 0},           {0, form->cut_y},           {0, high - form->cut_y}, {form->cut_x, high},
        {wide - form->cut_x, high}, {wide, high - form->cut_y}, {wide, form->cut_y},     {wide - form->cut_x, 0}};
    const embed_i32 *const from = corners[args->side];
    const embed_i32 *const to = corners[(args->side + 1u) % REDDO2D_GRID_SIDES];
    if ((from[0] == to[0]) && (from[1] == to[1]))
    {
        return 0;
    }
    embed_i32 x = 0;
    embed_i32 y = 0;
    grid_place(args->map_read, form, args->column, args->row, &x, &y);
    const signed char *const step = s_grid_steps[grid_steps(args->map_read, args->column, args->row)][args->side];
    // a column and a row hold to 65535, which an int holds
    *args->side_out = (Reddo2dGridSide){.x0 = x + from[0],
                                        .y0 = y + from[1],
                                        .x1 = x + to[0],
                                        .y1 = y + to[1],
                                        .column = (int)args->column + step[0],
                                        .row = (int)args->row + step[1]};
    return 1;
}
