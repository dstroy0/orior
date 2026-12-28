// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-1-002
//
// Every language in one binary alphabet, for Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh binary_web [corpora]
//
// Which symbol follows which puts 52.8 percent of the texts in the right language out of 31, over alphabets with
// nothing in common. Ranks of frequency make them comparable, and still leave each language in an alphabet of its own
// size. Chinese brings three thousand symbols to the comparison, and Welsh brings eighty.
//
// A rank is a place in an alphabet. A rank over the size of that alphabet is a fraction of the way through it, and it
// means the same thing everywhere. Its first bits are then one alphabet for every language, of two symbols. The
// program chooses the count of the bits, and no script gives it. Chinese and Welsh compare with no translation.
//
// Two questions stand apart here. The first is whether this does as well as the characters themselves. The second is
// whether it still groups the languages as philology does, with the script gone.
#include "compute/instrument/symbol_web/symbol_web.h"
#include "compute/instrument/text_corpus/text_corpus.h"

#include "../language_report.h"

#define BINARY_PLACE platform_place_g_program_owner
#define BINARY_TEXTS_LEAST 8u
#define BINARY_WIDTHS (SYMBOL_WEB_BITS_MOST - SYMBOL_WEB_BITS_LEAST + 1u)
#define BINARY_DEPTHS 5u

static const unsigned int s_depths[BINARY_DEPTHS] = {1u, 2u, 3u, 5u, 8u};

// The cells of a sweep. Each text has a measurement, its row, the label that it finds, and how many labels are nearer
// than its own one
typedef struct
{
    SymbolRanking *rankings;
    double *values;
    SymbolWebRow *rows;
    unsigned int *found;
    unsigned int *before;
} BinaryCells;

// the texts and their ranks at 4 bytes a symbol, and the squares of every width for each
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 30u;
}

// Every text at `bits` bits, or at every width where it is 0, each against the others. The count of the values of a
// measurement, or 0 where a text is too short or the pool has no room
static unsigned int binary_read(const TextCorpus *corpus, const BinaryCells *cells, unsigned int bits)
{
    const unsigned int width = (bits != 0u) ? (1u << (2u * bits)) : SYMBOL_WEB_SQUASHED;
    int ok = 1;
    for (unsigned int text = 0u; ok && (text < corpus->text_count); text += 1u)
    {
        double *const values = &cells->values[(unsigned long long)text * width];
        ok = (bits != 0u) ? symbol_web_codes(&cells->rankings[text], bits, values)
                          : symbol_web_squashed(&cells->rankings[text], values);
        cells->rows[text] = (SymbolWebRow){.values = values, .label = corpus->texts[text].language};
    }
    ok = ok && symbol_web_leave_one_out(&(SymbolWebLeaveCfg){.rows = cells->rows,
                                                             .row_count = corpus->text_count,
                                                             .label_count = corpus->language_count,
                                                             .width = width,
                                                             .found = cells->found,
                                                             .before = cells->before,
                                                             .place = BINARY_PLACE});
    return ok ? width : 0u;
}

// how many texts find their own language, in the line of the report that `bits` names
static unsigned int binary_correct_put(VerbaLinea *line, const TextCorpus *corpus, const BinaryCells *cells,
                                       unsigned int bits)
{
    unsigned int correct = 0u;
    char label[32];
    VerbaLinea words = mmgr_line_over(label, EMBED_SIZEOF(label));
    for (unsigned int text = 0u; text < corpus->text_count; text += 1u)
    {
        correct += (cells->found[text] == corpus->texts[text].language) ? 1u : 0u;
    }
    if (bits != 0u)
    {
        mmgr_line_decimal(&words, bits, 1u);
        mmgr_line_put(&words, " bits, ");
        mmgr_line_decimal(&words, 1u << bits, 1u);
        mmgr_line_put(&words, " codes");
    }
    else
    {
        mmgr_line_put(&words, "every width at once");
    }
    (void)mmgr_line_finish(&words);
    mmgr_line_put(line, "  ");
    language_report_name(line, label, 22u);
    language_report_share(line, correct, corpus->text_count, 14u);
    return correct;
}

