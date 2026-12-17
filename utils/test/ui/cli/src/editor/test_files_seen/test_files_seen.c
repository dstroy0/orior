// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_files_seen.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/files_seen.c
//
// Its cases come from the first suites test_pool and test_files.
//
// test_pool.c: the memory pool: a pool emptied for a request is idle, a cell is counted to the owner named and
// listed in the audit, a take past the pool is refused, the owner table holds the owners declared, a file of whole
// pages in a cell is measured and searched past its end, and a movable cell moves at a quiet time with its bytes. The
// cases run in source order: the mover's is last, the pool not being made anew once the option is assigned
#include "embed_types.h"
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/code/symbols.h"
#include "ui/cli/src/code/symbols_internal.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/commands.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/editor/files.h"
#include "ui/cli/src/editor/files_internal.h"
#include "ui/cli/src/editor/files_search_hits.h"
#include "ui/cli/src/plugins/plugins.h"
#include "ui/cli/src/text/base64.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#define PAGE 4096ULL

static char s_bytes[2u * PAGE];

static char s_folder[CLI_PATH_MAX_LEN];

// a found path counted
static void path_counted(const CliEachPathLengthCfg *args)
{
    void *context = args->context;
    *(unsigned int *)context += 1u;
}

static void pool_set_up(void)
{
    cli_unity_begun();
    cli_unity_folder("pool", s_folder);
    for (unsigned long long at = 0ULL; at < sizeof(s_bytes); at += 1ULL)
    {
        // a character of the alphabet
        s_bytes[at] = (char)('a' + (at % 26ULL));
    }
}

static void pool_tear_down(void)
{
    cli_unity_parsed_released();
}

void test_a_walk_finds_the_folders_files(void)
{
    unsigned int found = 0u;
    EMBED_CALL(cli_files_root_each_context.walk, CliFilesRootEachContextCfg, .root = ".", .each = path_counted,
               .context = &found);
    TEST_ASSERT_NOT_EQUAL(0u, found);
}

void test_the_walks_and_the_lists_cells_are_released(void)
{
    unsigned int found = 0u;
    EMBED_CALL(cli_files_root_each_context.walk, CliFilesRootEachContextCfg, .root = ".", .each = path_counted,
               .context = &found);
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_cli_files_views_owner));
}

// ---- the cases of the first suite test_files ----

static const char *const s_init[2] = {"init", "-q"};

static char s_out[1u << 16u];

static char s_root[CLI_PATH_MAX_LEN];

static char s_error[1024];

// a file of the tree `root` written at `name`, `size` bytes of `bytes`
static void bytes_written(const char *root, const char *name, const void *bytes, unsigned long long size)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = name, .joined = path);
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                        .bytes = bytes, .size = size),
                             name);
}

// the folder `name` of the tree `root` made with every folder above it, its path in `path`
static void folder_created(const char *root, const char *name, char *path)
{
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = name, .joined = path);
    for (char *at = path + CLI_UNITY_LENGTH(root) + 1u; at[0] != '\0'; at += 1)
    {
        if (at[0] == '/')
        {
            at[0] = '\0';
            (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
            at[0] = '/';
        }
    }
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
}

// a repository whose ignored folder holds a tree, the tree's path in `tree`
static void ignored_tree_written(char *tree)
{
    char repo[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    cli_unity_folder("files_listing", repo);
    folder_created(repo, "runs/tree/src", path);
    bytes_written(repo, ".gitignore", "runs/\n", 6ULL);
    bytes_written(repo, "runs/tree/a.js", "one", 3ULL);
    bytes_written(repo, "runs/tree/src/b.js", "two", 3ULL);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = repo,
                                .request = s_init, .count = 2u, .out = &out, .err_msg = &err_msg));
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = repo, .relative = "runs/tree", .joined = tree);
}

static void files_set_up(void)
{
    cli_unity_begun();
}

static void files_tear_down(void)
{
    cli_tree_forgotten();
}

// What a view passes the suite's callback, copied out. It holds the calls, the files' count, the first path, and
// the files module's cells in use during the call
typedef struct
{
    unsigned int calls;
    unsigned int count;
    char first[CLI_PATH_MAX_LEN];
    unsigned long long in_use;
} FilesSeen;

