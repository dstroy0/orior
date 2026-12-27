// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_act_mesh.c: the changes of the vertices, the meshes and their weights
#include "skeleton_act.h"

const float *skeleton_act_mesh_borders(const SkeletonActCfg *args)
{
    const SkeletonMeshEdit *const edit = args->state->mesh_edit;
    const int shows =
        (edit->drag == SKELETON_MESH_DRAG_MOVE) && !skeleton_read_mesh_flat(&(SkeletonReadCfg){.state = args->state});
    *args->count_out =
        shows ? EMBED_CALL(reddo2d_mesh_place.bordered, Reddo2dMeshPlaceCfg, .mesh_read = &edit->mesh,
                           .vertex_picks = edit->picks, .grip = edit->grip, .lines_out = args->owns->mesh_borders)
              : 0u;
    return args->owns->mesh_borders;
}

void skeleton_act_mesh_run_made(const SkeletonActCfg *args)
{
    const Reddo2dEditCfg values = {.skeleton_read = args->skeleton,
                                   .pose_read = args->pose,
                                   .attachment = args->at,
                                   .mesh_read = args->made,
                                   .mesh_from_read = args->state->mesh_text};
    args->read_mesh_edit_read->done =
        EMBED_CALL(r2d_skeleton_run.edited, R2dSkeletonRunCfg, .run = &args->read_mesh_edit_read->run,
                   .way = REDDO2D_PIECES_RENAME, .edit = reddo2d_edit_mesh.written, .values_read = &values);
}

void skeleton_act_mesh_change_run(const SkeletonActCfg *args)
{
    MeshEditRead *const read = (MeshEditRead *)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = args->skeleton});
    const unsigned int at = (pose != EMBED_NULL)
                                ? skeleton_read_mesh_text_taken(&(SkeletonReadCfg){.state = args->state,
                                                                                   .skeleton = args->skeleton,
                                                                                   .pose = pose,
                                                                                   .line = read->line,
                                                                                   .mesh_out = args->owns->mesh_text})
                                : REDDO2D_NONE;
    if (at != REDDO2D_NONE)
    {
        Reddo2dEditCfg edits = *read->args;
        edits.skeleton_read = args->skeleton;
        edits.pose_read = pose;
        edits.mesh_read = (edits.mesh_read != EMBED_NULL) ? edits.mesh_read : args->owns->mesh_text;
        edits.mesh_out = args->owns->mesh_made;
        int made = (read->changed != EMBED_NULL) ? read->changed(read->call, &edits) : read->change(&edits);
        // a new mesh has no weights: it keeps the bones of the old one, and Auto gives their weights
        if (made && (args->owns->mesh_text->set.weighted != 0u) && (args->owns->mesh_made->renewed != 0u))
        {
            made = skeleton_act_weights_kept(&(SkeletonActCfg){.state = args->state,
                                                               .owns = args->owns,
                                                               .pose = pose,
                                                               .from_edit_mesh = args->owns->mesh_text,
                                                               .mesh_out = args->owns->mesh_made});
        }
        if (made)
        {
            skeleton_act_mesh_run_made(&(SkeletonActCfg){.state = args->state,
                                                         .read_mesh_edit_read = read,
                                                         .skeleton = args->skeleton,
                                                         .pose = pose,
                                                         .at = at,
                                                         .made = args->owns->mesh_made});
        }
    }
    if (pose != EMBED_NULL)
    {
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

void skeleton_act_mesh_change_run_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonActCfg own = *(const SkeletonActCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_act_mesh_change_run(&own);
}

unsigned int skeleton_act_mesh_line_changed(const SkeletonActCfg *args)
{
    MeshEditRead read = {.line = args->line,
                         .change = args->change_out,
                         .changed = args->changed_out,
                         .call = args->call,
                         .args = args->args_read};
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->key,
        .use = skeleton_text_use,
        .context = &(SkeletonTextUse){skeleton_act_mesh_change_run_used,
                                      &(SkeletonActCfg){.state = args->state, .owns = args->owns}, &read},
        .run = &read.run,
        .lined = 1});
    read.run.drag = args->drag;
    return skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->key, .run = &read.run});
}

// the row of the tree that has the attachment `attachment`, the count of the rows for none
static unsigned int meshes_row(const SkeletonActCfg *args, unsigned int attachment)
{
    const SkeletonTree *const tree = args->state->tree;
    unsigned int found = tree->rows;
    for (unsigned int row = 0u; (found == tree->rows) && (row < tree->rows); row += 1u)
    {
        found =
            ((tree->tree[row].kind == REDDO2D_TREE_ATTACHMENT) && (tree->tree_places[row] == attachment)) ? row : found;
    }
    return found;
}

// 1 where the change of `args` works on the row `row` as on the picked row `first`. Wireframe and Inherit timelines
// give all of them the state that the picked one takes, and one that has it already stays
static int mesh_row_alike(const SkeletonActCfg *args, const R2dSkeletonTreeRow *first, const R2dSkeletonTreeRow *row)
{
    const int wires = args->change == R2D_SKELETON_MESH_WIRES;
    const int inherits = args->change == R2D_SKELETON_MESH_INHERITS;
    return (row->mesh == first->mesh) && (!wires || (row->wireframe == first->wireframe)) &&
           (!inherits || (row->inherits == first->inherits));
}

