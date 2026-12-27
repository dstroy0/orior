// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_work_mesh.c: the changes of the vertices, the meshes and their weights
#include "skeleton_work.h"

int skeleton_work_mesh_still(const SkeletonWorkCfg *args)
{
    // a change of the mesh changes no pixel of the whole image, and its bake needs no new read of the art
    const int still = args->owns->mesh_edit->own &&
                      skeleton_read_mesh_viewed(&(SkeletonReadCfg){.state = args->state}) &&
                      skeleton_read_mesh_flat(&(SkeletonReadCfg){.state = args->state});
    args->owns->mesh_edit->own = 0;
    return still;
}

void skeleton_work_mesh_places_put(const SkeletonWorkCfg *args)
{
    SkeletonMeshEdit *const edit = args->owns->mesh_edit;
    const Reddo2dEditMesh *const mesh = &edit->mesh;
    if (!skeleton_read_mesh_flat(&(SkeletonReadCfg){.state = args->state}))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = edit->places, .src = mesh->set.world,
                   .bytes = 2u * mesh->set.vertices * EMBED_SIZEOF(float));
        return;
    }
    for (unsigned int vertex = 0u; vertex < mesh->set.vertices; vertex += 1u)
    {
        const float image[2] = {mesh->uv[2u * vertex] * mesh->width, mesh->uv[(2u * vertex) + 1u] * mesh->height};
        skeleton_read_mesh_placed(
            &(SkeletonReadCfg){.state = args->state, .image = image, .place_out = &edit->places[2u * vertex]});
    }
}

void skeleton_work_mesh_followed(const SkeletonWorkCfg *args)
{
    SkeletonMeshEdit *const edit = args->owns->mesh_edit;
    if ((skeleton_read_mesh_editing(&(SkeletonReadCfg){.state = args->state}) == 0u) ||
        (edit->drag != SKELETON_MESH_DRAG_NONE))
    {
        return;
    }
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = args->skeleton});
    if (pose == EMBED_NULL)
    {
        return;
    }
    const unsigned int line = args->state->tree->tree[args->state->picked->attachment_row].line;
    const unsigned int vertices = edit->mesh.set.vertices;
    const int taken =
        skeleton_read_mesh_text_taken(&(SkeletonReadCfg){
            .state = args->state, .skeleton = args->skeleton, .pose = pose, .line = line, .mesh_out = &edit->mesh}) !=
        REDDO2D_NONE;
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    if (!taken)
    {
        skeleton_work_mesh_dropped(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
        return;
    }
    if (vertices != edit->mesh.set.vertices)
    {
        // the bits name vertices of another list
        EMBED_CALL(memor.set, MemoriaCfg, .dst = edit->picks, .val = 0, .bytes = EMBED_SIZEOF(edit->picks));
    }
    skeleton_work_mesh_places_put(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
}

void skeleton_work_mesh_dropped(const SkeletonWorkCfg *args)
{
    args->owns->mesh_edit->on = 0;
    args->owns->mesh_edit->tracing = 0;
    skeleton_work_mesh_tools_ended(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
}

void skeleton_work_mesh_shape_put(const SkeletonWorkCfg *args)
{
    const Reddo2dEditCfg values = {.transform_read = args->transform};
    (void)EMBED_CALL(r2d_skeleton_vertex_text.put, R2dSkeletonVertexTextCfg, .read = args->read_read,
                     .skeleton_read = args->skeleton, .vertices_read = args->made_read, .line = args->line,
                     .head = reddo2d_edit_mesh.transformed, .values_read = &values,
                     .write_out = args->owns->vertex_write);
}

void skeleton_work_mesh_tools_ended(const SkeletonWorkCfg *args)
{
    args->owns->mesh_edit->drag = SKELETON_MESH_DRAG_NONE;
    args->owns->mesh_edit->moved = 0;
    args->owns->mesh_edit->written = 0;
    args->owns->mesh_edit->drawing = 0;
    args->owns->mesh_edit->drawn_count = 0u;
}

void skeleton_work_mesh_picks_put(const SkeletonWorkCfg *args)
{
    unsigned long long *const picks = args->owns->mesh_edit->picks;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = picks, .val = 0, .bytes = EMBED_SIZEOF(args->owns->mesh_edit->picks));
    if (args->vertex < REDDO2D_EDIT_VERTICES)
    {
        picks[args->vertex / 64u] = 1ULL << (args->vertex % 64u);
    }
}

void skeleton_work_mesh_drawn_placed(const SkeletonWorkCfg *args)
{
    SkeletonMeshEdit *const edit = args->owns->mesh_edit;
    for (unsigned int vertex = 0u; vertex < edit->drawn_count; vertex += 1u)
    {
        skeleton_read_mesh_placed(&(SkeletonReadCfg){
            .state = args->state, .image = &edit->drawn[2u * vertex], .place_out = &edit->drawn_places[2u * vertex]});
    }
}

void skeleton_work_mesh_drawn_put(const SkeletonWorkCfg *args)
{
    SkeletonMeshEdit *const edit = args->owns->mesh_edit;
    edit->drawn[2u * args->vertex] = arith_min_f32(arith_max_f32(args->image[0], 0.0f), edit->corners.width);
    edit->drawn[(2u * args->vertex) + 1u] = arith_min_f32(arith_max_f32(args->image[1], 0.0f), edit->corners.height);
    skeleton_read_mesh_placed(&(SkeletonReadCfg){.state = args->state,
                                                 .image = &edit->drawn[2u * args->vertex],
                                                 .place_out = &edit->drawn_places[2u * args->vertex]});
}

void skeleton_work_mesh_drag_begun(const SkeletonWorkCfg *args)
{
    SkeletonMeshEdit *const edit = args->owns->mesh_edit;
    edit->drag = args->drag;
    edit->moved = 0;
    edit->written = args->written;
    edit->press[0] = args->args->x;
    edit->press[1] = args->args->y;
    edit->pressed[0] = args->image[0];
    edit->pressed[1] = args->image[1];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &edit->begun, .src = &edit->mesh, .bytes = EMBED_SIZEOF(Reddo2dEditMesh));
}

