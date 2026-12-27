// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_git_commit.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/git_commit.c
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

static const char s_part_text[] = "one\nTWO\nthree\nfour\n";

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

// a commit of a file and its next edit, with another file staged apart
static void part_ready(void)
{
    repository_created("git_parts");
    cli_unity_file(s_root, "a.txt", "one\ntwo\nthree\nfour\n");
    (void)git_run_result("add", ".", EMBED_NULL, EMBED_NULL);
    (void)git_run_result("commit", "-q", "-m", "first");
    cli_unity_file(s_root, "a.txt", "one\nTWO\nthree\nFOUR\n");
    cli_unity_file(s_root, "other.txt", "staged apart\n");
    (void)git_run_result("add", "other.txt", EMBED_NULL, EMBED_NULL);
}

// the part of a.txt committed: whether it was, the reason in s_error
static int part_committed(const char *message)
{
    const CliGitPart part = {"a.txt", s_part_text, EMBED_SIZEOF(s_part_text) - 1u};
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea line = {s_answer, EMBED_SIZEOF(s_answer), 0ULL};
    const int committed =
        EMBED_CALL(cli_git_root.commit_parts, CliGitRootCfg, .root = s_root, .message = message, .whole = EMBED_NULL,
                   .full_files_count = 0u, .parts = &part, .part_count = 1u, .out = &line, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    return committed;
}

static void git_set_up(void)
{
    cli_unity_begun();
}

static void git_tear_down(void)
{
}

void test_a_commit_with_no_message_is_refused(void)
{
    part_ready();
    TEST_ASSERT_FALSE(part_committed("  \n"));
    TEST_ASSERT_EQUAL_STRING("a commit needs a message", s_error);
}

void test_a_commit_releases_its_memory_created_or_refused(void)
{
    part_ready();
    const unsigned long long before = mmgr_owner_in_use(g_git_owner);
    (void)part_committed("  \n");
    TEST_ASSERT_EQUAL_UINT64(before, mmgr_owner_in_use(g_git_owner));
    TEST_ASSERT_TRUE(part_committed("part of a"));
    TEST_ASSERT_EQUAL_UINT64(before, mmgr_owner_in_use(g_git_owner));
}

void test_the_file_stays_as_it_was(void)
{
    part_ready();
    TEST_ASSERT_TRUE(part_committed("part of a"));
    TEST_ASSERT_EQUAL_STRING("one\nTWO\nthree\nFOUR\n", file_read("a.txt"));
}

// ---- the cases of the first suite test_git_history ----

static CliRepositories s_repos;

static CliChangedList s_changed;

static char git_history_s_out[1u << 16u];

static char git_history_s_error[1024];

static int s_repos_created;

static char s_repos_root[PATH_MAX_LEN];

static char s_repos_inner[PATH_MAX_LEN];

static int s_repos_committed;

static unsigned int s_repos_changed_before;

static int s_repos_a_changed;

static int s_repos_b_changed;

static char s_repos_outer_subject[64];

static char s_repos_inner_subject[64];

static unsigned int s_repos_changed_after;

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

// `text` copied into `out`, with room for `capacity`
static void text_stored(char *out, unsigned long long capacity, const char *text)
{
    VerbaLinea line = {out, capacity, 0ULL};
    mmgr_line_put(&line, text);
    (void)mmgr_line_finish(&line);
}

// whether the changed files include `path` in `state`
static int changed_contains(const char *path, char state)
{
    for (unsigned int at = 0u; at < s_changed.count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                                           .text_read = &s_changed.text, .at = s_changed.item[at].path),
                                         .other = path,
                                         .cap = POOL_BYTES}) &&
            (s_changed.item[at].state == state))
        {
            return 1;
        }
    }
    return 0;
}

