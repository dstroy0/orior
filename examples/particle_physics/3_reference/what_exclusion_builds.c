// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PP-3-001
//
// The rows of the periodic table against two references: one with only their counts, and one with no exclusion.
//
//   Usage:  examples/particle_physics/build_particle_physics.sh what_exclusion_builds
//
// A reference is the data with one property taken away. The first keeps the count of each signature and shuffles their
// order. A period that is in the order falls to the floor there, and a period that is in the counts stays.
//
// The second takes away the exclusion of Pauli. Every electron then goes to 1s, and an element is only its count of
// electrons. No two elements have the same signature, and nothing comes back.
//
// The control is the real order, the only one of the three with matches at 8, 18 and 32.
#include "platform/platform.h"

#include "../../0_experimental/exact_zeta/zeta_shuffle.h"
#include "../element_sequence.h"

#define EXCLUSION_SEED 0x51F7u
#define EXCLUSION_LAGS 3u

// the lengths of the rows
static const unsigned int s_lags[EXCLUSION_LAGS] = {8u, 18u, 32u};

// each sequence is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

static void exclusion_arm_put(VerbaLinea *line, const char *name, const unsigned char symbols[ELEMENT_COUNT])
{
    ElementRates rates;
    unsigned int tallest = 1u;
    element_rates(symbols, &rates);
    for (unsigned int lag = 2u; lag <= ELEMENT_LAGS; lag += 1u)
    {
        tallest = (rates.rates[lag] > rates.rates[tallest]) ? lag : tallest;
    }
    mmgr_line_put(line, "    ");
    mmgr_line_put_columns(line, name, 17u);
    mmgr_line_fixed(line, rates.floor, 3u, 6u, EMBED_FALSE);
    mmgr_line_ch(line, ' ');
    for (unsigned int at = 0u; at < EXCLUSION_LAGS; at += 1u)
    {
        mmgr_line_put(line, "  ");
        mmgr_line_fixed(line, rates.rates[s_lags[at]], 3u, 0u, EMBED_FALSE);
    }
    mmgr_line_put(line, "   ");
    mmgr_line_fixed(line, rates.rates[tallest], 3u, 6u, EMBED_FALSE);
    mmgr_line_put(line, " @ ");
    mmgr_line_decimal(line, tallest, 1u);
    mmgr_line_ch(line, '\n');
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    ElementCensusRow rows[ELEMENT_SIGNATURES];
    unsigned char real[ELEMENT_COUNT];
    unsigned char shuffled[ELEMENT_COUNT];
    unsigned char ladder[ELEMENT_COUNT];
    const unsigned int count = element_census(rows);
    element_sequence(rows, count, real);
    element_sequence(rows, count, shuffled);
    zeta_permuted(shuffled, ELEMENT_COUNT, EXCLUSION_SEED);
    for (unsigned int at = 0u; at < ELEMENT_COUNT; at += 1u)
    {
        // Explicit cast of a count below 118: each element is a symbol of its own
        ladder[at] = (unsigned char)at;
    }
    mmgr_line_put(line, "\n  THE RECURRENCE AGAINST ITS BACKGROUNDS. Match rate at the row lengths 8, 18, 32.\n\n"
                        "    arm               floor       8     18     32   tallest lag\n");
    exclusion_arm_put(line, "real (Pauli)", real);
    exclusion_arm_put(line, "counts retained", shuffled);
    exclusion_arm_put(line, "no exclusion", ladder);
    mmgr_line_put(line, "\n  The real accumulation is above its floor at 8, 18 and 32. With the counts kept and\n"
                        "  the order deleted, those drop to the floor. The recurrence is in the order Pauli\n"
                        "  fills the shells in and not in the counts. Deleting the exclusion leaves a ladder of\n"
                        "  distinct counts with a floor of zero and nothing to recur: no shells, no table.\n\n");
    return 0;
}
