// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// symbol_web_test.c: the cases of the text corpus and of the symbol web that a corpus of real texts does not pin down.
// The first are the line ends, the cut at the cap and the bytes that are no character. Then comes the order of two
// symbols of one count, and a pair that a dropped symbol breaks. The last is a row alone in its label
#include "../../../../../../includes/compute/instrument/symbol_web/symbol_web.h"
#include "../../../../../../includes/compute/instrument/text_corpus/text_corpus.h"
#include "platform/platform.h"

#define TEST_PLACE platform_place_g_program_owner
#define TEST_SYMBOLS 32u

typedef struct
{
    unsigned int checks;
    unsigned int failed;
} SymbolWebTestCtx;

static SymbolWebTestCtx s_test;

static void test_check(int holds, const char *what)
{
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, holds ? "  ok   " : "  FAIL ");
    mmgr_line_put(line, what);
    mmgr_line_ch(line, '\n');
    platform_line_out_ended();
    s_test.checks += 1u;
    s_test.failed += holds ? 0u : 1u;
}

// 1 where the `size` bytes read as exactly the `count` symbols of `wanted`, with a cap of `cap`
static int test_reads(const char *bytes, unsigned int size, unsigned int cap, const unsigned int *wanted,
                      unsigned int count)
{
    unsigned int symbols[TEST_SYMBOLS];
    const unsigned int held = text_corpus_symbols((const unsigned char *)bytes, size, symbols, cap);
    int same = held == count;
    for (unsigned int at = 0u; same && (at < count); at += 1u)
    {
        same = symbols[at] == wanted[at];
    }
    return same;
}

static void test_symbols(void)
{
    static const unsigned int lines[] = {'a', ' ', 'b', ' ', 'c', ' ', ' ', 'd', ' '};
    test_check(test_reads("a\r\nb\rc\n\rd\r", 10u, TEST_SYMBOLS, lines, 9u), "each line end is one space");
    test_check(test_reads("a\r\nb\rc", 6u, 3u, lines, 3u), "a line end counts once against the cap");
    static const unsigned int wide[] = {0xE9u, 0x4E2Du, 0x1F600u};
    test_check(test_reads("\xC3\xA9\xE4\xB8\xAD\xF0\x9F\x98\x80", 9u, TEST_SYMBOLS, wide, 3u),
               "characters of two, three and four bytes");
    static const unsigned int broken[] = {0xFFFDu, 'A', 0xFFFDu};
    test_check(test_reads("\xE2\x82"
                          "A\xF0\x9F\x98",
                          6u, TEST_SYMBOLS, broken, 3u),
               "a character that does not finish is one replacement");
    static const unsigned int refused[] = {0xFFFDu, 0xFFFDu, 0xFFFDu, 0xFFFDu, 0xFFFDu};
    test_check(test_reads("\xED\xA0\x80\xC0\x80", 5u, TEST_SYMBOLS, refused, 5u),
               "each byte of a surrogate and of a long form is a replacement");
}

// "ccabbad": b, a and c hold two each, and d one. The text gives c, then a, then b
static void test_ranking(void)
{
    static const unsigned int text[] = {'c', 'c', 'a', 'b', 'b', 'a', 'd'};
    static const unsigned int wanted[] = {0u, 0u, 1u, 2u, 2u, 1u, 3u};
    SymbolRanking ranking;
    const int made = symbol_ranking_made(
        &(SymbolRankingCfg){.symbols = text, .count = 7u, .place = TEST_PLACE, .ranking = &ranking});
    int same = made && (ranking.distinct == 4u);
    for (unsigned int at = 0u; same && (at < 7u); at += 1u)
    {
        same = ranking.ranks[at] == wanted[at];
    }
    test_check(same, "equal counts take the order of the text");
    double web[4];
    // of the ranks 0 and 1 the pairs are cc and ca. The two of b stand between the two of a
    const int paired = made && symbol_web(&ranking, 2u, web);
    test_check(paired && (web[0] == 0.5) && (web[1] == 0.5) && (web[2] == 0.0) && (web[3] == 0.0),
               "a symbol past the ranks breaks the pair");
    double shares[6];
    const int shared = made && symbol_web_marginal(&ranking, 6u, shares);
    test_check(shared && (shares[0] == (2.0 / 7.0)) && (shares[3] == (1.0 / 7.0)) && (shares[4] == 0.0) &&
                   (shares[5] == 0.0),
               "the shares go to zero past the last symbol");
    symbol_ranking_released(&ranking);
    static const unsigned int past[] = {'a', 0x110000u};
    test_check(!symbol_ranking_made(
                   &(SymbolRankingCfg){.symbols = past, .count = 2u, .place = TEST_PLACE, .ranking = &ranking}),
               "a value past the code points is refused");
    static const unsigned int alone[] = {'a'};
    const int one = symbol_ranking_made(
        &(SymbolRankingCfg){.symbols = alone, .count = 1u, .place = TEST_PLACE, .ranking = &ranking});
    test_check(one && !symbol_web(&ranking, 2u, web), "a text of one symbol has no pair");
    symbol_ranking_released(&ranking);
}

static void test_leave_one_out(void)
{
    static const double near_zero[] = {0.0, 0.0};
    static const double beside_zero[] = {0.0, 1.0};
    static const double far[] = {9.0, 9.0};
    const SymbolWebRow rows[] = {{.values = near_zero, .label = 0u},
                                 {.values = beside_zero, .label = 0u},
                                 {.values = far, .label = 1u}};
    unsigned int found[3];
    const int left = symbol_web_leave_one_out(&(SymbolWebLeaveCfg){
        .rows = rows, .row_count = 3u, .label_count = 2u, .width = 2u, .found = found, .place = TEST_PLACE});
    test_check(left && (found[0] == 0u) && (found[1] == 0u), "a row goes to the nearest mean");
    test_check(left && (found[2] == 0u), "the one row of a label never places itself");
    const int single = symbol_web_leave_one_out(&(SymbolWebLeaveCfg){
        .rows = rows, .row_count = 1u, .label_count = 2u, .width = 2u, .found = found, .place = TEST_PLACE});
    test_check(single && (found[0] == SYMBOL_WEB_UNPLACED), "a row with no other row has no place");
    // both means are 1 away
    const double middle[] = {0.0, 0.5};
    const SymbolWebRow tied[] = {{.values = middle, .label = 0u},
                                 {.values = near_zero, .label = 1u},
                                 {.values = beside_zero, .label = 0u}};
    const int even = symbol_web_leave_one_out(&(SymbolWebLeaveCfg){
        .rows = tied, .row_count = 3u, .label_count = 2u, .width = 2u, .found = found, .place = TEST_PLACE});
    test_check(even && (found[0] == 0u), "the lower label takes a row that is as near to two");
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    test_symbols();
    test_ranking();
    test_leave_one_out();
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, "  symbol web: ");
    mmgr_line_decimal(line, s_test.checks, 1u);
    mmgr_line_put(line, " checks, ");
    mmgr_line_decimal(line, s_test.failed, 1u);
    mmgr_line_put(line, " failed\n");
    return (s_test.failed == 0u) ? 0 : 1;
}
