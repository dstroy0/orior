// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_tables.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/compute/learn/tables.c
//
// The suite reads the compiler's version off the output of nvcc. A V inside a word is not the version, and an output
// with no version gives none. The suite reads the architectures off the list of nvcc.
//
// The vendor's archive takes its name from the version. A path goes into the container as the container sees it. The
// suite keeps the architectures that the words name, and it refuses one past its room
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/system_calls/query_internal.h"
#include "includes/base/system_calls/query_loops.h"
#include "includes/compute/learn/tables_internal.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_root[QUERY_PATH_MAX_LEN];

static int s_ready;

static void tables_set_up(void);

void setUp(void)
{
    char found[PATH_MAX_LEN];
    cli_unity_begun();
    tables_set_up();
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
    s_ready = 1;
}

void tearDown(void)
{
}

void test_the_version_is_read_off_nvcc(void)
{
    static const char s_version[] =
        "Cuda compilation tools, release 13.3, V13.3.73\nBuild cuda_13.3.r13.3/compiler.38244171_0";
    char version[64];
    TEST_ASSERT_TRUE(EMBED_CALL(query_tables_output_internal.version_get, QueryTablesOutputCtx,
                                .output = (const unsigned char *)s_version, .size = EMBED_SIZEOF(s_version) - 1u,
                                .version = version, .capacity = EMBED_SIZEOF(version)));
    TEST_ASSERT_EQUAL_STRING("13.3.73", version);
}

void test_a_v_inside_a_word_is_not_the_version(void)
{
    static const char s_version[] = "NVIDIA (R) Cuda compiler driver\nVolta V12.8.93\n";
    char version[64];
    TEST_ASSERT_TRUE(EMBED_CALL(query_tables_output_internal.version_get, QueryTablesOutputCtx,
                                .output = (const unsigned char *)s_version, .size = EMBED_SIZEOF(s_version) - 1u,
                                .version = version, .capacity = EMBED_SIZEOF(version)));
    TEST_ASSERT_EQUAL_STRING("12.8.93", version);
}

void test_no_version_is_read_off_nothing(void)
{
    char version[64];
    TEST_ASSERT_FALSE(EMBED_CALL(query_tables_output_internal.version_get, QueryTablesOutputCtx,
                                 .output = (const unsigned char *)"nothing", .size = 7ULL, .version = version,
                                 .capacity = EMBED_SIZEOF(version)));
}

void test_the_architectures_are_read_off_nvcc(void)
{
    static const char s_arches[] = "compute_75 compute_80 compute_120\n";
    char arches[8][16];
    TEST_ASSERT_EQUAL_UINT(3u, EMBED_CALL(query_tables_internal.architectures_get, QueryTablesCtx,
                                          .output = (const unsigned char *)s_arches,
                                          .size = EMBED_SIZEOF(s_arches) - 1u, .arches = arches));
    TEST_ASSERT_EQUAL_STRING("sm_75", arches[0]);
    TEST_ASSERT_EQUAL_STRING("sm_80", arches[1]);
    TEST_ASSERT_EQUAL_STRING("sm_120", arches[2]);
}

void test_the_vendors_archive_is_named_by_version(void)
{
    char archive[128];
    EMBED_CALL(query_tables_capacity_internal.archive_by_name, QueryTablesCapacityCtx, .version_read = "13.3.73",
               .archive = archive, .capacity = EMBED_SIZEOF(archive));
    TEST_ASSERT_EQUAL_STRING("cuda_nvdisasm-linux-x86_64-13.3.73-archive", archive);
}

void test_a_path_is_written_as_the_container_sees_it(void)
{
    char inside[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_tables_root_internal.in_container, QueryTablesRootCtx, .root = "D:\\tree",
               .path_read = "D:\\tree\\build\\vendor\\nvidia\\cubins\\sm_86.cubin", .inside = inside);
    TEST_ASSERT_EQUAL_STRING("/tree/build/vendor/nvidia/cubins/sm_86.cubin", inside);
}

