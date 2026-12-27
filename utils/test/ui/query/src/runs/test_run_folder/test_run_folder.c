// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_run_folder.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/runs/run_folder.c
//
// Its cases come from the first suites test_query_run and test_query_words.
//
// test_query_run.c: runs of a folder are numbered newest first, retention removes all but the newest and the restored,
// a folder's runs in use are counted to the query, the crystal's program is found where it is built, a path is named
// under the top of the tree, a failed loop still stops its writer, a step joins the run left open, carried reads a name
// from the latest run that contains it or else the disk, and a file read is written under its path and recorded as a
// leaf
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/system_calls/query_internal.h"
#include "includes/base/system_calls/query_loops.h"
#include "includes/compute/learn/tables_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_root[QUERY_PATH_MAX_LEN];

static QueryPrograms s_programs;

static QueryContext s_context;

static int s_ready;

// a line printed, discarded
static void print_discarded(const EachLineSizeCfg *args)
{
    (void)args;
}

// the folder `under` the tree's top into `folder`, made empty
static void folder_emptied(const char *under, char *folder)
{
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = under, .joined = folder);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = folder);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
}

static QueryRun s_run;

// the case ignored on a machine with no C compiler to build the writer with
static void compiler_required(void)
{
    char compiler[QUERY_PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(s_programs.program, QueryEachRolePathCapacityErrMsgCfg, .context = s_programs.context,
                    .role = QUERY_ROLE_C, .path = compiler, .capacity = EMBED_SIZEOF(compiler), .err_msg = &err_msg))
    {
        TEST_IGNORE_MESSAGE("no C compiler to build the writer with");
    }
}

// a run started in the folder `under`: 1, or 0
static int run_started(QueryRun *run, const char *under)
{
    char folder[QUERY_PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = under, .joined = folder);
    return EMBED_CALL(query_folder_context_internal.run_start, QueryFolderContextCtx, .run = run, .root = s_root,
                      .folder = folder, .programs = &s_programs, .context = &s_context, .err_msg = &err_msg);
}

// the run ended, every file written as it leaves it
static void run_ended(QueryRun *run)
{
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    (void)EMBED_CALL(query_context_err_msg_run_internal.run_end, QueryContextErrMsgRunCtx, .run = run,
                     .leave = QUERY_LEAVE_ALL, .prompter = query_terminal(), .context = &s_context,
                     .err_msg = &err_msg);
}

// a folder of one ended run that holds questions.txt: the run's .qry into `qry`, sized for QUERY_PATH_MAX_LEN
static void questions_run(char *folder, char *qry)
{
    char base[QUERY_PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    compiler_required();
    folder_emptied("build/query_test/latest", base);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = "qry", .joined = folder);
    TEST_ASSERT_TRUE(run_started(&s_run, "build/query_test/latest/qry"));
    (void)EMBED_CALL(query_name_bytes_internal.writer_append, QueryNameBytesCtx, .writer = &s_run.writer,
                     .name = "questions.txt", .bytes = "a question\n", .size = 11ULL, .priority = QRY_ORDINARY,
                     .err_msg = &err_msg);
    memor.cpy(&(MemoriaCfg){.dst = qry, .src = s_run.writer.qry, .bytes = QUERY_PATH_MAX_LEN});
    run_ended(&s_run);
}

// the runs of the folder, their numbers newest first joined by `,`, in a static text
static const char *run_numbers(const char *folder)
{
    static unsigned long long s_numbers[64];
    static char s_paths[64][QUERY_PATH_MAX_LEN];
    static char s_out[256];
    const unsigned int count =
        EMBED_CALL(query_folder_number_internal.runs_each, QueryFolderNumberCtx, .folder = folder, .number = s_numbers,
                   .path_callback = s_paths, .capacity_u32 = 64u);
    VerbaLinea line = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? "," : "");
        mmgr_line_decimal(&line, s_numbers[at], 1u);
    }
    (void)mmgr_line_finish(&line);
    return s_out;
}

