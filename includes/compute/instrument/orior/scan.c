// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/*
 *
 * Every use falls under AGPL-3.0-or-later unless you have explicit permission. That permission is either a
 * negotiated commercial licensing contract or an educator's license issued to you personally.
 */
/**
 * @file scan.c
 * @brief The steering scan in portable C11, the reference that the tests grade every other scan arm
 * against.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * ONE PRIMITIVE. At one fixed needle offset, count the truthy alignments whose corpus byte at that
 * offset equals the needle byte that the level tests. That is the operation that a planner requests of
 * a scan engine. It is the same question that every wide arm answers faster.
 *
 * @note THE REFERENCE. This arm uses no intrinsic and no compiler extension. It builds anywhere that a
 *       C11 compiler runs, and every other scan arm returns the same count or has a defect. That is
 *       the contract that OriorSteerEngine carries, the same one that the exact arms carry in
 *       deps/base/includes/base/exact_types/integers/arm.h.
 * @note It counts a scan call, and never a wide call. orior_steer_count.c keeps the two
 *       counts, and orior_steer_scan_counted adds one scan to them. A wide arm
 *       counts in both. Wide over total is the share served on the vector path.
 */

#include "embed_types.h"
#include "orior.h"

embed_word orior_steer_truthy_after_portable(const embed_u8 *corpus, embed_word alignments, const embed_u8 *alive,
                                             embed_u8 wanted, embed_word offset, unsigned int place)
{
    // a host arm takes no cell, and leaves the owner unread
    (void)place;
    orior_steer_scan_counted(0);

    if ((corpus == EMBED_NULL) || (alive == EMBED_NULL) || (alignments == 0u))
    {
        return 0u;
    }

    embed_word located = 0u;
    for (embed_word at = 0u; at < alignments; at += 1u)
    {
        if (alive[at] == 0u)
        {
            continue;
        }
        if (corpus[at + offset] == wanted)
        {
            located += 1u;
        }
    }
    return located;
}

const OriorSteerEngine *orior_steer_portable_engine(void)
{
    static const OriorSteerEngine engine = {"portable", orior_steer_truthy_after_portable};

    return &engine;
}
