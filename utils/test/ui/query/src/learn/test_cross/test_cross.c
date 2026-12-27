// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cross.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/compute/learn/cross.c
//
// Its cases come from the first suite test_query_words.
//
// test_query_words.c: the words of `imp protocol`. The list names every loop once. The words give the leave. A loop
// that has no program reports it and starts no run. An unknown command gets a refusal with the list. The table's whole
// names are those with every type.
//
// The steps run the protocol in order. The cross accepts the base word and no other.
// The readings of a table differ from a pull. nvcc gives the version and the architectures. The query reads its words
// and reports a file that is not there. The writers read their words
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/system_calls/query_internal.h"
#include "includes/base/system_calls/query_loops.h"
#include "includes/compute/learn/tables_internal.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_root[QUERY_PATH_MAX_LEN];

static int s_ready;

static char s_error[1024];

static void cross_set_up(void);

void setUp(void)
{
    char found[PATH_MAX_LEN];
    cli_unity_begun();
    cross_set_up();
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
    cli_unity_pool_emptied();
}

void test_the_cross_has_no_base_where_none_is_named(void)
{
    const char *base = "x";
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(query_loops_err_msg_words.base_get, QueryLoopsErrMsgWordsCfg, .words = EMBED_NULL,
                                .count = 0u, .base_pointer = &base, .err_msg = &err_msg));
    TEST_ASSERT_NULL(base);
}

void test_the_cross_reads_its_base(void)
{
    static const char *const s_base[2] = {"--base", "a.cu"};
    const char *base = "x";
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(query_loops_err_msg_words.base_get, QueryLoopsErrMsgWordsCfg, .words = s_base,
                                .count = 2u, .base_pointer = &base, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_STRING("a.cu", base);
}

void test_a_base_not_written_as_the_cross_reads_it_is_refused(void)
{
    static const char *const s_base[2] = {"--base", "a.cu"};
    static const char *const s_word[1] = {"a.cu"};
    const char *base = "x";
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(query_loops_err_msg_words.base_get, QueryLoopsErrMsgWordsCfg, .words = s_word,
                                 .count = 1u, .base_pointer = &base, .err_msg = &err_msg));
    TEST_ASSERT_FALSE(EMBED_CALL(query_loops_err_msg_words.base_get, QueryLoopsErrMsgWordsCfg, .words = s_base,
                                 .count = 1u, .base_pointer = &base, .err_msg = &err_msg));
}

// ---- the cross's run ----
//
// Stand-ins take the programs of the cross, its runs, its writer and the pool. Each stand-in is a step by a name, and
// the step named in s_refused fails. The tree of the case and its folders stay the tree's own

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

// The step that fails, EMBED_NULL for none. Then whether the run is one joined and whether the tree has a crystal. Then
// the exit codes of the carrier and the cross, the list of the latest run, and the line that the carrier writes
static const char *s_refused;
static int s_joined;
static int s_crystal;
static long long s_carrier_code;
static long long s_cross_code;
static const char *s_list_text;
static const char *s_carried_text;
// the names that the carrier took
static char s_names[1024];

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

// the step of a tool is "tool:" and its name, apart from the run of the same name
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

static int nvdisasm_given(const QueryLoopsErrMsgCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path, .src = "nvdisasm", .cap = QUERY_PATH_MAX_LEN});
    return !refused("nvdisasm", args->err_msg);
}

static int start_given(const QueryLoopsContextRunCfg *args)
{
    args->run_out->joined = s_joined;
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = args->run_out->writer.qry, .src = "runs/cross.qry", .cap = QUERY_PATH_MAX_LEN});
    return !refused("start", args->err_msg);
}

static int end_given(const QueryLoopsContextRunCfg *args)
{
    return !refused("end", args->err_msg);
}

static int crystal_given(const QueryCapacityRootCtx *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->program, .src = "crystal", .cap = args->capacity});
    return s_crystal;
}

static int latest_run_given(const QueryLoopsFolderCfg *args)
{
    called((args->crystal != EMBED_NULL) ? "with-crystal" : "no-crystal");
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->found, .src = "runs/latest.qry", .cap = args->capacity});
    return !refused("latest", EMBED_NULL);
}

// the questions.txt of a writer: the latest run's is the step "list", the cross's own run's the step "questions"
static int writer_latest_given(const QueryCountNameCtx *args)
{
    const int latest =
        cellul.eq(&(CatenaFinitaCfg){.src = args->writer->qry, .other = "runs/latest.qry", .cap = QUERY_PATH_MAX_LEN});
    *args->bytes_u8s = (const unsigned char *)s_list_text;
    *args->size_pointer = CLI_UNITY_LENGTH(s_list_text);
    return !refused(latest ? "list" : "questions", EMBED_NULL);
}

