// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_learn_steps.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/compute/learn/learn_steps.c
//
// Stand-ins take the step's words, the tools and the runs of the teacher, the carrier and the clock, and the run's
// lines. The tree of the case, its folders, its part's files and the copies of a dry pass stay the tree's own
#include "includes/compute/learn/learn_internal.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the calls of the parts, each a word after a space
static char s_calls[4096];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// whether `word` is among the calls
static int called_any(const char *word)
{
    return cellul.find(&(CatenaFinitaCfg){.src = s_calls,
                                          .cap = EMBED_SIZEOF(s_calls),
                                          .other = word,
                                          .other_cap = CLI_UNITY_LENGTH(word) + 1u}) != EMBED_NULL;
}

// the step that the words read as, and whether they read
static QueryLearnStep s_step;
static int s_step_read;

static int step_read_given(const QueryLearnWordsCtx *args)
{
    *args->step = s_step;
    if (!s_step_read)
    {
        mmgr_line_put(args->err_msg, "no such step");
    }
    return s_step_read;
}

// whether the BAR0 driver's service runs
static int s_bar0;

static int bar0_given(void)
{
    return s_bar0;
}

// The tool that the system lacks, EMBED_NULL for none, whether nvdisasm is there, and whether a run starts, reads and
// ends
static const char *s_tool_missing;
static int s_nvdisasm;
static int s_starts;
static int s_reads;
static int s_ends;
static int s_files_added;
static int s_base_compiled;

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

static int nvdisasm_given(const QueryLoopsErrMsgCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path, .src = "nvdisasm", .cap = QUERY_PATH_MAX_LEN});
    return s_nvdisasm;
}

static int start_given(const QueryLoopsContextRunCfg *args)
{
    called("start");
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->run_out->writer.qry, .src = "/q/run", .cap = QUERY_PATH_MAX_LEN});
    return s_starts;
}

static int end_given(const QueryLoopsContextRunCfg *args)
{
    (void)args;
    called("end");
    return s_ends;
}

static int run_read_given(const QueryCountErrMsgCtx *args)
{
    (void)args;
    return s_reads;
}

static int files_add_given(const QueryLearnErrMsgCtx *args)
{
    (void)args;
    return s_files_added;
}

static int base_compile_given(const QueryLoopsContextErrMsgCfg *args)
{
    called(args->base);
    return s_base_compiled;
}

// The program that fails to start, and the program that ends with a code and that code, EMBED_NULL for none
static const char *s_fails;
static const char *s_coded;
static long long s_code;
// the words of the last run of the teacher, the seeds, the vendor's writer and the carrier, joined by spaces
static char s_teacher_words[2048];
static char s_seeds_words[2048];
static char s_writer_words[2048];
static char s_carrier_words[2048];

// the text that records the words of the program `name`, or EMBED_NULL where the case records none of them
static char *words_of(const char *name)
{
    static const char *const s_names[4] = {"orior_khw_learn", "seeds.txt", "orior_khw_machine_write",
                                           "orior_cubin_run"};
    char *const texts[4] = {s_teacher_words, s_seeds_words, s_writer_words, s_carrier_words};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = s_names[at], .cap = 64u}))
        {
            return texts[at];
        }
    }
    return EMBED_NULL;
}

static int ran(const QueryLoopsContextErrMsgNameRunCfg *args)
{
    called(args->name);
    char *const recorded = words_of(args->name);
    if (recorded != EMBED_NULL)
    {
        VerbaLinea line = {recorded, EMBED_SIZEOF(s_teacher_words), 0ULL};
        for (unsigned int at = 0u; args->words[at] != EMBED_NULL; at += 1u)
        {
            mmgr_line_put(&line, (at > 0u) ? " " : "");
            mmgr_line_put(&line, args->words[at]);
        }
        (void)mmgr_line_finish(&line);
    }
    if ((s_fails != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_fails, .cap = 64u}))
    {
        mmgr_line_put(args->err_msg, "it did not start");
        return 0;
    }
    const int coded =
        (s_coded != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_coded, .cap = 64u});
    *args->code = coded ? s_code : 0LL;
    return 1;
}

