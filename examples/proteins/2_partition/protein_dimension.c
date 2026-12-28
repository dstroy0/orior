// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PRO-2-001
//
// The count of dimensions from one line through a real structure. For Section 4.2 of theory/workbooks/orior.
//
//   Usage:  examples/proteins/build_proteins.sh protein_dimension
//
// The fields of read_dimension.c have a correlation of its own along each axis, and a program put it there. That is the
// easiest case, and it shows only that the method works on fields that suit it. A protein has three dimensions, and
// nobody here chose its shape. Its axes differ, as a folded chain is longer one way than another.
//
// The atoms go on a grid, and a smooth step follows. A measurement sees a density and no points, and a grid of bare
// points is almost all empty. The width of that step goes over a sweep. A wide one puts the exponent where the reading
// gives the floor of the curve and nothing of the structure. Only the readings with an exponent in range count.
//
// The reader gets one line of bytes and nothing about the structure.
#include "base/arith/arith.h"
#include "compute/instrument/dimension_count/dimension_count.h"
#include "compute/instrument/fourier/fourier.h"
#include "compute/instrument/space_curve/space_curve.h"
#include "compute/instrument/spectral_exponent/spectral_exponent.h"
#include "compute/instrument/value_levels/value_levels.h"

#include "../protein_files.h"

#define DIMENSION_SIDE 64u
#define DIMENSION_CELLS (DIMENSION_SIDE * DIMENSION_SIDE * DIMENSION_SIDE)
#define DIMENSION_BLURS 5u
#define DIMENSION_ATOMS_LEAST 400u
// the highest exponent of a field that the made fields cover
#define DIMENSION_EXPONENT_MOST 3.5
#define DIMENSION_PI 3.14159265358979323846

static const double s_blurs[DIMENSION_BLURS] = {0.3, 0.5, 0.8, 1.2, 1.6};

// The cells of the program: the transform of the atoms, the field, its line, and the order of the curve
typedef struct
{
    FourierValue *atoms;
    FourierValue *field;
    double *levels;
    double *along;
    unsigned int *order;
    FourierPlan plan;
} DimensionRoom;

typedef struct
{
    unsigned int hits;
    unsigned int total;
} DimensionTally;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 27u;
}

// The transform of the count of atoms in each voxel, with each axis over its own extent. 1, or 0 where an axis has none
static int dimension_atoms(const ProteinPoint *points, unsigned int count, DimensionRoom *room)
{
    ProteinPoint low = points[0];
    ProteinPoint high = points[0];
    int extent = 1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        for (unsigned int axis = 0u; axis < PROTEIN_AXES; axis += 1u)
        {
            const double along = points[at].along[axis];
            low.along[axis] = (along < low.along[axis]) ? along : low.along[axis];
            high.along[axis] = (along > high.along[axis]) ? along : high.along[axis];
        }
    }
    for (unsigned int axis = 0u; axis < PROTEIN_AXES; axis += 1u)
    {
        extent = extent && (high.along[axis] > low.along[axis]);
    }
    for (unsigned int at = 0u; at < DIMENSION_CELLS; at += 1u)
    {
        room->atoms[at] = (FourierValue){0};
    }
    for (unsigned int at = 0u; (at < count) && extent; at += 1u)
    {
        unsigned int cell = 0u;
        for (unsigned int axis = 0u; axis < PROTEIN_AXES; axis += 1u)
        {
            const double part = (points[at].along[axis] - low.along[axis]) / (high.along[axis] - low.along[axis]);
            // Explicit cast: the fraction of a voxel goes
            const unsigned int along = (unsigned int)(part * (double)(DIMENSION_SIDE - 1u));
            cell = (cell * DIMENSION_SIDE) + ((along < DIMENSION_SIDE) ? along : (DIMENSION_SIDE - 1u));
        }
        room->atoms[cell].real += 1.0;
    }
    if (extent)
    {
        fourier_set(&room->plan, room->atoms, PROTEIN_AXES, 0);
    }
    return extent;
}

// the density at one width of the smooth step as levels, and the line of it along the curve. 1 where it changes
static int dimension_density(double blur, DimensionRoom *room)
{
    const double fall =
        (-2.0 * (DIMENSION_PI * DIMENSION_PI) * (blur * blur)) / (double)(DIMENSION_SIDE * DIMENSION_SIDE);
    for (unsigned int cell = 0u; cell < DIMENSION_CELLS; cell += 1u)
    {
        double squares = 0.0;
        for (unsigned int rest = cell, axis = 0u; axis < PROTEIN_AXES; axis += 1u)
        {
            const unsigned int here = rest % DIMENSION_SIDE;
            const double frequency =
                (here >= (DIMENSION_SIDE / 2u)) ? ((double)here - (double)DIMENSION_SIDE) : (double)here;
            squares += frequency * frequency;
            rest /= DIMENSION_SIDE;
        }
        const double kernel = arith_exp(fall * squares);
        room->field[cell] = (FourierValue){room->atoms[cell].real * kernel, room->atoms[cell].imaginary * kernel};
    }
    fourier_set(&room->plan, room->field, PROTEIN_AXES, 1);
    for (unsigned int cell = 0u; cell < DIMENSION_CELLS; cell += 1u)
    {
        room->levels[cell] = room->field[cell].real;
    }
    if (!value_levels(room->levels, DIMENSION_CELLS))
    {
        return 0;
    }
    for (unsigned int at = 0u; at < DIMENSION_CELLS; at += 1u)
    {
        room->along[at] = room->levels[room->order[at]];
    }
    return 1;
}

