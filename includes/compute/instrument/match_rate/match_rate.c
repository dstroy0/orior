// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// match_rate.c: the longest run at a drawn place that is whole inside the window behind it
#include "match_rate.h"
#include "base/arith/arith.h"

// The most symbols from `here` that the window before it holds as one run, at max `most`. A longer run
// must have the symbol just past the longest one so far. That symbol is the first test at each place of the window
static unsigned int match_rate_longest(const unsigned int *here, unsigned int window, unsigned int most)
{
    const unsigned int *const behind = here - window;
    unsigned int best = 0u;
    for (unsigned int at = 0u; (best < most) && ((at + best) < window); at += 1u)
    {
        if ((behind[at + best] != here[best]) || (behind[at] != here[0]))
        {
            continue;
        }
        const unsigned int room = ((window - at) < most) ? (window - at) : most;
        unsigned int held = 0u;
        while ((held < room) && (behind[at + held] == here[held]))
        {
            held += 1u;
        }
        best = (held > best) ? held : best;
    }
    return best;
}

int match_rate(const MatchRateCfg *args, double *rate)
{
    if (((args->count / 2u) < args->window) || (args->longest < 2u) || (args->samples == 0u) || (args->window == 0u) ||
        (args->count <= (args->window + args->longest)))
    {
        return 0;
    }
    const unsigned int places = args->count - args->longest - args->window;
    unsigned long long sum = 0ULL;
    for (unsigned int sample = 0u; sample < args->samples; sample += 1u)
    {
        const unsigned int start = args->window + pcg64_to(args->draw, places - 1u);
        // the shortest run that the window has not seen is one symbol longer than the longest that it has
        sum += match_rate_longest(&args->symbols[start], args->window, args->longest - 1u) + 1ULL;
    }
    *rate = arith_log2((double)args->window) / ((double)sum / (double)args->samples);
    return 1;
}