// a folder of three runs among names that are not runs
static void runs_numbered(char *folder)
{
    static const char *const s_names[4] = {"query3-20260101T000000.qry", "query12-20260102T000000.qry",
                                           "queryx-bad.qry", "other.txt"};
    char path[QUERY_PATH_MAX_LEN];
    folder_emptied("build/query_test/each", folder);
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = s_names[at], .joined = path);
        (void)EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = "",
                         .size = 0ULL);
    }
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "query7-20260101T000001",
               .joined = path);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
}

// a folder of five runs and a restored folder, pruned to two
static void runs_pruned(char *folder)
{
    char path[QUERY_PATH_MAX_LEN];
    folder_emptied("build/query_test/retained", folder);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "restored", .joined = path);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
    for (unsigned int number = 1u; number <= 5u; number += 1u)
    {
        char name[64];
        VerbaLinea line = {name, EMBED_SIZEOF(name), 0ULL};
        mmgr_line_put(&line, "query");
        mmgr_line_decimal(&line, number, 1u);
        mmgr_line_put(&line, "-20260101T00000");
        mmgr_line_decimal(&line, number, 1u);
        mmgr_line_put(&line, ".qry");
        (void)mmgr_line_finish(&line);
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = name, .joined = path);
        (void)EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = "",
                         .size = 0ULL);
    }
    EMBED_CALL(query_folder_max_internal.runs_prune, QueryFolderMaxCtx, .folder = folder, .max = 2u);
}

static void query_run_set_up(void)
{
    char found[PATH_MAX_LEN];
    cli_unity_begun();
    if (s_ready)
    {
        return;
    }
    if (!EMBED_CALL(tree_internal.tree_find, TreeCtx, .tree = found))
    {
        TEST_IGNORE_MESSAGE("no tree is found");
    }
    memor.cpy(&(MemoriaCfg){.dst = s_root, .src = found, .bytes = CLI_UNITY_LENGTH(found) + 1u});
    for (char *at = s_root; at[0] != '\0'; at += 1)
    {
        at[0] = (at[0] == '\\') ? '/' : at[0];
    }
    s_programs = query_on_path();
    s_context = (QueryContext){
        s_root, &s_programs, {print_discarded, EMBED_NULL}, QUERY_LEAVE_ALL, query_terminal(), {{0}}, 0u, ""};
    s_ready = 1;
}

static void query_run_tear_down(void)
{
}

void test_runs_of_a_folder_are_numbered_newest_first(void)
{
    char folder[QUERY_PATH_MAX_LEN];
    runs_numbered(folder);
    TEST_ASSERT_EQUAL_STRING("12,7,3", run_numbers(folder));
}

void test_the_next_run_is_numbered_after_the_newest(void)
{
    char folder[QUERY_PATH_MAX_LEN];
    char next[QUERY_PATH_MAX_LEN];
    runs_numbered(folder);
    EMBED_CALL(query_folder_capacity_internal.next_name, QueryFolderCapacityCtx, .folder = folder, .name_out = next,
               .capacity = EMBED_SIZEOF(next));
    TEST_ASSERT_TRUE(cellul.starts(&(CatenaFinitaCfg){.src = next, .other = "query13-", .cap = POOL_BYTES}));
}

void test_retention_stores_the_newest(void)
{
    char folder[QUERY_PATH_MAX_LEN];
    runs_pruned(folder);
    TEST_ASSERT_EQUAL_STRING("5,4", run_numbers(folder));
}

void test_retention_removes_the_restored(void)
{
    char folder[QUERY_PATH_MAX_LEN];
    char path[QUERY_PATH_MAX_LEN];
    runs_pruned(folder);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "restored", .joined = path);
    TEST_ASSERT_FALSE(EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = path));
}

