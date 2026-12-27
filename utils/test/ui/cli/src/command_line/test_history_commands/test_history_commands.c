// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_history_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/history_commands.c
//
// The diff view, git, the saves and the clipboard are stand-ins. They keep what they get and give what the case says
#include "includes/base/system_calls/system_calls.h"
#include "includes/develop/editor/document.h"
#include "includes/develop/editor/view.h"
#include "includes/program/command_line/command_line.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "ui/cli/src/code/diff_view.h"
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/command_line/history_commands.h"
#include "ui/cli/src/command_line/place_commands.h"
#include "ui/cli/src/command_line/view_opens.h"
#include "ui/cli/src/editor/history.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

static char s_tree[PATH_MAX_LEN];
static char s_notice[ERR_MSG_MAX_LEN];
static char s_asked[64];
// what the diff view got, and whether it opens
static unsigned int s_source;
static char s_path[PATH_MAX_LEN];
static char s_id[64];
static char s_other[64];
static char s_text[64];
static unsigned long long s_at;
static int s_opens;
// 1 where the diff view waits for git
static int s_waits;
static const char *s_why;
// the text of a save, of a file of a commit and of the clipboard, and the saves of the file
static const char *s_given;
static int s_reads;
static unsigned int s_saves;

static void text_kept(char *out, unsigned long long capacity, const char *text, unsigned long long size)
{
    VerbaLinea line = {out, (embed_word)capacity, 0ULL};
    if (text != EMBED_NULL)
    {
        (void)mmgr_line_put_n(&line, text, size);
    }
    (void)mmgr_line_finish(&line);
}

static void name_kept(char *out, unsigned long long capacity, const char *text)
{
    text_kept(out, capacity, text,
              (text != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = text, .cap = capacity}) : 0ULL);
}

static void notice_given(const NoticesCfg *args)
{
    name_kept(s_notice, EMBED_SIZEOF(s_notice), args->text);
}

static const char *root_given(void)
{
    return s_tree;
}

static int ask_given(const CliViewCommandsCfg *args)
{
    name_kept(s_asked, EMBED_SIZEOF(s_asked), args->name);
    return 1;
}

static int compare_given(const CliDiffViewSourceErrMsgCfg *args)
{
    s_source = args->source;
    s_at = args->at_ms;
    name_kept(s_path, EMBED_SIZEOF(s_path), args->path);
    name_kept(s_id, EMBED_SIZEOF(s_id), args->id);
    name_kept(s_other, EMBED_SIZEOF(s_other), args->other_id);
    text_kept(s_text, EMBED_SIZEOF(s_text), args->text, args->size);
    mmgr_line_put(args->err_msg, s_why);
    *args->open_out = s_opens && !s_waits;
    return s_opens;
}

static int commit_given(const CliGitRootFileCfg *args)
{
    name_kept(s_path, EMBED_SIZEOF(s_path), args->file);
    name_kept(s_id, EMBED_SIZEOF(s_id), args->id);
    mmgr_line_put(args->out, s_given);
    mmgr_line_put(args->err_msg, s_why);
    return s_reads;
}

static int save_given(const CliHistoryCfg *args)
{
    s_at = args->at;
    mmgr_line_put(args->out, s_given);
    mmgr_line_put(args->err_msg, s_why);
    return s_reads;
}

static unsigned int stamps_given(const CliHistoryStampsCfg *args)
{
    for (unsigned int at = 0u; at < s_saves; at += 1u)
    {
        args->stamps_out[at] = 1000ULL * (at + 1u);
    }
    return s_saves;
}

static int clipboard_given(const Ctx *args)
{
    mmgr_line_put(args->text_verba_linea_pointer, s_given);
    return s_reads;
}

static int home_given(const FolderCtx *args)
{
    name_kept(args->folder_out, PATH_MAX_LEN, s_tree);
    return 1;
}

static const struct
{
    int (*ask)(const CliViewCommandsCfg *args);
} s_test_view = {ask_given};
static const struct
{
    int (*begin)(const CliDiffViewSourceErrMsgCfg *args);
} s_test_diff = {compare_given};
static const struct
{
    int (*text_at)(const CliGitRootFileCfg *args);
} s_test_git = {commit_given};
static const struct
{
    int (*read)(const CliHistoryCfg *args);
} s_test_saves = {save_given};
static const struct
{
    unsigned int (*stamps)(const CliHistoryStampsCfg *args);
} s_test_stamps = {stamps_given};
static const struct
{
    int (*home_folder)(const FolderCtx *args);
} s_test_home = {home_given};

#define notice_post notice_given
#define command_line_root root_given
#define command_line_clipboard_text_read clipboard_given
#define cli_view_commands s_test_view
#define cli_diff_view_source_err_msg s_test_diff
#define cli_git_root_file s_test_git
#define cli_history s_test_saves
#define cli_history_stamps_table s_test_stamps
#define folder_internal s_test_home
#include "ui/cli/src/command_line/history_commands.c"
#undef notice_post
#undef command_line_root
#undef command_line_clipboard_text_read
#undef cli_view_commands
#undef cli_diff_view_source_err_msg
#undef cli_git_root_file
#undef cli_history
#undef cli_history_stamps_table
#undef folder_internal

