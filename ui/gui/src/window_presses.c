// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_presses.c: a press of each button on the window's parts, and its release (window_presses.h)
#include "window_presses.h"
#include "gui_chrome.h"
#include "gui_frames.h"
#include "gui_tab_beads.h"
#include "gui_work.h"
#include "window_bars.h"
#include "window_commands.h"
#include "window_file_opens.h"
#include "window_frame.h"
#include "window_hits.h"
#include "window_item_states.h"
#include "window_menu_choices.h"
#include "window_own.h"
#include "window_results.h"
#include "window_scrolls.h"
#include "window_view_frames.h"
#include "window_view_inputs.h"

static void window_group_press(const GuiWindowCtx *args)
{
    char group[VIEW_GROUP];
    if (view_group_at(&(ViewAtCfg){.at = args->at, .group_out = group}) && (group[0] != '\0'))
    {
        const char *const words[1] = {group};
        int answer = 0;
        (void)cli_tab_commands_command(&(CliViewCommandsCfg){
            .name = "group-fold", .words = words, .count = 1u, .root = command_line_root(), .ran_out = &answer});
        gui_redraw.owe();
    }
}

// The control `at` of the change peek pressed. Revert writes the CLI's edits into the view displayed as one step and
// closes the peek. The change before or after comes on display with the cursor on its first line. Close closes it, and
// a press on the box off its controls does nothing
static void window_change_peek_pressed(const GuiWindowCtx *args)
{
    const char *const key = gui_frames.displayed_key();
    gui_redraw.owe();
    if ((args->at == GUI_CHANGE_PEEK_REVERT) && (key != EMBED_NULL))
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        if (!cli_change_shown_revert(key, &err_msg) && (mmgr_line_finish(&err_msg) != 0ULL))
        {
            notice_post(&(NoticesCfg){.text = why, .failed = 1});
        }
        EMBED_CALL(window_view_take, GuiWindowCtx, .window_read = window_own_read(), .edited = 1);
        return;
    }
    if ((args->at == GUI_CHANGE_PEEK_PREVIOUS) || (args->at == GUI_CHANGE_PEEK_NEXT))
    {
        (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window_read = window_own_read(),
                         .name = (args->at == GUI_CHANGE_PEEK_NEXT) ? "next-change" : "previous-change");
        return;
    }
    if (args->at == GUI_CHANGE_PEEK_CLOSE)
    {
        cli_change_shown_close();
    }
}

// A press on the gutter's row `hit` at its marks' column shows the change of the row's line. Returns 1, or 0 where the
// press is off the column or the line is in no change
static int window_change_mark_pressed(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const char *const key = gui_frames.displayed_key();
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
    const float cell = EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .size = size);
    const int text_x = window->frame.editor.x + EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg,
                                                           .cell = cell, .scale = window->frame.scale);
    unsigned long long line = 0ULL;
    unsigned long long col = 0ULL;
    return (key != EMBED_NULL) &&
           EMBED_CALL(gui_gutter.mark_hit, GuiGutterCfg, .x = args->hit->x, .text_x = text_x,
                      .scale = window->frame.scale) &&
           EMBED_CALL(view_row.position_at, ViewRowCfg, .key = key, .row = args->hit->row, .column = 0ULL,
                      .line = &line, .col = &col) &&
           cli_change_shown_at(key, line);
}

// The table of the pane that the row or the action at `hit` is in, with that pane's number into `pane_number_out`. It
// is the foot panel's for a hit of the foot, the right side's for a hit of the right, and else the side's
EMBED_INLINE const GuiPaneTable *window_hit_pane(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const unsigned int hit = args->hit->hit;
    if ((hit == GUI_HIT_FOOT_ROW) || (hit == GUI_HIT_FOOT_ACTION))
    {
        *args->pane_number_out = EMBED_CALL(window_foot_pane_number, GuiWindowCtx, .window_read = window);
        return EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window);
    }
    if ((hit == GUI_HIT_RIGHT_ROW) || (hit == GUI_HIT_RIGHT_ACTION))
    {
        *args->pane_number_out = EMBED_CALL(window_right_pane_number, GuiWindowCtx, .window_read = window);
        return EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window);
    }
    *args->pane_number_out = EMBED_CALL(window_pane_number, GuiWindowCtx, .window_read = window);
    return EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window);
}

