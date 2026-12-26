// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_step_mesh.c: the changes of the vertices, the meshes and their weights
#include "skeleton_step.h"

// the most of each setting, in the order of R2D_SKELETON_TRACE_*
static const unsigned int s_trace_most[R2D_SKELETON_TRACE_SETTINGS] = {100u, 100u, 100u, 255u, 32u};

unsigned int skeleton_step_mesh_linked_called(const SkeletonStepCfg *args)
{
    const unsigned int offered = skeleton_read_mesh_offered(&(SkeletonReadCfg){.state = args->state});
    if ((offered != R2D_SKELETON_MESH_ON) && (offered != R2D_SKELETON_MESH_LINKED))
    {
        return 0u;
    }
    R2dSkeletonChangeAttachment read = {.type = REDDO2D_ATTACHMENT_LINKEDMESH,
                                        .line = args->state->tree->tree[args->state->picked->attachment_row].line};
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->args->key, .use = r2d_skeleton_change.attachment, .context = &read, .run = &read.run});
    const unsigned int line =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->args->key, .run = &read.run});
    if (line != 0u)
    {
        // the rows take their new lines before the next bake. The linked mesh is the pick of the tree and the selection
        // of the viewport
        job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
        const unsigned int row = skeleton_call_tree_row_lined(&(SkeletonCallCfg){
            .state = args->state, .kinds = R2D_SKELETON_TREE_KIND(REDDO2D_TREE_ATTACHMENT), .line_u64 = line});
        job_ring_run(args->state->jobs->ring, args->state->jobs->tree_picked, &(R2dSkeletonEditorCfg){.at = row});
        skeleton_act_vertices_shaped_called(
            &(SkeletonActCfg){.state = args->state,
                              .own_ghosts = args->own_ghosts,
                              .own_physics = args->own_physics,
                              .own_shape = args->own_shape,
                              .own_wires = args->own_wires,
                              .args = &(R2dSkeletonEditorCfg){.key = args->args->key, .line = line}});
    }
    return line;
}

unsigned int skeleton_step_mesh_turned_called(const SkeletonStepCfg *args)
{
    const unsigned int offered = skeleton_read_mesh_offered(&(SkeletonReadCfg){.state = args->state});
    // a linked mesh takes the vertices of its parent, and so it does not become a region
    if ((offered != R2D_SKELETON_MESH_OFF) && (offered != R2D_SKELETON_MESH_ON))
    {
        return 0u;
    }
    MeshRead read = {.line = args->state->tree->tree[args->state->picked->attachment_row].line};
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->args->key,
        .use = skeleton_text_use,
        .context =
            &(SkeletonTextUse){skeleton_call_mesh_change_made_used,
                               &(SkeletonCallCfg){.state = args->state, .own_physics = args->own_physics}, &read},
        .run = &read.run});
    const unsigned int line =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->args->key, .run = &read.run});
    if (line != 0u)
    {
        // The rows take their new lines and Mesh its new state before the next bake. A new mesh is the selection of the
        // viewport, and a region is not
        job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
        skeleton_act_vertices_shaped_called(
            &(SkeletonActCfg){.state = args->state,
                              .own_ghosts = args->own_ghosts,
                              .own_physics = args->own_physics,
                              .own_shape = args->own_shape,
                              .own_wires = args->own_wires,
                              .args = &(R2dSkeletonEditorCfg){.key = args->args->key, .line = line}});
    }
    return line;
}

void skeleton_step_mesh_reviewed(const SkeletonStepCfg *args)
{
    skeleton_work_mesh_places_put(&(SkeletonWorkCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit});
    // the pose bake reads the text again as the viewport now shows it, or goes where the store has the frame
    job_ring_run(args->state->jobs->ring, args->state->jobs->changes_cleared, NULL);
    job_ring_run(args->state->jobs->ring, args->state->jobs->frame_read, NULL);
}

void skeleton_step_mesh_ended(const SkeletonStepCfg *args)
{
    skeleton_work_mesh_dropped(&(SkeletonWorkCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit});
    job_ring_run(args->state->jobs->ring, args->state->jobs->changes_cleared, NULL);
    job_ring_run(args->state->jobs->ring, args->state->jobs->frame_read, NULL);
}

int skeleton_step_mesh_left(const SkeletonStepCfg *args)
{
    // a press on another row, a move of the cursor and animate mode each end the edit mode
    const int left =
        args->own_mesh_edit->on && (skeleton_read_mesh_editing(&(SkeletonReadCfg){.state = args->state}) == 0u);
    if (left)
    {
        skeleton_step_mesh_ended(&(SkeletonStepCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit});
    }
    return left;
}

void skeleton_step_mesh_edited_called(const SkeletonStepCfg *args)
{
    SkeletonMeshEdit *const edit = args->own_mesh_edit;
    if (edit->on)
    {
        skeleton_step_mesh_ended(&(SkeletonStepCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit});
        return;
    }
    const SkeletonEditor *const editor = args->state->editor;
    if (skeleton_read_mesh_offered(&(SkeletonReadCfg){.state = args->state}) != R2D_SKELETON_MESH_ON)
    {
        return;
    }
    MeshEditRead read = {.line = args->state->tree->tree[args->state->picked->attachment_row].line};
    skeleton_text_used(
        &(SkeletonTextCfg){.key = editor->key,
                           .use = skeleton_text_use,
                           .context = &(SkeletonTextUse){skeleton_call_mesh_begun_used,
                                                         &(SkeletonCallCfg){.state = args->state,
                                                                            .own_physics = args->own_physics,
                                                                            .own_mesh_edit = args->own_mesh_edit},
                                                         &read}});
    if (!read.done)
    {
        return;
    }
    skeleton_work_mesh_tools_ended(&(SkeletonWorkCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit});
    edit->on = 1;
    edit->own = 0;
    edit->tool = R2D_SKELETON_MESH_MODIFY;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = edit->picks, .val = 0, .bytes = sizeof(edit->picks));
    // the bits of the viewport can name vertices that an edit deletes
    (void)skeleton_edit_vertices_emptied_called(
        &(SkeletonEditCfg){.state = args->state, .own_shape = args->own_shape, .args = args->args});
    skeleton_step_mesh_reviewed(&(SkeletonStepCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit});
}

