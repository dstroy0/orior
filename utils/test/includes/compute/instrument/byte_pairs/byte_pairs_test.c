// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// byte_pairs_test.c: the counts, the distance and the surprise of short texts by hand, and the curve and the blocks of
// a corpus. Then the lines of a file with each kind of line end, a zero byte and a broken character, and its spans
#include "compute/instrument/english_sift/english_sift.h"
#include "platform/platform.h"

#define TEST_PLACE platform_place_g_program_owner
#define TEST_FILE "build/byte_pairs/lines.txt"

static struct
{
    unsigned int checks;
    unsigned int failed;
} s_test;

static BytePairs s_one;
static BytePairs s_other;
static BytePairs s_room[3];

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 24u;
}

static void test_check(int holds, const char *label)
{
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, holds ? "  ok   " : "  FAIL ");
    mmgr_line_put(line, label);
    mmgr_line_ch(line, '\n');
    s_test.checks += 1u;
    s_test.failed += holds ? 0u : 1u;
}

static int test_near(double value, double wanted)
{
    const double apart = value - wanted;
    return (apart < 1e-12) && (apart > -1e-12);
}

// the bytes of a text with its terminator left out
static BytePairsText test_text(const char *text, unsigned int length)
{
    // Explicit cast of characters to the bytes that they are
    return (BytePairsText){.bytes = (const unsigned char *)text, .length = length};
}

static void test_pairs(void)
{
    const BytePairsText first = test_text("abab", 4u);
    const BytePairsText second = test_text("abcc", 4u);
    byte_pairs_cleared(&s_one);
    byte_pairs_cleared(&s_other);
    byte_pairs_added(&s_one, first.bytes, first.length);
    byte_pairs_added(&s_one, first.bytes, 1u);
    byte_pairs_added(&s_other, second.bytes, second.length);
    // ab twice and ba once, against ab, bc and cc
    test_check((s_one.total == 3ULL) && (byte_pairs_support(&s_one) == 2u),
               "the pairs of a text, and none over its end");
    test_check(test_near(byte_pairs_distance(&s_one, &s_other), 2.0 / 3.0), "the total variation of two texts");
    test_check(byte_pairs_distance(&s_one, &s_one) == 0.0, "a body has no distance from itself");
    test_check(test_near(byte_pairs_entropy(&s_other), 1.584962500721156), "three even cells have log2 of 3 bits");
    // the counts of ab and cc are 1 and 0 in a reference of 3 pairs over 65539 places
    byte_pairs_cleared(&s_room[0]);
    test_check(test_near(byte_pairs_surprise(&s_room[0], first.bytes, 4u), 16.0), "an empty reference gives 16 bits");
    test_check(byte_pairs_surprise(&s_one, first.bytes, 1u) == 0.0, "one byte has no surprise");
    // ab two times and ba one time, with ab, bc and cc twenty times each
    test_check(byte_pairs_joined(&s_one, &s_other, 20u) && (s_one.total == 63ULL) &&
                   (s_one.counts[((unsigned int)'a' << 8u) | 'b'] == 22u) && (byte_pairs_support(&s_one) == 4u),
               "the counts of another body, with a weight");
    test_check(!byte_pairs_joined(&s_one, &s_other, 0xFFFFFFFFu) && (s_one.total == 63ULL),
               "a count past 32 bits changes nothing");
}

static void test_corpus(void)
{
    BytePairsStep curve[4];
    const BytePairsText texts[6] = {test_text("abab", 4u), test_text("", 0u),     test_text("abab", 4u),
                                    test_text("cdcd", 4u), test_text("cdcd", 4u), test_text("ab", 2u)};
    test_check(test_near(byte_pairs_self(texts, 5u, s_room), 1.0), "two halves with no pair in common");
    test_check(byte_pairs_self(texts, 3u, s_room) == 0.0, "two halves that are equal, with an empty text between them");
    test_check(byte_pairs_self(texts, 1u, s_room) == 1.0, "one text has no two halves");
    // two of five texts are the least part, and the last step has all of them
    const unsigned int steps = byte_pairs_curve(texts, 6u, 4u, s_room, curve);
    test_check((steps == 4u) && (curve[0].texts == 2u) && (curve[0].pairs == 6ULL) && (curve[0].self == 0.0) &&
                   (curve[3].texts == 5u) && (curve[3].pairs == 13ULL) && (curve[3].support == 4u),
               "the curve of a corpus over its size");
    test_check(byte_pairs_curve(texts, 4u, 4u, s_room, curve) == 0u, "fewer than four texts have no curve");
    test_check((byte_pairs_block(texts, 6u, 0u, 8u) == 3u) && (byte_pairs_block(texts, 6u, 3u, 9u) == 6u) &&
                   (byte_pairs_block(texts, 6u, 5u, 8u) == 5u),
               "a block, a rest that is long enough, and one that is not");
}

