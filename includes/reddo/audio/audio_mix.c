// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// audio_mix.c: the mixer (audio.h). The ring holds the orders as segments of one order each. The thread of the game
// fills the next segment and publishes it, and the thread of the device takes the front segment and releases it.
//
// A pass of the mix clears the sum, then adds each voice. A voice adds each sample times the gain of its channel,
// shifted down by 15 bits. A sum of 32 voices stays inside 32 bits. The pass then clamps each sample of the sum to 16
// bits. The adds go in any order and give the same bits, as each add is whole. Thus a voice that ends takes the place
// of the last voice.
//
// The lanes add AUDIO_LANES samples at a time, and the samples past the last whole step go one at a
// time
#include "audio.h"
#include "embed_compiler_directives.h"
#include "memoria_operor/memoria_operor.h"

#if EMBED_HAS_VECTOR_SIZE && EMBED_HAS_BUILTIN(__builtin_convertvector) &&                                             \
    EMBED_HAS_BUILTIN(__builtin_elementwise_min) && EMBED_HAS_BUILTIN(__builtin_elementwise_max)
#define AUDIO_VECTOR 1
#else
#define AUDIO_VECTOR 0
#endif

// the least and the most sample of 16 bits with a sign
#define AUDIO_SAMPLE_LEAST (-32768)
#define AUDIO_SAMPLE_MOST 32767

#if AUDIO_VECTOR
// AUDIO_LANES samples of 16 bits and of 32 bits with a sign
typedef embed_i16 AudioShorts EMBED_VECTOR(16);
typedef embed_i32 AudioWords EMBED_VECTOR(32);
_Static_assert(EMBED_SIZEOF(AudioWords) == AUDIO_LANES * EMBED_SIZEOF(embed_i32),
               "AudioWords holds AUDIO_LANES samples");

// the value `value` in each lane
static inline AudioWords mix_splat(embed_i32 value)
{
    const AudioWords lanes = {0};
    return lanes + value;
}

// the two numbers at `pair` in turn, as the samples of the channels lie
static inline AudioWords mix_paired(const embed_i32 *pair)
{
    return (AudioWords){pair[0], pair[1], pair[0], pair[1], pair[0], pair[1], pair[0], pair[1]};
}
#endif

_Static_assert(AUDIO_CHANNELS == 2u, "the gains of a voice are those of the left and the right channel");
_Static_assert((EMBED_SIZEOF(AudioOrder) & (EMBED_SIZEOF(AudioOrder) - 1u)) == 0u,
               "the bytes of an order are a power of two, as the ring takes them");
_Static_assert((AUDIO_ORDERS & (AUDIO_ORDERS - 1u)) == 0u, "AUDIO_ORDERS is a power of two, as the ring takes it");
_Static_assert((long long)AUDIO_VOICES *(AUDIO_SAMPLE_MOST + 1LL) <= 0x7fffffffLL,
               "a sum of AUDIO_VOICES voices at full gain stays inside 32 bits");

void audio_mixer_begun(const AudioCfg *args)
{
    AudioMixer *const mixer = args->mixer;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = mixer, .val = 0, .bytes = EMBED_SIZEOF(*mixer));
    mixer->sounds = args->sounds;
    mixer->sounds_count = args->sounds_count;
    // the gain is above 0, and an unsigned int holds it
    EMBED_ATOMIC_STORE(&mixer->loudness, (unsigned int)AUDIO_GAIN_ONE);
    (void)anularis.init(&(AnularisCfg){.ring = &mixer->orders,
                                       .buf = mixer->order_bytes,
                                       .capacity = EMBED_SIZEOF(mixer->order_bytes),
                                       .segment_count = AUDIO_ORDERS});
}

void audio_stated(const AudioCfg *args)
{
    EMBED_ATOMIC_STORE(&args->mixer->state, args->state);
}

void audio_loudness(const AudioCfg *args)
{
    const embed_i32 low = (args->gain < 0) ? 0 : args->gain;
    // the gain is above 0, and an unsigned int holds it
    EMBED_ATOMIC_STORE(&args->mixer->loudness, (unsigned int)((low > AUDIO_GAIN_ONE) ? AUDIO_GAIN_ONE : low));
}

