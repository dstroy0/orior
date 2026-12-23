// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_handles.c: the X and Y handles of Translate, Scale and Shear in the viewport, as in Spine. They stand
// at the origin of the selection, along the axes that the tool counts along. Those are the picked axes for Translate,
// and the axes of the bone or the attachment for Scale and Shear.
//
// A drag of a handle of Translate or Scale keeps the pointer on the line of the handle. Thus the tool changes one axis
// alone, for each thing of the selection. A press on a handle of Shear takes the axis of the handle, and the drag turns
// that axis
#include "skeleton_editor_internal.h"

#include "../../../includes/arith/arith.h"

// The handles on show: the origin, then the way of X and the way of Y, each of the length 1. Then come the handle that
// a press holds, from 1, and the one under the pointer. Last come the origin and the way of the handle under the press
typedef struct
{
    float shown[R2D_SKELETON_HANDLE_NUMBERS];
    unsigned int held;
    unsigned int pointed;
    float origin[2];
    float way[2];
} SkeletonHandles;

static SkeletonHandles s_handles;

const float *skeleton_editor_handles(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int attached = 0u;
    const int edits = (editor->path_editing && (editor->mode == R2D_SKELETON_EDITOR_SETUP)) ||
                      (skeleton_editor_mesh_editing() != 0u) || editor->playing;
    const int tooled = (editor->tool > REDDO2D_TOOL_ROTATE) && (editor->tool <= REDDO2D_TOOL_SHEAR);
    const Reddo2dEditDrag *const kept = (tooled && !edits) ? skeleton_editor_values_drag(&attached) : NULL;
    // an attachment takes no shear
    if ((kept == NULL) || ((attached != 0u) && (editor->tool == REDDO2D_TOOL_SHEAR)))
    {
        return NULL;
    }
    Reddo2dEditDrag drag = *kept;
    drag.tool = editor->tool;
    drag.axes = editor->axes;
    if ((attached == R2D_SKELETON_HANDLE_VERTICES) && (drag.tool == REDDO2D_TOOL_SCALE))
    {
        // the vertices stretch along the axes of the bone of their `slot`
        drag.world.a = drag.parent.a;
        drag.world.b = drag.parent.b;
        drag.world.c = drag.parent.c;
        drag.world.d = drag.parent.d;
    }
    if (!EMBED_CALL(reddo2d_edit_bone.axed, Reddo2dEditCfg, .drag_read = &drag, .transform_out = &s_handles.shown[2]))
    {
        return NULL;
    }
    // a moved origin of Scale takes its handles with it
    const float *const origin = skeleton_editor_origin();
    s_handles.shown[0] = (origin != NULL) ? origin[0] : drag.world.x;
    s_handles.shown[1] = (origin != NULL) ? origin[1] : drag.world.y;
    return s_handles.shown;
}

int r2d_skeleton_handle_pressed(const R2dSkeletonEditorCfg *args)
{
    const float *const shown = skeleton_editor_handles();
    s_handles.held = ((shown != NULL) && (args->at <= 2u)) ? args->at : 0u;
    if (s_handles.held == 0u)
    {
        return 0;
    }
    const unsigned int way = 2u * s_handles.held;
    s_handles.origin[0] = shown[0];
    s_handles.origin[1] = shown[1];
    s_handles.way[0] = shown[way];
    s_handles.way[1] = shown[way + 1u];
    return 1;
}

void r2d_skeleton_handle_pointed(const R2dSkeletonEditorCfg *args)
{
    s_handles.pointed = args->at;
}

unsigned int skeleton_editor_handle_lit(void)
{
    return (s_handles.held != 0u) ? s_handles.held : s_handles.pointed;
}

void skeleton_editor_handle_placed(float *x, float *y)
{
    // Shear follows the turn of the pointer round the origin, and takes it where it is
    if ((s_handles.held == 0u) || (g_skeleton_editor.tool == REDDO2D_TOOL_SHEAR))
    {
        return;
    }
    const float along =
        ((*x - s_handles.origin[0]) * s_handles.way[0]) + ((*y - s_handles.origin[1]) * s_handles.way[1]);
    *x = s_handles.origin[0] + (along * s_handles.way[0]);
    *y = s_handles.origin[1] + (along * s_handles.way[1]);
}

void skeleton_editor_handle_released(void)
{
    s_handles.held = 0u;
}
