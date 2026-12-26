// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_act_bone.c: the changes of the bones, their tools and their numbers
#include "skeleton_act.h"

void skeleton_act_picker_shown(const SkeletonActCfg *args)
{
    *args->shown_out_out = (R2dSkeletonPickerShown){.pane = R2D_SKELETON_BONE_PANE_NONE, .held = REDDO2D_NONE};
    // a pane goes with its button, and the panes of `Ghosting` go with the `Ghosting` pane
    const int offers[R2D_SKELETON_BONE_PANE_BLEND + 1u] = {
        [R2D_SKELETON_BONE_PANE_ICON] = args->bone->offered,
        [R2D_SKELETON_BONE_PANE_COLOR] = args->bone->offered,
        [R2D_SKELETON_BONE_PANE_SLOT] = args->slot_read->offered,
        [R2D_SKELETON_BONE_PANE_DARK] = args->slot_read->offered && args->slot_read->tinted,
        [R2D_SKELETON_BONE_PANE_BLEND] = args->slot_read->offered && !args->slot_read->locked};
    const int ghosts = args->own_color->pane > R2D_SKELETON_BONE_PANE_BLEND;
    const int offered = ghosts ? args->state->panes->pane[R2D_SKELETON_PANE_GHOSTING].open
                               : offers[ghosts ? 0u : args->own_color->pane];
    args->own_color->pane = offered ? args->own_color->pane : R2D_SKELETON_BONE_PANE_NONE;
    args->shown_out_out->pane = args->own_color->pane;
    if (!skeleton_read_color_picking(&(SkeletonReadCfg){.state = args->state}))
    {
        return;
    }
    const unsigned int own =
        (args->own_color->pane == R2D_SKELETON_BONE_PANE_SLOT) ? args->slot_read->color : args->bone->color;
    const unsigned int light =
        skeleton_read_color_ghosting(&(SkeletonReadCfg){.state = args->state})
            ? skeleton_read_ghosts_color(&(SkeletonReadCfg){
                  .state = args->state, .at = args->own_color->pane - R2D_SKELETON_BONE_PANE_GHOST_COLOR})
            : own;
    const unsigned int color =
        (args->own_color->pane == R2D_SKELETON_BONE_PANE_DARK) ? args->slot_read->dark : (light >> 8u);
    args->own_color->pick =
        EMBED_CALL(r2d_skeleton_color.picked, R2dSkeletonColorCfg, .pick = args->own_color->pick, .color = color);
    args->own_color->pick.alpha =
        skeleton_read_color_alphas(&(SkeletonReadCfg){.state = args->state}) ? (light & 0xffu) : 0xffu;
    skeleton_read_color_digits(&(SkeletonReadCfg){
        .state = args->state, .color = color, .alpha = args->own_color->pick.alpha, .text_out = args->own_color_text});
    args->shown_out_out->alphas = skeleton_read_color_alphas(&(SkeletonReadCfg){.state = args->state});
    args->shown_out_out->text = args->own_color_text;
    args->shown_out_out->hue = args->own_color->pick.hue;
    args->shown_out_out->saturation = args->own_color->pick.saturation;
    args->shown_out_out->value = args->own_color->pick.value;
    // a byte fits a float
    args->shown_out_out->alpha = (float)args->own_color->pick.alpha / 255.0f;
    args->shown_out_out->held = args->own_color->held;
}

int skeleton_act_bone_keys_put(const SkeletonActCfg *args)
{
    const char *const key = args->state->editor->key;
    skeleton_text_used(&(SkeletonTextCfg){
        .key = key, .use = r2d_skeleton_change.boned, .context = args->write_out, .run = &args->write_out->run});
    const unsigned int line =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = key, .run = &args->write_out->run});
    if (line != 0u)
    {
        skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = args->state, .key = key, .line_u64 = line});
        skeleton_due_put(args->own_due, SKELETON_DUE_TREE_READ);
    }
    return line != 0u;
}

