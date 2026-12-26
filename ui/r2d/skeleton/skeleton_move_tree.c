// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_move_tree.c: the changes of the panes of the tree
#include "skeleton_move.h"

unsigned int skeleton_move_skin_made_called(const SkeletonMoveCfg *args)
{
    R2dSkeletonChangeBlock made = {.slot = REDDO2D_NONE, .block_made = reddo2d_edit.skin_made};
    const unsigned int line = skeleton_call_skin_new_written(
        &(SkeletonCallCfg){.state = args->state, .key = args->args->key, .made_out = &made});
    skeleton_step_folder_record_taken(&(SkeletonStepCfg){.state = args->state,
                                                         .own_constraint_picks = args->own_constraint_picks,
                                                         .own_picked = args->own_picked,
                                                         .own_picks = args->own_picks,
                                                         .own_play = args->own_play,
                                                         .own_tree = args->own_tree,
                                                         .key = args->args->key,
                                                         .kind = REDDO2D_TREE_SKIN,
                                                         .line = line});
    return line;
}
