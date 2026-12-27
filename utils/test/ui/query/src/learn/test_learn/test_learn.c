// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_learn.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/compute/learn/learn.c
//
// Its cases come from the first suite test_query_learn.
//
// test_query_learn.c: the learn's passes and the stick. The learn passes files with forward slashes. It reads the
// carrier's words and the steps' words. The part's files are beside the bridge. The paths that the learn gives to the
// vendor are native on Windows and on Linux. The learn compiles the stick again only where its text changed
#include "includes/base/system_calls/query_internal.h"
#include "includes/compute/learn/learn_internal.h"
#include "includes/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static void learn_set_up(void);

static const char *const s_turns[3] = {"turns", "--base", "a.cu"};

static const char *const s_dry[2] = {"dry", "2"};

static const char *const s_clock[3] = {"clock", "0", "4000"};

static QueryWords s_words;

static QueryLearnStep s_step;

static char s_error[512];

// the step's `count` words read into s_step: 1, or 0 where the step's read refuses them
static int step_read(const char *const *words, unsigned int count)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    memor.set(&(MemoriaCfg){.dst = &s_step, .val = 0, .bytes = EMBED_SIZEOF(s_step)});
    return EMBED_CALL(query_learn_words_internal.step_read, QueryLearnWordsCtx, .words = words, .count = count,
                      .step = &s_step, .err_msg = &err_msg);
}

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = EMBED_SIZEOF(s_words)});
    learn_set_up();
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

void test_a_pass_is_read(void)
{
    TEST_ASSERT_TRUE(step_read(s_turns, 1u));
    TEST_ASSERT_EQUAL_INT(QUERY_LEARN_PASS, s_step.type);
    TEST_ASSERT_EQUAL_STRING("turns", s_step.word_text);
    TEST_ASSERT_NULL(s_step.base);
}

void test_a_pass_with_its_base_is_read(void)
{
    TEST_ASSERT_TRUE(step_read(s_turns, 3u));
    TEST_ASSERT_EQUAL_INT(QUERY_LEARN_PASS, s_step.type);
    TEST_ASSERT_EQUAL_STRING("a.cu", s_step.base);
}

void test_the_costs_pass_is_read(void)
{
    static const char *const s_costs[1] = {"costs"};
    TEST_ASSERT_TRUE(step_read(s_costs, 1u));
    TEST_ASSERT_EQUAL_INT(QUERY_LEARN_PASS, s_step.type);
    TEST_ASSERT_EQUAL_STRING("costs", s_step.word_text);
}

void test_a_seeded_discover_is_read(void)
{
    static const char *const s_seed[2] = {"seed", "listing.sass"};
    TEST_ASSERT_TRUE(step_read(s_seed, 2u));
    TEST_ASSERT_EQUAL_INT(QUERY_LEARN_SEED, s_step.type);
    TEST_ASSERT_EQUAL_STRING("listing.sass", s_step.word_text);
}

void test_rounds_through_the_airlock_are_read(void)
{
    static const char *const s_rounds[2] = {"rounds", "3"};
    TEST_ASSERT_TRUE(step_read(s_rounds, 2u));
    TEST_ASSERT_EQUAL_INT(QUERY_LEARN_ROUNDS, s_step.type);
    TEST_ASSERT_EQUAL_UINT(3u, s_step.rounds);
}

void test_dry_with_no_count_is_one_round(void)
{
    TEST_ASSERT_TRUE(step_read(s_dry, 1u));
    TEST_ASSERT_EQUAL_INT(QUERY_LEARN_DRY, s_step.type);
    TEST_ASSERT_EQUAL_UINT(1u, s_step.rounds);
}

void test_dry_reads_its_count_of_rounds(void)
{
    TEST_ASSERT_TRUE(step_read(s_dry, 2u));
    TEST_ASSERT_EQUAL_INT(QUERY_LEARN_DRY, s_step.type);
    TEST_ASSERT_EQUAL_UINT(2u, s_step.rounds);
}

void test_the_clock_with_no_span_uses_its_default(void)
{
    TEST_ASSERT_TRUE(step_read(s_clock, 1u));
    TEST_ASSERT_EQUAL_INT(QUERY_LEARN_CLOCK, s_step.type);
    TEST_ASSERT_EQUAL_STRING(QUERY_CLOCK_FROM, s_step.word_text);
    TEST_ASSERT_EQUAL_STRING(QUERY_CLOCK_WORDS, s_step.base);
}

void test_the_clock_reads_a_input_span(void)
{
    TEST_ASSERT_TRUE(step_read(s_clock, 3u));
    TEST_ASSERT_EQUAL_INT(QUERY_LEARN_CLOCK, s_step.type);
    TEST_ASSERT_EQUAL_STRING("0", s_step.word_text);
    TEST_ASSERT_EQUAL_STRING("4000", s_step.base);
}

