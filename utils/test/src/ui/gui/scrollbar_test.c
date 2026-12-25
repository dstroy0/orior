// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scrollbar_test.c: the scrollbar's check, down a side and across a foot. Nothing is there where the whole is in view.
// The thumb's length is the share in view, and its place is the share before it. The thumb is at the start for the
// first line and at the end for the last. A press lands on an arrow, on the thumb, or on the track before or after it.
//
// A drag of the thumb to a place puts the line there in view. The scrollbar draws the thumb with round ends, and the
// arrows with it. A layout at the same scale and direction retains the masks that it made
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/scrollbar.h"
#include "../cli/cli_check.h"

// the color that fills the raster before the scrollbar draws, which no part of the palette has
#define SCROLLBAR_TEST_UNDER 0xff123456u

// whether any pixel of `rect` differs from the ground the check positioned
static int painted(const Raster *raster, Rect rect)
{
    for (int y = rect.y; y < rect.y + rect.height; y += 1)
    {
        for (int x = rect.x; x < rect.x + rect.width; x += 1)
        {
            if (raster->pixels[((unsigned int)y * raster->width) + (unsigned int)x] != SCROLLBAR_TEST_UNDER)
            {
                return 1;
            }
        }
    }
    return 0;
}

// the scrollbar `bar` arranged at `rect`, `across` or down, checked through, `label` naming its direction
static void scrollbar_checked(Raster *raster, const Palette *palette, Scrollbar *bar, Rect rect, int across)
{
    EMBED_CALL(window_scrollbar.layout, ScrollbarCfg, .bar = bar, .rect = rect, .across = across, .scale = 100);
    const int track_start = across ? rect.x + SCROLLBAR_ARROW : rect.y + SCROLLBAR_ARROW;
    const int track_length = (across ? rect.width : rect.height) - (2 * SCROLLBAR_ARROW);
    // a place on the scrollbar's own way, x across and y down, the other at its middle
    const int middle_x = rect.x + (rect.width / 2);
    const int middle_y = rect.y + (rect.height / 2);
    unsigned long long first = 0ULL;

    // the whole in view: no scrollbar
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster,
               .rect = (Rect){0, 0, (int)raster->width, (int)raster->height}, .color = SCROLLBAR_TEST_UNDER);
    cli_check(!EMBED_CALL(window_scrollbar.needed, ScrollbarCfg, .total = 20ULL, .displayed = 20ULL),
              "a whole in view needs no scrollbar");
    EMBED_CALL(window_scrollbar.draw, ScrollbarCfg, .bar_read = bar, .raster = raster, .palette = palette,
               .total = 20ULL, .displayed = 30ULL);
    cli_check(!painted(raster, rect), "and none is drawn");
    cli_check(EMBED_CALL(window_scrollbar.hit, ScrollbarCfg, .bar_read = bar, .total = 20ULL, .displayed = 20ULL,
                         .x = middle_x, .y = middle_y) == SCROLLBAR_NONE,
              "and a press there lands on none");

    // a quarter in view: the thumb a quarter of the track, at its start for the first line and its end for the last
    const Rect start = EMBED_CALL(window_scrollbar.thumb, ScrollbarCfg, .bar_read = bar, .total = 400ULL,
                                     .displayed = 100ULL, .first = 0ULL);
    cli_check(((across ? start.x : start.y) == track_start) &&
                  ((across ? start.width : start.height) == track_length / 4),
              "a quarter in view makes a quarter of the track, at its start");
    const Rect end = EMBED_CALL(window_scrollbar.thumb, ScrollbarCfg, .bar_read = bar, .total = 400ULL,
                                   .displayed = 100ULL, .first = 300ULL);
    cli_check((across ? end.x + end.width : end.y + end.height) == track_start + track_length,
              "the last lines put it at the track's end");
    const Rect least =
        EMBED_CALL(window_scrollbar.thumb, ScrollbarCfg, .bar_read = bar, .total = 1000000ULL, .displayed = 10ULL);
    cli_check((across ? least.width : least.height) == SCROLLBAR_THUMB_MIN,
              "a thumb is never shorter than its least");

    // presses, at a place along the scrollbar's own way
    const Rect thumb = EMBED_CALL(window_scrollbar.thumb, ScrollbarCfg, .bar_read = bar, .total = 400ULL,
                                     .displayed = 100ULL, .first = 150ULL);
    const int thumb_start = across ? thumb.x : thumb.y;
    const int thumb_length = across ? thumb.width : thumb.height;
    const int places[5] = {(across ? rect.x : rect.y) + 2, (across ? rect.x + rect.width : rect.y + rect.height) - 2,
                           thumb_start + 2, thumb_start - 2, thumb_start + thumb_length + 2};
    const unsigned int lands[5] = {SCROLLBAR_UP, SCROLLBAR_DOWN, SCROLLBAR_THUMB, SCROLLBAR_ABOVE,
                                   SCROLLBAR_BELOW};
    unsigned int landed = 0u;
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        landed += (EMBED_CALL(window_scrollbar.hit, ScrollbarCfg, .bar_read = bar, .total = 400ULL, .displayed = 100ULL,
                              .first = 150ULL, .x = across ? places[at] : middle_x,
                              .y = across ? middle_y : places[at]) == lands[at])
                      ? 1u
                      : 0u;
    }
    cli_check(landed == 5u,
              "a press lands on the arrow before, the arrow after, the thumb, and the track before and after it");

    // a thumb dragged
    EMBED_CALL(window_scrollbar.first_at, ScrollbarCfg, .bar_read = bar, .total = 400ULL, .displayed = 100ULL,
               .x = across ? track_start : middle_x, .y = across ? middle_y : track_start, .first_out = &first);
    cli_check(first == 0ULL, "a thumb dragged to the track's start shows the first line");
    EMBED_CALL(window_scrollbar.first_at, ScrollbarCfg, .bar_read = bar, .total = 400ULL, .displayed = 100ULL,
               .x = across ? track_start + track_length : middle_x, .y = across ? middle_y : track_start + track_length,
               .first_out = &first);
    cli_check(first == 300ULL, "and past its end the last lines");
    EMBED_CALL(window_scrollbar.first_at, ScrollbarCfg, .bar_read = bar, .total = 400ULL, .displayed = 100ULL,
               .x = across ? thumb_start : middle_x, .y = across ? middle_y : thumb_start, .first_out = &first);
    // a pixel of the thumb's way is for the lines that can be first over the room the thumb moves in
    const unsigned long long pixel_lines = (300ULL + (unsigned long long)(track_length - thumb_length) - 1ULL) /
                                           (unsigned long long)(track_length - thumb_length);
    cli_check((first + pixel_lines >= 150ULL) && (first <= 150ULL + pixel_lines),
              "and where it is, the line it is for within a pixel's lines");

    // drawn
    EMBED_CALL(window_scrollbar.draw, ScrollbarCfg, .bar_read = bar, .raster = raster, .palette = palette,
               .total = 400ULL, .displayed = 100ULL, .first = 150ULL);
    cli_check(painted(raster, across ? (Rect){thumb.x + (thumb.width / 2), thumb.y, 1, thumb.height}
                                     : (Rect){thumb.x, thumb.y + (thumb.height / 2), thumb.width, 1}),
              "the thumb is drawn");
    cli_check(!painted(raster, (Rect){thumb.x, thumb.y, 1, 1}), "round at its ends, its corner clear");
    const Rect before = across ? (Rect){rect.x, rect.y, SCROLLBAR_ARROW, rect.height}
                                  : (Rect){rect.x, rect.y, rect.width, SCROLLBAR_ARROW};
    const Rect after =
        across ? (Rect){rect.x + rect.width - SCROLLBAR_ARROW, rect.y, SCROLLBAR_ARROW, rect.height}
               : (Rect){rect.x, rect.y + rect.height - SCROLLBAR_ARROW, rect.width, SCROLLBAR_ARROW};
    cli_check(painted(raster, before) && painted(raster, after), "and both arrows with it");
    const Rect clear = across ? (Rect){track_start, rect.y, thumb_start - track_start - 1, rect.height}
                                 : (Rect){rect.x, track_start, rect.width, thumb_start - track_start - 1};
    cli_check(!painted(raster, clear), "the track itself is left clear");

    // a second layout at the same scale and direction retains the masks that the first made
    const unsigned char *const made = bar->arrow_before.cover;
    bar->arrow_cover[0][0] = 77u;
    EMBED_CALL(window_scrollbar.layout, ScrollbarCfg, .bar = bar, .rect = rect, .across = across, .scale = 100);
    cli_check((bar->arrow_before.cover == made) && (bar->arrow_cover[0][0] == 77u),
              "a layout at the same scale and direction makes no mask again");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = window_block_pages(),
                         .width = CLI_CHECK_MONITOR_WIDTH, .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    const Palette *const palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 240u, .height = 240u),
              "a raster to draw on");
    static Scrollbar down;
    static Scrollbar across;
    scrollbar_checked(&raster, palette, &down, (Rect){10, 10, SCROLLBAR_WIDTH, 200}, 0);
    scrollbar_checked(&raster, palette, &across, (Rect){10, 220, 200, SCROLLBAR_WIDTH}, 1);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
