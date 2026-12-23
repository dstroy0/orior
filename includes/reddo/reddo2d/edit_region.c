// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_region.c: the drag of a region attachment by the tools Rotate, Translate and Scale of Spine. A region has a
// place, a rotation and a scale on the bone of its `slot`, as a bone has on its parent. Its drag is thus the drag of a
// bone (edit.c), with the same moves, the same numbers and the same write. A region has no shear
#include "edit_internal.h"

void reddo2d_edit_region_placed(const Reddo2dEditCfg *args)
{
    const Reddo2dPoseBone *const bone = &args->pose_read->bones[args->bone];
    const Reddo2dPoseValues local = *args->values_read;
    const float cosine = pose_cos(local.rotation);
    const float sine = pose_sin(local.rotation);
    // the matrix of the transform on its bone, then through the bone into the world
    const float a = cosine * local.scale_x;
    const float b = -sine * local.scale_y;
    const float c = sine * local.scale_x;
    const float d = cosine * local.scale_y;
    *args->drag = (Reddo2dEditDrag){
        .tool = args->tool,
        .axes = args->axes,
        .parent = {bone->a, bone->b, bone->c, bone->d, bone->world_x, bone->world_y},
        .world = {(bone->a * a) + (bone->b * c), (bone->a * b) + (bone->b * d), (bone->c * a) + (bone->d * c),
                  (bone->c * b) + (bone->d * d), bone->world_x + (bone->a * local.x) + (bone->b * local.y),
                  bone->world_y + (bone->c * local.x) + (bone->d * local.y)},
        .local = local,
        .from_x = args->x,
        .from_y = args->y,
        .last_x = args->x,
        .last_y = args->y,
    };
}

int reddo2d_edit_region_begun(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->pose_read->skeleton;
    if ((args->attachment >= skeleton->count.attachments) ||
        (skeleton->attachments[args->attachment].type != REDDO2D_ATTACHMENT_REGION))
    {
        return 0;
    }
    const Reddo2dAttachment *const attachment = &skeleton->attachments[args->attachment];
    const double *const value = attachment->value;
    // the keys of an attachment are far inside the range of a float
    const Reddo2dPoseValues local = {.x = (float)value[REDDO2D_ATTACHMENT_X],
                                     .y = (float)value[REDDO2D_ATTACHMENT_Y],
                                     .rotation = (float)value[REDDO2D_ATTACHMENT_ROTATION],
                                     .scale_x = (float)value[REDDO2D_ATTACHMENT_SCALE_X],
                                     .scale_y = (float)value[REDDO2D_ATTACHMENT_SCALE_Y],
                                     .inherit = REDDO2D_INHERIT_NORMAL};
    Reddo2dEditCfg placed = *args;
    placed.bone = skeleton->slots[attachment->slot].bone;
    placed.values_read = &local;
    reddo2d_edit_region_placed(&placed);
    return 1;
}