// the view the files module passes, copied into the suite's record
static void files_seen(const CliFilesEachCfg *args)
{
    FilesSeen *const seen = args->context;
    seen->calls += 1u;
    seen->count = args->files->count;
    seen->in_use = mmgr_owner_in_use(g_cli_files_views_owner);
    (void)EMBED_CALL(cli_files_view_read.at, CliFilesViewCfg, .view = args->files, .index = 0u,
                     .path_out = seen->first);
}

static char s_listed[1024];

static VerbaLinea s_listed_line = {s_listed, sizeof(s_listed), 0ULL};

// a listed path written after the others, `|` between them
static void path_recorded(const CliEachPathLengthCfg *args)
{
    mmgr_line_put(&s_listed_line, (s_listed_line.at > 0ULL) ? "|" : "");
    mmgr_line_put_n(&s_listed_line, args->path, args->length);
}

void test_a_paste_copies_and_moves_and_numbers_a_name_the_folder_holds(void)
{
    char folder[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    cli_unity_folder("files_paste", s_root);
    folder_created(s_root, "into", folder);
    folder_created(s_root, "tree/inner", folder);
    bytes_written(s_root, "notes.txt", "a", 1ULL);
    bytes_written(s_root, "into/notes.txt", "b", 1ULL);
    bytes_written(s_root, "tree/inner/c.txt", "c", 1ULL);
    // a copy of notes.txt into a folder that holds the name takes a number
    const char *const copied[1] = {"notes.txt"};
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_files_paste, CliFilesPasteCfg, .root = s_root, .into = "into",
                                        .from = copied, .count = 1u, .out = &out, .err_msg = &err_msg),
                             s_error);
    (void)mmgr_line_finish(&out);
    CLI_TEST_ASSERT_TEXT("[{\"from\":\"notes.txt\",\"to\":\"into/notes (2).txt\"}]", s_out, out.at);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "notes.txt", .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path));
    // a folder moves whole, what it contains with it
    out.at = 0ULL;
    const char *const moved[1] = {"tree"};
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_files_paste, CliFilesPasteCfg, .root = s_root, .into = "into",
                                        .from = moved, .count = 1u, .moving = 1, .out = &out, .err_msg = &err_msg),
                             s_error);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "into/tree/inner/c.txt", .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path));
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "tree", .joined = path);
    TEST_ASSERT_FALSE(EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = path));
    // a folder goes into no folder inside itself
    out.at = 0ULL;
    const char *const into_itself[1] = {"into"};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_files_paste, CliFilesPasteCfg, .root = s_root, .into = "into/tree",
                                 .from = into_itself, .count = 1u, .out = &out, .err_msg = &err_msg));
}

void test_a_tree_its_repository_ignores_lists_its_files_from_the_disk(void)
{
    char tree[CLI_PATH_MAX_LEN];
    ignored_tree_written(tree);
    const CliFiles *const files = EMBED_CALL(cli_files_view_internal.view, CliFilesRootPathsCfg, .root = tree);
    TEST_ASSERT_NOT_NULL(files);
    TEST_ASSERT_EQUAL_UINT64(2ULL, files->count);
    TEST_ASSERT_EQUAL_STRING("a.js", EMBED_CALL(cli_files.at, CliFilesCfg, .files = files, .index = 0u));
    TEST_ASSERT_EQUAL_STRING("src/b.js", EMBED_CALL(cli_files.at, CliFilesCfg, .files = files, .index = 1u));
    EMBED_CALL(cli_files_let_internal.let, CliFilesCfg, .files = files);
}

void test_the_files_go_to_the_callback_once_and_their_cell_goes_back_before_the_return(void)
{
    char tree[CLI_PATH_MAX_LEN];
    ignored_tree_written(tree);
    const unsigned long long before = mmgr_owner_in_use(g_cli_files_views_owner);
    FilesSeen seen = {0u, 0u, {0}, 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_root_paths.each, CliFilesRootPathsCfg, .root = tree, .each = files_seen,
                                .context = &seen));
    TEST_ASSERT_EQUAL_UINT(1u, seen.calls);
    TEST_ASSERT_EQUAL_UINT(2u, seen.count);
    TEST_ASSERT_EQUAL_STRING("a.js", seen.first);
    TEST_ASSERT_TRUE(seen.in_use > before);
    TEST_ASSERT_EQUAL_UINT64(before, mmgr_owner_in_use(g_cli_files_views_owner));
}

