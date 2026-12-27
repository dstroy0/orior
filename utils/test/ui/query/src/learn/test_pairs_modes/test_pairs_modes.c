// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_pairs_modes.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/compute/learn/pairs_modes.c
//
// Stand-ins take the run, its tools, its programs and their runs, and the run's writer. They also take the listings,
// the bridge's files, the carrier's words, the identity and the host's answers. Each stand-in is a step by a name, and
// the step named in s_refused fails. The tree of the case, its folders, its paths and its words stay the tree's own
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/system_calls/query_internal.h"
#include "includes/base/system_calls/query_loops.h"
#include "includes/compute/learn/pairs_internal.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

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

// The step that fails, EMBED_NULL for none. Then the step that ends with a code and that code
static const char *s_refused;
static const char *s_coded;
static long long s_code;
// the words of the last run of a program and of the identity, joined by spaces
static char s_ran[4096];
static char s_identity_words[4096];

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

// the code that the step `step` ends with
static long long code_of(const char *step)
{
    return ((s_coded != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = step, .other = s_coded, .cap = 64u}))
               ? s_code
               : 0LL;
}

// `count` words into `out` with a space between each. Where `count` is 0, the words up to an EMBED_NULL
static void joined(const char *const *words, unsigned int count, char *out, unsigned long long capacity)
{
    VerbaLinea line = {out, capacity, 0ULL};
    for (unsigned int at = 0u; (count != 0u) ? (at < count) : (words[at] != EMBED_NULL); at += 1u)
    {
        mmgr_line_put(&line, (at == 0u) ? "" : " ");
        mmgr_line_put(&line, words[at]);
    }
    (void)mmgr_line_finish(&line);
}

static int start_given(const QueryLoopsContextRunCfg *args)
{
    return !refused("start", args->err_msg);
}

static int end_given(const QueryLoopsContextRunCfg *args)
{
    return !refused("end", args->err_msg);
}

// the step of a tool is "tool:" and its name
static int tool_given(const QueryLoopsErrMsgContextCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->binary, .src = args->name, .cap = QUERY_PATH_MAX_LEN});
    char step[64];
    VerbaLinea line = {step, EMBED_SIZEOF(step), 0ULL};
    mmgr_line_put(&line, "tool:");
    mmgr_line_put(&line, args->name);
    (void)mmgr_line_finish(&line);
    return !refused(step, args->err_msg);
}

// the program of each role by its name; its step is "role:" and that name
static int program_given(const QueryEachRolePathCapacityErrMsgCfg *args)
{
    const char *const name = (args->role == QUERY_ROLE_PYTHON)      ? "python"
                             : (args->role == QUERY_ROLE_NVCC)      ? "nvcc"
                             : (args->role == QUERY_ROLE_CUOBJDUMP) ? "cuobjdump"
                                                                    : EMBED_NULL;
    // no other program is there, and a call for one is no step: nvcc's host compiler on Windows calls for cl
    if (name == EMBED_NULL)
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path, .src = name, .cap = args->capacity});
    char step[32];
    VerbaLinea line = {step, EMBED_SIZEOF(step), 0ULL};
    mmgr_line_put(&line, "role:");
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    return !refused(step, args->err_msg);
}

static const QueryPrograms s_programs = {.program = program_given};

// a run of a program by its name, which is its step
static int ran(const QueryLoopsContextErrMsgNameRunCfg *args)
{
    joined(args->words, 0u, s_ran, EMBED_SIZEOF(s_ran));
    *args->code = code_of(args->name);
    return !refused(args->name, args->err_msg);
}

static int configs_given(const QueryPairsPartContextCtx *args)
{
    return !refused("configs", args->err_msg);
}

// the listing that cuobjdump wrote, read back; its step is "kept"
static int latest_given(const QueryCountNameCtx *args)
{
    static const char s_listing[] = "listing\n";
    *args->bytes_u8s = (const unsigned char *)s_listing;
    *args->size_pointer = EMBED_SIZEOF(s_listing) - 1u;
    return !refused("kept", EMBED_NULL);
}