void skeleton_step_mesh_drawing_put(const SkeletonStepCfg *args)
{
    skeleton_work_mesh_tools_ended(&(SkeletonWorkCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit});
    args->own_mesh_edit->drawing = args->drawing;
    skeleton_work_mesh_picks_put(
        &(SkeletonWorkCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit, .vertex = REDDO2D_NONE});
    skeleton_step_mesh_reviewed(&(SkeletonStepCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit});
}

int skeleton_step_mesh_drawn_closed(const SkeletonStepCfg *args)
{
    SkeletonMeshEdit *const edit = args->own_mesh_edit;
    const Reddo2dEditCfg edits = {.places_read = edit->drawn, .count = edit->drawn_count};
    if (!skeleton_act_mesh_changed(&(SkeletonActCfg){.state = args->state,
                                                     .own_mesh_made = args->own_mesh_made,
                                                     .own_mesh_text = args->own_mesh_text,
                                                     .own_physics = args->own_physics,
                                                     .own_mesh_edit = args->own_mesh_edit,
                                                     .own_tree = args->own_tree,
                                                     .own_weights_kept = args->own_weights_kept,
                                                     .own_weights_made = args->own_weights_made,
                                                     .own_weights_other = args->own_weights_other,
                                                     .change_out = reddo2d_edit_mesh.drawn,
                                                     .args_read = &edits,
                                                     .drag = VIEW_DRAG_NONE}))
    {
        return 0;
    }
    skeleton_step_mesh_drawing_put(
        &(SkeletonStepCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit, .drawing = 0});
    return 1;
}

int skeleton_step_mesh_picked_called(const SkeletonStepCfg *args)
{
    SkeletonMeshEdit *const edit = args->own_mesh_edit;
    if ((skeleton_read_mesh_editing(&(SkeletonReadCfg){.state = args->state}) == 0u) ||
        (args->args->at >= R2D_SKELETON_MESH_WORDS))
    {
        return 0;
    }
    if (args->args->at >= R2D_SKELETON_MESH_TOOLS)
    {
        edit->options ^= 1u << (args->args->at - R2D_SKELETON_MESH_TOOLS);
        skeleton_step_mesh_reviewed(&(SkeletonStepCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit});
        return 0;
    }
    const int traces = args->args->at == R2D_SKELETON_MESH_TRACE;
    // each other tool closes the settings of Trace
    edit->tracing = edit->tracing && traces;
    if (args->args->at == R2D_SKELETON_MESH_NEW)
    {
        // a press on New while it is on closes the hull, and a hull with too few vertices goes
        if (edit->drawing && (edit->drawn_count >= MESH_HULL))
        {
            return skeleton_step_mesh_drawn_closed(&(SkeletonStepCfg){.state = args->state,
                                                                      .own_mesh_made = args->own_mesh_made,
                                                                      .own_mesh_text = args->own_mesh_text,
                                                                      .own_physics = args->own_physics,
                                                                      .own_mesh_edit = args->own_mesh_edit,
                                                                      .own_tree = args->own_tree,
                                                                      .own_weights_kept = args->own_weights_kept,
                                                                      .own_weights_made = args->own_weights_made,
                                                                      .own_weights_other = args->own_weights_other});
        }
        skeleton_step_mesh_drawing_put(
            &(SkeletonStepCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit, .drawing = !edit->drawing});
        return 0;
    }
    if (edit->drawing)
    {
        skeleton_step_mesh_drawing_put(
            &(SkeletonStepCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit, .drawing = 0});
    }
    if (args->args->at <= R2D_SKELETON_MESH_DELETE)
    {
        edit->tool = args->args->at;
        return 0;
    }
    if (traces)
    {
        return skeleton_step_mesh_trace_turned(&(SkeletonStepCfg){.state = args->state,
                                                                  .own_mesh_made = args->own_mesh_made,
                                                                  .own_mesh_text = args->own_mesh_text,
                                                                  .own_physics = args->own_physics,
                                                                  .own_mesh_edit = args->own_mesh_edit,
                                                                  .own_tree = args->own_tree,
                                                                  .own_viewport = args->own_viewport,
                                                                  .own_weights_kept = args->own_weights_kept,
                                                                  .own_weights_made = args->own_weights_made,
                                                                  .own_weights_other = args->own_weights_other});
    }
    const Reddo2dEditCfg none = {.mesh_read = NULL};
    const int changed = skeleton_act_mesh_changed(
        &(SkeletonActCfg){.state = args->state,
                          .own_mesh_made = args->own_mesh_made,
                          .own_mesh_text = args->own_mesh_text,
                          .own_physics = args->own_physics,
                          .own_mesh_edit = args->own_mesh_edit,
                          .own_tree = args->own_tree,
                          .own_weights_kept = args->own_weights_kept,
                          .own_weights_made = args->own_weights_made,
                          .own_weights_other = args->own_weights_other,
                          .change_out = (args->args->at == R2D_SKELETON_MESH_RESET) ? reddo2d_edit_mesh.cornered
                                                                                    : reddo2d_edit_mesh.generated,
                          .args_read = &none,
                          .drag = VIEW_DRAG_NONE});
    if (changed)
    {
        skeleton_work_mesh_picks_put(
            &(SkeletonWorkCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit, .vertex = REDDO2D_NONE});
    }
    return changed;
}

int skeleton_step_mesh_vertices_deleted(const SkeletonStepCfg *args)
{
    if ((args->vertex != REDDO2D_NONE) &&
        !skeleton_read_mesh_picked(&(SkeletonReadCfg){.state = args->state, .vertex = args->vertex}))
    {
        skeleton_work_mesh_picks_put(
            &(SkeletonWorkCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit, .vertex = args->vertex});
    }
    const Reddo2dEditCfg edits = {.vertex_picks = args->own_mesh_edit->picks};
    const int deleted = skeleton_act_mesh_changed(&(SkeletonActCfg){.state = args->state,
                                                                    .own_mesh_made = args->own_mesh_made,
                                                                    .own_mesh_text = args->own_mesh_text,
                                                                    .own_physics = args->own_physics,
                                                                    .own_mesh_edit = args->own_mesh_edit,
                                                                    .own_tree = args->own_tree,
                                                                    .own_weights_kept = args->own_weights_kept,
                                                                    .own_weights_made = args->own_weights_made,
                                                                    .own_weights_other = args->own_weights_other,
                                                                    .change_out = reddo2d_edit_mesh.vertices_deleted,
                                                                    .args_read = &edits,
                                                                    .drag = VIEW_DRAG_NONE});
    if (deleted)
    {
        skeleton_work_mesh_picks_put(
            &(SkeletonWorkCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit, .vertex = REDDO2D_NONE});
    }
    return deleted;
}

