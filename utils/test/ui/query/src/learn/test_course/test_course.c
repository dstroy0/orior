// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_course.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/compute/learn/course.c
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
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_root[QUERY_PATH_MAX_LEN];

static int s_ready;

static char s_error[1024];

void setUp(void)
{
    char found[PATH_MAX_LEN];
    cli_unity_begun();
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

void test_the_steps_run_the_protocol_in_order(void)
{
    char names[512];
    VerbaLinea line = {names, EMBED_SIZEOF(names), 0ULL};
    EMBED_CALL(learn_loops.names_join, QueryLoopsCfg, .line = &line);
    CLI_TEST_ASSERT_TEXT(
        "vendor tables, discover, turns, registers, write krs, stick engine, pairs stick, pairs past, costs, "
        "write krs",
        names, line.at);
}

void test_the_course_starts_at_the_first_step_where_none_is_named(void)
{
    unsigned int first = 9u;
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(query_loops_err_msg_words_count.course_from, QueryLoopsErrMsgWordsCountCfg,
                                .words = EMBED_NULL, .count = 0u, .first = &first, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_UINT(0u, first);
}

void test_the_course_starts_at_a_step_by_its_name(void)
{
    static const char *const s_costs[2] = {"--from", "costs"};
    unsigned int first = 9u;
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(query_loops_err_msg_words_count.course_from, QueryLoopsErrMsgWordsCountCfg,
                                .words = s_costs, .count = 2u, .first = &first, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_UINT(8u, first);
}

void test_a_name_two_steps_share_names_the_first(void)
{
    static const char *const s_krs[2] = {"--from", "write krs"};
    unsigned int first = 9u;
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(query_loops_err_msg_words_count.course_from, QueryLoopsErrMsgWordsCountCfg,
                                .words = s_krs, .count = 2u, .first = &first, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_UINT(4u, first);
}

void test_a_from_flag_with_no_name_is_refused(void)
{
    static const char *const s_bare[1] = {"--from"};
    unsigned int first = 9u;
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(query_loops_err_msg_words_count.course_from, QueryLoopsErrMsgWordsCountCfg,
                                 .words = s_bare, .count = 1u, .first = &first, .err_msg = &err_msg));
}

void test_a_from_name_no_step_has_is_refused(void)
{
    static const char *const s_fly[2] = {"--from", "fly"};
    unsigned int first = 9u;
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(query_loops_err_msg_words_count.course_from, QueryLoopsErrMsgWordsCountCfg,
                                 .words = s_fly, .count = 2u, .first = &first, .err_msg = &err_msg));
    (void)mmgr_line_finish(&err_msg);
    CLI_TEST_ASSERT_CONTAINS("no step of the course is fly", s_error);
}

void test_words_before_the_from_flag_are_passed_over(void)
{
    static const char *const s_words[3] = {"x", "--from", "costs"};
    unsigned int first = 9u;
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(query_loops_err_msg_words_count.course_from, QueryLoopsErrMsgWordsCountCfg,
                                .words = s_words, .count = 3u, .first = &first, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_UINT(8u, first);
}

// ---- the course's run ----
//
// Stand-ins take the steps' loops, the course's run, the run's writer and the printer. Each stand-in is a step by a
// name, and the step named in s_refused fails

// the steps taken, each a word after a space
static char s_calls[4096];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// The step that fails, EMBED_NULL for none. Then the word of the loop that ends with a code, and that code
static const char *s_refused;
static const char *s_coded;
static int s_code;
// the run that each loop found open, the last of them
static char s_open_seen[QUERY_PATH_MAX_LEN];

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

// a step's loop by its word: -1 where it is the step that fails, its code where it ends with one, else 0
static int loop_given(const QueryLoopCfg *args)
{
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_open_seen, .src = args->context->open, .cap = EMBED_SIZEOF(s_open_seen)});
    if (refused(args->words[0], args->err_msg))
    {
        return -1;
    }
    return ((s_coded != EMBED_NULL) &&
            cellul.eq(&(CatenaFinitaCfg){.src = args->words[0], .other = s_coded, .cap = 64u}))
               ? s_code
               : 0;
}

static int start_given(const QueryLoopsContextRunCfg *args)
{
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = args->run_out->writer.qry, .src = "runs/course.qry", .cap = QUERY_PATH_MAX_LEN});
    return !refused("start", args->err_msg);
}

static int end_given(const QueryLoopsContextRunCfg *args)
{
    return !refused("end", args->err_msg);
}

static int join_given(const QueryErrMsgWriterCtx *args)
{
    (void)args;
    return 1;
}

static void print_given(const QueryTextCtx *args)
{
    called("|");
    called(args->text);
}

static const QueryLoopsContextRunNs s_test_run = {.context_start = start_given, .context_end = end_given};
static const QueryErrMsgWriterNs s_test_join = {.writer_join = join_given};
static const QueryTextNsTable s_test_print = {.print = print_given};

