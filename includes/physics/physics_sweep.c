// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_sweep.c: the pairs of boxes that overlap, by sort and sweep. One sort puts the boxes in the order of their
// left edges. Then each box meets only the boxes after it that start before its right edge. Two boxes overlap where
// each starts before the other ends, across and down
#include "memoria_operor/memoria_operor.h"
#include "physics.h"

// the order of two boxes: the box with the left edge further left first
static int sweep_order(const void *left, const void *right)
{
    const PhysicsBox *const one = left;
    const PhysicsBox *const other = right;
    return (one->left < other->left) ? -1 : ((one->left > other->left) ? 1 : 0);
}

unsigned int physics_sweep_pairs(const PhysicsCfg *args)
{
    PhysicsBox *const boxes = args->boxes;
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = boxes, .scratch = args->scratch, .count = args->count,
                     .bytes = sizeof(PhysicsBox), .order = sweep_order);
    unsigned int found = 0u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const PhysicsBox *const box = &boxes[at];
        for (unsigned int next = at + 1u; (next < args->count) && (boxes[next].left < box->right); next += 1u)
        {
            const PhysicsBox *const other = &boxes[next];
            // a box with no width or no height overlaps nothing
            const int empty =
                (other->left >= other->right) || (other->top >= other->bottom) || (box->top >= box->bottom);
            if (empty || (other->top >= box->bottom) || (box->top >= other->bottom))
            {
                continue;
            }
            if (found < args->room)
            {
                const int lower = box->body < other->body;
                args->pairs_out[found] =
                    (PhysicsPair){.one = lower ? box->body : other->body, .other = lower ? other->body : box->body};
            }
            found += 1u;
        }
    }
    *args->pairs_count_out = found;
    return (found > args->room) ? PHYSICS_FULL : PHYSICS_SWEPT;
}
