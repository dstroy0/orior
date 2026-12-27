// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_retention.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/runs/retention.c
//
// Its cases come from the first suite test_query_retention.
//
// test_query_retention.c: retention: a folder whose newest writer runs is left, the writer's account is read from its
// record, a process of the tree on the part is found however its path is written, the part's allowed use is read,
// folders with runs skip git's and the restored, and the median rate names the runs under half of it
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/system_calls/query_internal.h"
#include "includes/develop/runs/retention_internal.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static void kept_set_up(void);

// whether the check of a writer's run is the tree's own. Where it is not, the case gives the answer
static int s_writer_real;

static char s_root[QUERY_PATH_MAX_LEN];

static char s_lines[8][1024];

static unsigned int s_line_count;

static QueryRun s_live;

static QueryPrograms s_programs;

static QueryContext s_context;

static unsigned char s_blob[48];

static QueryAccount s_account;

// a line printed, recorded
static void line_printed(const EachLineSizeCfg *args)
{
    if (s_line_count < 8u)
    {
        VerbaLinea line = {s_lines[s_line_count], EMBED_SIZEOF(s_lines[0]), 0ULL};
        mmgr_line_put_n(&line, args->line, args->size);
        (void)mmgr_line_finish(&line);
        s_line_count += 1u;
    }
}

// whether a printed line contains `text`
static int printed_contains(const char *text)
{
    for (unsigned int at = 0u; at < s_line_count; at += 1u)
    {
        if (cellul.find(&(CatenaFinitaCfg){
                .src = s_lines[at], .cap = POOL_BYTES, .other = text, .other_cap = POOL_BYTES}) != EMBED_NULL)
        {
            return 1;
        }
    }
    return 0;
}

// a writer's record of 3 records, 1234567 bytes and 2.25 ms, in s_blob
static void account_written(void)
{
    static const unsigned long long s_words[6] = {3ULL, 1234567ULL, 0ULL, 0ULL, 0ULL, 2250000ULL};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        for (unsigned int byte = 0u; byte < 8u; byte += 1u)
        {
            // a byte of the word, the low byte first
            s_blob[(at * 8u) + byte] = (unsigned char)((s_words[at] >> (8u * byte)) & 0xffu);
        }
    }
}

void setUp(void)
{
    char found[PATH_MAX_LEN];
    cli_unity_begun();
    if (!EMBED_CALL(tree_internal.tree_find, TreeCtx, .tree = found))
    {
        TEST_IGNORE_MESSAGE("no tree is found");
    }
    memor.cpy(&(MemoriaCfg){.dst = s_root, .src = found, .bytes = CLI_UNITY_LENGTH(found) + 1ULL});
    for (char *at = s_root; at[0] != '\0'; at += 1)
    {
        at[0] = (at[0] == '\\') ? '/' : at[0];
    }
    s_programs = query_on_path();
    s_context = (QueryContext){
        s_root, &s_programs, {line_printed, EMBED_NULL}, QUERY_LEAVE_ALL, query_terminal(), {{0}}, 0u, ""};
    s_line_count = 0u;
    account_written();
    kept_set_up();
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

void test_the_writers_account_is_read_from_its_record(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(query_retention_blob_internal.account_read, QueryRetentionBlobCtx, .blob = s_blob,
                                .size = EMBED_SIZEOF(s_blob), .account = &s_account));
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_account.records);
    TEST_ASSERT_EQUAL_UINT64(1234567ULL, s_account.bytes);
    TEST_ASSERT_EQUAL_DOUBLE(2.25, s_account.ms);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_account.panics);
}

void test_an_accounts_rate_is_in_mebibytes_a_second(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(query_retention_blob_internal.account_read, QueryRetentionBlobCtx, .blob = s_blob,
                                .size = EMBED_SIZEOF(s_blob), .account = &s_account));
    TEST_ASSERT_DOUBLE_WITHIN(
        1e-6, (1234567.0 / 1048576.0) / (2.25 / 1000.0),
        EMBED_CALL(query_retention_internal.account_rate, QueryRetentionCtx, .account_read = &s_account));
}

void test_bytes_that_are_no_account_are_refused(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(query_retention_blob_internal.account_read, QueryRetentionBlobCtx,
                                 .blob = (const unsigned char *)"nothing here", .size = 12ULL, .account = &s_account));
}

