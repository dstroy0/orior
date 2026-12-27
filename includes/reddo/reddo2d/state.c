// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// state.c: the tracks of AnimationState of Spine over the poses of reddo2d. Each entry poses a whole pose over the
// pose under its track. The entries of a track then mix from the oldest to the newest, each by the share of its mix.
// The track goes over the pose under it by its alpha.
//
// A mix of two poses goes a share of the way from the first to the second. A turn goes the short way round, as the
// mixes of Spine turn. An additive entry gives the pose under it plus the change of its keys from the setup pose
#include "state.h"

#include "../../base/arith/arith.h"
#include "memoria_operor/memoria_operor.h"

// a share of 1 at most and 0 at least
#define STATE_WHOLE 1.0f

void reddo2d_state_cleared(const Reddo2dStateCfg *args)
{
    Reddo2dState *const state = args->state;
    for (unsigned int at = 0u; at < REDDO2D_TRACKS; at += 1u)
    {
        state->tracks[at].count = 0u;
        state->tracks[at].alpha = STATE_WHOLE;
        state->tracks[at].speed = STATE_WHOLE;
    }
    state->time = 0.0;
}

// The entries of `track` from `first` on moved down to the front, and the entries before `first` let go
static void state_entries_kept(Reddo2dStateTrack *track, unsigned int first)
{
    const unsigned int kept = track->count - first;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &track->entries[0], .src = &track->entries[first],
               .bytes = (unsigned long long)kept * EMBED_SIZEOF(Reddo2dStateEntry));
    track->count = kept;
}

// The entry `entry` put on the end of `track`. A full track lets its oldest entry go first
static void state_entry_added(Reddo2dStateTrack *track, const Reddo2dStateEntry *entry)
{
    if (track->count == REDDO2D_TRACK_ENTRIES)
    {
        state_entries_kept(track, 1u);
    }
    track->entries[track->count] = *entry;
    track->count += 1u;
}

int reddo2d_state_set(const Reddo2dStateCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if ((args->track >= REDDO2D_TRACKS) || (args->animation >= skeleton->count.animations))
    {
        return 0;
    }
    Reddo2dStateTrack *const track = &args->state->tracks[args->track];
    Reddo2dStateEntry entry = {.mix_time = 0.0,
                               .mix_duration = (track->count != 0u) ? args->mix_duration : 0.0,
                               .additive = args->additive,
                               .hold_previous = args->hold_previous};
    EMBED_CALL(reddo2d_track.begun, Reddo2dPoseCfg, .skeleton_read = skeleton, .track = &entry.play,
               .animation = args->animation, .loop = args->loop);
    state_entry_added(track, &entry);
    return 1;
}

int reddo2d_state_emptied(const Reddo2dStateCfg *args)
{
    if (args->track >= REDDO2D_TRACKS)
    {
        return 0;
    }
    Reddo2dStateTrack *const track = &args->state->tracks[args->track];
    // a mix of no time empties the track at once
    if ((track->count == 0u) || !(args->mix_duration > 0.0))
    {
        track->count = 0u;
        return 1;
    }
    const Reddo2dStateEntry entry = {.play = {.animation = REDDO2D_NONE}, .mix_duration = args->mix_duration};
    state_entry_added(track, &entry);
    return 1;
}

void reddo2d_state_stepped(const Reddo2dStateCfg *args)
{
    Reddo2dState *const state = args->state;
    state->time += args->delta;
    for (unsigned int at = 0u; at < REDDO2D_TRACKS; at += 1u)
    {
        Reddo2dStateTrack *const track = &state->tracks[at];
        // the speed of a track is a float, and its step lies far inside a double
        const double delta = args->delta * (double)track->speed;
        unsigned int ended = 0u;
        for (unsigned int entry = 0u; entry < track->count; entry += 1u)
        {
            Reddo2dStateEntry *const held = &track->entries[entry];
            held->play.track_time += delta;
            held->mix_time += delta;
            // the newest entry at the end of its mix lets each entry before it go
            ended = (held->mix_time >= held->mix_duration) ? entry : ended;
        }
        state_entries_kept(track, ended);
        // an empty entry at the end of its mix leaves its track empty
        track->count = ((track->count == 1u) && (track->entries[0].play.animation == REDDO2D_NONE)) ? 0u : track->count;
    }
}

