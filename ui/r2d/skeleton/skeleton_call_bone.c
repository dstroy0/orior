// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_call_bone.c: the calls of the view on the bones, their tools and their numbers
#include "skeleton_call.h"

void skeleton_call_bone_pressed(const SkeletonCallCfg *args)
{
    SkeletonBoneRead *const read = (SkeletonBoneRead *)args->context;
    read->bone = EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = args->skeleton,
                            .kind = REDDO2D_SKELETON_BONE, .line = args->own_bone->cursor);
    const int first = args->skeleton->count.bones == 0u;
    const unsigned int parent = skeleton_read_bone_first(&(SkeletonReadCfg){.state = args->state});
    if (((read->args->keep & R2D_SKELETON_CREATE_AGAIN) == 0u) && (parent < args->skeleton->count.bones) &&
        (skeleton_read_slot_first(&(SkeletonReadCfg){.state = args->state}) < args->skeleton->count.slots))
    {
        read->bone = parent;
        args->own_bone->cursor = args->skeleton->bones[parent].line;
        args->own_bone->slotted =
            EMBED_CALL(r2d_skeleton_bone_change.slotted, R2dSkeletonBoneChangeCfg, .skeleton_read = args->skeleton,
                       .run = &read->run, .bone = parent,
                       .slot = skeleton_read_slot_first(&(SkeletonReadCfg){.state = args->state}),
                       .slot_picks_read = args->state->picks->slot_picks, .rode_out = args->own_bone->rode);
        return;
    }
    if (((read->args->keep & R2D_SKELETON_CREATE_AGAIN) != 0u) || ((read->bone == REDDO2D_NONE) && !first))
    {
        return;
    }
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton});
    if (pose != NULL)
    {
        EMBED_CALL(r2d_skeleton_bone_change.made, R2dSkeletonBoneChangeCfg, .skeleton_read = args->skeleton,
                   .run = &read->run, .pose = pose, .bone = read->bone, .x = read->args->x, .y = read->args->y);
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

void skeleton_call_bone_pressed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_bone_pressed(&own);
}

void skeleton_call_bone_drawn(const SkeletonCallCfg *args)
{
    SkeletonBoneRead *const read = (SkeletonBoneRead *)args->context;
    read->bone = EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = args->skeleton,
                            .kind = REDDO2D_SKELETON_BONE, .line = args->own_bone->line);
    Reddo2dPose *const pose =
        (read->bone != REDDO2D_NONE)
            ? skeleton_work_pose_made(&(SkeletonWorkCfg){
                  .state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton})
            : NULL;
    if (pose == NULL)
    {
        return;
    }
    skeleton_work_bone_values_kept(
        &(SkeletonWorkCfg){.state = args->state, .own_bone = args->own_bone, .pose_out = pose});
    read->changed =
        EMBED_CALL(reddo2d_edit_bone.drawn, Reddo2dEditCfg, .poses = pose, .bone = read->bone,
                   .values_read = &args->own_bone->local[read->bone], .places_read = args->own_bone->from,
                   .x = read->args->x, .y = read->args->y, .grip = read->args->grip, .values_out = &read->values);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

void skeleton_call_bone_drawn_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_bone_drawn(&own);
}

void skeleton_call_bone_stretched(const SkeletonCallCfg *args)
{
    SkeletonBoneRead *const read = (SkeletonBoneRead *)args->context;
    const unsigned int bone =
        EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = args->skeleton,
                   .kind = REDDO2D_SKELETON_BONE, .line = args->own_bone->line);
    Reddo2dPose *const pose =
        (bone != REDDO2D_NONE)
            ? skeleton_work_pose_made(&(SkeletonWorkCfg){
                  .state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton})
            : NULL;
    if (pose == NULL)
    {
        return;
    }
    skeleton_work_bone_values_kept(
        &(SkeletonWorkCfg){.state = args->state, .own_bone = args->own_bone, .pose_out = pose});
    EMBED_CALL(r2d_skeleton_bone_change.stretched, R2dSkeletonBoneChangeCfg, .skeleton_read = args->skeleton,
               .run = &read->run, .pose = pose, .bone = bone, .from_read = args->own_bone->from, .x = read->args->x,
               .y = read->args->y, .keep = read->args->keep, .picks_read = args->own_bone->picks,
               .touched_out = args->own_bone->touched);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

