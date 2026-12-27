// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_git_run.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/git_run.c
//
// Its cases come from the first suites test_git and test_git_history.
//
// test_git.c: a clone is named as git names it, a partly staged file commits that part alone, a branch is made,
// switched to, renamed, merged and deleted, a merged branch has its own column and joins where it began, a repository
// owns the deepest folder that contains a path, and each status has one character
#include "includes/develop/editor/document.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/code/git_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_part_text[] = "one\nTWO\nthree\nfour\n";

static CliBranches s_branches;

static CliGraph s_graph;

static char s_out[1u << 16u];

static char s_root[PATH_MAX_LEN];

static char s_error[1024];

static char s_strokes[256];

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

// a commit of the graph added with its parents
static void commit_added(const char *id, const char *first, const char *second)
{
    CliDrawn *const drawn = &s_graph.item[s_graph.count];
    memor.set(&(MemoriaCfg){.dst = drawn, .val = 0, .bytes = EMBED_SIZEOF(*drawn)});
    drawn->id = EMBED_CALL(cli_git_text.text_append, CliGitTextCfg, .text = &s_graph.text, .from = id,
                           .length = CLI_UNITY_LENGTH(id));
    const char *const parents[2] = {first, second};
    for (unsigned int at = 0u; (at < 2u) && (parents[at] != EMBED_NULL); at += 1u)
    {
        drawn->parent[at] = EMBED_CALL(cli_git_text.text_append, CliGitTextCfg, .text = &s_graph.text,
                                       .from = parents[at], .length = CLI_UNITY_LENGTH(parents[at]));
        drawn->parents = at + 1u;
    }
    s_graph.count += 1u;
}

// a graph of a merged branch of two commits arranged
static void graph_positioned_out(void)
{
    g_platform_guard->buf_release(s_graph.text.bytes, g_git_owner);
    s_graph.text.bytes = EMBED_NULL;
    s_graph.text.used = 0ULL;
    s_graph.text.capacity = 0ULL;
    EMBED_CALL(cli_git_text.text_begin, CliGitTextCfg, .text = &s_graph.text);
    s_graph.count = 0u;
    s_graph.strokes = 0u;
    commit_added("m", "a3", "b2");
    commit_added("a3", "a2", EMBED_NULL);
    commit_added("b2", "b1", EMBED_NULL);
    commit_added("b1", "a2", EMBED_NULL);
    commit_added("a2", "a1", EMBED_NULL);
    commit_added("a1", EMBED_NULL, EMBED_NULL);
    EMBED_CALL(cli_git_found_internal.layout_out, CliGitFoundCtx, .found = &s_graph);
}

// the strokes of row `index`, each `from to half color` joined by `|`, in s_strokes
static const char *strokes_of(unsigned int index)
{
    const CliDrawn *const drawn = &s_graph.item[index];
    VerbaLinea line = {s_strokes, EMBED_SIZEOF(s_strokes), 0ULL};
    for (unsigned int at = 0u; at < drawn->stroke_count; at += 1u)
    {
        const unsigned int *const stroke = s_graph.stroke[drawn->first_stroke + at];
        mmgr_line_put(&line, (at > 0u) ? "|" : "");
        for (unsigned int part = 0u; part < 4u; part += 1u)
        {
            mmgr_line_put(&line, (part > 0u) ? " " : "");
            mmgr_line_decimal(&line, stroke[part], 1u);
        }
    }
    (void)mmgr_line_finish(&line);
    return s_strokes;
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

void test_git_with_no_tree_open_is_refused(void)
{
    static const char *const s_status[1] = {"status"};
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = EMBED_NULL,
                                 .request = s_status, .count = 1u, .out = &out, .err_msg = &err_msg));
    (void)mmgr_line_finish(&err_msg);
    CLI_TEST_ASSERT_CONTAINS(command_line_message("root.no-folder-open"), s_error);
}