// the share of the mix of `entry`, from 0 at its start to 1 at its end. A mix of no time is whole at once
static float state_share(const Reddo2dStateEntry *entry)
{
    const double share = (entry->mix_duration > 0.0) ? (entry->mix_time / entry->mix_duration) : 1.0;
    // a share from 0 to 1 lies inside a float
    return (float)arith_clamp(share, 0.0, 1.0);
}

// The pose `pose` a share `share` of the way to the pose `over`. A value that goes in steps takes the value of `over`
// where the share is above 0
static void state_mixed(Reddo2dPose *pose, const Reddo2dPose *over, float share)
{
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    const int takes = share > 0.0f;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        Reddo2dPoseValues *const local = &pose->bones[at].local;
        const Reddo2dPoseValues *const other = &over->bones[at].local;
        const float turn = other->rotation - local->rotation;
        // the turn goes the short way round
        const float short_turn = turn - (360.0f * arith_round_f32(turn / 360.0f));
        local->x += (other->x - local->x) * share;
        local->y += (other->y - local->y) * share;
        local->rotation += short_turn * share;
        local->scale_x += (other->scale_x - local->scale_x) * share;
        local->scale_y += (other->scale_y - local->scale_y) * share;
        local->shear_x += (other->shear_x - local->shear_x) * share;
        local->shear_y += (other->shear_y - local->shear_y) * share;
        local->inherit = takes ? other->inherit : local->inherit;
    }
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        Reddo2dPoseSlot *const slot = &pose->slots[at];
        const Reddo2dPoseSlot *const other = &over->slots[at];
        for (unsigned int channel = 0u; channel < 4u; channel += 1u)
        {
            slot->color[channel] += (other->color[channel] - slot->color[channel]) * share;
        }
        for (unsigned int channel = 0u; channel < 3u; channel += 1u)
        {
            slot->dark[channel] += (other->dark[channel] - slot->dark[channel]) * share;
        }
        slot->has_dark = takes ? other->has_dark : slot->has_dark;
        slot->attachment = takes ? other->attachment : slot->attachment;
        slot->deform_key = takes ? other->deform_key : slot->deform_key;
        slot->deform_share = takes ? other->deform_share : slot->deform_share;
        slot->sequence = takes ? other->sequence : slot->sequence;
        pose->order[at] = takes ? over->order[at] : pose->order[at];
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        for (unsigned int value = 0u; value < REDDO2D_CONSTRAINT_VALUES; value += 1u)
        {
            pose->constraint[at][value] += (over->constraint[at][value] - pose->constraint[at][value]) * share;
        }
    }
}