int skeleton_act_bone_key_put(const SkeletonActCfg *args)
{
    const unsigned int lead = skeleton_read_bone_lead(&(SkeletonReadCfg){.state = args->state});
    if (lead == REDDO2D_NONE)
    {
        return 0;
    }
    R2dSkeletonChangeKeys write = {.key_word = args->key_word, .run = {.drag = args->drag}};
    skeleton_edit_bone_keys_picked(&(SkeletonEditCfg){
        .state = args->state, .own_picks = args->own_picks, .write_out = &write, .lead = lead, .inherits = 0});
    for (unsigned int at = 0u; at < (*args->state->bone_keys_count); at += 1u)
    {
        write.words[at] = args->word;
    }
    return skeleton_act_bone_keys_put(
        &(SkeletonActCfg){.state = args->state, .own_due = args->own_due, .write_out = &write});
}

int skeleton_act_bone_length_put(const SkeletonActCfg *args)
{
    const unsigned int lead = skeleton_read_bone_lead(&(SkeletonReadCfg){.state = args->state});
    if ((lead == REDDO2D_NONE) || (args->state->editor->mode != R2D_SKELETON_EDITOR_SETUP))
    {
        return 0;
    }
    R2dSkeletonChangeKeys write = {.key_word = "length"};
    skeleton_edit_bone_keys_picked(&(SkeletonEditCfg){
        .state = args->state, .own_picks = args->own_picks, .write_out = &write, .lead = lead, .inherits = 0});
    for (unsigned int at = 0u; at < (*args->state->bone_keys_count); at += 1u)
    {
        const float length =
            arith_max_f32(EMBED_CALL(r2d_skeleton_number.acted, R2dSkeletonNumberCfg, .act = args->act,
                                     .number = args->state->bone_keys[at].length, .operand = args->operand),
                          0.0f);
        EMBED_CALL(r2d_skeleton_number.put, R2dSkeletonNumberCfg, .number = length, .places = BONE_KEYS_PLACES,
                   .text_out = args->own_bone_lengths[at]);
        // a length that rounds to 0 is the default, and its text is a `0` alone
        const int none = (args->own_bone_lengths[at][0] == '0') && (args->own_bone_lengths[at][1] == '\0');
        write.words[at] = none ? NULL : args->own_bone_lengths[at];
    }
    return skeleton_act_bone_keys_put(
        &(SkeletonActCfg){.state = args->state, .own_due = args->own_due, .write_out = &write});
}

int skeleton_act_bone_length_stepped(const SkeletonActCfg *args)
{
    return skeleton_act_bone_length_put(&(SkeletonActCfg){.state = args->state,
                                                          .own_bone_lengths = args->own_bone_lengths,
                                                          .own_due = args->own_due,
                                                          .own_picks = args->own_picks,
                                                          .act = '+',
                                                          .operand = args->steps});
}

void skeleton_act_split_shown(const SkeletonActCfg *args)
{
    unsigned long long picks[REDDO2D_POSE_BONE_WORDS] = {0ULL};
    *args->shown_out_split_shown = (R2dSkeletonSplitShown){
        .offered = skeleton_read_split_offered(&(SkeletonReadCfg){.state = args->state, .picks_out = picks}) ? 1u : 0u,
        .open = skeleton_work_split_kept(&(SkeletonWorkCfg){.state = args->state, .own_split = args->own_split}),
        .options = skeleton_read_split_options(&(SkeletonReadCfg){.state = args->state}),
        .count = skeleton_read_split_count(&(SkeletonReadCfg){.state = args->state}),
        .share = EMBED_CALL(r2d_skeleton_split_number.share, R2dSkeletonSplitCfg, .pane = args->own_split),
        .held = args->own_split->held,
        .text =
            skeleton_work_split_text(&(SkeletonWorkCfg){.state = args->state, .own_split_text = args->own_split_text})};
}

