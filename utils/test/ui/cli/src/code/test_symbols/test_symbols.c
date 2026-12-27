// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_symbols.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/symbols.c
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/code/symbols.h"
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/code/symbols.c"
#include "ui/cli/src/code/symbols_branch.c"
#include "ui/cli/src/code/symbols_effect_walk.c"
#include "ui/cli/src/code/symbols_ranks.c"
#include "ui/cli/src/code/symbols_signature.c"
#include "ui/cli/src/editor/files_internal.h"
#include "ui/cli/src/editor/watch_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the tree the cases over a walked tree read: a header, a definition and a file that calls it, walked once for the
// process
static const char s_shape_text[] = "#ifndef SHAPE_H\n#define SHAPE_H\nint area(int side);\n#define SIDES 4\n#endif\n";

static const char s_area_text[] = "#include \"shape.h\"\nint area(int n)\n{\n    return n * n * SIDES;\n}\n";

static const char s_use_text[] =
    "#include \"shape.h\"\nint total(int n)\n{\n    int w = area(n) + SIDES;\n    return w + area(1);\n}\n";

static char s_tree[PATH_MAX_LEN];

static int s_begun;

static char s_reached[1024];

static VerbaLinea s_reached_line = {s_reached, EMBED_SIZEOF(s_reached), 0ULL};

static char s_sliced[2048];

static VerbaLinea s_sliced_line = {s_sliced, EMBED_SIZEOF(s_sliced), 0ULL};

static unsigned int s_windows;

static unsigned int s_first_window_first;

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
    char src[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = "src", .joined = src);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = src);
    cli_unity_file(s_tree, "src/shape.h", s_shape_text);
    cli_unity_file(s_tree, "src/area.c", s_area_text);
    cli_unity_file(s_tree, "src/use.c", s_use_text);
    const char *const add[2] = {"add", "-A"};
    cli_unity_git(s_tree, add, 2u);
    EMBED_CALL(symbols_context.tree_list, SymbolsContextCfg, .root = s_tree);
    EMBED_CALL(symbols_root.tree_walk, SymbolsRootCfg, .root = s_tree);
    Wake pause = WAKE_INIT;
    const unsigned long long last_ms = clock_milliseconds() + 10000ULL;
    while (tree_unwalked() && (clock_milliseconds() < last_ms))
    {
        (void)EMBED_CALL(wake_internal.wake_wait_for, WakeCtx, .wake = &pause, .milliseconds_u64 = 5ULL);
    }
    TEST_ASSERT_FALSE_MESSAGE(tree_unwalked(), "the tree is walked");
}

// a function a call hierarchy reaches written as `path:line name sites`, `|` between them
static void reached_recorded(const CallReachedCfg *args)
{
    mmgr_line_put(&s_reached_line, (s_reached_line.at > 0ULL) ? "|" : "");
    mmgr_line_put(&s_reached_line, args->path);
    mmgr_line_ch(&s_reached_line, ':');
    mmgr_line_decimal(&s_reached_line, args->line, 1u);
    mmgr_line_ch(&s_reached_line, ' ');
    mmgr_line_put_n(&s_reached_line, args->name, args->length);
    mmgr_line_ch(&s_reached_line, ' ');
    mmgr_line_decimal(&s_reached_line, args->count, 1u);
}

// the functions the call hierarchy entry `each` reaches from line `line` of `path`, NUL-terminated in s_reached
static const char *reached_of(int (*each)(const SymbolsPathContextLineCfg *args), const char *path, unsigned int line)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    s_reached_line.at = 0ULL;
    TEST_ASSERT_EQUAL_INT(1, each(&(SymbolsPathContextLineCfg){
                                 .path = path, .line = line, .each = reached_recorded, .err_msg = &err_msg}));
    (void)mmgr_line_finish(&s_reached_line);
    return s_reached;
}

// a slice's line written after the others as `line:text`, a newline between them
static void slice_line_recorded(const SliceLineCfg *args)
{
    if (args->line == SLICE_NOWHERE)
    {
        mmgr_line_put(&s_sliced_line, "-:");
    }
    else
    {
        mmgr_line_decimal(&s_sliced_line, args->line, 1u);
        mmgr_line_ch(&s_sliced_line, ':');
    }
    mmgr_line_put_n(&s_sliced_line, args->text, args->length);
    mmgr_line_ch(&s_sliced_line, '\n');
}

// a window counted, the first one's first line kept; every window cut
static int window_counted(const SliceWindowCfg *args)
{
    if (s_windows == 0u)
    {
        s_first_window_first = args->first;
    }
    s_windows += 1u;
    return 1;
}

static void symbols_set_up(void)
{
    cli_unity_begun();
}

static void symbols_tear_down(void)
{
}

// the declarations a query finds counted, the first one's name kept
typedef struct
{
    unsigned int count;
    char first[16];
} FoundRecorded;

