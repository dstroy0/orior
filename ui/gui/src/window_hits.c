// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_hits.c: the calls of window_hits.h, with the steps that only they take
#include "window_hits.h"
#include "../../../includes/arith/arith.h"
#include "../../../includes/callback_cfg/callback_cfg.h"
#include "../../../includes/command_line/command_line.h"
#include "../../../includes/command_line/command_line_base.h"
#include "../../../includes/command_line/command_line_base_calls.h"
#include "../../../includes/command_line/reader_menus.h"
#include "../../../includes/comms/comms.h"
#include "../../../includes/debug/debug_pane.h"
#include "../../../includes/editor/document.h"
#include "../../../includes/font/font_input.h"
#include "../../../includes/formats/png/png.h"
#include "../../../includes/install/install.h"
#include "../../../includes/json_tree/json_tree.h"
#include "../../../includes/machine/reach.h"
#include "../../../includes/machine/report.h"
#include "../../../includes/machine/settings.h"
#include "../../../includes/machine/state.h"
#include "../../../includes/messages/messages.h"
#include "../../../includes/plugins/plugins.h"
#include "../../../includes/pool/pool.h"
#include "../../../includes/runner/job_runs.h"
#include "../../../includes/text/reply.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/backdrop.h"
#include "../../../includes/window/chrome.h"
#include "../../../includes/window/controls.h"
#include "../../../includes/window/faces.h"
#include "../../../includes/window/lights.h"
#include "../../../includes/window/menubar.h"
#include "../../../includes/window/pages.h"
#include "../../../includes/window/reader_bar.h"
#include "../../../includes/window/statusbar.h"
#include "../../../includes/window/top_menu.h"
#include "../../../includes/window/window_ground.h"
#include "../../cli/src/builds/builds.h"
#include "../../cli/src/builds/maven.h"
#include "../../cli/src/builds/maven_internal.h"
#include "../../cli/src/code/crumbs.h"
#include "../../cli/src/code/diff_view.h"
#include "../../cli/src/code/forge_comments.h"
#include "../../cli/src/code/git.h"
#include "../../cli/src/code/line_history.h"
#include "../../cli/src/code/merge_view.h"
#include "../../cli/src/code/references.h"
#include "../../cli/src/code/review.h"
#include "../../cli/src/code/review_comments.h"
#include "../../cli/src/command_line/command_job.h"
#include "../../cli/src/command_line/pane_commands.h"
#include "../../cli/src/command_line/view_commands.h"
#include "../../cli/src/command_line/view_opens.h"
#include "../../cli/src/command_line/view_settings.h"
#include "../../cli/src/command_line/view_switches.h"
#include "../../cli/src/comms/link.h"
#include "../../cli/src/comms/macro.h"
#include "../../cli/src/comms/sessions.h"
#include "../../cli/src/databases/db_grid.h"
#include "../../cli/src/databases/db_pane.h"
#include "../../cli/src/debug/breakpoints.h"
#include "../../cli/src/debug/profile_pane.h"
#include "../../cli/src/deploy/containers_pane.h"
#include "../../cli/src/editor/bookmarks.h"
#include "../../cli/src/editor/code_page.h"
#include "../../cli/src/editor/definitions.h"
#include "../../cli/src/editor/document_changes.h"
#include "../../cli/src/editor/files.h"
#include "../../cli/src/editor/history.h"
#include "../../cli/src/editor/marks.h"
#include "../../cli/src/editor/view_edits.h"
#include "../../cli/src/editor/view_tidy.h"
#include "../../cli/src/machine/overseer.h"
#include "../../cli/src/machine/settings_sync.h"
#include "../../cli/src/machine/trust.h"
#include "../../cli/src/notebooks/notebook_cells.h"
#include "../../cli/src/notebooks/notebook_edit.h"
#include "../../cli/src/notebooks/notebook_kernel.h"
#include "../../cli/src/plugins/templates.h"
#include "../../cli/src/preview/latex_export.h"
#include "../../cli/src/preview/preview.h"
#include "../../cli/src/remote/remote_views.h"
#include "../../cli/src/runs/qry.h"
#include "../../cli/src/scripts/scripts.h"
#include "../../cli/src/tests/testing.h"
#include "../../cli/src/toolchains/format.h"
#include "change_peek.h"
#include "changes.h"
#include "comms.h"
#include "crumbs.h"
#include "dbgrid.h"
#include "definitions.h"
#include "diffview.h"
#include "explorer.h"
#include "git.h"
#include "gutter.h"
#include "hover.h"
#include "mergeview.h"
#include "notebook.h"
#include "plugin_panels.h"
#include "preview.h"
#include "printform.h"
#include "quick.h"
#include "reference_peek.h"
#include "reviewview.h"
#include "run.h"
#include "runs.h"
#include "search.h"
#include "signature.h"
#include "structure.h"
#include "suggest.h"
#include "terminal.h"
#include "window.h"
#include "window_frame.h"
#include "window_internal.h"
#include "window_menus.h"
#include "window_panes.h"
#include "window_pointer.h"
#include "window_texts.h"

