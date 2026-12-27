// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_pane_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/pane_commands.c
//
// The source compiles here with stand-ins for git, the search, the problems, the plugins, the tests and the builds.
// Thus no case commits, pulls, pushes or starts a run. A case reads the calls that the commands make, in their order,
// and the notice of each
#include "includes/develop/servers/servers.h"
#include "includes/program/command_line/command_line.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/builds/builds.h"
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/command_line/pane_commands.h"
#include "ui/cli/src/command_line/save_commands.h"
#include "ui/cli/src/editor/files.h"
#include "ui/cli/src/scripts/scripts.h"
#include "ui/cli/src/tests/testing.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the calls made, each a word with a space before it
static char s_calls[512];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls),
                       cellul.len(&(CatenaFinitaCfg){.src = s_calls, .cap = EMBED_SIZEOF(s_calls)})};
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

// the act that a command began, 0 for none
static unsigned int s_act;

static int act_given(const CliGitChangesCfg *args)
{
    if ((args->which == CLI_CHANGES_ROLLBACK) && !s_armed)
    {
        s_armed = 1;
        return CLI_CHANGES_ACT_ARMED;
    }
    if (s_act != 0u)
    {
        s_refusal = "git still runs";
        return CLI_CHANGES_ACT_REFUSED;
    }
    called((args->which == CLI_CHANGES_COMMIT)        ? "commit"
           : (args->which == CLI_CHANGES_COMMIT_PUSH) ? "commit-push"
           : (args->which == CLI_CHANGES_PULL)        ? "pull"
           : (args->which == CLI_CHANGES_PUSH)        ? "push"
                                                      : "rollback");
    s_act = args->which;
    return CLI_CHANGES_ACT_BEGUN;
}

static int acted_given(const CliGitChangesCfg *args)
{
    const unsigned int which = s_act;
    s_act = 0u;
    *args->which_out = which;
    return (which == 0u) ? CLI_CHANGES_ACTED_NONE : (s_takes ? CLI_CHANGES_ACTED_DONE : CLI_CHANGES_ACTED_REFUSED);
}

// the first files of the three, as many as the commit takes
static int acted_file_given(const CliGitChangesCfg *args)
{
    static const char *const s_paths[3] = {"a.c", "b.c", "c.c"};
    if (args->at >= s_taken)
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->text_out, .src = s_paths[args->at], .cap = PATH_MAX_LEN});
    return 1;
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

static unsigned long long refusal_given(const CliGitChangesCfg *args)
{
    if (args->text_out != EMBED_NULL)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->text_out, .src = s_refusal, .cap = CLI_CHANGES_REFUSAL_MAX});
    }
    return cellul.len(&(CatenaFinitaCfg){.src = s_refusal, .cap = CLI_CHANGES_REFUSAL_MAX});
}

static unsigned int s_option;

static void option_given(const CliSearchPaneCfg *args)
{
    s_option = args->which;
    called("search");
}

static void repository_given(const CliGitLogCfg *args)
{
    TEST_ASSERT_EQUAL_UINT(CLI_GIT_LOG_REPO, args->which);
    TEST_ASSERT_EQUAL_STRING("tree", args->root);
    called("repository");
}

static void check_given(const ServersProblemsCfg *args)
{
    TEST_ASSERT_EQUAL_STRING("tree", args->root);
    called("check");
}

// the plugins have two panels, and the panel on display has one tab and one action
static unsigned int panels_given(void)
{
    return 2u;
}

static void choose_given(const CliScriptsPanelsCfg *args)
{
    called((args->at == 0u) ? "panel-0" : "panel-1");
}

static int press_given(const CliScriptsPanelsCfg *args)
{
    if (args->at != 0u)
    {
        return 0;
    }
    called((args->source == CLI_SCRIPTS_PRESS_TAB) ? "tab" : "action");
    return 1;
}

static int run_given(const CliTestsPaneCfg *args)
{
    TEST_ASSERT_EQUAL_STRING("tree", args->root);
    called(args->failed ? "rerun" : (args->cover ? "cover" : "run"));
    return s_takes;
}

static void stop_given(const CliTestsPaneCfg *args)
{
    (void)args;
    called("stop");
}

static int s_parallel_on;

