// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_input.c: the input of the pointer and of the keys, which goes to the part of the window that it is for.
// It also holds the bars of the editor and of the tabs.
#include "../../../includes/font/font_input.h"
#include "../../../includes/messages/messages.h"
#include "window_internal.h"

EMBED_INLINE void window_tabs_slide(const GuiWindowCtx *args);

// The control `at` of the change peek pressed. Revert writes the CLI's edits into the view displayed as one step and
// closes the peek. The change before or after comes on display with the cursor on its first line. Close closes it, and
// a press on the box off its controls does nothing
EMBED_INLINE void window_change_peek_pressed(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    window->pending = 1;
    if ((args->at == GUI_CHANGE_PEEK_REVERT) && (key != NULL))
    {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const int reverted = EMBED_CALL(gui_change_peek.revert, GuiChangePeekCfg, .key = key, .err_msg = &err_msg);
        if (!reverted && (mmgr_line_finish(&err_msg) != 0ULL))
        {
            cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
        }
        EMBED_CALL(gui_change_peek.close, GuiChangePeekCfg, .x = 0);
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 1);
        return;
    }
    if ((args->at == GUI_CHANGE_PEEK_PREVIOUS) || (args->at == GUI_CHANGE_PEEK_NEXT))
    {
        unsigned long long line = 0ULL;
        if (EMBED_CALL(gui_change_peek.step, GuiChangePeekCfg, .key = key,
                       .by = (args->at == GUI_CHANGE_PEEK_NEXT) ? 1 : -1, .line_out = &line))
        {
            const CliViewInput positioned = {.type = CLI_VIEW_POSITION, .row = line, .column = 0ULL};
            EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &positioned, .edited = 0);
        }
        return;
    }
    if (args->at == GUI_CHANGE_PEEK_CLOSE)
    {
        EMBED_CALL(gui_change_peek.close, GuiChangePeekCfg, .x = 0);
    }
}

// A press on the gutter's row `hit` at its marks' column shows the change of the row's line. Returns 1, or 0 where the
// press is off the column or the line is in no change
EMBED_INLINE int window_change_mark_pressed(const GuiWindowCtx *args)
{
    const GuiWindow *const window = args->window_read;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    const unsigned int size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
    const float cell = EMBED_CALL(gui_glyphs_face_character.cell, GuiGlyphsFaceLetterCfg,
                                  .glyphs = (GuiGlyphs *)&window->glyphs, .size = size);
    const int text_x =
        window->frame.editor.x + EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg,
                                            .editor_read = &window->editor, .cell = cell, .scale = window->frame.scale);
    unsigned long long line = 0ULL;
    unsigned long long col = 0ULL;
    return (key != NULL) &&
           EMBED_CALL(gui_gutter.mark_hit, GuiGutterCfg, .x = args->hit->x, .text_x = text_x,
                      .scale = window->frame.scale) &&
           EMBED_CALL(cli_view_row.position_at, CliViewRowCfg, .key = key, .row = args->hit->row, .column = 0ULL,
                      .line = &line, .col = &col) &&
           EMBED_CALL(gui_change_peek.show, GuiChangePeekCfg, .key = key, .line = line);
}

// The table of the pane that the row or the action at `hit` is in, with that pane into `pane_out`. It is the foot
// panel's for a hit of the foot, the right side's for a hit of the right, and else the side's
EMBED_INLINE const GuiPaneTable *window_hit_pane(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const unsigned int hit = args->hit->hit;
    if ((hit == CLI_HIT_FOOT_ROW) || (hit == CLI_HIT_FOOT_ACTION))
    {
        *args->pane_out = EMBED_CALL(window_foot_pane, GuiWindowCtx, .window = window);
        return EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window);
    }
    if ((hit == CLI_HIT_RIGHT_ROW) || (hit == CLI_HIT_RIGHT_ACTION))
    {
        *args->pane_out = EMBED_CALL(window_right_pane, GuiWindowCtx, .window = window);
        return EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window);
    }
    *args->pane_out = EMBED_CALL(window_pane, GuiWindowCtx, .window = window);
    return EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window);
}

// A press on what the window's layout found under it at `hit`, `on` where Shift is down. It goes to the menus, the
// panels, the status bar, the terminal, and else the part it is on
EMBED_INLINE void window_pressed(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const GuiWindowHit *const hit = args->hit;
    cli_notices_pointer();
    if (hit->hit == CLI_HIT_MENU_TITLE)
    {
        cli_menus_title_press(&(CliMenusCfg){.at = hit->index});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
        return;
    }
    if (hit->hit == CLI_HIT_MENU_ROW)
    {
        CliItem chosen;
        const int chose = (hit->level < cli_menus_levels()) &&
                          cli_menus_row_press(&(CliMenusCfg){.level = hit->level, .at = hit->index, .chosen = &chosen});
        EMBED_CALL(window_menu_chosen, GuiWindowCtx, .window = window, .on = chose, .item = &chosen);
        return;
    }
    // a press on neither closes every menu open
    EMBED_CALL(window_menus_close, GuiWindowCtx, .window = window);
    switch (hit->hit)
    {
    case CLI_HIT_SUGGEST_LIST:
    case CLI_HIT_HOVER_BOX:
    case CLI_HIT_SIGNATURE_BOX:
        return;
    case CLI_HIT_SUGGEST_ROW:
        cli_servers_panels_accept(&(CliServersPanelsCfg){.at = hit->index});
        EMBED_CALL(window_panels_take, GuiWindowCtx, .window = window);
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 1);
        return;
    case CLI_HIT_STATUS_NOTICE:
    case CLI_HIT_STATUS_SILENCE:
    case CLI_HIT_STATUS_FOCUS:
        cli_notices_press(&(CliNoticesCfg){.part = CLI_NOTICES_PRESS_NOTICE + (hit->hit - CLI_HIT_STATUS_NOTICE)});
        window->pending = 1;
        return;
    case CLI_HIT_CHANGE_PEEK:
        EMBED_CALL(window_change_peek_pressed, GuiWindowCtx, .window = window, .at = hit->index);
        return;
    case CLI_HIT_REFERENCE_PEEK: {
        // the chosen result opened in the editor where the press opens it
        GuiPaneOpen open = {NULL, {0ULL, 0ULL}, 0, 0};
        if (EMBED_CALL(gui_reference_peek.press, GuiReferencePeekCfg, .action = hit->level, .row = hit->index,
                       .open_out = &open) == GUI_REFERENCE_PEEK_OPEN)
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = open.path, .place = &open.place);
        }
        window->pending = 1;
        return;
    }
    case CLI_HIT_STATUS_CRUMB:
        // what is beside the crumb opened as a menu at the crumb
        if (EMBED_CALL(cli_crumbs.menu, CliCrumbsCfg, .at = hit->index, .root = cli_command_line_root()))
        {
            const GuiRect crumb = EMBED_CALL(gui_crumbs.place, GuiCrumbsCfg, .index = hit->index);
            cli_menus_own_open(&(CliMenusCfg){.rows = NULL,
                                              .count = cli_menus_own_count(),
                                              .place = CLI_MENU_PLACE_POINT,
                                              .x = crumb.x,
                                              .y = crumb.y});
            EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
        }
        return;
    default:
        break;
    }
    EMBED_CALL(window_panels_hide, GuiWindowCtx, .window = window);
    // a press on the terminal is the terminal's; one elsewhere takes the keys from it
    const unsigned int terminal_hit = EMBED_CALL(window_terminal_hit, GuiWindowCtx, .hit = (GuiWindowHit *)hit);
    if ((terminal_hit != 0u) || window->terminal.panel.keys)
    {
        const CliTerminalTabsPressCfg pressed = {terminal_hit,   hit->index, hit->row, hit->column,
                                                 window->clicks, args->on,   0};
        cli_terminal_tabs_press(&pressed);
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
    }
    if (terminal_hit != 0u)
    {
        return;
    }
    switch (hit->hit)
    {
    case CLI_HIT_WORDMARK: {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        (void)EMBED_CALL(cli_report_err_msg.open_page, CliReportErrMsgCfg, .url = GUI_WINDOW_REPOSITORY,
                         .err_msg = &err_msg);
        break;
    }
    case CLI_HIT_TOOL:
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = hit->index);
        break;
    case CLI_HIT_BAR_TOOL:
        EMBED_CALL(gui_buttons_move.press, GuiButtonsMoveCfg, .buttons = &window->top_menu_buttons, .tool = hit->index,
                   .time_ms = cli_clock_milliseconds());
        window->buttons_moving = 1;
        EMBED_CALL(window_bar_tool_pressed, GuiWindowCtx, .window = window, .at = hit->index);
        break;
    case CLI_HIT_READER_TOOL: {
        // the reader's button runs its item as a menu's row does, where the reader can choose it now
        CliItem item;
        const char *icon = NULL;
        if (EMBED_CALL(cli_reader_menus.toolbar_item, CliReaderMenusCfg, .at = hit->index, .item = &item,
                       .icon_out = &icon) &&
            !item.line && !window_item_disabled(&item))
        {
            EMBED_CALL(window_menu_chosen, GuiWindowCtx, .window = window, .item = &item, .on = 1);
        }
        window->pending = 1;
        break;
    }
    case CLI_HIT_PANE_ACTION:
    case CLI_HIT_FOOT_ACTION:
    case CLI_HIT_RIGHT_ACTION: {
        // the pane head's action run, and a run of the tree's code saves every view first. The call reads the hit
        // and does not change it
        GuiPane *pane = NULL;
        const GuiPaneTable *const table =
            EMBED_CALL(window_hit_pane, GuiWindowCtx, .window = window, .hit = (GuiWindowHit *)hit, .pane_out = &pane);
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 0);
        EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane = pane, .which = hit->index,
                   .root = cli_command_line_root(), .save_all = window_save_all, .file_reread = window_file_reread,
                   .command_run = window_pane_command, .context = window);
        window->pending = 1;
        break;
    }
    case CLI_HIT_DEFINITIONS_ACTION:
        // the Definitions pane's head action run: its field takes the keys, or Write runs its command
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 0);
        EMBED_CALL(gui_pane.action, GuiPaneCfg,
                   .table = EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = window),
                   .pane = &window->definitions_pane, .which = hit->index, .root = cli_command_line_root(),
                   .save_all = window_save_all, .file_reread = window_file_reread, .command_run = window_pane_command,
                   .context = window);
        window->pending = 1;
        break;
    case CLI_HIT_PANE_ROW:
    case CLI_HIT_FOOT_ROW:
    case CLI_HIT_RIGHT_ROW: {
        // the pane's row pressed: the file it opens, where it opens one. The call reads the hit and does not change it
        GuiPane *pane = NULL;
        const GuiPaneTable *const table =
            EMBED_CALL(window_hit_pane, GuiWindowCtx, .window = window, .hit = (GuiWindowHit *)hit, .pane_out = &pane);
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 0);
        GuiPaneOpen open = {NULL, {0ULL, 0ULL}, 0, 0};
        if (EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = hit->index, .frame = &window->frame,
                       .pane = pane, .pane_read = pane, .x = hit->x, .y = hit->y, .glyphs = &window->glyphs,
                       .root = cli_command_line_root(), .open_out = &open))
        {
            EMBED_CALL(window_pane_opened, GuiWindowCtx, .window = window, .open = &open);
        }
        window->pending = 1;
        break;
    }
    case CLI_HIT_DEFINITIONS_ROW: {
        // the Definitions pane's row pressed: the file and the line it opens
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 0);
        GuiPaneOpen open = {NULL, {0ULL, 0ULL}, 0, 0};
        if (EMBED_CALL(gui_pane.press, GuiPaneCfg,
                       .table = EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = window),
                       .row = hit->index, .frame = &window->frame, .pane = &window->definitions_pane,
                       .pane_read = &window->definitions_pane, .x = hit->x, .y = hit->y, .glyphs = &window->glyphs,
                       .root = cli_command_line_root(), .open_out = &open))
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = open.path,
                       .place = open.placed ? &open.place : NULL);
        }
        window->pending = 1;
        break;
    }
    case CLI_HIT_TAB:
        EMBED_CALL(window_tab_show, GuiWindowCtx, .window = window, .at = hit->index);
        EMBED_CALL(gui_buttons_move.press, GuiButtonsMoveCfg, .buttons = &window->tab_buttons, .tool = hit->index,
                   .time_ms = cli_clock_milliseconds());
        break;
    case CLI_HIT_TAB_CLOSE:
        EMBED_CALL(window_tab_close, GuiWindowCtx, .window = window, .at = hit->index);
        break;
    case CLI_HIT_TAB_GROUP:
        EMBED_CALL(window_group_press, GuiWindowCtx, .window = window, .at = hit->index);
        break;
    case CLI_HIT_WORK: {
        // a press that opens a menu, as the notebook's kernel text does, places the menu where it now is
        const unsigned int levels = cli_menus_levels();
        const int answer = EMBED_CALL(gui_work.press, GuiWorkCfg,
                                      .work = EMBED_CALL(window_work_here, GuiWindowCtx, .window_read = window),
                                      .frame = &window->frame, .glyphs = &window->glyphs, .index = hit->index,
                                      .x = hit->x, .y = hit->y, .mods = args->input->mods, .clicks = window->clicks);
        // the press holds the view until the release: each move goes to it. A view that moved the cursor of the tab's
        // view, or changed its text, has the view taken anew
        window->work_dragged = 1;
        if ((answer == (int)GUI_WORK_CURSOR) || (answer == (int)GUI_WORK_EDITED))
        {
            EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = answer == (int)GUI_WORK_EDITED);
        }
        if (cli_menus_levels() != levels)
        {
            EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
        }
        // a press on a review's row goes to the row's file at its line
        char went[CLI_PATH_MAX_LEN];
        unsigned int line = 0u;
        if (gui_reviewview_went(went, &line))
        {
            const CliPosition place = {line, 0ULL};
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = went, .place = &place);
        }
        // the file that Mark Resolved wrote and staged, read again in an open tab of it
        if (gui_mergeview_resolved(went))
        {
            window_file_reread(window, went);
            char said[CLI_PATH_MAX_LEN + 32u];
            VerbaLinea line_said = {said, sizeof(said), 0ULL};
            cli_message_put(&(CliMessageCfg){.id = "merge-view.resolved",
                                             .out = &line_said,
                                             .names = (const char *const[]){"path"},
                                             .values = (const char *const[]){went},
                                             .count = 1u});
            cli_notice_post(&(CliNoticesCfg){.text = (mmgr_line_finish(&line_said) != 0ULL) ? said : went});
        }
        window->pending = 1;
        break;
    }
    case CLI_HIT_PREVIEW: {
        // a link pressed: a file of the tree opened, or a place of the preview already scrolled to, the view it led
        // taken anew
        CliPreviewOpen open;
        const unsigned int target = EMBED_CALL(gui_preview.press, GuiPreviewCfg, .frame = &window->frame, .x = hit->x,
                                               .y = hit->y, .open_out = &open);
        if (target == CLI_PREVIEW_OPEN_FILE)
        {
            const CliPosition place = {open.line, 0ULL};
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = open.path,
                       .place = open.placed ? &place : NULL);
        }
        else if (target == CLI_PREVIEW_OPEN_PLACE)
        {
            EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0);
        }
        window->pending = 1;
        break;
    }
    case CLI_HIT_MAP:
    case CLI_HIT_STICKY:
        // a sticky row pressed puts its line at the view's top
        EMBED_CALL(window_view_scroll, GuiWindowCtx, .window = window, .hit = (GuiWindowHit *)hit);
        break;
    case CLI_HIT_EDITOR:
    case CLI_HIT_GUTTER: {
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 1);
        // a press on a table's column line grips it: the drag that follows sets the width of the column before it
        const unsigned int size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                           .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
        const float cell = EMBED_CALL(gui_glyphs_face_character.cell, GuiGlyphsFaceLetterCfg,
                                      .glyphs = (GuiGlyphs *)&window->glyphs, .size = size);
        window->column_drag =
            (hit->hit == CLI_HIT_EDITOR)
                ? EMBED_CALL(gui_editor_position_cell_scale.column_edge, GuiEditorPositionCellScaleCfg,
                             .editor_read = &window->editor, .place = window->frame.editor, .cell = cell,
                             .scale = window->frame.scale, .x = hit->x, .y = hit->y)
                : 0u;
        if (window->column_drag != 0u)
        {
            break;
        }
        // a press on a row's change mark shows its change
        if ((hit->hit == CLI_HIT_GUTTER) &&
            EMBED_CALL(window_change_mark_pressed, GuiWindowCtx, .window_read = window, .hit = (GuiWindowHit *)hit))
        {
            window->pending = 1;
            break;
        }
        // Alt down with the press adds a cursor there, where the press comes with its input
        const CliViewInput pointed = {.type = CLI_VIEW_POINTER,
                                      .pointer = CLI_VIEW_POINTER_DOWN,
                                      .row = hit->row,
                                      .column = hit->column,
                                      .clicks = window->clicks,
                                      .shift = args->on,
                                      .gutter = hit->hit == CLI_HIT_GUTTER,
                                      .alt = (args->input != NULL) && ((args->input->mods & GUI_MOD_ALT) != 0u)};
        EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &pointed, .edited = 0);
        break;
    }
    default:
        break;
    }
}

