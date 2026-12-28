// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PRO-1-002
//
// A protein as a chain and not as a cloud of points. For Section 4.2 of theory/workbooks/orior.
//
//   Usage:  examples/proteins/build_proteins.sh protein_chain
//
// A chain has an order, and a step from each residue to the next. Atoms on a grid keep neither. Most of a line through
// that grid crosses an empty part of the box, where no axis differs from another.
//
// The steps between alpha carbons need no grid. Their length is almost the same along the whole backbone, and the
// structure is in their directions. A helix turns by one angle each time, and a sheet goes almost straight.
//
// The report has three readings of that line. The mean length and its deviation say if the order is right, as a jump
// between two chains would show there. The exponent says how the directions go along the chain. The last one is the
// count of dimensions, from the three components one after the other. Three lines in turn can give three by themselves.
// The same components in a drawn order are the control for that.
#include "compute/instrument/dimension_count/dimension_count.h"
#include "compute/instrument/spectral_exponent/spectral_exponent.h"
#include "compute/instrument/value_levels/value_levels.h"

#include "../protein_files.h"

// the fewest alpha carbons of a run, and the fewest steps of one
#define CHAIN_LEAST 64u

// The cells of one model: the steps by component, the three of them in turn, the lengths, and an order
typedef struct
{
    double *levels;
    double *woven;
    double *lengths;
    unsigned int *order;
    unsigned int count;
} ChainRoom;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 27u;
}

// The runs that are long enough, put together, with the lengths of their steps. 1 where every component changes
static int chain_components(const ProteinRuns *steps, ChainRoom *room, unsigned int stride)
{
    int varies = 1;
    room->count = 0u;
    for (unsigned int run = 0u; run < steps->run_count; run += 1u)
    {
        for (unsigned int at = 0u; (steps->runs[run].count >= CHAIN_LEAST) && (at < steps->runs[run].count); at += 1u)
        {
            const ProteinPoint *const step = &steps->points[steps->runs[run].first + at];
            for (unsigned int axis = 0u; axis < PROTEIN_AXES; axis += 1u)
            {
                room->levels[(axis * stride) + room->count] = step->along[axis];
            }
            room->lengths[room->count] = protein_length(step);
            room->count += 1u;
        }
    }
    for (unsigned int axis = 0u; (axis < PROTEIN_AXES) && (room->count != 0u); axis += 1u)
    {
        varies = value_levels(&room->levels[axis * stride], room->count) && varies;
    }
    return varies;
}

// the count of dimensions of the three components in turn, each in a drawn order where `drawn` is 1
static unsigned int chain_counted(const ChainRoom *room, unsigned int stride, int drawn, Pcg64 *draw,
                                  DimensionCountScore *best)
{
    double marks[DIMENSION_COUNT_STEPS];
    DimensionCountScore scores[DIMENSION_COUNT_CANDIDATES] = {{0.0, 0u}};
    for (unsigned int axis = 0u; axis < PROTEIN_AXES; axis += 1u)
    {
        for (unsigned int at = 0u; at < room->count; at += 1u)
        {
            room->order[at] = at;
        }
        if (drawn)
        {
            pcg64_shuffled(draw, room->order, room->count);
        }
        for (unsigned int at = 0u; at < room->count; at += 1u)
        {
            room->woven[(at * PROTEIN_AXES) + axis] = room->levels[(axis * stride) + room->order[at]];
        }
    }
    const unsigned int mark_count = dimension_count_roughness(room->woven, room->count * PROTEIN_AXES, marks);
    const unsigned int scored = dimension_count_scored(marks, mark_count, draw, scores);
    *best = scores[0];
    return scored;
}

