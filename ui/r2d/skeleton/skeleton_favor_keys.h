// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_favor_keys.h: the keys of the Favor slider of the Graph, and the values that the slider gives them. The
// calls hold no state (skeleton_favor_keys.c)
#ifndef R2D_SKELETON_FAVOR_KEYS_H
#define R2D_SKELETON_FAVOR_KEYS_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/platform/platform_pool.h"
#include "skeleton_curves.h"
#include "skeleton_graph_store.h"
#include "skeleton_take.h"

// The modes of the Favor slider of the Graph, as Spine names them. They are Favor, Blend, Shift, Linear, Average
// (curve), Average (frame), Average (all), Default, Setup and Store. Last, their count
#define R2D_SKELETON_FAVOR_FAVOR 0u
#define R2D_SKELETON_FAVOR_BLEND 1u
#define R2D_SKELETON_FAVOR_SHIFT 2u
#define R2D_SKELETON_FAVOR_LINEAR 3u
#define R2D_SKELETON_FAVOR_AVERAGE_CURVE 4u
#define R2D_SKELETON_FAVOR_AVERAGE_FRAME 5u
#define R2D_SKELETON_FAVOR_AVERAGE_ALL 6u
#define R2D_SKELETON_FAVOR_DEFAULT 7u
#define R2D_SKELETON_FAVOR_SETUP 8u
#define R2D_SKELETON_FAVOR_STORE 9u
#define R2D_SKELETON_FAVOR_MODES 10u
// A key of the slider: the line of its statement from 1, and its curve. Then its value in the take at the press. Last
// come its frame, its value at the middle of the slider, and its values at the left end and at the right end
typedef struct
{
    unsigned int line;
    unsigned int value;
    R2dSkeletonTakeValue held;
    float frame;
    float middle;
    float ends[2];
} R2dSkeletonFavorKey;

typedef struct R2dSkeletonFavorKeysCfg R2dSkeletonFavorKeysCfg;

// The selected keys of each curve on show put into `keys_out` at their values now, with their ends for the mode `mode`,
// one of R2D_SKELETON_FAVOR_*. `store` has the curves of the mode Store, EMBED_NULL for none. A deform has no value to
// set, and stays out. The answer is their count, at most R2D_SKELETON_GRAPH_KEYS
unsigned int r2d_skeleton_favor_keys_keyed(const R2dSkeletonFavorKeysCfg *args);
// 1 where the selected keys of the curves on show are the `count` keys at `favor_read`, each at its value of the place
// `place`. The text keeps a value to its places, and a value within half of the last place matches
int r2d_skeleton_favor_keys_matched(const R2dSkeletonFavorKeysCfg *args);
// The value of each of the `count` keys at `favor` kept from the take `take_read`. 1, or 0 where the take has no such
// key
int r2d_skeleton_favor_keys_taken(const R2dSkeletonFavorKeysCfg *args);
// The take `take` with each of the `count` keys at `favor_read` at its value of the place `place`, from -1 at the left
// end to 1 at the right end. 1, or 0 where a new value has no room
int r2d_skeleton_favor_keys_put(const R2dSkeletonFavorKeysCfg *args);

struct R2dSkeletonFavorKeysCfg
{
    const R2dSkeletonGraphRow *rows;
    unsigned int rows_count;
    const R2dSkeletonGraphKey *keys;
    const R2dSkeletonGraphCurves *store;
    unsigned int mode;
    R2dSkeletonFavorKey *keys_out;
    R2dSkeletonFavorKey *favor;
    const R2dSkeletonFavorKey *favor_read;
    unsigned int count;
    float place;
    const R2dSkeletonTake *take_read;
    R2dSkeletonTake *take;
    const CellOwner *owner;
};

typedef struct
{
    unsigned int (*keyed)(const R2dSkeletonFavorKeysCfg *args);
    int (*matched)(const R2dSkeletonFavorKeysCfg *args);
    int (*taken)(const R2dSkeletonFavorKeysCfg *args);
    int (*put)(const R2dSkeletonFavorKeysCfg *args);
} R2dSkeletonFavorKeysNs;
EMBED_TABLE_LAYOUT(R2dSkeletonFavorKeysNs, keyed, matched, taken, put);
EMBED_TABLE_STORAGE R2dSkeletonFavorKeysNs r2d_skeleton_favor_keys EMBED_UNUSED = {
    .keyed = r2d_skeleton_favor_keys_keyed,
    .matched = r2d_skeleton_favor_keys_matched,
    .taken = r2d_skeleton_favor_keys_taken,
    .put = r2d_skeleton_favor_keys_put,
};

#endif