// the lines of the run's files: the forms of the work, the forms, and the questions
static unsigned int s_forms_work;
static unsigned int s_forms;
static unsigned int s_questions;

static unsigned int lines_given(const QueryLearnCtx *args)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "forms_work.txt", .cap = 64u}))
    {
        return s_forms_work;
    }
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "forms.txt", .cap = 64u}) ? s_forms : s_questions;
}

static void teacher_words_given(const QueryLearnWordsWordsCtx *args)
{
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg,
               .words_words_pointer = args->words_words_pointer, .word_text = "teach");
}

static void transport_words_given(const QueryLoopsWordsWordsTransportCfg *args)
{
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg,
               .words_words_pointer = args->words_words_pointer, .word_text = "carry");
}

static void print_given(const QueryTextCtx *args)
{
    called(args->text);
}

static void verdicts_given(const QueryLearnRunCtx *args)
{
    (void)args;
    called("verdicts");
}

static const QueryLearnWordsNs s_test_step = {.step_read = step_read_given};
static const QueryLoopsErrMsgContextNs s_test_tools = {.context_tool = tool_given};
static const QueryLoopsErrMsgNs s_test_nvdisasm = {.nvdisasm = nvdisasm_given};
static const QueryLoopsContextRunNs s_test_run = {.context_start = start_given, .context_end = end_given};
static const QueryCountErrMsgNs s_test_count = {.run_read = run_read_given};
static const QueryLearnErrMsgNs s_test_files_add = {.files_add = files_add_given};
static const QueryLoopsContextErrMsgNs s_test_base = {.base_compile = base_compile_given};
static const QueryLoopsContextErrMsgNameRunNs s_test_runs = {.context_teed = ran, .context_dispatch = ran};
static const QueryLearnNs s_test_lines = {.lines = lines_given};
static const QueryLearnWordsWordsNs s_test_teacher = {.teacher_words = teacher_words_given};
static const QueryLoopsWordsWordsTransportNs s_test_transport = {.transport_words = transport_words_given};
static const QueryTextNsTable s_test_print = {.print = print_given};
static const QueryLearnRunNs s_test_verdicts = {.verdicts_print = verdicts_given};

// the source compiled here, with the test's step, tools, runs, lines and prints
#define query_learn_words_internal s_test_step
#define query_bar0_driver_runs bar0_given
#define query_loops_err_msg_context s_test_tools
#define query_loops_err_msg s_test_nvdisasm
#define query_loops_context_run s_test_run
#define query_count_err_msg_internal s_test_count
#define query_learn_err_msg_internal s_test_files_add
#define query_loops_context_err_msg s_test_base
#define query_loops_context_err_msg_name_run s_test_runs
#define query_learn_internal s_test_lines
#define query_learn_words_words_internal s_test_teacher
#define query_loops_words_words_transport s_test_transport
#define query_text_internal s_test_print
#define query_learn_run_internal s_test_verdicts
#include "includes/compute/learn/learn_steps.c"
#undef query_learn_words_internal
#undef query_bar0_driver_runs
#undef query_loops_err_msg_context
#undef query_loops_err_msg
#undef query_loops_context_run
#undef query_count_err_msg_internal
#undef query_learn_err_msg_internal
#undef query_loops_context_err_msg
#undef query_loops_context_err_msg_name_run
#undef query_learn_internal
#undef query_learn_words_words_internal
#undef query_loops_words_words_transport
#undef query_text_internal
#undef query_learn_run_internal

// the tree of the case, its context, its part's files, and why a call failed
static char s_root[QUERY_PATH_MAX_LEN];
static QueryContext s_context;
static QueryFiles s_files;
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

// whether the reason holds `text`
static int why_holds(const char *text)
{
    return cellul.find(&(CatenaFinitaCfg){.src = why_read(),
                                          .cap = EMBED_SIZEOF(s_why),
                                          .other = text,
                                          .other_cap = CLI_UNITY_LENGTH(text) + 1u}) != EMBED_NULL;
}