void test_architectures_named_by_the_words_are_kept_and_one_past_its_room_is_refused(void)
{
    static char s_arches[QUERY_ARCHITECTURES_MAX][16];
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    static const char *const s_named[2] = {"sm_86", "sm_90abcdefghij"};
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_CALL(query_tables_err_msg_internal.architectures, QueryTablesErrMsgCtx,
                                          .err_msg = &err_msg, .context = EMBED_NULL, .run = EMBED_NULL,
                                          .words = s_named, .count = 2u, .arches = s_arches));
    TEST_ASSERT_EQUAL_STRING("sm_90abcdefghij", s_arches[1]);
    static const char *const s_long[2] = {"sm_86", "sm_90abcdefghijk"};
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(query_tables_err_msg_internal.architectures, QueryTablesErrMsgCtx,
                                          .err_msg = &err_msg, .context = EMBED_NULL, .run = EMBED_NULL,
                                          .words = s_long, .count = 2u, .arches = s_arches));
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_STRING("sm_90abcdefghijk is no architecture: an architecture's name holds 15 bytes at most", why);
}

// the version that `text` names into `version`, "" for none: whether the read finds one
static int version_of(const char *text, char *version)
{
    version[0] = '\0';
    return EMBED_CALL(query_tables_output_internal.version_get, QueryTablesOutputCtx,
                      .output = (const unsigned char *)text, .size = CLI_UNITY_LENGTH(text), .version = version,
                      .capacity = 64u);
}

void test_a_version_is_a_v_at_a_words_start_and_digits_and_dots_to_its_end(void)
{
    char version[64];
    TEST_ASSERT_TRUE(version_of("nvcc\nV12.0\n", version));
    TEST_ASSERT_EQUAL_STRING("12.0", version);
    TEST_ASSERT_TRUE(version_of("V13.3", version));
    TEST_ASSERT_EQUAL_STRING("13.3", version);
    TEST_ASSERT_TRUE(version_of("V13.3\r\n", version));
    TEST_ASSERT_EQUAL_STRING("13.3", version);
    TEST_ASSERT_TRUE(version_of("V12.4 build", version));
    TEST_ASSERT_EQUAL_STRING("12.4", version);
    // a V with no digits after it, a V whose digits run into a letter, and a V last in the text are no version
    TEST_ASSERT_FALSE(version_of("V x", version));
    TEST_ASSERT_FALSE(version_of("V13x V", version));
    TEST_ASSERT_FALSE(version_of("aV", version));
}

void test_only_a_compute_word_of_an_architectures_length_names_one(void)
{
    static const char s_words[] = "sm_86 compute_ compute_1234567890 abcdefgh_10 compute_86";
    char arches[8][16];
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_CALL(query_tables_internal.architectures_get, QueryTablesCtx,
                                          .output = (const unsigned char *)s_words, .size = EMBED_SIZEOF(s_words) - 1u,
                                          .arches = arches));
    TEST_ASSERT_EQUAL_STRING("sm_86", arches[0]);
}

void test_a_path_outside_the_tree_goes_in_whole(void)
{
    char inside[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_tables_root_internal.in_container, QueryTablesRootCtx, .root = "/a/tree",
               .path_read = "/a/treeish/x", .inside = inside);
    TEST_ASSERT_EQUAL_STRING("/tree//a/treeish/x", inside);
    EMBED_CALL(query_tables_root_internal.in_container, QueryTablesRootCtx, .root = "/a/tree", .path_read = "/b/x",
               .inside = inside);
    TEST_ASSERT_EQUAL_STRING("/tree//b/x", inside);
    EMBED_CALL(query_tables_root_internal.in_container, QueryTablesRootCtx, .root = "/a/tree",
               .path_read = "/a/tree/build/x", .inside = inside);
    TEST_ASSERT_EQUAL_STRING("/tree/build/x", inside);
}

