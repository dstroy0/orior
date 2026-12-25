// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_slot_order.h: the draw order of the slots at a frame, from the keys of an animation, and the moves of a
// `slot` in it. The calls hold no state (skeleton_slot_order.c)
#ifndef R2D_SKELETON_SLOT_ORDER_H
#define R2D_SKELETON_SLOT_ORDER_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/reddo/reddo2d/skeleton.h"

typedef struct R2dSkeletonSlotOrderCfg R2dSkeletonSlotOrderCfg;

// a move of a `slot` by a key of the active animation: its frame, its `slot`, and its places
typedef struct
{
    unsigned int frame;
    unsigned int slot;
    long long places;
} R2dSkeletonSlotMove;

// the moves of the draw order in the animation `animation` of `skeleton_read` into the `room` moves at `moves_out`. The
// answer is their count
unsigned int r2d_skeleton_slot_order_keys(const R2dSkeletonSlotOrderCfg *args);
// The place of the last key of the `count` moves at `moves_read` up to the place `place`, REDDO2D_NONE for none
unsigned int r2d_skeleton_slot_order_last(const R2dSkeletonSlotOrderCfg *args);
// The order of `slots` slots into `order_out`, the `slot` at each place. The moves at the place `place` give it, and
// REDDO2D_NONE gives that of the setup pose
void r2d_skeleton_slot_order_shown(const R2dSkeletonSlotOrderCfg *args);
// The run of `count` slots from the `slot` `slot` on moved to the place `place` of the order `order_out` of `slots`
// slots, and the others keep their order. 1, or 0 where it is there, or the order does not have it whole
int r2d_skeleton_slot_order_moved(const R2dSkeletonSlotOrderCfg *args);
// The bytes that the keys of the draw order of `skeleton_read` take in a new order of its slots, at most
size_t r2d_skeleton_slot_order_room(const R2dSkeletonSlotOrderCfg *args);
// The place in `skeleton_read` of each of the `slots` slots with the names `names_read`, into `order_out`. A `slot`
// with a new name keeps its number. The answer is 1 where the name of a `slot` has another place
int r2d_skeleton_slot_order_renumbered(const R2dSkeletonSlotOrderCfg *args);

struct R2dSkeletonSlotOrderCfg
{
    const Reddo2dSkeleton *skeleton_read;
    unsigned int animation;
    R2dSkeletonSlotMove *moves_out;
    unsigned int room;
    const R2dSkeletonSlotMove *moves_read;
    unsigned int count;
    unsigned int place;
    unsigned int slots;
    unsigned int slot;
    const char (*names_read)[REDDO2D_CHAIN_BYTES];
    unsigned int *order_out;
};

typedef struct
{
    unsigned int (*keys)(const R2dSkeletonSlotOrderCfg *args);
    unsigned int (*last)(const R2dSkeletonSlotOrderCfg *args);
    void (*shown)(const R2dSkeletonSlotOrderCfg *args);
    int (*moved)(const R2dSkeletonSlotOrderCfg *args);
    size_t (*room)(const R2dSkeletonSlotOrderCfg *args);
    int (*renumbered)(const R2dSkeletonSlotOrderCfg *args);
} R2dSkeletonSlotOrderNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSlotOrderNs, keys, last, shown, moved, room, renumbered);
EMBED_TABLE_STORAGE R2dSkeletonSlotOrderNs r2d_skeleton_slot_order EMBED_UNUSED = {
    .keys = r2d_skeleton_slot_order_keys,
    .last = r2d_skeleton_slot_order_last,
    .shown = r2d_skeleton_slot_order_shown,
    .moved = r2d_skeleton_slot_order_moved,
    .room = r2d_skeleton_slot_order_room,
    .renumbered = r2d_skeleton_slot_order_renumbered,
};

#endif