void test_no_time_writing_is_no_rate(void)
{
    memor.set(&(MemoriaCfg){.dst = s_blob + 40u, .val = 0, .bytes = 8u});
    TEST_ASSERT_TRUE(EMBED_CALL(query_retention_blob_internal.account_read, QueryRetentionBlobCtx, .blob = s_blob,
                                .size = EMBED_SIZEOF(s_blob), .account = &s_account));
    TEST_ASSERT_EQUAL_DOUBLE(
        0.0, EMBED_CALL(query_retention_internal.account_rate, QueryRetentionCtx, .account_read = &s_account));
}

void test_folders_with_runs_skip_gits_and_the_restored(void)
{
    static const char *const s_folders[3] = {"a/qry/restored", ".git/qry", "b"};
    static const char *const s_files[4] = {"a/qry/query1-x.qry", "a/qry/restored/query1-x.qry", ".git/qry/query1-x.qry",
                                           "b/other.qry"};
    static char s_found[64][QUERY_PATH_MAX_LEN];
    char base[QUERY_PATH_MAX_LEN];
    char path[QUERY_PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "build/query_test/folders",
               .joined = base);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = base);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = s_folders[at], .joined = path);
        TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path));
    }
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = s_files[at], .joined = path);
        TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                    .bytes = "", .size = 0ULL));
    }
    const unsigned int count = EMBED_CALL(query_retention_root_found_internal.folders_with_runs,
                                          QueryRetentionRootFoundCtx, .root = base, .found = s_found, .capacity = 64u);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = "a/qry", .joined = path);
    TEST_ASSERT_EQUAL_UINT(1u, count);
    TEST_ASSERT_EQUAL_STRING(path, s_found[0]);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = base);
}

void test_the_part_in_use_is_printed_on_its_own_line(void)
{
    EMBED_CALL(query_retention_context_free_part_internal.crystals_reject, QueryRetentionContextFreePartCtx,
               .context = &s_context, .free_part = 0, .why = "the part is used 3 percent", .built = 0);
    TEST_ASSERT_EQUAL_UINT(2u, s_line_count);
    TEST_ASSERT_EQUAL_STRING("  no run is stored as its crystal this time:", s_lines[0]);
    TEST_ASSERT_EQUAL_STRING("  the part is used 3 percent", s_lines[1]);
}

void test_an_unbuilt_crystal_is_printed(void)
{
    EMBED_CALL(query_retention_context_free_part_internal.crystals_reject, QueryRetentionContextFreePartCtx,
               .context = &s_context, .free_part = 1, .why = "", .built = 0);
    TEST_ASSERT_EQUAL_UINT(1u, s_line_count);
    TEST_ASSERT_EQUAL_STRING("  no run is stored as its crystal this time: the crystal's program is not built",
                             s_lines[0]);
}

void test_nothing_is_printed_where_the_crystal_is_built(void)
{
    EMBED_CALL(query_retention_context_free_part_internal.crystals_reject, QueryRetentionContextFreePartCtx,
               .context = &s_context, .free_part = 1, .why = "", .built = 1);
    TEST_ASSERT_EQUAL_UINT(0u, s_line_count);
}

void test_the_median_rate_is_printed(void)
{
    static char s_names[3][QUERY_PATH_MAX_LEN] = {"query1-a.qry", "query2-b.qry", "query3-c.qry"};
    static const double s_rates[3] = {10.0, 4.0, 12.0};
    EMBED_CALL(query_retention_context_folder_internal.median_print, QueryRetentionContextFolderCtx,
               .context = &s_context, .folder = "x/qry", .names = s_names, .rates = s_rates, .count = 3u);
    TEST_ASSERT_GREATER_THAN_UINT(0u, s_line_count);
    CLI_TEST_ASSERT_CONTAINS("3 runs read, the median 10 MiB/s", s_lines[0]);
}

void test_the_runs_under_half_the_median_are_named(void)
{
    static char s_names[3][QUERY_PATH_MAX_LEN] = {"query1-a.qry", "query2-b.qry", "query3-c.qry"};
    static const double s_rates[3] = {10.0, 4.0, 12.0};
    EMBED_CALL(query_retention_context_folder_internal.median_print, QueryRetentionContextFolderCtx,
               .context = &s_context, .folder = "x/qry", .names = s_names, .rates = s_rates, .count = 3u);
    TEST_ASSERT_TRUE(printed_contains("query2-b.qry wrote at under half the median"));
}