void test_an_architectures_tables_are_its_instructions_and_its_latencies(void)
{
    char instructions[QUERY_PATH_MAX_LEN];
    char latencies[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_tables_out_internal.get, QueryTablesOutCtx, .out = "out", .arch = "sm_86",
               .instructions = instructions, .latencies = latencies);
    TEST_ASSERT_EQUAL_STRING("out/tables/sm_86_instructions.txt", instructions);
    TEST_ASSERT_EQUAL_STRING("out/tables/sm_86_latencies.txt", latencies);
}

// ---- the compiler's list, the vendor's disassembler and the key cubins ----
//
// Stand-ins take the run's programs and their runs, the run's writer and the printer. Each stand-in is a step by a
// name, and the step named in s_refused fails. The tree of the case, its folders, its files and its paths stay the
// tree's own

// the steps taken, each a word after a space
static char s_calls[4096];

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

// The step that fails, EMBED_NULL for none. Then the step that ends with a code and that code. Then the text that nvcc
// writes, and whether the vendor's archive holds the disassembler
static const char *s_refused;
static const char *s_coded;
static long long s_code;
static const char *s_nvcc_text;
static int s_archive_whole;
// the words of the last run, joined by spaces
static char s_ran[4096];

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

// the program of each role by its name, which is its step
static int program_given(const QueryEachRolePathCapacityErrMsgCfg *args)
{
    const char *const name = (args->role == QUERY_ROLE_NVCC)   ? "nvcc"
                             : (args->role == QUERY_ROLE_CURL) ? "curl"
                             : (args->role == QUERY_ROLE_TAR)  ? "tar"
                                                               : "other";
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path, .src = name, .cap = args->capacity});
    char step[32];
    VerbaLinea line = {step, EMBED_SIZEOF(step), 0ULL};
    mmgr_line_put(&line, "role:");
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    return !refused(step, args->err_msg);
}

static const QueryPrograms s_programs = {.program = program_given};

// a run by its name, which is its step. Tar unpacks the disassembler where the archive holds it
static int ran(const QueryLoopsContextErrMsgNameRunCfg *args)
{
    VerbaLinea line = {s_ran, EMBED_SIZEOF(s_ran), 0ULL};
    for (unsigned int at = 0u; args->words[at] != EMBED_NULL; at += 1u)
    {
        mmgr_line_put(&line, (at == 0u) ? "" : " ");
        mmgr_line_put(&line, args->words[at]);
    }
    (void)mmgr_line_finish(&line);
    *args->code =
        ((s_coded != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_coded, .cap = 64u}))
            ? s_code
            : 0LL;
    const int fails = refused(args->name, args->err_msg);
    if (!fails && s_archive_whole && cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "tar", .cap = 64u}))
    {
        char program[QUERY_PATH_MAX_LEN];
        VerbaLinea path = {program, EMBED_SIZEOF(program), 0ULL};
        mmgr_line_put(&path, args->words[4]);
        mmgr_line_put(&path, "/cuda_nvdisasm-linux-x86_64-12.8.93-archive/bin");
        (void)mmgr_line_finish(&path);
        TEST_ASSERT_TRUE(
            EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = program));
        mmgr_line_put(&path, "/nvdisasm");
        (void)mmgr_line_finish(&path);
        TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = program,
                                    .bytes = "x", .size = 1ULL));
    }
    return !fails;
}

// the text that nvcc wrote, read back by the run's name. Its step is "kept:" and that name
static int latest_given(const QueryCountNameCtx *args)
{
    *args->bytes_u8s = (const unsigned char *)s_nvcc_text;
    *args->size_pointer = CLI_UNITY_LENGTH(s_nvcc_text);
    char step[64];
    VerbaLinea line = {step, EMBED_SIZEOF(step), 0ULL};
    mmgr_line_put(&line, "kept:");
    mmgr_line_put(&line, args->name);
    (void)mmgr_line_finish(&line);
    return !refused(step, EMBED_NULL);
}

