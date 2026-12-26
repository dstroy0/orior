// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_call_mesh.c: the calls of the view on the vertices, the meshes and their weights
#include "skeleton_call.h"

void skeleton_call_mesh_change_made(const SkeletonCallCfg *args)
{
    MeshRead *const read = (MeshRead *)args->context;
    const unsigned int at =
        EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = args->skeleton,
                   .kind = REDDO2D_LINE_ATTACHMENT, .line = read->line);
    Reddo2dPose *const pose =
        (at != REDDO2D_NONE) ? skeleton_work_pose_made(&(SkeletonWorkCfg){
                                   .state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton})
                             : NULL;
    if (pose != NULL)
    {
        float size[2];
        skeleton_read_mesh_image_read(
            &(SkeletonReadCfg){.state = args->state, .attachment = &args->skeleton->attachments[at], .size_out = size});
        EMBED_CALL(r2d_skeleton_attachment_change.meshed, R2dSkeletonAttachmentChangeCfg,
                   .skeleton_read = args->skeleton, .run = &read->run, .line = read->line, .pose_read = pose,
                   .size_read = size);
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

void skeleton_call_mesh_change_made_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_mesh_change_made(&own);
}

void skeleton_call_mesh_begun(const SkeletonCallCfg *args)
{
    MeshEditRead *const read = (MeshEditRead *)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton});
    if (pose == NULL)
    {
        return;
    }
    SkeletonMeshEdit *const edit = args->own_mesh_edit;
    read->done = (skeleton_read_mesh_text_taken(&(SkeletonReadCfg){.state = args->state,
                                                                   .skeleton = args->skeleton,
                                                                   .pose = pose,
                                                                   .line = read->line,
                                                                   .mesh_out = &edit->mesh}) != REDDO2D_NONE) &&
                 EMBED_CALL(reddo2d_edit_mesh.cornered, Reddo2dEditCfg, .skeleton_read = args->skeleton,
                            .pose_read = pose, .mesh_read = &edit->mesh, .mesh_out = &edit->corners);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

void skeleton_call_mesh_begun_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_mesh_begun(&own);
}

void skeleton_call_mesh_head_put(const SkeletonCallCfg *args)
{
    const R2dSkeletonVertexRead *const read = (const R2dSkeletonVertexRead *)args->context;
    (void)EMBED_CALL(r2d_skeleton_vertex_text.stated, R2dSkeletonVertexTextCfg, .read = read,
                     .skeleton_read = args->skeleton, .change = read->at, .write_out = args->own_vertex_write);
}

void skeleton_call_mesh_head_put_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_mesh_head_put(&own);
}

void skeleton_call_soft_read(const SkeletonCallCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const Reddo2dEditSoft soft = skeleton_read_soft(&(SkeletonReadCfg){.state = args->state});
    // the hull of a mesh is a small whole number that a float holds
    const float setting[3] = {soft.size, soft.feather, (float)soft.hull};
    const size_t bytes = 2u * (size_t)args->count * sizeof(float);
    const int same =
        (args->own_soft->shape == editor->shape) && (args->own_soft->count == args->count) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = setting, .other = args->own_soft->read_setting,
                    .bytes = sizeof(setting)) == 0) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = editor->vertex_picks, .other = args->own_soft->read_picks,
                    .bytes = sizeof(args->own_soft->read_picks)) == 0) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->own_soft->out, .other = args->own_soft->read_out,
                    .bytes = sizeof(args->own_soft->read_out)) == 0) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->places, .other = args->own_soft->places, .bytes = bytes) == 0);
    if (same)
    {
        return;
    }
    args->own_soft->shape = editor->shape;
    args->own_soft->count = args->count;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_soft->read_setting, .src = setting, .bytes = sizeof(setting));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_soft->read_picks, .src = editor->vertex_picks,
               .bytes = sizeof(args->own_soft->read_picks));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_soft->read_out, .src = args->own_soft->out,
               .bytes = sizeof(args->own_soft->read_out));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_soft->places, .src = args->places, .bytes = bytes);
    EMBED_CALL(reddo2d_edit_vertices.softened, Reddo2dEditCfg, .places_read = args->places, .count = args->count,
               .options = editor->shape_type, .vertex_picks = editor->vertex_picks, .soft_read = &soft,
               .shares_out = args->own_soft->share);
}

