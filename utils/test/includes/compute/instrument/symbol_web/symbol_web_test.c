// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// symbol_web_test.c: the cases of the text corpus and of the symbol web that a corpus of real texts does not pin down.
// The first are the line ends, the cut at the cap and the bytes that are no character. Then comes the order of two
// symbols of one count, and a pair that a dropped symbol breaks. A row alone in its label comes next. The last are the
// classes of Unicode and the gate of a corpus
#include "../../../../../../includes/compute/instrument/clustering/clustering.h"
#include "../../../../../../includes/compute/instrument/corpus_gate/corpus_gate.h"
#include "../../../../../../includes/compute/instrument/indic_text/indic_text.h"
#include "../../../../../../includes/compute/instrument/interlinear_gloss/interlinear_gloss.h"
#include "../../../../../../includes/compute/instrument/language_family/language_family.h"
#include "../../../../../../includes/compute/instrument/symbol_web/symbol_web.h"
#include "../../../../../../includes/compute/instrument/text_corpus/text_corpus.h"
#include "../../../../../../includes/compute/instrument/text_marks/text_marks.h"
#include "../../../../../../includes/compute/instrument/treebank/treebank.h"
#include "../../../../../../includes/compute/instrument/unicode_class/unicode_class.h"
#include "../../../../../../includes/compute/instrument/unicode_form/unicode_form.h"
#include "../../../../../../includes/compute/instrument/word_length/word_length.h"
#include "../../../../../../includes/compute/instrument/word_profile/word_profile.h"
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
    const SymbolWebRow rows[] = {
        {.values = near_zero, .label = 0u}, {.values = beside_zero, .label = 0u}, {.values = far, .label = 1u}};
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
    const SymbolWebRow tied[] = {
        {.values = middle, .label = 0u}, {.values = near_zero, .label = 1u}, {.values = beside_zero, .label = 0u}};
    const int even = symbol_web_leave_one_out(&(SymbolWebLeaveCfg){
        .rows = tied, .row_count = 3u, .label_count = 2u, .width = 2u, .found = found, .place = TEST_PLACE});
    test_check(even && (found[0] == 0u), "the lower label takes a row that is as near to two");
}

static void test_classes(void)
{
    const UnicodeClass tamil = unicode_class(0x0B95u);
    const UnicodeClass sign = unicode_class(0x0BBEu);
    const UnicodeClass acute = unicode_class(0x0301u);
    const UnicodeClass digit = unicode_class('7');
    const UnicodeClass syllable = unicode_class(0xAC01u);
    const UnicodeClass last = unicode_class(0x110000u);
    test_check((tamil.script == UNICODE_SCRIPT_TAMIL) && (tamil.type == UNICODE_TYPE_LETTER), "a letter of Tamil");
    test_check((sign.script == UNICODE_SCRIPT_TAMIL) && (sign.type == UNICODE_TYPE_OTHER_MARK),
               "a vowel sign of Tamil is a mark that takes a place");
    test_check((acute.script == UNICODE_SCRIPT_NONE) && (acute.type == UNICODE_TYPE_NONSPACING_MARK),
               "an accent is a mark of no script");
    test_check((digit.script == UNICODE_SCRIPT_NONE) && (digit.type == UNICODE_TYPE_NUMBER),
               "a digit is a number with no script");
    test_check((syllable.script == UNICODE_SCRIPT_HANGUL) && (syllable.type == UNICODE_TYPE_LETTER),
               "a syllable of Hangul");
    test_check((last.script == UNICODE_SCRIPT_NONE) && (last.type == UNICODE_TYPE_OTHER),
               "a value past the code points has no class");
    test_check(unicode_space(0x3000u) && unicode_space(0x1Fu) && !unicode_space(0x200Bu), "the spaces of Unicode");
}