void test_the_types_view_records_each_files_name_and_ending_once(void)
{
    char tree[CLI_PATH_MAX_LEN];
    ignored_tree_written(tree);
    const CliFiles *const types = EMBED_CALL(cli_files_view_internal.types_view, CliFilesRootPathsCfg, .root = tree);
    TEST_ASSERT_NOT_NULL(types);
    TEST_ASSERT_EQUAL_UINT64(3ULL, types->count);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_path_type.contains, CliFilesPathTypeCfg, .files = types, .path = ".js"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_path_type.contains, CliFilesPathTypeCfg, .files = types, .path = "a.js"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_path_type.contains, CliFilesPathTypeCfg, .files = types, .path = "b.js"));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_files_path_type.contains, CliFilesPathTypeCfg, .files = types, .path = ".lean"));
    EMBED_CALL(cli_files_let_internal.let, CliFilesCfg, .files = types);
}

void test_the_files_report_what_the_views_and_their_lists_use_of_the_series_cellularum(void)
{
    char tree[CLI_PATH_MAX_LEN];
    char report[256];
    VerbaLinea report_line = {report, sizeof(report), 0ULL};
    ignored_tree_written(tree);
    EMBED_CALL(cli_files_let_internal.let, CliFilesCfg,
               .files = EMBED_CALL(cli_files_view_internal.view, CliFilesRootPathsCfg, .root = tree));
    EMBED_CALL(cli_files_root_out_dir.cells_usage_write, CliFilesRootOutDirCfg, .out = &report_line);
    (void)mmgr_line_finish(&report_line);
    const char *const mark = cellul.chr(&(CatenaFinitaCfg){.src = report, .cap = CLI_POOL_BYTES, .byte = ' '});
    TEST_ASSERT_NOT_NULL_MESSAGE(mark, report);
    TEST_ASSERT_NOT_EQUAL_MESSAGE('0', mark[1], report);
}

void test_a_folder_and_a_file_are_created_with_the_folders_above_them(void)
{
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    cli_unity_folder("files_created", s_root);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_root_out_dir.create_folder, CliFilesRootOutDirCfg, .root = s_root,
                                .dir = "made/deep/er", .err_msg = &err_msg));
    // the call refuses a folder there already, with why
    err_msg.at = 0ULL;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_files_root_out_dir.create_folder, CliFilesRootOutDirCfg, .root = s_root,
                                 .dir = "made/deep/er", .err_msg = &err_msg));
    TEST_ASSERT_NOT_EQUAL(0ULL, err_msg.at);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_root_err_msg_text.create_file, CliFilesRootErrMsgTextCfg, .root = s_root,
                                .file = "made/deep/er/x.txt", .err_msg = &err_msg));
    // the call refuses a file there already and keeps its text
    bytes_written(s_root, "made/deep/er/x.txt", "one", 3ULL);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_files_root_err_msg_text.create_file, CliFilesRootErrMsgTextCfg, .root = s_root,
                                 .file = "made/deep/er/x.txt", .err_msg = &err_msg));
    cli_tree_forgotten();
    const CliFiles *const files = EMBED_CALL(cli_files_view_internal.view, CliFilesRootPathsCfg, .root = s_root);
    TEST_ASSERT_NOT_NULL(files);
    int listed = 0;
    for (unsigned int at = 0u; at < files->count; at += 1u)
    {
        listed = listed ||
                 cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_files.at, CliFilesCfg, .files = files, .index = at),
                                              .other = "made/deep/er/x.txt",
                                              .cap = CLI_PATH_MAX_LEN});
    }
    EMBED_CALL(cli_files_let_internal.let, CliFilesCfg, .files = files);
    TEST_ASSERT_TRUE(listed);
}