const float *skeleton_call_soft_shares(const SkeletonCallCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int on = ((args->own_soft->checks >> R2D_SKELETON_SOFT_ON) & 1u) != 0u;
    unsigned long long picked = 0ULL;
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        picked |= editor->vertex_picks[word];
    }
    if ((picked == 0ULL) || (editor->shape == 0u))
    {
        // the next selection starts with no vertex out of it
        EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_soft->out, .val = 0, .bytes = sizeof(args->own_soft->out));
    }
    if (!on || (picked == 0ULL) || (editor->shape_type == REDDO2D_ATTACHMENT_REGION) ||
        (skeleton_read_mesh_editing(&(SkeletonReadCfg){.state = args->state}) != 0u))
    {
        return NULL;
    }
    if (skeleton_read_vertices_held(&(SkeletonReadCfg){.state = args->state}))
    {
        return skeleton_read_vertices_shares(&(SkeletonReadCfg){.state = args->state});
    }
    unsigned int count = 0u;
    const float *const places =
        skeleton_read_origin_vertices(&(SkeletonReadCfg){.state = args->state, .count_out = &count});
    if (places == NULL)
    {
        return NULL;
    }
    if (!skeleton_read_weights_stroking(&(SkeletonReadCfg){.state = args->state}))
    {
        skeleton_call_soft_read(
            &(SkeletonCallCfg){.state = args->state, .own_soft = args->own_soft, .places = places, .count = count});
    }
    return args->own_soft->share;
}

R2dSkeletonSoftShown skeleton_call_soft_shown(const SkeletonCallCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    R2dSkeletonSoftShown shown = {
        .checks = args->own_soft->checks,
        .sliders = {args->own_soft->sliders[0], args->own_soft->sliders[1]},
        .size = skeleton_read_soft_radius(
            &(SkeletonReadCfg){.state = args->state, .share = args->own_soft->sliders[R2D_SKELETON_SOFT_SIZE]}),
        .slider = args->own_soft->slider,
        .shares = skeleton_call_soft_shares(&(SkeletonCallCfg){.state = args->state, .own_soft = args->own_soft})};
    unsigned int count = 0u;
    const float *const places =
        (args->own_soft->slider != 0u)
            ? skeleton_read_origin_vertices(&(SkeletonReadCfg){.state = args->state, .count_out = &count})
            : NULL;
    // the rings go round the middle of the selected vertices, or of each vertex where none is
    shown.placed =
        (places != NULL) && (EMBED_CALL(reddo2d_edit_vertices.centered, Reddo2dEditCfg, .places_read = places,
                                        .count = count, .options = editor->shape_type,
                                        .vertex_picks = editor->vertex_picks, .transform_out = shown.middle) != 0u);
    return shown;
}

void skeleton_call_new_begun(const SkeletonCallCfg *args)
{
    (void)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton});
    if (pose == NULL)
    {
        return;
    }
    const unsigned int at = skeleton_read_vertices_shown(
        &(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton, .pose = pose});
    args->own_new->held = (at != REDDO2D_NONE) &&
                          EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose,
                                     .slot = args->state->editor->shape - 1u, .vertices_out = &args->own_new->made);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    // a new path has no vertices and no weights, and it is open until the close
    args->own_new->made.vertices = 0u;
    args->own_new->made.numbers = 0u;
    args->own_new->made.weights = 0u;
    args->own_new->made.weighted = 0u;
    args->own_new->made.closed = 0u;
}

void skeleton_call_new_begun_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_new_begun(&own);
}

