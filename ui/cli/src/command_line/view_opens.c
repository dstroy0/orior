// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_opens.c: the commands that end with a file in the editor, each a row of one table with its function. These are
// the steps from problem to problem, the settings of the reader and of the tree, Maven's settings, and the release
// notes
#include "view_opens.h"

#include "view_switches.h"

#include "../builds/maven.h"
#include "../builds/maven_internal.h"

#include "../../../../includes/base/system_calls/system_calls.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/develop/servers/servers.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/program/machine/settings.h"
#include "../../../../includes/text/messages/messages.h"

// the number of the displayed file before the walk finds its row, which is after each file of the problems
#define OPENS_FILE_LAST 0xffffffffu

// A diagnostic's place among the problems: the number of its file among the file rows from 1, its line and its column,
// and its row. `found` is 0 where no diagnostic took the place yet
typedef struct
{
    unsigned int file;
    unsigned long long line;
    unsigned long long col;
    unsigned int at;
    int found;
} OpensProblem;

// The file to open, which is new while `waits` is 1. While a step from problem to problem goes on, `tries` is the count
// of the problems that it can still reach. `from` is where it stands, and `forward` is its way
static struct
{
    CliViewOpen open;
    int waits;
    unsigned int tries;
    int forward;
    OpensProblem from;
} s_opens;

// a notice of the failure in `err_msg`, or of the message `id` where that is empty. 0, for the command that failed
static int opens_failed(VerbaLinea *err_msg, const char *id)
{
    const int why = mmgr_line_finish(err_msg) != 0ULL;
    notice_post(&(NoticesCfg){.text = why ? err_msg->out : command_line_message(id), .failed = 1});
    return 0;
}

// the file `path` of the tree left for the view to open, at `place` where that is not EMBED_NULL. 1, or 0 where it is
// too long
static int opens_file(const char *path, const Position *place)
{
    VerbaLinea line = {s_opens.open.path, EMBED_SIZEOF(s_opens.open.path), 0ULL};
    mmgr_line_put(&line, path);
    s_opens.waits = mmgr_line_finish(&line) != 0ULL;
    s_opens.open.placed = place != EMBED_NULL;
    s_opens.open.place = (place != EMBED_NULL) ? *place : (Position){0};
    return s_opens.waits;
}

int cli_view_opens_own(const char *path)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    char mounted[NAME_MAX_LEN + 1u];
    mounted[0] = '@';
    if (EMBED_CALL(path_err_msg_name_internal.mount, PathErrMsgNameCtx, .path = path, .err_msg = &err_msg,
                   .name_out = mounted + 1))
    {
        return opens_file(mounted, EMBED_NULL);
    }
    why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
    char said[ERR_MSG_MAX_LEN];
    VerbaLinea line = {said, EMBED_SIZEOF(said), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "window-runs.window-cannot-open-file",
                                           .out = &line,
                                           .names = (const char *const[]){"name"},
                                           .values = (const char *const[]){why},
                                           .count = 1u});
    return opens_failed(&line, "window-notice.cannot-open-file");
}

// whether the place `one` comes before the place `other`: by file, then by line, then by column
static int opens_before(const OpensProblem *one, const OpensProblem *other)
{
    return (one->file != other->file)
               ? (one->file < other->file)
               : ((one->line != other->line) ? (one->line < other->line) : (one->col < other->col));
}

// The problem beside the place `from`, forward or back, with its row into `row`. `from` is the cursor in the file
// `path` where that is not EMBED_NULL, and a place that the walk gave before where it is EMBED_NULL.
//
// Past the last problem the first comes, and before the first the last. The place found has `found` as 0 where no file
// has a problem
static OpensProblem opens_beside(const OpensProblem *from, const char *path, int forward, ProblemRow *row)
{
    OpensProblem start = *from;
    OpensProblem near = {0u, 0ULL, 0ULL, 0u, 0};
    OpensProblem wrapped = {0u, 0ULL, 0ULL, 0u, 0};
    unsigned int file = 0u;
    for (unsigned int at = 0u; servers_problems_row(&(ServersProblemsCfg){.at = at, .row = row}); at += 1u)
    {
        if (row->is_file)
        {
            file += 1u;
            const int here = (path != EMBED_NULL) && (start.file == OPENS_FILE_LAST) &&
                             cellul.eq(&(CatenaFinitaCfg){.src = row->path, .other = path, .cap = PATH_MAX_LEN});
            start.file = here ? file : start.file;
            continue;
        }
        const OpensProblem place = {file, row->line, row->col, at, 1};
        const int past = forward ? opens_before(&start, &place) : opens_before(&place, &start);
        if (past && (!near.found || (forward ? opens_before(&place, &near) : opens_before(&near, &place))))
        {
            near = place;
        }
        if (!wrapped.found || (forward ? opens_before(&place, &wrapped) : opens_before(&wrapped, &place)))
        {
            wrapped = place;
        }
    }
    OpensProblem chosen = near.found ? near : wrapped;
    chosen.found = chosen.found && servers_problems_row(&(ServersProblemsCfg){.at = chosen.at, .row = row});
    return chosen;
}

// the step goes to the problem beside its place, with the cursor in the file `path` where that is not EMBED_NULL
static void opens_step(const char *path)
{
    ProblemRow row;
    s_opens.from = opens_beside(&s_opens.from, path, s_opens.forward, &row);
    if (!s_opens.from.found)
    {
        s_opens.tries = 0u;
        notice_post(&(NoticesCfg){.text = command_line_message("problems.none"), .failed = 0});
        return;
    }
    const Position place = {row.line, row.col};
    (void)opens_file(row.path, &place);
}