// the step of the case run: the code that it answers
static int learned(void)
{
    s_err.at = 0ULL;
    s_calls[0] = '\0';
    return query_learn_run(&(QueryLoopCfg){.context = &s_context, .words = EMBED_NULL, .count = 0u, .err_msg = &s_err});
}

// `text` written as the file at `path`, its folder made
static void written(const char *path, const char *text)
{
    char folder[QUERY_PATH_MAX_LEN];
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = folder, .src = path, .cap = EMBED_SIZEOF(folder)});
    *(char *)EMBED_CALL(text_byte.last, TextByteCfg, .text = folder, .length_value = CLI_UNITY_LENGTH(folder),
                        .byte = '/') = '\0';
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = text, .size = CLI_UNITY_LENGTH(text)));
}

void setUp(void)
{
    cli_unity_begun();
    s_calls[0] = '\0';
    s_step = (QueryLearnStep){QUERY_LEARN_PASS, "turns", EMBED_NULL, 3u};
    s_step_read = 1;
    s_bar0 = 1;
    s_tool_missing = EMBED_NULL;
    s_nvdisasm = 1;
    s_starts = 1;
    s_reads = 1;
    s_ends = 1;
    s_files_added = 1;
    s_base_compiled = 1;
    s_fails = EMBED_NULL;
    s_coded = EMBED_NULL;
    s_code = 0LL;
    s_teacher_words[0] = '\0';
    s_seeds_words[0] = '\0';
    s_writer_words[0] = '\0';
    s_carrier_words[0] = '\0';
    s_forms_work = 0u;
    s_forms = 0u;
    s_questions = 2u;
    cli_unity_folder("learn_steps", s_root);
    memor.set(&(MemoriaCfg){.dst = &s_context, .val = 0, .bytes = EMBED_SIZEOF(s_context)});
    s_context.root = s_root;
    EMBED_CALL(query_loops_root.files_get, QueryLoopsRootCfg, .root = s_root, .part = "sm_86", .files = &s_files);
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

// ---- the start ----

void test_a_step_whose_words_or_tools_or_folder_fail_ends_at_once(void)
{
    s_step_read = 0;
    TEST_ASSERT_EQUAL_INT(-1, learned());
    TEST_ASSERT_EQUAL_STRING("no such step", why_read());
    s_step_read = 1;
    static const char *const tools[3] = {"orior_khw_machine_write", "orior_cubin_run", "orior_khw_learn"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_tool_missing = tools[at];
        TEST_ASSERT_EQUAL_INT(-1, learned());
        TEST_ASSERT_EQUAL_STRING("", s_calls);
    }
    s_tool_missing = EMBED_NULL;
    // a tree whose build folder is a file
    char build[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = &s_context, .under = "build",
               .path_out = build);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = build,
                                .bytes = "x", .size = 1u));
    TEST_ASSERT_EQUAL_INT(-1, learned());
    TEST_ASSERT_TRUE(why_holds("build"));
}

// ---- the clock ----

void test_the_clock_is_read_from_the_bus_with_its_costs(void)
{
    s_step = (QueryLearnStep){QUERY_LEARN_CLOCK, "0x9000", "0x9100", 0u};
    s_coded = "orior_bus_clock";
    s_code = 0LL;
    TEST_ASSERT_EQUAL_INT(0, learned());
    TEST_ASSERT_EQUAL_STRING(" start orior_bus_clock end", s_calls);
}

void test_the_clock_with_no_driver_or_tool_or_run_ends_at_once(void)
{
    s_step = (QueryLearnStep){QUERY_LEARN_CLOCK, "0x9000", "0x9100", 0u};
    s_bar0 = 0;
    TEST_ASSERT_EQUAL_INT(-1, learned());
    TEST_ASSERT_TRUE(why_holds(QUERY_LISTENER));
    s_bar0 = 1;
    s_tool_missing = "orior_bus_clock";
    TEST_ASSERT_EQUAL_INT(-1, learned());
    s_tool_missing = EMBED_NULL;
    s_starts = 0;
    TEST_ASSERT_EQUAL_INT(-1, learned());
    TEST_ASSERT_EQUAL_STRING(" start", s_calls);
}