unsigned int skeleton_act_meshes_changed(const SkeletonActCfg *args, SkeletonMeshEach each)
{
    const char *const key = args->state->editor->key;
    const unsigned int picked = args->state->picked->attachment_row;
    const R2dSkeletonTreeRow first = args->state->tree->tree[picked];
    const int held = skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state});
    // the changes move the lines and the cursor, and thus the walk takes the attachments of the selection first
    unsigned int attachments[REDDO2D_SLOTS + 1u];
    attachments[0] = args->state->tree->tree_places[picked];
    unsigned int count = 1u;
    for (unsigned int at = 0u; at < args->state->viewport->outline_count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &args->state->viewport->outlines[at];
        const int takes = (outline->attachment != REDDO2D_NONE) && (outline->attachment != attachments[0]) &&
                          skeleton_read_slot_picked(&(SkeletonReadCfg){.state = args->state, .slot = outline->slot});
        attachments[count] = outline->attachment;
        count += takes ? 1u : 0u;
    }
    int changed = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int row = meshes_row(args, attachments[at]);
        if ((row >= args->state->tree->rows) || !mesh_row_alike(args, &first, &args->state->tree->tree[row]))
        {
            continue;
        }
        SkeletonActCfg own = *args;
        own.key = key;
        own.at = attachments[at];
        own.line = args->state->tree->tree[row].line;
        own.drag = changed ? R2D_TEXT_JOINED : ((args->drag == R2D_TEXT_ALONE) ? R2D_TEXT_BEGUN : args->drag);
        if (each(&own) != 0u)
        {
            changed = 1;
            job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
        }
    }
    const unsigned int row = meshes_row(args, attachments[0]);
    if (!changed || (row >= args->state->tree->rows))
    {
        return 0u;
    }
    const unsigned int line = args->state->tree->tree[row].line;
    args->owns->picks->pick_cursor = held ? ((unsigned long long)line - 1ULL) : args->owns->picks->pick_cursor;
    skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = args->state, .key = key, .line_u64 = line});
    return line;
}

int skeleton_act_mesh_changed(const SkeletonActCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if (skeleton_read_mesh_offered(&(SkeletonReadCfg){.state = args->state}) != R2D_SKELETON_MESH_ON)
    {
        return 0;
    }
    if (!args->state->mesh_edit->on && skeleton_read_mesh_several(&(SkeletonReadCfg){.state = args->state}))
    {
        return skeleton_act_meshes_changed(args, skeleton_act_mesh_line_changed) != 0u;
    }
    R2dSkeletonTreeRow *const row = &args->owns->tree->tree[args->state->picked->attachment_row];
    const unsigned int line = skeleton_act_mesh_line_changed(&(SkeletonActCfg){.state = args->state,
                                                                               .owns = args->owns,
                                                                               .key = editor->key,
                                                                               .line = row->line,
                                                                               .change_out = args->change_out,
                                                                               .changed_out = args->changed_out,
                                                                               .call = args->call,
                                                                               .args_read = args->args_read,
                                                                               .drag = args->drag});
    if (line == 0u)
    {
        return 0;
    }
    SkeletonMeshEdit *const edit = args->owns->mesh_edit;
    row->line = line;
    if (edit->on)
    {
        edit->own = 1;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &edit->mesh, .src = args->owns->mesh_made,
                   .bytes = EMBED_SIZEOF(Reddo2dEditMesh));
        skeleton_work_mesh_places_put(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    }
    // the cursor stays on the statement of the mesh, and the mesh stays the pick
    (void)EMBED_CALL(r2d_text.placed, R2dTextCfg, .key = editor->key, .from = {(unsigned long long)line - 1ULL, 0ULL});
    if (args->drag == R2D_TEXT_ALONE)
    {
        // the rows after the mesh take their new lines before the next bake. A drag reads them at its release
        job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
    }
    return 1;
}

void skeleton_act_mesh_corners_put(const SkeletonActCfg *args)
{
    MeshEditRead *const read = (MeshEditRead *)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = args->skeleton});
    const unsigned int at = (pose != EMBED_NULL)
                                ? skeleton_read_mesh_text_taken(&(SkeletonReadCfg){.state = args->state,
                                                                                   .skeleton = args->skeleton,
                                                                                   .pose = pose,
                                                                                   .line = read->line,
                                                                                   .mesh_out = args->owns->mesh_text})
                                : REDDO2D_NONE;
    if (at != REDDO2D_NONE)
    {
        skeleton_act_mesh_run_made(&(SkeletonActCfg){.state = args->state,
                                                     .read_mesh_edit_read = read,
                                                     .skeleton = args->skeleton,
                                                     .pose = pose,
                                                     .at = at,
                                                     .made = &args->state->mesh_edit->corners});
    }
    if (pose != EMBED_NULL)
    {
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

void skeleton_act_mesh_corners_put_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonActCfg own = *(const SkeletonActCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_act_mesh_corners_put(&own);
}

void skeleton_act_pose_kept_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    SkeletonActCfg own = *(const SkeletonActCfg *)call;
    own.skeleton = skeleton;
    skeleton_act_pose_begun(&own);
}

void skeleton_act_mesh_pose_begun(const SkeletonActCfg *args)
{
    const char *const key = args->state->editor->key;
    const SkeletonActCfg own = {.state = args->state, .owns = args->owns};
    if (skeleton_read_mesh_viewed(&(SkeletonReadCfg){.state = args->state}) &&
        skeleton_read_mesh_flat(&(SkeletonReadCfg){.state = args->state}))
    {
        // the mesh lies flat on its image, in a copy of the skeleton that has the corners of the image
        MeshEditRead read = {.line = args->state->tree->tree[args->state->picked->attachment_row].line};
        skeleton_text_used(
            &(SkeletonTextCfg){.key = key,
                               .use = skeleton_text_use,
                               .context = &(SkeletonTextUse){skeleton_act_mesh_corners_put_used, &own, &read},
                               .run = &read.run,
                               .lined = 1});
        if (read.run.line != 0u)
        {
            (void)skeleton_text_pieces_used(
                &(SkeletonTextCfg){.key = key,
                                   .use = skeleton_text_use,
                                   .context = &(SkeletonTextUse){skeleton_act_pose_kept_used, &own, EMBED_NULL},
                                   .run = &read.run});
        }
        EMBED_CALL(r2d_skeleton_run.ended, R2dSkeletonRunCfg, .run = &read.run);
        if (read.run.cell != EMBED_NULL)
        {
            g_platform_guard->buf_release(read.run.cell, g_skeleton_owner);
        }
        return;
    }
    skeleton_text_used(
        &(SkeletonTextCfg){.key = key,
                           .use = skeleton_text_use,
                           .context = &(SkeletonTextUse){skeleton_act_pose_kept_used, &own, EMBED_NULL}});
}

