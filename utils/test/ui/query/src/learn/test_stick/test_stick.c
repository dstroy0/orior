// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_stick.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/query/src/learn/stick.c
//
// Stand-ins take the programs of the stick: the generator, nvcc, cuobjdump, the engine, the readers and the run's
// writer. A stand-in of a run writes the files that its program would. The tree of the case, its folders and its files
// stay the tree's own
#include "ui/cli/src/messages/messages.h"
#include "ui/query/src/query_loops.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the calls of the parts, each a word after a space
static char s_calls[4096];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, sizeof(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// whether `word` is among the calls
static int called_any(const char *word)
{
    return cellul.find(&(CatenaFinitaCfg){
               .src = s_calls, .cap = sizeof(s_calls), .other = word, .other_cap = CLI_UNITY_LENGTH(word) + 1u}) !=
           NULL;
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
    char name[16];
    VerbaLinea line = {name, sizeof(name), 0ULL};
    mmgr_line_put(&line, "role");
    mmgr_line_decimal(&line, (unsigned long long)args->role, 1u);
    (void)mmgr_line_finish(&line);
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path, .src = name, .cap = args->capacity});
    return 1;
}

static const QueryPrograms s_programs = {.program = program_given};

// The run of a program by its name. The program that fails to start, and the program that ends with a code and that
// code, NULL for none. Then the text that the generator writes, NULL for none
static const char *s_fails;
static const char *s_coded;
static long long s_code;
static const char *s_generated;
// the codes that the engine's assembler writes into its folder, each a name, NULL after the last
static const char *const *s_assembled;

// `text` written as the file at `path`
static void written(const char *path, const char *text)
{
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = text, .size = CLI_UNITY_LENGTH(text)));
}

// `folder`/`name`
static const char *path_in(const char *folder, const char *name)
{
    static char path[QUERY_PATH_MAX_LEN];
    VerbaLinea line = {path, sizeof(path), 0ULL};
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    return path;
}

static int ran(const QueryLoopsContextErrMsgNameRunCfg *args)
{
    called(args->name);
    if ((s_fails != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_fails, .cap = 64u}))
    {
        mmgr_line_put(args->err_msg, "it did not start");
        return 0;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "measuring_stick", .cap = 64u}) &&
        (s_generated != NULL))
    {
        written(args->words[2], s_generated);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "assembler.log", .cap = 64u}))
    {
        for (unsigned int at = 0u; (s_assembled != NULL) && (s_assembled[at] != NULL); at += 1u)
        {
            written(path_in(args->words[3], s_assembled[at]), "code");
        }
    }
    const int coded =
        (s_coded != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_coded, .cap = 64u});
    *args->code = coded ? s_code : 0LL;
    return 1;
}

static const QueryLoopsContextErrMsgNameRunNs s_test_runs = {.context_teed = ran, .context_dispatch = ran};

// the tool that the system lacks, NULL for none, and whether a run starts and ends
static const char *s_tool_missing;
static int s_starts;
static int s_ends;

static int tool_given(const QueryLoopsErrMsgContextCfg *args)
{
    if ((s_tool_missing != NULL) &&
        cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_tool_missing, .cap = 64u}))
    {
        mmgr_line_put(args->err_msg, "no such tool");
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->binary, .src = args->name, .cap = QUERY_PATH_MAX_LEN});
    return 1;
}

static int start_given(const QueryLoopsContextRunCfg *args)
{
    called("start");
    if (!s_starts)
    {
        mmgr_line_put(args->err_msg, "no run");
    }
    return s_starts;
}

static int end_given(const QueryLoopsContextRunCfg *args)
{
    called("end");
    return s_ends;
}

static const QueryLoopsErrMsgContextNs s_test_tools = {.context_tool = tool_given};
static const QueryLoopsContextRunNs s_test_run = {.context_start = start_given, .context_end = end_given};

// Whether the run's writer holds a blob, takes a file, takes the list of codes, and whether a run reads its files
static int s_blob_held;
static int s_file_taken;
static int s_list_taken;
static int s_reads;
static char s_list[4096];

static int latest_given(const QueryCountNameCtx *args)
{
    static const unsigned char blob[4] = {'s', 'a', 's', 's'};
    *args->bytes_u8s = blob;
    *args->size_pointer = sizeof(blob);
    return s_blob_held;
}

