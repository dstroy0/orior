// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_moves.c: the moves of the pointer, the turns of its wheel, and the tip of the button
// under it (window_moves.h)
#include "window_moves.h"
#include "gui_chrome.h"
#include "gui_frames.h"
#include "gui_given.h"
#include "gui_switches.h"
#include "gui_work.h"
#include "window_bars.h"
#include "window_frame.h"
#include "window_hits.h"
#include "window_menu_choices.h"
#include "window_own.h"
#include "window_scrolls.h"
#include "window_view_frames.h"
#include "window_view_inputs.h"
#include "wordmark.h"

void window_wheel(const InputHandlerCfg *args)
{
    const WindowWindow *const window = args->window;
    // while the name's pane is no view takes the wheel
    if (EMBED_CALL(wordmark_still_table.state, WordmarkStillCfg)->exists)
    {
        return;
    }
    // the wheel scrolls the quick open's rows and nothing under it while the box is open
    if (EMBED_CALL(gui_quick.wheel, GuiQuickCfg, .frame = &window->frame, .rows = args->input->rows))
    {
        gui_redraw.owe();
        return;
    }
    EMBED_CALL(window_menus_away, GuiWindowCtx, .window_read = window, .x = args->input->x, .y = args->input->y);
    // over an open menu the wheel scrolls its rows and nothing under it
    if (EMBED_CALL(gui_chrome_menubar.wheel, WindowMenubarGlyphsFrameXCfg, .frame = &window->frame, .x = args->input->x,
                   .y = args->input->y, .rows = args->input->rows))
    {
        gui_redraw.owe();
        return;
    }
    // The wheel over the side, or over the foot panel while a footer tool's pane is in it, scrolls the window's own
    // rows. Over the completion's list it scrolls its rows, and over the editor or the map the text
    const GuiPaneTable *const foot = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window);
    if ((foot != EMBED_NULL) &&
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                   .rect = EMBED_CALL(gui_pane.region, GuiPaneCfg, .table = foot, .frame = &window->frame),
                   .x = args->input->x, .y = args->input->y))
    {
        const int moved =
            EMBED_CALL(gui_pane.wheel, GuiPaneCfg, .table = foot,
                       .pane_number = EMBED_CALL(window_foot_pane_number, GuiWindowCtx, .window_read = window),
                       .frame = &window->frame, .rows = args->input->rows);
        EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg, .on = moved);
        return;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.side, .x = args->input->x,
                   .y = args->input->y))
    {
        const GuiPaneTable *const table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window);
        const int moved = (table != EMBED_NULL) &&
                          EMBED_CALL(gui_pane.wheel, GuiPaneCfg, .table = table,
                                     .pane_number = EMBED_CALL(window_pane_number, GuiWindowCtx, .window_read = window),
                                     .frame = &window->frame, .rows = args->input->rows);
        EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg, .on = moved);
        return;
    }
    const GuiPaneTable *const definitions = EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = window);
    if ((definitions != EMBED_NULL) &&
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.column, .x = args->input->x,
                   .y = args->input->y))
    {
        const int moved =
            EMBED_CALL(gui_pane.wheel, GuiPaneCfg, .table = definitions, .pane_number = GUI_PANE_DEFINITIONS,
                       .frame = &window->frame, .rows = args->input->rows);
        EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg, .on = moved);
        return;
    }
    const GuiPaneTable *const right = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window);
    if ((right != EMBED_NULL) && EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.right,
                                            .x = args->input->x, .y = args->input->y))
    {
        const int moved =
            EMBED_CALL(gui_pane.wheel, GuiPaneCfg, .table = right,
                       .pane_number = EMBED_CALL(window_right_pane_number, GuiWindowCtx, .window_read = window),
                       .frame = &window->frame, .rows = args->input->rows);
        EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg, .on = moved);
        return;
    }
    // Over the tabs row, the row moves along its side_menu, GUI_TABS_STEP pixels a row of a notch. A turn toward the
    // reader and the sideways wheel's turn to the right move it to the right. The column down the side moves down
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.tabs_row, .x = args->input->x,
                   .y = args->input->y))
    {
        const long long step = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TABS_STEP,
                                          .scale = window->frame.scale);
        const long long units = (long long)args->input->wheel_down + (long long)args->input->wheel_across;
        EMBED_CALL(window_own_tabs_slide, GuiWindowCtx,
                   .pixels = (long long)window->frame.tabs_left +
                             ((units * step * (long long)GUI_SCROLL_NOTCH_ROWS) / (long long)WHEEL_UNITS));
        return;
    }
    if (EMBED_CALL(gui_suggest.holds, GuiSuggestCfg, .x = args->input->x, .y = args->input->y))
    {
        servers_panels_wheel(&(ServersPanelsCfg){.rows = args->input->rows});
        EMBED_CALL(window_panels_take, GuiWindowCtx, .window_read = window);
        return;
    }
    // over a terminal's pane, its view
    unsigned int pane = 0u;
    if (EMBED_CALL(gui_terminal.hit, GuiTerminalCfg, .frame = &window->frame, .x = args->input->x, .y = args->input->y,
                   .index = &pane) == GUI_HIT_TERMINAL)
    {
        terminal_tabs_wheel(&(TerminalTabsCfg){.view = pane, .notches = args->input->rows});
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window_read = window_own_read());
        return;
    }
    // over the preview, its items, the view beside them led along and taken anew
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.preview, .x = args->input->x,
                   .y = args->input->y))
    {
        if (EMBED_CALL(gui_preview.wheel, GuiPreviewCfg, .frame = &window->frame, .rows = args->input->rows))
        {
            EMBED_CALL(window_view_take, GuiWindowCtx, .window_read = window_own_read(), .edited = 0);
        }
        return;
    }
    // over the view that is over the editor, its rows
    if (EMBED_CALL(window_work.wheel, WorkCfg, .work = gui_work.here(), .frame = &window->frame, .x = args->input->x,
                   .y = args->input->y, .rows = args->input->rows))
    {
        gui_redraw.owe();
        return;
    }
    const char *const key = gui_frames.displayed_key();
    if ((key != EMBED_NULL) && (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.editor,
                                           .x = args->input->x, .y = args->input->y) ||
                                EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.map,
                                           .x = args->input->x, .y = args->input->y)))
    {
        // a change on display within its settle time stops the wheel, and the text stays under it
        if (!EMBED_CALL(gui_change_peek.settled, GuiChangePeekCfg, .x = 0))
        {
            return;
        }
        EMBED_CALL(window_panels_hide, GuiWindowCtx, .window_read = window);
        // The wheel's turn, a part of a notch retained, moves where the scroll goes by GUI_SCROLL_NOTCH_ROWS lines a
        // notch. With Shift down, or on the sideways wheel, it moves across
        int line = 0;
        float cell = 0.0f;
        EMBED_CALL(window_scroll_units, GuiWindowCtx, .window_read = window, .line_out = &line, .cell_out = &cell);
        const double notch = (double)GUI_SCROLL_NOTCH_ROWS * (double)line / (double)WHEEL_UNITS;
        const int sideways = (args->input->mods & MOD_SHIFT) != 0u;
        const double down = sideways ? 0.0 : (double)args->input->wheel_down * notch;
        const double across =
            ((double)args->input->wheel_across + (sideways ? (double)args->input->wheel_down : 0.0)) * notch;
        EMBED_CALL(gui_scroll.wheel, GuiScrollCfg, .line = line, .cell = cell, .columns = gui_given.state()->columns,
                   .down = down, .across = across, .on = sideways);
        EMBED_CALL(window_scroll_damage, GuiWindowCtx, .window_read = window);
    }
}