static void window_wheel(const GuiInputHandlerCfg *args)
{
    GuiWindow *window = args->window;
    // while the name's pane is no view takes the wheel
    if (window->wordmark.exists)
    {
        return;
    }
    // the wheel scrolls the quick open's rows and nothing under it while the box is open
    if (EMBED_CALL(gui_quick.wheel, GuiQuickCfg, .frame = &window->frame, .rows = args->input->rows))
    {
        window->pending = 1;
        return;
    }
    EMBED_CALL(window_menus_away, GuiWindowCtx, .window = window, .x = args->input->x, .y = args->input->y);
    // over an open menu the wheel scrolls its rows and nothing under it
    if (EMBED_CALL(gui_menubar_glyphs_frame_x.wheel, GuiMenubarGlyphsFrameXCfg, .menubar = &window->menubar,
                   .glyphs = &window->glyphs, .frame = &window->frame, .x = args->input->x, .y = args->input->y,
                   .rows = args->input->rows))
    {
        window->pending = 1;
        return;
    }
    // The wheel over the side, or over the foot panel while a footer tool's pane is in it, scrolls the window's own
    // rows. Over the completion's list it scrolls its rows, and over the editor or the map the text
    const GuiPaneTable *const foot = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window);
    if ((foot != NULL) &&
        EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                   .rect = EMBED_CALL(gui_pane.region, GuiPaneCfg, .table = foot, .frame = &window->frame),
                   .x = args->input->x, .y = args->input->y))
    {
        const int moved = EMBED_CALL(gui_pane.wheel, GuiPaneCfg, .table = foot,
                                     .pane = EMBED_CALL(window_foot_pane, GuiWindowCtx, .window = window),
                                     .frame = &window->frame, .rows = args->input->rows);
        window->pending = moved || window->pending;
        return;
    }
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.side, .x = args->input->x,
                   .y = args->input->y))
    {
        const GuiPaneTable *const table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window);
        const int moved = (table != NULL) && EMBED_CALL(gui_pane.wheel, GuiPaneCfg, .table = table,
                                                        .pane = EMBED_CALL(window_pane, GuiWindowCtx, .window = window),
                                                        .frame = &window->frame, .rows = args->input->rows);
        window->pending = moved || window->pending;
        return;
    }
    const GuiPaneTable *const definitions = EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = window);
    if ((definitions != NULL) &&
        EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.definitions, .x = args->input->x,
                   .y = args->input->y))
    {
        const int moved =
            EMBED_CALL(gui_pane.wheel, GuiPaneCfg, .table = definitions, .pane = &window->definitions_pane,
                       .frame = &window->frame, .rows = args->input->rows);
        window->pending = moved || window->pending;
        return;
    }
    const GuiPaneTable *const right = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window);
    if ((right != NULL) && EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.right,
                                      .x = args->input->x, .y = args->input->y))
    {
        const int moved = EMBED_CALL(gui_pane.wheel, GuiPaneCfg, .table = right,
                                     .pane = EMBED_CALL(window_right_pane, GuiWindowCtx, .window = window),
                                     .frame = &window->frame, .rows = args->input->rows);
        window->pending = moved || window->pending;
        return;
    }
    // Over the tabs row, the row moves along its side_menu, GUI_TABS_STEP pixels a row of a notch. A turn toward the
    // reader and the sideways wheel's turn to the right move it to the right. The column down the side moves down
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.tabs_row, .x = args->input->x,
                   .y = args->input->y))
    {
        const long long step = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TABS_STEP,
                                          .scale = window->frame.scale);
        const long long units = (long long)args->input->wheel_down + (long long)args->input->wheel_across;
        EMBED_CALL(window_tabs_slide, GuiWindowCtx, .window = window,
                   .pixels = (long long)window->frame.tabs_left +
                             ((units * step * (long long)GUI_SCROLL_NOTCH_ROWS) / (long long)GUI_WHEEL_UNITS));
        return;
    }
    if (EMBED_CALL(gui_suggest_x.holds, GuiSuggestXCfg, .suggest_read = &window->suggest, .x = args->input->x,
                   .y = args->input->y))
    {
        cli_servers_panels_wheel(&(CliServersPanelsCfg){.rows = args->input->rows});
        EMBED_CALL(window_panels_take, GuiWindowCtx, .window = window);
        return;
    }
    // over a terminal's pane, its view
    unsigned int pane = 0u;
    if (EMBED_CALL(gui_terminal.hit, GuiTerminalCfg, .terminal_read = &window->terminal, .frame = &window->frame,
                   .glyphs = (GuiGlyphs *)&window->glyphs, .x = args->input->x, .y = args->input->y,
                   .index = &pane) == CLI_HIT_TERMINAL)
    {
        cli_terminal_tabs_wheel(&(CliTerminalTabsCfg){.view = pane, .notches = args->input->rows});
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
        return;
    }
    // over the preview, its items, the view beside them led along and taken anew
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.preview, .x = args->input->x,
                   .y = args->input->y))
    {
        if (EMBED_CALL(gui_preview.wheel, GuiPreviewCfg, .frame = &window->frame, .rows = args->input->rows))
        {
            EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0);
        }
        return;
    }
    // over the view that is over the editor, its rows
    if (EMBED_CALL(gui_work.wheel, GuiWorkCfg,
                   .work = EMBED_CALL(window_work_here, GuiWindowCtx, .window_read = window), .frame = &window->frame,
                   .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y, .rows = args->input->rows))
    {
        window->pending = 1;
        return;
    }
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    if ((key != NULL) && (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.editor,
                                     .x = args->input->x, .y = args->input->y) ||
                          EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.map,
                                     .x = args->input->x, .y = args->input->y)))
    {
        // a change on display within its settle time stops the wheel, and the text stays under it
        if (!EMBED_CALL(gui_change_peek.settled, GuiChangePeekCfg, .x = 0))
        {
            return;
        }
        EMBED_CALL(window_panels_hide, GuiWindowCtx, .window = window);
        // The wheel's turn, a part of a notch retained, moves where the scroll goes by GUI_SCROLL_NOTCH_ROWS lines a
        // notch. With Shift down, or on the sideways wheel, it moves across
        int line = 0;
        float cell = 0.0f;
        EMBED_CALL(window_scroll_units, GuiWindowCtx, .window_read = window, .line_out = &line, .cell_out = &cell);
        const double notch = (double)GUI_SCROLL_NOTCH_ROWS * (double)line / (double)GUI_WHEEL_UNITS;
        const int sideways = (args->input->mods & GUI_MOD_SHIFT) != 0u;
        const double down = sideways ? 0.0 : (double)args->input->wheel_down * notch;
        const double across =
            ((double)args->input->wheel_across + (sideways ? (double)args->input->wheel_down : 0.0)) * notch;
        // the scroll's move ends any flick, and the turn's speed starts the next one where the flick is on
        const double flick_before = window->flick_down;
        EMBED_CALL(window_scroll_to, GuiWindowCtx, .window = window, .on = 1, .down = window->scroll_down_to + down,
                   .across = window->scroll_across_to + across);
        const unsigned long long now_ms = cli_clock_milliseconds();
        const unsigned long long gap_ms = now_ms - window->wheel_turned_ms;
        window->wheel_turned_ms = now_ms;
        // A turn in a run gives its speed over the time since the last turn, and the run's speed leans to it. A turn
        // after the gap starts a run of its own, its time the gap
        const int run = (gap_ms < GUI_FLICK_GAP_MS) && (gap_ms != 0ULL);
        const double speed = down / (double)(run ? gap_ms : GUI_FLICK_GAP_MS);
        const double leaned = run ? ((0.6 * speed) + (0.4 * flick_before)) : speed;
        const double size = (leaned < 0.0) ? -leaned : leaned;
        window->flick_down = (window->flick_scroll && !sideways && (size >= GUI_FLICK_START)) ? leaned : 0.0;
    }
}

