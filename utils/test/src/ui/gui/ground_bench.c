// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ground_bench.c: the ground's draw timed through one loop of the lattice at the window's size. The bench draws the
// ground at each step of the loop and times each draw. It writes one hash of every raster it drew, so a change to the
// draw that moves a pixel changes the hash. It also draws each step again with the float dot below, and counts the
// pixels where the two disagree and by how many levels of 255
#include "../../../../../includes/arith/arith.h"
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/ground.h"
#include "../../../../../ui/cli/src/command_line/cli_internal.h"
#include "embed_types.h"
#include "test_clock.h"

// the window's size in pixels at the scale of one, and the step through the loop in milliseconds
#define BENCH_WIDTH 1440u
#define BENCH_HEIGHT 920u
#define BENCH_STEP_MS 250ULL
#define BENCH_LOOP_MS 200000ULL
// the max pixels a row of the reference raster holds, past any pitch of the bench's width
#define BENCH_PITCH_MAX 2048u

static GuiColor s_reference[BENCH_PITCH_MAX * BENCH_HEIGHT];
// the pixels whose largest channel gap is each count of levels, from 0 to 255
static unsigned long long s_gaps[256];

// The FNV-1a hash of the raster's pixels, row by row inside the width, folded into `hash`
static unsigned long long raster_hashed(const GuiRaster *raster, unsigned int width, unsigned long long hash)
{
    for (unsigned int row = 0u; row < raster->height; row += 1u)
    {
        const GuiColor *const pixels = &raster->pixels[(unsigned long long)row * raster->width];
        for (unsigned int column = 0u; column < width; column += 1u)
        {
            hash = (hash ^ (unsigned long long)pixels[column]) * 0x100000001b3ULL;
        }
    }
    return hash;
}

// One channel of the float dot: the color's share and the threshold over the ground's rest
static unsigned int reference_channel(float color, unsigned int background, float share, float threshold, float rest)
{
    const float positioned = (color * share) + threshold;
    const float within = (positioned < 0.0f) ? 0.0f : ((positioned > 255.0f) ? 255.0f : positioned);
    const float out = within + ((float)background * rest);
    return (out >= 255.0f) ? 255u : (unsigned int)(out + 0.5f);
}

// The float dot, the reference the fixed-point dot is checked against
static void reference_dot(GuiColor *pixels, unsigned int pitch, float x, float y, float radius, GuiColor color)
{
    const float ink = (float)GUI_ALPHA_OF(color) / 255.0f;
    const float reach = radius + 1.0f;
    const int left = (int)arith_floor_f32(x - reach);
    const int top = (int)arith_floor_f32(y - reach);
    const int right = (int)arith_ceil_f32(x + reach);
    const int bottom = (int)arith_ceil_f32(y + reach);
    for (int row = (top < 0) ? 0 : top; (row <= bottom) && (row < (int)BENCH_HEIGHT); row += 1)
    {
        for (int column = (left < 0) ? 0 : left; (column <= right) && (column < (int)BENCH_WIDTH); column += 1)
        {
            const float across = ((float)column + 0.5f) - x;
            const float down = ((float)row + 0.5f) - y;
            const float inside = radius - arith_hypot_f32(across, down) + 0.5f;
            if (inside <= 0.0f)
            {
                continue;
            }
            const float share = ink * ((inside < 1.0f) ? inside : 1.0f);
            const unsigned int order = (((unsigned int)column & 1u) << 3u) | (((unsigned int)row & 1u) << 2u) |
                                       ((((unsigned int)column >> 1u) & 1u) << 1u) | (((unsigned int)row >> 1u) & 1u);
            const float threshold = ((float)order - 7.5f) / 16.0f;
            const float alpha = (share * 255.0f) + threshold;
            const float rest = (alpha < 0.0f) ? 1.0f : ((alpha > 255.0f) ? 0.0f : (1.0f - (alpha / 255.0f)));
            GuiColor *const at = &pixels[((unsigned int)row * pitch) + (unsigned int)column];
            const GuiColor ground = *at;
            *at = GUI_RGB(reference_channel((float)GUI_RED_OF(color), GUI_RED_OF(ground), share, threshold, rest),
                          reference_channel((float)GUI_GREEN_OF(color), GUI_GREEN_OF(ground), share, threshold, rest),
                          reference_channel((float)GUI_BLUE_OF(color), GUI_BLUE_OF(ground), share, threshold, rest));
        }
    }
}

