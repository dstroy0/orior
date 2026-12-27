// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// line_commands.c: the commands of the breakpoints and of the bookmarks, each a row of one table with its function. A
// command with no file in its words acts on the line of the cursor in the view on display
#include "line_commands.h"

#include "../debug/breakpoints.h"
#include "../editor/bookmarks.h"

#include "../../../../includes/base/system_calls/query_calls.h"
#include "../../../../includes/base/system_calls/system_calls.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/text/messages/messages.h"

// whether a command left the rows of its own menu for the window
static int s_menu;

static int line_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

// the text of `err_msg`, or the message `id` where it has none, as the notice of a refusal. Always 0
static int line_refused(VerbaLinea *err_msg, const char *why, const char *id)
{
    const int said = mmgr_line_finish(err_msg) != 0ULL;
    notice_post(&(NoticesCfg){.text = said ? why : command_line_message(id), .failed = 1});
    return 0;
}

// The file of the view on display into `path`, sized for PATH_MAX_LEN, and the line of its cursor from 0 into `line`.
// 1, or 0 with a notice where no file is on display
static int line_displayed(char *path, unsigned int *line)
{
    char key[NAME_MAX_LEN];
    Position cursor = {0ULL, 0ULL};
    const int displayed = editor_view_displayed();
    // the view on display is among the views where it is not negative
    if ((displayed < 0) || !view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = path}) ||
        !editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = key}) ||
        !EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("editor.no-file"), .failed = 1});
        return 0;
    }
    // a line of a file is far inside what an unsigned int counts
    *line = (unsigned int)cursor.line;
    return 1;
}

static int line_breakpoint(const CliViewCommandsCfg *args)
{
    (void)args;
    char path[PATH_MAX_LEN];
    unsigned int line = 0u;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!line_displayed(path, &line))
    {
        return 0;
    }
    return (EMBED_CALL(cli_breakpoints.toggle, CliBreakpointsCfg, .path = path, .line = line, .err_msg = &err_msg) >=
            0) ||
           line_refused(&err_msg, why, "window-notice.cannot-set-breakpoint");
}

// the word `at` of the command, or an empty text where it has no such word
static const char *line_word(const CliViewCommandsCfg *args, unsigned int at)
{
    return (args->count > at) ? args->words[at] : "";
}

// The breakpoint at a line of a file, counted from 1, taken out or set. Edit Breakpoint sets its condition, its hit
// count and its message, and Add Logpoint sets its message alone
static int line_breakpoint_at(const CliViewCommandsCfg *args)
{
    const char *stop = EMBED_NULL;
    const char *const number = line_word(args, 1u);
    const unsigned long long line = cellul.to_ulong(&(TransfiguroCfg){.src = number, .end = &stop});
    // the whole word is the number
    if ((stop == EMBED_NULL) || (stop == number) || (*stop != '\0') || (line == 0ULL))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("window-runs.type-file-path-line"), .failed = 1});
        return 0;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    // a line of a file is far inside what an unsigned int counts
    const unsigned int at = (unsigned int)(line - 1ULL);
    if (line_is(args->name, "breakpoint-remove"))
    {
        // a line with no breakpoint has none to take out, and that is no failure
        (void)EMBED_CALL(cli_breakpoints.remove, CliBreakpointsCfg, .path = args->words[0], .line = at,
                         .err_msg = &err_msg);
        return 1;
    }
    const int message = line_is(args->name, "add-logpoint");
    return EMBED_CALL(cli_breakpoints.set, CliBreakpointsCfg, .path = args->words[0], .line = at,
                      .condition = message ? "" : line_word(args, 2u), .hits = message ? "" : line_word(args, 3u),
                      .log = line_word(args, message ? 2u : 4u), .err_msg = &err_msg) ||
           line_refused(&err_msg, why, "window-notice.cannot-set-breakpoint");
}