void test_a_folders_runs_are_counted_to_the_query_while_in_use(void)
{
    char folder[QUERY_PATH_MAX_LEN];
    char path[QUERY_PATH_MAX_LEN];
    folder_emptied("build/query_test/cells", folder);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "query1-20260101T000000.qry",
               .joined = path);
    (void)EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = "",
                     .size = 0ULL);
    const unsigned long long before = mmgr_owner_in_use(g_query_owner);
    QueryRuns runs;
    const int list_entries =
        EMBED_CALL(query_folder_runs_internal.runs_alloc, QueryFolderRunsCtx, .folder = folder, .runs = &runs);
    const unsigned long long in_use_during = mmgr_owner_in_use(g_query_owner);
    g_platform_guard->buf_release(runs.number, g_query_owner);
    g_platform_guard->buf_release(runs.path, g_query_owner);
    *(&runs) = (QueryRuns){EMBED_NULL, EMBED_NULL, 0u};
    TEST_ASSERT_TRUE(list_entries);
    TEST_ASSERT_EQUAL_UINT(0u, runs.count);
    TEST_ASSERT_GREATER_THAN_UINT64(before, in_use_during);
    TEST_ASSERT_EQUAL_UINT64(before, mmgr_owner_in_use(g_query_owner));
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(in_use_during, mmgr_owner_high_water(g_query_owner));
}

void test_no_crystal_is_found_where_none_is_built(void)
{
    char root[QUERY_PATH_MAX_LEN];
    char found[QUERY_PATH_MAX_LEN];
    folder_emptied("build/query_test/crystal", root);
    TEST_ASSERT_FALSE(EMBED_CALL(query_capacity_root_internal.crystal, QueryCapacityRootCtx, .root = root,
                                 .program = found, .capacity = EMBED_SIZEOF(found)));
}

void test_the_crystals_program_is_found_where_it_is_built(void)
{
    char root[QUERY_PATH_MAX_LEN];
    char engine[QUERY_PATH_MAX_LEN];
    char name[QUERY_PATH_MAX_LEN];
    char program[QUERY_PATH_MAX_LEN];
    char found[QUERY_PATH_MAX_LEN];
    folder_emptied("build/query_test/crystal", root);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = "build/qry_crystal/engine",
               .joined = engine);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = engine);
    EMBED_CALL(query_name_capacity_internal.binary_name, QueryNameCapacityCtx, .name = "qry_crystal", .binary = name,
               .capacity = EMBED_SIZEOF(name));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = engine, .relative = name, .joined = program);
    (void)EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = program, .bytes = "",
                     .size = 0ULL);
    TEST_ASSERT_TRUE(EMBED_CALL(query_capacity_root_internal.crystal, QueryCapacityRootCtx, .root = root,
                                .program = found, .capacity = EMBED_SIZEOF(found)));
    TEST_ASSERT_EQUAL_STRING(program, found);
}

void test_a_path_is_named_under_the_top_of_the_tree(void)
{
    char path[QUERY_PATH_MAX_LEN];
    char name[QUERY_PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root,
               .relative = "src/cu/transpiler/lstar/protocol/table/sm_86.khw", .joined = path);
    EMBED_CALL(query_capacity_path_name_internal.by_name, QueryCapacityPathNameCtx, .top = s_root, .path = path,
               .name_out = name, .capacity = EMBED_SIZEOF(name));
    TEST_ASSERT_EQUAL_STRING("src/cu/transpiler/lstar/protocol/table/sm_86.khw", name);
}

void test_windows_a_path_on_a_drive_outside_the_tree_is_named_by_its_file(void)
{
#if defined(_WIN32)
    char name[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_capacity_path_name_internal.by_name, QueryCapacityPathNameCtx, .top = s_root,
               .path = "C:/elsewhere/forms.txt", .name_out = name, .capacity = EMBED_SIZEOF(name));
    TEST_ASSERT_EQUAL_STRING("forms.txt", name);
#else
    TEST_IGNORE_MESSAGE("a drive is Windows's");
#endif
}

void test_posix_a_path_at_the_root_outside_the_tree_is_named_by_its_file(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("a path from the root is POSIX's");
#else
    char name[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_capacity_path_name_internal.by_name, QueryCapacityPathNameCtx, .top = s_root,
               .path = "/elsewhere/forms.txt", .name_out = name, .capacity = EMBED_SIZEOF(name));
    TEST_ASSERT_EQUAL_STRING("forms.txt", name);
#endif
}