static void test_gate(void)
{
    const unsigned int latin = UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_LATIN);
    const unsigned int tamil = UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_TAMIL);
    test_check(corpus_gate_scripts("a/para_malayalam.txt") == UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_MALAYALAM),
               "the longest language of a name is its language");
    test_check(corpus_gate_scripts("a\\para2_malay.txt") == latin, "a shorter language of the same start");
    test_check(corpus_gate_scripts("lang_serbian_12.txt") == (latin | UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_CYRILLIC)),
               "a language of two scripts");
    test_check(corpus_gate_scripts("greek_iliad.txt") == UNICODE_SCRIPT_BIT(UNICODE_SCRIPT_GREEK),
               "a collection of one language");
    test_check(corpus_gate_scripts("afr_zulu.txt") == 0u, "a prefix that the table does not have");
    // two spaces, a Tamil letter, "ab", a Tamil letter with its vowel sign, a digit, "c", a space
    unsigned int text[] = {' ', ' ', 0x0B95u, 'a', 'b', 0x0B95u, 0x0BBEu, '7', 'c', ' '};
    const unsigned int kept = corpus_gate_cut(text, 10u, tamil);
    test_check((kept == 5u) && (text[0] == 0x0B95u) && (text[1] == ' ') && (text[2] == 0x0B95u) &&
                   (text[3] == 0x0BBEu) && (text[4] == '7'),
               "a cut leaves one space for each foreign word and none at the ends");
}

// 2,004 symbols of "aab" over and over: of the pairs, aa, ab and ba each take a third
static void test_deep(void)
{
    static const SymbolWebOrder orders[] = {{1u, 2u}, {2u, 2u}, {3u, 2u}};
    static unsigned int text[2004];
    static unsigned int ranks[2004];
    static unsigned int counts[2] = {1336u, 668u};
    for (unsigned int at = 0u; at < 2004u; at += 1u)
    {
        text[at] = ((at % 3u) == 2u) ? 1u : 0u;
        ranks[at] = text[at];
    }
    SymbolRanking ranking = {.ranks = ranks, .count = 2004u, .counts = counts, .distinct = 2u};
    double runs[14];
    test_check(symbol_web_deep_width(orders, 3u) == 14ULL, "the width is the sum of the ranks to each order");
    symbol_web_deep(&ranking, orders, 3u, runs);
    test_check((runs[0] == (1336.0 / 2004.0)) && (runs[2] == (668.0 / 2003.0)) && (runs[3] == (668.0 / 2003.0)) &&
                   (runs[4] == (667.0 / 2003.0)) && (runs[5] == 0.0),
               "the shares of the symbols and of the pairs");
    // aab is 001, aba is 010 and baa is 100
    test_check((runs[6u + 1u] == (668.0 / 2002.0)) && (runs[6u + 2u] == (667.0 / 2002.0)) &&
                   (runs[6u + 4u] == (667.0 / 2002.0)) && (runs[6u] == 0.0),
               "a run of three is the number of its ranks");
    ranking.count = 1000u;
    symbol_web_deep(&ranking, orders, 2u, runs);
    test_check((runs[0] != 0.0) && (runs[2] == 0.0) && (runs[3] == 0.0), "999 runs of an order have no share");
    // four pairs, one of each, are what the frequencies give alone
    static unsigned int even[] = {0u, 0u, 1u, 1u, 0u};
    const SymbolRanking balanced = {.ranks = even, .count = 5u, .counts = counts, .distinct = 2u};
    double web[4];
    double sums[4];
    symbol_web_structural(&balanced, 2u, 0.5, web, sums);
    test_check((web[0] == 0.0) && (web[1] == 0.0) && (web[2] == 0.0) && (web[3] == 0.0),
               "pairs that follow the frequencies are zero");
}

static void test_indic(void)
{
    // ka, kha and nga of Devanagari, ga of Tamil's block by offset, the last code point of Sinhala, and a letter
    static const unsigned int text[] = {0x0915u, 0x0916u, 0x0919u, 0x0B95u, 0x0DFFu, 0x0E00u, 'a'};
    unsigned int aligned[7];
    indic_text_aligned(text, 7u, 0, aligned);
    test_check((aligned[0] == 0xE015u) && (aligned[1] == 0xE016u) && (aligned[2] == 0xE019u) &&
                   (aligned[3] == 0xE015u) && (aligned[4] == 0xE07Fu) && (aligned[5] == 0x0E00u) && (aligned[6] == 'a'),
               "one sound of two scripts has one offset, and Thai has none");
    indic_text_aligned(text, 7u, 1, aligned);
    test_check((aligned[0] == 0xE015u) && (aligned[1] == 0xE015u) && (aligned[2] == 0xE019u),
               "the stops of a row fold onto the first, and the nasal stays");
    // ka virama ssa, ka with a vowel sign, a space, ka virama ssa again, and an accent on a letter
    static const unsigned int joined[] = {0x0915u, 0x094Du, 0x0937u, 0x0915u, 0x093Eu, ' ',
                                          0x0915u, 0x094Du, 0x0937u, 'e',     0x0301u};
    unsigned int clusters[11];
    unsigned int count = 0u;
    unsigned int distinct = 0u;
    const int made = indic_text_clusters(&(IndicTextClustersCfg){.symbols = joined,
                                                                 .count = 11u,
                                                                 .place = TEST_PLACE,
                                                                 .clusters = clusters,
                                                                 .cluster_count = &count,
                                                                 .distinct = &distinct});
    test_check(made && (count == 5u) && (distinct == 4u) && (clusters[0] == 0u) && (clusters[1] == 1u) &&
                   (clusters[2] == 2u) && (clusters[3] == 0u) && (clusters[4] == 3u),
               "a virama binds two consonants, and equal clusters have one number");
}