static int writer_file_given(const QueryPathBytesSizeCtx *args)
{
    called("file");
    return s_file_taken;
}

static int writer_append_given(const QueryNameBytesCtx *args)
{
    const unsigned long long size = (args->size < 4095ULL) ? args->size : 4095ULL;
    memor.cpy(&(MemoriaCfg){.dst = s_list, .src = args->bytes, .bytes = size});
    s_list[size] = '\0';
    return s_list_taken;
}

static int run_read_given(const QueryCountErrMsgCtx *args)
{
    (void)args;
    return s_reads;
}

static void run_leave_given(const QueryCountErrMsgCtx *args)
{
    (void)args;
    called("leave");
}

static void print_given(const QueryTextCtx *args)
{
    called(args->text);
}

// whether the pool has no room for the list of a folder's codes
static int s_codes_refused;

static int paths_alloc_given(const QueryPathsCtx *args)
{
    if (s_codes_refused)
    {
        *args->paths = (QueryPaths){NULL, 0u, 0u};
        return 0;
    }
    return query_paths_alloc(args);
}

static const QueryPathsNs s_test_paths = {.paths_alloc = paths_alloc_given};
static const QueryCountNameNs s_test_latest = {.writer_latest = latest_given};
static const QueryPathBytesSizeNs s_test_writer_file = {.file_write = query_file_write,
                                                        .writer_file = writer_file_given};
static const QueryNameBytesNs s_test_append = {.writer_append = writer_append_given};
static const QueryCountErrMsgNs s_test_count = {.run_read = run_read_given, .run_leave = run_leave_given};
static const QueryTextNsTable s_test_print = {.print = print_given};

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses each persistent cell of `s_refused_size` bytes. A size of 0 refuses none
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static size_t s_refused_size;

static void *persistent_refused(size_t size, const CellOwner *owner)
{
    return ((s_refused_size != 0u) && (size == s_refused_size)) ? NULL
                                                                : pool_guard()->persistent_buf_alloc(size, owner);
}

// whether each stand-in below reads the tree's own part, for the cases of the first suite test_query_learn. A macro's
// own name in its body stays the tree's
static int s_tree_own;

// the source compiled here, with the test's runs, tools, writer and guard
#define g_platform_guard s_test_guard
#define query_loops_context_err_msg_name_run (*(s_tree_own ? &query_loops_context_err_msg_name_run : &s_test_runs))
#define query_loops_err_msg_context (*(s_tree_own ? &query_loops_err_msg_context : &s_test_tools))
#define query_loops_context_run (*(s_tree_own ? &query_loops_context_run : &s_test_run))
#define query_count_name_internal (*(s_tree_own ? &query_count_name_internal : &s_test_latest))
#define query_path_bytes_size_internal (*(s_tree_own ? &query_path_bytes_size_internal : &s_test_writer_file))
#define query_name_bytes_internal (*(s_tree_own ? &query_name_bytes_internal : &s_test_append))
#define query_count_err_msg_internal (*(s_tree_own ? &query_count_err_msg_internal : &s_test_count))
#define query_text_internal (*(s_tree_own ? &query_text_internal : &s_test_print))
#define query_paths_internal (*(s_tree_own ? &query_paths_internal : &s_test_paths))
#include "ui/query/src/learn/learn_internal.h"
#include "ui/query/src/learn/stick.c"
#undef query_paths_internal
#undef g_platform_guard
#undef query_loops_context_err_msg_name_run
#undef query_loops_err_msg_context
#undef query_loops_context_run
#undef query_count_name_internal
#undef query_path_bytes_size_internal
#undef query_name_bytes_internal
#undef query_count_err_msg_internal
#undef query_text_internal

// the tree of the case, its context, the stick's paths in it, and why a call failed
static char s_root[QUERY_PATH_MAX_LEN];
static QueryContext s_context;
static QueryStickPaths s_paths;
static char s_why[CLI_ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, sizeof(s_why), 0ULL};

static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

// the stick run with its words: the code that it answers
static int stick(const char *const *words, unsigned int count)
{
    s_err.at = 0ULL;
    return query_stick_run(&(QueryLoopCfg){.context = &s_context, .words = words, .count = count, .err_msg = &s_err});
}

