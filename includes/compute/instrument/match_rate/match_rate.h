// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// match_rate.h: the bits for each symbol of a text, from how far the text repeats what a window behind it holds.
//
// A count of blocks cannot see past four symbols, as the blocks outgrow the text. A match has no such wall. At a place,
// the shortest run that the window behind has not seen says how much the window knows. A dependency of any length shows
// as a long match, and it needs to occur only one time.
//
// The rate rises with the window for a shuffled text too, and a shuffle holds nothing past one symbol. That rise is of
// the estimator. The measurement is the distance between a text and its shuffle at one window
#ifndef MATCH_RATE_H
#define MATCH_RATE_H
#include "../pcg64/pcg64.h"

EMBED_BEGIN_DECLS

// The symbols, the window behind a place, the places to draw, and the longest run to look for
typedef struct
{
    const unsigned int *symbols;
    unsigned int count;
    unsigned int window;
    unsigned int samples;
    unsigned int longest;
    Pcg64 *draw;
} MatchRateCfg;

// The rate into `rate`. 1, or 0 where the text is shorter than two windows, or than a window with the longest run
int match_rate(const MatchRateCfg *args, double *rate);

EMBED_END_DECLS
#endif