// the change `change` of the statement of the mesh at `line`, whose line stays. That line, 0 where the text did not
// change
static unsigned int mesh_head_put(const SkeletonActCfg *args)
{
    R2dSkeletonVertexRead read = {.called = skeleton_call_mesh_head_put_used,
                                  .call = &(SkeletonCallCfg){.state = args->state, .owns = args->owns},
                                  .line = args->line,
                                  .at = args->change};
    skeleton_work_vertices_write_emptied(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    skeleton_act_vertices_each(&(SkeletonActCfg){.state = args->state, .key = args->key, .read_vertex_read = &read});
    return skeleton_work_vertices_replaced(
               &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .key = args->key, .drag = args->drag})
               ? args->line
               : 0u;
}

int skeleton_act_mesh_head_changed(const SkeletonActCfg *args)
{
    const unsigned int offered =
        (args->change == R2D_SKELETON_MESH_INHERITS) ? R2D_SKELETON_MESH_LINKED : R2D_SKELETON_MESH_ON;
    if (skeleton_read_mesh_offered(&(SkeletonReadCfg){.state = args->state}) != offered)
    {
        return 0;
    }
    if (skeleton_read_mesh_several(&(SkeletonReadCfg){.state = args->state}))
    {
        return skeleton_act_meshes_changed(args, mesh_head_put) != 0u;
    }
    SkeletonActCfg own = *args;
    own.line = args->state->tree->tree[args->state->picked->attachment_row].line;
    own.drag = R2D_TEXT_ALONE;
    if (mesh_head_put(&own) == 0u)
    {
        return 0;
    }
    // the row and the edges take the new statement before the next bake
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
    return 1;
}

void skeleton_act_paths_picked_called(const SkeletonActCfg *args)
{
    if (args->args->at >= R2D_SKELETON_PATH_TOOLS)
    {
        return;
    }
    // a press on New while it is on ends it, and Create is the tool again
    const int ends =
        (args->args->at == R2D_SKELETON_PATH_NEW) && (args->owns->shape->path_tool == R2D_SKELETON_PATH_NEW);
    args->owns->shape->path_tool = ends ? R2D_SKELETON_PATH_CREATE : args->args->at;
    skeleton_work_paths_new_ended(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    if (args->owns->shape->path_tool == R2D_SKELETON_PATH_NEW)
    {
        skeleton_edit_paths_picks_put(
            &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .vertex = REDDO2D_NONE});
        skeleton_act_paths_new_begun(
            &(SkeletonActCfg){.state = args->state, .owns = args->owns, .key = args->args->key});
    }
}

int skeleton_act_paths_put(const SkeletonActCfg *args)
{
    args->read_vertex_read->run.drag = args->drag;
    const unsigned int line = skeleton_read_run_put(
        &(SkeletonReadCfg){.state = args->state, .key = args->key, .run = &args->read_vertex_read->run});
    if (line == 0u)
    {
        return 0;
    }
    (void)EMBED_CALL(r2d_text.placed, R2dTextCfg, .key = args->key, .from = {(unsigned long long)line - 1ULL, 0ULL});
    return 1;
}

void skeleton_act_paths_edited(const SkeletonActCfg *args)
{
    const unsigned int vertex = EMBED_CALL(reddo2d_edit.vertex_found, Reddo2dEditCfg,
                                           .vertices_read = args->state->paths_taken, .x = args->read_vertex_read->x,
                                           .y = args->read_vertex_read->y, .grip = args->read_vertex_read->grip);
    const int deletes = (vertex != REDDO2D_NONE) && ((args->state->shape->path_tool == R2D_SKELETON_PATH_DELETE) ||
                                                     (args->read_vertex_read->at >= 2u));
    if (deletes)
    {
        const int deleted = EMBED_CALL(
            reddo2d_edit.vertex_deleted, Reddo2dEditCfg, .vertices_read = args->state->paths_taken, .vertex = vertex,
            .vertices_out = args->owns->paths_made, .sources_out = args->owns->paths_sources);
        args->read_vertex_read->answer = deleted ? PATHS_FOUND_DELETED : PATHS_FOUND_REFUSED;
    }
    else if (vertex != REDDO2D_NONE)
    {
        args->read_vertex_read->answer = PATHS_FOUND_VERTEX;
        return;
    }
    else if ((args->state->shape->path_tool == R2D_SKELETON_PATH_CREATE) && !args->read_vertex_read->begins &&
             EMBED_CALL(reddo2d_edit.knot_inserted, Reddo2dEditCfg, .vertices_read = args->state->paths_taken,
                        .pose_read = args->pose, .x = args->read_vertex_read->x, .y = args->read_vertex_read->y,
                        .grip = args->read_vertex_read->grip, .vertices_out = args->owns->paths_made,
                        .sources_out = args->owns->paths_sources))
    {
        // the new knot lies on its curve at the place nearest the press, inside the grip
        args->read_vertex_read->vertex = EMBED_CALL(
            reddo2d_edit.vertex_found, Reddo2dEditCfg, .vertices_read = args->owns->paths_made,
            .x = args->read_vertex_read->x, .y = args->read_vertex_read->y, .grip = args->read_vertex_read->grip);
        args->read_vertex_read->answer = PATHS_FOUND_INSERTED;
    }
    if ((args->read_vertex_read->answer == PATHS_FOUND_DELETED) ||
        (args->read_vertex_read->answer == PATHS_FOUND_INSERTED))
    {
        const Reddo2dEditCfg change = {.skeleton_read = args->skeleton,
                                       .pose_read = args->pose,
                                       .attachment = args->at,
                                       .vertices_from_read = args->state->paths_taken,
                                       .vertices_read = args->owns->paths_made,
                                       .sources_read = args->owns->paths_sources};
        EMBED_CALL(r2d_skeleton_vertex_text.carried, R2dSkeletonVertexTextCfg, .read_out = args->read_vertex_read,
                   .values_read = &change);
    }
}

