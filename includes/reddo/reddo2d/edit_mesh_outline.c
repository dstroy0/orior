// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_mesh_outline.c: the outline of the pixels of an image, for Trace (edit_mesh_trace.c). A cell is full where a
// pixel in it has an alpha at the threshold or above it. The padding makes the full cells grow on each side.
//
// A hull is one polygon, and an image can have many islands. A walk from the first full cell finds the shortest way to
// each island, and the cells of that way become full. The outline then goes round the full cells once, with the full
// cells at its right.
//
// A cell is one pixel. An image with many corners takes larger cells, until its corners are inside the bound. A larger
// cell is full where one of its pixels is full, and so the outline never cuts off a pixel
#include "edit_mesh_internal.h"

#include "memoria_operor/memoria_operor.h"

// the most cells of an outline
#define OUTLINE_CELLS (1024u * 1024u)
// the bits of a cell while the padding grows: a full cell, its run across, and its run down
#define OUTLINE_FULL 1u
#define OUTLINE_ACROSS 2u
#define OUTLINE_DOWN 4u
// the four directions of a walk, and the mark of its first cell. A cell with 0 has no walk
#define OUTLINE_WAYS 4u
#define OUTLINE_FIRST 5u

// The cells of an image. First come their counts across and down, and the pixels of a cell on a side. Then come the
// full cells and the way back of the walk from each cell. Last comes the list of the cells that the walk goes on from
typedef struct
{
    unsigned int width;
    unsigned int height;
    unsigned int side;
    unsigned char *full;
    unsigned char *back;
    unsigned int *list;
} Outline;

// the cells across and down for cells of `side` pixels
static void outline_sized(Outline *outline, const Raster *image, unsigned int side)
{
    outline->side = side;
    outline->width = ((image->width - 1u) / side) + 1u;
    outline->height = ((image->height - 1u) / side) + 1u;
}

// The full cells of the image `image`, whose alpha is `alpha` or above
static void outline_filled(const Outline *outline, const Raster *image, unsigned int alpha)
{
    // a threshold of 0 takes each pixel with cover
    const unsigned int least = (alpha == 0u) ? 1u : alpha;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = outline->full, .val = 0,
               .bytes = (embed_word)outline->width * outline->height);
    for (unsigned int y = 0u; y < image->height; y += 1u)
    {
        const Color *const row = image->pixels + ((embed_word)y * image->width);
        unsigned char *const cells = outline->full + ((embed_word)(y / outline->side) * outline->width);
        for (unsigned int x = 0u; x < image->width; x += 1u)
        {
            // the test is 0 or 1, and it fits a byte
            cells[x / outline->side] |= (unsigned char)((row[x] >> 24) >= least);
        }
    }
}

// The bit after `bit` put on each cell that is `reach` cells or less from a cell with `bit`, in one line of `count`
// cells. The cells of the line are `stride` apart from `line`
static void outline_line_grown(unsigned char *line, unsigned int count, embed_word stride, unsigned int reach,
                               unsigned int bit)
{
    unsigned int before = reach + 1u;
    unsigned int after = reach + 1u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        unsigned char *const one = &line[(embed_word)at * stride];
        unsigned char *const other = &line[(embed_word)(count - at - 1u) * stride];
        before = ((*one & bit) != 0u) ? 0u : (before + (unsigned int)(before <= reach));
        // the bits of a cell are below 8, and they fit a byte
        *one |= (unsigned char)((before <= reach) ? (bit << 1u) : 0u);
        after = ((*other & bit) != 0u) ? 0u : (after + (unsigned int)(after <= reach));
        *other |= (unsigned char)((after <= reach) ? (bit << 1u) : 0u);
    }
}

// the full cells of the outline grown by `padding` pixels on each side
static void outline_grown(const Outline *outline, unsigned int padding)
{
    const unsigned int reach = (padding / outline->side) + (unsigned int)((padding % outline->side) != 0u);
    if (reach == 0u)
    {
        return;
    }
    for (unsigned int y = 0u; y < outline->height; y += 1u)
    {
        outline_line_grown(outline->full + ((embed_word)y * outline->width), outline->width, 1u, reach, OUTLINE_FULL);
    }
    for (unsigned int x = 0u; x < outline->width; x += 1u)
    {
        outline_line_grown(outline->full + x, outline->height, outline->width, reach, OUTLINE_ACROSS);
    }
    const unsigned int cells = outline->width * outline->height;
    for (unsigned int at = 0u; at < cells; at += 1u)
    {
        outline->full[at] = (unsigned char)((outline->full[at] & OUTLINE_DOWN) != 0u);
    }
}

