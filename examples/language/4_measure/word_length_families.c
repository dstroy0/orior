// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-046
//
// Do two numbers do what four thousand did? For Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh word_length_families [corpora]
//
// An alphabet of two symbols left the close pairs closer than the far pairs. At two symbols the only distinction is
// whether a character is the most common one, and for most of these languages that is the space. Thus what survived was
// the length of a word, and the lengths match the pairs. Zulu has 5.70 against Xhosa at 5.88, and Spanish 4.41 against
// French at 4.66. Finnish at 6.41 stands apart from Spanish.
//
// If the measurement rests on that, the length of a word alone does what the square does. Either answer has a use. If
// the square wins, it holds something that the lengths do not. If it does not, most of the machinery of this section
// has no use.
//
// The program compares three descriptions of the same texts on the same question. The first is how long the words are,
// as a mean and a deviation. The second is the share of each length, and the third is which character follows which.
//
// The length of a word needs a script that marks where a word ends. Chinese, Japanese and Thai cannot take part. That
// is no gap in the corpus, as the measure does not exist for those scripts.
#include "compute/instrument/corpus_gate/corpus_gate.h"
#include "compute/instrument/text_corpus/text_corpus.h"
#include "compute/instrument/word_length/word_length.h"

#include "../language_report.h"

#define LENGTHS_PLACE platform_place_g_program_owner
#define LENGTHS_TEXT 400000u
#define LENGTHS_RANKS 64u
#define LENGTHS_WIDTH (LENGTHS_RANKS * LENGTHS_RANKS)
#define LENGTHS_LEAST 10u
#define LENGTHS_READS 3u
// the most misses that a line of the report prints
#define LENGTHS_MISSES_MOST 7u
#define LENGTHS_FAILED 4u

// the families that the square failed
static const char *const s_failed[LENGTHS_FAILED] = {"dravidian", "uralic", "bantu", "indic"};

// the texts at 4 bytes a symbol and twice the length, the ranks of one, and a square for each
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 29u;
}

static void lengths_score_put(VerbaLinea *line, const char *label, const LanguageFamilyCfg *field, unsigned int *misses)
{
    const LanguageFamilyScore score = language_family_score(field, LANGUAGE_FAMILY_EVERY, misses);
    if (score.scored == 0u)
    {
        return;
    }
    mmgr_line_put(line, "  ");
    language_report_name(line, label, 34u);
    language_report_count(line, field->width, 9u);
    language_report_share(line, score.right, score.scored, 14u);
}

static void lengths_misses_put(VerbaLinea *line, const char *label, const LanguageFamilyCfg *field,
                               unsigned int *misses)
{
    const LanguageFamilyScore score = language_family_score(field, LANGUAGE_FAMILY_EVERY, misses);
    mmgr_line_put(line, label);
    mmgr_line_put(line, (score.miss_count == 0u) ? "nowhere" : "");
    for (unsigned int at = 0u; (at < score.miss_count) && (at < LENGTHS_MISSES_MOST); at += 1u)
    {
        mmgr_line_put(line, (at != 0u) ? ", " : "");
        mmgr_line_put(line, field->rows[misses[at]].name);
        mmgr_line_put(line, " to ");
        mmgr_line_put(line, field->rows[language_family_nearest(field, misses[at])].name);
    }
    mmgr_line_ch(line, '\n');
}

