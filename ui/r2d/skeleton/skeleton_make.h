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

// the drag of a row of the foot to the row `row_place` of `args`. 1 where a drag holds
int skeleton_make_rows_dragged(const SkeletonMakeCfg *own, const R2dSkeletonEditorCfg *args);

// the most bones that Split can make of the selected bone, found again
void skeleton_make_split_most(const SkeletonMakeCfg *own);
// Split of the selected bone put into the text of the view `key` of `args`. The answer is the line of the first new
// bone, 0 for none
unsigned int skeleton_make_split_put(const SkeletonMakeCfg *own, const R2dSkeletonEditorCfg *args);
// the end of a drag of Edit Mesh, which writes the edge that the drag made
void skeleton_make_mesh_released(const SkeletonMakeCfg *own);

// The picked attachment moved under the row `at` of `args`, a bone or a `slot`. The answer is its new line, 0 for none
unsigned int skeleton_make_parent_attachment_put(const SkeletonMakeCfg *own, const R2dSkeletonEditorCfg *args);
// the selection moved under the row `at` of `args`, for each kind that Set Parent takes. The answer is the same
unsigned int skeleton_make_parent_put(const SkeletonMakeCfg *own, const R2dSkeletonEditorCfg *args);

#endif
