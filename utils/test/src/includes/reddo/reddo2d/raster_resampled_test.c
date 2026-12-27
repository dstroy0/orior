// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// raster_resampled_test.c: the check of a picture at another size. A picture of one color keeps its color by each way,
// and a picture at its own size keeps its pixels. Half the size takes the mean of 4 pixels by Auto. No way gives a
// color past its alpha
#include "../../../../../../includes/graphics/raster/raster_resampled.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_SIDE 32u

static Color s_from[CHECK_SIDE * CHECK_SIDE];
static Color s_onto[CHECK_SIDE * CHECK_SIDE];

static unsigned int resampled(unsigned int from_side, unsigned int side, unsigned int way)
{
    const Raster source = {.width = from_side, .height = from_side, .pixels = s_from};
    Raster target = {.width = side, .height = side, .pixels = s_onto};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_onto, .val = 0u, .bytes = EMBED_SIZEOF(s_onto));
    return EMBED_CALL(raster_resample.put, RasterResampledCfg, .target = &target, .source = &source, .way = way);
}

static void ways_checked(void)
{
    static const unsigned int s_sides[] = {3u, 7u, 16u, 29u};
    unsigned int flat = 0u;
    unsigned int same = 0u;
    unsigned int past = 0u;
    for (unsigned int way = RASTER_RESAMPLED_AUTO; way <= RASTER_RESAMPLED_BICUBIC; way += 1u)
    {
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            const unsigned int side = s_sides[at];
            for (unsigned int pixel = 0u; pixel < (16u * 16u); pixel += 1u)
            {
                s_from[pixel] = 0x80402010u;
            }
            flat += (resampled(16u, side, way) == 1u) ? 0u : 1u;
            for (unsigned int pixel = 0u; pixel < (side * side); pixel += 1u)
            {
                flat += (s_onto[pixel] == 0x80402010u) ? 0u : 1u;
            }
            // a board of clear pixels and white ones has the sharpest edges
            for (unsigned int pixel = 0u; pixel < (16u * 16u); pixel += 1u)
            {
                s_from[pixel] = ((((pixel / 16u) + pixel) % 3u) == 0u) ? 0xffffffffu : 0x00000000u;
            }
            (void)resampled(16u, side, way);
            for (unsigned int pixel = 0u; pixel < (side * side); pixel += 1u)
            {
                const Color color = s_onto[pixel];
                past += ((RED_OF(color) > ALPHA_OF(color)) || (GREEN_OF(color) > ALPHA_OF(color)) ||
                         (BLUE_OF(color) > ALPHA_OF(color)))
                            ? 1u
                            : 0u;
                same += ((side == 16u) && (color != s_from[pixel])) ? 1u : 0u;
            }
        }
    }
    cli_check(flat == 0u, "a picture of one color keeps its color by each way and at each size");
    cli_check(past == 0u, "no color goes past its alpha");
    cli_check(same == 0u, "a picture at its own size keeps its pixels");
}

static void values_checked(void)
{
    s_from[0] = 0xff000000u;
    s_from[1] = 0xff640000u;
    s_from[2] = 0x00000000u;
    s_from[3] = 0xff640000u;
    cli_check((resampled(2u, 1u, RASTER_RESAMPLED_AUTO) == 1u) && (s_onto[0] == 0xbf320000u),
              "half the size takes the mean of 4 pixels");
    cli_check((resampled(2u, 4u, RASTER_RESAMPLED_NEAREST) == 1u) && (s_onto[1] == 0xff000000u) &&
                  (s_onto[2] == 0xff640000u),
              "Nearest makes squares of the pixels");
    cli_check((resampled(2u, 1u, 4u) == 0u) && (resampled(0u, 1u, RASTER_RESAMPLED_AUTO) == 0u),
              "a way that is none of the four and a side of 0 give 0");
}

int program_main(int argument_count, char **argument_values)
{
    (void)argument_count;
    (void)argument_values;
    ways_checked();
    values_checked();
    return cli_on_check();
}