// A press of the right button on a view of the work that takes it, as the plot of the Graph does. The press holds the
// view until the release of the right button, and the menu of the press goes nowhere. Elsewhere the menu comes
EMBED_INLINE void window_work_right_press(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    window->work_menu_skipped = 0;
    if (window->work_dragged)
    {
        return;
    }
    GuiWindowHit pressed = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = window, .x = args->input->x, .y = args->input->y,
               .hit = &pressed);
    if (pressed.hit != CLI_HIT_WORK)
    {
        return;
    }
    const unsigned int answer = EMBED_CALL(gui_work.right_press, GuiWorkCfg,
                                           .work = EMBED_CALL(window_work_here, GuiWindowCtx, .window_read = window),
                                           .frame = &window->frame, .glyphs = &window->glyphs, .index = pressed.index,
                                           .x = pressed.x, .y = pressed.y, .mods = args->input->mods, .clicks = 1u);
    if (answer == GUI_WORK_PASSED)
    {
        return;
    }
    window->work_dragged = 1;
    window->work_right = 1;
    window->work_menu_skipped = 1;
    if ((answer == GUI_WORK_CURSOR) || (answer == GUI_WORK_EDITED))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = answer == GUI_WORK_EDITED);
    }
    window->pending = 1;
}

// A press of the middle button. On an editor's tab it closes the tab. On a terminal's tab it ends the tab's shell and
// closes the tab, each as its × does. In the editor's text or gutter it starts the autoscroll, and elsewhere it does
// nothing
EMBED_INLINE void window_middle_press(const GuiWindowCtx *args)
{
    GuiWindowHit pressed = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = args->window, .x = args->x, .y = args->y, .hit = &pressed);
    // the minimap is the text's too: a middle press on the part of it that shows starts the autoscroll
    const GuiRect map = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->window->frame.map_whole,
                                   .other = args->window->frame.map);
    const int on_map = (pressed.hit == CLI_HIT_NONE) && EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                                                                   .rect = map, .x = args->x, .y = args->y);
    if ((pressed.hit == CLI_HIT_EDITOR) || (pressed.hit == CLI_HIT_GUTTER) || on_map)
    {
        args->window->autoscroll = 1;
        args->window->autoscroll_x = args->x;
        args->window->autoscroll_y = args->y;
        args->window->autoscroll_pointer_x = args->x;
        args->window->autoscroll_pointer_y = args->y;
        args->window->autoscroll_dragged = 0;
        args->window->autoscroll_stepped_ms = cli_clock_milliseconds();
    }
    else if ((pressed.hit == CLI_HIT_TAB) || (pressed.hit == CLI_HIT_TAB_CLOSE))
    {
        pressed.hit = CLI_HIT_TAB_CLOSE;
        EMBED_CALL(window_pressed, GuiWindowCtx, .window = args->window, .hit = &pressed, .on = 0);
    }
    else if (pressed.hit == CLI_HIT_TERMINAL_TAB)
    {
        pressed.hit = CLI_HIT_TERMINAL_TAB_CLOSE;
        EMBED_CALL(window_pressed, GuiWindowCtx, .window = args->window, .hit = &pressed, .on = 0);
    }
}

// The terminal's height for its top edge dragged to y, in the page's pixels. It stays between its least and its max
// as the frame lays it out, and goes to the terminal where it moved
EMBED_INLINE void window_terminal_drag(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const GuiFrame *const frame = &window->frame;
    const int foot = frame->terminal.y + frame->terminal.height;
    const int scale = (frame->scale > 0) ? frame->scale : GUI_SCALE_ONE;
    // a height in the frame's pixels comes back to the page's at the scale
    const int asked = ((foot - args->y) * GUI_SCALE_ONE) / scale;
    // the window's height in the page's pixels, of which the panel takes no more than its share and what leaves the
    // views their least
    const int window_height = ((int)frame->height * GUI_SCALE_ONE) / scale;
    const int share = (window_height * GUI_TERMINAL_MAX_PERCENT) / 100;
    const int leaves = window_height - GUI_TERMINAL_SHELL_MIN;
    const int max = (share < leaves) ? share : leaves;
    const int bounded = (asked < max) ? asked : max;
    const int height = (bounded > GUI_TERMINAL_MIN) ? bounded : GUI_TERMINAL_MIN;
    // the height is not negative
    if ((unsigned int)height != window->terminal_height)
    {
        window->terminal_height = (unsigned int)height;
        cli_terminal_tabs_height(&(CliTerminalTabsCfg){.height = (unsigned int)height});
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
    }
}

// The preview's share of the editor's width for its left edge dragged to x, in thousandths of the editor and the
// preview together. The frame keeps each side its least width. The editor and the preview take their new sizes at once
EMBED_INLINE void window_preview_drag(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const GuiFrame *const frame = &window->frame;
    const int right = frame->preview.x + frame->preview.width;
    const int whole = right - frame->editor.x;
    if (whole <= 0)
    {
        return;
    }
    const int asked = (int)(((long long)(right - args->x) * 1000LL) / (long long)whole);
    const int bounded = (asked < 999) ? asked : 999;
    const int share = (bounded > 1) ? bounded : 1;
    if (share == frame->preview_share)
    {
        return;
    }
    window->frame.preview_share = share;
    // the share is between 1 and 999, which an unsigned int holds
    EMBED_CALL(cli_preview.share_set, CliPreviewCfg, .share = (unsigned int)share, .save = 0);
    EMBED_CALL(gui_frame_displayed.preview, GuiFrameDisplayedCfg, .frame = &window->frame,
               .displayed = frame->preview_mode);
    if (window->stage != NULL)
    {
        window->stages_stale = 1;
        EMBED_CALL(window_autohide_layout, GuiWindowCtx, .window = window);
    }
    EMBED_CALL(window_view_resize, GuiWindowCtx, .window = window);
    window->pending = 1;
}

// The file as a grid of lines by cells, and the editor's view a window on it. Along one of its scrollbars, down or
// `on` across: the grid's whole, the part the view shows and the first line or cell column in view. The grid's width
// is the widest line the view showed, and no less than the cells in view after the first
void window_editor_bar_numbers(const GuiWindowCtx *args)
{
    const GuiWindow *const window = args->window_read;
    const CliViewFrame *const frame = window->editor.frame;
    *args->total_out = 0ULL;
    *args->displayed_out = 0ULL;
    *args->first_out = 0ULL;
    if (frame == NULL)
    {
        return;
    }
    if (args->on)
    {
        const unsigned long long reach = frame->left + window->columns;
        *args->total_out = (frame->widest > reach) ? frame->widest : reach;
        *args->displayed_out = window->columns;
        *args->first_out = frame->left;
        return;
    }
    *args->total_out = frame->lines;
    *args->displayed_out = window->rows;
    *args->first_out = frame->top;
}

// the editor's scrollbar down `on` 0 or across `on` 1 arranged where the frame puts it: the one across runs under
// the text alone, from the gutter's right edge
void window_editor_bar_layout(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (!args->on)
    {
        // The controls' box comes down over the editor's top right corner. The bar down the editor's side starts under
        // the box where the box is over it, and the box is never under the bar's thumb
        GuiRect down = window->frame.editor_bar;
        const GuiRect box = window->frame.controls_pane;
        const int box_foot = box.y + box.height;
        if ((box.width > 0) && (box.height > 0) && (box.x < down.x + down.width) && (box.x + box.width > down.x) &&
            (box_foot > down.y) && (box_foot < down.y + down.height))
        {
            down.height -= box_foot - down.y;
            down.y = box_foot;
        }
        EMBED_CALL(gui_scrollbar.layout, GuiScrollbarCfg, .bar = &window->editor_down, .rect = down, .across = 0,
                   .scale = window->frame.scale);
        return;
    }
    const unsigned int size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
    const float cell =
        EMBED_CALL(gui_glyphs_face_character.cell, GuiGlyphsFaceLetterCfg, .glyphs = &window->glyphs, .size = size);
    const int gutter = EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg,
                                  .editor_read = &window->editor, .cell = cell, .scale = window->frame.scale);
    const GuiRect bar = window->frame.editor_bar_across;
    const int from = (gutter < bar.width) ? gutter : bar.width;
    EMBED_CALL(gui_scrollbar.layout, GuiScrollbarCfg, .bar = &window->editor_across,
               .rect = (GuiRect){bar.x + from, bar.y, bar.width - from, bar.height}, .across = 1,
               .scale = window->frame.scale);
}

// The view's first line `row` put down, or `on` across its first cell column. A thumb's drag, `edited` 1, puts the view
// there at the next frame. An arrow and the track ease the scroll there
EMBED_INLINE void window_editor_bar_send(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    int line = 0;
    float cell = 0.0f;
    EMBED_CALL(window_scroll_units, GuiWindowCtx, .window_read = window, .line_out = &line, .cell_out = &cell);
    if (args->on)
    {
        // across the scroll counts from the grid's first cell column, and the column is where it goes
        EMBED_CALL(window_scroll_to, GuiWindowCtx, .window = window, .on = !args->edited,
                   .down = window->scroll_down_to, .across = (double)args->row * (double)cell);
        return;
    }
    if (args->edited)
    {
        // a thumb's drag puts the view at its line at the next frame
        window->scroll_drag_top = args->row;
        EMBED_CALL(window_scroll_to, GuiWindowCtx, .window = window, .on = 1, .down = window->scroll_down_to,
                   .across = window->scroll_across_to);
        return;
    }
    // an arrow and the track move where the scroll goes down by the lines between the top and their line
    const CliViewFrame *const frame = window->editor.frame;
    const double from = (frame != NULL) ? (double)frame->top : 0.0;
    EMBED_CALL(window_scroll_to, GuiWindowCtx, .window = window, .on = 1,
               .down = window->scroll_down_to + (((double)args->row - from) * (double)line),
               .across = window->scroll_across_to);
}

// A press at x, y on the editor's scrollbar down, `on` 0, or across, 1. An arrow moves the view one line or one cell,
// and the track a view's length. The thumb begins a drag, kept where the press took it. It returns 1 where the press
// was on the scrollbar
EMBED_INLINE int window_editor_bar_press(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const GuiScrollbar *const bar = args->on ? &window->editor_across : &window->editor_down;
    unsigned long long total = 0ULL;
    unsigned long long displayed = 0ULL;
    unsigned long long first = 0ULL;
    EMBED_CALL(window_editor_bar_numbers, GuiWindowCtx, .window_read = window, .on = args->on, .total_out = &total,
               .displayed_out = &displayed, .first_out = &first);
    const unsigned int hit = EMBED_CALL(gui_scrollbar.hit, GuiScrollbarCfg, .bar_read = bar, .total = total,
                                        .displayed = displayed, .first = first, .x = args->x, .y = args->y);
    if (hit == GUI_SCROLLBAR_NONE)
    {
        return 0;
    }
    if (hit == GUI_SCROLLBAR_THUMB)
    {
        const GuiRect thumb = EMBED_CALL(gui_scrollbar.thumb, GuiScrollbarCfg, .bar_read = bar, .total = total,
                                         .displayed = displayed, .first = first);
        window->editor_bar_dragged = args->on ? 2u : 1u;
        window->editor_bar_grab = args->on ? (args->x - thumb.x) : (args->y - thumb.y);
        window->pending = 1;
        return 1;
    }
    const unsigned long long page = (displayed != 0ULL) ? displayed : 1ULL;
    unsigned long long moved;
    if (hit == GUI_SCROLLBAR_UP)
    {
        moved = (first > 0ULL) ? first - 1ULL : 0ULL;
    }
    else if (hit == GUI_SCROLLBAR_DOWN)
    {
        moved = first + 1ULL;
    }
    else if (hit == GUI_SCROLLBAR_ABOVE)
    {
        moved = (first > page) ? first - page : 0ULL;
    }
    else
    {
        moved = first + page;
    }
    EMBED_CALL(window_editor_bar_send, GuiWindowCtx, .window = window, .on = args->on, .row = moved);
    return 1;
}

