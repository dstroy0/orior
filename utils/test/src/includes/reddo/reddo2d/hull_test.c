// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// hull_test.c: the check of the convex hull of a polygon. The walk meets each corner once, and leaves out a place
// inside the hull and a place on a side. Places at one spot end the walk
#include "../../../../../../includes/reddo/reddo2d/hull.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_MOST 8u

// the corners of the hull of the `count` places `places` into `corners`. The answer is their count
static unsigned int walked(const float *places, unsigned int count, unsigned int *corners)
{
    const unsigned int first = EMBED_CALL(reddo2d_hull.first, Reddo2dHullCfg, .places_read = places, .count = count);
    unsigned int at = first;
    unsigned int found = 0u;
    do
    {
        corners[found] = at;
        found += 1u;
        at = EMBED_CALL(reddo2d_hull.next, Reddo2dHullCfg, .places_read = places, .count = count, .at = at);
    } while ((at != first) && (found < count));
    return found;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    unsigned int corners[CHECK_MOST] = {0u};
    // a square with a place on its upper side, and a notch to its middle
    static const float s_notched[12] = {0.0f, 0.0f, 2.0f, 0.0f, 4.0f, 0.0f, 4.0f, 4.0f, 2.0f, 2.0f, 0.0f, 4.0f};
    const unsigned int count = walked(s_notched, 6u, corners);
    cli_check((count == 4u) && (corners[0] == 0u) && (corners[1] == 2u) && (corners[2] == 3u) && (corners[3] == 5u),
              "the hull has the four corners of the square, in one way round");
    static const float s_one[6] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    cli_check(walked(s_one, 3u, corners) == 1u, "places at one spot give one corner");
    static const float s_line[6] = {0.0f, 0.0f, 1.0f, 1.0f, 2.0f, 2.0f};
    cli_check(walked(s_line, 3u, corners) == 2u, "a line has its two ends");
    return cli_on_check();
}
