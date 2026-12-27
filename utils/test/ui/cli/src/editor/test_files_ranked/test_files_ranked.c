// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_files_ranked.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/files_ranked.c
//
// Its cases come from the first suites test_files and test_files_rank.
//
// test_files.c: a paste copies or moves and writes over nothing. A file and a folder go to a tree on another machine
// a part at a time. A file and a folder that come in arrive whole, and each file reports its end. A tree in a folder
// that its repository ignores lists its files from the disk. Git tracks a file in a folder that starts after git's
// view, and not one in an ignored folder
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/code/symbols.h"
#include "includes/program/command_line/commands.h"
#include "includes/text/text.h"
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/editor/files.h"
#include "ui/cli/src/editor/files_internal.h"
#include "ui/cli/src/editor/files_search_hits.h"
#include "ui/cli/src/text/base64.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_root[PATH_MAX_LEN];

// a file of the tree `root` written at `name`, `size` bytes of `bytes`
static void bytes_written(const char *root, const char *name, const void *bytes, unsigned long long size)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = name, .joined = path);
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                        .bytes = bytes, .size = size),
                             name);
}

static void files_set_up(void)
{
    cli_unity_begun();
}

static void files_tear_down(void)
{
    tree_forgotten();
}

void test_a_tree_unread_is_read_behind_the_window_until_it_is_listed(void)
{
    cli_unity_folder("files_behind", s_root);
    bytes_written(s_root, "a.txt", "x", 1ULL);
    tree_forgotten();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_root_paths.unread, FilesRootPathsCfg, .root = s_root));
    EMBED_CALL(cli_files_root_paths.read_behind, FilesRootPathsCfg, .root = s_root);
    const unsigned long long until = clock_milliseconds() + 10000ULL;
    while (EMBED_CALL(cli_files_root_paths.unread, FilesRootPathsCfg, .root = s_root) && (clock_milliseconds() < until))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 5u);
    }
    TEST_ASSERT_FALSE(EMBED_CALL(cli_files_root_paths.unread, FilesRootPathsCfg, .root = s_root));
    // the warm of a tree listed already makes no second listing
    EMBED_CALL(cli_files_root_paths.warm, FilesRootPathsCfg, .root = s_root);
    EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 50u);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_files_root_paths.unread, FilesRootPathsCfg, .root = s_root));
}

// ---- the cases of the first suite test_files_rank ----

static char s_error[1024];

static VerbaLinea s_err_msg;

static void files_rank_set_up(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
}

static void files_rank_tear_down(void)
{
}

// the max rows and places of a row the test reads off a find's answer
#define RANKED_ROWS 10u

#define RANKED_HITS 16u

// The answer of the last find, read off the files module's cell in the callback. It holds the count, whether a cell
// came, and whether the read of the tree runs. Then each row, its path and its places
typedef struct
{
    unsigned int count;
    int cell;
    int reading;
    CliFileRanked row[RANKED_ROWS];
    char path[RANKED_ROWS][PATH_MAX_LEN];
    unsigned int hit[RANKED_ROWS][RANKED_HITS];
} RankedRead;

// the ranked tree's folder, and the answer of the last find
static char s_tree[PATH_MAX_LEN];

static RankedRead s_ranked;

// the answer of a find read into s_ranked, at max RANKED_ROWS rows
static void ranked_read(const CliFilesRankedEachCfg *each)
{
    const CliFilesRanked *const ranked = each->ranked;
    s_ranked.count = ranked->count;
    s_ranked.cell = ranked->cell != EMBED_NULL;
    s_ranked.reading = ranked->reading;
    for (unsigned int at = 0u; (at < ranked->count) && (at < RANKED_ROWS); at += 1u)
    {
        TEST_ASSERT_TRUE(EMBED_CALL(cli_files_root_rows.ranked_at, FilesRankedAtCfg, .ranked = ranked, .index = at,
                                    .row_out = &s_ranked.row[at], .path_out = s_ranked.path[at],
                                    .hits_out = s_ranked.hit[at], .hits_max = RANKED_HITS));
    }
}