// The row of one model. 1 where the count is three
static int chain_row_put(VerbaLinea *line, const char *code, const ChainRoom *room, unsigned int stride, Pcg64 *draw)
{
    DimensionCountScore best;
    DimensionCountScore broken;
    char cell[PROTEIN_CELL];
    double mean = 0.0;
    double deviation = 0.0;
    double exponent = 0.0;
    value_levels_spread(room->lengths, room->count, &mean, &deviation);
    const unsigned int scored = chain_counted(room, stride, 0, draw, &best);
    const unsigned int broken_scored = chain_counted(room, stride, 1, draw, &broken);
    const SpectralAnswer answer = spectral_exponent_line(room->levels, room->count, PROTEIN_PLACE, &exponent);
    VerbaLinea words = mmgr_line_over(cell, PROTEIN_CELL);
    mmgr_line_fixed(&words, mean, 2u, 0u, EMBED_FALSE);
    mmgr_line_put(&words, ", ");
    mmgr_line_fixed(&words, deviation, 2u, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&words);
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, code, 9u);
    protein_count_put(line, room->count, 9u);
    mmgr_line_put_columns(line, cell, 16u);
    if (answer == SPECTRAL_MADE)
    {
        protein_number_put(line, exponent, 3u, 10u);
    }
    else
    {
        mmgr_line_put_columns(line, "none", 10u);
    }
    if (scored != 0u)
    {
        protein_count_put(line, best.count, 10u);
        protein_number_put(line, best.score, 2u, 9u);
    }
    else
    {
        mmgr_line_put_columns(line, "none", 19u);
    }
    protein_found_put(line, broken_scored != 0u, broken.count, broken.score, 0u);
    mmgr_line_ch(line, '\n');
    return (scored != 0u) && (best.count == PROTEIN_AXES);
}

// One model. The answer is 1 where it gives three, 0 where it does not, and -1 where it has no row
static int chain_model_put(VerbaLinea *line, const char *code, Pcg64 *draw)
{
    ProteinText model;
    ProteinRuns alphas = {0};
    ProteinRuns steps = {0};
    int answer = -1;
    if (!protein_model_read(line, code, &model))
    {
        return -1;
    }
    const unsigned int stride = model.atoms + 1u;
    // the components, the line of them, the lengths and the order go back at the end of this call: the temporary tier
    double *const room = (double *)platform_cell_taken(((2ULL * PROTEIN_AXES) + 2ULL) * stride * EMBED_SIZEOF(double),
                                                       PROTEIN_PLACE, PLATFORM_TIER_TEMPORARY);
    if ((room != EMBED_NULL) && protein_runs_taken(&model, &alphas) && protein_runs_taken(&model, &steps))
    {
        // Explicit cast: the order is after the doubles, and it needs less of an alignment
        ChainRoom chain = {.levels = room,
                           .woven = &room[(unsigned long long)PROTEIN_AXES * stride],
                           .lengths = &room[2ULL * PROTEIN_AXES * stride],
                           .order = (unsigned int *)(void *)&room[((2ULL * PROTEIN_AXES) + 1ULL) * stride]};
        protein_alphas(model.text, model.size, CHAIN_LEAST, &alphas);
        protein_steps(&alphas, &steps);
        const int varies = chain_components(&steps, &chain, stride);
        if (chain.count == 0u)
        {
            mmgr_line_put(line, "  ");
            mmgr_line_put_columns(line, code, 8u);
            mmgr_line_put(line, " no unbroken run long enough\n");
        }
        else if (varies)
        {
            answer = chain_row_put(line, code, &chain, stride, draw);
        }
    }
    else
    {
        mmgr_line_put(line, "  the pool has no room for the model\n");
    }
    protein_runs_released(&steps);
    protein_runs_released(&alphas);
    platform_cell_released(room, PROTEIN_PLACE);
    protein_text_released(&model);
    return answer;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    Pcg64 draw;
    unsigned int hits = 0u;
    unsigned int total = 0u;
    pcg64_seeded(&draw, PROTEIN_SEED_DRAW);
    mmgr_line_put(line, "  Predicted: the step length is near constant, and the count comes back three.\n\n"
                        "  code     steps    step length     exponent  found     score    order broken\n");
    for (unsigned int at = 0u; at < PROTEIN_NAMED; at += 1u)
    {
        const int answer = chain_model_put(line, protein_named[at], &draw);
        total += (answer >= 0) ? 1u : 0u;
        hits += (answer > 0) ? 1u : 0u;
    }
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, hits, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, total, 1u);
    mmgr_line_put(line, " chains returned three\n");
    return 0;
}