// whether a file is at `path`
static int is_file(const char *path)
{
    return EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path);
}

static void stick_set_up(void)
{
    s_tree_own = 0;
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.persistent_buf_alloc = persistent_refused;
    s_refused_size = 0u;
    s_calls[0] = '\0';
    s_missing = QUERY_ROLE_COUNT;
    s_fails = NULL;
    s_coded = NULL;
    s_code = 0LL;
    s_generated = "kernel\n";
    s_assembled = NULL;
    s_tool_missing = NULL;
    s_starts = 1;
    s_ends = 1;
    s_blob_held = 1;
    s_file_taken = 1;
    s_list_taken = 1;
    s_reads = 1;
    s_list[0] = '\0';
    s_codes_refused = 0;
    cli_unity_folder("stick", s_root);
    memor.set(&(MemoriaCfg){.dst = &s_context, .val = 0, .bytes = sizeof(s_context)});
    s_context.root = s_root;
    s_context.programs = &s_programs;
    query_stick_paths(&(QueryLoopsContextCfg){.context_read = &s_context, .paths = &s_paths});
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

static void stick_tear_down(void)
{
    cli_unity_pool_emptied();
}

// ---- the words ----

void test_the_words_name_the_vendor_the_engine_or_a_read(void)
{
    TEST_ASSERT_EQUAL_INT(QUERY_STICK_VENDOR, query_stick_words(&(QueryLoopsErrMsgWordsCfg){
                                                  .words = NULL, .count = 0u, .err_msg = &s_err}));
    TEST_ASSERT_EQUAL_INT(QUERY_STICK_VENDOR,
                          query_stick_words(&(QueryLoopsErrMsgWordsCfg){
                              .words = (const char *const[]){"vendor"}, .count = 1u, .err_msg = &s_err}));
    TEST_ASSERT_EQUAL_INT(QUERY_STICK_ENGINE,
                          query_stick_words(&(QueryLoopsErrMsgWordsCfg){
                              .words = (const char *const[]){"engine"}, .count = 1u, .err_msg = &s_err}));
    TEST_ASSERT_EQUAL_INT(QUERY_STICK_READ,
                          query_stick_words(&(QueryLoopsErrMsgWordsCfg){
                              .words = (const char *const[]){"read", "x"}, .count = 2u, .err_msg = &s_err}));
    TEST_ASSERT_EQUAL_INT(-1, stick((const char *const[]){"vendor", "x"}, 2u));
    TEST_ASSERT_EQUAL_STRING(cli_message("stick.stick-takes-nothing-vendor"), why_read());
}

void test_the_paths_lie_in_the_stick_s_folder_of_the_tree(void)
{
    TEST_ASSERT_EQUAL_STRING(path_in(s_paths.out, "measuring_stick.cu"), s_paths.cu);
    TEST_ASSERT_EQUAL_STRING(path_in(s_paths.out, "measuring_stick_nvcc.sass"), s_paths.sass);
}

// ---- a change of the stick ----

void test_a_stick_changes_where_its_text_or_its_container_differs(void)
{
    const QueryLoopsCuCfg change = {.cu = s_paths.cu, .fresh = s_paths.cu_new, .cubin = s_paths.cubin};
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_paths.out));
    TEST_ASSERT_TRUE(query_stick_change(&change));
    written(s_paths.cu, "a");
    TEST_ASSERT_TRUE(query_stick_change(&change));
    written(s_paths.cu_new, "ab");
    TEST_ASSERT_TRUE(query_stick_change(&change));
    written(s_paths.cu_new, "b");
    TEST_ASSERT_TRUE(query_stick_change(&change));
    written(s_paths.cu_new, "a");
    TEST_ASSERT_TRUE(query_stick_change(&change));
    written(s_paths.cubin, "c");
    TEST_ASSERT_FALSE(query_stick_change(&change));
    written(s_paths.cu, "");
    written(s_paths.cu_new, "");
    TEST_ASSERT_FALSE(query_stick_change(&change));
}

// ---- the vendor ----

