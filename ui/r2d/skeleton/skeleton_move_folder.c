// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_move_folder.c: the changes of the folders, the files and the parents, and Find and replace
#include "skeleton_move.h"

void skeleton_move_replace_opened_called(const SkeletonMoveCfg *args)
{
    args->own_replace->open = args->args->on != 0;
    args->own_field->field_open =
        args->own_field->field_open && !skeleton_read_replace_fielded(&(SkeletonReadCfg){.state = args->state});
    if (args->own_replace->open)
    {
        skeleton_call_replace_missing_found(&(SkeletonCallCfg){.state = args->state, .own_replace = args->own_replace});
        skeleton_step_replace_found(&(SkeletonStepCfg){.state = args->state,
                                                       .own_picks = args->own_picks,
                                                       .own_replace = args->own_replace,
                                                       .own_tree = args->own_tree,
                                                       .fresh = 1});
        skeleton_step_field_opened_called(
            &(SkeletonStepCfg){.state = args->state,
                               .own_bone_length = args->own_bone_length,
                               .own_constraint = args->own_constraint,
                               .own_event = args->own_event,
                               .own_field = args->own_field,
                               .own_physics = args->own_physics,
                               .own_picks = args->own_picks,
                               .own_sequence = args->own_sequence,
                               .own_slider_text = args->own_slider_text,
                               .own_slot = args->own_slot,
                               .own_split_text = args->own_split_text,
                               .own_tint = args->own_tint,
                               .own_tree = args->own_tree,
                               .args = &(R2dSkeletonEditorCfg){.at = R2D_SKELETON_FIELD_FIND}});
    }
}
