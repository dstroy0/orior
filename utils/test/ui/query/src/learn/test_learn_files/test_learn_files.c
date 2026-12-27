// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_learn_files.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/compute/learn/learn_files.c
//
// Its cases come from the first suite test_query_learn.
//
// test_query_learn.c: the learn's passes and the stick. The learn passes files with forward slashes. It reads the
// carrier's words and the steps' words. The part's files are beside the bridge. The paths that the learn gives to the
// vendor are native on Windows and on Linux. The learn compiles the stick again only where its text changed
#include "includes/base/system_calls/query_internal.h"
#include "includes/compute/learn/learn_internal.h"
#include "includes/file_defs/qry/writer/qry_member.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- stand-ins ----
//
// Stand-ins take the programs, the vendor's compiler's runs, the run's writer, the printer and the pool. Each stand-in
// is a step by a name, and the step named in s_refused fails. The tree of the case and its files stay the tree's own

// the steps taken, each a word after a space
static char s_calls[2048];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// The step that fails, EMBED_NULL for none. Then the run that ends with a code and that code, and whether the compiler
// writes the cubin. Last, whether the pool refuses its next persistent cell
static const char *s_refused;
static const char *s_coded;
static long long s_code;
static int s_cubin_written;
static int s_cell_refused;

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
    const char *const name = (args->role == QUERY_ROLE_NVCC)        ? "nvcc"
                             : (args->role == QUERY_ROLE_CUOBJDUMP) ? "cuobjdump"
                             : (args->role == QUERY_ROLE_NVDISASM)  ? "nvdisasm"
                                                                    : "other";
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path, .src = name, .cap = args->capacity});
    return !refused(name, args->err_msg);
}

static const QueryPrograms s_programs = {.program = program_given};

// a run of the vendor's compiler by its name, which is its step. nvcc writes the cubin where the case asks
static int ran(const QueryLoopsContextErrMsgNameRunCfg *args)
{
    const int fails = refused(args->name, args->err_msg);
    *args->code =
        ((s_coded != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_coded, .cap = 64u}))
            ? s_code
            : 0LL;
    if (!fails && s_cubin_written && cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "nvcc.txt", .cap = 64u}))
    {
        char folder[QUERY_PATH_MAX_LEN];
        TEST_ASSERT_TRUE(
            EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = args->words[5], .out = folder));
        TEST_ASSERT_TRUE(
            EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
        TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx,
                                    .path = args->words[5], .bytes = "cubin", .size = 5ULL));
    }
    return !fails;
}

static int append_given(const QueryNameBytesCtx *args)
{
    called("append");
    called(args->name);
    return !refused("appended", args->err_msg);
}

static void print_given(const QueryTextCtx *args)
{
    called("|");
    called(args->text);
}

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses its next persistent cell where s_cell_refused
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;

static void *persistent_refused(embed_word size, const CellOwner *owner)
{
    if (s_cell_refused)
    {
        s_cell_refused = 0;
        return EMBED_NULL;
    }
    return pool_guard()->persistent_buf_alloc(size, owner);
}

static const QueryLoopsContextErrMsgNameRunNs s_test_runs = {.context_teed = ran, .context_dispatch = ran};
static const QueryNameBytesNs s_test_append = {.writer_append = append_given};
static const QueryTextNsTable s_test_print = {.print = print_given};

// the source compiled here, with the test's steps and guard
#define g_platform_guard s_test_guard
#define query_loops_context_err_msg_name_run s_test_runs
#define query_name_bytes_internal s_test_append
#define query_text_internal s_test_print
#include "includes/compute/learn/learn_files.c"
#undef g_platform_guard
#undef query_loops_context_err_msg_name_run
#undef query_name_bytes_internal
#undef query_text_internal

// the words texts' cell, refused the first time: the words stay as they are. It runs first, before any words' text
void test_a_words_text_with_no_cell_adds_nothing(void)
{
    QueryWords words;
    memor.set(&(MemoriaCfg){.dst = &words, .val = 0, .bytes = EMBED_SIZEOF(words)});
    s_guard = *pool_guard();
    s_guard.persistent_buf_alloc = persistent_refused;
    s_cell_refused = 1;
    EMBED_CALL(query_loops_words_words_text.words_text, QueryLoopsWordsWordsTextCfg, .words_words_pointer = &words,
               .text = "a");
    TEST_ASSERT_EQUAL_UINT(0u, words.count);
    EMBED_CALL(query_loops_words_words_text.words_text, QueryLoopsWordsWordsTextCfg, .words_words_pointer = &words,
               .text = "a");
    TEST_ASSERT_EQUAL_UINT(1u, words.count);
    TEST_ASSERT_EQUAL_STRING("a", words.word_text[0]);
    // the cell taken once serves every text after
    EMBED_CALL(query_loops_words_words_text.words_text, QueryLoopsWordsWordsTextCfg, .words_words_pointer = &words,
               .text = "b");
    TEST_ASSERT_EQUAL_UINT(2u, words.count);
    TEST_ASSERT_EQUAL_STRING("b", words.word_text[1]);
}