// The cell beside the cell `at` in the direction `way`: right, down, left and up. REDDO2D_NONE past a side
static unsigned int outline_beside(const Outline *outline, unsigned int at, unsigned int way)
{
    const unsigned int x = at % outline->width;
    const unsigned int y = at / outline->width;
    const int inside[OUTLINE_WAYS] = {(x + 1u) < outline->width, (y + 1u) < outline->height, x > 0u, y > 0u};
    const unsigned int beside[OUTLINE_WAYS] = {at + 1u, at + outline->width, at - 1u, at - outline->width};
    return inside[way] ? beside[way] : REDDO2D_NONE;
}

// The way back to the first full cell `first` from each cell, with the least empty cells on it. A full cell goes on the
// list of the step, and an empty cell goes on the list of the next step. The two lists grow from the two ends of one
// array. A cell goes on a list once, and thus the lists never meet
static void outline_walked(const Outline *outline, unsigned int first)
{
    const unsigned int cells = outline->width * outline->height;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = outline->back, .val = 0, .bytes = cells);
    unsigned int counts[2] = {1u, 0u};
    unsigned int step = 0u;
    outline->list[0] = first;
    outline->back[first] = OUTLINE_FIRST;
    while ((counts[0] + counts[1]) != 0u)
    {
        step ^= (unsigned int)(counts[step] == 0u);
        counts[step] -= 1u;
        const unsigned int at = outline->list[(step == 0u) ? counts[0] : (cells - counts[1] - 1u)];
        for (unsigned int way = 0u; way < OUTLINE_WAYS; way += 1u)
        {
            const unsigned int beside = outline_beside(outline, at, way);
            if ((beside == REDDO2D_NONE) || (outline->back[beside] != 0u))
            {
                continue;
            }
            // the way back is the opposite direction, from 1 to 4
            outline->back[beside] = (unsigned char)(((way + 2u) % OUTLINE_WAYS) + 1u);
            const unsigned int list = (outline->full[beside] != 0u) ? step : (1u - step);
            outline->list[(list == 0u) ? counts[0] : (cells - counts[1] - 1u)] = beside;
            counts[list] += 1u;
        }
    }
}

// the way back from each island to the first full cell made full
static void outline_joined(const Outline *outline, unsigned int first)
{
    outline_walked(outline, first);
    const unsigned int cells = outline->width * outline->height;
    for (unsigned int cell = first; cell < cells; cell += 1u)
    {
        unsigned int at = cell;
        while ((outline->full[cell] != 0u) && (outline->back[at] != OUTLINE_FIRST))
        {
            at = outline_beside(outline, at, outline->back[at] - 1u);
            if (outline->full[at] != 0u)
            {
                break;
            }
            outline->full[at] = OUTLINE_FULL;
        }
    }
}

// Two full cells that touch at a corner alone take a full cell beside them. An outline then goes through no corner
// twice. A new full cell can touch another at a corner, and the pass goes again until none does
static void outline_corners_filled(const Outline *outline)
{
    int filled = 1;
    while (filled)
    {
        filled = 0;
        for (unsigned int y = 1u; y < outline->height; y += 1u)
        {
            unsigned char *const above = outline->full + ((embed_word)(y - 1u) * outline->width);
            const unsigned char *const below = above + outline->width;
            for (unsigned int x = 1u; x < outline->width; x += 1u)
            {
                const int falls = (above[x - 1u] & below[x] & (above[x] ^ 1u) & (below[x - 1u] ^ 1u)) != 0u;
                const int rises = (above[x] & below[x - 1u] & (above[x - 1u] ^ 1u) & (below[x] ^ 1u)) != 0u;
                above[x] |= (unsigned char)falls;
                above[x - 1u] |= (unsigned char)rises;
                filled = filled || falls || rises;
            }
        }
    }
}