unsigned int skeleton_step_mesh_drawn_pressed(const SkeletonStepCfg *args)
{
    SkeletonMeshEdit *const edit = args->own_mesh_edit;
    const unsigned int found =
        EMBED_CALL(reddo2d_mesh_place.nearest, Reddo2dMeshPlaceCfg, .places_read = edit->drawn_places,
                   .count = edit->drawn_count, .x = args->args->x, .y = args->args->y, .grip = args->args->grip);
    // a double press deletes the vertex, and the first press of it on the first vertex closes the hull before
    if ((found == 0u) && (edit->drawn_count >= MESH_HULL))
    {
        return skeleton_step_mesh_drawn_closed(&(SkeletonStepCfg){.state = args->state,
                                                                  .own_mesh_made = args->own_mesh_made,
                                                                  .own_mesh_text = args->own_mesh_text,
                                                                  .own_physics = args->own_physics,
                                                                  .own_mesh_edit = args->own_mesh_edit,
                                                                  .own_tree = args->own_tree,
                                                                  .own_weights_kept = args->own_weights_kept,
                                                                  .own_weights_made = args->own_weights_made,
                                                                  .own_weights_other = args->own_weights_other})
                   ? R2D_SKELETON_PATH_EDITED
                   : R2D_SKELETON_PATH_REFUSED;
    }
    if ((found != REDDO2D_NONE) && (args->args->at >= 2u))
    {
        const size_t rest = 2u * (size_t)(edit->drawn_count - found - 1u) * sizeof(float);
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &edit->drawn[2u * found], .src = &edit->drawn[2u * (found + 1u)],
                   .bytes = rest);
        edit->drawn_count -= 1u;
        skeleton_work_mesh_drawn_placed(&(SkeletonWorkCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit});
        return R2D_SKELETON_PATH_PICKED;
    }
    if ((found == REDDO2D_NONE) && (edit->drawn_count >= REDDO2D_EDIT_VERTICES))
    {
        return R2D_SKELETON_PATH_REFUSED;
    }
    edit->vertex = (found != REDDO2D_NONE) ? found : edit->drawn_count;
    if (found == REDDO2D_NONE)
    {
        edit->drawn_count += 1u;
        skeleton_work_mesh_drawn_put(&(SkeletonWorkCfg){
            .state = args->state, .own_mesh_edit = args->own_mesh_edit, .vertex = edit->vertex, .image = args->image});
    }
    edit->drag = SKELETON_MESH_DRAG_NEW;
    return R2D_SKELETON_PATH_PICKED;
}

unsigned int skeleton_step_mesh_vertex_pressed(const SkeletonStepCfg *args)
{
    SkeletonMeshEdit *const edit = args->own_mesh_edit;
    if (args->args->adds)
    {
        edit->picks[args->vertex / 64u] ^= 1ULL << (args->vertex % 64u);
        return R2D_SKELETON_PATH_PICKED;
    }
    if ((edit->tool == R2D_SKELETON_MESH_DELETE) || (args->args->at >= 2u))
    {
        return skeleton_step_mesh_vertices_deleted(&(SkeletonStepCfg){.state = args->state,
                                                                      .own_mesh_made = args->own_mesh_made,
                                                                      .own_mesh_text = args->own_mesh_text,
                                                                      .own_physics = args->own_physics,
                                                                      .own_mesh_edit = args->own_mesh_edit,
                                                                      .own_tree = args->own_tree,
                                                                      .own_weights_kept = args->own_weights_kept,
                                                                      .own_weights_made = args->own_weights_made,
                                                                      .own_weights_other = args->own_weights_other,
                                                                      .vertex = args->vertex})
                   ? R2D_SKELETON_PATH_EDITED
                   : R2D_SKELETON_PATH_REFUSED;
    }
    const int creates = edit->tool == R2D_SKELETON_MESH_CREATE;
    if (creates || !skeleton_read_mesh_picked(&(SkeletonReadCfg){.state = args->state, .vertex = args->vertex}))
    {
        skeleton_work_mesh_picks_put(
            &(SkeletonWorkCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit, .vertex = args->vertex});
    }
    edit->vertex = args->vertex;
    skeleton_work_mesh_drag_begun(
        &(SkeletonWorkCfg){.state = args->state,
                           .own_mesh_edit = args->own_mesh_edit,
                           .args = args->args,
                           .image = args->image,
                           .drag = creates ? SKELETON_MESH_DRAG_EDGE : SKELETON_MESH_DRAG_MOVE,
                           .written = 0});
    return R2D_SKELETON_PATH_PICKED;
}

