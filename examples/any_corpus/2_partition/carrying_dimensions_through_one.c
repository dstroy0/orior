// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ANY-2-001
//
// What a set of n dimensions costs when one dimension carries it, against an answer that comes first.
//
//   Usage:  examples/any_corpus/build_any_corpus.sh carrying_dimensions_through_one
//
// The measurements behind this were all of a picture. There the plane alone says what the answer is, and nothing
// apart from it can catch a wrong one. White noise with a shape in its frequencies gives a field with an exponent that
// someone chose. The answer is there before the measurement, and no one can argue a wrong value into agreement later.
//
// There are two curves, as they fail in two ways. The interleaved one jumps at the bound of each block, and a jump puts
// a step into the line that the field does not have. A Hilbert curve never jumps, as each place on it is a neighbor of
// the one before. The difference between them is what the jumps cost, and the rest is what the folds cost.
//
// Neither of them is best at everything. Hilbert gives the better exponent and the worse count of dimensions. A jump is
// a block that ends, and which block ends says which axis just turned over.
#include "compute/instrument/shaped_field/shaped_field.h"
#include "compute/instrument/space_curve/space_curve.h"
#include "compute/instrument/spectral_exponent/spectral_exponent.h"
#include "platform/platform.h"

#include "../byte_corpus.h"

#define CARRY_PLACE platform_place_g_program_owner
#define CARRY_SETS 3u
#define CARRY_TARGETS 2u
#define CARRY_FIRST_DIMS 2u
// the largest set, 24 to the 4, and the most dimensions that the Hilbert curve runs over here
#define CARRY_CELLS_MOST 331776u
#define CARRY_HILBERT_MOST 3u

// the side of the set of each count of dimensions, and the exponents that each one has
static const unsigned int s_sides[CARRY_SETS] = {512u, 64u, 24u};
static const double s_targets[CARRY_TARGETS] = {2.0, 3.0};

// the field, a line through it, and the order of each curve
typedef struct
{
    double *field;
    double *line;
    unsigned int *interleaved;
    unsigned int *hilbert;
} CarryCells;

// the largest set as complex values and a table of two to the 20 places, with the cells above
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 26u;
}

// the exponent along a curve through the field
static SpectralAnswer carry_along(const CarryCells *cells, const unsigned int *order, unsigned int count,
                                  double *exponent)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        cells->line[at] = cells->field[order[at]];
    }
    return spectral_exponent_line(cells->line, count, CARRY_PLACE, exponent);
}

