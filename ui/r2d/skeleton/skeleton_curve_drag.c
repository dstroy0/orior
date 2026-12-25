// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_curve_drag.c: the values and the handles of the keys in a drag of the plot of the Graph
#include "skeleton_curve_drag.h"

#include "../../../includes/base/arith/arith.h"

unsigned int r2d_skeleton_curve_drag_kept(const R2dSkeletonCurveDragCfg *args)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < args->rows_count; at += 1u)
    {
        const R2dSkeletonGraphRow *const row = &args->rows[at];
        const R2dSkeletonGraphKey *const keys = args->keys + row->first_key;
        const int moves = (row->kind == REDDO2D_DOPESHEET_TIMELINE) && (row->shown != 0u) &&
                          (row->timeline != REDDO2D_TIMELINE_DEFORM);
        for (unsigned int key = 0u; moves && (key < row->keys) && (count < R2D_SKELETON_GRAPH_KEYS); key += 1u)
        {
            const int kept =
                (keys[key].selected != 0u) &&
                EMBED_CALL(r2d_skeleton_take.value_kept, R2dSkeletonTakeCfg, .take_read = args->take_read,
                           .line = keys[key].line, .value = row->value, .value_out = &args->curves_out[count]);
            // a key that the take has adds its curve, and another key adds nothing
            count += (unsigned int)kept;
        }
    }
    return count;
}

int r2d_skeleton_curve_drag_risen(const R2dSkeletonCurveDragCfg *args)
{
    const R2dSkeletonCurveDrag *const drag = args->drag;
    args->take->length = drag->length;
    for (unsigned int at = 0u; at < drag->count; at += 1u)
    {
        EMBED_CALL(r2d_skeleton_take.value_back, R2dSkeletonTakeCfg, .take = args->take,
                   .value_read = &drag->curves[at]);
    }
    int put = 1;
    for (unsigned int at = 0u; put && (args->rise != 0.0f) && (at < drag->count); at += 1u)
    {
        const R2dSkeletonTakeValue *const curve = &drag->curves[at];
        put = EMBED_CALL(r2d_skeleton_take.value_put, R2dSkeletonTakeCfg, .take = args->take, .value_read = curve,
                         .number = (double)(curve->values[curve->value] + args->rise));
    }
    return put;
}

int r2d_skeleton_curve_drag_handled(const R2dSkeletonCurveDragCfg *args)
{
    const R2dSkeletonCurveDrag *const drag = args->drag;
    R2dSkeletonTake *const take = args->take;
    const unsigned int entry = drag->curves[0].entry;
    take->entries[entry] = drag->kept;
    Reddo2dDopesheetEntry *const partner = (drag->partner != REDDO2D_NONE) ? &take->entries[drag->partner] : NULL;
    if (partner != NULL)
    {
        *partner = drag->partner_kept;
    }
    Reddo2dDopesheetEntry *const pivot = (drag->handle == 0u) ? &take->entries[entry] : partner;
    if (pivot != NULL)
    {
        pivot->separate = drag->separated ? 1u : 0u;
    }
    return EMBED_CALL(reddo2d_dopesheet.handled, Reddo2dDopesheetCfg, .entries = take->entries,
                      .entries_count = take->count, .entry = entry, .value = drag->curves[0].value,
                      .handle = drag->handle, .seconds = ((double)drag->origin[0] / take->fps) + args->shift,
                      .number = (double)(drag->origin[1] + args->rise), .partner = partner, .factor = args->factor);
}

double r2d_skeleton_curve_drag_length(const R2dSkeletonCurveDragCfg *args)
{
    const float *const key = args->drag->key;
    const float *const origin = args->drag->origin;
    const float *const pressed = args->drag->pressed;
    float *const pointer = args->pointer;
    // the handle at the pointer, from its place at the press
    const float target[2] = {origin[0] + (pointer[0] - pressed[0]), origin[1] + (pointer[1] - pressed[1])};
    const float across = (args->plot[2] > 0.0f) ? args->plot[2] : 1.0f;
    const float up = (args->plot[3] > 0.0f) ? args->plot[3] : 1.0f;
    const float line[2] = {(origin[0] - key[0]) / across, (origin[1] - key[1]) / up};
    const float reach[2] = {(target[0] - key[0]) / across, (target[1] - key[1]) / up};
    const float length = (line[0] * line[0]) + (line[1] * line[1]);
    if (!(length > 0.0f))
    {
        return 1.0;
    }
    // the share of the length at the press, and a handle that does not pass through its key
    const float share = arith_max_f32(((reach[0] * line[0]) + (reach[1] * line[1])) / length, 0.0f);
    pointer[0] = pressed[0] + (key[0] + ((origin[0] - key[0]) * share) - origin[0]);
    pointer[1] = pressed[1] + (key[1] + ((origin[1] - key[1]) * share) - origin[1]);
    return (double)share;
}
