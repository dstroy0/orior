// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_git_log.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/git_log.c
//
// Each case makes its own repository of two commits in a folder of the case. The pane lists them at once, or through
// a worker and a later step
#include "includes/develop/editor/document.h"
#include "includes/text/text.h"
#include "ui/cli/src/code/git_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_out[1u << 16u];

static char s_root[PATH_MAX_LEN];

static char s_error[1024];

// git run at the root with the words sent, EMBED_NULL past the last: 1, its output trimmed into s_out, or 0
static int git_run_result(const char *one, const char *two, const char *three, const char *four)
{
    const char *const words[4] = {one, two, three, four};
    unsigned int count = 0u;
    while ((count < 4u) && (words[count] != EMBED_NULL))
    {
        count += 1u;
    }
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    const int run_result = EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = s_root,
                                      .request = words, .count = count, .out = &out, .err_msg = &err_msg);
    (void)mmgr_line_finish(&out);
    return run_result;
}

// a repository made at the folder `name`, its user t
static void repository_created(const char *name)
{
    cli_unity_folder(name, s_root);
    TEST_ASSERT_TRUE(git_run_result("init", "-q", "-b", "main"));
    TEST_ASSERT_TRUE(git_run_result("config", "user.name", "t", EMBED_NULL));
    TEST_ASSERT_TRUE(git_run_result("config", "user.email", "t@t", EMBED_NULL));
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// a repository with a.txt in a commit as `first`, and then in a commit as `second`
static void two_commits_made(const char *name, const char *first, const char *second)
{
    repository_created(name);
    cli_unity_file(s_root, "a.txt", first);
    (void)git_run_result("add", ".", EMBED_NULL, EMBED_NULL);
    (void)git_run_result("commit", "-q", "-m", "first");
    cli_unity_file(s_root, "a.txt", second);
    (void)git_run_result("commit", "-q", "-am", "second");
}

void test_the_log_pane_lists_the_repository_and_its_graph_once_relisted(void)
{
    two_commits_made("log_relist", "one\n", "two\n");
    EMBED_CALL(cli_git_log.relist, CliGitLogCfg, .root = s_root);
    unsigned int count = 0u;
    const char *const repo = EMBED_CALL(cli_git_log.repo, CliGitLogCfg, .root = s_root, .count_out = &count);
    TEST_ASSERT_NOT_NULL(repo);
    TEST_ASSERT_EQUAL_UINT(1u, count);
    CLI_TEST_ASSERT_CONTAINS(": ", repo);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(2u, EMBED_CALL(cli_git_log.rows, CliGitLogCfg, .root = s_root));
}

// the steps of the pane at `now_ms` run until one puts a read of a worker in place, for 20 seconds at most
static int step_placed(unsigned long long now_ms)
{
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    int placed = 0;
    while (!placed && (clock_milliseconds() < until))
    {
        placed = EMBED_CALL(cli_git_log.step, CliGitLogCfg, .root = s_root, .now_ms = now_ms, .on = 1);
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    return placed;
}

void test_a_graph_asked_for_comes_in_a_later_step(void)
{
    EMBED_CALL(cli_git_log.relist, CliGitLogCfg, .root = EMBED_NULL);
    two_commits_made("log_asked", "one\n", "two\n");
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_git_log.rows, CliGitLogCfg, .root = s_root));
    EMBED_CALL(cli_git_log.ask, CliGitLogCfg, .root = s_root);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_git_log.step, CliGitLogCfg, .root = s_root, .now_ms = 1ULL, .on = 1));
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_git_log.rows, CliGitLogCfg, .root = s_root));
    TEST_ASSERT_TRUE(step_placed(1ULL));
    TEST_ASSERT_EQUAL_UINT(3u, EMBED_CALL(cli_git_log.rows, CliGitLogCfg, .root = s_root));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_git_log.step, CliGitLogCfg, .root = s_root, .now_ms = 2ULL, .on = 1));
    // with no tree the list empties at once
    EMBED_CALL(cli_git_log.ask, CliGitLogCfg, .root = EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_git_log.rows, CliGitLogCfg, .root = s_root));
}

void test_a_query_typed_while_a_worker_reads_lists_what_it_finds(void)
{
    two_commits_made("log_typed", "one\n", "two\n");
    EMBED_CALL(cli_git_log.relist, CliGitLogCfg, .root = s_root);
    EMBED_CALL(cli_git_log.ask, CliGitLogCfg, .root = s_root);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_git_log.step, CliGitLogCfg, .root = s_root, .now_ms = 1000ULL, .on = 1));
    EMBED_CALL(cli_git_log.type, CliGitLogCfg, .text = "second", .size = 6ULL, .now_ms = 1000ULL);
    // the clock of the rest starts nothing while the worker reads, whose end wakes the window
    TEST_ASSERT_EQUAL_UINT64(0ULL, EMBED_CALL(cli_git_log.deadline_ms, CliGitLogCfg, .at = 0u));
    TEST_ASSERT_TRUE(step_placed(1000ULL + CLI_GIT_LOG_REST_MS));
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_CALL(cli_git_log.rows, CliGitLogCfg, .root = s_root));
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        (void)EMBED_CALL(cli_git_log.key, CliGitLogCfg, .name = "Backspace", .now_ms = 2000ULL);
    }
    EMBED_CALL(cli_git_log.relist, CliGitLogCfg, .root = EMBED_NULL);
}
