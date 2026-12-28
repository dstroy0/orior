// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_utf8.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/base/includes/text/utf8/utf8.c
//
// The cases of utf8_whole hold it to the syntax of RFC 3629 section 4. They take each lead's second byte at both ends
// of its range and one past each end. They take a character that the size cuts, and a byte that continues none.
//
// The walks read the widest lane first, then a word, then the bytes left. Each case of a walk sizes its text from the
// build's lane and word. Thus each part finds a byte and finds none on any target
#include "text/utf8/utf8.h"
#include "unity.h"
#include "verbum_scrutor/verbum_scrutor.h"

void setUp(void)
{
}

void tearDown(void)
{
}

// the bytes of the well-formed character at `at` of the string literal `text_`, its size its bytes before the 0
#define WHOLE_AT(text_, at_)                                                                                           \
    EMBED_CALL(utf8_at.whole, Utf8AtCfg, .text = (text_), .at = (at_), .size = EMBED_SIZEOF(text_) - 1u)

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

// ---- a character, and the one before a place ----

// the character at `at` of the string literal `text_`, its bytes into `length`
#define CHARACTER_AT(text_, at_, length_)                                                                              \
    EMBED_CALL(utf8_at.character, Utf8AtCfg, .text = (text_), .at = (at_), .size = EMBED_SIZEOF(text_) - 1u,           \
               .length = (length_))