unsigned int skeleton_step_mesh_pressed_called(const SkeletonStepCfg *args)
{
    SkeletonMeshEdit *const edit = args->own_mesh_edit;
    if (skeleton_read_mesh_editing(&(SkeletonReadCfg){.state = args->state}) == 0u)
    {
        return R2D_SKELETON_PATH_PASSED;
    }
    float image[2] = {0.0f, 0.0f};
    const float scale = skeleton_read_mesh_image_at(&(SkeletonReadCfg){
        .state = args->state, .mesh = &edit->mesh, .x = args->args->x, .y = args->args->y, .image_out = image});
    edit->grip = args->args->grip * scale;
    if (edit->drawing)
    {
        return skeleton_step_mesh_drawn_pressed(&(SkeletonStepCfg){.state = args->state,
                                                                   .own_mesh_made = args->own_mesh_made,
                                                                   .own_mesh_text = args->own_mesh_text,
                                                                   .own_physics = args->own_physics,
                                                                   .own_mesh_edit = args->own_mesh_edit,
                                                                   .own_tree = args->own_tree,
                                                                   .own_weights_kept = args->own_weights_kept,
                                                                   .own_weights_made = args->own_weights_made,
                                                                   .own_weights_other = args->own_weights_other,
                                                                   .args = args->args,
                                                                   .image = image});
    }
    const int creates = (edit->tool == R2D_SKELETON_MESH_CREATE) && !args->args->adds;
    // Shift of Create takes no vertex
    const int free = creates && ((args->args->keep & REDDO2D_EDIT_ANGLE) != 0u);
    const unsigned int vertex = free ? REDDO2D_NONE
                                     : EMBED_CALL(reddo2d_mesh_place.nearest, Reddo2dMeshPlaceCfg,
                                                  .places_read = edit->places, .count = edit->mesh.set.vertices,
                                                  .x = args->args->x, .y = args->args->y, .grip = args->args->grip);
    if (vertex != REDDO2D_NONE)
    {
        return skeleton_step_mesh_vertex_pressed(&(SkeletonStepCfg){.state = args->state,
                                                                    .own_mesh_made = args->own_mesh_made,
                                                                    .own_mesh_text = args->own_mesh_text,
                                                                    .own_physics = args->own_physics,
                                                                    .own_mesh_edit = args->own_mesh_edit,
                                                                    .own_tree = args->own_tree,
                                                                    .own_weights_kept = args->own_weights_kept,
                                                                    .own_weights_made = args->own_weights_made,
                                                                    .own_weights_other = args->own_weights_other,
                                                                    .args = args->args,
                                                                    .vertex = vertex,
                                                                    .image = image});
    }
    if (creates)
    {
        unsigned int made = REDDO2D_NONE;
        const Reddo2dEditCfg change = {.x = image[0], .y = image[1], .grip = edit->grip, .lines_out = &made};
        if (!skeleton_act_mesh_changed(&(SkeletonActCfg){.state = args->state,
                                                         .own_mesh_made = args->own_mesh_made,
                                                         .own_mesh_text = args->own_mesh_text,
                                                         .own_physics = args->own_physics,
                                                         .own_mesh_edit = args->own_mesh_edit,
                                                         .own_tree = args->own_tree,
                                                         .own_weights_kept = args->own_weights_kept,
                                                         .own_weights_made = args->own_weights_made,
                                                         .own_weights_other = args->own_weights_other,
                                                         .change_out = reddo2d_edit_mesh.vertex_made,
                                                         .args_read = &change,
                                                         .drag = VIEW_DRAG_BEGUN}))
        {
            return R2D_SKELETON_PATH_REFUSED;
        }
        skeleton_work_mesh_picks_put(
            &(SkeletonWorkCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit, .vertex = made});
        edit->vertex = made;
        skeleton_work_mesh_drag_begun(&(SkeletonWorkCfg){.state = args->state,
                                                         .own_mesh_edit = args->own_mesh_edit,
                                                         .args = args->args,
                                                         .image = image,
                                                         .drag = SKELETON_MESH_DRAG_EDGE,
                                                         .written = 1});
        return R2D_SKELETON_PATH_EDITED;
    }
    const unsigned int edge = ((edit->tool == R2D_SKELETON_MESH_DELETE) && !args->args->adds)
                                  ? EMBED_CALL(reddo2d_edit_mesh.edge_found, Reddo2dEditCfg, .mesh_read = &edit->mesh,
                                               .x = image[0], .y = image[1], .grip = edit->grip)
                                  : REDDO2D_NONE;
    if (edge != REDDO2D_NONE)
    {
        const Reddo2dEditCfg change = {.edge = edge};
        const int goes = skeleton_act_mesh_changed(&(SkeletonActCfg){.state = args->state,
                                                                     .own_mesh_made = args->own_mesh_made,
                                                                     .own_mesh_text = args->own_mesh_text,
                                                                     .own_physics = args->own_physics,
                                                                     .own_mesh_edit = args->own_mesh_edit,
                                                                     .own_tree = args->own_tree,
                                                                     .own_weights_kept = args->own_weights_kept,
                                                                     .own_weights_made = args->own_weights_made,
                                                                     .own_weights_other = args->own_weights_other,
                                                                     .change_out = reddo2d_edit_mesh.edge_deleted,
                                                                     .args_read = &change,
                                                                     .drag = VIEW_DRAG_NONE}) != 0;
        if (!goes)
        {
            skeleton_call_toasted(
                &(SkeletonCallCfg){.state = args->state,
                                   .own_toast = args->own_toast,
                                   .toast = &(R2dSkeletonToast){.action = "Delete", .things = {"Edges", NULL}}});
        }
        return goes ? R2D_SKELETON_PATH_EDITED : R2D_SKELETON_PATH_REFUSED;
    }
    return skeleton_work_mesh_edge_pressed(&(SkeletonWorkCfg){
        .state = args->state, .own_mesh_edit = args->own_mesh_edit, .args = args->args, .image = image});
}

int skeleton_step_mesh_dragged(const SkeletonStepCfg *args)
{
    SkeletonMeshEdit *const edit = args->own_mesh_edit;
    const Reddo2dEditMesh *const mesh = (edit->drag == SKELETON_MESH_DRAG_MOVE) ? &edit->begun : &edit->mesh;
    float image[2] = {0.0f, 0.0f};
    // the view gives the move of a setting of Trace as a share, and not as a place of the frame
    if ((edit->drag == SKELETON_MESH_DRAG_TRACE) ||
        (skeleton_read_mesh_image_at(&(SkeletonReadCfg){
             .state = args->state, .mesh = mesh, .x = args->x, .y = args->y, .image_out = image}) == 0.0f))
    {
        return 0;
    }
    if (edit->drag == SKELETON_MESH_DRAG_NEW)
    {
        skeleton_work_mesh_drawn_put(&(SkeletonWorkCfg){
            .state = args->state, .own_mesh_edit = args->own_mesh_edit, .vertex = edit->vertex, .image = image});
        return 1;
    }
    const float across = args->x - edit->press[0];
    const float down = args->y - edit->press[1];
    if (edit->drag == SKELETON_MESH_DRAG_EDGE)
    {
        // a hand that shakes inside the reach of the press makes no edge
        edit->moved = edit->moved || (((across * across) + (down * down)) > (args->grip * args->grip));
        skeleton_work_mesh_edge_followed(&(SkeletonWorkCfg){.state = args->state,
                                                            .own_mesh_edit = args->own_mesh_edit,
                                                            .x = args->x,
                                                            .y = args->y,
                                                            .grip = args->grip,
                                                            .keep = args->keep});
        return edit->moved;
    }
    // a move that stays at the press writes nothing until the drag writes once
    if (!edit->written && (across == 0.0f) && (down == 0.0f))
    {
        return 0;
    }
    const Reddo2dEditCfg edits = {
        .mesh_read = &edit->begun,
        .vertex_picks = edit->picks,
        .x = image[0] - edit->pressed[0],
        .y = image[1] - edit->pressed[1],
        .options = skeleton_read_mesh_flat(&(SkeletonReadCfg){.state = args->state}) ? 0u : REDDO2D_MESH_DEFORMED};
    const int taken =
        skeleton_act_mesh_changed(&(SkeletonActCfg){.state = args->state,
                                                    .own_mesh_made = args->own_mesh_made,
                                                    .own_mesh_text = args->own_mesh_text,
                                                    .own_physics = args->own_physics,
                                                    .own_mesh_edit = args->own_mesh_edit,
                                                    .own_tree = args->own_tree,
                                                    .own_weights_kept = args->own_weights_kept,
                                                    .own_weights_made = args->own_weights_made,
                                                    .own_weights_other = args->own_weights_other,
                                                    .change_out = reddo2d_edit_mesh.moved,
                                                    .args_read = &edits,
                                                    .drag = edit->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN});
    edit->written = edit->written || taken;
    return taken;
}

