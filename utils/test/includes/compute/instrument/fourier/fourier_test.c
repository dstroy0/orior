// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// fourier_test.c: the transform against the sum that defines it, and what stands on it. That is the curves through a
// set, the exponent of a field with a known one, and the count of the dimensions. The entropy of blocks comes last
#include "../../../../../../includes/compute/instrument/dimension_count/dimension_count.h"
#include "../../../../../../includes/compute/instrument/fourier/fourier.h"
#include "../../../../../../includes/compute/instrument/pcg64/pcg64.h"
#include "../../../../../../includes/compute/instrument/shaped_field/shaped_field.h"
#include "../../../../../../includes/compute/instrument/space_curve/space_curve.h"
#include "../../../../../../includes/compute/instrument/spectral_exponent/spectral_exponent.h"
#include "../../../../../../includes/compute/instrument/symbol_entropy/symbol_entropy.h"
#include "base/arith/arith.h"
#include "platform/platform.h"

#define TEST_PLACE platform_place_g_program_owner
#define TEST_SEED 0x51F7u
#define TEST_PI 3.14159265358979323846
#define TEST_LINE 64u
#define TEST_SIDE 64u
#define TEST_CELLS (TEST_SIDE * TEST_SIDE)
#define TEST_CUBE 512u

typedef struct
{
    unsigned int checks;
    unsigned int failed;
} FourierTestCtx;

static FourierTestCtx s_test;
static double s_field[TEST_CELLS];
static unsigned int s_order[TEST_CELLS];

static void test_check(int holds, const char *what)
{
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, holds ? "  ok   " : "  FAIL ");
    mmgr_line_put(line, what);
    mmgr_line_ch(line, '\n');
    platform_line_out_ended();
    s_test.checks += 1u;
    s_test.failed += holds ? 0u : 1u;
}

// The largest distance between a transform of `count` drawn values and the sum that defines it. `back` takes the
// largest distance of the values after the way back
static double test_line_error(unsigned int count, double *back)
{
    FourierValue values[TEST_LINE];
    FourierValue moved[TEST_LINE];
    FourierPlan plan;
    Pcg64 draw;
    double most = 0.0;
    pcg64_seeded(&draw, count);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        values[at] = (FourierValue){.real = pcg64_unit(&draw), .imaginary = pcg64_unit(&draw)};
        moved[at] = values[at];
    }
    if (!fourier_planned(count, TEST_PLACE, &plan))
    {
        return 1.0;
    }
    fourier_line(&plan, moved, 0);
    for (unsigned int frequency = 0u; frequency < count; frequency += 1u)
    {
        FourierValue sum = {0.0, 0.0};
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            const double angle = (-2.0 * TEST_PI * (double)((frequency * at) % count)) / (double)count;
            sum.real += (values[at].real * arith_cos(angle)) - (values[at].imaginary * arith_sin(angle));
            sum.imaginary += (values[at].real * arith_sin(angle)) + (values[at].imaginary * arith_cos(angle));
        }
        most = arith_max(most, arith_abs(moved[frequency].real - sum.real));
        most = arith_max(most, arith_abs(moved[frequency].imaginary - sum.imaginary));
    }
    fourier_line(&plan, moved, 1);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        *back = arith_max(*back, arith_abs(moved[at].real - values[at].real));
        *back = arith_max(*back, arith_abs(moved[at].imaginary - values[at].imaginary));
    }
    fourier_released(&plan);
    return most;
}

static void test_transform(void)
{
    FourierPlan plan;
    double most = 0.0;
    double back = 0.0;
    for (unsigned int count = 1u; count <= TEST_LINE; count += 1u)
    {
        most = arith_max(most, test_line_error(count, &back));
    }
    // each sine of the sum has an error of up to 2e-14, and a sum has 128 of them
    test_check(most < 3e-12, "every length from 1 to 64 against its sum");
    test_check(back < 1e-14, "every length from 1 to 64, there and back");
    // one wave across the last axis of a plane has all of its power at two places
    FourierValue plane[36];
    for (unsigned int at = 0u; at < 36u; at += 1u)
    {
        plane[at] = (FourierValue){.real = arith_cos((2.0 * TEST_PI * (double)(at % 6u)) / 6.0)};
    }
    const int planned = fourier_planned(6u, TEST_PLACE, &plan);
    if (planned)
    {
        fourier_set(&plan, plane, 2u, 0);
        fourier_released(&plan);
    }
    double rest = 0.0;
    for (unsigned int at = 0u; at < 36u; at += 1u)
    {
        rest += ((at != 1u) && (at != 5u)) ? arith_hypot(plane[at].real, plane[at].imaginary) : 0.0;
    }
    test_check(planned && (arith_abs(plane[1].real - 18.0) < 1e-11) && (arith_abs(plane[5].real - 18.0) < 1e-11) &&
                   (rest < 1e-11),
               "a wave across one axis of a plane");
    test_check(!fourier_planned(0u, TEST_PLACE, &plan), "a line of no values has no plan");
}

