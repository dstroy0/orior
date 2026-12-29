// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ART-4-004
//
// What a painter made and what a camera added, apart by a measurement at more than one scale (theory/workbooks/orior,
// Section 4.11).
//
//   Usage:  examples/art/build_art.sh scale_ladder
//
// A photograph has a finite count of samples, and the noise of the camera is at the finest scale of them. The mean of a
// block of samples takes a noise with no correlation down by the root of the size of the block. A region of a picture
// with one tone keeps it at each scale. The same measurement at larger and larger blocks thus says which of the two a
// quantity belongs to.
//
// The first table takes the measurement of the volume of bits. It is the distance from the same corpus with other
// numbers for its levels, in deviations of those. The second one is the level of the high frequencies, beside what a
// noise would have.
#include "base/arith/arith.h"
#include "compute/instrument/bit_volume/bit_volume.h"
#include "memoria_operor/memoria_operor.h"

#include "../painting.h"

#define LADDER_PLACE platform_place_g_program_owner
#define LADDER_SEED 0x51F7u
#define LADDER_DRAWS 8u
#define LADDER_DRAWS_LEAST 3u
#define LADDER_WIDTH 32u
#define LADDER_LEVELS 256u
// the bytes of a corpus that the program reads, the fewest of them, and the fewest blocks of a step
#define LADDER_CAP 600000u
#define LADDER_LEAST 320000u
#define LADDER_BLOCKS_LEAST 20000u
#define LADDER_STEPS 5u
#define LADDER_CORPORA 8u
#define LADDER_PAINTINGS 7u
#define LADDER_RANKED_LEAST 5u
// the deviation of a normal noise over the median of its size, and what a second difference does to its variance
#define LADDER_MEDIAN 1.4826
#define LADDER_SECOND 6.0

static const unsigned int s_steps[LADDER_STEPS] = {1u, 2u, 4u, 8u, 16u};

// the seven paintings and then one that is no picture
static const char *const s_corpora[LADDER_CORPORA] = {"art_seurat",  "art_starry",          "art_whistler",
                                                      "art_turner",  "art_mondrian",        "art_hokusai",
                                                      "art_vermeer", "env_voc_human_speech"};

typedef struct
{
    const char *name;
    int painting;
    int has[LADDER_STEPS];
    double dependence[LADDER_STEPS];
    double noise[LADDER_STEPS];
    int has_noise[LADDER_STEPS];
} LadderRow;

// The cells of one corpus: its blocks, the levels of them, those levels with other numbers, and room for the sort
typedef struct
{
    double *blocks;
    double *seconds;
    double *spare;
    unsigned int *levels;
    unsigned int *renamed;
} LadderCells;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

