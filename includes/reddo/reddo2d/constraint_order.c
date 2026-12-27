// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// constraint_order.c: the order in which the constraints of a skeleton apply, and the order that Reset of Spine gives.
// A constraint that moves a bone gives each bone under it a new matrix. Thus the bones under it lose the change of a
// constraint before it. Reset puts each constraint after those that it waits for. Two that wait for each other keep
// their order
#include "constraint_order.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// a constraint and its `order`, for the sort
typedef struct
{
    double order;
    unsigned int constraint;
} ConstraintPlace;

// the order of two constraints: by `order`, then by their place in the file
static int constraint_place_order(const void *left, const void *right)
{
    const ConstraintPlace *const one = (const ConstraintPlace *)left;
    const ConstraintPlace *const other = (const ConstraintPlace *)right;
    if (one->order != other->order)
    {
        return (one->order < other->order) ? -1 : 1;
    }
    return (one->constraint < other->constraint) ? -1 : ((one->constraint > other->constraint) ? 1 : 0);
}

void constraint_order_read(const Reddo2dSkeleton *skeleton, unsigned int *order_out)
{
    ConstraintPlace places[REDDO2D_CONSTRAINTS];
    ConstraintPlace spare[REDDO2D_CONSTRAINTS];
    const unsigned int count = skeleton->count.constraints;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        places[at] =
            (ConstraintPlace){.order = skeleton->constraints[at].value[REDDO2D_CONSTRAINT_ORDER], .constraint = at};
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = places, .bytes = EMBED_SIZEOF(ConstraintPlace), .scratch = spare,
                     .count = count, .order = constraint_place_order);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        order_out[at] = places[at].constraint;
    }
}

// 1 where the animation of the slider `slider` has a key of the record at the place `place`
static int constraint_keys(const Reddo2dSkeleton *skeleton, const Reddo2dConstraint *slider, unsigned int place)
{
    const Reddo2dAnimation *const animation = &skeleton->animations[REDDO2D_SKELETON_INDEX(slider->target)];
    int keyed = 0;
    for (unsigned int at = 0u; at < animation->keys; at += 1u)
    {
        keyed |= skeleton->keys[animation->first_key + at].target == place;
    }
    return keyed;
}

// 1 where the constraint `other` moves the bone `bone` or a bone over it. A slider moves the bones that its animation
// has keys of, and it reads its own bone alone
static int constraint_moves(const Reddo2dSkeleton *skeleton, const Reddo2dConstraint *other, unsigned int bone)
{
    const int slider = other->kind == REDDO2D_CONSTRAINT_SLIDER;
    int moves = 0;
    while ((bone != REDDO2D_NONE) && !moves)
    {
        moves = slider && constraint_keys(skeleton, other, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, bone));
        for (unsigned int link = 0u; !slider && (link < other->links); link += 1u)
        {
            moves |= REDDO2D_SKELETON_INDEX(skeleton->links[other->first_link + link]) == bone;
        }
        bone = skeleton->bones[bone].parent;
    }
    return moves;
}

// 1 where the constraint at the place `at` goes after `other`
static int constraint_waits(const Reddo2dSkeleton *skeleton, unsigned int at, const Reddo2dConstraint *other)
{
    const Reddo2dConstraint *const one = &skeleton->constraints[at];
    unsigned int target = REDDO2D_NONE;
    if ((other->kind == REDDO2D_CONSTRAINT_SLIDER) &&
        constraint_keys(skeleton, other, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_CONSTRAINT, at)))
    {
        // the slider gives the constraint its values
        return 1;
    }
    if (one->kind == REDDO2D_CONSTRAINT_SLIDER)
    {
        const int reads = one->links != 0u;
        return reads && constraint_moves(skeleton, other, REDDO2D_SKELETON_INDEX(skeleton->links[one->first_link]));
    }
    if (one->kind != REDDO2D_CONSTRAINT_PHYSICS)
    {
        const unsigned int place = REDDO2D_SKELETON_INDEX(one->target);
        target = (one->kind == REDDO2D_CONSTRAINT_PATH) ? skeleton->slots[place].bone : place;
    }
    int waits = constraint_moves(skeleton, other, target);
    for (unsigned int link = 0u; (link < one->links) && !waits; link += 1u)
    {
        const unsigned int bone = REDDO2D_SKELETON_INDEX(skeleton->links[one->first_link + link]);
        waits = constraint_moves(skeleton, other, skeleton->bones[bone].parent);
    }
    return waits;
}