void skeleton_call_bone_stretched_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_bone_stretched(&own);
}

void skeleton_call_bone_parent_names_read(const SkeletonCallCfg *args)
{
    BoneParentRead *const read = (BoneParentRead *)args->context;
    // a text that changed since the last read of the tree moves nothing
    if ((read->parent >= args->skeleton->count.bones) ||
        (args->skeleton->count.bones != skeleton_read_bone_count(&(SkeletonReadCfg){.state = args->state})))
    {
        return;
    }
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = read->name, .src = args->skeleton->bones[read->parent].name,
               .cap = REDDO2D_CHAIN_BYTES);
    static const unsigned long long s_none[R2D_SKELETON_PICK_WORDS] = {0ULL};
    (*args->own_parent_count) =
        EMBED_CALL(r2d_skeleton_bone_change.moving, R2dSkeletonBoneChangeCfg, .skeleton_read = args->skeleton,
                   .bone = read->lead, .parent = read->parent,
                   .picks_read = skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state})
                                     ? args->state->picks->bone_picks
                                     : s_none,
                   .names_out = args->own_parent_names);
}

void skeleton_call_bone_parent_names_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_bone_parent_names_read(&own);
}

void skeleton_call_bone_parent_moved(const SkeletonCallCfg *args)
{
    BoneParentRead *const read = (BoneParentRead *)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton});
    if (pose != NULL)
    {
        EMBED_CALL(r2d_skeleton_bone_change.parented, R2dSkeletonBoneChangeCfg, .skeleton_read = args->skeleton,
                   .run = &read->run, .pose = pose, .parent_name = read->name,
                   .name_out = args->own_parent_names[read->at]);
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

void skeleton_call_bone_parent_moved_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_bone_parent_moved(&own);
}

void skeleton_call_bone_parent_picks_read(const SkeletonCallCfg *args)
{
    BoneParentRead *const read = (BoneParentRead *)args->context;
    for (unsigned int at = 0u; at < (*args->state->parent_count); at += 1u)
    {
        const unsigned int bone =
            EMBED_CALL(reddo2d_skeleton_line.named, Reddo2dSkeletonLineCfg, .skeleton_read = args->skeleton,
                       .kind = REDDO2D_SKELETON_BONE, .name = args->state->parent_names[at]);
        if (bone != REDDO2D_NONE)
        {
            read->picks[bone / 64u] |= 1ULL << (bone % 64u);
            read->run.line = args->skeleton->bones[bone].line;
        }
    }
}

void skeleton_call_bone_parent_picks_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_bone_parent_picks_read(&own);
}

void skeleton_call_bone_parent_grown(const SkeletonCallCfg *args)
{
    BoneParentRead *const read = (BoneParentRead *)args->context;
    if ((read->lead >= args->skeleton->count.bones) ||
        (args->skeleton->count.bones != skeleton_read_bone_count(&(SkeletonReadCfg){.state = args->state})))
    {
        return;
    }
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton});
    if (pose != NULL)
    {
        EMBED_CALL(r2d_skeleton_bone_change.grown, R2dSkeletonBoneChangeCfg, .skeleton_read = args->skeleton,
                   .run = &read->run, .pose = pose, .bone = read->lead);
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

void skeleton_call_bone_parent_grown_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_bone_parent_grown(&own);
}

void skeleton_call_compensate_posed(const SkeletonCallCfg *args)
{
    (void)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton});
    if (pose == NULL)
    {
        return;
    }
    for (unsigned int at = 0u; at < args->skeleton->count.bones; at += 1u)
    {
        args->own_compensate->local[at] = pose->bones[at].local;
    }
    skeleton_work_deform_pressed(&(SkeletonWorkCfg){.state = args->state, .own_deform = args->own_deform});
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    args->own_compensate->held = 1;
}

void skeleton_call_compensate_posed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_compensate_posed(&own);
}