void test_the_clock_whose_reads_or_run_or_end_fail_answers_minus_one(void)
{
    s_step = (QueryLearnStep){QUERY_LEARN_CLOCK, "0x9000", "0x9100", 0u};
    s_reads = 0;
    TEST_ASSERT_EQUAL_INT(-1, learned());
    TEST_ASSERT_EQUAL_STRING(" start end", s_calls);
    s_reads = 1;
    s_fails = "orior_bus_clock";
    TEST_ASSERT_EQUAL_INT(-1, learned());
    s_fails = EMBED_NULL;
    s_ends = 0;
    TEST_ASSERT_EQUAL_INT(-1, learned());
}

// ---- a live pass ----

void test_a_pass_runs_the_teacher_with_its_step_and_the_carrier(void)
{
    s_coded = "orior_khw_learn";
    s_code = 6LL;
    TEST_ASSERT_EQUAL_INT(6, learned());
    TEST_ASSERT_EQUAL_STRING(" start orior_khw_learn end", s_calls);
    TEST_ASSERT_EQUAL_STRING("orior_khw_learn teach --turns -- carry", s_teacher_words);
}

void test_a_pass_on_a_base_compiles_it_first(void)
{
    s_step = (QueryLearnStep){QUERY_LEARN_PASS, "costs", "base.cu", 0u};
    TEST_ASSERT_EQUAL_INT(0, learned());
    TEST_ASSERT_EQUAL_STRING(" start base.cu orior_khw_learn end", s_calls);
    s_base_compiled = 0;
    TEST_ASSERT_EQUAL_INT(-1, learned());
    TEST_ASSERT_EQUAL_STRING(" start base.cu end", s_calls);
}

void test_a_pass_with_no_tool_or_run_or_files_ends_without_the_teacher(void)
{
    s_tool_missing = "orior_measuring_stick_query";
    TEST_ASSERT_EQUAL_INT(-1, learned());
    s_tool_missing = EMBED_NULL;
    s_nvdisasm = 0;
    TEST_ASSERT_EQUAL_INT(-1, learned());
    s_nvdisasm = 1;
    s_starts = 0;
    TEST_ASSERT_EQUAL_INT(-1, learned());
    s_starts = 1;
    s_files_added = 0;
    TEST_ASSERT_EQUAL_INT(-1, learned());
    TEST_ASSERT_EQUAL_STRING(" start end", s_calls);
    s_files_added = 1;
    s_reads = 0;
    TEST_ASSERT_EQUAL_INT(-1, learned());
    TEST_ASSERT_EQUAL_STRING(" start end", s_calls);
    s_reads = 1;
    s_ends = 0;
    TEST_ASSERT_EQUAL_INT(-1, learned());
}

void test_a_seeded_discover_passes_its_seeds_to_the_teacher(void)
{
    s_step = (QueryLearnStep){QUERY_LEARN_SEED, "listing.sass", EMBED_NULL, 0u};
    TEST_ASSERT_EQUAL_INT(0, learned());
    TEST_ASSERT_EQUAL_STRING(" start seeds.txt orior_khw_learn end", s_calls);
    TEST_ASSERT_EQUAL_STRING("orior_khw_learn teach --discover --seeds seeds.txt -- carry", s_teacher_words);
}

void test_a_seeded_discover_asks_the_seeds_of_the_parts_instruction_set(void)
{
    s_step = (QueryLearnStep){QUERY_LEARN_SEED, "listing.sass", EMBED_NULL, 0u};
    TEST_ASSERT_EQUAL_INT(0, learned());
    // the listing as a full path, as the run reads a file at a path under its top and the words name it from here
    char listing[QUERY_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = "listing.sass",
                                .full = listing, .capacity = EMBED_SIZEOF(listing)));
    char expected[2048];
    VerbaLinea line = {expected, EMBED_SIZEOF(expected), 0ULL};
    mmgr_line_put(&line, "orior_sass_listing_seeds ");
    mmgr_line_put(&line, listing);
    mmgr_line_put(&line, " --modifiers --table ");
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/" QUERY_TABLES_OUT "/tables/sm_86_instructions.txt");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(expected, s_seeds_words);
}

