// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_commands.c: the commands on the path of a file or the id of a commit, and those of the explorer. Each is a row
// of one table with its function. The path that Cut or Copy took stays here for a paste, and so does the file that
// Select for Compare took. The commands of the Comms pane have a table of their own, and run through it
#include "file_commands.h"

#include "view_opens.h"
#include "view_panes.h"

#include "../code/diff_view.h"
#include "../code/git.h"
#include "../editor/files.h"
#include "view_layout.h"

#include "../../../../includes/base/system_calls/system_calls.h"
#include "../../../../includes/develop/files/files_calls.h"
#include "../../../../includes/develop/terminal/terminal_tabs.h"
#include "../../../../includes/network/comms/comms.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/text/messages/messages.h"

// the bytes of a commit's message, or of the text of a Comms command, that go on the clipboard
#define FILE_CLIPBOARD_BYTES 8192u

// `cut` is the path that Cut or Copy took, empty for none, and a paste moves it where `moves` is 1. `compared` is the
// file that Select for Compare took, empty for none
static struct
{
    char cut[PATH_MAX_LEN];
    int moves;
    char compared[PATH_MAX_LEN];
} s_files;

static int file_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

// the first word of the command, empty for none
static const char *file_first(const CliViewCommandsCfg *args)
{
    return (args->count != 0u) ? args->words[0] : "";
}

// `path` into `kept`, which is empty where `path` does not fit
static void file_kept(char kept[PATH_MAX_LEN], const char *path)
{
    VerbaLinea line = {kept, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, path);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        kept[0] = '\0';
    }
}

// a notice of the failure in `err_msg`, or of the message `id` where that is empty
static void file_failed(VerbaLinea *err_msg, const char *id)
{
    const int why = mmgr_line_finish(err_msg) != 0ULL;
    notice_post(&(NoticesCfg){.text = why ? err_msg->out : command_line_message(id), .failed = 1});
}

static void file_clipboard(const char *text, unsigned long long cap)
{
    (void)command_line_clipboard_text_write(
        &(SizeTextCtx){.size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = cap}), .text = text});
}

// The folder of the row `path` into `folder`. A folder of the tree is its own. A file gives the folder that holds it,
// empty for the top. 1, or 0 with no tree or a path too long
static int file_folder(const CliViewCommandsCfg *args, const char *path, char folder[PATH_MAX_LEN])
{
    if (args->root == EMBED_NULL)
    {
        return 0;
    }
    char full[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = path, .joined = full);
    const int is_folder = EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = full);
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN});
    const char *const slash = cellul.chr_last(&(CatenaFinitaCfg){.src = path, .cap = length, .byte = '/'});
    VerbaLinea line = {folder, PATH_MAX_LEN, 0ULL};
    // the slash lies in the path
    mmgr_line_put_n(&line, path,
                    is_folder ? length : ((slash != EMBED_NULL) ? (unsigned long long)(slash - path) : 0ULL));
    (void)mmgr_line_finish(&line);
    return mmgr_line_ok(&line);
}

// a folder of the explorer opened or closed, or a file left for the view to open
static int file_open(const CliViewCommandsCfg *args)
{
    if ((args->count != 0u) && !cli_files_explorer_open(&(CliFilesExplorerCfg){.path = args->words[0]}))
    {
        (void)cli_view_opens_file(args->words[0]);
    }
    return 1;
}

// the path of a file or the id of a commit put on the clipboard
static int file_copied(const CliViewCommandsCfg *args)
{
    if (args->count != 0u)
    {
        file_clipboard(args->words[0], PATH_MAX_LEN);
    }
    return 1;
}

static int file_message(const CliViewCommandsCfg *args)
{
    char text[FILE_CLIPBOARD_BYTES];
    VerbaLinea out = {text, EMBED_SIZEOF(text), 0ULL};
    if ((args->count != 0u) &&
        EMBED_CALL(cli_git_log.message, CliGitLogCfg, .name = args->words[0], .out = &out, .root = args->root) &&
        (mmgr_line_finish(&out) != 0ULL))
    {
        file_clipboard(text, EMBED_SIZEOF(text));
    }
    return 1;
}

// the files of a commit shown under its row, or away
static int file_commit(const CliViewCommandsCfg *args)
{
    (void)EMBED_CALL(cli_git_log.toggle_id, CliGitLogCfg, .name = file_first(args), .root = args->root);
    return 1;
}

static int file_cut(const CliViewCommandsCfg *args)
{
    file_kept(s_files.cut, file_first(args));
    s_files.moves = file_is(args->name, "file-cut");
    return 1;
}

