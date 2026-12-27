// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_query_run.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/runs/query_run.c
//
// Its cases come from the first suite test_query_run.
//
// A run starts its writer, and a failed loop still stops the writer and keeps the run. A writer that ends with 1 makes
// the stop say so and give 0. A step joins the run left open, and no step joins a run whose writer stopped.
//
// The run reads a name from its latest run that holds it, else from the disk. The run writes a file it reads under its
// path, and keeps the file as a leaf. The run refuses a path longer than a record holds. The end of a run gives back
// the cells of its leaves.
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/system_calls/query_internal.h"
#include "includes/text/messages/messages.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_root[QUERY_PATH_MAX_LEN];

static QueryRun s_run;

static QueryRun s_step;

static QueryPrograms s_programs;

static QueryContext s_context;

static int s_ready;

// Where it is 1, the writer's exit that the wait gives, in place of the exit of the process
static int s_exit_given;
static long long s_exit;

// The process waited for, then its exit given back, or `s_exit` where `s_exit_given` is 1
static long long wait_given(const QueryProcessCtx *args)
{
    const long long code = query_process_wait(args);
    return s_exit_given ? s_exit : code;
}

static const QueryProcessNs s_test_wait = {.process_wait = wait_given};

// the source compiled here, with the test's wait
#define query_process_internal s_test_wait
#include "includes/develop/runs/query_run.c"
#undef query_process_internal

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

// whether the latest record `name` of the run is `text`
static int latest_is(const QueryRun *run, const char *name, const char *text)
{
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    return EMBED_CALL(query_count_name_internal.writer_latest, QueryCountNameCtx, .writer = &run->writer, .name = name,
                      .bytes_u8s = &bytes, .size_pointer = &size) &&
           (size == CLI_UNITY_LENGTH(text)) &&
           (memor.cmp(&(MemoriaCfg){.src = bytes, .other = text, .bytes = size}) == 0);
}

// a run stopped, its error discarded
static void run_stopped(QueryRun *run)
{
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    (void)EMBED_CALL(query_context_err_msg_run_internal.run_stop, QueryContextErrMsgRunCtx, .run = run,
                     .err_msg = &err_msg);
}

// a run left open with a step joined to it
static void step_joined(char *folder)
{
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    folder_emptied("build/query_test/joining", folder);
    TEST_ASSERT_TRUE(run_started(&s_run, "build/query_test/joining/qry"));
    TEST_ASSERT_TRUE(EMBED_CALL(query_err_msg_root_internal.run_joining, QueryErrMsgRootCtx, .run = &s_step,
                                .root = s_root, .qry = s_run.writer.qry, .programs = &s_programs, .err_msg = &err_msg));
}

void setUp(void)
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

void tearDown(void)
{
}

void test_a_run_starts_its_writer(void)
{
    char folder[QUERY_PATH_MAX_LEN];
    compiler_required();
    folder_emptied("build/query_test/failed", folder);
    TEST_ASSERT_TRUE(run_started(&s_run, "build/query_test/failed/qry"));
    TEST_ASSERT_FALSE(s_run.joined);
    TEST_ASSERT_TRUE(EMBED_CALL(query_writer_internal.writer_runs, QueryWriterCtx, .writer = &s_run.writer));
    run_stopped(&s_run);
}

void test_a_failed_loop_still_stops_its_writer_and_stores_its_run(void)
{
    char folder[QUERY_PATH_MAX_LEN];
    compiler_required();
    folder_emptied("build/query_test/failed", folder);
    TEST_ASSERT_TRUE(run_started(&s_run, "build/query_test/failed/qry"));
    run_stopped(&s_run);
    TEST_ASSERT_FALSE(EMBED_CALL(query_writer_internal.writer_runs, QueryWriterCtx, .writer = &s_run.writer));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = s_run.writer.qry));
}

