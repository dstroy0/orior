// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_move_folder.c: the changes of the folders, the files and the parents, and Find and replace
#include "skeleton_move.h"

void skeleton_move_replace_opened_called(const SkeletonMoveCfg *args)
{
    args->owns->replace->open = args->args->on != 0;
    args->owns->field->field_open =
        args->owns->field->field_open && !skeleton_read_replace_fielded(&(SkeletonReadCfg){.state = args->state});
    if (args->owns->replace->open)
    {
        skeleton_call_replace_missing_found(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
        skeleton_step_replace_found(&(SkeletonStepCfg){.state = args->state, .owns = args->owns, .fresh = 1});
        skeleton_step_field_opened_called(&(SkeletonStepCfg){
            .state = args->state, .owns = args->owns, .args = &(R2dSkeletonEditorCfg){.at = R2D_SKELETON_FIELD_FIND}});
    }
}