unsigned int skeleton_work_mesh_edge_pressed(const SkeletonWorkCfg *args)
{
    SkeletonMeshEdit *const edit = args->owns->mesh_edit;
    unsigned long long picks[REDDO2D_EDIT_VERTEX_WORDS] = {0ULL};
    const int found = (edit->tool == R2D_SKELETON_MESH_MODIFY) &&
                      EMBED_CALL(reddo2d_edit_mesh.edge_picked, Reddo2dEditCfg, .mesh_read = &edit->mesh,
                                 .x = args->image[0], .y = args->image[1], .grip = edit->grip, .picks_out = picks,
                                 .options = ((args->args->keep & REDDO2D_EDIT_ANGLE) != 0u) ? REDDO2D_MESH_LOOP : 0u);
    if (!args->args->adds)
    {
        skeleton_work_mesh_picks_put(
            &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .vertex = REDDO2D_NONE});
    }
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        edit->picks[word] |= picks[word];
    }
    if (found && !args->args->adds)
    {
        skeleton_work_mesh_drag_begun(&(SkeletonWorkCfg){.state = args->state,
                                                         .owns = args->owns,
                                                         .args = args->args,
                                                         .image = args->image,
                                                         .drag = SKELETON_MESH_DRAG_MOVE,
                                                         .written = 0});
    }
    return found ? R2D_SKELETON_PATH_PICKED : R2D_SKELETON_PATH_PASSED;
}

void skeleton_work_mesh_edge_followed(const SkeletonWorkCfg *args)
{
    SkeletonMeshEdit *const edit = args->owns->mesh_edit;
    const float *const from = &edit->places[2u * edit->vertex];
    const int straight = (args->keep & REDDO2D_EDIT_ANGLE) != 0u;
    const int level = arith_abs_f32(args->x - from[0]) >= arith_abs_f32(args->y - from[1]);
    edit->target = straight
                       ? REDDO2D_NONE
                       : EMBED_CALL(reddo2d_mesh_place.nearest, Reddo2dMeshPlaceCfg, .places_read = edit->places,
                                    .count = edit->mesh.set.vertices, .x = args->x, .y = args->y, .grip = args->grip);
    const int joins = edit->target != REDDO2D_NONE;
    edit->end[0] = joins ? edit->places[2u * edit->target] : ((straight && !level) ? from[0] : args->x);
    edit->end[1] = joins ? edit->places[(2u * edit->target) + 1u] : ((straight && level) ? from[1] : args->y);
}

