// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// audio_test.c: the check of the sound. A WAV file of 16 bits in two channels at the rate of the mixer reads as it is.
// A file of 8 bits in one channel at half the rate reads to both channels, with a frame between each two. The walk
// passes over a chunk of an odd count and its pad. A file that is not RIFF, a format that the read does not take, and
// a chunk past the end each refuse.
//
// The mixer adds each voice at its gain and clamps the sum to 16 bits. A sound that ends gives back its voice. Where
// all voices play, an order takes the voice furthest into its sound. A full ring refuses an order. A muted mixer gives
// silence, and its voices go on. A paused mixer gives silence, and its voices stay where they are.
//
// The lanes give the same bits as the scalar form over many orders and many counts of frames. Last, the device of the
// system plays a sound of silence where the system has an output, and its close stops its thread
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/audio/audio_device.h"
#include "../../../ui/cli/cli_check.h"

// the bytes of the WAV files that the checks write, and the frames of the sounds of the mixer
#define WAVE_TEST_BYTES 512u
#define MIX_TEST_FRAMES 4096u
#define MIX_TEST_SOUNDS 4u

// The frames of the sound of silence of the device, a second. Then the longest wait for the output, and the frames
// that the output takes in that wait at the least, a tenth of a second
#define DEVICE_TEST_FRAMES AUDIO_RATE
#define DEVICE_TEST_WAIT_MS 1000u
#define DEVICE_TEST_GIVEN (AUDIO_RATE / 10u)

// A WAV file under construction: its bytes and the count of them
typedef struct
{
    unsigned char bytes[WAVE_TEST_BYTES];
    unsigned int at;
} WaveText;

// the number `value` of `bytes` bytes, low byte first, at the end of `text`
static void wave_number(WaveText *text, unsigned int value, unsigned int bytes)
{
    for (unsigned int at = 0u; at < bytes; at += 1u)
    {
        // each byte is the next 8 bits of the number
        text->bytes[text->at] = (unsigned char)(value >> (8u * at));
        text->at += 1u;
    }
}

// the 4 bytes of `id` at the end of `text`
static void wave_id(WaveText *text, const char *id)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &text->bytes[text->at], .src = id, .bytes = 4u);
    text->at += 4u;
}

// The head of RIFF and the chunk `fmt ` of `format`, `channels`, `rate` and `bits` begun in `text`. With `odd`, a
// chunk `LIST` of 3 bytes and its pad come after it. The end of the file sets the count of RIFF
static void wave_begun(WaveText *text, unsigned int format, unsigned int channels, unsigned int rate, unsigned int bits,
                       int odd)
{
    text->at = 0u;
    wave_id(text, "RIFF");
    wave_number(text, 0u, 4u);
    wave_id(text, "WAVE");
    wave_id(text, "fmt ");
    wave_number(text, 16u, 4u);
    wave_number(text, format, 2u);
    wave_number(text, channels, 2u);
    wave_number(text, rate, 4u);
    wave_number(text, rate * channels * (bits / 8u), 4u);
    wave_number(text, channels * (bits / 8u), 2u);
    wave_number(text, bits, 2u);
    if (odd)
    {
        wave_id(text, "LIST");
        wave_number(text, 3u, 4u);
        wave_number(text, 0x616263u, 3u);
        wave_number(text, 0u, 1u);
    }
}

// the chunk `data` of the `bytes` bytes at `data` at the end of `text`, and the count of RIFF set
static void wave_ended(WaveText *text, const unsigned char *data, unsigned int bytes)
{
    wave_id(text, "data");
    wave_number(text, bytes, 4u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &text->bytes[text->at], .src = data, .bytes = bytes);
    text->at += bytes;
    const unsigned int whole = text->at;
    text->at = 4u;
    wave_number(text, whole - 8u, 4u);
    text->at = whole;
}

// the answer of a read of `text` into `frames`, with its count of frames in `count`
static unsigned int wave_taken(const WaveText *text, embed_i16 *frames, unsigned int *count)
{
    unsigned int answer =
        EMBED_CALL(audio.wave_counted, AudioCfg, .text = text->bytes, .length = text->at, .frames_out = count);
    answer = (answer == AUDIO_READ) ? EMBED_CALL(audio.wave_read, AudioCfg, .text = text->bytes, .length = text->at,
                                                 .frames = frames, .frames_count = *count)
                                    : answer;
    return answer;
}