// the mean length and the deviation of each language of the families that the square failed
static void lengths_failed_put(VerbaLinea *line, const LanguageFamilyCfg *field)
{
    mmgr_line_put(line, "\n  mean word length and its spread, for the families that failed the square\n");
    for (unsigned int row = 0u; row < field->row_count; row += 1u)
    {
        const char *const family = language_family_of(field->rows[row].name, LANGUAGE_FAMILY_EVERY);
        int failed = 0;
        for (unsigned int at = 0u; (family != EMBED_NULL) && (at < LENGTHS_FAILED); at += 1u)
        {
            const LanguageFamilyRow one = {.name = family};
            const LanguageFamilyRow other = {.name = s_failed[at]};
            failed = failed || (language_report_row_order(&one, &other) == 0);
        }
        if (!failed)
        {
            continue;
        }
        mmgr_line_put(line, "    ");
        language_report_name(line, field->rows[row].name, 14u);
        language_report_name(line, family, 12u);
        mmgr_line_fixed(line, field->rows[row].values[0], 2u, 0u, EMBED_FALSE);
        mmgr_line_put(line, ", ");
        mmgr_line_fixed(line, field->rows[row].values[1], 2u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    TextCorpus corpus;
    if (!text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                           .prefix = "para_",
                                           .cap = LENGTHS_TEXT * 2u,
                                           .place = LENGTHS_PLACE,
                                           .corpus = &corpus}))
    {
        mmgr_line_put(line, "  the corpora did not read\n");
        return 1;
    }
    // Each cell lasts to the end of the program and grows with the corpus: the persistent tier. One text more keeps a
    // cell of no texts from no bytes
    const unsigned long long room = (unsigned long long)corpus.text_count + 1ULL;
    double *const values = (double *)platform_cell_cleared(room * LENGTHS_WIDTH, EMBED_SIZEOF(double), LENGTHS_PLACE,
                                                           PLATFORM_TIER_PERSISTENT);
    WordLength *const lengths =
        (WordLength *)platform_cell_cleared(room, EMBED_SIZEOF(WordLength), LENGTHS_PLACE, PLATFORM_TIER_PERSISTENT);
    LanguageFamilyRow *const rows = (LanguageFamilyRow *)platform_cell_cleared(
        room * LENGTHS_READS, EMBED_SIZEOF(LanguageFamilyRow), LENGTHS_PLACE, PLATFORM_TIER_PERSISTENT);
    unsigned int *const misses = (unsigned int *)platform_cell_cleared(room, EMBED_SIZEOF(unsigned int), LENGTHS_PLACE,
                                                                       PLATFORM_TIER_PERSISTENT);
    int ok = (values != EMBED_NULL) && (lengths != EMBED_NULL) && (rows != EMBED_NULL) && (misses != EMBED_NULL);
    unsigned int kept = 0u;
    unsigned int unmarked = 0u;
    for (unsigned int at = 0u; ok && (at < corpus.text_count); at += 1u)
    {
        const TextCorpusText *const text = &corpus.texts[at];
        const char *const name = corpus.languages[text->language].name;
        CorpusGateText gated = {.symbols = text->symbols, .count = text->count, .place = LENGTHS_PLACE};
        if (!word_length_marked(name))
        {
            unmarked += 1u;
            continue;
        }
        if (!corpus_gate_checked(&gated, text->label, 1) || (gated.count < LENGTHS_TEXT) ||
            !word_length_read(gated.symbols, LENGTHS_TEXT, &lengths[kept]))
        {
            continue;
        }
        double *const web = &values[(unsigned long long)kept * LENGTHS_WIDTH];
        const int made = language_report_web(gated.symbols, LENGTHS_TEXT, LENGTHS_RANKS, LENGTHS_PLACE, web);
        ok = made != LANGUAGE_WEB_NO_ROOM;
        if (made == LANGUAGE_WEB_MADE)
        {
            rows[kept] = (LanguageFamilyRow){.name = name, .values = lengths[kept].mean_and_deviation};
            rows[room + kept] = (LanguageFamilyRow){.name = name, .values = lengths[kept].shares};
            rows[(2ULL * room) + kept] = (LanguageFamilyRow){.name = name, .values = web};
            kept += 1u;
        }
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    if (kept < LENGTHS_LEAST)
    {
        mmgr_line_put(line, "  only ");
        mmgr_line_decimal(line, kept, 1u);
        mmgr_line_put(line, " languages loaded\n");
        return 0;
    }
    const LanguageFamilyCfg two = {.rows = rows, .row_count = kept, .width = 2u};
    const LanguageFamilyCfg shares = {.rows = &rows[room], .row_count = kept, .width = WORD_LENGTH_SHARES};
    const LanguageFamilyCfg squares = {.rows = &rows[2ULL * room], .row_count = kept, .width = LENGTHS_WIDTH};
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, kept, 1u);
    mmgr_line_put(line, " languages, and ");
    mmgr_line_decimal(line, unmarked, 1u);
    mmgr_line_put(line, " left out for marking no word boundaries: ");
    const char *between = "";
    for (unsigned int at = 0u; at < corpus.text_count; at += 1u)
    {
        const char *const name = corpus.languages[corpus.texts[at].language].name;
        if (!word_length_marked(name))
        {
            mmgr_line_put(line, between);
            mmgr_line_put(line, name);
            between = ", ";
        }
    }
    mmgr_line_put(line, "\n\n  ");
    language_report_name(line, "description", 34u);
    language_report_name(line, "numbers", 9u);
    language_report_name(line, "found", 14u);
    mmgr_line_put(line, "share\n");
    lengths_score_put(line, "how long the words are", &two, misses);
    lengths_score_put(line, "how the lengths are spread", &shares, misses);
    lengths_score_put(line, "which character follows which", &squares, misses);
    mmgr_line_put(line, "\n  where each one goes wrong\n");
    lengths_misses_put(line, "    the lengths: ", &shares, misses);
    lengths_misses_put(line, "    the square: ", &squares, misses);
    lengths_failed_put(line, &two);
    return 0;
}