void skeleton_call_position_handles_read(const SkeletonCallCfg *args)
{
    (void)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton});
    if (pose == NULL)
    {
        return;
    }
    for (unsigned int at = 0u; at < args->skeleton->count.constraints; at += 1u)
    {
        const Reddo2dConstraint *const constraint = &args->skeleton->constraints[at];
        const int own = (constraint->kind == REDDO2D_CONSTRAINT_PATH) && (constraint->links != 0u) &&
                        ((REDDO2D_SKELETON_INDEX(constraint->target) + 1u) == args->state->editor->shape);
        R2dSkeletonPosition *const handle =
            &args->own_position->handles[args->own_position->count % REDDO2D_CONSTRAINTS];
        const unsigned int shape = own ? EMBED_CALL(reddo2d_path.handle, Reddo2dPoseCfg, .pose_read = pose,
                                                    .constraint = at, .positions_out = handle->places)
                                       : REDDO2D_PATH_NONE;
        if (shape != REDDO2D_PATH_NONE)
        {
            handle->open = shape == REDDO2D_PATH_OPEN;
            handle->bone = REDDO2D_SKELETON_INDEX(args->skeleton->links[constraint->first_link]);
            args->own_position->constraints[args->own_position->count] = at;
            args->own_position->lines[args->own_position->count] = constraint->line;
            args->own_position->count += 1u;
        }
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

void skeleton_call_position_handles_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_position_handles_read(&own);
}

void skeleton_call_position_nearest_read(const SkeletonCallCfg *args)
{
    PositionRead *const read = (PositionRead *)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton});
    if (pose == NULL)
    {
        return;
    }
    read->found = EMBED_CALL(reddo2d_path.nearest, Reddo2dPoseCfg, .pose_read = pose, .constraint = read->constraint,
                             .x = read->x, .y = read->y, .positions_out = &read->position);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

void skeleton_call_position_nearest_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_position_nearest_read(&own);
}

int skeleton_call_position_pressed_called(const SkeletonCallCfg *args)
{
    unsigned int count = 0u;
    const R2dSkeletonPosition *const handles =
        skeleton_call_positions(&(SkeletonCallCfg){.state = args->state,
                                                   .own_physics = args->own_physics,
                                                   .own_position = args->own_position,
                                                   .count_out = &count});
    float nearest = args->args_read->grip * args->args_read->grip;
    unsigned int found = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const float across = handles[at].places[0] - args->args_read->x;
        const float down = handles[at].places[1] - args->args_read->y;
        const float far = (across * across) + (down * down);
        const int nearer = far <= nearest;
        nearest = nearer ? far : nearest;
        found = nearer ? (at + 1u) : found;
    }
    if (found == 0u)
    {
        return 0;
    }
    args->own_position->held = found;
    args->own_position->from[0] = args->args_read->x;
    args->own_position->from[1] = args->args_read->y;
    args->own_position->way[0] = handles[found - 1u].places[0] - args->args_read->x;
    args->own_position->way[1] = handles[found - 1u].places[1] - args->args_read->y;
    args->own_position->moved = 0;
    args->own_position->written = 0;
    return 1;
}

int skeleton_call_weights_read(const SkeletonCallCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->pose->skeleton;
    const int meshed = skeleton->attachments[args->at].type == REDDO2D_ATTACHMENT_MESH;
    const int taken =
        meshed ? (skeleton_read_mesh_text_taken(&(SkeletonReadCfg){.state = args->state,
                                                                   .skeleton = skeleton,
                                                                   .pose = args->pose,
                                                                   .line = skeleton->attachments[args->at].line,
                                                                   .mesh_out = args->mesh_out}) != REDDO2D_NONE)
               : EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = args->pose,
                            .slot = args->slot_u32, .vertices_out = args->set_out);
    return taken &&
           EMBED_CALL(reddo2d_weights.taken, Reddo2dWeightsCfg, .pose_read = args->pose,
                      .vertices_read = meshed ? &args->mesh_out->set : args->set_out, .weights = args->weights);
}