// The longest word is a switch of two letters before a path at its bound. The next word leaves it whole
void test_the_longest_words_text_stays_whole_under_the_next_one(void)
{
    QueryWords words;
    memor.set(&(MemoriaCfg){.dst = &words, .val = 0, .bytes = EMBED_SIZEOF(words)});
    char longest[QUERY_WORD_TEXT_MAX];
    memor.set(&(MemoriaCfg){.dst = longest, .val = 'p', .bytes = EMBED_SIZEOF(longest)});
    longest[EMBED_SIZEOF(longest) - 1u] = '\0';
    EMBED_CALL(query_loops_words_words_text.words_text, QueryLoopsWordsWordsTextCfg, .words_words_pointer = &words,
               .text = longest);
    EMBED_CALL(query_loops_words_words_text.words_text, QueryLoopsWordsWordsTextCfg, .words_words_pointer = &words,
               .text = "b");
    TEST_ASSERT_EQUAL_UINT(2u, words.count);
    TEST_ASSERT_EQUAL_STRING(longest, words.word_text[0]);
    TEST_ASSERT_EQUAL_STRING("b", words.word_text[1]);
}

static QueryFiles s_files;

static QueryWords s_words;

static char s_joined[1024];

// the words joined by spaces into s_joined
static const char *words_joined(void)
{
    VerbaLinea line = {s_joined, EMBED_SIZEOF(s_joined), 0ULL};
    for (unsigned int at = 0u; at < s_words.count; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? " " : "");
        mmgr_line_put(&line, s_words.word_text[at]);
    }
    (void)mmgr_line_finish(&line);
    return s_joined;
}

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = EMBED_SIZEOF(s_words)});
    s_guard = *pool_guard();
    s_guard.persistent_buf_alloc = persistent_refused;
    s_cell_refused = 0;
}

void tearDown(void)
{
}

void test_the_files_are_transferred_with_forward_slashes(void)
{
    EMBED_CALL(query_loops_root.files_get, QueryLoopsRootCfg, .root = "D:/top/tree", .part = "sm_86",
               .files = &s_files);
    const unsigned long long length = CLI_UNITY_LENGTH(s_files.costs);
    TEST_ASSERT_NULL(cellul.chr(&(CatenaFinitaCfg){.src = s_files.costs, .cap = POOL_BYTES, .byte = '\\'}));
    TEST_ASSERT_NULL(cellul.chr(&(CatenaFinitaCfg){.src = s_files.layout, .cap = POOL_BYTES, .byte = '\\'}));
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(16ULL, length);
    TEST_ASSERT_EQUAL_STRING("/table/sm_86.ksc", s_files.costs + length - 16u);
}

void test_the_parts_files_are_adjacent_the_bridge(void)
{
    EMBED_CALL(query_loops_root.files_get, QueryLoopsRootCfg, .root = "T", .part = "sm_86", .files = &s_files);
    TEST_ASSERT_EQUAL_STRING("T/" QUERY_TABLE "/sm_86.khw", s_files.machine);
    TEST_ASSERT_EQUAL_STRING("T/" QUERY_TABLE "/sm_86.kqr", s_files.record);
    TEST_ASSERT_EQUAL_STRING("T/" QUERY_TABLE "/sm_86.faulted.txt", s_files.faulted);
    TEST_ASSERT_EQUAL_STRING("T/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_nvidia.tsv", s_files.fields);
}

void test_the_transports_words_with_the_lessons(void)
{
    EMBED_CALL(query_loops_words_words_transport.transport_words, QueryLoopsWordsWordsTransportCfg,
               .words_words_pointer = &s_words, .transport = "C", .cross = "X", .nvdisasm = "N", .machine = "M",
               .layout = "L", .faulted = "F", .lessons = 1);
    TEST_ASSERT_EQUAL_STRING(
        "C --faulted F --gated gated.txt --lessons overseer.txt M L --pop C --dry --diff-output-against-vendor "
        "--faulted F --lessons overseer.txt M L --cross X N SM86 airlock.md gated.txt",
        words_joined());
}

void test_the_transports_words_without_the_lessons(void)
{
    EMBED_CALL(query_loops_words_words_transport.transport_words, QueryLoopsWordsWordsTransportCfg,
               .words_words_pointer = &s_words, .transport = "C", .cross = "X", .nvdisasm = "N", .machine = "M",
               .layout = "L", .faulted = "F", .lessons = 0);
    TEST_ASSERT_EQUAL_STRING("C --faulted F --gated gated.txt M L --pop C --dry --diff-output-against-vendor "
                             "--faulted F M L --cross X N SM86 airlock.md gated.txt",
                             words_joined());
}

void test_words_past_the_room_are_dropped_and_the_list_stays_ended(void)
{
    for (unsigned int at = 0u; at < (QUERY_WORDS_MAX + 2u); at += 1u)
    {
        EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_words,
                   .word_text = "w");
    }
    TEST_ASSERT_EQUAL_UINT(QUERY_WORDS_MAX, s_words.count);
    TEST_ASSERT_NULL(s_words.word_text[QUERY_WORDS_MAX]);
}

