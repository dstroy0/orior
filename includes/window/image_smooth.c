// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// image_smooth.c: an image drawn into its place with Smoothing (image.h). A row of the source goes across to the width
// of the place once. Each line of the place then mixes the finished rows, two for a linear mix and four for a cubic.
//
// A smaller place can take the mean of the pixels that each of its pixels covers
#include "image.h"

#include "../base/arith/arith.h"
#include "../graphics/compositor/compositor.h"
#include "../graphics/raster/raster_smooth.h"
#include "../platform/platform_pool.h"

#include "memoria_operor/memoria_operor.h"

// the rows of a mix, and the channels of a pixel
#define SMOOTH_TAPS 4u
#define SMOOTH_CHANNELS 4u
#define SMOOTH_NO_ROW (-1)

// A place along a side of the source: the pixel there, the first pixel of the mix, and the share of each of its four.
// The first pixel can be before the edge of the source
typedef struct
{
    int near;
    int first;
    float shares[SMOOTH_TAPS];
} SmoothPlace;

// what a draw holds: its place on show, the columns of the place, and the finished rows of the source. `row` is the row
// of the source in each of the four
typedef struct
{
    const WindowImageCfg *args;
    Rect shown;
    Color *source;
    SmoothPlace *columns;
    float *plain[SMOOTH_TAPS];
    float *smooth[SMOOTH_TAPS];
    int row[SMOOTH_TAPS];
    float *sums;
    Color *line;
} SmoothDraw;

// the pixel `at` of a side of `size` pixels, where a place past an edge takes the pixel at that edge
EMBED_INLINE unsigned int smooth_kept(int at, unsigned int size)
{
    // the side of an image fits an int, and the bound leaves 0 or more
    return (unsigned int)raster_smooth_kept(at, size);
}

// the place `inside` of a side of `most` pixels that shows a source of `size` pixels
static SmoothPlace smooth_place(int inside, int most, unsigned int size, int cubic)
{
    // a side is a few thousand pixels, far inside a float
    const float across = (((float)inside + 0.5f) * (float)size) / (float)most;
    const float left = across - 0.5f;
    const int whole = raster_smooth_floor(left);
    const float part = left - (float)whole;
    SmoothPlace place = {.near = raster_smooth_floor(across), .first = whole - 1, .shares = {0.0f, 1.0f - part, part}};
    if (cubic)
    {
        raster_smooth_cubic(part, place.shares);
    }
    return place;
}

// the four channels of `color` times `share`, added to `sums`
EMBED_INLINE void smooth_added(Color color, float share, float *sums)
{
    sums[0] += (float)BLUE_OF(color) * share;
    sums[1] += (float)GREEN_OF(color) * share;
    sums[2] += (float)RED_OF(color) * share;
    sums[3] += (float)ALPHA_OF(color) * share;
}

// The pixel of the four channels at `sums`. A cubic can pass the ends of a byte. A channel stays at its alpha at most,
// as each pixel that carries its alpha
EMBED_INLINE Color smooth_pixel(const float *sums)
{
    const float alpha = arith_clamp_f32(sums[3], 0.0f, 255.0f);
    // each kept value and its half are inside a byte
    const Color blue = (Color)(arith_clamp_f32(sums[0], 0.0f, alpha) + 0.5f);
    const Color green = (Color)(arith_clamp_f32(sums[1], 0.0f, alpha) + 0.5f);
    const Color red = (Color)(arith_clamp_f32(sums[2], 0.0f, alpha) + 0.5f);
    return ((Color)(alpha + 0.5f) << 24u) | (red << 16u) | (green << 8u) | blue;
}

// the row `row` of the source read into the cell of the draw. 1, or 0 where the page has no such row
static int smooth_read(const SmoothDraw *draw, unsigned int row)
{
    const WindowImage source = draw->args->source;
    return draw->args->row(&(WindowImageRowCfg){
        .page = source.page, .x = source.x, .y = source.y + row, .width = source.width, .out = draw->source});
}