void test_the_vendor_s_stick_compiles_lists_and_reads_its_record(void)
{
    s_coded = "orior_measuring_stick_read";
    s_code = 3LL;
    TEST_ASSERT_EQUAL_INT(3, stick(NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(
        " start measuring_stick nvcc measuring_stick_nvcc.sass file leave orior_measuring_stick_read end", s_calls);
    TEST_ASSERT_TRUE(is_file(s_paths.cu));
    TEST_ASSERT_FALSE(is_file(s_paths.cu_new));
}

void test_an_unchanged_stick_keeps_nvcc_s_container(void)
{
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_paths.out));
    written(s_paths.cu, "kernel\n");
    written(s_paths.cubin, "c");
    TEST_ASSERT_EQUAL_INT(0, stick((const char *const[]){"vendor"}, 1u));
    TEST_ASSERT_TRUE(called_any("  the stick is unchanged: nvcc's cubin retained"));
    TEST_ASSERT_FALSE(called_any(" nvcc "));
    TEST_ASSERT_FALSE(is_file(s_paths.cu_new));
}

void test_the_vendor_s_stick_with_no_tool_or_run_ends_at_once(void)
{
    s_tool_missing = "orior_measuring_stick_read";
    TEST_ASSERT_EQUAL_INT(-1, stick(NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    s_tool_missing = NULL;
    s_starts = 0;
    TEST_ASSERT_EQUAL_INT(-1, stick(NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" start", s_calls);
    s_starts = 1;
    s_ends = 0;
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(-1, stick(NULL, 0u));
    TEST_ASSERT_TRUE(called_any("end"));
}

void test_the_vendor_s_stick_whose_folder_cannot_be_made_says_so(void)
{
    // a tree whose build folder is a file
    written(path_in(s_root, "build"), "x");
    TEST_ASSERT_EQUAL_INT(-1, stick(NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" start end", s_calls);
}

void test_each_program_of_the_vendor_that_the_system_lacks_ends_the_read(void)
{
    static const QueryRole roles[3] = {QUERY_ROLE_PYTHON, QUERY_ROLE_NVCC, QUERY_ROLE_CUOBJDUMP};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_missing = roles[at];
        s_calls[0] = '\0';
        TEST_ASSERT_EQUAL_INT(-1, stick(NULL, 0u));
        TEST_ASSERT_EQUAL_STRING("no such program", why_read());
        TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = s_paths.cu));
    }
}

void test_each_program_of_the_vendor_that_fails_or_ends_with_a_code_ends_the_read(void)
{
    static const char *const names[3] = {"measuring_stick", "nvcc", "measuring_stick_nvcc.sass"};
    static const char *const whys[3] = {"stick.stick-not-written", "stick.nvcc-did-not-compile",
                                        "stick.cuobjdump-did-not-read"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_fails = names[at];
        TEST_ASSERT_EQUAL_INT(-1, stick(NULL, 0u));
        TEST_ASSERT_EQUAL_STRING("it did not start", why_read());
        TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = s_paths.cu));
        s_fails = NULL;
        s_coded = names[at];
        s_code = 1LL;
        TEST_ASSERT_EQUAL_INT(-1, stick(NULL, 0u));
        TEST_ASSERT_EQUAL_STRING(cli_message(whys[at]), why_read());
        TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = s_paths.cu));
        s_coded = NULL;
    }
}

void test_a_listing_that_the_run_does_not_hold_or_file_ends_the_read(void)
{
    s_blob_held = 0;
    TEST_ASSERT_EQUAL_INT(-1, stick(NULL, 0u));
    TEST_ASSERT_TRUE(
        cellul.find(&(CatenaFinitaCfg){
            .src = why_read(), .cap = sizeof(s_why), .other = "measuring_stick_nvcc.sass", .other_cap = 26u}) != NULL);
    s_blob_held = 1;
    s_file_taken = 0;
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = s_paths.cu));
    TEST_ASSERT_EQUAL_INT(-1, stick(NULL, 0u));
}

void test_a_new_text_that_cannot_take_the_old_one_s_place_says_so(void)
{
    // the place of the old text is a folder
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_paths.cu));
    written(path_in(s_paths.cu, "inside"), "x");
    TEST_ASSERT_EQUAL_INT(-1, stick(NULL, 0u));
    TEST_ASSERT_TRUE(cellul.find(&(CatenaFinitaCfg){
                         .src = why_read(), .cap = sizeof(s_why), .other = "measuring_stick.cu", .other_cap = 19u}) !=
                     NULL);
}