void skeleton_call_weights_others_read(const SkeletonCallCfg *args)
{
    SkeletonWeightsOthers *const others = args->own_weights_others;
    for (unsigned int slot = 0u; slot < args->pose->skeleton->count.slots; slot += 1u)
    {
        if (skeleton_read_slot_picked(&(SkeletonReadCfg){.state = args->state, .slot = slot}))
        {
            skeleton_work_weights_other_found(&(SkeletonWorkCfg){.state = args->state,
                                                                 .own_weights_others = args->own_weights_others,
                                                                 .pose = args->pose,
                                                                 .slot = slot,
                                                                 .lead = args->lead});
        }
    }
    others->cell = (others->count == 0u)
                       ? NULL
                       : g_platform_guard->persistent_buf_alloc(2u * (size_t)others->count * sizeof(Reddo2dEditWeights),
                                                                g_skeleton_owner);
    // with no cell, the weights work on the args->lead alone
    others->count = (others->cell != NULL) ? others->count : 0u;
    unsigned int kept = 0u;
    for (unsigned int other = 0u; other < others->count; other += 1u)
    {
        Reddo2dEditWeights *const table = &others->cell[kept];
        // the read of a mesh and of vertices needs a room of its own, and no change is under way
        if (!skeleton_call_weights_read(&(SkeletonCallCfg){.state = args->state,
                                                           .pose = args->pose,
                                                           .slot_u32 = others->slot[other],
                                                           .at = others->attachment[other],
                                                           .mesh_out = args->own_mesh_made,
                                                           .set_out = args->own_weights_set_made,
                                                           .weights = table}))
        {
            continue;
        }
        others->common &=
            EMBED_CALL(reddo2d_weights_tool.matched, Reddo2dWeightsToolCfg, .weights_read = args->state->weights_table,
                       .other_read = table, .places_out = others->place[kept]);
        others->slot[kept] = others->slot[other];
        others->attachment[kept] = others->attachment[other];
        kept += 1u;
    }
    others->count = kept;
}

void skeleton_call_weights_text_read(const SkeletonCallCfg *args)
{
    (void)args->context;
    SkeletonWeights *const weights = args->own_weights;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton});
    if (pose == NULL)
    {
        return;
    }
    const unsigned int slot = args->state->editor->shape - 1u;
    // with no selection, the `slot` is past each `slot` of the args->skeleton
    const unsigned int at =
        EMBED_CALL(reddo2d_weights_tool.attached, Reddo2dWeightsToolCfg, .pose_read = pose, .slot = slot);
    weights->ready =
        (at != REDDO2D_NONE) && skeleton_call_weights_read(&(SkeletonCallCfg){.state = args->state,
                                                                              .pose = pose,
                                                                              .slot_u32 = slot,
                                                                              .at = at,
                                                                              .mesh_out = args->own_mesh_text,
                                                                              .set_out = args->own_weights_set,
                                                                              .weights = args->own_weights_table});
    if (weights->ready)
    {
        skeleton_call_weights_others_read(&(SkeletonCallCfg){.state = args->state,
                                                             .own_mesh_made = args->own_mesh_made,
                                                             .own_weights_others = args->own_weights_others,
                                                             .own_weights_set_made = args->own_weights_set_made,
                                                             .pose = pose,
                                                             .lead = at});
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    if (!weights->ready)
    {
        return;
    }
    const Reddo2dAttachment *const attachment = &args->skeleton->attachments[at];
    const char *const owner = args->skeleton->slots[slot].name;
    const int same = skeleton_work_tree_names_equal(
                         &(SkeletonWorkCfg){.state = args->state, .one_read = weights->slot, .other_read = owner}) &&
                     skeleton_work_tree_names_equal(&(SkeletonWorkCfg){
                         .state = args->state, .one_read = weights->item, .other_read = attachment->name});
    weights->line = attachment->line;
    weights->mesh = attachment->type == REDDO2D_ATTACHMENT_MESH;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = weights->slot, .src = owner, .cap = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = weights->item, .src = attachment->name, .cap = REDDO2D_CHAIN_BYTES);
    const unsigned int bones = args->own_weights_table->bones;
    for (unsigned int bone = 0u; bone < bones; bone += 1u)
    {
        const Reddo2dBone *const own = &args->skeleton->bones[args->own_weights_table->bone[bone]];
        args->own_weights_lines[bone] = own->line;
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->own_weights_names[bone], .src = own->name,
                   .cap = REDDO2D_CHAIN_BYTES);
    }
    const unsigned long long whole = (bones < 64u) ? ((1ULL << bones) - 1ULL) : ~0ULL;
    args->own_weights_others->common &= whole;
    weights->picks = same ? (weights->picks & args->own_weights_others->common) : 0ULL;
    weights->first = same ? weights->first : 0u;
    args->own_weights_table->locked =
        skeleton_work_weights_locked(&(SkeletonWorkCfg){.state = args->state,
                                                        .own_weights_locks = args->own_weights_locks,
                                                        .own_weights_names = args->own_weights_names});
}