// how often the right language is among the nearest few
static void binary_shortlist_put(VerbaLinea *line, const TextCorpus *corpus, const BinaryCells *cells)
{
    mmgr_line_put(line, "\n  how often the right language survives a shortlist of the nearest few\n  ");
    language_report_name(line, "shortlist", 16u);
    language_report_name(line, "retained", 14u);
    language_report_name(line, "share", 11u);
    mmgr_line_put(line, "field cut to\n");
    for (unsigned int at = 0u; at < BINARY_DEPTHS; at += 1u)
    {
        const unsigned int depth = s_depths[at];
        unsigned int kept = 0u;
        for (unsigned int text = 0u; text < corpus->text_count; text += 1u)
        {
            kept += (cells->before[text] < depth) ? 1u : 0u;
        }
        char cell[32];
        VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
        mmgr_line_put(&words, "nearest ");
        mmgr_line_decimal(&words, depth, 1u);
        (void)mmgr_line_finish(&words);
        mmgr_line_put(line, "  ");
        language_report_name(line, cell, 16u);
        words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
        mmgr_line_decimal(&words, kept, 1u);
        mmgr_line_put(&words, " of ");
        mmgr_line_decimal(&words, corpus->text_count, 1u);
        (void)mmgr_line_finish(&words);
        language_report_name(line, cell, 14u);
        language_report_number(line, (100.0 * (double)kept) / (double)corpus->text_count, 1u, 11u);
        mmgr_line_ch(line, ' ');
        mmgr_line_fixed(line, (100.0 * (double)depth) / (double)corpus->language_count, 0u, 0u, EMBED_FALSE);
        mmgr_line_put(line, " percent\n");
    }
}