// the path that Cut or Copy took, moved or copied into the folder of the row named. A path moved is not there to paste
// again
static int file_paste(const CliViewCommandsCfg *args)
{
    if (s_files.cut[0] == '\0')
    {
        notice_post(&(NoticesCfg){.text = command_line_message("explorer.nothing-to-paste"), .failed = 1});
        return 1;
    }
    char into[PATH_MAX_LEN];
    if (!file_folder(args, file_first(args), into))
    {
        return 1;
    }
    const char *const from[1] = {s_files.cut};
    char pairs[(2u * PATH_MAX_LEN) + 64u];
    VerbaLinea out = {pairs, EMBED_SIZEOF(pairs), 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!files_paste(&(FilesPasteCfg){.root = args->root,
                                      .into = into,
                                      .from = from,
                                      .count = 1u,
                                      .moving = s_files.moves,
                                      .out = &out,
                                      .err_msg = &err_msg}))
    {
        file_failed(&err_msg, "window-notice.paste-failed");
        return 1;
    }
    s_files.cut[0] = s_files.moves ? '\0' : s_files.cut[0];
    cli_files_explorer_refresh();
    return 1;
}

// a terminal opened in the folder of the row named
static int file_terminal(const CliViewCommandsCfg *args)
{
    char folder[PATH_MAX_LEN];
    if (file_folder(args, file_first(args), folder))
    {
        char whole[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = folder, .joined = whole);
        const char *const words[1] = {whole};
        (void)terminal_tabs_command(&(TerminalTabsCfg){.name = TERMINAL_NEW_COMMAND, .words = words, .count = 1u});
    }
    return 1;
}

static int file_selected(const CliViewCommandsCfg *args)
{
    file_kept(s_files.compared, file_first(args));
    return 1;
}

// the file named beside the second one named, or beside the file that Select for Compare took
static int file_compare(const CliViewCommandsCfg *args)
{
    const char *const other = (args->count > 1u) ? args->words[1] : s_files.compared;
    if (other[0] == '\0')
    {
        notice_post(&(NoticesCfg){.text = command_line_message("explorer.compare-not-selected"), .failed = 1});
        return 1;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    int open = 0;
    if (EMBED_CALL(cli_diff_view_source_err_msg.begin, CliDiffViewSourceErrMsgCfg, .root = args->root,
                   .source = CLI_DIFF_VIEW_FILES, .path = other, .other_path = file_first(args), .err_msg = &err_msg,
                   .open_out = &open))
    {
        cli_view_commands_over_set(CLI_VIEW_OVER_CHANGES);
    }
    else
    {
        file_failed(&err_msg, "window-notice.compare-failed");
    }
    return 1;
}

static int file_explorer(const CliViewCommandsCfg *args)
{
    if (file_is(args->name, "explorer-refresh"))
    {
        cli_files_explorer_refresh();
    }
    else
    {
        cli_files_explorer_collapse();
    }
    return 1;
}

// A command of the Comms pane. Its pane shows at the foot where the command shows a view of it. The text that it gives
// goes on the clipboard, and the view opens the file that it names. 1, or 0 where the name is no Comms command
static int file_comms(const CliViewCommandsCfg *args)
{
    char text[FILE_CLIPBOARD_BYTES];
    char path[PATH_MAX_LEN];
    VerbaLinea clipboard = {text, EMBED_SIZEOF(text), 0ULL};
    VerbaLinea open_out = {path, EMBED_SIZEOF(path), 0ULL};
    int displayed = 0;
    if (!EMBED_CALL(comms_command.run, CommsCommandCfg, .name = args->name, .words = args->words, .count = args->count,
                    .clipboard = &clipboard, .open_out = &open_out, .displayed_out = &displayed))
    {
        return 0;
    }
    const unsigned int tool = EMBED_CALL(cli_view_layout.tool, CliViewLayoutCfg, .name = "comms");
    if (displayed && (tool < cli_view_tools_count) &&
        !EMBED_CALL(cli_view_panes_table.shown, CliViewPanesCfg, .at = tool))
    {
        EMBED_CALL(cli_view_panes_table.turn, CliViewPanesCfg, .at = tool);
    }
    if (mmgr_line_finish(&clipboard) != 0ULL)
    {
        file_clipboard(text, EMBED_SIZEOF(text));
    }
    if (mmgr_line_finish(&open_out) != 0ULL)
    {
        (void)cli_view_opens_file(path);
    }
    *args->ran_out = 1;
    return 1;
}

void cli_file_commands_begin(void)
{
    s_files.cut[0] = '\0';
    s_files.moves = 0;
    s_files.compared[0] = '\0';
}

int cli_file_commands_command(const CliViewCommandsCfg *args)
{
    static const struct
    {
        const char *name;
        int (*run)(const CliViewCommandsCfg *args);
    } s_commands[] = {
        {"commit-copy-id", file_copied},
        {"commit-copy-message", file_message},
        {"commit-files", file_commit},
        {"explorer-collapse", file_explorer},
        {"explorer-refresh", file_explorer},
        {"file-compare", file_compare},
        {"file-copy", file_cut},
        {"file-copy-path", file_copied},
        {"file-cut", file_cut},
        {"file-open", file_open},
        {"file-paste", file_paste},
        {"file-select-compare", file_selected},
        {"file-terminal", file_terminal},
    };
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_commands) / EMBED_SIZEOF(s_commands[0]); at += 1u)
    {
        if (file_is(args->name, s_commands[at].name))
        {
            *args->ran_out = s_commands[at].run(args);
            return 1;
        }
    }
    return file_comms(args);
}
