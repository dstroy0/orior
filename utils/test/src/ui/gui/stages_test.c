// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// stages_test.c: the stages' check. Every stage of the claim's slide has its place in one cell. The first stage is at
// the slide's start, and the last is at its rest. A moment reads to its stage, and the map of each stage is the base's
// bands. The claim's slats go back to a stage
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/frame.h"
#include "../../../../../includes/window/palette.h"
#include "../../../../../includes/window/stages.h"
#include "../../../../../ui/gui/src/window.h"
#include "../cli/cli_check.h"

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = window_block_pages(),
                         .width = CLI_CHECK_MONITOR_WIDTH, .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[1024];
    VerbaLinea why = {error_text, EMBED_SIZEOF(error_text), 0ULL};
    if (!EMBED_CALL(window_glyphs.init, GlyphsCfg, .faces = window_glyph_faces(), .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    const Palette *const palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    WindowFrame frame = {0};
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &frame, .width = 1440u, .height = 920u, .scale = 100);
    Base base;
    cli_check(EMBED_CALL(base_width.init, BaseWidthCfg, .base = &base, .width = 1440u, .height = 920u),
              "a base for the window is made");
    static WindowMenubar s_menubar;
    EMBED_CALL(window_menubar.init, WindowMenubarCfg, .menubar = &s_menubar);
    SideMenu side_menu;
    SidePanes panes;
    EMBED_CALL(side_menu_table.init, SideMenuInitCfg, .side_menu = &side_menu, .panes = &panes);
    // the check's side_menu holds the window's tools, as the window gives them as it begins
    side_menu.tools = cli_view_tools;
    side_menu.tools_count = cli_view_tools_count;
    Sides sides;
    EMBED_CALL(window_sides.init, SidesCfg, .sides = &sides);
    Docks docks;
    EMBED_CALL(window_docks.init, DocksCfg, .docks = &docks);
    Autohide claim;
    EMBED_CALL(autohide_still_table.init, AutohideStillCfg, .claim = &claim, .now_ms = 1000ULL);
    EMBED_CALL(autohide_on.set, AutohideOnCfg, .claim = &claim, .on = 1, .now_ms = 1000ULL);
    const int grown_top_before = claim.grown_top;

    WindowStages stages = {0};
    cli_check(EMBED_CALL(window_stages_autohide.init, WindowStagesAutohideCfg, .stages = &stages, .claim = &claim,
                         .sides_read = &sides, .side_menu_read = &side_menu, .docks_read = &docks, .frame = &frame,
                         .base = &base, .palette = palette, .menubar = &s_menubar, .time_ms = 1000ULL),
              "the stages of the claim's slide are positioned");
    cli_check((stages.count >= 2u) && (stages.start_ms == 1000ULL) && (stages.end_ms > 1000ULL) &&
                  (stages.created_for == claim.sent),
              "the stages run from the slide's start to its end, made for the claim's sends");
    const WindowStage *const first = &stages.stage[0];
    const WindowStage *const last = &stages.stage[stages.count - 1u];
    cli_check(
        (first->frame.claim.grown_top == grown_top_before) && (claim.grown_top == last->frame.claim.grown_top),
        "the first stage's slats are the claim's at the start, and the claim's come out as the last stage has them");
    cli_check(last->frame.claim.claim > first->frame.claim.claim,
              "the last stage's claim is further on than the first's");

    cli_check(EMBED_CALL(window_stages_read.at, WindowStagesReadCfg, .time_ms = 500ULL, .stages_read = &stages) ==
                  first,
              "a moment before the first stage is the first's");
    cli_check(EMBED_CALL(window_stages_read.at, WindowStagesReadCfg, .time_ms = 1000ULL + WINDOW_STAGE_MS,
                         .stages_read = &stages) == &stages.stage[1],
              "a stage's time on from the start is the second stage");
    cli_check(EMBED_CALL(window_stages_read.at, WindowStagesReadCfg, .time_ms = stages.end_ms + 1000ULL,
                         .stages_read = &stages) == last,
              "a moment past the slides' end is the last stage");
    const WindowStages none = {0};
    cli_check(EMBED_CALL(window_stages_read.at, WindowStagesReadCfg, .time_ms = 1000ULL, .stages_read = &none) ==
                  EMBED_NULL,
              "stages not made have no stage at any moment");
    cli_check((last->map.bands == base.bands) && (last->map.band_from[0] == base.band_from[0]) &&
                  (last->map.run_first[last->map.bands] == base.run_first[base.bands]),
              "the last stage's map holds the bands of the base as it was positioned last");
    cli_check(first->hole_count <= 4u, "a stage has no more holes than the work holds");

    EMBED_CALL(window_stages_table.stage_autohide_alloc, WindowStagesCfg, .claim = &claim, .stage = first);
    cli_check((claim.grown_top == first->frame.claim.grown_top) &&
                  (claim.grown_left == first->frame.claim.grown_left) &&
                  (claim.grown_bottom == first->frame.claim.grown_bottom) &&
                  (claim.last_top == first->frame.claim.reveal_top),
              "the claim's slats are put back to where the first stage has them");

    EMBED_CALL(window_glyphs.free, GlyphsCfg);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
