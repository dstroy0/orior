// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-020
//
// Does which symbol follows which pick a language out of a field of them?
//
//   Usage:  examples/language/build_language.sh identity [corpora]
//
// Four separate scalars failed this test. It leaves each text out, and the texts that remain describe
// every language. The text left out goes to the nearest. If the square carries a language, its own texts come home, and
// each scalar was a shadow of it.
//
// The program sweeps how many ranks the square retains. More ranks give a finer measurement of a smaller part of the
// alphabet, and nothing says that one width is right.
#include "compute/instrument/symbol_web/symbol_web.h"
#include "compute/instrument/text_corpus/text_corpus.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#define IDENTITY_PLACE platform_place_g_program_owner
// the least texts that leave a field after one is out
#define IDENTITY_TEXTS_LEAST 8u
// the most confusions that the report prints
#define IDENTITY_CONFUSED_MOST 8u
#define IDENTITY_SWEEPS 4u

static const unsigned int s_ranks[IDENTITY_SWEEPS] = {8u, 16u, 32u, 64u};

// a text of the language `was` that went to `went`, and how many did
typedef struct
{
    unsigned int was;
    unsigned int went;
    unsigned int count;
} IdentityConfused;

// the texts at 4 bytes a symbol, their ranks at as much, and a square of 64 ranks for each
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 30u;
}

static int identity_confused_order(const void *left, const void *right)
{
    const unsigned int one = ((const IdentityConfused *)left)->count;
    const unsigned int other = ((const IdentityConfused *)right)->count;
    return (one == other) ? 0 : ((one > other) ? -1 : 1);
}

// Each pair of a language and the wrong one that took a text of it, counted, into `confused`. The count of the pairs
static unsigned int identity_confused(const SymbolWebRow *rows, const unsigned int *found, unsigned int row_count,
                                      IdentityConfused *confused)
{
    unsigned int kept = 0u;
    for (unsigned int row = 0u; row < row_count; row += 1u)
    {
        if ((found[row] == rows[row].label) || (found[row] == SYMBOL_WEB_UNPLACED))
        {
            continue;
        }
        unsigned int at = 0u;
        while ((at < kept) && ((confused[at].was != rows[row].label) || (confused[at].went != found[row])))
        {
            at += 1u;
        }
        if (at == kept)
        {
            confused[kept] = (IdentityConfused){.was = rows[row].label, .went = found[row]};
            kept += 1u;
        }
        confused[at].count += 1u;
    }
    return kept;
}

static void identity_confused_put(VerbaLinea *line, const TextCorpus *corpus, const IdentityConfused *confused,
                                  unsigned int kept)
{
    if (kept == 0u)
    {
        mmgr_line_put(line, "\n  no text was placed in the wrong language at the widest square\n");
        return;
    }
    mmgr_line_put(line, "\n  where a text still goes wrong, at the widest square\n");
    for (unsigned int at = 0u; (at < kept) && (at < IDENTITY_CONFUSED_MOST); at += 1u)
    {
        mmgr_line_put(line, "    ");
        mmgr_line_put_columns(line, corpus->languages[confused[at].was].name, 14u);
        mmgr_line_put(line, " taken for ");
        mmgr_line_put_columns(line, corpus->languages[confused[at].went].name, 14u);
        mmgr_line_ch(line, ' ');
        mmgr_line_decimal(line, confused[at].count, 1u);
        mmgr_line_ch(line, '\n');
    }
}

// the line of one width: the ranks, how many of the rows went to their own label, and their share
static void identity_width_put(VerbaLinea *line, unsigned int ranks, const SymbolWebRow *rows,
                               const unsigned int *found, unsigned int row_count)
{
    unsigned int correct = 0u;
    for (unsigned int row = 0u; row < row_count; row += 1u)
    {
        correct += (found[row] == rows[row].label) ? 1u : 0u;
    }
    char cell[32];
    VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
    mmgr_line_put(&words, "the top ");
    mmgr_line_decimal(&words, ranks, 1u);
    mmgr_line_put(&words, " symbols");
    (void)mmgr_line_finish(&words);
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, cell, 22u);
    words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
    mmgr_line_decimal(&words, correct, 1u);
    mmgr_line_put(&words, " of ");
    mmgr_line_decimal(&words, row_count, 1u);
    (void)mmgr_line_finish(&words);
    mmgr_line_ch(line, ' ');
    mmgr_line_put_columns(line, cell, 14u);
    mmgr_line_ch(line, ' ');
    mmgr_line_fixed(line, (100.0 * (double)correct) / (double)row_count, 1u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " percent\n");
}