static int import_given(const QueryFromWriterCtx *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_names, .src = args->list_entries, .cap = EMBED_SIZEOF(s_names)});
    mmgr_line_put(args->err_msg, s_carried_text);
    return !refused("import", EMBED_NULL);
}

static int relay_given(const QueryCountFolderCtx *args)
{
    return !refused("relay", args->err_msg);
}

static int run_read_given(const QueryCountErrMsgCtx *args)
{
    return !refused((args->count == 3u) ? "read-base" : "read", args->err_msg);
}

static void print_given(const QueryTextCtx *args)
{
    called(args->text);
}

// the words of the carrier's run, each after a space
static char s_carrier_words[512];

static int ran(const QueryLoopsContextErrMsgNameRunCfg *args)
{
    const int carrier = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "cubin_run.txt", .cap = 64u});
    if (carrier)
    {
        VerbaLinea line = {s_carrier_words, EMBED_SIZEOF(s_carrier_words), 0ULL};
        for (const char *const *word = args->words; *word != EMBED_NULL; word += 1)
        {
            mmgr_line_ch(&line, ' ');
            mmgr_line_put(&line, *word);
        }
        (void)mmgr_line_finish(&line);
    }
    *args->code = carrier ? s_carrier_code : s_cross_code;
    return !refused(args->name, args->err_msg);
}

static int compiled(const QueryLoopsContextErrMsgCfg *args)
{
    return !refused("compile", args->err_msg);
}

static const QueryLoopsErrMsgContextNs s_test_tools = {.context_tool = tool_given};
static const QueryLoopsErrMsgNs s_test_nvdisasm = {.nvdisasm = nvdisasm_given};
static const QueryLoopsContextRunNs s_test_run = {.context_start = start_given, .context_end = end_given};
static const QueryCapacityRootNs s_test_crystal = {.crystal = crystal_given};
static const QueryLoopsFolderNs s_test_latest_run = {.latest_run = latest_run_given};
static const QueryCountNameNs s_test_latest = {.writer_latest = writer_latest_given};
static const QueryFromWriterNs s_test_import = {.writer_records_import_list = import_given};
static const QueryCountFolderNs s_test_relay = {.run_output_relay = relay_given};
static const QueryCountErrMsgNs s_test_read = {.run_read = run_read_given};
static const QueryTextNsTable s_test_print = {.print = print_given};
static const QueryLoopsContextErrMsgNameRunNs s_test_runs = {.context_teed = ran, .context_dispatch = ran};
static const QueryLoopsContextErrMsgNs s_test_compile = {.base_compile = compiled};

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses each persistent and each temporary cell where s_cells_refused
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static int s_cells_refused;

static void *persistent_refused(embed_word size, const CellOwner *owner)
{
    return s_cells_refused ? EMBED_NULL : pool_guard()->persistent_buf_alloc(size, owner);
}

static void *temporary_refused(embed_word size, const CellOwner *owner)
{
    return s_cells_refused ? EMBED_NULL : pool_guard()->temporary_buf_alloc(size, owner);
}

// the source compiled here, with the test's steps and guard
#define g_platform_guard s_test_guard
#define query_loops_err_msg_context s_test_tools
#define query_loops_err_msg s_test_nvdisasm
#define query_loops_context_run s_test_run
#define query_capacity_root_internal s_test_crystal
#define query_loops_folder s_test_latest_run
#define query_count_name_internal s_test_latest
#define query_from_writer_internal s_test_import
#define query_count_folder_internal s_test_relay
#define query_count_err_msg_internal s_test_read
#define query_text_internal s_test_print
#define query_loops_context_err_msg_name_run s_test_runs
#define query_loops_context_err_msg s_test_compile
#include "includes/compute/learn/cross.c"
#undef g_platform_guard
#undef query_loops_err_msg_context
#undef query_loops_err_msg
#undef query_loops_context_run
#undef query_capacity_root_internal
#undef query_loops_folder
#undef query_count_name_internal
#undef query_from_writer_internal
#undef query_count_folder_internal
#undef query_count_err_msg_internal
#undef query_text_internal
#undef query_loops_context_err_msg_name_run
#undef query_loops_context_err_msg

// the tree of the case, its context, and why a call failed
static char s_case_root[QUERY_PATH_MAX_LEN];
static QueryContext s_context;
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