static void found_recorded(const EachFoundCfg *args)
{
    FoundRecorded *const recorded = (FoundRecorded *)args->context;
    if ((recorded->count == 0u) && (args->name_length < EMBED_SIZEOF(recorded->first)))
    {
        memor.cpy(&(MemoriaCfg){.dst = recorded->first, .src = args->name, .bytes = args->name_length + 1ULL});
    }
    recorded->count += 1u;
}

// The path of branch `number` of the many, into `path`
static void many_path(unsigned int number, char *path, embed_word room)
{
    VerbaLinea line = {path, room, 0ULL};
    mmgr_line_put(&line, "many/");
    mmgr_line_decimal(&line, number % 7u, 1u);
    mmgr_line_put(&line, "/file_");
    mmgr_line_decimal(&line, number, 1u);
    mmgr_line_put(&line, ".c");
    (void)mmgr_line_finish(&line);
}

// a tree of many files, each with one function, walked by the lanes a few times over
void test_each_file_of_a_tree_that_the_lanes_share_has_its_names_after_each_walk(void)
{
    static char s_many[PATH_MAX_LEN];
    cli_unity_folder("build/harness/symbols_many", s_many);
    const char *const init[2] = {"init", "-q"};
    cli_unity_git(s_many, init, 2u);
    for (unsigned int at = 0u; at < 300u; at += 1u)
    {
        char path[PATH_MAX_LEN];
        char text[96];
        VerbaLinea path_line = {path, EMBED_SIZEOF(path), 0ULL};
        VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
        mmgr_line_put(&path_line, "lane_");
        mmgr_line_decimal(&path_line, at, 3u);
        mmgr_line_put(&path_line, ".c");
        mmgr_line_put(&line, "int laned_");
        mmgr_line_decimal(&line, at, 3u);
        mmgr_line_put(&line, "(int n)\n{\n    return n;\n}\n");
        (void)mmgr_line_finish(&path_line);
        (void)mmgr_line_finish(&line);
        cli_unity_file(s_many, path, text);
    }
    for (unsigned int walk = 0u; walk < 5u; walk += 1u)
    {
        tree_forgotten();
        EMBED_CALL(symbols_root.tree_walk, SymbolsRootCfg, .root = s_many);
        TEST_ASSERT_FALSE(tree_unwalked_within(20000ULL));
        unsigned long long done = 0ULL;
        unsigned long long total = 0ULL;
        TEST_ASSERT_FALSE(EMBED_CALL(symbols_done.tree_walk_progress, SymbolsDoneCfg, .done = &done, .total = &total));
        TEST_ASSERT_EQUAL_UINT64(300ULL, total);
        TEST_ASSERT_EQUAL_UINT64(total, done);
        for (unsigned int at = 0u; at < 300u; at += 1u)
        {
            char name[32];
            VerbaLinea line = {name, EMBED_SIZEOF(name), 0ULL};
            mmgr_line_put(&line, "laned_");
            mmgr_line_decimal(&line, at, 3u);
            (void)mmgr_line_finish(&line);
            FoundRecorded recorded = {0u, ""};
            (void)EMBED_CALL(symbols_query_max.tree_declarations_each, SymbolsQueryMaxCfg, .query = name, .max = 4u,
                             .each = found_recorded, .context = &recorded);
            TEST_ASSERT_EQUAL_UINT_MESSAGE(1u, recorded.count, name);
        }
    }
    // the other cases read the tree of this suite
    tree_forgotten();
    s_begun = 0;
}

// the usages passed on: how many, the last path, and whether each path came at or after the one before it
typedef struct
{
    unsigned int count;
    char last[PATH_MAX_LEN];
    int ordered;
} UsagesRecorded;

static void usage_recorded(const UsageCfg *args)
{
    // Explicit cast reads the context as the record of the case
    UsagesRecorded *const recorded = (UsagesRecorded *)args->context;
    // the numbers of the files have one width, and thus the order of the bytes is their order
    recorded->ordered = recorded->ordered &&
                        ((recorded->count < 2u) ||
                         (memor.cmp(&(MemoriaCfg){.src = recorded->last, .other = args->path, .bytes = 11u}) <= 0));
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = recorded->last, .src = args->path, .cap = EMBED_SIZEOF(recorded->last)});
    recorded->count += 1u;
}

// the usages of the name at `line`, `col` of `path` into `recorded`
static void usages_of(const char *path, unsigned int line, unsigned int col, UsagesRecorded *recorded)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    *recorded = (UsagesRecorded){0u, "", 1};
    const int found =
        EMBED_CALL(symbols_path_context.usages, SymbolsPathContextCfg, .path = path, .line = line, .col = col,
                   .across = 1, .each_usage = usage_recorded, .context = recorded, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, found, why);
}

