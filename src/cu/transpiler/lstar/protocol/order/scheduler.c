// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scheduler.c: a round of questions carried together, with the one that settles the most entries first
#include "scheduler.h"

unsigned int scheduler_round(RunQuestion *const *question, const unsigned int *settles, unsigned int count)
{
    unsigned int answered = 0u;
    for (unsigned int first = 0u; first < count; first += SCHEDULER_ROUND_MAX)
    {
        const unsigned int carried = ((count - first) < SCHEDULER_ROUND_MAX) ? (count - first) : SCHEDULER_ROUND_MAX;
        // the order of the round by insertion, with the one that settles the most first, and the order passed kept
        // between equals. A round holds few enough questions for that
        RunQuestion *ordered[SCHEDULER_ROUND_MAX];
        unsigned int weight[SCHEDULER_ROUND_MAX];
        for (unsigned int at = 0u; at < carried; at += 1u)
        {
            unsigned int place = at;
            while ((place > 0u) && (weight[place - 1u] < settles[first + at]))
            {
                ordered[place] = ordered[place - 1u];
                weight[place] = weight[place - 1u];
                place -= 1u;
            }
            ordered[place] = question[first + at];
            weight[place] = settles[first + at];
        }
        answered += run_channel_put_many(ordered, carried);
    }
    return answered;
}
