// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// side_menu_test.c: the side_menu's check. A side_menu starts with no tool pointed and its beads at rest. The pointer
// on a tool's button points it, and off the side_menu it points none. The pointer that leaves the window points none.
//
// A press on a tool flattens that tool's bead alone. A press on another lets the first go, and the release springs the
// pressed one back. A press past the tools does nothing. The side_menu drawn positions the atlas out for every tool at
// its place, and bakes the frame that it draws of every tool
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/side_menu.h"
#include "../../../../../ui/gui/src/gui_icons.h"
#include "../../../../../ui/gui/src/window.h"
#include "../cli/cli_check.h"

// the place among the tools of the tool `name`
static unsigned int tool_at(const char *name)
{
    for (unsigned int at = 0u; at < cli_view_tools_count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = cli_view_tools[at].name, .other = name, .cap = 32ULL}))
        {
            return at;
        }
    }
    return 0u;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = window_block_pages(),
                         .width = CLI_CHECK_MONITOR_WIDTH, .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    WindowFrame frame = {0};
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &frame, .width = 1440u, .height = 920u, .scale = 100);
    SideMenu side_menu;
    SidePanes panes;
    EMBED_CALL(side_menu_table.init, SideMenuInitCfg, .side_menu = &side_menu, .panes = &panes);
    cli_check(
        (side_menu.tools == NULL) && (side_menu.tools_count == 0u) &&
            (EMBED_CALL(window_side_menu.button, SideMenuCfg, .side_menu_read = &side_menu, .frame = &frame, .at = 0u)
                 .width == 0),
        "a side_menu starts with no tools, and its first button is empty");
    // the check's side_menu holds the window's tools, as the window gives them as it begins
    side_menu.tools = cli_view_tools;
    side_menu.tools_count = cli_view_tools_count;
    cli_check((side_menu.pointed == SIDE_MENU_NONE) && (side_menu.buttons.pressed == BEAD_TOOLS_MAX) &&
                  (EMBED_CALL(window_buttons.end_ms, ButtonsCfg, .buttons_read = &side_menu.buttons, .time_ms = 0ULL) ==
                   0ULL),
              "a side_menu starts with no tool pointed and its beads at rest");
    const unsigned int explorer = tool_at("explorer");
    const unsigned int search = tool_at("search");
    const Rect explorer_button =
        EMBED_CALL(window_side_menu.button, SideMenuCfg, .side_menu_read = &side_menu, .frame = &frame, .at = explorer);
    const int editor_x = frame.editor.x + (frame.editor.width / 2);
    const int editor_y = frame.editor.y + (frame.editor.height / 2);

    cli_check(EMBED_CALL(side_menu_frame_x.move, SideMenuFrameXCfg, .side_menu = &side_menu, .frame = &frame,
                         .x = explorer_button.x + 2, .y = explorer_button.y + 2) &&
                  (side_menu.pointed == (int)explorer),
              "the pointer on a tool's button points it");
    cli_check(EMBED_CALL(side_menu_frame_x.move, SideMenuFrameXCfg, .side_menu = &side_menu, .frame = &frame,
                         .x = editor_x, .y = editor_y) &&
                  (side_menu.pointed == SIDE_MENU_NONE),
              "the pointer off the side_menu points none");
    (void)EMBED_CALL(side_menu_frame_x.move, SideMenuFrameXCfg, .side_menu = &side_menu, .frame = &frame,
                     .x = explorer_button.x + 2, .y = explorer_button.y + 2);
    EMBED_CALL(side_menu_frame_x.leave, SideMenuFrameXCfg, .side_menu = &side_menu, .frame = &frame);
    cli_check(side_menu.pointed == SIDE_MENU_NONE, "the pointer leaving the window points none");

    EMBED_CALL(side_menu_frame_x.press, SideMenuFrameXCfg, .side_menu = &side_menu, .frame = &frame,
               .at = (int)explorer, .time_ms = 1000ULL);
    cli_check((side_menu.buttons.pressed == explorer) && (side_menu.buttons.press[explorer].to == 2 * FIXED_ONE) &&
                  (side_menu.buttons.press[search].to == FIXED_ONE),
              "a press on a tool flattens that tool's bead alone");
    EMBED_CALL(side_menu_frame_x.press, SideMenuFrameXCfg, .side_menu = &side_menu, .frame = &frame, .at = (int)search,
               .time_ms = 1050ULL);
    cli_check((side_menu.buttons.pressed == search) && (side_menu.buttons.press[explorer].to == FIXED_ONE) &&
                  (side_menu.buttons.press[search].to == 2 * FIXED_ONE),
              "a press on another tool lets the first go");
    EMBED_CALL(side_menu_frame_x.release, SideMenuFrameXCfg, .side_menu = &side_menu, .frame = &frame,
               .time_ms = 1100ULL);
    cli_check((side_menu.buttons.pressed == BEAD_TOOLS_MAX) && (side_menu.buttons.press[search].to == FIXED_ONE) &&
                  (side_menu.buttons.press[search].curve == CURVE_BEAD),
              "the release springs the pressed bead back");
    cli_check(EMBED_CALL(window_buttons.end_ms, ButtonsCfg, .buttons_read = &side_menu.buttons, .time_ms = 1100ULL) ==
                  0ULL,
              "the beads' end is 0 before the atlas is arranged, the side_menu not yet drawn");
    EMBED_CALL(side_menu_frame_x.press, SideMenuFrameXCfg, .side_menu = &side_menu, .frame = &frame,
               .at = SIDE_MENU_NONE, .time_ms = 1200ULL);
    cli_check(side_menu.buttons.pressed == BEAD_TOOLS_MAX, "a press past the tools does nothing");

    // the side_menu drawn positions the atlas out for every tool at its place and bakes the frame that it draws of
    // every tool
    const Palette *const palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    EMBED_CALL(window_icons.init, IconsCfg, .shapes = gui_icons, .shapes_count = GUI_ICONS_COUNT);
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "a raster the frame's size is made");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 1440, 920},
               .color = palette->background_fill);
    EMBED_CALL(side_menu_frame_raster.draw, SideMenuFrameRasterCfg, .raster = &raster, .palette = palette,
               .frame = &frame, .side_menu_read = &side_menu, .buttons = &side_menu.buttons, .time_ms = 3000ULL);
    const int pad = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = BEAD_PAD, .scale = frame.scale);
    cli_check(side_menu.buttons.atlas.made && (side_menu.buttons.atlas.tools == cli_view_tools_count) &&
                  (side_menu.buttons.atlas.width == (unsigned int)SIDE_MENU_BUTTON) &&
                  (side_menu.buttons.atlas.origin[explorer].y == explorer_button.y - pad),
              "the side_menu drawn positions the atlas out for every tool at its place");
    unsigned int unbaked = 0u;
    for (unsigned int tool = 0u; tool < cli_view_tools_count; tool += 1u)
    {
        unbaked += (side_menu.buttons.atlas.baked[tool] == 0u) ? 1u : 0u;
    }
    cli_check(unbaked == 0u, "and bakes the frame that it draws of every tool");
    EMBED_CALL(side_menu_frame_x.press, SideMenuFrameXCfg, .side_menu = &side_menu, .frame = &frame, .at = (int)search,
               .time_ms = 4000ULL);
    cli_check(EMBED_CALL(window_buttons.end_ms, ButtonsCfg, .buttons_read = &side_menu.buttons, .time_ms = 4000ULL) ==
                  4000ULL + BUTTONS_PRESS_MS,
              "a press on a drawn side_menu runs its bead to the press's end");
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