static void test_codes(void)
{
    // 256 symbols of 16 ranks in turn: at 3 bits two ranks share a code, and each code follows itself or the next
    static unsigned int ranks[256];
    static unsigned int counts[16];
    for (unsigned int at = 0u; at < 256u; at += 1u)
    {
        ranks[at] = at % 16u;
        counts[at % 16u] += 1u;
    }
    SymbolRanking ranking = {.ranks = ranks, .count = 256u, .counts = counts, .distinct = 16u};
    double square[64];
    const int made = symbol_web_codes(&ranking, 3u, square);
    test_check(made && (square[0] == (16.0 / 255.0)) && (square[1] == (16.0 / 255.0)) &&
                   (square[56] == (15.0 / 255.0)) && (square[2] == 0.0),
               "two ranks of sixteen share a code of eight");
    ranking.count = 255u;
    test_check(!symbol_web_codes(&ranking, 3u, square), "255 symbols are too few for 64 pairs");
}

static void test_labels(void)
{
    static const double zero[] = {0.0};
    static const double one[] = {1.0};
    static const double three[] = {3.0};
    static const double nine[] = {9.0};
    const SymbolWebRow rows[] = {{.values = zero, .label = 0u},
                                 {.values = nine, .label = 0u},
                                 {.values = one, .label = 1u},
                                 {.values = three, .label = 2u}};
    unsigned int found[4];
    unsigned int before[4];
    const int left = symbol_web_leave_one_out(&(SymbolWebLeaveCfg){.rows = rows,
                                                                   .row_count = 4u,
                                                                   .label_count = 3u,
                                                                   .width = 1u,
                                                                   .found = found,
                                                                   .before = before,
                                                                   .place = TEST_PLACE});
    test_check(left && (found[0] == 1u) && (before[0] == 2u) && (before[1] == 2u),
               "two labels are nearer than the row's own one");
    test_check(left && (before[2] == 3u), "a label with no other row comes after every label");
    double means[3];
    unsigned int held[3];
    symbol_web_means(&(SymbolWebMeansCfg){
        .rows = rows, .row_count = 4u, .label_count = 3u, .width = 1u, .means = means, .held = held});
    test_check((means[0] == 4.5) && (means[1] == 1.0) && (held[0] == 2u) && (held[2] == 1u), "the mean of each label");
}

static void test_families(void)
{
    static const double at_zero[] = {0.0};
    static const double at_one[] = {1.0};
    static const double at_five[] = {5.0};
    static const double at_six[] = {6.5};
    // german is nearest to dutch, french to german, and finnish has no relative there
    const LanguageFamilyRow rows[] = {{.name = "dutch", .values = at_zero},
                                      {.name = "finnish", .values = at_six},
                                      {.name = "french", .values = at_five},
                                      {.name = "german", .values = at_one},
                                      {.name = "spanish", .values = at_one}};
    const LanguageFamilyCfg field = {.rows = rows, .row_count = 5u, .width = 1u};
    unsigned int misses[5];
    const LanguageFamilyScore score = language_family_score(&field, LANGUAGE_FAMILY_BOOKS, misses);
    test_check((score.scored == 4u) && (score.right == 1u) && (score.miss_count == 3u) && (misses[0] == 2u) &&
                   (misses[1] == 3u) && (misses[2] == 4u),
               "a language alone in its family has no score");
    test_check(
        (language_family_of("tamil", LANGUAGE_FAMILY_BOOKS) == EMBED_NULL) &&
            (language_family_of("tamil", LANGUAGE_FAMILY_EVERY) == language_family_of("telugu", LANGUAGE_FAMILY_EVERY)),
        "the translated works add their languages");
}

