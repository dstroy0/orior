// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_audio.h: the sound of the skeleton editor. A playback plays the sound of each event key that it meets, at
// the volume and the balance of the key. The sounds stay read between two plays while their files stay the same. The
// device of the system is open from the first sound of a play to its stop. Thus an editor at rest takes no power for it
// (skeleton_audio.c)
#ifndef R2D_SKELETON_AUDIO_H
#define R2D_SKELETON_AUDIO_H
#include "../../../includes/callback_cfg/callback_cfg.h"
#include "../../../includes/reddo/reddo2d/sound_bank.h"

typedef struct R2dSkeletonAudioCfg R2dSkeletonAudioCfg;

// the event keys with a sound at most, and the most of the volume, in percent
#define R2D_SKELETON_AUDIO_KEYS 1024u
#define R2D_SKELETON_AUDIO_VOLUME_MOST 100u

// An event key with a sound. It holds the place of its event in the table, its place in parts of a frame, and the sound
// in the bank. Then come its gain and its balance, as the mixer takes them
typedef struct
{
    unsigned int event;
    unsigned int place;
    unsigned int sound;
    embed_i32 gain;
    embed_i32 balance;
} R2dSkeletonAudioKey;

// The event keys of the animation `animation` of `skeleton_read` read, with their sounds. The folder of the skeleton
// file is `folder`. The sounds read again only where a file or a path is another one, and the sounds that play then
// stop. `owner` has the cells of the sounds up to the end
void r2d_skeleton_audio_read(const R2dSkeletonAudioCfg *args);
// The sound of each key of the event `event` in the `parts` parts from the place `place` started. The answer is the
// count of the sounds that started
unsigned int r2d_skeleton_audio_played(const R2dSkeletonAudioCfg *args);
// each sound stopped at once and the device closed. A second call changes nothing
void r2d_skeleton_audio_stopped(const R2dSkeletonAudioCfg *args);
// 1 from the first sound of a play to its stop
int r2d_skeleton_audio_sounding(const R2dSkeletonAudioCfg *args);
// The volume `volume` in percent put on all sounds, and silence where `muted` is 1. The sounds that play take both
void r2d_skeleton_audio_loudness(const R2dSkeletonAudioCfg *args);
// the sounds given back, for a file that closes
void r2d_skeleton_audio_ended(const R2dSkeletonAudioCfg *args);

struct R2dSkeletonAudioCfg
{
    const Reddo2dSkeleton *skeleton_read;
    unsigned int animation;
    const char *folder;
    unsigned int event;
    unsigned int place;
    unsigned int parts;
    unsigned int volume;
    unsigned int muted;
    const CellOwner *owner;
};

typedef struct
{
    void (*read)(const R2dSkeletonAudioCfg *args);
    unsigned int (*played)(const R2dSkeletonAudioCfg *args);
    void (*stopped)(const R2dSkeletonAudioCfg *args);
    int (*sounding)(const R2dSkeletonAudioCfg *args);
    void (*loudness)(const R2dSkeletonAudioCfg *args);
    void (*ended)(const R2dSkeletonAudioCfg *args);
} R2dSkeletonAudioNs;
EMBED_TABLE_LAYOUT(R2dSkeletonAudioNs, read, played, stopped, sounding, loudness, ended);
EMBED_TABLE_STORAGE R2dSkeletonAudioNs r2d_skeleton_audio EMBED_UNUSED = {
    .read = r2d_skeleton_audio_read,
    .played = r2d_skeleton_audio_played,
    .stopped = r2d_skeleton_audio_stopped,
    .sounding = r2d_skeleton_audio_sounding,
    .loudness = r2d_skeleton_audio_loudness,
    .ended = r2d_skeleton_audio_ended,
};

#endif
