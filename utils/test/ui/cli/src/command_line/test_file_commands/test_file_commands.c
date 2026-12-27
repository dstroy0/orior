// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_file_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/file_commands.c
//
// The source compiles here with stand-ins for the clipboard, the paste, the explorer, the terminal, git, the compare
// and the Comms pane. Thus no case changes the clipboard of the machine, moves a file or starts a shell
#include "includes/base/system_calls/system_calls.h"
#include "includes/develop/files/files_calls.h"
#include "includes/develop/terminal/terminal_tabs.h"
#include "includes/network/comms/comms.h"
#include "includes/program/command_line/command_line.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/code/diff_view.h"
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/command_line/file_commands.h"
#include "ui/cli/src/command_line/view_layout.h"
#include "ui/cli/src/command_line/view_opens.h"
#include "ui/cli/src/command_line/view_panes.h"
#include "ui/cli/src/editor/files.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the calls made, each a word with a space before it and what it was for after a colon
static char s_calls[1024];

static void called(const char *word, const char *what)
{
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls),
                       cellul.len(&(CatenaFinitaCfg){.src = s_calls, .cap = EMBED_SIZEOF(s_calls)})};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    if (what != EMBED_NULL)
    {
        mmgr_line_ch(&line, ':');
        mmgr_line_put(&line, what);
    }
    (void)mmgr_line_finish(&line);
}

// whether the stand-ins do what a command asks, and why not
static int s_takes;
static const char *s_why;
static char s_notice[ERR_MSG_MAX_LEN];

static int clipboard_given(const SizeTextCtx *args)
{
    called("clipboard", args->text);
    return 1;
}

static int paste_given(const FilesPasteCfg *args)
{
    called(args->moving ? "move" : "copy", args->from[0]);
    called("into", args->into);
    if (!s_takes)
    {
        mmgr_line_put(args->err_msg, s_why);
    }
    return s_takes;
}

// the explorer has one folder
static int explorer_given(const CliFilesExplorerCfg *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->path, .other = "folder", .cap = PATH_MAX_LEN});
}

static void refresh_given(void)
{
    called("refresh", EMBED_NULL);
}

static void collapse_given(void)
{
    called("collapse", EMBED_NULL);
}

static int terminal_given(const TerminalTabsCfg *args)
{
    called(args->name, args->words[0]);
    return 1;
}

static void notice_given(const NoticesCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_notice, .src = args->text, .cap = EMBED_SIZEOF(s_notice)});
}

static int message_given(const CliGitLogCfg *args)
{
    mmgr_line_put(args->out, "message of ");
    mmgr_line_put(args->out, args->name);
    return s_takes;
}

static int toggle_given(const CliGitLogCfg *args)
{
    called("files", args->name);
    return 1;
}

static int compare_given(const CliDiffViewSourceErrMsgCfg *args)
{
    TEST_ASSERT_EQUAL_UINT(CLI_DIFF_VIEW_FILES, args->source);
    called("compare", args->path);
    called("with", args->other_path);
    if (!s_takes)
    {
        mmgr_line_put(args->err_msg, s_why);
    }
    *args->open_out = s_takes;
    return *args->open_out;
}