// The pixels of the drawn raster against the reference: the count that differ, and the max levels by which a
// channel differs, folded into `differ` and `max`
static void rasters_compared(const GuiRaster *raster, unsigned long long *differ, unsigned int *max)
{
    for (unsigned int row = 0u; row < BENCH_HEIGHT; row += 1u)
    {
        for (unsigned int column = 0u; column < BENCH_WIDTH; column += 1u)
        {
            const GuiColor drawn = raster->pixels[(row * raster->width) + column];
            const GuiColor retained = s_reference[(row * raster->width) + column];
            if (drawn == retained)
            {
                continue;
            }
            *differ += 1ULL;
            unsigned int widest = 0u;
            const int gaps[3] = {(int)GUI_RED_OF(drawn) - (int)GUI_RED_OF(retained),
                                 (int)GUI_GREEN_OF(drawn) - (int)GUI_GREEN_OF(retained),
                                 (int)GUI_BLUE_OF(drawn) - (int)GUI_BLUE_OF(retained)};
            for (unsigned int channel = 0u; channel < 3u; channel += 1u)
            {
                const unsigned int gap = (unsigned int)((gaps[channel] < 0) ? -gaps[channel] : gaps[channel]);
                *max = (gap > *max) ? gap : *max;
                widest = (gap > widest) ? gap : widest;
            }
            s_gaps[widest] += 1ULL;
        }
    }
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    const GuiPalette *const palette = EMBED_CALL(gui_palette_scheme.palette, GuiPaletteCfg, .scheme = GUI_SCHEME_DARK);
    GuiBackground background_fill;
    g_test_clock_ms = 1000ULL;
    GuiRaster raster;
    if (!EMBED_CALL(gui_background.init, GuiBackgroundCfg, .background_fill = &background_fill,
                    .now_ms = cli_clock_milliseconds()) ||
        !EMBED_CALL(gui_block_raster.init, GuiBlockRasterCfg, .raster = &raster,
                    .width = EMBED_CALL(gui_raster_width.pitch, GuiRasterWidthCfg, .width = BENCH_WIDTH),
                    .height = BENCH_HEIGHT) ||
        (raster.width > BENCH_PITCH_MAX) ||
        !EMBED_CALL(gui_background_raster.layout, GuiBackgroundRasterCfg, .now_ms = cli_clock_milliseconds(),
                    .background_fill = &background_fill, .raster = &raster, .width = BENCH_WIDTH,
                    .height = BENCH_HEIGHT, .scale = GUI_SCALE_ONE, .palette = palette))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "the ground did not arrange");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }
    const unsigned int pitch = background_fill.raster.width;
    unsigned long long hash = 0xcbf29ce484222325ULL;
    unsigned long long total_us = 0ULL;
    unsigned long long max_us = 0ULL;
    unsigned long long differ = 0ULL;
    unsigned int max_levels = 0u;
    unsigned int draws = 0u;
    for (unsigned long long at = 0ULL; at < BENCH_LOOP_MS; at += BENCH_STEP_MS)
    {
        g_test_clock_ms = 1000ULL + at;
        const unsigned long long before = cli_clock_microseconds();
        gui_background_raster.draw(&(GuiBackgroundRasterCfg){
            .now_ms = cli_clock_milliseconds(), .background_fill = &background_fill, .palette = palette});
        const unsigned long long spent = cli_clock_microseconds() - before;
        total_us += spent;
        max_us = (spent > max_us) ? spent : max_us;
        draws += 1u;
        hash = raster_hashed(&background_fill.raster, BENCH_WIDTH, hash);
        // the reference: the deep color, then every dot the lattice holds now drawn with the float dot
        for (unsigned int pixel = 0u; pixel < pitch * BENCH_HEIGHT; pixel += 1u)
        {
            s_reference[pixel] = palette->deep | 0xff000000u;
        }
        // a draw where the dots did not move holds the deep color alone, and the reference skips it
        unsigned int dotted = 0u;
        for (unsigned int pixel = 0u; (pixel < pitch * BENCH_HEIGHT) && (dotted == 0u); pixel += 1u)
        {
            dotted = (background_fill.raster.pixels[pixel] != (palette->deep | 0xff000000u)) ? 1u : 0u;
        }
        const LatticeSlot *const lattice = lattice_slot(background_fill.lattice_index);
        for (embed_u32 point = 0u; (dotted != 0u) && (point < lattice->count); point += 1u)
        {
            const LatticeDot *const dot = &lattice->dots[point];
            reference_dot(s_reference, pitch, dot->across, dot->down, dot->radius,
                          GUI_RGBA(dot->color & 0xffu, (dot->color >> 8u) & 0xffu, (dot->color >> 16u) & 0xffu,
                                   (dot->color >> 24u) & 0xffu));
        }
        if (dotted != 0u)
        {
            rasters_compared(&background_fill.raster, &differ, &max_levels);
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "ground ");
        mmgr_line_decimal(output_line, BENCH_WIDTH, 1u);
        mmgr_line_put(output_line, "x");
        mmgr_line_decimal(output_line, BENCH_HEIGHT, 1u);
        mmgr_line_put(output_line, " dots ");
        mmgr_line_decimal(output_line, lattice_slot(background_fill.lattice_index)->count, 1u);
        mmgr_line_put(output_line, " draws ");
        mmgr_line_decimal(output_line, draws, 1u);
        mmgr_line_put(output_line, " total ");
        mmgr_line_decimal(output_line, total_us, 1u);
        mmgr_line_put(output_line, " us mean ");
        mmgr_line_decimal(output_line, total_us / draws, 1u);
        mmgr_line_put(output_line, " us max ");
        mmgr_line_decimal(output_line, max_us, 1u);
        mmgr_line_put(output_line, " us hash ");
        mmgr_line_hex(output_line, hash, 16u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "against the float dot: ");
        mmgr_line_decimal(output_line, differ, 1u);
        mmgr_line_put(output_line, " pixels differ over ");
        mmgr_line_decimal(output_line, draws, 1u);
        mmgr_line_put(output_line, " draws, the max by ");
        mmgr_line_decimal(output_line, max_levels, 1u);
        mmgr_line_put(output_line, " levels of 255");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (unsigned int gap = 1u; gap <= max_levels; gap += 1u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, gap, 1u);
        mmgr_line_put(output_line, " levels: ");
        mmgr_line_decimal(output_line, s_gaps[gap], 1u);
        mmgr_line_put(output_line, " pixels");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 0;
}