// A press on what the window's layout found under it at `hit`, `on` where Shift is down. It goes to the menus, the
// panels, the status bar, the terminal, and else the part it is on
static void window_pressed(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const GuiWindowHit *const hit = args->hit;
    notices_pointer();
    if (hit->hit == WINDOW_HIT_MENU_TITLE)
    {
        menus_title_press(&(MenusCfg){.at = hit->index});
        EMBED_CALL(window_own_menus_positioned, GuiWindowCtx);
        return;
    }
    if (hit->hit == WINDOW_HIT_MENU_ROW)
    {
        CommandLineItem chosen;
        const int chose = (hit->level < menus_levels()) &&
                          menus_row_press(&(MenusCfg){.level = hit->level, .at = hit->index, .chosen = &chosen});
        EMBED_CALL(window_menu_chosen, GuiWindowCtx, .window_read = window, .on = chose, .item = &chosen);
        return;
    }
    // a press on neither closes every menu open
    EMBED_CALL(window_menus_close, GuiWindowCtx, .window_read = window);
    switch (hit->hit)
    {
    case GUI_HIT_SUGGEST_LIST:
    case GUI_HIT_HOVER_BOX:
    case GUI_HIT_SIGNATURE_BOX:
        return;
    case GUI_HIT_SUGGEST_ROW:
        servers_panels_accept(&(ServersPanelsCfg){.at = hit->index});
        EMBED_CALL(window_panels_take, GuiWindowCtx, .window_read = window);
        EMBED_CALL(window_view_take, GuiWindowCtx, .window_read = window_own_read(), .edited = 1);
        return;
    case WINDOW_HIT_STATUS_NOTICE:
    case WINDOW_HIT_STATUS_SILENCE:
    case WINDOW_HIT_STATUS_FOCUS:
        notices_press(&(NoticesCfg){.part = NOTICES_PRESS_NOTICE + (hit->hit - WINDOW_HIT_STATUS_NOTICE)});
        gui_redraw.owe();
        return;
    case GUI_HIT_CHANGE_PEEK:
        EMBED_CALL(window_change_peek_pressed, GuiWindowCtx, .window_read = window, .at = hit->index);
        return;
    case GUI_HIT_REFERENCE_PEEK: {
        // the chosen result opened in the editor where the press opens it
        GuiPaneOpen open = {EMBED_NULL, {0ULL, 0ULL}, 0, 0};
        if (EMBED_CALL(gui_reference_peek.press, GuiReferencePeekCfg, .action = hit->level, .row = hit->index,
                       .open_out = &open) == GUI_REFERENCE_PEEK_OPEN)
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window_read = window_own_read(), .name = open.path,
                       .place = &open.place);
        }
        gui_redraw.owe();
        return;
    }
    case GUI_HIT_STATUS_CRUMB:
        // what is beside the crumb opened as a menu at the crumb
        if (EMBED_CALL(cli_crumbs.menu, CliCrumbsCfg, .at = hit->index, .root = command_line_root()))
        {
            const Rect crumb = EMBED_CALL(gui_crumbs.place, GuiCrumbsCfg, .index = hit->index);
            menus_own_open(&(MenusCfg){
                .rows = EMBED_NULL, .count = menus_own_count(), .place = MENU_PLACE_POINT, .x = crumb.x, .y = crumb.y});
            EMBED_CALL(window_own_menus_positioned, GuiWindowCtx);
        }
        return;
    default:
        break;
    }
    EMBED_CALL(window_panels_hide, GuiWindowCtx, .window_read = window);
    // a press on the terminal is the terminal's; one elsewhere takes the keys from it
    const unsigned int terminal_hit = EMBED_CALL(window_terminal_hit, GuiWindowCtx, .hit = (GuiWindowHit *)hit);
    if ((terminal_hit != 0u) || gui_terminal.state()->panel.keys)
    {
        const TerminalTabsPressCfg pressed = {
            terminal_hit, hit->index, hit->row, hit->column, gui_press.state()->clicks, args->on, 0};
        terminal_tabs_press(&pressed);
        EMBED_CALL(window_own_terminal, GuiWindowCtx);
    }
    if (terminal_hit != 0u)
    {
        return;
    }
    switch (hit->hit)
    {
    case GUI_HIT_WORDMARK: {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        (void)EMBED_CALL(report_err_msg.open_page, ReportErrMsgCfg, .url = GUI_WINDOW_REPOSITORY, .err_msg = &err_msg);
        break;
    }
    case GUI_HIT_TOOL:
        EMBED_CALL(window_own_tool_toggle, GuiWindowCtx, .at = hit->index);
        break;
    case GUI_HIT_BAR_TOOL:
        // the place of a tool of the bar is far inside what an int represents
        EMBED_CALL(gui_chrome.top_tool_press, WindowChromeCfg, .at = (int)hit->index, .time_ms = clock_milliseconds());
        EMBED_CALL(window_bar_tool_pressed, GuiWindowCtx, .window_read = window_own_read(), .at = hit->index);
        break;
    case GUI_HIT_READER_TOOL: {
        // the reader's button runs its item as a menu's row does, where the reader can choose it now
        CommandLineItem item;
        const char *icon = EMBED_NULL;
        if (EMBED_CALL(reader_menus.toolbar_item, ReaderMenusCfg, .at = hit->index, .item = &item, .icon_out = &icon) &&
            !item.line && !window_item_disabled(&item))
        {
            EMBED_CALL(window_menu_chosen, GuiWindowCtx, .window_read = window, .item = &item, .on = 1);
        }
        gui_redraw.owe();
        break;
    }
    case GUI_HIT_PANE_ACTION:
    case GUI_HIT_FOOT_ACTION:
    case GUI_HIT_RIGHT_ACTION: {
        // the pane head's action run, and a run of the tree's code saves every view first. The call reads the hit
        // and does not change it
        unsigned int pane_number = 0u;
        const GuiPaneTable *const table = EMBED_CALL(window_hit_pane, GuiWindowCtx, .window_read = window,
                                                     .hit = (GuiWindowHit *)hit, .pane_number_out = &pane_number);
        EMBED_CALL(window_own_editing, GuiWindowCtx, .on = 0);
        EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane_number = pane_number, .which = hit->index,
                   .root = command_line_root(), .save_all = window_own_save_all, .file_reread = window_file_reread,
                   .command_run = window_pane_command);
        gui_redraw.owe();
        break;
    }
    case GUI_HIT_DEFINITIONS_ACTION:
        // the Definitions pane's head action run: its field takes the keys, or Write runs its command
        EMBED_CALL(window_own_editing, GuiWindowCtx, .on = 0);
        EMBED_CALL(gui_pane.action, GuiPaneCfg,
                   .table = EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = window),
                   .pane_number = GUI_PANE_DEFINITIONS, .which = hit->index, .root = command_line_root(),
                   .save_all = window_own_save_all, .file_reread = window_file_reread,
                   .command_run = window_pane_command);
        gui_redraw.owe();
        break;
    case GUI_HIT_PANE_ROW:
    case GUI_HIT_FOOT_ROW:
    case GUI_HIT_RIGHT_ROW: {
        // the pane's row pressed: the file it opens, where it opens one. The call reads the hit and does not change it
        unsigned int pane_number = 0u;
        const GuiPaneTable *const table = EMBED_CALL(window_hit_pane, GuiWindowCtx, .window_read = window,
                                                     .hit = (GuiWindowHit *)hit, .pane_number_out = &pane_number);
        EMBED_CALL(window_own_editing, GuiWindowCtx, .on = 0);
        GuiPaneOpen open = {EMBED_NULL, {0ULL, 0ULL}, 0, 0};
        if (EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = hit->index, .frame = &window->frame,
                       .pane_number = pane_number, .x = hit->x, .y = hit->y, .root = command_line_root(),
                       .open_out = &open))
        {
            EMBED_CALL(window_pane_opened, GuiWindowCtx, .window_read = window_own_read(), .open = &open);
        }
        gui_redraw.owe();
        break;
    }
    case GUI_HIT_DEFINITIONS_ROW: {
        // the Definitions pane's row pressed: the file and the line it opens
        EMBED_CALL(window_own_editing, GuiWindowCtx, .on = 0);
        GuiPaneOpen open = {EMBED_NULL, {0ULL, 0ULL}, 0, 0};
        if (EMBED_CALL(gui_pane.press, GuiPaneCfg,
                       .table = EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = window),
                       .row = hit->index, .frame = &window->frame, .pane_number = GUI_PANE_DEFINITIONS, .x = hit->x,
                       .y = hit->y, .root = command_line_root(), .open_out = &open))
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window_read = window_own_read(), .name = open.path,
                       .place = open.placed ? &open.place : EMBED_NULL);
        }
        gui_redraw.owe();
        break;
    }
    case GUI_HIT_TAB:
        EMBED_CALL(window_tab_show, GuiWindowCtx, .window_read = window, .at = hit->index);
        EMBED_CALL(gui_tab_beads.press, GuiTabBeadsCfg, .at = hit->index);
        break;
    case GUI_HIT_TAB_CLOSE:
        cli_tab_commands_close(hit->index);
        EMBED_CALL(window_tab_wish_done, GuiWindowCtx, .window_read = window);
        gui_redraw.owe();
        break;
    case GUI_HIT_TAB_GROUP:
        EMBED_CALL(window_group_press, GuiWindowCtx, .window_read = window, .at = hit->index);
        break;
    case GUI_HIT_WORK: {
        // a press that opens a menu, as the notebook's kernel text does, places the menu where it now is
        const unsigned int levels = menus_levels();
        const int answer = EMBED_CALL(window_work.press, WorkCfg, .work = gui_work.here(), .frame = &window->frame,
                                      .index = hit->index, .x = hit->x, .y = hit->y, .mods = args->input->mods,
                                      .clicks = gui_press.state()->clicks, .command_run = window_pane_command);
        // the press holds the view until the release: each move goes to it. A view that moved the cursor of the tab's
        // view, or changed its text, has the view taken anew
        EMBED_CALL(gui_press.work_hold, GuiPressCfg, .right = 0);
        if ((answer == (int)WORK_CURSOR) || (answer == (int)WORK_EDITED))
        {
            EMBED_CALL(window_view_take, GuiWindowCtx, .window_read = window_own_read(),
                       .edited = answer == (int)WORK_EDITED);
        }
        if (menus_levels() != levels)
        {
            EMBED_CALL(window_own_menus_positioned, GuiWindowCtx);
        }
        // a press on a review's row goes to the row's file at its line
        char went[PATH_MAX_LEN];
        unsigned int line = 0u;
        if (gui_reviewview_went(went, &line))
        {
            const Position place = {line, 0ULL};
            EMBED_CALL(window_file_open, GuiWindowCtx, .window_read = window_own_read(), .name = went, .place = &place);
        }
        gui_redraw.owe();
        break;
    }
    case GUI_HIT_PREVIEW: {
        // a link pressed: a file of the tree opened, or a place of the preview already scrolled to, the view it led
        // taken anew
        CliPreviewOpen open;
        const unsigned int target = EMBED_CALL(gui_preview.press, GuiPreviewCfg, .frame = &window->frame, .x = hit->x,
                                               .y = hit->y, .open_out = &open);
        if (target == CLI_PREVIEW_OPEN_FILE)
        {
            const Position place = {open.line, 0ULL};
            EMBED_CALL(window_file_open, GuiWindowCtx, .window_read = window_own_read(), .name = open.path,
                       .place = open.placed ? &place : EMBED_NULL);
        }
        else if (target == CLI_PREVIEW_OPEN_PLACE)
        {
            EMBED_CALL(window_view_take, GuiWindowCtx, .window_read = window_own_read(), .edited = 0);
        }
        gui_redraw.owe();
        break;
    }
    case GUI_HIT_MAP:
    case GUI_HIT_STICKY:
        // a sticky row pressed puts its line at the view's top
        EMBED_CALL(window_view_scroll, GuiWindowCtx, .window_read = window, .hit = (GuiWindowHit *)hit);
        break;
    case GUI_HIT_EDITOR:
    case GUI_HIT_GUTTER: {
        EMBED_CALL(window_own_editing, GuiWindowCtx, .on = 1);
        // a press on a table's column line grips it: the drag that follows sets the width of the column before it
        const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                           .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
        const float cell = EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .size = size);
        const unsigned int column =
            (hit->hit == GUI_HIT_EDITOR)
                ? EMBED_CALL(gui_editor_position_cell_scale.column_edge, GuiEditorPositionCellScaleCfg,
                             .place = window->frame.editor, .cell = cell, .scale = window->frame.scale, .x = hit->x,
                             .y = hit->y)
                : 0u;
        EMBED_CALL(gui_press.column, GuiPressCfg, .column = column);
        if (column != 0u)
        {
            break;
        }
        // a press on a row's change mark shows its change
        if ((hit->hit == GUI_HIT_GUTTER) &&
            EMBED_CALL(window_change_mark_pressed, GuiWindowCtx, .window_read = window, .hit = (GuiWindowHit *)hit))
        {
            gui_redraw.owe();
            break;
        }
        // Alt down with the press adds a cursor there, where the press comes with its input
        const ViewInput pointed = {.type = VIEW_POINTER,
                                   .pointer = VIEW_POINTER_DOWN,
                                   .row = hit->row,
                                   .column = hit->column,
                                   .clicks = gui_press.state()->clicks,
                                   .shift = args->on,
                                   .gutter = hit->hit == GUI_HIT_GUTTER,
                                   .alt = (args->input != EMBED_NULL) && ((args->input->mods & MOD_ALT) != 0u)};
        EMBED_CALL(window_view_input, GuiWindowCtx, .window_read = window, .view_input = &pointed, .edited = 0);
        break;
    }
    default:
        break;
    }
}

