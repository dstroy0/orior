// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ANY-2-002
//
// How many dimensions does a set have, from one line through it? For Section 4.2 of theory/workbooks/orior.
//
//   Usage:  examples/any_corpus/build_any_corpus.sh read_dimension
//
// A curve through a set of n dimensions gives its exponent over n. That helps only a person who has one of the two
// numbers. Here the question is whether the line has the count of the dimensions on its own. The program does not take
// the width, the exponent or the set.
//
// The first attempt looked for a repeat every n powers of two, at eight samples to each power of two. It found nothing
// in any set. Every field gave the lowest period of the search. A trend leaves that period, and no repeat does. It
// looked for the wrong shape, and its samples took the right one away.
//
// The line has one magnitude for each dimension. The interleaved curve gives bit zero to the first axis, bit
// one to the second, and bit n to the first again. A step of 2 to the k crosses a bit of axis k modulo n, and the
// roughness at that step belongs to that axis. There are n magnitudes, and they are only at the powers of two.
//
// Thus the roughness comes from the powers of two alone. The straight part comes off, and the rest goes into groups by
// the step modulo each count to try. The count with the most even groups is the answer. Each set has two exponents, and
// a count that followed the field and not the set would show.
#include "compute/instrument/dimension_count/dimension_count.h"
#include "compute/instrument/shaped_field/shaped_field.h"
#include "compute/instrument/space_curve/space_curve.h"
#include "platform/platform.h"

#include "../byte_corpus.h"

#define DIMENSION_PLACE platform_place_g_program_owner
#define DIMENSION_SETS 3u
#define DIMENSION_TARGETS 2u
#define DIMENSION_CURVES 2u
#define DIMENSION_FIRST 2u
// the largest set, 24 to the 4
#define DIMENSION_CELLS_MOST 331776u

static const unsigned int s_sides[DIMENSION_SETS] = {512u, 64u, 24u};
static const double s_targets[DIMENSION_TARGETS] = {2.0, 3.0};

typedef struct
{
    const char *label;
    SpaceCurve curve;
} DimensionCurve;

static const DimensionCurve s_curves[DIMENSION_CURVES] = {{"hilbert", SPACE_CURVE_HILBERT},
                                                          {"interleaved", SPACE_CURVE_INTERLEAVED}};

// the largest set as complex values and a table of two to the 20 places, with a field, a line and two orders
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 26u;
}

// the row of one line. 1 where the count is that of the set
static int dimension_line_put(VerbaLinea *line, const double *values, unsigned int count, unsigned int dims,
                              double target, const char *label, Pcg64 *draw)
{
    double marks[DIMENSION_COUNT_STEPS];
    DimensionCountScore scores[DIMENSION_COUNT_CANDIDATES];
    const unsigned int mark_count = dimension_count_roughness(values, count, marks);
    const unsigned int scored = dimension_count_scored(marks, mark_count, draw, scores);
    mmgr_line_put(line, "  ");
    byte_corpus_count_put(line, dims, 6u);
    byte_corpus_number_put(line, target, 2u, 8u);
    byte_corpus_name_put(line, label, 9u);
    if (scored == 0u)
    {
        mmgr_line_put(line, "nothing to score\n");
        return 0;
    }
    char runner[48];
    VerbaLinea words = mmgr_line_over(runner, EMBED_SIZEOF(runner));
    if (scored > 1u)
    {
        mmgr_line_decimal(&words, scores[1].count, 1u);
        mmgr_line_put(&words, " at ");
        mmgr_line_fixed(&words, scores[1].score, 2u, 0u, EMBED_FALSE);
    }
    else
    {
        mmgr_line_put(&words, "none");
    }
    (void)mmgr_line_finish(&words);
    byte_corpus_count_put(line, scores[0].count, 8u);
    byte_corpus_number_put(line, scores[0].score, 2u, 8u);
    byte_corpus_name_put(line, runner, 9u);
    mmgr_line_put(line, (scores[0].count == dims) ? "correct\n" : "wrong\n");
    return scores[0].count == dims;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    unsigned int hits = 0u;
    unsigned int total = 0u;
    // Each cell lasts to the end of the program, past the cells of each field: the persistent tier
    double *const field = (double *)platform_cell_cleared(2ULL * DIMENSION_CELLS_MOST, EMBED_SIZEOF(double),
                                                          DIMENSION_PLACE, PLATFORM_TIER_PERSISTENT);
    unsigned int *const orders =
        (unsigned int *)platform_cell_cleared((unsigned long long)DIMENSION_CURVES * DIMENSION_CELLS_MOST,
                                              EMBED_SIZEOF(unsigned int), DIMENSION_PLACE, PLATFORM_TIER_PERSISTENT);
    int ok = (field != EMBED_NULL) && (orders != EMBED_NULL);
    Pcg64 draw;
    pcg64_seeded(&draw, BYTE_CORPUS_SEED);
    mmgr_line_put(line, "  Predicted before measuring: the count that groups the magnitudes is the dimension.\n\n  ");
    byte_corpus_name_put(line, "dims", 6u);
    byte_corpus_name_put(line, "asked", 8u);
    byte_corpus_name_put(line, "curve", 9u);
    byte_corpus_name_put(line, "found", 8u);
    byte_corpus_name_put(line, "score", 8u);
    byte_corpus_name_put(line, "runner up", 9u);
    mmgr_line_put(line, "verdict\n");
    for (unsigned int set = 0u; ok && (set < DIMENSION_SETS); set += 1u)
    {
        const unsigned int dims = DIMENSION_FIRST + set;
        double *const values = &field[DIMENSION_CELLS_MOST];
        unsigned int count = 1u;
        for (unsigned int axis = 0u; axis < dims; axis += 1u)
        {
            count *= s_sides[set];
        }
        for (unsigned int curve = 0u; ok && (curve < DIMENSION_CURVES); curve += 1u)
        {
            ok = space_curve_ordered(
                &(SpaceCurveCfg){.curve = s_curves[curve].curve,
                                 .side = s_sides[set],
                                 .dims = dims,
                                 .place = DIMENSION_PLACE,
                                 .order = &orders[(unsigned long long)curve * DIMENSION_CELLS_MOST]});
        }
        for (unsigned int target = 0u; ok && (target < DIMENSION_TARGETS); target += 1u)
        {
            ok = shaped_field_made(&(ShapedFieldCfg){.dims = dims,
                                                     .side = s_sides[set],
                                                     .slope = s_targets[target],
                                                     .stretched = 1,
                                                     .draw = &draw,
                                                     .place = DIMENSION_PLACE,
                                                     .levels = field});
            for (unsigned int curve = 0u; ok && (curve < DIMENSION_CURVES); curve += 1u)
            {
                for (unsigned int at = 0u; at < count; at += 1u)
                {
                    values[at] = field[orders[((unsigned long long)curve * DIMENSION_CELLS_MOST) + at]];
                }
                hits += dimension_line_put(line, values, count, dims, s_targets[target], s_curves[curve].label, &draw)
                            ? 1u
                            : 0u;
                total += 1u;
            }
        }
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the pool cannot hold a field\n");
        return 1;
    }
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, hits, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, total, 1u);
    mmgr_line_put(line, " readings recovered the dimension count from the line alone\n");
    return 0;
}