void test_no_runs_print_nothing(void)
{
    static char s_names[1][QUERY_PATH_MAX_LEN] = {""};
    static const double s_rates[1] = {0.0};
    EMBED_CALL(query_retention_context_folder_internal.median_print, QueryRetentionContextFolderCtx,
               .context = &s_context, .folder = "x/qry", .names = s_names, .rates = s_rates, .count = 0u);
    TEST_ASSERT_EQUAL_UINT(0u, s_line_count);
}

void test_a_folder_whose_newest_writer_runs_is_left(void)
{
    char compiler[QUERY_PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(s_programs.program, QueryEachRolePathCapacityErrMsgCfg, .context = s_programs.context,
                    .role = QUERY_ROLE_C, .path = compiler, .capacity = EMBED_SIZEOF(compiler), .err_msg = &err_msg))
    {
        TEST_IGNORE_MESSAGE("no C compiler to build the writer with");
    }
    char base[QUERY_PATH_MAX_LEN];
    char folder[QUERY_PATH_MAX_LEN];
    char old[QUERY_PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "build/query_test/retained_live",
               .joined = base);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = base);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = "qry", .joined = folder);
    err_msg.at = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.run_start, QueryFolderContextCtx, .run = &s_live,
                                .root = s_root, .folder = folder, .programs = &s_programs, .context = &s_context,
                                .err_msg = &err_msg));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "query0-20250101T000000.qry",
               .joined = old);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = old,
                                .bytes = "", .size = 0ULL));
    s_line_count = 0u;
    s_writer_real = 1;
    EMBED_CALL(query_retention_context_own_internal.folder, QueryRetentionContextOwnCtx, .context = &s_context,
               .folder = folder, .crystal = EMBED_NULL, .max = 64u, .own = &s_live.writer);
    const int printed = printed_contains("left as it is, its newest run's writer runs");
    const int stayed = EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = old);
    err_msg.at = 0ULL;
    (void)EMBED_CALL(query_context_err_msg_run_internal.run_stop, QueryContextErrMsgRunCtx, .run = &s_live,
                     .err_msg = &err_msg);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = base);
    TEST_ASSERT_TRUE(printed);
    TEST_ASSERT_TRUE(stayed);
}

void test_a_part_in_use_with_no_why_prints_nothing(void)
{
    EMBED_CALL(query_retention_context_free_part_internal.crystals_reject, QueryRetentionContextFreePartCtx,
               .context = &s_context, .free_part = 0, .why = "", .built = 0);
    TEST_ASSERT_EQUAL_UINT(0u, s_line_count);
}

// ---- the folders, their runs and the retention's run ----
//
// Stand-ins take the run, the printer, the environment, the part's state, the crystal's program, the writers and the
// pool. Each stand-in is a step by a name, and the step named in s_refused fails. The tree of the case, its folders,
// its runs and their counts stay the tree's own

// the steps taken, each a word after a space
static char s_calls[8192];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// whether `word` is among the steps taken
static int called_any(const char *word)
{
    return cellul.find(&(CatenaFinitaCfg){.src = s_calls,
                                          .cap = EMBED_SIZEOF(s_calls),
                                          .other = word,
                                          .other_cap = CLI_UNITY_LENGTH(word) + 1u}) != EMBED_NULL;
}

// The step that fails, EMBED_NULL for none. Then whether a newest run's writer runs, whether the part is free with why
// where it is not, and whether the crystal's program builds. Last, the persistent cell of the pool that the guard
// refuses, counted from 1, 0 for none, and the cells counted so far
static const char *s_refused;
static int s_writer_runs;
static int s_free;
static const char *s_part_why;
static int s_built;
static unsigned int s_refused_cell;
static unsigned int s_cells;

// the step `step` taken: whether it fails, with why into `err_msg` where the caller gives one
static int refused(const char *step, VerbaLinea *err_msg)
{
    called(step);
    const int fails =
        (s_refused != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = step, .other = s_refused, .cap = 64u});
    if (fails && (err_msg != EMBED_NULL))
    {
        mmgr_line_put(err_msg, "no ");
        mmgr_line_put(err_msg, step);
    }
    return fails;
}

// whether the text `text` names `word`
static int names(const char *text, const char *word)
{
    return cellul.find(&(CatenaFinitaCfg){
               .src = text, .cap = POOL_BYTES, .other = word, .other_cap = CLI_UNITY_LENGTH(word) + 1u}) != EMBED_NULL;
}

