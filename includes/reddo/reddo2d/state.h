// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// state.h: the animation state of a skeleton, as AnimationState of Spine plays one. Tracks let several animations
// apply at one time. Each track goes over the pose of the tracks under it, and track 0 goes over the setup pose.
//
// A track holds the entry that it plays, and the entries that the entry mixes in from, oldest first. A set of an
// animation mixes the new entry in over its mix duration, as setAnimation of Spine does. An empty animation mixes the
// track out to the pose under it, as setEmptyAnimation of Spine does. A mix that ends lets the entries before it go.
//
// Each entry puts its keys on the pose under its track. An additive entry adds the change of its keys from the setup
// pose instead, as MixBlend add of Spine does. With Hold Previous, the entry before it applies whole while the entry
// mixes in over it. The track then goes over the pose under it by its alpha. The alpha of track 0 is always 1.
//
// A value that goes in steps takes the value of the entry or the track over it, where that has any weight. The steps
// are an attachment, a draw order, a deform key and an inherit. The state holds no cell: its poses are its own
#ifndef REDDO2D_STATE_H
#define REDDO2D_STATE_H
#include "pose.h"

// the tracks of a state at most, as the Preview view of Spine shows them
#define REDDO2D_TRACKS 15u
// the entries of one track at most: the entry that plays, and the entries that it still mixes in from
#define REDDO2D_TRACK_ENTRIES 4u

typedef struct Reddo2dStateCfg Reddo2dStateCfg;

// An entry of a track: its play, with the animation REDDO2D_NONE for an empty animation. Then the time of its mix so
// far and its mix duration, in seconds. Last are 1 for an additive entry, and 1 for Hold Previous
typedef struct
{
    Reddo2dTrackEntry play;
    double mix_time;
    double mix_duration;
    unsigned int additive;
    unsigned int hold_previous;
} Reddo2dStateEntry;

// A track: its entries, oldest first, and their count, 0 for a track with no animation. Then its alpha from 0 to 1,
// and its speed, which multiplies the time of each step
typedef struct
{
    Reddo2dStateEntry entries[REDDO2D_TRACK_ENTRIES];
    unsigned int count;
    float alpha;
    float speed;
} Reddo2dStateTrack;

// The state of a skeleton: its tracks, and the time of the state in seconds since its start. The poses are the room
// of the apply. They hold the pose under the track at work, the pose of its entries so far, and the pose of one entry
typedef struct
{
    Reddo2dStateTrack tracks[REDDO2D_TRACKS];
    double time;
    Reddo2dPose lower;
    Reddo2dPose mixed;
    Reddo2dPose entry;
} Reddo2dState;

// The tracks of `state` emptied, each at the alpha 1 and the speed 1, and its time put to 0
void reddo2d_state_cleared(const Reddo2dStateCfg *args);
// The animation `animation` of `skeleton_read` set on the track `track` of `state`, with `loop`, `additive` and
// `hold_previous`. The entry starts at the start of the animation in the file. It mixes in from the entry that plays
// over `mix_duration` seconds, or at once for 0. The answer is 1, or 0 for a track or an animation past its table
int reddo2d_state_set(const Reddo2dStateCfg *args);
// An empty animation set on the track `track` of `state`, which mixes the track out over `mix_duration` seconds. A
// track with no entry stays empty. The answer is 1, or 0 for a track past its table
int reddo2d_state_emptied(const Reddo2dStateCfg *args);
// The time of `state` moved on by `delta` seconds. Each track moves its entries and their mixes on by `delta` times its
// speed. A mix that ends lets the entries before it go, and an empty entry that ends its mix empties its track
void reddo2d_state_stepped(const Reddo2dStateCfg *args);
// The setup pose `pose_read` put on `pose`, with each track of `state` over it. Then comes the world, with the
// physics of `physics` in the mode `update` at the time of the state
void reddo2d_state_applied(const Reddo2dStateCfg *args);

struct Reddo2dStateCfg
{
    Reddo2dState *state;
    const Reddo2dState *state_read;
    const Reddo2dSkeleton *skeleton_read;
    unsigned int track;
    unsigned int animation;
    unsigned int loop;
    unsigned int additive;
    unsigned int hold_previous;
    double mix_duration;
    double delta;
    Reddo2dPose *pose;
    const Reddo2dPose *pose_read;
    Reddo2dPhysics *physics;
};

typedef struct
{
    void (*cleared)(const Reddo2dStateCfg *args);
    int (*set)(const Reddo2dStateCfg *args);
    int (*emptied)(const Reddo2dStateCfg *args);
    void (*stepped)(const Reddo2dStateCfg *args);
    void (*applied)(const Reddo2dStateCfg *args);
} Reddo2dStateNs;
EMBED_TABLE_LAYOUT(Reddo2dStateNs, cleared, set, emptied, stepped, applied);
EMBED_TABLE_STORAGE Reddo2dStateNs reddo2d_state EMBED_UNUSED = {
    .cleared = reddo2d_state_cleared,
    .set = reddo2d_state_set,
    .emptied = reddo2d_state_emptied,
    .stepped = reddo2d_state_stepped,
    .applied = reddo2d_state_applied,
};

#endif
