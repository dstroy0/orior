// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_camera.c: the zoom and the place of the viewport, and whether its rulers show. Another skeleton
// begins with its whole frame in the viewport, and the rulers stay as they are. The text keeps no trace of them.
//
// The camera keeps the place at the middle of the viewport. Thus a new size of the viewport shows more or less of the
// frame on each side alike. The view turns the pointer into a zoom and a place (ui/r2d/view/skeletonview_camera.c)
#include "skeleton_editor_internal.h"

#include "../../../includes/arith/arith.h"

// the frames past each side of the frame that the middle of the viewport can go
#define CAMERA_PAST 1.0f

static R2dSkeletonCamera s_camera;

R2dSkeletonCamera skeleton_editor_camera(void)
{
    return s_camera;
}

void skeleton_editor_camera_cleared(void)
{
    s_camera.zoom = 0.0f;
}

void skeleton_editor_camera_followed(const Reddo2dSkeleton *skeleton)
{
    // the place of the box of a skeleton is far inside the range of a float
    s_camera.left = (float)skeleton->x;
    s_camera.top = (float)skeleton->y;
}

void r2d_skeleton_camera_placed(const R2dSkeletonEditorCfg *args)
{
    const R2dSheetHead *const head = &g_skeleton_editor.head;
    // a frame is a few thousand pixels a side, far inside a float
    const float width = (float)head->width;
    const float height = (float)head->height;
    s_camera.zoom = arith_max_f32(args->zoom, 0.0f);
    s_camera.x = arith_clamp_f32(args->x, -CAMERA_PAST * width, (1.0f + CAMERA_PAST) * width);
    s_camera.y = arith_clamp_f32(args->y, -CAMERA_PAST * height, (1.0f + CAMERA_PAST) * height);
}

void r2d_skeleton_camera_ruled(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_camera.rulers = !s_camera.rulers;
}