static int listings_given(const QueryLoopsContextFolderCfg *args)
{
    called(args->architecture);
    return !refused("listings", args->err_msg);
}

static int tools_given(const QueryPairsPartContextDryCtx *args)
{
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = args->words,
               .word_text = args->dry ? "DRY" : "CARRIER");
    return !refused("tools", args->err_msg);
}

// a run of the identity: its step is its first word
static int identity_given(const QueryPairsContextErrMsgRunCtx *args)
{
    joined(args->words_characters, args->count, s_identity_words, EMBED_SIZEOF(s_identity_words));
    *args->code = code_of(args->words_characters[0]);
    return !refused(args->words_characters[0], args->err_msg);
}

static int host_given(const QueryPairsContextCtx *args)
{
    return !refused("host", args->err_msg);
}

static const QueryLoopsContextRunNs s_test_run = {.context_start = start_given, .context_end = end_given};
static const QueryLoopsErrMsgContextNs s_test_tools = {.context_tool = tool_given};
static const QueryLoopsContextErrMsgNameRunNs s_test_runs = {.context_teed = ran, .context_dispatch = ran};
static const QueryPairsPartContextNs s_test_configs = {.configs = configs_given};
static const QueryCountNameNs s_test_latest = {.writer_latest = latest_given};
static const QueryLoopsContextFolderNs s_test_listings = {.listings_read = listings_given};
static const QueryPairsPartContextDryNs s_test_tools_words = {.tools_words = tools_given};
static const QueryPairsContextErrMsgRunNs s_test_identity = {.identity_run = identity_given};
static const QueryPairsContextNs s_test_host = {.host_answer = host_given};

// the source compiled here, with the test's steps. The identity's own run keeps the tree's table, and its case calls
// that run through the table
#define query_loops_context_run s_test_run
#define query_loops_err_msg_context s_test_tools
#define query_loops_context_err_msg_name_run s_test_runs
#define query_pairs_part_context_internal s_test_configs
#define query_count_name_internal s_test_latest
#define query_loops_context_folder s_test_listings
#define query_pairs_part_context_dry_internal s_test_tools_words
#define query_pairs_context_err_msg_run_internal s_test_identity
#define query_pairs_context_internal s_test_host
#include "includes/compute/learn/pairs_modes.c"
#undef query_loops_context_run
#undef query_loops_err_msg_context
#undef query_loops_context_err_msg_name_run
#undef query_pairs_part_context_internal
#undef query_count_name_internal
#undef query_loops_context_folder
#undef query_pairs_part_context_dry_internal
#undef query_pairs_context_err_msg_run_internal
#undef query_pairs_context_internal

// the tree of the case, its context, the mode, and why a call failed
static char s_root[QUERY_PATH_MAX_LEN];
static QueryContext s_context;
static QueryPairsMode s_mode;
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

