// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_audio.c: the bank, the mixer and the device of the editor. The device reads the sounds on a thread of its
// own. Thus the device closes before the bank changes, and it opens again at the next sound
#include "skeleton_audio.h"

#include "../../../includes/reddo/audio/audio_device.h"
#include "../../../includes/reddo/reddo2d/dopesheet.h"
#include "memoria_operor/memoria_operor.h"

// The sound of the editor: the bank with the digest of its files, and 1 after its read. Then the keys with their
// count, and the mixer with its device. Next are the volume in percent and 1 where all is silent. Last is the owner of
// the cells of the bank
typedef struct
{
    Reddo2dSoundBank bank;
    unsigned char digest[REDDO2D_BANK_DIGEST];
    int banked;
    R2dSkeletonAudioKey keys[R2D_SKELETON_AUDIO_KEYS];
    unsigned int count;
    AudioMixer mixer;
    AudioDevice device;
    unsigned int volume;
    unsigned int muted;
    const CellOwner *owner;
} SkeletonAudio;

static SkeletonAudio s_audio = {.volume = R2D_SKELETON_AUDIO_VOLUME_MOST};

// the volume and the silence of the editor put on the mixer
static void audio_loudness_put(void)
{
    // the volume is 100 at most, and the product fits 32 bits
    EMBED_CALL(audio.loudness, AudioCfg, .mixer = &s_audio.mixer,
               .gain = (embed_i32)((s_audio.volume * (unsigned int)AUDIO_GAIN_ONE) / R2D_SKELETON_AUDIO_VOLUME_MOST));
    EMBED_CALL(audio.stated, AudioCfg, .mixer = &s_audio.mixer,
               .state = (s_audio.muted != 0u) ? AUDIO_MUTED : AUDIO_SOUNDING);
}

// the bank read again where the digest of its files is another one
static void audio_bank_read(const R2dSkeletonAudioCfg *args)
{
    unsigned char digest[REDDO2D_BANK_DIGEST];
    Reddo2dSoundBankCfg bank = {.bank = &s_audio.bank,
                                .skeleton_read = args->skeleton_read,
                                .folder = args->folder,
                                .digest_out = digest,
                                .owner = args->owner};
    const int known = reddo2d_sound_bank.digest(&bank) == REDDO2D_READ;
    if (known && s_audio.banked &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = digest, .other = s_audio.digest, .bytes = sizeof(digest)) == 0))
    {
        return;
    }
    r2d_skeleton_audio_ended(args);
    s_audio.owner = args->owner;
    // past the bound of the bank, the sounds inside it play
    (void)reddo2d_sound_bank.read(&bank);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_audio.digest, .src = digest, .bytes = sizeof(digest));
    s_audio.banked = known;
}

// the number `value` from -1 to 1 as a gain of the mixer
static embed_i32 audio_gain(double value)
{
    const double kept = (value > 1.0) ? 1.0 : ((value < -1.0) ? -1.0 : value);
    // the product is inside 16 bits and a sign
    return (embed_i32)(kept * (double)AUDIO_GAIN_ONE);
}

void r2d_skeleton_audio_read(const R2dSkeletonAudioCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    s_audio.count = 0u;
    audio_bank_read(args);
    if (args->animation >= skeleton->count.animations)
    {
        return;
    }
    const Reddo2dAnimation *const animation = &skeleton->animations[args->animation];
    for (unsigned int at = 0u; (at < animation->keys) && (s_audio.count < R2D_SKELETON_AUDIO_KEYS); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[animation->first_key + at];
        const unsigned int event = REDDO2D_SKELETON_INDEX(key->target);
        const unsigned int sound = (key->timeline == REDDO2D_TIMELINE_EVENT) ? s_audio.bank.event[event] : REDDO2D_NONE;
        if (sound == REDDO2D_NONE)
        {
            continue;
        }
        s_audio.keys[s_audio.count] =
            (R2dSkeletonAudioKey){.event = event,
                                  .place = EMBED_CALL(reddo2d_dopesheet_rate.placed, Reddo2dDopesheetCfg,
                                                      .seconds = key->time, .fps = skeleton->fps),
                                  .sound = sound,
                                  .gain = audio_gain(key->value[REDDO2D_EVENT_VOLUME]),
                                  .balance = audio_gain(key->value[REDDO2D_EVENT_BALANCE])};
        s_audio.count += 1u;
    }
}

unsigned int r2d_skeleton_audio_played(const R2dSkeletonAudioCfg *args)
{
    unsigned int started = 0u;
    for (unsigned int at = 0u; at < s_audio.count; at += 1u)
    {
        const R2dSkeletonAudioKey *const key = &s_audio.keys[at];
        const int met = (key->event == args->event) && (key->place >= args->place) &&
                        ((key->place - args->place) < args->parts) && (s_audio.bank.answer[key->sound] == REDDO2D_READ);
        if (!met)
        {
            continue;
        }
        if (s_audio.device.open == 0u)
        {
            EMBED_CALL(audio.mixer_begun, AudioCfg, .mixer = &s_audio.mixer, .sounds = s_audio.bank.sounds,
                       .sounds_count = s_audio.bank.count);
            audio_loudness_put();
            // a system with no device plays with no sound
            (void)EMBED_CALL(audio_device.opened, AudioDeviceCfg, .device = &s_audio.device, .mixer = &s_audio.mixer);
        }
        const unsigned int answer = EMBED_CALL(audio.played, AudioCfg, .mixer = &s_audio.mixer, .sound = key->sound,
                                               .gain = key->gain, .balance = key->balance);
        started += (answer == AUDIO_READ) ? 1u : 0u;
    }
    return started;
}

void r2d_skeleton_audio_stopped(const R2dSkeletonAudioCfg *args)
{
    (void)args;
    EMBED_CALL(audio_device.closed, AudioDeviceCfg, .device = &s_audio.device);
}

int r2d_skeleton_audio_sounding(const R2dSkeletonAudioCfg *args)
{
    (void)args;
    return s_audio.device.open != 0u;
}

void r2d_skeleton_audio_loudness(const R2dSkeletonAudioCfg *args)
{
    s_audio.volume = (args->volume < R2D_SKELETON_AUDIO_VOLUME_MOST) ? args->volume : R2D_SKELETON_AUDIO_VOLUME_MOST;
    s_audio.muted = args->muted;
    audio_loudness_put();
}

void r2d_skeleton_audio_ended(const R2dSkeletonAudioCfg *args)
{
    r2d_skeleton_audio_stopped(args);
    EMBED_CALL(reddo2d_sound_bank.ended, Reddo2dSoundBankCfg, .bank = &s_audio.bank, .owner = s_audio.owner);
    s_audio.count = 0u;
    s_audio.banked = 0;
}