// ---- the fixture ----

static void views_ended(void)
{
    while (editor_view_count() != 0u)
    {
        view_file_close(&(ViewAtCfg){.at = editor_view_count() - 1u});
    }
}

void setUp(void)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_begun();
    TEST_ASSERT_TRUE(EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &err_msg));
    views_ended();
    cli_unity_folder("build/history_tree", s_tree);
    s_notice[0] = '\0';
    s_asked[0] = '\0';
    s_opens = 1;
    s_why = "";
    s_given = "old\ntext\n";
    s_reads = 1;
    s_saves = 3u;
    s_wish = 0u;
    (void)cli_view_opens_taken();
    (void)cli_view_commands_over_taken();
}

void tearDown(void)
{
    views_ended();
}

// the command `name` with its `count` words: what it gave, -1 where the module has no command of the name
static int ran(const char *name, const char *const *words, unsigned int count)
{
    int answer = -1;
    (void)cli_history_commands_command(
        &(CliViewCommandsCfg){.name = name, .words = words, .count = count, .root = s_tree, .ran_out = &answer});
    return answer;
}

// the file a.c of the tree on display with the text `text`
static void displayed(const char *text)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_file(s_tree, "a.c", text);
    TEST_ASSERT_TRUE_MESSAGE(view_file_open(s_tree, "a.c", 20u, 80u, EMBED_NULL, &err_msg) >= 0, why);
}

static void line_kept(const EachTextLengthCfg *args)
{
    text_kept(s_text, EMBED_SIZEOF(s_text), args->text, args->length);
}

// ---- the cases ----

void test_a_commit_compares_with_the_file_or_a_second_commit(void)
{
    const char *const words[3] = {"a.c", "1234", "5678"};
    TEST_ASSERT_EQUAL_INT(-1, ran("nowhere", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_INT(1, ran("commit-compare", words, 1u));
    TEST_ASSERT_EQUAL_STRING("commit-compare", s_asked);
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_OVER_NONE, cli_view_commands_over_taken());
    TEST_ASSERT_EQUAL_INT(1, ran("commit-compare", words, 2u));
    TEST_ASSERT_EQUAL_UINT(CLI_DIFF_VIEW_COMMIT, s_source);
    TEST_ASSERT_EQUAL_STRING("a.c", s_path);
    TEST_ASSERT_EQUAL_STRING("1234", s_id);
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_OVER_CHANGES, cli_view_commands_over_taken());
    TEST_ASSERT_EQUAL_INT(1, ran("commit-compare", words, 3u));
    TEST_ASSERT_EQUAL_UINT(CLI_DIFF_VIEW_COMMITS, s_source);
    TEST_ASSERT_EQUAL_STRING("5678", s_other);
    // the changes of a commit take the commit first
    const char *const changes[2] = {"1234", "a.c"};
    TEST_ASSERT_EQUAL_INT(1, ran("commit-file-changes", changes, 2u));
    TEST_ASSERT_EQUAL_UINT(CLI_DIFF_VIEW_PARENT, s_source);
    TEST_ASSERT_EQUAL_STRING("a.c", s_path);
    TEST_ASSERT_EQUAL_STRING("1234", s_id);
    (void)cli_view_commands_over_taken();
    // a comparison that waits for git opens nothing yet
    s_waits = 1;
    TEST_ASSERT_EQUAL_INT(1, ran("commit-compare", words, 2u));
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_OVER_NONE, cli_view_commands_over_taken());
    s_waits = 0;
    s_opens = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("commit-compare", words, 2u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.compare-failed"), s_notice);
    s_why = "no such commit";
    TEST_ASSERT_EQUAL_INT(0, ran("commit-compare", words, 2u));
    TEST_ASSERT_EQUAL_STRING("no such commit", s_notice);
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_OVER_NONE, cli_view_commands_over_taken());
}