// A press of the right button on a view of the work that takes it, as the plot of the Graph does. The press holds the
// view until the release of the right button, and the menu of the press goes nowhere. Elsewhere the menu comes
static void window_work_right_press(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    (void)gui_press.menu_take();
    if (gui_press.state()->work_dragged)
    {
        return;
    }
    GuiWindowHit pressed = {WINDOW_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = window, .x = args->input->x, .y = args->input->y,
               .hit = &pressed);
    if (pressed.hit != GUI_HIT_WORK)
    {
        return;
    }
    const unsigned int answer =
        EMBED_CALL(window_work.right_press, WorkCfg, .work = gui_work.here(), .frame = &window->frame,
                   .index = pressed.index, .x = pressed.x, .y = pressed.y, .mods = args->input->mods, .clicks = 1u);
    if (answer == WORK_PASSED)
    {
        return;
    }
    EMBED_CALL(gui_press.work_hold, GuiPressCfg, .right = 1);
    if ((answer == WORK_CURSOR) || (answer == WORK_EDITED))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window_read = window_own_read(), .edited = answer == WORK_EDITED);
    }
    gui_redraw.owe();
}

// A press of the middle button. On an editor's tab it closes the tab. On a terminal's tab it ends the tab's shell and
// closes the tab, each as its × does. In the editor's text or gutter it starts the autoscroll, and elsewhere it does
// nothing
static void window_middle_press(const GuiWindowCtx *args)
{
    GuiWindowHit pressed = {WINDOW_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = args->window_read, .x = args->x, .y = args->y,
               .hit = &pressed);
    // the minimap is the text's too: a middle press on the part of it that shows starts the autoscroll
    const Rect map = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->window_read->frame.map_whole,
                                .other = args->window_read->frame.map);
    const int on_map = (pressed.hit == WINDOW_HIT_NONE) &&
                       EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = map, .x = args->x, .y = args->y);
    if ((pressed.hit == GUI_HIT_EDITOR) || (pressed.hit == GUI_HIT_GUTTER) || on_map)
    {
        EMBED_CALL(gui_autoscroll.start, GuiScrollCfg, .x = args->x, .y = args->y);
    }
    else if ((pressed.hit == GUI_HIT_TAB) || (pressed.hit == GUI_HIT_TAB_CLOSE))
    {
        pressed.hit = GUI_HIT_TAB_CLOSE;
        EMBED_CALL(window_pressed, GuiWindowCtx, .window_read = args->window_read, .hit = &pressed, .on = 0);
    }
    else if (pressed.hit == GUI_HIT_TERMINAL_TAB)
    {
        pressed.hit = GUI_HIT_TERMINAL_TAB_CLOSE;
        EMBED_CALL(window_pressed, GuiWindowCtx, .window_read = args->window_read, .hit = &pressed, .on = 0);
    }
}

