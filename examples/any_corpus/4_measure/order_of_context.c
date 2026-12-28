// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ANY-4-005
//
// Does the information in a text close at a finite order, and where does the estimate stop?
//
//   Usage:  examples/any_corpus/build_any_corpus.sh order_of_context corpus.txt [more.txt ...]
//
// The entropy of a block of n symbols is a sum of n conditional entropies, by the chain rule. Each one is what that
// order predicts and the orders below it cannot. The text closes if those parts go to zero.
//
// The first answer was wrong, and how it was wrong is the useful part. Over 400,000 characters the parts rose to order
// 4 and fell, and that looked as if the text closed. Over six million they rise to order 5, and the value there is
// above any that order 4 had. The peak moves with the size of the text. That is an estimate that runs out of samples,
// and no property of a text.
//
// Thus the program tests the estimate where arithmetic gives the answer. The symbols of a shuffle are independent. A
// block of n of them has n times the entropy of one, and the rest of the estimate is its error. The error over what
// too few samples predict must be one curve for every text. A text that leaves the curve says that the estimate fails.
//
// A match stands beside it, as a match has no such wall. At each place, the shortest run that the window behind has not
// seen says how much the window knows. A count can follow four symbols, and a match follows a quarter of a million.
#include "base/arith/arith.h"
#include "compute/instrument/match_rate/match_rate.h"
#include "compute/instrument/symbol_entropy/symbol_entropy.h"
#include "compute/instrument/symbol_web/symbol_web.h"
#include "compute/instrument/text_corpus/text_corpus.h"
#include "platform/platform.h"

#include "../byte_corpus.h"

#define CONTEXT_PLACE platform_place_g_program_owner
#define CONTEXT_CAP 4000000u
#define CONTEXT_LEAST 300000u
// the common symbols that keep a rank of their own, with one rank more for all the others
#define CONTEXT_RANKS 12u
#define CONTEXT_ORDERS 7u
// 12 to the power of 7
#define CONTEXT_BLOCKS 35831808u
#define CONTEXT_WINDOWS 4u
#define CONTEXT_SAMPLES 800u
#define CONTEXT_LONGEST 400u
#define CONTEXT_SCRAMBLE 256u
#define CONTEXT_BYTE_MOST 255u

static const unsigned int s_windows[CONTEXT_WINDOWS] = {1024u, 4096u, 16384u, 65536u};

// a text at 4 bytes a symbol, its ranks and their drawn order, and a count for each block of seven ranks
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 29u;
}

// The symbols of a text as ranks below CONTEXT_RANKS into `coded`. 1, or 0 where the pool cannot meet the ranks
static int context_coded(const unsigned int *symbols, unsigned int count, unsigned int *coded)
{
    SymbolRanking ranking;
    if (!symbol_ranking_made(
            &(SymbolRankingCfg){.symbols = symbols, .count = count, .place = CONTEXT_PLACE, .ranking = &ranking}))
    {
        return 0;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        coded[at] = (ranking.ranks[at] < (CONTEXT_RANKS - 1u)) ? ranking.ranks[at] : (CONTEXT_RANKS - 1u);
    }
    symbol_ranking_released(&ranking);
    return 1;
}

// what each order adds, and the error of the estimate on a shuffle. `counts` has room for every block
static void context_orders_put(VerbaLinea *line, unsigned int *coded, unsigned int count, unsigned int *counts)
{
    double single = 0.0;
    double before = 0.0;
    unsigned int seen = 0u;
    SymbolBlocksCfg cfg = {.symbols = coded, .count = count, .width = CONTEXT_RANKS, .counts = counts};
    mmgr_line_put(line, "  what each order adds, in bits per symbol\n    ");
    for (unsigned int order = 1u; order <= CONTEXT_ORDERS; order += 1u)
    {
        double bits = 0.0;
        cfg.order = order;
        (void)symbol_blocks(&cfg, &bits, &seen);
        single = (order == 1u) ? bits : single;
        mmgr_line_put(line, (order == 1u) ? "" : "  ");
        mmgr_line_fixed(line, bits - before, 4u, 0u, EMBED_FALSE);
        before = bits;
    }
    mmgr_line_put(line, "\n  the estimator's own error, over what pure undersampling predicts\n    ");
    Pcg64 draw;
    pcg64_seeded(&draw, BYTE_CORPUS_SEED);
    pcg64_shuffled(&draw, coded, count);
    for (unsigned int order = 1u; order <= CONTEXT_ORDERS; order += 1u)
    {
        double bits = 0.0;
        cfg.order = order;
        (void)symbol_blocks(&cfg, &bits, &seen);
        const double taken = (double)count - (double)order + 1.0;
        const double predicted = ((double)seen - 1.0) / (2.0 * taken * arith_log(2.0));
        if (predicted > 0.0)
        {
            mmgr_line_fixed(line, (((double)order * single) - bits) / predicted, 3u, 0u, EMBED_FALSE);
        }
        else
        {
            mmgr_line_put(line, "none");
        }
        mmgr_line_put(line, "  ");
    }
    mmgr_line_put(line, "\n  a value near one is undersampling alone; leaving it means the reading is\n"
                        "  outside its range from that order on\n");
}

