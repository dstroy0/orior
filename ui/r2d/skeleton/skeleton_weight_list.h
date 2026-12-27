// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_weight_list.h: the bones list of the Weights view, with its locks and its names. The calls hold no state
// (skeleton_weight_list.c)
#ifndef R2D_SKELETON_WEIGHT_LIST_H
#define R2D_SKELETON_WEIGHT_LIST_H
#include "../../../includes/reddo/reddo2d/edit_weights.h"

typedef struct R2dSkeletonWeightListCfg R2dSkeletonWeightListCfg;

// the locks at most
#define R2D_SKELETON_WEIGHTS_LOCKS 64u

// A bone of the bones list. First come its name, the line of its statement from 1, and its place in the bones of the
// attachment. Then come 1 where the selection
// of the list has it, and 1 where it has a lock. Then comes whether a vertex has a weight on it. Last come whether a
// selected vertex gives a weight, that weight from 0 to 1, and 1 where the selected vertices differ
typedef struct
{
    const char *name;
    unsigned int line;
    unsigned int bone;
    unsigned int picked;
    unsigned int locked;
    unsigned int has;
    unsigned int weighs;
    float weight;
    unsigned int mixed;
} R2dSkeletonWeightsRow;

// a lock: the `slot`, the attachment and the bone
typedef struct
{
    char slot[REDDO2D_CHAIN_BYTES];
    char item[REDDO2D_CHAIN_BYTES];
    char bone[REDDO2D_CHAIN_BYTES];
} R2dSkeletonWeightsLock;

// a bit for each of the `count` bones at `names` that has a lock on the attachment `item` of the `slot` `slot`
unsigned long long r2d_skeleton_weight_list_locked(const R2dSkeletonWeightListCfg *args);
// The lock of the bone `bone` on that attachment put, or taken out where it is there. The answer is the count of the
// locks. With R2D_SKELETON_WEIGHTS_LOCKS locks, no lock goes in
unsigned int r2d_skeleton_weight_list_turned(const R2dSkeletonWeightListCfg *args);
// A bit for each of the `count` bones at `names` that has the name of a selected bone. The selected bones are those of
// the bits `picks` in the `others` bones at `other_names`
unsigned long long r2d_skeleton_weight_list_named(const R2dSkeletonWeightListCfg *args);
// The names of the bones of the bits `picks` into `other_names`, with their count as the answer. Where `picks` has no
// bit and `every` is 1, each bone goes there
unsigned int r2d_skeleton_weight_list_copied(const R2dSkeletonWeightListCfg *args);
// The row of the bone `bone` of the list, from the weights of `weights_read`. The vertices `vertex_picks` give its
// weight, EMBED_NULL for each vertex
R2dSkeletonWeightsRow r2d_skeleton_weight_list_row(const R2dSkeletonWeightListCfg *args);
// The `count` places in the list at `places_read` into `places_out`, with 0 for a bone that has no bit in `common`
void r2d_skeleton_weight_list_shared(const R2dSkeletonWeightListCfg *args);

struct R2dSkeletonWeightListCfg
{
    char (*names)[REDDO2D_CHAIN_BYTES];
    const unsigned int *lines_read;
    unsigned int count;
    char (*other_names)[REDDO2D_CHAIN_BYTES];
    unsigned int others;
    const char *slot;
    const char *item;
    R2dSkeletonWeightsLock *locks;
    unsigned int lock_count;
    unsigned int bone;
    unsigned long long picks;
    unsigned long long locked;
    unsigned long long common;
    int every;
    const Reddo2dEditWeights *weights_read;
    const unsigned long long *vertex_picks;
    const unsigned char *places_read;
    unsigned char *places_out;
};

typedef struct
{
    unsigned long long (*locked)(const R2dSkeletonWeightListCfg *args);
    unsigned int (*turned)(const R2dSkeletonWeightListCfg *args);
    unsigned long long (*named)(const R2dSkeletonWeightListCfg *args);
    unsigned int (*copied)(const R2dSkeletonWeightListCfg *args);
    R2dSkeletonWeightsRow (*row)(const R2dSkeletonWeightListCfg *args);
    void (*shared)(const R2dSkeletonWeightListCfg *args);
} R2dSkeletonWeightListNs;
EMBED_TABLE_LAYOUT(R2dSkeletonWeightListNs, locked, turned, named, copied, row, shared);
EMBED_TABLE_STORAGE R2dSkeletonWeightListNs r2d_skeleton_weight_list EMBED_UNUSED = {
    .locked = r2d_skeleton_weight_list_locked,
    .turned = r2d_skeleton_weight_list_turned,
    .named = r2d_skeleton_weight_list_named,
    .copied = r2d_skeleton_weight_list_copied,
    .row = r2d_skeleton_weight_list_row,
    .shared = r2d_skeleton_weight_list_shared,
};

#endif
