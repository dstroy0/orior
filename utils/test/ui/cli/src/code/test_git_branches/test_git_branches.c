// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_git_branches.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/git_branches.c
//
// Its cases come from the first suites test_git and test_git_history.
//
// test_git.c: a clone is named as git names it, a partly staged file commits that part alone, a branch is made,
// switched to, renamed, merged and deleted, a merged branch has its own column and joins where it began, a repository
// owns the deepest folder that contains a path, and each status has one character
#include "includes/develop/editor/document.h"
#include "includes/text/text.h"
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/code/git_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliBranches s_branches;

static char s_out[1u << 16u];

static char s_root[PATH_MAX_LEN];

static char s_error[1024];

static char s_answer[1024];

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

// the file `name` of the tree read into s_out
static const char *file_read(const char *name)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = name, .joined = path);
    const unsigned long long size = qry_member_file_read(path, (unsigned char *)s_out, EMBED_SIZEOF(s_out) - 1u);
    TEST_ASSERT_NOT_EQUAL(QRY_MEMBER_UNREAD, size);
    s_out[size] = '\0';
    return s_out;
}

// the branch act `act` on `name`: 1, or 0
static int branch_acted(const char *act, const char *name, const char *to)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea line = {s_answer, EMBED_SIZEOF(s_answer), 0ULL};
    return EMBED_CALL(cli_git_root_out.branch_act, CliGitRootOutCfg, .root = s_root, .act = act, .name_read = name,
                      .to = to, .out = &line, .err_msg = &err_msg);
}

// a repository on the branch topic, one commit past main
static void topic_created(void)
{
    repository_created("git_branches");
    cli_unity_file(s_root, "a.txt", "one");
    (void)git_run_result("add", ".", EMBED_NULL, EMBED_NULL);
    (void)git_run_result("commit", "-q", "-m", "first");
    TEST_ASSERT_TRUE(branch_acted("create", "topic", ""));
    cli_unity_file(s_root, "a.txt", "two");
    (void)git_run_result("commit", "-q", "-am", "second");
}

static void git_set_up(void)
{
    cli_unity_begun();
}

static void git_tear_down(void)
{
}

void test_a_branch_is_renamed_and_another_switched_to(void)
{
    topic_created();
    TEST_ASSERT_TRUE(branch_acted("rename", "topic", "feature"));
    TEST_ASSERT_TRUE(branch_acted("switch", "main", ""));
}

void test_a_branch_not_merged_is_not_deleted(void)
{
    topic_created();
    TEST_ASSERT_TRUE(branch_acted("switch", "main", ""));
    TEST_ASSERT_FALSE(branch_acted("delete", "topic", ""));
}

void test_a_branch_is_merged(void)
{
    topic_created();
    TEST_ASSERT_TRUE(branch_acted("switch", "main", ""));
    TEST_ASSERT_TRUE(branch_acted("merge", "topic", ""));
    TEST_ASSERT_EQUAL_STRING("two", file_read("a.txt"));
}

void test_a_merged_branch_is_deleted_and_main_alone_is_left(void)
{
    topic_created();
    TEST_ASSERT_TRUE(branch_acted("switch", "main", ""));
    TEST_ASSERT_TRUE(branch_acted("merge", "topic", ""));
    TEST_ASSERT_TRUE(branch_acted("delete", "topic", ""));
    g_platform_guard->buf_release(s_branches.text.bytes, g_git_owner);
    s_branches.text.bytes = EMBED_NULL;
    s_branches.text.used = 0ULL;
    s_branches.text.capacity = 0ULL;
    EMBED_CALL(cli_git_root_found_branches.branches, CliGitRootFoundBranchesCfg, .root = s_root,
               .found_branches_pointer = &s_branches);
    TEST_ASSERT_EQUAL_UINT(1u, s_branches.count);
    TEST_ASSERT_EQUAL_STRING("main", EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                                .text_read = &s_branches.text, .at = s_branches.item[0].name));
    g_platform_guard->buf_release(s_branches.text.bytes, g_git_owner);
    s_branches.text.bytes = EMBED_NULL;
    s_branches.text.used = 0ULL;
    s_branches.text.capacity = 0ULL;
}