void test_one_positions_questions_are_read(void)
{
    static const char *const s_enumerate[2] = {"enumerate", "loop_back_if"};
    TEST_ASSERT_TRUE(step_read(s_enumerate, 2u));
    TEST_ASSERT_EQUAL_INT(QUERY_LEARN_ENUMERATE, s_step.type);
    TEST_ASSERT_EQUAL_STRING("loop_back_if", s_step.word_text);
}

void test_an_enumerate_with_no_position_is_refused(void)
{
    static const char *const s_enumerate[1] = {"enumerate"};
    TEST_ASSERT_FALSE(step_read(s_enumerate, 1u));
}

void test_a_seed_with_no_listing_is_refused(void)
{
    static const char *const s_seed[1] = {"seed"};
    TEST_ASSERT_FALSE(step_read(s_seed, 1u));
}

void test_rounds_that_are_not_a_number_are_refused(void)
{
    static const char *const s_many[2] = {"rounds", "many"};
    TEST_ASSERT_FALSE(step_read(s_many, 2u));
}

void test_an_unknown_step_is_refused(void)
{
    static const char *const s_fly[1] = {"fly"};
    TEST_ASSERT_FALSE(step_read(s_fly, 1u));
}

void test_no_words_are_refused(void)
{
    TEST_ASSERT_FALSE(step_read(EMBED_NULL, 0u));
}

void test_each_pass_is_read_and_a_pass_with_other_words_is_refused(void)
{
    static const char *const s_passes[4] = {"discover", "turns", "registers", "costs"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        TEST_ASSERT_TRUE(step_read(&s_passes[at], 1u));
        TEST_ASSERT_EQUAL_STRING(s_passes[at], s_step.word_text);
    }
    static const char *const s_two[2] = {"discover", "a.cu"};
    TEST_ASSERT_FALSE(step_read(s_two, 2u));
    static const char *const s_other[3] = {"discover", "--bass", "a.cu"};
    TEST_ASSERT_FALSE(step_read(s_other, 3u));
}

void test_rounds_past_a_number_or_past_its_room_are_refused(void)
{
    static const char *const s_tail[2] = {"dry", "12x"};
    TEST_ASSERT_FALSE(step_read(s_tail, 2u));
    static const char *const s_past[2] = {"rounds", "4294967296"};
    TEST_ASSERT_FALSE(step_read(s_past, 2u));
    static const char *const s_most[2] = {"rounds", "4294967295"};
    TEST_ASSERT_TRUE(step_read(s_most, 2u));
    TEST_ASSERT_EQUAL_UINT(4294967295u, s_step.rounds);
}

// ---- what the passes share ----
//
// Stand-ins take the run's writer, the crystal, the run's carried files, the printer and the processes. Each stand-in
// is a step by a name, and the step named in s_refused fails. The tree of the case and its paths stay the tree's own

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

// The step that fails, EMBED_NULL for none. Then the text that the run's writer holds, whether the tree has a crystal,
// and the output of the service controller
static const char *s_refused;
static const char *s_held;
static unsigned long long s_held_size;
static int s_crystal;
static const char *s_output;
// the files that the run carried and their count
static char s_carried[4096];
static unsigned int s_carried_count;

// the step `step` taken: whether it fails
static int refused(const char *step)
{
    called(step);
    return (s_refused != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = step, .other = s_refused, .cap = 64u});
}

static int latest_given(const QueryCountNameCtx *args)
{
    *args->bytes_u8s = (const unsigned char *)s_held;
    *args->size_pointer = s_held_size;
    return !refused("latest");
}

// the text that the writer keeps, in a cell of the pool as the writer gives it
static char *read_alloc_given(const QueryCountNameCtx *args)
{
    if (refused("read"))
    {
        return EMBED_NULL;
    }
    char *const cell = g_platform_guard->persistent_buf_alloc(s_held_size + 1u, g_query_owner);
    memor.cpy(&(MemoriaCfg){.dst = cell, .src = s_held, .bytes = (embed_word)s_held_size});
    *args->size_pointer = s_held_size;
    return cell;
}

static int crystal_given(const QueryCapacityRootCtx *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->program, .src = "crystal", .cap = args->capacity});
    return s_crystal;
}

static int relay_given(const QueryCountFolderCtx *args)
{
    called((args->crystal != EMBED_NULL) ? "with-crystal" : "no-crystal");
    VerbaLinea line = {s_carried, EMBED_SIZEOF(s_carried), 0ULL};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(&line, (at == 0u) ? "" : " ");
        mmgr_line_put(&line, args->files[at]);
    }
    (void)mmgr_line_finish(&line);
    s_carried_count = args->count;
    return !refused("relay");
}