void skeleton_step_mesh_shown(const SkeletonStepCfg *args)
{
    const SkeletonMeshEdit *const edit = args->own_mesh_edit;
    *args->shown_out =
        (R2dSkeletonMeshShown){.editing = skeleton_read_mesh_editing(&(SkeletonReadCfg){.state = args->state})};
    if (args->shown_out->editing == 0u)
    {
        return;
    }
    args->shown_out->tool = edit->drawing ? R2D_SKELETON_MESH_NEW : edit->tool;
    args->shown_out->options = edit->options;
    args->shown_out->open = edit->drawing ? 1u : 0u;
    args->shown_out->places = edit->drawing ? edit->drawn_places : edit->places;
    args->shown_out->vertices = edit->drawing ? edit->drawn_count : edit->mesh.set.vertices;
    args->shown_out->hull = edit->drawing ? edit->drawn_count : edit->mesh.hull;
    args->shown_out->edge = edit->mesh.edge;
    args->shown_out->edges = edit->drawing ? 0u : edit->mesh.edges;
    args->shown_out->triangle = edit->mesh.triangle;
    args->shown_out->triangles = edit->drawing ? 0u : edit->mesh.triangles;
    args->shown_out->picks = edit->picks;
    args->shown_out->border = skeleton_act_mesh_borders(&(SkeletonActCfg){
        .state = args->state, .own_mesh_borders = args->own_mesh_borders, .count_out = &args->shown_out->borders});
    args->shown_out->shared =
        skeleton_work_wire_shared(&(SkeletonWorkCfg){.state = args->state, .attachment = edit->mesh.set.attachment});
    skeleton_step_mesh_trace_shown(
        &(SkeletonStepCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit, .shown_out = args->shown_out});
    if ((edit->drag == SKELETON_MESH_DRAG_EDGE) && edit->moved)
    {
        args->own_mesh_line[0] = edit->places[2u * edit->vertex];
        args->own_mesh_line[1] = edit->places[(2u * edit->vertex) + 1u];
        args->own_mesh_line[2] = edit->end[0];
        args->own_mesh_line[3] = edit->end[1];
        args->shown_out->line = args->own_mesh_line;
    }
}

int skeleton_step_mesh_trace_turned(const SkeletonStepCfg *args)
{
    args->own_mesh_edit->tracing = !args->own_mesh_edit->tracing;
    return args->own_mesh_edit->tracing &&
           skeleton_step_trace_made(&(SkeletonStepCfg){.state = args->state,
                                                       .own_mesh_made = args->own_mesh_made,
                                                       .own_mesh_text = args->own_mesh_text,
                                                       .own_physics = args->own_physics,
                                                       .own_mesh_edit = args->own_mesh_edit,
                                                       .own_tree = args->own_tree,
                                                       .own_viewport = args->own_viewport,
                                                       .own_weights_kept = args->own_weights_kept,
                                                       .own_weights_made = args->own_weights_made,
                                                       .own_weights_other = args->own_weights_other,
                                                       .drag = VIEW_DRAG_NONE});
}

int skeleton_step_mesh_traced_called(const SkeletonStepCfg *args)
{
    SkeletonMeshEdit *const edit = args->own_mesh_edit;
    if ((skeleton_read_mesh_editing(&(SkeletonReadCfg){.state = args->state}) == 0u) || !edit->tracing ||
        (args->args->at > R2D_SKELETON_TRACE_SETTINGS))
    {
        return 0;
    }
    if (args->args->at == R2D_SKELETON_TRACE_REFRESH)
    {
        edit->trace.seed += 1u;
        return skeleton_step_trace_made(&(SkeletonStepCfg){.state = args->state,
                                                           .own_mesh_made = args->own_mesh_made,
                                                           .own_mesh_text = args->own_mesh_text,
                                                           .own_physics = args->own_physics,
                                                           .own_mesh_edit = args->own_mesh_edit,
                                                           .own_tree = args->own_tree,
                                                           .own_viewport = args->own_viewport,
                                                           .own_weights_kept = args->own_weights_kept,
                                                           .own_weights_made = args->own_weights_made,
                                                           .own_weights_other = args->own_weights_other,
                                                           .drag = VIEW_DRAG_NONE});
    }
    edit->drag = SKELETON_MESH_DRAG_TRACE;
    edit->written = 0;
    edit->trace_held = args->args->at + 1u;
    return skeleton_step_mesh_valued_called(&(SkeletonStepCfg){.state = args->state,
                                                               .own_mesh_made = args->own_mesh_made,
                                                               .own_mesh_text = args->own_mesh_text,
                                                               .own_physics = args->own_physics,
                                                               .own_mesh_edit = args->own_mesh_edit,
                                                               .own_tree = args->own_tree,
                                                               .own_viewport = args->own_viewport,
                                                               .own_weights_kept = args->own_weights_kept,
                                                               .own_weights_made = args->own_weights_made,
                                                               .own_weights_other = args->own_weights_other,
                                                               .args = args->args});
}