void test_a_character_takes_its_bytes_and_a_broken_one_reads_as_its_lead(void)
{
    unsigned long long length = 0ULL;
    TEST_ASSERT_EQUAL_HEX32(0x61u, CHARACTER_AT("a", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(1ULL, length);
    TEST_ASSERT_EQUAL_HEX32(0xe9u, CHARACTER_AT("\xc3\xa9", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(2ULL, length);
    TEST_ASSERT_EQUAL_HEX32(0x20acu, CHARACTER_AT("\xe2\x82\xac", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(3ULL, length);
    TEST_ASSERT_EQUAL_HEX32(0x1f600u, CHARACTER_AT("\xf0\x9f\x98\x80", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(4ULL, length);
    // a byte that continues, a character that the size cuts, and one that a byte breaks: each its lead alone
    TEST_ASSERT_EQUAL_HEX32(0x80u, CHARACTER_AT("\x80", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(1ULL, length);
    TEST_ASSERT_EQUAL_HEX32(0xe2u, CHARACTER_AT("\xe2\x82", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(1ULL, length);
    TEST_ASSERT_EQUAL_HEX32(0xe2u, CHARACTER_AT("\xe2"
                                                "A\xac",
                                                0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(1ULL, length);
}

void test_a_character_that_is_not_well_formed_reads_as_its_lead_alone(void)
{
    unsigned long long length = 0ULL;
    // leads that start no character: five- and six-byte forms that RFC 3629 took out, and 0xff
    TEST_ASSERT_EQUAL_HEX32(0xf8u, CHARACTER_AT("\xf8\x88\x80\x80\x80", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(1ULL, length);
    TEST_ASSERT_EQUAL_HEX32(0xffu, CHARACTER_AT("\xff\x80\x80\x80", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(1ULL, length);
    // forms longer than their shortest: the two-byte NUL and slash, and a three- and a four-byte form of small values
    TEST_ASSERT_EQUAL_HEX32(0xc0u, CHARACTER_AT("\xc0\x80", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(1ULL, length);
    TEST_ASSERT_EQUAL_HEX32(0xc1u, CHARACTER_AT("\xc1\xaf", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(1ULL, length);
    TEST_ASSERT_EQUAL_HEX32(0xe0u, CHARACTER_AT("\xe0\x80\xaf", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(1ULL, length);
    TEST_ASSERT_EQUAL_HEX32(0xf0u, CHARACTER_AT("\xf0\x80\x80\xaf", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(1ULL, length);
    // a surrogate, and code points past U+10FFFF from the lead 0xf4 and from 0xf5
    TEST_ASSERT_EQUAL_HEX32(0xedu, CHARACTER_AT("\xed\xa0\x80", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(1ULL, length);
    TEST_ASSERT_EQUAL_HEX32(0xf4u, CHARACTER_AT("\xf4\x90\x80\x80", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(1ULL, length);
    TEST_ASSERT_EQUAL_HEX32(0xf5u, CHARACTER_AT("\xf5\x80\x80\x80", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(1ULL, length);
    // the edges that stay well formed: U+0080, U+07FF, U+0800, U+D7FF, U+E000, U+10000 and U+10FFFF
    TEST_ASSERT_EQUAL_HEX32(0x80u, CHARACTER_AT("\xc2\x80", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(2ULL, length);
    TEST_ASSERT_EQUAL_HEX32(0x7ffu, CHARACTER_AT("\xdf\xbf", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(2ULL, length);
    TEST_ASSERT_EQUAL_HEX32(0x800u, CHARACTER_AT("\xe0\xa0\x80", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(3ULL, length);
    TEST_ASSERT_EQUAL_HEX32(0xd7ffu, CHARACTER_AT("\xed\x9f\xbf", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(3ULL, length);
    TEST_ASSERT_EQUAL_HEX32(0xe000u, CHARACTER_AT("\xee\x80\x80", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(3ULL, length);
    TEST_ASSERT_EQUAL_HEX32(0x10000u, CHARACTER_AT("\xf0\x90\x80\x80", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(4ULL, length);
    TEST_ASSERT_EQUAL_HEX32(0x10ffffu, CHARACTER_AT("\xf4\x8f\xbf\xbf", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(4ULL, length);
}

// the character that ends at `end` of `text`, its bytes into `length`
static unsigned int character_before(const char *text, unsigned long long end, unsigned long long *length)
{
    return EMBED_CALL(utf8_end.character_before, Utf8EndCfg, .text = text, .end = end, .length = length);
}

void test_the_character_before_a_place_takes_its_bytes_and_a_stray_byte_reads_alone(void)
{
    unsigned long long length = 0ULL;
    TEST_ASSERT_EQUAL_HEX32(0x1f600u, character_before("a\xf0\x9f\x98\x80", 5ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(4ULL, length);
    TEST_ASSERT_EQUAL_HEX32(0x61u, character_before("a\xf0\x9f\x98\x80", 1ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(1ULL, length);
    // a byte that continues no character before it, and a run of them longer than a character
    TEST_ASSERT_EQUAL_HEX32(0x80u, character_before("a\x80", 2ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(1ULL, length);
    TEST_ASSERT_EQUAL_HEX32(0x80u, character_before("\x80\x80\x80\x80\x80", 5ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(1ULL, length);
}

void test_the_character_before_the_start_is_none_and_before_a_broken_form_is_its_last_byte(void)
{
    unsigned long long length = 9ULL;
    // at the start no byte comes before, and the read reads no byte
    TEST_ASSERT_EQUAL_HEX32(0u, character_before("a", 0ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(0ULL, length);
    // an overlong form and a surrogate before the end each read as their last byte alone
    TEST_ASSERT_EQUAL_HEX32(0x80u, character_before("a\xc0\x80", 3ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(1ULL, length);
    TEST_ASSERT_EQUAL_HEX32(0x80u, character_before("\xed\xa0\x80", 3ULL, &length));
    TEST_ASSERT_EQUAL_UINT64(1ULL, length);
}

// ---- a set ----

void test_a_set_fills_a_word_with_each_byte_and_finds_the_lanes_of_a_word_that_hold_one(void)
{
    Utf8Set filled;
    EMBED_CALL(utf8_set_fill_table.fill, Utf8SetFillCfg, .filled_out = &filled, .set = "ab");
    TEST_ASSERT_EQUAL_UINT(2u, filled.count);
    TEST_ASSERT_EQUAL_HEX64(MMGR_SWAR_ONES * (embed_word)'b', filled.word_text[1]);
    // a word whose second byte is b, and one with neither byte
    embed_word loaded = 0u;
    ((unsigned char *)&loaded)[1] = (unsigned char)'b';
    TEST_ASSERT_NOT_EQUAL(0u, EMBED_CALL(utf8_word.in, Utf8WordCfg, .loaded = loaded, .filled = &filled));
    loaded = MMGR_SWAR_ONES * (embed_word)'z';
    TEST_ASSERT_EQUAL_HEX64(0u, EMBED_CALL(utf8_word.in, Utf8WordCfg, .loaded = loaded, .filled = &filled));
}

// ---- the walks ----

// A text of 'a', two lanes, then a word, then three bytes: its size, and its bytes with room past them
#define WALK_SIZE ((2u * EMBED_LANE_BYTES) + MMGR_SWAR_BYTES + 3u)
static char s_walked[WALK_SIZE + 1u];

// the places of the walked text in each part: the lanes, the word and the last bytes
#define IN_LANE 1u
#define IN_WORD ((2u * EMBED_LANE_BYTES) + 2u)
#define IN_TAIL ((2u * EMBED_LANE_BYTES) + MMGR_SWAR_BYTES + 1u)

// the walked text all 'a', with `byte` at `place` where `place` is inside it
static void walked_with(unsigned int place, char byte)
{
    for (unsigned int at = 0u; at < WALK_SIZE; at += 1u)
    {
        s_walked[at] = 'a';
    }
    s_walked[WALK_SIZE] = '\0';
    if (place < WALK_SIZE)
    {
        s_walked[place] = byte;
    }
}

// a walk `walk` of the walked text from `at` with the set `set`
static unsigned long long walked(unsigned long long (*walk)(const Utf8SetCfg *), unsigned long long at, const char *set)
{
    return walk(&(Utf8SetCfg){.text = s_walked, .at = at, .size = WALK_SIZE, .set = set});
}

void test_a_walk_forward_finds_a_byte_of_the_set_in_each_part_of_the_text(void)
{
    static const unsigned int s_places[3] = {IN_LANE, IN_WORD, IN_TAIL};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        walked_with(s_places[at], 'x');
        TEST_ASSERT_EQUAL_UINT64(s_places[at], walked(utf8_set.to_any, 0ULL, "yx"));
        TEST_ASSERT_EQUAL_UINT64(s_places[at], walked(utf8_set.end_any, 0ULL, "a"));
    }
    // none: the size, and a walk from the size or past it
    walked_with(WALK_SIZE, 'x');
    TEST_ASSERT_EQUAL_UINT64(WALK_SIZE, walked(utf8_set.to_any, 0ULL, "x"));
    TEST_ASSERT_EQUAL_UINT64(WALK_SIZE, walked(utf8_set.end_any, 0ULL, "a"));
    TEST_ASSERT_EQUAL_UINT64(WALK_SIZE + 2ULL, walked(utf8_set.to_any, WALK_SIZE + 2ULL, "a"));
    // a text that ends with its last word, with no bytes past it
    TEST_ASSERT_EQUAL_UINT64(WALK_SIZE - 3ULL, EMBED_CALL(utf8_set.to_any, Utf8SetCfg, .text = s_walked, .at = 0ULL,
                                                          .size = WALK_SIZE - 3u, .set = "x"));
    // an empty set holds no byte, and so each byte is one it does not hold
    TEST_ASSERT_EQUAL_UINT64(WALK_SIZE, walked(utf8_set.to_any, 0ULL, ""));
    TEST_ASSERT_EQUAL_UINT64(3ULL, walked(utf8_set.end_any, 3ULL, ""));
}

void test_a_walk_back_finds_the_last_byte_of_the_set_before_a_place_in_each_part(void)
{
    static const unsigned int s_places[3] = {IN_LANE, IN_WORD, IN_TAIL};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        walked_with(s_places[at], 'x');
        TEST_ASSERT_EQUAL_UINT64(s_places[at] + 1ULL, walked(utf8_set.back_any, WALK_SIZE, "x"));
        TEST_ASSERT_EQUAL_UINT64(s_places[at] + 1ULL, walked(utf8_set.back_end, WALK_SIZE, "a"));
    }
    // none: 0, from the end of the text and from its start
    walked_with(WALK_SIZE, 'x');
    TEST_ASSERT_EQUAL_UINT64(0ULL, walked(utf8_set.back_any, WALK_SIZE, "x"));
    TEST_ASSERT_EQUAL_UINT64(0ULL, walked(utf8_set.back_end, WALK_SIZE, "a"));
    TEST_ASSERT_EQUAL_UINT64(0ULL, walked(utf8_set.back_any, 0ULL, "a"));
}
