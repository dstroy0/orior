// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_frame.c: the calls of window_frame.h, with the steps that only they take
#include "window_frame.h"
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/base/pool/pool.h"
#include "../../../includes/develop/debug/debug_pane.h"
#include "../../../includes/develop/editor/document.h"
#include "../../../includes/develop/runner/job_runs.h"
#include "../../../includes/formats/png/png.h"
#include "../../../includes/graphics/font/font_input.h"
#include "../../../includes/network/comms/comms.h"
#include "../../../includes/program/command_line/command_line.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../includes/program/command_line/reader_menus.h"
#include "../../../includes/program/command_line/saved_setting.h"
#include "../../../includes/program/install/install.h"
#include "../../../includes/program/machine/reach.h"
#include "../../../includes/program/machine/report.h"
#include "../../../includes/program/machine/settings.h"
#include "../../../includes/program/machine/state.h"
#include "../../../includes/program/plugins/plugins.h"
#include "../../../includes/text/json_tree/json_tree.h"
#include "../../../includes/text/messages/messages.h"
#include "../../../includes/text/reply.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/backdrop.h"
#include "../../../includes/window/controls.h"
#include "../../../includes/window/faces.h"
#include "../../../includes/window/lights.h"
#include "../../../includes/window/pages.h"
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
#include "gui_chrome.h"
#include "gui_memory.h"
#include "gutter.h"
#include "mergeview.h"
#include "notebook.h"
#include "plugin_panels.h"
#include "preview.h"
#include "printform.h"
#include "quick.h"
#include "reader_bar.h"
#include "reference_peek.h"
#include "reviewview.h"
#include "run.h"
#include "runs.h"
#include "search.h"
#include "structure.h"
#include "theme_image.h"
#include "window.h"
#include "window_bars.h"
#include "window_internal.h"
#include "window_menus.h"
#include "window_panes.h"
#include "window_pointer.h"
#include "window_settings.h"
#include "window_texts.h"

// the rows the editor shows, and the columns
unsigned int window_rows(const GuiWindowCtx *args)
{
    const int line_height = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_CODE_LINE,
                                       .scale = args->window_read->frame.scale);
    const int rows = (line_height > 0) ? args->window_read->frame.editor.height / line_height : 0;
    // the count takes in rows only where there is capacity for them
    return (rows > 0) ? (unsigned int)rows : 0u;
}

// The deadline at which the caret's ink next changes. While the input rest runs, it is the end of the blink's first
// half. After the rest, it is the end of the half of the blink the caret is in. It is 0 while the editor lacks the
// keys, or while no cursor is. It is also 0 while the system asks for less motion, or another window has the keys.
unsigned long long window_caret_deadline_ms(const GuiWindowCtx *args)
{
    const unsigned long long now_ms = clock_milliseconds();
    const unsigned long long begun_ms = args->window_read->caret_blink_start_ms;
    const unsigned long long half_ms = GUI_CARET_BLINK_PERIOD_MS / 2ULL;
    if (!args->window_read->editing || (EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame == NULL) ||
        gui_chrome_record.state()->motion_still || args->window_read->blurred)
    {
        return 0ULL;
    }
    if (now_ms < begun_ms)
    {
        return begun_ms + half_ms;
    }
    return now_ms + half_ms - ((now_ms - begun_ms) % half_ms);
}

// whether a panel or a menu lies over `caret`, which stops the caret from a draw over them
int window_caret_cover(const GuiWindowCtx *args)
{
    if (EMBED_CALL(gui_hover.meets, GuiHoverCfg, .rect = args->caret))
    {
        return 1;
    }
    if (EMBED_CALL(gui_suggest.meets, GuiSuggestCfg, .rect = args->caret))
    {
        return 1;
    }
    if (EMBED_CALL(gui_signature.meets, GuiSignatureCfg, .rect = args->caret))
    {
        return 1;
    }
    const unsigned int levels = menus_levels();
    for (unsigned int level = 0u; (level < levels) && (level < MENUBAR_MENU_LEVELS); level += 1u)
    {
        if (!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg,
                        .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                           .one = gui_chrome_menubar.state()->menu_rect[level], .other = args->caret)))
        {
            return 1;
        }
    }
    return 0;
}

