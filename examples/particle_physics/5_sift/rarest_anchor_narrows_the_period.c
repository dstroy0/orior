// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PP-5-001
//
// The rarest signature as an anchor, and the one candidate for a period that a necessary condition keeps.
//
//   Usage:  examples/particle_physics/build_particle_physics.sh rarest_anchor_narrows_the_period
//
// Where a sequence has a period, each of its signatures is at two places that are one period apart. The period is then
// a difference between two places of every signature. That is a necessary condition, and the candidates are the lags
// that all of the signatures share. Each test is an equality, with no tolerance.
//
// The rarest signature goes first, as the kernel of the sift has it. A signature of the f block is at two places only,
// 32 apart. Its one difference cuts the candidates to a single lag. A common signature would keep many of them.
//
// That lag is not a period. The last check reads the whole sequence at 32 and finds hydrogen against arsenic at the
// first place. The table has no exact period, and the measure stage comes to the same result by another way.
#include "platform/platform.h"

#include "../element_sequence.h"

// the anchors to list, and the lags to list for each
#define ANCHOR_DETAIL 8u
#define ANCHOR_LAGS 8u

// each sequence is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

// Keeps the candidates that are a difference between two places of the anchor. The answer is how many there are
static unsigned int anchor_narrowed(const unsigned char symbols[ELEMENT_COUNT], unsigned int anchor,
                                    unsigned char candidates[ELEMENT_COUNT])
{
    unsigned int count = 0u;
    for (unsigned int lag = 1u; lag < ELEMENT_COUNT; lag += 1u)
    {
        int differs = 0;
        for (unsigned int at = 0u; (at + lag) < ELEMENT_COUNT; at += 1u)
        {
            differs = differs || ((symbols[at] == anchor) && (symbols[at + lag] == anchor));
        }
        candidates[lag] = ((candidates[lag] != 0u) && differs) ? 1u : 0u;
        count += candidates[lag];
    }
    return count;
}

// the first `most` candidates with a space between two, or a word for none
static void anchor_lags_put(VerbaLinea *line, const unsigned char candidates[ELEMENT_COUNT], unsigned int most)
{
    unsigned int put = 0u;
    for (unsigned int lag = 1u; (lag < ELEMENT_COUNT) && (put < most); lag += 1u)
    {
        if (candidates[lag] != 0u)
        {
            mmgr_line_put(line, (put != 0u) ? " " : "");
            mmgr_line_decimal(line, lag, 1u);
            put += 1u;
        }
    }
    mmgr_line_put(line, (put == 0u) ? "none" : "");
}

static int anchor_is_period(const unsigned char symbols[ELEMENT_COUNT], unsigned int lag)
{
    int same = 1;
    for (unsigned int at = 0u; (at + lag) < ELEMENT_COUNT; at += 1u)
    {
        same = same && (symbols[at] == symbols[at + lag]);
    }
    return same;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    ElementCensusRow rows[ELEMENT_SIGNATURES];
    unsigned char symbols[ELEMENT_COUNT];
    unsigned char candidates[ELEMENT_COUNT];
    const unsigned int count = element_census(rows);
    element_sequence(rows, count, symbols);
    for (unsigned int lag = 0u; lag < ELEMENT_COUNT; lag += 1u)
    {
        candidates[lag] = (lag != 0u) ? 1u : 0u;
    }
    mmgr_line_put(line, "\n  THE CASCADE. Candidate periods left located as each anchor's difference set is met.\n\n"
                        "    anchor     magnitude  survive   example lags\n"
                        "    start                 ");
    element_number_put(line, ELEMENT_COUNT - 1u, 10u);
    mmgr_line_put(line, "1 .. ");
    mmgr_line_decimal(line, ELEMENT_COUNT - 1u, 1u);
    mmgr_line_ch(line, '\n');
    for (unsigned int anchor = 0u; anchor < count; anchor += 1u)
    {
        const unsigned int survive = anchor_narrowed(symbols, anchor, candidates);
        if (anchor < ANCHOR_DETAIL)
        {
            mmgr_line_put(line, "    ");
            mmgr_line_put_columns(line, rows[anchor].text, 11u);
            element_number_put(line, ELEMENT_COUNT - rows[anchor].count, 11u);
            element_number_put(line, survive, 10u);
            anchor_lags_put(line, candidates, ANCHOR_LAGS);
            mmgr_line_ch(line, '\n');
        }
    }
    mmgr_line_put(line, "\n  survivors of the necessary condition over every anchor: ");
    anchor_lags_put(line, candidates, ELEMENT_COUNT);
    mmgr_line_ch(line, '\n');
    for (unsigned int lag = 1u; lag < ELEMENT_COUNT; lag += 1u)
    {
        if (candidates[lag] != 0u)
        {
            mmgr_line_put(line, "    lag ");
            mmgr_line_decimal(line, lag, 1u);
            mmgr_line_put(line, " as an actual period: ");
            mmgr_line_put(line, anchor_is_period(symbols, lag) ? "True\n" : "False\n");
        }
    }
    mmgr_line_put(line, "\n  the rarest anchor cut the candidates to one lag in a single step, an f-block signature\n"
                        "  at two places 32 apart. That lag is where every signature recurs, but the sequence does\n"
                        "  not read the same 32 apart. The table has no exact period, reached with the rare\n"
                        "  anchor doing the work and no tolerance anywhere.\n\n");
    return 0;
}
