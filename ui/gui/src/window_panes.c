// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_panes.c: the calls of window_panes.h, with the steps that only they take
#include "window_panes.h"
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
#include "../../../includes/program/machine/overseer.h"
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
#include "window.h"
#include "window_frame.h"
#include "window_internal.h"
#include "window_menus.h"
#include "window_pointer.h"
#include "window_settings.h"
#include "window_texts.h"

// The tool whose pane the side shows, EMBED_NULL where none. Then its table of pane, EMBED_NULL where it has none.
// Last, the number of its pane record, the tool's place plus 1
const Tool *window_tool(const GuiWindowCtx *args)
{
    // the tool displayed is among the tools, which are fewer than the pane records
    return (gui_chrome_record.state()->side_menu.panes->displayed >= 0)
               ? &cli_view_tools[gui_chrome_record.state()->side_menu.panes->displayed]
               : EMBED_NULL;
}

unsigned int window_pane_number(const GuiWindowCtx *args)
{
    // the tool displayed is among the tools
    return 1u + ((gui_chrome_record.state()->side_menu.panes->displayed >= 0)
                     ? (unsigned int)gui_chrome_record.state()->side_menu.panes->displayed
                     : 0u);
}

unsigned int window_right_pane_number(const GuiWindowCtx *args)
{
    // the tool is among the tools
    return 1u + ((gui_chrome_record.state()->side_menu.panes->right >= 0)
                     ? (unsigned int)gui_chrome_record.state()->side_menu.panes->right
                     : 0u);
}

// Whether the side is in the work now. It is where the side_menu's tool on display has the side pane as its window, and
// the pane is open. It is also where its width is the width it slides away at
int window_side_show(const GuiWindowCtx *args)
{
    return EMBED_CALL(window_sides.is, SidesCfg, .sides_read = &gui_chrome_record.state()->sides,
                      .side_menu_read = &gui_chrome_record.state()->side_menu, .time_ms = clock_milliseconds());
}

// whether the pane of the tool `at` shows in the main window
int window_tool_shown(const GuiWindowCtx *args)
{
    return EMBED_CALL(cli_view_panes_table.shown, CliViewPanesCfg, .at = args->at);
}

const GuiPaneTable *window_pane_table(const GuiWindowCtx *args)
{
    const Tool *const tool = window_tool(args);
    return (tool != EMBED_NULL) ? EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = tool->name) : EMBED_NULL;
}

// The footer tool whose pane is in the panel at the work's foot, EMBED_NULL where none is. Then its foot table. Last,
// the number of its pane record, the tool's place plus 1
const GuiPaneTable *window_foot_table(const GuiWindowCtx *args)
{
    const int at = gui_chrome_record.state()->side_menu.panes->foot;
    // the tool is among the tools
    const GuiPaneTable *const table =
        (at >= 0) ? EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = cli_view_tools[at].name) : EMBED_NULL;
    return ((table != EMBED_NULL) &&
            (EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &gui_chrome_record.state()->side_menu,
                        .at = (unsigned int)at) == TOOL_DOCK_BOTTOM))
               ? table
               : EMBED_NULL;
}

// The tool whose pane is in the side at the right of the work, EMBED_NULL where none is. Then its pane
const GuiPaneTable *window_right_table(const GuiWindowCtx *args)
{
    const int at = gui_chrome_record.state()->side_menu.panes->right;
    // the tool is among the tools
    const GuiPaneTable *const table =
        (at >= 0) ? EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = cli_view_tools[at].name) : EMBED_NULL;
    return ((table != EMBED_NULL) &&
            (EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &gui_chrome_record.state()->side_menu,
                        .at = (unsigned int)at) == TOOL_DOCK_RIGHT))
               ? table
               : EMBED_NULL;
}

unsigned int window_foot_pane_number(const GuiWindowCtx *args)
{
    // the tool is among the tools
    return 1u + ((gui_chrome_record.state()->side_menu.panes->foot >= 0)
                     ? (unsigned int)gui_chrome_record.state()->side_menu.panes->foot
                     : 0u);
}

// The Definitions pane's table where its column shows, EMBED_NULL where it does not
const GuiPaneTable *window_definitions_table(const GuiWindowCtx *args)
{
    return args->window_read->frame.column_displayed ? gui_definitions_pane_table() : EMBED_NULL;
}

// the table of the tool in the floated window, EMBED_NULL where no tool floats
const GuiPaneTable *window_floated_table(void)
{
    const int at = cli_view_panes()->floated;
    // the floated tool is among the tools
    return (at >= 0) ? EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = cli_view_tools[at].name) : EMBED_NULL;
}

// Whether the pane of `table_read` is in sight. It is where its tool's window is the side's and the side is open. It is
// also where its tool's pane is in the panel at the foot, or in the side at the right
int window_table_displayed(const GuiWindowCtx *args)
{
    return ((window_pane_table(args) == args->table_read) && !gui_chrome_record.state()->side_menu.panes->collapsed) ||
           (window_foot_table(args) == args->table_read) || (window_right_table(args) == args->table_read);
}