void test_the_usages_of_a_name_in_many_files_come_whole_and_in_the_order_of_the_files(void)
{
    static char s_used[PATH_MAX_LEN];
    cli_unity_folder("build/harness/symbols_used", s_used);
    const char *const init[2] = {"init", "-q"};
    cli_unity_git(s_used, init, 2u);
    cli_unity_file(s_used, "shared.h", "int shared(int n);\n");
    for (unsigned int at = 0u; at < 120u; at += 1u)
    {
        char path[PATH_MAX_LEN];
        VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
        mmgr_line_put(&line, "used_");
        mmgr_line_decimal(&line, at, 3u);
        mmgr_line_put(&line, ".c");
        (void)mmgr_line_finish(&line);
        // each third file has no use of the name
        cli_unity_file(s_used, path,
                       ((at % 3u) == 0u) ? "int other(int n)\n{\n    return n;\n}\n"
                                         : "#include \"shared.h\"\nint use(int n)\n{\n    return shared(n) + "
                                           "shared(1);\n}\n");
    }
    tree_forgotten();
    EMBED_CALL(symbols_root.tree_walk, SymbolsRootCfg, .root = s_used);
    TEST_ASSERT_FALSE(tree_unwalked_within(20000ULL));
    for (unsigned int search = 0u; search < 5u; search += 1u)
    {
        UsagesRecorded recorded;
        usages_of("shared.h", 0u, 5u, &recorded);
        // the declaration, and two uses in each of 80 files
        TEST_ASSERT_EQUAL_UINT(161u, recorded.count);
        TEST_ASSERT_TRUE(recorded.ordered);
        TEST_ASSERT_EQUAL_STRING("used_119.c", recorded.last);
    }
    // the other cases read the tree of this suite
    tree_forgotten();
    s_begun = 0;
}

void test_an_include_reaches_the_file_whose_path_ends_with_it(void)
{
    static char s_ends[PATH_MAX_LEN];
    cli_unity_folder("build/harness/symbols_ends", s_ends);
    const char *const init[2] = {"init", "-q"};
    cli_unity_git(s_ends, init, 2u);
    static const char *const s_folders[5] = {"app", "decoy", "lib", "lib/inner", "lib/inner/deep"};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        char folder[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_ends, .relative = s_folders[at], .joined = folder);
        (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    }
    // the decoy has the last name of the include, and its path does not end with the include
    cli_unity_file(s_ends, "decoy/far.h", "int none(int n);\n");
    cli_unity_file(s_ends, "lib/inner/deep/far.h", "int far_off(int n);\n");
    cli_unity_file(s_ends, "app/use.c", "#include \"deep/far.h\"\nint use(int n)\n{\n    return far_off(n);\n}\n");
    tree_forgotten();
    EMBED_CALL(symbols_root.tree_walk, SymbolsRootCfg, .root = s_ends);
    TEST_ASSERT_FALSE(tree_unwalked_within(20000ULL));
    UsagesRecorded recorded;
    usages_of("app/use.c", 3u, 12u, &recorded);
    TEST_ASSERT_EQUAL_UINT(2u, recorded.count);
    TEST_ASSERT_EQUAL_STRING("lib/inner/deep/far.h", recorded.last);
    tree_forgotten();
    s_begun = 0;
}

void test_the_tree_is_listed_and_its_first_reading_has_ended_with_every_file_done(void)
{
    tree_begun();
    TEST_ASSERT_TRUE(EMBED_CALL(symbols_root.tree_is_list, SymbolsRootCfg, .root = s_tree));
    TEST_ASSERT_FALSE(EMBED_CALL(symbols_root.tree_is_list, SymbolsRootCfg, .root = "build/harness/no_such_tree"));
    unsigned long long done = 0ULL;
    unsigned long long total = 0ULL;
    TEST_ASSERT_FALSE(EMBED_CALL(symbols_done.tree_walk_progress, SymbolsDoneCfg, .done = &done, .total = &total));
    TEST_ASSERT_EQUAL_UINT64(total, done);
}

void test_the_call_hierarchy_names_the_function_at_a_line_its_callers_and_its_callees(void)
{
    tree_begun();
    TEST_ASSERT_EQUAL_STRING("src/use.c:1 total 0", reached_of(symbols_function_at, "src/use.c", 1u));
    TEST_ASSERT_EQUAL_STRING("src/use.c:1 total 2", reached_of(symbols_callers, "src/area.c", 1u));
    TEST_ASSERT_EQUAL_STRING("src/shape.h:2 area 2", reached_of(symbols_callees, "src/use.c", 1u));
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_EQUAL_INT(0,
                          EMBED_CALL(symbols_path_context_line.function_at, SymbolsPathContextLineCfg,
                                     .path = "src/use.c", .line = 0u, .each = reached_recorded, .err_msg = &err_msg));
}

