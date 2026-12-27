// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_move_pose.c: the changes of the previews and the layers of the pose
#include "skeleton_move.h"

int skeleton_move_playback_released_called(const SkeletonMoveCfg *args)
{
    const int answer = skeleton_act_playback_released_called(
        &(SkeletonActCfg){.state = args->state, .owns = args->owns, .args = args->args});
    return answer;
}

int skeleton_move_play_new_found(const SkeletonMoveCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if ((args->owns->play->animation_new[0] == '\0') || (editor->head.refusal_length != 0u))
    {
        return 0;
    }
    unsigned int ordinal = 0u;
    const unsigned int row = SKELETON_READ_FOUND(r2d_skeleton_tree_find.animation,
                                                 .name = args->owns->play->animation_new, .ordinal_out = &ordinal);
    R2dSheetSpan span = {0};
    const int framed = (row < args->state->tree->rows) &&
                       EMBED_CALL(r2d_sheets.span, CliServersSheetsCfg, .path = editor->path, .puts = editor->head.puts,
                                  .at = ordinal, .span_out = &span) &&
                       EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = span.name,
                                  .other = args->owns->play->animation_new, .cap = REDDO2D_CHAIN_BYTES);
    if (!framed)
    {
        return 0;
    }
    args->owns->play->animation_new[0] = '\0';
    job_ring_run(args->state->jobs->ring, args->state->jobs->animated, &(R2dSkeletonEditorCfg){.at = row});
    // the row is that of an animation, and the job read its span
    return args->owns->play->span.frames != 0u;
}

const R2dSkeletonEditorCfg *skeleton_move_highlight_pointer(const SkeletonMoveCfg *args)
{
    const R2dSkeletonEditorCfg *const pointer = skeleton_read_bone_pointer(&(SkeletonReadCfg){.state = args->state});
    const int rests = (pointer != EMBED_NULL) && (args->state->play->playing == 0) &&
                      !skeleton_read_bone_held(&(SkeletonReadCfg){.state = args->state});
    const unsigned int takes = skeleton_read_kinds_taken(&(SkeletonReadCfg){.state = args->state});
    // a bone that the pointer takes stands over the images
    const int images = rests && ((takes & R2D_SKELETON_TAKES_ATTACHMENTS) != 0u);
    return (images && (((takes & R2D_SKELETON_TAKES_BONES) == 0u) ||
                       (skeleton_move_press_called(&(SkeletonMoveCfg){.state = args->state, .args = pointer}) == 0ULL)))
               ? pointer
               : EMBED_NULL;
}

void skeleton_move_highlight_followed(const SkeletonMoveCfg *args)
{
    if (!skeleton_read_highlight_wanted(&(SkeletonReadCfg){.state = args->state}))
    {
        skeleton_work_highlight_cleared(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &args->owns->highlight->look, .val = 0,
                   .bytes = EMBED_SIZEOF(args->owns->highlight->look));
        return;
    }
    const R2dSkeletonEditorCfg *const pointer = skeleton_move_highlight_pointer(args);
    HighlightLook look;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &look, .val = 0, .bytes = EMBED_SIZEOF(look));
    skeleton_call_highlight_pose_read(&(SkeletonCallCfg){.state = args->state, .out_out_out = &look.pose});
    look.lead = skeleton_read_highlight_lead(&(SkeletonReadCfg){.state = args->state});
    look.points = (pointer != EMBED_NULL) ? 1u : 0u;
    look.point[0] = (pointer != EMBED_NULL) ? pointer->x : 0.0f;
    look.point[1] = (pointer != EMBED_NULL) ? pointer->y : 0.0f;
    const unsigned long long *const picks = skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state})
                                                ? args->state->picks->slot_picks
                                                : EMBED_NULL;
    if (picks != EMBED_NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = look.picks, .src = picks, .bytes = EMBED_SIZEOF(look.picks));
    }
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &look, .other = &args->owns->highlight->look,
                   .bytes = EMBED_SIZEOF(look)) == 0)
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &args->owns->highlight->look, .src = &look, .bytes = EMBED_SIZEOF(look));
    args->owns->highlight->hovered = REDDO2D_NONE;
    unsigned long long slots[R2D_SKELETON_SLOT_WORDS];
    const int near =
        (pointer != EMBED_NULL) &&
        EMBED_CALL(r2d_skeleton_highlight.near, R2dSkeletonHighlightCfg,
                   .outlines_read = args->owns->viewport->outlines, .count = args->owns->viewport->outline_count,
                   .places_read = args->owns->viewport->outline_places, .x = pointer->x, .y = pointer->y);
    const int picked =
        EMBED_CALL(r2d_skeleton_highlight.chosen, R2dSkeletonHighlightCfg,
                   .outlines_read = args->owns->viewport->outlines, .count = args->owns->viewport->outline_count,
                   .lead = look.lead, .hovered = REDDO2D_NONE, .picks_read = picks, .slots_out = slots);
    // the pose bake opens only for an image that can show its edge
    const Reddo2dSkeleton *const skeleton = &args->owns->viewport->pose_sheet.skeleton;
    Reddo2dPose *const pose =
        ((near || picked) &&
         skeleton_act_pose_sheet_opened(&(SkeletonActCfg){.state = args->state, .owns = args->owns}))
            ? skeleton_work_pose_made(
                  &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = skeleton})
            : EMBED_NULL;
    if (pose == EMBED_NULL)
    {
        skeleton_work_highlight_cleared(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
        return;
    }
    args->owns->highlight->sheeted = 1;
    skeleton_read_hidden_posed(&(SkeletonReadCfg){.state = args->state, .pose_out = pose});
    args->owns->highlight->hovered =
        near ? skeleton_read_image_found(&(SkeletonReadCfg){
                   .state = args->state, .skeleton = skeleton, .pose = pose, .x = pointer->x, .y = pointer->y})
             : REDDO2D_NONE;
    const int painted =
        skeleton_act_highlight_drawn(&(SkeletonActCfg){.state = args->state, .owns = args->owns, .pose_out = pose});
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    // the edges drew in the pose bake, and the frame on show draws there again
    if (painted && args->owns->viewport->posed)
    {
        args->owns->viewport->posed =
            skeleton_act_pose_sheet_drawn(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
    }
}
