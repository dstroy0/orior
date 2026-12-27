// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_menus.c: the calls of window_menus.h, with the steps that only they take
#include "window_menus.h"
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
#include "window_internal.h"
#include "window_texts.h"

// the keys of the catalog row of the command `name`, empty where no row is or the row has no keys
const char *window_command_keys(const GuiWindowCtx *args)
{
    CommandLineItem item;
    return ((args->name[0] != '\0') && menus_named(&(MenusCfg){.name = args->name, .item = &item})) ? item.keys : "";
}

int window_group_menu(const GuiWindowCtx *args)
{
    static const char *const s_items[] = {"group-fold", "group-rename", "group-ungroup", "group-close"};
    // the rows run with the group's name, copied into the window thread's own buffer, which is while the menu is
    static char s_menu_group[VIEW_GROUP];
    if (!view_group_at(&(ViewAtCfg){.at = args->at, .group_out = s_menu_group}) || (s_menu_group[0] == '\0'))
    {
        return 0;
    }
    menus_own_begin();
    for (unsigned int each = 0u; each < EMBED_SIZEOF(s_items) / EMBED_SIZEOF(s_items[0]); each += 1u)
    {
        (void)menus_own_named(&(MenusCfg){.command = s_items[each], .item_args = s_menu_group});
    }
    return 1;
}

// The menu of the tab at `at` built as the menus' own rows, as tabs.js gives it. The rows are Close, Close others,
// Close All, a line and Copy path, and one tab alone has no Close others. Returns 1, or 0 where no view is at `at`
int window_tab_menu(const GuiWindowCtx *args)
{
    // the rows run with the view's key, copied into the window thread's own buffer, which is while the menu does
    static char s_menu_key[NAME_MAX_LEN];
    const char *const key = s_menu_key;
    if (!editor_view_key(&(ViewAtCfg){.at = args->at, .key_out = s_menu_key}))
    {
        return 0;
    }
    // the rows the list's Tab popup gives, each run with the view's key
    menus_own_begin();
    return menus_popup(&(MenusCfg){.word = "tab", .item_args = key});
}

// The side_menu's menu built as the menus' own rows from the catalog's items. On the tool `at`, these are Dock a Tool
// Window, An Icon on the Strip and Open a Pane, each run with the tool's name. Off the tools, An Icon on the Strip asks
// for a tool's name, and so brings back an icon that the strip hides
int window_strip_menu(const GuiWindowCtx *args)
{
    static const char *const s_items[] = {"tool-dock", "strip-icon", "pane-open"};
    menus_own_begin();
    if (args->at >= cli_view_tools_count)
    {
        return menus_own_named(&(MenusCfg){.command = "strip-icon", .item_args = ""});
    }
    for (unsigned int each = 0u; each < EMBED_SIZEOF(s_items) / EMBED_SIZEOF(s_items[0]); each += 1u)
    {
        (void)menus_own_named(&(MenusCfg){.command = s_items[each], .item_args = cli_view_tools[args->at].name});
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
    if (EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame == EMBED_NULL)
    {
        return 0;
    }
    menus_own_begin();
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_items) / EMBED_SIZEOF(s_items[0]); at += 1u)
    {
        if (s_items[at][0] == '-')
        {
            menus_own_line();
        }
        else
        {
            (void)menus_own_named(&(MenusCfg){.command = s_items[at], .item_args = ""});
        }
    }
    return 1;
}

// The menus' rows for a list's `fill` row, built as the part's own rows. The tool windows' rows open each tool that has
// a window, with its mark where it shows. Each row has the tool's own label. The CLI builds the macros' rows
void window_menus_fill(const char *name)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "tool-windows", .cap = 32ULL}))
    {
        for (unsigned int at = 0u; at < cli_view_tools_count; at += 1u)
        {
            if (!cli_view_tools[at].menu)
            {
                menus_own_row(
                    &(MenusCfg){.item = &(CommandLineItem){.label = command_line_message(cli_view_tools[at].label),
                                                           .command = "pane-open",
                                                           .keys = EMBED_CALL(window_command_keys, GuiWindowCtx,
                                                                              .name = cli_view_tools[at].command),
                                                           .args = cli_view_tools[at].name,
                                                           .needs = "",
                                                           .checks = "tool-shown"}});
            }
        }
        return;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "macros", .cap = 32ULL}))
    {
        cli_macro_commands_rows();
    }
}
