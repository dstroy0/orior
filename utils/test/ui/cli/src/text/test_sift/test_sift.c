// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_sift.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/text/sift.c
//
// Its cases come from the first suite test_sift.
//
// test_sift.c: the byte search: the sift finds what the plain comparison finds on flat, skewed and repeating texts, a
// search without case finds each character in either case and only characters fold, a needle at the ends and in the
// middle of a long text is found once each, and empty and too long needles are found nowhere
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/text/sift.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the max offsets a search records, and the bytes of the long text
#define SIFT_FOUND (1u << 14u)

#define SIFT_LONG ((2u << 20u) + 100u)

static const char s_long_needle[] = "across the text";

static unsigned char s_texts[6][6000];

static unsigned long long s_lengths[6];

static unsigned long long s_found[SIFT_FOUND];

static unsigned long long s_found_count;

static unsigned long long s_every[SIFT_FOUND];

static unsigned long long s_every_count;

static unsigned char s_long[SIFT_LONG];

// a found offset recorded
static void offset_recorded(const EachAtCfg *args)
{
    if (s_found_count < SIFT_FOUND)
    {
        s_found[s_found_count] = args->at;
    }
    s_found_count += 1ULL;
}

// `byte` as a search without case reads it where `fold` is set: a capital to its small character
static unsigned char folded(unsigned char byte, int fold)
{
    // Explicit cast reads the byte as its code point
    return (fold && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)byte}))
               ? (unsigned char)(byte | 0x20u)
               : byte;
}

// the sift finds where the needle is, by comparing at every alignment
static void assert_sift_agrees(const unsigned char *text, unsigned long long length, const unsigned char *needle,
                               unsigned long long needle_length, int fold)
{
    s_found_count = 0ULL;
    (void)EMBED_CALL(sift_length_table.find_all, SiftLengthCfg, .text = text, .length = length, .needle = needle,
                     .needle_length = needle_length, .fold = fold, .found = offset_recorded, .context = EMBED_NULL);
    s_every_count = 0ULL;
    for (unsigned long long at = 0ULL; (needle_length > 0ULL) && (at + needle_length <= length); at += 1ULL)
    {
        unsigned long long same = 0ULL;
        while ((same < needle_length) && (folded(text[at + same], fold) == folded(needle[same], fold)))
        {
            same += 1ULL;
        }
        if ((same == needle_length) && (s_every_count < SIFT_FOUND))
        {
            s_every[s_every_count] = at;
            s_every_count += 1ULL;
        }
    }
    TEST_ASSERT_EQUAL_UINT64(s_every_count, s_found_count);
    if (s_every_count > 0ULL)
    {
        TEST_ASSERT_EQUAL_MEMORY(s_every, s_found, s_every_count * EMBED_SIZEOF(s_every[0]));
    }
}

// `length` bytes from a small generator, over `alphabet` symbols from `base`, into `out`
static void bytes_generated(unsigned char *out, unsigned long long length, unsigned int alphabet, unsigned char base,
                            unsigned long long seed)
{
    unsigned long long state = seed;
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        // a symbol is below the alphabet, a few dozen at max
        out[at] = (unsigned char)(base + (unsigned char)((state >> 33u) % alphabet));
    }
}

// the long text of four needles: one first, two in the middle and one last
static void long_text_written(void)
{
    const unsigned long long length = EMBED_SIZEOF(s_long);
    const unsigned long long needle_length = EMBED_SIZEOF(s_long_needle) - 1u;
    memor.set(&(MemoriaCfg){.dst = s_long, .val = '.', .bytes = length});
    const unsigned long long positions[4] = {(1u << 20u) - 7u, (2u << 20u) - 3u, 0u, length - needle_length};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_long + positions[at], .src = s_long_needle, .bytes = needle_length});
    }
}

