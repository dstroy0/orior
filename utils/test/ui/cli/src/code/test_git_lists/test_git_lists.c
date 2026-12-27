// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_git_lists.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/git_lists.c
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

static void git_set_up(void)
{
    cli_unity_begun();
}

static void git_tear_down(void)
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

void test_the_text_before_a_commit_its_author_and_subject_and_no_remote_to_count_against(void)
{
    two_commits_made("git_before", "one\n", "two\n");
    char head[64];
    TEST_ASSERT_TRUE(git_run_result("rev-parse", "HEAD", EMBED_NULL, EMBED_NULL));
    memor.cpy(&(MemoriaCfg){.dst = head, .src = s_out, .bytes = CLI_UNITY_LENGTH(s_out) + 1ULL});
    VerbaLinea out = {s_answer, EMBED_SIZEOF(s_answer), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_git_root_file.text_before, CliGitRootFileCfg, .root = s_root, .file = "a.txt",
                                .id = head, .out = &out));
    CLI_TEST_ASSERT_TEXT("one\n", s_answer, out.at);
    TEST_ASSERT_TRUE(git_run_result("rev-list", "--max-parents=0", "HEAD", EMBED_NULL));
    out.at = 0ULL;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_git_root_file.text_before, CliGitRootFileCfg, .root = s_root, .file = "a.txt",
                                 .id = s_out, .out = &out));
    char who[64];
    char what[64];
    VerbaLinea name = {who, EMBED_SIZEOF(who), 0ULL};
    VerbaLinea subject = {what, EMBED_SIZEOF(what), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_git_root_id.new_by, CliGitRootIdCfg, .root = s_root, .id = head,
                                .name_verba_linea_pointer = &name, .subject = &subject));
    CLI_TEST_ASSERT_TEXT("t", who, name.at);
    CLI_TEST_ASSERT_TEXT("second", what, subject.at);
    unsigned int ahead = 9u;
    unsigned int behind = 9u;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_git_root_ahead.ahead_behind, CliGitRootAheadCfg, .root = s_root, .ahead = &ahead,
                                 .behind = &behind));
}

// ---- the cases of the first suite test_git_history ----

static CliTouchedList s_touched;

static CliRepositories s_repos;

static CliChangedList s_changed;

static CliCommits s_commits;

static char git_history_s_out[1u << 16u];

static char git_history_s_error[1024];

static int s_graph_created;

static char s_first_id[NAME_MAX_LEN];

static char s_second_id[NAME_MAX_LEN];

static char s_graph_root[PATH_MAX_LEN];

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

// a repository of two commits, made once for the process. The second renames, removes and adds
static void graph_created(void)
{
    if (s_graph_created)
    {
        return;
    }
    s_graph_created = 1;
    cli_unity_folder("git_graph", s_graph_root);
    repository_started(s_graph_root, "main", "Grace", EMBED_NULL, EMBED_NULL);
    cli_unity_file(s_graph_root, "a.txt", "one\ntwo\nthree\nfour\n");
    cli_unity_file(s_graph_root, "b.txt", "b\n");
    (void)git_history_git_run_result(s_graph_root, "add", ".", EMBED_NULL, EMBED_NULL);
    (void)git_history_git_run_result(s_graph_root, "commit", "-q", "-m", "first");
    (void)git_history_git_run_result(s_graph_root, "mv", "a.txt", "c.txt", EMBED_NULL);
    (void)git_history_git_run_result(s_graph_root, "rm", "-q", "b.txt", EMBED_NULL);
    cli_unity_file(s_graph_root, "d.txt", "d\n");
    (void)git_history_git_run_result(s_graph_root, "add", "-A", EMBED_NULL, EMBED_NULL);
    (void)git_history_git_run_result(s_graph_root, "commit", "-q", "-m", "Second, renamed");
    (void)git_history_git_run_result(s_graph_root, "rev-parse", "HEAD~1", EMBED_NULL, EMBED_NULL);
    text_stored(s_first_id, EMBED_SIZEOF(s_first_id), git_history_s_out);
    (void)git_history_git_run_result(s_graph_root, "rev-parse", "HEAD", EMBED_NULL, EMBED_NULL);
    text_stored(s_second_id, EMBED_SIZEOF(s_second_id), git_history_s_out);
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

void test_the_first_commit_lists_the_files_it_added(void)
{
    VerbaLinea err_msg = {git_history_s_error, EMBED_SIZEOF(git_history_s_error), 0ULL};
    graph_created();
    g_platform_guard->buf_release(s_touched.text.bytes, g_git_owner);
    s_touched.text.bytes = EMBED_NULL;
    s_touched.text.used = 0ULL;
    s_touched.text.capacity = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_git_root_err_msg.touch, CliGitRootErrMsgCfg, .root = s_graph_root, .id = s_first_id,
                                .found_touched_list_pointer = &s_touched, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_UINT(2u, s_touched.count);
}

void test_an_id_that_is_not_hex_is_refused(void)
{
    VerbaLinea err_msg = {git_history_s_error, EMBED_SIZEOF(git_history_s_error), 0ULL};
    graph_created();
    g_platform_guard->buf_release(s_touched.text.bytes, g_git_owner);
    s_touched.text.bytes = EMBED_NULL;
    s_touched.text.used = 0ULL;
    s_touched.text.capacity = 0ULL;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_git_root_err_msg.touch, CliGitRootErrMsgCfg, .root = s_graph_root, .id = "not-hex",
                                 .found_touched_list_pointer = &s_touched, .err_msg = &err_msg));
}

void test_a_files_last_committed_text_is_read_from_its_own_repository(void)
{
    char out[1024];
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    repositories_created();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_git_root_file_stage.head_text, CliGitRootFileStageCfg, .root = s_repos_root,
                                .file = "libs/inner/b.txt", .out = &line));
    CLI_TEST_ASSERT_TEXT("two more\n", out, line.at);
}

void test_the_commits_that_touched_a_file_and_its_text_at_the_first_are_read(void)
{
    char out[1024];
    VerbaLinea err_msg = {git_history_s_error, EMBED_SIZEOF(git_history_s_error), 0ULL};
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    repositories_created();
    g_platform_guard->buf_release(s_commits.text.bytes, g_git_owner);
    s_commits.text.bytes = EMBED_NULL;
    s_commits.text.used = 0ULL;
    s_commits.text.capacity = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_git_root_file_err_msg.commits, CliGitRootFileErrMsgCfg, .root = s_repos_root,
                                .file = "libs/inner/b.txt", .found = &s_commits, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_UINT(2u, s_commits.count);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_git_root_file.text_at, CliGitRootFileCfg, .root = s_repos_root,
                                .file = "libs/inner/b.txt",
                                .id = EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                                 .text_read = &s_commits.text, .at = s_commits.item[1].id),
                                .out = &line, .err_msg = &err_msg));
    CLI_TEST_ASSERT_TEXT("two\n", out, line.at);
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_git[] = {
    "test_the_text_before_a_commit_its_author_and_subject_and_no_remote_to_count_against", EMBED_NULL};
static const char *const s_fixture_git_history[] = {
    "test_the_first_commit_lists_the_files_it_added", "test_an_id_that_is_not_hex_is_refused",
    "test_a_files_last_committed_text_is_read_from_its_own_repository",
    "test_the_commits_that_touched_a_file_and_its_text_at_the_first_are_read", EMBED_NULL};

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