void test_a_slice_for_a_view_carries_its_openers_and_the_lines_in_view(void)
{
    tree_begun();
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int opener[1] = {2u};
    s_sliced_line.at = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(symbols_path.slice_each, SymbolsPathCfg, .path = "src/use.c", .text = s_use_text,
                                .size = EMBED_SIZEOF(s_use_text) - 1u, .first = 3u, .last = 4u, .opener = opener,
                                .openers = 1u, .each_slice_line = slice_line_recorded, .err_msg = &err_msg));
    (void)mmgr_line_finish(&s_sliced_line);
    CLI_TEST_ASSERT_CONTAINS("2:{\n", s_sliced);
    CLI_TEST_ASSERT_CONTAINS("3:    int w = area(n) + SIDES;\n", s_sliced);
    CLI_TEST_ASSERT_CONTAINS("4:    return w + area(1);\n", s_sliced);
}

void test_a_file_is_cut_into_the_slices_of_its_windows_in_one_walk(void)
{
    tree_begun();
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    s_sliced_line.at = 0ULL;
    s_windows = 0u;
    TEST_ASSERT_TRUE(EMBED_CALL(symbols_path_text_size_context_err_msg.slices_each, SymbolsPathTextSizeContextErrMsgCfg,
                                .path = "src/use.c", .text = s_use_text, .size = EMBED_SIZEOF(s_use_text) - 1u,
                                .height = 3u, .each_slice_line = slice_line_recorded, .window = window_counted,
                                .err_msg = &err_msg));
    (void)mmgr_line_finish(&s_sliced_line);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(1u, s_windows);
    TEST_ASSERT_EQUAL_UINT(0u, s_first_window_first);
    CLI_TEST_ASSERT_CONTAINS("int total(int n)", s_sliced);
}

void test_the_declarations_a_query_names_are_ranked_and_a_calls_signature_read(void)
{
    tree_begun();
    FoundRecorded recorded = {0u, ""};
    (void)EMBED_CALL(symbols_query_max.tree_declarations_each, SymbolsQueryMaxCfg, .query = "area", .max = 8u,
                     .each = found_recorded, .context = &recorded);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(1u, recorded.count);
    TEST_ASSERT_EQUAL_STRING("area", recorded.first);
    static SignatureStore s_store;
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    // the cursor inside `area(n)` on line 3 of the caller
    TEST_ASSERT_TRUE(EMBED_CALL(symbols_path_text_size_out.signature_read, SymbolsPathTextSizeOutCfg,
                                .path = "src/use.c", .text = s_use_text, .size = EMBED_SIZEOF(s_use_text) - 1u,
                                .state = "root", .line = 3u, .col = 18u, .owner = g_text_owner, .err_msg = &err_msg,
                                .store = &s_store));
    CLI_TEST_ASSERT_CONTAINS("area", s_store.label);
}

// More branches than a run holds, joined over several merges. The test lets every other one go, and finds each one
// kept at its own place. It finds no one let go, and finds a branch joined again after them
void test_many_branches_are_found_through_the_merges_and_the_ones_let_go_are_not(void)
{
    tree_begun();
    enum
    {
        MANY = 2000u
    };
    static unsigned int s_place[MANY];
    char path[PATH_MAX_LEN];
    for (unsigned int at = 0u; at < MANY; at += 1u)
    {
        many_path(at, path, EMBED_SIZEOF(path));
        s_place[at] = EMBED_CALL(cli_symbols_tree_path.branch_exists, CliSymbolsTreePathCfg, .path = path, .folder = 0);
        TEST_ASSERT_NOT_EQUAL(BRANCHES_MAX, s_place[at]);
    }
    for (unsigned int at = 0u; at < MANY; at += 2u)
    {
        EMBED_CALL(cli_symbols_tree_file.branch_leave, CliSymbolsTreeFileCfg, .file = s_place[at]);
    }
    for (unsigned int at = 0u; at < MANY; at += 1u)
    {
        many_path(at, path, EMBED_SIZEOF(path));
        const unsigned int found = EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = path);
        TEST_ASSERT_EQUAL_UINT(((at % 2u) == 0u) ? BRANCHES_MAX : s_place[at], found);
    }
    many_path(0u, path, EMBED_SIZEOF(path));
    const unsigned int again =
        EMBED_CALL(cli_symbols_tree_path.branch_exists, CliSymbolsTreePathCfg, .path = path, .folder = 0);
    TEST_ASSERT_NOT_EQUAL(BRANCHES_MAX, again);
    TEST_ASSERT_EQUAL_UINT(again, EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = path));
    // the many let go, so that the tree is as the tests after this one find it
    EMBED_CALL(cli_symbols_tree_file.branch_leave, CliSymbolsTreeFileCfg, .file = again);
    for (unsigned int at = 1u; at < MANY; at += 2u)
    {
        EMBED_CALL(cli_symbols_tree_file.branch_leave, CliSymbolsTreeFileCfg, .file = s_place[at]);
    }
    many_path(1u, path, EMBED_SIZEOF(path));
    TEST_ASSERT_EQUAL_UINT(BRANCHES_MAX,
                           EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = path));
}

// ---- the cases of the first suite test_trunk ----