static int parallel_given(const CliTestsPaneCfg *args)
{
    (void)args;
    return s_parallel_on;
}

static void parallel_set_given(const CliTestsPaneCfg *args)
{
    s_parallel_on = args->on;
}

static int snapshots_given(const CliBuildsPathRootCfg *args)
{
    TEST_ASSERT_EQUAL_STRING("tree", args->root);
    called("snapshots");
    if (!s_takes)
    {
        mmgr_line_put(args->err_msg, s_refusal);
    }
    return s_takes;
}

static char s_notice[ERR_MSG_MAX_LEN];
static int s_failed;

static void notice_given(const NoticesCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_notice, .src = args->text, .cap = EMBED_SIZEOF(s_notice)});
    s_failed = args->failed;
}

static int save_all_given(int rested)
{
    called(rested ? "save-rested" : "save-all");
    return 1;
}

static void reread_given(void *context, const char *path)
{
    TEST_ASSERT_EQUAL_PTR(s_calls, context);
    called(path);
}

static const CliChangesNs s_test_changes = {.act = act_given,
                                            .acted = acted_given,
                                            .acted_file = acted_file_given,
                                            .ask = read_given,
                                            .files = files_given,
                                            .taken = taken_given,
                                            .take_all = take_all_given,
                                            .refusal = refusal_given};
static const CliSearchPaneNs s_test_search = {.option = option_given};
static const CliGitLogNs s_test_log = {.option = repository_given};
static const CliTestsPaneNs s_test_tests = {
    .run = run_given, .stop = stop_given, .parallel = parallel_given, .parallel_set = parallel_set_given};
static const CliBuildsPathRootNs s_test_builds = {.build_snapshots_update = snapshots_given};
static const CliScriptsPanelsNs s_test_panels = {.choose = choose_given, .press = press_given};

#define cli_changes s_test_changes
#define cli_search_pane s_test_search
#define notice_post notice_given
#define cli_save_commands_all save_all_given
#define cli_git_log s_test_log
#define cli_tests_pane s_test_tests
#define cli_builds_path_root s_test_builds
#define cli_scripts_panels s_test_panels
#define cli_scripts_panels_count panels_given
#define servers_problems_check check_given
#include "ui/cli/src/command_line/pane_commands.c"
#undef cli_changes
#undef cli_search_pane
#undef notice_post
#undef cli_save_commands_all
#undef cli_git_log
#undef cli_tests_pane
#undef cli_builds_path_root
#undef cli_scripts_panels
#undef cli_scripts_panels_count
#undef servers_problems_check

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
    s_act = 0u;
    EMBED_CALL(cli_pane_commands.views, CliPaneCommandsCfg, .file_reread = reread_given, .context = s_calls);
}

void tearDown(void)
{
}

// what the command `name` gave with its first word `word`, EMBED_NULL for none. -1 where no pane has a command of the
// name
static int ran_with(const char *name, const char *word)
{
    int answer = -1;
    const char *const words[1] = {word};
    (void)cli_pane_commands_command(&(CliViewCommandsCfg){.name = name,
                                                          .words = words,
                                                          .count = (word != EMBED_NULL) ? 1u : 0u,
                                                          .root = "tree",
                                                          .now_ms = 1000ULL,
                                                          .ran_out = &answer});
    return answer;
}

// what the command `name` gave with no word
static int ran(const char *name)
{
    return ran_with(name, EMBED_NULL);
}

void test_a_commit_saves_the_views_first_and_a_notice_says_what_came_of_it(void)
{
    TEST_ASSERT_FALSE(cli_pane_commands_step());
    TEST_ASSERT_EQUAL_INT(1, ran("commit"));
    TEST_ASSERT_EQUAL_STRING(" save-all commit", s_calls);
    // the notice comes with the end of the act
    TEST_ASSERT_EQUAL_STRING("", s_notice);
    TEST_ASSERT_TRUE(cli_pane_commands_step());
    TEST_ASSERT_EQUAL_STRING(command_line_message("changes.committed"), s_notice);
    TEST_ASSERT_FALSE(cli_pane_commands_step());
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, ran("commit-push"));
    TEST_ASSERT_EQUAL_STRING(" save-all commit-push", s_calls);
    TEST_ASSERT_TRUE(cli_pane_commands_step());
    TEST_ASSERT_EQUAL_STRING(command_line_message("changes.committed-pushed"), s_notice);
    TEST_ASSERT_FALSE(s_failed);
    // the first line of a refusal is the notice of a failure
    s_takes = 0;
    s_refusal = "nothing to commit\nmore of it";
    TEST_ASSERT_EQUAL_INT(1, ran("commit"));
    TEST_ASSERT_TRUE(cli_pane_commands_step());
    TEST_ASSERT_EQUAL_STRING("nothing to commit", s_notice);
    TEST_ASSERT_TRUE(s_failed);
}

