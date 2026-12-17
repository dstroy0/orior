// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_symbols_table.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/symbols_table.c
//
// Its cases come from the first suite test_symbols.
//
// test_symbols.c: Python's, Rust's, scripts', C's and the other languages' declarations are read; scores rank the name
// itself first; a first reading reports how far it has gone and a stop stores what it read; the tree is read and a file
// read again once it changes; a call's signature is read from the tree; a name's definition in effect is found through
// includes, conditions and the compilation database's defines; a slice is cut for a view; and a name's usages,
// definition, completions, hints, spans, bracket pair and call hierarchy are read
#include "ui/cli/src/code/symbols.h"
#include "ui/cli/src/code/symbols_tree.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the tree the cases over a walked tree read: a header, a definition and a file that calls it, walked once for the
// process
static const char s_shape_text[] = "#ifndef SHAPE_H\n#define SHAPE_H\nint area(int side);\n#define SIDES 4\n#endif\n";

static const char s_area_text[] = "#include \"shape.h\"\nint area(int n)\n{\n    return n * n * SIDES;\n}\n";

static const char s_use_text[] =
    "#include \"shape.h\"\nint total(int n)\n{\n    int w = area(n) + SIDES;\n    return w + area(1);\n}\n";

static char s_tree[CLI_PATH_MAX_LEN];

static int s_begun;

// the tree written and walked, waited for as the window waits for it
static void tree_begun(void)
{
    if (s_begun)
    {
        return;
    }
    s_begun = 1;
    cli_unity_folder("build/harness/symbols_tree", s_tree);
    const char *const init[2] = {"init", "-q"};
    cli_unity_git(s_tree, init, 2u);
    char src[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_tree, .relative = "src", .joined = src);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = src);
    cli_unity_file(s_tree, "src/shape.h", s_shape_text);
    cli_unity_file(s_tree, "src/area.c", s_area_text);
    cli_unity_file(s_tree, "src/use.c", s_use_text);
    const char *const add[2] = {"add", "-A"};
    cli_unity_git(s_tree, add, 2u);
    EMBED_CALL(cli_symbols_context.tree_list, CliSymbolsContextCfg, .root = s_tree);
    EMBED_CALL(cli_symbols_root.tree_walk, CliSymbolsRootCfg, .root = s_tree);
    CliWake pause = CLI_WAKE_INIT;
    const unsigned long long last_ms = cli_clock_milliseconds() + 10000ULL;
    while (cli_tree_unwalked() && (cli_clock_milliseconds() < last_ms))
    {
        (void)EMBED_CALL(cli_wake_internal.wake_wait_for, CliWakeCtx, .wake = &pause, .milliseconds_u64 = 5ULL);
    }
    TEST_ASSERT_FALSE_MESSAGE(cli_tree_unwalked(), "the tree is walked");
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

static char s_stamps[1024];

static VerbaLinea s_stamp_line;

// a change the tree stamps written on a line of s_stamp_line
static void stamp_recorded(const CliEachPathTypeCfg *args)
{
    mmgr_line_put(&s_stamp_line, args->path);
    mmgr_line_ch(&s_stamp_line, '\n');
}

