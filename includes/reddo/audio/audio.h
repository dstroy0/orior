// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// audio.h: the sound of a game. A sound is whole PCM of 16 bits, two channels at AUDIO_RATE. The read of a WAV file, or
// of the samples that a decoder gives, makes it once. The mixer adds the voices that play into one buffer of the
// device, and the device takes it.
//
// Two threads share the mixer, and no lock. The thread of the game puts an order to play a sound into a ring of
// MMgr (memoria_anularis.h), and only that thread writes the ring. The thread of the device takes the orders and owns
// the voices. The sounds do not change while the device runs. A caller closes the device before it gives back the
// cells of the sounds.
//
// The mix adds AUDIO_LANES samples at a time where the compiler has vectors, and its scalar form gives the same bits
// (audio_wave.c, audio_mix.c). The device of each system is a body of its own (audio_device.h).
//
// The mixer has a state, one word that the thread of the game writes and the thread of the device reads. It puts the
// sounds on, mutes them, or pauses them
#ifndef AUDIO_H
#define AUDIO_H
#include "embed_atomic.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "memoria_anularis/memoria_anularis.h"

typedef struct AudioCfg AudioCfg;

// The frames of each second and the channels of each frame, left then right, which the device plays
#define AUDIO_RATE 48000u
#define AUDIO_CHANNELS 2u

// The voices that play at once, and the orders that wait in the ring, a power of two. Then the frames that one pass of
// the mix adds, and the samples that one step of the lanes adds
#define AUDIO_VOICES 32u
#define AUDIO_ORDERS 64u
#define AUDIO_BLOCK 512u
#define AUDIO_LANES 8u

// The gain of a voice at full strength, in 1/32768. Then the most frames of a sound, ten minutes
#define AUDIO_GAIN_ONE 32768
#define AUDIO_FRAMES_MOST (AUDIO_RATE * 600u)

// The answers. A WAV file reads, or it is not a WAV file of RIFF. The next is a file that is not PCM of 8 or 16 bits in
// one or two channels at a rate from 8000 to 192000. Then a sound past AUDIO_FRAMES_MOST, and a full ring. Last, a
// system that gives no device
#define AUDIO_READ 0u
#define AUDIO_NOT_WAVE 1u
#define AUDIO_FORMAT 2u
#define AUDIO_TOO_LARGE 3u
#define AUDIO_FULL 4u
#define AUDIO_NO_DEVICE 5u

// The states of a mixer. A muted mixer gives silence while its voices go on. A paused mixer gives silence too, but its
// voices stay where they are and its orders wait in the ring
#define AUDIO_SOUNDING 0u
#define AUDIO_MUTED 1u
#define AUDIO_PAUSED 2u

// A sound: its frames, each a sample of the left and then of the right, and the count of its frames
typedef struct
{
    const embed_i16 *frames;
    unsigned int count;
} AudioSound;

// The samples that a decoder gives: 16 bits each, the channels of a frame side by side. Then the count of the frames,
// their rate in a second and their channels
typedef struct
{
    const embed_i16 *samples;
    unsigned int count;
    unsigned int rate;
    unsigned int channels;
} AudioPcm;

// An order to play the sound `sound` at the gain `gain`, in 1/32768. The balance takes strength from one channel, from
// -AUDIO_GAIN_ONE for the left channel alone to AUDIO_GAIN_ONE for the right one alone. `filled` is 0, and it makes the
// bytes of an order a power of two, as the ring takes them
typedef struct
{
    unsigned int sound;
    embed_i32 gain;
    embed_i32 balance;
    unsigned int filled;
} AudioOrder;

// The mixer: the sounds that its voices play. Then each voice with its sound, its next frame and the gain of each of
// its channels, and the count of the voices that play. The sum of one pass comes next, then the ring of the orders and
// its bytes. Then comes the state, an AUDIO_SOUNDING, AUDIO_MUTED or AUDIO_PAUSED. Last is the gain of all voices, in
// 1/32768
typedef struct
{
    const AudioSound *sounds;
    unsigned int sounds_count;
    unsigned int voice_sound[AUDIO_VOICES];
    unsigned int voice_at[AUDIO_VOICES];
    embed_i32 voice_gain[AUDIO_VOICES][AUDIO_CHANNELS];
    unsigned int voices;
    embed_i32 sum[AUDIO_BLOCK * AUDIO_CHANNELS];
    mmgr_ring orders;
    EMBED_ALIGN(8) unsigned char order_bytes[AUDIO_ORDERS * EMBED_SIZEOF(AudioOrder)];
    embed_atomic_u32 state;
    embed_atomic_u32 loudness;
} AudioMixer;

