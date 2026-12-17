// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// frame_walk.h: the walk that halves its span over a number. A relation is true on one side of a bound at that number,
// and not past it. The walk is in C, for the frame's queries and the check that verifies them (P11 Step 9).
#ifndef FRAME_WALK_H
#define FRAME_WALK_H

#ifdef __cplusplus
extern "C"
{
#endif

    // `truthy` a number the relation is true at and `falsy` one past it that it does not. The walk moves each to the
    // middle the relation gives the same answer as, until the two are adjacent. `predicate` gets `context` at every
    // middle, and never at the two ends themselves. The truthy end, the greatest number the relation is true at before
    // the bound
    static inline unsigned long long frame_greatest(int (*predicate)(unsigned long long, void *), void *context,
                                                    unsigned long long truthy, unsigned long long falsy)
    {
        while ((falsy - truthy) > 1ULL)
        {
            const unsigned long long middle = truthy + ((falsy - truthy) / 2ULL);
            if (predicate(middle, context) != 0)
            {
                truthy = middle;
            }
            else
            {
                falsy = middle;
            }
        }
        return truthy;
    }

#ifdef __cplusplus
}
#endif

#endif