void test_a_branchs_copy_gives_its_path_and_declarations_and_a_moved_stamp_is_reported(void)
{
    tree_begun();
    const unsigned int file = EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = "src/area.c");
    TEST_ASSERT_NOT_EQUAL(CLI_BRANCHES_MAX, file);
    CliTreeBranch branch;
    EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &branch);
    TEST_ASSERT_NOT_NULL(branch.cell);
    EMBED_CALL(cli_symbols_tree.branch_cell_count, CliSymbolsTreeCfg, .bytes = branch.bytes);
    char *const scratch = cli_branch_copy_alloc();
    TEST_ASSERT_NOT_NULL(scratch);
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = branch.cell, .offset = 0u, .dst = scratch, .bytes = (embed_word)branch.bytes});
    TEST_ASSERT_EQUAL_STRING("src/area.c",
                             EMBED_CALL(cli_symbols_tree_branch_scratch.branch_copy_path,
                                        CliSymbolsTreeBranchScratchCfg, .branch = &branch, .scratch_read = scratch));
    const CliDeclaration *const declarations =
        EMBED_CALL(cli_symbols_tree_branch_scratch.branch_copy_declarations, CliSymbolsTreeBranchScratchCfg,
                   .branch = &branch, .scratch_read = scratch);
    TEST_ASSERT_NOT_NULL(declarations);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(1u, branch.count);
    int area_declared = 0;
    for (unsigned int at = 0u; at < branch.count; at += 1u)
    {
        const char *const name = scratch + declarations[at].name;
        area_declared |= (declarations[at].length == 4u) && (name[0] == 'a') && (name[1] == 'r') && (name[2] == 'e') &&
                         (name[3] == 'a');
    }
    TEST_ASSERT_TRUE_MESSAGE(area_declared, "area is declared in src/area.c");
    g_platform_guard->buf_release(scratch, mmgr_owner_of_buf(platform_pool_series(), scratch));
    // a file written anew moves its stamp, which the tree reports where nothing else reports its changes
    s_stamp_line = (VerbaLinea){s_stamps, sizeof(s_stamps), 0ULL};
    cli_unity_file(s_tree, "src/use.c",
                   "#include \"shape.h\"\nint use(void)\n{\n    return area(1) + area(2) + SIDES;\n}\n");
    EMBED_CALL(cli_symbols_context.tree_stamp, CliSymbolsContextCfg, .root = s_tree, .emit = stamp_recorded,
               .context = NULL);
    (void)mmgr_line_finish(&s_stamp_line);
    CLI_TEST_ASSERT_CONTAINS("src/use.c", s_stamps);
}

void test_a_branch_is_joined_read_counted_and_let_go_and_the_tree_cleared_last(void)
{
    tree_begun();
    unsigned int before = 0u;
    unsigned long long bytes = 0ULL;
    EMBED_CALL(cli_symbols_tree_count.branch_files_count, CliSymbolsTreeCountCfg, .count = &before,
               .bytes_u64s = &bytes);
    TEST_ASSERT_EQUAL_UINT(3u, before);
    const unsigned int file =
        EMBED_CALL(cli_symbols_tree_path.branch_exists, CliSymbolsTreePathCfg, .path = "src/new.c", .folder = 0);
    TEST_ASSERT_NOT_EQUAL(CLI_BRANCHES_MAX, file);
    TEST_ASSERT_EQUAL_UINT(file,
                           EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = "src/new.c"));
    CliTreeBranch branch;
    EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &branch);
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_symbols_tree_branch_path.branch_path_read, CliSymbolsTreeBranchPathCfg, .branch = &branch,
               .path_out = path);
    TEST_ASSERT_EQUAL_STRING("src/new.c", path);
    // a branch written at its place reads back the same
    branch.written = 12345ULL;
    EMBED_CALL(cli_symbols_tree_at.branch_write, CliSymbolsTreeAtCfg, .file = file, .branch = &branch);
    CliTreeBranch written;
    EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &written);
    TEST_ASSERT_EQUAL_UINT64(12345ULL, written.written);
    TEST_ASSERT_EQUAL_PTR(branch.cell, written.cell);
    unsigned int after = 0u;
    EMBED_CALL(cli_symbols_tree_count.branch_files_count, CliSymbolsTreeCountCfg, .count = &after,
               .bytes_u64s = &bytes);
    TEST_ASSERT_EQUAL_UINT(before + 1u, after);
    EMBED_CALL(cli_symbols_tree_file.branch_leave, CliSymbolsTreeFileCfg, .file = file);
    EMBED_CALL(cli_symbols_tree_count.branch_files_count, CliSymbolsTreeCountCfg, .count = &after,
               .bytes_u64s = &bytes);
    TEST_ASSERT_EQUAL_UINT(before, after);
    TEST_ASSERT_EQUAL_UINT(CLI_BRANCHES_MAX,
                           EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = "src/new.c"));
    cli_tree_walk_stop();
    cli_tree_clear();
    EMBED_CALL(cli_symbols_tree_count.branch_files_count, CliSymbolsTreeCountCfg, .count = &after,
               .bytes_u64s = &bytes);
    TEST_ASSERT_EQUAL_UINT(0u, after);
}