// The breakpoints as JSON in the file `full`, whose path in the tree is `name`. 1, or 0 with why into `err_msg`. The
// text is in a cell of the temporary tier for this call alone
static int line_breakpoints_written(const char *full, const char *name, VerbaLinea *err_msg)
{
    // a quote can double each text, and each breakpoint and file has its own marks
    const unsigned long long one =
        (2ULL * (PATH_MAX_LEN + CLI_BREAKPOINT_CONDITION + CLI_BREAKPOINT_HITS + CLI_BREAKPOINT_LOG)) + 96ULL;
    const unsigned long long bytes = ((unsigned long long)cli_breakpoints_count() * one) + 16ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_view_owner);
    VerbaLinea json = {text, bytes, 0ULL};
    if (text != EMBED_NULL)
    {
        EMBED_CALL(cli_breakpoints.json, CliBreakpointsCfg, .out = &json);
    }
    const unsigned long long length = (text != EMBED_NULL) ? mmgr_line_finish(&json) : 0ULL;
    const int written = (length != 0ULL) && EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx,
                                                       .path = full, .bytes = text, .size = length);
    g_platform_guard->buf_release(text, g_view_owner);
    if (!written)
    {
        command_line_message_put(&(MessageCfg){.id = "window-runs.cannot-write",
                                               .out = err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
    }
    return written;
}

// the breakpoints read from the JSON of the file `full` in place of those of the tree. 1, or 0 with why into `err_msg`
static int line_breakpoints_read(const char *full, const char *name, VerbaLinea *err_msg)
{
    unsigned long long size = 0ULL;
    // the bytes of the file read as its text
    char *const text = (char *)EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = full,
                                          .size_pointer = &size, .owner = g_view_owner);
    if (text == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "requests-ready.cannot-read",
                                               .out = err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
        return 0;
    }
    const int read =
        EMBED_CALL(cli_breakpoints.read, CliBreakpointsCfg, .text = text, .size = size, .err_msg = err_msg);
    g_platform_guard->buf_release(text, g_view_owner);
    return read;
}

// Export and Import Breakpoints at a file of the tree, which is breakpoints.json at its top where no word names one
static int line_breakpoints_filed(const CliViewCommandsCfg *args)
{
    const char *const name = (args->count != 0u) ? args->words[0] : "breakpoints.json";
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    char full[PATH_MAX_LEN];
    if (args->root == EMBED_NULL)
    {
        return line_refused(&err_msg, why, "root.no-folder-open");
    }
    const int done = EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = args->root, .relative = name,
                                .joined = full, .err_msg = &err_msg) &&
                     (line_is(args->name, "export-breakpoints") ? line_breakpoints_written(full, name, &err_msg)
                                                                : line_breakpoints_read(full, name, &err_msg));
    return done || line_refused(&err_msg, why, "window-notice.cannot-set-breakpoint");
}

static int line_bookmark(const CliViewCommandsCfg *args)
{
    (void)args;
    char path[PATH_MAX_LEN];
    unsigned int line = 0u;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!line_displayed(path, &line))
    {
        return 0;
    }
    return (EMBED_CALL(cli_bookmarks.toggle, CliBookmarksCfg, .path = path, .line = line, .err_msg = &err_msg) >= 0) ||
           line_refused(&err_msg, why, "bookmarks.project-maximum-number-bookmarks");
}

// Each bookmark as a row of a menu. The label and the word of a row are the path, a colon and the line from 1. The
// open of the file reads that line as its place
static int line_bookmarks(const CliViewCommandsCfg *args)
{
    (void)args;
    if (cli_bookmarks_count() == 0u)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("bookmarks.none"), .failed = 0});
        return 1;
    }
    char path[PATH_MAX_LEN];
    unsigned int line = 0u;
    menus_own_begin();
    for (unsigned int at = 0u;
         EMBED_CALL(cli_bookmarks.at, CliBookmarksCfg, .at = at, .path_out = path, .line_out = &line); at += 1u)
    {
        char place[PATH_MAX_LEN + 16u];
        VerbaLinea placed = {place, EMBED_SIZEOF(place), 0ULL};
        mmgr_line_put(&placed, path);
        mmgr_line_ch(&placed, ':');
        mmgr_line_decimal(&placed, (unsigned long long)line + 1ULL, 1u);
        (void)mmgr_line_finish(&placed);
        menus_own_row(&(MenusCfg){.item = &(CommandLineItem){place, "file-open", "", place, "", "", 0, 0, 0, 0, 0u}});
    }
    s_menu = 1;
    return 1;
}

int cli_line_commands_menu_taken(void)
{
    const int menu = s_menu;
    s_menu = 0;
    return menu;
}

int cli_line_commands_command(const CliViewCommandsCfg *args)
{
    static const struct
    {
        const char *name;
        int (*run)(const CliViewCommandsCfg *args);
    } s_commands[] = {
        {"add-logpoint", line_breakpoint_at},
        {"bookmark", line_bookmark},
        {"bookmarks", line_bookmarks},
        {"breakpoint", line_breakpoint},
        {"breakpoint-edit", line_breakpoint_at},
        {"breakpoint-remove", line_breakpoint_at},
        {"export-breakpoints", line_breakpoints_filed},
        {"import-breakpoints", line_breakpoints_filed},
    };
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_commands) / EMBED_SIZEOF(s_commands[0]); at += 1u)
    {
        if (line_is(args->name, s_commands[at].name))
        {
            *args->ran_out = s_commands[at].run(args);
            return 1;
        }
    }
    return 0;
}