// the end of the read of a file of a commit: what the step answered
static int file_waited(void)
{
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    int stepped = 0;
    while (!stepped && cli_history_commands_waits() && (clock_milliseconds() < until))
    {
        stepped = cli_history_commands_step();
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    return stepped;
}

void test_a_file_of_a_commit_opens_from_a_file_of_its_own(void)
{
    const char *const words[2] = {"src/a.c", "origin/main"};
    TEST_ASSERT_FALSE(cli_history_commands_waits());
    TEST_ASSERT_EQUAL_INT(1, ran("commit-open", words, 2u));
    // the worker reads the commit, and the step after its end opens the file
    TEST_ASSERT_NULL(cli_view_opens_taken());
    TEST_ASSERT_TRUE(file_waited());
    TEST_ASSERT_EQUAL_STRING("src/a.c", s_path);
    TEST_ASSERT_EQUAL_STRING("origin/main", s_id);
    TEST_ASSERT_NOT_NULL(cli_view_opens_taken());
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(view_file_open(s_tree, "commit_origin_main_src_a.c", 20u, 80u, EMBED_NULL, &err_msg) >= 0);
    s_reads = 0;
    TEST_ASSERT_EQUAL_INT(1, ran("commit-open", words, 2u));
    TEST_ASSERT_TRUE(file_waited());
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.cannot-open-file"), s_notice);
    TEST_ASSERT_NULL(cli_view_opens_taken());
}

void test_a_save_compares_by_its_stamp(void)
{
    const char *const words[2] = {"a.c", "2000"};
    const char *const unfit[2] = {"a.c", "20x"};
    TEST_ASSERT_EQUAL_INT(0, ran("history-difference", words, 1u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("history.words-needed"), s_notice);
    TEST_ASSERT_EQUAL_INT(0, ran("history-difference", unfit, 2u));
    TEST_ASSERT_EQUAL_INT(1, ran("history-difference", words, 2u));
    TEST_ASSERT_EQUAL_UINT(CLI_DIFF_VIEW_SNAPSHOT, s_source);
    TEST_ASSERT_TRUE(s_at == 2000ULL);
}

void test_a_save_goes_over_the_view_as_one_step(void)
{
    const char *const words[2] = {"a.c", "2000"};
    char key[NAME_MAX_LEN];
    displayed("one\ntwo\nthree");
    TEST_ASSERT_EQUAL_INT(1, ran("history-revert", words, 2u));
    TEST_ASSERT_TRUE(s_at == 2000ULL);
    TEST_ASSERT_EQUAL_UINT(CLI_HISTORY_WISH_SHOWN, cli_history_commands_wish_taken());
    TEST_ASSERT_EQUAL_UINT(0u, cli_history_commands_wish_taken());
    TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = 0u, .key_out = key}));
    TEST_ASSERT_TRUE(EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = line_kept));
    TEST_ASSERT_EQUAL_STRING("old\ntext\n", s_text);
    // a save that does not read changes nothing, and neither does a file that does not open
    s_reads = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("history-revert", words, 2u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.cannot-read-snapshot"), s_notice);
    s_reads = 1;
    s_given = "other";
    const char *const absent[2] = {"nowhere/b.c", "2000"};
    TEST_ASSERT_EQUAL_INT(0, ran("history-revert", absent, 2u));
    TEST_ASSERT_TRUE(EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = line_kept));
    TEST_ASSERT_EQUAL_STRING("old\ntext\n", s_text);
    TEST_ASSERT_EQUAL_UINT(0u, cli_history_commands_wish_taken());
    TEST_ASSERT_EQUAL_INT(0, ran("history-revert", words, 1u));
}

void test_the_saves_of_the_file_go_in_a_menu(void)
{
    TEST_ASSERT_EQUAL_INT(0, ran("undo-history", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("editor.no-file"), s_notice);
    displayed("one\n");
    s_saves = 0u;
    TEST_ASSERT_EQUAL_INT(0, ran("undo-history", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("history.none"), s_notice);
    s_saves = 1u;
    TEST_ASSERT_EQUAL_INT(1, ran("undo-history", EMBED_NULL, 0u));
    TEST_ASSERT_TRUE(s_at == 1000ULL);
    TEST_ASSERT_EQUAL_UINT(0u, cli_history_commands_wish_taken());
    // two groups of three rows and the line between them
    s_saves = 3u;
    TEST_ASSERT_EQUAL_INT(1, ran("undo-history", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_UINT(CLI_HISTORY_WISH_MENU, cli_history_commands_wish_taken());
    TEST_ASSERT_EQUAL_UINT(7u, menus_own_count());
    s_saves = 20u;
    TEST_ASSERT_EQUAL_INT(1, ran("undo-history", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_UINT(21u, menus_own_count());
    // a word names a save, and a word that is no number gives the newest
    const char *const words[2] = {"2000", "newest"};
    TEST_ASSERT_EQUAL_INT(1, ran("undo-history", words, 1u));
    TEST_ASSERT_TRUE(s_at == 2000ULL);
    TEST_ASSERT_EQUAL_INT(1, ran("undo-history", words + 1, 1u));
    TEST_ASSERT_TRUE(s_at == 20000ULL);
}

void test_the_clipboard_compares_with_the_file(void)
{
    s_given = "ab\n";
    TEST_ASSERT_EQUAL_INT(1, ran("compare-clipboard", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_UINT(CLI_DIFF_VIEW_CLIPBOARD, s_source);
    TEST_ASSERT_EQUAL_STRING("ab\n", s_text);
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_OVER_CHANGES, cli_view_commands_over_taken());
    s_given = "";
    TEST_ASSERT_EQUAL_INT(0, ran("compare-clipboard", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("clipboard.no-text"), s_notice);
}
