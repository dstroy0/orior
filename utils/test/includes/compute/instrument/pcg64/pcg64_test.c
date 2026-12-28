// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// pcg64_test.c: the draws of numpy, and the measurements that take their places from them.
//
// Each wanted value of a draw is what numpy.random.default_rng gives for the same seed. The wanted gap, excess and rate
// are what the same measurement gives in Python on the same symbols
#include "../../../../../../includes/compute/instrument/bit_volume/bit_volume.h"
#include "../../../../../../includes/compute/instrument/dispersion/dispersion.h"
#include "../../../../../../includes/compute/instrument/match_rate/match_rate.h"
#include "../../../../../../includes/compute/instrument/pcg64/pcg64.h"
#include "../../../../../../includes/compute/instrument/symmetric_eigen/symmetric_eigen.h"
#include "platform/platform.h"

#define TEST_PLACE platform_place_g_program_owner
#define TEST_SEED 0x51F7u
#define TEST_ORDER 20u
#define TEST_POPULATION 20000u
#define TEST_CHOSEN 1000u
#define TEST_SYMBOLS 6000u

typedef struct
{
    unsigned int checks;
    unsigned int failed;
} Pcg64TestCtx;

static Pcg64TestCtx s_test;
static unsigned int s_symbols[TEST_SYMBOLS];
static unsigned int s_places[TEST_POPULATION + TEST_CHOSEN];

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

static int test_near(double value, double wanted, double most)
{
    const double apart = value - wanted;
    return (apart < most) && (apart > -most);
}

static int test_same(const unsigned int *values, const unsigned int *wanted, unsigned int count)
{
    int same = 1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        same = same && (values[at] == wanted[at]);
    }
    return same;
}

static void test_draws(void)
{
    static const unsigned int integers[] = {514u, 828u, 685u, 62u, 568u, 185u};
    static const unsigned int order[TEST_ORDER] = {3u, 4u,  11u, 2u,  10u, 18u, 13u, 17u, 1u, 15u,
                                                   0u, 16u, 9u,  12u, 19u, 14u, 7u,  5u,  8u, 6u};
    static const unsigned int chosen[] = {14382u, 3334u, 6784u, 5210u};
    static const unsigned int chosen_last[] = {1251u, 13707u, 16570u, 10291u};
    unsigned int values[TEST_ORDER];
    Pcg64 draw;
    pcg64_seeded(&draw, TEST_SEED);
    const int first = pcg64_word(&draw) == 0xD41CE8B883BB6E5EULL;
    const int second = pcg64_word(&draw) == 0x100679A8AF7955C6ULL;
    test_check(first && second && (pcg64_word(&draw) == 0x2F66427A917D7AE5ULL), "the words of a seed");
    pcg64_seeded(&draw, TEST_SEED);
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        values[at] = pcg64_to(&draw, 999u);
    }
    test_check(test_same(values, integers, 6u), "whole numbers below a bound");
    pcg64_seeded(&draw, TEST_SEED);
    for (unsigned int at = 0u; at < TEST_ORDER; at += 1u)
    {
        values[at] = at;
    }
    pcg64_shuffled(&draw, values, TEST_ORDER);
    test_check(test_same(values, order, TEST_ORDER), "a drawn order");
    pcg64_seeded(&draw, TEST_SEED);
    const unsigned int *const places = pcg64_chosen(&draw, TEST_POPULATION, TEST_CHOSEN, s_places);
    test_check((places != EMBED_NULL) && test_same(places, chosen, 4u) &&
                   test_same(&places[TEST_CHOSEN - 4u], chosen_last, 4u),
               "a choice with no place two times");
    static const unsigned int few[] = {571u, 30u, 128u, 43u, 393u, 245u, 473u, 526u, 351u, 354u, 534u, 392u};
    static const unsigned int thin[] = {13707u, 1251u, 16568u, 11366u, 10289u};
    pcg64_seeded(&draw, TEST_SEED);
    test_check(test_same(pcg64_chosen(&draw, 700u, 12u, s_places), few, 12u), "a choice from a small population");
    pcg64_seeded(&draw, TEST_SEED);
    test_check(test_same(pcg64_chosen(&draw, TEST_POPULATION, 5u, s_places), thin, 5u),
               "a small choice from a large one");
    test_check(pcg64_chosen(&draw, 5u, 6u, s_places) == EMBED_NULL, "no choice is larger than its population");
}