static int named(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

// `network` shows the pane, `copy-as-curl` gives text, and `private-environment` names a file
static int comms_given(const CommsCommandCfg *args)
{
    if (named(args->name, "network"))
    {
        *args->displayed_out = 1;
        return 1;
    }
    if (named(args->name, "copy-as-curl"))
    {
        mmgr_line_put(args->clipboard, "curl x");
        return 1;
    }
    if (named(args->name, "private-environment"))
    {
        mmgr_line_put(args->open_out, "private.env.json");
        return 1;
    }
    return 0;
}

static const struct
{
    int (*message)(const CliGitLogCfg *args);
    int (*toggle_id)(const CliGitLogCfg *args);
} s_log = {message_given, toggle_given};
static const struct
{
    int (*begin)(const CliDiffViewSourceErrMsgCfg *args);
} s_compare = {compare_given};
static const struct
{
    int (*run)(const CommsCommandCfg *args);
} s_comms = {comms_given};

#define command_line_clipboard_text_write clipboard_given
#define files_paste paste_given
#define cli_files_explorer_open explorer_given
#define cli_files_explorer_refresh refresh_given
#define cli_files_explorer_collapse collapse_given
#define terminal_tabs_command terminal_given
#define notice_post notice_given
#define cli_git_log s_log
#define cli_diff_view_source_err_msg s_compare
#define comms_command s_comms
#include "ui/cli/src/command_line/file_commands.c"
#undef command_line_clipboard_text_write
#undef files_paste
#undef cli_files_explorer_open
#undef cli_files_explorer_refresh
#undef cli_files_explorer_collapse
#undef terminal_tabs_command
#undef notice_post
#undef cli_git_log
#undef cli_diff_view_source_err_msg
#undef comms_command

void setUp(void)
{
    cli_unity_begun();
    cli_view_layout_begin();
    cli_view_panes_begin();
    cli_file_commands_begin();
    (void)cli_view_opens_taken();
    (void)cli_view_commands_over_taken();
    s_calls[0] = '\0';
    s_notice[0] = '\0';
    s_takes = 1;
    s_why = "";
}

void tearDown(void)
{
}

// the command `name` run on the tree `root` with the words `first` and `second`, each EMBED_NULL for none. What the
// command gave, -1 where the module has no command of the name
static int ran_on(const char *root, const char *name, const char *first, const char *second)
{
    const char *const words[2] = {first, second};
    int answer = -1;
    const unsigned int count = ((first != EMBED_NULL) ? 1u : 0u) + ((second != EMBED_NULL) ? 1u : 0u);
    (void)cli_file_commands_command(
        &(CliViewCommandsCfg){.name = name, .words = words, .count = count, .root = root, .ran_out = &answer});
    return answer;
}

static int ran(const char *name, const char *first, const char *second)
{
    return ran_on("tree", name, first, second);
}

void test_a_name_of_no_command_is_not_taken(void)
{
    TEST_ASSERT_EQUAL_INT(-1, ran("file-none", EMBED_NULL, EMBED_NULL));
}

void test_a_file_waits_for_the_view_and_a_folder_opens_in_the_explorer(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("file-open", "folder", EMBED_NULL));
    TEST_ASSERT_NULL(cli_view_opens_taken());
    TEST_ASSERT_EQUAL_INT(1, ran("file-open", "a.c", EMBED_NULL));
    const CliViewOpen *const open = cli_view_opens_taken();
    TEST_ASSERT_NOT_NULL(open);
    TEST_ASSERT_EQUAL_STRING("a.c", open->path);
    TEST_ASSERT_FALSE(open->placed);
    TEST_ASSERT_EQUAL_INT(1, ran("file-open", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_NULL(cli_view_opens_taken());
}

void test_a_path_an_id_and_a_message_go_on_the_clipboard(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("file-copy-path", "a/b.c", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("commit-copy-id", "1234", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("commit-copy-message", "1234", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(" clipboard:a/b.c clipboard:1234 clipboard:message of 1234", s_calls);
    // with no word, or no message, the clipboard keeps what it has
    s_calls[0] = '\0';
    s_takes = 0;
    TEST_ASSERT_EQUAL_INT(1, ran("file-copy-path", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("commit-copy-message", "1234", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_a_path_cut_moves_once_and_a_path_copied_pastes_again(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("file-paste", "a/b.c", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("explorer.nothing-to-paste"), s_notice);
    TEST_ASSERT_EQUAL_INT(1, ran("file-copy", "x.c", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("file-paste", "a/b.c", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("file-paste", "top.c", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(" copy:x.c into:a refresh copy:x.c into: refresh", s_calls);
    s_calls[0] = '\0';
    s_notice[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, ran("file-cut", "x.c", EMBED_NULL));
    // a paste that fails says why, and the path is still there to paste
    s_takes = 0;
    s_why = "no room";
    TEST_ASSERT_EQUAL_INT(1, ran("file-paste", "a/b.c", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("no room", s_notice);
    s_takes = 1;
    TEST_ASSERT_EQUAL_INT(1, ran("file-paste", "a/b.c", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(" move:x.c into:a move:x.c into:a refresh", s_calls);
    TEST_ASSERT_EQUAL_INT(1, ran("file-paste", "a/b.c", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("explorer.nothing-to-paste"), s_notice);
}

void test_a_terminal_opens_in_the_folder_of_the_row(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("file-terminal", "a/b.c", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(" new:tree/a", s_calls);
    // a view with no tree has no folder for it
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, ran_on(EMBED_NULL, "file-terminal", "a/b.c", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_a_compare_takes_the_file_selected_or_the_second_one_named(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("file-compare", "a.c", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("explorer.compare-not-selected"), s_notice);
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_OVER_NONE, cli_view_commands_over_taken());
    TEST_ASSERT_EQUAL_INT(1, ran("file-select-compare", "b.c", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("file-compare", "a.c", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_OVER_CHANGES, cli_view_commands_over_taken());
    TEST_ASSERT_EQUAL_INT(1, ran("file-compare", "a.c", "c.c"));
    TEST_ASSERT_EQUAL_STRING(" compare:b.c with:a.c compare:c.c with:a.c", s_calls);
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_OVER_CHANGES, cli_view_commands_over_taken());
    s_takes = 0;
    TEST_ASSERT_EQUAL_INT(1, ran("file-compare", "a.c", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.compare-failed"), s_notice);
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_OVER_NONE, cli_view_commands_over_taken());
}

void test_the_explorer_lists_again_or_closes_and_a_commit_shows_its_files(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("explorer-refresh", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("explorer-collapse", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("commit-files", "1234", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(" refresh collapse files:1234", s_calls);
}

void test_a_command_of_the_comms_shows_its_pane_and_gives_its_text_and_its_file(void)
{
    const unsigned int comms = EMBED_CALL(cli_view_layout.tool, CliViewLayoutCfg, .name = "comms");
    TEST_ASSERT_TRUE(comms < cli_view_tools_count);
    TEST_ASSERT_EQUAL_INT(1, ran("network", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_panes_table.shown, CliViewPanesCfg, .at = comms));
    // a pane on display stays
    TEST_ASSERT_EQUAL_INT(1, ran("network", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_panes_table.shown, CliViewPanesCfg, .at = comms));
    TEST_ASSERT_EQUAL_INT(1, ran("copy-as-curl", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(" clipboard:curl x", s_calls);
    TEST_ASSERT_EQUAL_INT(1, ran("private-environment", EMBED_NULL, EMBED_NULL));
    const CliViewOpen *const open = cli_view_opens_taken();
    TEST_ASSERT_NOT_NULL(open);
    TEST_ASSERT_EQUAL_STRING("private.env.json", open->path);
}