// ---- the engine ----

void test_the_engine_s_stick_clears_its_folder_writes_its_codes_and_reads_them(void)
{
    const char *const out = path_in(s_paths.out, "engine");
    static char engine[QUERY_PATH_MAX_LEN];
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = engine, .src = out, .cap = sizeof(engine)});
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = engine));
    static const char *const old[6] = {"k.sass", "k.bin", "k.dis", "k.registers", "keep.txt", "plain"};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        written(path_in(engine, old[at]), "old");
    }
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx,
                                .folder = path_in(engine, "a.bin")));
    static const char *const codes[5] = {"measuring_stick_2.bin", "measuring_stick_1.bin", ".bin", "note.txt", NULL};
    s_assembled = codes;
    s_coded = "orior_measuring_stick_read";
    s_code = 4LL;
    TEST_ASSERT_EQUAL_INT(4, stick((const char *const[]){"engine"}, 1u));
    TEST_ASSERT_FALSE(is_file(path_in(engine, "k.sass")));
    TEST_ASSERT_FALSE(is_file(path_in(engine, "k.registers")));
    TEST_ASSERT_TRUE(is_file(path_in(engine, "keep.txt")));
    TEST_ASSERT_TRUE(is_file(path_in(engine, "plain")));
    // the codes in order, a line each
    static char expected[2 * QUERY_PATH_MAX_LEN];
    VerbaLinea line = {expected, sizeof(expected), 0ULL};
    mmgr_line_put(&line, path_in(engine, "measuring_stick_1.bin"));
    mmgr_line_ch(&line, '\n');
    mmgr_line_put(&line, path_in(engine, "measuring_stick_2.bin"));
    mmgr_line_ch(&line, '\n');
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(expected, s_list);
    TEST_ASSERT_EQUAL_STRING(" start leave assembler.log orior_cubin_listing file file orior_measuring_stick_read end",
                             s_calls);
}

void test_the_engine_s_stick_with_no_tool_or_folder_or_run_ends_at_once(void)
{
    s_tool_missing = "orior_measuring_stick_engine";
    TEST_ASSERT_EQUAL_INT(-1, stick((const char *const[]){"engine"}, 1u));
    s_tool_missing = "orior_measuring_stick_read";
    TEST_ASSERT_EQUAL_INT(-1, stick((const char *const[]){"engine"}, 1u));
    s_tool_missing = NULL;
    // a tree whose build folder is a file, and then a run that does not start
    written(path_in(s_root, "build"), "x");
    TEST_ASSERT_EQUAL_INT(-1, stick((const char *const[]){"engine"}, 1u));
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = path_in(s_root, "build")));
    s_starts = 0;
    TEST_ASSERT_EQUAL_INT(-1, stick((const char *const[]){"engine"}, 1u));
    TEST_ASSERT_EQUAL_STRING(" start", s_calls);
}

void test_the_engine_s_refusal_ends_the_loop_with_its_leaves(void)
{
    s_coded = "assembler.log";
    s_code = 2LL;
    TEST_ASSERT_EQUAL_INT(1, stick((const char *const[]){"engine"}, 1u));
    TEST_ASSERT_TRUE(called_any("  the engine did not write the stick"));
    s_ends = 0;
    TEST_ASSERT_EQUAL_INT(-1, stick((const char *const[]){"engine"}, 1u));
}

void test_the_engine_s_stick_whose_reads_or_assembler_fail_ends_the_run(void)
{
    s_reads = 0;
    TEST_ASSERT_EQUAL_INT(-1, stick((const char *const[]){"engine"}, 1u));
    TEST_ASSERT_EQUAL_STRING(" start leave end", s_calls);
    s_reads = 1;
    s_fails = "assembler.log";
    TEST_ASSERT_EQUAL_INT(-1, stick((const char *const[]){"engine"}, 1u));
    s_fails = NULL;
    s_ends = 0;
    TEST_ASSERT_EQUAL_INT(-1, stick((const char *const[]){"engine"}, 1u));
}