static void print_given(const QueryTextCtx *args)
{
    called(args->text);
}

static int start_given(const QueryStartedCtx *args)
{
    (void)args;
    return !refused("start");
}

// the output of the service controller, given in pieces of five bytes
static unsigned long long s_read_at;

static unsigned long long piece_given(const QueryProcessPieceCtx *args)
{
    const unsigned long long left = CLI_UNITY_LENGTH(s_output) - s_read_at;
    const unsigned long long piece = (left < 5ULL) ? left : 5ULL;
    memor.cpy(&(MemoriaCfg){.dst = args->piece, .src = s_output + s_read_at, .bytes = (embed_word)piece});
    s_read_at += piece;
    return piece;
}

static long long wait_given(const QueryProcessCtx *args)
{
    (void)args;
    called("wait");
    return 0LL;
}

static const QueryCountNameNs s_test_writer = {.writer_latest = latest_given, .writer_read_alloc = read_alloc_given};
static const QueryCapacityRootNs s_test_crystal = {.crystal = crystal_given};
static const QueryCountFolderNs s_test_relay = {.run_output_relay = relay_given};
static const QueryTextNsTable s_test_print = {.print = print_given};
static const QueryStartedNs s_test_start = {.process_start = start_given};
static const QueryProcessPieceNs s_test_piece = {.process_read = piece_given};
static const QueryProcessNs s_test_wait = {.process_wait = wait_given};

// the source compiled here, with the test's steps
#define query_count_name_internal s_test_writer
#define query_capacity_root_internal s_test_crystal
#define query_count_folder_internal s_test_relay
#define query_text_internal s_test_print
#define query_started_internal s_test_start
#define query_process_piece_internal s_test_piece
#define query_process_internal s_test_wait
#include "includes/compute/learn/learn.c"
#undef query_count_name_internal
#undef query_capacity_root_internal
#undef query_count_folder_internal
#undef query_text_internal
#undef query_started_internal
#undef query_process_piece_internal
#undef query_process_internal

// the tree of the case, its context and its run
static char s_root[QUERY_PATH_MAX_LEN];
static QueryContext s_context;
static QueryRun s_run;

static void learn_set_up(void)
{
    s_calls[0] = '\0';
    s_refused = EMBED_NULL;
    s_held = "";
    s_held_size = 0ULL;
    s_crystal = 1;
    s_output = "";
    s_read_at = 0ULL;
    s_carried[0] = '\0';
    s_carried_count = 0u;
    cli_unity_folder("learn", s_root);
    memor.set(&(MemoriaCfg){.dst = &s_context, .val = 0, .bytes = EMBED_SIZEOF(s_context)});
    s_context.root = s_root;
    memor.set(&(MemoriaCfg){.dst = &s_run, .val = 0, .bytes = EMBED_SIZEOF(s_run)});
}

// `text` kept by the run's writer
static void held(const char *text)
{
    s_held = text;
    s_held_size = CLI_UNITY_LENGTH(text);
}

// the lines that are not blank in the run's file
static unsigned int lines(void)
{
    return EMBED_CALL(query_learn_internal.lines, QueryLearnCtx, .run = &s_run, .name = "forms.txt");
}

void test_a_runs_lines_are_those_that_are_not_blank(void)
{
    held("a\n\n \t\r\nb c\nlast");
    TEST_ASSERT_EQUAL_UINT(3u, lines());
    held("");
    TEST_ASSERT_EQUAL_UINT(0u, lines());
    held("a\n");
    s_refused = "latest";
    TEST_ASSERT_EQUAL_UINT(0u, lines());
}

// the run's files carried from the learn's folder: whether the run took them
static int files_added(int lessons)
{
    char why[64];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    return EMBED_CALL(query_learn_err_msg_internal.files_add, QueryLearnErrMsgCtx, .err_msg = &err_msg,
                      .context = &s_context, .run_out = &s_run, .lessons = lessons);
}

void test_a_pass_carries_its_forms_and_with_its_lessons_the_overseer(void)
{
    char expected[3 * QUERY_PATH_MAX_LEN];
    VerbaLinea line = {expected, EMBED_SIZEOF(expected), 0ULL};
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/" QUERY_LEARN_WORK "/forms_work.txt ");
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/" QUERY_LEARN_WORK "/forms.txt");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_TRUE(files_added(0));
    TEST_ASSERT_EQUAL_UINT(2u, s_carried_count);
    TEST_ASSERT_EQUAL_STRING(expected, s_carried);
    TEST_ASSERT_TRUE(called_any(" with-crystal relay"));
    s_crystal = 0;
    TEST_ASSERT_TRUE(files_added(1));
    TEST_ASSERT_EQUAL_UINT(3u, s_carried_count);
    CLI_TEST_ASSERT_CONTAINS("/forms.txt overseer.txt", s_carried);
    CLI_TEST_ASSERT_NOT_CONTAINS("faulted", s_carried);
    TEST_ASSERT_TRUE(called_any(" no-crystal relay"));
    s_refused = "relay";
    TEST_ASSERT_FALSE(files_added(1));
}