// A plane of 6 rows and 10 columns against the sum that defines each value of its transform, and the way back
static void test_plane(void)
{
    FourierPlan down;
    FourierPlan across;
    FourierValue given[60];
    FourierValue plane[60];
    double most = 0.0;
    double back = 0.0;
    const double turn = -2.0 * 3.14159265358979323846;
    const int planned = fourier_planned(6u, TEST_PLACE, &down) && fourier_planned(10u, TEST_PLACE, &across);
    for (unsigned int at = 0u; at < 60u; at += 1u)
    {
        given[at] = (FourierValue){.real = (double)((at * at) % 17u), .imaginary = (double)((at * 5u) % 7u)};
        plane[at] = given[at];
    }
    if (planned)
    {
        fourier_plane(&down, &across, plane, 0);
    }
    for (unsigned int out = 0u; out < 60u; out += 1u)
    {
        FourierValue sum = {0.0, 0.0};
        for (unsigned int at = 0u; at < 60u; at += 1u)
        {
            const double part =
                ((double)((out / 10u) * (at / 10u)) / 6.0) + ((double)((out % 10u) * (at % 10u)) / 10.0);
            const double real = arith_cos(turn * part);
            const double imaginary = arith_sin(turn * part);
            sum.real += (given[at].real * real) - (given[at].imaginary * imaginary);
            sum.imaginary += (given[at].real * imaginary) + (given[at].imaginary * real);
        }
        most = arith_max(most, arith_hypot(sum.real - plane[out].real, sum.imaginary - plane[out].imaginary));
    }
    test_check(planned && (most < 1e-11), "a plane with two different sides against its sum");
    if (planned)
    {
        fourier_plane(&down, &across, plane, 1);
    }
    for (unsigned int at = 0u; at < 60u; at += 1u)
    {
        back = arith_max(back, arith_hypot(given[at].real - plane[at].real, given[at].imaginary - plane[at].imaginary));
    }
    test_check(planned && (back < 1e-13), "the same plane, there and back");
    fourier_released(&across);
    fourier_released(&down);
}

static void test_curves(void)
{
    static const unsigned int first[] = {0u, 4u, 1u, 5u, 8u, 12u, 9u, 13u};
    unsigned int order[TEST_CUBE];
    int seen[TEST_CUBE] = {0};
    SpaceCurveCfg cfg = {.curve = SPACE_CURVE_INTERLEAVED, .side = 4u, .dims = 2u, .place = TEST_PLACE, .order = order};
    int same = space_curve_ordered(&cfg);
    for (unsigned int at = 0u; same && (at < 8u); at += 1u)
    {
        same = order[at] == first[at];
    }
    test_check(same, "one bit of each axis in turn");
    cfg = (SpaceCurveCfg){.curve = SPACE_CURVE_HILBERT, .side = 8u, .dims = 3u, .place = TEST_PLACE, .order = order};
    int whole = space_curve_ordered(&cfg);
    for (unsigned int at = 0u; whole && (at < TEST_CUBE); at += 1u)
    {
        whole = !seen[order[at]];
        seen[order[at]] = 1;
        unsigned int steps = 0u;
        unsigned int here = order[at];
        unsigned int there = order[(at == 0u) ? 0u : (at - 1u)];
        for (unsigned int axis = 0u; axis < 3u; axis += 1u)
        {
            const unsigned int one = here % 8u;
            const unsigned int other = there % 8u;
            steps += (one > other) ? (one - other) : (other - one);
            here /= 8u;
            there /= 8u;
        }
        whole = whole && (steps == ((at == 0u) ? 0u : 1u));
    }
    test_check(whole, "the curve of Hilbert goes through each cell once and never jumps");
}