void test_the_engine_s_codes_whose_listing_fails_end_the_run(void)
{
    static const char *const codes[2] = {"measuring_stick_1.bin", NULL};
    s_assembled = codes;
    s_tool_missing = "orior_cubin_listing";
    TEST_ASSERT_EQUAL_INT(-1, stick((const char *const[]){"engine"}, 1u));
    s_tool_missing = NULL;
    s_missing = QUERY_ROLE_NVDISASM;
    TEST_ASSERT_EQUAL_INT(-1, stick((const char *const[]){"engine"}, 1u));
    s_missing = QUERY_ROLE_COUNT;
    s_list_taken = 0;
    TEST_ASSERT_EQUAL_INT(-1, stick((const char *const[]){"engine"}, 1u));
    s_list_taken = 1;
    s_fails = "orior_cubin_listing";
    TEST_ASSERT_EQUAL_INT(-1, stick((const char *const[]){"engine"}, 1u));
    s_fails = NULL;
    s_coded = "orior_cubin_listing";
    s_code = 1LL;
    TEST_ASSERT_EQUAL_INT(-1, stick((const char *const[]){"engine"}, 1u));
    TEST_ASSERT_EQUAL_STRING(cli_message("stick.vendor-did-not-read"), why_read());
    s_coded = NULL;
    s_blob_held = 0;
    TEST_ASSERT_EQUAL_INT(-1, stick((const char *const[]){"engine"}, 1u));
}

void test_the_engine_s_codes_with_no_cell_for_their_list_end_the_run(void)
{
    static const char *const codes[2] = {"measuring_stick_1.bin", NULL};
    s_assembled = codes;
    // the list of one code and its newline, with its 0
    const char *const out = path_in(s_paths.out, "engine");
    s_refused_size = CLI_UNITY_LENGTH(path_in(out, "measuring_stick_1.bin")) + 2u;
    TEST_ASSERT_EQUAL_INT(-1, stick((const char *const[]){"engine"}, 1u));
    TEST_ASSERT_EQUAL_STRING(cli_message("stick.codes-vendor-reads-could"), why_read());
}

void test_the_engine_s_codes_with_no_room_to_list_them_read_none(void)
{
    static const char *const codes[2] = {"measuring_stick_1.bin", NULL};
    s_assembled = codes;
    s_codes_refused = 1;
    TEST_ASSERT_EQUAL_INT(0, stick((const char *const[]){"engine"}, 1u));
    TEST_ASSERT_FALSE(called_any(" orior_cubin_listing "));
}

// ---- the read ----

void test_a_read_passes_its_words_to_the_reader(void)
{
    s_coded = "orior_measuring_stick_read";
    s_code = 5LL;
    TEST_ASSERT_EQUAL_INT(5, stick((const char *const[]){"read", "a", "b"}, 3u));
    TEST_ASSERT_EQUAL_STRING(" start orior_measuring_stick_read end", s_calls);
}

void test_a_read_with_no_reader_or_run_or_end_answers_minus_one(void)
{
    s_tool_missing = "orior_measuring_stick_read";
    TEST_ASSERT_EQUAL_INT(-1, stick((const char *const[]){"read"}, 1u));
    s_tool_missing = NULL;
    s_starts = 0;
    TEST_ASSERT_EQUAL_INT(-1, stick((const char *const[]){"read"}, 1u));
    s_starts = 1;
    s_fails = "orior_measuring_stick_read";
    TEST_ASSERT_EQUAL_INT(-1, stick((const char *const[]){"read"}, 1u));
    s_fails = NULL;
    s_ends = 0;
    TEST_ASSERT_EQUAL_INT(-1, stick((const char *const[]){"read"}, 1u));
}

// ---- the cases of the first suite test_query_learn ----

static const char *const s_engine[2] = {"engine", "more"};

static QueryWords s_words;

static QueryStickPaths query_learn_s_paths;

static char s_error[512];

static char query_learn_s_root[QUERY_PATH_MAX_LEN];

static char s_cu[QUERY_PATH_MAX_LEN];

static char s_fresh[QUERY_PATH_MAX_LEN];

static char s_cubin[QUERY_PATH_MAX_LEN];