void skeleton_call_compensate_text_kept(const SkeletonCallCfg *args)
{
    // a text is under REDDO2D_FILE_BYTES, and so the bytes are far inside a size
    const size_t bytes = (size_t)args->args->length;
    args->own_compensate->cell = g_platform_guard->movable_buf_alloc(bytes, g_skeleton_owner);
    args->own_compensate->length = args->args->length;
    if ((args->own_compensate->cell != NULL) &&
        g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = args->own_compensate->cell, .offset = 0u, .src = args->args->text, .bytes = bytes}))
    {
        (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = args->args->text,
                         .length = args->args->length, .use = skeleton_text_use,
                         .context = &(SkeletonTextUse){skeleton_call_compensate_posed_used,
                                                       &(SkeletonCallCfg){.state = args->state,
                                                                          .own_compensate = args->own_compensate,
                                                                          .own_deform = args->own_deform,
                                                                          .own_physics = args->own_physics},
                                                       args->args->context},
                         .owner = g_skeleton_owner);
    }
}

void skeleton_call_compensate_text_kept_used(const EachTextLengthCfg *args)
{
    const SkeletonTextUse *const held = (const SkeletonTextUse *)args->context;
    EachTextLengthCfg text = *args;
    text.context = held->context;
    SkeletonCallCfg own = *(const SkeletonCallCfg *)held->call;
    own.args = &text;
    skeleton_call_compensate_text_kept(&own);
}

void skeleton_call_drag_skeleton_posed(const SkeletonCallCfg *args)
{
    SkeletonDragRead *const read = (SkeletonDragRead *)args->context;
    // the lines of a args->skeleton count from 1
    const unsigned int bone =
        EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = args->skeleton,
                   .kind = REDDO2D_SKELETON_BONE, .line = read->line + 1ULL);
    // an attachment takes the drag here only with others of the selection
    const int shaped = (bone == REDDO2D_NONE) && (args->state->shape->shape != 0u) &&
                       skeleton_read_picks_several(&(SkeletonReadCfg){.state = args->state}) &&
                       (args->state->tools->tool < REDDO2D_TOOL_SHEAR);
    Reddo2dPose *const pose = ((bone != REDDO2D_NONE) || shaped)
                                  ? g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner)
                                  : NULL;
    if (pose == NULL)
    {
        return;
    }
    skeleton_work_posed(&(SkeletonWorkCfg){
        .state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton, .pose_out = pose});
    R2dSkeletonPickedPress press = {.skeleton = args->skeleton,
                                    .pose = pose,
                                    .bone = bone,
                                    .attachment = REDDO2D_NONE,
                                    // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
                                    .line = (unsigned int)read->line + 1u,
                                    .tool = args->state->tools->tool,
                                    .axes = args->state->tools->axes,
                                    .x = read->x,
                                    .y = read->y};
    if (shaped)
    {
        press.attachment = skeleton_work_item_begun(&(SkeletonWorkCfg){.state = args->state,
                                                                       .own_bones = args->own_bones,
                                                                       .own_bones_vertices = args->own_bones_vertices,
                                                                       .press = &press,
                                                                       .slot = args->state->shape->shape - 1u,
                                                                       .drag_out = &args->own_drag->drag});
        read->begun = press.attachment != REDDO2D_NONE;
        skeleton_work_bones_begun(&(SkeletonWorkCfg){.state = args->state,
                                                     .own_bones = args->own_bones,
                                                     .own_bones_vertices = args->own_bones_vertices,
                                                     .press = &press});
        g_platform_guard->buf_release(pose, g_skeleton_owner);
        return;
    }
    // the Pose tool translates the bone from a press at its origin, and else turns its chain
    const Reddo2dPoseBone *const posed = &pose->bones[bone];
    const float across = read->x - posed->world_x;
    const float down = read->y - posed->world_y;
    const int posing = args->state->tools->tool == R2D_SKELETON_TOOL_POSE;
    const int origin = ((across * across) + (down * down)) <= (read->grip * read->grip);
    read->chained = posing && !origin;
    if (read->chained)
    {
        skeleton_work_chain_begun(&(SkeletonWorkCfg){.state = args->state,
                                                     .own_chain = args->own_chain,
                                                     .skeleton = args->skeleton,
                                                     .pose = pose,
                                                     .bone = bone});
    }
    // the Pose tool translates the dragged bone alone
    press.alone = posing;
    press.tool = posing ? REDDO2D_TOOL_TRANSLATE : args->state->tools->tool;
    EMBED_CALL(reddo2d_edit.begun, Reddo2dEditCfg, .pose_read = pose, .bone = bone, .tool = press.tool,
               .axes = args->state->tools->axes, .x = read->x, .y = read->y, .drag = &args->own_drag->drag);
    skeleton_work_bones_begun(&(SkeletonWorkCfg){.state = args->state,
                                                 .own_bones = args->own_bones,
                                                 .own_bones_vertices = args->own_bones_vertices,
                                                 .press = &press});
    read->begun = 1;
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