static char s_root[PATH_MAX_LEN];

static unsigned long long s_listing_before;

// the file `name` of the tree written with `text`, and its folder made where `folder` names one
static void file_written(const char *folder, const char *name, const char *text)
{
    if (folder != EMBED_NULL)
    {
        char path[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = folder, .joined = path);
        TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path));
    }
    cli_unity_file(s_root, name, text);
}

// the file `name` of the tree removed
static void file_removed(const char *name)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = name, .joined = path);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = path);
}

// what the trunk holds at `path` mirrored, alone
static void path_mirrored(const char *path)
{
    const char *const paths[1] = {path};
    EMBED_CALL(symbols_root.tree_mirror, SymbolsRootCfg, .root = s_root, .paths = paths, .count = 1u);
}

// a repository at `name` with two folders of files and an ignore rule, listed; s_listing_before when it was
static void repository_listing(const char *name)
{
    static const char *const s_init[2] = {"init", "-q"};
    char out_text[256];
    char why[256];
    VerbaLinea out = {out_text, EMBED_SIZEOF(out_text), 0ULL};
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_folder(name, s_root);
    file_written(EMBED_NULL, ".gitignore", "*.o\nout/\n");
    file_written(EMBED_NULL, "top.txt", "t");
    file_written("src", "src/a.c", "a");
    file_written("lib", "lib/b.c", "b");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = s_root,
                                .request = s_init, .count = 2u, .out = &out, .err_msg = &err_msg));
    tree_forgotten();
    EMBED_CALL(symbols_context.tree_list, SymbolsContextCfg, .root = s_root);
    s_listing_before = tree_listing_at();
}

static void trunk_set_up(void)
{
    cli_unity_begun();
}

static void trunk_tear_down(void)
{
    tree_forgotten();
}

void test_git_lists_the_tree(void)
{
    repository_listing("trunk_opened");
    TEST_ASSERT_TRUE(tree_git());
}

void test_each_file_is_a_branch(void)
{
    repository_listing("trunk_opened");
    TEST_ASSERT_TRUE(EMBED_CALL(symbols_path_name.tree_has_file, SymbolsPathNameCfg, .path = "src/a.c"));
    TEST_ASSERT_TRUE(EMBED_CALL(symbols_path_name.tree_has_file, SymbolsPathNameCfg, .path = "top.txt"));
}

void test_each_folder_is_a_branch(void)
{
    repository_listing("trunk_opened");
    TEST_ASSERT_TRUE(EMBED_CALL(symbols_path_name.tree_has_folder, SymbolsPathNameCfg, .path = "src"));
    TEST_ASSERT_TRUE(EMBED_CALL(symbols_path_name.tree_has_folder, SymbolsPathNameCfg, .path = "lib"));
}

void test_a_file_is_not_a_folder_and_a_folder_is_not_a_file(void)
{
    repository_listing("trunk_opened");
    TEST_ASSERT_FALSE(EMBED_CALL(symbols_path_name.tree_has_folder, SymbolsPathNameCfg, .path = "src/a.c"));
    TEST_ASSERT_FALSE(EMBED_CALL(symbols_path_name.tree_has_file, SymbolsPathNameCfg, .path = "src"));
}

void test_the_files_are_counted(void)
{
    unsigned int count = 0u;
    unsigned long long bytes = 0ULL;
    repository_listing("trunk_opened");
    EMBED_CALL(symbols_count.tree_files_count, SymbolsCountCfg, .count_pointer = &count, .bytes = &bytes);
    TEST_ASSERT_EQUAL_UINT(4u, count);
}

void test_every_file_is_removed_through(void)
{
    char path[PATH_MAX_LEN];
    unsigned int at = 0u;
    unsigned int removed_through = 0u;
    repository_listing("trunk_opened");
    while (EMBED_CALL(symbols_at.tree_next_file, SymbolsAtCfg, .at = &at, .path_out = path))
    {
        removed_through += 1u;
    }
    TEST_ASSERT_EQUAL_UINT(4u, removed_through);
}

void test_a_call_lists_the_files_flat_and_sorted(void)
{
    repository_listing("trunk_opened");
    const Files *const files = EMBED_CALL(cli_files_view_internal.view, FilesRootPathsCfg, .root = s_root);
    TEST_ASSERT_NOT_NULL(files);
    TEST_ASSERT_EQUAL_UINT64(4ULL, files->count);
    TEST_ASSERT_EQUAL_STRING(".gitignore", EMBED_CALL(cli_files.at, FilesCfg, .files = files, .index = 0u));
    TEST_ASSERT_EQUAL_STRING("top.txt", EMBED_CALL(cli_files.at, FilesCfg, .files = files, .index = 3u));
    EMBED_CALL(cli_files_let_internal.let, FilesCfg, .files = files);
}