static void waves_checked(void)
{
    WaveText text;
    embed_i16 frames[64];
    unsigned int count = 0u;
    static const unsigned char s_whole[16] = {0x01, 0x00, 0xff, 0xff, 0x00, 0x80, 0xff, 0x7f,
                                              0x10, 0x00, 0x20, 0x00, 0x30, 0x00, 0x40, 0x00};
    wave_begun(&text, 1u, 2u, AUDIO_RATE, 16u, 0);
    wave_ended(&text, s_whole, EMBED_SIZEOF(s_whole));
    cli_check((wave_taken(&text, frames, &count) == AUDIO_READ) && (count == 4u) && (frames[0] == 1) &&
                  (frames[1] == -1) && (frames[2] == -32768) && (frames[3] == 32767) && (frames[7] == 64),
              "a WAV file of 16 bits in two channels at the rate of the mixer reads as it is");
    static const unsigned char s_half[3] = {0u, 128u, 255u};
    wave_begun(&text, 1u, 1u, AUDIO_RATE / 2u, 8u, 1);
    wave_ended(&text, s_half, EMBED_SIZEOF(s_half));
    cli_check((wave_taken(&text, frames, &count) == AUDIO_READ) && (count == 5u) && (frames[0] == -32768) &&
                  (frames[1] == -32768) && (frames[2] == -16384) && (frames[4] == 0) && (frames[6] == 16256) &&
                  (frames[8] == 32512) && (frames[9] == 32512),
              "a file of 8 bits in one channel at half the rate reads to both channels, a frame between each two, "
              "past a chunk of an odd count");
    WaveText none = {.at = 12u};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = none.bytes, .src = "RIFX\0\0\0\0WAVE", .bytes = 12u);
    cli_check(wave_taken(&none, frames, &count) == AUDIO_NOT_WAVE, "a file that is not RIFF refuses");
    wave_begun(&text, 3u, 2u, AUDIO_RATE, 16u, 0);
    wave_ended(&text, s_whole, EMBED_SIZEOF(s_whole));
    const unsigned int floating = wave_taken(&text, frames, &count);
    wave_begun(&text, 1u, 2u, AUDIO_RATE, 24u, 0);
    wave_ended(&text, s_whole, 12u);
    cli_check((floating == AUDIO_FORMAT) && (wave_taken(&text, frames, &count) == AUDIO_FORMAT),
              "a format of floats, or of 24 bits, refuses");
    wave_begun(&text, 1u, 2u, AUDIO_RATE, 16u, 0);
    wave_ended(&text, s_whole, EMBED_SIZEOF(s_whole));
    text.at -= 4u;
    cli_check(wave_taken(&text, frames, &count) == AUDIO_NOT_WAVE, "a chunk past the end of the file refuses");
}

// a sound of `count` frames, each sample `sample`
static void sound_filled(embed_i16 *frames, unsigned int count, embed_i16 sample)
{
    for (unsigned int at = 0u; at < count * AUDIO_CHANNELS; at += 1u)
    {
        frames[at] = sample;
    }
}

