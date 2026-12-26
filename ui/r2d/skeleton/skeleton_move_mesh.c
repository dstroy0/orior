// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_move_mesh.c: the changes of the vertices, the meshes and their weights
#include "skeleton_move.h"

unsigned int skeleton_move_paths_made_called(const SkeletonMoveCfg *args)
{
    if (!skeleton_read_new_offered(&(SkeletonReadCfg){.state = args->state}))
    {
        return 0u;
    }
    const int slotted = args->owns->picked->slot_picked != REDDO2D_NONE;
    R2dSkeletonChangeAttachment read = {.type = args->args->at,
                                        .slot = args->owns->picked->slot_picked,
                                        .bone = slotted ? REDDO2D_NONE : args->owns->picked->link_place};
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->args->key, .use = r2d_skeleton_change.attachment, .context = &read, .run = &read.run, .setup = 1});
    const unsigned int line =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->args->key, .run = &read.run});
    if (line == 0u)
    {
        return 0u;
    }
    // the new attachment is the selection, and its row takes the light from the row of the pick
    args->owns->picked->slot_picked = REDDO2D_NONE;
    args->owns->picked->slot_row = REDDO2D_NONE;
    skeleton_act_vertices_shaped_called(
        &(SkeletonActCfg){.state = args->state,
                          .owns = args->owns,
                          .args = &(R2dSkeletonEditorCfg){.key = args->args->key, .line = line}});
    if (args->owns->shape->shape != 0u)
    {
        args->owns->shape->path_editing = 0;
        skeleton_move_paths_turned_called(&(SkeletonMoveCfg){
            .state = args->state, .owns = args->owns, .args = &(R2dSkeletonEditorCfg){.key = args->args->key}});
        skeleton_act_paths_picked_called(
            &(SkeletonActCfg){.state = args->state,
                              .owns = args->owns,
                              .args = &(R2dSkeletonEditorCfg){.key = args->args->key, .at = R2D_SKELETON_PATH_NEW}});
    }
    return line;
}

void skeleton_move_mesh_switched_called(const SkeletonMoveCfg *args)
{
    (void)args->args;
    if (args->owns->mesh_edit->drawing)
    {
        skeleton_step_mesh_drawing_put(&(SkeletonStepCfg){.state = args->state, .owns = args->owns, .drawing = 0});
        return;
    }
    args->owns->mesh_edit->tool = (args->owns->mesh_edit->tool >= R2D_SKELETON_MESH_DELETE)
                                      ? R2D_SKELETON_MESH_MODIFY
                                      : (args->owns->mesh_edit->tool + 1u);
}

int skeleton_move_mesh_deleted_called(const SkeletonMoveCfg *args)
{
    (void)args->args;
    return (skeleton_read_mesh_editing(&(SkeletonReadCfg){.state = args->state}) != 0u) &&
           !args->owns->mesh_edit->drawing &&
           skeleton_step_mesh_vertices_deleted(
               &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .vertex = REDDO2D_NONE});
}

void skeleton_move_paths_turned_called(const SkeletonMoveCfg *args)
{
    (void)args->args;
    const SkeletonEditor *const editor = args->state->editor;
    const int can = (args->owns->shape->shape != 0u) && (editor->mode == R2D_SKELETON_EDITOR_SETUP);
    args->owns->shape->path_editing = !args->owns->shape->path_editing && can;
    args->owns->shape->path_tool = R2D_SKELETON_PATH_CREATE;
    skeleton_work_paths_new_ended(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
}

void skeleton_move_position_put(const SkeletonMoveCfg *args)
{
    skeleton_act_position_put(
        &(SkeletonActCfg){.state = args->state, .owns = args->owns, .at = args->at, .part = args->part});
}