int skeleton_step_mesh_valued_called(const SkeletonStepCfg *args)
{
    SkeletonMeshEdit *const edit = args->own_mesh_edit;
    if (edit->drag != SKELETON_MESH_DRAG_TRACE)
    {
        return 0;
    }
    const unsigned int at = edit->trace_held - 1u;
    unsigned int *const setting = skeleton_work_trace_setting(
        &(SkeletonWorkCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit, .at = at});
    // a share is from 0 to 1, and a setting is 255 at most
    const unsigned int value =
        (unsigned int)arith_round_f32(arith_clamp_f32(args->args->place, 0.0f, 1.0f) * (float)s_trace_most[at]);
    if (value == *setting)
    {
        return 0;
    }
    *setting = value;
    const int made =
        skeleton_step_trace_made(&(SkeletonStepCfg){.state = args->state,
                                                    .own_mesh_made = args->own_mesh_made,
                                                    .own_mesh_text = args->own_mesh_text,
                                                    .own_physics = args->own_physics,
                                                    .own_mesh_edit = args->own_mesh_edit,
                                                    .own_tree = args->own_tree,
                                                    .own_viewport = args->own_viewport,
                                                    .own_weights_kept = args->own_weights_kept,
                                                    .own_weights_made = args->own_weights_made,
                                                    .own_weights_other = args->own_weights_other,
                                                    .drag = edit->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN});
    edit->written = edit->written || made;
    return made;
}

void skeleton_step_mesh_trace_shown(const SkeletonStepCfg *args)
{
    args->shown_out->tracing = args->own_mesh_edit->tracing ? 1u : 0u;
    args->shown_out->trace_held =
        (args->own_mesh_edit->drag == SKELETON_MESH_DRAG_TRACE) ? args->own_mesh_edit->trace_held : 0u;
    for (unsigned int at = 0u; at < R2D_SKELETON_TRACE_SETTINGS; at += 1u)
    {
        args->shown_out->trace[at] = *skeleton_work_trace_setting(
            &(SkeletonWorkCfg){.state = args->state, .own_mesh_edit = args->own_mesh_edit, .at = at});
        args->shown_out->trace_most[at] = s_trace_most[at];
    }
}

void skeleton_step_soft_slid_called(const SkeletonStepCfg *args)
{
    if (args->args->at >= R2D_SKELETON_SOFT_SLIDERS)
    {
        return;
    }
    args->own_soft->slider = args->args->at + 1u;
    args->own_soft->sliders[args->args->at] = arith_clamp_f32(args->args->place, 0.0f, 1.0f);
}

int skeleton_step_paths_boxed(const SkeletonStepCfg *args)
{
    // A mesh with nothing beside it in the selection takes a box with each tool but the Pose tool and Create. The box
    // of those two selects bones
    const int meshed = skeleton_read_mesh_shaped(&(SkeletonReadCfg){.state = args->state}) &&
                       !skeleton_read_picks_several(&(SkeletonReadCfg){.state = args->state}) &&
                       (args->state->tools->tool < R2D_SKELETON_TOOL_POSE) &&
                       (skeleton_read_mesh_editing(&(SkeletonReadCfg){.state = args->state}) == 0u);
    if ((!args->own_shape->path_editing && !meshed &&
         !skeleton_read_weighing(&(SkeletonReadCfg){.state = args->state})) ||
        (args->own_shape->shape == 0u))
    {
        return 0;
    }
    // Ctrl and Alt take the vertices of the box out of the soft selection
    unsigned long long *const picks = args->own_picks->box_flips ? args->own_soft->out : args->own_shape->vertex_picks;
    if (!args->adds)
    {
        skeleton_edit_paths_picks_put(
            &(SkeletonEditCfg){.state = args->state, .own_shape = args->own_shape, .vertex = REDDO2D_NONE});
    }
    for (unsigned int at = 0u; at < args->state->viewport->outline_count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &args->state->viewport->outlines[at];
        if ((outline->attachment == REDDO2D_NONE) || (args->own_shape->shape != (outline->slot + 1u)))
        {
            continue;
        }
        EMBED_CALL(reddo2d_box_select.picked, Reddo2dBoxSelectCfg,
                   .box = skeleton_work_box(&(SkeletonWorkCfg){.state = args->state, .drag_read = args->box}),
                   .places_read = &args->state->viewport->outline_places[2u * outline->first],
                   .count = (outline->count < REDDO2D_EDIT_VERTICES) ? outline->count : REDDO2D_EDIT_VERTICES,
                   .picks_out = picks);
    }
    return 1;
}

int skeleton_step_position_dragged(const SkeletonStepCfg *args)
{
    // a move that stays at the press writes nothing until the drag writes once
    args->own_position->moved = args->own_position->moved || (args->args->x != args->own_position->from[0]) ||
                                (args->args->y != args->own_position->from[1]);
    if (!args->own_position->moved)
    {
        return 0;
    }
    const unsigned int handle = args->own_position->held - 1u;
    PositionRead read = {.constraint = args->own_position->constraints[handle],
                         .x = args->args->x + args->own_position->way[0],
                         .y = args->args->y + args->own_position->way[1]};
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->args->key,
        .use = skeleton_text_use,
        .context =
            &(SkeletonTextUse){skeleton_call_position_nearest_read_used,
                               &(SkeletonCallCfg){.state = args->state, .own_physics = args->own_physics}, &read}});
    if (!read.found)
    {
        return 0;
    }
    const int taken = skeleton_step_constraint_positioned(
        &(SkeletonStepCfg){.state = args->state,
                           .own_changes = args->own_changes,
                           .own_constraint = args->own_constraint,
                           .own_deform = args->own_deform,
                           .own_drawn = args->own_drawn,
                           .own_event = args->own_event,
                           .own_ghosts = args->own_ghosts,
                           .own_inherit = args->own_inherit,
                           .own_key_picks = args->own_key_picks,
                           .own_keys_take = args->own_keys_take,
                           .own_physics = args->own_physics,
                           .own_picture = args->own_picture,
                           .own_sequence = args->own_sequence,
                           .own_shape = args->own_shape,
                           .own_sheet_drag = args->own_sheet_drag,
                           .own_slot = args->own_slot,
                           .own_viewport = args->own_viewport,
                           .own_visible = args->own_visible,
                           .own_wires = args->own_wires,
                           .constraint = read.constraint,
                           .line = args->own_position->lines[handle],
                           .value = (double)read.position,
                           .drag = args->own_position->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN});
    args->own_position->written = args->own_position->written || taken;
    // the frame on show follows each move of animate mode, also where no key takes it
    return taken || (args->state->editor->mode == R2D_SKELETON_EDITOR_ANIMATE);
}