void skeleton_call_drag_skeleton_posed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_drag_skeleton_posed(&own);
}

int skeleton_call_handle_pressed_called(const SkeletonCallCfg *args)
{
    const float *const shown = skeleton_work_handles(
        &(SkeletonWorkCfg){.state = args->state, .own_handles = args->own_handles, .own_origin = args->own_origin});
    args->own_handles->held = ((shown != NULL) && (args->args_read->at <= 2u)) ? args->args_read->at : 0u;
    if (args->own_handles->held == 0u)
    {
        return 0;
    }
    const unsigned int way = 2u * args->own_handles->held;
    args->own_handles->origin[0] = shown[0];
    args->own_handles->origin[1] = shown[1];
    args->own_handles->way[0] = shown[way];
    args->own_handles->way[1] = shown[way + 1u];
    return 1;
}

void skeleton_call_transforms_toasted(const SkeletonCallCfg *args)
{
    const SkeletonTransforms *const transforms = args->state->transforms;
    const int vertices = transforms->holds == TRANSFORMS_VERTICES;
    const R2dSkeletonToast points = {
        .action = args->action, .things = {"Vertices", NULL}, .counts = {transforms->vertices, 0u}};
    const R2dSkeletonToast items = {.action = args->action,
                                    .things = {"Bones", "Attachments"},
                                    .counts = {transforms->bones.count, transforms->items.count}};
    skeleton_call_toasted(
        &(SkeletonCallCfg){.state = args->state, .own_toast = args->own_toast, .toast = vertices ? &points : &items});
}

unsigned int skeleton_call_values_one_put(const SkeletonCallCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    return EMBED_CALL(r2d_skeleton_value_field.put, R2dSkeletonValueFieldCfg, .pose = args->pose,
                      .drag = args->drag_out, .at = args->read_read->at, .axes = args->state->tools->axes,
                      .setup = editor->mode == R2D_SKELETON_EDITOR_SETUP, .act = args->read_read->act,
                      .operand = args->read_read->operand, .values_out = args->values);
}

void skeleton_call_values_items_put(const SkeletonCallCfg *args)
{
    unsigned int own = REDDO2D_NONE;
    Reddo2dEditDrag *kept = skeleton_work_items_kept(
        &(SkeletonWorkCfg){.state = args->state, .own_bones = args->own_bones, .at = 0u, .attachment_out = &own});
    for (unsigned int at = 1u; kept != NULL; at += 1u)
    {
        Reddo2dPoseValues values;
        const unsigned int changed = skeleton_call_values_one_put(&(SkeletonCallCfg){.state = args->state,
                                                                                     .pose = args->pose,
                                                                                     .read_read = args->read_read,
                                                                                     .drag_out = kept,
                                                                                     .values = &values});
        skeleton_work_items_put(&(SkeletonWorkCfg){.state = args->state,
                                                   .own_bones = args->own_bones,
                                                   .set_out = args->own_values_set,
                                                   .attachment = own,
                                                   .from_read = &kept->local,
                                                   .values = &values,
                                                   .changed_u32 = changed});
        kept = skeleton_work_items_kept(
            &(SkeletonWorkCfg){.state = args->state, .own_bones = args->own_bones, .at = at, .attachment_out = &own});
    }
}