// What the pixel at x, y is on, written into `hit`: its hit, and its place among the rows. In the editor, it is its row
// and cell
void window_hit_read(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    GuiWindowHit *const input = args->hit;
    const int x = args->x;
    const int y = args->y;
    input->hit = WINDOW_HIT_NONE;
    input->x = x;
    input->y = y;
    if (EMBED_CALL(gui_suggest.row_at, GuiSuggestCfg, .x = x, .y = y, .at = &input->index))
    {
        input->hit = WINDOW_HIT_SUGGEST_ROW;
        return;
    }
    if (EMBED_CALL(gui_suggest.holds, GuiSuggestCfg, .x = x, .y = y))
    {
        input->hit = WINDOW_HIT_SUGGEST_LIST;
        return;
    }
    if (EMBED_CALL(gui_hover.holds, GuiHoverCfg, .x = x, .y = y))
    {
        input->hit = WINDOW_HIT_HOVER_BOX;
        return;
    }
    if (EMBED_CALL(gui_signature.holds, GuiSignatureCfg, .x = x, .y = y))
    {
        input->hit = WINDOW_HIT_SIGNATURE_BOX;
        return;
    }
    if (EMBED_CALL(gui_change_peek.hit, GuiChangePeekCfg, .x = x, .y = y, .action_out = &input->index))
    {
        input->hit = WINDOW_HIT_CHANGE_PEEK;
        return;
    }
    if (EMBED_CALL(gui_reference_peek.hit, GuiReferencePeekCfg, .x = x, .y = y, .action_out = &input->level,
                   .row_out = &input->index))
    {
        input->hit = WINDOW_HIT_REFERENCE_PEEK;
        return;
    }
    input->hit =
        EMBED_CALL(window_menubar_x.hit, WindowMenubarXCfg, .menubar_read = &window->menubar,
                   .scale = window->frame.scale, .x = x, .y = y, .level = &input->level, .index = &input->index);
    if (input->hit != WINDOW_HIT_NONE)
    {
        return;
    }
    // a tool of the bar's, before the controls
    input->index = EMBED_CALL(window_top_menu.tools_hit, TopMenuCfg, .frame = &window->frame, .x = x, .y = y);
    if (input->index < window->frame.top_menu_tools_count)
    {
        input->hit = WINDOW_HIT_BAR_TOOL;
        return;
    }
    // a button of the reader's toolbar, in its row under the titles
    input->index = EMBED_CALL(window_reader_bar.hit, WindowReaderBarCfg, .frame = &window->frame, .x = x, .y = y);
    if (input->index < EMBED_CALL(reader_menus.toolbar_count, ReaderMenusCfg, .at = 0u))
    {
        input->hit = WINDOW_HIT_READER_TOOL;
        return;
    }
    input->index = 0u;
    if (EMBED_CALL(wordmark_frame.holds, WordmarkFrameCfg,
                   .wordmark_read = EMBED_CALL(window_chrome_wordmark_table.read, WindowChromeCfg),
                   .frame = &window->frame, .x = x, .y = y, .now_ms = clock_milliseconds()))
    {
        input->hit = WINDOW_HIT_WORDMARK;
        return;
    }
    // the rest of the name's pane takes a press to no view
    if (EMBED_CALL(window_chrome_wordmark_table.read, WindowChromeCfg)->exists &&
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.work, .x = x, .y = y))
    {
        return;
    }
    if (EMBED_CALL(side_menu_frame.hit, SideMenuFrameCfg, .side_menu_read = &window->chrome.side_menu,
                   .frame = &window->frame, .x = x, .y = y, .at_pointer = &input->index))
    {
        input->hit = WINDOW_HIT_TOOL;
        return;
    }
    // the status bar takes every press on it, those on none of its pressable items to nothing
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.status, .x = x, .y = y))
    {
        const WindowStatus status = EMBED_CALL(window_status_read, GuiWindowCtx, .window_read = window);
        input->hit = EMBED_CALL(window_statusbar_x.hit, WindowStatusbarXCfg, .status = &status, .frame = &window->frame,
                                .x = x, .y = y);
        // a crumb as the bar positioned it, off the bar's own items
        if ((input->hit == WINDOW_HIT_NONE) &&
            EMBED_CALL(gui_crumbs.hit, GuiCrumbsCfg, .x = x, .y = y, .index_out = &input->index))
        {
            input->hit = WINDOW_HIT_STATUS_CRUMB;
        }
        return;
    }
    // The panel at the foot takes every press on it. It goes to the footer tool's pane head's action or row where one
    // is in it, else to the terminal's parts. A press on none of them does nothing
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.terminal, .x = x, .y = y))
    {
        const GuiPaneTable *const foot = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window);
        if (foot == NULL)
        {
            input->hit = EMBED_CALL(gui_terminal.hit, GuiTerminalCfg, .terminal_read = &window->terminal,
                                    .frame = &window->frame, .x = x, .y = y, .index = &input->index, .row = &input->row,
                                    .column = &input->column);
            return;
        }
        const unsigned int pane_number = EMBED_CALL(window_foot_pane_number, GuiWindowCtx, .window_read = window);
        input->index = EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = foot, .pane_number = pane_number,
                                  .frame = &window->frame, .x = x, .y = y);
        if (input->index != 0u)
        {
            input->hit = WINDOW_HIT_FOOT_ACTION;
        }
        else if (EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = foot, .pane_number = pane_number,
                            .frame = &window->frame, .x = x, .y = y, .row_pointer = &input->index))
        {
            input->hit = WINDOW_HIT_FOOT_ROW;
        }
        return;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.side, .x = x, .y = y))
    {
        // the pane's head's action where the pixel is on one, else its row
        const GuiPaneTable *const table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window);
        if (table == NULL)
        {
            return;
        }
        const unsigned int pane_number = EMBED_CALL(window_pane_number, GuiWindowCtx, .window_read = window);
        input->index = EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_number = pane_number,
                                  .frame = &window->frame, .x = x, .y = y);
        if (input->index != 0u)
        {
            input->hit = WINDOW_HIT_PANE_ACTION;
        }
        else if (EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = table, .pane_number = pane_number,
                            .frame = &window->frame, .x = x, .y = y, .row_pointer = &input->index))
        {
            input->hit = WINDOW_HIT_PANE_ROW;
        }
        return;
    }
    // the Definitions pane's column takes every press on it. A press on its head is the head's action, and a press on
    // a row is the row's
    const GuiPaneTable *const definitions = EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = window);
    if ((definitions != NULL) &&
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.definitions, .x = x, .y = y))
    {
        input->index = EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = definitions,
                                  .pane_number = GUI_PANE_DEFINITIONS, .frame = &window->frame, .x = x, .y = y);
        if (input->index != 0u)
        {
            input->hit = WINDOW_HIT_DEFINITIONS_ACTION;
        }
        else if (EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = definitions, .pane_number = GUI_PANE_DEFINITIONS,
                            .frame = &window->frame, .x = x, .y = y, .row_pointer = &input->index))
        {
            input->hit = WINDOW_HIT_DEFINITIONS_ROW;
        }
        return;
    }
    // the side at the right takes every press on it while a tool's pane is in it. A press on its head is the head's
    // action, and a press on a row is the row's
    const GuiPaneTable *const right = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window);
    if ((right != NULL) &&
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.right, .x = x, .y = y))
    {
        const unsigned int pane_number = EMBED_CALL(window_right_pane_number, GuiWindowCtx, .window_read = window);
        input->index = EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = right, .pane_number = pane_number,
                                  .frame = &window->frame, .x = x, .y = y);
        if (input->index != 0u)
        {
            input->hit = WINDOW_HIT_RIGHT_ACTION;
        }
        else if (EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = right, .pane_number = pane_number,
                            .frame = &window->frame, .x = x, .y = y, .row_pointer = &input->index))
        {
            input->hit = WINDOW_HIT_RIGHT_ROW;
        }
        return;
    }
    int closing = 0;
    int grouped = 0;
    if (EMBED_CALL(gui_tabs_glyphs_frame_count.hit, GuiTabsGlyphsFrameCountCfg, .frame = &window->frame, .x = x, .y = y,
                   .at_pointer = &input->index, .closing = &closing, .grouped = &grouped))
    {
        input->hit = grouped ? WINDOW_HIT_TAB_GROUP : (closing ? WINDOW_HIT_TAB_CLOSE : WINDOW_HIT_TAB);
        return;
    }
    // the view over the editor takes every pixel of the editor and the map while it is there
    const unsigned int work = EMBED_CALL(window_work.hit, WorkCfg,
                                         .work_read = EMBED_CALL(window_work_read, GuiWindowCtx, .window_read = window),
                                         .frame = &window->frame, .x = x, .y = y);
    if (work != WORK_OUTSIDE)
    {
        input->hit = WINDOW_HIT_WORK;
        input->index = work;
        return;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.preview, .x = x, .y = y))
    {
        input->hit = WINDOW_HIT_PREVIEW;
        return;
    }
    if (window->editor.frame == NULL)
    {
        return;
    }
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
    const float cell = EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .size = size);
    // the sticky rows are over the editor's top, and a press on them is theirs before the rows under them
    if (EMBED_CALL(gui_editor_position_cell_scale.sticky_at, GuiEditorPositionCellScaleCfg,
                   .editor_read = &window->editor, .place = window->frame.editor, .cell = cell,
                   .scale = window->frame.scale, .x = x, .y = y, .row = &input->row))
    {
        input->hit = WINDOW_HIT_STICKY;
    }
    else if (EMBED_CALL(gui_editor_position_cell_scale.cell_at, GuiEditorPositionCellScaleCfg,
                        .editor_read = &window->editor, .place = window->frame.editor, .cell = cell,
                        .scale = window->frame.scale, .x = x, .y = y, .row = &input->row, .column = &input->column))
    {
        input->hit = WINDOW_HIT_EDITOR;
    }
    else if (EMBED_CALL(gui_editor_position_cell_scale.row_at, GuiEditorPositionCellScaleCfg,
                        .editor_read = &window->editor, .place = window->frame.editor, .cell = cell,
                        .scale = window->frame.scale, .x = x, .y = y, .row = &input->row))
    {
        input->hit = WINDOW_HIT_GUTTER;
    }
}

