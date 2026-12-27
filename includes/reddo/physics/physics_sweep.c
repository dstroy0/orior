// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_sweep.c: the pairs of boxes that overlap, by sort and sweep. One sort puts the boxes in the order of their
// left edges. Then each box meets only the boxes after it that start before its right edge. Two boxes overlap where
// each starts before the other ends, across and down. The sweep of two lists goes over both at once, and each box meets
// the boxes of the other list alone
#include "memoria_operor/memoria_operor.h"
#include "physics.h"

// the order of two boxes: the box with the left edge further left first
static int sweep_order(const void *left, const void *right)
{
    const PhysicsBox *const one = left;
    const PhysicsBox *const other = right;
    return (one->left < other->left) ? -1 : ((one->left > other->left) ? 1 : 0);
}

// 1 where `other` overlaps `box`. `other` starts at the left edge of `box` or past it, and before its right edge. Each
// box has width and height, and each starts before the other ends down
static unsigned int sweep_overlaps(const PhysicsBox *box, const PhysicsBox *other)
{
    return (unsigned int)((other->left < other->right) & (other->top < other->bottom) & (box->top < box->bottom) &
                          (other->top < box->bottom) & (box->top < other->bottom));
}

void physics_sweep_sorted(const PhysicsCfg *args)
{
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = args->boxes, .scratch = args->scratch, .count = args->count,
                     .bytes = EMBED_SIZEOF(PhysicsBox), .order = sweep_order);
}

unsigned int physics_sweep_pairs(const PhysicsCfg *args)
{
    PhysicsBox *const boxes = args->boxes;
    const PhysicsSweepPlace from = (args->place != EMBED_NULL) ? *args->place : (PhysicsSweepPlace){0};
    if ((from.at | from.next) == 0u)
    {
        physics_sweep_sorted(args);
    }
    unsigned int found = 0u;
    // the store of a pair that does not overlap, or of a pair past the room
    PhysicsPair spare;
    for (unsigned int at = from.at; at < args->count; at += 1u)
    {
        const PhysicsBox *const box = &boxes[at];
        const unsigned int first = ((at == from.at) && (from.next != 0u)) ? from.next : (at + 1u);
        for (unsigned int next = first; (next < args->count) && (boxes[next].left < box->right); next += 1u)
        {
            if ((args->place != EMBED_NULL) && (found == args->room))
            {
                *args->place = (PhysicsSweepPlace){.at = at, .next = next};
                *args->pairs_count_out = found;
                return PHYSICS_FULL;
            }
            const PhysicsBox *const other = &boxes[next];
            const unsigned int overlap = sweep_overlaps(box, other);
            const unsigned int lower = (unsigned int)(box->body < other->body);
            PhysicsPair *const to = ((overlap != 0u) && (found < args->room)) ? &args->pairs_out[found] : &spare;
            *to = (PhysicsPair){.one = lower ? box->body : other->body, .other = lower ? other->body : box->body};
            found += overlap;
        }
    }
    *args->pairs_count_out = found;
    return (found > args->room) ? PHYSICS_FULL : PHYSICS_SWEPT;
}

unsigned int physics_sweep_crossed(const PhysicsCfg *args)
{
    const PhysicsBox *const boxes = args->boxes;
    const PhysicsBox *const fixed = args->fixed;
    const PhysicsSweepPlace from = (args->place != EMBED_NULL) ? *args->place : (PhysicsSweepPlace){0};
    unsigned int found = 0u;
    unsigned int at = from.at;
    unsigned int fixed_at = from.fixed_at;
    unsigned int resumed = from.next;
    // the store of a pair that does not overlap, or of a pair past the room
    PhysicsPair spare;
    // where one list ends, no box of it starts past a box that stays in the other list
    while ((at < args->count) && (fixed_at < args->fixed_count))
    {
        // of two boxes with the same left edge, the one of `boxes` goes first, and thus no pair comes twice
        const unsigned int moves = (unsigned int)(boxes[at].left <= fixed[fixed_at].left);
        const PhysicsBox *const box = (moves != 0u) ? &boxes[at] : &fixed[fixed_at];
        const PhysicsBox *const others = (moves != 0u) ? fixed : boxes;
        const unsigned int others_count = (moves != 0u) ? args->fixed_count : args->count;
        const unsigned int first = (resumed != 0u) ? resumed : ((moves != 0u) ? fixed_at : at);
        resumed = 0u;
        for (unsigned int next = first; (next < others_count) && (others[next].left < box->right); next += 1u)
        {
            if ((args->place != EMBED_NULL) && (found == args->room))
            {
                *args->place = (PhysicsSweepPlace){.at = at, .fixed_at = fixed_at, .next = next};
                *args->pairs_count_out = found;
                return PHYSICS_FULL;
            }
            const PhysicsBox *const other = &others[next];
            const unsigned int overlap = sweep_overlaps(box, other);
            PhysicsPair *const to = ((overlap != 0u) && (found < args->room)) ? &args->pairs_out[found] : &spare;
            *to = (PhysicsPair){.one = (moves != 0u) ? box->body : other->body,
                                .other = (moves != 0u) ? other->body : box->body};
            found += overlap;
        }
        at += moves;
        fixed_at += 1u - moves;
    }
    *args->pairs_count_out = found;
    return (found > args->room) ? PHYSICS_FULL : PHYSICS_SWEPT;
}
