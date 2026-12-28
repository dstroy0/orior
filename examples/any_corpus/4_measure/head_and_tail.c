// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ANY-4-002
//
// The ratio of the null to the corpus for every symbol, with the common half beside the rare one.
//
//   Usage:  examples/any_corpus/build_any_corpus.sh head_and_tail corpus.sym [more.sym ...]
//
// The detector of bounds in the bench gives one symbol, the one with the most even gaps. It refuses a symbol that comes
// less than once in 64. That refusal lets only a common symbol through, and every result of it describes the head of
// the counts.
//
// By the law of Zipf the head has most of the symbols and the tail has the information. The surprise of a symbol is
// -log p, and each of the many rare symbols gives more of it. This program takes every symbol and not one, and the two
// halves stand side by side.
#include "base/arith/arith.h"
#include "platform/platform.h"

#include "../byte_corpus.h"

#define HALVES_PLACE platform_place_g_program_owner
// how near to 1 a ratio is the null
#define HALVES_NULL 0.02

// a corpus at 4 bytes a symbol, and its drawn order
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// The row of one corpus. 1, or 0 where the pool cannot meet a cell
static int halves_corpus_put(VerbaLinea *line, const char *path)
{
    ByteCorpus corpus;
    ByteCorpusHalves halves;
    char name[BYTE_CORPUS_NAME];
    const ByteCorpusAnswer answer = byte_corpus_read(path, 0u, HALVES_PLACE, &corpus);
    if (answer == BYTE_CORPUS_ABSENT)
    {
        mmgr_line_put(line, "  no corpus at ");
        mmgr_line_put(line, path);
        mmgr_line_ch(line, '\n');
        return 1;
    }
    // the cell goes back at the end of this call: the temporary tier
    unsigned int *const room = (unsigned int *)platform_cell_taken(
        ((unsigned long long)corpus.count + 1ULL) * EMBED_SIZEOF(unsigned int), HALVES_PLACE, PLATFORM_TIER_TEMPORARY);
    const int ok = (answer == BYTE_CORPUS_READ) && (room != EMBED_NULL);
    byte_corpus_name(path, 1, name);
    if (ok)
    {
        mmgr_line_put(line, "  ");
        byte_corpus_name_put(line, name, 32u);
    }
    if (ok && byte_corpus_against_null(corpus.symbols, corpus.count, room, &halves))
    {
        unsigned int scored = 0u;
        for (unsigned int symbol = 0u; symbol < BYTE_CORPUS_WIDTH; symbol += 1u)
        {
            scored += (corpus.counts[symbol] >= BYTE_CORPUS_USES_LEAST) ? 1u : 0u;
        }
        byte_corpus_number_put(line, halves.head, 4u, 10u);
        byte_corpus_number_put(line, halves.tail, 4u, 10u);
        byte_corpus_count_put(line, scored, 9u);
        mmgr_line_put(line, (arith_abs(halves.tail - 1.0) < HALVES_NULL)
                                ? "at the null\n"
                                : ((halves.tail < 1.0) ? "clustered\n" : "more even than chance\n"));
    }
    else if (ok)
    {
        mmgr_line_put(line, "too few symbols cleared the occurrence floor\n");
    }
    platform_cell_released(room, HALVES_PLACE);
    byte_corpus_released(&corpus);
    return ok;
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    if (argc < 2)
    {
        mmgr_line_put(line, "usage: head_and_tail corpus.sym [more.sym ...]\n");
        return 1;
    }
    mmgr_line_put(line, "  ");
    byte_corpus_name_put(line, "corpus", 32u);
    byte_corpus_name_put(line, "head", 10u);
    byte_corpus_name_put(line, "tail", 10u);
    byte_corpus_name_put(line, "scored", 9u);
    mmgr_line_put(line, "what it means\n");
    for (int at = 1; at < argc; at += 1)
    {
        if (!halves_corpus_put(line, argv[at]))
        {
            mmgr_line_put(line, "  the pool cannot hold the corpus\n");
            return 1;
        }
    }
    mmgr_line_put(line, "\n  a memoryless corpus returns 1.00 on both, because its distance from the\n"
                        "  reference is zero by construction. Natural text returns 0.48 to 0.76 on the tail\n"
                        "  and the head is not comparable between corpora of different lengths\n");
    return 0;
}
