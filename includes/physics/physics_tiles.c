// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_tiles.c: a box moved against a grid of solid tiles, across first and then down. A move looks at each line of
// tiles that the edge of the box enters, in the order that it enters them. The first line with a solid tile under the
// box stops the move at its edge.
//
// A row of the grid lies in order in memory, and memor.run finds a solid tile in it. A column lies across the rows, and
// the move looks at each of its tiles in turn
#include "memoria_operor/memoria_operor.h"
#include "physics.h"

// the line of tiles of the place `place`, for tiles of `size`, rounded down, and below 0 for a place before the grid
static embed_i64 tiles_index(embed_i64 place, embed_i64 size)
{
    return (place >= 0) ? (place / size) : -(((-place) + size - 1) / size);
}

// whether a tile of the column `column` is solid, in the rows from `first` to `last`
static int tiles_column_solid(const PhysicsTiles *tiles, embed_i64 column, embed_i64 first, embed_i64 last)
{
    const embed_i64 top = (first < 0) ? 0 : first;
    const embed_i64 bottom = (last >= (embed_i64)tiles->rows) ? ((embed_i64)tiles->rows - 1) : last;
    if ((column < 0) || (column >= (embed_i64)tiles->columns))
    {
        return 0;
    }
    // each tile of a column is a step of the move, and the tiles of a column lie a row apart
    for (embed_i64 row = top; row <= bottom; row += 1)
    {
        if (tiles->solid[(row * (embed_i64)tiles->columns) + column] != 0u)
        {
            return 1;
        }
    }
    return 0;
}

// whether a tile of the row `row` is solid, in the columns from `first` to `last`
static int tiles_row_solid(const PhysicsTiles *tiles, embed_i64 row, embed_i64 first, embed_i64 last)
{
    const embed_i64 left = (first < 0) ? 0 : first;
    const embed_i64 right = (last >= (embed_i64)tiles->columns) ? ((embed_i64)tiles->columns - 1) : last;
    if ((row < 0) || (row >= (embed_i64)tiles->rows) || (left > right))
    {
        return 0;
    }
    // the columns of a row fit the grid, and their count is far below the range of a size_t
    const size_t count = (size_t)(right - left + 1);
    const size_t open =
        EMBED_CALL(memor.run, MemoriaCfg, .src = &tiles->solid[(row * (embed_i64)tiles->columns) + left],
                   .bytes = count, .val = 0u);
    return open < count;
}

// whether a tile of the line `line` is solid, in the lines across it from `first` to `last`
static int tiles_line_solid(const PhysicsTiles *tiles, int across, embed_i64 line, embed_i64 first, embed_i64 last)
{
    return across ? tiles_column_solid(tiles, line, first, last) : tiles_row_solid(tiles, line, first, last);
}

// The move `move` of a box along one axis, across where `across` is 1, else down. `edges` holds the low edge of the
// box and its high edge, which it does not hold. `cover` holds the first and the last lines of tiles across the move
// that the box covers. The answer is the move up to the first solid line, and the bit of its side goes into `hit`
static embed_i32 tiles_axis(const PhysicsTiles *tiles, int across, const embed_i32 *edges, const embed_i64 *cover,
                            embed_i32 move, unsigned int *hit)
{
    const embed_i64 size = tiles->size;
    const embed_i64 lines = across ? (embed_i64)tiles->columns : (embed_i64)tiles->rows;
    if (move > 0)
    {
        const embed_i64 from = tiles_index((embed_i64)edges[1] - 1, size) + 1;
        const embed_i64 to = tiles_index((embed_i64)edges[1] + move - 1, size);
        for (embed_i64 line = (from < 0) ? 0 : from; (line <= to) && (line < lines); line += 1)
        {
            if (tiles_line_solid(tiles, across, line, cover[0], cover[1]))
            {
                *hit |= across ? PHYSICS_HIT_RIGHT : PHYSICS_HIT_BOTTOM;
                // the edge of a tile of the grid lies inside the range of the place before the move
                return (embed_i32)((line * size) - edges[1]);
            }
        }
    }
    if (move < 0)
    {
        const embed_i64 from = tiles_index(edges[0], size) - 1;
        const embed_i64 to = tiles_index((embed_i64)edges[0] + move, size);
        for (embed_i64 line = (from >= lines) ? (lines - 1) : from; (line >= to) && (line >= 0); line -= 1)
        {
            if (tiles_line_solid(tiles, across, line, cover[0], cover[1]))
            {
                *hit |= across ? PHYSICS_HIT_LEFT : PHYSICS_HIT_TOP;
                // the edge of a tile of the grid lies inside the range of the place before the move
                return (embed_i32)(((line + 1) * size) - edges[0]);
            }
        }
    }
    return move;
}

unsigned int physics_tiles_moved(const PhysicsCfg *args)
{
    const PhysicsTiles *const tiles = args->tiles;
    PhysicsBox *const box = args->box;
    unsigned int hit = 0u;
    const embed_i32 across_edges[2] = {box->left, box->right};
    const embed_i64 rows[2] = {tiles_index(box->top, tiles->size),
                               tiles_index((embed_i64)box->bottom - 1, tiles->size)};
    const embed_i32 dx = tiles_axis(tiles, 1, across_edges, rows, args->dx, &hit);
    box->left += dx;
    box->right += dx;
    const embed_i32 down_edges[2] = {box->top, box->bottom};
    const embed_i64 columns[2] = {tiles_index(box->left, tiles->size),
                                  tiles_index((embed_i64)box->right - 1, tiles->size)};
    const embed_i32 dy = tiles_axis(tiles, 0, down_edges, columns, args->dy, &hit);
    box->top += dy;
    box->bottom += dy;
    return hit;
}