void skeleton_act_paths_pressed(const SkeletonActCfg *args)
{
    R2dSkeletonVertexRead *const read = (R2dSkeletonVertexRead *)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = args->skeleton});
    if (pose == EMBED_NULL)
    {
        return;
    }
    const unsigned int at = skeleton_read_vertices_shown(
        &(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton, .pose = pose});
    const int taken = (at != REDDO2D_NONE) &&
                      EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose,
                                 .slot = args->state->shape->shape - 1u, .vertices_out = args->owns->paths_taken);
    if (taken)
    {
        skeleton_act_paths_edited(&(SkeletonActCfg){.state = args->state,
                                                    .owns = args->owns,
                                                    .read_vertex_read = read,
                                                    .skeleton = args->skeleton,
                                                    .pose = pose,
                                                    .at = at});
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

void skeleton_act_paths_pressed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonActCfg own = *(const SkeletonActCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_act_paths_pressed(&own);
}

unsigned int skeleton_act_paths_pressed_called(const SkeletonActCfg *args)
{
    if (args->owns->shape->path_tool == R2D_SKELETON_PATH_NEW)
    {
        return skeleton_act_paths_new_pressed(
            &(SkeletonActCfg){.state = args->state, .owns = args->owns, .args = args->args});
    }
    // Ctrl selects and puts no knot, as the read holds it in `begins`
    R2dSkeletonVertexRead read = {.called = skeleton_act_paths_pressed_used,
                                  .call = &(SkeletonActCfg){.state = args->state, .owns = args->owns},
                                  .x = args->args->x,
                                  .y = args->args->y,
                                  .grip = args->args->grip,
                                  .at = args->args->at,
                                  .begins = args->args->adds,
                                  .vertex = REDDO2D_NONE};
    skeleton_act_vertices_each(
        &(SkeletonActCfg){.state = args->state, .key = args->args->key, .read_vertex_read = &read});
    if (read.answer == PATHS_FOUND_VERTEX)
    {
        (void)skeleton_act_vertices_pressed_called(
            &(SkeletonActCfg){.state = args->state,
                              .owns = args->owns,
                              .args = &(R2dSkeletonEditorCfg){.key = args->args->key,
                                                              .x = args->args->x,
                                                              .y = args->args->y,
                                                              .grip = args->args->grip,
                                                              .adds = args->args->adds,
                                                              .at = 0u}});
        return R2D_SKELETON_PATH_PICKED;
    }
    if (read.answer == PATHS_FOUND_INSERTED)
    {
        // the new knot and its drag join one step of undo
        if (!skeleton_act_paths_put(&(SkeletonActCfg){
                .state = args->state, .key = args->args->key, .read_vertex_read = &read, .drag = R2D_TEXT_BEGUN}))
        {
            return R2D_SKELETON_PATH_REFUSED;
        }
        skeleton_edit_paths_picks_put(
            &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .vertex = read.vertex});
        skeleton_act_editor_vertices_grabbed(&(SkeletonActCfg){
            .state = args->state, .owns = args->owns, .key = args->args->key, .x = args->args->x, .y = args->args->y});
        return R2D_SKELETON_PATH_EDITED;
    }
    if (read.answer == PATHS_FOUND_DELETED)
    {
        skeleton_edit_paths_picks_put(
            &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .vertex = REDDO2D_NONE});
        return skeleton_act_paths_put(&(SkeletonActCfg){
                   .state = args->state, .key = args->args->key, .read_vertex_read = &read, .drag = R2D_TEXT_ALONE})
                   ? R2D_SKELETON_PATH_EDITED
                   : R2D_SKELETON_PATH_REFUSED;
    }
    if (read.answer == PATHS_FOUND_REFUSED)
    {
        return R2D_SKELETON_PATH_REFUSED;
    }
    if (!args->args->adds)
    {
        skeleton_edit_paths_picks_put(
            &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .vertex = REDDO2D_NONE});
    }
    return R2D_SKELETON_PATH_PASSED;
}

void skeleton_act_paths_new_begun(const SkeletonActCfg *args)
{
    args->owns->new->held = 0;
    args->owns->new->pulling = 0;
    R2dSkeletonVertexRead read = {.called = skeleton_call_new_begun_used,
                                  .call = &(SkeletonCallCfg){.state = args->state, .owns = args->owns}};
    skeleton_act_vertices_each(&(SkeletonActCfg){.state = args->state, .key = args->key, .read_vertex_read = &read});
}

void skeleton_act_new_put(const SkeletonActCfg *args)
{
    const int path = args->state->new->made.type == REDDO2D_ATTACHMENT_PATH;
    args->owns->shape->shape_closed = path ? args->state->new->made.closed : args->owns->shape->shape_closed;
    const Reddo2dEditCfg change = {.skeleton_read = args->skeleton,
                                   .pose_read = args->pose,
                                   .attachment = args->at,
                                   .vertices_from_read = &args->state->new->made,
                                   .vertices_read = &args->state->new->made,
                                   .key_word = path ? "closed" : EMBED_NULL,
                                   .value_word = (args->state->new->made.closed != 0u) ? "true" : "false"};
    EMBED_CALL(r2d_skeleton_vertex_text.carried, R2dSkeletonVertexTextCfg, .read_out = args->read_vertex_read,
               .values_read = &change);
}