// F8 and Shift+F8. The next problem after the cursor, or the one before it, at its place in its file. With no file on
// display, the step begins at the first problem or the last
static int opens_problem(const CliViewCommandsCfg *args)
{
    const int displayed = editor_view_displayed();
    char key[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    Position cursor = {0};
    // the view on display is among the views where it is not negative
    const int shown = (displayed >= 0) &&
                      editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = key}) &&
                      view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = path}) &&
                      view_cursor(&(ViewCursorCfg){.key = key, .cursor = &cursor});
    s_opens.forward = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "next-problem", .cap = LABEL_MAX_LEN});
    s_opens.tries = servers_problems_counts().items;
    s_opens.from = (OpensProblem){shown ? OPENS_FILE_LAST : 0u, cursor.line, cursor.col, 0u, 1};
    opens_step(shown ? path : EMBED_NULL);
    return 1;
}

// the settings of the reader, made where they are not there yet
static int opens_user_settings(const CliViewCommandsCfg *args)
{
    (void)args;
    char path[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = path))
    {
        return opens_failed(&err_msg, "window-notice.cannot-open-settings");
    }
    VerbaLinea line = {path, EMBED_SIZEOF(path),
                       cellul.len(&(CatenaFinitaCfg){.src = path, .cap = EMBED_SIZEOF(path)})};
    mmgr_line_put(&line, "/settings.json");
    if ((mmgr_line_finish(&line) == 0ULL) ||
        !EMBED_CALL(path_err_msg_type_internal.settings_ensure, PathErrMsgTypeCtx, .path_out = path,
                    .err_msg = &err_msg) ||
        !EMBED_CALL(path_err_msg_name_internal.home_reveal, PathErrMsgNameCtx, .path = path, .err_msg = &err_msg))
    {
        return opens_failed(&err_msg, "window-notice.cannot-open-settings");
    }
    return 1;
}

// the settings of the tree, made where they are not there yet
static int opens_tree_settings(const CliViewCommandsCfg *args)
{
    char path[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    if (args->root != EMBED_NULL)
    {
        mmgr_line_put(&line, args->root);
        mmgr_line_put(&line, "/" SETTINGS_TREE);
    }
    if ((mmgr_line_finish(&line) == 0ULL) || !EMBED_CALL(path_err_msg_type_internal.settings_ensure, PathErrMsgTypeCtx,
                                                         .path_out = path, .err_msg = &err_msg))
    {
        return opens_failed(&err_msg, "window-notice.cannot-open-settings");
    }
    return opens_file(path, EMBED_NULL);
}

// Maven's settings of the reader, made where they are not there yet
static int opens_maven(const CliViewCommandsCfg *args)
{
    (void)args;
    char path[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(cli_maven_out_internal.user_settings, CliMavenOutCtx, .out_capacity = path))
    {
        return opens_failed(&err_msg, "window-commands.impero-cannot-find-home");
    }
    if (!EMBED_CALL(path_text_err_msg_internal.home_file_ensure, PathTextErrMsgCtx, .path = path,
                    .text = CLI_MAVEN_SETTINGS_EMPTY, .err_msg = &err_msg))
    {
        return opens_failed(&err_msg, "window-notice.cannot-open-maven-settings");
    }
    return cli_view_opens_own(path);
}

// the notes of this release, which the program holds, written to orior's folder
static int opens_notes(const CliViewCommandsCfg *args)
{
    (void)args;
    char path[PATH_MAX_LEN];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    char home[PATH_MAX_LEN];
    if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = home))
    {
        mmgr_line_put(&line, home);
        mmgr_line_put(&line, "/release_notes.md");
    }
    if ((mmgr_line_finish(&line) == 0ULL) ||
        !EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = path,
                    .bytes = (const char *)bundled_release_notes(), .size = bundled_release_notes_size(), .fresh = 1))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("help.release-notes-not-written"), .failed = 1});
        return 0;
    }
    return cli_view_opens_own(path);
}

int cli_view_opens_command(const CliViewCommandsCfg *args)
{
    static const struct
    {
        const char *name;
        int (*run)(const CliViewCommandsCfg *args);
    } s_commands[] = {
        {"maven-settings", opens_maven},
        {"next-problem", opens_problem},
        {"open-user-settings-json", opens_user_settings},
        {"open-workspace-settings-json", opens_tree_settings},
        {"previous-problem", opens_problem},
        {"show-release-notes", opens_notes},
    };
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_commands) / EMBED_SIZEOF(s_commands[0]); at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_commands[at].name, .cap = LABEL_MAX_LEN}))
        {
            s_opens.waits = 0;
            s_opens.tries = 0u;
            *args->ran_out = s_commands[at].run(args);
            return 1;
        }
    }
    return cli_view_switches_command(args);
}

const CliViewOpen *cli_view_opens_taken(void)
{
    const int waits = s_opens.waits;
    s_opens.waits = 0;
    return waits ? &s_opens.open : EMBED_NULL;
}

int cli_view_opens_place(const char *path, const Position *place)
{
    // a file that does not open sends no step to a problem after it
    s_opens.tries = 0u;
    return opens_file(path, place);
}

int cli_view_opens_file(const char *path)
{
    // a file that does not open sends no step to a problem after it
    s_opens.tries = 0u;
    return opens_file(path, EMBED_NULL);
}

void cli_view_opens_failed(void)
{
    if (s_opens.tries != 0u)
    {
        s_opens.tries -= 1u;
        opens_step(EMBED_NULL);
    }
}