void skeleton_step_shape_followed(const SkeletonStepCfg *args)
{
    skeleton_work_camera_followed(
        &(SkeletonWorkCfg){.state = args->state, .own_camera = args->own_camera, .skeleton = args->skeleton});

    skeleton_work_mesh_followed(&(SkeletonWorkCfg){.state = args->state,
                                                   .own_physics = args->own_physics,
                                                   .own_mesh_edit = args->own_mesh_edit,
                                                   .skeleton = args->skeleton});
    skeleton_edit_resize_followed(
        &(SkeletonEditCfg){.state = args->state, .own_picked = args->own_picked, .skeleton = args->skeleton});
    if (args->own_shape->shape == 0u)
    {
        skeleton_work_wires_read(&(SkeletonWorkCfg){.state = args->state,
                                                    .own_ghosts = args->own_ghosts,
                                                    .own_wires = args->own_wires,
                                                    .skeleton = args->skeleton,
                                                    .selected = REDDO2D_NONE});
        return;
    }
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton});
    const unsigned int at = (pose != NULL) ? skeleton_read_vertices_shown(&(SkeletonReadCfg){
                                                 .state = args->state, .skeleton = args->skeleton, .pose = pose})
                                           : REDDO2D_NONE;
    if (pose != NULL)
    {
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
    if ((at == REDDO2D_NONE) || !skeleton_read_vertices_typed(&(SkeletonReadCfg){
                                    .state = args->state, .type = args->skeleton->attachments[at].type}))
    {
        skeleton_edit_shape_cleared(&(SkeletonEditCfg){.state = args->state, .own_shape = args->own_shape});
        skeleton_work_wires_read(&(SkeletonWorkCfg){.state = args->state,
                                                    .own_ghosts = args->own_ghosts,
                                                    .own_wires = args->own_wires,
                                                    .skeleton = args->skeleton,
                                                    .selected = REDDO2D_NONE});
        return;
    }
    skeleton_edit_vertices_kept(&(SkeletonEditCfg){
        .state = args->state, .own_shape = args->own_shape, .attachment = &args->skeleton->attachments[at]});
    skeleton_work_wires_read(&(SkeletonWorkCfg){.state = args->state,
                                                .own_ghosts = args->own_ghosts,
                                                .own_wires = args->own_wires,
                                                .skeleton = args->skeleton,
                                                .selected = at});
}

int skeleton_step_vertices_dragged(const SkeletonStepCfg *args)
{
    // a move that stays at the press writes nothing until the drag writes once
    if (!args->own_vertex_drag->written && (args->x == args->own_vertex_drag->x) &&
        (args->y == args->own_vertex_drag->y))
    {
        return 0;
    }
    args->own_vertex_drag->moved = 1;
    if (!args->own_vertex_drag->tooled || (args->own_vertex_drag->tool == REDDO2D_TOOL_TRANSLATE))
    {
        skeleton_work_origin_dropped(&(SkeletonWorkCfg){.state = args->state, .own_origin = args->own_origin});
    }
    R2dSkeletonVertexRead read = {.called = skeleton_edit_vertices_moved_used,
                                  .call = &(SkeletonEditCfg){.state = args->state,
                                                             .own_changes = args->own_changes,
                                                             .own_deform = args->own_deform,
                                                             .own_physics = args->own_physics,
                                                             .own_vertex_drag = args->own_vertex_drag,
                                                             .own_vertex_write = args->own_vertex_write},
                                  .x = args->x,
                                  .y = args->y,
                                  .keep = args->keep};
    args->own_vertex_write->made = 0;
    skeleton_act_vertices_each(&(SkeletonActCfg){.state = args->state, .key = args->key, .read_vertex_read = &read});
    const unsigned int drag = args->own_vertex_drag->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN;
    // in animate mode the viewport shows the deform at each move, and Auto Key keys it
    const int animate = args->state->editor->mode == R2D_SKELETON_EDITOR_ANIMATE;
    const int taken =
        animate ? skeleton_step_deform_automatic(&(SkeletonStepCfg){.state = args->state,
                                                                    .own_changes = args->own_changes,
                                                                    .own_constraint = args->own_constraint,
                                                                    .own_deform = args->own_deform,
                                                                    .own_drawn = args->own_drawn,
                                                                    .own_event = args->own_event,
                                                                    .own_highlight = args->own_highlight,
                                                                    .own_inherit = args->own_inherit,
                                                                    .own_key_picks = args->own_key_picks,
                                                                    .own_keys_take = args->own_keys_take,
                                                                    .own_mesh_text = args->own_mesh_text,
                                                                    .own_physics = args->own_physics,
                                                                    .own_picture = args->own_picture,
                                                                    .own_picture_pixels = args->own_picture_pixels,
                                                                    .own_sequence = args->own_sequence,
                                                                    .own_sheet_drag = args->own_sheet_drag,
                                                                    .own_slot = args->own_slot,
                                                                    .own_viewport = args->own_viewport,
                                                                    .own_visible = args->own_visible,
                                                                    .drag = drag})
                : skeleton_work_vertices_replaced(&(SkeletonWorkCfg){.state = args->state,
                                                                     .own_vertex_drag = args->own_vertex_drag,
                                                                     .own_vertex_write = args->own_vertex_write,
                                                                     .key = args->key,
                                                                     .drag = drag});
    args->own_vertex_drag->written = args->own_vertex_drag->written || taken;
    return animate || taken;
}

