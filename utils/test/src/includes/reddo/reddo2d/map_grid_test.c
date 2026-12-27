// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// map_grid_test.c: the check of the grid of a map, against places worked out by hand. A map of 4 by 3 cells is
// orthogonal, isometric, hexagonal on each axis, and staggered. Each has the size of its room and its lines.
//
// Then each grid runs at 4 sizes with both stagger indexes. The lines hold each cell one time, at the place that the
// grid gives for it. The middle of a cell finds the cell. A side of a cell is the side of the cell past it, the other
// way round. Last are the cut corners of a cell, for a place and for a box
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/map_grid.h"
#include "../../../ui/cli/cli_check.h"

// the cells of the largest map of the check
#define CHECK_CELLS 12u

// A grid of the check: its orientation, the sides of its tile, the side of its hexagon, and 1 for a stagger on x
typedef struct
{
    unsigned int orientation;
    unsigned int wide;
    unsigned int high;
    unsigned int side;
    unsigned int across;
} CheckGrid;

// A room worked out by hand: its grid, its size in pixels, and its count of lines. Then it is the place of the box of
// each cell of a map of 4 by 3, row by row
typedef struct
{
    CheckGrid grid;
    int width;
    int height;
    unsigned int lines;
    int place[CHECK_CELLS][2];
} CheckRoom;

static const CheckRoom s_rooms[] = {
    {{REDDO2D_MAP_ORTHOGONAL, 16u, 8u, 0u, 0u},
     64,
     24,
     3u,
     {{0, 0}, {16, 0}, {32, 0}, {48, 0}, {0, 8}, {16, 8}, {32, 8}, {48, 8}, {0, 16}, {16, 16}, {32, 16}, {48, 16}}},
    {{REDDO2D_MAP_ISOMETRIC, 32u, 16u, 0u, 0u},
     112,
     56,
     6u,
     {{32, 0},
      {48, 8},
      {64, 16},
      {80, 24},
      {16, 8},
      {32, 16},
      {48, 24},
      {64, 32},
      {0, 16},
      {16, 24},
      {32, 32},
      {48, 40}}},
    {{REDDO2D_MAP_HEXAGONAL, 16u, 16u, 8u, 0u},
     72,
     40,
     3u,
     {{0, 0}, {16, 0}, {32, 0}, {48, 0}, {8, 12}, {24, 12}, {40, 12}, {56, 12}, {0, 24}, {16, 24}, {32, 24}, {48, 24}}},
    {{REDDO2D_MAP_HEXAGONAL, 16u, 16u, 8u, 1u},
     52,
     56,
     6u,
     {{0, 0}, {12, 8}, {24, 0}, {36, 8}, {0, 16}, {12, 24}, {24, 16}, {36, 24}, {0, 32}, {12, 40}, {24, 32}, {36, 40}}},
    {{REDDO2D_MAP_STAGGERED, 32u, 16u, 0u, 0u},
     144,
     32,
     3u,
     {{0, 0}, {32, 0}, {64, 0}, {96, 0}, {16, 8}, {48, 8}, {80, 8}, {112, 8}, {0, 16}, {32, 16}, {64, 16}, {96, 16}}},
};
#define CHECK_ROOMS (EMBED_SIZEOF(s_rooms) / EMBED_SIZEOF(s_rooms[0]))

// the cells on each line of the isometric room
static const unsigned int s_isometric_counts[6] = {1u, 2u, 3u, 3u, 2u, 1u};

// The sizes that each grid runs at, in columns and rows. In a map of 1 column, a stagger on x has lines with no cell
static const unsigned int s_sizes[4][2] = {{4u, 3u}, {1u, 3u}, {3u, 1u}, {1u, 1u}};