static void mixes_checked(void)
{
    static embed_i16 s_loud[16];
    static embed_i16 s_low[16];
    static embed_i16 s_short[6];
    static embed_i16 s_out[64];
    static AudioMixer s_mixer;
    sound_filled(s_loud, 8u, 30000);
    sound_filled(s_low, 8u, -1001);
    sound_filled(s_short, 3u, 1000);
    const AudioSound sounds[3] = {{s_loud, 8u}, {s_low, 8u}, {s_short, 3u}};
    EMBED_CALL(audio.mixer_begun, AudioCfg, .mixer = &s_mixer, .sounds = sounds, .sounds_count = 3u);
    (void)EMBED_CALL(audio.played, AudioCfg, .mixer = &s_mixer, .sound = 0u, .gain = AUDIO_GAIN_ONE);
    (void)EMBED_CALL(audio.played, AudioCfg, .mixer = &s_mixer, .sound = 0u, .gain = AUDIO_GAIN_ONE);
    EMBED_CALL(audio.mixed, AudioCfg, .mixer = &s_mixer, .out = s_out, .count = 2u);
    cli_check((s_out[0] == 32767) && (s_out[3] == 32767), "two loud voices clamp to the most of 16 bits");
    EMBED_CALL(audio.mixer_begun, AudioCfg, .mixer = &s_mixer, .sounds = sounds, .sounds_count = 3u);
    (void)EMBED_CALL(audio.played, AudioCfg, .mixer = &s_mixer, .sound = 1u, .gain = AUDIO_GAIN_ONE / 2);
    (void)EMBED_CALL(audio.played, AudioCfg, .mixer = &s_mixer, .sound = 2u, .gain = AUDIO_GAIN_ONE);
    EMBED_CALL(audio.mixed, AudioCfg, .mixer = &s_mixer, .out = s_out, .count = 5u);
    cli_check((s_out[0] == 1000 - 501) && (s_out[5] == 1000 - 501) && (s_out[6] == -501) && (s_out[9] == -501),
              "a voice adds at its gain, and a sound that ends adds nothing after its end");
    cli_check(s_mixer.voices == 1u, "a sound that ends gives back its voice");
    static AudioMixer s_sided;
    EMBED_CALL(audio.mixer_begun, AudioCfg, .mixer = &s_sided, .sounds = sounds, .sounds_count = 3u);
    (void)EMBED_CALL(audio.played, AudioCfg, .mixer = &s_sided, .sound = 2u, .gain = AUDIO_GAIN_ONE,
                     .balance = AUDIO_GAIN_ONE);
    (void)EMBED_CALL(audio.played, AudioCfg, .mixer = &s_sided, .sound = 1u, .gain = AUDIO_GAIN_ONE,
                     .balance = -AUDIO_GAIN_ONE / 2);
    EMBED_CALL(audio.mixed, AudioCfg, .mixer = &s_sided, .out = s_out, .count = 5u);
    cli_check((s_out[0] == -1001) && (s_out[1] == 1000 - 501) && (s_out[8] == -1001) && (s_out[9] == -501),
              "a balance takes its share from the gain of the other channel");
    unsigned int taken = 0u;
    while (EMBED_CALL(audio.played, AudioCfg, .mixer = &s_mixer, .sound = 0u, .gain = AUDIO_GAIN_ONE) == AUDIO_READ)
    {
        taken += 1u;
    }
    cli_check((taken + 1u >= AUDIO_ORDERS) && (taken <= AUDIO_ORDERS), "a full ring refuses an order");
    EMBED_CALL(audio.mixed, AudioCfg, .mixer = &s_mixer, .out = s_out, .count = 1u);
    cli_check((s_mixer.voices == AUDIO_VOICES) &&
                  (EMBED_CALL(audio.played, AudioCfg, .mixer = &s_mixer, .sound = 2u, .gain = 0) == AUDIO_READ),
              "the mix takes the orders, at most AUDIO_VOICES voices play, and the ring has room again");
    EMBED_CALL(audio.mixed, AudioCfg, .mixer = &s_mixer, .out = s_out, .count = 1u);
    unsigned int fresh = 0u;
    for (unsigned int voice = 0u; voice < s_mixer.voices; voice += 1u)
    {
        fresh += (s_mixer.voice_sound[voice] == 2u) ? 1u : 0u;
    }
    cli_check(fresh == 1u, "where all voices play, an order takes a voice");
}

// 1 where each of the `count` samples at `samples` is `sample`
static int samples_are(const embed_i16 *samples, unsigned int count, embed_i16 sample)
{
    int same = 1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        same = same && (samples[at] == sample);
    }
    return same;
}