static void test_eigen(void)
{
    // the values of the first are 1 and 3, and those of the second 2 - root 2, 2 and 2 + root 2
    double two[] = {2.0, 1.0, 1.0, 2.0};
    double three[] = {2.0, -1.0, 0.0, -1.0, 2.0, -1.0, 0.0, -1.0, 2.0};
    double values[3];
    const int settled = symmetric_eigen_values(two, 2u, values);
    test_check(settled && test_near(values[0] * values[1], 3.0, 1e-14) && test_near(values[0] + values[1], 4.0, 1e-14),
               "the eigenvalues of two rows");
    const int whole = symmetric_eigen_values(three, 3u, values);
    double squares = 0.0;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        squares += values[at] * values[at];
    }
    test_check(whole && test_near(values[0] + values[1] + values[2], 6.0, 1e-13) && test_near(squares, 16.0, 1e-12) &&
                   test_near(values[0] * values[1] * values[2], 4.0, 1e-12),
               "the sum, the squares and the product of three");
}

static void test_volume(void)
{
    double gap = 0.0;
    double excess = 0.0;
    for (unsigned int at = 0u; at < TEST_SYMBOLS; at += 1u)
    {
        s_symbols[at] = (at * at) % 251u;
    }
    BitVolumeCfg cfg = {.values = s_symbols, .count = 2000u, .width = 16u, .seed = 5u, .place = TEST_PLACE};
    test_check((bit_volume_gap(&cfg, &gap) == BIT_VOLUME_MADE) && test_near(gap, 0.0071912, 2e-6),
               "the gap over every point of a corpus");
    cfg = (BitVolumeCfg){
        .values = s_symbols, .count = TEST_SYMBOLS, .width = 32u, .seed = TEST_SEED, .place = TEST_PLACE};
    test_check((bit_volume_excess(&cfg, &excess) == BIT_VOLUME_MADE) && test_near(excess, 0.0061221, 2e-6),
               "the excess over drawn points and a shuffle");
    cfg.count = 19u;
    const int few = bit_volume_gap(&cfg, &gap) == BIT_VOLUME_NONE;
    for (unsigned int at = 0u; at < TEST_SYMBOLS; at += 1u)
    {
        s_symbols[at] = 7u;
    }
    cfg.count = 2000u;
    // a corpus of one symbol has bits that change with their place in it, and each point still repeats
    cfg.width = 2u;
    test_check(few && (bit_volume_gap(&cfg, &gap) == BIT_VOLUME_NONE), "too few symbols, and too few bits");
}

static void test_match(void)
{
    double rate = 0.0;
    Pcg64 draw;
    for (unsigned int at = 0u; at < 4000u; at += 1u)
    {
        s_symbols[at] = 97u + (((at % 7u) != 0u) ? ((at * at) % 11u) : ((at / 7u) % 13u));
    }
    MatchRateCfg cfg = {
        .symbols = s_symbols, .count = 4000u, .window = 512u, .samples = 50u, .longest = 100u, .draw = &draw};
    pcg64_seeded(&draw, TEST_SEED);
    test_check(match_rate(&cfg, &rate) && test_near(rate, 1.7374517374517375, 1e-12),
               "the rate of a text that repeats");
    for (unsigned int at = 0u; at < 4000u; at += 1u)
    {
        s_symbols[at] = at;
    }
    pcg64_seeded(&draw, TEST_SEED);
    test_check(match_rate(&cfg, &rate) && (rate == 9.0), "a text with no symbol two times has the bits of its window");
    cfg.count = 1023u;
    test_check(!match_rate(&cfg, &rate), "a text shorter than two windows has no rate");
}

