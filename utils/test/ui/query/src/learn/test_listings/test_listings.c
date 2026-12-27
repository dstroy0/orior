// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_listings.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/compute/learn/listings.c
//
// Stand-ins take the run's writer, the vendor's listing tool, the disassembler and the pool. The run's table of the
// engine is a text of the case. The writer gives it for the path `<folder>/engine.tsv` alone
#include "includes/base/system_calls/query_loops.h"
#include "includes/text/messages/messages.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the folder of the engine's codes, as the stick gives it
#define LISTINGS_FOLDER "build/measuring_stick/engine"

// the calls of the parts, each a word after a space
static char s_calls[4096];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// the role whose program the system lacks, QUERY_ROLE_COUNT for none
static QueryRole s_missing;

static int program_given(const QueryEachRolePathCapacityErrMsgCfg *args)
{
    if (args->role == s_missing)
    {
        mmgr_line_put(args->err_msg, "no such program");
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path, .src = "nvdisasm", .cap = args->capacity});
    return 1;
}

static const QueryPrograms s_programs = {.program = program_given};

// the tool that the system lacks, EMBED_NULL for none
static const char *s_tool_missing;

static int tool_given(const QueryLoopsErrMsgContextCfg *args)
{
    if ((s_tool_missing != EMBED_NULL) &&
        cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_tool_missing, .cap = 64u}))
    {
        mmgr_line_put(args->err_msg, "no such tool");
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->binary, .src = args->name, .cap = QUERY_PATH_MAX_LEN});
    return 1;
}

// whether the listing tool starts, and the code that it ends with
static int s_starts;
static long long s_code;

static int ran(const QueryLoopsContextErrMsgNameRunCfg *args)
{
    called(args->name);
    if (!s_starts)
    {
        mmgr_line_put(args->err_msg, "it did not start");
        return 0;
    }
    *args->code = s_code;
    return 1;
}

// The run's table of the engine, EMBED_NULL where the run holds none. Then whether the run holds each listing, takes
// each listing as a file, and takes the list of codes. Then the list that it took
static const char *s_table;
static int s_blob_held;
static int s_file_taken;
static int s_list_taken;
static char s_list[4096];

static int current_given(const QueryCountNameCtx *args)
{
    if ((s_table == EMBED_NULL) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = args->path, .other = LISTINGS_FOLDER "/engine.tsv", .cap = 64u}))
    {
        return 0;
    }
    *args->bytes_u8s = (const unsigned char *)s_table;
    *args->size_pointer = CLI_UNITY_LENGTH(s_table);
    return 1;
}

static int latest_given(const QueryCountNameCtx *args)
{
    static const unsigned char blob[3] = {'d', 'i', 's'};
    called(args->name);
    *args->bytes_u8s = blob;
    *args->size_pointer = EMBED_SIZEOF(blob);
    return s_blob_held;
}

static int writer_file_given(const QueryPathBytesSizeCtx *args)
{
    called(args->path);
    return s_file_taken;
}

static int writer_append_given(const QueryNameBytesCtx *args)
{
    const unsigned long long size = (args->size < 4095ULL) ? args->size : 4095ULL;
    memor.cpy(&(MemoriaCfg){.dst = s_list, .src = args->bytes, .bytes = size});
    s_list[size] = '\0';
    return s_list_taken;
}

static const QueryLoopsErrMsgContextNs s_test_tools = {.context_tool = tool_given};
static const QueryLoopsContextErrMsgNameRunNs s_test_runs = {.context_teed = ran, .context_dispatch = ran};
static const QueryCountNameNs s_test_writer = {.writer_latest = latest_given, .writer_current = current_given};
static const QueryPathBytesSizeNs s_test_writer_file = {.file_write = query_file_write,
                                                        .writer_file = writer_file_given};
static const QueryNameBytesNs s_test_append = {.writer_append = writer_append_given};

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses each temporary cell of `s_refused_size` bytes. A size of 0 refuses none
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static embed_word s_refused_size;

static void *temporary_refused(embed_word size, const CellOwner *owner)
{
    return ((s_refused_size != 0u) && (size == s_refused_size)) ? EMBED_NULL
                                                                : pool_guard()->temporary_buf_alloc(size, owner);
}

// the source compiled here, with the test's writer, tools, runs and guard
#define g_platform_guard s_test_guard
#define query_loops_err_msg_context s_test_tools
#define query_loops_context_err_msg_name_run s_test_runs
#define query_count_name_internal s_test_writer
#define query_path_bytes_size_internal s_test_writer_file
#define query_name_bytes_internal s_test_append
#include "includes/compute/learn/listings.c"
#undef g_platform_guard
#undef query_loops_err_msg_context
#undef query_loops_context_err_msg_name_run
#undef query_count_name_internal
#undef query_path_bytes_size_internal
#undef query_name_bytes_internal

// the context of the case, its run, and why a call failed
static QueryContext s_context;
static QueryRun s_run;
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

// the listing of the run's answered codes: 1, or 0 with why
static int listed(void)
{
    s_err.at = 0ULL;
    s_why[0] = '\0';
    s_calls[0] = '\0';
    return query_listings_read(&(QueryLoopsContextFolderCfg){.context = &s_context,
                                                             .folder = LISTINGS_FOLDER,
                                                             .err_msg = &s_err,
                                                             .run = &s_run,
                                                             .pattern = "measuring_stick_nvcc.cubin",
                                                             .prefix = "measuring_stick_",
                                                             .architecture = "SM86"});
}

