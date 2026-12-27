// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_tiles.c: a box moved against a grid of solid tiles, across first and then down. A move looks at each line of
// tiles that the edge of the box enters, in the order that it enters them. The first line with a solid tile under the
// box stops the move at its edge.
//
// A box that lies on a solid tile before the move first goes off it, by the least move to open tiles inside the grid.
// Thus a move from inside a wall does not go through the wall. With clamped edges, the lines outside the grid take
// the tiles at its edges. Thus a wall at the edge of the grid goes on past it, and a box does not pass over it.
//
// A row lies in order in `solid`, and a column lies in order in `solid_down`. Thus memor.run finds a solid tile in
// each line that a move enters, a word at a time
#include "memoria_operor/memoria_operor.h"
#include "physics.h"

// the size of a move out of the solid tiles where there is no open place on that side
#define TILES_NO_WAY (1LL << 62)

// the line of tiles of the place `place`, for tiles of `size`, rounded down, and below 0 for a place before the grid
static embed_i64 tiles_index(embed_i64 place, embed_i64 size)
{
    return (place >= 0) ? (place / size) : -(((-place) + size - 1) / size);
}

// the side of a tile along an axis: its width where `across` is 1, else its height
static embed_i64 tiles_side(const PhysicsTiles *tiles, int across)
{
    return across ? tiles->width : tiles->height;
}

// The line `line` inside the lines from 0 to `last`
static embed_i64 tiles_clamped(embed_i64 line, embed_i64 last)
{
    return (line < 0) ? 0 : ((line > last) ? last : line);
}

// Whether a tile of the line `line` is solid, in the tiles of the line from `first` to `last`. A line is a column
// where `across` is 1, else a row. With open edges, a line outside the grid and the part of a line outside it are
// open. With clamped edges, each of them takes the tiles of the nearest line at the edge
static int tiles_line_solid(const PhysicsTiles *tiles, int across, embed_i64 line, embed_i64 first, embed_i64 last)
{
    const embed_i64 lines = across ? (embed_i64)tiles->columns : (embed_i64)tiles->rows;
    const embed_i64 length = across ? (embed_i64)tiles->rows : (embed_i64)tiles->columns;
    const unsigned char *const grid = across ? tiles->solid_down : tiles->solid;
    const int clamped = tiles->edges == PHYSICS_EDGES_CLAMPED;
    line = clamped ? tiles_clamped(line, lines - 1) : line;
    const embed_i64 from = clamped ? tiles_clamped(first, length - 1) : ((first < 0) ? 0 : first);
    const embed_i64 to = clamped ? tiles_clamped(last, length - 1) : ((last >= length) ? (length - 1) : last);
    if ((line < 0) || (line >= lines) || (from > to))
    {
        return 0;
    }
    // the tiles of a line fit the grid, and their count is far below the range of an embed_word
    const embed_word count = (embed_word)(to - from + 1);
    const embed_word open =
        EMBED_CALL(memor.run, MemoriaCfg, .src = &grid[(line * length) + from], .bytes = count, .val = 0u);
    return open < count;
}

