// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_slot_order.c: the draw order of the slots at a frame
#include "skeleton_slot_order.h"

#include "../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../includes/reddo/reddo2d/draw_order.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of a statement of a key of the draw order past the name of its `slot`, at most
#define DRAWN_ADDS 32u

unsigned int r2d_skeleton_slot_order_keys(const R2dSkeletonSlotOrderCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAnimation *const held = &skeleton->animations[args->animation];
    unsigned int count = 0u;
    for (unsigned int at = 0u; (at < held->keys) && (count < args->room); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[held->first_key + at];
        if (key->timeline == REDDO2D_TIMELINE_DRAWORDER)
        {
            const unsigned int frame = EMBED_CALL(reddo2d_dopesheet_rate.placed, Reddo2dDopesheetCfg,
                                                  .seconds = key->time, .fps = skeleton->fps);
            // a place in the draw order is a whole number far inside 32 bits
            args->moves_out[count] =
                (R2dSkeletonSlotMove){frame, REDDO2D_SKELETON_INDEX(key->target), (long long)key->value[0]};
            count += 1u;
        }
    }
    return count;
}

unsigned int r2d_skeleton_slot_order_last(const R2dSkeletonSlotOrderCfg *args)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const unsigned int frame = args->moves_read[at].frame;
        found = ((frame <= args->place) && ((found == REDDO2D_NONE) || (frame > found))) ? frame : found;
    }
    return found;
}

void r2d_skeleton_slot_order_shown(const R2dSkeletonSlotOrderCfg *args)
{
    long long places[REDDO2D_SLOTS];
    for (unsigned int slot = 0u; slot < args->slots; slot += 1u)
    {
        places[slot] = DRAW_ORDER_UNMOVED;
    }
    for (unsigned int at = 0u; (args->place != REDDO2D_NONE) && (at < args->count); at += 1u)
    {
        const R2dSkeletonSlotMove *const move = &args->moves_read[at];
        if ((move->frame == args->place) && (move->slot < args->slots))
        {
            places[move->slot] = (long long)move->slot + move->places;
        }
    }
    draw_order_made(places, args->slots, args->order_out);
}

int r2d_skeleton_slot_order_moved(const R2dSkeletonSlotOrderCfg *args)
{
    unsigned int *const order = args->order_out;
    unsigned int from = 0u;
    while ((from < args->slots) && (order[from] != args->slot))
    {
        from += 1u;
    }
    const unsigned int run = args->count;
    if ((run == 0u) || (run > args->slots) || (from > (args->slots - run)) || (args->place > (args->slots - run)) ||
        (from == args->place))
    {
        return 0;
    }
    unsigned int taken[REDDO2D_SLOTS];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = taken, .src = &order[from], .bytes = (size_t)run * sizeof(taken[0]));
    // the slots between the two places go over to the other side of the run
    if (args->place < from)
    {
        EMBED_CALL(memor.move_up, MemoriaCfg, .dst = &order[args->place + run], .src = &order[args->place],
                   .bytes = (size_t)(from - args->place) * sizeof(taken[0]));
    }
    else
    {
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &order[from], .src = &order[from + run],
                   .bytes = (size_t)(args->place - from) * sizeof(taken[0]));
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &order[args->place], .src = taken,
               .bytes = (size_t)run * sizeof(taken[0]));
    return 1;
}

// each key can move each `slot`, and a new time begins a key
size_t r2d_skeleton_slot_order_room(const R2dSkeletonSlotOrderCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    size_t each = 0u;
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        each += EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = skeleton->slots[slot].name, .cap = REDDO2D_CHAIN_BYTES) +
                DRAWN_ADDS;
    }
    size_t keys = 0u;
    for (unsigned int at = 0u; at < skeleton->count.animations; at += 1u)
    {
        const Reddo2dAnimation *const animation = &skeleton->animations[at];
        double time = -1.0;
        for (unsigned int place = 0u; place < animation->keys; place += 1u)
        {
            const Reddo2dKey *const key = &skeleton->keys[animation->first_key + place];
            const int begins = (key->timeline == REDDO2D_TIMELINE_DRAWORDER) && (key->time != time);
            keys += begins ? 1u : 0u;
            time = begins ? key->time : time;
        }
    }
    return keys * each;
}

int r2d_skeleton_slot_order_renumbered(const R2dSkeletonSlotOrderCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    int moved = 0;
    for (unsigned int slot = 0u; slot < args->slots; slot += 1u)
    {
        const char *const name = args->names_read[slot];
        const int stays =
            (slot < skeleton->count.slots) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = skeleton->slots[slot].name,
                                                         .other = name, .cap = REDDO2D_CHAIN_BYTES);
        const unsigned int found =
            stays ? REDDO2D_NONE
                  : EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = name);
        const int renumbered = (found != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(found) == REDDO2D_SKELETON_SLOT);
        args->order_out[slot] = renumbered ? REDDO2D_SKELETON_INDEX(found) : slot;
        moved = moved || renumbered;
    }
    return moved;
}