void test_a_pull_and_a_push_say_what_came_of_them(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("pull"));
    // one act goes on at a time
    TEST_ASSERT_EQUAL_INT(0, ran("push"));
    TEST_ASSERT_EQUAL_STRING("git still runs", s_notice);
    s_refusal = "";
    TEST_ASSERT_TRUE(cli_pane_commands_step());
    TEST_ASSERT_EQUAL_STRING(command_line_message("changes.pulled"), s_notice);
    TEST_ASSERT_EQUAL_INT(1, ran("push"));
    TEST_ASSERT_TRUE(cli_pane_commands_step());
    TEST_ASSERT_EQUAL_STRING(command_line_message("changes.pushed"), s_notice);
    TEST_ASSERT_EQUAL_STRING(" pull push", s_calls);
    s_takes = 0;
    s_refusal = "no remote";
    TEST_ASSERT_EQUAL_INT(1, ran("pull"));
    TEST_ASSERT_TRUE(cli_pane_commands_step());
    TEST_ASSERT_EQUAL_STRING("no remote", s_notice);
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
    TEST_ASSERT_TRUE(cli_pane_commands_step());
    TEST_ASSERT_EQUAL_STRING(" rollback a.c b.c", s_calls);
    TEST_ASSERT_TRUE(
        cellul.has(&(CatenaFinitaCfg){.src = s_notice, .cap = EMBED_SIZEOF(s_notice), .other = "2", .other_cap = 1u}));
    TEST_ASSERT_FALSE(s_failed);
    // git refused a file
    s_refusal = "cannot restore b.c";
    TEST_ASSERT_EQUAL_INT(1, ran("rollback"));
    TEST_ASSERT_TRUE(cli_pane_commands_step());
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
    TEST_ASSERT_EQUAL_STRING(
        "commit-push", EMBED_CALL(cli_pane_commands.changes, CliPaneCommandsCfg, .which = CLI_CHANGES_COMMIT_PUSH));
    TEST_ASSERT_EQUAL_STRING("", EMBED_CALL(cli_pane_commands.changes, CliPaneCommandsCfg, .which = CLI_CHANGES_FIELD));
    TEST_ASSERT_EQUAL_STRING("", EMBED_CALL(cli_pane_commands.search, CliPaneCommandsCfg, .which = CLI_SEARCH_FIELD));
    TEST_ASSERT_EQUAL_INT(-1, ran("no-such-command"));
}

void test_the_repository_moves_on_and_the_check_of_the_tree_starts(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("repository-picker"));
    TEST_ASSERT_EQUAL_INT(1, ran("check-project"));
    TEST_ASSERT_EQUAL_STRING(" repository check", s_calls);
    TEST_ASSERT_EQUAL_STRING("repository-picker",
                             EMBED_CALL(cli_pane_commands.git, CliPaneCommandsCfg, .which = CLI_GIT_LOG_REPO));
    TEST_ASSERT_EQUAL_STRING("", EMBED_CALL(cli_pane_commands.git, CliPaneCommandsCfg, .which = CLI_GIT_LOG_FIELD));
}

