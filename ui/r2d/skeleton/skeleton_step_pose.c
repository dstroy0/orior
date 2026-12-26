// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_step_pose.c: the changes of the previews and the layers of the pose
#include "skeleton_step.h"

int skeleton_step_picture_followed(const SkeletonStepCfg *args)
{
    const int answer = skeleton_act_picture_followed(
        &(SkeletonActCfg){.state = args->state, .own_picture = args->own_picture, .now_ms = args->now_ms});
    return answer;
}

int skeleton_step_playback_between_shown(const SkeletonStepCfg *args)
{
    const int answer = skeleton_act_playback_between_shown(
        &(SkeletonActCfg){.state = args->state, .own_playback = args->own_playback, .now_ms = args->now_ms});
    return answer;
}

void skeleton_step_play_stepped(const SkeletonStepCfg *args)
{
    unsigned int low = 0u;
    unsigned int high = 0u;
    const int ranged =
        skeleton_read_loop_range(&(SkeletonReadCfg){.state = args->state, .start_out = &low, .end_out = &high}) &&
        args->ranges && args->own_play->loop;
    const R2dSkeletonPlayPlace next =
        EMBED_CALL(r2d_skeleton_play.stepped, R2dSkeletonPlayCfg, .at = args->own_play->at, .way = args->way,
                   .frames = args->own_play->span.frames, .loop = args->own_play->loop, .ranged = ranged, .low = low,
                   .high = high, .most = R2D_SKELETON_FRAMES_MOST,
                   .between = skeleton_read_part(&(SkeletonReadCfg){.state = args->state}) != 0u);
    args->own_play->playing = next.stops ? 0 : args->own_play->playing;
    args->own_play->at = next.at;
    args->own_playback->part = 0.0f;
    args->own_playback->played = 0;
    args->own_playback->frames += 1.0;
    skeleton_edit_sheet_current_kept(&(SkeletonEditCfg){.state = args->state, .own_dopesheet = args->own_dopesheet});
    job_ring_run(args->state->jobs->ring, args->state->jobs->frame_read, NULL);
}

void skeleton_step_play_started(const SkeletonStepCfg *args)
{
    if (args->own_play->playing == args->way)
    {
        args->own_play->playing = 0;
        return;
    }
    const int again = (args->way < 0) && (args->own_play->at == 0u) && !args->own_play->loop;
    args->own_play->at = again ? (args->own_play->span.frames - 1u) : args->own_play->at;
    args->own_play->playing = args->way;
    args->own_playback->played = 0;
    args->own_playback->part = 0.0f;
    args->own_playback->frames = 0.0;
    args->own_playback->next_ms = args->now_ms + PLAYBACK_STEP_MS;
    EMBED_CALL(r2d_skeleton_physics.begun, R2dSkeletonPhysicsCfg, .state = args->own_physics,
               .moment =
                   (args->own_playback->own > 0.0) ? ((double)args->own_play->at / args->own_playback->own) : 0.0);
    job_ring_run(args->state->jobs->ring, args->state->jobs->frame_read, NULL);
    skeleton_call_event_sounded(&(SkeletonCallCfg){.state = args->state});
    skeleton_work_event_passed(
        &(SkeletonWorkCfg){.state = args->state, .own_event = args->own_event, .now_ms = args->now_ms});
    args->own_play->due_ms = args->now_ms + skeleton_read_play_duration(&(SkeletonReadCfg){.state = args->state});
}