void test_a_writer_that_ends_with_1_makes_the_stop_say_so_and_give_0(void)
{
    char folder[QUERY_PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    compiler_required();
    folder_emptied("build/query_test/dropped", folder);
    TEST_ASSERT_TRUE(run_started(&s_run, "build/query_test/dropped/qry"));
    s_exit_given = 1;
    s_exit = 1LL;
    const int stopped = EMBED_CALL(query_context_err_msg_run_internal.run_stop, QueryContextErrMsgRunCtx, .run = &s_run,
                                   .err_msg = &err_msg);
    s_exit_given = 0;
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_FALSE(stopped);
    TEST_ASSERT_NOT_NULL(cellul.find(&(CatenaFinitaCfg){.src = why,
                                                        .cap = EMBED_SIZEOF(why),
                                                        .other = "did not hold",
                                                        .other_cap = CLI_UNITY_LENGTH("did not hold") + 1u}));
}

void test_a_step_joins_a_run_left_open(void)
{
    char folder[QUERY_PATH_MAX_LEN];
    compiler_required();
    step_joined(folder);
    const int joined = s_step.joined;
    const int same_qry =
        cellul.eq(&(CatenaFinitaCfg){.src = s_step.writer.qry, .other = s_run.writer.qry, .cap = POOL_BYTES});
    run_stopped(&s_step);
    run_stopped(&s_run);
    TEST_ASSERT_TRUE(joined);
    TEST_ASSERT_TRUE(same_qry);
}

void test_a_steps_end_leaves_the_writer_running_with_its_line(void)
{
    char folder[QUERY_PATH_MAX_LEN];
    char why[1024];
    char line[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    compiler_required();
    step_joined(folder);
    (void)EMBED_CALL(query_name_bytes_internal.writer_append, QueryNameBytesCtx, .writer = &s_step.writer,
                     .name = "step.console", .bytes = "a step's line\n", .size = 14ULL, .priority = QRY_ORDINARY,
                     .err_msg = &err_msg);
    run_stopped(&s_step);
    VerbaLinea joined = {line, EMBED_SIZEOF(line), 0ULL};
    const int running = EMBED_CALL(query_writer_internal.writer_runs, QueryWriterCtx, .writer = &s_run.writer);
    const int read = EMBED_CALL(query_count_name_internal.writer_read, QueryCountNameCtx, .writer = &s_run.writer,
                                .name = "step.console", .joined = &joined);
    run_stopped(&s_run);
    TEST_ASSERT_TRUE(running);
    TEST_ASSERT_TRUE(read);
    CLI_TEST_ASSERT_TEXT("a step's line\n", line, joined.at);
}

void test_no_step_joins_a_run_whose_writer_has_stopped(void)
{
    char folder[QUERY_PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    compiler_required();
    folder_emptied("build/query_test/joining", folder);
    TEST_ASSERT_TRUE(run_started(&s_run, "build/query_test/joining/qry"));
    run_stopped(&s_run);
    TEST_ASSERT_FALSE(EMBED_CALL(query_err_msg_root_internal.run_joining, QueryErrMsgRootCtx, .run = &s_step,
                                 .root = s_root, .qry = s_run.writer.qry, .programs = &s_programs,
                                 .err_msg = &err_msg));
}

void test_transferred_reads_a_name_from_the_latest_run_else_the_disk_and_none_from_nowhere(void)
{
    static const char *const s_names[3] = {"carried_check_forms.txt", "carried_check_faulted.txt",
                                           "carried_check_nowhere.txt"};
    char base[QUERY_PATH_MAX_LEN];
    char folder[QUERY_PATH_MAX_LEN];
    char faulted[QUERY_PATH_MAX_LEN];
    char files[3][QUERY_PATH_MAX_LEN];
    char why[1024];
    const char *paths[3];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    compiler_required();
    folder_emptied("build/query_test/carried", base);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = "qry", .joined = folder);
    TEST_ASSERT_TRUE(run_started(&s_run, "build/query_test/carried/qry"));
    (void)EMBED_CALL(query_name_bytes_internal.writer_append, QueryNameBytesCtx, .writer = &s_run.writer,
                     .name = "carried_check_forms.txt", .bytes = "from the run before\n", .size = 20ULL,
                     .priority = QRY_ORDINARY, .err_msg = &err_msg);
    run_ended(&s_run);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = "carried_check_faulted.txt",
               .joined = faulted);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = faulted,
                                .bytes = "from the disk\n", .size = 14ULL));
    TEST_ASSERT_TRUE(run_started(&s_run, "build/query_test/carried/qry"));
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = s_names[at], .joined = files[at]);
        paths[at] = files[at];
    }
    err_msg.at = 0ULL;
    const int carried =
        EMBED_CALL(query_count_folder_internal.run_output_relay, QueryCountFolderCtx, .run = &s_run, .folder = folder,
                   .files = paths, .count = 3u, .crystal = EMBED_NULL, .err_msg = &err_msg);
    const int from_run = latest_is(&s_run, "carried_check_forms.txt", "from the run before\n");
    const int from_disk = latest_is(&s_run, "carried_check_faulted.txt", "from the disk\n");
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    const int from_nowhere =
        EMBED_CALL(query_count_name_internal.writer_latest, QueryCountNameCtx, .writer = &s_run.writer,
                   .name = "carried_check_nowhere.txt", .bytes_u8s = &bytes, .size_pointer = &size);
    run_ended(&s_run);
    TEST_ASSERT_TRUE(carried);
    TEST_ASSERT_TRUE(from_run);
    TEST_ASSERT_TRUE(from_disk);
    TEST_ASSERT_FALSE(from_nowhere);
}

