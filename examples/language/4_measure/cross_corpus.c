// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-011
//
// Is a language the same across two different works? For Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh cross_corpus [corpora]
//
// Every other identification compares a text with texts of its own type. They are four books of a language, or
// four pieces of one translation. Pieces of one translation are alike for reasons that are not the language. The 83.1
// percent of that test is too high, and it does not compare.
//
// Two different works in the same languages remove that. The program matches the measurement of a language in one work
// with the measurement of every language in the other. The two have different sentences, topics and translators. The
// language alone can carry a match.
//
// This is the hardest test here. A measurement that belongs to a language survives it. A measurement that belongs to a
// book cannot.
#include "compute/instrument/symbol_web/symbol_web.h"
#include "compute/instrument/text_corpus/text_corpus.h"
#include "platform/platform.h"

#include "../language_report.h"

#define CROSS_PLACE platform_place_g_program_owner
#define CROSS_CAP 600000u
#define CROSS_TEXT_LEAST 60000u
#define CROSS_RANKS 64u
#define CROSS_LEAST 8u
// the most wrong matches that the report prints
#define CROSS_WRONG_MOST 8u
#define CROSS_READS 2u

// the texts of two works at 4 bytes a symbol, the ranks of one, and two measurements of every width for each language
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 29u;
}

typedef int (*CrossMaker)(const SymbolRanking *ranking, double *values);

static int cross_web(const SymbolRanking *ranking, double *values)
{
    return symbol_web(ranking, CROSS_RANKS, values);
}

// a measurement: its name, its maker and the count of its values
typedef struct
{
    const char *label;
    CrossMaker maker;
    unsigned int width;
} CrossRead;

static const CrossRead s_reads[CROSS_READS] = {
    {"characters by rank, top 64", cross_web, CROSS_RANKS * CROSS_RANKS},
    {"one binary alphabet, every width", symbol_web_squashed, SYMBOL_WEB_SQUASHED},
};

// The languages that both works have, by their texts in each
typedef struct
{
    const char *name;
    const TextCorpusText *first;
    const TextCorpusText *second;
} CrossShared;

static int cross_read(const char *folder, const char *prefix, TextCorpus *corpus)
{
    return text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                             .prefix = prefix,
                                             .cap = CROSS_CAP,
                                             .least = CROSS_TEXT_LEAST,
                                             .place = CROSS_PLACE,
                                             .corpus = corpus});
}

// each language of the first work that the second has too. The count of them
static unsigned int cross_shared(const TextCorpus *first, const TextCorpus *second, CrossShared *shared)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < first->text_count; at += 1u)
    {
        const LanguageFamilyRow one = {.name = first->languages[first->texts[at].language].name};
        for (unsigned int other = 0u; other < second->text_count; other += 1u)
        {
            const LanguageFamilyRow beside = {.name = second->languages[second->texts[other].language].name};
            if (language_report_row_order(&one, &beside) == 0)
            {
                shared[count] =
                    (CrossShared){.name = one.name, .first = &first->texts[at], .second = &second->texts[other]};
                count += 1u;
            }
        }
    }
    return count;
}

static int cross_made(const TextCorpusText *text, const CrossRead *read, double *values)
{
    SymbolRanking ranking;
    if (!symbol_ranking_made(&(SymbolRankingCfg){
            .symbols = text->symbols, .count = text->count, .place = CROSS_PLACE, .ranking = &ranking}))
    {
        return 0;
    }
    const int made = read->maker(&ranking, values);
    symbol_ranking_released(&ranking);
    return made;
}