// the rate of some symbols by a match, at each window
static void context_rates_put(VerbaLinea *line, const char *label, const unsigned int *symbols, unsigned int count)
{
    mmgr_line_put(line, "  ");
    byte_corpus_name_put(line, label, 12u);
    for (unsigned int at = 0u; at < CONTEXT_WINDOWS; at += 1u)
    {
        double rate = 0.0;
        Pcg64 draw;
        pcg64_seeded(&draw, BYTE_CORPUS_SEED);
        mmgr_line_put(line, (at == 0u) ? "" : "  ");
        if (match_rate(&(MatchRateCfg){.symbols = symbols,
                                       .count = count,
                                       .window = s_windows[at],
                                       .samples = CONTEXT_SAMPLES,
                                       .longest = CONTEXT_LONGEST,
                                       .draw = &draw},
                       &rate))
        {
            mmgr_line_fixed(line, rate, 4u, 9u, EMBED_FALSE);
        }
        else
        {
            mmgr_line_put_right(line, "short", 9u);
        }
    }
    mmgr_line_ch(line, '\n');
}

// The report on one text. `room` holds a text, and `counts` every block. 1, or 0 where the pool cannot meet a cell
static int context_text_put(VerbaLinea *line, const char *name, const unsigned int *symbols, unsigned int count,
                            unsigned int *room, unsigned int *counts)
{
    if (!context_coded(symbols, count, room))
    {
        return 0;
    }
    mmgr_line_put(line, name);
    mmgr_line_put(line, ", ");
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_put(line, " characters folded to ");
    mmgr_line_decimal(line, CONTEXT_RANKS, 1u);
    mmgr_line_put(line, " symbols\n");
    context_orders_put(line, room, count, counts);
    // The symbols in a drawn order inside each block. The drift from block to block stays, and nothing inside one does
    ZetaTwister twister;
    twister_seed(&twister, BYTE_CORPUS_SEED);
    for (unsigned int at = 0u; at < CONTEXT_LEAST; at += 1u)
    {
        room[at] = (symbols[at] < CONTEXT_BYTE_MOST) ? symbols[at] : CONTEXT_BYTE_MOST;
    }
    for (unsigned int start = 0u; start < CONTEXT_LEAST; start += CONTEXT_SCRAMBLE)
    {
        const unsigned int left = CONTEXT_LEAST - start;
        byte_corpus_shuffled(&twister, &room[start], (left < CONTEXT_SCRAMBLE) ? left : CONTEXT_SCRAMBLE);
    }
    mmgr_line_put(line, "\n  bits per symbol by matching, as the window behind each position grows\n  ");
    byte_corpus_name_put(line, "", 12u);
    for (unsigned int at = 0u; at < CONTEXT_WINDOWS; at += 1u)
    {
        char cell[32];
        VerbaLinea number = mmgr_line_over(cell, EMBED_SIZEOF(cell));
        mmgr_line_decimal(&number, s_windows[at], 1u);
        (void)mmgr_line_finish(&number);
        mmgr_line_put(line, (at == 0u) ? "" : "  ");
        mmgr_line_put_right(line, cell, 9u);
    }
    mmgr_line_ch(line, '\n');
    context_rates_put(line, "as written", symbols, count);
    context_rates_put(line, "scrambled", room, CONTEXT_LEAST);
    mmgr_line_put(line, "\n  a rate still falling at the widest window means the text holds something\n"
                        "  at that distance, and the scrambled row must not fall at all\n\n");
    return 1;
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    if (argc < 2)
    {
        mmgr_line_put(line, "usage: order_of_context corpus.txt [more.txt ...]\n");
        return 1;
    }
    // Both cells last to the end of the program, past the cells of each text: the persistent tier
    unsigned int *const room = (unsigned int *)platform_cell_cleared(CONTEXT_CAP, EMBED_SIZEOF(unsigned int),
                                                                     CONTEXT_PLACE, PLATFORM_TIER_PERSISTENT);
    unsigned int *const counts = (unsigned int *)platform_cell_cleared(CONTEXT_BLOCKS, EMBED_SIZEOF(unsigned int),
                                                                       CONTEXT_PLACE, PLATFORM_TIER_PERSISTENT);
    int ok = (room != EMBED_NULL) && (counts != EMBED_NULL);
    for (int at = 1; ok && (at < argc); at += 1)
    {
        unsigned int *symbols = EMBED_NULL;
        unsigned int count = 0u;
        unsigned long long size = 0ULL;
        char name[BYTE_CORPUS_NAME];
        if (!platform_file_size(argv[at], &size))
        {
            continue;
        }
        ok = text_corpus_file(&(TextCorpusFileCfg){
            .path = argv[at], .cap = CONTEXT_CAP, .place = CONTEXT_PLACE, .symbols = &symbols, .count = &count});
        byte_corpus_name(argv[at], 1, name);
        if (ok && (count < CONTEXT_LEAST))
        {
            mmgr_line_put(line, "  ");
            byte_corpus_name_put(line, name, 24u);
            mmgr_line_put(line, "too short\n");
        }
        else if (ok)
        {
            ok = context_text_put(line, name, symbols, count, room, counts);
        }
        platform_cell_released(symbols, CONTEXT_PLACE);
    }
    if (!ok)
    {
        mmgr_line_put(line, "  a text did not read, or the pool cannot hold it\n");
        return 1;
    }
    return 0;
}