// a repository with another inside it, each changed then committed across both, recorded once for the process
static void repositories_created(void)
{
    static const char *const s_paths[2] = {"a.txt", "libs/inner/b.txt"};
    char libs[PATH_MAX_LEN];
    char out[1024];
    VerbaLinea err_msg = {git_history_s_error, EMBED_SIZEOF(git_history_s_error), 0ULL};
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    if (s_repos_created)
    {
        return;
    }
    s_repos_created = 1;
    cli_unity_folder("git_repos", s_repos_root);
    repository_started(s_repos_root, "main", "t", "a.txt", "one\n");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_repos_root, .relative = "libs", .joined = libs);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = libs);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_repos_root, .relative = "libs/inner",
               .joined = s_repos_inner);
    repository_started(s_repos_inner, "trunk", "t", "b.txt", "two\n");
    g_platform_guard->buf_release(s_repos.text.bytes, g_git_owner);
    s_repos.text.bytes = EMBED_NULL;
    s_repos.text.used = 0ULL;
    s_repos.text.capacity = 0ULL;
    EMBED_CALL(cli_git_root_found_repositories.repositories, CliGitRootFoundRepositoriesCfg, .root = s_repos_root,
               .found_repositories_pointer = &s_repos);
    cli_unity_file(s_repos_root, "a.txt", "one more\n");
    cli_unity_file(s_repos_inner, "b.txt", "two more\n");
    g_platform_guard->buf_release(s_changed.text.bytes, g_git_owner);
    s_changed.text.bytes = EMBED_NULL;
    s_changed.text.used = 0ULL;
    s_changed.text.capacity = 0ULL;
    EMBED_CALL(cli_git_root_repos.change, CliGitRootReposCfg, .root = s_repos_root, .repos = EMBED_NULL, .count = 0u,
               .named = 0, .found_changed_list_pointer = &s_changed);
    s_repos_changed_before = s_changed.count;
    s_repos_a_changed = changed_contains("a.txt", 'M');
    s_repos_b_changed = changed_contains("libs/inner/b.txt", 'M');
    s_repos_committed = EMBED_CALL(cli_git_root_out_count.commit, CliGitRootOutCountCfg, .root = s_repos_root,
                                   .message = "both", .paths = s_paths, .count = 2u, .out = &line, .err_msg = &err_msg);
    (void)git_history_git_run_result(s_repos_root, "log", "-1", "--format=%s", EMBED_NULL);
    text_stored(s_repos_outer_subject, EMBED_SIZEOF(s_repos_outer_subject), git_history_s_out);
    (void)git_history_git_run_result(s_repos_inner, "log", "-1", "--format=%s", EMBED_NULL);
    text_stored(s_repos_inner_subject, EMBED_SIZEOF(s_repos_inner_subject), git_history_s_out);
    g_platform_guard->buf_release(s_changed.text.bytes, g_git_owner);
    s_changed.text.bytes = EMBED_NULL;
    s_changed.text.used = 0ULL;
    s_changed.text.capacity = 0ULL;
    EMBED_CALL(cli_git_root_repos.change, CliGitRootReposCfg, .root = s_repos_root, .repos = EMBED_NULL, .count = 0u,
               .named = 0, .found_changed_list_pointer = &s_changed);
    s_repos_changed_after = s_changed.count;
}

static void git_history_set_up(void)
{
    cli_unity_begun();
}

static void git_history_tear_down(void)
{
}

void test_each_repositorys_changes_are_listing_by_their_paths_in_the_tree(void)
{
    repositories_created();
    TEST_ASSERT_EQUAL_UINT(2u, s_repos_changed_before);
    TEST_ASSERT_TRUE(s_repos_a_changed);
    TEST_ASSERT_TRUE(s_repos_b_changed);
}

void test_a_commit_across_repositories_commits_to_each_and_leaves_nothing_changed(void)
{
    repositories_created();
    TEST_ASSERT_TRUE(s_repos_committed);
    TEST_ASSERT_EQUAL_STRING("both", s_repos_outer_subject);
    TEST_ASSERT_EQUAL_STRING("both", s_repos_inner_subject);
    TEST_ASSERT_EQUAL_UINT(0u, s_repos_changed_after);
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_git[] = {"test_a_commit_releases_its_memory_created_or_refused",
                                            "test_a_commit_with_no_message_is_refused", "test_the_file_stays_as_it_was",
                                            EMBED_NULL};
static const char *const s_fixture_git_history[] = {
    "test_each_repositorys_changes_are_listing_by_their_paths_in_the_tree",
    "test_a_commit_across_repositories_commits_to_each_and_leaves_nothing_changed", EMBED_NULL};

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