// A map of `columns` by `rows` cells of the grid `grid`, with the stagger index even where `even` is 1
static Reddo2dMap map_with(const CheckGrid *grid, unsigned int columns, unsigned int rows, unsigned int even)
{
    return (Reddo2dMap){.width = columns,
                        .height = rows,
                        .tile_width = grid->wide,
                        .tile_height = grid->high,
                        .orientation = grid->orientation,
                        .hex_side = grid->side,
                        .stagger_x = grid->across,
                        .stagger_even = even};
}

// the form of the grid of `map`
static Reddo2dGridForm form_of(const Reddo2dMap *map)
{
    Reddo2dGridForm form;
    EMBED_CALL(reddo2d_grid.formed, Reddo2dGridCfg, .map_read = map, .form_out = &form);
    return form;
}

// whether the box of the cell `column`, `row` starts at the place `x`, `y` in 16.16
static int cell_at(const Reddo2dMap *map, unsigned int column, unsigned int row, embed_i32 x, embed_i32 y)
{
    const Reddo2dGridForm form = form_of(map);
    embed_i32 placed_x = -1;
    embed_i32 placed_y = -1;
    EMBED_CALL(reddo2d_grid.placed, Reddo2dGridCfg, .map_read = map, .form_read = &form, .column = column, .row = row,
               .x_out = &placed_x, .y_out = &placed_y);
    return (placed_x == x) && (placed_y == y);
}

// whether the place `x`, `y` in 16.16 finds the cell `column`, `row` of `map`
static int found_is(const Reddo2dMap *map, embed_i32 x, embed_i32 y, unsigned int column, unsigned int row)
{
    const Reddo2dGridForm form = form_of(map);
    unsigned int found_column = REDDO2D_NONE;
    unsigned int found_row = REDDO2D_NONE;
    return EMBED_CALL(reddo2d_grid.found, Reddo2dGridCfg, .map_read = map, .form_read = &form, .x = x, .y = y,
                      .column_out = &found_column, .row_out = &found_row) &&
           (found_column == column) && (found_row == row);
}

// whether the place `x`, `y` in pixels finds no cell of `map`
static int found_none(const Reddo2dMap *map, int x, int y)
{
    const Reddo2dGridForm form = form_of(map);
    unsigned int column = 0u;
    unsigned int row = 0u;
    return !EMBED_CALL(reddo2d_grid.found, Reddo2dGridCfg, .map_read = map, .form_read = &form, .x = REDDO2D_FIXED(x),
                       .y = REDDO2D_FIXED(y), .column_out = &column, .row_out = &row);
}

static void rooms_checked(void)
{
    for (unsigned int room = 0u; room < CHECK_ROOMS; room += 1u)
    {
        const CheckRoom *const want = &s_rooms[room];
        const Reddo2dMap map = map_with(&want->grid, 4u, 3u, 0u);
        const Reddo2dGridForm form = form_of(&map);
        int placed = 1;
        for (unsigned int cell = 0u; cell < CHECK_CELLS; cell += 1u)
        {
            placed = placed && cell_at(&map, cell % 4u, cell / 4u, REDDO2D_FIXED(want->place[cell][0]),
                                       REDDO2D_FIXED(want->place[cell][1]));
        }
        cli_check(placed, "each cell of a map of 4 by 3 stands at the place worked out by hand");
        cli_check((form.width == REDDO2D_FIXED(want->width)) && (form.height == REDDO2D_FIXED(want->height)) &&
                      (form.lines == want->lines),
                  "the room and the count of lines of a map of 4 by 3 are those worked out by hand");
    }
    const Reddo2dMap isometric = map_with(&s_rooms[1].grid, 4u, 3u, 0u);
    const Reddo2dGridForm form = form_of(&isometric);
    int counted = 1;
    for (unsigned int line = 0u; line < form.lines; line += 1u)
    {
        Reddo2dGridLine row;
        EMBED_CALL(reddo2d_grid.line, Reddo2dGridCfg, .map_read = &isometric, .form_read = &form, .line = line,
                   .line_out = &row);
        counted = counted && (row.count == s_isometric_counts[line]);
    }
    cli_check(counted, "the lines of an isometric map of 4 by 3 have 1, 2, 3, 3, 2 and 1 cells");
    const Reddo2dMap even = map_with(&s_rooms[3].grid, 4u, 3u, 1u);
    cli_check(cell_at(&even, 0u, 0u, 0, REDDO2D_FIXED(8)) && cell_at(&even, 1u, 0u, REDDO2D_FIXED(12), 0),
              "an even index moves the first column and not the second");
}