// 1 where the cell at the right of the direction `way`, ahead of the corner `x`, `y`, is full. The cell at the left is
// the cell at the right of the direction before
static int outline_ahead(const Outline *outline, unsigned int x, unsigned int y, unsigned int way)
{
    // a corner at a side of the image gives a cell past it, which wraps to a large number and is not inside
    const unsigned int across = x - (unsigned int)((way == 1u) || (way == 2u));
    const unsigned int down = y - (unsigned int)((way == 2u) || (way == 3u));
    return (across < outline->width) && (down < outline->height) &&
           (outline->full[((embed_word)down * outline->width) + across] != 0u);
}

// The corners of the outline from the first full cell `first` into `places`, x and y of each in cells. The answer is
// their count, or 0 where they pass `room`
static unsigned int outline_followed(const Outline *outline, unsigned int first, unsigned int *places,
                                     unsigned int room)
{
    const unsigned int start[2] = {first % outline->width, first / outline->width};
    unsigned int x = start[0];
    unsigned int y = start[1];
    unsigned int way = 0u;
    unsigned int count = 0u;
    do
    {
        const int right = outline_ahead(outline, x, y, way);
        const int left = outline_ahead(outline, x, y, (way + 3u) % OUTLINE_WAYS);
        // the first cell has no full cell above it, and so the first corner is a turn
        const int turns = !right || left || (count == 0u);
        if (turns)
        {
            if (count == room)
            {
                return 0u;
            }
            places[2u * count] = x;
            places[(2u * count) + 1u] = y;
            way = (count == 0u) ? 0u : ((way + (right ? 3u : 1u)) % OUTLINE_WAYS);
            count += 1u;
        }
        x = x + (unsigned int)(way == 0u) - (unsigned int)(way == 2u);
        y = y + (unsigned int)(way == 1u) - (unsigned int)(way == 3u);
    } while ((x != start[0]) || (y != start[1]));
    return count;
}

unsigned int edit_mesh_outlined(const Reddo2dEditCfg *args, unsigned int *places, unsigned int room,
                                unsigned int *side_out)
{
    const Raster *const image = args->image_read;
    if ((image->pixels == EMBED_NULL) || (image->width == 0u) || (image->height == 0u))
    {
        return 0u;
    }
    unsigned int side = 1u;
    Outline outline;
    outline_sized(&outline, image, side);
    while (((unsigned long long)outline.width * outline.height) > OUTLINE_CELLS)
    {
        side *= 2u;
        outline_sized(&outline, image, side);
    }
    // the list comes first, as its numbers take the alignment of the cell
    const embed_word cells = (embed_word)outline.width * outline.height;
    unsigned char *const cell = (unsigned char *)g_platform_guard->temporary_buf_alloc(
        (unsigned long long)cells * (EMBED_SIZEOF(unsigned int) + 2u), args->owner);
    if (cell == EMBED_NULL)
    {
        return 0u;
    }
    outline.list = (unsigned int *)(void *)cell;
    outline.full = cell + (cells * EMBED_SIZEOF(unsigned int));
    outline.back = outline.full + cells;
    unsigned int count = 0u;
    int held = 1;
    while (held && (count == 0u))
    {
        outline_sized(&outline, image, side);
        outline_filled(&outline, image, args->trace_read->alpha);
        outline_grown(&outline, args->trace_read->padding);
        const unsigned char *const first = EMBED_CALL(memor.chr, MemoriaCfg, .src = outline.full, .val = OUTLINE_FULL,
                                                      .bytes = (embed_word)outline.width * outline.height);
        held = first != EMBED_NULL;
        if (held)
        {
            // the place of a cell is below OUTLINE_CELLS
            const unsigned int start = (unsigned int)(first - outline.full);
            outline_joined(&outline, start);
            outline_corners_filled(&outline);
            // the join and the corners can fill a cell before the first one
            const unsigned char *const again =
                EMBED_CALL(memor.chr, MemoriaCfg, .src = outline.full, .val = OUTLINE_FULL, .bytes = start + 1u);
            count = outline_followed(&outline, (unsigned int)(again - outline.full), places, room);
        }
        *side_out = side;
        // one cell has four corners, and so the loop ends for a room of four corners or more
        side *= 2u;
    }
    g_platform_guard->buf_release(cell, args->owner);
    return count;
}