void test_seeds_that_fail_end_the_pass(void)
{
    s_step = (QueryLearnStep){QUERY_LEARN_SEED, "listing.sass", EMBED_NULL, 0u};
    s_tool_missing = "orior_sass_listing_seeds";
    TEST_ASSERT_EQUAL_INT(-1, learned());
    s_tool_missing = EMBED_NULL;
    s_fails = "seeds.txt";
    TEST_ASSERT_EQUAL_INT(-1, learned());
    s_fails = EMBED_NULL;
    s_coded = "seeds.txt";
    s_code = 1LL;
    TEST_ASSERT_EQUAL_INT(-1, learned());
    TEST_ASSERT_EQUAL_STRING(command_line_message("learn-steps.seeds-not-passed"), why_read());
    // a listing whose full path passes the room runs no seeds
    s_coded = EMBED_NULL;
    static char s_long[QUERY_PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = EMBED_SIZEOF(s_long) - 1u});
    s_long[EMBED_SIZEOF(s_long) - 1u] = '\0';
    s_step = (QueryLearnStep){QUERY_LEARN_SEED, s_long, EMBED_NULL, 0u};
    TEST_ASSERT_EQUAL_INT(-1, learned());
    TEST_ASSERT_EQUAL_STRING(command_line_message("learn-steps.seeds-not-passed"), why_read());
    TEST_ASSERT_FALSE(called_any(" seeds.txt"));
    s_step = (QueryLearnStep){QUERY_LEARN_SEED, "listing.sass", EMBED_NULL, 0u};
    // a seed whose files did not read runs no seeds
    s_coded = EMBED_NULL;
    s_reads = 0;
    TEST_ASSERT_EQUAL_INT(-1, learned());
    TEST_ASSERT_EQUAL_STRING(" start end", s_calls);
}

// ---- rounds, a dry pass, and an enumeration ----

void test_rounds_run_the_teacher_on_the_tree_s_files(void)
{
    s_step = (QueryLearnStep){QUERY_LEARN_ROUNDS, EMBED_NULL, EMBED_NULL, 12u};
    s_coded = "orior_khw_learn";
    s_code = 2LL;
    TEST_ASSERT_EQUAL_INT(2, learned());
    TEST_ASSERT_EQUAL_STRING("orior_khw_learn teach 12 -- carry", s_teacher_words);
}

void test_rounds_with_no_tool_or_run_or_files_end_at_once(void)
{
    s_step = (QueryLearnStep){QUERY_LEARN_ROUNDS, EMBED_NULL, EMBED_NULL, 12u};
    s_tool_missing = "orior_measuring_stick_query";
    TEST_ASSERT_EQUAL_INT(-1, learned());
    s_tool_missing = EMBED_NULL;
    s_nvdisasm = 0;
    TEST_ASSERT_EQUAL_INT(-1, learned());
    s_nvdisasm = 1;
    s_starts = 0;
    TEST_ASSERT_EQUAL_INT(-1, learned());
    s_starts = 1;
    s_files_added = 0;
    TEST_ASSERT_EQUAL_INT(-1, learned());
    TEST_ASSERT_EQUAL_STRING(" start end", s_calls);
    s_files_added = 1;
    s_reads = 0;
    TEST_ASSERT_EQUAL_INT(-1, learned());
    s_reads = 1;
    s_ends = 0;
    TEST_ASSERT_EQUAL_INT(-1, learned());
}

void test_a_dry_pass_copies_the_tree_s_files_and_carries_its_questions(void)
{
    s_step = (QueryLearnStep){QUERY_LEARN_DRY, EMBED_NULL, EMBED_NULL, 1u};
    written(s_files.machine, "khw");
    written(s_files.costs, "ksc");
    written(s_files.record, "kqr");
    TEST_ASSERT_EQUAL_INT(0, learned());
    TEST_ASSERT_TRUE(called_any("verdicts"));
    TEST_ASSERT_TRUE(called_any("  the protocol put 2 questions; each checked by cubin_safe with the part taken out:"));
    TEST_ASSERT_TRUE(called_any(" orior_cubin_run "));
    TEST_ASSERT_TRUE(
        cellul.find(&(CatenaFinitaCfg){
            .src = s_teacher_words, .cap = EMBED_SIZEOF(s_teacher_words), .other = "-- dry", .other_cap = 7u}) !=
        EMBED_NULL);
}