void test_the_repository_names_the_paths_it_ignores(void)
{
    static const char *const s_paths[2] = {"a.log", "a.c"};
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    cli_unity_folder("files_ignored_read", s_root);
    bytes_written(s_root, ".gitignore", "*.log\n", 6ULL);
    bytes_written(s_root, "a.log", "one", 3ULL);
    bytes_written(s_root, "a.c", "two", 3ULL);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = s_root,
                                .request = s_init, .count = 2u, .out = &out, .err_msg = &err_msg));
    cli_tree_forgotten();
    unsigned char ignored[2] = {0u, 0u};
    EMBED_CALL(cli_files_root_paths.ignored_read, CliFilesRootPathsCfg, .root = s_root, .paths = s_paths, .count = 2u,
               .ignored = ignored);
    TEST_ASSERT_EQUAL_UINT(1u, ignored[0]);
    TEST_ASSERT_EQUAL_UINT(0u, ignored[1]);
}

void test_a_path_through_the_repositorys_folder_or_a_target_folder_is_skipped(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_git.path_skip, CliFilesGitCfg, .git = 0, .path = ".git/HEAD"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_git.path_skip, CliFilesGitCfg, .git = 0, .path = "crate/target/debug/a"));
    // where git decides the rest, the target folder is git's to ignore
    TEST_ASSERT_FALSE(EMBED_CALL(cli_files_git.path_skip, CliFilesGitCfg, .git = 1, .path = "crate/target/debug/a"));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_files_git.path_skip, CliFilesGitCfg, .git = 0, .path = "src/targets.c"));
}

void test_a_folders_entries_are_listed_in_a_cell_and_a_folder_listed_by_the_same_means(void)
{
    char path[CLI_PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    cli_unity_folder("files_entries", s_root);
    folder_created(s_root, "sub", path);
    bytes_written(s_root, "a.txt", "x", 1ULL);
    bytes_written(s_root, "sub/b.txt", "y", 1ULL);
    cli_tree_forgotten();
    CliFileEntries *const top = EMBED_CALL(cli_files_listing.entries_alloc, CliFilesEntriesCfg, .root = s_root,
                                           .dir = "", .owner = g_cli_text_owner, .err_msg = &err_msg);
    TEST_ASSERT_NOT_NULL(top);
    TEST_ASSERT_EQUAL_UINT(2u, top->count);
    g_platform_guard->buf_release(top, g_cli_text_owner);
    s_listed_line.at = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_root_each.folder_list, CliFilesRootEachCfg, .root = s_root, .folder = "sub",
                                .git = 0, .each = path_recorded, .context = NULL));
    (void)mmgr_line_finish(&s_listed_line);
    TEST_ASSERT_EQUAL_STRING("sub/b.txt", s_listed);
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_pool[] = {"test_a_walk_finds_the_folders_files",
                                             "test_the_walks_and_the_lists_cells_are_released", NULL};
static const char *const s_fixture_files[] = {
    "test_a_paste_copies_and_moves_and_numbers_a_name_the_folder_holds",
    "test_a_tree_its_repository_ignores_lists_its_files_from_the_disk",
    "test_the_files_go_to_the_callback_once_and_their_cell_goes_back_before_the_return",
    "test_the_types_view_records_each_files_name_and_ending_once",
    "test_the_files_report_what_the_views_and_their_lists_use_of_the_series_cellularum",
    "test_a_folder_and_a_file_are_created_with_the_folders_above_them",
    "test_the_repository_names_the_paths_it_ignores",
    "test_a_path_through_the_repositorys_folder_or_a_target_folder_is_skipped",
    "test_a_folders_entries_are_listed_in_a_cell_and_a_folder_listed_by_the_same_means",
    NULL};

// whether the case that runs is among `cases`
static int fixture_holds(const char *const *cases)
{
    for (unsigned int at = 0u; cases[at] != NULL; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = Unity.CurrentTestName, .other = cases[at], .cap = CLI_POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    if (fixture_holds(s_fixture_pool))
    {
        pool_set_up();
    }
    if (fixture_holds(s_fixture_files))
    {
        files_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_pool))
    {
        pool_tear_down();
    }
    if (fixture_holds(s_fixture_files))
    {
        files_tear_down();
    }
}
