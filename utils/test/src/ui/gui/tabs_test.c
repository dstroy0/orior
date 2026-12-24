// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tabs_test.c: the tabs row's check. A tab whose text has changes not saved is wider by the dot and the gap after it.
// The dot is before its name in the hover's color. A tab whose close waits on a second shows ×? for its close mark,
// which is wider and still at the tab's right. A group's label goes before its tabs, and a folded group shows the label
// alone. A tab moves to another place
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/gui/src/tabs.h"
#include "../cli/cli_check.h"

// whether any pixel of `rect` is `color`
static int colored(const Raster *raster, Rect rect, Color color)
{
    for (int y = rect.y; y < rect.y + rect.height; y += 1)
    {
        for (int x = rect.x; x < rect.x + rect.width; x += 1)
        {
            if (raster->pixels[((unsigned int)y * raster->width) + (unsigned int)x] == color)
            {
                return 1;
            }
        }
    }
    return 0;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = gui_block_pages(), .width = CLI_CHECK_MONITOR_WIDTH,
                         .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[1024];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    Glyphs glyphs;
    if (!EMBED_CALL(window_glyphs.init, GlyphsCfg, .glyphs = &glyphs, .faces = gui_glyph_faces(), .err_msg = &why))
    {
        mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    const Palette *const palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    WindowFrame frame = {0};
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &frame, .width = 1440u, .height = 920u, .scale = 100);
    cli_check(frame.tabs.width > 0, "the frame positions a tabs row");
    // the same file's view as it opened, changed, and changed with its close on a wait
    static const char *const s_keys[3] = {"check:plain", "check:changed", "check:waiting"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EditorShape shape;
        cli_check(EMBED_CALL(document_text.store, DocumentTextCfg, .key = s_keys[at], .text = "int a;\n",
                             .size = 7ULL, .shape = &shape) &&
                      EMBED_CALL(view_table.open, ViewCfg, .key = s_keys[at], .path = "src/thread.c"),
                  "a view is opened on the file");
    }
    // a tab shows the last part of its file's path, and a tab there is none of names nothing
    unsigned long long named = 0ULL;
    const char *const name = EMBED_CALL(gui_tabs.tab_name, GuiTabsCfg, .at = 0u, .length = &named);
    cli_check((named == 8ULL) && (name[0] == 't') && (name[7] == 'c') && (name[8] == '\0'),
              "a tab shows the last part of its file's path");
    cli_check((EMBED_CALL(gui_tabs.tab_name, GuiTabsCfg, .at = 9u, .length = &named)[0] == '\0') && (named == 0ULL),
              "a tab there is none of names nothing");
    EMBED_CALL(view_table.unsaved, ViewCfg, .key = s_keys[1]);
    EMBED_CALL(view_table.unsaved, ViewCfg, .key = s_keys[2]);
    view_closing_set(&(ViewAtCfg){.at = 2u, .closing = 1});
    const Rect plain =
        EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = &glyphs, .frame = &frame, .at = 0u);
    const Rect changed =
        EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = &glyphs, .frame = &frame, .at = 1u);
    const Rect waiting =
        EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = &glyphs, .frame = &frame, .at = 2u);
    cli_check(changed.width - plain.width == GUI_TAB_DOT + GUI_TAB_GAP,
              "a changed tab is wider by the dot and the gap after it");
    cli_check(changed.x == plain.x + plain.width, "the tabs are in a row");
    const Rect plain_close =
        EMBED_CALL(gui_tabs_glyphs.tab_close_rect, GuiTabsGlyphsCfg, .glyphs = &glyphs, .frame = &frame, .at = 1u);
    const Rect waiting_close =
        EMBED_CALL(gui_tabs_glyphs.tab_close_rect, GuiTabsGlyphsCfg, .glyphs = &glyphs, .frame = &frame, .at = 2u);
    cli_check(waiting_close.width > plain_close.width, "the close mark waiting on a second, ×?, is wider than ×");
    cli_check((waiting.width - changed.width) == (waiting_close.width - plain_close.width),
              "the tab grows by what its close mark grows");
    cli_check(waiting_close.x + waiting_close.width + GUI_TAB_PAD_RIGHT == waiting.x + waiting.width,
              "the close mark is at the tab's right, its padding after it");

    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    (void)EMBED_CALL(gui_tabs_glyphs_frame.draw, GuiTabsGlyphsFrameCfg, .glyphs = &glyphs, .frame = &frame,
                     .raster = &raster, .palette = palette);
    const int left = GUI_TAB_PAD_LEFT;
    const Rect plain_mark = {plain.x + left, plain.y, GUI_TAB_DOT, plain.height};
    const Rect changed_mark = {changed.x + left, changed.y, GUI_TAB_DOT, changed.height};
    cli_check(colored(&raster, changed_mark, palette->hover),
              "the dot is before a changed tab's name in the hover's color");
    cli_check(!colored(&raster, plain_mark, palette->hover), "a tab as it opened has no dot");
    // the tabs are in one side_menu, and the row is a window on it that the slide moves left over the side_menu
    const int whole = EMBED_CALL(gui_tabs_glyphs.whole, GuiTabsGlyphsCfg, .glyphs = &glyphs, .frame = &frame);
    cli_check(whole == (waiting.x + waiting.width) - frame.tabs.x,
              "the side_menu is as wide as the tabs from the row's left edge");
    frame.tabs_left = 30;
    const Rect slid =
        EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = &glyphs, .frame = &frame, .at = 1u);
    cli_check((slid.x == changed.x - 30) && (slid.width == changed.width),
              "a slide moves each tab left by its pixels and retains its width");
    cli_check(EMBED_CALL(gui_tabs_glyphs.whole, GuiTabsGlyphsCfg, .glyphs = &glyphs, .frame = &frame) == whole,
              "a slide retains the side_menu's width");
    unsigned int hit_at = 9u;
    int hit_closing = 0;
    cli_check(EMBED_CALL(gui_tabs_glyphs_frame_count.hit, GuiTabsGlyphsFrameCountCfg, .glyphs = &glyphs,
                         .frame = &frame, .x = slid.x + 2, .y = slid.y + 2, .at_pointer = &hit_at,
                         .closing = &hit_closing) &&
                  (hit_at == 1u),
              "a press finds the tab where the slide put it");
    frame.tabs_left = 0;
    // A group of the last two tabs. Its label goes before its first tab, and a press on the label finds the group. Its
    // line goes under its tabs in its color. A folded group shows its label alone and its tabs take no press
    view_group_set(&(ViewAtCfg){.at = 1u, .group = "pair", .on = 0});
    view_group_set(&(ViewAtCfg){.at = 2u, .group = "pair", .on = 0});
    const Rect label =
        EMBED_CALL(gui_tabs_glyphs.group_rect, GuiTabsGlyphsCfg, .glyphs = &glyphs, .frame = &frame, .at = 1u);
    const Rect first =
        EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = &glyphs, .frame = &frame, .at = 1u);
    cli_check(
        (EMBED_CALL(gui_tabs_glyphs.group_rect, GuiTabsGlyphsCfg, .glyphs = &glyphs, .frame = &frame, .at = 0u).width ==
         0) &&
            (EMBED_CALL(gui_tabs_glyphs.group_rect, GuiTabsGlyphsCfg, .glyphs = &glyphs, .frame = &frame, .at = 2u)
                 .width == 0),
        "a label goes before the first tab of a group alone");
    cli_check((label.width > 0) && (label.x == plain.x + plain.width) && (first.x == label.x + label.width) &&
                  (first.width == changed.width),
              "the label goes before the group's first tab, and the tab keeps its width");
    int hit_grouped = 0;
    cli_check(EMBED_CALL(gui_tabs_glyphs_frame_count.hit, GuiTabsGlyphsFrameCountCfg, .glyphs = &glyphs,
                         .frame = &frame, .x = label.x + 2, .y = label.y + 2, .at_pointer = &hit_at,
                         .closing = &hit_closing, .grouped = &hit_grouped) &&
                  (hit_at == 1u) && hit_grouped,
              "a press on the label finds the group's first tab");
    (void)EMBED_CALL(gui_tabs_glyphs_frame.draw, GuiTabsGlyphsFrameCfg, .glyphs = &glyphs, .frame = &frame,
                     .raster = &raster, .palette = palette);
    cli_check(
        colored(&raster,
                (Rect){first.x, first.y + first.height - GUI_TAB_LINE, first.width - GUI_TAB_SPACE, GUI_TAB_LINE},
                palette->signal),
        "the first group's line is under its tabs in the signal's color");
    view_group_set(&(ViewAtCfg){.at = 1u, .group = "pair", .on = 1});
    view_group_set(&(ViewAtCfg){.at = 2u, .group = "pair", .on = 1});
    cli_check(
        (EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = &glyphs, .frame = &frame, .at = 1u).width ==
         0) &&
            (EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = &glyphs, .frame = &frame, .at = 2u)
                 .width == 0) &&
            (EMBED_CALL(gui_tabs_glyphs.whole, GuiTabsGlyphsCfg, .glyphs = &glyphs, .frame = &frame) ==
             label.x + label.width - frame.tabs.x),
        "a folded group shows its label alone");
    hit_grouped = 0;
    cli_check(!EMBED_CALL(gui_tabs_glyphs_frame_count.hit, GuiTabsGlyphsFrameCountCfg, .glyphs = &glyphs,
                          .frame = &frame, .x = first.x + (first.width / 2), .y = first.y + 2, .at_pointer = &hit_at,
                          .closing = &hit_closing, .grouped = &hit_grouped),
              "a folded group's tabs take no press");
    char group[VIEW_GROUP];
    cli_check(view_folded(&(ViewAtCfg){.at = 2u}) &&
                  view_group_at(&(ViewAtCfg){.at = 2u, .group_out = group}) && (group[0] == 'p'),
              "a tab keeps its group's name and its fold");
    view_group_set(&(ViewAtCfg){.at = 1u, .group = "", .on = 1});
    view_group_set(&(ViewAtCfg){.at = 2u, .group = "", .on = 1});
    cli_check(
        !view_folded(&(ViewAtCfg){.at = 1u}) &&
            (EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = &glyphs, .frame = &frame, .at = 2u).x ==
             waiting.x),
        "a tab in no group is not folded, and the row is as it was");
    // a tab moved to another place, the tabs between it and there one place back, the tab on display the same
    char key[NAME_MAX_LEN];
    view_show(&(ViewAtCfg){.at = 1u});
    editor_view_move(&(ViewAtCfg){.at = 0u, .to = 2u});
    cli_check(editor_view_key(&(ViewAtCfg){.at = 2u, .key_out = key}) && (key[6] == 'p') &&
                  editor_view_key(&(ViewAtCfg){.at = 0u, .key_out = key}) && (key[6] == 'c') &&
                  (editor_view_displayed() == 0),
              "a move puts the tab at its place and the tab on display stays on display");
    editor_view_move(&(ViewAtCfg){.at = 2u, .to = 0u});
    cli_check(editor_view_key(&(ViewAtCfg){.at = 0u, .key_out = key}) && (key[6] == 'p') &&
                  (editor_view_displayed() == 1),
              "a move back puts the tabs as they were");
    // halfway through the claim the row is whole, risen by half out of the work's head, each tab with it
    AutohideNumbers numbers = frame.claim;
    numbers.claim = FIXED_ONE / 2;
    EMBED_CALL(window_frame.claim, FrameCfg, .frame = &frame, .numbers = &numbers);
    const Rect risen =
        EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = &glyphs, .frame = &frame, .at = 0u);
    cli_check((risen.y == frame.tabs_row.y + GUI_TAB_CLEAR) &&
                  (risen.height == frame.tabs_row.height - GUI_TAB_CLEAR - 1) && (risen.y < frame.tabs.y),
              "halfway through the claim a tab is whole in the row risen out of the work's head");
    // The tabs' beads bake at the row's rest. They keep their bake as the claim moves the row and as a side pane slides
    // in beside it
    Buttons buttons;
    EMBED_CALL(window_buttons.init, ButtonsCfg, .buttons = &buttons);
    AutohideNumbers at_rest = frame.claim;
    at_rest.claim = 0;
    EMBED_CALL(window_frame.claim, FrameCfg, .frame = &frame, .numbers = &at_rest);
    (void)EMBED_CALL(gui_tabs_glyphs_frame.draw, GuiTabsGlyphsFrameCfg, .glyphs = &glyphs, .frame = &frame,
                     .raster = &raster, .palette = palette, .buttons = &buttons, .time_ms = 1000ULL);
    const Rect origin = buttons.atlas.origin[0];
    cli_check((buttons.atlas.baked[0] != 0u) && (buttons.atlas.baked[1] != 0u) && (buttons.atlas.baked[2] != 0u) &&
                  (origin.width > 0),
              "the three tabs' beads bake at the row's rest");
    // the bar and the strip back, the work halfway to their insets: the row moves, the beads' cells do not
    AutohideNumbers inset = at_rest;
    inset.claim = FIXED_ONE;
    inset.reveal_top = FIXED_ONE;
    inset.lag_top = FIXED_ONE;
    inset.inset_top = FIXED_ONE / 2;
    inset.reveal_left = FIXED_ONE;
    inset.lag_left = FIXED_ONE;
    inset.inset_left = FIXED_ONE / 2;
    inset.reveal_tabs = FIXED_ONE;
    EMBED_CALL(window_frame.claim, FrameCfg, .frame = &frame, .numbers = &inset);
    const Rect moved =
        EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = &glyphs, .frame = &frame, .at = 0u);
    (void)EMBED_CALL(gui_tabs_glyphs_frame.draw, GuiTabsGlyphsFrameCfg, .glyphs = &glyphs, .frame = &frame,
                     .raster = &raster, .palette = palette, .buttons = &buttons, .time_ms = 1016ULL);
    cli_check(((moved.x != plain.x) || (moved.y != plain.y)) && (buttons.atlas.origin[0].x == origin.x) &&
                  (buttons.atlas.origin[0].y == origin.y),
              "the beads keep their cells as the work gives the bar and the strip their insets");
    EMBED_CALL(frame_displayed.side, FrameDisplayedCfg, .frame = &frame, .displayed = 1,
               .away = FIXED_ONE / 2);
    const Rect beside =
        EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = &glyphs, .frame = &frame, .at = 0u);
    (void)EMBED_CALL(gui_tabs_glyphs_frame.draw, GuiTabsGlyphsFrameCfg, .glyphs = &glyphs, .frame = &frame,
                     .raster = &raster, .palette = palette, .buttons = &buttons, .time_ms = 1032ULL);
    cli_check((beside.x != moved.x) && (buttons.atlas.origin[0].x == origin.x) &&
                  (buttons.atlas.origin[0].y == origin.y),
              "the beads keep their cells as a side pane slides in beside the row");
    raster.pixels = NULL;
    raster.width = 0u;
    raster.height = 0u;
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