// The pointer's shape on the main window at x, y. The compass while the autoscroll runs, and the shape of the
// border, a corner or a control where the pixel is on one. Then a drag's own shape. The arrow left and right shows
// while a drag moves a table's column line, and the beam while a drag moves the editor's choice.
//
// Else it is the text beam where a press puts the caret. The arrow up and down stands on the terminal's top edge, and
// the arrow left and right on the preview's left edge. It is the hand on a part a press acts on, and elsewhere the
// arrow, with the hourglass while the busy circle shows
unsigned int window_pointer_shape(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    if (window->autoscroll)
    {
        return EMBED_CALL(window_autoscroll_compass, GuiWindowCtx, .window_read = window, .x = args->x, .y = args->y);
    }
    const Input at = {.type = INPUT_MOVED, .x = args->x, .y = args->y};
    const unsigned int border =
        EMBED_CALL(window_chrome.pointer_shape, WindowChromeCfg,
                   .hit = EMBED_CALL(cli_window_input.hit, GuiWindowInputCfg, .window_read = window, .input = &at));
    if (border != POINTER_SHAPES)
    {
        return border;
    }
    if (window->column_drag != 0u)
    {
        return POINTER_RESIZE_EW;
    }
    if (window->dragging)
    {
        return POINTER_TEXT;
    }
    if (window->terminal_gripped ||
        EMBED_CALL(window_terminal_grip, GuiWindowCtx, .window_read = window, .x = args->x, .y = args->y))
    {
        return POINTER_RESIZE_NS;
    }
    if (window->preview_gripped ||
        EMBED_CALL(window_preview_grip, GuiWindowCtx, .window_read = window, .x = args->x, .y = args->y))
    {
        return POINTER_RESIZE_EW;
    }
    GuiWindowHit hit = {WINDOW_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = window, .x = args->x, .y = args->y, .hit = &hit);
    // each hit's shape, the arrow for a hit not named
    static const unsigned char s_hit_shapes[WINDOW_HIT_REFERENCE_PEEK + 1u] = {
        [WINDOW_HIT_EDITOR] = POINTER_TEXT,
        [WINDOW_HIT_TERMINAL] = POINTER_TEXT,
        [WINDOW_HIT_QUICK_BOX] = POINTER_TEXT,
        [WINDOW_HIT_TERMINAL_PANEL] = POINTER_RESIZE_NS,
        [WINDOW_HIT_MENU_TITLE] = POINTER_HAND,
        [WINDOW_HIT_MENU_ROW] = POINTER_HAND,
        [WINDOW_HIT_TAB] = POINTER_HAND,
        [WINDOW_HIT_TAB_CLOSE] = POINTER_HAND,
        [WINDOW_HIT_TOOL] = POINTER_HAND,
        [WINDOW_HIT_PANE_ROW] = POINTER_HAND,
        [WINDOW_HIT_PANE_ACTION] = POINTER_HAND,
        [WINDOW_HIT_SUGGEST_ROW] = POINTER_HAND,
        [WINDOW_HIT_WORDMARK] = POINTER_HAND,
        [WINDOW_HIT_TERMINAL_TAB] = POINTER_HAND,
        [WINDOW_HIT_TERMINAL_TAB_CLOSE] = POINTER_HAND,
        [WINDOW_HIT_TERMINAL_NEW] = POINTER_HAND,
        [WINDOW_HIT_TERMINAL_SPLIT] = POINTER_HAND,
        [WINDOW_HIT_STATUS_NOTICE] = POINTER_HAND,
        [WINDOW_HIT_STATUS_SILENCE] = POINTER_HAND,
        [WINDOW_HIT_STATUS_FOCUS] = POINTER_HAND,
        [WINDOW_HIT_FOOT_ROW] = POINTER_HAND,
        [WINDOW_HIT_FOOT_ACTION] = POINTER_HAND,
        [WINDOW_HIT_QUICK_ROW] = POINTER_HAND,
        [WINDOW_HIT_STATUS_CRUMB] = POINTER_HAND,
        [WINDOW_HIT_CHANGE_PEEK] = POINTER_HAND,
        [WINDOW_HIT_STICKY] = POINTER_HAND,
        [WINDOW_HIT_BAR_TOOL] = POINTER_HAND,
        [WINDOW_HIT_DEFINITIONS_ROW] = POINTER_HAND,
        [WINDOW_HIT_DEFINITIONS_ACTION] = POINTER_HAND,
        [WINDOW_HIT_RIGHT_ROW] = POINTER_HAND,
        [WINDOW_HIT_RIGHT_ACTION] = POINTER_HAND,
        [WINDOW_HIT_TAB_GROUP] = POINTER_HAND,
        [WINDOW_HIT_READER_TOOL] = POINTER_HAND,
        [WINDOW_HIT_REFERENCE_PEEK] = POINTER_HAND,
    };
    const unsigned int shape = (hit.hit <= WINDOW_HIT_REFERENCE_PEEK) ? s_hit_shapes[hit.hit] : POINTER_ARROW;
    return ((shape == POINTER_ARROW) && EMBED_CALL(window_busy.state, BusyCfg)->displayed) ? POINTER_BUSY : shape;
}
