// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_panes.c: the calls of window_panes.h, with the steps that only they take
#include "window_panes.h"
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
#include "../../../includes/window/controls.h"
#include "../../../includes/window/lights.h"
#include "../../../includes/window/pages.h"
#include "../../../includes/window/reader_bar.h"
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
#include "faces.h"
#include "git.h"
#include "gutter.h"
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
#include "structure.h"
#include "window.h"
#include "window_frame.h"
#include "window_internal.h"
#include "window_menus.h"
#include "window_pointer.h"
#include "window_settings.h"
#include "window_texts.h"

// The tool whose pane the side shows, NULL where none. Then its table of pane, NULL where it has none. Last, the
// pane's own state, one state for each tool
const Tool *window_tool(const GuiWindowCtx *args)
{
    // the tool displayed is among the tools, which are fewer than the pane states
    return (args->window_read->chrome.side_menu.panes->displayed >= 0)
               ? &cli_view_tools[args->window_read->chrome.side_menu.panes->displayed]
               : NULL;
}

const GuiPane *window_pane_read(const GuiWindowCtx *args)
{
    // the tool displayed is among the tools
    return &args->window_read->panes[(args->window_read->chrome.side_menu.panes->displayed >= 0)
                                         ? (unsigned int)args->window_read->chrome.side_menu.panes->displayed
                                         : 0u];
}

const GuiPane *window_right_pane_read(const GuiWindowCtx *args)
{
    // the tool is among the tools
    return &args->window_read->panes[(args->window_read->chrome.side_menu.panes->right >= 0)
                                         ? (unsigned int)args->window_read->chrome.side_menu.panes->right
                                         : 0u];
}

// Whether the side is in the work now. It is where the side_menu's tool on display has the side pane as its window, and
// the pane is open. It is also where its width is the width it slides away at
int window_side_show(const GuiWindowCtx *args)
{
    return EMBED_CALL(window_sides.is, SidesCfg, .sides_read = &args->window_read->chrome.sides,
                      .side_menu_read = &args->window_read->chrome.side_menu, .time_ms = clock_milliseconds());
}

// whether the pane of the tool `at` shows in the main window
int window_tool_shown(const GuiWindowCtx *args)
{
    return EMBED_CALL(cli_view_panes_table.shown, CliViewPanesCfg, .at = args->at);
}

const GuiPaneTable *window_pane_table(const GuiWindowCtx *args)
{
    const Tool *const tool = window_tool(args);
    return (tool != NULL) ? EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = tool->name) : NULL;
}

// The footer tool whose pane is in the panel at the work's foot, NULL where none is. Then its foot table. Last, the
// pane's own state, one state for each tool
const GuiPaneTable *window_foot_table(const GuiWindowCtx *args)
{
    const int at = args->window_read->chrome.side_menu.panes->foot;
    // the tool is among the tools
    const GuiPaneTable *const table =
        (at >= 0) ? EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = cli_view_tools[at].name) : NULL;
    return ((table != NULL) &&
            (EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &args->window_read->chrome.side_menu,
                        .at = (unsigned int)at) == TOOL_DOCK_BOTTOM))
               ? table
               : NULL;
}

// The tool whose pane is in the side at the right of the work, NULL where none is. Then its pane
const GuiPaneTable *window_right_table(const GuiWindowCtx *args)
{
    const int at = args->window_read->chrome.side_menu.panes->right;
    // the tool is among the tools
    const GuiPaneTable *const table =
        (at >= 0) ? EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = cli_view_tools[at].name) : NULL;
    return ((table != NULL) &&
            (EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &args->window_read->chrome.side_menu,
                        .at = (unsigned int)at) == TOOL_DOCK_RIGHT))
               ? table
               : NULL;
}

const GuiPane *window_foot_pane_read(const GuiWindowCtx *args)
{
    // the tool is among the tools
    return &args->window_read->panes[(args->window_read->chrome.side_menu.panes->foot >= 0)
                                         ? (unsigned int)args->window_read->chrome.side_menu.panes->foot
                                         : 0u];
}

// The Definitions pane's table where its column shows, NULL where it does not
const GuiPaneTable *window_definitions_table(const GuiWindowCtx *args)
{
    return args->window_read->frame.definitions_displayed ? gui_definitions_pane_table() : NULL;
}

// the table of the tool in the floated window, NULL where no tool floats
const GuiPaneTable *window_floated_table(const GuiWindowCtx *args)
{
    (void)args;
    const int at = cli_view_panes()->floated;
    // the floated tool is among the tools
    return (at >= 0) ? EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = cli_view_tools[at].name) : NULL;
}