int skeleton_work_mesh_boxed(const SkeletonWorkCfg *args)
{
    SkeletonMeshEdit *const edit = args->owns->mesh_edit;
    if (skeleton_read_mesh_editing(&(SkeletonReadCfg){.state = args->state}) == 0u)
    {
        return 0;
    }
    if (!args->adds)
    {
        skeleton_work_mesh_picks_put(
            &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .vertex = REDDO2D_NONE});
    }
    EMBED_CALL(reddo2d_box_select.picked, Reddo2dBoxSelectCfg,
               .box = skeleton_work_box(&(SkeletonWorkCfg){.state = args->state, .drag_read = args->box}),
               .places_read = edit->places, .count = edit->mesh.set.vertices, .picks_out = edit->picks);
    return 1;
}

const float *skeleton_work_origin(const SkeletonWorkCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int setup = editor->mode == R2D_SKELETON_EDITOR_SETUP;
    const int tooled =
        (args->state->tools->tool == REDDO2D_TOOL_ROTATE) || (args->state->tools->tool == REDDO2D_TOOL_SCALE);
    // each of several selected things goes round its own origin, and no crosshair shows
    const int edits = (args->state->shape->path_editing && setup) ||
                      (skeleton_read_mesh_editing(&(SkeletonReadCfg){.state = args->state}) != 0u) ||
                      skeleton_read_picks_several(&(SkeletonReadCfg){.state = args->state});
    // a region goes round its middle, and shows no crosshair
    const int takes =
        (args->state->shape->shape != 0u) && (args->state->shape->shape_type != REDDO2D_ATTACHMENT_REGION);
    unsigned int count = 0u;
    const float *const places =
        (tooled && takes && !edits)
            ? skeleton_read_origin_vertices(&(SkeletonReadCfg){.state = args->state, .count_out = &count})
            : EMBED_NULL;
    if ((places == EMBED_NULL) ||
        (EMBED_CALL(reddo2d_edit_vertices.centered, Reddo2dEditCfg, .places_read = places, .count = count,
                    .options = args->state->shape->shape_type, .vertex_picks = args->state->shape->vertex_picks,
                    .transform_out = args->owns->origin->shown) == 0u))
    {
        return EMBED_NULL;
    }
    const int kept = skeleton_read_origin_kept(&(SkeletonReadCfg){.state = args->state});
    args->owns->origin->shown[0] = kept ? args->owns->origin->place[0] : args->owns->origin->shown[0];
    args->owns->origin->shown[1] = kept ? args->owns->origin->place[1] : args->owns->origin->shown[1];
    return args->owns->origin->shown;
}

int skeleton_work_soft_out(const SkeletonWorkCfg *args)
{
    const int on = ((args->owns->soft->checks >> R2D_SKELETON_SOFT_ON) & 1u) != 0u;
    if (on && (args->vertex < REDDO2D_EDIT_VERTICES))
    {
        args->owns->soft->out[args->vertex / 64u] ^= 1ULL << (args->vertex % 64u);
    }
    return on;
}

void skeleton_work_soft_released(const SkeletonWorkCfg *args)
{
    args->owns->soft->slider = 0u;
}