void test_a_name_git_refuses_is_refused(void)
{
    topic_created();
    TEST_ASSERT_FALSE(branch_acted("create", "-x", ""));
    TEST_ASSERT_FALSE(branch_acted("create", "bad..name", ""));
}

// ---- the cases of the first suite test_git_history ----

static CliStashes s_stashes;

static char git_history_s_out[1u << 16u];

static char git_history_s_error[1024];

static char git_history_s_root[PATH_MAX_LEN];

// git run at `root` with the words sent, EMBED_NULL past the last: 1, its output trimmed into git_history_s_out, or 0
static int git_history_git_run_result(const char *root, const char *one, const char *two, const char *three,
                                      const char *four)
{
    const char *const words[4] = {one, two, three, four};
    unsigned int count = 0u;
    while ((count < 4u) && (words[count] != EMBED_NULL))
    {
        count += 1u;
    }
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    VerbaLinea out = {git_history_s_out, EMBED_SIZEOF(git_history_s_out), 0ULL};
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
    TEST_ASSERT_TRUE(git_history_git_run_result(root, "init", "-q", "-b", branch));
    TEST_ASSERT_TRUE(git_history_git_run_result(root, "config", "user.name", user, EMBED_NULL));
    TEST_ASSERT_TRUE(git_history_git_run_result(root, "config", "user.email", "t@t", EMBED_NULL));
    TEST_ASSERT_TRUE(git_history_git_run_result(root, "config", "commit.gpgsign", "false", EMBED_NULL));
    if (file != EMBED_NULL)
    {
        cli_unity_file(root, file, text);
        (void)git_history_git_run_result(root, "add", file, EMBED_NULL, EMBED_NULL);
        (void)git_history_git_run_result(root, "commit", "-q", "-m", "first");
    }
}

// the file `name` of the tree `root` is there
static int file_there(const char *root, const char *name)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = name, .joined = path);
    return EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path);
}

// `text` copied into `out`, with room for `capacity`
static void text_stored(char *out, unsigned long long capacity, const char *text)
{
    VerbaLinea line = {out, capacity, 0ULL};
    mmgr_line_put(&line, text);
    (void)mmgr_line_finish(&line);
}

// a stash act: 1, or 0
static int stash_acted(const char *act, const char *name, const char *message)
{
    char why[1024];
    char out[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    return EMBED_CALL(cli_git_root_out_message.stash_act, CliGitRootOutMessageCfg, .root = git_history_s_root,
                      .act = act, .name_read = name, .message = message, .out = &line, .err_msg = &err_msg);
}

// a repository with a changed file and a new one, stashed
static void changes_stashed(void)
{
    cli_unity_folder("git_stash", git_history_s_root);
    repository_started(git_history_s_root, "main", "t", "a.txt", "one\n");
    cli_unity_file(git_history_s_root, "a.txt", "changed\n");
    cli_unity_file(git_history_s_root, "b.txt", "new\n");
    TEST_ASSERT_TRUE(stash_acted("push", "", "half done"));
}

// the stashes listed
static void stashes_read(void)
{
    g_platform_guard->buf_release(s_stashes.text.bytes, g_git_owner);
    s_stashes.text.bytes = EMBED_NULL;
    s_stashes.text.used = 0ULL;
    s_stashes.text.capacity = 0ULL;
    EMBED_CALL(cli_git_root_found_stashes.stashes, CliGitRootFoundStashesCfg, .root = git_history_s_root,
               .found_stashes_pointer = &s_stashes);
}

// a repository with a commit on topic, on main: the commit's id in `picked`, which is sized for NAME_MAX_LEN
static void topic_committed(char *picked)
{
    cli_unity_folder("git_pick", git_history_s_root);
    repository_started(git_history_s_root, "main", "t", "a.txt", "one\n");
    (void)git_history_git_run_result(git_history_s_root, "switch", "-q", "-c", "topic");
    cli_unity_file(git_history_s_root, "c.txt", "picked\n");
    (void)git_history_git_run_result(git_history_s_root, "add", ".", EMBED_NULL, EMBED_NULL);
    (void)git_history_git_run_result(git_history_s_root, "commit", "-q", "-m", "on topic");
    (void)git_history_git_run_result(git_history_s_root, "rev-parse", "HEAD", EMBED_NULL, EMBED_NULL);
    text_stored(picked, NAME_MAX_LEN, git_history_s_out);
    (void)git_history_git_run_result(git_history_s_root, "switch", "-q", "main", EMBED_NULL);
}

static void git_history_set_up(void)
{
    cli_unity_begun();
}

static void git_history_tear_down(void)
{
}

void test_a_stash_applied_restores_its_changes_and_new_files_and_stays(void)
{
    char path[PATH_MAX_LEN];
    changes_stashed();
    TEST_ASSERT_TRUE(stash_acted("apply", "stash@{0}", ""));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = git_history_s_root, .relative = "a.txt", .joined = path);
    const unsigned long long size =
        qry_member_file_read(path, (unsigned char *)git_history_s_out, EMBED_SIZEOF(git_history_s_out) - 1u);
    CLI_TEST_ASSERT_TEXT("changed\n", git_history_s_out, (size != QRY_MEMBER_UNREAD) ? size : 0ULL);
    TEST_ASSERT_TRUE(file_there(git_history_s_root, "b.txt"));
    stashes_read();
    TEST_ASSERT_EQUAL_UINT(1u, s_stashes.count);
}

