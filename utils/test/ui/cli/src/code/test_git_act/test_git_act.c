// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_git_act.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/git_act.c
//
// Each case makes its own repository in a folder of the case, and git runs there alone. The commits, the pulls and the
// pushes of the changes have their cases in test_git_changes.c
#include "ui/cli/src/code/git_act.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_repo[PATH_MAX_LEN];

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("git_act", s_repo);
    const char *const init[2] = {"init", "-q"};
    cli_unity_git(s_repo, init, 2u);
}

void tearDown(void)
{
}

// the end of the act in the time of a case
static int act_ended(void)
{
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    int ended = 0;
    while (!ended && (clock_milliseconds() < until))
    {
        ended = cli_git_act_ended();
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    return ended;
}

void test_the_words_of_an_act_read_back_past_a_long_message(void)
{
    // a message longer than a path
    static char s_message[3u * PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = s_message, .val = 'm', .bytes = EMBED_SIZEOF(s_message) - 1u});
    s_message[EMBED_SIZEOF(s_message) - 1u] = '\0';
    const char *const paths[3] = {"one.txt", "sub/two.txt", "three.txt"};
    TEST_ASSERT_TRUE(cli_git_act_begin(&(CliGitActCfg){
        .root = s_repo, .which = CLI_CHANGES_ROLLBACK, .message = s_message, .paths = paths, .whole = 3u}));
    TEST_ASSERT_TRUE(cli_git_act_going());
    // one act goes on at a time
    TEST_ASSERT_FALSE(cli_git_act_begin(&(CliGitActCfg){.root = s_repo, .which = CLI_CHANGES_PULL}));
    TEST_ASSERT_TRUE(act_ended());
    TEST_ASSERT_FALSE(cli_git_act_going());
    TEST_ASSERT_FALSE(cli_git_act_ended());
    TEST_ASSERT_EQUAL_UINT(CLI_CHANGES_ROLLBACK, cli_git_act_which());
    TEST_ASSERT_TRUE(cli_git_act_message_is(s_message));
    TEST_ASSERT_FALSE(cli_git_act_message_is("m"));
    char path[PATH_MAX_LEN];
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        TEST_ASSERT_TRUE(cli_git_act_file(at, path));
        TEST_ASSERT_EQUAL_STRING(paths[at], path);
    }
    TEST_ASSERT_FALSE(cli_git_act_file(3u, path));
    // the repository has none of the files, and each refusal is a line
    TEST_ASSERT_TRUE(cli_git_act_done());
    unsigned long long length = 0ULL;
    const char *const why = cli_git_act_why(&length);
    TEST_ASSERT_EQUAL_UINT64(CLI_UNITY_LENGTH(why), length);
    CLI_TEST_ASSERT_CONTAINS("\n", why);
}

void test_a_commit_takes_a_part_with_its_own_text(void)
{
    const char *const name[3] = {"config", "user.name", "t"};
    const char *const email[3] = {"config", "user.email", "t@t"};
    const char *const add[2] = {"add", "-A"};
    const char *const first[4] = {"commit", "-q", "-m", "first"};
    cli_unity_git(s_repo, name, 3u);
    cli_unity_git(s_repo, email, 3u);
    cli_unity_file(s_repo, "a.txt", "one\n");
    cli_unity_file(s_repo, "b.txt", "two\n");
    cli_unity_git(s_repo, add, 2u);
    cli_unity_git(s_repo, first, 4u);
    cli_unity_file(s_repo, "a.txt", "one\nin\nout\n");
    cli_unity_file(s_repo, "b.txt", "TWO\n");
    const char *const paths[1] = {"b.txt"};
    const CliGitPart parts[1] = {{"a.txt", "one\nin\n", 7ULL}};
    TEST_ASSERT_TRUE(cli_git_act_begin(&(CliGitActCfg){.root = s_repo,
                                                       .which = CLI_CHANGES_COMMIT,
                                                       .message = "in part",
                                                       .paths = paths,
                                                       .whole = 1u,
                                                       .parts = parts,
                                                       .part_count = 1u}));
    TEST_ASSERT_TRUE(act_ended());
    unsigned long long length = 0ULL;
    TEST_ASSERT_TRUE_MESSAGE(cli_git_act_done(), cli_git_act_why(&length));
    static char s_text[256];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea out = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const char *const show[2] = {"show", "HEAD:a.txt"};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = s_repo,
                                .request = show, .count = 2u, .out = &out, .err_msg = &err_msg));
    (void)mmgr_line_finish(&out);
    CLI_TEST_ASSERT_CONTAINS("in", s_text);
    CLI_TEST_ASSERT_NOT_CONTAINS("out", s_text);
}

void test_an_act_that_git_refuses_says_why(void)
{
    TEST_ASSERT_TRUE(cli_git_act_begin(&(CliGitActCfg){.root = s_repo, .which = CLI_CHANGES_PUSH}));
    TEST_ASSERT_TRUE(act_ended());
    TEST_ASSERT_FALSE(cli_git_act_done());
    unsigned long long length = 0ULL;
    TEST_ASSERT_TRUE(cli_git_act_why(&length)[0] != '\0');
    TEST_ASSERT_NOT_EQUAL(0ULL, length);
}