void skeleton_call_values_set_made(const SkeletonCallCfg *args)
{
    const int adds = args->read_read->act == '+';
    const R2dSkeletonPickedPress press = {
        .skeleton = args->skeleton,
        .pose = args->pose_out,
        .bone = args->bone,
        .attachment = REDDO2D_NONE,
        // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
        .line = (unsigned int)args->read_read->line + 1u,
        .tool = EMBED_CALL(r2d_skeleton_value_field.tool, R2dSkeletonValueFieldCfg, .at = args->read_read->at),
        .axes = args->state->tools->axes,
        .every = !adds};
    if (!args->read_read->continues)
    {
        skeleton_work_bones_begun(&(SkeletonWorkCfg){.state = args->state,
                                                     .own_bones = args->own_bones,
                                                     .own_bones_vertices = args->own_bones_vertices,
                                                     .press = &press});
    }
    args->own_values_set->count = 0u;
    args->own_values_set->items = 0u;
    args->own_values_set->line = skeleton_read_bones_line(&(SkeletonReadCfg){.state = args->state});
    unsigned int own = REDDO2D_NONE;
    Reddo2dEditDrag *kept = skeleton_work_bones_kept(
        &(SkeletonWorkCfg){.state = args->state, .own_bones = args->own_bones, .at = 0u, .bone_out = &own});
    // the kept bones have the order of the table, and there a parent stands before its children
    for (unsigned int at = 1u; kept != NULL; at += 1u)
    {
        if (!adds)
        {
            EMBED_CALL(reddo2d_edit.begun, Reddo2dEditCfg, .pose_read = args->pose_out, .bone = own, .tool = press.tool,
                       .axes = press.axes, .drag = kept);
        }
        Reddo2dPoseValues values;
        const unsigned int changed = skeleton_call_values_one_put(&(SkeletonCallCfg){.state = args->state,
                                                                                     .pose = args->pose_out,
                                                                                     .read_read = args->read_read,
                                                                                     .drag_out = kept,
                                                                                     .values = &values});
        skeleton_work_bones_put(&(SkeletonWorkCfg){.state = args->state,
                                                   .set_out = args->own_values_set,
                                                   .bone = own,
                                                   .from_read = &kept->local,
                                                   .values = &values,
                                                   .changed_u32 = changed});
        if (!adds)
        {
            args->pose_out->bones[own].local = values;
            EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = args->pose_out);
        }
        kept = skeleton_work_bones_kept(
            &(SkeletonWorkCfg){.state = args->state, .own_bones = args->own_bones, .at = at, .bone_out = &own});
    }
    if (!adds)
    {
        // the attachments take their numbers on the changed bones
        skeleton_work_bones_begun(&(SkeletonWorkCfg){.state = args->state,
                                                     .own_bones = args->own_bones,
                                                     .own_bones_vertices = args->own_bones_vertices,
                                                     .press = &press});
    }
    skeleton_call_values_items_put(&(SkeletonCallCfg){.state = args->state,
                                                      .own_bones = args->own_bones,
                                                      .own_values_set = args->own_values_set,
                                                      .pose = args->pose_out,
                                                      .read_read = args->read_read});
}