int skeleton_work_origin_reached(const SkeletonWorkCfg *args)
{
    const float *const origin = skeleton_work_origin(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    if (origin == EMBED_NULL)
    {
        return 0;
    }
    const float across = origin[0] - args->args->x;
    const float down = origin[1] - args->args->y;
    if (((across * across) + (down * down)) > (args->args->grip * args->args->grip))
    {
        return 0;
    }
    float place[2] = {0.0f, 0.0f};
    const unsigned int vertex = skeleton_read_origin_vertex(&(SkeletonReadCfg){
        .state = args->state, .x = args->args->x, .y = args->args->y, .grip = args->args->grip, .place_out = place});
    const int picked = (vertex != REDDO2D_NONE) &&
                       (((args->state->shape->vertex_picks[vertex / 64u] >> (vertex % 64u)) & 1ULL) != 0ULL);
    return skeleton_read_origin_kept(&(SkeletonReadCfg){.state = args->state}) || !picked;
}

void skeleton_work_origin_dragged(const SkeletonWorkCfg *args)
{
    args->owns->origin->place[0] = args->x;
    args->owns->origin->place[1] = args->y;
    (void)skeleton_read_origin_vertex(&(SkeletonReadCfg){
        .state = args->state, .x = args->x, .y = args->y, .grip = args->grip, .place_out = args->owns->origin->place});
    args->owns->origin->moved = 1;
    args->owns->origin->shape = args->state->shape->shape;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->origin->picks, .src = args->state->shape->vertex_picks,
               .bytes = EMBED_SIZEOF(args->owns->origin->picks));
}

void skeleton_work_origin_released(const SkeletonWorkCfg *args)
{
    args->owns->origin->held = 0;
}

void skeleton_work_origin_dropped(const SkeletonWorkCfg *args)
{
    args->owns->origin->moved = 0;
}

void skeleton_work_paths_new_ended(const SkeletonWorkCfg *args)
{
    args->owns->new->held = 0;
    args->owns->new->pulling = 0;
}

void skeleton_work_new_deleted(const SkeletonWorkCfg *args)
{
    Reddo2dEditVertices *const made = &args->owns->new->made;
    const embed_word tail = 2u * (embed_word)(made->vertices - args->vertex - 1u) * EMBED_SIZEOF(float);
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &made->number[2u * args->vertex],
               .src = &made->number[2u * (args->vertex + 1u)], .bytes = tail);
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &made->world[2u * args->vertex],
               .src = &made->world[2u * (args->vertex + 1u)], .bytes = tail);
    made->vertices -= 1u;
    made->numbers -= 2u;
}

void skeleton_work_paths_new_released(const SkeletonWorkCfg *args)
{
    args->owns->new->pulling = 0;
}

void skeleton_work_position_released(const SkeletonWorkCfg *args)
{
    args->owns->position->held = 0u;
}

void skeleton_work_vertices_write_emptied(const SkeletonWorkCfg *args)
{
    args->owns->vertex_write->made = 0;
}

Reddo2dEditVertices *skeleton_work_vertices_made(const SkeletonWorkCfg *args)
{
    return &args->owns->vertex_drag->made;
}

int skeleton_work_vertices_replaced(const SkeletonWorkCfg *args)
{
    R2dSkeletonVertexWrite *const write = args->owns->vertex_write;
    const int made = write->made;
    // the write goes to the view once
    write->made = 0;
    if (!made || !write->differs)
    {
        return 0;
    }
    const R2dTextCfg replaced = {.key = args->key,
                                 .text = write->put,
                                 .length = write->length,
                                 .from = {write->first, 0ULL},
                                 .to = {write->last, write->units},
                                 .drag = args->drag};
    if (!skeleton_text_replaced(&replaced))
    {
        return 0;
    }
    const int linked = args->owns->vertex_drag->held && (args->owns->vertex_drag->linked != 0ULL);
    if (linked && (args->owns->vertex_drag->linked > write->first))
    {
        // the linked mesh after its parent takes a new line where the block of the parent has a new count of lines
        unsigned long long ends = 0ULL;
        unsigned long long units = 0ULL;
        ends = EMBED_CALL(r2d_skeleton_run.end, R2dSkeletonRunCfg, .text = write->put, .length = write->length,
                          .units_out = &units);
        args->owns->vertex_drag->linked += ends - (write->last - write->first);
    }
    // the cursor stays on the statement of the attachment, and its row in the tree stays lit
    (void)EMBED_CALL(r2d_text.placed, R2dTextCfg, .key = args->key,
                     .from = {linked ? (args->owns->vertex_drag->linked - 1ULL) : write->first, 0ULL});
    return 1;
}

