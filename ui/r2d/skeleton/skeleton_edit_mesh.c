// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_edit_mesh.c: the edits of the vertices, the meshes and their weights
#include "skeleton_edit.h"

// the keys of the statement of a path that Closed and Constant Speed turn, in the order of R2D_SKELETON_SHAPE_*
static const char *const s_shape_keys[R2D_SKELETON_SHAPE_KEYS] = {"closed", "constantSpeed", "inverse", "convex"};

static const unsigned int s_shape_values[R2D_SKELETON_SHAPE_KEYS] = {
    REDDO2D_ATTACHMENT_CLOSED, REDDO2D_ATTACHMENT_CONSTANT_SPEED, REDDO2D_ATTACHMENT_INVERSE,
    REDDO2D_ATTACHMENT_CONVEX};

int skeleton_edit_vertices_emptied_called(const SkeletonEditCfg *args)
{
    (void)args->args;
    unsigned long long *const picks = args->owns->shape->vertex_picks;
    unsigned long long picked = 0ULL;
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        picked |= picks[word];
    }
    const int empties = skeleton_read_mesh_shaped(&(SkeletonReadCfg){.state = args->state}) && (picked != 0ULL);
    if (empties)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = picks, .val = 0,
                   .bytes = EMBED_SIZEOF(args->owns->shape->vertex_picks));
    }
    return empties;
}

void skeleton_edit_paths_picks_put(const SkeletonEditCfg *args)
{
    unsigned long long *const picks = args->owns->shape->vertex_picks;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = picks, .val = 0, .bytes = EMBED_SIZEOF(args->owns->shape->vertex_picks));
    args->owns->weights_others->vertex_count = 0u;
    if (args->vertex < REDDO2D_EDIT_VERTICES)
    {
        picks[args->vertex / 64u] = 1ULL << (args->vertex % 64u);
    }
}

void skeleton_edit_paths_new_shown(const SkeletonEditCfg *args)
{
    const int showing = args->state->new->held && (args->shown_out_out->path_editing != 0u) &&
                        (args->shown_out_out->path_tool == R2D_SKELETON_PATH_NEW);
    if (showing)
    {
        args->shown_out_out->shape_places = args->state->new->made.world;
        args->shown_out_out->shape_count = args->state->new->made.vertices;
        args->shown_out_out->shape_places_closed = 0u;
    }
}

void skeleton_edit_vertices_keyed_put(const SkeletonEditCfg *args)
{
    if (args->key_u32 >= R2D_SKELETON_SHAPE_KEYS)
    {
        return;
    }
    const Reddo2dEditCfg head = {.key_word = s_shape_keys[args->key_u32],
                                 .value_word = (args->on != 0) ? "true" : "false"};
    if (!EMBED_CALL(r2d_skeleton_vertex_text.put, R2dSkeletonVertexTextCfg, .read = args->read_read,
                    .skeleton_read = args->skeleton, .vertices_read = args->made_read, .line = args->line,
                    .head = reddo2d_edit.attachment_keyed, .values_read = &head, .write_out = args->owns->vertex_write))
    {
        return;
    }
    // the strip shows the new value before the next bake of the text
    unsigned int *const shown[R2D_SKELETON_SHAPE_KEYS] = {
        &args->owns->shape->shape_closed, &args->owns->shape->shape_constant, &args->owns->shape->shape_inverse,
        &args->owns->shape->shape_convex};
    *shown[args->key_u32] = (args->on != 0) ? 1u : 0u;
}