// the thumb of the scrollbar a press took dragged to x, y, the view's first line or cell column where it puts it
EMBED_INLINE void window_editor_bar_drag(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const int across = window->editor_bar_dragged == 2u;
    const GuiScrollbar *const bar = across ? &window->editor_across : &window->editor_down;
    unsigned long long total = 0ULL;
    unsigned long long displayed = 0ULL;
    unsigned long long first = 0ULL;
    EMBED_CALL(window_editor_bar_numbers, GuiWindowCtx, .window_read = window, .on = across, .total_out = &total,
               .displayed_out = &displayed, .first_out = &first);
    unsigned long long wanted = first;
    EMBED_CALL(gui_scrollbar.first_at, GuiScrollbarCfg, .bar_read = bar, .total = total, .displayed = displayed,
               .x = args->x - (across ? window->editor_bar_grab : 0),
               .y = args->y - (across ? 0 : window->editor_bar_grab), .first_out = &wanted);
    if (wanted != first)
    {
        EMBED_CALL(window_editor_bar_send, GuiWindowCtx, .window = window, .on = across, .row = wanted, .edited = 1);
    }
}

// The tabs are in one side_menu, and the tabs row is a window on it. Along the row's scrollbar: the side_menu's
// width, the row's width and the pixels of the side_menu left of the row. The column down the side counts the same
// along its height
void window_tabs_bar_numbers(const GuiWindowCtx *args)
{
    const GuiWindow *const window = args->window_read;
    const int whole = EMBED_CALL(gui_tabs_glyphs.whole, GuiTabsGlyphsCfg, .glyphs = (GuiGlyphs *)&window->glyphs,
                                 .frame = &window->frame);
    const int width = window->frame.tabs_down ? window->frame.tabs.height : window->frame.tabs.width;
    // each count is 0 or more, and the change to unsigned retains its value
    *args->total_out = (whole > 0) ? (unsigned long long)whole : 0ULL;
    *args->displayed_out = (width > 0) ? (unsigned long long)width : 0ULL;
    *args->first_out = (window->frame.tabs_left > 0) ? (unsigned long long)window->frame.tabs_left : 0ULL;
}

// The tabs row's scrollbar hangs below the row, over the editor's top, a scrollbar's thickness tall, as the page hangs
// it. The editor does not move for it. The column's scrollbar goes down the column's right edge, over its tabs
void window_tabs_bar_layout(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const int bar = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_SCROLLBAR_WIDTH,
                               .scale = window->frame.scale);
    const GuiRect row = window->frame.tabs_row;
    const GuiRect tabs = window->frame.tabs;
    EMBED_CALL(gui_scrollbar.layout, GuiScrollbarCfg, .bar = &window->tabs_bar,
               .rect = window->frame.tabs_down ? (GuiRect){tabs.x + tabs.width - bar, tabs.y, bar, tabs.height}
                                               : (GuiRect){tabs.x, row.y + row.height, tabs.width, bar},
               .across = !window->frame.tabs_down, .scale = window->frame.scale);
}

// the tabs row moved to show the side_menu from `pixels`, retained between the side_menu's start and its end less the
// row's width
EMBED_INLINE void window_tabs_slide(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    unsigned long long whole = 0ULL;
    unsigned long long width = 0ULL;
    unsigned long long left = 0ULL;
    EMBED_CALL(window_tabs_bar_numbers, GuiWindowCtx, .window_read = window, .total_out = &whole,
               .displayed_out = &width, .first_out = &left);
    // the side_menu and the row are pixels on the screen, and each fits in an int
    const long long max = (whole > width) ? (long long)(whole - width) : 0LL;
    const long long below_max = (args->pixels > max) ? max : args->pixels;
    const long long wanted = (args->pixels < 0LL) ? 0LL : below_max;
    if (wanted != (long long)left)
    {
        window->frame.tabs_left = (int)wanted;
        window->pending = 1;
    }
}

// The tabs row retained on the side_menu. When the tab displayed changes, the row moves the least that shows that tab
// whole, as the page scrolls the tab displayed into sight
void window_tabs_follow(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    long long left = window->frame.tabs_left;
    const int displayed = cli_view_displayed();
    if (displayed != window->tabs_displayed_seen)
    {
        window->tabs_displayed_seen = displayed;
        if (displayed >= 0)
        {
            // the tab displayed is a place among the tabs, 0 or more
            const GuiRect tab = EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = &window->glyphs,
                                           .frame = &window->frame, .at = (unsigned int)displayed);
            const GuiRect row = window->frame.tabs;
            // the column moves along its height as the row moves along its width
            const int down = window->frame.tabs_down;
            const int start = down ? tab.y : tab.x;
            const int end = down ? (tab.y + tab.height) : (tab.x + tab.width);
            const int row_start = down ? row.y : row.x;
            const int row_end = down ? (row.y + row.height) : (row.x + row.width);
            if (start < row_start)
            {
                left -= row_start - start;
            }
            else if (end > row_end)
            {
                left += end - row_end;
            }
        }
    }
    EMBED_CALL(window_tabs_slide, GuiWindowCtx, .window = window, .pixels = left);
}

// A press at x, y on the tabs row's scrollbar. An arrow moves the row by GUI_TABS_STEP pixels, the track by the row's
// width, and the thumb begins a drag. It returns 1 where the press was on the scrollbar
EMBED_INLINE int window_tabs_bar_press(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    unsigned long long whole = 0ULL;
    unsigned long long width = 0ULL;
    unsigned long long left = 0ULL;
    EMBED_CALL(window_tabs_bar_numbers, GuiWindowCtx, .window_read = window, .total_out = &whole,
               .displayed_out = &width, .first_out = &left);
    if (window->frame.tabs_share < GUI_FIXED_ONE)
    {
        return 0;
    }
    const unsigned int hit = EMBED_CALL(gui_scrollbar.hit, GuiScrollbarCfg, .bar_read = &window->tabs_bar,
                                        .total = whole, .displayed = width, .first = left, .x = args->x, .y = args->y);
    if (hit == GUI_SCROLLBAR_NONE)
    {
        return 0;
    }
    if (hit == GUI_SCROLLBAR_THUMB)
    {
        const GuiRect thumb = EMBED_CALL(gui_scrollbar.thumb, GuiScrollbarCfg, .bar_read = &window->tabs_bar,
                                         .total = whole, .displayed = width, .first = left);
        window->editor_bar_dragged = 3u;
        window->editor_bar_grab = window->frame.tabs_down ? (args->y - thumb.y) : (args->x - thumb.x);
        window->pending = 1;
        return 1;
    }
    const long long step =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TABS_STEP, .scale = window->frame.scale);
    // the row's width is pixels on the screen, and it fits in a long long
    const long long page = (long long)width;
    const long long from = (long long)left;
    const long long moved = (hit == GUI_SCROLLBAR_UP)      ? from - step
                            : (hit == GUI_SCROLLBAR_DOWN)  ? from + step
                            : (hit == GUI_SCROLLBAR_ABOVE) ? from - page
                                                           : from + page;
    EMBED_CALL(window_tabs_slide, GuiWindowCtx, .window = window, .pixels = moved);
    return 1;
}

// the tabs row's thumb dragged to x, the row moved to show the side_menu where the thumb puts it
EMBED_INLINE void window_tabs_bar_drag(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    unsigned long long whole = 0ULL;
    unsigned long long width = 0ULL;
    unsigned long long left = 0ULL;
    EMBED_CALL(window_tabs_bar_numbers, GuiWindowCtx, .window_read = window, .total_out = &whole,
               .displayed_out = &width, .first_out = &left);
    unsigned long long wanted = left;
    // the grab holds along the bar's own way, across the row or down the column
    const int down = window->frame.tabs_down;
    EMBED_CALL(gui_scrollbar.first_at, GuiScrollbarCfg, .bar_read = &window->tabs_bar, .total = whole,
               .displayed = width, .x = down ? args->x : (args->x - window->editor_bar_grab),
               .y = down ? (args->y - window->editor_bar_grab) : args->y, .first_out = &wanted);
    // the side_menu is pixels on the screen, and the place fits in a long long
    EMBED_CALL(window_tabs_slide, GuiWindowCtx, .window = window, .pixels = (long long)wanted);
}

// the tip gone, as a press, a key, the pointer's leave or the focus's loss takes it
EMBED_INLINE void window_tip_cleared(const GuiWindowCtx *args)
{
    args->window->pending = EMBED_CALL(gui_tip_pointer.point, GuiTipPointCfg, .tip = &args->window->tip, .label = NULL,
                                       .time_ms = cli_clock_milliseconds()) ||
                            args->window->pending;
}