// a line printed: a step, and the tree's own print where the context has somewhere to print
static void print_given(const QueryTextCtx *args)
{
    called(args->text);
    if (args->context->sink.print != EMBED_NULL)
    {
        EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = args->context, .text = args->text);
    }
}

static int environment_given(const QueryNameCtx *args)
{
    called(args->name);
    return 1;
}

static int start_given(const QueryLoopsContextRunCfg *args)
{
    return !refused("start", args->err_msg);
}

static int end_given(const QueryLoopsContextRunCfg *args)
{
    return !refused("end", args->err_msg);
}

static int part_free_given(const QueryRetentionContextErrMsgCtx *args)
{
    called("part");
    mmgr_line_put(args->err_msg, s_part_why);
    return s_free;
}

static int crystal_build_given(const QueryRetentionContextCtx *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->binary, .src = "crystal", .cap = QUERY_PATH_MAX_LEN});
    called("build");
    return s_built;
}

static void swept_given(const QueryRetentionContextCtx *args)
{
    (void)args;
    called("swept");
}

static void crystals_given(const QueryRetentionContextOwnCtx *args)
{
    called("crystals");
    called(args->crystal);
}

static int writer_runs_given(const QueryWriterCtx *args)
{
    called("runs");
    return s_writer_real ? EMBED_CALL(query_writer_internal.writer_runs, QueryWriterCtx, .writer = args->writer)
                         : s_writer_runs;
}

static int full_given(const QueryCapacityPathCtx *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->full, .src = args->path, .cap = args->capacity});
    // a path made full is no step of its own, and fails only where the case asks
    return (s_refused == EMBED_NULL) || !cellul.eq(&(CatenaFinitaCfg){.src = s_refused, .other = "full", .cap = 64u});
}

// a writer's account: a run named `slow` writes at a tenth of the others, `bad` holds no account, and `none` no record
static unsigned char s_slow_blob[48];

static int latest_given(const QueryCountNameCtx *args)
{
    const int slow = names(args->writer->qry, "slow");
    *args->bytes_u8s = slow ? s_slow_blob : s_blob;
    *args->size_pointer = names(args->writer->qry, "bad") ? 12ULL : 48ULL;
    return !names(args->writer->qry, "none");
}

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses its s_refused_cell'th cell. The persistent and the temporary cells
// count together
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;

static void *persistent_counted(embed_word size, const CellOwner *owner)
{
    s_cells += 1u;
    return (s_cells == s_refused_cell) ? EMBED_NULL : pool_guard()->persistent_buf_alloc(size, owner);
}

static void *temporary_counted(embed_word size, const CellOwner *owner)
{
    s_cells += 1u;
    return (s_cells == s_refused_cell) ? EMBED_NULL : pool_guard()->temporary_buf_alloc(size, owner);
}

static const QueryTextNsTable s_test_print = {.print = print_given};
static const QueryNameNsTable s_test_environment = {.environment_set = environment_given};
static const QueryLoopsContextRunNs s_test_run = {.context_start = start_given, .context_end = end_given};
static const QueryRetentionContextErrMsgNs s_test_part = {.part_free = part_free_given};
static const QueryRetentionContextNs s_test_crystal = {.crystal_build = crystal_build_given,
                                                       .swept_again = swept_given};
static const QueryRetentionContextOwnNs s_test_own = {.crystals = crystals_given, .folder = query_retention_folder};
static const QueryWriterNs s_test_writer = {.writer_runs = writer_runs_given};
static const QueryCapacityPathNs s_test_full = {.path_full = full_given};
static const QueryCountNameNs s_test_latest = {.writer_latest = latest_given};

// the source compiled here, with the test's steps and guard
#define g_platform_guard s_test_guard
#define query_text_internal s_test_print
#define query_name_internal s_test_environment
#define query_loops_context_run s_test_run
#define query_retention_context_err_msg_internal s_test_part
#define query_retention_context_internal s_test_crystal
#define query_retention_context_own_internal s_test_own
#define query_writer_internal s_test_writer
#define query_capacity_path_internal s_test_full
#define query_count_name_internal s_test_latest
#include "includes/develop/runs/retention.c"
#undef g_platform_guard
#undef query_text_internal
#undef query_name_internal
#undef query_loops_context_run
#undef query_retention_context_err_msg_internal
#undef query_retention_context_internal
#undef query_retention_context_own_internal
#undef query_writer_internal
#undef query_capacity_path_internal
#undef query_count_name_internal