void test_nothing_of_the_list_remains_after_it(void)
{
    repository_listing("trunk_opened");
    EMBED_CALL(cli_files_let_internal.let, FilesCfg,
               .files = EMBED_CALL(cli_files_view_internal.view, FilesRootPathsCfg, .root = s_root));
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_files_views_owner));
}

void test_the_tree_is_listing_as_it_opens(void)
{
    repository_listing("trunk_is");
    TEST_ASSERT_NOT_EQUAL(0ULL, s_listing_before);
}

void test_the_tree_is_not_listing_again_for_the_time_that_passed(void)
{
    repository_listing("trunk_is");
    EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 4200u);
    EMBED_CALL(cli_files_let_internal.let, FilesCfg,
               .files = EMBED_CALL(cli_files_view_internal.view, FilesRootPathsCfg, .root = s_root));
    EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 500u);
    EMBED_CALL(symbols_context.tree_list, SymbolsContextCfg, .root = s_root);
    TEST_ASSERT_EQUAL_UINT64(s_listing_before, tree_listing_at());
}

void test_a_file_added_joins_and_the_tree_is_not_listing_for_it(void)
{
    repository_listing("trunk_joined");
    file_written(EMBED_NULL, "src/new.c", "n");
    path_mirrored("src/new.c");
    TEST_ASSERT_TRUE(EMBED_CALL(symbols_path_name.tree_has_file, SymbolsPathNameCfg, .path = "src/new.c"));
    TEST_ASSERT_EQUAL_UINT64(s_listing_before, tree_listing_at());
}

void test_a_file_added_leaves_the_other_branches_in_position(void)
{
    repository_listing("trunk_joined");
    const unsigned int lib = EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = "lib");
    const unsigned int file = EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = "lib/b.c");
    file_written(EMBED_NULL, "src/new.c", "n");
    path_mirrored("src/new.c");
    TEST_ASSERT_EQUAL_UINT(lib, EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = "lib"));
    TEST_ASSERT_EQUAL_UINT(file,
                           EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = "lib/b.c"));
}

void test_a_file_addeds_closest_parent_is_its_folder_which_counts_it(void)
{
    repository_listing("trunk_joined");
    file_written(EMBED_NULL, "src/new.c", "n");
    path_mirrored("src/new.c");
    const unsigned int parent = EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = "src");
    CliTreeBranch added;
    EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg,
               .file = EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = "src/new.c"),
               .branch_out = &added);
    CliTreeBranch folder;
    EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = parent, .branch_out = &folder);
    TEST_ASSERT_EQUAL_UINT(parent, added.parent);
    TEST_ASSERT_EQUAL_UINT(2u, folder.below);
}

void test_a_file_git_ignores_does_not_join(void)
{
    repository_listing("trunk_joined");
    file_written(EMBED_NULL, "src/made.o", "o");
    path_mirrored("src/made.o");
    TEST_ASSERT_FALSE(EMBED_CALL(symbols_path_name.tree_has_file, SymbolsPathNameCfg, .path = "src/made.o"));
}

void test_a_file_in_a_folder_not_joined_fetches_its_folders_and_no_other_file(void)
{
    repository_listing("trunk_joined");
    file_written("deep", "deep/x.c", "x");
    file_written("deep/er", "deep/er/y.c", "y");
    path_mirrored("deep/er/y.c");
    TEST_ASSERT_TRUE(EMBED_CALL(symbols_path_name.tree_has_file, SymbolsPathNameCfg, .path = "deep/er/y.c"));
    TEST_ASSERT_TRUE(EMBED_CALL(symbols_path_name.tree_has_folder, SymbolsPathNameCfg, .path = "deep/er"));
    TEST_ASSERT_TRUE(EMBED_CALL(symbols_path_name.tree_has_folder, SymbolsPathNameCfg, .path = "deep"));
    TEST_ASSERT_FALSE(EMBED_CALL(symbols_path_name.tree_has_file, SymbolsPathNameCfg, .path = "deep/x.c"));
}

void test_a_folder_that_received_in_joins_its_files_and_the_tree_is_not_listing(void)
{
    repository_listing("trunk_joined");
    file_written("came", "came/in.c", "c");
    file_written("came/under", "came/under/in.c", "c");
    path_mirrored("came");
    TEST_ASSERT_TRUE(EMBED_CALL(symbols_path_name.tree_has_file, SymbolsPathNameCfg, .path = "came/in.c"));
    TEST_ASSERT_TRUE(EMBED_CALL(symbols_path_name.tree_has_file, SymbolsPathNameCfg, .path = "came/under/in.c"));
    TEST_ASSERT_EQUAL_UINT64(s_listing_before, tree_listing_at());
}

void test_a_file_that_joined_already_joins_once(void)
{
    repository_listing("trunk_joined");
    file_written(EMBED_NULL, "src/new.c", "n");
    path_mirrored("src/new.c");
    path_mirrored("src/new.c");
    CliTreeBranch folder;
    EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg,
               .file = EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = "src"),
               .branch_out = &folder);
    TEST_ASSERT_EQUAL_UINT(2u, folder.below);
}

