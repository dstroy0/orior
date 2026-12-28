// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-3-001
//
// The web with one content in every language, for Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh parallel_web [corpora]
//
// Every other measurement compares different books. A difference between two languages is then also a difference
// between an epic and a novel. One text in 43 languages removes that, as the content is the same everywhere. The topic
// cannot help to tell two languages apart, and what the web finds is the language.
//
// Two things pull against each other here. One content takes away a cue that the other test had, as different books
// help to tell different languages apart. That makes this test harder. But one text a language must go into pieces to
// give several samples. Pieces of one translation are more alike than separate books are, and that makes it easier. The
// two do not cancel, and the number does not compare with the earlier one.
//
// The shape of the answer compares. The question is whether the languages that go wrong are still related ones, and
// whether the families still come out with one content.
#include "compute/instrument/symbol_web/symbol_web.h"
#include "compute/instrument/text_corpus/text_corpus.h"

#include "../language_report.h"

#define PARALLEL_PLACE platform_place_g_program_owner
#define PARALLEL_PIECES 4u
#define PARALLEL_CAP 800000u
#define PARALLEL_PIECE_LEAST 60000u
#define PARALLEL_RANKS 64u
#define PARALLEL_WIDTH (PARALLEL_RANKS * PARALLEL_RANKS)
#define PARALLEL_BITS 5u
#define PARALLEL_CODES (1u << (2u * PARALLEL_BITS))
#define PARALLEL_LANGUAGES_LEAST 8u
// the least languages that a score of families needs, and the most misses that it prints
#define PARALLEL_NAMES_LEAST 6u
#define PARALLEL_MISSES_MOST 6u

// one measurement of every piece: its name in the scores, its rows and the count of their values
typedef struct
{
    const char *label;
    SymbolWebRow *rows;
    unsigned int width;
} ParallelTrial;

// the texts at 4 bytes a symbol, the ranks of a piece, and both measurements of each piece
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 29u;
}

// both measurements of a piece: 1, or 0 where the pool has no room
static int parallel_piece(const unsigned int *symbols, unsigned int count, double *web, double *codes)
{
    SymbolRanking ranking;
    if (!symbol_ranking_made(&(SymbolRankingCfg){
            .symbols = symbols, .count = count, .place = PARALLEL_PLACE, .ranking = &ranking}))
    {
        return 0;
    }
    const int made =
        symbol_web(&ranking, PARALLEL_RANKS, web) && symbol_web_codes(&ranking, PARALLEL_BITS, codes);
    symbol_ranking_released(&ranking);
    return made;
}

// each piece against the others. 1, or 0 where the pool has no room
static int parallel_identified_put(VerbaLinea *line, const char *label, const ParallelTrial *trial,
                                   unsigned int row_count, unsigned int languages)
{
    // the cell goes back at the end of this call: the temporary tier
    unsigned int *const found = (unsigned int *)platform_cell_cleared(row_count, EMBED_SIZEOF(unsigned int),
                                                                      PARALLEL_PLACE, PLATFORM_TIER_TEMPORARY);
    const int ok = (found != EMBED_NULL) && symbol_web_leave_one_out(&(SymbolWebLeaveCfg){.rows = trial->rows,
                                                                                          .row_count = row_count,
                                                                                          .label_count = languages,
                                                                                          .width = trial->width,
                                                                                          .found = found,
                                                                                          .place = PARALLEL_PLACE});
    if (ok)
    {
        unsigned int correct = 0u;
        for (unsigned int row = 0u; row < row_count; row += 1u)
        {
            correct += (found[row] == trial->rows[row].label) ? 1u : 0u;
        }
        mmgr_line_put(line, "  ");
        language_report_name(line, label, 30u);
        language_report_share(line, correct, row_count, 14u);
    }
    platform_cell_released(found, PARALLEL_PLACE);
    return ok;
}

static int parallel_in_books(const TextCorpus *books, const char *name)
{
    const LanguageFamilyRow one = {.name = name};
    int inside = 0;
    for (unsigned int at = 0u; at < books->language_count; at += 1u)
    {
        const LanguageFamilyRow other = {.name = books->languages[at].name};
        inside = inside || (language_report_row_order(&one, &other) == 0);
    }
    return inside;
}

