// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// phase_test.c: the energies of short lines by hand, the period of a line with a pattern, and the band of its shuffles.
// Then the two routes of the means and of the values, and the share of a noise
#include "compute/instrument/phase_background/phase_background.h"
#include "compute/instrument/phase_energy/phase_energy.h"
#include "platform/platform.h"

#define TEST_VALUES 60u
#define TEST_PERIOD 5u
#define TEST_LONG 9216u

static struct
{
    unsigned int checks;
    unsigned int failed;
} s_test;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 22u;
}

static void test_check(int holds, const char *label)
{
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, holds ? "  ok   " : "  FAIL ");
    mmgr_line_put(line, label);
    mmgr_line_ch(line, '\n');
    s_test.checks += 1u;
    s_test.failed += holds ? 0u : 1u;
}

static int test_is(const ExactRational *value, long long part, long long whole)
{
    const ExactRational wanted = exact_rational(part, whole);
    return exact_rational_order(value, &wanted) == 0;
}

// an order with no pattern in it, from the steps of a linear generator
static void test_shuffled(const int *values, unsigned int count, unsigned int seed, int *shuffled)
{
    unsigned int state = seed;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        shuffled[at] = values[at];
    }
    for (unsigned int at = count; at > 1u; at -= 1u)
    {
        state = (state * 1103515245u) + 12345u;
        const unsigned int other = (state >> 16u) % at;
        const int held = shuffled[at - 1u];
        shuffled[at - 1u] = shuffled[other];
        shuffled[other] = held;
    }
}

static void test_energy(void)
{
    // the phases of 1 2 3 5 5 by 2 have the sums 9 and 7 over 3 and 2 values: 27 + 49/2 - 256/5
    static const int s_short[5] = {1, 2, 3, 5, 5};
    static const int s_exact[6] = {4, 9, 4, 9, 4, 9};
    ExactRational ratio;
    const ExactRational between = phase_energy_between(s_short, 5u, 2u);
    test_check(test_is(&between, 3LL, 10LL), "the energy between two phases of different counts");
    // the whole energy is 64 - 256/5 = 64/5, and 25/2 of it is inside the phases
    test_check(phase_energy_ratio(s_short, 5u, 2u, &ratio) && test_is(&ratio, 9LL, 125LL), "the ratio of the energies");
    test_check(!phase_energy_ratio(s_exact, 6u, 2u, &ratio), "a line that repeats with no noise has no ratio");
    test_check(!phase_energy_ratio(s_short, 5u, 1u, &ratio) && !phase_energy_ratio(s_short, 5u, 5u, &ratio),
               "a period of 1 and one of the whole count have no ratio");
}

// A line of 9216 values, half of them 0 and half 255. The products over a common whole pass 64 bits at period 2
static void test_long(void)
{
    static int s_long[TEST_LONG];
    ExactRational ratio;
    for (unsigned int at = 0u; at < TEST_LONG; at += 1u)
    {
        s_long[at] = ((at % 2u) == 0u) ? 0 : 255;
    }
    s_long[0] = 255;
    // the first phase has one value of 255 in 4608, and the second phase has 255 in all of them
    test_check(phase_energy_fits(s_long, TEST_LONG) && phase_energy_ratio(s_long, TEST_LONG, 2u, &ratio) &&
                   test_is(&ratio, 4607LL * 9214LL, 2LL),
               "the ratio of a long line of bytes");
    s_long[1] = 2147483647;
    s_long[2] = -2;
    test_check(!phase_energy_fits(s_long, TEST_LONG), "a line whose squares pass 64 bits does not fit");
}

static void test_period(const int *values)
{
    int room[TEST_VALUES];
    PhasePeriod best;
    PhaseBand band;
    phase_energy_period(values, TEST_VALUES, 20u, &best);
    test_check(best.found && (best.period == TEST_PERIOD), "the period of the pattern, and not a multiple of it");
    phase_energy_band(values, TEST_VALUES, 20u, 4u, 7u, test_shuffled, room, &band);
    test_check((band.drawn == 4u) && (exact_rational_order(&band.low, &band.high) <= 0), "the band of four orders");
    test_check(exact_rational_order(&best.ratio, &band.high) > 0, "the pattern is above its band");
    phase_energy_period(values, 3u, 20u, &best);
    test_check(!best.found, "three values have no period");
}

static void test_background(const int *values)
{
    static const int s_none[7] = {0, 0, 0, 10, 10, 20, 20};
    ExactRational means[TEST_PERIOD];
    ExactRational stepped[TEST_PERIOD];
    int majority[TEST_PERIOD];
    int median[TEST_PERIOD];
    int same = phase_means(values, TEST_VALUES - 2u, TEST_PERIOD, means) &&
               phase_means_stepped(values, TEST_VALUES - 2u, TEST_PERIOD, stepped);
    for (unsigned int phase = 0u; phase < TEST_PERIOD; phase += 1u)
    {
        same = same && (exact_rational_order(&means[phase], &stepped[phase]) == 0);
    }
    test_check(same, "the two routes of the means, on phases of different counts");
    phase_majority(s_none, 7u, 1u, majority);
    phase_median(s_none, 7u, 1u, median);
    test_check((majority[0] == 0) && (median[0] == 10), "the two routes differ where no value has a majority");
    phase_majority(&s_none[3], 4u, 1u, majority);
    phase_median(&s_none[3], 4u, 1u, median);
    test_check((majority[0] == 10) && (median[0] == 10), "the lowest of two equal counts, and the lower middle");
}

static void test_removal(void)
{
    PhaseRemoval removal;
    const ExactRational half = exact_rational(21LL, 2LL);
    const ExactRational right = exact_rational(5LL, 1LL);
    const ExactRational far = exact_rational(9LL, 1LL);
    phase_removal_begun(&removal);
    ExactRational share = phase_removal_share(&removal);
    test_check(test_is(&share, 1LL, 1LL), "no noise is a share of 1");
    phase_removal_put(&removal, 12, &half, 10);
    phase_removal_put(&removal, 5, &right, 5);
    share = phase_removal_share(&removal);
    test_check(test_is(&share, 15LL, 16LL), "a noise of 2 with a half of 1 left");
    phase_removal_put(&removal, 5, &far, 5);
    share = phase_removal_share(&removal);
    test_check(removal.ok && test_is(&share, -49LL, 16LL), "a method that adds more than it takes is below 0");
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    static const int s_pattern[TEST_PERIOD] = {10, 40, 90, 60, 20};
    int values[TEST_VALUES];
    for (unsigned int at = 0u; at < TEST_VALUES; at += 1u)
    {
        // Explicit cast of a remainder below 7
        values[at] = s_pattern[at % TEST_PERIOD] + (int)((at * at) % 7u);
    }
    test_energy();
    test_long();
    test_period(values);
    test_background(values);
    test_removal();
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, "  phase: ");
    mmgr_line_decimal(line, s_test.checks, 1u);
    mmgr_line_put(line, " checks, ");
    mmgr_line_decimal(line, s_test.failed, 1u);
    mmgr_line_put(line, " failed\n");
    return (s_test.failed == 0u) ? 0 : 1;
}
