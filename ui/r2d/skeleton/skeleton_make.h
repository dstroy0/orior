// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_make.h: what the skeleton editor makes from its text and its records. That is the rows of the tree and of
// the foot, and what the view shows. Each call reads the records through `state`, and writes them through `owns` alone.
// The calls hold no state
#ifndef R2D_SKELETON_MAKE_H
#define R2D_SKELETON_MAKE_H
#include "skeleton_move.h"

// the records of the state machine
typedef struct
{
    const SkeletonState *state;
    const SkeletonOwn *owns;
} SkeletonMakeCfg;

// what the view shows into `shown_out`
void skeleton_make_shown(const SkeletonMakeCfg *args, R2dSkeletonEditorShown *shown_out);

// The rows of the tree made from `skeleton`. `call` is a SkeletonMakeCfg, here and in the two calls below
void skeleton_make_tree_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the rows of the Dopesheet and of the Graph made for the nodes `context`, which is a SkeletonRowNodes
void skeleton_make_sheet_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);
// the rows of the Graph alone
void skeleton_make_graph_used(const void *call, const Reddo2dSkeleton *skeleton, void *context);

// 1 where the active skin and the settings keep the key `key`. `context` is a SkeletonMakeCfg
int skeleton_make_active_kept(const void *context, const Reddo2dSkeleton *skeleton, const Reddo2dKey *key);
// 1 where the Dopesheet shows the key `key`, after its rows, Sync and its filters. `context` is a SkeletonMakeCfg
int skeleton_make_sheet_key_kept(const void *context, const Reddo2dSkeleton *skeleton, const Reddo2dKey *key);

// Store of the Graph pressed: the curves of the active animation go into the store, or leave it. 1 where it changed
int skeleton_make_graph_stored(const SkeletonMakeCfg *args);
// Swap of the Graph pressed: the store and the animation change places. 1 where the text changed
int skeleton_make_graph_swapped(const SkeletonMakeCfg *args);

#endif