void test_the_teachers_words_name_the_part_its_files_and_the_writer(void)
{
    QueryFiles files;
    memor.set(&(MemoriaCfg){.dst = &files, .val = 0, .bytes = EMBED_SIZEOF(files)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = files.layout, .src = "L", .cap = EMBED_SIZEOF(files.layout)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = files.mnemonics, .src = "N", .cap = EMBED_SIZEOF(files.mnemonics)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = files.fields, .src = "F", .cap = EMBED_SIZEOF(files.fields)});
    EMBED_CALL(query_learn_words_words_internal.teacher_words, QueryLearnWordsWordsCtx, .words_words_pointer = &s_words,
               .machine = "M", .files = &files, .writer = "W");
    TEST_ASSERT_EQUAL_UINT(6u, s_words.count);
    static const char *const s_expected[6] = {"sm_86", "M", "L", "N", "F", "W"};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        TEST_ASSERT_EQUAL_STRING(s_expected[at], s_words.word_text[at]);
    }
}

static void verdicts_printed(void)
{
    EMBED_CALL(query_learn_run_internal.verdicts_print, QueryLearnRunCtx, .run = &s_run, .context = &s_context);
}

void test_the_gates_verdicts_are_counted_and_printed_in_their_order(void)
{
    held("round 1\n"
         "  q3 the gate: refused, decode   \n"
         "short\n"
         "q1 the gate: passed\n"
         "q2 the gate: passed\n"
         "q4 the gate: Refused Upper\n"
         "q5 the gate: an end");
    verdicts_printed();
    // a verdict ends at its first character that is not lower case, a space, a comma or a colon
    TEST_ASSERT_EQUAL_STRING(" read       1 the gate:       1 the gate: an end       2 the gate: passed       1 the "
                             "gate: refused, decode",
                             s_calls);
}

void test_a_verdict_past_its_room_is_cut_at_127_bytes(void)
{
    static char s_text[160];
    VerbaLinea line = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    mmgr_line_put(&line, "the gate: ");
    for (unsigned int at = 0u; at < 130u; at += 1u)
    {
        mmgr_line_ch(&line, 'x');
    }
    (void)mmgr_line_finish(&line);
    held(s_text);
    verdicts_printed();
    // the count's seven columns, a space, and 127 bytes of the verdict
    TEST_ASSERT_EQUAL_UINT(CLI_UNITY_LENGTH(" read ") + 7u + 1u + 127u, CLI_UNITY_LENGTH(s_calls));
}

void test_no_dry_listing_prints_nothing(void)
{
    s_refused = "read";
    verdicts_printed();
    TEST_ASSERT_EQUAL_STRING(" read", s_calls);
}

void test_verdicts_past_the_lists_room_are_not_counted(void)
{
    // 257 verdicts, each its own: "the gate: " and three letters
    static char s_text[257u * 20u];
    VerbaLinea line = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    for (unsigned int at = 0u; at < 257u; at += 1u)
    {
        char word[4] = {(char)('a' + ((at / 26u / 26u) % 26u)), (char)('a' + ((at / 26u) % 26u)),
                        (char)('a' + (at % 26u)), '\0'};
        mmgr_line_put(&line, "the gate: ");
        mmgr_line_put(&line, word);
        mmgr_line_ch(&line, '\n');
    }
    (void)mmgr_line_finish(&line);
    held(s_text);
    verdicts_printed();
    // the first 256 in their order, and the last not among them
    TEST_ASSERT_TRUE(called_any("       1 the gate: aaa "));
    TEST_ASSERT_TRUE(called_any("       1 the gate: ajv"));
    TEST_ASSERT_FALSE(called_any("the gate: ajw"));
}

void test_the_bar0_driver_runs_where_the_controller_says_running(void)
{
    s_output = "SERVICE_NAME: x\n        STATE              : 4  RUNNING\n";
    TEST_ASSERT_TRUE(query_bar0_driver_runs());
    TEST_ASSERT_TRUE(called_any(" start wait"));
    learn_set_up();
    s_output = "STATE : 1  STOPPED\n";
    TEST_ASSERT_FALSE(query_bar0_driver_runs());
    learn_set_up();
    s_refused = "start";
    TEST_ASSERT_FALSE(query_bar0_driver_runs());
    TEST_ASSERT_FALSE(called_any("wait"));
}