// The move `move` of a box along one axis, across where `across` is 1, else down. `edges` holds the low edge of the
// box and its high edge, which it does not hold. `cover` holds the first and the last lines of tiles across the move
// that the box covers. The answer is the move up to the first solid line, and the bit of its side goes into `hit`
static embed_i32 tiles_axis(const PhysicsTiles *tiles, int across, const embed_i32 *edges, const embed_i64 *cover,
                            embed_i32 move, unsigned int *hit)
{
    const embed_i64 size = tiles_side(tiles, across);
    const embed_i64 lines = across ? (embed_i64)tiles->columns : (embed_i64)tiles->rows;
    // with clamped edges, the line -1 stands for each line before the grid, and the line `lines` for each line after
    // it. Each of those lines has the tiles of the line at its edge. Thus the walk looks at one of them
    const embed_i64 outside = (tiles->edges == PHYSICS_EDGES_CLAMPED) ? 1 : 0;
    if (move > 0)
    {
        const embed_i64 from = tiles_index((embed_i64)edges[1] - 1, size) + 1;
        const embed_i64 to = tiles_index((embed_i64)edges[1] + move - 1, size);
        for (embed_i64 line = (from < -outside) ? -outside : from; (line <= to) && (line < (lines + outside));
             line += 1)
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
        for (embed_i64 line = (from >= (lines + outside)) ? (lines - 1 + outside) : from;
             (line >= to) && (line >= -outside); line -= 1)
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

// Whether a solid tile lies in the lines from `first` to `last` of one axis, in the tiles of the lines `cover` of the
// other axis. The lines are columns where `across` is 1, else rows. A line outside the grid counts as solid where
// `outside` is 1.
// Else it has the tiles that the edges of the grid give it
static int tiles_lines_solid(const PhysicsTiles *tiles, int across, embed_i64 first, embed_i64 last,
                             const embed_i64 *cover, int outside)
{
    const embed_i64 lines = across ? (embed_i64)tiles->columns : (embed_i64)tiles->rows;
    const int clamped = tiles->edges == PHYSICS_EDGES_CLAMPED;
    int solid = outside && ((first < 0) || (last >= lines));
    const embed_i64 from = clamped ? tiles_clamped(first, lines - 1) : ((first < 0) ? 0 : first);
    const embed_i64 to = clamped ? tiles_clamped(last, lines - 1) : ((last >= lines) ? (lines - 1) : last);
    for (embed_i64 line = from; !solid && (line <= to); line += 1)
    {
        solid = tiles_line_solid(tiles, across, line, cover[0], cover[1]);
    }
    return solid;
}

// The least moves along one axis that take the box with the edges `edges` off each solid tile in the lines `cover` of
// the other axis. The axis is across where `across` is 1, else down. Each move puts an edge of the box on the edge of a
// line. A line outside the grid counts as solid, so that the box stays inside the grid. `ways` takes the size of the
// move toward the low side, then toward the high side, or TILES_NO_WAY where that side has no open place
static void tiles_ways_out(const PhysicsTiles *tiles, int across, const embed_i32 *edges, const embed_i64 *cover,
                           embed_i64 *ways)
{
    const embed_i64 size = tiles_side(tiles, across);
    const embed_i64 lines = across ? (embed_i64)tiles->columns : (embed_i64)tiles->rows;
    ways[0] = TILES_NO_WAY;
    ways[1] = TILES_NO_WAY;
    for (embed_i64 line = tiles_index((embed_i64)edges[1] - 1, size); (ways[0] == TILES_NO_WAY) && (line >= 0);
         line -= 1)
    {
        const embed_i64 move = (embed_i64)edges[1] - (line * size);
        const embed_i64 first = tiles_index((embed_i64)edges[0] - move, size);
        // a line past the low edge of the grid is solid, and so is each line after it
        line = (first < 0) ? -1 : line;
        ways[0] = ((first >= 0) && !tiles_lines_solid(tiles, across, first, line - 1, cover, 1)) ? move : TILES_NO_WAY;
    }
    for (embed_i64 line = tiles_index(edges[0], size) + 1; (ways[1] == TILES_NO_WAY) && (line < lines); line += 1)
    {
        const embed_i64 move = (line * size) - (embed_i64)edges[0];
        const embed_i64 last = tiles_index((embed_i64)edges[1] - 1 + move, size);
        // a line past the high edge of the grid is solid, and so is each line after it
        line = (last >= lines) ? lines : line;
        ways[1] = ((last < lines) && !tiles_lines_solid(tiles, across, line, last, cover, 1)) ? move : TILES_NO_WAY;
    }
}

// The places of the box with the edges `down_edges` down, at the move `move` down, as the first row and the last row
// in `rows`. The answer is 1 where both rows are inside the grid
static int tiles_rows_at(const PhysicsTiles *tiles, const embed_i32 *down_edges, embed_i64 move, embed_i64 *rows)
{
    rows[0] = tiles_index((embed_i64)down_edges[0] + move, tiles->height);
    rows[1] = tiles_index((embed_i64)down_edges[1] - 1 + move, tiles->height);
    return (rows[0] >= 0) && (rows[1] < (embed_i64)tiles->rows);
}

// The least move of the box with the edges `across_edges` across that puts it on open tiles inside the grid, at the
// move `move` down. `best` holds the least move so far, its size across and down first, then the move across and the
// move down. A move of the same size as the least does not take its place
static void tiles_free_at(const PhysicsTiles *tiles, const embed_i32 *across_edges, const embed_i32 *down_edges,
                          embed_i64 move, embed_i64 *best)
{
    embed_i64 rows[2];
    const embed_i64 size_down = (move < 0) ? -move : move;
    if (!tiles_rows_at(tiles, down_edges, move, rows))
    {
        return;
    }
    const embed_i64 columns[2] = {tiles_index(across_edges[0], tiles->width),
                                  tiles_index((embed_i64)across_edges[1] - 1, tiles->width)};
    embed_i64 ways[2];
    tiles_ways_out(tiles, 1, across_edges, rows, ways);
    // the moves across in order: none, left, right
    const int open = !tiles_lines_solid(tiles, 1, columns[0], columns[1], rows, 1);
    const embed_i64 sizes[3] = {open ? 0 : TILES_NO_WAY, ways[0], ways[1]};
    const embed_i64 moves[3] = {0, -ways[0], ways[1]};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        const int shorter = (sizes[at] != TILES_NO_WAY) && ((size_down + sizes[at]) < best[0]);
        best[0] = shorter ? (size_down + sizes[at]) : best[0];
        best[1] = shorter ? moves[at] : best[1];
        best[2] = shorter ? move : best[2];
    }
}

// `value` kept inside the places of 32 bits
static embed_i32 tiles_kept(embed_i64 value)
{
    const embed_i64 raised = (value < -2147483647LL) ? -2147483647LL : value;
    // the value lies inside 32 bits
    return (embed_i32)((raised > 2147483647LL) ? 2147483647LL : raised);
}

// The box `box` moved by `across` and `down`, and the move added to `went`. An edge past the places stays at their end
static void tiles_box_moved(PhysicsBox *box, embed_i64 across, embed_i64 down, embed_i64 *went)
{
    box->left = tiles_kept(box->left + across);
    box->right = tiles_kept(box->right + across);
    box->top = tiles_kept(box->top + down);
    box->bottom = tiles_kept(box->bottom + down);
    went[0] += across;
    went[1] += down;
}

// The box `box` taken off the solid tiles that it lies on, by the least move that puts it on open tiles inside the
// grid. The move goes down by none, or by the lines up, or by the lines down, each with the least move across at that
// place. Thus a box where a wall meets a floor goes up and across. Of two moves of one size, the first in the order
// up, none, down goes, and then none, left, right. A box on no solid tile, or with no open place, stays. The answer
// holds the PHYSICS_HIT_* bit of each side that the solid tiles were on, and `went` takes the move
static unsigned int tiles_freed(const PhysicsTiles *tiles, PhysicsBox *box, embed_i64 *went)
{
    const embed_i64 size = tiles->height;
    const embed_i64 rows[2] = {tiles_index(box->top, size), tiles_index((embed_i64)box->bottom - 1, size)};
    const embed_i64 columns[2] = {tiles_index(box->left, tiles->width),
                                  tiles_index((embed_i64)box->right - 1, tiles->width)};
    if (!tiles_lines_solid(tiles, 1, columns[0], columns[1], rows, 0))
    {
        return 0u;
    }
    const embed_i32 across_edges[2] = {box->left, box->right};
    const embed_i32 down_edges[2] = {box->top, box->bottom};
    // the size of the least move, then its move across and its move down
    embed_i64 best[3] = {TILES_NO_WAY, 0, 0};
    // each move up puts the bottom edge on the top edge of a row, until the size of the move down passes the least
    for (embed_i64 line = rows[1]; (line >= 0) && (((embed_i64)box->bottom - (line * size)) < best[0]); line -= 1)
    {
        tiles_free_at(tiles, across_edges, down_edges, (line * size) - (embed_i64)box->bottom, best);
    }
    tiles_free_at(tiles, across_edges, down_edges, 0, best);
    // each move down puts the top edge on the top edge of a row, until the size of the move down passes the least
    for (embed_i64 line = rows[0] + 1; (line < (embed_i64)tiles->rows) && (((line * size) - box->top) < best[0]);
         line += 1)
    {
        tiles_free_at(tiles, across_edges, down_edges, (line * size) - (embed_i64)box->top, best);
    }
    if (best[0] == TILES_NO_WAY)
    {
        return 0u;
    }
    tiles_box_moved(box, best[1], best[2], went);
    return ((best[1] < 0) ? PHYSICS_HIT_RIGHT : 0u) | ((best[1] > 0) ? PHYSICS_HIT_LEFT : 0u) |
           ((best[2] < 0) ? PHYSICS_HIT_BOTTOM : 0u) | ((best[2] > 0) ? PHYSICS_HIT_TOP : 0u);
}

unsigned int physics_tiles_moved(const PhysicsCfg *args)
{
    const PhysicsTiles *const tiles = args->tiles;
    PhysicsBox *const box = args->box;
    embed_i64 went[2] = {0, 0};
    unsigned int hit = tiles_freed(tiles, box, went);
    const embed_i32 across_edges[2] = {box->left, box->right};
    const embed_i64 rows[2] = {tiles_index(box->top, tiles->height),
                               tiles_index((embed_i64)box->bottom - 1, tiles->height)};
    tiles_box_moved(box, tiles_axis(tiles, 1, across_edges, rows, args->dx, &hit), 0, went);
    const embed_i32 down_edges[2] = {box->top, box->bottom};
    const embed_i64 columns[2] = {tiles_index(box->left, tiles->width),
                                  tiles_index((embed_i64)box->right - 1, tiles->width)};
    tiles_box_moved(box, 0, tiles_axis(tiles, 0, down_edges, columns, args->dy, &hit), went);
    for (unsigned int axis = 0u; (axis < 2u) && (args->went_out != EMBED_NULL); axis += 1u)
    {
        args->went_out[axis] = tiles_kept(went[axis]);
    }
    return hit;
}
