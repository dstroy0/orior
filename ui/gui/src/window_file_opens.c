// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_file_opens.c: the files that the window opens, and the view that comes on display with each
// (window_file_opens.h)
#include "window_file_opens.h"
#include "gui_frames.h"
#include "gui_given.h"
#include "window_commands.h"
#include "window_frame.h"
#include "window_own.h"
#include "window_results.h"
#include "window_view_frames.h"
#include "window_view_inputs.h"

// another view displayed, or none: the panels hidden, its frame built, the editor let go of the keys where none is, the
// session saved
void window_displayed(const GuiWindowCtx *args)
{
    EMBED_CALL(window_panels_hide, GuiWindowCtx, .window_read = args->window_read);
    EMBED_CALL(window_view_take, GuiWindowCtx, .window_read = window_own_read(), .edited = 1);
    if (editor_view_displayed() < 0)
    {
        EMBED_CALL(window_own_editing, GuiWindowCtx, .on = 0);
    }
    EMBED_CALL(window_session_save, GuiWindowCtx);
}

// The view open on the file at `path` closed and the file opened again, its cursor where it was. The view reads the
// file as the disk now has it, and the view on display before stays on display
void window_file_reread(void *context, const char *path)
{
    (void)context;
    const WindowWindow *const window = window_own_read();
    const unsigned int count = editor_view_count();
    char open[PATH_MAX_LEN];
    char key[NAME_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (!view_path_at(&(ViewAtCfg){.at = at, .path_out = open}) ||
            !editor_view_key(&(ViewAtCfg){.at = at, .key_out = key}) ||
            !cellul.eq(&(CatenaFinitaCfg){.src = open, .other = path, .cap = PATH_MAX_LEN}))
        {
            continue;
        }
        const int displayed = editor_view_displayed();
        Position cursor = {0ULL, 0ULL};
        Position anchor = {0ULL, 0ULL};
        (void)view_cursor(&(ViewCursorCfg){.key = key, .cursor = &cursor, .anchor = &anchor});
        view_file_close(&(ViewAtCfg){.at = at});
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        (void)view_file_open(command_line_root(), path, gui_given.state()->rows, gui_given.state()->columns, &cursor,
                             &err_msg);
        // The view opened again is last. Where the one on display before was another and lay past the view closed, it
        // is one place nearer the front
        if ((displayed >= 0) && ((unsigned int)displayed != at))
        {
            view_show(
                &(ViewAtCfg){.at = (displayed > (int)at) ? (unsigned int)(displayed - 1) : (unsigned int)displayed});
        }
        EMBED_CALL(window_displayed, GuiWindowCtx, .window_read = window);
        return;
    }
}

// The file at `name` opened as a view and on display, its cursor at `place` where it is not EMBED_NULL. Else the cursor
// goes where the path's line and column put it. A file refused goes out as a failure's notice. The open records the
// place it left and the place it came to, for Back and Forward, but where they open it
void window_file_open(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    cli_place_commands_left();
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int opened = view_file_open(command_line_root(), args->name, gui_given.state()->rows,
                                      gui_given.state()->columns, args->place, &err_msg);
    // The far imp sends the file's text, and the window opens the file again as the text comes
    if (opened == VIEW_FILE_WAITS)
    {
        EMBED_CALL(window_own_remote_opening, GuiWindowCtx, .name = args->name);
        return;
    }
    if (opened < 0)
    {
        notice_post(&(NoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : command_line_message("window-notice.cannot-open-file"),
            .failed = 1});
        return;
    }
    EMBED_CALL(window_displayed, GuiWindowCtx, .window_read = window);
    cli_place_commands_came();
}

// What a pane's row opens. A file that git holds in conflict opens in the merge's view, as Git's Conflicts opens it.
// Any other file opens in a tab at the row's place where it has one
void window_pane_opened(const GuiWindowCtx *args)
{
    const GuiPaneOpen *const open = args->open;
    if (open->conflicted)
    {
        const char *const words[1] = {open->path};
        (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window_read = window_own_read(), .name = "conflicts",
                         .words = words, .count = 1u);
        return;
    }
    EMBED_CALL(window_file_open, GuiWindowCtx, .window_read = args->window_read, .name = open->path,
               .place = open->placed ? &open->place : EMBED_NULL);
}

// The file that ORIOR_FILE names, opened in `window` as it starts. Open in New Window starts the window with it
void window_file_started(const GuiWindowCtx *args)
{
    char file[PATH_MAX_LEN];
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_FILE",
                   .value_out = file, .capacity = EMBED_SIZEOF(file)) &&
        (file[0] != '\0'))
    {
        EMBED_CALL(window_file_open, GuiWindowCtx, .window_read = args->window_read, .name = file, .place = EMBED_NULL);
    }
}

// A script plugin's open, taken where one waits: the file opened in the editor at the place that the plugin named
void window_plugin_opened(const GuiWindowCtx *args)
{
    char path[PATH_MAX_LEN];
    Position place = {0ULL, 0ULL};
    if (!EMBED_CALL(cli_scripts_window.opened, CliScriptsWindowCfg, .path_out = path, .line_out = &place.line,
                    .column_out = &place.col))
    {
        return;
    }
    EMBED_CALL(window_file_open, GuiWindowCtx, .window_read = args->window_read, .name = path, .place = &place);
    gui_redraw.owe();
}

// the rename box's name accepted: the name the box opened on renamed to the box's text, and the box closed
void window_rename_accepted(const GuiWindowCtx *args)
{
    const GuiRename *const symbol_box = EMBED_CALL(gui_rename.state, GuiRenameCfg, .box = GUI_RENAME_SYMBOL);
    const WindowWindow *const window = args->window_read;
    const char *const key = gui_frames.displayed_key();
    char path[PATH_MAX_LEN];
    const Position place = symbol_box->from;
    char name[NAME_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = name, .src = symbol_box->text, .bytes = EMBED_SIZEOF(name)});
    EMBED_CALL(gui_rename.close, GuiRenameCfg, .box = GUI_RENAME_SYMBOL);
    if ((key != EMBED_NULL) && EMBED_CALL(view_path_type.path, ViewPathTypeCfg, .key = key, .path_out = path))
    {
        (void)cli_symbol_commands_renamed(path, &place, name);
        EMBED_CALL(window_view_result_shown, GuiWindowCtx, .window_read = window);
    }
}