// One measurement of both works, matched and reported. The rows of the second work hold the names. `wrong` has room for
// each language
static void cross_matched_put(VerbaLinea *line, const CrossRead *read, const LanguageFamilyCfg *second,
                              const double *first, unsigned int *wrong)
{
    unsigned int correct = 0u;
    unsigned int hits = 0u;
    unsigned int scored = 0u;
    unsigned int wrong_count = 0u;
    for (unsigned int row = 0u; row < second->row_count; row += 1u)
    {
        const double *const values = &first[(unsigned long long)row * read->width];
        double own = 0.0;
        double least = 0.0;
        unsigned int nearest = second->row_count;
        for (unsigned int other = 0u; other < second->row_count; other += 1u)
        {
            const double apart = symbol_web_distance(values, second->rows[other].values, read->width);
            own = (other == row) ? apart : own;
            if ((other != row) && ((nearest == second->row_count) || (apart < least)))
            {
                nearest = other;
                least = apart;
            }
        }
        // the lower name takes a match that is as near to two
        const int matched = (own < least) || ((own == least) && (row < nearest));
        correct += matched ? 1u : 0u;
        if (!matched)
        {
            wrong[2u * wrong_count] = row;
            wrong[(2u * wrong_count) + 1u] = nearest;
            wrong_count += 1u;
        }
        const char *const family = language_family_of(second->rows[row].name, LANGUAGE_FAMILY_EVERY);
        if ((family != EMBED_NULL) && (language_family_members(second, LANGUAGE_FAMILY_EVERY, family) >= 2u))
        {
            scored += 1u;
            hits += (language_family_of(second->rows[nearest].name, LANGUAGE_FAMILY_EVERY) == family) ? 1u : 0u;
        }
    }
    mmgr_line_put(line, "  ");
    language_report_name(line, read->label, 30u);
    language_report_share(line, correct, second->row_count, 16u);
    mmgr_line_put(line, "      and ");
    mmgr_line_decimal(line, hits, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, scored, 1u);
    mmgr_line_put(line, " sit nearest their own family, setting themselves aside\n");
    for (unsigned int at = 0u; (at < wrong_count) && (at < CROSS_WRONG_MOST); at += 1u)
    {
        const char *const went = second->rows[wrong[(2u * at) + 1u]].name;
        const char *const family = language_family_of(went, LANGUAGE_FAMILY_EVERY);
        mmgr_line_put(line, "      ");
        language_report_name(line, second->rows[wrong[2u * at]].name, 14u);
        mmgr_line_put(line, "matched ");
        language_report_name(line, went, 14u);
        mmgr_line_put(line, "which is ");
        mmgr_line_put(line, (family != EMBED_NULL) ? family : "unknown");
        mmgr_line_ch(line, '\n');
    }
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    TextCorpus first;
    TextCorpus second;
    if (!cross_read(folder, "para_", &first) || !cross_read(folder, "para2_", &second))
    {
        mmgr_line_put(line, "  the corpora did not read\n");
        return 1;
    }
    // Each cell lasts to the end of the program and grows with the works: the persistent tier. One more keeps a cell of
    // no texts from no bytes
    const unsigned long long most = (unsigned long long)first.text_count + 1ULL;
    CrossShared *const shared = (CrossShared *)platform_cell_cleared(most, EMBED_SIZEOF(CrossShared), CROSS_PLACE,
                                                                     PLATFORM_TIER_PERSISTENT);
    LanguageFamilyRow *const rows = (LanguageFamilyRow *)platform_cell_cleared(
        most, EMBED_SIZEOF(LanguageFamilyRow), CROSS_PLACE, PLATFORM_TIER_PERSISTENT);
    unsigned int *const wrong = (unsigned int *)platform_cell_cleared(most * 2ULL, EMBED_SIZEOF(unsigned int),
                                                                      CROSS_PLACE, PLATFORM_TIER_PERSISTENT);
    int ok = (shared != EMBED_NULL) && (rows != EMBED_NULL) && (wrong != EMBED_NULL);
    const unsigned int count = ok ? cross_shared(&first, &second, shared) : 0u;
    if (ok && (count < CROSS_LEAST))
    {
        mmgr_line_put(line, "  only ");
        mmgr_line_decimal(line, count, 1u);
        mmgr_line_put(line, " languages are in both works\n");
        return 0;
    }
    double *const values =
        ok ? (double *)platform_cell_cleared(2ULL * count * SYMBOL_WEB_SQUASHED, EMBED_SIZEOF(double), CROSS_PLACE,
                                             PLATFORM_TIER_PERSISTENT)
           : EMBED_NULL;
    ok = values != EMBED_NULL;
    if (ok)
    {
        mmgr_line_put(line, "  ");
        mmgr_line_decimal(line, count, 1u);
        mmgr_line_put(line, " languages appear in both works. Guessing gets ");
        mmgr_line_fixed(line, 100.0 / (double)count, 1u, 0u, EMBED_FALSE);
        mmgr_line_put(line, " percent\n\n  ");
        language_report_name(line, "reading", 30u);
        language_report_name(line, "matched", 16u);
        mmgr_line_put(line, "share\n");
    }
    for (unsigned int read = 0u; ok && (read < CROSS_READS); read += 1u)
    {
        const CrossRead *const one = &s_reads[read];
        double *const second_values = &values[(unsigned long long)count * SYMBOL_WEB_SQUASHED];
        for (unsigned int at = 0u; ok && (at < count); at += 1u)
        {
            double *const right = &second_values[(unsigned long long)at * one->width];
            ok = cross_made(shared[at].first, one, &values[(unsigned long long)at * one->width]) &&
                 cross_made(shared[at].second, one, right);
            rows[at] = (LanguageFamilyRow){.name = shared[at].name, .values = right};
        }
        if (ok)
        {
            const LanguageFamilyCfg field = {.rows = rows, .row_count = count, .width = one->width};
            cross_matched_put(line, one, &field, values, wrong);
        }
    }
    if (!ok)
    {
        mmgr_line_put(line, "  a text is too short, or the pool cannot hold the measurement\n");
        return 1;
    }
    return 0;
}