static void window_press(const GuiInputHandlerCfg *args)
{
    GuiWindow *window = args->window;
    const GuiInput *input = args->input;
    EMBED_CALL(window_tip_cleared, GuiWindowCtx, .window = window);
    // the press after the one that started the autoscroll ends it, whichever button, and does nothing else
    if (window->autoscroll)
    {
        window->autoscroll = 0;
        return;
    }
    // A press on a row of the quick open chooses it, and the box takes a press on the rest of it. A press off the box
    // closes it, and the press goes on to what is under it
    unsigned int quick_row = 0u;
    const unsigned int quick_hit = EMBED_CALL(gui_quick.hit, GuiQuickCfg, .frame = &window->frame, .x = input->x,
                                              .y = input->y, .index_out = &quick_row);
    if (quick_hit == CLI_HIT_QUICK_ROW)
    {
        CliQuickChoice choice = {CLI_QUICK_CHOSE_NONE, "", {0ULL, 0ULL}, 0, "", ""};
        if (EMBED_CALL(gui_quick.press, GuiQuickCfg, .at = quick_row, .choice_out = &choice))
        {
            EMBED_CALL(window_quick_chosen, GuiWindowCtx, .window = window, .choice = &choice);
        }
        window->pending = 1;
        return;
    }
    if (quick_hit == CLI_HIT_QUICK_BOX)
    {
        return;
    }
    if (quick_hit == CLI_HIT_QUICK_OUTSIDE)
    {
        EMBED_CALL(cli_quick.close, CliQuickCfg, .at = 0u);
        window->pending = 1;
    }
    // a press off the rename box closes it; the press goes on to what is under it
    if (window->rename.open &&
        !EMBED_CALL(gui_rename.hit, GuiRenameCfg, .rename_read = &window->rename, .x = input->x, .y = input->y))
    {
        EMBED_CALL(gui_rename.close, GuiRenameCfg, .rename = &window->rename);
        window->pending = 1;
    }
    if (window->remote.open &&
        !EMBED_CALL(gui_rename.hit, GuiRenameCfg, .rename_read = &window->remote, .x = input->x, .y = input->y))
    {
        EMBED_CALL(gui_rename.close, GuiRenameCfg, .rename = &window->remote);
        window->pending = 1;
    }
    if (window->words.open &&
        !EMBED_CALL(gui_rename.hit, GuiRenameCfg, .rename_read = &window->words, .x = input->x, .y = input->y))
    {
        EMBED_CALL(gui_rename.close, GuiRenameCfg, .rename = &window->words);
        window->pending = 1;
    }
    if (input->button == GUI_BUTTON_MIDDLE)
    {
        EMBED_CALL(window_middle_press, GuiWindowCtx, .window = window, .x = input->x, .y = input->y);
        return;
    }
    if (input->button == GUI_BUTTON_RIGHT)
    {
        EMBED_CALL(window_menus_away, GuiWindowCtx, .window = window, .x = input->x, .y = input->y);
        EMBED_CALL(window_work_right_press, GuiWindowCtx, .window = window, .input = input);
        return;
    }
    if (EMBED_CALL(window_terminal_grip, GuiWindowCtx, .window_read = window, .x = input->x, .y = input->y))
    {
        window->terminal_gripped = 1;
        window->terminal_height = 0u;
        return;
    }
    if (EMBED_CALL(window_preview_grip, GuiWindowCtx, .window_read = window, .x = input->x, .y = input->y))
    {
        window->preview_gripped = 1;
        return;
    }
    // A press in the top band while the claim retains the bar away shows the bar at once, with no rest and no slide.
    // The press then goes to the bar's title under it, and not to the editor under the band. The bar displayed is lower
    // than the band, and the window reads the press at the middle of the titles' row
    GuiInput aimed;
    if (window->claim.autohidden && !window->claim.left_alone && (window->claim.displayed != GUI_AUTOHIDE_TOP) &&
        (EMBED_CALL(gui_autohide_width.zone, GuiAutohideWidthCfg, .width = window->frame.width,
                    .height = window->frame.height, .scale = window->frame.scale,
                    .controls_width = window->frame.controls.width, .x = input->x, .y = input->y,
                    .work_top = window->frame.inside.y) == GUI_AUTOHIDE_TOP))
    {
        EMBED_CALL(gui_autohide_pointer.show_now, GuiAutohidePointerCfg, .claim = &window->claim, .x = input->x,
                   .y = input->y, .zone = GUI_AUTOHIDE_TOP, .now_ms = cli_clock_milliseconds());
        window->autohide_moving = 1;
        EMBED_CALL(window_autohide_layout, GuiWindowCtx, .window = window);
        if (window->menubar.titles > 0u)
        {
            const GuiRect row = window->menubar.title[0].rect;
            aimed = *input;
            aimed.y = (input->y < row.y) ? (row.y + (row.height / 2)) : input->y;
            input = &aimed;
        }
    }
    const unsigned int hit = EMBED_CALL(cli_window_input.hit, GuiWindowInputCfg, .window_read = window, .input = input);
    window->pressed =
        ((hit == GUI_HIT_MINIMIZE) || (hit == GUI_HIT_MAXIMIZE) || (hit == GUI_HIT_CLOSE)) ? hit : GUI_HIT_CLIENT;
    if (window->pressed != GUI_HIT_CLIENT)
    {
        // the control's bead flattens with the press the system acts on at the release
        const unsigned int control =
            EMBED_CALL(gui_controls.hit, GuiControlsCfg, .frame = &window->frame, .x = input->x, .y = input->y);
        if (control < GUI_CONTROLS)
        {
            EMBED_CALL(gui_buttons_move.press, GuiButtonsMoveCfg, .buttons = &window->controls_buttons, .tool = control,
                       .time_ms = cli_clock_milliseconds());
            window->buttons_moving = 1;
        }
    }
    if (hit != GUI_HIT_CLIENT)
    {
        return;
    }
    // A press on the tabs row's scrollbar moves the row over the side_menu of tabs. A press on either of the editor's
    // scrollbars moves the view over the file's grid. Neither press goes anywhere else
    if (EMBED_CALL(window_tabs_bar_press, GuiWindowCtx, .window = window, .x = input->x, .y = input->y))
    {
        return;
    }
    if (!EMBED_CALL(gui_work.is_open, GuiWorkCfg,
                    .work_read = EMBED_CALL(window_work_here, GuiWindowCtx, .window_read = window)) &&
        (EMBED_CALL(window_editor_bar_press, GuiWindowCtx, .window = window, .on = 0, .x = input->x, .y = input->y) ||
         EMBED_CALL(window_editor_bar_press, GuiWindowCtx, .window = window, .on = 1, .x = input->x, .y = input->y)))
    {
        return;
    }
    // A press on the second split gives it the keys first. The editor then takes that half, and the press goes on to
    // the editor there
    if (!EMBED_CALL(gui_work.is_open, GuiWorkCfg,
                    .work_read = EMBED_CALL(window_work_here, GuiWindowCtx, .window_read = window)) &&
        EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.split, .x = input->x,
                   .y = input->y))
    {
        EMBED_CALL(window_split_move, GuiWindowCtx, .window = window);
    }
    GuiWindowHit pressed = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = window, .x = input->x, .y = input->y, .hit = &pressed);
    // a press anywhere takes the keys from the displayed pane's field, the right pane's field and the Definitions
    // pane's field. The field's own action takes them back
    EMBED_CALL(window_pane, GuiWindowCtx, .window = window)->keys = 0;
    EMBED_CALL(window_right_pane, GuiWindowCtx, .window = window)->keys = 0;
    window->definitions_pane.keys = 0;
    // A press on the map goes to that part of the text, and can begin the slider's drag. The top comes from what the
    // map shows
    unsigned long long top = 0ULL;
    if ((pressed.hit == CLI_HIT_NONE) &&
        EMBED_CALL(gui_minimap_position_scale.press, GuiMinimapPositionScaleCfg, .map = &window->minimap,
                   .place = window->frame.map_whole, .clip = window->frame.map, .scale = window->frame.scale,
                   .editor = &window->editor,
                   .on_screen = EMBED_CALL(window_on_screen, GuiWindowCtx, .window_read = window), .x = input->x,
                   .y = input->y, .top = &top))
    {
        pressed.hit = CLI_HIT_MAP;
        pressed.row = top;
    }
    EMBED_CALL(window_clicks_counted, GuiWindowCtx, .window = window, .input = input);
    const unsigned long long now_ms = cli_clock_milliseconds();
    window->dragging = (pressed.hit == CLI_HIT_EDITOR) || (pressed.hit == CLI_HIT_GUTTER);
    window->terminal_dragged = (pressed.hit == CLI_HIT_TERMINAL) ? (pressed.index + 1u) : 0u;
    window->moved = pressed;
    // a press on a tool flattens its bead whatever the press does after
    if (pressed.hit == CLI_HIT_TOOL)
    {
        // the tools are fewer than an int counts
        EMBED_CALL(gui_side_menu_frame_x.press, GuiSideMenuFrameXCfg, .side_menu = &window->side_menu,
                   .frame = &window->frame, .at = (int)pressed.index, .time_ms = now_ms);
        window->buttons_moving = 1;
    }
    // a press on the icon a preview shows ends the preview with its pane located and does nothing else
    if (EMBED_CALL(gui_sides.press, GuiSidesCfg, .sides = &window->sides, .side_menu = &window->side_menu,
                   .frame = &window->frame, .x = input->x, .y = input->y))
    {
        return;
    }
    EMBED_CALL(window_pressed, GuiWindowCtx, .window = window, .hit = &pressed,
               .on = EMBED_CALL(window_shift, GuiWindowCtx, .input = input), .input = input);
}

// The tip for the button the pointer at x, y is on, read from `hit`. A tool's label and keys go over its button, and a
// control's name over it. The terminal's new and split buttons and a terminal tab's close show theirs at the pointer.
// No tip shows elsewhere. The controls are on no hit, and this asks for their rectangles
EMBED_INLINE int window_tip_point(const GuiWindowCtx *args)
{
    static const char *const s_control_labels[GUI_CONTROLS] = {"window.minimize", "window.maximize", "window.close"};
    GuiWindow *const window = args->window;
    const GuiFrame *const frame = &window->frame;
    const GuiWindowHit *const hit = args->hit;
    const char *label = NULL;
    const char *keys = NULL;
    GuiRect anchor = {args->x, args->y, 1, 1};
    int beside = 0;
    const unsigned int control =
        EMBED_CALL(gui_controls.hit, GuiControlsCfg, .frame = frame, .x = args->x, .y = args->y);
    if ((hit->hit == CLI_HIT_TOOL) && (hit->index < g_gui_tools_count))
    {
        // a side_menu tool's tip is at its right, off the side_menu, where it covers no tool
        label = cli_message(g_gui_tools[hit->index].label);
        keys = EMBED_CALL(window_command_keys, GuiWindowCtx, .name = g_gui_tools[hit->index].command);
        anchor = EMBED_CALL(gui_side_menu.button, GuiSideMenuCfg, .frame = frame, .at = hit->index);
        beside = 1;
    }
    else if ((hit->hit == CLI_HIT_BAR_TOOL) && (hit->index < GUI_TOP_MENU_TOOLS))
    {
        label = cli_message(g_gui_top_menu_tools[hit->index].label);
        keys = EMBED_CALL(window_command_keys, GuiWindowCtx, .name = g_gui_top_menu_tools[hit->index].name);
        anchor = EMBED_CALL(gui_top_menu.tool_rect, GuiTopMenuCfg, .frame = frame, .which = hit->index);
    }
    else if (hit->hit == CLI_HIT_READER_TOOL)
    {
        // the reader's button's label and keys, whose texts last while the reader's menus do
        CliItem item;
        const char *icon = NULL;
        if (EMBED_CALL(cli_reader_menus.toolbar_item, CliReaderMenusCfg, .at = hit->index, .item = &item,
                       .icon_out = &icon))
        {
            label = item.label;
            keys = item.keys;
            anchor = EMBED_CALL(gui_reader_bar.button, GuiReaderBarCfg, .frame = frame, .at = hit->index);
        }
    }
    else if (control < GUI_CONTROLS)
    {
        label = cli_message(s_control_labels[control]);
        anchor = EMBED_CALL(gui_controls.rect, GuiControlsCfg, .frame = frame, .which = control);
    }
    else if (hit->hit == CLI_HIT_WORDMARK)
    {
        label = "orior";
        anchor = EMBED_CALL(gui_wordmark_frame.logo_square, GuiWordmarkFrameCfg, .frame = frame,
                            .now_ms = cli_clock_milliseconds());
    }
    else if ((hit->hit == CLI_HIT_TERMINAL_NEW) || (hit->hit == CLI_HIT_TERMINAL_SPLIT))
    {
        // the label and keys of the catalog row of the button's command
        CliItem item;
        if (cli_menus_named(&(CliMenusCfg){.name = (hit->hit == CLI_HIT_TERMINAL_NEW) ? CLI_TERMINAL_NEW_COMMAND
                                                                                      : CLI_TERMINAL_SPLIT_COMMAND,
                                           .item = &item}))
        {
            label = cli_message(item.label);
            keys = item.keys;
        }
    }
    else if (hit->hit == CLI_HIT_TERMINAL_TAB_CLOSE)
    {
        label = cli_message("window-notice.close-terminal-tip");
    }
    return EMBED_CALL(gui_tip_pointer.point, GuiTipPointCfg, .tip = &window->tip, .label = label, .keys = keys,
                      .anchor = anchor, .beside = beside, .time_ms = cli_clock_milliseconds());
}

// The keys go to what the pointer moved onto, as the focus follows it. The editor and its gutter take them, and a
// terminal's screen takes them. A pane's rows take them from both. The rest of the window leaves them where they are
static void window_focus_follow(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const unsigned int hit = args->hit->hit;
    const unsigned int terminal_hit = EMBED_CALL(window_terminal_hit, GuiWindowCtx, .hit = args->hit);
    const int editor = (hit == CLI_HIT_EDITOR) || (hit == CLI_HIT_GUTTER);
    const int pane = (hit == CLI_HIT_PANE_ROW) || (hit == CLI_HIT_FOOT_ROW) || (hit == CLI_HIT_DEFINITIONS_ROW) ||
                     (hit == CLI_HIT_RIGHT_ROW);
    if ((terminal_hit != CLI_TERMINAL_HIT_PANE) && !editor && !pane)
    {
        return;
    }
    if (cli_terminal_tabs_keys_follow(&(CliTerminalTabsPressCfg){.hit = terminal_hit, .index = args->hit->index}))
    {
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
    }
    if (editor != window->editing)
    {
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = editor);
    }
}