void test_the_commit_contains_the_part(void)
{
    part_ready();
    TEST_ASSERT_TRUE(part_committed("part of a"));
    TEST_ASSERT_TRUE(git_run_result("show", "HEAD:a.txt", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("one\nTWO\nthree\nfour", s_out);
}

void test_the_commit_contains_that_file_alone(void)
{
    part_ready();
    TEST_ASSERT_TRUE(part_committed("part of a"));
    TEST_ASSERT_TRUE(git_run_result("show", "--name-only", "--format=", "HEAD"));
    TEST_ASSERT_EQUAL_STRING("a.txt", s_out);
}

void test_what_was_staged_apart_stays_staged(void)
{
    part_ready();
    TEST_ASSERT_TRUE(part_committed("part of a"));
    TEST_ASSERT_TRUE(git_run_result("status", "--porcelain", EMBED_NULL, EMBED_NULL));
    // git's output comes trimmed, the first line's leading space with it
    TEST_ASSERT_EQUAL_STRING("M a.txt\nA  other.txt", s_out);
}

void test_the_tree_is_on_a_new_branch_with_its_last_commits_subject(void)
{
    topic_created();
    g_platform_guard->buf_release(s_branches.text.bytes, g_git_owner);
    s_branches.text.bytes = EMBED_NULL;
    s_branches.text.used = 0ULL;
    s_branches.text.capacity = 0ULL;
    EMBED_CALL(cli_git_root_found_branches.branches, CliGitRootFoundBranchesCfg, .root = s_root,
               .found_branches_pointer = &s_branches);
    int current = 0;
    int subject = 0;
    for (unsigned int at = 0u; at < s_branches.count; at += 1u)
    {
        const CliBranch *const branch = &s_branches.item[at];
        const int topic =
            cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                                           .text_read = &s_branches.text, .at = branch->name),
                                         .other = "topic",
                                         .cap = POOL_BYTES});
        current = current || (branch->current && topic);
        subject = subject ||
                  (topic &&
                   cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                                                  .text_read = &s_branches.text, .at = branch->subject),
                                                .other = "second",
                                                .cap = POOL_BYTES}));
    }
    g_platform_guard->buf_release(s_branches.text.bytes, g_git_owner);
    s_branches.text.bytes = EMBED_NULL;
    s_branches.text.used = 0ULL;
    s_branches.text.capacity = 0ULL;
    TEST_ASSERT_TRUE(current);
    TEST_ASSERT_TRUE(subject);
}

void test_a_merged_branch_has_its_own_column(void)
{
    static const unsigned int s_lanes[6] = {0u, 0u, 1u, 1u, 0u, 0u};
    graph_positioned_out();
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(s_lanes[at], s_graph.item[at].lane_at);
    }
}

void test_the_merge_opens_the_column(void)
{
    graph_positioned_out();
    TEST_ASSERT_EQUAL_STRING("0 0 1 0|0 1 1 1", strokes_of(0u));
}

void test_each_column_continues_end_anothers_commit(void)
{
    graph_positioned_out();
    TEST_ASSERT_EQUAL_STRING("0 0 0 0|1 1 0 1|0 0 1 0|1 1 1 1", strokes_of(1u));
}

void test_a_column_joins_where_it_began(void)
{
    graph_positioned_out();
    CLI_TEST_ASSERT_CONTAINS("1 0 1 0", strokes_of(3u));
}

void test_one_column_remains_after_the_join(void)
{
    graph_positioned_out();
    TEST_ASSERT_EQUAL_STRING("0 0 0 0|0 0 1 0", strokes_of(4u));
}

void test_the_first_commit_ends_the_column(void)
{
    graph_positioned_out();
    TEST_ASSERT_EQUAL_STRING("0 0 0 0", strokes_of(5u));
}

void test_a_branchs_line_has_its_own_color(void)
{
    graph_positioned_out();
    TEST_ASSERT_EQUAL_UINT(1u, s_graph.item[2].color);
}

void test_each_lists_texts_are_released(void)
{
    graph_positioned_out();
    g_platform_guard->buf_release(s_graph.text.bytes, g_git_owner);
    s_graph.text.bytes = EMBED_NULL;
    s_graph.text.used = 0ULL;
    s_graph.text.capacity = 0ULL;
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_git_owner));
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_owner_high_water(g_git_owner));
}

