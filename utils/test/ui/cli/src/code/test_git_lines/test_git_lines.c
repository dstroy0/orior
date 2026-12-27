// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_git_lines.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/git_lines.c
//
// Its cases come from the first suite test_git_history.
//
// test_git_history.c: a commit lists the files it changed and a search finds it; each line has the commit that last
// changed it; each repository of a tree tracks its own changes and commits; and changes are stashed and restored, and a
// commit is cherry-picked from another branch
#include "ui/cli/src/code/git.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliLineHistory s_lines;

static char s_out[1u << 16u];

static char s_error[1024];

static int s_lines_created;

static char s_lines_sub[PATH_MAX_LEN];

static char s_lines_first[NAME_MAX_LEN];

// git run at `root` with the words sent, EMBED_NULL past the last: 1, its output trimmed into s_out, or 0
static int git_run_result(const char *root, const char *one, const char *two, const char *three, const char *four)
{
    const char *const words[4] = {one, two, three, four};
    unsigned int count = 0u;
    while ((count < 4u) && (words[count] != EMBED_NULL))
    {
        count += 1u;
    }
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    const int run_result = EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = root,
                                      .request = words, .count = count, .out = &out, .err_msg = &err_msg);
    (void)mmgr_line_finish(&out);
    return run_result;
}

// a repository made at `root` on `branch`, its user `user`, and `file` with `text` as its first commit
static void repository_started(const char *root, const char *branch, const char *user, const char *file,
                               const char *text)
{
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = root);
    TEST_ASSERT_TRUE(git_run_result(root, "init", "-q", "-b", branch));
    TEST_ASSERT_TRUE(git_run_result(root, "config", "user.name", user, EMBED_NULL));
    TEST_ASSERT_TRUE(git_run_result(root, "config", "user.email", "t@t", EMBED_NULL));
    TEST_ASSERT_TRUE(git_run_result(root, "config", "commit.gpgsign", "false", EMBED_NULL));
    if (file != EMBED_NULL)
    {
        cli_unity_file(root, file, text);
        (void)git_run_result(root, "add", file, EMBED_NULL, EMBED_NULL);
        (void)git_run_result(root, "commit", "-q", "-m", "first");
    }
}

// `text` copied into `out`, with room for `capacity`
static void text_stored(char *out, unsigned long long capacity, const char *text)
{
    VerbaLinea line = {out, capacity, 0ULL};
    mmgr_line_put(&line, text);
    (void)mmgr_line_finish(&line);
}

// a file of two commits in a sub-folder of a repository, made once for the process
static void lines_created(void)
{
    char base[PATH_MAX_LEN];
    if (s_lines_created)
    {
        return;
    }
    s_lines_created = 1;
    cli_unity_folder("git_lines", base);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = "sub", .joined = s_lines_sub);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_lines_sub);
    repository_started(base, "main", "Grace", EMBED_NULL, EMBED_NULL);
    cli_unity_file(s_lines_sub, "a.txt", "one\ntwo\n");
    (void)git_run_result(base, "add", ".", EMBED_NULL, EMBED_NULL);
    (void)git_run_result(base, "commit", "-q", "-m", "first");
    cli_unity_file(s_lines_sub, "a.txt", "one\nsecond\n");
    (void)git_run_result(base, "commit", "-q", "-am", "second");
    (void)git_run_result(base, "rev-parse", "HEAD~1", EMBED_NULL, EMBED_NULL);
    text_stored(s_lines_first, EMBED_SIZEOF(s_lines_first), s_out);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_file_git_does_not_have_is_refused(void)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    lines_created();
    g_platform_guard->buf_release(s_lines.text.bytes, g_git_owner);
    s_lines.text.bytes = EMBED_NULL;
    s_lines.text.used = 0ULL;
    s_lines.text.capacity = 0ULL;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_git_length.line_history, CliGitLengthCfg, .root = s_lines_sub,
                                 .file = "missing.txt", .text_text = "", .length = 0ULL,
                                 .found_line_history_pointer = &s_lines, .err_msg = &err_msg));
}