static void test_dispersion(void)
{
    // the first symbol has gaps of 2, 2 and 1, the second of 2 alone, and the third comes once
    static const unsigned int row[] = {0u, 1u, 0u, 1u, 0u, 0u, 2u};
    DispersionUses uses[3];
    dispersion_counted(row, 7u, 3u, uses);
    test_check(test_near(dispersion_of(&uses[0], 2u), 0.28284271247461906, 1e-15), "the dispersion of three gaps");
    test_check((dispersion_of(&uses[1], 2u) == 0.0) && (dispersion_of(&uses[1], 3u) == DISPERSION_NONE) &&
                   (dispersion_of(&uses[2], 0u) == DISPERSION_NONE),
               "even gaps, and too few uses");
}

// binomials on both sides of the bound of the inversion, and with a chance above a half
static void test_binomials(void)
{
    static const unsigned int counts[4] = {300u, 400u, 5000u, 100000u};
    static const double chances[4] = {0.04, 0.3, 0.83, 0.5};
    static const unsigned int wanted[4][8] = {{15u, 7u, 9u, 12u, 14u, 14u, 18u, 15u},
                                              {114u, 108u, 138u, 126u, 126u, 122u, 133u, 109u},
                                              {4147u, 4167u, 4166u, 4173u, 4185u, 4160u, 4098u, 4145u},
                                              {50060u, 50048u, 50011u, 49888u, 49892u, 49958u, 50210u, 50345u}};
    static const double parts[5] = {0.5, 0.25, 0.125, 0.0625, 0.0625};
    static const unsigned int wanted_parts[5] = {434u, 232u, 105u, 56u, 73u};
    unsigned int found[8];
    int same = 1;
    Pcg64 draw;
    pcg64_seeded(&draw, TEST_SEED);
    for (unsigned int kind = 0u; kind < 4u; kind += 1u)
    {
        for (unsigned int at = 0u; at < 8u; at += 1u)
        {
            found[at] = pcg64_binomial(&draw, counts[kind], chances[kind]);
        }
        same = same && test_same(found, wanted[kind], 8u);
    }
    test_check(same, "binomials by both methods");
    pcg64_multinomial(&draw, 900u, parts, 5u, found);
    test_check(test_same(found, wanted_parts, 5u) && (pcg64_unit(&draw) == 0.3514765080383001),
               "a multinomial, and the draw after it");
}

// each vector has a length of 1, and the matrix only stretches it
static void test_vectors(void)
{
    static const double wanted[16] = {4.0, 1.0, 0.0, 0.5, 1.0, 3.0, 0.25, 0.0, 0.0, 0.25, 2.0, 1.5, 0.5, 0.0, 1.5, 1.0};
    double matrix[16];
    double values[4];
    double spare[4];
    double worst = 0.0;
    for (unsigned int at = 0u; at < 16u; at += 1u)
    {
        matrix[at] = wanted[at];
    }
    const int settled = symmetric_eigen_vectors(matrix, 4u, values, spare);
    for (unsigned int row = 0u; row < 4u; row += 1u)
    {
        double length = 0.0;
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            double sum = -values[row] * matrix[(row * 4u) + at];
            for (unsigned int from = 0u; from < 4u; from += 1u)
            {
                sum += wanted[(at * 4u) + from] * matrix[(row * 4u) + from];
            }
            worst = (sum > worst) ? sum : ((-sum > worst) ? -sum : worst);
            length += matrix[(row * 4u) + at] * matrix[(row * 4u) + at];
        }
        worst = test_near(length, 1.0, 1e-14) ? worst : 1.0;
    }
    test_check(settled && (worst < 1e-14), "the vectors of a symmetric matrix");
}

// the drawn places of the bits of 6,000 symbols, and a copy of the symbols
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 22u;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    test_draws();
    test_binomials();
    test_eigen();
    test_vectors();
    test_volume();
    test_match();
    test_dispersion();
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, "  pcg64: ");
    mmgr_line_decimal(line, s_test.checks, 1u);
    mmgr_line_put(line, " checks, ");
    mmgr_line_decimal(line, s_test.failed, 1u);
    mmgr_line_put(line, " failed\n");
    return (s_test.failed == 0u) ? 0 : 1;
}