void test_a_lists_texts_are_stored_read_moved_into_a_cell_when_located_and_released(void)
{
    CliGitText text = {EMBED_NULL, EMBED_NULL, 0ULL, 0ULL, 0, 0};
    EMBED_CALL(cli_git_text.text_begin, CliGitTextCfg, .text = &text);
    TEST_ASSERT_NOT_NULL(text.bytes);
    const unsigned int first =
        EMBED_CALL(cli_git_text.text_append, CliGitTextCfg, .text = &text, .from = "ab", .length = 2ULL);
    const unsigned int second =
        EMBED_CALL(cli_git_text.text_append, CliGitTextCfg, .text = &text, .from = "cd", .length = 2ULL);
    TEST_ASSERT_EQUAL_UINT(1u, first);
    TEST_ASSERT_EQUAL_UINT(4u, second);
    TEST_ASSERT_EQUAL_STRING("",
                             EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &text, .at = 0u));
    TEST_ASSERT_EQUAL_STRING(
        "cd", EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &text, .at = second));
    // a list that is not located keeps its work cell through its end
    EMBED_CALL(cli_git_text.text_end, CliGitTextCfg, .text = &text);
    TEST_ASSERT_NOT_NULL(text.bytes);
    text.located = 1;
    EMBED_CALL(cli_git_text.text_end, CliGitTextCfg, .text = &text);
    TEST_ASSERT_NULL(text.bytes);
    TEST_ASSERT_NOT_NULL(text.cell);
    char copied[8];
    TEST_ASSERT_EQUAL_STRING("ab", EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &text,
                                              .at = first, .dst = copied, .capacity = EMBED_SIZEOF(copied)));
    TEST_ASSERT_EQUAL_STRING("", EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &text,
                                            .at = first, .dst = EMBED_NULL, .capacity = 0ULL));
    EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &text);
    TEST_ASSERT_NULL(text.cell);
    TEST_ASSERT_EQUAL_UINT64(0ULL, text.used);
}

void test_a_merge_in_conflict_has_its_three_stages_and_a_clean_file_none(void)
{
    two_commits_made("git_stages", "one\n", "two\n");
    VerbaLinea out = {s_answer, EMBED_SIZEOF(s_answer), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_git_root_file_stage.stage_text, CliGitRootFileStageCfg, .root = s_root,
                                 .file = "a.txt", .stage = 2u, .out = &out));
    TEST_ASSERT_TRUE(git_run_result("checkout", "-q", "-b", "topic"));
    cli_unity_file(s_root, "a.txt", "three\n");
    (void)git_run_result("commit", "-q", "-am", "topic");
    TEST_ASSERT_TRUE(git_run_result("checkout", "-q", "main", EMBED_NULL));
    cli_unity_file(s_root, "a.txt", "four\n");
    (void)git_run_result("commit", "-q", "-am", "main");
    (void)git_run_result("merge", "topic", EMBED_NULL, EMBED_NULL);
    static const char *const s_stages[3] = {"two\n", "four\n", "three\n"};
    for (unsigned int stage = 1u; stage <= 3u; stage += 1u)
    {
        out.at = 0ULL;
        TEST_ASSERT_TRUE(EMBED_CALL(cli_git_root_file_stage.stage_text, CliGitRootFileStageCfg, .root = s_root,
                                    .file = "a.txt", .stage = stage, .out = &out));
        CLI_TEST_ASSERT_TEXT(s_stages[stage - 1u], s_answer, out.at);
    }
}

// ---- the cases of the first suite test_git_history ----

static CliTouchedList s_touched;

static CliGraph git_history_s_graph;

static CliLineHistory s_lines;

static CliRepositories s_repos;

static CliChangedList s_changed;

static CliCommits s_commits;

static CliStashes s_stashes;

static char git_history_s_out[1u << 16u];

static char git_history_s_error[1024];

static char git_history_s_root[PATH_MAX_LEN];

static char s_inner[PATH_MAX_LEN];

static int s_graph_created;

static char s_first_id[NAME_MAX_LEN];

static char s_second_id[NAME_MAX_LEN];

static char s_graph_root[PATH_MAX_LEN];

static int s_lines_created;

static char s_lines_sub[PATH_MAX_LEN];

static char s_lines_first[NAME_MAX_LEN];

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

// the file `name` of the tree `root` is there
static int file_there(const char *root, const char *name)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = name, .joined = path);
    return EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path);
}