void skeleton_work_vertices_nearest(const SkeletonWorkCfg *args)
{
    // hidden outlines, and outlines with their selection off, take a press only as the selection
    const int others =
        !args->own_i32 &&
        skeleton_read_option_on(&(SkeletonReadCfg){
            .state = args->state, .kind = R2D_SKELETON_OPTION_OTHERS, .column = R2D_SKELETON_OPTION_SELECT}) &&
        skeleton_read_option_on(&(SkeletonReadCfg){
            .state = args->state, .kind = R2D_SKELETON_OPTION_OTHERS, .column = R2D_SKELETON_OPTION_SHOW});
    // with no selection, the `slot` is past each `slot` of the skeleton
    EMBED_CALL(r2d_skeleton_frame_outline.vertex, R2dSkeletonFrameOutlineCfg,
               .outlines_read = args->state->viewport->outlines, .count = args->state->viewport->outline_count,
               .places_read = args->state->viewport->outline_places, .foreign_read = args->state->skins->foreign,
               .slot = args->state->shape->shape - 1u, .others = others, .x = args->args->x, .y = args->args->y,
               .grip = args->args->grip, .slot_out = args->slot_out, .vertex_out = args->vertex_out);
}

void skeleton_work_vertices_drag_put(const SkeletonWorkCfg *args)
{
    skeleton_work_region_released(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    args->owns->vertex_drag->held = 0;
    args->owns->vertex_drag->tooled = 0;
    args->owns->vertex_drag->moved = 0;
    args->owns->vertex_drag->written = args->written;
    args->owns->vertex_drag->tool = args->state->tools->tool;
    args->owns->vertex_drag->axes = args->state->tools->axes;
    args->owns->vertex_drag->x = args->x;
    args->owns->vertex_drag->y = args->y;
}

void skeleton_work_vertices_mesh_put(const SkeletonWorkCfg *args)
{
    unsigned long long picked = 0ULL;
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        picked |= args->state->vertex_drag->drag.picks[word];
    }
    const int whole = args->state->vertex_drag->tooled && (picked == 0ULL);
    const float *const from = args->state->vertex_drag->transform;
    const float degrees = from[0] + (whole ? args->turn[0] : 0.0f);
    const float under = (degrees > 180.0f) ? (degrees - 360.0f) : degrees;
    const float transform[3] = {(under <= -180.0f) ? (under + 360.0f) : under, from[1] * (whole ? args->turn[1] : 1.0f),
                                from[2] * (whole ? args->turn[2] : 1.0f)};
    skeleton_work_mesh_shape_put(&(SkeletonWorkCfg){.state = args->state,
                                                    .owns = args->owns,
                                                    .read_read = args->read_read,
                                                    .skeleton = args->skeleton,
                                                    .made_read = &args->state->vertex_drag->made,
                                                    .line = args->state->vertex_drag->line,
                                                    .transform = transform});
}

void skeleton_work_vertices_paste_put(const SkeletonWorkCfg *args)
{
    float places[2u * REDDO2D_EDIT_VERTICES];
    EMBED_CALL(r2d_skeleton_vertex_number.pasted, R2dSkeletonVertexNumberCfg, .pose_read = args->pose,
               .vertices_read = &args->owns->vertex_drag->drag.press, .paste_read = args->owns->vertex_drag->paste,
               .place_out = places);
    EMBED_CALL(reddo2d_edit_transform.vertices, Reddo2dEditCfg, .vertex_drag_read = &args->owns->vertex_drag->drag,
               .pose_read = args->pose, .places_read = places, .vertices_out = &args->owns->vertex_drag->made);
}

void skeleton_work_vertices_put(const SkeletonWorkCfg *args)
{
    (void)EMBED_CALL(r2d_skeleton_vertex_text.put, R2dSkeletonVertexTextCfg, .read = args->read_read,
                     .skeleton_read = args->skeleton, .vertices_read = args->made_read, .line = args->line,
                     .write_out = args->owns->vertex_write);
}

int skeleton_work_vertices_numbered(const SkeletonWorkCfg *args)
{
    if (!EMBED_CALL(r2d_skeleton_vertex_number.taken, R2dSkeletonVertexNumberCfg, .pose_read = args->pose,
                    .slot = args->slot, .vertices_out = args->owns->vertices_taken))
    {
        return 0;
    }
    skeleton_work_deform_marked(&(SkeletonWorkCfg){
        .state = args->state, .owns = args->owns, .skeleton = args->skeleton, .set_read = args->owns->vertices_taken});
    return EMBED_CALL(r2d_skeleton_vertex_number.read, R2dSkeletonVertexNumberCfg, .pose_read = args->pose,
                      .vertices_read = args->owns->vertices_taken, .picks_read = args->picks,
                      .setup = args->state->editor->mode == R2D_SKELETON_EDITOR_SETUP, .drag_out = args->drag_out);
}