// The sweep over the widths. 1, or 0 where the pool cannot meet a cell
static int identity_swept(VerbaLinea *line, const TextCorpus *corpus)
{
    const unsigned int widest = s_ranks[IDENTITY_SWEEPS - 1u];
    const unsigned int texts = corpus->text_count;
    // Each cell lasts through the sweep and grows with the corpus: the persistent tier
    double *const values = (double *)platform_cell_cleared((unsigned long long)texts * widest * widest,
                                                           EMBED_SIZEOF(double), IDENTITY_PLACE,
                                                           PLATFORM_TIER_PERSISTENT);
    SymbolRanking *const rankings = (SymbolRanking *)platform_cell_cleared(
        texts, EMBED_SIZEOF(SymbolRanking), IDENTITY_PLACE, PLATFORM_TIER_PERSISTENT);
    SymbolWebRow *const rows = (SymbolWebRow *)platform_cell_cleared(texts, EMBED_SIZEOF(SymbolWebRow), IDENTITY_PLACE,
                                                                     PLATFORM_TIER_PERSISTENT);
    unsigned int *const found = (unsigned int *)platform_cell_cleared(texts, EMBED_SIZEOF(unsigned int), IDENTITY_PLACE,
                                                                      PLATFORM_TIER_PERSISTENT);
    IdentityConfused *const confused = (IdentityConfused *)platform_cell_cleared(
        (unsigned long long)texts * 2ULL, EMBED_SIZEOF(IdentityConfused), IDENTITY_PLACE, PLATFORM_TIER_PERSISTENT);
    int ok = (values != EMBED_NULL) && (rankings != EMBED_NULL) && (rows != EMBED_NULL) && (found != EMBED_NULL) &&
             (confused != EMBED_NULL);
    for (unsigned int text = 0u; ok && (text < texts); text += 1u)
    {
        ok = symbol_ranking_made(&(SymbolRankingCfg){.symbols = corpus->texts[text].symbols,
                                                     .count = corpus->texts[text].count,
                                                     .place = IDENTITY_PLACE,
                                                     .ranking = &rankings[text]});
    }
    int swept = 0;
    unsigned int kept = 0u;
    for (unsigned int sweep = 0u; ok && (sweep < IDENTITY_SWEEPS); sweep += 1u)
    {
        const unsigned int ranks = s_ranks[sweep];
        const unsigned int width = ranks * ranks;
        unsigned int row_count = 0u;
        for (unsigned int text = 0u; text < texts; text += 1u)
        {
            double *const web = &values[(unsigned long long)row_count * width];
            if (symbol_web(&rankings[text], ranks, web))
            {
                rows[row_count] = (SymbolWebRow){.values = web, .label = corpus->texts[text].language};
                row_count += 1u;
            }
        }
        if (row_count < IDENTITY_TEXTS_LEAST)
        {
            continue;
        }
        ok = symbol_web_leave_one_out(&(SymbolWebLeaveCfg){.rows = rows,
                                                           .row_count = row_count,
                                                           .label_count = corpus->language_count,
                                                           .width = width,
                                                           .found = found,
                                                           .place = IDENTITY_PLACE});
        if (ok)
        {
            identity_width_put(line, ranks, rows, found, row_count);
            kept = identity_confused(rows, found, row_count, confused);
            swept = 1;
        }
    }
    if (ok && swept)
    {
        // the confusions take at max a half of their cell, and the other half is the room of the sort
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = confused, .bytes = EMBED_SIZEOF(IdentityConfused),
                         .scratch = &confused[texts], .count = (embed_word)kept, .order = identity_confused_order);
        identity_confused_put(line, corpus, confused, kept);
    }
    return ok;
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    if (!platform_folder_is(folder))
    {
        mmgr_line_put(line, "  no corpora at ");
        mmgr_line_put(line, folder);
        mmgr_line_ch(line, '\n');
        return 1;
    }
    TextCorpus corpus;
    if (!text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                           .prefix = "lang_",
                                           .numbered = 1,
                                           .cap = TEXT_CORPUS_CAP,
                                           .least = TEXT_CORPUS_LEAST,
                                           .skip = TEXT_CORPUS_SKIP,
                                           .place = IDENTITY_PLACE,
                                           .corpus = &corpus}))
    {
        mmgr_line_put(line, "  the corpora did not read\n");
        return 1;
    }
    if (corpus.text_count < IDENTITY_TEXTS_LEAST)
    {
        mmgr_line_put(line, "  only ");
        mmgr_line_decimal(line, corpus.text_count, 1u);
        mmgr_line_put(line, " texts are long enough, which is too few to hold one out\n");
        return 1;
    }
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, corpus.text_count, 1u);
    mmgr_line_put(line, " texts over ");
    mmgr_line_decimal(line, corpus.language_count, 1u);
    mmgr_line_put(line, " languages. Guessing gets ");
    mmgr_line_fixed(line, 100.0 / (double)corpus.language_count, 1u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " percent\n\n  ");
    mmgr_line_put_columns(line, "ranks retained", 22u);
    mmgr_line_ch(line, ' ');
    mmgr_line_put_columns(line, "correct", 14u);
    mmgr_line_put(line, " share\n");
    if (!identity_swept(line, &corpus))
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    return 0;
}
