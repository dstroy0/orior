// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_edit_pose.c: the edits of the previews and the layers of the pose
#include "skeleton_edit.h"

void skeleton_edit_hidden_read(const SkeletonEditCfg *args)
{
    SKELETON_READ_FOUND(r2d_skeleton_tree_find.undotted, .kind = REDDO2D_TREE_BONE, .bits_out = args->own_hidden->bones,
                        .words = REDDO2D_POSE_BONE_WORDS);
    SKELETON_READ_FOUND(r2d_skeleton_tree_find.undotted, .kind = REDDO2D_TREE_SLOT, .bits_out = args->own_hidden->slots,
                        .words = HIDE_SLOT_WORDS);
    SKELETON_READ_FOUND(r2d_skeleton_tree_find.undotted, .kind = REDDO2D_TREE_EVENT,
                        .bits_out = args->own_hidden->events, .words = REDDO2D_EVENTS / 64u);
    EMBED_CALL(r2d_skeleton_audio.hidden, R2dSkeletonAudioCfg, .hidden = args->own_hidden->events);
    // the rows of the draw order stand after the hierarchy, and take the dots of its slots
    EMBED_CALL(r2d_skeleton_tree_fold.drawn, R2dSkeletonTreeFoldCfg, .rows_out = args->own_tree->tree,
               .count = args->own_tree->rows, .places_read = args->own_tree->tree_places,
               .hidden_read = args->own_hidden->slots);
    for (unsigned int word = 0u; word < REDDO2D_POSE_BONE_WORDS; word += 1u)
    {
        args->own_tree->bones_viewed[word] = args->own_tree->bones_shown[word] & ~args->own_hidden->bones[word];
    }
}

void skeleton_edit_picture_drawn(const SkeletonEditCfg *args)
{
    if ((args->own_picture->attachment == REDDO2D_NONE) || args->own_picture->drawn)
    {
        return;
    }
    Raster raster = {.width = PICTURE_SIDE, .height = PICTURE_SIDE, .pixels = args->own_picture_pixels};
    args->own_picture->drawn =
        EMBED_CALL(reddo2d_bake.pictured, Reddo2dBakeCfg, .pose_bake = &args->own_viewport->pose_sheet.pose_bake,
                   .attachment = args->own_picture->attachment, .image_out = &raster,
                   .box_out = args->own_picture->box) == REDDO2D_READ;
}

void skeleton_edit_pose_sheet_ended(const SkeletonEditCfg *args)
{
    EMBED_CALL(reddo2d_sheet.pose_ended, Reddo2dSheetCfg, .sheet = &args->own_viewport->pose_sheet,
               .owner = g_skeleton_owner);
    args->own_viewport->posed = 0;
    skeleton_work_picture_ended(&(SkeletonWorkCfg){.state = args->state, .own_picture = args->own_picture});
}

void skeleton_edit_pose_bones_kept(const SkeletonEditCfg *args)
{
    args->own_viewport->outline_count =
        skeleton_read_pose_outlined(&(SkeletonReadCfg){.state = args->state,
                                                       .skeleton = args->skeleton,
                                                       .pose = args->pose,
                                                       .outlines = args->own_viewport->outlines,
                                                       .places_out = args->own_viewport->outline_places});
    for (unsigned int at = 0u; at < args->skeleton->count.bones; at += 1u)
    {
        const Reddo2dPoseBone *const bone = &args->pose->bones[at];
        // a length of a bone is far inside the range of a float
        const float length = (float)args->skeleton->bones[at].value[REDDO2D_BONE_LENGTH];
        args->own_viewport->bones[at] = (Reddo2dBakeBone){
            bone->world_x, bone->world_y, bone->world_x + (bone->a * length), bone->world_y + (bone->c * length)};
    }
}

void skeleton_edit_pose_bones_put(const SkeletonEditCfg *args)
{
    (void)args->context;
    Reddo2dPose *const pose = skeleton_work_pose_shown_made(
        &(SkeletonWorkCfg){.state = args->state, .own_physics = args->own_physics, .skeleton = args->skeleton});
    if (pose == NULL)
    {
        return;
    }
    skeleton_read_hidden_posed(&(SkeletonReadCfg){.state = args->state, .pose_out = pose});
    skeleton_edit_pose_bones_kept(&(SkeletonEditCfg){
        .state = args->state, .own_viewport = args->own_viewport, .skeleton = args->skeleton, .pose = pose});
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

void skeleton_edit_pose_bones_put_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonEditCfg own = *(const SkeletonEditCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_edit_pose_bones_put(&own);
}

void skeleton_edit_ghosts_bones_taken(const SkeletonEditCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    unsigned long long bones[R2D_SKELETON_PICK_WORDS] = {0ULL};
    const unsigned long long line = skeleton_read_cursor_line(&(SkeletonReadCfg){.state = args->state});
    for (unsigned int at = 0u; at < editor->head.bones; at += 1u)
    {
        const int own = skeleton_edit_bone_picked(
                            &(SkeletonEditCfg){.state = args->state, .own_picks = args->own_picks, .bone = at}) ||
                        ((unsigned long long)editor->head.bone_lines[at] == line);
        bones[at / 64u] |= (unsigned long long)own << (at % 64u);
    }
    const int same =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = bones, .other = args->own_ghosts->bones, .bytes = sizeof(bones)) == 0;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_ghosts->bones, .src = bones, .bytes = sizeof(bones));
    args->own_ghosts->serial += same ? 0ULL : 1ULL;
}

void skeleton_edit_ghosts_buttoned_called(const SkeletonEditCfg *args)
{
    const int bones = args->args->at == R2D_SKELETON_GHOST_BONES;
    args->own_ghosts->chosen = bones ? !args->own_ghosts->chosen : args->own_ghosts->chosen;
    args->own_ghosts->locked =
        (args->args->at == R2D_SKELETON_GHOST_LOCK) ? !args->own_ghosts->locked : args->own_ghosts->locked;
    args->own_ghosts->serial += bones ? 1ULL : 0ULL;
    // the first button takes the selection too, and thus Lock has the bones of that press
    if ((bones && args->own_ghosts->chosen) || (args->args->at == R2D_SKELETON_GHOST_REFRESH))
    {
        skeleton_edit_ghosts_bones_taken(
            &(SkeletonEditCfg){.state = args->state, .own_ghosts = args->own_ghosts, .own_picks = args->own_picks});
    }
}