void skeleton_act_new_pressed(const SkeletonActCfg *args)
{
    R2dSkeletonVertexRead *const read = (R2dSkeletonVertexRead *)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = args->skeleton});
    if (pose == EMBED_NULL)
    {
        return;
    }
    const unsigned int at = skeleton_read_vertices_shown(
        &(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton, .pose = pose});
    Reddo2dEditVertices *const made = &args->owns->new->made;
    const unsigned int found = EMBED_CALL(reddo2d_edit.vertex_found, Reddo2dEditCfg, .vertices_read = made,
                                          .x = read->x, .y = read->y, .grip = read->grip);
    const int path = made->type == REDDO2D_ATTACHMENT_PATH;
    // a vertex of the first knot is one of the first three
    const int closes = (made->vertices >= skeleton_read_new_least(&(SkeletonReadCfg){.state = args->state})) &&
                       (found < (path ? 3u : 1u));
    made->closed = (closes && path) ? 1u : 0u;
    const int holds = !path && !closes && (found != REDDO2D_NONE);
    const int deletes = holds && (read->at >= 2u);
    if (deletes)
    {
        skeleton_work_new_deleted(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .vertex = found});
    }
    const int appended = !closes && !holds &&
                         EMBED_CALL(reddo2d_edit.knot_appended, Reddo2dEditCfg, .vertices_read = made,
                                    .pose_read = pose, .x = read->x, .y = read->y, .vertices_out = made);
    // the knot of a path comes before the handle after it
    args->owns->new->vertex = holds ? found : (made->vertices - (path ? 2u : 1u));
    const int writes = (at != REDDO2D_NONE) && (closes || appended || deletes) &&
                       (made->vertices >= skeleton_read_new_least(&(SkeletonReadCfg){.state = args->state}));
    if (writes)
    {
        skeleton_act_new_put(&(SkeletonActCfg){.state = args->state,
                                               .owns = args->owns,
                                               .read_vertex_read = read,
                                               .skeleton = args->skeleton,
                                               .pose = pose,
                                               .at = at});
    }
    const unsigned int kept = (appended || holds) ? NEW_KEPT : NEW_NONE;
    const unsigned int changed = writes ? NEW_WRITTEN : kept;
    read->answer = closes ? NEW_CLOSED : (deletes ? NEW_DELETED : changed);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

void skeleton_act_new_pressed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonActCfg own = *(const SkeletonActCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_act_new_pressed(&own);
}

unsigned int skeleton_act_paths_new_pressed(const SkeletonActCfg *args)
{
    if (!args->owns->new->held)
    {
        return R2D_SKELETON_PATH_REFUSED;
    }
    R2dSkeletonVertexRead read = {.called = skeleton_act_new_pressed_used,
                                  .call = &(SkeletonActCfg){.state = args->state, .owns = args->owns},
                                  .x = args->args->x,
                                  .y = args->args->y,
                                  .grip = args->args->grip,
                                  .at = args->args->at};
    skeleton_act_vertices_each(
        &(SkeletonActCfg){.state = args->state, .key = args->args->key, .read_vertex_read = &read});
    if (read.answer == NEW_CLOSED)
    {
        const int written = skeleton_act_paths_put(&(SkeletonActCfg){
            .state = args->state, .key = args->args->key, .read_vertex_read = &read, .drag = R2D_TEXT_ALONE});
        skeleton_work_paths_new_ended(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
        args->owns->shape->path_tool = R2D_SKELETON_PATH_CREATE;
        return written ? R2D_SKELETON_PATH_EDITED : R2D_SKELETON_PATH_REFUSED;
    }
    if (read.answer == NEW_DELETED)
    {
        args->owns->new->pulling = 0;
        return skeleton_act_paths_put(&(SkeletonActCfg){
                   .state = args->state, .key = args->args->key, .read_vertex_read = &read, .drag = R2D_TEXT_ALONE})
                   ? R2D_SKELETON_PATH_EDITED
                   : R2D_SKELETON_PATH_PICKED;
    }
    // the knot and the drag of its handles join one step of undo
    const int written =
        (read.answer == NEW_WRITTEN) &&
        skeleton_act_paths_put(&(SkeletonActCfg){
            .state = args->state, .key = args->args->key, .read_vertex_read = &read, .drag = R2D_TEXT_BEGUN});
    args->owns->new->pulling = (read.answer == NEW_KEPT) || written;
    args->owns->new->written = written;
    return written ? R2D_SKELETON_PATH_EDITED
                   : ((read.answer == NEW_KEPT) ? R2D_SKELETON_PATH_PICKED : R2D_SKELETON_PATH_REFUSED);
}

void skeleton_act_new_pulled(const SkeletonActCfg *args)
{
    R2dSkeletonVertexRead *const read = (R2dSkeletonVertexRead *)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = args->skeleton});
    if (pose == EMBED_NULL)
    {
        return;
    }
    const unsigned int at = skeleton_read_vertices_shown(
        &(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton, .pose = pose});
    Reddo2dEditVertices *const made = &args->owns->new->made;
    const int pulled = EMBED_CALL(reddo2d_edit.knot_pulled, Reddo2dEditCfg, .vertices_read = made, .pose_read = pose,
                                  .vertex = args->owns->new->vertex, .x = read->x, .y = read->y, .vertices_out = made);
    if (pulled && (at != REDDO2D_NONE) &&
        (made->vertices >= skeleton_read_new_least(&(SkeletonReadCfg){.state = args->state})))
    {
        skeleton_act_new_put(&(SkeletonActCfg){.state = args->state,
                                               .owns = args->owns,
                                               .read_vertex_read = read,
                                               .skeleton = args->skeleton,
                                               .pose = pose,
                                               .at = at});
    }
    read->answer = pulled ? NEW_KEPT : NEW_NONE;
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

void skeleton_act_new_pulled_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonActCfg own = *(const SkeletonActCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_act_new_pulled(&own);
}

int skeleton_act_paths_new_dragged(const SkeletonActCfg *args)
{
    R2dSkeletonVertexRead read = {.called = skeleton_act_new_pulled_used,
                                  .call = &(SkeletonActCfg){.state = args->state, .owns = args->owns},
                                  .x = args->x,
                                  .y = args->y};
    skeleton_act_vertices_each(&(SkeletonActCfg){.state = args->state, .key = args->key, .read_vertex_read = &read});
    const int taken =
        skeleton_act_paths_put(&(SkeletonActCfg){.state = args->state,
                                                 .key = args->key,
                                                 .read_vertex_read = &read,
                                                 .drag = args->owns->new->written ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN});
    args->owns->new->written = args->owns->new->written || taken;
    return taken || (read.answer == NEW_KEPT);
}

void skeleton_act_position_put(const SkeletonActCfg *args)
{
    args->owns->play->at = (args->at < R2D_SKELETON_FRAMES_MOST) ? args->at : R2D_SKELETON_FRAMES_MOST;
    args->owns->play->playing = 0;
    args->owns->playback->played = 0;
    args->owns->playback->part = (float)(args->part % REDDO2D_DOPESHEET_PARTS) / (float)REDDO2D_DOPESHEET_PARTS;
    job_ring_run(args->state->jobs->ring, args->state->jobs->frame_read, EMBED_NULL);
}