void skeleton_step_ghosts_followed(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if (args->own_ghosts->chosen && !args->own_ghosts->locked &&
        skeleton_read_ghosts_wanted(&(SkeletonReadCfg){.state = args->state}))
    {
        skeleton_edit_ghosts_bones_taken(
            &(SkeletonEditCfg){.state = args->state, .own_ghosts = args->own_ghosts, .own_picks = args->own_picks});
    }
    GhostKey key;
    // the compare reads each byte, and so the bytes between the parts are clear too
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &key, .val = 0, .bytes = sizeof(key));
    key.wanted = skeleton_read_ghosts_wanted(&(SkeletonReadCfg){.state = args->state}) ? 1u : 0u;
    if (key.wanted != 0u)
    {
        key.puts = editor->head.puts;
        key.serial = args->own_ghosts->serial;
        key.skins = args->state->skins->serial;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &key.hidden, .src = args->state->hidden,
                   .bytes = sizeof((*args->state->hidden)));
        key.at = skeleton_read_place(&(SkeletonReadCfg){.state = args->state});
        key.first = args->state->play->span.first;
        key.frames = args->state->play->span.frames;
        // each of these is 1 or 0
        key.loop = (unsigned int)(args->state->play->loop != 0);
        key.stepped = (args->state->playback->checks >> R2D_SKELETON_PLAYBACK_STEPPED) & 1u;
        key.skinned = (unsigned int)skeleton_read_setting_on(
            &(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_VIEWPORT_SKIN});
        key.imaged = (unsigned int)skeleton_read_option_on(&(SkeletonReadCfg){
            .state = args->state, .kind = R2D_SKELETON_OPTION_IMAGES, .column = R2D_SKELETON_OPTION_SHOW});
    }
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &key, .other = &args->own_ghosts->key, .bytes = sizeof(key)) == 0)
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &args->own_ghosts->key, .src = &key, .bytes = sizeof(key));
    args->own_ghosts->layer.width = 0u;
    args->own_ghosts->layer.height = 0u;
    args->own_ghosts->line_count = 0u;
    args->own_ghosts->sheeted = 0;
    if (key.wanted != 0u)
    {
        skeleton_act_ghosts_made(&(SkeletonActCfg){.state = args->state,
                                                   .own_ghost_list = args->own_ghost_list,
                                                   .own_ghosts = args->own_ghosts,
                                                   .own_ghosts_spare = args->own_ghosts_spare,
                                                   .own_mesh_text = args->own_mesh_text,
                                                   .own_physics = args->own_physics,
                                                   .own_viewport = args->own_viewport});
    }
    // the ghosts drew in the pose bake, and the frame on show draws there again
    if (args->own_ghosts->sheeted && args->own_viewport->posed)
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

int skeleton_step_pose_keyed(const SkeletonStepCfg *args)
{
    const int written = skeleton_step_keys_put(&(SkeletonStepCfg){.state = args->state,
                                                                  .own_key_picks = args->own_key_picks,
                                                                  .own_keys_take = args->own_keys_take,
                                                                  .own_physics = args->own_physics,
                                                                  .own_sheet_drag = args->own_sheet_drag,
                                                                  .timelines = args->timelines,
                                                                  .lines = args->lines,
                                                                  .lines_count = args->lines_count,
                                                                  .drag = args->drag});
    skeleton_work_deform_keyed(
        &(SkeletonWorkCfg){.state = args->state, .own_deform = args->own_deform, .written = written});
    skeleton_work_visible_keyed(
        &(SkeletonWorkCfg){.state = args->state, .own_visible = args->own_visible, .written = written});
    skeleton_work_inherit_keyed(
        &(SkeletonWorkCfg){.state = args->state, .own_inherit = args->own_inherit, .written = written});
    skeleton_work_slot_keyed(&(SkeletonWorkCfg){.state = args->state, .own_slot = args->own_slot, .written = written});
    skeleton_work_drawn_keyed(
        &(SkeletonWorkCfg){.state = args->state, .own_drawn = args->own_drawn, .written = written});
    skeleton_work_event_keyed(
        &(SkeletonWorkCfg){.state = args->state, .own_event = args->own_event, .written = written});
    skeleton_work_constraint_keyed(
        &(SkeletonWorkCfg){.state = args->state, .own_constraint = args->own_constraint, .written = written});
    skeleton_work_sequence_keyed(
        &(SkeletonWorkCfg){.state = args->state, .own_sequence = args->own_sequence, .written = written});
    if (!written)
    {
        return 0;
    }
    // the pose bake holds the text before the keys, and a change left begins a new pose bake from the new text
    skeleton_edit_pose_sheet_ended(
        &(SkeletonEditCfg){.state = args->state, .own_picture = args->own_picture, .own_viewport = args->own_viewport});

    unsigned int count = 0u;
    for (unsigned int bone = 0u; bone < REDDO2D_BONES; bone += 1u)
    {
        args->own_changes->changed[bone] &=
            ~EMBED_CALL(r2d_skeleton_key_put.values, R2dSkeletonKeyPutCfg, .changed = args->timelines[bone]);
        // a bone with a change left adds 1, and else 0
        count += (unsigned int)(args->own_changes->changed[bone] != 0u);
    }
    args->own_changes->change_count = count;
    return 1;
}

void skeleton_step_physics_rested(const SkeletonStepCfg *args)
{
    EMBED_CALL(r2d_skeleton_physics.rested, R2dSkeletonPhysicsCfg, .state = args->own_physics,
               .physics = &args->own_physics->physics, .constraint = args->constraint);
    EMBED_CALL(r2d_skeleton_physics.rested, R2dSkeletonPhysicsCfg, .physics = &args->own_preview->physics,
               .constraint = args->constraint);
    job_ring_run(args->state->jobs->ring, args->state->jobs->frame_read, NULL);
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
}