unsigned long long skeleton_act_bones_picked_called(const SkeletonActCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    unsigned long long bit = 0ULL;
    unsigned long long *const word = skeleton_edit_picks_line(&(SkeletonEditCfg){
        .state = args->state, .own_picks = args->own_picks, .line_u64 = args->args->line, .bit = &bit});
    if (word == NULL)
    {
        return 0ULL;
    }
    if (!skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state}))
    {
        // the bone or the attachment of the cursor is a selection too, and Ctrl adds to it
        unsigned long long lit = 0ULL;
        unsigned long long *const cursor =
            args->args->adds
                ? skeleton_edit_picks_line(&(SkeletonEditCfg){
                      .state = args->state,
                      .own_picks = args->own_picks,
                      .line_u64 = skeleton_read_picks_cursor(&(SkeletonReadCfg){.state = args->state}) + 1ULL,
                      .bit = &lit})
                : NULL;
        skeleton_act_picks_emptied(&(SkeletonActCfg){.state = args->state, .own_picks = args->own_picks});
        if (cursor != NULL)
        {
            *cursor |= lit;
            skeleton_edit_picks_first_kept(&(SkeletonEditCfg){.state = args->state, .own_picks = args->own_picks});
        }
    }
    else if (!args->args->adds && ((*word & bit) == 0ULL))
    {
        skeleton_act_picks_emptied(&(SkeletonActCfg){.state = args->state, .own_picks = args->own_picks});
    }
    *word = args->args->adds ? (*word ^ bit) : (*word | bit);
    skeleton_edit_picks_first_kept(&(SkeletonEditCfg){.state = args->state, .own_picks = args->own_picks});
    unsigned long long line = ((*word & bit) != 0ULL) ? args->args->line : 0ULL;
    for (unsigned int at = 0u; (line == 0ULL) && (at < editor->head.bones); at += 1u)
    {
        const int picked = ((*skeleton_edit_picks_word(
                                 &(SkeletonEditCfg){.state = args->state, .own_picks = args->own_picks, .bone = at}) >>
                             (at % 64u)) &
                            1ULL) != 0ULL;
        line = picked ? editor->head.bone_lines[at] : line;
    }
    for (unsigned int row = 0u; (line == 0ULL) && (row < args->state->tree->rows); row += 1u)
    {
        unsigned long long own = 0ULL;
        const unsigned long long *const held = skeleton_edit_picks_row(
            &(SkeletonEditCfg){.state = args->state, .own_picks = args->own_picks, .row = row, .bit = &own});
        line = ((held != NULL) && ((*held & own) != 0ULL)) ? args->state->tree->tree[row].line : line;
    }
    // the view puts the cursor on the statement of the bone, at its line from 0
    args->own_picks->pick_cursor = (line != 0ULL) ? (line - 1ULL) : (unsigned long long)REDDO2D_NONE;
    return line;
}

void skeleton_act_items_boxed(const SkeletonActCfg *args)
{
    R2dSkeletonVertexRead read = {.called = skeleton_edit_items_boxed_used,
                                  .call = &(SkeletonEditCfg){.state = args->state, .own_picks = args->own_picks}};
    if (args->state->viewport->outline_count != 0u)
    {
        skeleton_act_vertices_each(
            &(SkeletonActCfg){.state = args->state, .key = args->state->editor->key, .read_vertex_read = &read});
    }
}

const Reddo2dEditDrag *skeleton_act_transforms_item(const SkeletonActCfg *args)
{
    const int alone =
        (args->state->shape->shape != 0u) && !skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state});
    if (!alone)
    {
        return skeleton_work_items_kept(&(SkeletonWorkCfg){
            .state = args->state, .own_bones = args->own_bones, .at = args->at, .attachment_out = args->own_out});
    }
    *args->own_out = (args->at == 0u)
                         ? skeleton_work_item_begun(&(SkeletonWorkCfg){.state = args->state,
                                                                       .own_bones = args->own_bones,
                                                                       .own_bones_vertices = args->own_bones_vertices,
                                                                       .press = args->press_read,
                                                                       .slot = args->state->shape->shape - 1u,
                                                                       .drag_out = args->own_transforms_alone})
                         : REDDO2D_NONE;
    return (*args->own_out != REDDO2D_NONE) ? args->own_transforms_alone : NULL;
}