void test_a_button_of_the_plugins_runs_its_command_with_its_number(void)
{
    static const unsigned int s_buttons[3] = {CLI_PANE_PANELS_VIEW, CLI_PANE_PANELS_TAB, CLI_PANE_PANELS_ACTION};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        const char *const name = EMBED_CALL(cli_pane_commands.panels, CliPaneCommandsCfg, .which = s_buttons[at]);
        TEST_ASSERT_EQUAL_INT(1, ran_with(name, "0"));
        // a word that is not a number, and a number that the plugins have not
        TEST_ASSERT_EQUAL_INT(0, ran_with(name, "x"));
        TEST_ASSERT_EQUAL_INT(0, ran_with(name, "1x"));
        TEST_ASSERT_EQUAL_INT(0, ran_with(name, ""));
        TEST_ASSERT_EQUAL_INT(0, ran_with(name, "2"));
        TEST_ASSERT_EQUAL_INT(0, ran_with(name, "99"));
    }
    TEST_ASSERT_EQUAL_STRING(" panel-0 tab action", s_calls);
    TEST_ASSERT_EQUAL_INT(1, ran_with("open-view", "1"));
    TEST_ASSERT_EQUAL_STRING(" panel-0 tab action panel-1", s_calls);
}

void test_a_command_of_the_plugins_with_no_number_asks_a_person_for_it(void)
{
    (void)cli_view_commands_question_taken();
    EMBED_CALL(cli_view_commands.person, CliViewCommandsCfg, .on = 1);
    TEST_ASSERT_EQUAL_INT(1, ran("open-view"));
    EMBED_CALL(cli_view_commands.person, CliViewCommandsCfg, .on = 0);
    const CliViewQuestion *const question = cli_view_commands_question_taken();
    TEST_ASSERT_NOT_NULL(question);
    TEST_ASSERT_EQUAL_STRING("open-view", question->command);
    // a command that no person chose asks nothing
    TEST_ASSERT_EQUAL_INT(0, ran("open-view"));
    TEST_ASSERT_NULL(cli_view_commands_question_taken());
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_a_run_of_the_tests_saves_the_views_first(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("run-tests"));
    TEST_ASSERT_EQUAL_INT(1, ran("cover-tests"));
    TEST_ASSERT_EQUAL_INT(1, ran("rerun-failed-tests"));
    TEST_ASSERT_EQUAL_INT(1, ran("cancel-test-run"));
    TEST_ASSERT_EQUAL_STRING(" save-all run save-all cover save-all rerun stop", s_calls);
    // a run that does not start is a refusal, and a tree with no failed test is not
    s_takes = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("run-tests"));
    TEST_ASSERT_EQUAL_INT(1, ran("rerun-failed-tests"));
}

void test_the_spread_of_a_run_turns_by_its_word_or_to_the_other_state(void)
{
    s_parallel_on = 0;
    TEST_ASSERT_EQUAL_INT(1, ran_with("parallel-tests", "on"));
    TEST_ASSERT_TRUE(s_parallel_on);
    TEST_ASSERT_EQUAL_INT(1, ran_with("parallel-tests", "on"));
    TEST_ASSERT_TRUE(s_parallel_on);
    TEST_ASSERT_EQUAL_INT(1, ran("parallel-tests"));
    TEST_ASSERT_FALSE(s_parallel_on);
    TEST_ASSERT_EQUAL_INT(1, ran_with("parallel-tests", "off"));
    TEST_ASSERT_FALSE(s_parallel_on);
}

void test_each_button_of_the_tests_has_the_name_of_its_command(void)
{
    static const unsigned int s_actions[5] = {CLI_TESTS_RUN, CLI_TESTS_COVER, CLI_TESTS_RUN_FAILED, CLI_TESTS_STOP,
                                              CLI_TESTS_PARALLEL};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(1, ran(EMBED_CALL(cli_pane_commands.tests, CliPaneCommandsCfg, .which = s_actions[at])));
    }
    TEST_ASSERT_EQUAL_STRING(" save-all run save-all cover save-all rerun stop", s_calls);
    TEST_ASSERT_EQUAL_STRING("", EMBED_CALL(cli_pane_commands.tests, CliPaneCommandsCfg, .which = 0u));
}

void test_an_update_of_the_snapshots_that_does_not_start_says_why(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("update-snapshots"));
    TEST_ASSERT_EQUAL_STRING("", s_notice);
    s_takes = 0;
    s_refusal = "an update runs";
    TEST_ASSERT_EQUAL_INT(0, ran("update-snapshots"));
    TEST_ASSERT_EQUAL_STRING("an update runs", s_notice);
    TEST_ASSERT_TRUE(s_failed);
}