// The languages with two texts or more, each at its mean, scored by the families of the books. 1, or 0 where the pool
// has no room
static int binary_families_put(VerbaLinea *line, const TextCorpus *corpus, const BinaryCells *cells,
                               unsigned int width)
{
    const unsigned int languages = corpus->language_count;
    // the cells go back at the end of this call: the temporary tier
    double *const means = (double *)platform_cell_cleared((unsigned long long)languages * width, EMBED_SIZEOF(double),
                                                          BINARY_PLACE, PLATFORM_TIER_TEMPORARY);
    LanguageFamilyRow *const rows = (LanguageFamilyRow *)platform_cell_cleared(
        languages, EMBED_SIZEOF(LanguageFamilyRow), BINARY_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned int *const counts = (unsigned int *)platform_cell_cleared(languages * 2ULL, EMBED_SIZEOF(unsigned int),
                                                                       BINARY_PLACE, PLATFORM_TIER_TEMPORARY);
    const int ok = (means != EMBED_NULL) && (rows != EMBED_NULL) && (counts != EMBED_NULL);
    if (ok)
    {
        symbol_web_means(&(SymbolWebMeansCfg){.rows = cells->rows,
                                              .row_count = corpus->text_count,
                                              .label_count = languages,
                                              .width = width,
                                              .means = means,
                                              .held = counts});
        unsigned int kept = 0u;
        for (unsigned int at = 0u; at < languages; at += 1u)
        {
            if (counts[at] >= 2u)
            {
                rows[kept] = (LanguageFamilyRow){.name = corpus->languages[at].name,
                                                 .values = &means[(unsigned long long)at * width]};
                kept += 1u;
            }
        }
        const LanguageFamilyCfg field = {.rows = rows, .row_count = kept, .width = width};
        const LanguageFamilyScore score = language_family_score(&field, LANGUAGE_FAMILY_BOOKS, &counts[languages]);
        mmgr_line_put(line, "\n  ");
        mmgr_line_decimal(line, score.right, 1u);
        mmgr_line_put(line, " of ");
        mmgr_line_decimal(line, score.scored, 1u);
        mmgr_line_put(line, " languages with a relative present sit nearest one, in binary\n");
    }
    platform_cell_released(counts, BINARY_PLACE);
    platform_cell_released(rows, BINARY_PLACE);
    platform_cell_released(means, BINARY_PLACE);
    return ok;
}

// The sweep, and the report on the best measurement of it. 1, or 0 where a text is too short or the pool has no room
static int binary_swept(VerbaLinea *line, const TextCorpus *corpus, const BinaryCells *cells)
{
    unsigned int best = 0u;
    unsigned int best_bits = 0u;
    int ok = 1;
    // the widths, then every width at once, for which the bits are 0
    for (unsigned int at = 0u; ok && (at <= BINARY_WIDTHS); at += 1u)
    {
        const unsigned int bits = (at < BINARY_WIDTHS) ? (SYMBOL_WEB_BITS_LEAST + at) : 0u;
        ok = binary_read(corpus, cells, bits) != 0u;
        const unsigned int correct = ok ? binary_correct_put(line, corpus, cells, bits) : 0u;
        if ((at == 0u) || (correct > best))
        {
            best = correct;
            best_bits = bits;
        }
    }
    const unsigned int width = ok ? binary_read(corpus, cells, best_bits) : 0u;
    if (width == 0u)
    {
        return 0;
    }
    mmgr_line_put(line, "\n  everything below is read at ");
    if (best_bits == 0u)
    {
        mmgr_line_put(line, "every width at once");
    }
    else
    {
        mmgr_line_decimal(line, best_bits, 1u);
        mmgr_line_put(line, " bits, ");
        mmgr_line_decimal(line, 1u << best_bits, 1u);
        mmgr_line_put(line, " codes");
    }
    mmgr_line_put(line, ", which scored highest\n");
    binary_shortlist_put(line, corpus, cells);
    if (!binary_families_put(line, corpus, cells, width))
    {
        return 0;
    }
    return language_report_confused(&(LanguageConfusedCfg){.line = line,
                                                           .title = "\n  where a text still goes wrong\n",
                                                           .corpus = corpus,
                                                           .rows = cells->rows,
                                                           .found = cells->found,
                                                           .row_count = corpus->text_count,
                                                           .place = BINARY_PLACE}) >= 0;
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    TextCorpus corpus;
    if (!text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                           .prefix = "lang_",
                                           .numbered = 1,
                                           .cap = TEXT_CORPUS_CAP,
                                           .least = TEXT_CORPUS_LEAST,
                                           .skip = TEXT_CORPUS_SKIP,
                                           .place = BINARY_PLACE,
                                           .corpus = &corpus}))
    {
        mmgr_line_put(line, "  the corpora did not read\n");
        return 1;
    }
    if (corpus.text_count < BINARY_TEXTS_LEAST)
    {
        mmgr_line_put(line, "  too few texts\n");
        return 0;
    }
    // Each cell lasts to the end of the program and grows with the corpus: the persistent tier
    const unsigned long long texts = corpus.text_count;
    const BinaryCells cells = {
        .rankings = (SymbolRanking *)platform_cell_cleared(texts, EMBED_SIZEOF(SymbolRanking), BINARY_PLACE,
                                                           PLATFORM_TIER_PERSISTENT),
        .values = (double *)platform_cell_cleared(texts * SYMBOL_WEB_SQUASHED, EMBED_SIZEOF(double), BINARY_PLACE,
                                                  PLATFORM_TIER_PERSISTENT),
        .rows = (SymbolWebRow *)platform_cell_cleared(texts, EMBED_SIZEOF(SymbolWebRow), BINARY_PLACE,
                                                      PLATFORM_TIER_PERSISTENT),
        .found = (unsigned int *)platform_cell_cleared(texts, EMBED_SIZEOF(unsigned int), BINARY_PLACE,
                                                       PLATFORM_TIER_PERSISTENT),
        .before = (unsigned int *)platform_cell_cleared(texts, EMBED_SIZEOF(unsigned int), BINARY_PLACE,
                                                        PLATFORM_TIER_PERSISTENT)};
    int ok = (cells.rankings != EMBED_NULL) && (cells.values != EMBED_NULL) && (cells.rows != EMBED_NULL) &&
             (cells.found != EMBED_NULL) && (cells.before != EMBED_NULL);
    for (unsigned int text = 0u; ok && (text < corpus.text_count); text += 1u)
    {
        ok = symbol_ranking_made(&(SymbolRankingCfg){.symbols = corpus.texts[text].symbols,
                                                     .count = corpus.texts[text].count,
                                                     .place = BINARY_PLACE,
                                                     .ranking = &cells.rankings[text]});
    }
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, corpus.text_count, 1u);
    mmgr_line_put(line, " texts over ");
    mmgr_line_decimal(line, corpus.language_count, 1u);
    mmgr_line_put(line, " languages. Guessing gets ");
    mmgr_line_fixed(line, 100.0 / (double)corpus.language_count, 1u, 0u, EMBED_FALSE);
    mmgr_line_put(line,
                  " percent\n  every character carried by one code from one alphabet, whatever its script\n\n  ");
    language_report_name(line, "bits per character", 22u);
    language_report_name(line, "correct", 14u);
    mmgr_line_put(line, "share\n");
    if (!ok || !binary_swept(line, &corpus, &cells))
    {
        mmgr_line_put(line, "  a text is too short, or the pool cannot hold the measurement\n");
        return 1;
    }
    return 0;
}
