// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_transform.c: the paste of a copied transform and of copied vertices, as in Spine. A copy keeps the values of a
// bone or of an attachment, and its matrix in the world. A paste in the axes Local gives the values. A paste in World
// gives the values that put the matrix at the same place in the world, under the parent that the thing has
#include "edit_internal.h"

// the values that a paste sets. The length and the inherit of a bone are its own
#define TRANSFORM_KEYS                                                                                                 \
    (REDDO2D_EDIT_BIT(REDDO2D_BONE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_Y) | REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION) |   \
     REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_Y) |                                 \
     REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_Y))
// the least determinant of a parent that gives a place in the world back
#define TRANSFORM_SMALL 0.0001f

static PoseMatrix transform_matrix(const Reddo2dEditMatrix *matrix)
{
    return (PoseMatrix){.a = matrix->a, .b = matrix->b, .c = matrix->c, .d = matrix->d, .x = matrix->x, .y = matrix->y};
}

unsigned int reddo2d_edit_transform_pasted(const Reddo2dEditCfg *args)
{
    const Reddo2dEditDrag *const drag = args->drag_read;
    const Reddo2dEditTransform *const copy = args->copy_read;
    Reddo2dPoseValues *const values = args->values_out;
    const Reddo2dEditMatrix *const parent = &drag->parent;
    *values = copy->local;
    values->length = drag->local.length;
    values->inherit = drag->local.inherit;
    if (args->axes == REDDO2D_AXES_WORLD)
    {
        if (arith_abs_f32((parent->a * parent->d) - (parent->b * parent->c)) <= TRANSFORM_SMALL)
        {
            *values = drag->local;
            return 0u;
        }
        pose_values_found(transform_matrix(parent), transform_matrix(&copy->world), drag->root != 0u, values);
    }
    return edit_values_rounded(values, &drag->local, TRANSFORM_KEYS);
}

void reddo2d_edit_transform_vertices(const Reddo2dEditCfg *args)
{
    edit_vertices_placed(args, args->places_read);
}
