// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_key_color.c: the color of each type of key, as in Spine. Rotate is green, Translate blue, Scale red and
// Shear yellow. Keys of several types at one frame are white
#include "../skeleton/skeleton_key_type.h"
#include "skeletonview_internal.h"

Color skeletonview_key_color(const Palette *palette, unsigned int type)
{
    const Color colors[R2D_SKELETON_KEY_TYPES] = {
        [R2D_SKELETON_KEY_ROTATE] = palette->mark[1],
        [R2D_SKELETON_KEY_TRANSLATE] = palette->mark[3],
        [R2D_SKELETON_KEY_SCALE] = palette->error,
        [R2D_SKELETON_KEY_SHEAR] = palette->warning,
        [R2D_SKELETON_KEY_INHERIT] = palette->note,
        [R2D_SKELETON_KEY_ATTACH] = palette->text_2,
        [R2D_SKELETON_KEY_SEQUENCE] = palette->mark[7],
        [R2D_SKELETON_KEY_DEFORM] = palette->mark[5],
        [R2D_SKELETON_KEY_RGBA] = palette->terminal[13],
        [R2D_SKELETON_KEY_RGB] = palette->fuse_fire,
        [R2D_SKELETON_KEY_ALPHA] = palette->work_line,
        [R2D_SKELETON_KEY_EVENT] = palette->mark[4],
        [R2D_SKELETON_KEY_DRAWORDER] = palette->terminal[12],
        [R2D_SKELETON_KEY_IK] = palette->terminal[9],
        [R2D_SKELETON_KEY_TRANSFORM] = palette->terminal[10],
        [R2D_SKELETON_KEY_PATH] = palette->terminal[11],
        [R2D_SKELETON_KEY_PHYSICS] = palette->terminal[14],
        [R2D_SKELETON_KEY_SLIDER] = palette->mark[6],
        [R2D_SKELETON_KEY_MIXED] = palette->text,
    };
    return colors[(type < R2D_SKELETON_KEY_TYPES) ? type : R2D_SKELETON_KEY_MIXED];
}
