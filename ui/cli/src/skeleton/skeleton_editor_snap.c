// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_snap.c: the snaps of a drag of keys in the plot of the Graph, as Spine does them. With key
// snapping, the key of the press takes the value of a key near it, and a key of the same curve comes first. With
// Snapping, a rise within reach of 0 keeps the values of the press.
//
// A drag of a handle with Shift keeps the handle on its line through its key, and changes its length alone
#include "skeleton_editor_internal.h"

#include "../../../../includes/arith/arith.h"

// The value of a key of a curve on show outside the selection nearest to `target`, within `reach`, into `found`. A
// key of the row `row` comes first, as Spine prefers a key of the same curve. 1, or 0 where no key is within reach
static int snap_key_near(unsigned int row, float target, float reach, float *found)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    // the distances of the nearest key of the same curve and of any curve, past `reach` where none is near
    float same = reach + 1.0f;
    float any = reach + 1.0f;
    float same_value = 0.0f;
    float any_value = 0.0f;
    for (unsigned int at = 0u; at < editor->graph_rows; at += 1u)
    {
        const CliSkeletonGraphRow *const curve = &editor->graph[at];
        const int shown = (curve->kind == REDDO2D_DOPESHEET_TIMELINE) && (curve->shown != 0u);
        for (unsigned int key = 0u; shown && (key < curve->keys); key += 1u)
        {
            const CliSkeletonGraphKey *const held = &editor->graph_keys[curve->first_key + key];
            const float apart = (held->value > target) ? (held->value - target) : (target - held->value);
            const int free = held->selected == 0u;
            const int nearer_same = free && (at == row) && (apart < same);
            const int nearer_any = free && (apart < any);
            same_value = nearer_same ? held->value : same_value;
            same = nearer_same ? apart : same;
            any_value = nearer_any ? held->value : any_value;
            any = nearer_any ? apart : any;
        }
    }
    *found = (same <= reach) ? same_value : any_value;
    return (same <= reach) || (any <= reach);
}

float skeleton_editor_rise_snapped(const CliSkeletonEditorCfg *args, float rise, unsigned int row, float start,
                                   int anchored)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int snapping = editor->graph_snap_off == 0;
    const int keys = anchored && (snapping != (args->flips != 0));
    float found = 0.0f;
    const int near = keys && snap_key_near(row, start + rise, args->snap, &found);
    const int kept = snapping && !near && (rise <= args->snap) && (rise >= -args->snap);
    editor->plot_snapped = near || (kept && anchored);
    editor->plot_snap = near ? found : start;
    return near ? (found - start) : (kept ? 0.0f : rise);
}

double skeleton_editor_handle_reached(const float *key, const float *origin, const float *pressed, int lengths,
                                      float *pointer)
{
    // the handle at the pointer, from its place at the press
    const float target[2] = {origin[0] + (pointer[0] - pressed[0]), origin[1] + (pointer[1] - pressed[1])};
    // the line of the handle, in shares of the plot on show, so that one frame and one value weigh as on the screen
    const float *const box = g_skeleton_editor.plot;
    const float across = (box[2] > 0.0f) ? box[2] : 1.0f;
    const float up = (box[3] > 0.0f) ? box[3] : 1.0f;
    const float line[2] = {(origin[0] - key[0]) / across, (origin[1] - key[1]) / up};
    const float reach[2] = {(target[0] - key[0]) / across, (target[1] - key[1]) / up};
    const float length = (line[0] * line[0]) + (line[1] * line[1]);
    if (!lengths || !(length > 0.0f))
    {
        return 1.0;
    }
    // the share of the length at the press, and a handle that does not pass through its key
    const float share = arith_max_f32(((reach[0] * line[0]) + (reach[1] * line[1])) / length, 0.0f);
    pointer[0] = pressed[0] + (key[0] + ((origin[0] - key[0]) * share) - origin[0]);
    pointer[1] = pressed[1] + (key[1] + ((origin[1] - key[1]) * share) - origin[1]);
    return (double)share;
}
