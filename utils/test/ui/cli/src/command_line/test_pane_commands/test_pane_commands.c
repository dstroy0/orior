// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_pane_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/pane_commands.c
//
// The source compiles here with stand-ins for the changes of git and for the search. Thus no case commits, pulls or
// pushes. A case reads the calls that the commands make, in their order, and the notice of each
#include "includes/command_line/command_line.h"
#include "includes/messages/messages.h"
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/command_line/pane_commands.h"
#include "ui/cli/src/editor/files.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the calls made, each a word with a space before it
static char s_calls[512];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, sizeof(s_calls), cellul.len(&(CatenaFinitaCfg){.src = s_calls, .cap = sizeof(s_calls)})};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// whether git takes what a command asks, and the text of its refusal
static int s_takes;
static const char *s_refusal;
// how many files the commit takes, of three, and whether the roll back waits for its second run
static unsigned int s_taken;
static int s_armed;

static int commit_given(const CliGitChangesCfg *args)
{
    called(args->push ? "commit-push" : "commit");
    return s_takes;
}

static int pull_given(const CliGitChangesCfg *args)
{
    (void)args;
    called("pull");
    return s_takes;
}

static int push_given(const CliGitChangesCfg *args)
{
    (void)args;
    called("push");
    return s_takes;
}

static void read_given(const CliGitChangesCfg *args)
{
    (void)args;
    called("read");
}

static unsigned int files_given(const CliGitChangesCfg *args)
{
    (void)args;
    return 3u;
}

static unsigned int taken_given(const CliGitChangesCfg *args)
{
    (void)args;
    return s_taken;
}

static void take_all_given(const CliGitChangesCfg *args)
{
    called(args->on ? "take-all" : "take-none");
}

static int rollback_given(const CliGitChangesCfg *args)
{
    (void)args;
    const int rolls = s_armed && (s_taken != 0u);
    s_armed = 1;
    return rolls;
}

// the row of a file for each of the three, with the first ones taken
static int row_given(const CliGitChangesCfg *args)
{
    static const char *const s_paths[3] = {"a.c", "b.c", "c.c"};
    args->row->type = CLI_CHANGES_ROW_FILE;
    args->row->taken = args->at < s_taken;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->row->path, .src = s_paths[args->at], .cap = PATH_MAX_LEN});
    return 1;
}

static unsigned long long refusal_given(const CliGitChangesCfg *args)
{
    if (args->text_out != NULL)
    {
        (void)cellul.copy(
            &(CatenaFinitaCfg){.dst = args->text_out, .src = s_refusal, .cap = CLI_CHANGES_REFUSAL_MAX});
    }
    return cellul.len(&(CatenaFinitaCfg){.src = s_refusal, .cap = CLI_CHANGES_REFUSAL_MAX});
}

static unsigned int s_option;

static void option_given(const CliSearchPaneCfg *args)
{
    s_option = args->which;
    called("search");
}

static char s_notice[ERR_MSG_MAX_LEN];
static int s_failed;

static void notice_given(const NoticesCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_notice, .src = args->text, .cap = sizeof(s_notice)});
    s_failed = args->failed;
}

static void save_all_given(void *context)
{
    TEST_ASSERT_EQUAL_PTR(s_calls, context);
    called("save-all");
}

static void reread_given(void *context, const char *path)
{
    TEST_ASSERT_EQUAL_PTR(s_calls, context);
    called(path);
}

static const CliChangesNs s_test_changes = {.commit = commit_given,
                                            .pull = pull_given,
                                            .push = push_given,
                                            .read = read_given,
                                            .rows = files_given,
                                            .files = files_given,
                                            .row = row_given,
                                            .taken = taken_given,
                                            .take_all = take_all_given,
                                            .refusal = refusal_given,
                                            .rollback = rollback_given};
static const CliSearchPaneNs s_test_search = {.option = option_given};

#define cli_changes s_test_changes
#define cli_search_pane s_test_search
#define notice_post notice_given
#include "ui/cli/src/command_line/pane_commands.c"
#undef cli_changes
#undef cli_search_pane
#undef notice_post

void setUp(void)
{
    cli_unity_begun();
    s_calls[0] = '\0';
    s_notice[0] = '\0';
    s_failed = 0;
    s_takes = 1;
    s_refusal = "";
    s_taken = 2u;
    s_armed = 0;
    EMBED_CALL(cli_pane_commands.views, CliPaneCommandsCfg, .save_all = save_all_given, .file_reread = reread_given,
               .context = s_calls);
}

void tearDown(void)
{
}

// what the command `name` gave, -1 where no pane has a command of the name
static int ran(const char *name)
{
    int answer = -1;
    (void)cli_pane_commands_command(
        &(CliViewCommandsCfg){.name = name, .root = "tree", .now_ms = 1000ULL, .ran_out = &answer});
    return answer;
}

