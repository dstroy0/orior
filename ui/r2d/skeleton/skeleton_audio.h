// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_audio.h: the sound of the skeleton editor. A playback plays the sound of each event key that it meets, at
// the volume and the balance of the key. The sounds stay read between two plays while their files stay the same. The
// device of the system is open from the first sound of a play to its stop. Thus an editor at rest takes no power for it
// (skeleton_audio.c)
#ifndef R2D_SKELETON_AUDIO_H
#define R2D_SKELETON_AUDIO_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/reddo/audio/audio_device.h"
#include "../../../includes/reddo/reddo2d/sound_bank.h"

typedef struct R2dSkeletonAudioCfg R2dSkeletonAudioCfg;

// the event keys with a sound at most, and the most of the volume, in percent
#define R2D_SKELETON_AUDIO_KEYS 1024u
#define R2D_SKELETON_AUDIO_VOLUME_MOST 100u
// the rows of the list of the Audio pane, and the frames of a sound that one peak of its wave covers
#define R2D_SKELETON_AUDIO_ROWS 4u
#define R2D_SKELETON_AUDIO_PEAK 64u

// An event key with a sound. It holds the place of its event in the table, its place in parts of a frame, and the sound
// in the bank. Then come its gain and its balance, as the mixer takes them, and the name of its event
typedef struct
{
    unsigned int event;
    unsigned int place;
    unsigned int sound;
    embed_i32 gain;
    embed_i32 balance;
    char name[REDDO2D_CHAIN_BYTES];
} R2dSkeletonAudioKey;

// What the Audio pane shows: the keys, and the places of those whose event has its visibility dot on, with their count.
// Then come the first of them in the list, and the chosen key, REDDO2D_NONE for none. The sounds, the frames a second,
// the volume and the silence are next. `held` is 1 while a drag holds the slider.
//
// Then come the outputs of the select box, the default one first, with their count and the first one in the list. Last
// is the id of the chosen one, and 1 while the list shows the outputs
typedef struct
{
    const R2dSkeletonAudioKey *keys;
    const unsigned int *rows;
    unsigned int row_count;
    unsigned int first;
    unsigned int chosen;
    const AudioSound *sounds;
    double fps;
    unsigned int volume;
    unsigned int muted;
    int held;
    const AudioOutput *outputs;
    unsigned int output_count;
    unsigned int output_first;
    const char *output;
    int choosing;
} R2dSkeletonAudioShown;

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
// The events with their visibility dot off, a bit each in the REDDO2D_EVENTS bits at `hidden`. Their keys leave the
// list and the plot
void r2d_skeleton_audio_hidden(const R2dSkeletonAudioCfg *args);
// what the Audio pane shows, into `shown_out`
void r2d_skeleton_audio_view(const R2dSkeletonAudioCfg *args);
// The key in the row `row` of the list chosen, or no key chosen where it was the chosen one. The answer is its place,
// and REDDO2D_NONE for a row with no key
unsigned int r2d_skeleton_audio_picked(const R2dSkeletonAudioCfg *args);
// The select box pressed: the list shows the outputs of the system in place of the keys, and a second press shows the
// keys again
void r2d_skeleton_audio_choosing(const R2dSkeletonAudioCfg *args);
// The output in the row `row` of the list chosen, and the keys on show again. The next sound opens it
void r2d_skeleton_audio_chosen(const R2dSkeletonAudioCfg *args);
// The output with the id `output` chosen, empty for the default one. The default one plays where the system has it no
// more
void r2d_skeleton_audio_named(const R2dSkeletonAudioCfg *args);
// the list on show scrolled by `rows` rows
void r2d_skeleton_audio_scrolled(const R2dSkeletonAudioCfg *args);
// the volume `volume` from a drag of the slider, which holds it up to the release
void r2d_skeleton_audio_slid(const R2dSkeletonAudioCfg *args);
void r2d_skeleton_audio_released(const R2dSkeletonAudioCfg *args);
// The strongest sample of the sound `sound` from its frame `from` up to `to`, from 0 to 1. The peaks that hold the two
// frames count whole
float r2d_skeleton_audio_peak(const R2dSkeletonAudioCfg *args);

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
    const unsigned long long *hidden;
    R2dSkeletonAudioShown *shown_out;
    unsigned int row;
    int rows;
    unsigned int sound;
    unsigned int from;
    unsigned int to;
    const char *output;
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
    void (*hidden)(const R2dSkeletonAudioCfg *args);
    void (*view)(const R2dSkeletonAudioCfg *args);
    unsigned int (*picked)(const R2dSkeletonAudioCfg *args);
    void (*choosing)(const R2dSkeletonAudioCfg *args);
    void (*chosen)(const R2dSkeletonAudioCfg *args);
    void (*named)(const R2dSkeletonAudioCfg *args);
    void (*scrolled)(const R2dSkeletonAudioCfg *args);
    void (*slid)(const R2dSkeletonAudioCfg *args);
    void (*released)(const R2dSkeletonAudioCfg *args);
    float (*peak)(const R2dSkeletonAudioCfg *args);
} R2dSkeletonAudioNs;
EMBED_TABLE_LAYOUT(R2dSkeletonAudioNs, read, played, stopped, sounding, loudness, ended, hidden, view, picked, choosing,
                   chosen, named, scrolled, slid, released, peak);
EMBED_TABLE_STORAGE R2dSkeletonAudioNs r2d_skeleton_audio EMBED_UNUSED = {
    .read = r2d_skeleton_audio_read,
    .played = r2d_skeleton_audio_played,
    .stopped = r2d_skeleton_audio_stopped,
    .sounding = r2d_skeleton_audio_sounding,
    .loudness = r2d_skeleton_audio_loudness,
    .ended = r2d_skeleton_audio_ended,
    .hidden = r2d_skeleton_audio_hidden,
    .view = r2d_skeleton_audio_view,
    .picked = r2d_skeleton_audio_picked,
    .choosing = r2d_skeleton_audio_choosing,
    .chosen = r2d_skeleton_audio_chosen,
    .named = r2d_skeleton_audio_named,
    .scrolled = r2d_skeleton_audio_scrolled,
    .slid = r2d_skeleton_audio_slid,
    .released = r2d_skeleton_audio_released,
    .peak = r2d_skeleton_audio_peak,
};

#endif
