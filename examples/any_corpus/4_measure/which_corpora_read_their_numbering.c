// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ANY-4-009
//
// Two instruments, and the change that moves one of them and not the other.
//
//   Usage:  examples/any_corpus/build_any_corpus.sh which_corpora_read_their_numbering corpus.sym [more.sym ...]
//
// The two instruments of this work disagree on the same corpora. A text in letters is far from the null by the gaps and
// near zero in the bit volume. A picture is strong in the volume. New numbers for the symbols settle it, and the answer
// comes from the definitions first.
//
// The gaps follow only where each symbol falls. New names cannot move them, and any change in that column is a defect
// of this program. The bit volume follows the correlation of the bits, and that is about the numbers. New numbers can
// move it, and on a picture they do. One of the two does not change and the other does. Thus they cannot measure one
// quantity.
//
// Which corpora move? It is not those with ordered values, as recorded speech has an order as a gray level does, and
// it holds. It is not those with near neighbors, as speech is at 0.54 and the song of a whale at 0.48, and only one of
// them moves. The ones that move have long stays. A picture is flat areas with edges between them. Speech has small
// steps and stays nowhere, as a mouth never stops.
//
// Two defects gave wrong numbers that looked sure. A band of a fixed count of levels is wide for a corpus with few of
// them and narrow for one with many. And a distance in deviations says nothing where the deviation is near zero.
#include "base/arith/arith.h"
#include "compute/instrument/bit_volume/bit_volume.h"
#include "compute/instrument/pcg64/pcg64.h"
#include "platform/platform.h"

#include "../byte_corpus.h"

#define NUMBERING_PLACE platform_place_g_program_owner
#define NUMBERING_CAP 120000u
#define NUMBERING_LEAST 20000u
#define NUMBERING_BITS 32u
#define NUMBERING_DRAWS 8u
#define NUMBERING_DRAWS_LEAST 3u
// the share of the deviation that a stay can move, the least of that band, and the deviations that a verdict needs
#define NUMBERING_BAND_SHARE 0.25
#define NUMBERING_BAND_LEAST 1.0
#define NUMBERING_READS 3.0

// the drawn values of one corpus by one instrument
typedef struct
{
    double values[NUMBERING_DRAWS];
    unsigned int count;
} NumberingDraws;

// a corpus at 4 bytes a symbol with its copies, and the drawn places of its bits
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 26u;
}

// the mean of some values, and their deviation into `deviation`
static double numbering_mean(const NumberingDraws *draws, double *deviation)
{
    double sum = 0.0;
    double squares = 0.0;
    for (unsigned int at = 0u; at < draws->count; at += 1u)
    {
        sum += draws->values[at];
    }
    const double mean = sum / (double)draws->count;
    for (unsigned int at = 0u; at < draws->count; at += 1u)
    {
        squares += (draws->values[at] - mean) * (draws->values[at] - mean);
    }
    *deviation = arith_root(squares / (double)draws->count);
    return mean;
}

// the deviation of the symbols as numbers
static double numbering_spread(const ByteCorpus *corpus)
{
    unsigned long long sum = 0ULL;
    unsigned long long squares = 0ULL;
    for (unsigned int symbol = 0u; symbol < BYTE_CORPUS_WIDTH; symbol += 1u)
    {
        sum += (unsigned long long)symbol * corpus->counts[symbol];
        squares += (unsigned long long)symbol * symbol * corpus->counts[symbol];
    }
    const double mean = (double)sum / (double)corpus->count;
    return arith_root(arith_max(((double)squares / (double)corpus->count) - (mean * mean), 0.0));
}

// the mean length of a run whose values stay within `band` of the first one
static double numbering_stay(const ByteCorpus *corpus, double band)
{
    unsigned int runs = 1u;
    unsigned int start = corpus->symbols[0];
    for (unsigned int at = 1u; at < corpus->count; at += 1u)
    {
        if (arith_abs((double)corpus->symbols[at] - (double)start) > band)
        {
            runs += 1u;
            start = corpus->symbols[at];
        }
    }
    return (double)corpus->count / (double)runs;
}

// the share of the steps that are larger than the deviation
static double numbering_abrupt(const ByteCorpus *corpus, double spread)
{
    unsigned int large = 0u;
    for (unsigned int at = 1u; at < corpus->count; at += 1u)
    {
        const double step = (double)corpus->symbols[at] - (double)corpus->symbols[at - 1u];
        large += (arith_abs(step) > spread) ? 1u : 0u;
    }
    return (spread > 0.0) ? ((double)large / ((double)corpus->count - 1.0)) : 0.0;
}

// Both instruments on some symbols into the draws, where each has a value. 1, or 0 where the pool cannot meet a cell
static int numbering_read(const BitVolumeCfg *cfg, unsigned int *room, NumberingDraws *gaps, NumberingDraws *volumes)
{
    ByteCorpusHalves halves;
    if (byte_corpus_against_null(cfg->values, cfg->count, room, &halves))
    {
        gaps->values[gaps->count] = halves.tail;
        gaps->count += 1u;
    }
    const BitVolumeAnswer answer = bit_volume_excess(cfg, &volumes->values[volumes->count]);
    volumes->count += (answer == BIT_VOLUME_MADE) ? 1u : 0u;
    return answer != BIT_VOLUME_NO_ROOM;
}