int skeleton_step_vertices_tool_moved(const SkeletonStepCfg *args)
{
    if (!args->continues || !args->own_vertex_drag->held)
    {
        (void)skeleton_act_vertices_grabbed(&(SkeletonActCfg){.state = args->state,
                                                              .own_physics = args->own_physics,
                                                              .own_region_drag = args->own_region_drag,
                                                              .own_shape = args->own_shape,
                                                              .own_vertex_drag = args->own_vertex_drag,
                                                              .key = args->key,
                                                              .x = 0.0f,
                                                              .y = 0.0f,
                                                              .begins = 1,
                                                              .written = 0});
        if (!args->own_vertex_drag->held)
        {
            return 0;
        }
        const Reddo2dEditVertexDrag *const drag = &args->own_vertex_drag->drag;
        float *const center = args->own_vertex_drag->center;
        (void)EMBED_CALL(reddo2d_edit_vertices.centered, Reddo2dEditCfg, .places_read = drag->press.world,
                         .count = drag->press.vertices, .options = drag->press.type, .vertex_picks = drag->picks,
                         .transform_out = center);
        center[0] = (drag->origin_given != 0u) ? drag->origin[0] : center[0];
        center[1] = (drag->origin_given != 0u) ? drag->origin[1] : center[1];
    }
    const float *const center = args->own_vertex_drag->center;
    args->own_vertex_drag->tooled = 1;
    // a number moves the vertices also where it is the number at the press, and the release keeps the selection
    args->own_vertex_drag->moved = 1;
    args->own_vertex_drag->tool = args->tool;
    args->own_vertex_drag->axes = REDDO2D_AXES_LOCAL;
    args->own_vertex_drag->grip = 0.0f;
    args->own_vertex_drag->drag.from_x = center[0] + args->press[0];
    args->own_vertex_drag->drag.from_y = center[1] + args->press[1];
    args->own_vertex_drag->x = args->own_vertex_drag->drag.from_x;
    args->own_vertex_drag->y = args->own_vertex_drag->drag.from_y;
    return skeleton_step_vertices_dragged(&(SkeletonStepCfg){.state = args->state,
                                                             .own_changes = args->own_changes,
                                                             .own_constraint = args->own_constraint,
                                                             .own_deform = args->own_deform,
                                                             .own_drawn = args->own_drawn,
                                                             .own_event = args->own_event,
                                                             .own_highlight = args->own_highlight,
                                                             .own_inherit = args->own_inherit,
                                                             .own_key_picks = args->own_key_picks,
                                                             .own_keys_take = args->own_keys_take,
                                                             .own_mesh_text = args->own_mesh_text,
                                                             .own_origin = args->own_origin,
                                                             .own_physics = args->own_physics,
                                                             .own_picture = args->own_picture,
                                                             .own_picture_pixels = args->own_picture_pixels,
                                                             .own_sequence = args->own_sequence,
                                                             .own_sheet_drag = args->own_sheet_drag,
                                                             .own_slot = args->own_slot,
                                                             .own_vertex_drag = args->own_vertex_drag,
                                                             .own_vertex_write = args->own_vertex_write,
                                                             .own_viewport = args->own_viewport,
                                                             .own_visible = args->own_visible,
                                                             .key = args->key,
                                                             .x = center[0] + args->place_read[0],
                                                             .y = center[1] + args->place_read[1],
                                                             .keep = 0u});
}

int skeleton_step_vertices_pasted(const SkeletonStepCfg *args)
{
    (void)skeleton_act_vertices_grabbed(&(SkeletonActCfg){.state = args->state,
                                                          .own_physics = args->own_physics,
                                                          .own_region_drag = args->own_region_drag,
                                                          .own_shape = args->own_shape,
                                                          .own_vertex_drag = args->own_vertex_drag,
                                                          .key = args->key,
                                                          .x = 0.0f,
                                                          .y = 0.0f,
                                                          .begins = 1,
                                                          .written = 0});
    if (!args->own_vertex_drag->held)
    {
        skeleton_work_region_released(
            &(SkeletonWorkCfg){.state = args->state, .own_region_drag = args->own_region_drag});
        return 0;
    }
    args->own_vertex_drag->paste = args->paste;
    // the paste gives the places, and a place off the press makes the move
    const int taken = skeleton_step_vertices_dragged(&(SkeletonStepCfg){.state = args->state,
                                                                        .own_changes = args->own_changes,
                                                                        .own_constraint = args->own_constraint,
                                                                        .own_deform = args->own_deform,
                                                                        .own_drawn = args->own_drawn,
                                                                        .own_event = args->own_event,
                                                                        .own_highlight = args->own_highlight,
                                                                        .own_inherit = args->own_inherit,
                                                                        .own_key_picks = args->own_key_picks,
                                                                        .own_keys_take = args->own_keys_take,
                                                                        .own_mesh_text = args->own_mesh_text,
                                                                        .own_origin = args->own_origin,
                                                                        .own_physics = args->own_physics,
                                                                        .own_picture = args->own_picture,
                                                                        .own_picture_pixels = args->own_picture_pixels,
                                                                        .own_sequence = args->own_sequence,
                                                                        .own_sheet_drag = args->own_sheet_drag,
                                                                        .own_slot = args->own_slot,
                                                                        .own_vertex_drag = args->own_vertex_drag,
                                                                        .own_vertex_write = args->own_vertex_write,
                                                                        .own_viewport = args->own_viewport,
                                                                        .own_visible = args->own_visible,
                                                                        .key = args->key,
                                                                        .x = 1.0f,
                                                                        .y = 0.0f,
                                                                        .keep = 0u});
    args->own_vertex_drag->paste = NULL;
    skeleton_edit_vertices_released(&(SkeletonEditCfg){
        .state = args->state, .own_shape = args->own_shape, .own_vertex_drag = args->own_vertex_drag});
    return taken;
}

int skeleton_step_vertices_number_put(const SkeletonStepCfg *args)
{
    if (!args->continues)
    {
        (*args->own_vertices_pressed) = args->from_read->local;
    }
    float press[2];
    float place[2];
    if (!EMBED_CALL(r2d_skeleton_vertex_number.moved, R2dSkeletonVertexNumberCfg, .tool = args->tool,
                    .parent_read = &args->from_read->parent, .from_read = args->own_vertices_pressed,
                    .to_read = args->to_pose_values, .press_out = press, .place_out = place))
    {
        return 0;
    }
    return skeleton_step_vertices_tool_moved(&(SkeletonStepCfg){.state = args->state,
                                                                .own_changes = args->own_changes,
                                                                .own_constraint = args->own_constraint,
                                                                .own_deform = args->own_deform,
                                                                .own_drawn = args->own_drawn,
                                                                .own_event = args->own_event,
                                                                .own_highlight = args->own_highlight,
                                                                .own_inherit = args->own_inherit,
                                                                .own_key_picks = args->own_key_picks,
                                                                .own_keys_take = args->own_keys_take,
                                                                .own_mesh_text = args->own_mesh_text,
                                                                .own_origin = args->own_origin,
                                                                .own_physics = args->own_physics,
                                                                .own_picture = args->own_picture,
                                                                .own_picture_pixels = args->own_picture_pixels,
                                                                .own_region_drag = args->own_region_drag,
                                                                .own_sequence = args->own_sequence,
                                                                .own_shape = args->own_shape,
                                                                .own_sheet_drag = args->own_sheet_drag,
                                                                .own_slot = args->own_slot,
                                                                .own_vertex_drag = args->own_vertex_drag,
                                                                .own_vertex_write = args->own_vertex_write,
                                                                .own_viewport = args->own_viewport,
                                                                .own_visible = args->own_visible,
                                                                .key = args->key,
                                                                .tool = args->tool,
                                                                .press = press,
                                                                .place_read = place,
                                                                .continues = args->continues});
}
