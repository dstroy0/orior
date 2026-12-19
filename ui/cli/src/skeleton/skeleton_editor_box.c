// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_box.c: the box selection of the Dopesheet, as Spine keeps it. A drag and a quick release leave no
// box. A pause before the release keeps the box round the keys that it holds. It goes from the frame of the first key
// to the frame of the last, over its rows. Ctrl keeps the boxes before it, and a box without Ctrl takes their place.
//
// A drag of an edge of a kept box scales the selected keys in time from its other edge. They move by whole frames
// unless Shift frees them. Each kept box then scales with the keys. A press on a key outside the selection,
// Ctrl+A, a delete and a move of the keys end the kept boxes
#include "skeleton_editor_internal.h"

#include "../../../../includes/arith/arith.h"
#include "../../../../includes/editor/view.h"

// the pause in milliseconds between the last move of a box and its release that keeps the box
#define SHEET_BOX_PAUSE_MS 250ULL

// The drag of an edge of a kept box: whether it holds, and the edge, 2 for each box and 1 for the right. Then the
// frames of the other edge and of the edge, and the place of the press. Last come the factor of the last write, and
// whether a write was
typedef struct
{
    int held;
    unsigned int at;
    double pivot;
    double moving;
    float pressed;
    double factor;
    int written;
} SheetBoxEdge;

static SheetBoxEdge s_box_edge = {0, 0u, 0.0, 0.0, 0.0f, 1.0, 0};

void skeleton_editor_box_kept(unsigned long long now_ms)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int count = editor->sheet_box_count;
    const int paused = editor->boxing && editor->box_moved && (now_ms >= editor->box_moved_ms) &&
                       ((now_ms - editor->box_moved_ms) >= SHEET_BOX_PAUSE_MS);
    // a box that holds no key, or no room for one more, keeps nothing
    if (!paused || !(editor->box_ends[1] >= editor->box_ends[0]) || (count >= CLI_SKELETON_SHEET_BOXES))
    {
        return;
    }
    const float *const box = editor->box;
    const float top = arith_floor_f32(arith_max_f32(arith_min_f32(box[1], box[3]), 0.0f));
    // the rows of the Dopesheet are far inside the places of a float
    const float bottom = arith_min_f32(arith_ceil_f32(arith_max_f32(box[1], box[3])), (float)editor->sheet_rows);
    editor->sheet_boxes[count][0] = editor->box_ends[0];
    editor->sheet_boxes[count][1] = top;
    editor->sheet_boxes[count][2] = editor->box_ends[1];
    editor->sheet_boxes[count][3] = bottom;
    editor->sheet_box_count = count + 1u;
}

int cli_skeleton_sheet_edged(const CliSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int box = args->at / 2u;
    const unsigned int side = args->at & 1u;
    s_box_edge.held = 0;
    // a box of one frame has no width to scale
    if ((box >= editor->sheet_box_count) || !(editor->sheet_boxes[box][2] > editor->sheet_boxes[box][0]) ||
        !skeleton_editor_keys_taken())
    {
        return 0;
    }
    const float *const kept = editor->sheet_boxes[box];
    s_box_edge = (SheetBoxEdge){
        1, args->at, (double)kept[(side != 0u) ? 0u : 2u], (double)kept[(side != 0u) ? 2u : 0u], args->place, 1.0, 0};
    return 1;
}

int skeleton_editor_box_edge_held(void)
{
    return s_box_edge.held;
}

int skeleton_editor_box_edge_moved(float place, int free)
{
    SheetBoxEdge *const edge = &s_box_edge;
    const SkeletonKeysTake *const take = skeleton_editor_keys_take();
    // a drag across the Dopesheet is far inside the places of a double
    const double frame = edge->moving + (double)(place - edge->pressed);
    const double whole = (double)(long long)(frame + ((frame < 0.0) ? -0.5 : 0.5));
    const double factor = (((free != 0) ? frame : whole) - edge->pivot) / (edge->moving - edge->pivot);
    if (factor == edge->factor)
    {
        return 0;
    }
    const int written =
        skeleton_editor_keys_scaled(edge->pivot / take->fps, factor, edge->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    edge->factor = written ? factor : edge->factor;
    edge->written = edge->written || written;
    return written;
}

void skeleton_editor_box_edge_released(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    SheetBoxEdge *const edge = &s_box_edge;
    const double factor = edge->written ? edge->factor : 1.0;
    for (unsigned int at = 0u; at < editor->sheet_box_count; at += 1u)
    {
        float *const kept = editor->sheet_boxes[at];
        // a frame of an animation is far inside the places of a float
        const float one = (float)(edge->pivot + (((double)kept[0] - edge->pivot) * factor));
        const float other = (float)(edge->pivot + (((double)kept[2] - edge->pivot) * factor));
        // a scale by a negative factor turns the box round
        kept[0] = arith_min_f32(one, other);
        kept[2] = arith_max_f32(one, other);
    }
    *edge = (SheetBoxEdge){0, 0u, 0.0, 0.0, 0.0f, 1.0, 0};
}