void skeleton_act_transforms_bones_copied(const SkeletonActCfg *args)
{
    SkeletonTransforms *const transforms = args->own_transforms;
    const R2dSkeletonPickedPress press = skeleton_read_transforms_press(
        &(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton, .pose = args->pose});
    skeleton_work_bones_begun(&(SkeletonWorkCfg){.state = args->state,
                                                 .own_bones = args->own_bones,
                                                 .own_bones_vertices = args->own_bones_vertices,
                                                 .press = &press});
    unsigned int own = REDDO2D_NONE;
    unsigned int other = REDDO2D_NONE;
    if ((skeleton_work_bones_kept(&(SkeletonWorkCfg){
             .state = args->state, .own_bones = args->own_bones, .at = 0u, .bone_out = &own}) == NULL) &&
        (skeleton_act_transforms_item(&(SkeletonActCfg){.state = args->state,
                                                        .own_bones = args->own_bones,
                                                        .own_bones_vertices = args->own_bones_vertices,
                                                        .own_transforms_alone = args->own_transforms_alone,
                                                        .press_read = &press,
                                                        .at = 0u,
                                                        .own_out = &other}) == NULL))
    {
        return;
    }
    transforms->bones.count = 0u;
    transforms->items.count = 0u;
    const Reddo2dEditDrag *kept = skeleton_work_bones_kept(
        &(SkeletonWorkCfg){.state = args->state, .own_bones = args->own_bones, .at = 0u, .bone_out = &own});
    for (unsigned int at = 1u; kept != NULL; at += 1u)
    {
        EMBED_CALL(r2d_skeleton_transform_copy.put, R2dSkeletonTransformCopyCfg, .copied_out = &transforms->bones,
                   .name = args->skeleton->bones[own].name, .drag = kept);
        kept = skeleton_work_bones_kept(
            &(SkeletonWorkCfg){.state = args->state, .own_bones = args->own_bones, .at = at, .bone_out = &own});
    }
    kept = skeleton_act_transforms_item(&(SkeletonActCfg){.state = args->state,
                                                          .own_bones = args->own_bones,
                                                          .own_bones_vertices = args->own_bones_vertices,
                                                          .own_transforms_alone = args->own_transforms_alone,
                                                          .press_read = &press,
                                                          .at = 0u,
                                                          .own_out = &own});
    for (unsigned int at = 1u; kept != NULL; at += 1u)
    {
        EMBED_CALL(r2d_skeleton_transform_copy.put, R2dSkeletonTransformCopyCfg, .copied_out = &transforms->items,
                   .name = args->skeleton->slots[args->skeleton->attachments[own].slot].name, .drag = kept);
        kept = skeleton_act_transforms_item(&(SkeletonActCfg){.state = args->state,
                                                              .own_bones = args->own_bones,
                                                              .own_bones_vertices = args->own_bones_vertices,
                                                              .own_transforms_alone = args->own_transforms_alone,
                                                              .press_read = &press,
                                                              .at = at,
                                                              .own_out = &own});
    }
    transforms->holds = TRANSFORMS_BONES;
}

void skeleton_act_transforms_copied(const SkeletonActCfg *args)
{
    R2dSkeletonVertexRead *const read = (R2dSkeletonVertexRead *)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton});
    if (pose == NULL)
    {
        return;
    }
    const unsigned int before = args->own_transforms->holds;
    args->own_transforms->holds = TRANSFORMS_NONE;
    if ((args->state->shape->shape != 0u) && (args->state->transforms_order->count != 0u))
    {
        skeleton_work_transforms_vertices_copied(
            &(SkeletonWorkCfg){.state = args->state,
                               .own_transforms = args->own_transforms,
                               .own_transforms_vertices = args->own_transforms_vertices,
                               .skeleton = args->skeleton,
                               .pose = pose});
    }
    else
    {
        skeleton_act_transforms_bones_copied(&(SkeletonActCfg){.state = args->state,
                                                               .own_bones = args->own_bones,
                                                               .own_bones_vertices = args->own_bones_vertices,
                                                               .own_transforms = args->own_transforms,
                                                               .own_transforms_alone = args->own_transforms_alone,
                                                               .skeleton = args->skeleton,
                                                               .pose = pose});
    }
    read->answer = (args->own_transforms->holds != TRANSFORMS_NONE) ? 1u : 0u;
    args->own_transforms->holds = (read->answer != 0u) ? args->own_transforms->holds : before;
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

void skeleton_act_transforms_copied_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonActCfg own = *(const SkeletonActCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_act_transforms_copied(&own);
}