static int ladder_order(const void *left, const void *right)
{
    const double one = *(const double *)left;
    const double other = *(const double *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

static double *ladder_taken(void)
{
    return (double *)platform_cell_taken((unsigned long long)LADDER_CAP * EMBED_SIZEOF(double), LADDER_PLACE,
                                         PLATFORM_TIER_TEMPORARY);
}

static void ladder_released(LadderCells *cells)
{
    platform_cell_released(cells->renamed, LADDER_PLACE);
    platform_cell_released(cells->levels, LADDER_PLACE);
    platform_cell_released(cells->spare, LADDER_PLACE);
    platform_cell_released(cells->seconds, LADDER_PLACE);
    platform_cell_released(cells->blocks, LADDER_PLACE);
}

// The distance of the measurement from that of the same levels with drawn numbers, in deviations of the drawn ones.
// 1, 0 where there is none, or -1 where the pool cannot meet a cell
static int ladder_dependence(const LadderCells *cells, unsigned int count, Pcg64 *draw, double *dependence)
{
    BitVolumeCfg volume = {
        .values = cells->levels, .count = count, .width = LADDER_WIDTH, .seed = LADDER_SEED, .place = LADDER_PLACE};
    double drawn[LADDER_DRAWS];
    double given = 0.0;
    double mean = 0.0;
    double squares = 0.0;
    unsigned int held = 0u;
    const BitVolumeAnswer first = bit_volume_excess(&volume, &given);
    if (first != BIT_VOLUME_MADE)
    {
        return (first == BIT_VOLUME_NONE) ? 0 : -1;
    }
    volume.values = cells->renamed;
    for (unsigned int turn = 0u; turn < LADDER_DRAWS; turn += 1u)
    {
        unsigned int numbers[LADDER_LEVELS];
        for (unsigned int level = 0u; level < LADDER_LEVELS; level += 1u)
        {
            numbers[level] = level;
        }
        pcg64_shuffled(draw, numbers, LADDER_LEVELS);
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            cells->renamed[at] = numbers[cells->levels[at]];
        }
        const BitVolumeAnswer answer = bit_volume_excess(&volume, &drawn[held]);
        if (answer == BIT_VOLUME_NO_ROOM)
        {
            return -1;
        }
        held += (answer == BIT_VOLUME_MADE) ? 1u : 0u;
    }
    for (unsigned int at = 0u; at < held; at += 1u)
    {
        mean += drawn[at] / (double)held;
    }
    for (unsigned int at = 0u; at < held; at += 1u)
    {
        squares += (drawn[at] - mean) * (drawn[at] - mean);
    }
    if ((held < LADDER_DRAWS_LEAST) || (squares <= 0.0))
    {
        return 0;
    }
    *dependence = arith_abs(given - mean) / arith_root(squares / (double)held);
    return 1;
}

// The level of the noise of a line, from the median of its second differences. A straight run has none, and the edges
// are too few to move the median
static double ladder_noise(const LadderCells *cells, unsigned int count)
{
    const unsigned int inside = count - 2u;
    const double *const blocks = cells->blocks;
    for (unsigned int at = 0u; at < inside; at += 1u)
    {
        cells->seconds[at] = arith_abs((blocks[at + 2u] - (2.0 * blocks[at + 1u])) + blocks[at]);
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = cells->seconds, .bytes = EMBED_SIZEOF(double),
                     .scratch = cells->spare, .count = (embed_word)inside, .order = ladder_order);
    const double upper = cells->seconds[inside / 2u];
    const double median = ((inside % 2u) != 0u) ? upper : ((cells->seconds[(inside / 2u) - 1u] + upper) / 2.0);
    return (LADDER_MEDIAN * median) / arith_root(LADDER_SECOND);
}

// one corpus at each size of the blocks. 0 where the pool cannot meet a cell
static int ladder_row(const Painting *corpus, const LadderCells *cells, LadderRow *row)
{
    Pcg64 draw;
    pcg64_seeded(&draw, LADDER_SEED);
    for (unsigned int step = 0u; step < LADDER_STEPS; step += 1u)
    {
        const unsigned int size = s_steps[step];
        const unsigned int count = corpus->count / size;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            double sum = 0.0;
            for (unsigned int one = 0u; one < size; one += 1u)
            {
                sum += corpus->values[(at * size) + one];
            }
            cells->blocks[at] = sum / (double)size;
            // Explicit cast of a mean of bytes, which is from 0 to 255
            cells->levels[at] = (unsigned int)arith_round_even(cells->blocks[at]);
        }
        if (count >= LADDER_BLOCKS_LEAST)
        {
            const int answer = ladder_dependence(cells, count, &draw, &row->dependence[step]);
            if (answer < 0)
            {
                return 0;
            }
            row->has[step] = answer;
            row->has_noise[step] = 1;
            row->noise[step] = ladder_noise(cells, count);
        }
    }
    return 1;
}

static void ladder_titles_put(VerbaLinea *line)
{
    mmgr_line_put(line, "  corpus                     block 1    block 2    block 4    block 8   block 16\n");
}

static void ladder_values_put(VerbaLinea *line, const char *name, const double *values, const int *has,
                              unsigned int decimals)
{
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, name, 25u);
    for (unsigned int step = 0u; step < LADDER_STEPS; step += 1u)
    {
        mmgr_line_put(line, (step != 0u) ? "  " : "");
        if (has[step])
        {
            painting_right_put(line, values[step], decimals, 9u);
        }
        else
        {
            painting_text_right_put(line, "short", 9u);
        }
    }
}

