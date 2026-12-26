// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// turns_listed.c: the turned encodings that a widen step asks (turns_listed.h)
#include "turns_listed.h"
#include "../../../../../../includes/platform/platform.h"
#include "forms_chosen.h"
#include "runs_cases.h"

void khw_turns_listed(const KhwTurnsCfg *args, KhwTurnedTable *turned)
{
    turned->count = 0u;
    for (unsigned int at = args->until; at > args->from; at -= 1u)
    {
        const KhwAnswered form = args->named_read[at - 1u];
        const int framed = (form.frame != (unsigned int)FRAME_RELATION_COUNT);
        if ((args->discover != 0) && (form.phase != KHW_PHASE_CLASSIFIED))
        {
            continue;
        }
        for (unsigned int bit = KHW_TURN_FIRST; (bit <= KHW_TURN_LAST) && (turned->count < KHW_FORMS); bit += 1u)
        {
            int inside = 0;
            for (unsigned int run = 0u; run < form.runs; run += 1u)
            {
                inside = inside ||
                         ((form.place[run] != KHW_PLACE_NONE) && (bit >= form.first[run]) && (bit <= form.last[run]));
            }
            unsigned long long low = form.low;
            unsigned long long high = form.high;
            khw_run_write(&low, &high, bit, bit, khw_run_read(low, high, bit, bit) ^ 1ULL);
            int seen = inside || khw_form_among(args->named_read, args->until, low, high);
            for (unsigned int other = 0u; (other < turned->count) && !seen; other += 1u)
            {
                seen = (turned->low[other] == low) && (turned->high[other] == high);
            }
            if (!seen)
            {
                turned->low[turned->count] = low;
                turned->high[turned->count] = high;
                turned->framed[turned->count] = framed;
                turned->count += 1u;
            }
        }
    }
}