// the tree's root in query_learn_s_root with forward slashes, the test ignored where the search finds no tree
static void tree_required(void)
{
    char found[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_tree_internal.tree_find, CliTreeCtx, .tree = found))
    {
        TEST_IGNORE_MESSAGE("no tree is found");
    }
    memor.cpy(&(MemoriaCfg){.dst = query_learn_s_root, .src = found, .bytes = CLI_UNITY_LENGTH(found) + 1ULL});
    for (char *at = query_learn_s_root; at[0] != '\0'; at += 1)
    {
        at[0] = (at[0] == '\\') ? '/' : at[0];
    }
}

// the stick's paths in query_learn_s_paths
static void stick_paths_read(void)
{
    tree_required();
    QueryContext context;
    memor.set(&(MemoriaCfg){.dst = &context, .val = 0, .bytes = sizeof(context)});
    context.root = query_learn_s_root;
    EMBED_CALL(query_loops_context.stick_paths, QueryLoopsContextCfg, .context_read = &context,
               .paths = &query_learn_s_paths);
}

// the stick's text and its new text the same, and a compiled container present
static void stick_files_written(void)
{
    char out[QUERY_PATH_MAX_LEN];
    tree_required();
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = query_learn_s_root,
               .relative = "build/query_test/stick_text", .joined = out);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = out);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = out));
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = out, .relative = "measuring_stick.cu", .joined = s_cu);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = out, .relative = "measuring_stick.cu.new",
               .joined = s_fresh);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = out, .relative = "measuring_stick_nvcc.cubin",
               .joined = s_cubin);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = s_cu,
                                .bytes = "a", .size = 1ULL));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = s_fresh,
                                .bytes = "a", .size = 1ULL));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = s_cubin,
                                .bytes = "", .size = 0ULL));
}

// the stick words' answer for `count` words
static int stick_words(const char *const *words, unsigned int count)
{
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    return EMBED_CALL(query_loops_err_msg_words.stick_words, QueryLoopsErrMsgWordsCfg, .words = words, .count = count,
                      .err_msg = &err_msg);
}

static void query_learn_set_up(void)
{
    s_tree_own = 1;
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = sizeof(s_words)});
}

static void query_learn_tear_down(void)
{
}

void test_the_sticks_text_is_found_by_its_name(void)
{
    stick_paths_read();
    const unsigned long long length = CLI_UNITY_LENGTH(query_learn_s_paths.cu);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(18ULL, length);
    TEST_ASSERT_EQUAL_STRING("measuring_stick.cu", query_learn_s_paths.cu + length - 18u);
}

void test_the_sticks_path_is_not_a_cygwin_path_and_uses_forward_slashes(void)
{
    stick_paths_read();
    CLI_TEST_ASSERT_NOT_CONTAINS("\\\\?\\", query_learn_s_paths.cu);
    TEST_ASSERT_FALSE(
        cellul.starts(&(CatenaFinitaCfg){.src = query_learn_s_paths.cu, .other = "/c/", .cap = CLI_POOL_BYTES}));
    TEST_ASSERT_NULL(
        cellul.chr(&(CatenaFinitaCfg){.src = query_learn_s_paths.cu, .cap = CLI_POOL_BYTES, .byte = '\\'}));
}

void test_windows_the_sticks_path_has_its_drive(void)
{
#if defined(_WIN32)
    stick_paths_read();
    TEST_ASSERT_EQUAL_CHAR(':', query_learn_s_paths.cu[1]);
#else
    TEST_IGNORE_MESSAGE("a Windows drive");
#endif
}

void test_posix_the_sticks_path_starts_at_the_root(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("a POSIX path");
#else
    stick_paths_read();
    TEST_ASSERT_EQUAL_CHAR('/', query_learn_s_paths.cu[0]);
#endif
}

void test_the_same_text_is_not_compiled_again(void)
{
    stick_files_written();
    TEST_ASSERT_FALSE(
        EMBED_CALL(query_loops_cu.stick_change, QueryLoopsCuCfg, .cu = s_cu, .fresh = s_fresh, .cubin = s_cubin));
}

void test_a_changed_text_is_compiled_again(void)
{
    stick_files_written();
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = s_fresh,
                                .bytes = "b", .size = 1ULL));
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_loops_cu.stick_change, QueryLoopsCuCfg, .cu = s_cu, .fresh = s_fresh, .cubin = s_cubin));
}