static void window_move(const GuiInputHandlerCfg *args)
{
    GuiWindow *window = args->window;
    // The autoscroll reads the pointer's place at each move, and the next frame scrolls by its distance. A move past
    // the rest pixels either way makes the hold a drag, which its button's release ends
    if (window->autoscroll)
    {
        window->autoscroll_pointer_x = args->input->x;
        window->autoscroll_pointer_y = args->input->y;
        if ((EMBED_CALL(window_autoscroll_past, GuiWindowCtx, .x = args->input->y - window->autoscroll_y) != 0) ||
            (EMBED_CALL(window_autoscroll_past, GuiWindowCtx, .x = args->input->x - window->autoscroll_x) != 0))
        {
            window->autoscroll_dragged = 1;
        }
        return;
    }
    if (window->editor_bar_dragged == 3u)
    {
        EMBED_CALL(window_tabs_bar_drag, GuiWindowCtx, .window = window, .x = args->input->x, .y = args->input->y);
        return;
    }
    if (window->editor_bar_dragged != 0u)
    {
        EMBED_CALL(window_editor_bar_drag, GuiWindowCtx, .window = window, .x = args->input->x, .y = args->input->y);
        return;
    }
    if (window->terminal_gripped)
    {
        EMBED_CALL(window_terminal_drag, GuiWindowCtx, .window = window, .y = args->input->y);
        return;
    }
    if (window->preview_gripped)
    {
        EMBED_CALL(window_preview_drag, GuiWindowCtx, .window = window, .x = args->input->x);
        return;
    }
    // a press that holds a view of the work gives it each move, as the drag of a bone in the skeleton editor
    if (window->work_dragged)
    {
        const unsigned int answer = EMBED_CALL(
            gui_work.moved, GuiWorkCfg, .work = EMBED_CALL(window_work_here, GuiWindowCtx, .window_read = window),
            .frame = &window->frame, .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y,
            .mods = args->input->mods);
        if ((answer == GUI_WORK_CURSOR) || (answer == GUI_WORK_EDITED))
        {
            EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = answer == GUI_WORK_EDITED);
            window->pending = 1;
        }
        return;
    }
    // a drag that began in a terminal's pane goes on with its choice in it, the pointer clamped to its rows and columns
    if (window->terminal_dragged != 0u)
    {
        GuiWindowHit moved = {CLI_HIT_TERMINAL, 0u, window->terminal_dragged - 1u, 0ULL, 0ULL};
        if (EMBED_CALL(gui_terminal.cell_at, GuiTerminalCfg, .terminal_read = &window->terminal,
                       .frame = &window->frame, .glyphs = (GuiGlyphs *)&window->glyphs, .view = moved.index,
                       .x = args->input->x, .y = args->input->y, .row = &moved.row, .column = &moved.column) &&
            ((moved.row != window->moved.row) || (moved.column != window->moved.column)))
        {
            window->moved = moved;
            const CliTerminalTabsPressCfg pointed = {CLI_TERMINAL_HIT_PANE, moved.index, moved.row, moved.column,
                                                     window->clicks,        0,           0};
            if (cli_terminal_tabs_pointer(&pointed))
            {
                EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
            }
        }
        return;
    }
    if (window->claim.autohidden)
    {
        const GuiFrame *const frame = &window->frame;
        const unsigned long long now_ms = cli_clock_milliseconds();
        EMBED_CALL(gui_autohide_pointer.move, GuiAutohidePointerCfg, .claim = &window->claim, .x = args->input->x,
                   .y = args->input->y,
                   .zone = EMBED_CALL(gui_autohide_width.zone, GuiAutohideWidthCfg, .width = frame->width,
                                      .height = frame->height, .scale = frame->scale,
                                      .controls_width = frame->controls.width, .x = args->input->x, .y = args->input->y,
                                      .work_top = frame->inside.y),
                   .over_parts = EMBED_CALL(window_over_parts, GuiWindowCtx, .window_read = window, .x = args->input->x,
                                            .y = args->input->y),
                   .menu_open = cli_menus_levels() > 0u, .now_ms = cli_clock_milliseconds());
        if (EMBED_CALL(gui_autohide.moving, GuiAutohideCfg, .autohide_read = &window->claim, .time_ms = now_ms))
        {
            window->autohide_moving = 1;
            EMBED_CALL(window_autohide_layout, GuiWindowCtx, .window = window);
        }
    }
    // the marks the pointer leaves on what it is over are the window's own
    window->pending =
        EMBED_CALL(gui_menubar_glyphs_frame_x.move, GuiMenubarGlyphsFrameXCfg, .menubar = &window->menubar,
                   .glyphs = &window->glyphs, .frame = &window->frame, .x = args->input->x, .y = args->input->y) ||
        window->pending;
    window->pending = EMBED_CALL(gui_side_menu_frame_x.move, GuiSideMenuFrameXCfg, .side_menu = &window->side_menu,
                                 .frame = &window->frame, .x = args->input->x, .y = args->input->y,
                                 .time_ms = cli_clock_milliseconds()) ||
                      window->pending;
    // the side pane's waits begun and ended by where the pointer is, and a preview it left taken back
    if (EMBED_CALL(gui_sides.move, GuiSidesCfg, .sides = &window->sides, .side_menu = &window->side_menu,
                   .still = window->motion_still, .frame = &window->frame, .x = args->input->x, .y = args->input->y,
                   .time_ms = cli_clock_milliseconds()))
    {
        EMBED_CALL(window_sides_positioned, GuiWindowCtx, .window = window);
    }
    const GuiPaneTable *const table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window);
    const int pane_moved =
        (table != NULL) &&
        EMBED_CALL(gui_pane.move, GuiPaneCfg, .table = table,
                   .pane = EMBED_CALL(window_pane, GuiWindowCtx, .window = window), .frame = &window->frame,
                   .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    const GuiPaneTable *const foot = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window);
    const int foot_moved =
        (foot != NULL) &&
        EMBED_CALL(gui_pane.move, GuiPaneCfg, .table = foot,
                   .pane = EMBED_CALL(window_foot_pane, GuiWindowCtx, .window = window), .frame = &window->frame,
                   .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    const GuiPaneTable *const definitions = EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = window);
    const int definitions_moved =
        (definitions != NULL) &&
        EMBED_CALL(gui_pane.move, GuiPaneCfg, .table = definitions, .pane = &window->definitions_pane,
                   .frame = &window->frame, .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    const GuiPaneTable *const right = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window);
    const int right_moved =
        (right != NULL) &&
        EMBED_CALL(gui_pane.move, GuiPaneCfg, .table = right,
                   .pane = EMBED_CALL(window_right_pane, GuiWindowCtx, .window = window), .frame = &window->frame,
                   .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    window->pending = pane_moved || foot_moved || definitions_moved || right_moved || window->pending;
    // the slider dragged goes to the part of the text it is over, as a press on the map does
    unsigned long long top = 0ULL;
    if (EMBED_CALL(gui_minimap_position_scale.drag, GuiMinimapPositionScaleCfg, .map = &window->minimap,
                   .y = args->input->y, .top = &top))
    {
        if ((window->editor.frame != NULL) && (top != window->editor.frame->top))
        {
            GuiWindowHit dragged = {CLI_HIT_MAP, 0u, 0u, top, 0ULL};
            EMBED_CALL(window_view_scroll, GuiWindowCtx, .window = window, .hit = &dragged);
        }
        return;
    }
    GuiWindowHit moved = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = window, .x = args->input->x, .y = args->input->y,
               .hit = &moved);
    // A gripped column line follows the pointer across the editor's cells. The column before it is as wide as the
    // cells from its offset to the pointer, one at the least
    if (window->column_drag != 0u)
    {
        const CliViewFrame *const frame = window->editor.frame;
        if ((moved.hit == CLI_HIT_EDITOR) && (frame != NULL) && (frame->table != 0u) &&
            (window->column_drag <= frame->column_count))
        {
            const unsigned long long from = frame->column_offset[window->column_drag - 1u];
            const unsigned long long width = (moved.column > from) ? moved.column - from : 1ULL;
            // a column's width in cells is far inside what an unsigned int represents
            const CliViewInput sized = {
                .type = CLI_VIEW_COLUMN, .column = window->column_drag - 1u, .columns = (unsigned int)width};
            EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &sized, .edited = 0);
        }
        return;
    }
    // the tip follows the button the pointer is on, before the hit's own test, as the controls share one hit
    window->pending = EMBED_CALL(window_tip_point, GuiWindowCtx, .window = window, .hit = &moved, .x = args->input->x,
                                 .y = args->input->y) ||
                      window->pending;
    // a pointer that moved on no cell and no row brings nothing new
    if ((moved.hit == window->moved.hit) && (moved.level == window->moved.level) &&
        (moved.index == window->moved.index) && (moved.row == window->moved.row) &&
        (moved.column == window->moved.column))
    {
        return;
    }
    window->moved = moved;
    // where the keys follow the pointer, they go to what it moved onto while no button holds a drag or a menu is open
    if (window->focus_follows && !window->dragging && (cli_menus_levels() == 0u))
    {
        EMBED_CALL(window_focus_follow, GuiWindowCtx, .window = window, .hit = &moved);
    }
    // the bar's tool the pointer is on lights
    const unsigned int top_menu_tool = (moved.hit == CLI_HIT_BAR_TOOL) ? moved.index : GUI_TOP_MENU_TOOL_NONE;
    if (top_menu_tool != window->top_menu_tool_pointed)
    {
        window->top_menu_tool_pointed = top_menu_tool;
        window->pending = 1;
    }
    // and so does the reader's toolbar's button. Its index is a button among the items, which an int counts
    const int reader_tool = (moved.hit == CLI_HIT_READER_TOOL) ? (int)moved.index : -1;
    if (reader_tool != window->reader_bar_pointed)
    {
        window->reader_bar_pointed = reader_tool;
        window->pending = 1;
    }
    // the menus mark the title or the row the pointer moved onto
    if (moved.hit == CLI_HIT_MENU_TITLE)
    {
        cli_menus_title_move(&(CliMenusCfg){.at = moved.index});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
    }
    else if (moved.hit == CLI_HIT_MENU_ROW)
    {
        cli_menus_row_move(&(CliMenusCfg){.level = moved.level, .at = moved.index});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
    }
    // a drag in the editor chooses in it; else the panels follow the pointer
    if (window->dragging)
    {
        const CliViewInput pointed = {.type = CLI_VIEW_POINTER,
                                      .pointer = CLI_VIEW_POINTER_MOVED,
                                      .row = moved.row,
                                      .column = moved.column,
                                      .clicks = window->clicks,
                                      .gutter = moved.hit == CLI_HIT_GUTTER};
        EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &pointed, .edited = 0);
        return;
    }
    const CliServersPanelsPointerCfg pointer = {moved.hit == CLI_HIT_EDITOR, moved.row, moved.column,
                                                moved.hit == CLI_HIT_HOVER_BOX};
    cli_servers_panels_pointer(&pointer);
    EMBED_CALL(window_panels_take, GuiWindowCtx, .window = window);
}

static void window_leave(const GuiInputHandlerCfg *args)
{
    GuiWindow *window = args->window;
    // the window's own pointer, while a test moves it, does not leave with the system's cursor
    if (window->pointer_own)
    {
        return;
    }
    EMBED_CALL(window_tip_cleared, GuiWindowCtx, .window = window);
    EMBED_CALL(gui_autohide_still_table.leave, GuiAutohideStillCfg, .claim = &window->claim,
               .now_ms = cli_clock_milliseconds());
    EMBED_CALL(gui_sides.leave, GuiSidesCfg, .sides = &window->sides, .time_ms = cli_clock_milliseconds());
    EMBED_CALL(gui_side_menu_frame_x.leave, GuiSideMenuFrameXCfg, .side_menu = &window->side_menu,
               .frame = &window->frame);
    window->pending = 1;
}