void test_a_file_read_is_written_under_its_path_and_recorded_as_a_leaf(void)
{
    char base[QUERY_PATH_MAX_LEN];
    char file[QUERY_PATH_MAX_LEN];
    char absent[QUERY_PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    compiler_required();
    folder_emptied("build/query_test/read", base);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = "sm_86.khw", .joined = file);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = "absent.khw", .joined = absent);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = file,
                                .bytes = "forms\n", .size = 6ULL));
    TEST_ASSERT_TRUE(run_started(&s_run, "build/query_test/read/qry"));
    const char *const read[2] = {file, absent};
    const int was_read = EMBED_CALL(query_count_err_msg_internal.run_read, QueryCountErrMsgCtx, .run = &s_run,
                                    .paths_characters = read, .count = 2u, .err_msg = &err_msg);
    const int written = latest_is(&s_run, "build/query_test/read/sm_86.khw", "forms\n");
    const unsigned int count = s_run.read.count;
    const int leaf_named = cellul.eq(&(CatenaFinitaCfg){.src = s_run.read.path[0], .other = file, .cap = POOL_BYTES});
    run_ended(&s_run);
    TEST_ASSERT_TRUE(was_read);
    TEST_ASSERT_TRUE(written);
    TEST_ASSERT_EQUAL_UINT(1u, count);
    TEST_ASSERT_TRUE(leaf_named);
}

void test_a_file_whose_path_passes_the_room_of_a_record_is_refused(void)
{
    char base[QUERY_PATH_MAX_LEN];
    char why[2u * QUERY_PATH_MAX_LEN + 64u];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    compiler_required();
    folder_emptied("build/query_test/long", base);
    // five folders of 200 bytes each put the file's path past QUERY_PATH_MAX_LEN, and a name allows no more than 255
    static char s_long[2u * QUERY_PATH_MAX_LEN];
    VerbaLinea path = {s_long, EMBED_SIZEOF(s_long), 0ULL};
    mmgr_line_put(&path, base);
    for (unsigned int folder = 0u; folder < 5u; folder += 1u)
    {
        mmgr_line_ch(&path, '/');
        for (unsigned int at = 0u; at < 200u; at += 1u)
        {
            mmgr_line_ch(&path, 'd');
        }
    }
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&path));
    // macOS takes no path of 1024 bytes or more. No file there has a path this long, and so none reaches the refusal
    if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_long))
    {
        (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = base);
        TEST_IGNORE_MESSAGE("the system makes no folder at a path this long");
    }
    mmgr_line_put(&path, "/sm_86.khw");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&path));
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(QUERY_PATH_MAX_LEN, path.at);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = s_long,
                                .bytes = "forms\n", .size = 6ULL));
    TEST_ASSERT_TRUE(run_started(&s_run, "build/query_test/long/qry"));
    const char *const read[1] = {s_long};
    const int was_read = EMBED_CALL(query_count_err_msg_internal.run_read, QueryCountErrMsgCtx, .run = &s_run,
                                    .paths_characters = read, .count = 1u, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    const unsigned int count = s_run.read.count;
    run_ended(&s_run);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = base);
    TEST_ASSERT_FALSE(was_read);
    TEST_ASSERT_EQUAL_UINT(0u, count);
    char expected[2u * QUERY_PATH_MAX_LEN + 64u];
    VerbaLinea said = {expected, EMBED_SIZEOF(expected), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "run.path-too-long",
                                           .out = &said,
                                           .names = (const char *const[]){"path"},
                                           .values = (const char *const[]){s_long},
                                           .count = 1u});
    (void)mmgr_line_finish(&said);
    TEST_ASSERT_EQUAL_STRING(expected, why);
}