void constraint_order_settled(const Reddo2dSkeleton *skeleton, unsigned int *order_out)
{
    _Static_assert(REDDO2D_CONSTRAINTS <= 64u, "constraint_order.c: a word holds a bit for each constraint");
    const unsigned int count = skeleton->count.constraints;
    unsigned int now[REDDO2D_CONSTRAINTS];
    unsigned long long waits[REDDO2D_CONSTRAINTS] = {0ULL};
    constraint_order_read(skeleton, now);
    // a bit for each place of the order now that the constraint at a place waits for
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        for (unsigned int other = 0u; other < count; other += 1u)
        {
            const int after = (other != at) && constraint_waits(skeleton, now[at], &skeleton->constraints[now[other]]);
            // a truth is 1 or 0
            waits[at] |= (unsigned long long)after << other;
        }
    }
    unsigned long long left = (count >= 64u) ? ~0ULL : ((1ULL << count) - 1ULL);
    for (unsigned int put = 0u; put < count; put += 1u)
    {
        // the first one left that waits for none of those left, or else the first one left
        unsigned int first = REDDO2D_NONE;
        unsigned int ready = REDDO2D_NONE;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            const int stays = ((left >> at) & 1ULL) != 0ULL;
            first = (stays && (first == REDDO2D_NONE)) ? at : first;
            ready = (stays && (ready == REDDO2D_NONE) && ((waits[at] & left) == 0ULL)) ? at : ready;
        }
        const unsigned int next = (ready != REDDO2D_NONE) ? ready : first;
        order_out[put] = now[next];
        left &= ~(1ULL << next);
    }
}

// 1 where the constraint `constraint` of `skeleton` stands in the folder `folder`
static int constraint_foldered(const Reddo2dSkeleton *skeleton, unsigned int constraint, const char *folder)
{
    return EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = skeleton->constraints[constraint].name, .other = folder,
                      .cap = REDDO2D_CHAIN_BYTES) != EMBED_FALSE;
}

void constraint_order_foldered(const Reddo2dSkeleton *skeleton, const char *folder, unsigned int *order_out)
{
    const unsigned int count = skeleton->count.constraints;
    unsigned int settled[REDDO2D_CONSTRAINTS];
    constraint_order_read(skeleton, order_out);
    constraint_order_settled(skeleton, settled);
    // both orders have the same constraints of the folder, and thus each place of one has an entry of the other
    unsigned int next = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (!constraint_foldered(skeleton, order_out[at], folder))
        {
            continue;
        }
        while ((next < count) && !constraint_foldered(skeleton, settled[next], folder))
        {
            next += 1u;
        }
        order_out[at] = (next < count) ? settled[next] : order_out[at];
        next += 1u;
    }
}

int constraint_order_moved(unsigned int *order, unsigned int count, unsigned int moved, unsigned int before)
{
    unsigned int from = 0u;
    while ((from < count) && (order[from] != moved))
    {
        from += 1u;
    }
    if (from == count)
    {
        return 0;
    }
    // the constraints after it close its place, and those from the other one on make room
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &order[from], .src = &order[from + 1u],
               .bytes = (embed_word)(count - from - 1u) * EMBED_SIZEOF(order[0]));
    unsigned int to = 0u;
    while ((to < (count - 1u)) && (order[to] != before))
    {
        to += 1u;
    }
    EMBED_CALL(memor.move_up, MemoriaCfg, .dst = &order[to + 1u], .src = &order[to],
               .bytes = (embed_word)(count - to - 1u) * EMBED_SIZEOF(order[0]));
    order[to] = moved;
    return 1;
}