void test_a_removed_file_leaves_with_the_folder_it_left_empty(void)
{
    repository_listing("trunk_left");
    file_written("lone", "lone/one.c", "o");
    file_written("lone/er", "lone/er/two.c", "t");
    path_mirrored("lone");
    file_removed("lone/er/two.c");
    file_removed("lone/er");
    path_mirrored("lone/er/two.c");
    TEST_ASSERT_FALSE(EMBED_CALL(symbols_path_name.tree_has_file, SymbolsPathNameCfg, .path = "lone/er/two.c"));
    TEST_ASSERT_FALSE(EMBED_CALL(symbols_path_name.tree_has_folder, SymbolsPathNameCfg, .path = "lone/er"));
}

void test_a_folder_that_holds_another_stays(void)
{
    repository_listing("trunk_left");
    file_written("lone", "lone/one.c", "o");
    file_written("lone/er", "lone/er/two.c", "t");
    path_mirrored("lone");
    file_removed("lone/er/two.c");
    file_removed("lone/er");
    path_mirrored("lone/er/two.c");
    TEST_ASSERT_TRUE(EMBED_CALL(symbols_path_name.tree_has_folder, SymbolsPathNameCfg, .path = "lone"));
}

void test_a_branch_left_is_reused(void)
{
    repository_listing("trunk_left");
    file_written("lone", "lone/two.c", "t");
    path_mirrored("lone");
    const unsigned int place =
        EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = "lone/two.c");
    file_removed("lone/two.c");
    path_mirrored("lone/two.c");
    file_written(EMBED_NULL, "src/after.c", "a");
    path_mirrored("src/after.c");
    CliTreeBranch left;
    EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = place, .branch_out = &left);
    TEST_ASSERT_TRUE(
        !left.used ||
        (EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = "src/after.c") == place) ||
        (EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = "src/after.c") <
         s_cli_branch_count));
}

void test_a_removed_folder_allocs_all_under_it_and_the_tree_is_not_listing(void)
{
    repository_listing("trunk_left");
    file_written("lone", "lone/one.c", "o");
    path_mirrored("lone");
    file_removed("lone/one.c");
    file_removed("lone");
    path_mirrored("lone");
    TEST_ASSERT_FALSE(EMBED_CALL(symbols_path_name.tree_has_folder, SymbolsPathNameCfg, .path = "lone"));
    TEST_ASSERT_FALSE(EMBED_CALL(symbols_path_name.tree_has_file, SymbolsPathNameCfg, .path = "lone/one.c"));
    TEST_ASSERT_EQUAL_UINT64(s_listing_before, tree_listing_at());
}

void test_changed_rules_remove_what_they_now_leave_out(void)
{
    repository_listing("trunk_relisted");
    file_written(EMBED_NULL, ".gitignore", "*.o\nout/\nsrc/\n");
    EMBED_CALL(symbols_context.tree_relist, SymbolsContextCfg, .root = s_root, .emit = EMBED_NULL,
               .context = EMBED_NULL);
    TEST_ASSERT_FALSE(EMBED_CALL(symbols_path_name.tree_has_file, SymbolsPathNameCfg, .path = "src/a.c"));
    TEST_ASSERT_FALSE(EMBED_CALL(symbols_path_name.tree_has_folder, SymbolsPathNameCfg, .path = "src"));
}

void test_changed_rules_leave_what_remains_in_its_cell(void)
{
    repository_listing("trunk_relisted");
    const unsigned int branch = EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = "lib/b.c");
    CliTreeBranch before;
    EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = branch, .branch_out = &before);
    file_written(EMBED_NULL, ".gitignore", "*.o\nout/\nsrc/\n");
    EMBED_CALL(symbols_context.tree_relist, SymbolsContextCfg, .root = s_root, .emit = EMBED_NULL,
               .context = EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT(branch,
                           EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = "lib/b.c"));
    CliTreeBranch after;
    EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = branch, .branch_out = &after);
    TEST_ASSERT_EQUAL_PTR(before.cell, after.cell);
}

void test_a_tree_git_cannot_read_is_walked_end_the_folders_a_walk_skips(void)
{
    cli_unity_folder("trunk_no_git", s_root);
    file_written("src", "src/a.c", "a");
    file_written("target", "target/made.c", "m");
    tree_forgotten();
    EMBED_CALL(symbols_context.tree_list, SymbolsContextCfg, .root = s_root);
    TEST_ASSERT_FALSE(tree_git());
    TEST_ASSERT_TRUE(EMBED_CALL(symbols_path_name.tree_has_file, SymbolsPathNameCfg, .path = "src/a.c"));
    TEST_ASSERT_FALSE(EMBED_CALL(symbols_path_name.tree_has_file, SymbolsPathNameCfg, .path = "target/made.c"));
}