int skeleton_act_vertices_keyed_called(const SkeletonActCfg *args)
{
    if (args->args->at >= R2D_SKELETON_SHAPE_KEYS)
    {
        return 0;
    }
    R2dSkeletonVertexRead read = {.called = skeleton_edit_vertices_keyed_used,
                                  .call = &(SkeletonEditCfg){.state = args->state, .owns = args->owns},
                                  .at = args->args->at};
    skeleton_work_vertices_write_emptied(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    skeleton_act_vertices_each(
        &(SkeletonActCfg){.state = args->state, .key = args->args->key, .read_vertex_read = &read});
    return skeleton_work_vertices_replaced(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .key = args->args->key, .drag = R2D_TEXT_ALONE});
}

void skeleton_act_vertices_each(const SkeletonActCfg *args)
{
    skeleton_text_used(&(SkeletonTextCfg){.key = args->key,
                                          .use = r2d_skeleton_vertex_text_read,
                                          .context = args->read_vertex_read,
                                          .run = &args->read_vertex_read->run,
                                          .lined = 1});
}

unsigned long long skeleton_act_vertices_imaged_called(const SkeletonActCfg *args)
{
    // the edit of the vertices of an attachment keeps its selection, and Shear and the Pose tool take bones alone
    if ((args->state->tools->tool >= REDDO2D_TOOL_SHEAR) || args->owns->shape->path_editing ||
        (skeleton_read_mesh_editing(&(SkeletonReadCfg){.state = args->state}) != 0u))
    {
        return 0ULL;
    }
    skeleton_work_vertices_drag_put(&(SkeletonWorkCfg){
        .state = args->state, .owns = args->owns, .x = args->args->x, .y = args->args->y, .written = 0});
    R2dSkeletonVertexRead read = {.called = skeleton_edit_vertices_imaged_used,
                                  .call = &(SkeletonEditCfg){.state = args->state, .owns = args->owns},
                                  .x = args->args->x,
                                  .y = args->args->y,
                                  .begins = 1,
                                  .finds = args->args->adds};
    skeleton_act_vertices_each(
        &(SkeletonActCfg){.state = args->state, .key = args->args->key, .read_vertex_read = &read});
    args->owns->vertex_drag->tooled = args->owns->vertex_drag->held;
    args->owns->vertex_drag->grip = args->args->grip;
    return read.found;
}

unsigned long long skeleton_act_vertices_grabbed(const SkeletonActCfg *args)
{
    R2dSkeletonVertexRead read = {.called = skeleton_edit_vertices_begun_used,
                                  .call = &(SkeletonEditCfg){.state = args->state, .owns = args->owns},
                                  .x = args->x,
                                  .y = args->y,
                                  .begins = args->begins};
    skeleton_work_vertices_drag_put(&(SkeletonWorkCfg){
        .state = args->state, .owns = args->owns, .x = args->x, .y = args->y, .written = args->written});
    skeleton_act_vertices_each(&(SkeletonActCfg){.state = args->state, .key = args->key, .read_vertex_read = &read});
    return read.found;
}

unsigned long long skeleton_act_vertices_pressed_called(const SkeletonActCfg *args)
{
    unsigned int slot = REDDO2D_NONE;
    unsigned int vertex = REDDO2D_NONE;
    const int several = skeleton_read_picks_several(&(SkeletonReadCfg){.state = args->state});
    // the vertices of one attachment alone take a press first
    if (several && (args->args->at == 0u))
    {
        return 0ULL;
    }
    skeleton_work_vertices_nearest(&(SkeletonWorkCfg){.state = args->state,
                                                      .args = args->args,
                                                      .own_i32 = args->args->at == 0u,
                                                      .slot_out = &slot,
                                                      .vertex_out = &vertex});
    if ((vertex == REDDO2D_NONE) || (vertex >= REDDO2D_EDIT_VERTICES))
    {
        return 0ULL;
    }
    if ((args->args->at != 0u) &&
        (args->args->adds ||
         (several && skeleton_read_slot_picked(&(SkeletonReadCfg){.state = args->state, .slot = slot}))))
    {
        // the view puts the attachment into the selection, or drags the whole selection
        return skeleton_work_slot_line(&(SkeletonWorkCfg){.state = args->state, .slot = slot});
    }
    skeleton_edit_vertices_shaped(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .slot_u32 = slot});
    if (args->args->adds && args->args->flips &&
        skeleton_work_soft_out(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .vertex = vertex}))
    {
        return skeleton_act_vertices_grabbed(&(SkeletonActCfg){.state = args->state,
                                                               .owns = args->owns,
                                                               .key = args->args->key,
                                                               .x = args->args->x,
                                                               .y = args->args->y,
                                                               .begins = 0,
                                                               .written = 0});
    }
    unsigned long long *const word = &args->owns->shape->vertex_picks[vertex / 64u];
    const unsigned long long bit = 1ULL << (vertex % 64u);
    const int picked = (*word & bit) != 0ULL;
    if (!args->args->adds && !picked)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->shape->vertex_picks, .val = 0,
                   .bytes = EMBED_SIZEOF(args->owns->shape->vertex_picks));
    }
    *word = args->args->adds ? (*word ^ bit) : (*word | bit);
    skeleton_call_order_followed(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
    return skeleton_act_vertices_grabbed(&(SkeletonActCfg){.state = args->state,
                                                           .owns = args->owns,
                                                           .key = args->args->key,
                                                           .x = args->args->x,
                                                           .y = args->args->y,
                                                           .begins = !args->args->adds,
                                                           .written = 0});
}