// Whether the lines of `map` hold each of its cells one time, each at the place that `placed` gives
static int lines_whole(const Reddo2dMap *map)
{
    const Reddo2dGridForm form = form_of(map);
    unsigned int seen[CHECK_CELLS] = {0u};
    unsigned int cells = 0u;
    int whole = 1;
    for (unsigned int line = 0u; line < form.lines; line += 1u)
    {
        Reddo2dGridLine row;
        EMBED_CALL(reddo2d_grid.line, Reddo2dGridCfg, .map_read = map, .form_read = &form, .line = line,
                   .line_out = &row);
        for (unsigned int at = 0u; at < row.count; at += 1u)
        {
            // a map of the check has 12 cells at most
            const int place = (int)row.first + ((int)at * row.step);
            const int inside = (place >= 0) && (place < (int)(map->width * map->height));
            const unsigned int cell = inside ? (unsigned int)place : 0u;
            whole =
                whole && inside &&
                cell_at(map, cell % map->width, cell / map->width, row.x + ((embed_i32)at * form.cell_pitch), row.y);
            seen[cell] += 1u;
            cells += 1u;
        }
    }
    for (unsigned int cell = 0u; cell < (map->width * map->height); cell += 1u)
    {
        whole = whole && (seen[cell] == 1u);
    }
    return whole && (cells == (map->width * map->height));
}

// whether the middle of the box of each cell of `map` finds that cell
static int middles_found(const Reddo2dMap *map)
{
    const Reddo2dGridForm form = form_of(map);
    int found = 1;
    for (unsigned int cell = 0u; cell < (map->width * map->height); cell += 1u)
    {
        embed_i32 x = 0;
        embed_i32 y = 0;
        EMBED_CALL(reddo2d_grid.placed, Reddo2dGridCfg, .map_read = map, .form_read = &form,
                   .column = cell % map->width, .row = cell / map->width, .x_out = &x, .y_out = &y);
        found = found && found_is(map, x + (form.cell_width / 2), y + (form.cell_height / 2), cell % map->width,
                                  cell / map->width);
    }
    return found;
}

// Whether each side of a cell of `map` is also the opposite side of the cell past it, the other way round. A side with
// no cell past it inside the map does not count. The count of the other sides goes into `sides`
static int sides_shared(const Reddo2dMap *map, unsigned int *sides)
{
    const Reddo2dGridForm form = form_of(map);
    int shared = 1;
    for (unsigned int at = 0u; at < (map->width * map->height * REDDO2D_GRID_SIDES); at += 1u)
    {
        const unsigned int cell = at / REDDO2D_GRID_SIDES;
        const unsigned int side = at % REDDO2D_GRID_SIDES;
        Reddo2dGridSide own;
        const int sided =
            EMBED_CALL(reddo2d_grid.sided, Reddo2dGridCfg, .map_read = map, .form_read = &form,
                       .column = cell % map->width, .row = cell / map->width, .side = side, .side_out = &own);
        if (!sided || (own.column < 0) || (own.row < 0) || (own.column >= (int)map->width) ||
            (own.row >= (int)map->height))
        {
            continue;
        }
        Reddo2dGridSide past;
        // the cell past the side is inside the map
        const int answered = EMBED_CALL(reddo2d_grid.sided, Reddo2dGridCfg, .map_read = map, .form_read = &form,
                                        .column = (unsigned int)own.column, .row = (unsigned int)own.row,
                                        .side = (side + 4u) % REDDO2D_GRID_SIDES, .side_out = &past);
        shared = shared && answered && (past.x0 == own.x1) && (past.y0 == own.y1) && (past.x1 == own.x0) &&
                 (past.y1 == own.y0) && (past.column == (int)(cell % map->width)) &&
                 (past.row == (int)(cell / map->width));
        *sides += 1u;
    }
    return shared;
}

