// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sides_test.c: the side pane's check. A press shows a tool's pane, and a press on it while it shows collapses it.
// The pane collapses a rest after the pointer leaves it. It does not collapse while the pointer is on the side_menu
// or while a menu is open. A rest of the pointer on the edge brings it back. A tremble off the edge within the grace
// keeps the rest, and a move past the grace ends it.
//
// A rest on the icon of another side tool shows its pane as a preview. The pointer that leaves the side_menu and the
// pane takes the preview back, and a press on the icon makes the pane stay. A pane comes in from all its way gone on
// its slide, and a pane that collapses goes over its slide on the ease. Its width stays known until the slide ends
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/sides.h"
#include "../../../../../ui/gui/src/window.h"
#include "../cli/cli_check.h"

// the place among the tools of the side tool `name`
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
    EMBED_CALL(frame_displayed.side, FrameDisplayedCfg, .frame = &frame, .displayed = 1);
    SideMenu side_menu;
    SidePanes panes;
    EMBED_CALL(side_menu_table.init, SideMenuInitCfg, .side_menu = &side_menu, .panes = &panes);
    // the check's side_menus hold the window's tools, as the window gives them as it begins
    side_menu.tools = cli_view_tools;
    side_menu.tools_count = cli_view_tools_count;
    Sides sides;
    EMBED_CALL(window_sides.init, SidesCfg, .sides = &sides);
    const unsigned int explorer = tool_at("explorer");
    const unsigned int search = tool_at("search");
    const int pane_x = frame.side.x + (frame.side.width / 2);
    const int pane_y = frame.side.y + (frame.side.height / 2);
    const int editor_x = frame.editor.x + (frame.editor.width / 2);
    const int editor_y = frame.editor.y + (frame.editor.height / 2);
    const int side_menu_x = frame.side_menu.x + (frame.side_menu.width / 2);
    const int side_menu_y = frame.side_menu.y + frame.side_menu.height - 4;
    const int edge_x = frame.inside.x + 2;

    EMBED_CALL(window_sides.toggle, SidesCfg, .sides = &sides, .side_menu = &side_menu, .at = explorer,
               .time_ms = 0ULL);
    cli_check((side_menu.panes->displayed == (int)explorer) && !side_menu.panes->collapsed,
              "a press on a tool's icon shows its pane");
    cli_check(sides.collapse_ms == 0ULL, "the pane displayed by a press is with no wait");
    (void)EMBED_CALL(window_sides.move, SidesCfg, .sides = &sides, .side_menu = &side_menu, .frame = &frame,
                     .x = side_menu_x, .y = side_menu_y, .time_ms = 10ULL);
    (void)EMBED_CALL(window_sides.move, SidesCfg, .sides = &sides, .side_menu = &side_menu, .frame = &frame,
                     .x = editor_x, .y = editor_y, .time_ms = 20ULL);
    cli_check(sides.collapse_ms == 20ULL + SIDES_REST_MS,
              "the pointer leaving the side_menu for the editor begins the pane's rest");
    (void)EMBED_CALL(window_sides.move, SidesCfg, .sides = &sides, .side_menu = &side_menu, .frame = &frame,
                     .x = pane_x, .y = pane_y, .time_ms = 100ULL);
    cli_check(sides.collapse_ms == 0ULL, "the pointer back on the pane ends its rest");
    (void)EMBED_CALL(window_sides.move, SidesCfg, .sides = &sides, .side_menu = &side_menu, .frame = &frame,
                     .x = editor_x, .y = editor_y, .time_ms = 200ULL);
    cli_check(!EMBED_CALL(window_sides.tick, SidesCfg, .sides = &sides, .side_menu = &side_menu, .time_ms = 899ULL) &&
                  !side_menu.panes->collapsed,
              "the pane stays until its rest after the pointer leaves it");
    cli_check(EMBED_CALL(window_sides.tick, SidesCfg, .sides = &sides, .side_menu = &side_menu, .time_ms = 900ULL) &&
                  side_menu.panes->collapsed && (side_menu.panes->displayed == (int)explorer),
              "and collapses at its rest, its tool still the side_menu's");

    (void)EMBED_CALL(window_sides.move, SidesCfg, .sides = &sides, .side_menu = &side_menu, .frame = &frame,
                     .x = edge_x, .y = pane_y, .time_ms = 1000ULL);
    cli_check(!EMBED_CALL(window_sides.tick, SidesCfg, .sides = &sides, .side_menu = &side_menu, .time_ms = 1249ULL),
              "the pointer on the edge shows nothing before its rest");
    cli_check(EMBED_CALL(window_sides.tick, SidesCfg, .sides = &sides, .side_menu = &side_menu, .time_ms = 1250ULL) &&
                  !side_menu.panes->collapsed,
              "its rest on the edge brings the pane back");
    cli_check(!EMBED_CALL(window_sides.tick, SidesCfg, .sides = &sides, .side_menu = &side_menu, .time_ms = 1999ULL) &&
                  !side_menu.panes->collapsed && (sides.collapse_ms == 0ULL),
              "the pointer resting where the pane came is on it, with no wait");

    side_menu.panes->collapsed = 1;
    (void)EMBED_CALL(window_sides.move, SidesCfg, .sides = &sides, .side_menu = &side_menu, .frame = &frame,
                     .x = edge_x, .y = pane_y, .time_ms = 2000ULL);
    (void)EMBED_CALL(window_sides.move, SidesCfg, .sides = &sides, .side_menu = &side_menu, .frame = &frame,
                     .x = editor_x, .y = editor_y, .time_ms = 2100ULL);
    (void)EMBED_CALL(window_sides.move, SidesCfg, .sides = &sides, .side_menu = &side_menu, .frame = &frame,
                     .x = edge_x, .y = pane_y, .time_ms = 2150ULL);
    cli_check(EMBED_CALL(window_sides.tick, SidesCfg, .sides = &sides, .side_menu = &side_menu, .time_ms = 2250ULL) &&
                  !side_menu.panes->collapsed,
              "a pointer off the edge and back within the grace still rests there");

    side_menu.panes->collapsed = 1;
    (void)EMBED_CALL(window_sides.move, SidesCfg, .sides = &sides, .side_menu = &side_menu, .frame = &frame,
                     .x = edge_x, .y = pane_y, .time_ms = 3000ULL);
    (void)EMBED_CALL(window_sides.move, SidesCfg, .sides = &sides, .side_menu = &side_menu, .frame = &frame,
                     .x = editor_x, .y = editor_y, .time_ms = 3050ULL);
    (void)EMBED_CALL(window_sides.tick, SidesCfg, .sides = &sides, .side_menu = &side_menu, .time_ms = 3170ULL);
    cli_check(!EMBED_CALL(window_sides.tick, SidesCfg, .sides = &sides, .side_menu = &side_menu, .time_ms = 3250ULL) &&
                  side_menu.panes->collapsed,
              "a pointer off the edge past the grace ends its rest");

    side_menu.panes->collapsed = 0;
    (void)EMBED_CALL(window_sides.move, SidesCfg, .sides = &sides, .side_menu = &side_menu, .frame = &frame,
                     .x = pane_x, .y = pane_y, .time_ms = 4000ULL);
    (void)EMBED_CALL(window_sides.move, SidesCfg, .sides = &sides, .side_menu = &side_menu, .frame = &frame,
                     .x = side_menu_x, .y = side_menu_y, .time_ms = 4100ULL);
    cli_check(!EMBED_CALL(window_sides.tick, SidesCfg, .sides = &sides, .side_menu = &side_menu, .time_ms = 4800ULL) &&
                  !side_menu.panes->collapsed,
              "the pointer on the side_menu leaves the pane located");
    (void)EMBED_CALL(window_sides.move, SidesCfg, .sides = &sides, .side_menu = &side_menu, .frame = &frame,
                     .x = editor_x, .y = editor_y, .time_ms = 5000ULL);
    cli_check(!EMBED_CALL(window_sides.tick, SidesCfg, .sides = &sides, .side_menu = &side_menu, .menu_open = 1,
                          .time_ms = 5700ULL) &&
                  !side_menu.panes->collapsed,
              "a menu open leaves the pane located");

    const Rect button =
        EMBED_CALL(window_side_menu.button, SideMenuCfg, .side_menu_read = &side_menu, .frame = &frame, .at = search);
    side_menu.pointed = (int)search;
    (void)EMBED_CALL(window_sides.move, SidesCfg, .sides = &sides, .side_menu = &side_menu, .frame = &frame,
                     .x = button.x + 2, .y = button.y + 2, .time_ms = 6000ULL);
    cli_check(!EMBED_CALL(window_sides.tick, SidesCfg, .sides = &sides, .side_menu = &side_menu, .time_ms = 6349ULL) &&
                  (side_menu.panes->displayed == (int)explorer),
              "the pointer on another tool's icon shows nothing before its rest");
    cli_check(EMBED_CALL(window_sides.tick, SidesCfg, .sides = &sides, .side_menu = &side_menu, .time_ms = 6350ULL) &&
                  (side_menu.panes->displayed == (int)search) && !side_menu.panes->collapsed,
              "its rest on the icon shows the tool's pane as a preview");
    side_menu.pointed = SIDE_MENU_NONE;
    cli_check(!EMBED_CALL(window_sides.move, SidesCfg, .sides = &sides, .side_menu = &side_menu, .frame = &frame,
                          .x = editor_x, .y = editor_y, .time_ms = 6500ULL) &&
                  (side_menu.panes->displayed == (int)search) && !side_menu.panes->collapsed,
              "the pointer leaving the side_menu and the pane leaves the preview located through the rest");
    cli_check(!EMBED_CALL(window_sides.tick, SidesCfg, .sides = &sides, .side_menu = &side_menu, .time_ms = 7199ULL) &&
                  (side_menu.panes->displayed == (int)search),
              "a tick inside the rest takes nothing back");
    side_menu.pointed = (int)search;
    (void)EMBED_CALL(window_sides.move, SidesCfg, .sides = &sides, .side_menu = &side_menu, .frame = &frame,
                     .x = button.x + 2, .y = button.y + 2, .time_ms = 6900ULL);
    cli_check(!EMBED_CALL(window_sides.tick, SidesCfg, .sides = &sides, .side_menu = &side_menu, .time_ms = 7300ULL) &&
                  (side_menu.panes->displayed == (int)search) && !side_menu.panes->collapsed,
              "the pointer back on the side_menu inside the rest retains the preview");
    side_menu.pointed = SIDE_MENU_NONE;
    (void)EMBED_CALL(window_sides.move, SidesCfg, .sides = &sides, .side_menu = &side_menu, .frame = &frame,
                     .x = editor_x, .y = editor_y, .time_ms = 7400ULL);
    cli_check(EMBED_CALL(window_sides.tick, SidesCfg, .sides = &sides, .side_menu = &side_menu, .time_ms = 8100ULL) &&
                  (side_menu.panes->displayed == (int)explorer),
              "the rest off the side_menu and the pane reached takes the preview back");

    side_menu.pointed = (int)search;
    (void)EMBED_CALL(window_sides.move, SidesCfg, .sides = &sides, .side_menu = &side_menu, .frame = &frame,
                     .x = button.x + 2, .y = button.y + 2, .time_ms = 9000ULL);
    (void)EMBED_CALL(window_sides.tick, SidesCfg, .sides = &sides, .side_menu = &side_menu, .time_ms = 9350ULL);
    cli_check(EMBED_CALL(window_sides.press, SidesCfg, .sides = &sides, .side_menu = &side_menu, .frame = &frame,
                         .x = button.x + 2, .y = button.y + 2),
              "a press on the icon the preview shows is the preview's");
    side_menu.pointed = SIDE_MENU_NONE;
    cli_check(!EMBED_CALL(window_sides.move, SidesCfg, .sides = &sides, .side_menu = &side_menu, .frame = &frame,
                          .x = editor_x, .y = editor_y, .time_ms = 9500ULL) &&
                  (side_menu.panes->displayed == (int)search),
              "and the pane is as the pointer leaves");

    EMBED_CALL(window_sides.toggle, SidesCfg, .sides = &sides, .side_menu = &side_menu, .at = search,
               .time_ms = 9800ULL);
    cli_check(side_menu.panes->collapsed && (side_menu.panes->displayed == (int)search),
              "a press on the icon of the pane displayed collapses it");
    cli_check(EMBED_CALL(window_sides.next_deadline_ms, SidesCfg, .sides_read = &sides) == 0ULL,
              "with the pane collapsed by a press and the pointer at rest, no wait is");

    // a call of another part changed the panes: the side goes on from them, and one more look finds nothing new
    panes.displayed = (int)explorer;
    panes.collapsed = 0;
    cli_check(EMBED_CALL(window_sides.follow, SidesCfg, .sides = &sides, .side_menu = &side_menu, .time_ms = 9900ULL) &&
                  EMBED_CALL(window_sides.is, SidesCfg, .sides_read = &sides, .side_menu_read = &side_menu,
                             .time_ms = 9900ULL) &&
                  !EMBED_CALL(window_sides.follow, SidesCfg, .sides = &sides, .side_menu = &side_menu,
                              .time_ms = 9910ULL),
              "a pane that another part displays slides in once");

    // The slide: a pane where none showed comes in from all its way gone. A pane that collapses goes over the slide,
    // and its width stays known until the slide ends. With motion still, the pane is where it goes at once
    SideMenu sliding;
    SidePanes slid_panes;
    EMBED_CALL(side_menu_table.init, SideMenuInitCfg, .side_menu = &sliding, .panes = &slid_panes);
    sliding.tools = cli_view_tools;
    sliding.tools_count = cli_view_tools_count;
    Sides slid;
    EMBED_CALL(window_sides.init, SidesCfg, .sides = &slid);
    EMBED_CALL(window_sides.toggle, SidesCfg, .sides = &slid, .side_menu = &sliding, .at = explorer,
               .time_ms = 10000ULL);
    cli_check(
        (EMBED_CALL(window_sides.away, SidesCfg, .sides_read = &slid, .time_ms = 10000ULL) == FIXED_ONE) &&
            (EMBED_CALL(window_sides.away, SidesCfg, .sides_read = &slid, .time_ms = 10220ULL) == 0) &&
            EMBED_CALL(window_sides.is, SidesCfg, .sides_read = &slid, .side_menu_read = &sliding, .time_ms = 10000ULL),
        "a pane displayed where none showed takes its width at once and comes in over its slide");
    EMBED_CALL(window_sides.toggle, SidesCfg, .sides = &slid, .side_menu = &sliding, .at = explorer,
               .time_ms = 11000ULL);
    const int quarter = EMBED_CALL(window_sides.away, SidesCfg, .sides_read = &slid, .time_ms = 11055ULL);
    const int halfway = EMBED_CALL(window_sides.away, SidesCfg, .sides_read = &slid, .time_ms = 11120ULL);
    cli_check((EMBED_CALL(window_sides.away, SidesCfg, .sides_read = &slid, .time_ms = 11000ULL) == 0) &&
                  (quarter > 0) && (quarter < FIXED_ONE) && (halfway > FIXED_ONE) &&
                  (halfway < FIXED_ONE + (FIXED_ONE / 10)) &&
                  (EMBED_CALL(window_sides.away, SidesCfg, .sides_read = &slid, .time_ms = 11220ULL) == FIXED_ONE),
              "a pane collapsed goes over its slide as a bead: on its way at a quarter, a little past its end at the "
              "middle, and at its end as the slide ends");
    cli_check(EMBED_CALL(window_sides.is, SidesCfg, .sides_read = &slid, .side_menu_read = &sliding,
                         .time_ms = 11220ULL + AUTOHIDE_LAG_MS - 1ULL) &&
                  !EMBED_CALL(window_sides.is, SidesCfg, .sides_read = &slid, .side_menu_read = &sliding,
                              .time_ms = 11220ULL + AUTOHIDE_LAG_MS),
              "and its width stays until its slide's far edge ends, the lag past the slide");
    EMBED_CALL(window_sides.toggle, SidesCfg, .sides = &slid, .side_menu = &sliding, .at = explorer, .still = 1,
               .time_ms = 12000ULL);
    cli_check(EMBED_CALL(window_sides.away, SidesCfg, .sides_read = &slid, .time_ms = 12000ULL) == 0,
              "with motion still the pane is displayed at once");
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