void skeleton_edit_vertices_keyed(const SkeletonEditCfg *args)
{
    const R2dSkeletonVertexRead *const read = (const R2dSkeletonVertexRead *)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = args->skeleton});
    if (pose == EMBED_NULL)
    {
        return;
    }
    const unsigned int at = skeleton_read_vertices_shown(
        &(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton, .pose = pose});
    Reddo2dEditVertices *const made =
        skeleton_work_vertices_made(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    // the keys of a path come before those of a clip
    const unsigned int type =
        (read->at < R2D_SKELETON_SHAPE_INVERSE) ? REDDO2D_ATTACHMENT_PATH : REDDO2D_ATTACHMENT_CLIPPING;
    const int taken = (at != REDDO2D_NONE) && (args->skeleton->attachments[at].type == type) &&
                      EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose,
                                 .slot = args->owns->shape->shape - 1u, .vertices_out = made);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    if (!taken)
    {
        return;
    }
    const Reddo2dAttachment *const attachment = &args->skeleton->attachments[at];
    const int on = attachment->value[s_shape_values[read->at]] != 0.0;
    // a path that closes changes the lines of its vertices too
    made->closed = (read->at == R2D_SKELETON_SHAPE_CLOSED) ? (unsigned int)!on : made->closed;
    made->constant = (read->at == R2D_SKELETON_SHAPE_CONSTANT) ? (unsigned int)!on : made->constant;
    skeleton_edit_vertices_keyed_put(&(SkeletonEditCfg){.state = args->state,
                                                        .owns = args->owns,
                                                        .read_read = read,
                                                        .skeleton = args->skeleton,
                                                        .made_read = made,
                                                        .line = attachment->line,
                                                        .key_u32 = read->at,
                                                        .on = !on});
}

void skeleton_edit_vertices_keyed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonEditCfg own = *(const SkeletonEditCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_edit_vertices_keyed(&own);
}

void skeleton_edit_shape_cleared(const SkeletonEditCfg *args)
{
    args->owns->shape->shape = 0u;
    args->owns->shape->path_editing = 0;
    args->owns->weights_others->vertex_count = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->shape->vertex_picks, .val = 0,
               .bytes = EMBED_SIZEOF(args->owns->shape->vertex_picks));
}

