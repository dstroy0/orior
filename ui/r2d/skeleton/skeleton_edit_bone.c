// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_edit_bone.c: the edits of the bones, their tools and their numbers
#include "skeleton_edit.h"

int skeleton_edit_bone_tipped_called(const SkeletonEditCfg *args)
{
    const unsigned int bone = skeleton_read_bone_tipped(&(SkeletonReadCfg){.state = args->state, .args = args->args});
    if (bone == REDDO2D_NONE)
    {
        return 0;
    }
    const SkeletonEditor *const editor = args->state->editor;
    skeleton_work_bone_begun(&(SkeletonWorkCfg){
        .state = args->state, .own_bone = args->own_bone, .args = args->args, .held = BONE_STRETCHED});
    args->own_bone->cursor = skeleton_read_cursor_line(&(SkeletonReadCfg){.state = args->state});
    args->own_bone->line = editor->head.bone_lines[bone];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_bone->picks, .val = 0, .bytes = sizeof(args->own_bone->picks));
    for (unsigned int at = 0u; at < editor->head.bones; at += 1u)
    {
        const int picked = skeleton_edit_bone_picked(
                               &(SkeletonEditCfg){.state = args->state, .own_picks = args->own_picks, .bone = at}) ||
                           (at == bone);
        args->own_bone->picks[(at / 64u) % R2D_SKELETON_PICK_WORDS] |= (unsigned long long)picked << (at % 64u);
    }
    return 1;
}

void skeleton_edit_bone_keys_picked(const SkeletonEditCfg *args)
{
    args->write_out->count = (*args->state->bone_keys_count);
    args->write_out->line = args->state->editor->head.bone_lines[args->lead];
    for (unsigned int at = 0u; at < (*args->state->bone_keys_count); at += 1u)
    {
        const int takes =
            ((at == args->lead) || skeleton_edit_bone_picked(&(SkeletonEditCfg){
                                       .state = args->state, .own_picks = args->own_picks, .bone = at})) &&
            !(args->inherits && args->state->bone_keys[at].bound);
        // a truth is 1 or 0
        args->write_out->picks[at / 64u] |= (unsigned long long)takes << (at % 64u);
    }
}

void skeleton_edit_compensate_deformed(const SkeletonEditCfg *args)
{
    for (unsigned int at = 0u; at < args->skeleton->count.attachments; at += 1u)
    {
        if (EMBED_CALL(reddo2d_edit_compensation.deformed, Reddo2dEditCfg, .poses = args->poses,
                       .vertex_picks = args->picks, .items_read = args->read->set->item,
                       .count = args->read->set->items, .bones = args->read->set->rode,
                       .options = skeleton_read_compensate_options(&(SkeletonReadCfg){.state = args->state}),
                       .attachment = at, .vertices_out = args->own_compensate_made))
        {
            skeleton_edit_deform_moved(&(SkeletonEditCfg){.state = args->state,
                                                          .own_changes = args->own_changes,
                                                          .own_deform = args->own_deform,
                                                          .skeleton = args->skeleton,
                                                          .pose = &args->poses[0],
                                                          .made_read = args->own_compensate_made});
        }
    }
    if (args->state->tools->auto_key != 0)
    {
        skeleton_work_deform_keying(&(SkeletonWorkCfg){.state = args->state, .own_deform = args->own_deform});
    }
}

int skeleton_edit_bone_picked(const SkeletonEditCfg *args)
{
    return skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state}) && (args->bone < REDDO2D_BONES) &&
           (((*skeleton_edit_picks_word(
                  &(SkeletonEditCfg){.state = args->state, .own_picks = args->own_picks, .bone = args->bone}) >>
              (args->bone % 64u)) &
             1ULL) != 0ULL);
}

void skeleton_edit_items_boxed(const SkeletonEditCfg *args)
{
    (void)args->context;
    // Shear and the Pose tool take no image, and a kind with its selection off takes no box
    const int images =
        (args->state->tools->tool < REDDO2D_TOOL_SHEAR) &&
        skeleton_read_option_on(&(SkeletonReadCfg){
            .state = args->state, .kind = R2D_SKELETON_OPTION_IMAGES, .column = R2D_SKELETON_OPTION_SELECT});
    const int others =
        skeleton_read_option_on(&(SkeletonReadCfg){
            .state = args->state, .kind = R2D_SKELETON_OPTION_OTHERS, .column = R2D_SKELETON_OPTION_SELECT}) &&
        skeleton_read_option_on(&(SkeletonReadCfg){
            .state = args->state, .kind = R2D_SKELETON_OPTION_OTHERS, .column = R2D_SKELETON_OPTION_SHOW});
    EMBED_CALL(r2d_skeleton_frame_outline.boxed, R2dSkeletonFrameOutlineCfg, .skeleton_read = args->skeleton,
               .outlines_read = args->state->viewport->outlines, .count = args->state->viewport->outline_count,
               .places_read = args->state->viewport->outline_places, .foreign_read = args->state->skins->foreign,
               .drag_read = args->own_picks->bone_box, .images = images, .others = others,
               .slots_out = args->own_picks->slot_picks);
}

void skeleton_edit_items_boxed_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonEditCfg own = *(const SkeletonEditCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_edit_items_boxed(&own);
}