static void print_given(const QueryTextCtx *args)
{
    called(args->text);
}

static const QueryLoopsContextErrMsgNameRunNs s_test_runs = {.context_teed = ran, .context_dispatch = ran};
static const QueryCountNameNs s_test_latest = {.writer_latest = latest_given};
static const QueryTextNsTable s_test_print = {.print = print_given};

// the source compiled here, with the test's steps
#define query_loops_context_err_msg_name_run s_test_runs
#define query_count_name_internal s_test_latest
#define query_text_internal s_test_print
#include "includes/compute/learn/tables.c"
#undef query_loops_context_err_msg_name_run
#undef query_count_name_internal
#undef query_text_internal

// the tree of the case, its context, its run, the tables' folder in it, and why a call failed
static char s_case_root[QUERY_PATH_MAX_LEN];
static char s_out[QUERY_PATH_MAX_LEN];
static QueryContext s_context;
static QueryRun s_run;
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

static void tables_set_up(void)
{
    s_calls[0] = '\0';
    s_refused = EMBED_NULL;
    s_coded = EMBED_NULL;
    s_code = 0LL;
    s_nvcc_text = "compute_75 compute_86\n";
    s_archive_whole = 1;
    s_ran[0] = '\0';
    cli_unity_folder("tables", s_case_root);
    VerbaLinea line = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    mmgr_line_put(&line, s_case_root);
    mmgr_line_put(&line, "/" QUERY_TABLES_OUT);
    (void)mmgr_line_finish(&line);
    memor.set(&(MemoriaCfg){.dst = &s_context, .val = 0, .bytes = EMBED_SIZEOF(s_context)});
    s_context.root = s_case_root;
    s_context.programs = &s_programs;
    memor.set(&(MemoriaCfg){.dst = &s_run, .val = 0, .bytes = EMBED_SIZEOF(s_run)});
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

// the architectures the compiler lists, read into `arches`: their count
static unsigned int listed(char (*arches)[16])
{
    s_err.at = 0ULL;
    return EMBED_CALL(query_tables_err_msg_internal.architectures, QueryTablesErrMsgCtx, .err_msg = &s_err,
                      .context = &s_context, .run = &s_run, .words = EMBED_NULL, .count = 0u, .arches = arches);
}

void test_with_no_words_the_architectures_are_those_the_compiler_lists(void)
{
    static char s_arches[QUERY_ARCHITECTURES_MAX][16];
    TEST_ASSERT_EQUAL_UINT(2u, listed(s_arches));
    TEST_ASSERT_EQUAL_STRING("sm_86", s_arches[1]);
    TEST_ASSERT_EQUAL_STRING("nvcc --list-gpu-arch", s_ran);
    TEST_ASSERT_TRUE(called_any(" role:nvcc nvcc_architectures.txt kept:nvcc_architectures.txt"));
}

void test_a_compiler_that_lists_nothing_names_no_architecture(void)
{
    static char s_arches[QUERY_ARCHITECTURES_MAX][16];
    s_nvcc_text = "nothing\n";
    TEST_ASSERT_EQUAL_UINT(0u, listed(s_arches));
    TEST_ASSERT_EQUAL_STRING("nvcc lists no architecture", why_read());
    static const char *const s_steps[2] = {"role:nvcc", "nvcc_architectures.txt"};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        tables_set_up();
        s_refused = s_steps[at];
        TEST_ASSERT_EQUAL_UINT(0u, listed(s_arches));
        TEST_ASSERT_EQUAL_STRING(s_steps[at], why_read() + 3);
    }
}

