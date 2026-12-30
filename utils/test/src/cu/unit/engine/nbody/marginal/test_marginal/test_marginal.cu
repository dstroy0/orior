// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_marginal.cu: the requests that marginal_run refuses. It refuses each of them before it takes a cell of the
// device, and it writes no sum. The suite thus runs with no device. The test marginal_paths holds the sums of the
// device to the sums of the host.
#include "engine/nbody/marginal/marginal_wrap.cu"
#include "memoria_operor/memoria_operor.h"
#include "unity.h"

#define MARGINAL_TEST_QUESTIONS 2u
#define MARGINAL_TEST_SOURCES 2u
#define MARGINAL_TEST_OPTIONS 3u
#define MARGINAL_TEST_QUESTION_WORDS (MARGINAL_TEST_QUESTIONS * MARGINAL_SUMS * MARGINAL_LIMBS)
#define MARGINAL_TEST_OPTION_WORDS (MARGINAL_TEST_OPTIONS * MARGINAL_LIMBS)

static MarginalQuestion s_questions[MARGINAL_TEST_QUESTIONS];
static MarginalSource s_sources[MARGINAL_TEST_SOURCES];
static MarginalOption s_options[MARGINAL_TEST_OPTIONS];
static unsigned int s_question_sums[MARGINAL_TEST_QUESTION_WORDS];
static unsigned int s_option_sums[MARGINAL_TEST_OPTION_WORDS];
static MarginalRequest s_request;

// the request goes back with an error, and each sum has the bytes that the test gave it
static void refused(void)
{
    TEST_ASSERT_EQUAL_INT64(MARGINAL_ERROR, marginal_run(&s_request));
    TEST_ASSERT_EACH_EQUAL_HEX32(0x5a5a5a5au, s_question_sums, MARGINAL_TEST_QUESTION_WORDS);
    TEST_ASSERT_EACH_EQUAL_HEX32(0x5a5a5a5au, s_option_sums, MARGINAL_TEST_OPTION_WORDS);
}

// two questions that the call accepts: source 0 has two options, and source 1 has one
void setUp(void)
{
    s_questions[0] = {0u, 2u};
    s_questions[1] = {1u, 1u};
    s_sources[0] = {0u, 2u, 1u};
    s_sources[1] = {2u, 1u, 1u};
    s_options[0] = {0u, 3u};
    s_options[1] = {1u, 5u};
    s_options[2] = {0u, 7u};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_question_sums, .bytes = EMBED_SIZEOF(s_question_sums), .val = 0x5a);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_option_sums, .bytes = EMBED_SIZEOF(s_option_sums), .val = 0x5a);
    s_request = {s_questions, MARGINAL_TEST_QUESTIONS, s_sources,       MARGINAL_TEST_SOURCES,
                 s_options,   MARGINAL_TEST_OPTIONS,   s_question_sums, s_option_sums};
}

void tearDown(void)
{
}

void test_the_questions_of_the_suite_are_good_as_they_stand(void)
{
    TEST_ASSERT_EQUAL_INT64(6, marginal_arrangements(&s_request, &s_questions[0]));
    TEST_ASSERT_EQUAL_INT64(2, marginal_arrangements(&s_request, &s_questions[1]));
}

void test_no_request_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT64(MARGINAL_ERROR, marginal_run(EMBED_NULL));
}

void test_a_request_with_no_questions_is_refused(void)
{
    s_request.questions = EMBED_NULL;
    refused();
}

void test_a_request_with_no_sources_is_refused(void)
{
    s_request.sources = EMBED_NULL;
    refused();
}

void test_a_request_with_no_options_is_refused(void)
{
    s_request.options = EMBED_NULL;
    refused();
}

void test_a_request_with_no_place_for_a_sum_is_refused(void)
{
    s_request.question_sums = EMBED_NULL;
    refused();
    s_request.question_sums = s_question_sums;
    s_request.option_sums = EMBED_NULL;
    refused();
}

void test_one_bad_question_refuses_the_whole_request(void)
{
    s_questions[1].sources = 0u;
    refused();
}

void test_a_question_past_the_last_source_is_refused(void)
{
    s_questions[1].source_first = MARGINAL_TEST_SOURCES;
    refused();
}

void test_a_source_past_the_last_option_is_refused(void)
{
    s_sources[1].options = 2u;
    refused();
}

void test_an_option_past_the_last_target_is_refused(void)
{
    s_options[2].target = MARGINAL_TARGETS_MAX;
    refused();
}