static void ladder_noise_put(VerbaLinea *line, const LadderRow *rows, unsigned int count)
{
    mmgr_line_put(line, "\n  high frequency level at each block size, against what uncorrelated noise would do\n");
    ladder_titles_put(line);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        ladder_values_put(line, rows[at].name, rows[at].noise, rows[at].has_noise, 2u);
        mmgr_line_ch(line, '\n');
        if (rows[at].has_noise[0])
        {
            static const int s_all[LADDER_STEPS] = {1, 1, 1, 1, 1};
            double falls[LADDER_STEPS];
            for (unsigned int step = 0u; step < LADDER_STEPS; step += 1u)
            {
                falls[step] = rows[at].noise[0] / arith_root((double)s_steps[step]);
            }
            ladder_values_put(line, "", falls, s_all, 2u);
            mmgr_line_put(line, "   if it were noise\n");
        }
    }
}

// the order of the paintings at the finest blocks against their order at the largest ones
static void ladder_order_put(VerbaLinea *line, const LadderRow *rows, unsigned int count)
{
    double first[LADDER_PAINTINGS];
    double last[LADDER_PAINTINGS];
    unsigned int held = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (rows[at].painting && rows[at].has[0] && rows[at].has[LADDER_STEPS - 1u])
        {
            first[held] = rows[at].dependence[0];
            last[held] = rows[at].dependence[LADDER_STEPS - 1u];
            held += 1u;
        }
    }
    if (held >= LADDER_RANKED_LEAST)
    {
        mmgr_line_put(line, "\n  order at block 1 against order at block ");
        mmgr_line_decimal(line, s_steps[LADDER_STEPS - 1u], 1u);
        mmgr_line_put(line, " over ");
        mmgr_line_decimal(line, held, 1u);
        mmgr_line_put(line, " paintings: rho ");
        painting_number_put(line, painting_rank_correlation(first, last, held), 3u, 0u);
        mmgr_line_ch(line, '\n');
    }
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    LadderCells cells = {.blocks = ladder_taken(), .seconds = ladder_taken(), .spare = ladder_taken()};
    LadderRow rows[LADDER_CORPORA] = {{0}};
    unsigned int count = 0u;
    const unsigned long long symbols = (unsigned long long)LADDER_CAP * EMBED_SIZEOF(unsigned int);
    cells.levels = (unsigned int *)platform_cell_taken(symbols, LADDER_PLACE, PLATFORM_TIER_TEMPORARY);
    cells.renamed = (unsigned int *)platform_cell_taken(symbols, LADDER_PLACE, PLATFORM_TIER_TEMPORARY);
    int ok = (cells.blocks != EMBED_NULL) && (cells.seconds != EMBED_NULL) && (cells.spare != EMBED_NULL) &&
             (cells.levels != EMBED_NULL) && (cells.renamed != EMBED_NULL);
    mmgr_line_put(line, "  dependence on the numbering, up a ladder of block sizes\n");
    ladder_titles_put(line);
    for (unsigned int at = 0u; ok && (at < LADDER_CORPORA); at += 1u)
    {
        Painting corpus;
        const PaintingAnswer answer = painting_read(s_corpora[at], LADDER_CAP, &corpus);
        if (answer == PAINTING_ABSENT)
        {
            mmgr_line_put(line, "  ");
            mmgr_line_put_columns(line, s_corpora[at], 25u);
            mmgr_line_put(line, "not present\n");
        }
        ok = answer != PAINTING_NO_ROOM;
        if ((answer == PAINTING_READ) && (corpus.count >= LADDER_LEAST))
        {
            LadderRow *const row = &rows[count];
            row->name = s_corpora[at];
            row->painting = at < LADDER_PAINTINGS;
            ok = ladder_row(&corpus, &cells, row);
            ladder_values_put(line, row->name, row->dependence, row->has, 1u);
            mmgr_line_ch(line, '\n');
            count += 1u;
        }
        painting_released(&corpus);
    }
    ladder_released(&cells);
    if (!ok)
    {
        mmgr_line_put(line, "  the pool has no room for a corpus\n");
        return 1;
    }
    ladder_noise_put(line, rows, count);
    ladder_order_put(line, rows, count);
    return 0;
}