// a touched file `path state was` is among those found
static int touched_contains(const char *required)
{
    for (unsigned int at = 0u; at < s_touched.count; at += 1u)
    {
        const CliTouched *const one = &s_touched.item[at];
        char joined[PATH_MAX_LEN * 2u];
        VerbaLinea line = {joined, EMBED_SIZEOF(joined), 0ULL};
        mmgr_line_put(&line, EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &s_touched.text,
                                        .at = one->path));
        mmgr_line_ch(&line, ' ');
        mmgr_line_ch(&line, one->state);
        if (one->has_was)
        {
            mmgr_line_ch(&line, ' ');
            mmgr_line_put(&line, EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                            .text_read = &s_touched.text, .at = one->was));
        }
        (void)mmgr_line_finish(&line);
        if (cellul.eq(&(CatenaFinitaCfg){.src = joined, .other = required, .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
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

// the graph read for the search `words`
static void graph_read(const char *words, int authors)
{
    graph_created();
    g_platform_guard->buf_release(git_history_s_graph.text.bytes, g_git_owner);
    git_history_s_graph.text.bytes = EMBED_NULL;
    git_history_s_graph.text.used = 0ULL;
    git_history_s_graph.text.capacity = 0ULL;
    EMBED_CALL(cli_git_root_query.graph, CliGitRootQueryCfg, .root = s_graph_root, .query = words, .authors = authors,
               .found_graph_pointer = &git_history_s_graph);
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
    (void)git_history_git_run_result(base, "add", ".", EMBED_NULL, EMBED_NULL);
    (void)git_history_git_run_result(base, "commit", "-q", "-m", "first");
    cli_unity_file(s_lines_sub, "a.txt", "one\nsecond\n");
    (void)git_history_git_run_result(base, "commit", "-q", "-am", "second");
    (void)git_history_git_run_result(base, "rev-parse", "HEAD~1", EMBED_NULL, EMBED_NULL);
    text_stored(s_lines_first, EMBED_SIZEOF(s_lines_first), git_history_s_out);
}

// the line history of the file with a third line uncommitted
static void line_history_read(void)
{
    static const char s_text[] = "one\nsecond\nnew\n";
    VerbaLinea err_msg = {git_history_s_error, EMBED_SIZEOF(git_history_s_error), 0ULL};
    lines_created();
    g_platform_guard->buf_release(s_lines.text.bytes, g_git_owner);
    s_lines.text.bytes = EMBED_NULL;
    s_lines.text.used = 0ULL;
    s_lines.text.capacity = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_git_length.line_history, CliGitLengthCfg, .root = s_lines_sub, .file = "a.txt",
                                .text_text = s_text, .length = EMBED_SIZEOF(s_text) - 1u,
                                .found_line_history_pointer = &s_lines, .err_msg = &err_msg));
}

// the subject of the commit that last changed line `line` of s_lines, "-" for none
static const char *line_subject(unsigned int line)
{
    const int at = s_lines.line[line];
    return (at < 0) ? "-"
                    : EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &s_lines.text,
                                 .at = s_lines.commit[at].subject);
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

void test_a_commit_lists_the_files_it_changed_a_rename_with_the_name_it_had(void)
{
    VerbaLinea err_msg = {git_history_s_error, EMBED_SIZEOF(git_history_s_error), 0ULL};
    graph_created();
    g_platform_guard->buf_release(s_touched.text.bytes, g_git_owner);
    s_touched.text.bytes = EMBED_NULL;
    s_touched.text.used = 0ULL;
    s_touched.text.capacity = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_git_root_err_msg.touch, CliGitRootErrMsgCfg, .root = s_graph_root,
                                .id = s_second_id, .found_touched_list_pointer = &s_touched, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_UINT(3u, s_touched.count);
    TEST_ASSERT_TRUE(touched_contains("b.txt D"));
    TEST_ASSERT_TRUE(touched_contains("c.txt R a.txt"));
    TEST_ASSERT_TRUE(touched_contains("d.txt A"));
}

void test_the_graph_contains_every_commit_its_branch_and_its_author(void)
{
    int main_ref = 0;
    graph_read("", 0);
    TEST_ASSERT_EQUAL_UINT(2u, git_history_s_graph.count);
    for (unsigned int at = 0u; at < git_history_s_graph.item[0].refs; at += 1u)
    {
        main_ref = main_ref ||
                   (cellul.find(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                                                     .text_read = &git_history_s_graph.text,
                                                                     .at = git_history_s_graph.item[0].ref[at]),
                                                   .cap = POOL_BYTES,
                                                   .other = "main",
                                                   .other_cap = POOL_BYTES}) != EMBED_NULL);
    }
    TEST_ASSERT_EQUAL_STRING("Second, renamed", EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                                           .text_read = &git_history_s_graph.text,
                                                           .at = git_history_s_graph.item[0].subject));
    TEST_ASSERT_EQUAL_STRING("first", EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                                 .text_read = &git_history_s_graph.text,
                                                 .at = git_history_s_graph.item[1].subject));
    TEST_ASSERT_TRUE(main_ref);
    TEST_ASSERT_EQUAL_STRING("Grace", EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                                 .text_read = &git_history_s_graph.text,
                                                 .at = git_history_s_graph.item[0].author));
}