// the mixed-case fifty lines in the first text: their length
static unsigned long long case_text_written(void)
{
    for (unsigned int at = 0u; at < 50u; at += 1u)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_texts[0] + 33u * at, .src = "Fox fox FOX fOx f@x F`X fox\n", .bytes = 28u});
    }
    return 33ULL * 50ULL;
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_the_sift_finds_what_the_plain_comparison_finds(void)
{
    static const unsigned long long s_needles[8][2] = {{10u, 1u},   {100u, 2u},   {200u, 3u}, {300u, 5u},
                                                       {1000u, 8u}, {2000u, 17u}, {40u, 33u}, {3000u, 64u}};
    static const unsigned long long s_text_lengths[6] = {5000u, 5000u, 5000u, 5000u, 5280u, 5000u};
    bytes_generated(s_texts[0], 5000ULL, 4u, 'a', 1ULL);
    bytes_generated(s_texts[1], 5000ULL, 26u, 'a', 2ULL);
    bytes_generated(s_texts[2], 5000ULL, 2u, 'x', 3ULL);
    for (unsigned int at = 0u; at < 2500u; at += 1u)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_texts[3] + 2u * at, .src = "ab", .bytes = 2u});
    }
    for (unsigned int at = 0u; at < 120u; at += 1u)
    {
        memor.cpy(&(MemoriaCfg){
            .dst = s_texts[4] + 44u * at, .src = "the quick brown fox jumps over the lazy dog\n", .bytes = 44u});
    }
    bytes_generated(s_texts[5], 5000ULL, 3u, 'a', 4ULL);
    for (unsigned int at = 0u; at < 5000u; at += 97u)
    {
        s_texts[5][at] = 'Q';
    }
    memor.cpy(&(MemoriaCfg){.dst = s_lengths, .src = s_text_lengths, .bytes = EMBED_SIZEOF(s_text_lengths)});
    for (unsigned int text = 0u; text < 6u; text += 1u)
    {
        for (unsigned int needle = 0u; needle < 8u; needle += 1u)
        {
            assert_sift_agrees(s_texts[text], s_lengths[text], s_texts[text] + s_needles[needle][0],
                               s_needles[needle][1], 0);
        }
        assert_sift_agrees(s_texts[text], s_lengths[text], (const unsigned char *)"zzzz", 4ULL, 0);
    }
}

void test_a_search_without_case_agrees_with_the_plain_comparison(void)
{
    const unsigned long long length = case_text_written();
    assert_sift_agrees(s_texts[0], length, (const unsigned char *)"fox", 3ULL, 1);
}

void test_a_search_without_case_finds_each_character_in_either_case(void)
{
    const unsigned long long length = case_text_written();
    TEST_ASSERT_EQUAL_UINT64(4ULL * 50ULL + 50ULL,
                             EMBED_CALL(sift_length_table.find_all, SiftLengthCfg, .text = s_texts[0], .length = length,
                                        .needle = (const unsigned char *)"FOX", .needle_length = 3ULL, .fold = 1,
                                        .found = offset_recorded, .context = EMBED_NULL));
}

void test_only_characters_fold(void)
{
    const unsigned long long length = case_text_written();
    TEST_ASSERT_EQUAL_UINT64(50ULL,
                             EMBED_CALL(sift_length_table.find_all, SiftLengthCfg, .text = s_texts[0], .length = length,
                                        .needle = (const unsigned char *)"f@x", .needle_length = 3ULL, .fold = 1,
                                        .found = offset_recorded, .context = EMBED_NULL));
}

void test_a_needle_at_the_ends_and_in_the_middle_of_a_long_text_is_found_once_each(void)
{
    long_text_written();
    assert_sift_agrees(s_long, EMBED_SIZEOF(s_long), (const unsigned char *)s_long_needle,
                       EMBED_SIZEOF(s_long_needle) - 1u, 0);
    TEST_ASSERT_EQUAL_UINT64(4ULL, s_found_count);
}

void test_a_text_with_zero_bytes_is_searched_past_them(void)
{
    // the units of "fox fox FOX" positioned as two bytes each, the high byte zero, as the editor's text is searched
    static const char s_units[] = "f\0o\0x\0 \0f\0o\0x\0 \0F\0O\0X\0";
    assert_sift_agrees((const unsigned char *)s_units, EMBED_SIZEOF(s_units) - 1u, (const unsigned char *)"f\0o\0x",
                       6ULL, 0);
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_found_count);
    assert_sift_agrees((const unsigned char *)s_units, EMBED_SIZEOF(s_units) - 1u, (const unsigned char *)"f\0o\0x",
                       6ULL, 1);
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_found_count);
}

void test_an_empty_needle_is_found_nowhere(void)
{
    TEST_ASSERT_EQUAL_UINT64(0ULL, EMBED_CALL(sift_length_table.find_all, SiftLengthCfg,
                                              .text = (const unsigned char *)"text", .length = 4ULL,
                                              .needle = (const unsigned char *)"", .needle_length = 0ULL, .fold = 0,
                                              .found = offset_recorded, .context = EMBED_NULL));
}

void test_a_needle_longer_than_the_text_is_found_nowhere(void)
{
    TEST_ASSERT_EQUAL_UINT64(0ULL, EMBED_CALL(sift_length_table.find_all, SiftLengthCfg,
                                              .text = (const unsigned char *)"text", .length = 4ULL,
                                              .needle = (const unsigned char *)"longer text", .needle_length = 11ULL,
                                              .fold = 0, .found = offset_recorded, .context = EMBED_NULL));
}

void test_an_empty_text_contains_nothing(void)
{
    TEST_ASSERT_EQUAL_UINT64(0ULL,
                             EMBED_CALL(sift_length_table.find_all, SiftLengthCfg, .text = (const unsigned char *)"",
                                        .length = 0ULL, .needle = (const unsigned char *)"x", .needle_length = 1ULL,
                                        .fold = 0, .found = offset_recorded, .context = EMBED_NULL));
}