// The states of a mixer over one sound of 8 frames, two frames at a time. The muted state passes over two frames, and
// the paused state passes over none and leaves its order in the ring
static void states_checked(void)
{
    static embed_i16 s_sound[16];
    static embed_i16 s_out[4];
    static AudioMixer s_mixer;
    sound_filled(s_sound, 8u, 1000);
    const AudioSound sounds[1] = {{s_sound, 8u}};
    EMBED_CALL(audio.mixer_begun, AudioCfg, .mixer = &s_mixer, .sounds = sounds, .sounds_count = 1u);
    (void)EMBED_CALL(audio.played, AudioCfg, .mixer = &s_mixer, .sound = 0u, .gain = AUDIO_GAIN_ONE);
    EMBED_CALL(audio.mixed, AudioCfg, .mixer = &s_mixer, .out = s_out, .count = 2u);
    cli_check(samples_are(s_out, 4u, 1000) && (s_mixer.voice_at[0] == 2u), "a mixer begins with its sound on");
    EMBED_CALL(audio.loudness, AudioCfg, .mixer = &s_mixer, .gain = AUDIO_GAIN_ONE / 4);
    EMBED_CALL(audio.mixed, AudioCfg, .mixer = &s_mixer, .out = s_out, .count = 0u);
    EMBED_CALL(audio.stated, AudioCfg, .mixer = &s_mixer, .state = AUDIO_MUTED);
    EMBED_CALL(audio.mixed, AudioCfg, .mixer = &s_mixer, .out = s_out, .count = 2u);
    cli_check(samples_are(s_out, 4u, 0) && (s_mixer.voice_at[0] == 4u),
              "a muted mixer gives silence, and its voice goes on");
    EMBED_CALL(audio.stated, AudioCfg, .mixer = &s_mixer, .state = AUDIO_PAUSED);
    (void)EMBED_CALL(audio.played, AudioCfg, .mixer = &s_mixer, .sound = 0u, .gain = AUDIO_GAIN_ONE);
    sound_filled(s_out, 2u, 77);
    EMBED_CALL(audio.mixed, AudioCfg, .mixer = &s_mixer, .out = s_out, .count = 2u);
    cli_check(samples_are(s_out, 4u, 0) && (s_mixer.voice_at[0] == 4u) && (s_mixer.voices == 1u),
              "a paused mixer gives silence, its voice stays, and its order waits");
    EMBED_CALL(audio.stated, AudioCfg, .mixer = &s_mixer, .state = AUDIO_SOUNDING);
    EMBED_CALL(audio.mixed, AudioCfg, .mixer = &s_mixer, .out = s_out, .count = 2u);
    cli_check(samples_are(s_out, 4u, 500) && (s_mixer.voice_at[0] == 6u) && (s_mixer.voices == 2u),
              "after the pause the voice goes on, the order starts its own, and both have the gain of all voices");
}

// the next number of a generator of the same numbers on each run
static unsigned int mix_next(unsigned int *seed)
{
    *seed = (*seed * 1103515245u) + 12345u;
    return *seed >> 8u;
}

static void lanes_checked(void)
{
    static embed_i16 s_frames[MIX_TEST_SOUNDS][MIX_TEST_FRAMES * AUDIO_CHANNELS];
    static embed_i16 s_lanes[AUDIO_BLOCK * 3u * AUDIO_CHANNELS];
    static embed_i16 s_scalar[AUDIO_BLOCK * 3u * AUDIO_CHANNELS];
    static AudioMixer s_one;
    static AudioMixer s_other;
    unsigned int seed = 7u;
    AudioSound sounds[MIX_TEST_SOUNDS];
    for (unsigned int sound = 0u; sound < MIX_TEST_SOUNDS; sound += 1u)
    {
        for (unsigned int at = 0u; at < MIX_TEST_FRAMES * AUDIO_CHANNELS; at += 1u)
        {
            // the low 16 bits of the number are a sample with a sign
            s_frames[sound][at] = (embed_i16)(mix_next(&seed) & 0xffffu);
        }
        sounds[sound] = (AudioSound){s_frames[sound], 1000u + (sound * 997u)};
    }
    EMBED_CALL(audio.mixer_begun, AudioCfg, .mixer = &s_one, .sounds = sounds, .sounds_count = MIX_TEST_SOUNDS);
    EMBED_CALL(audio.mixer_begun, AudioCfg, .mixer = &s_other, .sounds = sounds, .sounds_count = MIX_TEST_SOUNDS);
    int same = 1;
    unsigned int frames = 0u;
    for (unsigned int call = 0u; call < 300u; call += 1u)
    {
        const unsigned int orders = mix_next(&seed) % 3u;
        for (unsigned int order = 0u; order < orders; order += 1u)
        {
            const unsigned int sound = mix_next(&seed) % MIX_TEST_SOUNDS;
            // a gain up to AUDIO_GAIN_ONE fits 32 bits with a sign
            const embed_i32 gain = (embed_i32)(mix_next(&seed) % ((unsigned int)AUDIO_GAIN_ONE + 1u));
            // the balance goes to both sides of 0
            const embed_i32 balance =
                (embed_i32)(mix_next(&seed) % ((2u * (unsigned int)AUDIO_GAIN_ONE) + 1u)) - AUDIO_GAIN_ONE;
            (void)EMBED_CALL(audio.played, AudioCfg, .mixer = &s_one, .sound = sound, .gain = gain, .balance = balance);
            (void)EMBED_CALL(audio.played, AudioCfg, .mixer = &s_other, .sound = sound, .gain = gain,
                             .balance = balance);
        }
        const unsigned int count = 1u + (mix_next(&seed) % (AUDIO_BLOCK * 3u));
        EMBED_CALL(audio.mixed, AudioCfg, .mixer = &s_one, .out = s_lanes, .count = count);
        EMBED_CALL(audio.mixed_scalar, AudioCfg, .mixer = &s_other, .out = s_scalar, .count = count);
        same = same && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_lanes, .other = s_scalar,
                                   .bytes = count * AUDIO_CHANNELS * EMBED_SIZEOF(embed_i16)) == 0);
        frames += count;
    }
    cli_check(same && (frames > AUDIO_BLOCK) && (s_one.voices == s_other.voices),
              "the lanes give the same bits as the scalar form over many orders and counts");
}

