// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ART-4-001
//
// A picture as one line of bytes, with nothing said about it, gives its own width back.
//
//   Usage:  examples/art/build_art.sh a_picture_returns_its_width corpus.sym [more.sym ...]
//
// A pixel and the pixel below it are one width apart in the line. The two agree more often than two bytes at another
// distance do, and the width is thus the lag with the most agreement.
//
// Two controls bound the answer. Even noise agrees with itself at 1 / 256 at each lag, and it has no width to find. A
// ramp whose value is the row plus the column agrees at one less than its width. One step down and one step back gives
// the same value. That is the true structure of the ramp, and not the width of its rows.
//
// The agreement of a line alone says nothing. A shuffle of the same bytes thus stands beside each row.
#include "compute/instrument/pcg64/pcg64.h"
#include "memoria_operor/memoria_operor.h"

#include "../../any_corpus/byte_corpus.h"
#include "../painting.h"

#define WIDTH_PLACE platform_place_g_program_owner
#define WIDTH_LEAST 20000u
#define WIDTH_LAGS 1200u
#define WIDTH_STRIDE 7u
#define WIDTH_TOP 6u
#define WIDTH_SEED 0x51F7u

// a lag, how many of the places agree at it, and how many the test took
typedef struct
{
    unsigned int lag;
    double agreement;
} WidthMark;

// a corpus as symbols of four bytes, and its shuffle
unsigned long long program_pool_bytes(int count, char **words)
{
    unsigned long long most = 0ULL;
    for (int at = 1; at < count; at += 1)
    {
        unsigned long long bytes = 0ULL;
        most = (platform_file_size(words[at], &bytes) && (bytes > most)) ? bytes : most;
    }
    return (most * 16ULL) + (1ULL << 24u);
}

// The share of the places that equal the place one lag on. The test takes each seventh place, as 7 divides few widths
static double width_agreement(const unsigned int *symbols, unsigned int count, unsigned int lag)
{
    unsigned int same = 0u;
    unsigned int tried = 0u;
    for (unsigned int at = 0u; (at + lag) < count; at += WIDTH_STRIDE)
    {
        same += (symbols[at] == symbols[at + lag]) ? 1u : 0u;
        tried += 1u;
    }
    return (tried != 0u) ? ((double)same / (double)tried) : 0.0;
}

// the highest agreement first, and the longer lag first of two that are equal
static int width_order(const void *left, const void *right)
{
    const WidthMark *const one = (const WidthMark *)left;
    const WidthMark *const other = (const WidthMark *)right;
    if (one->agreement != other->agreement)
    {
        return (one->agreement > other->agreement) ? -1 : 1;
    }
    return (one->lag > other->lag) ? -1 : ((one->lag < other->lag) ? 1 : 0);
}

// Every lag below the bound with its agreement, the strongest first. The answer is how many there are
static unsigned int width_marks(const unsigned int *symbols, unsigned int count, WidthMark marks[WIDTH_LAGS])
{
    static WidthMark s_spare[WIDTH_LAGS];
    const unsigned int bound = ((count / 4u) < WIDTH_LAGS) ? (count / 4u) : WIDTH_LAGS;
    unsigned int held = 0u;
    for (unsigned int lag = 1u; lag < bound; lag += 1u)
    {
        marks[held] = (WidthMark){.lag = lag, .agreement = width_agreement(symbols, count, lag)};
        held += 1u;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = marks, .bytes = EMBED_SIZEOF(WidthMark), .scratch = s_spare,
                     .count = (embed_word)held, .order = width_order);
    return held;
}

// The strongest lag with its fraction. A period between two whole lags divides its agreement over both of them
static double width_period(const unsigned int *symbols, unsigned int count, const WidthMark *top)
{
    const double above = width_agreement(symbols, count, top->lag + 1u);
    const double below = (top->lag > 1u) ? width_agreement(symbols, count, top->lag - 1u) : 0.0;
    const double beside = (above >= below) ? above : below;
    const double whole = top->agreement + beside;
    const double share = (whole > 0.0) ? (beside / whole) : 0.0;
    return (double)top->lag + ((above >= below) ? share : -share);
}

// one corpus as a row. 0 where the pool cannot meet the shuffle
static int width_row_put(VerbaLinea *line, const char *path, const ByteCorpus *corpus)
{
    static WidthMark s_marks[WIDTH_LAGS];
    static WidthMark s_dead[WIDTH_LAGS];
    char name[BYTE_CORPUS_NAME];
    char lag[16];
    VerbaLinea words = mmgr_line_over(lag, EMBED_SIZEOF(lag));
    Pcg64 draw;
    const unsigned long long bytes = (unsigned long long)corpus->count * EMBED_SIZEOF(unsigned int);
    unsigned int *const shuffled = (unsigned int *)platform_cell_taken(bytes, WIDTH_PLACE, PLATFORM_TIER_TEMPORARY);
    if (shuffled == EMBED_NULL)
    {
        return 0;
    }
    (void)width_marks(corpus->symbols, corpus->count, s_marks);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shuffled, .src = corpus->symbols, .bytes = (embed_word)bytes);
    pcg64_seeded(&draw, WIDTH_SEED);
    pcg64_shuffled(&draw, shuffled, corpus->count);
    (void)width_marks(shuffled, corpus->count, s_dead);
    platform_cell_released(shuffled, WIDTH_PLACE);

    byte_corpus_name(path, 1, name);
    mmgr_line_decimal(&words, s_marks[0].lag, 1u);
    (void)mmgr_line_finish(&words);
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, name, 23u);
    mmgr_line_put_columns(line, lag, 10u);
    painting_number_put(line, s_marks[0].agreement, 4u, 10u);
    painting_number_put(line, s_dead[0].agreement, 4u, 12u);
    painting_number_put(line, width_period(corpus->symbols, corpus->count, &s_marks[0]), 3u, 10u);
    for (unsigned int at = 0u; at < WIDTH_TOP; at += 1u)
    {
        mmgr_line_put(line, (at != 0u) ? " " : "");
        mmgr_line_decimal(line, s_marks[at].lag, 1u);
    }
    mmgr_line_ch(line, '\n');
    return 1;
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    if (argc < 2)
    {
        mmgr_line_put(line, "usage: a_picture_returns_its_width corpus.sym [more.sym ...]\n");
        return 1;
    }
    mmgr_line_put(line, "  corpus                 top lag   agree     shuffled    sub lag   the top six lags\n");
    for (int at = 1; at < argc; at += 1)
    {
        ByteCorpus corpus;
        const ByteCorpusAnswer answer = byte_corpus_read(argv[at], 0u, WIDTH_PLACE, &corpus);
        int ok = answer != BYTE_CORPUS_NO_ROOM;
        if (answer == BYTE_CORPUS_READ)
        {
            ok = (corpus.count < WIDTH_LEAST) || width_row_put(line, argv[at], &corpus);
            byte_corpus_released(&corpus);
        }
        if (!ok)
        {
            mmgr_line_put(line, "  the pool cannot hold the corpus\n");
            return 1;
        }
    }
    mmgr_line_put(line, "\n  the shuffled column holds the histogram and destroys the positions. What\n"
                        "  survives the subtraction is the only part that means anything\n"
                        "  a real period arrives with its neighbors beside it and its harmonics behind\n");
    return 0;
}
