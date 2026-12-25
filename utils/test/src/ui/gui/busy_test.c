// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// busy_test.c: the check of the busy circle. It finds an ask from the time it begins, and the circle comes after
// the wait of the ask, and not before. Its stage steps with the clock, and it stays at the first stage while it is
// stationary. It sits at the foot of the editor on its right. The window draws it again only after a first draw, and
// then at its own rectangle. It goes when no ask stays and its least time is past
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/busy.h"
#include "../../../../../includes/window/frame.h"
#include "../../../../../includes/window/palette.h"
#include "../cli/cli_check.h"

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = window_block_pages(),
                         .width = CLI_CHECK_MONITOR_WIDTH, .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    const Palette *const palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    WindowFrame frame = {0};
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &frame, .width = 1440u, .height = 920u, .scale = 100);
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");

    EMBED_CALL(busy_still_table.init, BusyStillCfg, .still = 0);
    const Busy *const busy = EMBED_CALL(window_busy.state, BusyCfg);
    unsigned long long since = 0ULL;
    cli_check(!busy->displayed && !EMBED_CALL(busy_since.waiting, BusySinceCfg, .since = &since),
              "a circle with nothing asked is not displayed and locates no ask");

    const unsigned long long begun = 10000ULL;
    EMBED_CALL(busy_running.work, BusyRunningCfg, .now_ms = begun, .running = 1);
    cli_check(EMBED_CALL(busy_since.waiting, BusySinceCfg, .since = &since) && (since == begun),
              "an ask is located from when it begins");
    cli_check(
        !EMBED_CALL(busy_running.tick, BusyRunningCfg, .now_ms = begun + (BUSY_SHOW_DELAY_MS / 2ULL), .running = 1) &&
            !busy->displayed,
        "the circle does not come before the ask is past the wait");
    const unsigned long long shown = begun + BUSY_SHOW_DELAY_MS + 1ULL;
    cli_check(EMBED_CALL(busy_running.tick, BusyRunningCfg, .now_ms = shown, .running = 1) && busy->displayed,
              "the circle comes once the ask is past the wait");

    const unsigned int first = EMBED_CALL(window_busy.stage_at, BusyCfg, .now_ms = busy->visible_start_ms);
    const unsigned int third =
        EMBED_CALL(window_busy.stage_at, BusyCfg, .now_ms = busy->visible_start_ms + (3ULL * BUSY_STAGE_MS));
    cli_check((first < BUSY_STAGES) && (third == ((first + 3u) % BUSY_STAGES)),
              "the stage steps one a stage's milliseconds");
    EMBED_CALL(busy_still_table.still, BusyStillCfg, .still = 1);
    cli_check(EMBED_CALL(window_busy.stage_at, BusyCfg, .now_ms = busy->visible_start_ms + (5ULL * BUSY_STAGE_MS)) ==
                  0u,
              "a stationary circle stands at the first stage");
    EMBED_CALL(busy_still_table.still, BusyStillCfg, .still = 0);

    const Rect circle = EMBED_CALL(busy_frame.rect, BusyFrameCfg, .now_ms = shown, .frame = &frame, .raster = &raster,
                                   .palette = palette);
    cli_check((circle.width > 0) && (circle.x + circle.width <= frame.editor.x + frame.editor.width) &&
                  (circle.y + circle.height <= frame.editor.y + frame.editor.height) &&
                  (circle.x > frame.editor.x + (frame.editor.width / 2)),
              "the circle sits at the editor's foot on its right");
    const Rect none = EMBED_CALL(busy_frame.redrawn, BusyFrameCfg, .now_ms = shown, .frame = &frame, .raster = &raster,
                                 .palette = palette);
    cli_check((none.width == 0) || (none.height == 0), "a circle never drawn is not drawn again");
    EMBED_CALL(busy_frame.draw, BusyFrameCfg, .now_ms = shown, .frame = &frame, .raster = &raster, .palette = palette);
    const Rect again = EMBED_CALL(busy_frame.redrawn, BusyFrameCfg, .now_ms = shown + BUSY_STAGE_MS, .frame = &frame,
                                  .raster = &raster, .palette = palette);
    cli_check((again.width > 0) && (again.height > 0) && (again.x == busy->under_rect.x) &&
                  (again.y == busy->under_rect.y),
              "a circle drawn is drawn again at its own rectangle");

    EMBED_CALL(busy_running.work, BusyRunningCfg, .now_ms = shown + 1ULL, .running = 0);
    (void)EMBED_CALL(busy_running.tick, BusyRunningCfg, .now_ms = shown + BUSY_MIN_VISIBLE_MS + 1ULL, .running = 0);
    cli_check(!busy->displayed, "the circle goes once no ask is and it has been displayed its least");

    EMBED_CALL(busy_still_table.init, BusyStillCfg, .still = 0);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