unsigned int audio_played(const AudioCfg *args)
{
    AudioMixer *const mixer = args->mixer;
    embed_word at = 0u;
    if (!anularis.seg_next(&(AnularisCfg){.ring = &mixer->orders, .out_index = &at}))
    {
        return AUDIO_FULL;
    }
    const AudioOrder order = {.sound = args->sound, .gain = args->gain, .balance = args->balance};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = anularis.seg_at(&(AnularisCfg){.ring = &mixer->orders, .index = at}),
               .src = &order, .bytes = EMBED_SIZEOF(order));
    anularis.seg_publish(&(AnularisCfg){.ring = &mixer->orders});
    return AUDIO_READ;
}

// The voice that the next order takes: the next free voice, else the voice furthest into its sound
static unsigned int mix_voice_taken(AudioMixer *mixer)
{
    if (mixer->voices < AUDIO_VOICES)
    {
        mixer->voices += 1u;
        return mixer->voices - 1u;
    }
    unsigned int furthest = 0u;
    for (unsigned int voice = 1u; voice < AUDIO_VOICES; voice += 1u)
    {
        furthest = (mixer->voice_at[voice] > mixer->voice_at[furthest]) ? voice : furthest;
    }
    return furthest;
}

// the number `value` clamped from `least` to AUDIO_GAIN_ONE
static embed_i32 mix_bounded(embed_i32 value, embed_i32 least)
{
    const embed_i32 low = (value < least) ? least : value;
    return (low > AUDIO_GAIN_ONE) ? AUDIO_GAIN_ONE : low;
}

// Each order in the ring taken and released. An order of a sound that the mixer has, with frames, starts a voice at
// the first frame of the sound. The mix clamps its gain from 0 to AUDIO_GAIN_ONE, and each product stays in 32 bits.
// A balance to one side takes its share from the gain of the other side
static void mix_orders_taken(AudioMixer *mixer)
{
    embed_word at = 0u;
    while (anularis.seg_front(&(AnularisCfg){.ring = &mixer->orders, .out_index = &at}))
    {
        AudioOrder order;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &order,
                   .src = anularis.seg_at(&(AnularisCfg){.ring = &mixer->orders, .index = at}),
                   .bytes = EMBED_SIZEOF(order));
        anularis.seg_release(&(AnularisCfg){.ring = &mixer->orders});
        if ((order.sound < mixer->sounds_count) && (mixer->sounds[order.sound].count != 0u))
        {
            const unsigned int voice = mix_voice_taken(mixer);
            mixer->voice_sound[voice] = order.sound;
            mixer->voice_at[voice] = 0u;
            const embed_i32 gain = mix_bounded(order.gain, 0);
            const embed_i32 balance = mix_bounded(order.balance, -AUDIO_GAIN_ONE);
            mixer->voice_gain[voice][0] = (gain * (AUDIO_GAIN_ONE - ((balance > 0) ? balance : 0))) >> 15;
            mixer->voice_gain[voice][1] = (gain * (AUDIO_GAIN_ONE + ((balance < 0) ? balance : 0))) >> 15;
        }
    }
}

// The `count` samples at `samples`, each times the gain of its channel at `gain` and shifted down by 15 bits, added
// into the sum `sum`. The first sample is one of the left channel. With `lanes`, the whole steps of AUDIO_LANES go as
// lanes
static void mix_added(embed_i32 *sum, const embed_i16 *samples, unsigned int count, const embed_i32 *gain, int lanes)
{
    unsigned int at = 0u;
#if AUDIO_VECTOR
    if (lanes)
    {
        const AudioWords gains = mix_paired(gain);
        for (; (at + AUDIO_LANES) <= count; at += AUDIO_LANES)
        {
            AudioShorts taken;
            AudioWords total;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &taken, .src = &samples[at], .bytes = EMBED_SIZEOF(taken));
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &total, .src = &sum[at], .bytes = EMBED_SIZEOF(total));
            total += (__builtin_convertvector(taken, AudioWords) * gains) >> 15;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &sum[at], .src = &total, .bytes = EMBED_SIZEOF(total));
        }
    }
#else
    (void)lanes;
#endif
    for (; at < count; at += 1u)
    {
        sum[at] += ((embed_i32)samples[at] * gain[at & 1u]) >> 15;
    }
}

// The `count` samples of the sum `sum` clamped to 16 bits into `out`. With `lanes`, the whole steps of AUDIO_LANES go
// as lanes
static void mix_clamped(embed_i16 *out, const embed_i32 *sum, unsigned int count, int lanes)
{
    unsigned int at = 0u;
#if AUDIO_VECTOR
    if (lanes)
    {
        const AudioWords least = mix_splat(AUDIO_SAMPLE_LEAST);
        const AudioWords most = mix_splat(AUDIO_SAMPLE_MOST);
        for (; (at + AUDIO_LANES) <= count; at += AUDIO_LANES)
        {
            AudioWords total;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &total, .src = &sum[at], .bytes = EMBED_SIZEOF(total));
            const AudioShorts clamped = __builtin_convertvector(
                __builtin_elementwise_min(__builtin_elementwise_max(total, least), most), AudioShorts);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &out[at], .src = &clamped, .bytes = EMBED_SIZEOF(clamped));
        }
    }