void skeleton_call_weights_text_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_weights_text_read(&own);
}

void skeleton_call_weights_line_read(const SkeletonCallCfg *args)
{
    (void)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton});
    if (pose == NULL)
    {
        return;
    }
    const unsigned int at = EMBED_CALL(reddo2d_weights_tool.attached, Reddo2dWeightsToolCfg, .pose_read = pose,
                                       .slot = args->state->editor->shape - 1u);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    args->own_weights->line = (at != REDDO2D_NONE) ? args->skeleton->attachments[at].line : 0u;
    args->own_weights->mesh = (at != REDDO2D_NONE) && (args->skeleton->attachments[at].type == REDDO2D_ATTACHMENT_MESH);
}

void skeleton_call_weights_line_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_weights_line_read(&own);
}

void skeleton_call_weights_begun_called(const SkeletonCallCfg *args)
{
    SkeletonWeightsTool *const tool = args->own_weights_tool;
    tool->stroke = WEIGHTS_STROKE_PRESSED;
    tool->press[0] = args->args_read->x;
    tool->press[1] = args->args_read->y;
    tool->press[2] = args->args_read->grip;
    tool->last[0] = args->args_read->x;
    tool->last[1] = args->args_read->y;
    tool->adds = args->args_read->adds;
    tool->flips = args->args_read->flips;
    tool->loops = (args->args_read->keep & REDDO2D_EDIT_ANGLE) != 0u;
    tool->risen = 0.0f;
    if (skeleton_read_weighing(&(SkeletonReadCfg){.state = args->state}))
    {
        skeleton_read_weights_places_put(&(SkeletonReadCfg){
            .state = args->state, .table = args->own_weights_table, .slot = args->state->editor->shape - 1u});
        for (unsigned int other = 0u; other < args->state->weights_others->count; other += 1u)
        {
            skeleton_read_weights_places_put(&(SkeletonReadCfg){.state = args->state,
                                                                .table = &args->state->weights_others->cell[other],
                                                                .slot = args->state->weights_others->slot[other]});
        }
        skeleton_work_weights_stroke_begun(&(SkeletonWorkCfg){.state = args->state,
                                                              .own_weights_other = args->own_weights_other,
                                                              .own_weights_tool = args->own_weights_tool});
    }
}

void skeleton_call_weights_brushed(const SkeletonCallCfg *args)
{
    SkeletonWeightsTool *const tool = args->own_weights_tool;
    const Reddo2dWeightBrush brush = {
        // the brushes stand after Direct in the order of REDDO2D_BRUSH_*
        .kind = skeleton_read_weights_brush(&(SkeletonReadCfg){.state = args->state, .flips = tool->flips}) -
                R2D_SKELETON_WEIGHTS_ADD,
        .strength = args->state->weights->sliders[R2D_SKELETON_WEIGHTS_STRENGTH],
        .size = skeleton_read_weights_radius(&(SkeletonReadCfg){.state = args->state}),
        .feather = args->state->weights->sliders[R2D_SKELETON_WEIGHTS_FEATHER]};
    EMBED_CALL(
        reddo2d_weights_tool.brushed, Reddo2dWeightsToolCfg, .weights = args->own_weights_table,
        .begun_read = args->state->weights_other, .brush_read = &brush, .bone_picks = args->state->weights->picks,
        .vertex_picks = skeleton_read_weights_vertices(&(SkeletonReadCfg){.state = args->state}),
        .shares_read = skeleton_call_soft_shares(&(SkeletonCallCfg){.state = args->state, .own_soft = args->own_soft}),
        .from = {tool->last[0], tool->last[1]}, .to = {args->x, args->y});
    // with no selected vertex, the brush works on each attachment of the selection
    for (unsigned int other = 0u; (skeleton_read_weights_vertices(&(SkeletonReadCfg){.state = args->state}) == NULL) &&
                                  (other < args->state->weights_others->count);
         other += 1u)
    {
        const unsigned long long picks =
            skeleton_read_weights_other_picks(&(SkeletonReadCfg){.state = args->state, .other = other});
        if (picks != 0ULL)
        {
            EMBED_CALL(reddo2d_weights_tool.brushed, Reddo2dWeightsToolCfg,
                       .weights = &args->state->weights_others->cell[other],
                       .begun_read = &args->state->weights_others->cell[args->state->weights_others->count + other],
                       .brush_read = &brush, .bone_picks = picks, .from = {tool->last[0], tool->last[1]},
                       .to = {args->x, args->y});
        }
    }
    tool->last[0] = args->x;
    tool->last[1] = args->y;
}