// the tree of the case and its context
static char s_tree[QUERY_PATH_MAX_LEN];
static QueryContext s_kept;

static void kept_set_up(void)
{
    s_calls[0] = '\0';
    s_refused = EMBED_NULL;
    s_writer_real = 0;
    s_writer_runs = 0;
    s_free = 1;
    s_part_why = "";
    s_built = 1;
    s_guard = *pool_guard();
    s_guard.persistent_buf_alloc = persistent_counted;
    s_guard.temporary_buf_alloc = temporary_counted;
    s_refused_cell = 0u;
    s_cells = 0u;
    // a writer's record of 3 records, 123456 bytes and 2.25 ms, a tenth of the others' rate
    memor.cpy(&(MemoriaCfg){.dst = s_slow_blob, .src = s_blob, .bytes = EMBED_SIZEOF(s_slow_blob)});
    memor.set(&(MemoriaCfg){.dst = s_slow_blob + 8u, .val = 0, .bytes = 8u});
    s_slow_blob[8] = (unsigned char)(123456u & 0xffu);
    s_slow_blob[9] = (unsigned char)((123456u >> 8u) & 0xffu);
    s_slow_blob[10] = (unsigned char)((123456u >> 16u) & 0xffu);
    cli_unity_folder("retention", s_tree);
    memor.set(&(MemoriaCfg){.dst = &s_kept, .val = 0, .bytes = EMBED_SIZEOF(s_kept)});
    s_kept.root = s_tree;
}

// `relative` under the case's tree into `path`
static const char *in_tree(const char *relative, char *path)
{
    VerbaLinea line = {path, QUERY_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, s_tree);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, relative);
    (void)mmgr_line_finish(&line);
    return path;
}

// the file `relative` of the case's tree written, its folder made
static void tree_file(const char *relative)
{
    char path[QUERY_PATH_MAX_LEN];
    char folder[QUERY_PATH_MAX_LEN];
    (void)in_tree(relative, path);
    TEST_ASSERT_TRUE(EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = path, .out = folder));
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = "x", .size = 1ULL));
}

// the folder `relative` of the case's tree made
static void tree_folder(const char *relative)
{
    char path[QUERY_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx,
                                .folder = in_tree(relative, path)));
}

void test_only_a_query_file_with_a_number_a_dash_and_the_qry_ending_marks_a_folder(void)
{
    static const char *const s_not[5] = {"n1/queryx-1.qry", "n2/query12345", "n3/query1.qry", "n4/query.qry",
                                         "n5/other-1.qry"};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        tree_file(s_not[at]);
    }
    tree_file("yes/query1-a.qry");
    tree_file("yes/query2-a.qry");
    static char s_found[8][QUERY_PATH_MAX_LEN];
    char path[QUERY_PATH_MAX_LEN];
    TEST_ASSERT_EQUAL_UINT(1u,
                           EMBED_CALL(query_retention_root_found_internal.folders_with_runs, QueryRetentionRootFoundCtx,
                                      .root = s_tree, .found = s_found, .capacity = 8u));
    TEST_ASSERT_EQUAL_STRING(in_tree("yes", path), s_found[0]);
    // a walk given no room counts them alone
    TEST_ASSERT_EQUAL_UINT(1u,
                           EMBED_CALL(query_retention_root_found_internal.folders_with_runs, QueryRetentionRootFoundCtx,
                                      .root = s_tree, .found = EMBED_NULL, .capacity = 0u));
}

void test_the_folders_found_are_sorted_and_those_past_the_room_are_left(void)
{
    static const char *const s_runs[5] = {"e/query1-a.qry", "c/query1-a.qry", "a/query1-a.qry", "d/query1-a.qry",
                                          "b/query1-a.qry"};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        tree_file(s_runs[at]);
    }
    static char s_found[5][QUERY_PATH_MAX_LEN];
    TEST_ASSERT_EQUAL_UINT(5u,
                           EMBED_CALL(query_retention_root_found_internal.folders_with_runs, QueryRetentionRootFoundCtx,
                                      .root = s_tree, .found = s_found, .capacity = 5u));
    for (unsigned int at = 1u; at < 5u; at += 1u)
    {
        TEST_ASSERT_TRUE(
            EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = s_found[at - 1u], .other_pointer = s_found[at]) < 0);
    }
    TEST_ASSERT_EQUAL_UINT(2u,
                           EMBED_CALL(query_retention_root_found_internal.folders_with_runs, QueryRetentionRootFoundCtx,
                                      .root = s_tree, .found = s_found, .capacity = 2u));
}