static void test_field(void)
{
    double line[TEST_CELLS];
    double over = 0.0;
    double along = 0.0;
    Pcg64 draw;
    pcg64_seeded(&draw, TEST_SEED);
    const int made = shaped_field_made(&(ShapedFieldCfg){
        .dims = 2u, .side = TEST_SIDE, .slope = 3.0, .draw = &draw, .place = TEST_PLACE, .levels = s_field});
    test_check(made && (spectral_exponent_set(s_field, TEST_SIDE, 2u, TEST_PLACE, &over) == SPECTRAL_MADE) &&
                   (over > 2.7) && (over < 3.3),
               "a field with the exponent that it was made for");
    const int ordered = space_curve_ordered(&(SpaceCurveCfg){
        .curve = SPACE_CURVE_HILBERT, .side = TEST_SIDE, .dims = 2u, .place = TEST_PLACE, .order = s_order});
    for (unsigned int at = 0u; ordered && (at < TEST_CELLS); at += 1u)
    {
        line[at] = s_field[s_order[at]];
    }
    test_check(ordered && (spectral_exponent_line(line, TEST_CELLS, TEST_PLACE, &along) == SPECTRAL_MADE) &&
                   (along > (0.4 * over)) && (along < (0.6 * over)),
               "about half of it along a curve through two dimensions");
    for (unsigned int at = 0u; at < TEST_CELLS; at += 1u)
    {
        line[at] = 7.0;
    }
    test_check(spectral_exponent_line(line, TEST_CELLS, TEST_PLACE, &along) == SPECTRAL_NONE,
               "a line that does not change has no exponent");
}

static void test_dimensions(void)
{
    // three magnitudes in turn on a trend that goes up by half a power of two at each step
    static const double turn[] = {1.0, 3.0, 9.0};
    double marks[DIMENSION_COUNT_STEPS];
    DimensionCountScore scores[DIMENSION_COUNT_CANDIDATES];
    double line[5] = {0.0, 1.0, 3.0, 6.0, 10.0};
    Pcg64 draw;
    pcg64_seeded(&draw, TEST_SEED);
    test_check((dimension_count_roughness(line, 5u, marks) == 3u) && (marks[0] == 2.5) && (marks[1] == 5.0) &&
                   (marks[2] == 10.0),
               "the roughness at each power of two");
    for (unsigned int at = 0u; at < DIMENSION_COUNT_STEPS; at += 1u)
    {
        marks[at] = turn[at % 3u] * arith_pow(2.0, 0.5 * (double)at) * (1.0 + (0.01 * (double)(at % 5u)));
    }
    const unsigned int scored = dimension_count_scored(marks, DIMENSION_COUNT_STEPS, &draw, scores);
    test_check((scored > 1u) && (scores[0].count == 3u) && (scores[0].score > scores[1].score),
               "three magnitudes are three dimensions");
    test_check(dimension_count_scored(marks, 7u, &draw, scores) == 0u, "seven marks are too few");
}

static void test_entropy(void)
{
    static const unsigned int counts[] = {5u, 5u, 0u, 5u, 5u};
    static const unsigned int symbols[] = {0u, 1u, 0u, 1u, 0u, 1u, 0u, 1u, 0u};
    unsigned int room[4];
    SymbolCollision collision;
    double bits = 0.0;
    unsigned int seen = 0u;
    test_check(symbol_collision(counts, 5u, &collision) && (collision.bits == 2.0) && (collision.cut == 4.0) &&
                   (collision.distinct == 4u) && (collision.top == 0.25),
               "four symbols of one count have two bits");
    test_check(!symbol_collision(&counts[2], 1u, &collision), "a corpus of no symbols has none");
    SymbolBlocksCfg cfg = {.symbols = symbols, .count = 9u, .width = 2u, .order = 2u, .counts = room};
    test_check(symbol_blocks(&cfg, &bits, &seen) && (bits == 1.0) && (seen == 2u) && (room[1] == 4u) && (room[2] == 4u),
               "two blocks in turn have one bit");
    cfg.count = 2u;
    test_check(!symbol_blocks(&cfg, &bits, &seen), "a text no longer than a block has no entropy");
}

static void test_normal(void)
{
    // what numpy.random.default_rng(0x51F7).standard_normal gives, to a few of its last bits
    static const double wanted[] = {0x1.a4a49ce1e26bdp-1, -0x1.0b18c3de7cb74p+0, 0x1.310d0233eb93fp+0,
                                    -0x1.19d77027036cep-4};
    double squares = 0.0;
    int same = 1;
    Pcg64 draw;
    pcg64_seeded(&draw, TEST_SEED);
    for (unsigned int at = 0u; at < 100000u; at += 1u)
    {
        const double value = pcg64_normal(&draw);
        same = same && ((at >= 4u) || (arith_abs(value - wanted[at]) < 1e-15));
        squares += value * value;
    }
    test_check(same, "the first normal numbers of a seed");
    test_check((squares > 98500.0) && (squares < 101500.0), "a deviation of one over 100,000 of them");
}

// the tables of the transforms, a field and its copies
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 24u;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    test_transform();
    test_plane();
    test_curves();
    test_field();
    test_dimensions();
    test_entropy();
    test_normal();
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, "  fourier: ");
    mmgr_line_decimal(line, s_test.checks, 1u);
    mmgr_line_put(line, " checks, ");
    mmgr_line_decimal(line, s_test.failed, 1u);
    mmgr_line_put(line, " failed\n");
    return (s_test.failed == 0u) ? 0 : 1;
}