void test_posix_a_name_outside_the_tree_stays_in_the_room_the_caller_gives(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("a path from the root is POSIX's");
#else
    char name[16];
    name[6] = 'z';
    EMBED_CALL(query_capacity_path_name_internal.by_name, QueryCapacityPathNameCtx, .top = s_root,
               .path = "/elsewhere/forms.txt", .name_out = name, .capacity = 6u);
    TEST_ASSERT_EQUAL_STRING("forms", name);
    TEST_ASSERT_EQUAL_CHAR('z', name[6]);
#endif
}

// ---- query_open ----

void test_a_run_that_fits_its_room_opens_as_itself(void)
{
    char named[16];
    TEST_ASSERT_TRUE(EMBED_CALL(query_capacity_qry_path_internal.open, QueryCapacityQryPathCtx,
                                .qry_path = "r/query1-a.qry", .crystal = EMBED_NULL, .named = named,
                                .capacity = EMBED_SIZEOF(named)));
    TEST_ASSERT_EQUAL_STRING("r/query1-a.qry", named);
}

void test_a_run_past_its_room_does_not_open(void)
{
    char named[16];
    named[8] = 'z';
    TEST_ASSERT_FALSE(EMBED_CALL(query_capacity_qry_path_internal.open, QueryCapacityQryPathCtx,
                                 .qry_path = "r/query1-a.qry", .crystal = EMBED_NULL, .named = named, .capacity = 8u));
    TEST_ASSERT_EQUAL_CHAR('z', named[8]);
}

// ---- query_latest_run ----

void test_the_latest_run_that_holds_a_name_is_found(void)
{
    char folder[QUERY_PATH_MAX_LEN];
    char qry[QUERY_PATH_MAX_LEN];
    char found[QUERY_PATH_MAX_LEN];
    questions_run(folder, qry);
    TEST_ASSERT_TRUE(EMBED_CALL(query_loops_folder.latest_run, QueryLoopsFolderCfg, .folder = folder,
                                .name = "questions.txt", .own = EMBED_NULL, .writer = &s_run.writer,
                                .crystal = EMBED_NULL, .found = found, .capacity = EMBED_SIZEOF(found)));
    // The run's path is the folder, `/` and the run's file. The writer's path names the same file as the system made it
    // full, which on Windows has its separators as `\`
    const unsigned long long length = CLI_UNITY_LENGTH(qry);
    unsigned long long name = length;
    while ((name > 0u) && (qry[name - 1u] != '/') && (qry[name - 1u] != '\\'))
    {
        name -= 1u;
    }
    char expected[QUERY_PATH_MAX_LEN];
    VerbaLinea line = {expected, EMBED_SIZEOF(expected), 0ULL};
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, qry + name);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    TEST_ASSERT_EQUAL_STRING(expected, found);
}

void test_a_latest_run_past_the_room_given_is_not_found(void)
{
    char folder[QUERY_PATH_MAX_LEN];
    char qry[QUERY_PATH_MAX_LEN];
    char found[16];
    questions_run(folder, qry);
    found[8] = 'z';
    TEST_ASSERT_FALSE(EMBED_CALL(query_loops_folder.latest_run, QueryLoopsFolderCfg, .folder = folder,
                                 .name = "questions.txt", .own = EMBED_NULL, .writer = &s_run.writer,
                                 .crystal = EMBED_NULL, .found = found, .capacity = 8u));
    TEST_ASSERT_EQUAL_CHAR('z', found[8]);
}

// ---- the cases of the first suite test_query_words ----

static char query_words_s_root[QUERY_PATH_MAX_LEN];

static char s_printed[QUERY_LINE_MAX_LEN];

static unsigned long long s_printed_size;

static int query_words_s_ready;

// a line printed, recorded
static void line_recorded(const EachLineSizeCfg *args)
{
    VerbaLinea line = {s_printed, EMBED_SIZEOF(s_printed), 0ULL};
    mmgr_line_put_n(&line, args->line, args->size);
    s_printed_size = mmgr_line_finish(&line);
}

// nothing is found, each reported by its name
static int nothing_found(const QueryEachRolePathCapacityErrMsgCfg *args)
{
    QueryRole role = args->role;
    args->path[0] = '\0';
    mmgr_line_put(args->err_msg, EMBED_CALL(query_table.role_name, QueryCfg, .role = role));
    mmgr_line_put(args->err_msg, " is not found");
    return 0;
}

