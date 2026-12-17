// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_review_texts.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/review_texts.c
#include "ui/cli/src/code/review_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliReview s_review;
static char s_text[64];

// `text` put in the files' texts: its place
static unsigned int text_put(const char *text)
{
    return EMBED_CALL(cli_review_text_length_internal.text_append, CliReviewTextLengthCtx, .review = &s_review,
                      .text = text, .length = CLI_UNITY_LENGTH(text));
}

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_review, .val = 0, .bytes = sizeof(s_review)});
    s_review.text = s_text;
    s_review.text_capacity = sizeof(s_text);
}

void tearDown(void)
{
}

void test_the_texts_go_one_after_another_each_with_a_zero_after_it(void)
{
    TEST_ASSERT_EQUAL_UINT(0u, text_put("abc"));
    TEST_ASSERT_EQUAL_UINT(4u, text_put("de"));
    TEST_ASSERT_EQUAL_UINT(7u, s_review.used);
    TEST_ASSERT_EQUAL_STRING("abc", s_text);
    TEST_ASSERT_EQUAL_STRING("de", s_text + 4);
}

void test_a_text_past_the_capacity_is_refused_and_the_texts_stay(void)
{
    s_review.text_capacity = 6ULL;
    TEST_ASSERT_EQUAL_UINT(0u, text_put("abc"));
    TEST_ASSERT_EQUAL_UINT(0u, text_put("de"));
    TEST_ASSERT_EQUAL_UINT(4u, s_review.used);
    TEST_ASSERT_EQUAL_UINT(4u, text_put("d"));
    TEST_ASSERT_EQUAL_UINT(6u, s_review.used);
}

void test_a_text_written_whole_is_added_after_the_texts_with_its_size(void)
{
    PlatformText line;
    unsigned int at = 99u;
    unsigned long long size = 99ULL;
    (void)text_put("x");
    platform_text_begun(&line, 32ULL, platform_place_g_cli_code_owner, PLATFORM_TIER_TEMPORARY);
    mmgr_line_put(&line.line, "hello");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_review_line_internal.text_add, CliReviewLineCtx, .review = &s_review, .line = &line,
                                .written = 1, .at = &at, .size = &size));
    TEST_ASSERT_EQUAL_UINT(2u, at);
    TEST_ASSERT_EQUAL_UINT64(5ULL, size);
    TEST_ASSERT_EQUAL_STRING("hello", s_text + at);
}

void test_a_text_that_was_not_written_adds_nothing_and_has_no_size(void)
{
    PlatformText line;
    unsigned int at = 99u;
    unsigned long long size = 99ULL;
    platform_text_begun(&line, 32ULL, platform_place_g_cli_code_owner, PLATFORM_TIER_TEMPORARY);
    mmgr_line_put(&line.line, "hello");
    TEST_ASSERT_FALSE(EMBED_CALL(cli_review_line_internal.text_add, CliReviewLineCtx, .review = &s_review,
                                 .line = &line, .written = 0, .at = &at, .size = &size));
    TEST_ASSERT_EQUAL_UINT(99u, at);
    TEST_ASSERT_EQUAL_UINT64(0ULL, size);
    TEST_ASSERT_EQUAL_UINT(0u, s_review.used);
}

void test_a_text_that_filled_its_line_adds_nothing(void)
{
    PlatformText line;
    unsigned int at = 99u;
    unsigned long long size = 99ULL;
    platform_text_begun(&line, 4ULL, platform_place_g_cli_code_owner, PLATFORM_TIER_TEMPORARY);
    mmgr_line_put(&line.line, "longer than four");
    TEST_ASSERT_FALSE(EMBED_CALL(cli_review_line_internal.text_add, CliReviewLineCtx, .review = &s_review,
                                 .line = &line, .written = 1, .at = &at, .size = &size));
    TEST_ASSERT_EQUAL_UINT64(0ULL, size);
}

void test_a_text_past_the_texts_capacity_adds_nothing(void)
{
    PlatformText line;
    unsigned int at = 99u;
    unsigned long long size = 99ULL;
    s_review.text_capacity = 3ULL;
    platform_text_begun(&line, 32ULL, platform_place_g_cli_code_owner, PLATFORM_TIER_TEMPORARY);
    mmgr_line_put(&line.line, "hello");
    TEST_ASSERT_FALSE(EMBED_CALL(cli_review_line_internal.text_add, CliReviewLineCtx, .review = &s_review,
                                 .line = &line, .written = 1, .at = &at, .size = &size));
    TEST_ASSERT_EQUAL_UINT64(0ULL, size);
}