static void test_lines(void)
{
    static const char s_file[] = "# N.translation:{out}\n"
                                 " one\0two \r\n"
                                 "\r"
                                 "\xC3\xA9 \xE2\x82x\n"
                                 "T.word:{abc} N.free-translation:{He went.} N.gloss:{COP=3} N.commentary:{  }";
    EnglishLines walk;
    EnglishLine line;
    unsigned int count = 0u;
    unsigned int lengths[6] = {0u};
    unsigned int spans = 0u;
    test_check(platform_folders_made("build/byte_pairs", 0777u) &&
                   platform_file_written(TEST_FILE, s_file, EMBED_SIZEOF(s_file) - 1u) &&
                   english_lines_opened(TEST_FILE, TEST_PLACE, &walk),
               "a file of lines opens");
    while ((count < 6u) && english_line_next(&walk, &line))
    {
        lengths[count] = line.length;
        count += 1u;
    }
    english_lines_closed(&walk);
    // the zero byte is in its line, and the broken character is the three bytes of U+FFFD
    test_check((count == 5u) && (lengths[1] == 7u) && (lengths[2] == 0u) && (lengths[3] == 7u),
               "the three kinds of a line end, a zero byte, and a broken character");
    byte_pairs_cleared(&s_one);
    test_check(english_marked_added(TEST_FILE, TEST_PLACE, &s_one, &spans) && (spans == 1u) && (s_one.total == 7ULL),
               "the one span that is a sentence of English");
}

static void test_sides(void)
{
    static const unsigned int s_words[5] = {'a', 'b', ' ', 0x3B1u, 0x3B2u};
    static const unsigned int s_marks[6] = {'2', '&', '#', ',', 'q', 'a'};
    const BytePairsText english = test_text("abababababababab", 16u);
    const BytePairsText language = test_text("cdcdcdcdcdcdcdcd", 16u);
    EnglishLine line = {.symbols = s_words, .count = 5u, .bytes = english.bytes, .length = 8u};
    const EnglishLine damage = {.symbols = s_marks, .count = 6u, .bytes = english.bytes, .length = 8u};
    byte_pairs_cleared(&s_one);
    byte_pairs_cleared(&s_other);
    byte_pairs_added(&s_one, english.bytes, english.length);
    byte_pairs_added(&s_other, language.bytes, language.length);
    test_check(english_writing(&line) && !english_writing(&damage), "letters of two scripts, and a damaged line");
    test_check(english_side(&line, &s_one, &s_other) == ENGLISH_ENGLISH, "a line near the first reference");
    line.bytes = language.bytes;
    test_check(english_side(&line, &s_one, &s_other) == ENGLISH_LANGUAGE, "a line near the second reference");
    line.bytes = test_text("efefefef", 8u).bytes;
    test_check((english_side(&line, &s_one, &s_other) == ENGLISH_RESIDUE) &&
                   (english_side(&damage, &s_one, &s_other) == ENGLISH_RESIDUE),
               "a line near neither, and a line that is no writing");
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    test_pairs();
    test_corpus();
    test_lines();
    test_sides();
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, "  byte_pairs: ");
    mmgr_line_decimal(line, s_test.checks, 1u);
    mmgr_line_put(line, " checks, ");
    mmgr_line_decimal(line, s_test.failed, 1u);
    mmgr_line_put(line, " failed\n");
    return (s_test.failed == 0u) ? 0 : 1;
}