// The tip for the button the pointer at x, y is on, read from `hit`. A tool's label and keys go over its button, and a
// control's name over it. The terminal's new and split buttons and a terminal tab's close show theirs at the pointer.
// No tip shows elsewhere. The controls are on no hit, and this asks for their rectangles
static int window_tip_point(const GuiWindowCtx *args)
{
    static const char *const s_control_labels[WINDOW_CONTROLS] = {"window.minimize", "window.maximize", "window.close"};
    const WindowWindow *const window = args->window_read;
    const WindowFrame *const frame = &window->frame;
    const GuiWindowHit *const hit = args->hit;
    const char *label = EMBED_NULL;
    const char *keys = EMBED_NULL;
    Rect anchor = {args->x, args->y, 1, 1};
    int beside = 0;
    const unsigned int control =
        EMBED_CALL(window_controls.hit, ControlsCfg, .frame = frame, .x = args->x, .y = args->y);
    if ((hit->hit == GUI_HIT_TOOL) && (hit->index < cli_view_tools_count))
    {
        // a side_menu tool's tip is at its right, off the side_menu, where it covers no tool
        label = command_line_message(cli_view_tools[hit->index].label);
        keys = EMBED_CALL(window_command_keys, GuiWindowCtx, .name = cli_view_tools[hit->index].command);
        anchor = EMBED_CALL(window_side_menu.button, SideMenuCfg,
                            .side_menu_read = &gui_chrome_record.state()->side_menu, .frame = frame, .at = hit->index);
        beside = 1;
    }
    else if ((hit->hit == GUI_HIT_BAR_TOOL) && (window_own_top_tool(hit->index) != EMBED_NULL))
    {
        label = command_line_message(window_own_top_tool(hit->index)->label);
        keys = EMBED_CALL(window_command_keys, GuiWindowCtx, .name = window_own_top_tool(hit->index)->name);
        anchor = EMBED_CALL(window_top_menu.tool_rect, TopMenuCfg, .frame = frame, .which = hit->index);
    }
    else if (hit->hit == GUI_HIT_READER_TOOL)
    {
        // the reader's button's label and keys, whose texts last while the reader's menus do
        CommandLineItem item;
        const char *icon = EMBED_NULL;
        if (EMBED_CALL(reader_menus.toolbar_item, ReaderMenusCfg, .at = hit->index, .item = &item, .icon_out = &icon))
        {
            label = item.label;
            keys = item.keys;
            anchor = EMBED_CALL(gui_reader_bar.button, GuiReaderBarCfg, .frame = frame, .at = hit->index);
        }
    }
    else if (control < WINDOW_CONTROLS)
    {
        label = command_line_message(s_control_labels[control]);
        anchor = EMBED_CALL(window_controls.rect, ControlsCfg, .frame = frame, .which = control);
    }
    else if (hit->hit == GUI_HIT_WORDMARK)
    {
        label = "orior";
        anchor =
            EMBED_CALL(wordmark_frame.logo_square, WordmarkFrameCfg, .frame = frame, .now_ms = clock_milliseconds());
    }
    else if ((hit->hit == GUI_HIT_TERMINAL_NEW) || (hit->hit == GUI_HIT_TERMINAL_SPLIT))
    {
        // the label and keys of the catalog row of the button's command
        CommandLineItem item;
        if (menus_named(
                &(MenusCfg){.name = (hit->hit == GUI_HIT_TERMINAL_NEW) ? TERMINAL_NEW_COMMAND : TERMINAL_SPLIT_COMMAND,
                            .item = &item}))
        {
            label = command_line_message(item.label);
            keys = item.keys;
        }
    }
    else if (hit->hit == GUI_HIT_TERMINAL_TAB_CLOSE)
    {
        label = command_line_message("window-notice.close-terminal-tip");
    }
    return EMBED_CALL(tip_pointer.point, TipPointCfg, .label = label, .keys = keys, .anchor = anchor, .beside = beside,
                      .time_ms = clock_milliseconds());
}