// The device of the system opened on a mixer that plays a sound of silence. Where the output of the system plays, the
// thread gives it frames. The close stops the thread, and the count of frames given stops with it. A system with no
// output gives no frames, and the open and the close still end
static void device_checked(void)
{
    static embed_i16 s_quiet[DEVICE_TEST_FRAMES * AUDIO_CHANNELS];
    static AudioMixer s_mixer;
    static AudioDevice s_device;
    const AudioSound sounds[1] = {{s_quiet, DEVICE_TEST_FRAMES}};
    EMBED_CALL(audio.mixer_begun, AudioCfg, .mixer = &s_mixer, .sounds = sounds, .sounds_count = 1u);
    const unsigned int opened = EMBED_CALL(audio_device.opened, AudioDeviceCfg, .device = &s_device, .mixer = &s_mixer);
    cli_check(((opened == AUDIO_READ) && (s_device.open == 1u)) ||
                  ((opened == AUDIO_NO_DEVICE) && (s_device.open == 0u)),
              "an open starts the thread of the device, or says that the system gives no device");
    (void)EMBED_CALL(audio.played, AudioCfg, .mixer = &s_mixer, .sound = 0u, .gain = AUDIO_GAIN_ONE);
    unsigned int waited = 0u;
    while ((waited < DEVICE_TEST_WAIT_MS) && (EMBED_ATOMIC_LOAD(&s_device.given) < DEVICE_TEST_GIVEN))
    {
        platform_paused(10u);
        waited += 10u;
    }
    const int playing = EMBED_ATOMIC_LOAD(&s_device.playing) != 0u;
    cli_check(!playing || (EMBED_ATOMIC_LOAD(&s_device.given) >= DEVICE_TEST_GIVEN),
              "an output that plays takes the frames of the mixer");
    EMBED_CALL(audio_device.closed, AudioDeviceCfg, .device = &s_device);
    const unsigned int given = EMBED_ATOMIC_LOAD(&s_device.given);
    platform_paused(50u);
    cli_check((s_device.open == 0u) && (EMBED_ATOMIC_LOAD(&s_device.given) == given) &&
                  (EMBED_ATOMIC_LOAD(&s_device.playing) == 0u),
              "the close stops the thread, and no frame goes to the output after it");
    EMBED_CALL(audio_device.closed, AudioDeviceCfg, .device = &s_device);
    cli_check(s_device.open == 0u, "a close of a device that is not open changes nothing");
    static AudioOutput s_outputs[AUDIO_OUTPUTS];
    const unsigned int count = EMBED_CALL(audio_device.listed, AudioDeviceCfg, .outputs_out = s_outputs);
    int whole = count <= AUDIO_OUTPUTS;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        whole = whole && (s_outputs[at].id[0] != '\0') && (s_outputs[at].name[0] != '\0');
    }
    cli_check(whole, "each output of the list has an id and a name");
    // a system that plays by default plays by the id of an output too, and by an id that no output has
    const char *const ids[2] = {s_outputs[0].id, "no output"};
    int plays = 1;
    for (unsigned int each = 0u; playing && (each < 2u); each += 1u)
    {
        (void)EMBED_CALL(audio_device.opened, AudioDeviceCfg, .device = &s_device, .mixer = &s_mixer, .id = ids[each]);
        for (waited = 0u; (waited < DEVICE_TEST_WAIT_MS) && (EMBED_ATOMIC_LOAD(&s_device.playing) == 0u); waited += 10u)
        {
            platform_paused(10u);
        }
        plays = plays && (EMBED_ATOMIC_LOAD(&s_device.playing) != 0u);
        EMBED_CALL(audio_device.closed, AudioDeviceCfg, .device = &s_device);
    }
    cli_check(plays, "an open by an id plays on that output, and on the default one for an id that is gone");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    waves_checked();
    mixes_checked();
    states_checked();
    lanes_checked();
    device_checked();
    return cli_on_check();
}
