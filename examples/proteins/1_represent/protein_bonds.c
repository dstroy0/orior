// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PRO-1-001
//
// A protein as its bonds in the order that the chain grew. For Section 4.2 of theory/workbooks/orior.
//
//   Usage:  examples/proteins/build_proteins.sh protein_bonds
//
// Two other readings of a protein lose something. The atoms on a grid lose the order, and most of the box is empty. The
// steps between alpha carbons keep the order and lose the bonds, as an alpha carbon stands for a whole residue.
//
// The walk here goes along the backbone: nitrogen, alpha carbon, carbon, and the nitrogen of the next residue. Each
// step is a real bond, and chemistry fixes the three lengths near 1.46, 1.52 and 1.33 angstroms.
//
// The answer is thus there before the measurement. The lengths must have a period of three in every protein. The
// report checks the three lengths first. Then it gives the same line to two readers of a period. One of them looks only
// at the powers of two, and a period of three is not among those.
#include "compute/instrument/dimension_count/dimension_count.h"
#include "compute/instrument/sequence_period/sequence_period.h"
#include "compute/instrument/value_levels/value_levels.h"

#include "../protein_files.h"

// the fewest atoms of a run and bonds of a piece, and how far a mean length can be from that of chemistry
#define BONDS_LEAST 96u
#define BONDS_SLACK 0.06

static const double s_chemistry[PROTEIN_BACKBONE] = {1.33, 1.46, 1.52};

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 27u;
}

// The mean length at each of the three places of a residue
static void bonds_means(const ProteinRuns *bonds, const double *lengths, double means[PROTEIN_BACKBONE])
{
    double sums[PROTEIN_BACKBONE] = {0.0};
    unsigned int counts[PROTEIN_BACKBONE] = {0u};
    for (unsigned int run = 0u; run < bonds->run_count; run += 1u)
    {
        for (unsigned int at = 0u; at < bonds->runs[run].count; at += 1u)
        {
            const unsigned int place = (at + bonds->runs[run].phase) % PROTEIN_BACKBONE;
            sums[place] += lengths[bonds->runs[run].first + at];
            counts[place] += 1u;
        }
    }
    for (unsigned int place = 0u; place < PROTEIN_BACKBONE; place += 1u)
    {
        means[place] = (counts[place] != 0u) ? (sums[place] / (double)counts[place]) : 0.0;
    }
}

// 1 where the means in their order are near the lengths of chemistry
static int bonds_agree(const double means[PROTEIN_BACKBONE])
{
    double low = means[0];
    double high = means[0];
    double sum = means[0];
    for (unsigned int place = 1u; place < PROTEIN_BACKBONE; place += 1u)
    {
        low = (means[place] < low) ? means[place] : low;
        high = (means[place] > high) ? means[place] : high;
        sum += means[place];
    }
    const double sorted[PROTEIN_BACKBONE] = {low, sum - low - high, high};
    int agree = 1;
    for (unsigned int place = 0u; place < PROTEIN_BACKBONE; place += 1u)
    {
        const double apart = sorted[place] - s_chemistry[place];
        agree = agree && (apart < BONDS_SLACK) && (apart > -BONDS_SLACK);
    }
    return agree;
}

// The row of one model from its bonds. 1 where the reader of every lag gives three
static int bonds_row_put(VerbaLinea *line, const char *code, const ProteinRuns *bonds, double *lengths, Pcg64 *draw)
{
    double means[PROTEIN_BACKBONE];
    double marks[DIMENSION_COUNT_STEPS];
    DimensionCountScore scores[DIMENSION_COUNT_CANDIDATES] = {{0.0, 0u}};
    char cell[PROTEIN_CELL];
    unsigned int period = 0u;
    double score = 0.0;
    for (unsigned int at = 0u; at < bonds->point_count; at += 1u)
    {
        lengths[at] = protein_length(&bonds->points[at]);
    }
    bonds_means(bonds, lengths, means);
    const int direct = sequence_period(lengths, bonds->point_count, SEQUENCE_PERIOD_LAGS, &period, &score);
    // the levels take the place of the lengths
    const int varies = value_levels(lengths, bonds->point_count);
    const unsigned int mark_count = varies ? dimension_count_roughness(lengths, bonds->point_count, marks) : 0u;
    const unsigned int scored = varies ? dimension_count_scored(marks, mark_count, draw, scores) : 0u;
    VerbaLinea words = mmgr_line_over(cell, PROTEIN_CELL);
    for (unsigned int place = 0u; place < PROTEIN_BACKBONE; place += 1u)
    {
        mmgr_line_put(&words, (place != 0u) ? ", " : "");
        mmgr_line_fixed(&words, means[place], 2u, 0u, EMBED_FALSE);
    }
    (void)mmgr_line_finish(&words);
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, code, 9u);
    protein_count_put(line, bonds->point_count, 9u);
    mmgr_line_put_columns(line, cell, 31u);
    protein_found_put(line, scored != 0u, scores[0].count, scores[0].score, 9u);
    mmgr_line_ch(line, ' ');
    protein_found_put(line, direct, period, score, 11u);
    mmgr_line_put(line, bonds_agree(means) ? " yes\n" : " no\n");
    return direct && (period == PROTEIN_BACKBONE);
}

// One model. The answer is 1 where it gives three, 0 where it does not, and -1 where it has no row
static int bonds_model_put(VerbaLinea *line, const char *code, Pcg64 *draw)
{
    ProteinText model;
    ProteinRuns walk = {0};
    ProteinRuns bonds = {0};
    int answer = -1;
    if (!protein_model_read(line, code, &model))
    {
        return -1;
    }
    // the lengths go back at the end of this call: the temporary tier
    double *const lengths = (double *)platform_cell_taken(
        ((unsigned long long)model.atoms + 1ULL) * EMBED_SIZEOF(double), PROTEIN_PLACE, PLATFORM_TIER_TEMPORARY);
    if ((lengths != EMBED_NULL) && protein_runs_taken(&model, &walk) && protein_runs_taken(&model, &bonds))
    {
        protein_walk(model.text, model.size, BONDS_LEAST, &walk);
        protein_bonds(&walk, BONDS_LEAST, &bonds);
        if (bonds.run_count != 0u)
        {
            answer = bonds_row_put(line, code, &bonds, lengths, draw);
        }
        else
        {
            mmgr_line_put(line, "  ");
            mmgr_line_put_columns(line, code, 8u);
            mmgr_line_put(line, " no unbroken backbone run long enough\n");
        }
    }
    else
    {
        mmgr_line_put(line, "  the pool has no room for the model\n");
    }
    protein_runs_released(&bonds);
    protein_runs_released(&walk);
    platform_cell_released(lengths, PROTEIN_PLACE);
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
    mmgr_line_put(line, "  Chemistry says the bond lengths repeat every three at 1.46, 1.52 and 1.33.\n\n"
                        "  code     bonds    lengths by position in three   found     score    matches chemistry\n");
    for (unsigned int at = 0u; at < PROTEIN_NAMED; at += 1u)
    {
        const int answer = bonds_model_put(line, protein_named[at], &draw);
        total += (answer >= 0) ? 1u : 0u;
        hits += (answer > 0) ? 1u : 0u;
    }
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, hits, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, total, 1u);
    mmgr_line_put(line, " proteins returned three from every lag; the powers of two cannot.\n");
    return 0;
}