void test_a_run_that_kept_no_list_or_version_gives_none(void)
{
    static char s_arches[QUERY_ARCHITECTURES_MAX][16];
    s_refused = "kept:nvcc_architectures.txt";
    TEST_ASSERT_EQUAL_UINT(0u, listed(s_arches));
    TEST_ASSERT_EQUAL_STRING("the run contains no nvcc_architectures.txt", why_read());
    tables_set_up();
    char program[QUERY_PATH_MAX_LEN];
    s_nvcc_text = "V12.8.93\n";
    s_refused = "kept:nvcc_version.txt";
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(query_tables_out_err_msg_internal.disassembler, QueryTablesOutErrMsgCtx,
                                        .out = s_out, .err_msg = &s_err, .context = &s_context, .run = &s_run,
                                        .program = program));
    TEST_ASSERT_EQUAL_STRING("nvcc --version names no version", why_read());
}

// the vendor's disassembler found or fetched into `program`: whether it is there
static int disassembler(char *program)
{
    s_err.at = 0ULL;
    return EMBED_CALL(query_tables_out_err_msg_internal.disassembler, QueryTablesOutErrMsgCtx, .out = s_out,
                      .err_msg = &s_err, .context = &s_context, .run = &s_run, .program = program);
}

void test_the_disassembler_is_fetched_and_unpacked_once(void)
{
    char program[QUERY_PATH_MAX_LEN];
    s_nvcc_text = "Cuda compilation tools, V12.8.93\n";
    TEST_ASSERT_TRUE(disassembler(program));
    CLI_TEST_ASSERT_CONTAINS("/download/cuda_nvdisasm-linux-x86_64-12.8.93-archive/bin/nvdisasm", program);
    TEST_ASSERT_TRUE(called_any("  the vendor's disassembler for Linux 12.8.93 fetched curl tar"));
    CLI_TEST_ASSERT_CONTAINS("tar -xf ", s_ran);
    // a second call finds it there and fetches nothing
    s_calls[0] = '\0';
    TEST_ASSERT_TRUE(disassembler(program));
    TEST_ASSERT_FALSE(called_any("curl"));
}

void test_the_disassembler_is_not_given_where_a_step_of_its_fetch_fails(void)
{
    char program[QUERY_PATH_MAX_LEN];
    static const char *const s_steps[5] = {"role:nvcc", "nvcc_version.txt", "role:curl", "role:tar", "curl"};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        tables_set_up();
        s_nvcc_text = "V12.8.93\n";
        s_refused = s_steps[at];
        TEST_ASSERT_FALSE(disassembler(program));
        CLI_TEST_ASSERT_CONTAINS(s_steps[at], why_read());
    }
}

void test_a_version_that_nvcc_does_not_name_fetches_nothing(void)
{
    char program[QUERY_PATH_MAX_LEN];
    s_nvcc_text = "no version here\n";
    TEST_ASSERT_FALSE(disassembler(program));
    TEST_ASSERT_EQUAL_STRING("nvcc --version names no version", why_read());
    TEST_ASSERT_FALSE(called_any("curl"));
}

void test_an_archive_not_fetched_unpacked_or_holding_no_disassembler_gives_none(void)
{
    char program[QUERY_PATH_MAX_LEN];
    s_nvcc_text = "V12.8.93\n";
    s_coded = "curl";
    s_code = 22LL;
    TEST_ASSERT_FALSE(disassembler(program));
    CLI_TEST_ASSERT_CONTAINS("the vendor's archive could not be fetched: https://developer.download.nvidia.com/"
                             "compute/cuda/redist/cuda_nvdisasm/linux-x86_64/"
                             "cuda_nvdisasm-linux-x86_64-12.8.93-archive.tar.xz",
                             why_read());
    tables_set_up();
    s_nvcc_text = "V12.8.93\n";
    s_coded = "tar";
    s_code = 2LL;
    TEST_ASSERT_FALSE(disassembler(program));
    CLI_TEST_ASSERT_CONTAINS("-archive.tar.xz could not be unpacked", why_read());
    tables_set_up();
    s_nvcc_text = "V12.8.93\n";
    s_refused = "tar";
    TEST_ASSERT_FALSE(disassembler(program));
    CLI_TEST_ASSERT_CONTAINS("-archive.tar.xz could not be unpacked", why_read());
    tables_set_up();
    s_nvcc_text = "V12.8.93\n";
    s_archive_whole = 0;
    TEST_ASSERT_FALSE(disassembler(program));
    CLI_TEST_ASSERT_CONTAINS("-archive.tar.xz contains no nvdisasm", why_read());
}

