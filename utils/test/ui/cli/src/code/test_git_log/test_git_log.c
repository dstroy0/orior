// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_git_log.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/git_log.c
//
// Its cases come from the first suite test_git.
//
// test_git.c: a clone is named as git names it, a partly staged file commits that part alone, a branch is made,
// switched to, renamed, merged and deleted, a merged branch has its own column and joins where it began, a repository
// owns the deepest folder that contains a path, and each status has one character
#include "ui/cli/src/code/git_internal.h"
#include "ui/cli/src/editor/document.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_out[1u << 16u];

static char s_root[CLI_PATH_MAX_LEN];

static char s_error[1024];

// git run at the root with the words sent, NULL past the last: 1, its output trimmed into s_out, or 0
static int git_run_result(const char *one, const char *two, const char *three, const char *four)
{
    const char *const words[4] = {one, two, three, four};
    unsigned int count = 0u;
    while ((count < 4u) && (words[count] != NULL))
    {
        count += 1u;
    }
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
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
    TEST_ASSERT_TRUE(git_run_result("config", "user.name", "t", NULL));
    TEST_ASSERT_TRUE(git_run_result("config", "user.email", "t@t", NULL));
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
    (void)git_run_result("add", ".", NULL, NULL);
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