// 1 where `words` hold `text`
static int words_hold(const char *words, const char *text)
{
    return cellul.find(&(CatenaFinitaCfg){
               .src = words, .cap = 2048u, .other = text, .other_cap = CLI_UNITY_LENGTH(text) + 1u}) != EMBED_NULL;
}

void test_a_dry_pass_carries_its_questions_against_the_kernel_s_places(void)
{
    s_step = (QueryLearnStep){QUERY_LEARN_DRY, EMBED_NULL, EMBED_NULL, 1u};
    written(s_files.machine, "khw");
    written(s_files.costs, "ksc");
    written(s_files.record, "kqr");
    TEST_ASSERT_EQUAL_INT(0, learned());
    // the vendor's writer writes the gate file of the kernel's places, as the teacher writes it for its rounds
    TEST_ASSERT_TRUE(words_hold(s_writer_words, "orior_khw_machine_write sm_86 "));
    TEST_ASSERT_TRUE(words_hold(s_writer_words, "sm_86_gate.khw"));
    TEST_ASSERT_TRUE(words_hold(s_writer_words, s_files.layout));
    TEST_ASSERT_TRUE(words_hold(s_writer_words, s_files.mnemonics));
    TEST_ASSERT_TRUE(words_hold(s_writer_words, " forms.txt gate"));
    // the carrier reads the questions against that file and not against the tree's machine file
    TEST_ASSERT_TRUE(words_hold(s_carrier_words, "sm_86_gate.khw"));
    TEST_ASSERT_FALSE(words_hold(s_carrier_words, s_files.machine));
    const char *const writer = cellul.find(&(CatenaFinitaCfg){
        .src = s_calls, .cap = EMBED_SIZEOF(s_calls), .other = " orior_khw_machine_write", .other_cap = 25u});
    const char *const carrier = cellul.find(&(CatenaFinitaCfg){
        .src = s_calls, .cap = EMBED_SIZEOF(s_calls), .other = " orior_cubin_run", .other_cap = 17u});
    TEST_ASSERT_NOT_NULL(writer);
    TEST_ASSERT_NOT_NULL(carrier);
    TEST_ASSERT_TRUE(writer < carrier);
}

void test_a_dry_pass_whose_gate_file_is_not_written_carries_nothing(void)
{
    s_step = (QueryLearnStep){QUERY_LEARN_DRY, EMBED_NULL, EMBED_NULL, 1u};
    written(s_files.machine, "khw");
    written(s_files.costs, "ksc");
    written(s_files.record, "kqr");
    s_fails = "orior_khw_machine_write";
    TEST_ASSERT_EQUAL_INT(-1, learned());
    TEST_ASSERT_FALSE(called_any(" orior_cubin_run"));
    s_fails = EMBED_NULL;
    s_coded = "orior_khw_machine_write";
    s_code = 1LL;
    TEST_ASSERT_EQUAL_INT(-1, learned());
    TEST_ASSERT_EQUAL_STRING(command_line_message("learn-steps.gate-not-written"), why_read());
    TEST_ASSERT_FALSE(called_any(" orior_cubin_run"));
}

void test_a_dry_pass_whose_files_cannot_be_copied_says_which(void)
{
    s_step = (QueryLearnStep){QUERY_LEARN_DRY, EMBED_NULL, EMBED_NULL, 1u};
    TEST_ASSERT_EQUAL_INT(-1, learned());
    TEST_ASSERT_TRUE(why_holds(s_files.machine));
}

