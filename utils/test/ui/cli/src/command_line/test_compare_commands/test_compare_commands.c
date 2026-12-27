// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_compare_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/compare_commands.c
//
// The changes and the merge are stand-ins that keep what they get. Thus no case writes a setting or a file
#include "includes/program/command_line/command_line.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/code/diff_view.h"
#include "ui/cli/src/code/merge_view.h"
#include "ui/cli/src/command_line/compare_commands.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

static char s_notice[ERR_MSG_MAX_LEN];
static int s_notice_failed;
static char s_asked[LABEL_MAX_LEN];
static int s_space;
static int s_enabled;
static unsigned int s_from;
static unsigned int s_conflict;
static unsigned int s_choice;
static int s_ended;
static int s_writes;
static const char *s_why;

static void kept(char *out, unsigned long long capacity, const char *text)
{
    VerbaLinea line = {out, capacity, 0ULL};
    mmgr_line_put(&line, text);
    (void)mmgr_line_finish(&line);
}

static void notice_given(const NoticesCfg *args)
{
    kept(s_notice, EMBED_SIZEOF(s_notice), args->text);
    s_notice_failed = args->failed;
}

static int ask_given(const CliViewCommandsCfg *args)
{
    kept(s_asked, EMBED_SIZEOF(s_asked), args->name);
    return 0;
}

static void option_given(const CliDiffViewOptionOnCfg *args)
{
    *args->on_out = s_space;
    *args->enabled_out = s_enabled;
}

static unsigned int toggle_given(const CliDiffViewOptionOnCfg *args)
{
    s_space = !s_space;
    s_from = args->at;
    return 5u;
}

static unsigned int conflicts_given(const CliMergeCfg *args)
{
    (void)args;
    return 2u;
}

static void take_given(const CliMergeCfg *args)
{
    s_conflict = args->at;
    s_choice = args->choice;
}

static void done_given(const CliMergeCfg *args)
{
    (void)args;
    s_ended = 1;
}

// what git ended, CLI_MERGE_ENDED_FIND, CLI_MERGE_ENDED_STAGE or 0 for nothing, and whether it did it
static unsigned int s_git_ended;
static int s_git_done;

static int ended_given(const CliMergeCfg *args)
{
    if (s_git_ended == 0u)
    {
        return 0;
    }
    *args->ended_out = s_git_ended;
    *args->done_out = s_git_done;
    kept(args->path_out, PATH_MAX_LEN, "notes.txt");
    mmgr_line_put(args->err_msg, s_why);
    s_git_ended = 0u;
    return 1;
}

static int resolve_given(const CliMergeCfg *args)
{
    mmgr_line_put(args->err_msg, s_why);
    return s_writes;
}

static const struct
{
    int (*ask)(const CliViewCommandsCfg *args);
    int (*switched)(const CliViewCommandsCfg *args);
} s_test_view = {ask_given, cli_view_commands_switched};
static const struct
{
    void (*option_get)(const CliDiffViewOptionOnCfg *args);
    unsigned int (*option_toggle)(const CliDiffViewOptionOnCfg *args);
} s_test_option = {option_given, toggle_given};
static const struct
{
    unsigned int (*conflicts)(const CliMergeCfg *args);
    void (*take)(const CliMergeCfg *args);
    void (*done)(const CliMergeCfg *args);
    int (*resolve)(const CliMergeCfg *args);
    int (*ended)(const CliMergeCfg *args);
} s_test_merge = {conflicts_given, take_given, done_given, resolve_given, ended_given};

#define notice_post notice_given
#define cli_view_commands s_test_view
#define cli_diff_view_option_on s_test_option
#define cli_merge s_test_merge
#include "ui/cli/src/command_line/compare_commands.c"
#undef notice_post
#undef cli_view_commands
#undef cli_diff_view_option_on
#undef cli_merge

// ---- the fixture ----

void setUp(void)
{
    cli_unity_begun();
    s_notice[0] = '\0';
    s_asked[0] = '\0';
    s_space = 0;
    s_enabled = 1;
    s_from = 0u;
    s_conflict = 99u;
    s_choice = CLI_MERGE_OPEN;
    s_ended = 0;
    s_writes = 1;
    s_why = "";
    s_laid = 0;
    s_written = 0;
}

void tearDown(void)
{
}

static int ran(const char *name, const char *word)
{
    const char *const words[1] = {word};
    int answer = -1;
    (void)cli_compare_commands_command(&(CliViewCommandsCfg){
        .name = name, .words = words, .count = (word != EMBED_NULL) ? 1u : 0u, .ran_out = &answer});
    return answer;
}

// ---- the cases ----