int skeleton_call_weights_bones_copied(const SkeletonCallCfg *args)
{
    const unsigned int count =
        EMBED_CALL(r2d_skeleton_weight_list.copied, R2dSkeletonWeightListCfg, .names = args->own_weights_names,
                   .count = args->state->weights_table->bones, .picks = args->state->weights->picks,
                   .every = args->every, .other_names = args->own_weights_copied_names);
    args->own_weights_copied->bones = (count != 0u) ? count : args->own_weights_copied->bones;
    (*args->own_weights_copies) = (count != 0u) ? WEIGHTS_COPY_BONES : (*args->own_weights_copies);
    if (count != 0u)
    {
        skeleton_call_toasted(&(SkeletonCallCfg){
            .state = args->state,
            .own_toast = args->own_toast,
            .toast = &(R2dSkeletonToast){.action = "Copy", .things = {"Bones", NULL}, .counts = {count, 0u}}});
    }
    return count != 0u;
}

float skeleton_call_weights_slider_weight(const SkeletonCallCfg *args)
{
    return EMBED_CALL(reddo2d_weights_tool.weighed, Reddo2dWeightsToolCfg, .weights_read = args->state->weights_table,
                      .bone_picks = args->state->weights->picks,
                      .vertex_picks = skeleton_read_weights_vertices(&(SkeletonReadCfg){.state = args->state}),
                      .greatest = skeleton_read_weights_stroking(&(SkeletonReadCfg){.state = args->state}) ? 1u : 0u);
}

void skeleton_call_weights_picked_called(const SkeletonCallCfg *args)
{
    if (args->args_read->at >= args->state->weights_table->bones)
    {
        return;
    }
    const unsigned long long bit = 1ULL << args->args_read->at;
    if (args->args_read->flips)
    {
        // the release of a press on a picked bone, with no drag: of several bones it alone stays, and one bone goes
        args->own_weights->picks = (args->own_weights->picks == bit) ? 0ULL : bit;
        return;
    }
    // a press on a picked bone keeps the picks for a drag, and with `adds` it turns the bone alone
    args->own_weights->picks = args->args_read->adds
                                   ? (args->own_weights->picks ^ bit)
                                   : (((args->own_weights->picks & bit) != 0ULL) ? args->own_weights->picks : bit);
}

void skeleton_call_weights_locked_called(const SkeletonCallCfg *args)
{
    if (args->args_read->at < args->own_weights_table->bones)
    {
        (*args->own_weights_lock_count) = EMBED_CALL(
            r2d_skeleton_weight_list.turned, R2dSkeletonWeightListCfg, .names = args->own_weights_names,
            .bone = args->args_read->at, .slot = args->state->weights->slot, .item = args->state->weights->item,
            .locks = args->own_weights_locks, .lock_count = (*args->own_weights_lock_count));
        args->own_weights_table->locked =
            skeleton_work_weights_locked(&(SkeletonWorkCfg){.state = args->state,
                                                            .own_weights_locks = args->own_weights_locks,
                                                            .own_weights_names = args->own_weights_names});
    }
}