// The keys go to what the pointer moved onto, as the focus follows it. The editor and its gutter take them, and a
// terminal's screen takes them. A pane's rows take them from both. The rest of the window leaves them where they are
static void window_focus_follow(const GuiWindowCtx *args)
{
    const unsigned int hit = args->hit->hit;
    const unsigned int terminal_hit = EMBED_CALL(window_terminal_hit, GuiWindowCtx, .hit = args->hit);
    const int editor = (hit == GUI_HIT_EDITOR) || (hit == GUI_HIT_GUTTER);
    const int pane = (hit == GUI_HIT_PANE_ROW) || (hit == GUI_HIT_FOOT_ROW) || (hit == GUI_HIT_DEFINITIONS_ROW) ||
                     (hit == GUI_HIT_RIGHT_ROW);
    if ((terminal_hit != TERMINAL_HIT_PANE) && !editor && !pane)
    {
        return;
    }
    if (terminal_tabs_keys_follow(&(TerminalTabsPressCfg){.hit = terminal_hit, .index = args->hit->index}))
    {
        EMBED_CALL(window_own_terminal, GuiWindowCtx);
    }
    if (editor != gui_caret.state()->editing)
    {
        EMBED_CALL(window_own_editing, GuiWindowCtx, .on = editor);
    }
}