void test_the_white_space_turns_and_the_top_row_stays(void)
{
    unsigned int row = 0u;
    TEST_ASSERT_EQUAL_INT(-1, ran("nowhere", EMBED_NULL));
    cli_compare_commands_row(3u);
    TEST_ASSERT_EQUAL_INT(1, ran("diff-space", "off"));
    TEST_ASSERT_FALSE(cli_compare_commands_laid());
    TEST_ASSERT_EQUAL_INT(1, ran("diff-space", EMBED_NULL));
    TEST_ASSERT_TRUE(s_space);
    TEST_ASSERT_EQUAL_UINT(3u, s_from);
    TEST_ASSERT_TRUE(cli_compare_commands_laid());
    TEST_ASSERT_TRUE(cli_compare_commands_row_taken(&row));
    TEST_ASSERT_EQUAL_UINT(5u, row);
    TEST_ASSERT_FALSE(cli_compare_commands_row_taken(&row));
    TEST_ASSERT_EQUAL_INT(1, ran("diff-space", "on"));
    TEST_ASSERT_FALSE(cli_compare_commands_laid());
    s_enabled = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("diff-space", "off"));
    TEST_ASSERT_TRUE(s_space);
}

void test_a_conflict_takes_the_side_that_the_command_names(void)
{
    static const struct
    {
        const char *name;
        unsigned int choice;
    } s_sides[4] = {{"conflict-yours", CLI_MERGE_YOURS},
                    {"conflict-both", CLI_MERGE_BOTH},
                    {"conflict-edit", CLI_MERGE_WRITTEN},
                    {"conflict-theirs", CLI_MERGE_THEIRS}};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, ran(s_sides[at].name, "2"), s_sides[at].name);
        TEST_ASSERT_EQUAL_UINT(1u, s_conflict);
        TEST_ASSERT_EQUAL_UINT_MESSAGE(s_sides[at].choice, s_choice, s_sides[at].name);
    }
    TEST_ASSERT_EQUAL_INT(1, ran("conflict-done", EMBED_NULL));
    TEST_ASSERT_TRUE(s_ended);
}

void test_a_word_that_names_no_conflict_is_refused(void)
{
    static const char *const s_unfit[5] = {EMBED_NULL, "", "0", "3", "1x"};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        s_asked[0] = '\0';
        TEST_ASSERT_EQUAL_INT(0, ran("conflict-yours", s_unfit[at]));
        TEST_ASSERT_EQUAL_STRING("conflict-yours", s_asked);
    }
    TEST_ASSERT_EQUAL_UINT(99u, s_conflict);
}

void test_the_file_that_is_resolved_is_named_once(void)
{
    char path[PATH_MAX_LEN];
    s_writes = 0;
    s_why = "one conflict stays open";
    TEST_ASSERT_EQUAL_INT(0, ran("conflict-resolve", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("one conflict stays open", s_notice);
    s_why = "";
    TEST_ASSERT_EQUAL_INT(0, ran("conflict-resolve", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("merge-view.cannot-resolve"), s_notice);
    TEST_ASSERT_TRUE(s_notice_failed);
    TEST_ASSERT_FALSE(cli_compare_commands_resolved_taken(path));
    // the command writes the file, and the window hears of it once git staged it
    s_writes = 1;
    TEST_ASSERT_EQUAL_INT(1, ran("conflict-resolve", EMBED_NULL));
    TEST_ASSERT_FALSE(cli_compare_commands_step("root"));
    TEST_ASSERT_FALSE(cli_compare_commands_resolved_taken(path));
    // git refuses the stage, and the window reads no file again
    s_git_ended = CLI_MERGE_ENDED_STAGE;
    s_git_done = 0;
    s_why = "the index is locked";
    TEST_ASSERT_TRUE(cli_compare_commands_step("root"));
    TEST_ASSERT_EQUAL_STRING("the index is locked", s_notice);
    TEST_ASSERT_TRUE(s_notice_failed);
    TEST_ASSERT_FALSE(cli_compare_commands_resolved_taken(path));
    s_git_ended = CLI_MERGE_ENDED_STAGE;
    s_git_done = 1;
    s_why = "";
    TEST_ASSERT_TRUE(cli_compare_commands_step("root"));
    TEST_ASSERT_FALSE(s_notice_failed);
    TEST_ASSERT_TRUE(cli_compare_commands_resolved_taken(path));
    TEST_ASSERT_EQUAL_STRING("notes.txt", path);
    TEST_ASSERT_FALSE(cli_compare_commands_resolved_taken(path));
}

void test_a_file_in_conflict_that_git_finds_shows_over_the_editor(void)
{
    (void)cli_view_commands_over_taken();
    s_git_ended = CLI_MERGE_ENDED_FIND;
    s_git_done = 0;
    s_why = "";
    TEST_ASSERT_TRUE(cli_compare_commands_step("root"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("merge-view.no-file-in-conflict"), s_notice);
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_OVER_NONE, cli_view_commands_over_taken());
    s_git_ended = CLI_MERGE_ENDED_FIND;
    s_git_done = 1;
    TEST_ASSERT_TRUE(cli_compare_commands_step("root"));
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_OVER_CONFLICTS, cli_view_commands_over_taken());
}
