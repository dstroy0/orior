// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ANY-4-001
//
// What one anchor costs, from the histogram alone.
//
//   Usage:  examples/any_corpus/build_any_corpus.sh collision_entropy corpus.sym [more.sym ...]
//
// An anchor that knows nothing of its needle lets 2^-H2 of the places pass. A cascade of k of them must leave
// N 2^(-k H2), and every anchor must cut by the same factor. Thus 2^H2 is a prediction to check against a cut. It is
// never a value to fit.
//
// The entropy comes from the histogram of the symbols, with no anchor and no sample. It has nothing of what a sweep of
// anchors measures. Against a sweep of four anchors on English, the histogram gives 3.764 bits and the sweep 3.735.
// They agree to 0.8 percent, and one number of a histogram gives four orders of magnitude of survivors to 21 percent.
#include "base/arith/arith.h"
#include "compute/instrument/symbol_entropy/symbol_entropy.h"
#include "platform/platform.h"

#include "../byte_corpus.h"

#define COLLISION_PLACE platform_place_g_program_owner

// a corpus at 4 bytes a symbol
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    if (argc < 2)
    {
        mmgr_line_put(line, "usage: collision_entropy corpus.sym [more.sym ...]\n");
        return 1;
    }
    mmgr_line_put(line, "  ");
    byte_corpus_name_put(line, "corpus", 32u);
    byte_corpus_name_put(line, "H2 bits", 8u);
    byte_corpus_name_put(line, "cut 2^H2", 10u);
    byte_corpus_name_put(line, "top sym", 9u);
    byte_corpus_name_put(line, "symbols", 9u);
    byte_corpus_name_put(line, "depth", 9u);
    mmgr_line_put(line, "length\n");
    for (int at = 1; at < argc; at += 1)
    {
        ByteCorpus corpus;
        SymbolCollision collision;
        char name[BYTE_CORPUS_NAME];
        const ByteCorpusAnswer answer = byte_corpus_read(argv[at], 0u, COLLISION_PLACE, &corpus);
        if (answer == BYTE_CORPUS_NO_ROOM)
        {
            mmgr_line_put(line, "  the pool cannot hold the corpus\n");
            return 1;
        }
        if (answer == BYTE_CORPUS_ABSENT)
        {
            mmgr_line_put(line, "  no corpus at ");
            mmgr_line_put(line, argv[at]);
            mmgr_line_ch(line, '\n');
            continue;
        }
        if (symbol_collision(corpus.counts, BYTE_CORPUS_WIDTH, &collision))
        {
            byte_corpus_name(argv[at], 1, name);
            mmgr_line_put(line, "  ");
            byte_corpus_name_put(line, name, 32u);
            byte_corpus_number_put(line, collision.bits, 3u, 8u);
            byte_corpus_number_put(line, collision.cut, 2u, 10u);
            byte_corpus_number_put(line, collision.top, 3u, 9u);
            byte_corpus_count_put(line, collision.distinct, 9u);
            // how many anchors bring the survivors down to the one true place. One symbol alone never does
            if (collision.bits > 0.0)
            {
                byte_corpus_number_put(line, arith_log2((double)corpus.count) / collision.bits, 2u, 9u);
            }
            else
            {
                byte_corpus_name_put(line, "inf", 9u);
            }
            mmgr_line_decimal(line, corpus.count, 1u);
            mmgr_line_ch(line, '\n');
        }
        byte_corpus_released(&corpus);
    }
    return 0;
}
