// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_utf8.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/utf8/utf8.c
//
// The cases of utf8_whole hold it to the syntax of RFC 3629 section 4. They take each lead's second byte at both ends
// of its range and one past each end. They take a character that the size cuts, and a byte that continues none
#include "includes/utf8/utf8.h"
#include "unity.h"

void setUp(void)
{
}

void tearDown(void)
{
}

// the bytes of the well-formed character at `at` of the string literal `text_`, its size its bytes before the 0
#define WHOLE_AT(text_, at_)                                                                                           \
    EMBED_CALL(utf8_at.whole, Utf8AtCfg, .text = (text_), .at = (at_), .size = sizeof(text_) - 1u)

void test_whole_takes_ascii_and_two_byte_characters(void)
{
    TEST_ASSERT_EQUAL_UINT64(1ULL, WHOLE_AT("a", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(1ULL, WHOLE_AT("\x7f", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(2ULL, WHOLE_AT("\xc2\x80", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(2ULL, WHOLE_AT("\xdf\xbf", 0ULL));
    // C0 and C1 lead only the overlong forms of ASCII
    TEST_ASSERT_EQUAL_UINT64(0ULL, WHOLE_AT("\xc0\x80", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, WHOLE_AT("\xc1\xbf", 0ULL));
}

void test_whole_holds_the_second_byte_of_three_byte_characters_to_its_range(void)
{
    TEST_ASSERT_EQUAL_UINT64(0ULL, WHOLE_AT("\xe0\x9f\xbf", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(3ULL, WHOLE_AT("\xe0\xa0\x80", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(3ULL, WHOLE_AT("\xe1\x80\x80", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(3ULL, WHOLE_AT("\xed\x9f\xbf", 0ULL));
    // ED A0 to ED BF give the surrogates, which are no characters
    TEST_ASSERT_EQUAL_UINT64(0ULL, WHOLE_AT("\xed\xa0\x80", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, WHOLE_AT("\xed\xbf\xbf", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(3ULL, WHOLE_AT("\xee\x80\x80", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(3ULL, WHOLE_AT("\xef\xbf\xbd", 0ULL));
}

void test_whole_holds_the_second_byte_of_four_byte_characters_to_its_range(void)
{
    TEST_ASSERT_EQUAL_UINT64(0ULL, WHOLE_AT("\xf0\x8f\xbf\xbf", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(4ULL, WHOLE_AT("\xf0\x90\x80\x80", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(4ULL, WHOLE_AT("\xf3\xbf\xbf\xbf", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(4ULL, WHOLE_AT("\xf4\x8f\xbf\xbf", 0ULL));
    // F4 90 and up, and F5 and up, give code points past U+10FFFF
    TEST_ASSERT_EQUAL_UINT64(0ULL, WHOLE_AT("\xf4\x90\x80\x80", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, WHOLE_AT("\xf5\x80\x80\x80", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, WHOLE_AT("\xff", 0ULL));
}

void test_whole_takes_no_character_cut_short_or_broken(void)
{
    TEST_ASSERT_EQUAL_UINT64(0ULL, WHOLE_AT("\x80", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, WHOLE_AT("\xc3", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, WHOLE_AT("\xf1\x80\x80", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, WHOLE_AT("\xc3"
                                            "A",
                                            0ULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, WHOLE_AT("\xe1\x80"
                                            "A",
                                            0ULL));
    TEST_ASSERT_EQUAL_UINT64(2ULL, WHOLE_AT("a\xc3\xa9", 1ULL));
    // the size bounds the read, not the bytes past it
    TEST_ASSERT_EQUAL_UINT64(0ULL, EMBED_CALL(utf8_at.whole, Utf8AtCfg, .text = "a\xc3\xa9", .at = 1ULL, .size = 2ULL));
}
