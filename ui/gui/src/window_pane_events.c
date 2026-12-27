// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_pane_events.c: an event of the view or of a pane, passed to each pane on display (window_pane_events.h)
#include "window_pane_events.h"
#include "window_frame.h"

// The data of each pane in sight read anew on `event`, one of the pane's events, for the tree and the view displayed.
// The floated tool's pane is in sight in its own window. A pane's table reads on the events that change its data and
// no other. With `on` 1 only the tokens changed and the text did not. Then the changes against the last commit stay as
// the last read left them
void window_pane_read_event(const GuiWindowCtx *args)
{
    const GuiPaneTable *const tables[5] = {
        EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = args->window_read),
        EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = args->window_read),
        EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = args->window_read), window_floated_table(),
        EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = args->window_read)};
    const int displayed = editor_view_displayed();
    // the view displayed is among the views: its key and path copied out of the views table
    char displayed_key[NAME_MAX_LEN];
    char displayed_path[PATH_MAX_LEN];
    const int named = (displayed >= 0) &&
                      editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = displayed_key}) &&
                      view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = displayed_path});
    const char *const key = named ? displayed_key : EMBED_NULL;
    const char *const path = named ? displayed_path : EMBED_NULL;
    for (unsigned int at = 0u; at < EMBED_SIZEOF(tables) / EMBED_SIZEOF(tables[0]); at += 1u)
    {
        if (tables[at] == EMBED_NULL)
        {
            continue;
        }
        EMBED_CALL(gui_pane.read, GuiPaneCfg, .table = tables[at], .event = args->event, .root = command_line_root(),
                   .key = key, .path = path);
    }
    // the view displayed or saved: its changes against the last commit, which the gutter marks, and its crumbs at the
    // cursor
    if ((args->event == GUI_PANE_VIEW) || (args->event == GUI_PANE_SAVED))
    {
        Position cursor = {0ULL, 0ULL};
        if (key != EMBED_NULL)
        {
            (void)view_cursor(&(ViewCursorCfg){.key = key, .cursor = &cursor, .anchor = EMBED_NULL});
        }
        if (!args->on && (key != EMBED_NULL) && (path != EMBED_NULL))
        {
            // A worker reads the file as the last commit has it from git, and stores it beside the text. The gutter's
            // marks and the change peek use it
            cli_git_head_later(&(CliGitRootPathKeyCfg){.root = command_line_root(), .path = path, .key = key});
        }
        EMBED_CALL(cli_crumbs.read, CliCrumbsCfg, .key = key, .path = path, .line = cursor.line);
    }
}
