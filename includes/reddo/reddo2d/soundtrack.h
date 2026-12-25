// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// soundtrack.h: the sound of an animation, mixed from the keys of its events. Each key of an event with a sound starts
// that sound at the sample of its time. The key gives the volume and the balance. The caller takes the samples in the
// order of time, as many as it wants at once. A video export writes them beside its frames (soundtrack.c)
#ifndef REDDO2D_SOUNDTRACK_H
#define REDDO2D_SOUNDTRACK_H
#include "embed_dispatch_layout.h"
#include "sound_bank.h"

typedef struct Reddo2dSoundtrackCfg Reddo2dSoundtrackCfg;

// The track: its skeleton and its bank, and the mixer that plays the sounds. Then come its first key of an event and
// the count of those keys. Next are the samples in a second of the animation, and the samples of one play with the
// count of the plays. Last are the key and the play that come next, and the sample that comes next, counted from the
// start of the first play
typedef struct
{
    const Reddo2dSkeleton *skeleton;
    const Reddo2dSoundBank *bank;
    AudioMixer mixer;
    unsigned int first;
    unsigned int keys;
    double second;
    double duration;
    double plays;
    unsigned int key;
    double play;
    unsigned long long at;
} Reddo2dSoundtrack;

// `track` begun on `skeleton_read` with the sounds of `bank_read`. It is silent up to its first animation
void reddo2d_soundtrack_begun(const Reddo2dSoundtrackCfg *args);
// The animation `animation` put next on `track`, for `plays` plays one after the other. One second of the animation has
// `second` samples. The sounds that play go on to their ends
void reddo2d_soundtrack_animated(const Reddo2dSoundtrackCfg *args);
// the next `count` samples of `track` put into `out`, each with its left and its right channel
void reddo2d_soundtrack_mixed(const Reddo2dSoundtrackCfg *args);
// The keys of the animation `animation` that start a sound of `bank_read`, counted into `count_out`. The answer is
// REDDO2D_READ, or the refusal of the first sound that does not read, with the line of its event in `line_out`
unsigned int reddo2d_soundtrack_counted(const Reddo2dSoundtrackCfg *args);

struct Reddo2dSoundtrackCfg
{
    Reddo2dSoundtrack *track;
    const Reddo2dSkeleton *skeleton_read;
    const Reddo2dSoundBank *bank_read;
    unsigned int animation;
    double plays;
    double second;
    embed_i16 *out;
    unsigned int count;
    unsigned int *count_out;
    unsigned int *line_out;
};

typedef struct
{
    void (*begun)(const Reddo2dSoundtrackCfg *args);
    void (*animated)(const Reddo2dSoundtrackCfg *args);
    void (*mixed)(const Reddo2dSoundtrackCfg *args);
    unsigned int (*counted)(const Reddo2dSoundtrackCfg *args);
} Reddo2dSoundtrackNs;
EMBED_TABLE_LAYOUT(Reddo2dSoundtrackNs, begun, animated, mixed, counted);
EMBED_TABLE_STORAGE Reddo2dSoundtrackNs reddo2d_soundtrack EMBED_UNUSED = {
    .begun = reddo2d_soundtrack_begun,
    .animated = reddo2d_soundtrack_animated,
    .mixed = reddo2d_soundtrack_mixed,
    .counted = reddo2d_soundtrack_counted,
};

#endif
