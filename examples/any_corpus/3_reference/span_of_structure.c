// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ANY-3-003
//
// The span at which the signal of a measurement lives, by how much the null takes away.
//
//   Usage:  examples/any_corpus/build_any_corpus.sh span_of_structure corpus.sym [more.sym ...]
//
// The null of the other examples shuffles single symbols. It keeps the count of each symbol and takes every arrangement
// away at once. That cannot say at which span the structure lives.
//
// This one cuts the corpus into blocks of B symbols and shuffles the blocks. That keeps every arrangement shorter than
// B and takes away every longer one. A sweep of B shows where the signal is. The bound of a word comes back every few
// symbols, and a small B must have it. A rare symbol comes in bursts, as a passage is about the thing that it names.
// That arrangement is as long as a passage, and it needs a much larger B.
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#include "../byte_corpus.h"

#define SPAN_PLACE platform_place_g_program_owner
#define SPAN_COUNT 7u

static const unsigned int s_spans[SPAN_COUNT] = {1u, 8u, 32u, 128u, 512u, 2048u, 8192u};

// a corpus at 4 bytes a symbol, its shuffled blocks and their order
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// The blocks of `span` symbols in a drawn order into `out`. `order` has room for the count of the symbols
static void span_blocks_shuffled(const ByteCorpus *corpus, unsigned int span, unsigned int *order, unsigned int *out)
{
    const unsigned int blocks = (corpus->count + span - 1u) / span;
    ZetaTwister twister;
    unsigned int put = 0u;
    for (unsigned int at = 0u; at < blocks; at += 1u)
    {
        order[at] = at;
    }
    twister_seed(&twister, BYTE_CORPUS_SEED);
    byte_corpus_shuffled(&twister, order, blocks);
    for (unsigned int at = 0u; at < blocks; at += 1u)
    {
        const unsigned int start = order[at] * span;
        // the last block of the corpus can be short
        const unsigned int size = ((corpus->count - start) < span) ? (corpus->count - start) : span;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &out[put], .src = &corpus->symbols[start],
                   .bytes = (embed_word)size * EMBED_SIZEOF(unsigned int));
        put += size;
    }
}

// The table of one corpus. 1, or 0 where the pool cannot meet a cell
static int span_corpus_put(VerbaLinea *line, const char *path)
{
    ByteCorpus corpus;
    DispersionUses live[BYTE_CORPUS_WIDTH];
    char name[BYTE_CORPUS_NAME];
    const ByteCorpusAnswer answer = byte_corpus_read(path, 0u, SPAN_PLACE, &corpus);
    if (answer == BYTE_CORPUS_ABSENT)
    {
        mmgr_line_put(line, "  no corpus at ");
        mmgr_line_put(line, path);
        mmgr_line_ch(line, '\n');
        return 1;
    }
    // the cell goes back at the end of this call: the temporary tier
    unsigned int *const room = (unsigned int *)platform_cell_taken(
        ((2ULL * corpus.count) + 1ULL) * EMBED_SIZEOF(unsigned int), SPAN_PLACE, PLATFORM_TIER_TEMPORARY);
    const int ok = (answer == BYTE_CORPUS_READ) && (room != EMBED_NULL);
    if (ok)
    {
        byte_corpus_name(path, 0, name);
        mmgr_line_put(line, name);
        mmgr_line_put(line, "\n  ");
        byte_corpus_name_put(line, "block", 10u);
        byte_corpus_name_put(line, "head", 10u);
        byte_corpus_name_put(line, "tail", 10u);
        mmgr_line_put(line, "retains\n");
        dispersion_counted(corpus.symbols, corpus.count, BYTE_CORPUS_WIDTH, live);
    }
    for (unsigned int at = 0u; ok && (at < SPAN_COUNT); at += 1u)
    {
        DispersionUses null[BYTE_CORPUS_WIDTH];
        ByteCorpusHalves halves;
        span_blocks_shuffled(&corpus, s_spans[at], room, &room[corpus.count]);
        dispersion_counted(&room[corpus.count], corpus.count, BYTE_CORPUS_WIDTH, null);
        if (!byte_corpus_halves(live, null, &halves))
        {
            continue;
        }
        mmgr_line_put(line, "  ");
        byte_corpus_count_put(line, s_spans[at], 10u);
        byte_corpus_number_put(line, halves.head, 4u, 10u);
        byte_corpus_number_put(line, halves.tail, 4u, 10u);
        mmgr_line_put(line, "everything shorter than ");
        mmgr_line_decimal(line, s_spans[at], 1u);
        mmgr_line_ch(line, '\n');
    }
    mmgr_line_put(line, ok ? "\n" : "");
    platform_cell_released(room, SPAN_PLACE);
    byte_corpus_released(&corpus);
    return ok;
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    if (argc < 2)
    {
        mmgr_line_put(line, "usage: span_of_structure corpus.sym [more.sym ...]\n");
        return 1;
    }
    for (int at = 1; at < argc; at += 1)
    {
        if (!span_corpus_put(line, argv[at]))
        {
            mmgr_line_put(line, "  the pool cannot hold the corpus\n");
            return 1;
        }
    }
    mmgr_line_put(line, "  a block of one destroys every arrangement, the plain null permutation\n"
                        "  the span where the reading returns to that value is where its signal lives\n");
    return 0;
}