static void modes_set_up(void)
{
    s_calls[0] = '\0';
    s_refused = EMBED_NULL;
    s_coded = EMBED_NULL;
    s_code = 0LL;
    s_ran[0] = '\0';
    s_identity_words[0] = '\0';
    cli_unity_folder("pairs_modes", s_root);
    memor.set(&(MemoriaCfg){.dst = &s_context, .val = 0, .bytes = EMBED_SIZEOF(s_context)});
    s_context.root = s_root;
    s_context.programs = &s_programs;
    memor.set(&(MemoriaCfg){.dst = &s_mode, .val = 0, .bytes = EMBED_SIZEOF(s_mode)});
    s_mode.mode = "text_identity";
    s_mode.part = "sm_86";
    s_mode.to = "sass";
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

void setUp(void)
{
    cli_unity_begun();
    modes_set_up();
}

void tearDown(void)
{
}

// `relative` under the case's tree into `path`
static const char *in_tree(const char *relative, char *path)
{
    VerbaLinea line = {path, QUERY_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, s_root);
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

// the text identity run: the code it answers
static int text_identity(void)
{
    s_err.at = 0ULL;
    return EMBED_CALL(query_text_identity, QueryPairsContextErrMsgCtx, .context = &s_context, .err_msg = &s_err,
                      .folder = "build/engine/qry", .identity = "identity", .mode = &s_mode);
}

void test_a_folder_and_a_name_join_with_a_slash(void)
{
    char path[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_pairs_folder_internal.in, QueryPairsFolderCtx, .folder = "a/b", .name_read = "c.txt",
               .path = path);
    TEST_ASSERT_EQUAL_STRING("a/b/c.txt", path);
}

void test_a_parts_file_is_beside_the_bridge(void)
{
    char path[QUERY_PATH_MAX_LEN];
    char expected[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_pairs_part_path_internal.part_file, QueryPairsPartPathCtx, .context_read = &s_context,
               .part = "sm_86", .extension = ".ksc", .path = path);
    TEST_ASSERT_EQUAL_STRING(in_tree(QUERY_TABLE "/sm_86.ksc", expected), path);
}

// the identity run with `count` words of `words`: whether it ran
static int identity_ran(const char *const *words, unsigned int count, long long *code)
{
    static QueryRun s_run;
    s_err.at = 0ULL;
    return EMBED_CALL(query_pairs_context_err_msg_run_internal.identity_run, QueryPairsContextErrMsgRunCtx,
                      .context = &s_context, .err_msg = &s_err, .run = &s_run, .identity = "identity",
                      .words_characters = words, .count = count, .code = code);
}

void test_the_identity_runs_teed_with_its_words_after_its_program(void)
{
    static const char *const s_words[2] = {"slice", "a.sass"};
    long long code = -1LL;
    s_coded = "orior_klq_identity";
    s_code = 3LL;
    TEST_ASSERT_TRUE(identity_ran(s_words, 2u, &code));
    TEST_ASSERT_EQUAL_INT64(3LL, code);
    TEST_ASSERT_EQUAL_STRING("identity slice a.sass", s_ran);
    s_refused = "orior_klq_identity";
    TEST_ASSERT_FALSE(identity_ran(s_words, 2u, &code));
}

void test_the_identity_takes_its_room_of_words_and_drops_the_rest(void)
{
    static const char *s_many[QUERY_WORDS_MAX + 2u];
    for (unsigned int at = 0u; at < (QUERY_WORDS_MAX + 2u); at += 1u)
    {
        s_many[at] = (at < QUERY_WORDS_MAX) ? "w" : "past";
    }
    long long code = -1LL;
    TEST_ASSERT_TRUE(identity_ran(s_many, QUERY_WORDS_MAX + 2u, &code));
    TEST_ASSERT_NULL(cellul.find(&(CatenaFinitaCfg){
        .src = s_ran, .cap = EMBED_SIZEOF(s_ran), .other = "past", .other_cap = EMBED_SIZEOF("past")}));
}

void test_the_text_identity_writes_compiles_lists_and_slices_its_sides_then_runs_the_identity(void)
{
    char path[QUERY_PATH_MAX_LEN];
    // a side of an earlier run, which the run takes out first
    tree_file(QUERY_PAIRS_WORK "/text_identity/old.txt");
    TEST_ASSERT_EQUAL_INT(0, text_identity());
    TEST_ASSERT_TRUE(called_any(" tool:orior_measuring_stick_engine role:python role:nvcc role:cuobjdump start configs "
                                "measuring_stick_sides nvcc measuring_stick_nvcc.sass kept assembler.log SM86 "
                                "listings slice host tools text_identity end"));
    TEST_ASSERT_FALSE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx,
                                 .path = in_tree(QUERY_PAIRS_WORK "/text_identity/old.txt", path)));
    // the listing kept beside the sides, where the engine reads it
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx,
                                .path = in_tree(QUERY_PAIRS_WORK "/text_identity/measuring_stick_nvcc.sass", path)));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx,
                                .path = in_tree(QUERY_PAIRS_WORK "/text_identity/engine", path)));
    char sides[QUERY_PATH_MAX_LEN];
    char ksc[QUERY_PATH_MAX_LEN];
    char klq[QUERY_PATH_MAX_LEN];
    char expected[5 * QUERY_PATH_MAX_LEN];
    VerbaLinea line = {expected, EMBED_SIZEOF(expected), 0ULL};
    mmgr_line_put(&line, "text_identity ");
    mmgr_line_put(&line, in_tree(QUERY_PAIRS_WORK "/text_identity", sides));
    mmgr_line_put(&line, "/engine host_answers.txt ");
    mmgr_line_put(&line, in_tree(QUERY_TABLE "/sm_86.ksc", ksc));
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, sides);
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, in_tree(QUERY_TABLE "/Lstar.klq", klq));
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, sides);
    mmgr_line_put(&line, "/measuring_stick.tsv -- CARRIER");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(expected, s_identity_words);
}

