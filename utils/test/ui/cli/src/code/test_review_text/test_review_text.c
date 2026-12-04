// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_review_text.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/review_text.c
#include "ui/cli/src/code/review_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliReview s_review;

// `text` with the whitespace at either end left off, asserted against `required`
static void assert_trimmed(const char *text, const char *required)
{
    const char *at = text;
    unsigned long long length = CLI_UNITY_LENGTH(text);
    EMBED_CALL(cli_review_text_length_type_internal.trim, CliReviewTextLengthTypeCtx, .review = &s_review,
               .text_pointer = &at, .length_pointer = &length);
    CLI_TEST_ASSERT_TEXT(required, at, length);
}

// the lines that `one` and `other` contain alike, and the lines of the longer, asserted
static void assert_shared(const char *one, const char *other, unsigned long long same, unsigned long long longest)
{
    unsigned long long got_same = 9ULL;
    unsigned long long got_longest = 9ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_review_one_internal.share, CliReviewOneCtx, .review = &s_review, .one = one,
                                .other = other, .same = &got_same, .longest = &got_longest));
    TEST_ASSERT_EQUAL_UINT64(same, got_same);
    TEST_ASSERT_EQUAL_UINT64(longest, got_longest);
}

// whether `text` calls `name`
static int calls(const char *text, const char *name)
{
    return EMBED_CALL(cli_review_internal.calls, CliReviewCtx, .review = &s_review, .text = text, .name = name);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_text_is_trimmed_of_the_whitespace_at_either_end(void)
{
    assert_trimmed("  \t a b \r\n", "a b");
    assert_trimmed("ab", "ab");
}

void test_a_text_of_whitespace_alone_trims_to_none(void)
{
    assert_trimmed(" \t\n ", "");
    assert_trimmed("", "");
}

void test_a_text_with_a_character_past_ascii_keeps_it_whole(void)
{
    assert_trimmed(" \xc3\xa9t\xc3\xa9 ", "\xc3\xa9t\xc3\xa9");
}

void test_two_texts_share_the_lines_that_they_contain_alike(void)
{
    assert_shared("a\nb\nc", "  c\nb\nz\nw", 2ULL, 4ULL);
}

void test_a_line_of_one_text_matches_one_line_of_the_other_alone(void)
{
    assert_shared("a\na", "a\na\na", 2ULL, 3ULL);
}

void test_a_carriage_return_before_a_newline_is_no_part_of_a_line(void)
{
    assert_shared("a\r\nb\r\n", "a\nb\n", 2ULL, 2ULL);
}

// the cells that fill the temporary tier, and their count
static void *s_filled[1u << 16u];
static unsigned int s_fills;

// the temporary tier filled: cells taken, each half the size of the last that it refused, down to one word
static void pool_filled(void)
{
    s_fills = 0u;
    for (unsigned long long size = 1ULL << 32u; (size >= 8ULL) && (s_fills < (1u << 16u));)
    {
        void *const cell = g_platform_guard->temporary_buf_alloc(size, g_cli_review_owner);
        if (cell == NULL)
        {
            size /= 2ULL;
            continue;
        }
        s_filled[s_fills] = cell;
        s_fills += 1u;
    }
}

// each cell that filled the temporary tier given back
static void pool_emptied(void)
{
    for (unsigned int at = 0u; at < s_fills; at += 1u)
    {
        g_platform_guard->persistent_buf_release(s_filled[at], g_cli_review_owner);
    }
    s_fills = 0u;
}

void test_a_share_whose_cell_the_pool_refuses_fails(void)
{
    unsigned long long same = 9ULL;
    unsigned long long longest = 9ULL;
    pool_filled();
    const int shared = EMBED_CALL(cli_review_one_internal.share, CliReviewOneCtx, .review = &s_review, .one = "a\nb",
                                  .other = "a", .same = &same, .longest = &longest);
    pool_emptied();
    TEST_ASSERT_FALSE(shared);
    assert_shared("a\nb", "a", 1ULL, 2ULL);
}

void test_the_longer_text_counts_the_lines_of_either_order(void)
{
    assert_shared("a\nb\nc", "a", 1ULL, 3ULL);
}

void test_two_texts_of_no_lines_contain_all_alike(void)
{
    assert_shared("", "", 1ULL, 1ULL);
}

void test_a_text_calls_a_name_before_an_opening_parenthesis(void)
{
    TEST_ASSERT_TRUE(calls("return one()", "one"));
    TEST_ASSERT_TRUE(calls("one ( 2 )", "one"));
}

void test_a_name_inside_a_longer_name_is_no_call(void)
{
    TEST_ASSERT_FALSE(calls("return someone()", "one"));
    TEST_ASSERT_FALSE(calls("return one_more()", "one"));
}

void test_a_later_place_of_the_name_is_a_call_where_the_first_is_not(void)
{
    TEST_ASSERT_TRUE(calls("someone() + one()", "one"));
}

void test_a_name_with_no_parenthesis_after_it_is_no_call(void)
{
    TEST_ASSERT_FALSE(calls("x = one", "one"));
    TEST_ASSERT_FALSE(calls("one", "one"));
    TEST_ASSERT_FALSE(calls("other()", "one"));
}

void test_a_name_after_a_character_past_ascii_reads_that_character_whole(void)
{
    TEST_ASSERT_FALSE(calls("\xc3\xa9one()", "one"));
    TEST_ASSERT_TRUE(calls("\xe2\x80\x94one()", "one"));
}

void test_an_empty_name_is_no_call(void)
{
    TEST_ASSERT_FALSE(calls("()", ""));
}