// The row `row` of the source finished across the place, in the cell of its four. 1, or 0 where it does not read
static int smooth_finished(SmoothDraw *draw, int row)
{
    // rows side by side take cells of their own, as four of them follow each other
    const unsigned int at = (unsigned int)row & (SMOOTH_TAPS - 1u);
    if (draw->row[at] == row)
    {
        return 1;
    }
    if (!smooth_read(draw, (unsigned int)row))
    {
        return 0;
    }
    draw->row[at] = row;
    const unsigned int size = draw->args->source.width;
    // the width on show is above 0
    const unsigned int across = (unsigned int)draw->shown.width;
    memor.set(&(MemoriaCfg){
        .dst = draw->plain[at], .val = 0, .bytes = 2u * (embed_word)across * SMOOTH_CHANNELS * EMBED_SIZEOF(float)});
    for (unsigned int column = 0u; column < across; column += 1u)
    {
        const SmoothPlace *const place = &draw->columns[column];
        smooth_added(draw->source[smooth_kept(place->near, size)], 1.0f, &draw->plain[at][column * SMOOTH_CHANNELS]);
        for (unsigned int tap = 0u; tap < SMOOTH_TAPS; tap += 1u)
        {
            // a tap is below 4
            smooth_added(draw->source[smooth_kept(place->first + (int)tap, size)], place->shares[tap],
                         &draw->smooth[at][column * SMOOTH_CHANNELS]);
        }
    }
    return 1;
}

// the finished row at `from` times `share`, added to the sums of the line
static void smooth_mixed(const SmoothDraw *draw, const float *from, float share)
{
    float *const sums = draw->sums;
    const unsigned int count = (unsigned int)draw->shown.width * SMOOTH_CHANNELS;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        sums[at] += from[at] * share;
    }
}

// The line `inside` of the place, mixed from the rows of the source. `mixed` is the share of the mix, and the nearest
// pixel has the rest. 1, or 0 where a row does not read
static int smooth_line(SmoothDraw *draw, int inside, float mixed, int cubic)
{
    const unsigned int size = draw->args->source.height;
    const unsigned int across = (unsigned int)draw->shown.width;
    const SmoothPlace place = smooth_place(inside, draw->args->place.height, size, cubic);
    memor.set(&(MemoriaCfg){
        .dst = draw->sums, .val = 0, .bytes = (embed_word)across * SMOOTH_CHANNELS * EMBED_SIZEOF(float)});
    // a kept row fits an int
    const int near = (int)smooth_kept(place.near, size);
    if (!smooth_finished(draw, near))
    {
        return 0;
    }
    smooth_mixed(draw, draw->plain[(unsigned int)near & (SMOOTH_TAPS - 1u)], 1.0f - mixed);
    for (unsigned int tap = 0u; tap < SMOOTH_TAPS; tap += 1u)
    {
        const int row = (int)smooth_kept(place.first + (int)tap, size);
        if (place.shares[tap] == 0.0f)
        {
            continue;
        }
        if (!smooth_finished(draw, row))
        {
            return 0;
        }
        smooth_mixed(draw, draw->smooth[(unsigned int)row & (SMOOTH_TAPS - 1u)], mixed * place.shares[tap]);
    }

    const float *const plain = draw->plain[(unsigned int)near & (SMOOTH_TAPS - 1u)];
    for (unsigned int column = 0u; column < across; column += 1u)
    {
        const float *const own = &plain[column * SMOOTH_CHANNELS];
        const int keeps = draw->args->keeps_edges && (own[3] < 255.0f);
        draw->line[column] = smooth_pixel(keeps ? own : &draw->sums[column * SMOOTH_CHANNELS]);
    }
    return 1;
}

// the first pixel of a side of `size` that the pixel `inside` of a place of `most` pixels covers
EMBED_INLINE unsigned int smooth_covered(int inside, int most, unsigned int size)
{
    // a place inside the image maps to a pixel of its source, `size` at most
    return (unsigned int)(((long long)inside * (long long)size) / most);
}