void test_a_commit_saves_the_views_first_and_a_notice_says_what_came_of_it(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("commit"));
    TEST_ASSERT_EQUAL_STRING(" save-all commit", s_calls);
    TEST_ASSERT_EQUAL_STRING(command_line_message("changes.committed"), s_notice);
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, ran("commit-push"));
    TEST_ASSERT_EQUAL_STRING(" save-all commit-push", s_calls);
    TEST_ASSERT_EQUAL_STRING(command_line_message("changes.committed-pushed"), s_notice);
    TEST_ASSERT_FALSE(s_failed);
    // the first line of a refusal is the notice of a failure
    s_takes = 0;
    s_refusal = "nothing to commit\nmore of it";
    TEST_ASSERT_EQUAL_INT(0, ran("commit"));
    TEST_ASSERT_EQUAL_STRING("nothing to commit", s_notice);
    TEST_ASSERT_TRUE(s_failed);
    // a program with no views has none to save
    EMBED_CALL(cli_pane_commands.views, CliPaneCommandsCfg, .context = NULL);
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(0, ran("commit"));
    TEST_ASSERT_EQUAL_STRING(" commit", s_calls);
}

void test_a_pull_and_a_push_say_what_came_of_them(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("pull"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("changes.pulled"), s_notice);
    TEST_ASSERT_EQUAL_INT(1, ran("push"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("changes.pushed"), s_notice);
    TEST_ASSERT_EQUAL_STRING(" pull push", s_calls);
    s_takes = 0;
    s_refusal = "no remote";
    TEST_ASSERT_EQUAL_INT(0, ran("pull"));
    TEST_ASSERT_EQUAL_STRING("no remote", s_notice);
    TEST_ASSERT_EQUAL_INT(0, ran("push"));
    // a row of the console with the name of a command of a pane is not that command
    int answer = -1;
    TEST_ASSERT_FALSE(cli_pane_commands_command(
        &(CliViewCommandsCfg){.name = "pull", .root = "tree", .ran_out = &answer, .console = 1}));
    TEST_ASSERT_EQUAL_INT(-1, answer);
}

void test_a_roll_back_waits_for_its_second_run_and_reads_the_views_again(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("rollback"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("changes.armed"), s_notice);
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    TEST_ASSERT_EQUAL_INT(1, ran("rollback"));
    TEST_ASSERT_EQUAL_STRING(" a.c b.c read", s_calls);
    TEST_ASSERT_TRUE(
        cellul.has(&(CatenaFinitaCfg){.src = s_notice, .cap = sizeof(s_notice), .other = "2", .other_cap = 1u}));
    TEST_ASSERT_FALSE(s_failed);
    // git refused a file
    s_refusal = "cannot restore b.c";
    TEST_ASSERT_EQUAL_INT(0, ran("rollback"));
    TEST_ASSERT_EQUAL_STRING("cannot restore b.c", s_notice);
    // with no file taken there is no roll back to wait for
    s_taken = 0u;
    s_armed = 0;
    s_notice[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, ran("rollback"));
    TEST_ASSERT_EQUAL_STRING("", s_notice);
}

void test_the_commit_takes_each_file_or_none_and_the_changes_read_again(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("take-all"));
    s_taken = 3u;
    TEST_ASSERT_EQUAL_INT(1, ran("take-all"));
    TEST_ASSERT_EQUAL_INT(1, ran("refresh-changes"));
    TEST_ASSERT_EQUAL_STRING(" take-all take-none read", s_calls);
}

void test_each_choice_of_the_search_turns_by_its_command_and_a_button_has_the_name(void)
{
    static const unsigned int s_choices[5] = {CLI_SEARCH_CASE, CLI_SEARCH_WORD, CLI_SEARCH_REGEX, CLI_SEARCH_SHAPE,
                                              CLI_SEARCH_SET};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        s_option = 0u;
        TEST_ASSERT_EQUAL_INT(1, ran(EMBED_CALL(cli_pane_commands.search, CliPaneCommandsCfg, .which = s_choices[at])));
        TEST_ASSERT_EQUAL_UINT(s_choices[at], s_option);
    }
    TEST_ASSERT_EQUAL_STRING("commit-push",
                             EMBED_CALL(cli_pane_commands.changes, CliPaneCommandsCfg, .which = CLI_CHANGES_COMMIT_PUSH));
    TEST_ASSERT_EQUAL_STRING("", EMBED_CALL(cli_pane_commands.changes, CliPaneCommandsCfg, .which = CLI_CHANGES_FIELD));
    TEST_ASSERT_EQUAL_STRING("", EMBED_CALL(cli_pane_commands.search, CliPaneCommandsCfg, .which = CLI_SEARCH_FIELD));
    TEST_ASSERT_EQUAL_INT(-1, ran("save"));
}