static void test_words(void)
{
    // "ab  c" over and over: a word of two and a word of one, with a run of spaces that is no word
    static unsigned int text[15000];
    static const unsigned int turn[] = {'a', 'b', ' ', 0x3000u, 'c', ' '};
    for (unsigned int at = 0u; at < 15000u; at += 1u)
    {
        text[at] = turn[at % 6u];
    }
    WordLength lengths;
    const int read = word_length_read(text, 15000u, WORD_LENGTH_WORDS_LEAST, &lengths);
    test_check(read && (lengths.shares[0] == 0.0) && (lengths.shares[1] == 0.5) && (lengths.shares[2] == 0.5) &&
                   (lengths.mean_and_deviation[0] == 1.5) && (lengths.mean_and_deviation[1] == 0.5),
               "the lengths of 5,000 words, and their mean and deviation");
    test_check(!word_length_read(text, 14998u, WORD_LENGTH_WORDS_LEAST, &lengths), "4,999 words are too few");
    test_check(word_length_marked("zulu") && !word_length_marked("thai"), "a script that marks no end of a word");
}

static void test_bytes(void)
{
    unsigned int symbols[TEST_SYMBOLS];
    // the cap counts bytes, and so CR LF takes two of them and gives one space
    const unsigned int count = text_corpus_byte_symbols((const unsigned char *)"a\r\n\xE9\rbc", 7u, symbols, 6u);
    test_check((count == 5u) && (symbols[0] == 'a') && (symbols[1] == ' ') && (symbols[2] == 0xE9u) &&
                   (symbols[3] == ' ') && (symbols[4] == 'b'),
               "a file of bytes has a symbol for each, and one space for a line end");
}

static void test_profiles(void)
{
    // "The cat's the" and "a cat THE", with a digit that ends a word and a dotted capital I that is an i alone
    static const unsigned int one[] = {'T', 'h', 'e', ' ', 'c', 'a', 't', '\'', 's', '9', 't', 'h', 'e'};
    static const unsigned int two[] = {'a', ' ', 'c', 'a', 't', ' ', 'T', 'H', 'E', ' ', 0x0130u, 'b'};
    const WordProfileText texts[] = {{.symbols = one, .count = 13u}, {.symbols = two, .count = 12u}};
    double profiles[6];
    unsigned int words[2];
    const int made = word_profile_made(&(WordProfileCfg){
        .texts = texts, .text_count = 2u, .vocabulary = 3u, .profiles = profiles, .words = words, .place = TEST_PLACE});
    test_check(made && (words[0] == 3u) && (words[1] == 5u), "the words of each text");
    // "the" leads with three, then "cat's" and "a" with one each, in the order of the texts
    test_check(made && (profiles[0] == (2.0 / 3.0)) && (profiles[1] == (1.0 / 3.0)) && (profiles[2] == 0.0) &&
                   (profiles[3] == (1.0 / 5.0)) && (profiles[4] == 0.0) && (profiles[5] == (1.0 / 5.0)),
               "the shares of one shared vocabulary");
}

static void test_lower(void)
{
    unsigned int lower[2] = {0u, 0u};
    char bytes[4];
    test_check((unicode_lower('Q', lower) == 1u) && (lower[0] == 'q') && (unicode_lower(0x0416u, lower) == 1u) &&
                   (lower[0] == 0x0436u) && (unicode_lower(0x0101u, lower) == 1u) && (lower[0] == 0x0101u),
               "the lower case of one code point");
    test_check((unicode_lower(0x0130u, lower) == 2u) && (lower[0] == 'i') && (lower[1] == 0x0307u),
               "the dotted capital has two");
    test_check((unicode_encoded(0x1F600u, bytes) == 4u) && (bytes[0] == '\xF0') && (bytes[1] == '\x9F') &&
                   (bytes[2] == '\x98') && (bytes[3] == '\x80') && (unicode_encoded(0xE9u, bytes) == 2u) &&
                   (bytes[0] == '\xC3') && (bytes[1] == '\xA9'),
               "a code point as UTF-8");
}

static void test_printable(void)
{
    test_check(unicode_printable(' ') && unicode_printable(0xE9u) && unicode_printable(0x4E2Du) &&
                   unicode_printable(0x1F600u),
               "what a reader sees prints");
    test_check(!unicode_printable(0u) && !unicode_printable('\n') && !unicode_printable(0xA0u) &&
                   !unicode_printable(0xADu) && !unicode_printable(0x2028u) && !unicode_printable(0x10FFFFu) &&
                   !unicode_printable(0x110000u),
               "a control, a separator and a place with no character do not");
}