#endif
    for (; at < count; at += 1u)
    {
        const embed_i32 low = (sum[at] < AUDIO_SAMPLE_LEAST) ? AUDIO_SAMPLE_LEAST : sum[at];
        // the clamp keeps the sample inside 16 bits with a sign
        out[at] = (embed_i16)((low > AUDIO_SAMPLE_MOST) ? AUDIO_SAMPLE_MOST : low);
    }
}

// One pass of the mix of `mixer` into the `frames` frames at `out`, AUDIO_BLOCK at most. The gain of each voice takes
// the gain `loudness` of all voices. A voice at the end of its sound takes the place of the last voice
static void mix_pass(AudioMixer *mixer, embed_i16 *out, unsigned int frames, embed_i32 loudness, int lanes)
{
    const unsigned int samples = frames * AUDIO_CHANNELS;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = mixer->sum, .val = 0, .bytes = samples * EMBED_SIZEOF(embed_i32));
    unsigned int voice = 0u;
    while (voice < mixer->voices)
    {
        const AudioSound *const sound = &mixer->sounds[mixer->voice_sound[voice]];
        const unsigned int left = sound->count - mixer->voice_at[voice];
        const unsigned int taken = (left < frames) ? left : frames;
        // each gain is AUDIO_GAIN_ONE at most, and the product stays in 32 bits
        const embed_i32 gain[AUDIO_CHANNELS] = {(mixer->voice_gain[voice][0] * loudness) >> 15,
                                                (mixer->voice_gain[voice][1] * loudness) >> 15};
        mix_added(mixer->sum, &sound->frames[mixer->voice_at[voice] * AUDIO_CHANNELS], taken * AUDIO_CHANNELS, gain,
                  lanes);
        mixer->voice_at[voice] += taken;
        const int ended = mixer->voice_at[voice] == sound->count;
        const unsigned int last = mixer->voices - 1u;
        mixer->voice_sound[voice] = ended ? mixer->voice_sound[last] : mixer->voice_sound[voice];
        mixer->voice_at[voice] = ended ? mixer->voice_at[last] : mixer->voice_at[voice];
        mixer->voice_gain[voice][0] = mixer->voice_gain[ended ? last : voice][0];
        mixer->voice_gain[voice][1] = mixer->voice_gain[ended ? last : voice][1];
        mixer->voices -= ended ? 1u : 0u;
        voice += ended ? 0u : 1u;
    }
    mix_clamped(out, mixer->sum, samples, lanes);
}

// The `count` frames at `out` mixed from `mixer` in passes of AUDIO_BLOCK, after the orders start their voices. A
// paused mixer makes no pass. The frames of a muted mixer and of a paused one are silence
static void mix_all(const AudioCfg *args, int lanes)
{
    AudioMixer *const mixer = args->mixer;
    // one read of each holds for the whole call, as the other thread can write them at any time
    const unsigned int state = EMBED_ATOMIC_LOAD(&mixer->state);
    // the gain is AUDIO_GAIN_ONE at most, inside 32 bits with a sign
    const embed_i32 loudness = (embed_i32)EMBED_ATOMIC_LOAD(&mixer->loudness);
    if (state != AUDIO_PAUSED)
    {
        mix_orders_taken(mixer);
        for (unsigned int at = 0u; at < args->count; at += AUDIO_BLOCK)
        {
            const unsigned int frames = ((args->count - at) < AUDIO_BLOCK) ? args->count - at : AUDIO_BLOCK;
            mix_pass(mixer, &args->out[at * AUDIO_CHANNELS], frames, loudness, lanes);
        }
    }
    if (state != AUDIO_SOUNDING)
    {
        // the count of the frames widens to a size before the product
        EMBED_CALL(memor.set, MemoriaCfg, .dst = args->out, .val = 0,
                   .bytes = (embed_word)args->count * AUDIO_CHANNELS * EMBED_SIZEOF(embed_i16));
    }
}

void audio_mixed(const AudioCfg *args)
{
    mix_all(args, 1);
}

void audio_mixed_scalar(const AudioCfg *args)
{
    mix_all(args, 0);
}