static void cross_set_up(void)
{
    s_guard = *pool_guard();
    s_guard.persistent_buf_alloc = persistent_refused;
    s_guard.temporary_buf_alloc = temporary_refused;
    s_cells_refused = 0;
    s_calls[0] = '\0';
    s_refused = EMBED_NULL;
    s_joined = 0;
    s_crystal = 1;
    s_carrier_code = 0LL;
    s_cross_code = 0LL;
    s_list_text = "q1 a b c\n";
    s_carried_text = "q1 b";
    s_names[0] = '\0';
    memor.set(&(MemoriaCfg){.dst = &s_here, .val = 0, .bytes = EMBED_SIZEOF(s_here)});
    memor.set(&(MemoriaCfg){.dst = &s_context, .val = 0, .bytes = EMBED_SIZEOF(s_context)});
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

// the cross run with its words, in a tree of the case: the code that it answers
static int cross(const char *const *words, unsigned int count)
{
    cli_unity_folder("cross", s_case_root);
    s_context.root = s_case_root;
    s_err.at = 0ULL;
    return query_cross_run(&(QueryLoopCfg){.context = &s_context, .words = words, .count = count, .err_msg = &s_err});
}

void test_the_cross_refuses_words_that_name_no_base_and_starts_nothing(void)
{
    TEST_ASSERT_EQUAL_INT(-1, cross((const char *const[]){"a.cu"}, 1u));
    CLI_TEST_ASSERT_CONTAINS("cross takes [--base <cu>]", why_read());
    TEST_ASSERT_EQUAL_INT(-1, cross((const char *const[]){"-base", "a.cu"}, 2u));
    CLI_TEST_ASSERT_CONTAINS("cross takes [--base <cu>]", why_read());
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_the_cross_stops_where_a_program_or_its_run_is_missing(void)
{
    static const char *const s_steps[4] = {"tool:orior_cubin_run", "tool:orior_measuring_stick_query", "nvdisasm",
                                           "start"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        cross_set_up();
        s_refused = s_steps[at];
        TEST_ASSERT_EQUAL_INT(-1, cross(EMBED_NULL, 0u));
        TEST_ASSERT_EQUAL_STRING(s_steps[at], why_read() + 3);
        TEST_ASSERT_FALSE(called_any(" end"));
    }
}

void test_a_run_joined_crosses_its_own_questions_and_names_its_report(void)
{
    s_joined = 1;
    TEST_ASSERT_EQUAL_INT(0, cross(EMBED_NULL, 0u));
    TEST_ASSERT_FALSE(called_any("crystal"));
    TEST_ASSERT_FALSE(called_any("import"));
    TEST_ASSERT_TRUE(called_any(" questions read cubin_run.txt orior_measuring_stick_query"));
    TEST_ASSERT_TRUE(called_any("the report is the blob measuring_stick_query.md of runs/cross.qry; the vendor's "
                                "feedback is its blob gated.txt"));
    TEST_ASSERT_TRUE(called_any("a live run runs those encodings with: orior_cubin_run --gated gated.txt ..."));
    TEST_ASSERT_TRUE(called_any(" end"));
}

void test_the_carrier_gives_the_cross_the_code_of_each_question_and_no_dry_record(void)
{
    s_joined = 1;
    TEST_ASSERT_EQUAL_INT(0, cross(EMBED_NULL, 0u));
    CLI_TEST_ASSERT_CONTAINS(" orior_cubin_run --dry --diff-output-against-vendor ", s_carrier_words);
    CLI_TEST_ASSERT_CONTAINS(" --list questions.txt", s_carrier_words);
    TEST_ASSERT_NULL(cellul.find(&(CatenaFinitaCfg){.src = s_carrier_words,
                                                    .cap = EMBED_SIZEOF(s_carrier_words),
                                                    .other = "--full",
                                                    .other_cap = EMBED_SIZEOF("--full")}));
}

void test_a_new_run_carries_each_code_and_cases_that_the_latest_list_names(void)
{
    // a line of fewer than three words names nothing, spaces that end a line are no word, and the last line needs no
    // end
    s_list_text = "q1 a b c\n\n  q2\tx  cases2\r\n short line \nq3 y z";
    TEST_ASSERT_EQUAL_INT(0, cross(EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("questions.txt\nq1\nb\nq2\ncases2\nq3\nz\n", s_names);
    TEST_ASSERT_TRUE(called_any(" with-crystal latest list import   q1 b relay questions read cubin_run.txt"));
}

void test_a_new_run_in_a_tree_with_no_crystal_names_none_to_the_latest(void)
{
    s_crystal = 0;
    TEST_ASSERT_EQUAL_INT(0, cross(EMBED_NULL, 0u));
    TEST_ASSERT_TRUE(called_any(" no-crystal latest list"));
}

void test_a_carried_line_too_long_for_its_line_is_not_printed(void)
{
    static char s_long[QUERY_LINE_MAX_LEN + 1u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'x', .bytes = QUERY_LINE_MAX_LEN});
    s_long[QUERY_LINE_MAX_LEN] = '\0';
    s_carried_text = s_long;
    TEST_ASSERT_EQUAL_INT(0, cross(EMBED_NULL, 0u));
    TEST_ASSERT_TRUE(called_any(" import relay"));
}

void test_a_new_run_stops_where_its_latest_run_or_list_is_not_found(void)
{
    s_refused = "latest";
    TEST_ASSERT_EQUAL_INT(-1, cross(EMBED_NULL, 0u));
    CLI_TEST_ASSERT_CONTAINS("contains a questions.txt to read", why_read());
    TEST_ASSERT_FALSE(called_any(" list"));
    TEST_ASSERT_TRUE(called_any(" end"));
    cross_set_up();
    s_refused = "list";
    TEST_ASSERT_EQUAL_INT(-1, cross(EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("runs/latest.qry contains no questions.txt", why_read());
    TEST_ASSERT_FALSE(called_any("import"));
}

void test_a_new_run_stops_where_its_list_codes_or_forms_are_not_carried(void)
{
    s_refused = "import";
    TEST_ASSERT_EQUAL_INT(-1, cross(EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("q1 b", why_read());
    TEST_ASSERT_FALSE(called_any("relay"));
    cross_set_up();
    s_refused = "relay";
    TEST_ASSERT_EQUAL_INT(-1, cross(EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("no relay", why_read());
    TEST_ASSERT_FALSE(called_any("questions"));
    cross_set_up();
    s_cells_refused = 1;
    TEST_ASSERT_EQUAL_INT(-1, cross(EMBED_NULL, 0u));
    TEST_ASSERT_FALSE(called_any("import"));
    TEST_ASSERT_TRUE(called_any(" end"));
}

void test_the_run_stops_where_its_questions_or_files_are_not_read(void)
{
    s_joined = 1;
    s_refused = "questions";
    TEST_ASSERT_EQUAL_INT(-1, cross(EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("the run contains no questions.txt", why_read());
    TEST_ASSERT_FALSE(called_any(" read"));
    cross_set_up();
    s_joined = 1;
    s_refused = "read";
    TEST_ASSERT_EQUAL_INT(-1, cross(EMBED_NULL, 0u));
    TEST_ASSERT_FALSE(called_any("cubin_run.txt"));
}

void test_the_cross_reads_nothing_where_the_carrier_fails_or_did_not_read(void)
{
    s_joined = 1;
    s_refused = "cubin_run.txt";
    TEST_ASSERT_EQUAL_INT(-1, cross(EMBED_NULL, 0u));
    TEST_ASSERT_FALSE(called_any(" orior_measuring_stick_query"));
    cross_set_up();
    s_joined = 1;
    s_carrier_code = 1LL;
    TEST_ASSERT_EQUAL_INT(-1, cross(EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("the carrier did not read the list", why_read());
    TEST_ASSERT_FALSE(called_any(" orior_measuring_stick_query"));
}

void test_a_named_base_is_read_and_compiled_before_the_cross(void)
{
    static const char *const s_base[2] = {"--base", "a.cu"};
    s_joined = 1;
    TEST_ASSERT_EQUAL_INT(0, cross(s_base, 2u));
    TEST_ASSERT_TRUE(called_any(" read-base cubin_run.txt compile orior_measuring_stick_query"));
    cross_set_up();
    s_joined = 1;
    s_refused = "compile";
    TEST_ASSERT_EQUAL_INT(-1, cross(s_base, 2u));
    TEST_ASSERT_EQUAL_STRING("no compile", why_read());
    TEST_ASSERT_FALSE(called_any(" orior_measuring_stick_query"));
}

void test_the_cross_answers_its_code_and_says_where_the_vendors_reader_was_not_reached(void)
{
    s_joined = 1;
    s_refused = "orior_measuring_stick_query";
    TEST_ASSERT_EQUAL_INT(-1, cross(EMBED_NULL, 0u));
    TEST_ASSERT_FALSE(called_any("the report is"));
    cross_set_up();
    s_joined = 1;
    s_cross_code = 2LL;
    TEST_ASSERT_EQUAL_INT(2, cross(EMBED_NULL, 0u));
    TEST_ASSERT_TRUE(called_any("  cross: the vendor's reader was not reached"));
    cross_set_up();
    s_joined = 1;
    s_cross_code = 1LL;
    TEST_ASSERT_EQUAL_INT(1, cross(EMBED_NULL, 0u));
    TEST_ASSERT_FALSE(called_any("was not reached"));
}

void test_a_run_that_does_not_end_answers_minus_one(void)
{
    s_joined = 1;
    s_refused = "end";
    TEST_ASSERT_EQUAL_INT(-1, cross(EMBED_NULL, 0u));
    TEST_ASSERT_TRUE(called_any("the report is"));
}
