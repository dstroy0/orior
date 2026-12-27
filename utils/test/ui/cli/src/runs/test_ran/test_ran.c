// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_ran.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/runner/ran.c
//
// Its cases come from the first suites test_runner, test_query_tools and test_remote.
//
// test_runner.c: stop ends a build and every process it started at once, a setting is set in the step's environment and
// leads its line, a variable set when a param has a value is set only then, and words split as a shell splits them
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "includes/codecs/blake3/blake3.h"
#include "includes/codecs/zstd/zstd.h"
#include "includes/develop/runner/runner.h"
#include "includes/develop/tools/tools.c"
#include "includes/program/command_line/catalog.h"
#include "includes/text/text.h"
#include "ui/cli/src/remote/remote.h"
#include "ui/cli/src/remote/remote_tree.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static void runner_set_up(void)
{
    cli_unity_begun();
}

static void runner_tear_down(void)
{
}

// the Python of ORIOR_TEST_PYTHON into `python`, the test ignored where it names none
static void test_python_read(char *python, unsigned long long capacity)
{
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_TEST_PYTHON",
                    .value_out = python, .capacity = capacity))
    {
        TEST_IGNORE_MESSAGE("ORIOR_TEST_PYTHON names no Python");
    }
}

void test_a_run_past_its_limit_is_ended_and_marked_stopped(void)
{
    char python[PATH_MAX_LEN];
    test_python_read(python, EMBED_SIZEOF(python));
    const char *const words[5] = {python, "-I", "-c", "import time; time.sleep(30)", EMBED_NULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    RunResult *const run_result = run_result_alloc();
    const unsigned long long began = clock_milliseconds();
    TEST_ASSERT_TRUE(EMBED_CALL(words_internal.run_result_within, WordsCtx, .words = words, .milliseconds_u64 = 500ULL,
                                .run_result = run_result, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(run_result->stopped);
    TEST_ASSERT_LESS_THAN_UINT64(10000ULL, clock_milliseconds() - began);
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
}

void test_a_run_that_ends_inside_its_limit_returns_at_its_end(void)
{
    char python[PATH_MAX_LEN];
    test_python_read(python, EMBED_SIZEOF(python));
    const char *const words[5] = {python, "-I", "-c", "print(7)", EMBED_NULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    RunResult *const run_result = run_result_alloc();
    const unsigned long long began = clock_milliseconds();
    TEST_ASSERT_TRUE(EMBED_CALL(words_internal.run_result_within, WordsCtx, .words = words,
                                .milliseconds_u64 = 60000ULL, .run_result = run_result, .err_msg = &err_msg));
    TEST_ASSERT_FALSE(run_result->stopped);
    TEST_ASSERT_EQUAL_INT64(0LL, run_result->code);
    TEST_ASSERT_LESS_THAN_UINT64(30000ULL, clock_milliseconds() - began);
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
}

// ---- the cases of the first suite test_query_tools ----

#define WRITER_TOOL "orior_qry_writer"

static char s_root[QUERY_PATH_MAX_LEN];

static char s_error[1024];

// the writer built into `out` and its path into `binary`; the test ignored where there is no C compiler
static void writer_built(char *binary, unsigned long long capacity)
{
    const QueryPrograms programs = query_on_path();
    char compiler[QUERY_PATH_MAX_LEN];
    char out[QUERY_PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    if (!EMBED_CALL(programs.program, QueryEachRolePathCapacityErrMsgCfg, .context = programs.context,
                    .role = QUERY_ROLE_C, .path = compiler, .capacity = EMBED_SIZEOF(compiler), .err_msg = &err_msg))
    {
        TEST_IGNORE_MESSAGE("no C compiler to build the writer with");
    }
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "build/query_test/tools", .joined = out);
    err_msg.at = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(query_name_capacity_internal.tool_built_into, QueryNameCapacityCtx, .root = s_root,
                                .programs = &programs, .name = WRITER_TOOL, .out_text = out, .binary = binary,
                                .capacity = capacity, .err_msg = &err_msg));
}

static void query_tools_set_up(void)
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
}

static void query_tools_tear_down(void)
{
}

void test_the_writer_with_no_words_exits_2(void)
{
    char binary[QUERY_PATH_MAX_LEN];
    writer_built(binary, EMBED_SIZEOF(binary));
    const char *const words[2] = {binary, EMBED_NULL};
    RunResult *const run_result = run_result_alloc();
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    const int run_result_well =
        EMBED_CALL(words_internal.run, WordsCtx, .words = words, .folder = EMBED_NULL, .settings = EMBED_NULL,
                   .count = 0u, .run_result = run_result, .err_msg = &err_msg);
    const long long code = run_result->code;
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    TEST_ASSERT_TRUE(run_result_well);
    TEST_ASSERT_EQUAL_INT64(2LL, code);
}

// ---- the cases of the first suite test_remote ----

// the bytes that a zstd case packs, the frame that they pack into, and the bytes that the frame reads back as
#define TEST_REMOTE_ZSTD_BYTES (700u << 10u)

static unsigned char s_zstd_input[TEST_REMOTE_ZSTD_BYTES];

static unsigned char s_zstd_frame[TEST_REMOTE_ZSTD_BYTES + (64u << 10u)];

// the bytes of s_zstd_input from `from` for `size`, the lines of a C source that repeat with a counter in each
static void zstd_lines_written(unsigned long long from, unsigned long long size)
{
    char line[96];
    unsigned long long at = from;
    for (unsigned int number = 0u; at < (from + size); number += 1u)
    {
        VerbaLinea written = {line, EMBED_SIZEOF(line), 0ULL};
        mmgr_line_put(&written, "    const unsigned int value_");
        mmgr_line_decimal(&written, number % 977u, 1u);
        mmgr_line_put(&written, " = table[at] + offset; // the next value\n");
        const unsigned long long length = written.at;
        for (unsigned long long copy = 0ULL; (copy < length) && (at < (from + size)); copy += 1ULL)
        {
            s_zstd_input[at] = (unsigned char)line[copy];
            at += 1ULL;
        }
    }
}

static void remote_set_up(void)
{
    cli_unity_begun();
}

static void remote_tear_down(void)
{
}

// The frame of the first `size` bytes of s_zstd_input read back by the reference zstd, named `name` in the folder
// `root`. The bytes that it writes are the bytes that went in
static void zstd_reference_reads(const char *root, const char *name, unsigned long long size)
{
    const long long packed = zstd_encode(&(EngineBytesRequest){
        .in = s_zstd_input, .in_bytes = size, .out = s_zstd_frame, .out_capacity = EMBED_SIZEOF(s_zstd_frame)});
    TEST_ASSERT_GREATER_THAN_INT64(0LL, packed);
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = name, .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = (const char *)s_zstd_frame, .size = (unsigned long long)packed));
    const char *const words[5] = {"zstd", "-d", "-c", path, EMBED_NULL};
    RunResult *const run_result = run_result_alloc();
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int ran = EMBED_CALL(words_internal.run, WordsCtx, .words = words, .folder = root, .settings = EMBED_NULL,
                               .count = 0u, .run_result = run_result, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    const long long code = run_result->code;
    const unsigned long long out_size = run_result->out_size;
    const int same = (out_size == size) &&
                     ((size == 0ULL) ||
                      (memor.cmp(&(MemoriaCfg){.src = run_result->out, .other = s_zstd_input, .bytes = size}) == 0));
    char failure[512];
    VerbaLinea failure_line = {failure, EMBED_SIZEOF(failure), 0ULL};
    mmgr_line_put(&failure_line, name);
    mmgr_line_put(&failure_line, ": ");
    mmgr_line_put_n(&failure_line, run_result->err, (run_result->err_size < 300ULL) ? run_result->err_size : 300ULL);
    (void)mmgr_line_finish(&failure_line);
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    TEST_ASSERT_TRUE_MESSAGE(ran, why);
    TEST_ASSERT_EQUAL_INT64_MESSAGE(0LL, code, failure);
    TEST_ASSERT_TRUE_MESSAGE(same, failure);
}

void test_the_reference_zstd_reads_each_frame_back_as_the_bytes_that_went_in(void)
{
    char root[PATH_MAX_LEN];
    cli_unity_folder("remote_zstd_reference", root);
    zstd_reference_reads(root, "empty.zst", 0ULL);
    zstd_lines_written(0ULL, TEST_REMOTE_ZSTD_BYTES);
    zstd_reference_reads(root, "short.zst", 300ULL);
    zstd_reference_reads(root, "two_bytes.zst", 65791ULL);
    zstd_reference_reads(root, "lines.zst", TEST_REMOTE_ZSTD_BYTES);
    unsigned int state = 12345u;
    for (unsigned int at = 100000u; at < 400000u; at += 1u)
    {
        state = (state * 1103515245u) + 12345u;
        s_zstd_input[at] = (unsigned char)(state >> 24u);
    }
    zstd_reference_reads(root, "mixed.zst", 500000ULL);
}

// The last case of the suite, as the remote mode holds for the rest of the process
void test_the_remote_mode_refuses_each_start_of_a_program_with_its_reason(void)
{
    TEST_ASSERT_TRUE(platform_programs_open());
    platform_programs_closed();
    TEST_ASSERT_FALSE(platform_programs_open());
    const char *const words[3] = {"zstd", "--version", EMBED_NULL};
    RunResult *const run_result = run_result_alloc();
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int ran = EMBED_CALL(words_internal.run, WordsCtx, .words = words, .folder = EMBED_NULL,
                               .settings = EMBED_NULL, .count = 0u, .run_result = run_result, .err_msg = &err_msg);
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_FALSE(ran);
    CLI_TEST_ASSERT_CONTAINS(PLATFORM_PROGRAMS_CLOSED, why);
    const char *const arguments[3] = {"zstd", "--version", EMBED_NULL};
    TEST_ASSERT_EQUAL_INT64(-1LL, (long long)platform_program_run_in(arguments, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0));
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_runner[] = {"test_a_run_past_its_limit_is_ended_and_marked_stopped",
                                               "test_a_run_that_ends_inside_its_limit_returns_at_its_end", EMBED_NULL};
static const char *const s_fixture_query_tools[] = {"test_the_writer_with_no_words_exits_2", EMBED_NULL};
static const char *const s_fixture_remote[] = {
    "test_the_reference_zstd_reads_each_frame_back_as_the_bytes_that_went_in",
    "test_the_remote_mode_refuses_each_start_of_a_program_with_its_reason", EMBED_NULL};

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
    if (fixture_holds(s_fixture_runner))
    {
        runner_set_up();
    }
    if (fixture_holds(s_fixture_query_tools))
    {
        query_tools_set_up();
    }
    if (fixture_holds(s_fixture_remote))
    {
        remote_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_runner))
    {
        runner_tear_down();
    }
    if (fixture_holds(s_fixture_query_tools))
    {
        query_tools_tear_down();
    }
    if (fixture_holds(s_fixture_remote))
    {
        remote_tear_down();
    }
}