static void window_release(const GuiInputHandlerCfg *args)
{
    GuiWindow *window = args->window;
    // The middle button let go ends the autoscroll where the pointer dragged while it ran, in the window or out of it.
    // It leaves a click's scroll to run, and it ends no drag of the left button's
    if (args->input->button == GUI_BUTTON_MIDDLE)
    {
        if (window->autoscroll && window->autoscroll_dragged)
        {
            window->autoscroll = 0;
        }
        return;
    }
    // The right button let go ends the hold of a view of the work that its press began. It ends no other press
    if (args->input->button == GUI_BUTTON_RIGHT)
    {
        if (window->work_right)
        {
            window->work_dragged = 0;
            window->work_right = 0;
            EMBED_CALL(gui_work.released, GuiWorkCfg,
                       .work = EMBED_CALL(window_work_here, GuiWindowCtx, .window_read = window),
                       .frame = &window->frame, .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
            window->pending = 1;
        }
        return;
    }
    if (window->editor_bar_dragged != 0u)
    {
        window->editor_bar_dragged = 0u;
        window->pending = 1;
    }
    // a bead let go springs back where a press flattened it, on the side_menu or on the bar
    EMBED_CALL(gui_side_menu_frame_x.release, GuiSideMenuFrameXCfg, .side_menu = &window->side_menu,
               .frame = &window->frame, .time_ms = cli_clock_milliseconds());
    EMBED_CALL(gui_buttons_move.release, GuiButtonsMoveCfg, .buttons = &window->top_menu_buttons,
               .time_ms = cli_clock_milliseconds());
    EMBED_CALL(gui_buttons_move.release, GuiButtonsMoveCfg, .buttons = &window->controls_buttons,
               .time_ms = cli_clock_milliseconds());
    EMBED_CALL(gui_buttons_move.release, GuiButtonsMoveCfg, .buttons = &window->tab_buttons,
               .time_ms = cli_clock_milliseconds());
    window->buttons_moving = 1;
    window->terminal_gripped = 0;
    if (window->work_dragged && !window->work_right)
    {
        window->work_dragged = 0;
        EMBED_CALL(gui_work.released, GuiWorkCfg,
                   .work = EMBED_CALL(window_work_here, GuiWindowCtx, .window_read = window), .frame = &window->frame,
                   .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    }
    // the window saves the share that the drag of the preview's edge left once, at the release
    if (window->preview_gripped)
    {
        window->preview_gripped = 0;
        EMBED_CALL(cli_preview.share_set, CliPreviewCfg, .share = (unsigned int)window->frame.preview_share, .save = 1);
    }
    if (window->terminal_dragged != 0u)
    {
        GuiWindowHit released = {CLI_HIT_TERMINAL, 0u, window->terminal_dragged - 1u, 0ULL, 0ULL};
        (void)EMBED_CALL(gui_terminal.cell_at, GuiTerminalCfg, .terminal_read = &window->terminal,
                         .frame = &window->frame, .glyphs = (GuiGlyphs *)&window->glyphs, .view = released.index,
                         .x = args->input->x, .y = args->input->y, .row = &released.row, .column = &released.column);
        window->terminal_dragged = 0u;
        const CliTerminalTabsPressCfg pointed = {
            CLI_TERMINAL_HIT_PANE, released.index, released.row, released.column, window->clicks, 0, 1};
        if (cli_terminal_tabs_pointer(&pointed))
        {
            EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
        }
    }
    if (window->minimap.dragging)
    {
        window->minimap.dragging = 0;
        window->pending = 1;
    }
    if (window->column_drag != 0u)
    {
        window->column_drag = 0u;
        window->pending = 1;
    }
    if (window->dragging)
    {
        window->dragging = 0;
        GuiWindowHit released = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
        EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = window, .x = args->input->x, .y = args->input->y,
                   .hit = &released);
        const CliViewInput pointed = {.type = CLI_VIEW_POINTER,
                                      .pointer = CLI_VIEW_POINTER_UP,
                                      .row = released.row,
                                      .column = released.column,
                                      .clicks = window->clicks,
                                      .gutter = released.hit == CLI_HIT_GUTTER};
        EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &pointed, .edited = 0);
    }
}

// The keys that the input of the fonts takes while it composes, by name in the order of their bytes. Then the kind
// of each (font_input.h)
#define WINDOW_INPUT_KEYS 9u
static const char *const s_input_key_names[WINDOW_INPUT_KEYS] = {"Backspace", "Down",   "Enter", "Escape", "Left",
                                                                 "PageDown",  "PageUp", "Right", "Up"};
static const unsigned int s_input_key_kinds[WINDOW_INPUT_KEYS] = {
    FONT_INPUT_BACK,      FONT_INPUT_DOWN,    FONT_INPUT_ENTER, FONT_INPUT_ESCAPE, FONT_INPUT_LEFT,
    FONT_INPUT_PAGE_DOWN, FONT_INPUT_PAGE_UP, FONT_INPUT_RIGHT, FONT_INPUT_UP};

// The key `name` given to the input of the fonts that is on, by a binary search of the names. 1 where the input takes
// it, and the window draws again
EMBED_INLINE int window_input_keyed(const GuiWindowCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = WINDOW_INPUT_KEYS;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = s_input_key_names[middle],
                                     .other_pointer = args->name);
        if (order == 0)
        {
            const unsigned int answer =
                EMBED_CALL(cli_plugins_font.input_key, CliPluginsFontCfg, .kind = s_input_key_kinds[middle]);
            args->window->pending = args->window->pending || (answer != 0u);
            return (answer & FONT_INPUT_TAKEN) != 0u;
        }
        if (order < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return 0;
}

// The text `name`, `row` bytes, given to the input of the fonts that is on. A space and a printable byte of ASCII go to
// it, one key at a time. 1 where the input takes it, and the window draws again
EMBED_INLINE int window_input_typed(const GuiWindowCtx *args)
{
    const char byte = args->name[0];
    if ((args->row != 1ULL) || (byte < ' ') || (byte > '~'))
    {
        return 0;
    }
    const unsigned int answer = EMBED_CALL(cli_plugins_font.input_key, CliPluginsFontCfg,
                                           .kind = (byte == ' ') ? FONT_INPUT_SPACE : FONT_INPUT_TYPED, .byte = byte);
    args->window->pending = args->window->pending || (answer != 0u);
    return (answer & FONT_INPUT_TAKEN) != 0u;
}

void window_key(const GuiInputHandlerCfg *args)
{
    GuiWindow *const window = args->window;
    // a key that comes clears the text of the last key, and this key can end a chord
    window->chord_ended = 0;
    // While a chord's first stroke waits, the system repeats only that stroke as the reader holds it. The chord waits
    // on
    if (args->input->repeat && (window->chord[0] != '\0'))
    {
        return;
    }
    EMBED_CALL(window_tip_cleared, GuiWindowCtx, .window = window);
    cli_notices_key(&(CliNoticesCfg){.name = args->input->name, .editing = window->editing});
    // the input of the fonts takes its keys while it composes, before any part of the window
    if (!window->wordmark.exists &&
        EMBED_CALL(window_input_keyed, GuiWindowCtx, .window = window, .name = args->input->name))
    {
        return;
    }
    EMBED_CALL(window_key_take, GuiWindowCtx, .window = window, .name = args->input->name,
               .on = window->wordmark.exists);
}

// The keys gone to another window: the menus open close, and the caret stands still until the keys come back.
static void window_blur(const GuiInputHandlerCfg *args)
{
    args->window->blurred = 1;
    // a chord's first stroke waits no longer
    args->window->chord[0] = '\0';
    args->window->pending = 1;
    EMBED_CALL(window_tip_cleared, GuiWindowCtx, .window = args->window);
    EMBED_CALL(window_menus_close, GuiWindowCtx, .window = args->window);
    // the changed tabs saved as the window loses the focus while auto save is on
    if (args->window->autosave)
    {
        args->window->edited_ms = 0ULL;
        EMBED_CALL(window_tabs_save, GuiWindowCtx, .window = args->window);
    }
}

// The focus come to the main window or to Preferences' window: the signal moves to the edge of the one that holds it.
// On the main window, the caret's blink begins again after the input rest.
static void window_focus(const GuiInputHandlerCfg *args)
{
    // the reader can change menus.json while the window is in the back
    EMBED_CALL(window_reader_menus_read, GuiWindowCtx, .window = args->window);
    args->window->blurred = 0;
    args->window->caret_blink_start_ms = cli_clock_milliseconds() + GUI_CARET_INPUT_REST_MS;
    args->window->preferences.focused = 0;
    args->window->pending = 1;
    args->window->preferences_pending = 1;
}

static void window_preferences_focus(const GuiInputHandlerCfg *args)
{
    args->window->preferences.focused = 1;
    args->window->pending = 1;
    args->window->preferences_pending = 1;
}

// The menu of the tab at `at` built as the menus' own rows, as tabs.js gives it. The rows are Close, Close others,
// Close All, a line and Copy path, and one tab alone has no Close others. Returns 1, or 0 where no view is at `at`
EMBED_INLINE int window_tab_menu(const GuiWindowCtx *args)
{
    // the rows run with the view's key, copied into the window thread's own buffer, which is while the menu does
    static char s_menu_key[CLI_NAME_MAX_LEN];
    const char *const key = s_menu_key;
    if (!cli_view_key(&(CliViewAtCfg){.at = args->at, .key_out = s_menu_key}))
    {
        return 0;
    }
    // the rows the list's Tab popup gives, each run with the view's key
    cli_menus_own_begin();
    return cli_menus_popup(&(CliMenusCfg){.word = "tab", .item_args = key});
}

// The side_menu's menu built as the menus' own rows from the catalog's items. On the tool `at`, these are Dock a Tool
// Window, An Icon on the Strip and Open a Pane, each run with the tool's name. Off the tools, An Icon on the Strip asks
// for a tool's name, and so brings back an icon that the strip hides
EMBED_INLINE int window_strip_menu(const GuiWindowCtx *args)
{
    static const char *const s_items[] = {"tool-dock", "strip-icon", "pane-open"};
    cli_menus_own_begin();
    if (args->at >= g_gui_tools_count)
    {
        return cli_menus_own_named(&(CliMenusCfg){.command = "strip-icon", .item_args = ""});
    }
    for (unsigned int each = 0u; each < sizeof(s_items) / sizeof(s_items[0]); each += 1u)
    {
        (void)cli_menus_own_named(&(CliMenusCfg){.command = s_items[each], .item_args = g_gui_tools[args->at].name});
    }
    return 1;
}

// The editor's menu built as the menus' own rows from the catalog's items. First Go to Definition, Peek Definition,
// Find All References, Rename Symbol, Select All Occurrences, Quick Fix and Format Document. Then a line, and Cut, Copy
// and Paste. Then a line, and Select All, Find, Replace and Go to Line/Column. Then a line, and Save and the Command
// Palette. Returns 1, or 0 where no view is on display
int window_editor_menu(const GuiWindowCtx *args)
{
    static const char *const s_items[] = {"definition",
                                          "peek-definition",
                                          "find-all-references",
                                          "rename",
                                          "all-occurrences",
                                          "quick-fix",
                                          "format",
                                          "-",
                                          "cut",
                                          "copy",
                                          "paste",
                                          "-",
                                          "select-all",
                                          "find",
                                          "replace",
                                          "line",
                                          "-",
                                          "save",
                                          "palette"};
    if (args->window_read->editor.frame == NULL)
    {
        return 0;
    }
    cli_menus_own_begin();
    for (unsigned int at = 0u; at < sizeof(s_items) / sizeof(s_items[0]); at += 1u)
    {
        if (s_items[at][0] == '-')
        {
            cli_menus_own_line();
        }
        else
        {
            (void)cli_menus_own_named(&(CliMenusCfg){.command = s_items[at], .item_args = ""});
        }
    }
    return 1;
}