// the file `name` of the ranked tree written, its folder `folder` made first where it is not EMBED_NULL
static void tree_file(const char *folder, const char *name)
{
    if (folder != EMBED_NULL)
    {
        char path[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = folder, .joined = path);
        (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
    }
    cli_unity_file(s_tree, name, "x");
}

// the tree of the ranked finds, made and listed the first time a test asks for it
static void tree_listed(void)
{
    if (s_tree[0] == '\0')
    {
        cli_unity_folder("build/harness/files_rank_tree", s_tree);
        // a repository of its own, so that git lists its files and not the ignored folder it is in
        const char *const init[2] = {"init", "-q"};
        cli_unity_git(s_tree, init, 2u);
        tree_file("src", "src/view.rs");
        tree_file(EMBED_NULL, "src/view_model.rs");
        tree_file(EMBED_NULL, "src/review.rs");
        tree_file("a", "a/notes.txt");
        tree_file("b", "b/notes.txt");
    }
    EMBED_CALL(symbols_context.tree_list, SymbolsContextCfg, .root = s_tree);
}

// the files of `root` that answer `query` with `fuzzy`, `recents` of `recent` ranked lately, into s_ranked: how many
static unsigned int ranked(const char *root, const char *query, int fuzzy, const char *const *recent,
                           unsigned int recents)
{
    s_ranked = (RankedRead){0};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_root_rows.ranked_find, FilesRootRowsCfg, .root = root, .query = query,
                                .recent = recent, .recents = recents, .max = RANKED_ROWS, .fuzzy = fuzzy,
                                .each = ranked_read));
    return s_ranked.count;
}

void test_a_name_as_typed_outranks_one_that_starts_with_it_which_outranks_a_longer_match(void)
{
    tree_listed();
    TEST_ASSERT_EQUAL_UINT(3u, ranked(s_tree, "view", 1, EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("src/view.rs", s_ranked.path[0]);
    TEST_ASSERT_EQUAL_STRING("src/view_model.rs", s_ranked.path[1]);
    TEST_ASSERT_EQUAL_STRING("src/review.rs", s_ranked.path[2]);
    TEST_ASSERT_TRUE(s_ranked.row[0].score > s_ranked.row[1].score);
    TEST_ASSERT_TRUE(s_ranked.row[1].score > s_ranked.row[2].score);
    TEST_ASSERT_FALSE(s_ranked.reading);
    // the name's characters the match took, counted in the path's characters
    TEST_ASSERT_EQUAL_UINT(4u, s_ranked.row[0].hit_count);
    TEST_ASSERT_EQUAL_UINT(4u, s_ranked.hit[0][0]);
    TEST_ASSERT_EQUAL_UINT(7u, s_ranked.hit[0][3]);
}

void test_a_file_opened_lately_outranks_an_equal_match(void)
{
    tree_listed();
    TEST_ASSERT_EQUAL_UINT(2u, ranked(s_tree, "notes", 1, EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("a/notes.txt", s_ranked.path[0]);
    const char *const recent[1] = {"b/notes.txt"};
    TEST_ASSERT_EQUAL_UINT(2u, ranked(s_tree, "notes", 1, recent, 1u));
    TEST_ASSERT_EQUAL_STRING("b/notes.txt", s_ranked.path[0]);
    TEST_ASSERT_EQUAL_STRING("a/notes.txt", s_ranked.path[1]);
}

void test_with_fuzzy_off_a_path_answers_only_where_it_contains_the_query(void)
{
    tree_listed();
    TEST_ASSERT_EQUAL_UINT(1u, ranked(s_tree, "vmr", 1, EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_UINT(0u, ranked(s_tree, "vmr", 0, EMBED_NULL, 0u));
    TEST_ASSERT_FALSE(s_ranked.cell);
    TEST_ASSERT_EQUAL_UINT(2u, ranked(s_tree, "ew.r", 0, EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_UINT(4u, s_ranked.row[0].hit_count);
}

void test_with_the_tree_unread_only_the_recent_files_answer_and_reading_is_1(void)
{
    tree_listed();
    static char s_other[PATH_MAX_LEN];
    cli_unity_folder("build/harness/files_rank_other", s_other);
    cli_unity_file(s_other, "one.c", "x");
    const char *const recent[2] = {"x/one.c", "y/two.c"};
    TEST_ASSERT_EQUAL_UINT(1u, ranked(s_other, "one", 1, recent, 2u));
    TEST_ASSERT_EQUAL_STRING("x/one.c", s_ranked.path[0]);
    TEST_ASSERT_TRUE(s_ranked.reading);
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_files[] = {"test_a_tree_unread_is_read_behind_the_window_until_it_is_listed",
                                              EMBED_NULL};
static const char *const s_fixture_files_rank[] = {
    "test_a_name_as_typed_outranks_one_that_starts_with_it_which_outranks_a_longer_match",
    "test_a_file_opened_lately_outranks_an_equal_match",
    "test_with_fuzzy_off_a_path_answers_only_where_it_contains_the_query",
    "test_with_the_tree_unread_only_the_recent_files_answer_and_reading_is_1", EMBED_NULL};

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
    if (fixture_holds(s_fixture_files))
    {
        files_set_up();
    }
    if (fixture_holds(s_fixture_files_rank))
    {
        files_rank_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_files))
    {
        files_tear_down();
    }
    if (fixture_holds(s_fixture_files_rank))
    {
        files_rank_tear_down();
    }
}