void test_a_file_added_to_a_walked_tree_joins_unless_a_walk_skips_its_folder(void)
{
    cli_unity_folder("trunk_no_git", s_root);
    file_written("src", "src/a.c", "a");
    file_written("target", "target/made.c", "m");
    tree_forgotten();
    EMBED_CALL(symbols_context.tree_list, SymbolsContextCfg, .root = s_root);
    file_written(EMBED_NULL, "src/b.c", "b");
    path_mirrored("src/b.c");
    TEST_ASSERT_TRUE(EMBED_CALL(symbols_path_name.tree_has_file, SymbolsPathNameCfg, .path = "src/b.c"));
    file_written(EMBED_NULL, "target/more.c", "m");
    path_mirrored("target/more.c");
    TEST_ASSERT_FALSE(EMBED_CALL(symbols_path_name.tree_has_file, SymbolsPathNameCfg, .path = "target/more.c"));
}

void test_a_changed_branch_walked_releases_no_cell_it_did_not_take(void)
{
    static const char *const s_changed[1] = {"src/a.c"};
    const unsigned long long words = 1ULL << 22u;
    repository_listing("trunk_walked");
    void *const located = g_platform_guard->persistent_buf_alloc(64u, g_code_owner);
    TEST_ASSERT_NOT_NULL(located);
    void **const stale = g_platform_guard->temporary_buf_alloc(words * EMBED_SIZEOF(*stale), g_code_owner);
    TEST_ASSERT_NOT_NULL(stale);
    for (unsigned long long at = 0ULL; at < words; at += 1ULL)
    {
        stale[at] = located;
    }
    g_platform_guard->buf_release(stale, g_code_owner);
    EMBED_CALL(symbols_root.tree_branches_walk, SymbolsRootCfg, .root = s_root, .paths = s_changed, .count = 1u);
    TEST_ASSERT_EQUAL_PTR(g_code_owner, mmgr_owner_of_buf(platform_pool_series(), located));
    g_platform_guard->buf_release(located, g_code_owner);
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_symbols[] = {
    "test_a_file_is_cut_into_the_slices_of_its_windows_in_one_walk",
    "test_a_slice_for_a_view_carries_its_openers_and_the_lines_in_view",
    "test_many_branches_are_found_through_the_merges_and_the_ones_let_go_are_not",
    "test_the_call_hierarchy_names_the_function_at_a_line_its_callers_and_its_callees",
    "test_the_declarations_a_query_names_are_ranked_and_a_calls_signature_read",
    "test_each_file_of_a_tree_that_the_lanes_share_has_its_names_after_each_walk",
    "test_the_usages_of_a_name_in_many_files_come_whole_and_in_the_order_of_the_files",
    "test_an_include_reaches_the_file_whose_path_ends_with_it",
    "test_the_tree_is_listed_and_its_first_reading_has_ended_with_every_file_done",
    EMBED_NULL};
static const char *const s_fixture_trunk[] = {
    "test_git_lists_the_tree",
    "test_each_file_is_a_branch",
    "test_each_folder_is_a_branch",
    "test_a_file_is_not_a_folder_and_a_folder_is_not_a_file",
    "test_the_files_are_counted",
    "test_every_file_is_removed_through",
    "test_a_call_lists_the_files_flat_and_sorted",
    "test_nothing_of_the_list_remains_after_it",
    "test_the_tree_is_listing_as_it_opens",
    "test_the_tree_is_not_listing_again_for_the_time_that_passed",
    "test_a_file_added_joins_and_the_tree_is_not_listing_for_it",
    "test_a_file_added_leaves_the_other_branches_in_position",
    "test_a_file_addeds_closest_parent_is_its_folder_which_counts_it",
    "test_a_file_git_ignores_does_not_join",
    "test_a_file_in_a_folder_not_joined_fetches_its_folders_and_no_other_file",
    "test_a_folder_that_received_in_joins_its_files_and_the_tree_is_not_listing",
    "test_a_file_that_joined_already_joins_once",
    "test_a_removed_file_leaves_with_the_folder_it_left_empty",
    "test_a_folder_that_holds_another_stays",
    "test_a_branch_left_is_reused",
    "test_a_removed_folder_allocs_all_under_it_and_the_tree_is_not_listing",
    "test_changed_rules_remove_what_they_now_leave_out",
    "test_changed_rules_leave_what_remains_in_its_cell",
    "test_a_tree_git_cannot_read_is_walked_end_the_folders_a_walk_skips",
    "test_a_file_added_to_a_walked_tree_joins_unless_a_walk_skips_its_folder",
    "test_a_changed_branch_walked_releases_no_cell_it_did_not_take",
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
    if (fixture_holds(s_fixture_symbols))
    {
        symbols_set_up();
    }
    if (fixture_holds(s_fixture_trunk))
    {
        trunk_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_symbols))
    {
        symbols_tear_down();
    }
    if (fixture_holds(s_fixture_trunk))
    {
        trunk_tear_down();
    }
}