void test_a_folder_whose_path_passes_a_paths_room_is_not_walked(void)
{
    tree_file("deep/query1-a.qry");
    static char s_found[2][QUERY_PATH_MAX_LEN];
    TEST_ASSERT_EQUAL_UINT(1u,
                           EMBED_CALL(query_retention_root_found_internal.folders_with_runs, QueryRetentionRootFoundCtx,
                                      .root = s_tree, .found = s_found, .capacity = 2u));
    // The same tree named through `/.` again and again, its name a few bytes short of a path's room. Then the path of
    // the folder under it passes the room, and a folder on the disk need not be that deep
    static char s_long[QUERY_PATH_MAX_LEN];
    VerbaLinea line = {s_long, EMBED_SIZEOF(s_long), 0ULL};
    mmgr_line_put(&line, s_tree);
    while (line.at < (QUERY_PATH_MAX_LEN - 4u))
    {
        mmgr_line_put(&line, "/.");
    }
    TEST_ASSERT_NOT_EQUAL(0u, mmgr_line_finish(&line));
    TEST_ASSERT_EQUAL_UINT(0u,
                           EMBED_CALL(query_retention_root_found_internal.folders_with_runs, QueryRetentionRootFoundCtx,
                                      .root = s_long, .found = s_found, .capacity = 2u));
}

void test_a_writer_whose_path_is_not_made_full_keeps_the_path_given(void)
{
    QueryWriter own;
    memor.set(&(MemoriaCfg){.dst = &own, .val = 0, .bytes = EMBED_SIZEOF(own)});
    own.member = 1;
    QueryWriter writer;
    s_refused = "full";
    EMBED_CALL(query_retention_own_internal.writer_get, QueryRetentionOwnCtx, .own = &own, .qry = "runs/query1-a.qry",
               .writer = &writer);
    TEST_ASSERT_EQUAL_STRING("runs/query1-a.qry", writer.qry);
    TEST_ASSERT_EQUAL_INT(0, writer.member);
}

// the folder `relative` of the case's tree kept, with `crystal` and room for `max` runs
static void folder_kept(const char *relative, const char *crystal, unsigned int max)
{
    char folder[QUERY_PATH_MAX_LEN];
    QueryWriter own;
    memor.set(&(MemoriaCfg){.dst = &own, .val = 0, .bytes = EMBED_SIZEOF(own)});
    EMBED_CALL(query_retention_context_own_internal.folder, QueryRetentionContextOwnCtx, .context = &s_kept,
               .own = &own, .folder = in_tree(relative, folder), .crystal = crystal, .max = max);
}

void test_a_folders_runs_are_read_and_the_folder_keeps_its_newest(void)
{
    tree_file("r/query1-fast.qry");
    tree_file("r/query2-slow.qry");
    tree_file("r/query3-fast.qry");
    tree_file("r/query4-bad.qry");
    tree_file("r/query5-none.qry");
    tree_folder("r/query6-crystal");
    tree_file("r/query7-fast.qry");
    folder_kept("r", "crystal", 3u);
    TEST_ASSERT_TRUE(called_any(" runs     query7-fast.qry: 1 MiB in 3 records, 2 ms; 0 corrupt, 0 without capacity, 0 "
                                "panics"));
    TEST_ASSERT_TRUE(called_any("  r: 4 runs read, the median 523 MiB/s     query2-slow.qry wrote at under half the "
                                "median crystals crystal   r: 3 of 7 runs retained"));
    TEST_ASSERT_FALSE(called_any("query4-bad.qry:"));
    TEST_ASSERT_FALSE(called_any("query5-none.qry:"));
}

void test_a_folder_whose_newest_runs_writer_runs_is_left_as_it_is(void)
{
    tree_file("r/query1-a.qry");
    tree_file("r/query2-a.qry");
    s_writer_runs = 1;
    folder_kept("r", EMBED_NULL, 1u);
    TEST_ASSERT_EQUAL_STRING(" runs   r: left as it is, its newest run's writer runs", s_calls);
}