static void walks_checked(void)
{
    for (unsigned int room = 0u; room < CHECK_ROOMS; room += 1u)
    {
        int whole = 1;
        int found = 1;
        int shared = 1;
        unsigned int sides = 0u;
        for (unsigned int at = 0u; at < 8u; at += 1u)
        {
            const Reddo2dMap map = map_with(&s_rooms[room].grid, s_sizes[at / 2u][0], s_sizes[at / 2u][1], at % 2u);
            whole = whole && lines_whole(&map);
            found = found && middles_found(&map);
            shared = shared && sides_shared(&map, &sides);
        }
        cli_check(whole, "the lines of a grid hold each cell one time, at the place of the cell");
        cli_check(found, "the middle of a cell finds the cell");
        cli_check(shared && (sides != 0u), "a side of a cell is a side of the cell past it, the other way round");
    }
}

// The cell 0, 0 of the isometric map has its box from 32, 0 to 64, 16, and cuts of 16 and 8. The product of the cuts
// is 128. A place 1 across and 1 down from the corner gives 1 * 8 + 1 * 16 = 24
static void corners_checked(void)
{
    const Reddo2dMap map = map_with(&s_rooms[1].grid, 4u, 3u, 0u);
    const Reddo2dGridForm form = form_of(&map);
    cli_check(found_none(&map, 33, 1) && found_none(&map, 62, 1), "a place in a cut corner is in no cell");
    cli_check(found_is(&map, REDDO2D_FIXED(40), REDDO2D_FIXED(4), 0u, 0u) &&
                  found_is(&map, REDDO2D_FIXED(40), REDDO2D_FIXED(12), 0u, 0u),
              "a place on a slanted edge is in the cell of the upper line");
    cli_check(found_none(&map, -1, 8) && found_none(&map, 48, -1) && found_none(&map, 200, 28) &&
                  found_none(&map, 48, 200),
              "a place outside the room is in no cell");
    // a box from the corner, 8 by 4 pixels: 8 * 8 + 4 * 16 = 128, the edge alone. One of 9 by 4 gives 136
    PhysicsBox box = {REDDO2D_FIXED(32), 0, REDDO2D_FIXED(40), REDDO2D_FIXED(4), 0u};
    cli_check(!EMBED_CALL(reddo2d_grid.touched, Reddo2dGridCfg, .form_read = &form, .x = REDDO2D_FIXED(32), .y = 0,
                          .box = &box),
              "a box that meets a slanted edge alone does not touch the cell");
    box.right = REDDO2D_FIXED(41);
    cli_check(EMBED_CALL(reddo2d_grid.touched, Reddo2dGridCfg, .form_read = &form, .x = REDDO2D_FIXED(32), .y = 0,
                         .box = &box),
              "a box that goes over a slanted edge touches the cell");
    // the same two boxes at the lower right corner
    box = (PhysicsBox){REDDO2D_FIXED(56), REDDO2D_FIXED(12), REDDO2D_FIXED(64), REDDO2D_FIXED(16), 0u};
    const int edge = EMBED_CALL(reddo2d_grid.touched, Reddo2dGridCfg, .form_read = &form, .x = REDDO2D_FIXED(32),
                                .y = 0, .box = &box);
    box.left = REDDO2D_FIXED(55);
    const int over = EMBED_CALL(reddo2d_grid.touched, Reddo2dGridCfg, .form_read = &form, .x = REDDO2D_FIXED(32),
                                .y = 0, .box = &box);
    cli_check(!edge && over, "each corner of a cell has its cut");
    const Reddo2dMap square = map_with(&s_rooms[0].grid, 4u, 3u, 0u);
    const Reddo2dGridForm whole = form_of(&square);
    box = (PhysicsBox){0, 0, 1, 1, 0u};
    cli_check(EMBED_CALL(reddo2d_grid.touched, Reddo2dGridCfg, .form_read = &whole, .x = 0, .y = 0, .box = &box) &&
                  !EMBED_CALL(reddo2d_grid.touched, Reddo2dGridCfg, .form_read = &whole, .x = 1, .y = 0, .box = &box) &&
                  found_is(&square, 0, 0, 0u, 0u) && found_is(&square, REDDO2D_FIXED(16), REDDO2D_FIXED(8), 1u, 1u),
              "a cell of an orthogonal map is its whole box, up to its right and bottom edges");
}

