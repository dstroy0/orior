// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_mesh_trace.c: Trace of Edit Mesh of Spine. Trace makes the hull of the mesh from the pixels of its
// image, and shows its settings. Each change of a setting makes the hull again, and a drag of a setting is one step of
// undo. Refresh makes another hull with the same settings.
//
// The pixels come from the pose bake of the editor, which holds the image of each mesh (skeleton_editor_pose.c)
#include "skeleton_editor_mesh_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "memoria_operor/memoria_operor.h"

// the most of each setting, in the order of R2D_SKELETON_TRACE_*
static const unsigned int s_trace_most[R2D_SKELETON_TRACE_SETTINGS] = {100u, 100u, 100u, 255u, 32u};

// the setting `at` of Trace
static unsigned int *trace_setting(unsigned int at)
{
    Reddo2dEditTrace *const trace = &g_skeleton_mesh.trace;
    unsigned int *const settings[R2D_SKELETON_TRACE_SETTINGS] = {&trace->detail, &trace->concavity, &trace->refinement,
                                                                 &trace->alpha, &trace->padding};
    return settings[at];
}

// The hull made again from the image with the settings. `drag` is the step of undo. 1 where the text changed
static int trace_made(unsigned int drag)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    if (editor->pose_sheet.pose_bake.cell == NULL)
    {
        // with Deformed on, the viewport shows the frame of the store, and no pose bake is open
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = skeleton_editor_mesh_text,
                         .context = NULL);
        editor->posed_puts = editor->head.puts;
    }
    if (editor->pose_sheet.pose_bake.cell == NULL)
    {
        return 0;
    }
    Raster image = {0};
    EMBED_CALL(reddo2d_bake.image, Reddo2dBakeCfg, .pose_bake = &editor->pose_sheet.pose_bake,
               .attachment = edit->mesh.set.attachment, .image_out = &image);
    const Reddo2dEditCfg args = {.image_read = &image, .trace_read = &edit->trace, .owner = g_skeleton_owner};
    const int made = skeleton_editor_mesh_changed(reddo2d_edit_mesh.traced, &args, drag);
    if (made)
    {
        // the bits name vertices of another list
        EMBED_CALL(memor.set, MemoriaCfg, .dst = edit->picks, .val = 0, .bytes = sizeof(edit->picks));
    }
    return made;
}

int skeleton_editor_mesh_trace_turned(void)
{
    g_skeleton_mesh.tracing = !g_skeleton_mesh.tracing;
    return g_skeleton_mesh.tracing && trace_made(VIEW_DRAG_NONE);
}

int r2d_skeleton_mesh_traced(const R2dSkeletonEditorCfg *args)
{
    SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    if ((skeleton_editor_mesh_editing() == 0u) || !edit->tracing || (args->at > R2D_SKELETON_TRACE_SETTINGS))
    {
        return 0;
    }
    if (args->at == R2D_SKELETON_TRACE_REFRESH)
    {
        edit->trace.seed += 1u;
        return trace_made(VIEW_DRAG_NONE);
    }
    edit->drag = SKELETON_MESH_DRAG_TRACE;
    edit->written = 0;
    edit->trace_held = args->at + 1u;
    return r2d_skeleton_mesh_valued(args);
}

int r2d_skeleton_mesh_valued(const R2dSkeletonEditorCfg *args)
{
    SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    if (edit->drag != SKELETON_MESH_DRAG_TRACE)
    {
        return 0;
    }
    const unsigned int at = edit->trace_held - 1u;
    unsigned int *const setting = trace_setting(at);
    // a share is from 0 to 1, and a setting is 255 at most
    const unsigned int value =
        (unsigned int)arith_round_f32(arith_clamp_f32(args->place, 0.0f, 1.0f) * (float)s_trace_most[at]);
    if (value == *setting)
    {
        return 0;
    }
    *setting = value;
    const int made = trace_made(edit->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    edit->written = edit->written || made;
    return made;
}

void skeleton_editor_mesh_trace_shown(R2dSkeletonMeshShown *shown)
{
    shown->tracing = g_skeleton_mesh.tracing ? 1u : 0u;
    shown->trace_held = (g_skeleton_mesh.drag == SKELETON_MESH_DRAG_TRACE) ? g_skeleton_mesh.trace_held : 0u;
    for (unsigned int at = 0u; at < R2D_SKELETON_TRACE_SETTINGS; at += 1u)
    {
        shown->trace[at] = *trace_setting(at);
        shown->trace_most[at] = s_trace_most[at];
    }
}
