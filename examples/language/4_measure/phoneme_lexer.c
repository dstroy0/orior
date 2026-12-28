// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-030
//
// Every Indic language at one set of distinctions, for Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh phoneme_lexer [corpora]
//
// Four Dravidian languages come out further from each other than from Indo-Aryan. The two that split last come out the
// widest apart of the seven. The cause is in their inventories. In one length of text Tamil has 149 distinct code
// points and Malayalam 524. Malayalam took the sounds of Sanskrit into its script, and Tamil did not. The
// measurement followed the distinctions that each script chose to record.
//
// Those inventories come to one level, and not by hand. The first stop of a row in place of its four stops keeps the
// distinctions that the script of Tamil keeps (indic_text.h). All seven languages then answer the same question.
//
// The claim is that the fault was never the measure, but its unit. If the family appears at one set of distinctions,
// the claim holds here. If it does not, the measure follows something else, and no unit repairs it.
#include "compute/instrument/indic_text/indic_text.h"
#include "compute/instrument/symbol_web/symbol_web.h"
#include "compute/instrument/text_corpus/text_corpus.h"

#include "../language_report.h"

#define PHONEME_PLACE platform_place_g_program_owner
// one length for every text, as Tamil arrives with nearly seven times the characters of Malayalam
#define PHONEME_LENGTH 480000u
#define PHONEME_RANKS 64u
#define PHONEME_WIDTH (PHONEME_RANKS * PHONEME_RANKS)
#define PHONEME_LEAST 5u
#define PHONEME_READS 3u

static const char *const s_reads[PHONEME_READS] = {"as written", "one alphabet", "one set of distinctions"};

// the texts at 4 bytes a symbol and twice the length, a copy of one, its ranks, and three squares for each
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// The square of a text and the count of its distinct symbols. 1, or 0 where the pool cannot meet the ranks
static int phoneme_read(const unsigned int *symbols, double *web, unsigned int *distinct)
{
    SymbolRanking ranking;
    if (!symbol_ranking_made(&(SymbolRankingCfg){
            .symbols = symbols, .count = PHONEME_LENGTH, .place = PHONEME_PLACE, .ranking = &ranking}))
    {
        return 0;
    }
    const int made = symbol_web(&ranking, PHONEME_RANKS, web);
    *distinct = ranking.distinct;
    symbol_ranking_released(&ranking);
    return made;
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    TextCorpus corpus;
    if (!text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                           .prefix = "drav_",
                                           .cap = PHONEME_LENGTH * 2u,
                                           .least = PHONEME_LENGTH,
                                           .place = PHONEME_PLACE,
                                           .corpus = &corpus}))
    {
        mmgr_line_put(line, "  the corpora did not read\n");
        return 1;
    }
    if (corpus.text_count < PHONEME_LEAST)
    {
        mmgr_line_put(line, "  too few languages loaded\n");
        return 0;
    }
    // The cells last to the end of the program and grow with the corpus: the persistent tier
    const unsigned long long texts = corpus.text_count;
    double *const values =
        (double *)platform_cell_cleared(texts * PHONEME_READS * PHONEME_WIDTH, EMBED_SIZEOF(double), PHONEME_PLACE,
                                        PLATFORM_TIER_PERSISTENT);
    LanguageFamilyRow *const rows = (LanguageFamilyRow *)platform_cell_cleared(
        texts * PHONEME_READS, EMBED_SIZEOF(LanguageFamilyRow), PHONEME_PLACE, PLATFORM_TIER_PERSISTENT);
    unsigned int *const aligned = (unsigned int *)platform_cell_cleared(PHONEME_LENGTH, EMBED_SIZEOF(unsigned int),
                                                                        PHONEME_PLACE, PLATFORM_TIER_PERSISTENT);
    unsigned int *const distinct = (unsigned int *)platform_cell_cleared(
        texts * PHONEME_READS, EMBED_SIZEOF(unsigned int), PHONEME_PLACE, PLATFORM_TIER_PERSISTENT);
    int ok = (values != EMBED_NULL) && (rows != EMBED_NULL) && (aligned != EMBED_NULL) && (distinct != EMBED_NULL);
    for (unsigned int read = 0u; read < PHONEME_READS; read += 1u)
    {
        for (unsigned int at = 0u; ok && (at < corpus.text_count); at += 1u)
        {
            const TextCorpusText *const text = &corpus.texts[at];
            const unsigned long long row = (read * texts) + at;
            double *const web = &values[row * PHONEME_WIDTH];
            rows[row] = (LanguageFamilyRow){.name = corpus.languages[text->language].name, .values = web};
            if (read != 0u)
            {
                indic_text_aligned(text->symbols, PHONEME_LENGTH, read == 2u, aligned);
            }
            ok = phoneme_read((read != 0u) ? aligned : text->symbols, web, &distinct[row]);
        }
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    mmgr_line_put(line, "  distinct symbols in the same length of text\n  ");
    language_report_name(line, "language", 12u);
    language_report_name(line, s_reads[0], 14u);
    language_report_name(line, s_reads[1], 14u);
    mmgr_line_put(line, "one set\n");
    for (unsigned int at = 0u; at < corpus.text_count; at += 1u)
    {
        mmgr_line_put(line, "  ");
        language_report_name(line, rows[at].name, 12u);
        language_report_count(line, distinct[at], 14u);
        language_report_count(line, distinct[texts + at], 14u);
        mmgr_line_decimal(line, distinct[(2ULL * texts) + at], 1u);
        mmgr_line_ch(line, '\n');
    }
    for (unsigned int read = 0u; read < PHONEME_READS; read += 1u)
    {
        const LanguageFamilyCfg family = {
            .rows = &rows[read * texts], .row_count = corpus.text_count, .width = PHONEME_WIDTH};
        language_report_dravidian(line, &family, s_reads[read]);
    }
    return 0;
}