int skeleton_act_vertices_tooled_called(const SkeletonActCfg *args)
{
    // an attachment takes no shear, and a press of the Pose tool in empty space begins a box
    if ((args->owns->shape->shape == 0u) || (args->state->tools->tool >= REDDO2D_TOOL_SHEAR))
    {
        return 0;
    }
    float x = args->args->x;
    float y = args->args->y;
    skeleton_read_handle_placed(&(SkeletonReadCfg){.state = args->state, .x_out = &x, .y_out = &y});
    (void)skeleton_act_vertices_grabbed(&(SkeletonActCfg){
        .state = args->state, .owns = args->owns, .key = args->args->key, .x = x, .y = y, .begins = 1, .written = 0});
    args->owns->vertex_drag->tooled = args->owns->vertex_drag->held;
    args->owns->vertex_drag->grip = args->args->grip;
    return args->owns->vertex_drag->held || skeleton_read_region_held(&(SkeletonReadCfg){.state = args->state});
}

void skeleton_act_editor_vertices_grabbed(const SkeletonActCfg *args)
{
    (void)skeleton_act_vertices_grabbed(&(SkeletonActCfg){.state = args->state,
                                                          .owns = args->owns,
                                                          .key = args->key,
                                                          .x = args->x,
                                                          .y = args->y,
                                                          .begins = 1,
                                                          .written = 1});
}

void skeleton_act_vertices_shaped_called(const SkeletonActCfg *args)
{
    // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
    R2dSkeletonVertexRead read = {.called = skeleton_edit_vertices_row_shaped_used,
                                  .call = &(SkeletonEditCfg){.state = args->state, .owns = args->owns},
                                  .line = (unsigned int)args->args->line};
    skeleton_act_vertices_each(
        &(SkeletonActCfg){.state = args->state, .key = args->args->key, .read_vertex_read = &read});
}