// The line `inside` of a smaller place: each pixel is the mean of the pixels that it covers, one at least. 1, or 0
// where a row does not read
static int smooth_mean(const SmoothDraw *draw, int inside)
{
    const WindowImageCfg *const args = draw->args;
    const unsigned int across = (unsigned int)draw->shown.width;
    const int left = draw->shown.x - args->place.x;
    const unsigned int from = smooth_covered(inside, args->place.height, args->source.height);
    const unsigned int next = smooth_covered(inside + 1, args->place.height, args->source.height);
    const unsigned int end = (next > from) ? next : (from + 1u);
    memor.set(&(MemoriaCfg){
        .dst = draw->sums, .val = 0, .bytes = (embed_word)across * SMOOTH_CHANNELS * EMBED_SIZEOF(float)});
    for (unsigned int row = from; row < end; row += 1u)
    {
        if (!smooth_read(draw, row))
        {
            return 0;
        }
        for (unsigned int column = 0u; column < across; column += 1u)
        {
            const unsigned int first = smooth_covered(left + (int)column, args->place.width, args->source.width);
            const unsigned int past = smooth_covered(left + (int)column + 1, args->place.width, args->source.width);
            const unsigned int last = (past > first) ? past : (first + 1u);
            // the pixels under one pixel are a few thousand at most
            const float share = 1.0f / (float)((last - first) * (end - from));
            for (unsigned int at = first; at < last; at += 1u)
            {
                smooth_added(draw->source[at], share, &draw->sums[column * SMOOTH_CHANNELS]);
            }
        }
    }
    for (unsigned int column = 0u; column < across; column += 1u)
    {
        draw->line[column] = smooth_pixel(&draw->sums[column * SMOOTH_CHANNELS]);
    }
    return 1;
}

void window_image_smoothed(const WindowImageCfg *args, Rect shown)
{
    // the shown rectangle is inside the raster, and its sides are above 0
    const embed_word across = (embed_word)shown.width;
    const embed_word floats = across * SMOOTH_CHANNELS;
    const embed_word bytes = ((embed_word)args->source.width * EMBED_SIZEOF(Color)) + (across * EMBED_SIZEOF(Color)) +
                             (across * EMBED_SIZEOF(SmoothPlace)) +
                             (((2u * SMOOTH_TAPS) + 1u) * floats * EMBED_SIZEOF(float));
    float *const cell = g_platform_guard->temporary_buf_alloc(bytes, g_raster_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    // each part has members of four bytes, and thus each starts at a place that suits it
    SmoothDraw draw = {.args = args, .shown = shown, .sums = cell};
    for (unsigned int at = 0u; at < SMOOTH_TAPS; at += 1u)
    {
        draw.row[at] = SMOOTH_NO_ROW;
        draw.plain[at] = cell + ((1u + (2u * at)) * floats);
        draw.smooth[at] = draw.plain[at] + floats;
    }
    draw.columns = (SmoothPlace *)(cell + ((1u + (2u * SMOOTH_TAPS)) * floats));
    draw.line = (Color *)(draw.columns + across);
    draw.source = draw.line + across;
    const int cubic = args->smoothing == RASTER_SMOOTH_CUBIC;
    // a word of Smoothing is 12 at most
    const float tenths = (float)(args->smoothing - RASTER_SMOOTH_NEAREST) / RASTER_SMOOTH_TENTHS;
    const float mixed = cubic ? 1.0f : tenths;
    const int smaller = ((unsigned int)args->place.width < args->source.width) ||
                        ((unsigned int)args->place.height < args->source.height);
    const int means = args->means && smaller;
    for (int column = 0; column < shown.width; column += 1)
    {
        draw.columns[column] =
            smooth_place((shown.x - args->place.x) + column, args->place.width, args->source.width, cubic);
    }
    int reads = 1;
    for (int line = shown.y; reads && (line < shown.y + shown.height); line += 1)
    {
        const int inside = line - args->place.y;
        reads = means ? smooth_mean(&draw, inside) : smooth_line(&draw, inside, mixed, cubic);
        if (reads)
        {
            // the row is inside the raster, as the shown rectangle is
            Color *const target =
                &args->raster->pixels[((unsigned int)line * args->raster->width) + (unsigned int)shown.x];
            EMBED_CALL(compositor_blend.over, CompositorOverCfg, .target = target, .source = draw.line,
                       .count = (unsigned int)across);
        }
    }
    g_platform_guard->buf_release(cell, g_raster_owner);
}