// The frames of the sound that the `length` bytes at `text` hold, at the rate `rate`, into `frames_out`. A rate of 0 is
// AUDIO_RATE. The answer is AUDIO_READ, AUDIO_NOT_WAVE, AUDIO_FORMAT or AUDIO_TOO_LARGE
unsigned int audio_wave_counted(const AudioCfg *args);
// The sound that the `length` bytes at `text` hold, read into the `frames_count` frames at `frames`, the count that
// audio_wave_counted gives for the same `rate`. Each frame comes at that rate in two channels, between the two frames
// of the file on each side of it. One channel goes to both. The answer is that of audio_wave_counted
unsigned int audio_wave_read(const AudioCfg *args);
// audio_wave_counted for the samples `pcm`, which need not be there yet. The answer is AUDIO_READ, AUDIO_FORMAT or
// AUDIO_TOO_LARGE
unsigned int audio_pcm_counted(const AudioCfg *args);
// audio_wave_read for the samples `pcm`, into the count of frames that audio_pcm_counted gives for the same `rate`
unsigned int audio_pcm_read(const AudioCfg *args);
// The mixer `mixer` begun with the `sounds_count` sounds at `sounds`, with no voice and no order. Its sounds are on,
// and the gain of all voices is AUDIO_GAIN_ONE
void audio_mixer_begun(const AudioCfg *args);
// the state of `mixer` set to `state`. The next mix of the device takes it
void audio_stated(const AudioCfg *args);
// The gain `gain` put on all voices of `mixer`, from 0 to AUDIO_GAIN_ONE. The next mix of the device takes it, for the
// voices that play too
void audio_loudness(const AudioCfg *args);
// An order to play the sound `sound` of `mixer` at the gain `gain` and the balance `balance`, put in the ring. A
// balance of 0 plays both channels at the gain. Only the thread of the game calls this. The answer is AUDIO_READ, or
// AUDIO_FULL where the ring has no room
unsigned int audio_played(const AudioCfg *args);
// The `count` frames at `out` mixed from each voice of `mixer`, after the orders in the ring start their voices. Only
// the thread of the device calls this. A sound that ends gives back its voice. Where all voices play, an order takes
// the voice furthest into its sound
void audio_mixed(const AudioCfg *args);
// audio_mixed one sample at a time, the reference that the lanes match
void audio_mixed_scalar(const AudioCfg *args);

struct AudioCfg
{
    const unsigned char *text;
    unsigned int length;
    const AudioPcm *pcm;
    unsigned int rate;
    unsigned int *frames_out;
    embed_i16 *frames;
    unsigned int frames_count;
    AudioMixer *mixer;
    const AudioSound *sounds;
    unsigned int sounds_count;
    unsigned int sound;
    embed_i32 gain;
    embed_i32 balance;
    embed_i16 *out;
    unsigned int count;
    unsigned int state;
};

typedef struct
{
    unsigned int (*wave_counted)(const AudioCfg *args);
    unsigned int (*wave_read)(const AudioCfg *args);
    unsigned int (*pcm_counted)(const AudioCfg *args);
    unsigned int (*pcm_read)(const AudioCfg *args);
    void (*mixer_begun)(const AudioCfg *args);
    unsigned int (*played)(const AudioCfg *args);
    void (*mixed)(const AudioCfg *args);
    void (*mixed_scalar)(const AudioCfg *args);
    void (*stated)(const AudioCfg *args);
    void (*loudness)(const AudioCfg *args);
} AudioNs;
EMBED_TABLE_LAYOUT(AudioNs, wave_counted, wave_read, pcm_counted, pcm_read, mixer_begun, played, mixed, mixed_scalar,
                   stated, loudness);
EMBED_TABLE_STORAGE AudioNs audio EMBED_UNUSED = {
    .wave_counted = audio_wave_counted,
    .wave_read = audio_wave_read,
    .pcm_counted = audio_pcm_counted,
    .pcm_read = audio_pcm_read,
    .mixer_begun = audio_mixer_begun,
    .played = audio_played,
    .mixed = audio_mixed,
    .mixed_scalar = audio_mixed_scalar,
    .stated = audio_stated,
    .loudness = audio_loudness,
};

#endif