// whether the side `side` of the cell 0, 0 of `map` goes from x0, y0 to x1, y1 in pixels
static int side_is(const Reddo2dMap *map, unsigned int side, int x0, int y0, int x1, int y1)
{
    const Reddo2dGridForm form = form_of(map);
    Reddo2dGridSide own;
    return EMBED_CALL(reddo2d_grid.sided, Reddo2dGridCfg, .map_read = map, .form_read = &form, .column = 0u, .row = 0u,
                      .side = side, .side_out = &own) &&
           (own.x0 == REDDO2D_FIXED(x0)) && (own.y0 == REDDO2D_FIXED(y0)) && (own.x1 == REDDO2D_FIXED(x1)) &&
           (own.y1 == REDDO2D_FIXED(y1));
}

static void sides_checked(void)
{
    const Reddo2dMap square = map_with(&s_rooms[0].grid, 4u, 3u, 0u);
    cli_check(!side_is(&square, 0u, 0, 0, 0, 0) && side_is(&square, 1u, 0, 0, 0, 8) &&
                  side_is(&square, 3u, 0, 8, 16, 8) && side_is(&square, 5u, 16, 8, 16, 0) &&
                  side_is(&square, 7u, 16, 0, 0, 0),
              "an orthogonal cell has its left, its bottom, its right and its top, and no slanted side");
    const Reddo2dMap hexagon = map_with(&s_rooms[2].grid, 4u, 3u, 0u);
    cli_check(side_is(&hexagon, 0u, 8, 0, 0, 4) && side_is(&hexagon, 1u, 0, 4, 0, 12) &&
                  side_is(&hexagon, 2u, 0, 12, 8, 16) && !side_is(&hexagon, 3u, 8, 16, 8, 16) &&
                  side_is(&hexagon, 4u, 8, 16, 16, 12) && side_is(&hexagon, 5u, 16, 12, 16, 4) &&
                  side_is(&hexagon, 6u, 16, 4, 8, 0),
              "a hexagon with its point at the top has six sides");
    // a side of 24 is longer than the tile, and thus the cut across stays and the cut down is 0
    const CheckGrid longer = {REDDO2D_MAP_HEXAGONAL, 16u, 16u, 24u, 0u};
    const Reddo2dMap map = map_with(&longer, 4u, 3u, 0u);
    const Reddo2dGridForm form = form_of(&map);
    cli_check((form.cut_y == 0) && (form.line_pitch == REDDO2D_FIXED(20)) && (form.cell_height == REDDO2D_FIXED(16)) &&
                  found_is(&map, REDDO2D_FIXED(1), REDDO2D_FIXED(1), 0u, 0u) && found_none(&map, 1, 17),
              "a side longer than its tile takes no corner off, and the lines keep the way of Tiled");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    rooms_checked();
    walks_checked();
    corners_checked();
    sides_checked();
    return cli_on_check();
}
