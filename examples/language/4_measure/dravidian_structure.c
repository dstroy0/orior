// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-015
//
// The measurement scored against a family whose branches have an order, for Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh dravidian_structure [corpora]
//
// The earlier result on families scores against a tree that comes from cognates. Where the measurement and the tree
// disagree, nothing says which is wrong. This program asks a harder question of the same measurement.
//
// language_family.h states the order before the program computes a distance. It gives three distances that must rise,
// and three Indo-Aryan languages that must all fall outside the Dravidian set.
//
// The program cuts every text to one length. Tamil arrives with nearly seven times the characters of Malayalam. A
// measurement that moves with the amount of text puts those two at opposite ends for a reason in neither language.
#include "compute/instrument/language_family/language_family.h"
#include "compute/instrument/symbol_web/symbol_web.h"
#include "compute/instrument/text_corpus/text_corpus.h"
#include "platform/platform.h"

#include "../language_report.h"

#define DRAVIDIAN_PLACE platform_place_g_program_owner
#define DRAVIDIAN_LENGTH 480000u
#define DRAVIDIAN_RANKS 64u
#define DRAVIDIAN_WIDTH (DRAVIDIAN_RANKS * DRAVIDIAN_RANKS)
// the least languages that make a field
#define DRAVIDIAN_LEAST 5u

// the texts at 4 bytes a symbol and twice the length, their ranks, and a square for each
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

static const char *dravidian_answer(int holds)
{
    return holds ? "yes" : "no";
}

// The square of each text that is long enough, cut to the length, into the rows. The count of the rows, or the count of
// the texts and one more where the pool cannot meet a cell
static unsigned int dravidian_rows(VerbaLinea *line, const TextCorpus *corpus, LanguageFamilyRow *rows, double *values)
{
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < corpus->text_count; at += 1u)
    {
        const TextCorpusText *const text = &corpus->texts[at];
        const char *const name = corpus->languages[text->language].name;
        if (text->count < DRAVIDIAN_LENGTH)
        {
            mmgr_line_put(line, "  ");
            mmgr_line_put(line, name);
            mmgr_line_put(line, " holds only ");
            mmgr_line_decimal(line, text->count, 1u);
            mmgr_line_put(line, " characters and is left out\n");
            continue;
        }
        SymbolRanking ranking;
        if (!symbol_ranking_made(&(SymbolRankingCfg){.symbols = text->symbols,
                                                     .count = DRAVIDIAN_LENGTH,
                                                     .place = DRAVIDIAN_PLACE,
                                                     .ranking = &ranking}))
        {
            return corpus->text_count + 1u;
        }
        double *const web = &values[(unsigned long long)kept * DRAVIDIAN_WIDTH];
        if (symbol_web(&ranking, DRAVIDIAN_RANKS, web))
        {
            rows[kept] = (LanguageFamilyRow){.name = name, .values = web};
            kept += 1u;
        }
        symbol_ranking_released(&ranking);
    }
    return kept;
}

static void dravidian_graded_put(VerbaLinea *line, const LanguageFamilyDravidian *found)
{
    mmgr_line_put(line, "    tamil to malayalam            ");
    mmgr_line_fixed(line, found->pair, 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "\n    kannada to the nearer of them ");
    mmgr_line_fixed(line, found->kannada, 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "\n    telugu to the nearer of them  ");
    mmgr_line_fixed(line, found->telugu, 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "\n    the predicted order holds: ");
    mmgr_line_put(line, dravidian_answer(found->order_holds));
    mmgr_line_ch(line, '\n');
}

static void dravidian_mean_put(VerbaLinea *line, const char *label, double mean, unsigned int pairs)
{
    mmgr_line_put(line, label);
    mmgr_line_fixed(line, mean, 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " over ");
    mmgr_line_decimal(line, pairs, 1u);
    mmgr_line_put(line, " pairs\n");
}

static void dravidian_apart_put(VerbaLinea *line, const LanguageFamilyCfg *family, const LanguageFamilyDravidian *found)
{
    dravidian_mean_put(line, "\n    dravidian to dravidian        ", found->within, found->within_count);
    dravidian_mean_put(line, "    dravidian to indo aryan       ", found->across, found->across_count);
    mmgr_line_put(line, "    the family sits apart: ");
    mmgr_line_put(line, dravidian_answer(found->apart_holds));
    mmgr_line_put(line, "\n    every dravidian language's nearest is dravidian: ");
    mmgr_line_put(line, dravidian_answer(found->stray_count == 0u));
    for (unsigned int at = 0u; at < found->stray_count; at += 1u)
    {
        mmgr_line_put(line, ", ");
        mmgr_line_put(line, family->rows[found->strays[at]].name);
    }
    mmgr_line_put(line, (found->stray_count != 0u) ? " leaves\n" : "\n");
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    TextCorpus corpus;
    if (!text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                           .prefix = "drav_",
                                           .cap = DRAVIDIAN_LENGTH * 2u,
                                           .place = DRAVIDIAN_PLACE,
                                           .corpus = &corpus}))
    {
        mmgr_line_put(line, "  the corpora did not read\n");
        return 1;
    }
    if (corpus.text_count < DRAVIDIAN_LEAST)
    {
        mmgr_line_put(line, "  too few languages loaded\n");
        return 0;
    }
    // Both cells last to the end of the program and grow with the corpus: the persistent tier
    double *const values =
        (double *)platform_cell_cleared((unsigned long long)corpus.text_count * DRAVIDIAN_WIDTH, EMBED_SIZEOF(double),
                                        DRAVIDIAN_PLACE, PLATFORM_TIER_PERSISTENT);
    LanguageFamilyRow *const rows = (LanguageFamilyRow *)platform_cell_cleared(
        corpus.text_count, EMBED_SIZEOF(LanguageFamilyRow), DRAVIDIAN_PLACE, PLATFORM_TIER_PERSISTENT);
    const unsigned int kept = ((values != EMBED_NULL) && (rows != EMBED_NULL))
                                  ? dravidian_rows(line, &corpus, rows, values)
                                  : (corpus.text_count + 1u);
    if (kept > corpus.text_count)
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    if (kept < DRAVIDIAN_LEAST)
    {
        mmgr_line_put(line, "  too few languages loaded\n");
        return 0;
    }
    const LanguageFamilyCfg family = {.rows = rows, .row_count = kept, .width = DRAVIDIAN_WIDTH};
    mmgr_line_put(line, "  every text cut to ");
    mmgr_line_decimal(line, DRAVIDIAN_LENGTH, 1u);
    mmgr_line_put(line, " characters\n\n");
    language_report_distances(line, &family);
    const LanguageFamilyDravidian found = language_family_dravidian(&family);
    mmgr_line_put(line, "\n  what was predicted, and what came back\n");
    if (found.graded)
    {
        dravidian_graded_put(line, &found);
    }
    if (found.nearest_known)
    {
        dravidian_apart_put(line, &family, &found);
    }
    return 0;
}
