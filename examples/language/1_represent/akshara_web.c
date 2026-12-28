// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-1-001
//
// A script at the unit that it puts its context in, for Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh akshara_web [corpora]
//
// By code points, four Dravidian languages come out further from each other than from Indo-Aryan. The two that split
// last have the widest distance of all. An alignment of the scripts changes nothing, and it cannot. The measurement
// ranks characters by how often they occur inside each text, and the code points of a script never enter it.
//
// The assumption below that is about the unit. A run of letters works for an alphabet, as an alphabet keeps its context
// there. Letters join into morphemes, and the counts of pairs carry that. An abugida keeps its context in another
// place. A consonant carries a vowel already, a sign changes that vowel, and a virama binds one consonant to the next.
//
// The unit that carries sense is the whole cluster, and a code point is a piece of one. A count of the pieces counts
// how a script comes apart, and two close languages come apart in different ways.
//
// This program cuts the text into clusters (indic_text.h), the akshara of that type of script. A text of an alphabet
// stays as it was, as its letters carry no marks.
//
// If the family comes out at this unit and not at the other, the measurement was never wrong about language. Its unit
// suited one type of script alone.
#include "compute/instrument/indic_text/indic_text.h"
#include "compute/instrument/symbol_web/symbol_web.h"
#include "compute/instrument/text_corpus/text_corpus.h"

#include "../language_report.h"

#define AKSHARA_PLACE platform_place_g_program_owner
#define AKSHARA_LENGTH 480000u
#define AKSHARA_RANKS 64u
#define AKSHARA_WIDTH (AKSHARA_RANKS * AKSHARA_RANKS)
#define AKSHARA_LEAST 5u

// the texts at 4 bytes a symbol and twice the length, the clusters of one and their sort, its ranks, and two squares
// for each
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// Both squares of a text, and the counts of its distinct code points and clusters. 1, or 0 where the pool cannot meet a
// cell
static int akshara_read(const TextCorpusText *text, unsigned int *clusters, double *webs, unsigned int *distinct)
{
    SymbolRanking ranking;
    if (!symbol_ranking_made(&(SymbolRankingCfg){
            .symbols = text->symbols, .count = AKSHARA_LENGTH, .place = AKSHARA_PLACE, .ranking = &ranking}))
    {
        return 0;
    }
    const int made = symbol_web(&ranking, AKSHARA_RANKS, webs);
    distinct[0] = ranking.distinct;
    symbol_ranking_released(&ranking);
    unsigned int count = 0u;
    return made &&
           indic_text_clusters(&(IndicTextClustersCfg){.symbols = text->symbols,
                                                       .count = AKSHARA_LENGTH,
                                                       .place = AKSHARA_PLACE,
                                                       .clusters = clusters,
                                                       .cluster_count = &count,
                                                       .distinct = &distinct[1]}) &&
           (language_report_web(clusters, count, AKSHARA_RANKS, AKSHARA_PLACE, &webs[AKSHARA_WIDTH]) ==
            LANGUAGE_WEB_MADE);
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    TextCorpus corpus;
    if (!text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                           .prefix = "drav_",
                                           .cap = AKSHARA_LENGTH * 2u,
                                           .least = AKSHARA_LENGTH,
                                           .place = AKSHARA_PLACE,
                                           .corpus = &corpus}))
    {
        mmgr_line_put(line, "  the corpora did not read\n");
        return 1;
    }
    if (corpus.text_count < AKSHARA_LEAST)
    {
        mmgr_line_put(line, "  too few languages loaded\n");
        return 0;
    }
    // The cells last to the end of the program and grow with the corpus: the persistent tier
    const unsigned long long texts = corpus.text_count;
    double *const values = (double *)platform_cell_cleared(texts * 2ULL * AKSHARA_WIDTH, EMBED_SIZEOF(double),
                                                           AKSHARA_PLACE, PLATFORM_TIER_PERSISTENT);
    LanguageFamilyRow *const rows = (LanguageFamilyRow *)platform_cell_cleared(
        texts * 2ULL, EMBED_SIZEOF(LanguageFamilyRow), AKSHARA_PLACE, PLATFORM_TIER_PERSISTENT);
    unsigned int *const clusters = (unsigned int *)platform_cell_cleared(AKSHARA_LENGTH, EMBED_SIZEOF(unsigned int),
                                                                         AKSHARA_PLACE, PLATFORM_TIER_PERSISTENT);
    unsigned int *const distinct = (unsigned int *)platform_cell_cleared(texts * 2ULL, EMBED_SIZEOF(unsigned int),
                                                                         AKSHARA_PLACE, PLATFORM_TIER_PERSISTENT);
    int ok = (values != EMBED_NULL) && (rows != EMBED_NULL) && (clusters != EMBED_NULL) && (distinct != EMBED_NULL);
    for (unsigned int at = 0u; ok && (at < corpus.text_count); at += 1u)
    {
        const TextCorpusText *const text = &corpus.texts[at];
        double *const webs = &values[2ULL * at * AKSHARA_WIDTH];
        rows[at] = (LanguageFamilyRow){.name = corpus.languages[text->language].name, .values = webs};
        rows[texts + at] = (LanguageFamilyRow){.name = rows[at].name, .values = &webs[AKSHARA_WIDTH]};
        ok = akshara_read(text, clusters, webs, &distinct[2ULL * at]);
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    mmgr_line_put(line, "  ");
    language_report_name(line, "language", 12u);
    language_report_name(line, "codepoints", 14u);
    mmgr_line_put(line, "clusters\n");
    for (unsigned int at = 0u; at < corpus.text_count; at += 1u)
    {
        mmgr_line_put(line, "  ");
        language_report_name(line, rows[at].name, 12u);
        language_report_count(line, distinct[2ULL * at], 14u);
        mmgr_line_decimal(line, distinct[(2ULL * at) + 1ULL], 1u);
        mmgr_line_ch(line, '\n');
    }
    const LanguageFamilyCfg plain = {.rows = rows, .row_count = corpus.text_count, .width = AKSHARA_WIDTH};
    const LanguageFamilyCfg joined = {.rows = &rows[texts], .row_count = corpus.text_count, .width = AKSHARA_WIDTH};
    mmgr_line_ch(line, '\n');
    language_report_distances(line, &joined);
    language_report_dravidian(line, &plain, "read as codepoints");
    language_report_dravidian(line, &joined, "read as clusters");
    return 0;
}