static void dimension_exponent_put(VerbaLinea *line, SpectralAnswer answer, double exponent, unsigned int columns)
{
    if (answer == SPECTRAL_MADE)
    {
        protein_number_put(line, exponent, 3u, columns);
    }
    else
    {
        mmgr_line_put_columns(line, "none", columns);
    }
}

static void dimension_row_put(VerbaLinea *line, const char *code, unsigned int atoms, double blur,
                              const DimensionRoom *room, Pcg64 *draw, DimensionTally *tally)
{
    double marks[DIMENSION_COUNT_STEPS];
    DimensionCountScore scores[DIMENSION_COUNT_CANDIDATES] = {{0.0, 0u}};
    double over = 0.0;
    double along = 0.0;
    const unsigned int mark_count = dimension_count_roughness(room->along, DIMENSION_CELLS, marks);
    const unsigned int scored = dimension_count_scored(marks, mark_count, draw, scores);
    const SpectralAnswer set = spectral_exponent_set(room->levels, DIMENSION_SIDE, PROTEIN_AXES, PROTEIN_PLACE, &over);
    const SpectralAnswer on_line = spectral_exponent_line(room->along, DIMENSION_CELLS, PROTEIN_PLACE, &along);
    if (scored == 0u)
    {
        return;
    }
    const int inside = (set == SPECTRAL_MADE) && (over <= DIMENSION_EXPONENT_MOST);
    tally->total += inside ? 1u : 0u;
    tally->hits += (inside && (scores[0].count == PROTEIN_AXES)) ? 1u : 0u;
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, code, 9u);
    protein_number_put(line, blur, 1u, 7u);
    protein_count_put(line, atoms, 9u);
    dimension_exponent_put(line, set, over, 11u);
    dimension_exponent_put(line, on_line, along, 10u);
    protein_count_put(line, scores[0].count, 9u);
    protein_number_put(line, scores[0].score, 2u, 9u);
    mmgr_line_put(line, inside ? "in range\n" : "\n");
}

static void dimension_model_put(VerbaLinea *line, const char *code, DimensionRoom *room, Pcg64 *draw,
                                DimensionTally *tally)
{
    ProteinText model;
    ProteinRuns atoms = {0};
    if (!protein_model_read(line, code, &model))
    {
        return;
    }
    if (protein_runs_taken(&model, &atoms))
    {
        const unsigned int count = protein_atoms(model.text, model.size, atoms.points);
        if (count < DIMENSION_ATOMS_LEAST)
        {
            mmgr_line_put(line, "  ");
            mmgr_line_put_columns(line, code, 8u);
            mmgr_line_put(line, " only ");
            mmgr_line_decimal(line, count, 1u);
            mmgr_line_put(line, " atoms\n");
        }
        else
        {
            const int extent = dimension_atoms(atoms.points, count, room);
            for (unsigned int blur = 0u; (blur < DIMENSION_BLURS) && extent; blur += 1u)
            {
                if (dimension_density(s_blurs[blur], room))
                {
                    dimension_row_put(line, code, count, s_blurs[blur], room, draw, tally);
                }
            }
            mmgr_line_ch(line, '\n');
        }
    }
    protein_runs_released(&atoms);
    protein_text_released(&model);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    DimensionRoom room = {0};
    DimensionTally tally = {0};
    Pcg64 draw;
    pcg64_seeded(&draw, PROTEIN_SEED_DRAW);
    // every model uses these cells in turn: the persistent tier
    room.atoms = (FourierValue *)platform_cell_taken(2ULL * DIMENSION_CELLS * EMBED_SIZEOF(FourierValue), PROTEIN_PLACE,
                                                     PLATFORM_TIER_PERSISTENT);
    room.levels = (double *)platform_cell_taken(2ULL * DIMENSION_CELLS * EMBED_SIZEOF(double), PROTEIN_PLACE,
                                                PLATFORM_TIER_PERSISTENT);
    room.order = (unsigned int *)platform_cell_taken((unsigned long long)DIMENSION_CELLS * EMBED_SIZEOF(unsigned int),
                                                     PROTEIN_PLACE, PLATFORM_TIER_PERSISTENT);
    const SpaceCurveCfg curve = {.curve = SPACE_CURVE_INTERLEAVED,
                                 .side = DIMENSION_SIDE,
                                 .dims = PROTEIN_AXES,
                                 .place = PROTEIN_PLACE,
                                 .order = room.order};
    const int ok = (room.atoms != EMBED_NULL) && (room.levels != EMBED_NULL) && (room.order != EMBED_NULL) &&
                   space_curve_ordered(&curve) && fourier_planned(DIMENSION_SIDE, PROTEIN_PLACE, &room.plan);
    if (ok)
    {
        room.field = &room.atoms[DIMENSION_CELLS];
        room.along = &room.levels[DIMENSION_CELLS];
        mmgr_line_put(line, "  Predicted before measuring: three, at whatever smoothing puts the exponent in range.\n\n"
                            "  code     blur   atoms    over set   line      found    score\n");
        for (unsigned int at = 0u; at < PROTEIN_NAMED; at += 1u)
        {
            dimension_model_put(line, protein_named[at], &room, &draw, &tally);
        }
        mmgr_line_put(line, "  ");
        mmgr_line_decimal(line, tally.hits, 1u);
        mmgr_line_put(line, " of ");
        mmgr_line_decimal(line, tally.total, 1u);
        mmgr_line_put(line, " readings inside the workable range returned three\n");
    }
    else
    {
        mmgr_line_put(line, "  the pool has no room for the grid\n");
    }
    fourier_released(&room.plan);
    platform_cell_released(room.order, PROTEIN_PLACE);
    platform_cell_released(room.levels, PROTEIN_PLACE);
    platform_cell_released(room.atoms, PROTEIN_PLACE);
    return ok ? 0 : 1;
}
