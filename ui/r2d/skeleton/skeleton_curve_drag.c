// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_curve_drag.c: the values and the handles of the keys in a drag of the plot of the Graph
#include "skeleton_curve_drag.h"

#include "../../../includes/base/arith/arith.h"
#include "skeleton_plot.h"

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

void r2d_skeleton_curve_drag_begun(const R2dSkeletonCurveDragCfg *args)
{
    const R2dSkeletonTake *const take = args->take_read;
    R2dSkeletonCurveDrag *const drag = args->drag_out;
    drag->length = take->length;
    drag->pressed[0] = args->x;
    drag->pressed[1] = args->y;
    drag->shift = 0.0;
    drag->rise = 0.0f;
    drag->written = 0;
    drag->placed = args->cursor != NULL;
    const Position cursor = drag->placed ? *args->cursor : (Position){0ULL, 0ULL};
    const unsigned long long end = (unsigned long long)take->body.line - 1ULL + take->lines;
    // a line of a text that reads as a skeleton is far inside an unsigned int
    drag->cursor_entry = EMBED_CALL(r2d_skeleton_take.found, R2dSkeletonTakeCfg, .take_read = take,
                                    .line = (unsigned int)(cursor.line + 1ULL));
    drag->after = cursor.line >= end;
    drag->cursor_line = drag->after ? (cursor.line - end) : cursor.line;
    drag->cursor_column = cursor.col;
}

void r2d_skeleton_curve_drag_anchored(const R2dSkeletonCurveDragCfg *args)
{
    R2dSkeletonCurveDrag *const drag = args->drag_out;
    const unsigned int row = (args->at < args->key_count)
                                 ? EMBED_CALL(r2d_skeleton_plot.row, R2dSkeletonPlotCfg, .rows = args->rows,
                                              .rows_count = args->rows_count, .keys = args->keys, .at = args->at)
                                 : REDDO2D_NONE;
    const int held = row != REDDO2D_NONE;
    const unsigned int entry = held ? EMBED_CALL(r2d_skeleton_take.found, R2dSkeletonTakeCfg,
                                                 .take_read = args->take_read, .line = args->keys[args->at].line)
                                    : REDDO2D_NONE;
    drag->anchor = REDDO2D_NONE;
    drag->anchor_row = row;
    drag->anchor_value = held ? args->keys[args->at].value : 0.0f;
    for (unsigned int at = 0u; at < drag->count; at += 1u)
    {
        R2dSkeletonTakeValue *const curve = &drag->curves[at];
        const int pressed =
            (entry != REDDO2D_NONE) && (curve->entry == entry) && (curve->value == args->rows[row].value);
        drag->anchor = pressed ? at : drag->anchor;
        // the drag moves the twins of the selected keys, and each key stays as it is
        curve->entry = (args->twins_read != NULL) ? args->twins_read[curve->entry] : curve->entry;
    }
}

void r2d_skeleton_curve_drag_gripped(const R2dSkeletonCurveDragCfg *args)
{
    const R2dSkeletonTake *const take = args->take_read;
    R2dSkeletonCurveDrag *const drag = args->drag_out;
    const R2dSkeletonGraphRow *const curve = &args->rows[args->row];
    const R2dSkeletonGraphKey *const key = &args->keys[args->at];
    (void)EMBED_CALL(r2d_skeleton_take.value_kept, R2dSkeletonTakeCfg, .take_read = take, .line = key->line,
                     .value = curve->value, .value_out = &drag->curves[0]);
    drag->count = 1u;
    drag->kept = take->entries[args->entry];
    // the other handle of the key is in the key before for the handle 0, and in the next key for the handle 1
    const unsigned int place = args->at - curve->first_key;
    const int beside = (args->side == 0u) ? (place > 0u) : (place + 1u < curve->keys);
    const unsigned int other = (args->side == 0u) ? (args->at - 1u) : (args->at + 1u);
    drag->partner = beside ? EMBED_CALL(r2d_skeleton_take.found, R2dSkeletonTakeCfg, .take_read = take,
                                        .line = args->keys[other].line)
                           : REDDO2D_NONE;
    drag->partner_kept = (drag->partner != REDDO2D_NONE) ? take->entries[drag->partner] : drag->kept;
    // Alt at the press separates the two handles of the key of the handle, as in Spine
    const Reddo2dDopesheetEntry *const pivot =
        (args->side == 0u) ? &drag->kept : ((drag->partner != REDDO2D_NONE) ? &drag->partner_kept : NULL);
    drag->separated = (args->separates != 0) || ((pivot != NULL) && (pivot->separate != 0u));
    drag->separating = args->separates != 0;
    // the handle out of a key leaves the key, and the handle into the next key leaves that key
    const R2dSkeletonGraphKey *const owner =
        (beside || (args->side == 0u)) ? &args->keys[args->at + args->side] : &args->keys[args->at];
    drag->key[0] = owner->frame;
    drag->key[1] = owner->value;
    drag->origin[0] = key->handles[2u * args->side];
    drag->origin[1] = key->handles[(2u * args->side) + 1u];
    drag->handle = args->side;
}

unsigned long long r2d_skeleton_curve_drag_line(const R2dSkeletonCurveDragCfg *args)
{
    const R2dSkeletonTake *const take = args->take_read;
    const R2dSkeletonCurveDrag *const drag = args->drag;
    const unsigned long long first = (unsigned long long)take->body.line - 1ULL;
    const int on_key = (drag->cursor_entry != REDDO2D_NONE) && (take->entries[drag->cursor_entry].line != REDDO2D_NONE);
    return on_key        ? (first + take->entries[drag->cursor_entry].line)
           : drag->after ? (first + take->lines + drag->cursor_line)
                         : drag->cursor_line;
}