void skeleton_edit_vertices_shaped(const SkeletonEditCfg *args)
{
    if (args->owns->shape->shape != (args->slot_u32 + 1u))
    {
        skeleton_edit_shape_cleared(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
        args->owns->shape->shape = args->slot_u32 + 1u;
    }
}

void skeleton_edit_vertices_kept(const SkeletonEditCfg *args)
{
    // a linked mesh has the vertices of its parent, and the tools take it as a mesh
    args->owns->shape->shape_type =
        (args->attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) ? REDDO2D_ATTACHMENT_MESH : args->attachment->type;
    args->owns->shape->shape_closed = (args->attachment->value[REDDO2D_ATTACHMENT_CLOSED] != 0.0) ? 1u : 0u;
    args->owns->shape->shape_constant = (args->attachment->value[REDDO2D_ATTACHMENT_CONSTANT_SPEED] != 0.0) ? 1u : 0u;
    args->owns->shape->shape_inverse = (args->attachment->value[REDDO2D_ATTACHMENT_INVERSE] != 0.0) ? 1u : 0u;
    args->owns->shape->shape_convex = (args->attachment->value[REDDO2D_ATTACHMENT_CONVEX] != 0.0) ? 1u : 0u;
}

void skeleton_edit_vertices_begun(const SkeletonEditCfg *args)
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
    read->found = (at != REDDO2D_NONE) ? args->skeleton->attachments[at].line : 0u;
    if (at != REDDO2D_NONE)
    {
        skeleton_edit_vertices_kept(&(SkeletonEditCfg){
            .state = args->state, .owns = args->owns, .attachment = &args->skeleton->attachments[at]});
    }

    if (read->begins && (at != REDDO2D_NONE) && (args->skeleton->attachments[at].type == REDDO2D_ATTACHMENT_REGION))
    {
        (void)skeleton_work_region_grabbed(&(SkeletonWorkCfg){.state = args->state,
                                                              .owns = args->owns,
                                                              .skeleton = args->skeleton,
                                                              .pose = pose,
                                                              .attachment = at,
                                                              .x = read->x,
                                                              .y = read->y});
    }
    else if (read->begins && (at != REDDO2D_NONE))
    {
        // the first drag of a new vertex takes no other vertex along
        const Reddo2dEditSoft soft =
            skeleton_read_soft(&(SkeletonReadCfg){.state = args->state, .slot = args->state->shape->shape - 1u});
        args->owns->vertex_drag->held =
            EMBED_CALL(reddo2d_edit.vertices_begun, Reddo2dEditCfg, .pose_read = pose,
                       .slot = args->owns->shape->shape - 1u, .vertex_picks = args->owns->shape->vertex_picks,
                       .places_read = skeleton_read_origin_given(&(SkeletonReadCfg){.state = args->state}),
                       .soft_read = args->owns->vertex_drag->written ? EMBED_NULL : &soft, .x = read->x, .y = read->y,
                       .vertex_drag = &args->owns->vertex_drag->drag);
        // the vertices of a linked mesh go to its parent
        const Reddo2dAttachment *const source =
            &args->skeleton->attachments[args->owns->vertex_drag->drag.press.attachment];
        args->owns->vertex_drag->line = source->line;
        args->owns->vertex_drag->linked = (source->line != read->found) ? read->found : 0u;
        const double *const value = source->value;
        // the rotation and the scale of a mesh are far inside the range of a float
        args->owns->vertex_drag->transform[0] = (float)value[REDDO2D_ATTACHMENT_ROTATION];
        args->owns->vertex_drag->transform[1] = (float)value[REDDO2D_ATTACHMENT_SCALE_X];
        args->owns->vertex_drag->transform[2] = (float)value[REDDO2D_ATTACHMENT_SCALE_Y];
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

void skeleton_edit_vertices_begun_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonEditCfg own = *(const SkeletonEditCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_edit_vertices_begun(&own);
}

void skeleton_edit_vertices_imaged(const SkeletonEditCfg *args)
{
    R2dSkeletonVertexRead *const read = (R2dSkeletonVertexRead *)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = args->skeleton});
    if (pose == EMBED_NULL)
    {
        return;
    }
    const unsigned int slot = skeleton_read_image_found(
        &(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton, .pose = pose, .x = read->x, .y = read->y});
    const unsigned int at = (slot != REDDO2D_NONE) ? pose->slots[slot].attachment : REDDO2D_NONE;
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    if ((at != REDDO2D_NONE) && read->finds)
    {
        read->found = args->skeleton->attachments[at].line;
    }
    else if ((at != REDDO2D_NONE) && skeleton_read_picks_several(&(SkeletonReadCfg){.state = args->state}) &&
             skeleton_read_slot_picked(&(SkeletonReadCfg){.state = args->state, .slot = slot}))
    {
        // the drag of the whole selection begins with this attachment
        skeleton_edit_vertices_shaped(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .slot_u32 = slot});
        skeleton_edit_vertices_kept(&(SkeletonEditCfg){
            .state = args->state, .owns = args->owns, .attachment = &args->skeleton->attachments[at]});
        read->found = args->skeleton->attachments[at].line;
    }
    else if ((at != REDDO2D_NONE) && ((slot + 1u) != args->owns->shape->shape))
    {
        skeleton_edit_vertices_shaped(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .slot_u32 = slot});
        skeleton_edit_vertices_kept(&(SkeletonEditCfg){
            .state = args->state, .owns = args->owns, .attachment = &args->skeleton->attachments[at]});
        skeleton_work_wires_read(
            &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = args->skeleton, .selected = at});
        skeleton_edit_vertices_begun(&(SkeletonEditCfg){
            .state = args->state, .owns = args->owns, .skeleton = args->skeleton, .context = args->context});
    }
}

void skeleton_edit_vertices_imaged_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonEditCfg own = *(const SkeletonEditCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_edit_vertices_imaged(&own);
}

