// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// soundtrack.c: the keys of an animation lie in the order of their timelines, and those of the events in the order of
// time. Thus two binary searches give the keys of the events, and one walk over them gives the sounds in turn. A mix
// goes up to the sample of the next key, starts its sound, and goes on
#include "soundtrack.h"

#include "../../base/arith/arith.h"

// The place of the first key of `animation` whose timeline is not below `timeline`, from the start of the animation
static unsigned int track_bound(const Reddo2dSkeleton *skeleton, const Reddo2dAnimation *animation,
                                unsigned int timeline)
{
    unsigned int from = 0u;
    unsigned int to = animation->keys;
    while (from < to)
    {
        const unsigned int middle = from + ((to - from) / 2u);
        const int below = skeleton->keys[animation->first_key + middle].timeline < timeline;
        from = below ? middle + 1u : from;
        to = below ? to : middle;
    }
    return from;
}

// the place of the sound of the event key `key` in `bank`, or REDDO2D_NONE where the event has none
static unsigned int track_sound(const Reddo2dSoundBank *bank, const Reddo2dKey *key)
{
    return bank->event[REDDO2D_SKELETON_INDEX(key->target)];
}

// the volume or the balance `value` as a gain of the mixer, from -AUDIO_GAIN_ONE to AUDIO_GAIN_ONE
static embed_i32 track_gain(double value)
{
    const double kept = (value > 1.0) ? 1.0 : ((value < -1.0) ? -1.0 : value);
    // the product is inside 16 bits and a sign
    return (embed_i32)(kept * (double)AUDIO_GAIN_ONE);
}

void reddo2d_soundtrack_begun(const Reddo2dSoundtrackCfg *args)
{
    Reddo2dSoundtrack *const track = args->track;
    *track = (Reddo2dSoundtrack){.skeleton = args->skeleton_read, .bank = args->bank_read};
    EMBED_CALL(audio.mixer_begun, AudioCfg, .mixer = &track->mixer, .sounds = args->bank_read->sounds,
               .sounds_count = args->bank_read->count);
}

void reddo2d_soundtrack_animated(const Reddo2dSoundtrackCfg *args)
{
    Reddo2dSoundtrack *const track = args->track;
    const Reddo2dAnimation *const animation = &track->skeleton->animations[args->animation];
    const unsigned int first = track_bound(track->skeleton, animation, REDDO2D_TIMELINE_EVENT);
    track->first = animation->first_key + first;
    track->keys = track_bound(track->skeleton, animation, REDDO2D_TIMELINE_EVENT + 1u) - first;
    track->second = args->second;
    track->duration = animation->duration * args->second;
    // the plays of an animation with no length fall on one sample, and one of them is all of them
    track->plays = (track->duration > 0.0) ? args->plays : 1.0;
    track->key = 0u;
    track->play = 0.0;
    track->at = 0ULL;
}

// the sound of the event key `key` of `track` started
static void track_started(Reddo2dSoundtrack *track, const Reddo2dKey *key)
{
    const unsigned int sound = track_sound(track->bank, key);
    if ((sound == REDDO2D_NONE) || (track->bank->answer[sound] != REDDO2D_READ))
    {
        return;
    }
    const AudioCfg order = {.mixer = &track->mixer,
                            .sound = sound,
                            .gain = track_gain(key->value[REDDO2D_EVENT_VOLUME]),
                            .balance = track_gain(key->value[REDDO2D_EVENT_BALANCE])};
    if (audio.played(&order) == AUDIO_FULL)
    {
        // a mix of no samples takes each order that waits, and the ring has room again
        EMBED_CALL(audio.mixed, AudioCfg, .mixer = &track->mixer, .count = 0u);
        (void)audio.played(&order);
    }
}

void reddo2d_soundtrack_mixed(const Reddo2dSoundtrackCfg *args)
{
    Reddo2dSoundtrack *const track = args->track;
    unsigned int done = 0u;
    while (done < args->count)
    {
        unsigned int count = args->count - done;
        const int waits = (track->key < track->keys) && (track->play < track->plays);
        if (waits)
        {
            const Reddo2dKey *const key = &track->skeleton->keys[track->first + track->key];
            const double place = arith_round((track->play * track->duration) + (key->time * track->second));
            const double left = place - (double)track->at;
            if (left <= 0.0)
            {
                track_started(track, key);
                const int last = (track->key + 1u) == track->keys;
                track->key = last ? 0u : (track->key + 1u);
                track->play += last ? 1.0 : 0.0;
                continue;
            }
            // the lesser of the two is a count of the call
            count = (left < (double)count) ? (unsigned int)left : count;
        }
        EMBED_CALL(audio.mixed, AudioCfg, .mixer = &track->mixer, .out = &args->out[(embed_word)done * AUDIO_CHANNELS],
                   .count = count);
        done += count;
        track->at += count;
    }
}

unsigned int reddo2d_soundtrack_counted(const Reddo2dSoundtrackCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAnimation *const animation = &skeleton->animations[args->animation];
    const unsigned int end = track_bound(skeleton, animation, REDDO2D_TIMELINE_EVENT + 1u);
    unsigned int answer = REDDO2D_READ;
    *args->count_out = 0u;
    for (unsigned int at = track_bound(skeleton, animation, REDDO2D_TIMELINE_EVENT);
         (answer == REDDO2D_READ) && (at < end); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[animation->first_key + at];
        const unsigned int sound = track_sound(args->bank_read, key);
        answer = (sound != REDDO2D_NONE) ? args->bank_read->answer[sound] : REDDO2D_READ;
        *args->count_out += (sound != REDDO2D_NONE) ? 1u : 0u;
        *args->line_out =
            (answer != REDDO2D_READ) ? skeleton->events[args->bank_read->from[sound]].line : *args->line_out;
    }
    return answer;
}
