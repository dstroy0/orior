// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_learn.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/query/src/learn/learn.c
//
// Its cases come from the first suite test_query_learn.
//
// test_query_learn.c: the learn's passes and the measuring stick: files are passed with forward slashes, the carrier's
// words, the steps' words are read, the part's files are beside the bridge, paths given to the vendor are native on
// Windows and on Linux, and the stick is compiled again only where its text changed
#include "ui/query/src/learn/learn_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char *const s_turns[3] = {"turns", "--base", "a.cu"};

static const char *const s_dry[2] = {"dry", "2"};

static const char *const s_clock[3] = {"clock", "0", "4000"};

static QueryWords s_words;

static QueryLearnStep s_step;

static char s_error[512];

// the step's `count` words read into s_step: 1, or 0 where they are refused
static int step_read(const char *const *words, unsigned int count)
{
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    memor.set(&(MemoriaCfg){.dst = &s_step, .val = 0, .bytes = sizeof(s_step)});
    return EMBED_CALL(query_learn_words_internal.step_read, QueryLearnWordsCtx, .words = words, .count = count,
                      .step = &s_step, .err_msg = &err_msg);
}

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = sizeof(s_words)});
}

void tearDown(void)
{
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
    TEST_ASSERT_FALSE(step_read(NULL, 0u));
}