unsigned long long skeleton_work_weights_locked(const SkeletonWorkCfg *args)
{
    return EMBED_CALL(r2d_skeleton_weight_list.locked, R2dSkeletonWeightListCfg, .names = args->owns->weights_names,
                      .count = args->state->weights_table->bones, .slot = args->state->weights->slot,
                      .item = args->state->weights->item, .locks = args->owns->weights_locks,
                      .lock_count = (*args->state->weights_lock_count));
}

const Reddo2dEditWeights *skeleton_work_weights_previewed(const SkeletonWorkCfg *args)
{
    args->owns->weights->pruned = 0u;
    if (!args->owns->weights->ready || (args->owns->weights->options != R2D_SKELETON_WEIGHTS_PRUNE))
    {
        return args->state->weights_table;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->weights_made, .src = args->state->weights_table,
               .bytes = EMBED_SIZEOF(Reddo2dEditWeights));
    // The slider of the bones is from 1 to 7. One weight at least stays on each vertex, and thus the call reads no pose
    const int waits = skeleton_read_weights_waits(&(SkeletonReadCfg){.state = args->state, .other = REDDO2D_NONE});
    args->owns->weights->pruned =
        waits ? 0u
              : EMBED_CALL(reddo2d_weights.pruned, Reddo2dWeightsCfg, .weights = args->owns->weights_made,
                           .vertex_picks = skeleton_read_weights_vertices(&(SkeletonReadCfg){.state = args->state}),
                           .count = (unsigned int)args->owns->weights->sliders[0],
                           .value = args->owns->weights->sliders[1]);
    for (unsigned int other = 0u; other < args->state->weights_others->count; other += 1u)
    {
        if (skeleton_read_weights_waits(&(SkeletonReadCfg){.state = args->state, .other = other}))
        {
            continue;
        }
        args->owns->weights->pruned +=
            EMBED_CALL(reddo2d_weights.pruned, Reddo2dWeightsCfg, .weights = &args->state->weights_others->cell[other],
                       .vertex_picks = skeleton_read_weights_other_vertices(
                           &(SkeletonReadCfg){.state = args->state, .other = other}),
                       .count = (unsigned int)args->owns->weights->sliders[0], .value = args->owns->weights->sliders[1],
                       .counts_alone = 1u);
    }
    return args->owns->weights_made;
}

void skeleton_work_weights_other_found(const SkeletonWorkCfg *args)
{
    SkeletonWeightsOthers *const others = args->owns->weights_others;
    const unsigned int at =
        EMBED_CALL(reddo2d_weights_tool.attached, Reddo2dWeightsToolCfg, .pose_read = args->pose, .slot = args->slot);
    int known = (at == REDDO2D_NONE) || (at == args->lead) || (others->count == R2D_SKELETON_WEIGHTS_MESHES);
    for (unsigned int other = 0u; other < others->count; other += 1u)
    {
        known = known || (others->attachment[other] == at);
    }
    if (!known)
    {
        others->slot[others->count] = args->slot;
        others->attachment[others->count] = at;
        others->count += 1u;
    }
}

unsigned long long *skeleton_work_weights_vertices(const SkeletonWorkCfg *args)
{
    SkeletonWeightsOthers *const others = args->owns->weights_others;
    for (unsigned int at = 0u; at < others->vertex_count; at += 1u)
    {
        if (others->vertex_slot[at] == args->slot)
        {
            return others->vertex_picks[at];
        }
    }
    if (others->vertex_count == R2D_SKELETON_WEIGHTS_MESHES)
    {
        return EMBED_NULL;
    }
    unsigned long long *const picks = others->vertex_picks[others->vertex_count];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = picks, .val = 0, .bytes = EMBED_SIZEOF(others->vertex_picks[0]));
    others->vertex_slot[others->vertex_count] = args->slot;
    others->vertex_count += 1u;
    return picks;
}