void test_a_stash_popped_is_dropped(void)
{
    changes_stashed();
    TEST_ASSERT_TRUE(stash_acted("pop", "stash@{0}", ""));
    stashes_read();
    TEST_ASSERT_EQUAL_UINT(0u, s_stashes.count);
}

void test_a_stash_dropped_is_removed(void)
{
    changes_stashed();
    TEST_ASSERT_TRUE(stash_acted("drop", "stash@{0}", ""));
    stashes_read();
    TEST_ASSERT_EQUAL_UINT(0u, s_stashes.count);
}

void test_what_is_not_a_stash_and_an_act_not_listing_are_refused(void)
{
    changes_stashed();
    TEST_ASSERT_FALSE(stash_acted("apply", "HEAD", ""));
    TEST_ASSERT_FALSE(stash_acted("clear", "stash@{0}", ""));
}

void test_a_word_that_is_no_commit_is_refused(void)
{
    char picked[NAME_MAX_LEN];
    char out[1024];
    VerbaLinea err_msg = {git_history_s_error, EMBED_SIZEOF(git_history_s_error), 0ULL};
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    topic_committed(picked);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_git_root_file.cherry_pick, CliGitRootFileCfg, .root = git_history_s_root,
                                 .id = "--abort", .out = &line, .err_msg = &err_msg));
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_git[] = {"test_a_branch_is_merged",
                                            "test_a_branch_is_renamed_and_another_switched_to",
                                            "test_a_branch_not_merged_is_not_deleted",
                                            "test_a_merged_branch_is_deleted_and_main_alone_is_left",
                                            "test_a_name_git_refuses_is_refused",
                                            EMBED_NULL};
static const char *const s_fixture_git_history[] = {"test_a_stash_applied_restores_its_changes_and_new_files_and_stays",
                                                    "test_a_stash_popped_is_dropped",
                                                    "test_a_stash_dropped_is_removed",
                                                    "test_what_is_not_a_stash_and_an_act_not_listing_are_refused",
                                                    "test_a_word_that_is_no_commit_is_refused",
                                                    EMBED_NULL};

// whether the case that runs is among `cases`
static int fixture_holds(const char *const *cases)
{
    for (unsigned int at = 0u; cases[at] != EMBED_NULL; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = Unity.CurrentTestName, .other = cases[at], .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    if (fixture_holds(s_fixture_git))
    {
        git_set_up();
    }
    if (fixture_holds(s_fixture_git_history))
    {
        git_history_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_git))
    {
        git_tear_down();
    }
    if (fixture_holds(s_fixture_git_history))
    {
        git_history_tear_down();
    }
}