// a file at `relative` under the tables' folder, its folder made
static void out_file(const char *relative)
{
    char path[QUERY_PATH_MAX_LEN];
    char folder[QUERY_PATH_MAX_LEN];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, s_out);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, relative);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_TRUE(EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = path, .out = folder));
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = "x", .size = 1ULL));
}

void test_a_download_folder_that_cannot_be_made_fetches_nothing(void)
{
    char program[QUERY_PATH_MAX_LEN];
    s_nvcc_text = "V12.8.93\n";
    out_file("download");
    TEST_ASSERT_FALSE(disassembler(program));
    CLI_TEST_ASSERT_CONTAINS("/download could not be made", why_read());
    TEST_ASSERT_FALSE(called_any("curl"));
}

// the key cubin of sm_86 found or compiled into `cubin`: whether it is there
static int key_cubin(char *cubin)
{
    s_err.at = 0ULL;
    return EMBED_CALL(query_tables_out_arch_internal.key_cubin, QueryTablesOutArchCtx, .out = s_out, .arch = "sm_86",
                      .err_msg = &s_err, .context = &s_context, .run = &s_run, .cubin = cubin);
}

void test_the_key_is_written_and_compiled_for_an_architecture(void)
{
    char cubin[QUERY_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(key_cubin(cubin));
    CLI_TEST_ASSERT_CONTAINS("/cubins/sm_86.cubin", cubin);
    CLI_TEST_ASSERT_CONTAINS("nvcc -arch=sm_86 -cubin -o ", s_ran);
    CLI_TEST_ASSERT_CONTAINS("/cubins/key.cu", s_ran);
    char key[QUERY_PATH_MAX_LEN];
    VerbaLinea line = {key, EMBED_SIZEOF(key), 0ULL};
    mmgr_line_put(&line, s_out);
    mmgr_line_put(&line, "/cubins/key.cu");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = key));
    // the key there and its cubin there compile nothing
    out_file("cubins/sm_86.cubin");
    s_calls[0] = '\0';
    TEST_ASSERT_TRUE(key_cubin(cubin));
    TEST_ASSERT_FALSE(called_any("nvcc"));
}

void test_a_key_cubin_is_not_given_where_its_key_or_compile_fails(void)
{
    char cubin[QUERY_PATH_MAX_LEN];
    // a file where the cubins' folder goes
    out_file("cubins");
    TEST_ASSERT_FALSE(key_cubin(cubin));
    CLI_TEST_ASSERT_CONTAINS("/cubins/key.cu could not be written", why_read());
    // a folder where the key goes
    tables_set_up();
    out_file("cubins/key.cu/a");
    TEST_ASSERT_FALSE(key_cubin(cubin));
    CLI_TEST_ASSERT_CONTAINS("/cubins/key.cu could not be written", why_read());
    static const char *const s_steps[2] = {"role:nvcc", "nvcc"};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        tables_set_up();
        s_refused = s_steps[at];
        TEST_ASSERT_FALSE(key_cubin(cubin));
        CLI_TEST_ASSERT_CONTAINS("nvcc did not compile the key for sm_86", why_read());
    }
    tables_set_up();
    s_coded = "nvcc";
    s_code = 1LL;
    TEST_ASSERT_FALSE(key_cubin(cubin));
    CLI_TEST_ASSERT_CONTAINS("nvcc did not compile the key for sm_86", why_read());
}