void test_a_dry_pass_that_did_not_run_or_put_no_question_fails(void)
{
    s_step = (QueryLearnStep){QUERY_LEARN_DRY, EMBED_NULL, EMBED_NULL, 1u};
    written(s_files.machine, "khw");
    written(s_files.costs, "ksc");
    written(s_files.record, "kqr");
    s_coded = "orior_khw_learn";
    s_code = 1LL;
    TEST_ASSERT_EQUAL_INT(-1, learned());
    TEST_ASSERT_EQUAL_STRING(command_line_message("learn-steps.protocol-did-not-run"), why_read());
    s_coded = EMBED_NULL;
    s_questions = 0u;
    TEST_ASSERT_EQUAL_INT(-1, learned());
    TEST_ASSERT_EQUAL_STRING(command_line_message("learn-steps.protocol-put-no-question"), why_read());
    s_questions = 2u;
    s_fails = "orior_cubin_run";
    TEST_ASSERT_EQUAL_INT(-1, learned());
    s_fails = EMBED_NULL;
    s_coded = "orior_cubin_run";
    s_code = 1LL;
    TEST_ASSERT_EQUAL_INT(-1, learned());
    TEST_ASSERT_EQUAL_STRING(command_line_message("cross.carrier-did-not-read"), why_read());
    TEST_ASSERT_FALSE(called_any("verdicts"));
}

void test_an_enumeration_tells_the_place_of_its_questions(void)
{
    s_step = (QueryLearnStep){QUERY_LEARN_ENUMERATE, "0x10", EMBED_NULL, 0u};
    s_nvdisasm = 0;
    s_tool_missing = "orior_measuring_stick_query";
    TEST_ASSERT_EQUAL_INT(0, learned());
    TEST_ASSERT_EQUAL_STRING("orior_khw_learn teach --position 0x10 -- dry", s_teacher_words);
    TEST_ASSERT_TRUE(called_any("  the place0x10's questions: questions.txt of /q/run, 2 of them"));
    TEST_ASSERT_TRUE(called_any("  cross-check them: imp protocol cross [--base <cu>]"));
}

void test_an_enumeration_seeds_from_the_forms_of_its_work_or_of_the_run(void)
{
    s_step = (QueryLearnStep){QUERY_LEARN_ENUMERATE, "0x10", EMBED_NULL, 0u};
    s_forms_work = 4u;
    TEST_ASSERT_EQUAL_INT(0, learned());
    TEST_ASSERT_EQUAL_STRING("orior_khw_learn teach --position 0x10 --forms forms_work.txt -- dry", s_teacher_words);
    TEST_ASSERT_TRUE(called_any("  seeding from the 4 forms in forms_work.txt"));
    s_forms_work = 0u;
    s_forms = 3u;
    TEST_ASSERT_EQUAL_INT(0, learned());
    TEST_ASSERT_TRUE(called_any("  seeding from the 3 forms in forms.txt"));
}

void test_an_enumeration_that_did_not_run_or_put_no_question_fails(void)
{
    s_step = (QueryLearnStep){QUERY_LEARN_ENUMERATE, "0x10", EMBED_NULL, 0u};
    s_coded = "orior_khw_learn";
    s_code = 1LL;
    TEST_ASSERT_EQUAL_INT(-1, learned());
    TEST_ASSERT_EQUAL_STRING(command_line_message("learn-steps.enumerate-did-not-run"), why_read());
    s_coded = EMBED_NULL;
    s_questions = 0u;
    TEST_ASSERT_EQUAL_INT(-1, learned());
    TEST_ASSERT_EQUAL_STRING(command_line_message("learn-steps.enumerate-put-no-question"), why_read());
}

void test_an_enumeration_whose_place_passes_its_line_tells_no_place(void)
{
    static char place[QUERY_PATH_MAX_LEN + 200u];
    memor.set(&(MemoriaCfg){.dst = place, .val = 'p', .bytes = EMBED_SIZEOF(place) - 1u});
    place[EMBED_SIZEOF(place) - 1u] = '\0';
    s_step = (QueryLearnStep){QUERY_LEARN_ENUMERATE, place, EMBED_NULL, 0u};
    TEST_ASSERT_EQUAL_INT(0, learned());
    TEST_ASSERT_FALSE(called_any("  the place"));
    TEST_ASSERT_TRUE(called_any("  cross-check them: imp protocol cross [--base <cu>]"));
}