static void test_tree(void)
{
    // items at 0, 1, 10 and 12: the first two join at 1, the last two at 2, and the groups at 10.5
    static const double at[] = {0.0, 1.0, 10.0, 12.0};
    double apart[16];
    ClusteringJoin joins[3];
    for (unsigned int cell = 0u; cell < 16u; cell += 1u)
    {
        const double gap = at[cell / 4u] - at[cell % 4u];
        apart[cell] = (gap < 0.0) ? -gap : gap;
    }
    const int made = clustering_joined(apart, 4u, joins);
    test_check(made && (joins[0].height == 1.0) && (joins[1].height == 2.0) && (joins[2].height == 10.5),
               "the heights of three joins");
    test_check(made && (joins[2].left == 0u) && (joins[2].right == 1u) && (joins[2].left_count == 2u) &&
                   (joins[2].members[2] == 2u) && (joins[0].left == CLUSTERING_ITEM),
               "the last join holds the two before it");
    const double followed = clustering_cophenetic(apart, 4u, joins);
    // the products of the two come to 108.5, and the squares to 113.5 and 108.5: the root of 108.5 over 113.5
    const double wanted = 0.97772555;
    test_check((followed > (wanted - 1e-7)) && (followed < (wanted + 1e-7)), "how well the tree follows the distances");
    double values[] = {1.0, 5.0, 3.0, 5.0};
    clustering_standardized(values, 2u, 2u);
    test_check((values[0] == -1.0) && (values[2] == 1.0) && (values[1] == 0.0) && (values[3] == 0.0),
               "a column with no deviation is zero");
}

static void test_distinct(void)
{
    static const unsigned int keys[] = {2u, 0u, 2u, 2u, 0u};
    static const unsigned int values[] = {7u, 7u, 9u, 7u, 7u};
    unsigned int distinct[3];
    test_check(
        treebank_distinct(&(TreebankDistinctCfg){
            .keys = keys, .values = values, .count = 5u, .key_count = 3u, .distinct = distinct, .place = TEST_PLACE}) &&
            (distinct[0] == 1u) && (distinct[1] == 0u) && (distinct[2] == 2u),
        "the distinct values of each key");
}

static void test_forms(void)
{
    unsigned int form[TEST_SYMBOLS];
    // an acute that comes before a dot below, a syllable of Hangul, and a letter that no composition gives back
    static const unsigned int text[] = {'a', 0x0301u, 0x0323u, 0xAC01u, 0x0958u, 0x212Bu, 0x1EBFu};
    static const unsigned int apart[] = {'a',     0x0323u, 0x0301u, 0x1100u, 0x1161u, 0x11A8u, 0x0915u,
                                         0x093Cu, 'A',     0x030Au, 'e',     0x0302u, 0x0301u};
    static const unsigned int whole[] = {0x1EA1u, 0x0301u, 0xAC01u, 0x0915u, 0x093Cu, 0x00C5u, 0x1EBFu};
    const unsigned int count = unicode_form_decomposed(text, 7u, form);
    int same = (count == 13u) && (unicode_form_decomposed(text, 7u, EMBED_NULL) == 13u);
    for (unsigned int at = 0u; same && (at < 13u); at += 1u)
    {
        same = form[at] == apart[at];
    }
    test_check(same, "each mark apart from its letter, in the order of the classes");
    same = same && (unicode_form_composed(form, count) == 7u);
    for (unsigned int at = 0u; same && (at < 7u); at += 1u)
    {
        same = form[at] == whole[at];
    }
    test_check(same, "one code point for a letter with its marks");
}