void test_a_missing_container_is_compiled(void)
{
    stick_files_written();
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = s_cubin);
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_loops_cu.stick_change, QueryLoopsCuCfg, .cu = s_cu, .fresh = s_fresh, .cubin = s_cubin));
}

void test_the_stick_with_no_words_reads_the_vendors_read_state(void)
{
    TEST_ASSERT_EQUAL_INT(QUERY_STICK_VENDOR, stick_words(NULL, 0u));
}

void test_the_stick_reads_vendor(void)
{
    static const char *const s_vendor[1] = {"vendor"};
    TEST_ASSERT_EQUAL_INT(QUERY_STICK_VENDOR, stick_words(s_vendor, 1u));
}

void test_the_stick_reads_engine(void)
{
    TEST_ASSERT_EQUAL_INT(QUERY_STICK_ENGINE, stick_words(s_engine, 1u));
}

void test_the_stick_reads_read_with_its_words(void)
{
    static const char *const s_read[3] = {"read", "a.sass", "b.tsv"};
    TEST_ASSERT_EQUAL_INT(QUERY_STICK_READ, stick_words(s_read, 3u));
}

void test_the_stick_refuses_engine_with_more_words(void)
{
    TEST_ASSERT_LESS_THAN_INT(0, stick_words(s_engine, 2u));
}

void test_the_stick_refuses_an_unknown_word(void)
{
    static const char *const s_ruler[1] = {"ruler"};
    TEST_ASSERT_LESS_THAN_INT(0, stick_words(s_ruler, 1u));
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_stick[] = {
    "test_a_listing_that_the_run_does_not_hold_or_file_ends_the_read",
    "test_a_new_text_that_cannot_take_the_old_one_s_place_says_so",
    "test_a_read_passes_its_words_to_the_reader",
    "test_a_read_with_no_reader_or_run_or_end_answers_minus_one",
    "test_a_stick_changes_where_its_text_or_its_container_differs",
    "test_an_unchanged_stick_keeps_nvcc_s_container",
    "test_each_program_of_the_vendor_that_fails_or_ends_with_a_code_ends_the_read",
    "test_each_program_of_the_vendor_that_the_system_lacks_ends_the_read",
    "test_the_engine_s_codes_whose_listing_fails_end_the_run",
    "test_the_engine_s_codes_with_no_cell_for_their_list_end_the_run",
    "test_the_engine_s_codes_with_no_room_to_list_them_read_none",
    "test_the_engine_s_refusal_ends_the_loop_with_its_leaves",
    "test_the_engine_s_stick_clears_its_folder_writes_its_codes_and_reads_them",
    "test_the_engine_s_stick_whose_reads_or_assembler_fail_ends_the_run",
    "test_the_engine_s_stick_with_no_tool_or_folder_or_run_ends_at_once",
    "test_the_paths_lie_in_the_stick_s_folder_of_the_tree",
    "test_the_vendor_s_stick_compiles_lists_and_reads_its_record",
    "test_the_vendor_s_stick_whose_folder_cannot_be_made_says_so",
    "test_the_vendor_s_stick_with_no_tool_or_run_ends_at_once",
    "test_the_words_name_the_vendor_the_engine_or_a_read",
    NULL};
static const char *const s_fixture_query_learn[] = {
    "test_the_sticks_text_is_found_by_its_name",
    "test_the_sticks_path_is_not_a_cygwin_path_and_uses_forward_slashes",
    "test_windows_the_sticks_path_has_its_drive",
    "test_posix_the_sticks_path_starts_at_the_root",
    "test_the_same_text_is_not_compiled_again",
    "test_a_changed_text_is_compiled_again",
    "test_a_missing_container_is_compiled",
    "test_the_stick_with_no_words_reads_the_vendors_read_state",
    "test_the_stick_reads_vendor",
    "test_the_stick_reads_engine",
    "test_the_stick_reads_read_with_its_words",
    "test_the_stick_refuses_engine_with_more_words",
    "test_the_stick_refuses_an_unknown_word",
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
    if (fixture_holds(s_fixture_stick))
    {
        stick_set_up();
    }
    if (fixture_holds(s_fixture_query_learn))
    {
        query_learn_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_stick))
    {
        stick_tear_down();
    }
    if (fixture_holds(s_fixture_query_learn))
    {
        query_learn_tear_down();
    }
}