void test_the_sides_compile_for_the_modes_part(void)
{
    s_mode.part = "sm_90";
    s_mode.dry = 1;
    s_refused = "nvcc";
    TEST_ASSERT_EQUAL_INT(-1, text_identity());
    CLI_TEST_ASSERT_CONTAINS("nvcc -cubin -arch=sm_90 -O3 -diag-suppress 177 -o ", s_ran);
    CLI_TEST_ASSERT_CONTAINS("/measuring_stick.cu", s_ran);
}

void test_the_text_identity_answers_the_identitys_code(void)
{
    s_coded = "text_identity";
    s_code = 4LL;
    s_mode.dry = 1;
    TEST_ASSERT_EQUAL_INT(4, text_identity());
    TEST_ASSERT_TRUE(called_any(" tools text_identity end"));
}

void test_the_text_identity_stops_where_a_tool_or_program_is_missing(void)
{
    static const char *const s_steps[5] = {"tool:orior_measuring_stick_engine", "role:python", "role:nvcc",
                                           "role:cuobjdump", "start"};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        modes_set_up();
        s_refused = s_steps[at];
        TEST_ASSERT_EQUAL_INT(-1, text_identity());
        TEST_ASSERT_EQUAL_STRING(s_steps[at], why_read() + 3);
        TEST_ASSERT_FALSE(called_any("end"));
    }
}

void test_the_text_identity_stops_where_a_step_of_its_sides_fails(void)
{
    static const char *const s_steps[11] = {"configs",      "measuring_stick_sides",
                                            "nvcc",         "measuring_stick_nvcc.sass",
                                            "kept",         "assembler.log",
                                            "listings",     "slice",
                                            "host",         "tools",
                                            "text_identity"};
    for (unsigned int at = 0u; at < 11u; at += 1u)
    {
        modes_set_up();
        s_refused = s_steps[at];
        TEST_ASSERT_EQUAL_INT(-1, text_identity());
        TEST_ASSERT_TRUE(called_any(" end"));
    }
    modes_set_up();
    s_refused = "end";
    TEST_ASSERT_EQUAL_INT(-1, text_identity());
}

void test_a_step_of_the_sides_that_does_not_end_clean_says_which(void)
{
    static const char *const s_steps[5] = {"measuring_stick_sides", "nvcc", "measuring_stick_nvcc.sass",
                                           "assembler.log", "slice"};
    static const char *const s_why[5] = {"the sides were not written", "nvcc did not compile the sides",
                                         "cuobjdump did not read the sides", "the engine did not write the sides",
                                         "the sides were not sliced"};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        modes_set_up();
        s_coded = s_steps[at];
        s_code = 1LL;
        TEST_ASSERT_EQUAL_INT(-1, text_identity());
        TEST_ASSERT_EQUAL_STRING(s_why[at], why_read());
        TEST_ASSERT_FALSE(called_any("tools"));
    }
}

void test_a_sides_folder_whose_engine_cannot_be_made_writes_nothing(void)
{
    // a file where the identity's work folder goes, and the run can make no folder of the sides under a file
    tree_file(QUERY_PAIRS_WORK);
    TEST_ASSERT_EQUAL_INT(-1, text_identity());
    TEST_ASSERT_FALSE(called_any("measuring_stick_sides"));
}