void skeleton_call_values_posed(const SkeletonCallCfg *args)
{
    ValuesRead *const read = (ValuesRead *)args->context;
    // the lines of a args->skeleton count from 1
    const unsigned int bone =
        EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = args->skeleton,
                   .kind = REDDO2D_SKELETON_BONE, .line = read->line + 1ULL);
    unsigned int region = REDDO2D_NONE;
    const unsigned int regions =
        (args->state->editor->mode == R2D_SKELETON_EDITOR_SETUP) ? args->skeleton->count.attachments : 0u;
    for (unsigned int at = 0u; at < regions; at += 1u)
    {
        const Reddo2dAttachment *const attachment = &args->skeleton->attachments[at];
        const int own = ((unsigned long long)attachment->line == (read->line + 1ULL)) &&
                        (attachment->type == REDDO2D_ATTACHMENT_REGION);
        region = own ? at : region;
    }
    const int owned = (bone != REDDO2D_NONE) || (region != REDDO2D_NONE);
    Reddo2dPose *const pose =
        (owned || (args->state->shape->shape != 0u))
            ? skeleton_work_pose_made(&(SkeletonWorkCfg){
                  .state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton})
            : NULL;
    if (pose == NULL)
    {
        return;
    }
    Reddo2dEditDrag *const drag = &read->drag;
    const unsigned int tool = EMBED_CALL(r2d_skeleton_value_field.tool, R2dSkeletonValueFieldCfg, .at = read->at);
    int found = 1;
    if (bone != REDDO2D_NONE)
    {
        EMBED_CALL(reddo2d_edit.begun, Reddo2dEditCfg, .pose_read = pose, .bone = bone, .tool = tool,
                   .axes = args->state->tools->axes, .drag = drag);
    }
    else if (region != REDDO2D_NONE)
    {
        found = EMBED_CALL(reddo2d_edit_region.begun, Reddo2dEditCfg, .pose_read = pose, .attachment = region,
                           .tool = tool, .axes = args->state->tools->axes, .drag = drag);
    }
    else
    {
        found = skeleton_work_vertices_numbered(&(SkeletonWorkCfg){.state = args->state,
                                                                   .own_deform = args->own_deform,
                                                                   .own_vertices_taken = args->own_vertices_taken,
                                                                   .skeleton = args->skeleton,
                                                                   .pose = pose,
                                                                   .slot = args->state->shape->shape - 1u,
                                                                   .picks = args->state->shape->vertex_picks,
                                                                   .drag_out = drag});
    }
    read->together = (bone != REDDO2D_NONE) || skeleton_read_picks_several(&(SkeletonReadCfg){.state = args->state});
    if (found && read->puts && read->together)
    {
        skeleton_call_values_set_made(&(SkeletonCallCfg){.state = args->state,
                                                         .own_bones = args->own_bones,
                                                         .own_bones_vertices = args->own_bones_vertices,
                                                         .own_values_set = args->own_values_set,
                                                         .skeleton = args->skeleton,
                                                         .pose_out = pose,
                                                         .read_read = read,
                                                         .bone = bone});
    }
    else if (found && read->puts)
    {
        read->changed =
            EMBED_CALL(reddo2d_edit_values.put, Reddo2dEditCfg, .pose_read = pose, .drag = drag, .tool = tool,
                       .axes = args->state->tools->axes,
                       .options = EMBED_CALL(r2d_skeleton_value_field.second, R2dSkeletonValueFieldCfg, .at = read->at),
                       .x = read->number, .values_out = &read->values);
    }
    else if (found)
    {
        args->own_values->drag = *drag;
        EMBED_CALL(r2d_skeleton_value_field.read, R2dSkeletonValueFieldCfg, .pose = pose, .drag = drag,
                   .setup = args->state->editor->mode == R2D_SKELETON_EDITOR_SETUP,
                   .numbers_out = &args->own_values->numbers);
    }

    const unsigned int attached = (region != REDDO2D_NONE) ? VALUES_REGION : VALUES_VERTICES;
    read->kind = (bone != REDDO2D_NONE) ? VALUES_BONE : attached;
    read->found = found;
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

void skeleton_call_values_posed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_values_posed(&own);
}

int skeleton_call_values_followed(const SkeletonCallCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    // a playback shows a new frame each few milliseconds, and the fields follow it as it stops
    if (args->state->play->playing || (editor->key[0] == '\0'))
    {
        return 0;
    }
    DocumentMarks marks;
    Position cursor = {0ULL, 0ULL};
    const int placed = document_marks(editor->key, &marks) &&
                       EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = editor->key, .cursor = &cursor);
    const unsigned long long seen[VALUES_MARKS] = {placed ? marks.serial : 0ULL,
                                                   placed ? (cursor.line + 1ULL) : 0ULL,
                                                   editor->mode,
                                                   skeleton_read_place(&(SkeletonReadCfg){.state = args->state}),
                                                   args->state->skins->serial,
                                                   args->state->changes->change_serial,
                                                   editor->count,
                                                   args->state->shape->shape};
    if ((EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = args->own_values->marks, .bytes = sizeof(seen)) ==
         0) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->state->shape->vertex_picks, .other = args->own_values->picks,
                    .bytes = sizeof(args->own_values->picks)) == 0))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_values->marks, .src = seen, .bytes = sizeof(seen));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_values->picks, .src = args->state->shape->vertex_picks,
               .bytes = sizeof(args->own_values->picks));
    ValuesRead read = {.line = cursor.line};
    if (placed)
    {
        skeleton_text_used(&(SkeletonTextCfg){
            .key = editor->key,
            .use = skeleton_text_use,
            .context = &(SkeletonTextUse){skeleton_call_values_posed_used,
                                          &(SkeletonCallCfg){.state = args->state,
                                                             .own_bones = args->own_bones,
                                                             .own_bones_vertices = args->own_bones_vertices,
                                                             .own_deform = args->own_deform,
                                                             .own_physics = args->own_physics,
                                                             .own_values = args->own_values,
                                                             .own_values_set = args->own_values_set,
                                                             .own_vertices_taken = args->own_vertices_taken},
                                          &read}});
    }
    const int changes = read.found || args->own_values->present;
    args->own_values->present = read.found;
    args->own_values->kind = read.kind;
    args->own_values->line = cursor.line;
    return changes;
}