void test_a_file_written_is_recorded_as_a_leaf(void)
{
    char base[QUERY_PATH_MAX_LEN];
    char file[QUERY_PATH_MAX_LEN];
    char left[QUERY_PATH_MAX_LEN];
    compiler_required();
    folder_emptied("build/query_test/read", base);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = "sm_86.khw", .joined = file);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = "left.txt", .joined = left);
    TEST_ASSERT_TRUE(run_started(&s_run, "build/query_test/read/qry"));
    const char *const lefts[2] = {file, left};
    EMBED_CALL(query_count_err_msg_internal.run_leave, QueryCountErrMsgCtx, .run = &s_run, .paths_characters = lefts,
               .count = 2u);
    const unsigned int count = s_run.left.count;
    const int leaf_named = cellul.eq(&(CatenaFinitaCfg){.src = s_run.left.path[1], .other = left, .cap = POOL_BYTES});
    const unsigned int read_capacity = s_run.read.capacity;
    const unsigned int left_capacity = s_run.left.capacity;
    run_ended(&s_run);
    TEST_ASSERT_EQUAL_UINT(2u, count);
    TEST_ASSERT_TRUE(leaf_named);
    TEST_ASSERT_EQUAL_UINT(QUERY_LEAVES_MAX, read_capacity);
    TEST_ASSERT_EQUAL_UINT(QUERY_LEAVES_MAX, left_capacity);
}

void test_a_later_step_reads_the_runs_own_not_the_disks_older_copy(void)
{
    char base[QUERY_PATH_MAX_LEN];
    char file[QUERY_PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    compiler_required();
    folder_emptied("build/query_test/read", base);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = "sm_86.khw", .joined = file);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = file,
                                .bytes = "forms\n", .size = 6ULL));
    TEST_ASSERT_TRUE(run_started(&s_run, "build/query_test/read/qry"));
    const char *const read[1] = {file};
    (void)EMBED_CALL(query_count_err_msg_internal.run_read, QueryCountErrMsgCtx, .run = &s_run,
                     .paths_characters = read, .count = 1u, .err_msg = &err_msg);
    err_msg.at = 0ULL;
    (void)EMBED_CALL(query_name_bytes_internal.writer_append, QueryNameBytesCtx, .writer = &s_run.writer,
                     .name = "build/query_test/read/sm_86.khw", .bytes = "forms an earlier step wrote\n", .size = 28ULL,
                     .priority = QRY_ORDINARY, .err_msg = &err_msg);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = file,
                                .bytes = "forms on the disk\n", .size = 18ULL));
    err_msg.at = 0ULL;
    const int was_read = EMBED_CALL(query_count_err_msg_internal.run_read, QueryCountErrMsgCtx, .run = &s_run,
                                    .paths_characters = read, .count = 1u, .err_msg = &err_msg);
    const int run_own = latest_is(&s_run, "build/query_test/read/sm_86.khw", "forms an earlier step wrote\n");
    run_ended(&s_run);
    TEST_ASSERT_TRUE(was_read);
    TEST_ASSERT_TRUE(run_own);
}

void test_a_runs_end_releases_the_cells_of_its_leaves(void)
{
    char base[QUERY_PATH_MAX_LEN];
    char file[QUERY_PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    compiler_required();
    const unsigned long long before = mmgr_owner_in_use(g_query_owner);
    folder_emptied("build/query_test/read", base);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = "sm_86.khw", .joined = file);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = file,
                                .bytes = "forms\n", .size = 6ULL));
    TEST_ASSERT_TRUE(run_started(&s_run, "build/query_test/read/qry"));
    const char *const read[1] = {file};
    (void)EMBED_CALL(query_count_err_msg_internal.run_read, QueryCountErrMsgCtx, .run = &s_run,
                     .paths_characters = read, .count = 1u, .err_msg = &err_msg);
    run_ended(&s_run);
    TEST_ASSERT_NULL(s_run.read.path);
    TEST_ASSERT_NULL(s_run.left.path);
    TEST_ASSERT_EQUAL_UINT64(before, mmgr_owner_in_use(g_query_owner));
}
