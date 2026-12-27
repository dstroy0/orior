// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// image_test.c: the check of an image drawn into its place. Each step of Smoothing gives the pixels of the scalar
// reference, raster_smooth.h. A smaller place takes the mean of the pixels that it covers. Keep edges leaves the
// nearest pixel where that one is not whole
#include "../../../../../includes/graphics/raster/raster_smooth.h"
#include "../../../../../includes/window/image.h"
#include "../cli/cli_check.h"

#include "memoria_operor/memoria_operor.h"

#define SOURCE_WIDTH 5u
#define SOURCE_HEIGHT 4u
#define TARGET_WIDTH 40u
#define TARGET_HEIGHT 24u

static Color s_source[SOURCE_WIDTH * SOURCE_HEIGHT];
static Color s_target[TARGET_WIDTH * TARGET_HEIGHT];

static int source_row(const WindowImageRowCfg *args)
{
    memor.cpy(&(MemoriaCfg){.dst = args->out,
                            .src = &s_source[(args->y * SOURCE_WIDTH) + args->x],
                            .bytes = (embed_word)args->width * EMBED_SIZEOF(Color)});
    return args->y < SOURCE_HEIGHT;
}

// a source with a new color in each pixel. Each third pixel is not whole, and carries its alpha
static void source_filled(void)
{
    unsigned int seed = 12345u;
    for (unsigned int at = 0u; at < SOURCE_WIDTH * SOURCE_HEIGHT; at += 1u)
    {
        seed = (seed * 1103515245u) + 12345u;
        const unsigned int alpha = ((at % 3u) == 2u) ? 0x80u : 0xffu;
        const unsigned int red = ((seed >> 8u) & 0xffu) * alpha / 255u;
        const unsigned int green = ((seed >> 16u) & 0xffu) * alpha / 255u;
        const unsigned int blue = ((seed >> 24u) & 0xffu) * alpha / 255u;
        s_source[at] = (alpha << 24u) | (red << 16u) | (green << 8u) | blue;
    }
}

// the source drawn over a clear target by the settings of `asked`, in its place
static void source_drawn(Rect place, WindowImageCfg asked)
{
    memor.set(&(MemoriaCfg){.dst = s_target, .val = 0, .bytes = EMBED_SIZEOF(s_target)});
    Raster target = {.pixels = s_target, .width = TARGET_WIDTH, .height = TARGET_HEIGHT};
    asked.raster = &target;
    asked.place = place;
    asked.clip = (Rect){0, 0, (int)TARGET_WIDTH, (int)TARGET_HEIGHT};
    asked.source = (WindowImage){0u, 0u, 0u, SOURCE_WIDTH, SOURCE_HEIGHT};
    asked.row = source_row;
    window_image.draw(&asked);
}

// 1 where each channel of `left` is no more than one from that of `right`
static int pixels_near(Color left, Color right)
{
    int same = 1;
    for (unsigned int shift = 0u; shift < 32u; shift += 8u)
    {
        // a channel fits an int
        const int apart = (int)((left >> shift) & 0xffu) - (int)((right >> shift) & 0xffu);
        same = same && (apart <= 1) && (apart >= -1);
    }
    return same;
}

static void steps_checked(void)
{
    // the left and the top of the place are outside the target
    const Rect place = {-3, -2, 33, 21};
    const Raster source = {.pixels = s_source, .width = SOURCE_WIDTH, .height = SOURCE_HEIGHT};
    for (unsigned int step = 1u; step <= 11u; step += 1u)
    {
        source_drawn(place, (WindowImageCfg){.smoothing = RASTER_SMOOTHED(step)});
        unsigned int wrong = 0u;
        for (int y = 0; y < place.y + place.height; y += 1)
        {
            for (int x = 0; x < place.x + place.width; x += 1)
            {
                const float across = (((float)(x - place.x) + 0.5f) * (float)SOURCE_WIDTH) / (float)place.width;
                const float down = (((float)(y - place.y) + 0.5f) * (float)SOURCE_HEIGHT) / (float)place.height;
                const Color made = s_target[((unsigned int)y * TARGET_WIDTH) + (unsigned int)x];
                wrong += pixels_near(made, raster_smooth(&source, across, down, 1, RASTER_SMOOTHED(step))) ? 0u : 1u;
            }
        }
        cli_check(wrong == 0u, "a step of Smoothing gives the pixels of the reference");
    }
}

static void edges_checked(void)
{
    source_drawn((Rect){0, 0, 40, 24}, (WindowImageCfg){.smoothing = RASTER_SMOOTHED(10u), .keeps_edges = 1});
    // the pixel 2 of the source is not whole, and it fills the columns 16 to 23 and the rows 0 to 5
    cli_check(pixels_near(s_target[(2u * TARGET_WIDTH) + 16u], s_source[2]) &&
                  pixels_near(s_target[(2u * TARGET_WIDTH) + 23u], s_source[2]),
              "Keep edges leaves a pixel that is not whole as it is");
    cli_check(!pixels_near(s_target[(2u * TARGET_WIDTH) + 7u], s_source[0]), "and it mixes the whole pixels");
}

static void means_checked(void)
{
    source_drawn((Rect){0, 0, 5, 2}, (WindowImageCfg){.smoothing = RASTER_SMOOTHED(0u), .means = 1});
    unsigned int wrong = 0u;
    for (unsigned int at = 0u; at < SOURCE_WIDTH; at += 1u)
    {
        Color mean = 0u;
        for (unsigned int shift = 0u; shift < 32u; shift += 8u)
        {
            const unsigned int sum =
                ((s_source[at] >> shift) & 0xffu) + ((s_source[at + SOURCE_WIDTH] >> shift) & 0xffu);
            mean |= ((sum + 1u) / 2u) << shift;
        }
        wrong += pixels_near(s_target[at], mean) ? 0u : 1u;
    }
    cli_check(wrong == 0u, "a smaller place takes the mean of the pixels that it covers");
    source_drawn((Rect){0, 0, 10, 8}, (WindowImageCfg){.smoothing = RASTER_SMOOTHED(0u), .means = 1});
    cli_check((s_target[0] == s_source[0]) && (s_target[(7u * TARGET_WIDTH) + 9u] == s_source[19]) &&
                  (s_target[1] == s_source[0]),
              "Smoothing at 0 keeps the nearest pixel of a larger place");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    source_filled();
    steps_checked();
    edges_checked();
    means_checked();
    return cli_on_check();
}