void test_a_folder_whose_newest_run_is_a_crystal_or_has_no_runs_is_kept(void)
{
    tree_file("r/query1-a.qry");
    tree_folder("r/query2-a");
    s_writer_runs = 1;
    folder_kept("r", EMBED_NULL, 64u);
    TEST_ASSERT_TRUE(called_any("  r: 1 runs read"));
    TEST_ASSERT_TRUE(called_any("  r: 2 of 2 runs retained"));
    TEST_ASSERT_FALSE(called_any("crystals"));
    kept_set_up();
    tree_folder("e");
    folder_kept("e", EMBED_NULL, 64u);
    TEST_ASSERT_EQUAL_STRING("   e: 0 of 0 runs retained", s_calls);
}

void test_a_folder_whose_cells_are_refused_reads_no_account(void)
{
    // the cells that retention.c takes: the runs' names, their rates and their median. A list of runs takes its own
    static const unsigned int s_cells_refused[3] = {1u, 2u, 3u};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        kept_set_up();
        tree_file("r/query1-a.qry");
        s_refused_cell = s_cells_refused[at];
        folder_kept("r", EMBED_NULL, 64u);
        TEST_ASSERT_FALSE(called_any("runs read"));
        TEST_ASSERT_TRUE(called_any("  r: 1 of 1 runs retained"));
    }
}

void test_a_median_line_past_its_room_is_not_printed(void)
{
    static char s_folder[QUERY_PATH_MAX_LEN + 128u];
    memor.set(&(MemoriaCfg){.dst = s_folder, .val = 'x', .bytes = EMBED_SIZEOF(s_folder) - 1u});
    s_folder[EMBED_SIZEOF(s_folder) - 1u] = '\0';
    static char s_names[1][QUERY_PATH_MAX_LEN] = {"query1-a.qry"};
    static const double s_rates[1] = {10.0};
    EMBED_CALL(query_retention_context_folder_internal.median_print, QueryRetentionContextFolderCtx, .context = &s_kept,
               .folder = s_folder, .names = s_names, .rates = s_rates, .count = 1u);
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

// the retention run with `count` words: the code it answers
static int retention(unsigned int count)
{
    static const char *const s_words[1] = {"x"};
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    return query_retention_run(
        &(QueryLoopCfg){.context = &s_kept, .words = s_words, .count = count, .err_msg = &err_msg});
}

void test_the_retention_keeps_each_folder_with_runs_and_sweeps_again(void)
{
    tree_file("a/query1-x.qry");
    tree_file("b/query1-x.qry");
    TEST_ASSERT_EQUAL_INT(0, retention(0u));
    TEST_ASSERT_TRUE(called_any(" QRY start part build"));
    TEST_ASSERT_TRUE(called_any("  a: 1 of 1 runs retained"));
    TEST_ASSERT_TRUE(called_any("  b: 1 of 1 runs retained end swept"));
    TEST_ASSERT_TRUE(called_any("crystals crystal"));
}

void test_the_retention_takes_no_words_and_stops_where_its_run_does(void)
{
    TEST_ASSERT_EQUAL_INT(-1, retention(1u));
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    s_refused = "start";
    TEST_ASSERT_EQUAL_INT(-1, retention(0u));
    TEST_ASSERT_FALSE(called_any("part"));
    kept_set_up();
    s_refused = "end";
    TEST_ASSERT_EQUAL_INT(-1, retention(0u));
    TEST_ASSERT_FALSE(called_any("swept"));
}

void test_a_part_in_use_or_a_crystal_not_built_stores_no_crystal(void)
{
    tree_file("a/query1-x.qry");
    s_free = 0;
    s_part_why = "the part is used";
    TEST_ASSERT_EQUAL_INT(0, retention(0u));
    TEST_ASSERT_FALSE(called_any("build"));
    TEST_ASSERT_TRUE(called_any("  no run is stored as its crystal this time:   the part is used"));
    TEST_ASSERT_FALSE(called_any("crystals"));
    kept_set_up();
    tree_file("a/query1-x.qry");
    s_built = 0;
    TEST_ASSERT_EQUAL_INT(0, retention(0u));
    TEST_ASSERT_TRUE(called_any("the crystal's program is not built"));
    TEST_ASSERT_FALSE(called_any("crystals"));
}

void test_a_retention_whose_folders_cell_is_refused_keeps_no_folder(void)
{
    tree_file("a/query1-x.qry");
    s_refused_cell = 1u;
    TEST_ASSERT_EQUAL_INT(0, retention(0u));
    TEST_ASSERT_FALSE(called_any("runs retained"));
    TEST_ASSERT_TRUE(called_any(" end swept"));
}