void skeleton_act_transforms_items_pasted(const SkeletonActCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->press_read->skeleton;
    const R2dSkeletonTransformCopied *const copied = &args->state->transforms->items;
    unsigned int own = REDDO2D_NONE;
    int named = 1;
    const Reddo2dEditDrag *kept =
        skeleton_act_transforms_item(&(SkeletonActCfg){.state = args->state,
                                                       .own_bones = args->own_bones,
                                                       .own_bones_vertices = args->own_bones_vertices,
                                                       .own_transforms_alone = args->own_transforms_alone,
                                                       .press_read = args->press_read,
                                                       .at = 0u,
                                                       .own_out = &own});
    for (unsigned int at = 1u; named && (kept != NULL); at += 1u)
    {
        named = EMBED_CALL(r2d_skeleton_transform_copy.named, R2dSkeletonTransformCopyCfg, .copied = copied,
                           .name = skeleton->slots[skeleton->attachments[own].slot].name);
        kept = skeleton_act_transforms_item(&(SkeletonActCfg){.state = args->state,
                                                              .own_bones = args->own_bones,
                                                              .own_bones_vertices = args->own_bones_vertices,
                                                              .own_transforms_alone = args->own_transforms_alone,
                                                              .press_read = args->press_read,
                                                              .at = at,
                                                              .own_out = &own});
    }
    kept = skeleton_act_transforms_item(&(SkeletonActCfg){.state = args->state,
                                                          .own_bones = args->own_bones,
                                                          .own_bones_vertices = args->own_bones_vertices,
                                                          .own_transforms_alone = args->own_transforms_alone,
                                                          .press_read = args->press_read,
                                                          .at = 0u,
                                                          .own_out = &own});
    for (unsigned int at = 1u; kept != NULL; at += 1u)
    {
        const char *const name = skeleton->slots[skeleton->attachments[own].slot].name;
        const Reddo2dEditTransform *const copy =
            EMBED_CALL(r2d_skeleton_transform_copy.given, R2dSkeletonTransformCopyCfg, .copied = copied, .at = at - 1u,
                       .name = name, .by_name = named);
        if (copy != NULL)
        {
            Reddo2dPoseValues values;
            const unsigned int changed = EMBED_CALL(reddo2d_edit_transform.pasted, Reddo2dEditCfg, .drag_read = kept,
                                                    .copy_read = copy, .axes = args->axes, .values_out = &values);
            skeleton_work_items_put(&(SkeletonWorkCfg){.state = args->state,
                                                       .own_bones = args->own_bones,
                                                       .set_out = args->own_transforms_set,
                                                       .attachment = own,
                                                       .from_read = &kept->local,
                                                       .values = &values,
                                                       .changed_u32 = changed});
        }
        kept = skeleton_act_transforms_item(&(SkeletonActCfg){.state = args->state,
                                                              .own_bones = args->own_bones,
                                                              .own_bones_vertices = args->own_bones_vertices,
                                                              .own_transforms_alone = args->own_transforms_alone,
                                                              .press_read = args->press_read,
                                                              .at = at,
                                                              .own_out = &own});
    }
}

void skeleton_act_transforms_pasted(const SkeletonActCfg *args)
{
    const R2dSkeletonVertexRead *const read = (const R2dSkeletonVertexRead *)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton});
    if (pose == NULL)
    {
        return;
    }
    const R2dSkeletonPickedPress press = skeleton_read_transforms_press(
        &(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton, .pose = pose});
    skeleton_work_bones_begun(&(SkeletonWorkCfg){.state = args->state,
                                                 .own_bones = args->own_bones,
                                                 .own_bones_vertices = args->own_bones_vertices,
                                                 .press = &press});
    args->own_transforms_set->line = skeleton_read_bones_line(&(SkeletonReadCfg){.state = args->state});
    skeleton_work_transforms_bones_pasted(&(SkeletonWorkCfg){.state = args->state,
                                                             .own_bones = args->own_bones,
                                                             .own_transforms_set = args->own_transforms_set,
                                                             .press = &press,
                                                             .pose_out = pose,
                                                             .axes = read->at});
    skeleton_work_bones_begun(&(SkeletonWorkCfg){.state = args->state,
                                                 .own_bones = args->own_bones,
                                                 .own_bones_vertices = args->own_bones_vertices,
                                                 .press = &press});
    skeleton_act_transforms_items_pasted(&(SkeletonActCfg){.state = args->state,
                                                           .own_bones = args->own_bones,
                                                           .own_bones_vertices = args->own_bones_vertices,
                                                           .own_transforms_alone = args->own_transforms_alone,
                                                           .own_transforms_set = args->own_transforms_set,
                                                           .press_read = &press,
                                                           .axes = read->at});
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

void skeleton_act_transforms_pasted_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonActCfg own = *(const SkeletonActCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_act_transforms_pasted(&own);
}
