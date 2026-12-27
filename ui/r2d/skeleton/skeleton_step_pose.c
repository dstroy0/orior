// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_step_pose.c: the changes of the previews and the layers of the pose
#include "skeleton_step.h"

int skeleton_step_picture_followed(const SkeletonStepCfg *args)
{
    const int answer = skeleton_act_picture_followed(
        &(SkeletonActCfg){.state = args->state, .owns = args->owns, .now_ms = args->now_ms});
    return answer;
}

int skeleton_step_playback_between_shown(const SkeletonStepCfg *args)
{
    const int answer = skeleton_act_playback_between_shown(
        &(SkeletonActCfg){.state = args->state, .owns = args->owns, .now_ms = args->now_ms});
    return answer;
}

void skeleton_step_play_stepped(const SkeletonStepCfg *args)
{
    unsigned int low = 0u;
    unsigned int high = 0u;
    const int ranged =
        skeleton_read_loop_range(&(SkeletonReadCfg){.state = args->state, .start_out = &low, .end_out = &high}) &&
        args->ranges && args->owns->play->loop;
    const R2dSkeletonPlayPlace next =
        EMBED_CALL(r2d_skeleton_play.stepped, R2dSkeletonPlayCfg, .at = args->owns->play->at, .way = args->way,
                   .frames = args->owns->play->span.frames, .loop = args->owns->play->loop, .ranged = ranged,
                   .low = low, .high = high, .most = R2D_SKELETON_FRAMES_MOST,
                   .between = skeleton_read_part(&(SkeletonReadCfg){.state = args->state}) != 0u);
    args->owns->play->playing = next.stops ? 0 : args->owns->play->playing;
    args->owns->play->at = next.at;
    args->owns->playback->part = 0.0f;
    args->owns->playback->played = 0;
    args->owns->playback->frames += 1.0;
    skeleton_edit_sheet_current_kept(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
    job_ring_run(args->state->jobs->ring, args->state->jobs->frame_read, EMBED_NULL);
}

void skeleton_step_play_started(const SkeletonStepCfg *args)
{
    if (args->owns->play->playing == args->way)
    {
        args->owns->play->playing = 0;
        return;
    }
    const int again = (args->way < 0) && (args->owns->play->at == 0u) && !args->owns->play->loop;
    args->owns->play->at = again ? (args->owns->play->span.frames - 1u) : args->owns->play->at;
    args->owns->play->playing = args->way;
    args->owns->playback->played = 0;
    args->owns->playback->part = 0.0f;
    args->owns->playback->frames = 0.0;
    args->owns->playback->next_ms = args->now_ms + PLAYBACK_STEP_MS;
    EMBED_CALL(r2d_skeleton_physics.begun, R2dSkeletonPhysicsCfg, .state = args->owns->physics,
               .moment = (args->owns->playback->own > 0.0) ? ((double)args->owns->play->at / args->owns->playback->own)
                                                           : 0.0);
    job_ring_run(args->state->jobs->ring, args->state->jobs->frame_read, EMBED_NULL);
    skeleton_call_event_sounded(&(SkeletonCallCfg){.state = args->state});
    skeleton_work_event_passed(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .now_ms = args->now_ms});
    args->owns->play->due_ms = args->now_ms + skeleton_read_play_duration(&(SkeletonReadCfg){.state = args->state});
}

void skeleton_step_ghosts_followed(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if (args->owns->ghosts->chosen && !args->owns->ghosts->locked &&
        skeleton_read_ghosts_wanted(&(SkeletonReadCfg){.state = args->state}))
    {
        skeleton_edit_ghosts_bones_taken(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
    }
    GhostKey key;
    // the compare reads each byte, and so the bytes between the parts are clear too
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &key, .val = 0, .bytes = EMBED_SIZEOF(key));
    key.wanted = skeleton_read_ghosts_wanted(&(SkeletonReadCfg){.state = args->state}) ? 1u : 0u;
    if (key.wanted != 0u)
    {
        key.puts = editor->head.puts;
        key.serial = args->owns->ghosts->serial;
        key.skins = args->state->skins->serial;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &key.hidden, .src = args->state->hidden,
                   .bytes = EMBED_SIZEOF((*args->state->hidden)));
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
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &key, .other = &args->owns->ghosts->key, .bytes = EMBED_SIZEOF(key)) ==
        0)
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &args->owns->ghosts->key, .src = &key, .bytes = EMBED_SIZEOF(key));
    args->owns->ghosts->layer.width = 0u;
    args->owns->ghosts->layer.height = 0u;
    args->owns->ghosts->line_count = 0u;
    args->owns->ghosts->sheeted = 0;
    if (key.wanted != 0u)
    {
        skeleton_act_ghosts_made(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
    }
    // the ghosts drew in the pose bake, and the frame on show draws there again
    if (args->owns->ghosts->sheeted && args->owns->viewport->posed)
    {
        args->owns->viewport->posed =
            skeleton_act_pose_sheet_drawn(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
    }
}

int skeleton_step_pose_keyed(const SkeletonStepCfg *args)
{
    const int written = skeleton_step_keys_put(&(SkeletonStepCfg){.state = args->state,
                                                                  .owns = args->owns,
                                                                  .timelines = args->timelines,
                                                                  .lines = args->lines,
                                                                  .lines_count = args->lines_count,
                                                                  .drag = args->drag});
    skeleton_work_deform_keyed(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .written = written});
    skeleton_work_visible_keyed(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .written = written});
    skeleton_work_inherit_keyed(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .written = written});
    skeleton_work_slot_keyed(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .written = written});
    skeleton_work_drawn_keyed(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .written = written});
    skeleton_work_event_keyed(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .written = written});
    skeleton_work_constraint_keyed(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .written = written});
    skeleton_work_sequence_keyed(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .written = written});
    if (!written)
    {
        return 0;
    }
    // the pose bake holds the text before the keys, and a change left begins a new pose bake from the new text
    skeleton_edit_pose_sheet_ended(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});

    unsigned int count = 0u;
    for (unsigned int bone = 0u; bone < REDDO2D_BONES; bone += 1u)
    {
        args->owns->changes->changed[bone] &=
            ~EMBED_CALL(r2d_skeleton_key_put.values, R2dSkeletonKeyPutCfg, .changed = args->timelines[bone]);
        // a bone with a change left adds 1, and else 0
        count += (unsigned int)(args->owns->changes->changed[bone] != 0u);
    }
    args->owns->changes->change_count = count;
    return 1;
}

void skeleton_step_physics_rested(const SkeletonStepCfg *args)
{
    EMBED_CALL(r2d_skeleton_physics.rested, R2dSkeletonPhysicsCfg, .state = args->owns->physics,
               .physics = &args->owns->physics->physics, .constraint = args->constraint);
    EMBED_CALL(r2d_skeleton_physics.rested, R2dSkeletonPhysicsCfg, .physics = &args->owns->preview->physics,
               .constraint = args->constraint);
    job_ring_run(args->state->jobs->ring, args->state->jobs->frame_read, EMBED_NULL);
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
}