// The row of one field. The shortfall of each curve goes into `shortfalls`, where both ran. 1, or 0 with no room
static int carry_field_put(VerbaLinea *line, const CarryCells *cells, unsigned int dims, unsigned int side,
                           double target, double shortfalls[2], unsigned int *rows)
{
    unsigned int count = 1u;
    double over = 0.0;
    double interleaved = 0.0;
    double hilbert = 0.0;
    const int turned = dims <= CARRY_HILBERT_MOST;
    for (unsigned int axis = 0u; axis < dims; axis += 1u)
    {
        count *= side;
    }
    const SpectralAnswer whole = spectral_exponent_set(cells->field, side, dims, CARRY_PLACE, &over);
    const SpectralAnswer jumped = carry_along(cells, cells->interleaved, count, &interleaved);
    const SpectralAnswer walked = turned ? carry_along(cells, cells->hilbert, count, &hilbert) : SPECTRAL_MADE;
    if ((whole != SPECTRAL_MADE) || (jumped != SPECTRAL_MADE) || (walked != SPECTRAL_MADE))
    {
        return (whole != SPECTRAL_NO_ROOM) && (jumped != SPECTRAL_NO_ROOM) && (walked != SPECTRAL_NO_ROOM);
    }
    const double predicted = over / (double)dims;
    mmgr_line_put(line, "  ");
    byte_corpus_count_put(line, dims, 6u);
    byte_corpus_number_put(line, target, 2u, 8u);
    byte_corpus_number_put(line, over, 3u, 11u);
    byte_corpus_number_put(line, interleaved, 3u, 13u);
    if (!turned)
    {
        byte_corpus_name_put(line, "not run", 11u);
        byte_corpus_number_put(line, predicted, 3u, 11u);
        mmgr_line_ch(line, '\n');
        return 1;
    }
    byte_corpus_number_put(line, hilbert, 3u, 11u);
    byte_corpus_number_put(line, predicted, 3u, 11u);
    mmgr_line_fixed(line, predicted - hilbert, 3u, 0u, EMBED_FALSE);
    mmgr_line_ch(line, '\n');
    shortfalls[0] += predicted - interleaved;
    shortfalls[1] += predicted - hilbert;
    *rows += 1u;
    return 1;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    double shortfalls[2] = {0.0, 0.0};
    unsigned int rows = 0u;
    // Each cell lasts to the end of the program, past the cells of each field: the persistent tier
    double *const fields = (double *)platform_cell_cleared(2ULL * CARRY_CELLS_MOST, EMBED_SIZEOF(double), CARRY_PLACE,
                                                           PLATFORM_TIER_PERSISTENT);
    unsigned int *const orders = (unsigned int *)platform_cell_cleared(
        2ULL * CARRY_CELLS_MOST, EMBED_SIZEOF(unsigned int), CARRY_PLACE, PLATFORM_TIER_PERSISTENT);
    int ok = (fields != EMBED_NULL) && (orders != EMBED_NULL);
    const CarryCells cells = {.field = fields,
                              .line = ok ? &fields[CARRY_CELLS_MOST] : EMBED_NULL,
                              .interleaved = orders,
                              .hilbert = ok ? &orders[CARRY_CELLS_MOST] : EMBED_NULL};
    Pcg64 draw;
    pcg64_seeded(&draw, BYTE_CORPUS_SEED);
    mmgr_line_put(line, "  ");
    byte_corpus_name_put(line, "dims", 6u);
    byte_corpus_name_put(line, "asked", 8u);
    byte_corpus_name_put(line, "over the set", 11u);
    byte_corpus_name_put(line, "interleaved", 13u);
    byte_corpus_name_put(line, "hilbert", 11u);
    byte_corpus_name_put(line, "predicted", 11u);
    mmgr_line_put(line, "left after hilbert\n");
    for (unsigned int set = 0u; ok && (set < CARRY_SETS); set += 1u)
    {
        const unsigned int dims = CARRY_FIRST_DIMS + set;
        SpaceCurveCfg curve = {.curve = SPACE_CURVE_INTERLEAVED,
                               .side = s_sides[set],
                               .dims = dims,
                               .place = CARRY_PLACE,
                               .order = cells.interleaved};
        ok = space_curve_ordered(&curve);
        curve.curve = SPACE_CURVE_HILBERT;
        curve.order = cells.hilbert;
        ok = ok && space_curve_ordered(&curve);
        for (unsigned int at = 0u; ok && (at < CARRY_TARGETS); at += 1u)
        {
            ok = shaped_field_made(&(ShapedFieldCfg){.dims = dims,
                                                     .side = s_sides[set],
                                                     .slope = s_targets[at],
                                                     .draw = &draw,
                                                     .place = CARRY_PLACE,
                                                     .levels = cells.field}) &&
                 carry_field_put(line, &cells, dims, s_sides[set], s_targets[at], shortfalls, &rows);
        }
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the pool cannot hold a field\n");
        return 1;
    }
    if (rows != 0u)
    {
        const double jumps = shortfalls[0] / (double)rows;
        const double folds = shortfalls[1] / (double)rows;
        mmgr_line_put(line, "\n  shortfall while interleaving         ");
        mmgr_line_fixed(line, jumps, 3u, 0u, EMBED_FALSE);
        mmgr_line_put(line, "\n  shortfall on a curve that never jumps ");
        mmgr_line_fixed(line, folds, 3u, 0u, EMBED_FALSE);
        if (jumps != 0.0)
        {
            mmgr_line_put(line, "\n  share the jumps were responsible for  ");
            mmgr_line_fixed(line, 1.0 - (folds / jumps), 3u, 0u, EMBED_FALSE);
        }
        mmgr_line_put(line, "\n\n  the shortfall left on the better curve is the cost of the folding itself,\n"
                            "  and it belongs to reducing dimensions and not to any choice made here\n");
    }
    return 0;
}