void skeleton_act_weights_table_read(const SkeletonActCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    R2dTextMarks marks;
    args->owns->weights->serial = r2d_text_marks(editor->key, &marks) ? marks.serial : 0ULL;
    args->owns->weights->shape = args->state->shape->shape;
    args->owns->weights->ready = 0;
    skeleton_work_weights_others_emptied(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    args->owns->weights_others->common = ~0ULL;
    skeleton_read_weights_slots_read(
        &(SkeletonReadCfg){.state = args->state, .slots = args->owns->weights_others->picked});
    if (args->state->shape->shape != 0u)
    {
        R2dSkeletonVertexRead read = {.called = skeleton_call_weights_text_read_used,
                                      .call = &(SkeletonCallCfg){.state = args->state, .owns = args->owns}};
        skeleton_act_vertices_each(
            &(SkeletonActCfg){.state = args->state, .key = editor->key, .read_vertex_read = &read});
    }
    args->owns->weights_table->bones = args->owns->weights->ready ? args->owns->weights_table->bones : 0u;
}

int skeleton_act_weights_followed(const SkeletonActCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    R2dTextMarks marks;
    unsigned long long slots[R2D_SKELETON_SLOT_WORDS];
    skeleton_read_weights_slots_read(&(SkeletonReadCfg){.state = args->state, .slots = slots});
    const int same = EMBED_CALL(memor.cmp, MemoriaCfg, .src = slots, .other = args->owns->weights_others->picked,
                                .bytes = EMBED_SIZEOF(slots)) == 0;
    if (!args->state->panes->pane[R2D_SKELETON_PANE_WEIGHTS].open || !r2d_text_marks(editor->key, &marks) ||
        ((marks.serial == args->owns->weights->serial) && (args->state->shape->shape == args->owns->weights->shape) &&
         same))
    {
        return 0;
    }
    skeleton_act_weights_table_read(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
    // a change of the text reads the table while the selection settles, and thus only this read takes vertices out
    if (!same)
    {
        skeleton_work_weights_vertices_kept(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    }
    return 1;
}

int skeleton_act_weights_changed(const SkeletonActCfg *args)
{
    const unsigned int action = args->state->weights_work->action;
    const int stroked = action == R2D_SKELETON_WEIGHTS_STROKE;
    const Reddo2dEditWeights *other = stroked ? args->state->weights_stroked->made : args->state->weights_copied;
    const Reddo2dEditMesh *other_mesh = EMBED_NULL;
    if (action == R2D_SKELETON_WEIGHTS_WELD)
    {
        const unsigned int at = EMBED_CALL(reddo2d_weights_tool.attached, Reddo2dWeightsToolCfg,
                                           .pose_read = args->pose, .slot = args->state->weights_work->slot);
        // the mesh and the vertices of the change take the other attachment until the put writes them
        if ((at == REDDO2D_NONE) ||
            !skeleton_call_weights_read(&(SkeletonCallCfg){.state = args->state,
                                                           .pose = args->pose,
                                                           .slot_u32 = args->state->weights_work->slot,
                                                           .at = at,
                                                           .mesh_out = args->owns->mesh_made,
                                                           .set_out = args->owns->weights_set_made,
                                                           .weights = args->owns->weights_other}))
        {
            return 0;
        }
        other = args->owns->weights_other;
        other_mesh = (args->pose->skeleton->attachments[at].type == REDDO2D_ATTACHMENT_MESH) ? args->owns->mesh_made
                                                                                             : EMBED_NULL;
    }
    return EMBED_CALL(r2d_skeleton_weight_act.changed, R2dSkeletonWeightActCfg, .work_read = args->state->weights_work,
                      .pose_read = args->pose, .vertices_read = args->set_read, .vertices_out = args->made_out,
                      .mesh_read = args->mesh, .mesh_out = args->mesh_made,
                      .locked = args->state->weights_table->locked, .bone_picks = args->state->weights->picks,
                      .vertex_picks = skeleton_read_weights_vertices(&(SkeletonReadCfg){.state = args->state}),
                      // the slider of the bones is from 1 to 7
                      .most = (unsigned int)args->state->weights->sliders[0], .least = args->state->weights->sliders[1],
                      .bound_read = args->state->weights->bound, .other_read = other, .other_mesh_read = other_mesh,
                      .weld = args->state->weights->weld, .welds_out = &(*args->owns->weights_welds),
                      .names = args->owns->weights_copied_names, .copied_picks_read = args->state->weights_copied_picks,
                      .made_out = args->owns->weights_made, .room_out = args->owns->weights_other,
                      .owner = g_skeleton_owner);
}

int skeleton_act_weights_mesh_changed_used(const void *call, const Reddo2dEditCfg *edits)
{
    SkeletonActCfg own = *(const SkeletonActCfg *)call;
    own.pose = edits->pose_read;
    own.set_read = &edits->mesh_read->set;
    own.mesh = edits->mesh_read;
    own.made_out = EMBED_NULL;
    own.mesh_made = edits->mesh_out;
    return skeleton_act_weights_changed(&own);
}

void skeleton_act_weights_vertices_changed(const SkeletonActCfg *args)
{
    R2dSkeletonVertexRead *const read = (R2dSkeletonVertexRead *)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = args->skeleton});
    if (pose == EMBED_NULL)
    {
        return;
    }
    const unsigned int slot = args->state->shape->shape - 1u;
    const unsigned int at =
        EMBED_CALL(reddo2d_weights_tool.attached, Reddo2dWeightsToolCfg, .pose_read = pose, .slot = slot);
    if ((at != REDDO2D_NONE) &&
        EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose, .slot = slot,
                   .vertices_out = args->owns->weights_set) &&
        skeleton_act_weights_changed(&(SkeletonActCfg){.state = args->state,
                                                       .owns = args->owns,
                                                       .pose = pose,
                                                       .set_read = args->owns->weights_set,
                                                       .mesh = EMBED_NULL,
                                                       .made_out = args->owns->weights_set_made,
                                                       .mesh_made = EMBED_NULL}))
    {
        // each vertex keeps its place
        for (unsigned int vertex = 0u; vertex < args->owns->weights_set->vertices; vertex += 1u)
        {
            args->owns->paths_sources[vertex] = vertex;
        }
        const Reddo2dEditCfg change = {.skeleton_read = args->skeleton,
                                       .pose_read = pose,
                                       .attachment = at,
                                       .vertices_from_read = args->owns->weights_set,
                                       .vertices_read = args->owns->weights_set_made,
                                       .sources_read = args->owns->paths_sources};
        EMBED_CALL(r2d_skeleton_vertex_text.carried, R2dSkeletonVertexTextCfg, .read_out = read,
                   .values_read = &change);
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

void skeleton_act_weights_vertices_changed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonActCfg own = *(const SkeletonActCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_act_weights_vertices_changed(&own);
}

int skeleton_act_weights_kept(const SkeletonActCfg *args)
{
    return EMBED_CALL(r2d_skeleton_weight_act.kept, R2dSkeletonWeightActCfg, .pose_read = args->pose,
                      .mesh_read = args->from_edit_mesh, .mesh_out = args->mesh_out,
                      .mesh_room = args->owns->weights_kept, .made_out = args->owns->weights_made,
                      .room_out = args->owns->weights_other, .owner = g_skeleton_owner);
}

// the bits of the edge loop under the press on the mesh of the lead into `picks`: 1 where the press is on an edge
static int weights_loop_found(const SkeletonActCfg *args, unsigned long long *picks)
{
    // the read gives the mesh of the selection
    skeleton_act_weights_table_read(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
    float image[2] = {0.0f, 0.0f};
    const float scale =
        (args->owns->weights->ready && args->owns->weights->mesh)
            ? EMBED_CALL(reddo2d_mesh_place.imaged, Reddo2dMeshPlaceCfg, .mesh_read = args->owns->mesh_text,
                         .x = args->press_editor_cfg->x, .y = args->press_editor_cfg->y, .place_out = image)
            : 0.0f;
    return (scale != 0.0f) &&
           EMBED_CALL(reddo2d_edit_mesh.edge_picked, Reddo2dEditCfg, .mesh_read = args->owns->mesh_text, .x = image[0],
                      .y = image[1], .grip = args->press_editor_cfg->grip * scale, .picks_out = picks,
                      .options = REDDO2D_MESH_LOOP);
}

int skeleton_act_weights_loop_picked(const SkeletonActCfg *args)
{
    const unsigned int shape = args->owns->shape->shape;
    const unsigned long long bones = args->owns->weights->picks;
    const unsigned int count = args->state->weights_others->count;
    unsigned int slots[R2D_SKELETON_WEIGHTS_MESHES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = slots, .src = args->state->weights_others->slot,
               .bytes = EMBED_SIZEOF(slots));
    unsigned long long picks[REDDO2D_EDIT_VERTEX_WORDS] = {0ULL};
    unsigned int slot = shape - 1u;
    int found = weights_loop_found(args, picks);
    // an edge of another attachment of the selection takes the press where the lead has none there
    for (unsigned int other = 0u; !found && (other < count); other += 1u)
    {
        args->owns->shape->shape = slots[other] + 1u;
        found = weights_loop_found(args, picks);
        slot = found ? slots[other] : slot;
    }
    if (args->owns->shape->shape != shape)
    {
        args->owns->shape->shape = shape;
        skeleton_act_weights_table_read(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
        args->owns->weights->picks = bones;
    }
    if (!found)
    {
        return 0;
    }
    if (!args->state->weights_tool->adds)
    {
        skeleton_edit_paths_picks_put(
            &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .vertex = REDDO2D_NONE});
    }
    unsigned long long *const own =
        (slot == (shape - 1u)) ? args->owns->shape->vertex_picks
                               : skeleton_work_weights_vertices(
                                     &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .slot = slot});
    for (unsigned int word = 0u; (own != EMBED_NULL) && (word < REDDO2D_EDIT_VERTEX_WORDS); word += 1u)
    {
        own[word] |= picks[word];
    }
    skeleton_call_order_followed(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
    return 1;
}

void skeleton_act_weights_turned(const SkeletonActCfg *args)
{
    args->owns->weights->mode = R2D_SKELETON_WEIGHTS_IDLE;
    args->owns->weights->options = R2D_SKELETON_WEIGHTS_NONE;
    args->owns->weights->slider = 0u;
    if (args->opens)
    {
        skeleton_act_weights_table_read(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
    }
    else
    {
        skeleton_work_weights_others_emptied(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    }
}
