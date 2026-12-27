// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_git_graph.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/git_graph.c
//
// Its cases come from the first suite test_git_history.
//
// test_git_history.c: a commit lists the files it changed and a search finds it; each line has the commit that last
// changed it; each repository of a tree tracks its own changes and commits; and changes are stashed and restored, and a
// commit is cherry-picked from another branch
#include "ui/cli/src/code/git.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliTouchedList s_touched;

static CliGraph s_graph;

static CliLineHistory s_lines;

static CliRepositories s_repos;

static CliChangedList s_changed;

static CliCommits s_commits;

static CliStashes s_stashes;

static char s_out[1u << 16u];

static int s_graph_created;

static char s_first_id[NAME_MAX_LEN];

static char s_second_id[NAME_MAX_LEN];

static char s_graph_root[PATH_MAX_LEN];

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
    (void)git_run_result(s_graph_root, "add", ".", EMBED_NULL, EMBED_NULL);
    (void)git_run_result(s_graph_root, "commit", "-q", "-m", "first");
    (void)git_run_result(s_graph_root, "mv", "a.txt", "c.txt", EMBED_NULL);
    (void)git_run_result(s_graph_root, "rm", "-q", "b.txt", EMBED_NULL);
    cli_unity_file(s_graph_root, "d.txt", "d\n");
    (void)git_run_result(s_graph_root, "add", "-A", EMBED_NULL, EMBED_NULL);
    (void)git_run_result(s_graph_root, "commit", "-q", "-m", "Second, renamed");
    (void)git_run_result(s_graph_root, "rev-parse", "HEAD~1", EMBED_NULL, EMBED_NULL);
    text_stored(s_first_id, EMBED_SIZEOF(s_first_id), s_out);
    (void)git_run_result(s_graph_root, "rev-parse", "HEAD", EMBED_NULL, EMBED_NULL);
    text_stored(s_second_id, EMBED_SIZEOF(s_second_id), s_out);
}

// the graph read for the search `words`
static void graph_read(const char *words, int authors)
{
    graph_created();
    g_platform_guard->buf_release(s_graph.text.bytes, g_git_owner);
    s_graph.text.bytes = EMBED_NULL;
    s_graph.text.used = 0ULL;
    s_graph.text.capacity = 0ULL;
    EMBED_CALL(cli_git_root_query.graph, CliGitRootQueryCfg, .root = s_graph_root, .query = words, .authors = authors,
               .found_graph_pointer = &s_graph);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// the author's name holds characters no hex id holds: a commit's id cannot match the name by chance
void test_an_author_is_matched_only_where_authors_show(void)
{
    graph_read("RENAMED grace", 0);
    TEST_ASSERT_EQUAL_UINT(0u, s_graph.count);
}

void test_a_search_matches_a_subject_alone(void)
{
    graph_read("RENAMED", 0);
    TEST_ASSERT_EQUAL_UINT(1u, s_graph.count);
}

void test_a_search_nothing_contains_finds_nothing(void)
{
    graph_read("nowhere", 0);
    TEST_ASSERT_EQUAL_UINT(0u, s_graph.count);
}

void test_each_lists_texts_are_in_a_cell_grown_as_they_are_added_and_released(void)
{
    graph_read("", 0);
    g_platform_guard->buf_release(s_touched.text.bytes, g_git_owner);
    s_touched.text.bytes = EMBED_NULL;
    s_touched.text.used = 0ULL;
    s_touched.text.capacity = 0ULL;
    g_platform_guard->buf_release(s_graph.text.bytes, g_git_owner);
    s_graph.text.bytes = EMBED_NULL;
    s_graph.text.used = 0ULL;
    s_graph.text.capacity = 0ULL;
    g_platform_guard->buf_release(s_lines.text.bytes, g_git_owner);
    s_lines.text.bytes = EMBED_NULL;
    s_lines.text.used = 0ULL;
    s_lines.text.capacity = 0ULL;
    g_platform_guard->buf_release(s_repos.text.bytes, g_git_owner);
    s_repos.text.bytes = EMBED_NULL;
    s_repos.text.used = 0ULL;
    s_repos.text.capacity = 0ULL;
    g_platform_guard->buf_release(s_changed.text.bytes, g_git_owner);
    s_changed.text.bytes = EMBED_NULL;
    s_changed.text.used = 0ULL;
    s_changed.text.capacity = 0ULL;
    g_platform_guard->buf_release(s_commits.text.bytes, g_git_owner);
    s_commits.text.bytes = EMBED_NULL;
    s_commits.text.used = 0ULL;
    s_commits.text.capacity = 0ULL;
    g_platform_guard->buf_release(s_stashes.text.bytes, g_git_owner);
    s_stashes.text.bytes = EMBED_NULL;
    s_stashes.text.used = 0ULL;
    s_stashes.text.capacity = 0ULL;
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_git_owner));
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_owner_high_water(g_git_owner));
}