// no PATH beyond the process's own
static const char *empty_path(void *context)
{
    (void)context;
    return "";
}

static void query_words_set_up(void)
{
    char found[PATH_MAX_LEN];
    cli_unity_begun();
    if (query_words_s_ready)
    {
        return;
    }
    if (!EMBED_CALL(tree_internal.tree_find, TreeCtx, .tree = found))
    {
        TEST_IGNORE_MESSAGE("no tree is found");
    }
    memor.cpy(&(MemoriaCfg){.dst = query_words_s_root, .src = found, .bytes = CLI_UNITY_LENGTH(found) + 1u});
    for (char *at = query_words_s_root; at[0] != '\0'; at += 1)
    {
        at[0] = (at[0] == '\\') ? '/' : at[0];
    }
    query_words_s_ready = 1;
}

static void query_words_tear_down(void)
{
}

void test_a_loop_missing_a_program_reports_it_and_starts_no_run(void)
{
    static unsigned long long s_numbers[QUERY_RUNS_MAX];
    static char s_paths[QUERY_RUNS_MAX][QUERY_PATH_MAX_LEN];
    static const char *const s_learn[2] = {"learn", "turns"};
    char folder[QUERY_PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = query_words_s_root, .relative = QUERY_LEARN_FOLDER,
               .joined = folder);
    const unsigned int before =
        EMBED_CALL(query_folder_number_internal.runs_each, QueryFolderNumberCtx, .folder = folder, .number = s_numbers,
                   .path_callback = s_paths, .capacity_u32 = QUERY_RUNS_MAX);
    const QueryPrograms nothing = {nothing_found, empty_path, EMBED_NULL};
    const QuerySink sink = {line_recorded, EMBED_NULL};
    s_printed_size = 0ULL;
    TEST_ASSERT_LESS_THAN_INT(0, EMBED_CALL(query_table.run, QueryCfg, .root = query_words_s_root, .programs = &nothing,
                                            .words = s_learn, .count = 2u, .sink = sink));
    const int not_found =
        cellul.find(&(CatenaFinitaCfg){
            .src = s_printed, .cap = POOL_BYTES, .other = "is not found", .other_cap = POOL_BYTES}) != EMBED_NULL;
    const int no_disassembler =
        cellul.find(&(CatenaFinitaCfg){
            .src = s_printed, .cap = POOL_BYTES, .other = "no nvdisasm", .other_cap = POOL_BYTES}) != EMBED_NULL;
    TEST_ASSERT_TRUE(not_found || no_disassembler);
    TEST_ASSERT_EQUAL_UINT(before,
                           EMBED_CALL(query_folder_number_internal.runs_each, QueryFolderNumberCtx, .folder = folder,
                                      .number = s_numbers, .path_callback = s_paths, .capacity_u32 = QUERY_RUNS_MAX));
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_query_run[] = {
    "test_a_folders_runs_are_counted_to_the_query_while_in_use",
    "test_a_path_is_named_under_the_top_of_the_tree",
    "test_no_crystal_is_found_where_none_is_built",
    "test_posix_a_path_at_the_root_outside_the_tree_is_named_by_its_file",
    "test_retention_removes_the_restored",
    "test_retention_stores_the_newest",
    "test_runs_of_a_folder_are_numbered_newest_first",
    "test_the_crystals_program_is_found_where_it_is_built",
    "test_the_next_run_is_numbered_after_the_newest",
    "test_windows_a_path_on_a_drive_outside_the_tree_is_named_by_its_file",
    EMBED_NULL};
static const char *const s_fixture_query_words[] = {"test_a_loop_missing_a_program_reports_it_and_starts_no_run",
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
    if (fixture_holds(s_fixture_query_run))
    {
        query_run_set_up();
    }
    if (fixture_holds(s_fixture_query_words))
    {
        query_words_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_query_run))
    {
        query_run_tear_down();
    }
    if (fixture_holds(s_fixture_query_words))
    {
        query_words_tear_down();
    }
}