void window_press(const InputHandlerCfg *args)
{
    const GuiRename *const symbol_box = EMBED_CALL(gui_rename.state, GuiRenameCfg, .box = GUI_RENAME_SYMBOL);
    const GuiRename *const remote_box = EMBED_CALL(gui_rename.state, GuiRenameCfg, .box = GUI_RENAME_REMOTE);
    const GuiRename *const words_box = EMBED_CALL(gui_rename.state, GuiRenameCfg, .box = GUI_RENAME_WORDS);
    const WindowWindow *const window = args->window;
    const Input *input = args->input;
    EMBED_CALL(window_tip_cleared, GuiWindowCtx, .window_read = window);
    // the press after the one that started the autoscroll ends it, whichever button, and does nothing else
    if (gui_autoscroll.end())
    {
        return;
    }
    // A press on a row of the quick open chooses it, and the box takes a press on the rest of it. A press off the box
    // closes it, and the press goes on to what is under it
    unsigned int quick_row = 0u;
    const unsigned int quick_hit = EMBED_CALL(gui_quick.hit, GuiQuickCfg, .frame = &window->frame, .x = input->x,
                                              .y = input->y, .index_out = &quick_row);
    if (quick_hit == GUI_HIT_QUICK_ROW)
    {
        CliQuickChoice choice = {CLI_QUICK_CHOSE_NONE, "", {0ULL, 0ULL}, 0, "", ""};
        if (EMBED_CALL(gui_quick.press, GuiQuickCfg, .at = quick_row, .choice_out = &choice))
        {
            EMBED_CALL(window_quick_chosen, GuiWindowCtx, .window_read = window, .choice = &choice);
        }
        gui_redraw.owe();
        return;
    }
    if (quick_hit == GUI_HIT_QUICK_BOX)
    {
        return;
    }
    if (quick_hit == GUI_HIT_QUICK_OUTSIDE)
    {
        EMBED_CALL(cli_quick.close, CliQuickCfg, .at = 0u);
        gui_redraw.owe();
    }
    // a press off the rename box closes it; the press goes on to what is under it
    if (symbol_box->open &&
        !EMBED_CALL(gui_rename.hit, GuiRenameCfg, .box = GUI_RENAME_SYMBOL, .x = input->x, .y = input->y))
    {
        EMBED_CALL(gui_rename.close, GuiRenameCfg, .box = GUI_RENAME_SYMBOL);
        gui_redraw.owe();
    }
    if (remote_box->open &&
        !EMBED_CALL(gui_rename.hit, GuiRenameCfg, .box = GUI_RENAME_REMOTE, .x = input->x, .y = input->y))
    {
        EMBED_CALL(gui_rename.close, GuiRenameCfg, .box = GUI_RENAME_REMOTE);
        gui_redraw.owe();
    }
    if (words_box->open &&
        !EMBED_CALL(gui_rename.hit, GuiRenameCfg, .box = GUI_RENAME_WORDS, .x = input->x, .y = input->y))
    {
        EMBED_CALL(gui_rename.close, GuiRenameCfg, .box = GUI_RENAME_WORDS);
        gui_redraw.owe();
    }
    if (input->button == BUTTON_MIDDLE)
    {
        EMBED_CALL(window_middle_press, GuiWindowCtx, .window_read = window, .x = input->x, .y = input->y);
        return;
    }
    if (input->button == BUTTON_RIGHT)
    {
        EMBED_CALL(window_menus_away, GuiWindowCtx, .window_read = window, .x = input->x, .y = input->y);
        EMBED_CALL(window_work_right_press, GuiWindowCtx, .window_read = window, .input = input);
        return;
    }
    if (EMBED_CALL(window_terminal_grip, GuiWindowCtx, .window_read = window, .x = input->x, .y = input->y))
    {
        EMBED_CALL(gui_press.grip, GuiPressCfg, .grip = GUI_PRESS_GRIP_TERMINAL);
        return;
    }
    if (EMBED_CALL(window_preview_grip, GuiWindowCtx, .window_read = window, .x = input->x, .y = input->y))
    {
        EMBED_CALL(gui_press.grip, GuiPressCfg, .grip = GUI_PRESS_GRIP_PREVIEW);
        return;
    }
    // A press in the top band while the claim retains the bar away shows the bar at once, with no rest and no slide.
    // The press then goes to the bar's title under it, and not to the editor under the band. The bar displayed is lower
    // than the band, and the window reads the press at the middle of the titles' row
    Input aimed;
    if (EMBED_CALL(window_own_top_band, GuiWindowCtx, .x = input->x, .y = input->y))
    {
        gui_redraw.owe();
        if (gui_chrome_menubar.state()->titles > 0u)
        {
            const Rect row = gui_chrome_menubar.state()->title[0].rect;
            aimed = *input;
            aimed.y = (input->y < row.y) ? (row.y + (row.height / 2)) : input->y;
            input = &aimed;
        }
    }
    const unsigned int hit = EMBED_CALL(cli_window_input.hit, GuiWindowInputCfg, .window_read = window, .input = input);
    // the control's bead flattens with the press the system acts on at the release
    (void)EMBED_CALL(gui_chrome.press, WindowChromeCfg, .frame_read = &window->frame, .hit = hit, .x = input->x,
                     .y = input->y, .time_ms = clock_milliseconds());
    if (hit != HIT_CLIENT)
    {
        return;
    }
    // A press on the tabs row's scrollbar moves the row over the side_menu of tabs. A press on either of the editor's
    // scrollbars moves the view over the file's grid. Neither press goes anywhere else
    if (EMBED_CALL(window_tabs_bar_press, GuiWindowCtx, .window_read = window, .x = input->x, .y = input->y))
    {
        return;
    }
    if (!EMBED_CALL(window_work.is_open, WorkCfg, .work_read = gui_work.here()) &&
        (EMBED_CALL(window_editor_bar_press, GuiWindowCtx, .window_read = window, .on = 0, .x = input->x,
                    .y = input->y) ||
         EMBED_CALL(window_editor_bar_press, GuiWindowCtx, .window_read = window, .on = 1, .x = input->x,
                    .y = input->y)))
    {
        return;
    }
    // A press on the second split gives it the keys first. The editor then takes that half, and the press goes on to
    // the editor there
    if (!EMBED_CALL(window_work.is_open, WorkCfg, .work_read = gui_work.here()) &&
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.split, .x = input->x,
                   .y = input->y))
    {
        cli_split_commands_move();
        EMBED_CALL(window_own_split_follow, GuiWindowCtx);
    }
    GuiWindowHit pressed = {WINDOW_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = window, .x = input->x, .y = input->y, .hit = &pressed);
    // a press anywhere takes the keys from the displayed pane's field, the right pane's field and the Definitions
    // pane's field. The field's own action takes them back
    EMBED_CALL(gui_pane_record.keys_set, GuiPaneCfg,
               .pane_number = EMBED_CALL(window_pane_number, GuiWindowCtx, .window_read = window), .keys_on = 0);
    EMBED_CALL(gui_pane_record.keys_set, GuiPaneCfg,
               .pane_number = EMBED_CALL(window_right_pane_number, GuiWindowCtx, .window_read = window), .keys_on = 0);
    EMBED_CALL(gui_pane_record.keys_set, GuiPaneCfg, .pane_number = GUI_PANE_DEFINITIONS, .keys_on = 0);
    // A press on the map goes to that part of the text, and can begin the slider's drag. The top comes from what the
    // map shows
    unsigned long long top = 0ULL;
    if ((pressed.hit == WINDOW_HIT_NONE) &&
        EMBED_CALL(gui_minimap_position_scale.press, GuiMinimapPositionScaleCfg, .place = window->frame.map_whole,
                   .clip = window->frame.map, .scale = window->frame.scale,
                   .on_screen = EMBED_CALL(window_on_screen, GuiWindowCtx, .window_read = window), .x = input->x,
                   .y = input->y, .top = &top))
    {
        pressed.hit = GUI_HIT_MAP;
        pressed.row = top;
    }
    EMBED_CALL(gui_press.count, GuiPressCfg, .x = input->x, .y = input->y);
    const unsigned long long now_ms = clock_milliseconds();
    EMBED_CALL(gui_press.begin, GuiPressCfg, .hit = &pressed,
               .editor = (pressed.hit == GUI_HIT_EDITOR) || (pressed.hit == GUI_HIT_GUTTER),
               .terminal = (pressed.hit == GUI_HIT_TERMINAL) ? (pressed.index + 1u) : 0u);
    // a press on a tool flattens its bead whatever the press does after
    if (pressed.hit == GUI_HIT_TOOL)
    {
        // the tools are fewer than an int counts
        EMBED_CALL(gui_chrome.tool_press, WindowChromeCfg, .frame_read = &window->frame, .at = (int)pressed.index,
                   .time_ms = now_ms);
    }
    // a press on the icon a preview shows ends the preview with its pane located and does nothing else
    if (EMBED_CALL(gui_chrome_sides.press, SidesCfg, .frame = &window->frame, .x = input->x, .y = input->y))
    {
        return;
    }
    EMBED_CALL(window_pressed, GuiWindowCtx, .window_read = window, .hit = &pressed,
               .on = EMBED_CALL(window_shift, GuiWindowCtx, .input = input), .input = input);
}