void skeleton_work_weights_vertices_kept(const SkeletonWorkCfg *args)
{
    SkeletonWeightsOthers *const others = args->owns->weights_others;
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < others->vertex_count; at += 1u)
    {
        const unsigned int slot = others->vertex_slot[at];
        if ((slot >= REDDO2D_SLOTS) || (((others->picked[slot / 64u] >> (slot % 64u)) & 1ULL) == 0ULL))
        {
            continue;
        }
        if (kept != at)
        {
            others->vertex_slot[kept] = slot;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = others->vertex_picks[kept], .src = others->vertex_picks[at],
                       .bytes = EMBED_SIZEOF(others->vertex_picks[0]));
        }
        kept += 1u;
    }
    others->vertex_count = kept;
}

void skeleton_work_weights_nearest(const SkeletonWorkCfg *args)
{
    for (unsigned int other = 0u;
         (*args->vertex_out >= REDDO2D_EDIT_VERTICES) && (other < args->state->weights_others->count); other += 1u)
    {
        EMBED_CALL(r2d_skeleton_frame_outline.vertex, R2dSkeletonFrameOutlineCfg,
                   .outlines_read = args->state->viewport->outlines, .count = args->state->viewport->outline_count,
                   .places_read = args->state->viewport->outline_places, .foreign_read = args->state->skins->foreign,
                   .slot = args->state->weights_others->slot[other], .others = 0, .x = args->args->x,
                   .y = args->args->y, .grip = args->args->grip, .slot_out = args->slot_out,
                   .vertex_out = args->vertex_out);
    }
}

void skeleton_work_weights_others_emptied(const SkeletonWorkCfg *args)
{
    if (args->owns->weights_others->cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(args->owns->weights_others->cell, g_skeleton_owner);
        args->owns->weights_others->cell = EMBED_NULL;
    }
    args->owns->weights_others->count = 0u;
}

void skeleton_work_weights_lead_read(const SkeletonWorkCfg *args)
{
    (*args->owns->weights_leads) =
        skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state}) &&
        ((args->state->picks->pick_cursor + 1ULL) == (unsigned long long)args->state->weights->line);
}

void skeleton_work_weights_stroke_begun(const SkeletonWorkCfg *args)
{
    args->owns->weights_tool->written = 0;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->weights_other, .src = args->state->weights_table,
               .bytes = EMBED_SIZEOF(Reddo2dEditWeights));
    const unsigned int others = args->state->weights_others->count;
    if (others != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &args->state->weights_others->cell[others],
                   .src = args->state->weights_others->cell,
                   .bytes = (embed_word)others * EMBED_SIZEOF(Reddo2dEditWeights));
    }
}

void skeleton_work_weights_stroke_reset(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->weights_table->weight,
               .src = args->state->weights_other->weight, .bytes = EMBED_SIZEOF(args->owns->weights_table->weight));
}

int skeleton_work_weights_bones_held(const SkeletonWorkCfg *args)
{
    const unsigned int lead = skeleton_read_bone_lead(&(SkeletonReadCfg){.state = args->state});
    unsigned long long held = 0ULL;
    for (unsigned int word = 0u; word < R2D_SKELETON_PICK_WORDS; word += 1u)
    {
        args->owns->weights->bound[word] = skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state})
                                               ? args->state->picks->bone_picks[word]
                                               : 0ULL;
        held |= args->owns->weights->bound[word];
    }
    if ((held == 0ULL) && (lead < REDDO2D_BONES))
    {
        args->owns->weights->bound[lead / 64u] = 1ULL << (lead % 64u);
        held = 1ULL;
    }
    return held != 0ULL;
}

unsigned int skeleton_work_weights_line_slot(const SkeletonWorkCfg *args)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int slot = 0u; (found == REDDO2D_NONE) && (slot < REDDO2D_SLOTS); slot += 1u)
    {
        found = (skeleton_work_slot_line(&(SkeletonWorkCfg){.state = args->state, .slot = slot}) == args->line_u64)
                    ? slot
                    : found;
    }
    return found;
}