static void test_marks(void)
{
    // a Vietnamese e with the mark of its vowel and an acute, which is a tone
    static const unsigned int text[] = {0x1EBFu, 'a', 0x0300u};
    unsigned int *form = EMBED_NULL;
    unsigned int count = 0u;
    unsigned int carried = 0u;
    TextMarksCfg cfg = {.symbols = text,
                        .count = 3u,
                        .marks = text_marks_tones,
                        .mark_count = TEXT_MARKS_TONES,
                        .place = TEST_PLACE,
                        .form = &form,
                        .form_count = &count,
                        .carried = &carried};
    const int toned = text_marks_off(&cfg);
    test_check(toned && (carried == 2u) && (count == 3u) && (unicode_form_composed(form, count) == 2u) &&
                   (form[0] == 0xEAu) && (form[1] == 'a'),
               "the tones come off and the vowel stays");
    platform_cell_released(form, TEST_PLACE);
    cfg.marks = EMBED_NULL;
    const int bare = text_marks_off(&cfg);
    test_check(bare && (carried == 3u) && (count == 2u) && (form[0] == 'e'), "every mark comes off");
    platform_cell_released(form, TEST_PLACE);
    // an accent drops, a letter outside the twenty-six drops too, and a run of spaces is one
    static const unsigned int words[] = {' ', 0xC9u, 'a', ' ', 0x3000u, 'N', 0x0142u, '9', 0x0130u, ' '};
    static const unsigned int wanted[] = {'e', 'a', ' ', 'n', 'i'};
    unsigned int letters[TEST_SYMBOLS];
    const unsigned int held = text_marks_bare(words, 10u, letters);
    int same = held == 5u;
    for (unsigned int at = 0u; same && (at < held); at += 1u)
    {
        same = letters[at] == wanted[at];
    }
    test_check(same, "a text in the twenty-six letters");
    static const unsigned int mixed[] = {0xC9u, 0x0416u, '9', ' '};
    unsigned int all = 0u;
    test_check((text_marks_latin(mixed, 4u, &all) == 1u) && (all == 2u), "the count of Latin letters");
}

static void test_gloss(const char *folder)
{
    // the first page has an example with a contraction in it and one with no English. The second has a key to the
    // abbreviations, which is no example, and an example after a form feed
    static const char text[] = "1SG=see-TR ACC\n'no page has this line'\n===== page 7 =====\nform\n"
                               "1SG=see-TR.3 the ACC\nform\n\xE2\x80\x98I don't see it\xE2\x80\x99 (Smith)\n"
                               "SG PL\nno quotes\n===== page 12 =====\nSG: one; PL: two; SG PL\n'a key line'\n"
                               "\f PL.NOM go \n\"they go\"\n";
    char path[TEXT_CORPUS_PATH];
    InterlinearVolume volume;
    InterlinearExample examples[4];
    VerbaLinea line = mmgr_line_over(path, TEXT_CORPUS_PATH);
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, "/volume.txt");
    (void)mmgr_line_finish(&line);
    const int read = platform_file_written(path, text, EMBED_SIZEOF(text) - 1u) &&
                     interlinear_volume_read(path, TEST_PLACE, &volume);
    test_check(read && (volume.page_count == 2u), "the pages of a volume");
    if (!read)
    {
        return;
    }
    const unsigned int count = interlinear_examples(&volume, EMBED_NULL);
    test_check(count == 2u, "a line with no English and a key are no examples");
    if (count == 2u)
    {
        (void)interlinear_examples(&volume, examples);
        const InterlinearExample *const one = &examples[0];
        const InterlinearExample *const other = &examples[1];
        test_check((one->page == 7u) && (one->english.count == 14u) &&
                       (interlinear_words(&volume.symbols[one->english.first], one->english.count) == 4u) &&
                       (interlinear_morphemes(&volume.symbols[one->gloss.first], one->gloss.count) == 6u),
                   "the English to its last quote, and the morphemes by every sign");
        test_check((other->page == 12u) && (volume.symbols[other->gloss.first] == 'P') && (other->gloss.count == 9u),
                   "a form feed ends a line, and a line has no space at its ends");
    }
    interlinear_volume_released(&volume);
}

int program_main(int argc, char **argv)
{
    test_symbols();
    test_ranking();
    test_leave_one_out();
    test_classes();
    test_gate();
    test_deep();
    test_indic();
    test_codes();
    test_labels();
    test_families();
    test_words();
    test_bytes();
    test_profiles();
    test_lower();
    test_printable();
    test_tree();
    test_distinct();
    test_forms();
    test_marks();
    test_gloss((argc > 1) ? argv[1] : "build");
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, "  symbol web: ");
    mmgr_line_decimal(line, s_test.checks, 1u);
    mmgr_line_put(line, " checks, ");
    mmgr_line_decimal(line, s_test.failed, 1u);
    mmgr_line_put(line, " failed\n");
    return (s_test.failed == 0u) ? 0 : 1;
}