int skeleton_edit_vertices_alike_called(const SkeletonEditCfg *args)
{
    const unsigned long long *const marks = skeleton_read_deform_marks(&(SkeletonReadCfg){.state = args->state});
    unsigned int slot = REDDO2D_NONE;
    unsigned int vertex = REDDO2D_NONE;
    if (marks != EMBED_NULL)
    {
        skeleton_work_vertices_nearest(&(SkeletonWorkCfg){
            .state = args->state, .args = args->args, .own_i32 = 1, .slot_out = &slot, .vertex_out = &vertex});
    }
    if (vertex >= REDDO2D_EDIT_VERTICES)
    {
        return 0;
    }
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < args->state->viewport->outline_count; at += 1u)
    {
        count = (args->state->viewport->outlines[at].slot == slot) ? args->state->viewport->outlines[at].count : count;
    }
    EMBED_CALL(r2d_skeleton_bits.alike, R2dSkeletonBitsCfg, .bits_read = marks, .words = REDDO2D_EDIT_VERTEX_WORDS,
               .at = vertex, .count = count, .bits = args->owns->shape->vertex_picks);
    skeleton_call_order_followed(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
    return 1;
}

void skeleton_edit_vertices_moved(const SkeletonEditCfg *args)
{
    const R2dSkeletonVertexRead *const read = (const R2dSkeletonVertexRead *)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = args->skeleton});
    if (pose == EMBED_NULL)
    {
        return;
    }
    float turn[3] = {0.0f, 1.0f, 1.0f};
    void (*const change)(const Reddo2dEditCfg *) =
        args->owns->vertex_drag->tooled ? reddo2d_edit_vertices.transformed : reddo2d_edit.vertices_moved;
    if (args->owns->vertex_drag->paste != EMBED_NULL)
    {
        skeleton_work_vertices_paste_put(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .pose = pose});
    }
    else
    {
        EMBED_CALL(change, Reddo2dEditCfg, .vertex_drag_read = &args->owns->vertex_drag->drag, .pose_read = pose,
                   .x = read->x, .y = read->y, .keep = read->keep, .tool = args->owns->vertex_drag->tool,
                   .axes = args->owns->vertex_drag->axes, .grip = args->owns->vertex_drag->grip,
                   .vertices_out = &args->owns->vertex_drag->made, .transform_out = turn);
    }
    const int animate = args->state->editor->mode == R2D_SKELETON_EDITOR_ANIMATE;
    if (animate)
    {
        skeleton_edit_deform_moved(&(SkeletonEditCfg){.state = args->state,
                                                      .owns = args->owns,
                                                      .skeleton = args->skeleton,
                                                      .pose = pose,
                                                      .made_read = &args->owns->vertex_drag->made});
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    if (animate)
    {
        return;
    }
    if (args->owns->vertex_drag->made.type == REDDO2D_ATTACHMENT_MESH)
    {
        skeleton_work_vertices_mesh_put(&(SkeletonWorkCfg){
            .state = args->state, .owns = args->owns, .read_read = read, .skeleton = args->skeleton, .turn = turn});
        return;
    }
    skeleton_work_vertices_put(&(SkeletonWorkCfg){.state = args->state,
                                                  .owns = args->owns,
                                                  .read_read = read,
                                                  .skeleton = args->skeleton,
                                                  .made_read = &args->owns->vertex_drag->made,
                                                  .line = args->owns->vertex_drag->line});
}

void skeleton_edit_vertices_moved_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonEditCfg own = *(const SkeletonEditCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_edit_vertices_moved(&own);
}

void skeleton_edit_vertices_released(const SkeletonEditCfg *args)
{
    // a press in empty space that no drag follows deselects the vertices, and keeps the attachment
    if (args->owns->vertex_drag->held && args->owns->vertex_drag->tooled && !args->owns->vertex_drag->moved)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->shape->vertex_picks, .val = 0,
                   .bytes = EMBED_SIZEOF(args->owns->shape->vertex_picks));
    }
    args->owns->vertex_drag->tooled = 0;
    args->owns->vertex_drag->held = 0;
    args->owns->vertex_drag->written = 0;
}

