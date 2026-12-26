// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_move_slot.c: the changes of the slots, the constraints and the events
#include "skeleton_move.h"

// the words of the blends in the order of their codes
static const char *const s_slot_blends[R2D_SKELETON_SLOT_BLENDS] = {"normal", "additive", "multiply", "screen"};

int skeleton_move_slot_blended_called(const SkeletonMoveCfg *args)
{
    if (args->args->at >= R2D_SKELETON_SLOT_BLENDS)
    {
        return 0;
    }
    return skeleton_step_slots_written(
        &(SkeletonStepCfg){.state = args->state,
                           .own_ghosts = args->own_ghosts,
                           .own_physics = args->own_physics,
                           .own_picks = args->own_picks,
                           .own_shape = args->own_shape,
                           .own_tree = args->own_tree,
                           .own_wires = args->own_wires,
                           .key_word = "blend",
                           .word = (args->args->at != REDDO2D_BLEND_NORMAL) ? s_slot_blends[args->args->at] : NULL,
                           .tinted = 0,
                           .drag = VIEW_DRAG_NONE});
}