// The languages at their means, scored by the families: every one, or those that `books` has too. 1, or 0 where the
// pool has no room
static int parallel_families_put(VerbaLinea *line, const TextCorpus *corpus, const TextCorpus *books,
                                 const ParallelTrial *trial, unsigned int row_count)
{
    const unsigned int languages = corpus->language_count;
    // the cells go back at the end of this call: the temporary tier
    double *const means = (double *)platform_cell_cleared((unsigned long long)languages * trial->width,
                                                          EMBED_SIZEOF(double), PARALLEL_PLACE,
                                                          PLATFORM_TIER_TEMPORARY);
    LanguageFamilyRow *const rows = (LanguageFamilyRow *)platform_cell_cleared(
        languages, EMBED_SIZEOF(LanguageFamilyRow), PARALLEL_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned int *const counts = (unsigned int *)platform_cell_cleared(languages * 2ULL, EMBED_SIZEOF(unsigned int),
                                                                       PARALLEL_PLACE, PLATFORM_TIER_TEMPORARY);
    const int ok = (means != EMBED_NULL) && (rows != EMBED_NULL) && (counts != EMBED_NULL);
    unsigned int kept = 0u;
    if (ok)
    {
        symbol_web_means(&(SymbolWebMeansCfg){.rows = trial->rows,
                                              .row_count = row_count,
                                              .label_count = languages,
                                              .width = trial->width,
                                              .means = means,
                                              .held = counts});
        for (unsigned int at = 0u; at < languages; at += 1u)
        {
            const char *const name = corpus->languages[at].name;
            if ((books == EMBED_NULL) || parallel_in_books(books, name))
            {
                rows[kept] =
                    (LanguageFamilyRow){.name = name, .values = &means[(unsigned long long)at * trial->width]};
                kept += 1u;
            }
        }
    }
    if (ok && (kept >= PARALLEL_NAMES_LEAST))
    {
        const LanguageFamilyCfg field = {.rows = rows, .row_count = kept, .width = trial->width};
        unsigned int *const misses = &counts[languages];
        const LanguageFamilyScore score = language_family_score(&field, LANGUAGE_FAMILY_EVERY, misses);
        mmgr_line_put(line, "\n  the ");
        mmgr_line_put(line, trial->label);
        mmgr_line_put(line, ", over ");
        mmgr_line_put(line,
                      (books != EMBED_NULL) ? "the languages the books also hold: " : "every language here: ");
        mmgr_line_decimal(line, score.right, 1u);
        mmgr_line_put(line, " of ");
        mmgr_line_decimal(line, score.scored, 1u);
        mmgr_line_put(line, " languages with a relative sit nearest one\n");
        for (unsigned int at = 0u; (at < score.miss_count) && (at < PARALLEL_MISSES_MOST); at += 1u)
        {
            const char *const nearest = rows[language_family_nearest(&field, misses[at])].name;
            const char *const family = language_family_of(nearest, LANGUAGE_FAMILY_EVERY);
            mmgr_line_put(line, "    ");
            language_report_name(line, rows[misses[at]].name, 14u);
            mmgr_line_put(line, "went to ");
            language_report_name(line, nearest, 14u);
            mmgr_line_put(line, "which is ");
            mmgr_line_put(line, (family != EMBED_NULL) ? family : "unknown");
            mmgr_line_ch(line, '\n');
        }
    }
    platform_cell_released(counts, PARALLEL_PLACE);
    platform_cell_released(rows, PARALLEL_PLACE);
    platform_cell_released(means, PARALLEL_PLACE);
    return ok;
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    TextCorpus corpus;
    TextCorpus books;
    // one symbol of each book is enough, as the names of their languages are all that this program needs
    if (!text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                           .prefix = "para_",
                                           .cap = PARALLEL_CAP,
                                           .least = PARALLEL_PIECES * PARALLEL_PIECE_LEAST,
                                           .place = PARALLEL_PLACE,
                                           .corpus = &corpus}) ||
        !text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                           .prefix = "lang_",
                                           .numbered = 1,
                                           .cap = 1u,
                                           .place = PARALLEL_PLACE,
                                           .corpus = &books}))
    {
        mmgr_line_put(line, "  the corpora did not read\n");
        return 1;
    }
    if (corpus.language_count < PARALLEL_LANGUAGES_LEAST)
    {
        mmgr_line_put(line, "  too few languages\n");
        return 0;
    }
    // Each cell lasts to the end of the program and grows with the corpus: the persistent tier
    const unsigned int pieces = corpus.text_count * PARALLEL_PIECES;
    double *const values =
        (double *)platform_cell_cleared((unsigned long long)pieces * (PARALLEL_WIDTH + PARALLEL_CODES),
                                        EMBED_SIZEOF(double), PARALLEL_PLACE, PLATFORM_TIER_PERSISTENT);
    SymbolWebRow *const rows = (SymbolWebRow *)platform_cell_cleared(pieces * 2ULL, EMBED_SIZEOF(SymbolWebRow),
                                                                     PARALLEL_PLACE, PLATFORM_TIER_PERSISTENT);
    int ok = (values != EMBED_NULL) && (rows != EMBED_NULL);
    for (unsigned int piece = 0u; ok && (piece < pieces); piece += 1u)
    {
        const TextCorpusText *const text = &corpus.texts[piece / PARALLEL_PIECES];
        const unsigned int step = text->count / PARALLEL_PIECES;
        double *const web = &values[(unsigned long long)piece * (PARALLEL_WIDTH + PARALLEL_CODES)];
        ok = parallel_piece(&text->symbols[(piece % PARALLEL_PIECES) * step], step, web, &web[PARALLEL_WIDTH]);
        rows[piece] = (SymbolWebRow){.values = web, .label = text->language};
        rows[pieces + piece] = (SymbolWebRow){.values = &web[PARALLEL_WIDTH], .label = text->language};
    }
    const ParallelTrial trials[2] = {{"characters", rows, PARALLEL_WIDTH}, {"binary", &rows[pieces], PARALLEL_CODES}};
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, pieces, 1u);
    mmgr_line_put(line, " pieces over ");
    mmgr_line_decimal(line, corpus.language_count, 1u);
    mmgr_line_put(line, " languages of one text. Guessing gets ");
    mmgr_line_fixed(line, 100.0 / (double)corpus.language_count, 1u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " percent\n\n  ");
    language_report_name(line, "reading", 30u);
    language_report_name(line, "correct", 14u);
    mmgr_line_put(line, "share\n");
    ok = ok &&
         parallel_identified_put(line, "characters by rank, top 64", &trials[0], pieces, corpus.language_count) &&
         parallel_identified_put(line, "one binary alphabet, 32 codes", &trials[1], pieces, corpus.language_count);
    // The books cover fewer languages and fewer families. The second score takes those languages alone, which keeps a
    // change of the result apart from a change of the languages
    for (unsigned int at = 0u; ok && (at < 4u); at += 1u)
    {
        ok = parallel_families_put(line, &corpus, ((at % 2u) == 1u) ? &books : EMBED_NULL, &trials[at / 2u], pieces);
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    return 0;
}