// The system's gesture for a menu. The open menus close first, and the menu of what is at the pointer opens there. No
// menu opens on an open menu. The terminal's panel gives its own for every place on it. Then a tab's, the side_menu's,
// the editor's, and the displayed pane's table's for a row of it or for the pane off its rows
static void window_menu(const GuiInputHandlerCfg *args)
{
    GuiWindow *const window = args->window;
    const int x = args->input->x;
    const int y = args->input->y;
    // the menu of a right press that a view of the work took goes nowhere
    if (window->work_menu_skipped && (args->input->button == GUI_BUTTON_RIGHT))
    {
        window->work_menu_skipped = 0;
        return;
    }
    GuiWindowHit asked = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = window, .x = x, .y = y, .hit = &asked);
    if (asked.hit == CLI_HIT_MENU_ROW)
    {
        return;
    }
    EMBED_CALL(window_menus_close, GuiWindowCtx, .window = window);
    int built = 0;
    if ((asked.hit >= CLI_HIT_TERMINAL) && (asked.hit <= CLI_HIT_TERMINAL_PANEL))
    {
        cli_menus_own_open(&(CliMenusCfg){.rows = cli_terminal_tabs_menu(),
                                          .count = CLI_TERMINAL_MENU_ROWS,
                                          .place = CLI_MENU_PLACE_POINT,
                                          .x = x,
                                          .y = y});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
        return;
    }
    if ((asked.hit == CLI_HIT_TAB) || (asked.hit == CLI_HIT_TAB_CLOSE))
    {
        built = EMBED_CALL(window_tab_menu, GuiWindowCtx, .at = asked.index);
    }
    else if (asked.hit == CLI_HIT_TAB_GROUP)
    {
        built = EMBED_CALL(window_group_menu, GuiWindowCtx, .at = asked.index);
    }
    else if (asked.hit == CLI_HIT_TOOL)
    {
        built = EMBED_CALL(window_strip_menu, GuiWindowCtx, .at = asked.index);
    }
    else if ((asked.hit == CLI_HIT_NONE) &&
             EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.side_menu, .x = x, .y = y))
    {
        built = EMBED_CALL(window_strip_menu, GuiWindowCtx, .at = g_gui_tools_count);
    }
    else if ((asked.hit == CLI_HIT_EDITOR) || (asked.hit == CLI_HIT_GUTTER))
    {
        built = EMBED_CALL(window_editor_menu, GuiWindowCtx, .window_read = window);
    }
    else if (asked.hit == CLI_HIT_WORK)
    {
        built = EMBED_CALL(gui_work.menu, GuiWorkCfg,
                           .work_read = EMBED_CALL(window_work_here, GuiWindowCtx, .window_read = window),
                           .frame = &window->frame, .glyphs = &window->glyphs, .index = asked.index, .x = x, .y = y);
    }
    else if ((asked.hit == CLI_HIT_PANE_ROW) || (asked.hit == CLI_HIT_PANE_ACTION) ||
             ((asked.hit == CLI_HIT_NONE) &&
              EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.side, .x = x, .y = y)))
    {
        built = EMBED_CALL(
            gui_pane.menu, GuiPaneCfg, .table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window),
            .row = (asked.hit == CLI_HIT_PANE_ROW) ? asked.index : GUI_PANE_OFF_ROWS, .root = cli_command_line_root());
    }
    else if ((asked.hit == CLI_HIT_RIGHT_ROW) || (asked.hit == CLI_HIT_RIGHT_ACTION) ||
             ((asked.hit == CLI_HIT_NONE) &&
              (EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window) != NULL) &&
              EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.right, .x = x, .y = y)))
    {
        built = EMBED_CALL(
            gui_pane.menu, GuiPaneCfg, .table = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window),
            .row = (asked.hit == CLI_HIT_RIGHT_ROW) ? asked.index : GUI_PANE_OFF_ROWS, .root = cli_command_line_root());
    }
    else if ((asked.hit == CLI_HIT_FOOT_ROW) || (asked.hit == CLI_HIT_FOOT_ACTION) ||
             ((asked.hit == CLI_HIT_NONE) &&
              (EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window) != NULL) &&
              EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.terminal, .x = x, .y = y)))
    {
        built = EMBED_CALL(
            gui_pane.menu, GuiPaneCfg, .table = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window),
            .row = (asked.hit == CLI_HIT_FOOT_ROW) ? asked.index : GUI_PANE_OFF_ROWS, .root = cli_command_line_root());
    }
    if (built)
    {
        cli_menus_own_open(&(CliMenusCfg){
            .rows = NULL, .count = cli_menus_own_count(), .place = CLI_MENU_PLACE_POINT, .x = x, .y = y});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
    }
}

void window_text(const GuiInputHandlerCfg *args)
{
    GuiWindow *const window = args->window;
    cli_notices_input();
    // while the name's pane is no view takes the text. The text of the key that ended a chord goes nowhere
    if (window->wordmark.exists || window->chord_ended)
    {
        window->chord_ended = 0;
        return;
    }
    // The quick open and the rename box take all text while one is open. The box of the far tree and the box of a
    // command's words do too
    if (EMBED_CALL(gui_quick.text, GuiQuickCfg, .text = args->input->text, .length = args->input->size,
                   .now_ms = cli_clock_milliseconds()) ||
        EMBED_CALL(gui_rename.text, GuiRenameCfg, .rename = &window->rename, .text = args->input->text,
                   .length = args->input->size) ||
        EMBED_CALL(gui_rename.text, GuiRenameCfg, .rename = &window->remote, .text = args->input->text,
                   .length = args->input->size) ||
        EMBED_CALL(gui_rename.text, GuiRenameCfg, .rename = &window->words, .text = args->input->text,
                   .length = args->input->size))
    {
        window->pending = 1;
        return;
    }
    if (cli_terminal_tabs_text(&(CliTerminalTabsCfg){.bytes = args->input->text, .length = args->input->size}))
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
        return;
    }
    // The view over the editor takes the text while it is there. A view that moved the cursor of the tab's view, or
    // changed its text, has the view taken anew
    const int answer = EMBED_CALL(
        gui_work.text, GuiWorkCfg, .work = EMBED_CALL(window_work_here, GuiWindowCtx, .window_read = window),
        .frame = &window->frame, .glyphs = &window->glyphs, .text = args->input->text, .length = args->input->size);
    if ((answer == (int)GUI_WORK_CURSOR) || (answer == (int)GUI_WORK_EDITED))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = answer == (int)GUI_WORK_EDITED);
    }
    if (answer != 0)
    {
        window->pending = 1;
        return;
    }
    // the displayed pane's field, the side's, the foot's, the right's or the Definitions pane's, takes the text while
    // it has the keys
    if (EMBED_CALL(gui_pane.text, GuiPaneCfg,
                   .table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_pane, GuiWindowCtx, .window = window), .text = args->input->text,
                   .length = args->input->size, .root = cli_command_line_root()) ||
        EMBED_CALL(gui_pane.text, GuiPaneCfg,
                   .table = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_foot_pane, GuiWindowCtx, .window = window), .text = args->input->text,
                   .length = args->input->size, .root = cli_command_line_root()) ||
        EMBED_CALL(gui_pane.text, GuiPaneCfg,
                   .table = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_right_pane, GuiWindowCtx, .window = window), .text = args->input->text,
                   .length = args->input->size, .root = cli_command_line_root()) ||
        EMBED_CALL(gui_pane.text, GuiPaneCfg,
                   .table = EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = window),
                   .pane = &window->definitions_pane, .text = args->input->text, .length = args->input->size,
                   .root = cli_command_line_root()))
    {
        window->pending = 1;
        return;
    }
    // the input of the fonts that is on takes the text that goes to the view
    if (EMBED_CALL(window_input_typed, GuiWindowCtx, .window = window, .name = args->input->text,
                   .row = args->input->size))
    {
        return;
    }
    const CliViewInput typed = {.type = CLI_VIEW_TEXT, .text = args->input->text, .length = args->input->size};
    EMBED_CALL(window_macro_recorded, GuiWindowCtx, .window = window, .key = "text", .name = args->input->text,
               .row = args->input->size);
    EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 1);
    cli_servers_panels_text(&(CliServersPanelsCfg){.text = args->input->text, .length = args->input->size});
    EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &typed, .edited = 1);
    EMBED_CALL(window_panels_take, GuiWindowCtx, .window = window);
}

// The mouse's own motion while the window reads raw input, added up for the door's read. The window's parts take no
// relative motion, and a game's surface reads it
static void window_relative(const GuiInputHandlerCfg *args)
{
    args->window->relative_x += args->input->x;
    args->window->relative_y += args->input->y;
}

// what answers each table of input, in the main window and in Preferences' window
static const GuiInputHandlers s_window_handlers = {{[GUI_INPUT_RELATIVE] = window_relative,
                                                    [GUI_INPUT_MOVED] = window_move,
                                                    [GUI_INPUT_DOWN] = window_press,
                                                    [GUI_INPUT_UP] = window_release,
                                                    [GUI_INPUT_LEFT] = window_leave,
                                                    [GUI_INPUT_WHEEL] = window_wheel,
                                                    [GUI_INPUT_KEY] = window_key,
                                                    [GUI_INPUT_TEXT] = window_text,
                                                    [GUI_INPUT_MENU] = window_menu,
                                                    [GUI_INPUT_BLUR] = window_blur,
                                                    [GUI_INPUT_FOCUS] = window_focus}};
static const GuiInputHandlers s_preferences_handlers = {{[GUI_INPUT_MOVED] = window_preferences_move,
                                                         [GUI_INPUT_DOWN] = window_preferences_press,
                                                         [GUI_INPUT_UP] = window_preferences_release,
                                                         [GUI_INPUT_LEFT] = window_preferences_leave,
                                                         [GUI_INPUT_WHEEL] = window_preferences_wheel,
                                                         [GUI_INPUT_KEY] = window_preferences_key,
                                                         [GUI_INPUT_TEXT] = window_preferences_text,
                                                         [GUI_INPUT_FOCUS] = window_preferences_focus}};

static void window_input_called(const GuiWindowInputTypeCfg *args)
{
    GuiWindow *window = args->window;
    const GuiInput *input = args->input;
    window->input_ms = cli_clock_milliseconds();
    // A press gives the focus to the game of the preview where it lands on the preview, and takes it back elsewhere.
    // While the game has the focus, it takes each key, each run of text and each input of a pad, and the editor none
    if (input->type == GUI_INPUT_DOWN)
    {
        const int on_preview = EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.preview,
                                          .x = input->x, .y = input->y);
        const int was = EMBED_CALL(cli_preview_game.focused, CliPreviewGameCfg, .focused = 0);
        EMBED_CALL(cli_preview_game.focus, CliPreviewGameCfg, .focused = on_preview);
        if (was != EMBED_CALL(cli_preview_game.focused, CliPreviewGameCfg, .focused = 0))
        {
            EMBED_CALL(window_damage_add, GuiWindowCtx, .window = window, .caret = window->frame.preview);
        }
    }
    if (EMBED_CALL(cli_preview_game.input, CliPreviewGameCfg, .input = input))
    {
        return;
    }
    EMBED_CALL(gui_input_event.handle, GuiInputEventCfg, .handlers = &s_window_handlers, .window = window,
               .input = input);
    // The pointer the input names follows each input with a place, in the shape the window is in after the input. A
    // leave takes it off the window, but the window's own pointer stays while a test drives it
    const int placed = (input->type == GUI_INPUT_MOVED) || (input->type == GUI_INPUT_DOWN) ||
                       (input->type == GUI_INPUT_UP) || (input->type == GUI_INPUT_WHEEL);
    if (input->hand != 0u)
    {
        if (placed || (input->type == GUI_INPUT_LEFT))
        {
            EMBED_CALL(window_hand_track, GuiWindowCtx, .window = window, .hand = input->hand, .x = input->x,
                       .y = input->y, .on = placed);
        }
    }
    else if (placed)
    {
        EMBED_CALL(window_pointer_track, GuiWindowCtx, .window = window, .x = input->x, .y = input->y, .on = 1);
    }
    else if ((input->type == GUI_INPUT_LEFT) && !window->pointer_own)
    {
        EMBED_CALL(window_pointer_track, GuiWindowCtx, .window = window, .on = 0);
    }
}

void gui_window_input(const GuiWindowInputTypeCfg *args)
{
    window_frames_taken();
    window_input_called(args);
    window_frames_given();
}

static void window_preferences_input_called(const GuiWindowInputTypeCfg *args)
{
    GuiWindow *window = args->window;
    const GuiInput *input = args->input;
    EMBED_CALL(gui_input_event.handle, GuiInputEventCfg, .handlers = &s_preferences_handlers, .window = window,
               .input = input);
    // the pointer is on a surface of its own: its move draws nothing on Preferences' frame
    (void)EMBED_CALL(
        gui_window_pointer_table.surface, GuiWindowPointerCfg, .pointer = &window->preferences_pointer, .input = input,
        .hit = EMBED_CALL(cli_window_input.preferences_hit, GuiWindowInputCfg, .window_read = window, .input = input));
}

void gui_window_preferences_input(const GuiWindowInputTypeCfg *args)
{
    window_frames_taken();
    window_preferences_input_called(args);
    window_frames_given();
}