// The pose `pose` of an additive entry, which holds its keys over the setup pose `setup`, made into the pose `base`
// plus its change from the setup pose. A value that goes in steps, and a color, takes the value of the entry where
// its keys change it, else the value of `base`
static void state_added(Reddo2dPose *pose, const Reddo2dPose *base, const Reddo2dPose *setup)
{
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        Reddo2dPoseValues *const local = &pose->bones[at].local;
        const Reddo2dPoseValues *const under = &base->bones[at].local;
        const Reddo2dPoseValues *const rest = &setup->bones[at].local;
        local->x = under->x + (local->x - rest->x);
        local->y = under->y + (local->y - rest->y);
        local->rotation = under->rotation + (local->rotation - rest->rotation);
        local->scale_x = under->scale_x + (local->scale_x - rest->scale_x);
        local->scale_y = under->scale_y + (local->scale_y - rest->scale_y);
        local->shear_x = under->shear_x + (local->shear_x - rest->shear_x);
        local->shear_y = under->shear_y + (local->shear_y - rest->shear_y);
        local->inherit = (local->inherit != rest->inherit) ? local->inherit : under->inherit;
    }
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        Reddo2dPoseSlot *const slot = &pose->slots[at];
        const Reddo2dPoseSlot *const under = &base->slots[at];
        const Reddo2dPoseSlot *const rest = &setup->slots[at];
        for (unsigned int channel = 0u; channel < 4u; channel += 1u)
        {
            slot->color[channel] =
                (slot->color[channel] != rest->color[channel]) ? slot->color[channel] : under->color[channel];
        }
        for (unsigned int channel = 0u; channel < 3u; channel += 1u)
        {
            slot->dark[channel] =
                (slot->dark[channel] != rest->dark[channel]) ? slot->dark[channel] : under->dark[channel];
        }
        const int keyed = slot->attachment != rest->attachment;
        slot->has_dark = (slot->has_dark != rest->has_dark) ? slot->has_dark : under->has_dark;
        slot->attachment = keyed ? slot->attachment : under->attachment;
        const int deformed = slot->deform_key != rest->deform_key;
        slot->deform_share = deformed ? slot->deform_share : under->deform_share;
        slot->deform_key = deformed ? slot->deform_key : under->deform_key;
        slot->sequence = (slot->sequence != rest->sequence) ? slot->sequence : under->sequence;
        pose->order[at] = (pose->order[at] != setup->order[at]) ? pose->order[at] : base->order[at];
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        for (unsigned int value = 0u; value < REDDO2D_CONSTRAINT_VALUES; value += 1u)
        {
            pose->constraint[at][value] =
                base->constraint[at][value] + (pose->constraint[at][value] - setup->constraint[at][value]);
        }
    }
}

// The pose of the entry `entry` put on `pose`, over the pose `base`. The setup pose `setup` gives an additive entry
// its change. An empty entry gives `base` as it is
static void state_entry_posed(Reddo2dPose *pose, const Reddo2dStateEntry *entry, const Reddo2dPose *base,
                              const Reddo2dPose *setup)
{
    const Reddo2dTrackEntry *const play = &entry->play;
    const int keyed = play->animation != REDDO2D_NONE;
    const int additive = keyed && (entry->additive != 0u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = pose, .src = additive ? setup : base, .bytes = EMBED_SIZEOF(Reddo2dPose));
    if (!keyed)
    {
        return;
    }
    const Reddo2dSkeleton *const skeleton = setup->skeleton;
    const double duration = skeleton->animations[play->animation].duration;
    const double ahead = play->start + play->track_time;
    const int wraps = (play->loop != 0u) && (duration > 0.0);
    const double time = wraps ? arith_remainder(ahead, duration) : arith_min(ahead, duration);
    EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .skeleton_read = skeleton, .pose = pose,
               .animation = play->animation, .time = time);
    if (additive)
    {
        state_added(pose, base, setup);
    }
}

void reddo2d_state_applied(const Reddo2dStateCfg *args)
{
    Reddo2dState *const state = args->state;
    const Reddo2dPose *const setup = args->pose_read;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &state->lower, .src = setup, .bytes = EMBED_SIZEOF(Reddo2dPose));
    for (unsigned int at = 0u; at < REDDO2D_TRACKS; at += 1u)
    {
        const Reddo2dStateTrack *const track = &state->tracks[at];
        if (track->count == 0u)
        {
            continue;
        }
        state_entry_posed(&state->mixed, &track->entries[0], &state->lower, setup);
        for (unsigned int entry = 1u; entry < track->count; entry += 1u)
        {
            const Reddo2dStateEntry *const next = &track->entries[entry];
            // with Hold Previous the entry goes over the entries before it, which stay whole under it
            const Reddo2dPose *const base = (next->hold_previous != 0u) ? &state->mixed : &state->lower;
            state_entry_posed(&state->entry, next, base, setup);
            state_mixed(&state->mixed, &state->entry, state_share(next));
        }
        // track 0 goes over the setup pose whole
        const float alpha = (at == 0u) ? STATE_WHOLE : arith_clamp_f32(track->alpha, 0.0f, STATE_WHOLE);
        state_mixed(&state->lower, &state->mixed, alpha);
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->pose, .src = &state->lower, .bytes = EMBED_SIZEOF(Reddo2dPose));
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = args->pose, .physics = args->physics,
               .physics_mode = REDDO2D_PHYSICS_UPDATE, .time = state->time);
}