void test_a_search_finds_a_commit_each_word_in_any_case(void)
{
    graph_read("RENAMED grace", 1);
    TEST_ASSERT_EQUAL_UINT(1u, git_history_s_graph.count);
    TEST_ASSERT_EQUAL_STRING(s_second_id,
                             EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                        .text_read = &git_history_s_graph.text, .at = git_history_s_graph.item[0].id));
}

void test_each_line_has_the_commit_that_last_changed_it_a_new_line_none(void)
{
    line_history_read();
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(3u, s_lines.lines);
    TEST_ASSERT_EQUAL_STRING("first", line_subject(0u));
    TEST_ASSERT_EQUAL_STRING("second", line_subject(1u));
    TEST_ASSERT_EQUAL_STRING("-", line_subject(2u));
}

void test_a_lines_commit_has_its_author_path_and_parent(void)
{
    line_history_read();
    const CliLineCommit *const second = &s_lines.commit[(s_lines.line[1] < 0) ? 0 : s_lines.line[1]];
    TEST_ASSERT_EQUAL_STRING("Grace", EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                                 .text_read = &s_lines.text, .at = second->author));
    TEST_ASSERT_TRUE(second->has_path);
    TEST_ASSERT_EQUAL_STRING("a.txt", EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                                 .text_read = &s_lines.text, .at = second->path));
    TEST_ASSERT_TRUE(second->has_parent);
    TEST_ASSERT_EQUAL_STRING(s_lines_first, EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                                       .text_read = &s_lines.text, .at = second->parent));
    TEST_ASSERT_TRUE(second->has_was);
    TEST_ASSERT_EQUAL_STRING("a.txt", EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                                 .text_read = &s_lines.text, .at = second->was));
}

void test_a_trees_repositories_are_listing_with_their_branches(void)
{
    char out[1024];
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    repositories_created();
    for (unsigned int at = 0u; at < s_repos.count; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? "|" : "");
        mmgr_line_put(&line, EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &s_repos.text,
                                        .at = s_repos.item[at].path));
        mmgr_line_ch(&line, ':');
        mmgr_line_put(&line, s_repos.item[at].has_branch
                                 ? EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                              .text_read = &s_repos.text, .at = s_repos.item[at].branch)
                                 : "-");
    }
    CLI_TEST_ASSERT_TEXT(":main|libs/inner:trunk", out, line.at);
}

void test_a_files_lines_commits_have_its_path_in_the_tree(void)
{
    VerbaLinea err_msg = {git_history_s_error, EMBED_SIZEOF(git_history_s_error), 0ULL};
    repositories_created();
    g_platform_guard->buf_release(s_lines.text.bytes, g_git_owner);
    s_lines.text.bytes = EMBED_NULL;
    s_lines.text.used = 0ULL;
    s_lines.text.capacity = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_git_length.line_history, CliGitLengthCfg, .root = s_repos_root,
                                .file = "libs/inner/b.txt", .text_text = "two more\n", .length = 9ULL,
                                .found_line_history_pointer = &s_lines, .err_msg = &err_msg));
    TEST_ASSERT_GREATER_THAN_UINT(0u, s_lines.commits);
    TEST_ASSERT_TRUE(s_lines.commit[0].has_path);
    TEST_ASSERT_EQUAL_STRING("libs/inner/b.txt", EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                                            .text_read = &s_lines.text, .at = s_lines.commit[0].path));
}

