// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_slot_order.h: the draw order of the slots at a frame, from the keys of an animation, and the moves of a
// `slot` in it. A folder of the draw order has keys of its own, which move the slots of the folder after the keys of
// the whole order. The calls hold no state (skeleton_slot_order.c)
#ifndef R2D_SKELETON_SLOT_ORDER_H
#define R2D_SKELETON_SLOT_ORDER_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/reddo/reddo2d/skeleton.h"

typedef struct R2dSkeletonSlotOrderCfg R2dSkeletonSlotOrderCfg;

// the words of a bit for each `slot`
#define R2D_SKELETON_SLOT_ORDER_WORDS ((REDDO2D_SLOTS + 63u) / 64u)
// The keys that an order takes. They are that of the whole draw order, those without which the order does not show, or
// that of one folder
#define R2D_SKELETON_SLOT_ORDER_WHOLE 1u
#define R2D_SKELETON_SLOT_ORDER_NEEDED 2u
#define R2D_SKELETON_SLOT_ORDER_FOLDER 3u

// A move of a `slot` by a key of the active animation: its frame, its `slot`, and its places. `folder` is 0 for a key
// of the whole draw order. For a key of a folder it is the number of the folder from 1. The slots of such a key follow
// each other in their order. A folder comes after each folder that it stands in
typedef struct
{
    unsigned int frame;
    unsigned int slot;
    long long places;
    unsigned int folder;
} R2dSkeletonSlotMove;

// the moves of the draw order in the animation `animation` of `skeleton_read` into the `room` moves at `moves_out`. The
// answer is their count
unsigned int r2d_skeleton_slot_order_keys(const R2dSkeletonSlotOrderCfg *args);
// The place of the last key of the whole draw order up to the place `place`, among the `count` moves at `moves_read`.
// REDDO2D_NONE for none
unsigned int r2d_skeleton_slot_order_last(const R2dSkeletonSlotOrderCfg *args);
// The order of `slots` slots at the place `place` into `order_out`, the `slot` at each place. The last key of the whole
// order gives it, and then the last key of each folder. REDDO2D_NONE gives the order of the setup pose
void r2d_skeleton_slot_order_shown(const R2dSkeletonSlotOrderCfg *args);
// The keys at the place `place` that give the order `order_read`, by the word `keying` of R2D_SKELETON_SLOT_ORDER_*. A
// folder whose keys would show another order takes a key too. `bits_read` has the slots of the folder of a press, and
// the folders in it follow it.
//
// The numbers of the folders with a new key go into `folders_out`, REDDO2D_SLOTS numbers, and their count into
// `folders_count_out`. The answer is 1 where the whole draw order takes a key
int r2d_skeleton_slot_order_needed(const R2dSkeletonSlotOrderCfg *args);
// The slots of the folder `folder` into `slots_out`, in the order `order_read` of `slots` slots, and their count as the
// answer. The folder 0 has the slots `bits_read`
unsigned int r2d_skeleton_slot_order_folder(const R2dSkeletonSlotOrderCfg *args);
// The slots `bits_read` of the order `order_out` of `slots` slots put into the order that `order_read` gives them. They
// keep the places that they have as a group. 1 where the order changed
int r2d_skeleton_slot_order_joined(const R2dSkeletonSlotOrderCfg *args);
// 1 where the folder of the slots `bits_read` has a key at the place `place`
int r2d_skeleton_slot_order_keyed(const R2dSkeletonSlotOrderCfg *args);
// The run of `count` slots from the `slot` `slot` on moved to the place `place` of the order `order_out` of `slots`
// slots, and the others keep their order. 1, or 0 where it is there, or the order does not have it whole
int r2d_skeleton_slot_order_moved(const R2dSkeletonSlotOrderCfg *args);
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
    const unsigned int *order_read;
    const unsigned long long *bits_read;
    unsigned int keying;
    unsigned int folder;
    unsigned int *slots_out;
    unsigned int *folders_out;
    unsigned int *folders_count_out;
};

typedef struct
{
    unsigned int (*keys)(const R2dSkeletonSlotOrderCfg *args);
    unsigned int (*last)(const R2dSkeletonSlotOrderCfg *args);
    void (*shown)(const R2dSkeletonSlotOrderCfg *args);
    int (*moved)(const R2dSkeletonSlotOrderCfg *args);
    int (*renumbered)(const R2dSkeletonSlotOrderCfg *args);
    int (*needed)(const R2dSkeletonSlotOrderCfg *args);
    unsigned int (*folder)(const R2dSkeletonSlotOrderCfg *args);
    int (*joined)(const R2dSkeletonSlotOrderCfg *args);
    int (*keyed)(const R2dSkeletonSlotOrderCfg *args);
} R2dSkeletonSlotOrderNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSlotOrderNs, keys, last, shown, moved, renumbered, needed, folder, joined, keyed);
EMBED_TABLE_STORAGE R2dSkeletonSlotOrderNs r2d_skeleton_slot_order EMBED_UNUSED = {
    .keys = r2d_skeleton_slot_order_keys,
    .last = r2d_skeleton_slot_order_last,
    .shown = r2d_skeleton_slot_order_shown,
    .moved = r2d_skeleton_slot_order_moved,
    .renumbered = r2d_skeleton_slot_order_renumbered,
    .needed = r2d_skeleton_slot_order_needed,
    .folder = r2d_skeleton_slot_order_folder,
    .joined = r2d_skeleton_slot_order_joined,
    .keyed = r2d_skeleton_slot_order_keyed,
};

#endif