void setUp(void)
{
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_refused_size = 0u;
    s_calls[0] = '\0';
    s_missing = QUERY_ROLE_COUNT;
    s_tool_missing = EMBED_NULL;
    s_starts = 1;
    s_code = 0LL;
    s_table = "0002\tanswered\t3\t20\n0001\tstopped\tfloat\n0003\tanswered\t1\t5\nnote\n\n0004\tanswered\t9";
    s_blob_held = 1;
    s_file_taken = 1;
    s_list_taken = 1;
    s_list[0] = '\0';
    memor.set(&(MemoriaCfg){.dst = &s_context, .val = 0, .bytes = EMBED_SIZEOF(s_context)});
    s_context.programs = &s_programs;
    memor.set(&(MemoriaCfg){.dst = &s_run, .val = 0, .bytes = EMBED_SIZEOF(s_run)});
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

void test_the_answered_rows_give_their_codes_in_the_order_of_the_rows(void)
{
    TEST_ASSERT_EQUAL_INT(1, listed());
    TEST_ASSERT_EQUAL_STRING(LISTINGS_FOLDER "/0002.bin\n" LISTINGS_FOLDER "/0003.bin\n" LISTINGS_FOLDER "/0004.bin\n",
                             s_list);
    TEST_ASSERT_EQUAL_STRING(" orior_cubin_listing 0002.dis " LISTINGS_FOLDER "/0002.dis 0003.dis " LISTINGS_FOLDER
                             "/0003.dis 0004.dis " LISTINGS_FOLDER "/0004.dis",
                             s_calls);
}

void test_a_run_with_no_table_or_no_answered_row_lists_nothing(void)
{
    s_table = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT(1, listed());
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    s_table = "0001\tstopped\tfloat\n0002\tanswers\t1\n0003answered\t1\n";
    TEST_ASSERT_EQUAL_INT(1, listed());
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    TEST_ASSERT_EQUAL_STRING("", s_list);
}

void test_each_tool_or_step_of_the_listing_that_fails_ends_it(void)
{
    s_tool_missing = "orior_cubin_listing";
    TEST_ASSERT_EQUAL_INT(0, listed());
    TEST_ASSERT_EQUAL_STRING("no such tool", why_read());
    s_tool_missing = EMBED_NULL;
    s_missing = QUERY_ROLE_NVDISASM;
    TEST_ASSERT_EQUAL_INT(0, listed());
    TEST_ASSERT_EQUAL_STRING("no such program", why_read());
    s_missing = QUERY_ROLE_COUNT;
    s_list_taken = 0;
    TEST_ASSERT_EQUAL_INT(0, listed());
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    s_list_taken = 1;
    s_starts = 0;
    TEST_ASSERT_EQUAL_INT(0, listed());
    TEST_ASSERT_EQUAL_STRING("it did not start", why_read());
    s_starts = 1;
    s_code = 1LL;
    TEST_ASSERT_EQUAL_INT(0, listed());
    TEST_ASSERT_EQUAL_STRING(command_line_message("stick.vendor-did-not-read"), why_read());
    s_code = 0LL;
    s_blob_held = 0;
    TEST_ASSERT_EQUAL_INT(0, listed());
    TEST_ASSERT_EQUAL_STRING(" orior_cubin_listing 0002.dis", s_calls);
    TEST_ASSERT_TRUE(cellul.find(&(CatenaFinitaCfg){
                         .src = why_read(), .cap = EMBED_SIZEOF(s_why), .other = "0002.dis", .other_cap = 9u}) !=
                     EMBED_NULL);
    s_blob_held = 1;
    s_file_taken = 0;
    TEST_ASSERT_EQUAL_INT(0, listed());
    TEST_ASSERT_EQUAL_STRING(" orior_cubin_listing 0002.dis " LISTINGS_FOLDER "/0002.dis", s_calls);
}

void test_codes_with_no_cell_for_their_paths_or_their_list_end_the_listing(void)
{
    // the cell of the three codes' paths
    s_refused_size = 3u * QUERY_PATH_MAX_LEN;
    TEST_ASSERT_EQUAL_INT(0, listed());
    TEST_ASSERT_EQUAL_STRING(command_line_message("stick.codes-vendor-reads-could"), why_read());
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    // the list of the one code and its newline, with its 0
    s_table = "0007\tanswered\t1\n";
    s_refused_size = CLI_UNITY_LENGTH(LISTINGS_FOLDER "/0007.bin") + 2u;
    TEST_ASSERT_EQUAL_INT(0, listed());
    TEST_ASSERT_EQUAL_STRING(command_line_message("stick.codes-vendor-reads-could"), why_read());
}

void test_a_code_whose_path_passes_its_bound_ends_the_listing(void)
{
    static char table[QUERY_PATH_MAX_LEN + 32u];
    memor.set(&(MemoriaCfg){.dst = table, .val = '9', .bytes = QUERY_PATH_MAX_LEN});
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = &table[QUERY_PATH_MAX_LEN], .src = "\tanswered\t1\n", .cap = EMBED_SIZEOF(table) - QUERY_PATH_MAX_LEN});
    s_table = table;
    TEST_ASSERT_EQUAL_INT(0, listed());
    TEST_ASSERT_EQUAL_STRING(command_line_message("stick.codes-vendor-reads-could"), why_read());
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}