// The row of one corpus. `room` holds two of them. 1, or 0 where the pool cannot meet a cell
static int numbering_corpus_put(VerbaLinea *line, const char *path, const ByteCorpus *corpus, Pcg64 *draw,
                                unsigned int *room)
{
    NumberingDraws given_gap = {.count = 0u};
    NumberingDraws given_volume = {.count = 0u};
    NumberingDraws gaps = {.count = 0u};
    NumberingDraws volumes = {.count = 0u};
    unsigned int *const renumbered = &room[NUMBERING_CAP];
    char name[BYTE_CORPUS_NAME];
    BitVolumeCfg cfg = {.values = corpus->symbols,
                        .count = corpus->count,
                        .width = NUMBERING_BITS,
                        .seed = BYTE_CORPUS_SEED,
                        .place = NUMBERING_PLACE};
    int ok = numbering_read(&cfg, room, &given_gap, &given_volume);
    if (!ok || (given_gap.count == 0u) || (given_volume.count == 0u))
    {
        return ok;
    }
    cfg.values = renumbered;
    for (unsigned int at = 0u; ok && (at < NUMBERING_DRAWS); at += 1u)
    {
        unsigned int numbers[BYTE_CORPUS_WIDTH];
        for (unsigned int symbol = 0u; symbol < BYTE_CORPUS_WIDTH; symbol += 1u)
        {
            numbers[symbol] = symbol;
        }
        pcg64_shuffled(draw, numbers, BYTE_CORPUS_WIDTH);
        for (unsigned int symbol = 0u; symbol < corpus->count; symbol += 1u)
        {
            renumbered[symbol] = numbers[corpus->symbols[symbol]];
        }
        ok = numbering_read(&cfg, room, &gaps, &volumes);
    }
    if (!ok || (gaps.count < NUMBERING_DRAWS_LEAST) || (volumes.count < NUMBERING_DRAWS_LEAST))
    {
        return ok;
    }
    double deviation = 0.0;
    double unused = 0.0;
    const double middle = numbering_mean(&volumes, &deviation);
    const double apart = arith_abs(given_volume.values[0] - middle);
    const double spread = numbering_spread(corpus);
    byte_corpus_name(path, 1, name);
    mmgr_line_put(line, "  ");
    byte_corpus_name_put(line, name, 26u);
    byte_corpus_number_put(line, given_gap.values[0], 4u, 14u);
    byte_corpus_number_put(line, numbering_mean(&gaps, &unused), 4u, 14u);
    byte_corpus_number_put(line, numbering_stay(corpus, arith_max(NUMBERING_BAND_LEAST, NUMBERING_BAND_SHARE * spread)),
                           2u, 9u);
    byte_corpus_number_put(line, numbering_abrupt(corpus, spread), 4u, 9u);
    if ((deviation > 0.0) && ((apart / deviation) < NUMBERING_READS))
    {
        mmgr_line_put(line, "blind to it\n");
        return 1;
    }
    mmgr_line_put(line, "reads the numbering, ");
    if (deviation > 0.0)
    {
        mmgr_line_fixed(line, apart / deviation, 1u, 0u, EMBED_FALSE);
    }
    else
    {
        mmgr_line_put(line, "inf");
    }
    mmgr_line_put(line, " sd\n");
    return 1;
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    if (argc < 2)
    {
        mmgr_line_put(line, "usage: which_corpora_read_their_numbering corpus.sym [more.sym ...]\n");
        return 1;
    }
    mmgr_line_put(line, "  ");
    byte_corpus_name_put(line, "corpus", 26u);
    byte_corpus_name_put(line, "gap: given", 14u);
    byte_corpus_name_put(line, "gap: renumbered", 14u);
    byte_corpus_name_put(line, "stay", 9u);
    byte_corpus_name_put(line, "abrupt", 9u);
    mmgr_line_put(line, "volume verdict\n");
    // The cell lasts to the end of the program, past the cells of each corpus: the persistent tier
    unsigned int *const room = (unsigned int *)platform_cell_cleared(2ULL * NUMBERING_CAP, EMBED_SIZEOF(unsigned int),
                                                                     NUMBERING_PLACE, PLATFORM_TIER_PERSISTENT);
    int ok = room != EMBED_NULL;
    Pcg64 draw;
    pcg64_seeded(&draw, BYTE_CORPUS_SEED);
    for (int at = 1; ok && (at < argc); at += 1)
    {
        ByteCorpus corpus;
        ok = byte_corpus_read(argv[at], NUMBERING_CAP, NUMBERING_PLACE, &corpus) != BYTE_CORPUS_NO_ROOM;
        ok = ok && ((corpus.count < NUMBERING_LEAST) || numbering_corpus_put(line, argv[at], &corpus, &draw, room));
        byte_corpus_released(&corpus);
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the pool cannot hold the corpus\n");
        return 1;
    }
    mmgr_line_put(line, "\n  the two gap columns have to agree. Any difference between them is a defect\n"
                        "  in this script and never a finding, since renaming symbols cannot move a\n"
                        "  reading of where they fall\n");
    return 0;
}