void test_a_new_inner_repository_accepts_its_own_files_first_commit(void)
{
    char out[1024];
    VerbaLinea err_msg = {git_history_s_error, EMBED_SIZEOF(git_history_s_error), 0ULL};
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    cli_unity_folder("git_fresh", git_history_s_root);
    repository_started(git_history_s_root, "main", "t", "a.txt", "one\n");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = git_history_s_root, .relative = "inner", .joined = s_inner);
    repository_started(s_inner, "main", "t", EMBED_NULL, EMBED_NULL);
    cli_unity_file(s_inner, "inner.py", "x = 1\n");
    const char *const paths[1] = {"inner/inner.py"};
    const int committed =
        EMBED_CALL(cli_git_root_out_count.commit, CliGitRootOutCountCfg, .root = git_history_s_root, .message = "inner",
                   .paths = paths, .count = 1u, .out = &line, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_TRUE_MESSAGE(committed, git_history_s_error);
    TEST_ASSERT_TRUE(git_history_git_run_result(s_inner, "log", "-1", "--format=%s", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("inner", git_history_s_out);
}

void test_every_change_is_stashed_new_files_with_them(void)
{
    changes_stashed();
    TEST_ASSERT_TRUE(git_history_git_run_result(git_history_s_root, "status", "--porcelain", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("", git_history_s_out);
}

void test_a_stash_is_listing_with_its_message(void)
{
    changes_stashed();
    stashes_read();
    TEST_ASSERT_EQUAL_UINT(1u, s_stashes.count);
    TEST_ASSERT_EQUAL_STRING("stash@{0}", EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                                     .text_read = &s_stashes.text, .at = s_stashes.item[0].name));
    const char *const subject = EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                           .text_read = &s_stashes.text, .at = s_stashes.item[0].subject);
    const unsigned long long length = CLI_UNITY_LENGTH(subject);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(9ULL, length);
    TEST_ASSERT_EQUAL_STRING("half done", subject + length - 9u);
}

void test_a_commit_of_another_branch_is_listing(void)
{
    char picked[NAME_MAX_LEN];
    topic_committed(picked);
    g_platform_guard->buf_release(s_commits.text.bytes, g_git_owner);
    s_commits.text.bytes = EMBED_NULL;
    s_commits.text.used = 0ULL;
    s_commits.text.capacity = 0ULL;
    EMBED_CALL(cli_git_root_file_err_msg.elsewhere, CliGitRootFileErrMsgCfg, .root = git_history_s_root,
               .found = &s_commits);
    TEST_ASSERT_EQUAL_UINT(1u, s_commits.count);
    TEST_ASSERT_EQUAL_STRING(picked, EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                                .text_read = &s_commits.text, .at = s_commits.item[0].id));
}

void test_a_commit_is_cherry_picked_onto_this_branch_and_is_no_longer_elsewhere(void)
{
    char picked[NAME_MAX_LEN];
    char out[1024];
    VerbaLinea err_msg = {git_history_s_error, EMBED_SIZEOF(git_history_s_error), 0ULL};
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    topic_committed(picked);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_git_root_file.cherry_pick, CliGitRootFileCfg, .root = git_history_s_root,
                                .id = picked, .out = &line, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(file_there(git_history_s_root, "c.txt"));
    TEST_ASSERT_TRUE(git_history_git_run_result(git_history_s_root, "log", "-1", "--format=%s", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("on topic", git_history_s_out);
    g_platform_guard->buf_release(s_commits.text.bytes, g_git_owner);
    s_commits.text.bytes = EMBED_NULL;
    s_commits.text.used = 0ULL;
    s_commits.text.capacity = 0ULL;
    EMBED_CALL(cli_git_root_file_err_msg.elsewhere, CliGitRootFileErrMsgCfg, .root = git_history_s_root,
               .found = &s_commits);
    TEST_ASSERT_EQUAL_UINT(0u, s_commits.count);
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_git[] = {
    "test_git_with_no_tree_open_is_refused",
    "test_a_branchs_line_has_its_own_color",
    "test_a_column_joins_where_it_began",
    "test_a_lists_texts_are_stored_read_moved_into_a_cell_when_located_and_released",
    "test_a_merge_in_conflict_has_its_three_stages_and_a_clean_file_none",
    "test_a_merged_branch_has_its_own_column",
    "test_each_column_continues_end_anothers_commit",
    "test_each_lists_texts_are_released",
    "test_one_column_remains_after_the_join",
    "test_the_commit_contains_that_file_alone",
    "test_the_commit_contains_the_part",
    "test_the_first_commit_ends_the_column",
    "test_the_merge_opens_the_column",
    "test_the_tree_is_on_a_new_branch_with_its_last_commits_subject",
    "test_what_was_staged_apart_stays_staged",
    EMBED_NULL};
static const char *const s_fixture_git_history[] = {
    "test_a_commit_lists_the_files_it_changed_a_rename_with_the_name_it_had",
    "test_the_graph_contains_every_commit_its_branch_and_its_author",
    "test_a_search_finds_a_commit_each_word_in_any_case",
    "test_each_line_has_the_commit_that_last_changed_it_a_new_line_none",
    "test_a_lines_commit_has_its_author_path_and_parent",
    "test_a_trees_repositories_are_listing_with_their_branches",
    "test_a_files_lines_commits_have_its_path_in_the_tree",
    "test_a_new_inner_repository_accepts_its_own_files_first_commit",
    "test_every_change_is_stashed_new_files_with_them",
    "test_a_stash_is_listing_with_its_message",
    "test_a_commit_of_another_branch_is_listing",
    "test_a_commit_is_cherry_picked_onto_this_branch_and_is_no_longer_elsewhere",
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