void window_move(const InputHandlerCfg *args)
{
    const WindowWindow *const window = args->window;
    // the autoscroll reads the pointer's place at each move, and the next frame scrolls by its distance
    if (gui_scroll.state()->autoscroll)
    {
        EMBED_CALL(gui_autoscroll.move, GuiScrollCfg, .x = args->input->x, .y = args->input->y);
        return;
    }
    if (window_bars.dragged() == WINDOW_BARS_TABS)
    {
        EMBED_CALL(window_tabs_bar_drag, GuiWindowCtx, .window_read = window, .x = args->input->x, .y = args->input->y);
        return;
    }
    if (window_bars.dragged() != WINDOW_BARS_NONE)
    {
        EMBED_CALL(window_editor_bar_drag, GuiWindowCtx, .window_read = window, .x = args->input->x,
                   .y = args->input->y);
        return;
    }
    if (gui_press.state()->grip == GUI_PRESS_GRIP_TERMINAL)
    {
        EMBED_CALL(window_terminal_drag, GuiWindowCtx, .window_read = window, .y = args->input->y);
        return;
    }
    if (gui_press.state()->grip == GUI_PRESS_GRIP_PREVIEW)
    {
        EMBED_CALL(window_own_preview_drag, GuiWindowCtx, .x = args->input->x);
        return;
    }
    // a press that holds a view of the work gives it each move, as the drag of a bone in the skeleton editor
    if (gui_press.state()->work_dragged)
    {
        const unsigned int answer =
            EMBED_CALL(window_work.moved, WorkCfg, .work = gui_work.here(), .frame = &window->frame,
                       .x = args->input->x, .y = args->input->y, .mods = args->input->mods);
        if ((answer == WORK_CURSOR) || (answer == WORK_EDITED))
        {
            EMBED_CALL(window_view_take, GuiWindowCtx, .window_read = window_own_read(),
                       .edited = answer == WORK_EDITED);
            gui_redraw.owe();
        }
        return;
    }
    // a drag that began in a terminal's pane goes on with its choice in it, the pointer clamped to its rows and columns
    if (gui_press.state()->terminal_dragged != 0u)
    {
        GuiWindowHit moved = {GUI_HIT_TERMINAL, 0u, gui_press.state()->terminal_dragged - 1u, 0ULL, 0ULL};
        if (EMBED_CALL(gui_terminal.cell_at, GuiTerminalCfg, .frame = &window->frame, .view = moved.index,
                       .x = args->input->x, .y = args->input->y, .row = &moved.row, .column = &moved.column) &&
            ((moved.row != gui_press.state()->moved.row) || (moved.column != gui_press.state()->moved.column)))
        {
            EMBED_CALL(gui_press.over, GuiPressCfg, .hit = &moved);
            const TerminalTabsPressCfg pointed = {TERMINAL_HIT_PANE,         moved.index, moved.row, moved.column,
                                                  gui_press.state()->clicks, 0,           0};
            if (terminal_tabs_pointer(&pointed))
            {
                EMBED_CALL(window_terminal_take, GuiWindowCtx, .window_read = window_own_read());
            }
        }
        return;
    }
    // The claim, the strip's marks and the side pane's waits follow the pointer. The side pane's preview that the
    // pointer left goes back
    const unsigned long long now_ms = clock_milliseconds();
    const unsigned int chrome =
        EMBED_CALL(window_own_chrome_move, GuiWindowCtx, .x = args->input->x, .y = args->input->y, .time_ms = now_ms);
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg, .on = ((chrome & WINDOW_CHROME_OWED) != 0u));
    if ((chrome & WINDOW_CHROME_SIDES) != 0u)
    {
        EMBED_CALL(window_own_sides_positioned, GuiWindowCtx);
    }
    // the marks the pointer leaves on the menu bar's titles are the window's own
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg,
               .on = EMBED_CALL(gui_chrome_menubar.move, WindowMenubarGlyphsFrameXCfg, .frame = &window->frame,
                                .x = args->input->x, .y = args->input->y));
    const GuiPaneTable *const table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window);
    const int pane_moved =
        (table != EMBED_NULL) &&
        EMBED_CALL(gui_pane.move, GuiPaneCfg, .table = table,
                   .pane_number = EMBED_CALL(window_pane_number, GuiWindowCtx, .window_read = window),
                   .frame = &window->frame, .x = args->input->x, .y = args->input->y);
    const GuiPaneTable *const foot = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window);
    const int foot_moved =
        (foot != EMBED_NULL) &&
        EMBED_CALL(gui_pane.move, GuiPaneCfg, .table = foot,
                   .pane_number = EMBED_CALL(window_foot_pane_number, GuiWindowCtx, .window_read = window),
                   .frame = &window->frame, .x = args->input->x, .y = args->input->y);
    const GuiPaneTable *const definitions = EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = window);
    const int definitions_moved =
        (definitions != EMBED_NULL) &&
        EMBED_CALL(gui_pane.move, GuiPaneCfg, .table = definitions, .pane_number = GUI_PANE_DEFINITIONS,
                   .frame = &window->frame, .x = args->input->x, .y = args->input->y);
    const GuiPaneTable *const right = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window);
    const int right_moved =
        (right != EMBED_NULL) &&
        EMBED_CALL(gui_pane.move, GuiPaneCfg, .table = right,
                   .pane_number = EMBED_CALL(window_right_pane_number, GuiWindowCtx, .window_read = window),
                   .frame = &window->frame, .x = args->input->x, .y = args->input->y);
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg, .on = pane_moved || foot_moved || definitions_moved || right_moved);
    // the slider dragged goes to the part of the text it is over, as a press on the map does
    unsigned long long top = 0ULL;
    if (EMBED_CALL(gui_minimap_position_scale.drag, GuiMinimapPositionScaleCfg, .y = args->input->y, .top = &top))
    {
        if ((EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame != EMBED_NULL) &&
            (top != EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame->top))
        {
            GuiWindowHit dragged = {GUI_HIT_MAP, 0u, 0u, top, 0ULL};
            EMBED_CALL(window_view_scroll, GuiWindowCtx, .window_read = window, .hit = &dragged);
        }
        return;
    }
    GuiWindowHit moved = {WINDOW_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = window, .x = args->input->x, .y = args->input->y,
               .hit = &moved);
    // A gripped column line follows the pointer across the editor's cells. The column before it is as wide as the
    // cells from its offset to the pointer, one at the least
    if (gui_press.state()->column_drag != 0u)
    {
        const ViewFrame *const frame = EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame;
        if ((moved.hit == GUI_HIT_EDITOR) && (frame != EMBED_NULL) && (frame->table != 0u) &&
            (gui_press.state()->column_drag <= frame->column_count))
        {
            const unsigned long long from = frame->column_offset[gui_press.state()->column_drag - 1u];
            const unsigned long long width = (moved.column > from) ? moved.column - from : 1ULL;
            // a column's width in cells is far inside what an unsigned int represents
            const ViewInput sized = {
                .type = VIEW_COLUMN, .column = gui_press.state()->column_drag - 1u, .columns = (unsigned int)width};
            EMBED_CALL(window_view_input, GuiWindowCtx, .window_read = window, .view_input = &sized, .edited = 0);
        }
        return;
    }
    // the tip follows the button the pointer is on, before the hit's own test, as the controls share one hit
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg,
               .on = EMBED_CALL(window_tip_point, GuiWindowCtx, .window_read = window, .hit = &moved,
                                .x = args->input->x, .y = args->input->y));
    // a pointer that moved on no cell and no row brings nothing new
    if ((moved.hit == gui_press.state()->moved.hit) && (moved.level == gui_press.state()->moved.level) &&
        (moved.index == gui_press.state()->moved.index) && (moved.row == gui_press.state()->moved.row) &&
        (moved.column == gui_press.state()->moved.column))
    {
        return;
    }
    EMBED_CALL(gui_press.over, GuiPressCfg, .hit = &moved);
    // where the keys follow the pointer, they go to what it moved onto while no button holds a drag or a menu is open
    if (gui_switches.state()->focus_follows && !gui_press.state()->dragging && (menus_levels() == 0u))
    {
        EMBED_CALL(window_focus_follow, GuiWindowCtx, .window_read = window, .hit = &moved);
    }
    // the bar's tool the pointer is on lights
    const unsigned int top_menu_tool = (moved.hit == GUI_HIT_BAR_TOOL) ? moved.index : TOP_MENU_TOOL_NONE;
    if (top_menu_tool != gui_chrome_record.state()->top_menu_tool_pointed)
    {
        EMBED_CALL(gui_chrome_set.top_tool_pointed, GuiChromeCfg, .value = top_menu_tool);
        gui_redraw.owe();
    }
    // and so does the reader's toolbar's button. Its index is a button among the items, which an int counts
    const int reader_tool = (moved.hit == GUI_HIT_READER_TOOL) ? (int)moved.index : -1;
    if (reader_tool != window->reader_bar_pointed)
    {
        EMBED_CALL(window_own_reader_bar_point, GuiWindowCtx, .x = reader_tool);
        gui_redraw.owe();
    }
    // the menus mark the title or the row the pointer moved onto
    if (moved.hit == WINDOW_HIT_MENU_TITLE)
    {
        menus_title_move(&(MenusCfg){.at = moved.index});
        EMBED_CALL(window_own_menus_positioned, GuiWindowCtx);
    }
    else if (moved.hit == WINDOW_HIT_MENU_ROW)
    {
        menus_row_move(&(MenusCfg){.level = moved.level, .at = moved.index});
        EMBED_CALL(window_own_menus_positioned, GuiWindowCtx);
    }
    // a drag in the editor chooses in it; else the panels follow the pointer
    if (gui_press.state()->dragging)
    {
        const ViewInput pointed = {.type = VIEW_POINTER,
                                   .pointer = VIEW_POINTER_MOVED,
                                   .row = moved.row,
                                   .column = moved.column,
                                   .clicks = gui_press.state()->clicks,
                                   .gutter = moved.hit == GUI_HIT_GUTTER};
        EMBED_CALL(window_view_input, GuiWindowCtx, .window_read = window, .view_input = &pointed, .edited = 0);
        return;
    }
    const ServersPanelsPointerCfg pointer = {moved.hit == GUI_HIT_EDITOR, moved.row, moved.column,
                                             moved.hit == GUI_HIT_HOVER_BOX};
    servers_panels_pointer(&pointer);
    EMBED_CALL(window_panels_take, GuiWindowCtx, .window_read = window);
}

void window_leave(const InputHandlerCfg *args)
{
    const WindowWindow *const window = args->window;
    // the window's own pointer, while a test moves it, does not leave with the system's cursor
    if (window_hands.state()->own)
    {
        return;
    }
    EMBED_CALL(window_tip_cleared, GuiWindowCtx, .window_read = window);
    EMBED_CALL(gui_chrome.leave, WindowChromeCfg, .frame_read = &window->frame, .time_ms = clock_milliseconds());
    gui_redraw.owe();
}
