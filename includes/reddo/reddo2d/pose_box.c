// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_box.c: the box of the setup pose in the world, as the head of a file of Spine gives it. The four corners of a
// region go through the matrix of its bone. The vertices of a mesh come from pose_mesh.c. A `boundingbox`, a clip, a
// path and a point draw nothing, and thus they give the box no side
#include "../../base/arith/arith.h"
#include "pose.h"

// the corners of a region
#define BOX_CORNERS 4u

// The corners of the region `region` on the bone `bone` in the world into `places`, x and y of each. The answer is the
// count of the corners, 0 for a region with no size
static unsigned int box_region(const Reddo2dAttachment *region, const Reddo2dPoseBone *bone, float *places)
{
    static const double s_corners[2u * BOX_CORNERS] = {-0.5, -0.5, 0.5, -0.5, 0.5, 0.5, -0.5, 0.5};
    const double *const value = region->value;
    if ((value[REDDO2D_ATTACHMENT_WIDTH] <= 0.0) || (value[REDDO2D_ATTACHMENT_HEIGHT] <= 0.0))
    {
        return 0u;
    }
    const double turn = value[REDDO2D_ATTACHMENT_ROTATION] * (ARITH_PI / 180.0);
    const double cosine = arith_cos(turn);
    const double sine = arith_sin(turn);
    const double width = value[REDDO2D_ATTACHMENT_WIDTH] * value[REDDO2D_ATTACHMENT_SCALE_X];
    const double height = value[REDDO2D_ATTACHMENT_HEIGHT] * value[REDDO2D_ATTACHMENT_SCALE_Y];
    for (unsigned int corner = 0u; corner < BOX_CORNERS; corner += 1u)
    {
        const double across = s_corners[2u * corner] * width;
        const double down = s_corners[(2u * corner) + 1u] * height;
        // the places of a region are far inside the range of a float
        const float x = (float)(value[REDDO2D_ATTACHMENT_X] + (cosine * across) - (sine * down));
        const float y = (float)(value[REDDO2D_ATTACHMENT_Y] + (sine * across) + (cosine * down));
        places[2u * corner] = bone->world_x + (bone->a * x) + (bone->b * y);
        places[(2u * corner) + 1u] = bone->world_y + (bone->c * x) + (bone->d * y);
    }
    return BOX_CORNERS;
}

int reddo2d_pose_boxed(const Reddo2dPoseCfg *args)
{
    const Reddo2dPose *const pose = args->pose_read;
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    float *const box = args->box_out;
    unsigned int placed = 0u;
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        const unsigned int at = pose->slots[slot].attachment;
        const Reddo2dAttachment *const shown = (at == REDDO2D_NONE) ? EMBED_NULL : &skeleton->attachments[at];
        const embed_bool region = (shown != EMBED_NULL) && (shown->type == REDDO2D_ATTACHMENT_REGION);
        const embed_bool mesh = (shown != EMBED_NULL) && ((shown->type == REDDO2D_ATTACHMENT_MESH) ||
                                                          (shown->type == REDDO2D_ATTACHMENT_LINKEDMESH));
        float corners[2u * BOX_CORNERS];
        const float *const places = region ? corners : args->positions_out;
        unsigned int count = 0u;
        if (region)
        {
            count = box_region(shown, &pose->bones[skeleton->slots[slot].bone], corners);
        }
        else if (mesh)
        {
            count = EMBED_CALL(reddo2d_pose.vertices, Reddo2dPoseCfg, .pose_read = pose, .slot = slot,
                               .positions_out = args->positions_out, .room = args->room);
        }
        for (unsigned int each = 0u; each < count; each += 1u)
        {
            const float x = places[2u * each];
            const float y = places[(2u * each) + 1u];
            const embed_bool first = placed == 0u;
            box[0] = first ? x : arith_min_f32(box[0], x);
            box[1] = first ? y : arith_min_f32(box[1], y);
            box[2] = first ? x : arith_max_f32(box[2], x);
            box[3] = first ? y : arith_max_f32(box[3], y);
            placed += 1u;
        }
    }
    return (placed != 0u) && (box[2] > box[0]) && (box[3] > box[1]);
}