// the case's tree, its context and run, and why a call failed
static char s_tree[QUERY_PATH_MAX_LEN];
static QueryContext s_context;
static QueryRun s_run;
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

static void files_set_up(void)
{
    s_calls[0] = '\0';
    s_refused = EMBED_NULL;
    s_coded = EMBED_NULL;
    s_code = 0LL;
    s_cubin_written = 1;
    s_cell_refused = 0;
    cli_unity_folder("learn_files", s_tree);
    memor.set(&(MemoriaCfg){.dst = &s_context, .val = 0, .bytes = EMBED_SIZEOF(s_context)});
    s_context.root = s_tree;
    s_context.programs = &s_programs;
    memor.set(&(MemoriaCfg){.dst = &s_run, .val = 0, .bytes = EMBED_SIZEOF(s_run)});
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

// the base at `base` compiled: whether the call went on
static int base_compiled(const char *base)
{
    s_err.at = 0ULL;
    return EMBED_CALL(query_loops_context_err_msg.base_compile, QueryLoopsContextErrMsgCfg, .context = &s_context,
                      .err_msg = &s_err, .run = &s_run, .base = base);
}

// a base source written into the case's tree: its path
static const char *base_written(void)
{
    static char s_base[QUERY_PATH_MAX_LEN];
    VerbaLinea line = {s_base, EMBED_SIZEOF(s_base), 0ULL};
    mmgr_line_put(&line, s_tree);
    mmgr_line_put(&line, "/a.cu");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = s_base,
                                .bytes = "kernel", .size = 6ULL));
    return s_base;
}

void test_no_base_compiles_nothing(void)
{
    files_set_up();
    TEST_ASSERT_TRUE(base_compiled("/no/such/a.cu"));
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_the_base_is_compiled_its_cubin_passed_and_listed(void)
{
    files_set_up();
    TEST_ASSERT_TRUE(base_compiled(base_written()));
    TEST_ASSERT_EQUAL_STRING(" nvcc cuobjdump nvcc.txt append base_nvcc.cubin appended base_nvcc.sass | "
                             "  the vendor's compiler read a.cu; its listing is the blob base_nvcc.sass",
                             s_calls);
    // the cubin goes when the call ends
    char cubin[QUERY_PATH_MAX_LEN];
    VerbaLinea line = {cubin, EMBED_SIZEOF(cubin), 0ULL};
    mmgr_line_put(&line, s_tree);
    mmgr_line_put(&line, "/" QUERY_LEARN_WORK "/base_nvcc.cubin");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_FALSE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = cubin));
}

void test_a_base_the_compiler_does_not_read_is_said_so(void)
{
    files_set_up();
    s_coded = "nvcc.txt";
    s_code = 1LL;
    TEST_ASSERT_TRUE(base_compiled(base_written()));
    TEST_ASSERT_EQUAL_STRING(" nvcc cuobjdump nvcc.txt |   the vendor's compiler did not read a.cu", s_calls);
    files_set_up();
    s_coded = "base_nvcc.sass";
    s_code = 1LL;
    s_cubin_written = 0;
    TEST_ASSERT_TRUE(base_compiled(base_written()));
    TEST_ASSERT_EQUAL_STRING(" nvcc cuobjdump nvcc.txt base_nvcc.sass |   the vendor's compiler did not read a.cu",
                             s_calls);
}

void test_a_base_with_no_folder_is_named_whole(void)
{
    files_set_up();
    // a base named with no folder, in the folder the suite runs in
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx,
                                .path = "learn_files_base.cu", .bytes = "kernel", .size = 6ULL));
    s_coded = "nvcc.txt";
    s_code = 1LL;
    const int compiled = base_compiled("learn_files_base.cu");
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = "learn_files_base.cu");
    TEST_ASSERT_TRUE(compiled);
    CLI_TEST_ASSERT_CONTAINS("did not read learn_files_base.cu", s_calls);
}

void test_the_base_stops_where_a_program_a_run_or_the_pass_fails(void)
{
    static const char *const s_steps[5] = {"nvcc", "cuobjdump", "nvcc.txt", "appended", "base_nvcc.sass"};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        files_set_up();
        s_refused = s_steps[at];
        TEST_ASSERT_FALSE(base_compiled(base_written()));
        TEST_ASSERT_EQUAL_STRING(s_steps[at], why_read() + 3);
    }
}

void test_nvdisasm_is_found_beside_nvcc_or_said_missing(void)
{
    files_set_up();
    char path[QUERY_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(query_loops_err_msg.nvdisasm, QueryLoopsErrMsgCfg, .err_msg = &s_err,
                                .context_read = &s_context, .path = path));
    TEST_ASSERT_EQUAL_STRING("nvdisasm", path);
    s_refused = "nvdisasm";
    TEST_ASSERT_FALSE(EMBED_CALL(query_loops_err_msg.nvdisasm, QueryLoopsErrMsgCfg, .err_msg = &s_err,
                                 .context_read = &s_context, .path = path));
    TEST_ASSERT_EQUAL_STRING("no nvdisasm beside nvcc: the airlock has no reader, and nothing goes to the part",
                             why_read());
}
