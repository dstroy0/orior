// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PP-4-001
//
// The periodic table against a single period, and the lengths of its rows from where the shells close.
//
//   Usage:  examples/particle_physics/build_particle_physics.sh shell_closures_from_the_difference_set
//
// A sequence with one period has its matches at one lag and at the multiples of it. The rows of the table are 2, 8, 8,
// 18, 18, 32 and 32 long. No one lag then has all of the matches, and a report of one period would be wrong for most of
// the table.
//
// The gap between two closures is one number each time. A shell closes on a full p subshell, and helium closes the
// first row on a full s. The gaps are the lengths of the rows, and nothing here told the program what a row is.
//
// The floor is the rate that a shuffle of the same signatures reaches at any lag. A rate above it comes from the order.
// Stage three shuffles the signatures and shows that the rates fall to it.
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#include "../element_sequence.h"

// the lags to list, and the closures of the table with room for one more
#define CLOSURE_LAGS 10u
#define CLOSURE_MOST 8u
#define CLOSURE_HELIUM 2u

typedef struct
{
    unsigned int lag;
    double rate;
} ClosureLag;

// each sequence is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

// the higher rate first, and the shorter lag where two rates are equal
static int closure_lag_order(const void *left, const void *right)
{
    const ClosureLag *const one = (const ClosureLag *)left;
    const ClosureLag *const other = (const ClosureLag *)right;
    if (one->rate != other->rate)
    {
        return (one->rate > other->rate) ? -1 : 1;
    }
    return (one->lag < other->lag) ? -1 : ((one->lag > other->lag) ? 1 : 0);
}

static void closure_rates_put(VerbaLinea *line, const ElementRates *rates)
{
    ClosureLag lags[ELEMENT_LAGS];
    ClosureLag spare[ELEMENT_LAGS];
    for (unsigned int at = 0u; at < ELEMENT_LAGS; at += 1u)
    {
        lags[at] = (ClosureLag){.lag = at + 1u, .rate = rates->rates[at + 1u]};
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = lags, .bytes = EMBED_SIZEOF(ClosureLag), .scratch = spare,
                     .count = ELEMENT_LAGS, .order = closure_lag_order);
    mmgr_line_put(line, "\n  THE MATCH RATE. How often a signature equals the one `lag` elements ahead.\n\n"
                        "    a shuffle of these signatures reaches ");
    mmgr_line_fixed(line, rates->floor, 3u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " at any lag; a lag above that repeats\n"
                        "    for a reason the counts do not force.\n\n"
                        "       lag       rate over floor\n");
    for (unsigned int at = 0u; at < CLOSURE_LAGS; at += 1u)
    {
        mmgr_line_put(line, "    ");
        mmgr_line_decimal_columns(line, lags[at].lag, 6u);
        mmgr_line_ch(line, ' ');
        mmgr_line_fixed(line, lags[at].rate, 3u, 10u, EMBED_FALSE);
        mmgr_line_ch(line, ' ');
        mmgr_line_fixed(line, lags[at].rate / rates->floor, 2u, 9u, EMBED_FALSE);
        mmgr_line_put(line, "x\n");
    }
}

// the atomic numbers where a shell closes, from the signatures alone
static unsigned int closure_found(unsigned int closed[CLOSURE_MOST])
{
    unsigned int count = 0u;
    for (unsigned int number = 1u; (number <= ELEMENT_COUNT) && (count < CLOSURE_MOST); number += 1u)
    {
        const ElementSignature signature = element_signature(number);
        if (((element_kind_letter(signature.azimuthal) == 'p') && (signature.population == 6u)) ||
            (number == CLOSURE_HELIUM))
        {
            closed[count] = number;
            count += 1u;
        }
    }
    return count;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    ElementCensusRow rows[ELEMENT_SIGNATURES];
    unsigned char symbols[ELEMENT_COUNT];
    ElementRates rates;
    unsigned int closed[CLOSURE_MOST];
    element_sequence(rows, element_census(rows), symbols);
    element_rates(symbols, &rates);
    closure_rates_put(line, &rates);
    const unsigned int count = closure_found(closed);
    mmgr_line_put(line, "\n  THE CLOSURES. Where a shell fills, and the gaps between, read off the signatures.\n\n"
                        "    closures at Z:");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_ch(line, ' ');
        mmgr_line_decimal(line, closed[at], 1u);
    }
    mmgr_line_put(line, "\n    row lengths (the gaps):");
    for (unsigned int at = 1u; at < count; at += 1u)
    {
        mmgr_line_ch(line, ' ');
        mmgr_line_decimal(line, closed[at] - closed[at - 1u], 1u);
    }
    mmgr_line_put(line, "\n    the whole set of closure positions is the periodic table's row structure, and no\n"
                        "    single lag above carries it because the rows are not one length.\n\n");
    return 0;
}