// The file as a grid of lines by cells, and the editor's view a window on it. Along one of its scrollbars, down or
// `on` across: the grid's whole, the part the view shows and the first line or cell column in view. The grid's width
// is the widest line the view showed, and no less than the cells in view after the first
void window_editor_bar_numbers(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const ViewFrame *const frame = EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame;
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

// what the status bar shows, from the view displayed, the editor's frame as last taken, the notices and the window's
// own
WindowStatus window_status_read(const GuiWindowCtx *args)
{
    const ViewFrame *const displayed = EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame;
    const int at = editor_view_displayed();
    // the view displayed is among the views: its path copied into the window thread's own buffer, which the status
    // reads
    static char s_status_path[PATH_MAX_LEN];
    char key[NAME_MAX_LEN];
    const int named = (at >= 0) && view_path_at(&(ViewAtCfg){.at = (unsigned int)at, .path_out = s_status_path}) &&
                      editor_view_key(&(ViewAtCfg){.at = (unsigned int)at, .key_out = key});
    // the notice on show: its first line copied into the window thread's own buffer, which the status reads
    static char s_status_notice[PATH_MAX_LEN];
    const int noticed = notice_displayed(&(NoticesCfg){.text_out = s_status_notice});
    const Position none = {0ULL, 0ULL};
    const Position cursor = (displayed != NULL) ? displayed->cursor : none;
    const Position anchor = (displayed != NULL) ? displayed->anchor : none;
    // the layout that the CLI holds, copied into the record that the bar draws from
    static WindowStatusLayout s_status_layout;
    const CliStatusLayout *const layout = cli_view_layout_status();
    _Static_assert(sizeof(s_status_layout.order) == sizeof(layout->order), "the bar has the items of the CLI's layout");
    memor.cpy(&(MemoriaCfg){.dst = s_status_layout.order, .src = layout->order, .bytes = sizeof(layout->order)});
    s_status_layout.hidden = layout->hidden;
    return (WindowStatus){named ? s_status_path : "",
                          displayed != NULL,
                          cursor.line,
                          cursor.col,
                          anchor.line,
                          anchor.col,
                          named && EMBED_CALL(editor_document.crlf, DocumentCfg, .key = key),
                          (displayed != NULL) ? displayed->indent_tabs : -1,
                          (displayed != NULL) ? displayed->indent_size : 4u,
                          gui_memory.bytes(),
                          noticed ? s_status_notice : "",
                          command_line_notice_failed(),
                          notices_focused(),
                          notices_waiting(),
                          &s_status_layout,
                          args->window_read->plugin_badge,
                          gui_status_items,
                          gui_status_items_count,
                          NULL,
                          gui_crumbs_status};
}

void window_theme_image_draw(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const CliTheme *const theme = cli_theme_commands_displayed();
    if ((theme == NULL) ||
        !cellul.eq(&(CatenaFinitaCfg){
            .src = theme->image, .other = EMBED_CALL(gui_theme_image.path, ThemeImageCfg), .cap = CLI_THEME_IMAGE}))
    {
        return;
    }
    const Rect places[2] = {window->frame.editor, window->frame.split};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        EMBED_CALL(window_backdrop.draw, BackdropCfg, .raster = window->raster,
                   .image = EMBED_CALL(gui_theme_image.raster, ThemeImageCfg), .place = places[at],
                   .percent = theme->image_share);
    }
}

// the lines the editor shows, with the fraction of the last
float window_on_screen(const GuiWindowCtx *args)
{
    const int line_height = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_CODE_LINE,
                                       .scale = args->window_read->frame.scale);
    return (line_height > 0) ? (float)args->window_read->frame.editor.height / (float)line_height : 0.0f;
}

// The tabs are in one side_menu, and the tabs row is a window on it. Along the row's scrollbar: the side_menu's
// width, the row's width and the pixels of the side_menu left of the row. The column down the side counts the same
// along its height
void window_tabs_bar_numbers(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const int whole = EMBED_CALL(gui_tabs_glyphs.whole, GuiTabsGlyphsCfg, .frame = &window->frame);
    const int width = window->frame.tabs_down ? window->frame.tabs.height : window->frame.tabs.width;
    // each count is 0 or more, and the change to unsigned retains its value
    *args->total_out = (whole > 0) ? (unsigned long long)whole : 0ULL;
    *args->displayed_out = (width > 0) ? (unsigned long long)width : 0ULL;
    *args->first_out = (window->frame.tabs_left > 0) ? (unsigned long long)window->frame.tabs_left : 0ULL;
}

// the editor's scrollbar down `on` 0 or across `on` 1 arranged where the frame puts it: the one across runs under
// the text alone, from the gutter's right edge
void window_editor_bar_layout(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    if (!args->on)
    {
        // The controls' box comes down over the editor's top right corner. The bar down the editor's side starts under
        // the box where the box is over it, and the box is never under the bar's thumb
        Rect down = window->frame.editor_bar;
        const Rect box = window->frame.controls_pane;
        const int box_foot = box.y + box.height;
        if ((box.width > 0) && (box.height > 0) && (box.x < down.x + down.width) && (box.x + box.width > down.x) &&
            (box_foot > down.y) && (box_foot < down.y + down.height))
        {
            down.height -= box_foot - down.y;
            down.y = box_foot;
        }
        EMBED_CALL(window_bars.layout, WindowBarsCfg, .bar = WINDOW_BARS_DOWN, .rect = down, .across = 0,
                   .scale = window->frame.scale);
        return;
    }
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
    const float cell = EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .size = size);
    const int gutter = EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg, .cell = cell,
                                  .scale = window->frame.scale);
    const Rect bar = window->frame.editor_bar_across;
    const int from = (gutter < bar.width) ? gutter : bar.width;
    EMBED_CALL(window_bars.layout, WindowBarsCfg, .bar = WINDOW_BARS_ACROSS,
               .rect = (Rect){bar.x + from, bar.y, bar.width - from, bar.height}, .across = 1,
               .scale = window->frame.scale);
}

// The tabs row's scrollbar hangs below the row, over the editor's top, a scrollbar's thickness tall, as the page hangs
// it. The editor does not move for it. The column's scrollbar goes down the column's right edge, over its tabs
void window_tabs_bar_layout(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const int bar =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = SCROLLBAR_WIDTH, .scale = window->frame.scale);
    const Rect row = window->frame.tabs_row;
    const Rect tabs = window->frame.tabs;
    EMBED_CALL(window_bars.layout, WindowBarsCfg, .bar = WINDOW_BARS_TABS,
               .rect = window->frame.tabs_down ? (Rect){tabs.x + tabs.width - bar, tabs.y, bar, tabs.height}
                                               : (Rect){tabs.x, row.y + row.height, tabs.width, bar},
               .across = !window->frame.tabs_down, .scale = window->frame.scale);
}
