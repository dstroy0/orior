// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// raster_resampled.c: a whole picture at another size. Nearest and Bilinear are the stretch of raster_stretched.c. The
// other ways sum the pixels of the source, each by a weight for its column and its row.
//
// The cubic can go below 0 and past the alpha beside a sharp edge. Each channel then takes the nearest value that a
// color with that alpha can have
#include "raster_resampled.h"
#include "../../base/arith/arith.h"

// the pixels of the source that the cubic takes along an axis, and the most side that a stretch takes
#define RESAMPLE_TAPS 4u
#define RESAMPLE_SIDE 32767u

// a sum of the channels of a color, each times its weight: the blue, the green, the red and the alpha
typedef struct
{
    float channel[4];
} ResampleSum;

// the color `color` times `weight` added to `sum`
static void resample_added(ResampleSum *sum, Color color, float weight)
{
    for (unsigned int channel = 0u; channel < 4u; channel += 1u)
    {
        // a channel is one byte, which a float holds whole
        sum->channel[channel] += weight * (float)((color >> (8u * channel)) & 0xffu);
    }
}

// the color of `sum`, each channel rounded, from 0 to the alpha, and the alpha 255 at most
static Color resample_color(const ResampleSum *sum)
{
    const float alpha = arith_min_f32(arith_max_f32(sum->channel[3] + 0.5f, 0.0f), 255.0f);
    // each number is from 0 to 255, and the cast cuts its fraction
    const unsigned int whole = (unsigned int)alpha;
    Color color = whole << 24u;
    for (unsigned int channel = 0u; channel < 3u; channel += 1u)
    {
        const float value = arith_min_f32(arith_max_f32(sum->channel[channel] + 0.5f, 0.0f), (float)whole);
        color |= (unsigned int)value << (8u * channel);
    }
    return color;
}

// the cubic of -0.5 at `away` pixels from the middle of a pixel, `away` from 0 up to 2
static float resample_cubic(float away)
{
    const float near = (((1.5f * away) - 2.5f) * away * away) + 1.0f;
    const float far = ((((-0.5f * away) + 2.5f) * away) - 4.0f) * away + 2.0f;
    return (away < 1.0f) ? near : ((away < 2.0f) ? far : 0.0f);
}

// The weights of the cubic for the pixel `at` of `count` over `size` pixels of the source, into `weights`, with their
// pixels into `pixels`. A pixel past an edge is the pixel of the edge
static void resample_taps(unsigned int at, unsigned int count, unsigned int size, float *weights, unsigned int *pixels)
{
    // a side is RESAMPLE_SIDE at most, and a float holds its places to a hundredth
    const float middle = ((((float)at + 0.5f) * (float)size) / (float)count) - 0.5f;
    const float whole = arith_floor_f32(middle);
    for (unsigned int tap = 0u; tap < RESAMPLE_TAPS; tap += 1u)
    {
        // a place is from -2 to a side and 2, and fits an int
        const int place = (int)whole + (int)tap - 1;
        const float away = middle - (float)place;
        weights[tap] = resample_cubic((away < 0.0f) ? -away : away);
        const int last = (int)size - 1;
        pixels[tap] = (unsigned int)((place < 0) ? 0 : ((place > last) ? last : place));
    }
}

// the picture put over the target by the cubic, 16 pixels of the source for each pixel
static void resample_cubic_put(const Raster *target, const Raster *source)
{
    for (unsigned int y = 0u; y < target->height; y += 1u)
    {
        float down[RESAMPLE_TAPS];
        unsigned int rows[RESAMPLE_TAPS];
        resample_taps(y, target->height, source->height, down, rows);
        for (unsigned int x = 0u; x < target->width; x += 1u)
        {
            float across[RESAMPLE_TAPS];
            unsigned int columns[RESAMPLE_TAPS];
            resample_taps(x, target->width, source->width, across, columns);
            ResampleSum sum = {{0.0f, 0.0f, 0.0f, 0.0f}};
            for (unsigned int tap = 0u; tap < (RESAMPLE_TAPS * RESAMPLE_TAPS); tap += 1u)
            {
                const unsigned int row = tap / RESAMPLE_TAPS;
                const unsigned int column = tap % RESAMPLE_TAPS;
                resample_added(&sum, source->pixels[((embed_word)rows[row] * source->width) + columns[column]],
                               down[row] * across[column]);
            }
            target->pixels[((embed_word)y * target->width) + x] = resample_color(&sum);
        }
    }
}

// the part of the pixel `at` of the source that lies from `from` to `end`, from 0 to 1
static float resample_part(unsigned int at, float from, float end)
{
    const float left = arith_max_f32((float)at, from);
    const float right = arith_min_f32((float)at + 1.0f, end);
    return arith_max_f32(right - left, 0.0f);
}

// the picture put over a smaller target, each pixel the mean of the pixels of the source that it covers
static void resample_mean_put(const Raster *target, const Raster *source)
{
    const float wide = (float)source->width / (float)target->width;
    const float tall = (float)source->height / (float)target->height;
    for (unsigned int y = 0u; y < target->height; y += 1u)
    {
        const float top = (float)y * tall;
        for (unsigned int x = 0u; x < target->width; x += 1u)
        {
            const float left = (float)x * wide;
            ResampleSum sum = {{0.0f, 0.0f, 0.0f, 0.0f}};
            // each place is inside the source, and the cast cuts its fraction
            for (unsigned int row = (unsigned int)top; (row < source->height) && ((float)row < (top + tall)); row += 1u)
            {
                const float down = resample_part(row, top, top + tall) / tall;
                for (unsigned int column = (unsigned int)left;
                     (column < source->width) && ((float)column < (left + wide)); column += 1u)
                {
                    resample_added(&sum, source->pixels[((embed_word)row * source->width) + column],
                                   (down * resample_part(column, left, left + wide)) / wide);
                }
            }
            target->pixels[((embed_word)y * target->width) + x] = resample_color(&sum);
        }
    }
}

unsigned int raster_resampled(const RasterResampledCfg *args)
{
    Raster *const target = args->target;
    const Raster *const source = args->source;
    const unsigned int sides[4] = {target->width, target->height, source->width, source->height};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if ((sides[at] == 0u) || (sides[at] > RESAMPLE_SIDE))
        {
            return 0u;
        }
    }
    if (args->way > RASTER_RESAMPLED_BICUBIC)
    {
        return 0u;
    }
    if ((args->way == RASTER_RESAMPLED_NEAREST) || (args->way == RASTER_RESAMPLED_BILINEAR))
    {
        // a side is RESAMPLE_SIDE at most, and thus it fits an int and 16.16
        return EMBED_CALL(raster_scale.stretched, RasterStretchedCfg, .target = target, .source = source,
                          .from_width = (embed_i32)source->width * 65536,
                          .from_height = (embed_i32)source->height * 65536,
                          .place = {0, 0, (int)target->width, (int)target->height},
                          .linear = (args->way == RASTER_RESAMPLED_BILINEAR) ? 1u : 0u);
    }
    const int smaller = (target->width <= source->width) && (target->height <= source->height);
    if ((args->way == RASTER_RESAMPLED_AUTO) && smaller)
    {
        resample_mean_put(target, source);
    }
    else
    {
        resample_cubic_put(target, source);
    }
    return 1u;
}
