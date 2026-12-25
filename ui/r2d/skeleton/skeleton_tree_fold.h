// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_tree_fold.h: the arrows of the tree. A row with rows under it opens and closes, as a parent in the Hierarchy
// of Unity does. The calls hold no state (skeleton_tree_fold.c).
//
// A row keeps its state over a read of the text by its identity. That is a digest of its kind, its name and the
// identity of its parent. The identities of the closed rows go into one temporary cell at their count. A sort of the
// cell goes once, and a binary search then finds each new row in it
#ifndef R2D_SKELETON_TREE_FOLD_H
#define R2D_SKELETON_TREE_FOLD_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/platform/platform_pool.h"
#include "skeleton_tree_row.h"

typedef struct R2dSkeletonTreeFoldCfg R2dSkeletonTreeFoldCfg;

// The states of a row that the identities keep, and their count. They are a closed arrow, a dot in the state off, and a
// place in the selection
#define R2D_SKELETON_FOLD_CLOSED 0u
#define R2D_SKELETON_FOLD_HIDDEN 1u
#define R2D_SKELETON_FOLD_TAKEN 2u
#define R2D_SKELETON_FOLD_STATES 3u

// for each state, the sorted identities of the rows that have it, in a temporary cell, NULL for none
typedef struct
{
    unsigned long long *ids[R2D_SKELETON_FOLD_STATES];
    unsigned int count[R2D_SKELETON_FOLD_STATES];
} R2dSkeletonFolds;

// the states of the `count` rows at `rows_read`, in cells of `owner`
R2dSkeletonFolds r2d_skeleton_tree_fold_taken(const R2dSkeletonTreeFoldCfg *args);
// the cells of `folds` given back to `owner`
void r2d_skeleton_tree_fold_ended(const R2dSkeletonTreeFoldCfg *args);
// The `count` new rows at `rows_out` with their identities, their arrows and the states of `folds`. With `stays` at 1,
// each row keeps the states that it has at its place. The bones and the slots of the hierarchy, the slots of Draw Order
// and the events get a dot
void r2d_skeleton_tree_fold_put(const R2dSkeletonTreeFoldCfg *args);
// The rows at `rows_out` that the filters `bits` take out, a bit for each R2D_SKELETON_TREE_FILTER_*. With `matching`
// at 1, a row that does not match the search goes too. Each row gets its indent, and whether a row under it can show.
// `places_read` has the place of each row in its table
void r2d_skeleton_tree_fold_filtered(const R2dSkeletonTreeFoldCfg *args);
// The rows on show into `seen_out`, with their count as the answer. Where `bits` takes the bones out, each `slot`
// stands with the rows under it in the draw order, the one in front first. The groups follow
unsigned int r2d_skeleton_tree_fold_listed(const R2dSkeletonTreeFoldCfg *args);

struct R2dSkeletonTreeFoldCfg
{
    const R2dSkeletonTreeRow *rows_read;
    R2dSkeletonTreeRow *rows_out;
    unsigned int count;
    const unsigned int *places_read;
    const R2dSkeletonFolds *folds;
    int stays;
    unsigned int bits;
    int matching;
    unsigned int *seen_out;
    const CellOwner *owner;
};

typedef struct
{
    R2dSkeletonFolds (*taken)(const R2dSkeletonTreeFoldCfg *args);
    void (*ended)(const R2dSkeletonTreeFoldCfg *args);
    void (*put)(const R2dSkeletonTreeFoldCfg *args);
    void (*filtered)(const R2dSkeletonTreeFoldCfg *args);
    unsigned int (*listed)(const R2dSkeletonTreeFoldCfg *args);
} R2dSkeletonTreeFoldNs;
EMBED_TABLE_LAYOUT(R2dSkeletonTreeFoldNs, taken, ended, put, filtered, listed);
EMBED_TABLE_STORAGE R2dSkeletonTreeFoldNs r2d_skeleton_tree_fold EMBED_UNUSED = {
    .taken = r2d_skeleton_tree_fold_taken,
    .ended = r2d_skeleton_tree_fold_ended,
    .put = r2d_skeleton_tree_fold_put,
    .filtered = r2d_skeleton_tree_fold_filtered,
    .listed = r2d_skeleton_tree_fold_listed,
};

#endif