void skeleton_edit_vertices_row_shaped(const SkeletonEditCfg *args)
{
    const R2dSkeletonVertexRead *const read = (const R2dSkeletonVertexRead *)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = args->skeleton});
    unsigned int found = REDDO2D_NONE;
    unsigned int kept = REDDO2D_NONE;
    for (unsigned int at = 0u; (pose != EMBED_NULL) && (at < args->skeleton->count.attachments); at += 1u)
    {
        const Reddo2dAttachment *const attachment = &args->skeleton->attachments[at];
        const int shown =
            (attachment->line == read->line) &&
            skeleton_read_vertices_typed(&(SkeletonReadCfg){.state = args->state, .type = attachment->type}) &&
            (pose->slots[attachment->slot].attachment == at);
        found = shown ? attachment->slot : found;
        kept = shown ? at : kept;
    }
    if (pose != EMBED_NULL)
    {
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
    if (found == REDDO2D_NONE)
    {
        skeleton_edit_shape_cleared(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
        skeleton_work_wires_read(&(SkeletonWorkCfg){
            .state = args->state, .owns = args->owns, .skeleton = args->skeleton, .selected = REDDO2D_NONE});
        return;
    }
    skeleton_edit_vertices_shaped(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .slot_u32 = found});
    skeleton_edit_vertices_kept(
        &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .attachment = &args->skeleton->attachments[kept]});
    skeleton_work_wires_read(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = args->skeleton, .selected = kept});
}

void skeleton_edit_vertices_row_shaped_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonEditCfg own = *(const SkeletonEditCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_edit_vertices_row_shaped(&own);
}

void skeleton_edit_weights_boned_called(const SkeletonEditCfg *args)
{
    (void)args->args;
    if (!skeleton_read_weighing(&(SkeletonReadCfg){.state = args->state}) || (args->state->weights->picks == 0ULL))
    {
        return;
    }
    unsigned long long vertices[REDDO2D_EDIT_VERTEX_WORDS] = {0ULL};
    EMBED_CALL(reddo2d_weights_tool.boned, Reddo2dWeightsToolCfg, .weights_read = args->state->weights_table,
               .bone_picks = args->state->weights->picks, .picks_out = vertices);
    skeleton_edit_paths_picks_put(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .vertex = REDDO2D_NONE});
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->shape->vertex_picks, .src = vertices,
               .bytes = EMBED_SIZEOF(vertices));
    for (unsigned int other = 0u; other < args->state->weights_others->count; other += 1u)
    {
        unsigned long long *const picks = skeleton_work_weights_vertices(&(SkeletonWorkCfg){
            .state = args->state, .owns = args->owns, .slot = args->state->weights_others->slot[other]});
        if (picks != EMBED_NULL)
        {
            EMBED_CALL(reddo2d_weights_tool.boned, Reddo2dWeightsToolCfg,
                       .weights_read = &args->state->weights_others->cell[other],
                       .bone_picks =
                           skeleton_read_weights_other_picks(&(SkeletonReadCfg){.state = args->state, .other = other}),
                       .picks_out = picks);
        }
    }
    skeleton_call_order_followed(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
}

int skeleton_edit_weights_emptied_called(const SkeletonEditCfg *args)
{
    (void)args->args;
    const int empties = skeleton_read_weighing(&(SkeletonReadCfg){.state = args->state}) &&
                        skeleton_read_weights_vertexed(&(SkeletonReadCfg){.state = args->state});
    if (empties)
    {
        skeleton_edit_paths_picks_put(
            &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .vertex = REDDO2D_NONE});
        skeleton_call_order_followed(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
    }
    return empties;
}