// the source compiled here, with the test's loops and steps
#define query_tables_run loop_given
#define query_learn_run loop_given
#define query_write_run loop_given
#define query_stick_run loop_given
#define query_pairs_run loop_given
#define query_loops_context_run s_test_run
#define query_err_msg_writer_internal s_test_join
#define query_text_internal s_test_print
#include "includes/compute/learn/course.c"
#undef query_tables_run
#undef query_learn_run
#undef query_write_run
#undef query_stick_run
#undef query_pairs_run
#undef query_loops_context_run
#undef query_err_msg_writer_internal
#undef query_text_internal

// the course's context, opened on a run of the caller's, and why a call failed
static QueryContext s_context;
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

static void course_set_up(void)
{
    s_calls[0] = '\0';
    s_refused = EMBED_NULL;
    s_coded = EMBED_NULL;
    s_code = 0;
    s_open_seen[0] = '\0';
    memor.set(&(MemoriaCfg){.dst = &s_context, .val = 0, .bytes = EMBED_SIZEOF(s_context)});
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_context.open, .src = "caller.qry", .cap = EMBED_SIZEOF(s_context.open)});
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

// the course run with `count` `words`: the code it answers
static int course(const char *const *words, unsigned int count)
{
    course_set_up();
    return query_course_run(&(QueryLoopCfg){.context = &s_context, .words = words, .count = count, .err_msg = &s_err});
}

void test_the_course_runs_every_step_in_its_own_run_and_says_it_ended(void)
{
    TEST_ASSERT_EQUAL_INT(0, course(EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(
        " start | course: 10 steps: vendor tables, discover, turns, registers, write krs, stick "
        "engine, pairs stick, pairs past, costs, write krs | course: step 1 of 10: vendor tables "
        "sm_86 | course: step 2 of 10: discover discover | course: step 3 of 10: turns turns | "
        "course: step 4 of 10: registers registers | course: step 5 of 10: write krs krs | course: "
        "step 6 of 10: stick engine engine | course: step 7 of 10: pairs stick stick | course: "
        "step 8 of 10: pairs past past | course: step 9 of 10: costs costs | course: step 10 of "
        "10: write krs krs | course: ended, 10 steps end",
        s_calls);
    // every step ran in the course's run, and the caller's run is open again after it
    TEST_ASSERT_EQUAL_STRING("runs/course.qry", s_open_seen);
    TEST_ASSERT_EQUAL_STRING("caller.qry", s_context.open);
}

void test_the_course_starts_at_the_step_named(void)
{
    static const char *const s_words[2] = {"--from", "costs"};
    TEST_ASSERT_EQUAL_INT(0, course(s_words, 2u));
    CLI_TEST_ASSERT_CONTAINS("| course: step 9 of 10: costs costs | course: step 10 of 10", s_calls);
    TEST_ASSERT_NULL(cellul.find(&(CatenaFinitaCfg){
        .src = s_calls, .cap = EMBED_SIZEOF(s_calls), .other = "step 8 ", .other_cap = EMBED_SIZEOF("step 8 ")}));
}

void test_a_step_that_ends_with_a_code_stops_the_course_with_it(void)
{
    static const char *const s_words[2] = {"--from", "turns"};
    course_set_up();
    s_coded = "turns";
    s_code = 3;
    TEST_ASSERT_EQUAL_INT(
        3, query_course_run(&(QueryLoopCfg){.context = &s_context, .words = s_words, .count = 2u, .err_msg = &s_err}));
    CLI_TEST_ASSERT_CONTAINS("turns | course: stopped at step 3, turns, exit 3 end", s_calls);
    TEST_ASSERT_EQUAL_STRING("caller.qry", s_context.open);
}

void test_a_step_that_fails_stops_the_course_with_its_why(void)
{
    static const char *const s_words[2] = {"--from", "costs"};
    course_set_up();
    s_refused = "costs";
    TEST_ASSERT_EQUAL_INT(
        -1, query_course_run(&(QueryLoopCfg){.context = &s_context, .words = s_words, .count = 2u, .err_msg = &s_err}));
    CLI_TEST_ASSERT_CONTAINS("costs | course: stopped at step 9, costs: no costs end", s_calls);
    TEST_ASSERT_EQUAL_STRING("no costs", why_read());
}

void test_the_course_stops_where_its_words_or_its_run_fail(void)
{
    static const char *const s_fly[2] = {"--from", "fly"};
    TEST_ASSERT_EQUAL_INT(-1, course(s_fly, 2u));
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    course_set_up();
    s_refused = "start";
    TEST_ASSERT_EQUAL_INT(-1, query_course_run(&(QueryLoopCfg){
                                  .context = &s_context, .words = EMBED_NULL, .count = 0u, .err_msg = &s_err}));
    TEST_ASSERT_EQUAL_STRING(" start", s_calls);
    course_set_up();
    s_refused = "end";
    TEST_ASSERT_EQUAL_INT(-1, query_course_run(&(QueryLoopCfg){
                                  .context = &s_context, .words = EMBED_NULL, .count = 0u, .err_msg = &s_err}));
    TEST_ASSERT_EQUAL_STRING("no end", why_read());
}