void window_release(const InputHandlerCfg *args)
{
    const WindowWindow *const window = args->window;
    // The middle button let go ends the autoscroll where the pointer dragged while it ran, in the window or out of it.
    // It leaves a click's scroll to run, and it ends no drag of the left button's
    if (args->input->button == BUTTON_MIDDLE)
    {
        gui_autoscroll.release();
        return;
    }
    // The right button let go ends the hold of a view of the work that its press began. It ends no other press
    if (args->input->button == BUTTON_RIGHT)
    {
        if (gui_press.state()->work_right)
        {
            gui_press.work_release();
            EMBED_CALL(window_work.released, WorkCfg, .work = gui_work.here(), .frame = &window->frame,
                       .x = args->input->x, .y = args->input->y);
            gui_redraw.owe();
        }
        return;
    }
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg, .on = window_bars.release());
    // a bead let go springs back where a press flattened it, on the side_menu, on the bar or on the tabs
    EMBED_CALL(gui_tab_beads.release, GuiTabBeadsCfg, .frame = &window_own_read()->frame);
    const int previewed = gui_press.state()->grip == GUI_PRESS_GRIP_PREVIEW;
    EMBED_CALL(gui_press.grip, GuiPressCfg, .grip = GUI_PRESS_GRIP_NONE);
    if (gui_press.state()->work_dragged && !gui_press.state()->work_right)
    {
        gui_press.work_release();
        EMBED_CALL(window_work.released, WorkCfg, .work = gui_work.here(), .frame = &window->frame, .x = args->input->x,
                   .y = args->input->y);
    }
    // the window saves the share that the drag of the preview's edge left once, at the release
    if (previewed)
    {
        EMBED_CALL(cli_preview.share_set, CliPreviewCfg, .share = (unsigned int)window->frame.preview_share, .save = 1);
    }
    if (gui_press.state()->terminal_dragged != 0u)
    {
        GuiWindowHit released = {GUI_HIT_TERMINAL, 0u, gui_press.state()->terminal_dragged - 1u, 0ULL, 0ULL};
        (void)EMBED_CALL(gui_terminal.cell_at, GuiTerminalCfg, .frame = &window->frame, .view = released.index,
                         .x = args->input->x, .y = args->input->y, .row = &released.row, .column = &released.column);
        gui_press.terminal_end();
        const TerminalTabsPressCfg pointed = {
            TERMINAL_HIT_PANE, released.index, released.row, released.column, gui_press.state()->clicks, 0, 1};
        if (terminal_tabs_pointer(&pointed))
        {
            EMBED_CALL(window_terminal_take, GuiWindowCtx, .window_read = window_own_read());
        }
    }
    if (EMBED_CALL(gui_minimap.drag_end, GuiMinimapCfg))
    {
        gui_redraw.owe();
    }
    if (gui_press.state()->column_drag != 0u)
    {
        EMBED_CALL(gui_press.column, GuiPressCfg, .column = 0u);
        gui_redraw.owe();
    }
    if (gui_press.state()->dragging)
    {
        gui_press.editor_end();
        GuiWindowHit released = {WINDOW_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
        EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = window, .x = args->input->x, .y = args->input->y,
                   .hit = &released);
        const ViewInput pointed = {.type = VIEW_POINTER,
                                   .pointer = VIEW_POINTER_UP,
                                   .row = released.row,
                                   .column = released.column,
                                   .clicks = gui_press.state()->clicks,
                                   .gutter = released.hit == GUI_HIT_GUTTER};
        EMBED_CALL(window_view_input, GuiWindowCtx, .window_read = window, .view_input = &pointed, .edited = 0);
    }
}
