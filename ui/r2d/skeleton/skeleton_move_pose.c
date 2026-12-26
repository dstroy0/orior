// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_move_pose.c: the changes of the previews and the layers of the pose
#include "skeleton_move.h"

int skeleton_move_playback_released_called(const SkeletonMoveCfg *args)
{
    const int answer = skeleton_act_playback_released_called(
        &(SkeletonActCfg){.state = args->state, .own_playback = args->own_playback, .args = args->args});
    return answer;
}

int skeleton_move_play_new_found(const SkeletonMoveCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if ((args->own_play->animation_new[0] == '\0') || (editor->head.refusal_length != 0u))
    {
        return 0;
    }
    unsigned int ordinal = 0u;
    const unsigned int row = SKELETON_READ_FOUND(r2d_skeleton_tree_find.animation,
                                                 .name = args->own_play->animation_new, .ordinal_out = &ordinal);
    R2dSheetSpan span = {0};
    const int framed = (row < args->state->tree->rows) &&
                       EMBED_CALL(r2d_sheets.span, CliServersSheetsCfg, .path = editor->path, .puts = editor->head.puts,
                                  .at = ordinal, .span_out = &span) &&
                       EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = span.name, .other = args->own_play->animation_new,
                                  .cap = REDDO2D_CHAIN_BYTES);
    if (!framed)
    {
        return 0;
    }
    args->own_play->animation_new[0] = '\0';
    job_ring_run(args->state->jobs->ring, args->state->jobs->animated, &(R2dSkeletonEditorCfg){.at = row});
    // the row is that of an animation, and the job read its span
    return args->own_play->span.frames != 0u;
}

const R2dSkeletonEditorCfg *skeleton_move_highlight_pointer(const SkeletonMoveCfg *args)
{
    const R2dSkeletonEditorCfg *const pointer = skeleton_read_bone_pointer(&(SkeletonReadCfg){.state = args->state});
    const int rests = (pointer != NULL) && (args->state->play->playing == 0) &&
                      !skeleton_read_bone_held(&(SkeletonReadCfg){.state = args->state});
    return (rests && (skeleton_move_press_called(&(SkeletonMoveCfg){.state = args->state, .args = pointer}) == 0ULL))
               ? pointer
               : NULL;
}

void skeleton_move_highlight_followed(const SkeletonMoveCfg *args)
{
    if (!skeleton_read_highlight_wanted(&(SkeletonReadCfg){.state = args->state}))
    {
        skeleton_work_highlight_cleared(&(SkeletonWorkCfg){.state = args->state, .own_highlight = args->own_highlight});
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &args->own_highlight->look, .val = 0,
                   .bytes = sizeof(args->own_highlight->look));
        return;
    }
    const R2dSkeletonEditorCfg *const pointer = skeleton_move_highlight_pointer(args);
    HighlightLook look;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &look, .val = 0, .bytes = sizeof(look));
    skeleton_call_highlight_pose_read(&(SkeletonCallCfg){.state = args->state, .out_out_out = &look.pose});
    look.lead = skeleton_read_highlight_lead(&(SkeletonReadCfg){.state = args->state});
    look.points = (pointer != NULL) ? 1u : 0u;
    look.point[0] = (pointer != NULL) ? pointer->x : 0.0f;
    look.point[1] = (pointer != NULL) ? pointer->y : 0.0f;
    const unsigned long long *const picks =
        skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state}) ? args->state->picks->slot_picks : NULL;
    if (picks != NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = look.picks, .src = picks, .bytes = sizeof(look.picks));
    }
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &look, .other = &args->own_highlight->look, .bytes = sizeof(look)) ==
        0)
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &args->own_highlight->look, .src = &look, .bytes = sizeof(look));
    args->own_highlight->hovered = REDDO2D_NONE;
    unsigned long long slots[R2D_SKELETON_SLOT_WORDS];
    const int near =
        (pointer != NULL) &&
        EMBED_CALL(r2d_skeleton_highlight.near, R2dSkeletonHighlightCfg, .outlines_read = args->own_viewport->outlines,
                   .count = args->own_viewport->outline_count, .places_read = args->own_viewport->outline_places,
                   .x = pointer->x, .y = pointer->y);
    const int picked =
        EMBED_CALL(r2d_skeleton_highlight.chosen, R2dSkeletonHighlightCfg,
                   .outlines_read = args->own_viewport->outlines, .count = args->own_viewport->outline_count,
                   .lead = look.lead, .hovered = REDDO2D_NONE, .picks_read = picks, .slots_out = slots);
    // the pose bake opens only for an image that can show its edge
    const Reddo2dSkeleton *const skeleton = &args->own_viewport->pose_sheet.skeleton;
    Reddo2dPose *const pose =
        ((near || picked) && skeleton_act_pose_sheet_opened(&(SkeletonActCfg){.state = args->state,
                                                                              .own_mesh_text = args->own_mesh_text,
                                                                              .own_physics = args->own_physics,
                                                                              .own_viewport = args->own_viewport}))
            ? skeleton_work_pose_made(
                  &(SkeletonWorkCfg){.state = args->state, .own_physics = args->own_physics, .skeleton = skeleton})
            : NULL;
    if (pose == NULL)
    {
        skeleton_work_highlight_cleared(&(SkeletonWorkCfg){.state = args->state, .own_highlight = args->own_highlight});
        return;
    }
    args->own_highlight->sheeted = 1;
    skeleton_read_hidden_posed(&(SkeletonReadCfg){.state = args->state, .pose_out = pose});
    args->own_highlight->hovered =
        near ? skeleton_read_image_found(&(SkeletonReadCfg){
                   .state = args->state, .skeleton = skeleton, .pose = pose, .x = pointer->x, .y = pointer->y})
             : REDDO2D_NONE;
    const int painted = skeleton_act_highlight_drawn(&(SkeletonActCfg){.state = args->state,
                                                                       .own_highlight = args->own_highlight,
                                                                       .own_viewport = args->own_viewport,
                                                                       .pose_out = pose});
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    // the edges drew in the pose bake, and the frame on show draws there again
    if (painted && args->own_viewport->posed)
    {
        args->own_viewport->posed =
            skeleton_act_pose_sheet_drawn(&(SkeletonActCfg){.state = args->state,
                                                            .own_highlight = args->own_highlight,
                                                            .own_physics = args->own_physics,
                                                            .own_picture = args->own_picture,
                                                            .own_picture_pixels = args->own_picture_pixels,
                                                            .own_viewport = args->own_viewport});
    }
}
