// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// audio_wave.c: the read of a WAV file, and of the samples that a decoder gives (audio.h). A WAV file is a chunk of
// RIFF of the form WAVE. Its chunks follow, each an id of 4 bytes and a count of 4 bytes, then its bytes and a pad byte
// where the count is odd. The walk jumps from chunk to chunk. The chunk `fmt ` gives the format, and the chunk `data`
// gives the frames. The walk passes over each other chunk.
//
// A frame of 8 bits holds samples without a sign, from 0 to 255 with the middle at 128. A frame of 16 bits holds
// samples with a sign, low byte first. Each frame of the sound is a step between two frames of the file, in 16.16
#include "audio.h"
#include "memoria_operor/memoria_operor.h"

// The bytes of the head of RIFF, of the head of a chunk, and of the least chunk `fmt `. The format of PCM, and the
// format that takes its kind from its sub-format, with the place of the sub-format in its chunk
#define WAVE_HEAD 12u
#define WAVE_CHUNK 8u
#define WAVE_FORMAT_BYTES 16u
#define WAVE_PCM 1u
#define WAVE_EXTENSIBLE 0xfffeu
#define WAVE_SUB_FORMAT 24u

// the least and the most frames of each second that a WAV file can have
#define WAVE_RATE_LEAST 8000u
#define WAVE_RATE_MOST 192000u

// A WAV file as its chunks give it: its format, its channels, its frames of each second, its bits of each sample. Then
// the bytes of each frame, the place of its frames in the text, their bytes, and the count of its frames. Last, 1 where
// the walk found the chunk `fmt ` whole, and 1 where it found the chunk `data`
typedef struct
{
    unsigned int format;
    unsigned int channels;
    unsigned int rate;
    unsigned int bits;
    unsigned int align;
    unsigned int data;
    unsigned int data_bytes;
    unsigned int frames;
    int formatted;
    int found;
} AudioWave;

// the number of 16 bits, low byte first, at `at`
static unsigned int wave_u16(const unsigned char *at)
{
    return (unsigned int)at[0] | ((unsigned int)at[1] << 8u);
}

// the number of 32 bits, low byte first, at `at`
static unsigned int wave_u32(const unsigned char *at)
{
    return wave_u16(at) | (wave_u16(at + 2) << 16u);
}

// whether the 4 bytes at `at` are the id `id`
static int wave_is(const unsigned char *at, const char *id)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = at, .other = id, .bytes = 4u) == 0;
}

// The format of the chunk `fmt ` whose `bytes` bytes are at `body`, into `wave`. A format whose kind comes from its
// sub-format takes the kind of the first 2 bytes of the sub-format
static void wave_format_read(AudioWave *wave, const unsigned char *body, unsigned int bytes)
{
    wave->formatted = bytes >= WAVE_FORMAT_BYTES;
    if (!wave->formatted)
    {
        return;
    }
    wave->format = wave_u16(body);
    wave->channels = wave_u16(body + 2);
    wave->rate = wave_u32(body + 4);
    wave->align = wave_u16(body + 12);
    wave->bits = wave_u16(body + 14);
    if ((wave->format == WAVE_EXTENSIBLE) && (bytes >= WAVE_SUB_FORMAT + 2u))
    {
        wave->format = wave_u16(body + WAVE_SUB_FORMAT);
    }
}

// The WAV file of the `length` bytes at `text` walked into `wave`. The answer is AUDIO_READ, or AUDIO_FORMAT where the
// read does not take its format. It is AUDIO_NOT_WAVE where the text is not RIFF of the form WAVE with both chunks
static unsigned int wave_walked(const unsigned char *text, unsigned int length, AudioWave *wave)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = wave, .val = 0, .bytes = EMBED_SIZEOF(*wave));
    if ((length < WAVE_HEAD) || !wave_is(text, "RIFF") || !wave_is(text + 8, "WAVE"))
    {
        return AUDIO_NOT_WAVE;
    }
    unsigned long long at = WAVE_HEAD;
    int inside = 1;
    // each pass jumps over one whole chunk, and that jump is the step of the walk itself
    while (inside && ((at + WAVE_CHUNK) <= length))
    {
        const unsigned char *const head = text + at;
        const unsigned long long bytes = wave_u32(head + 4);
        const unsigned long long body = at + WAVE_CHUNK;
        inside = (body + bytes) <= length;
        if (inside && wave_is(head, "fmt "))
        {
            // the chunk lies inside the text, whose length is an unsigned int
            wave_format_read(wave, text + body, (unsigned int)bytes);
        }
        if (inside && wave_is(head, "data"))
        {
            // the chunk lies inside the text, whose length is an unsigned int
            wave->data = (unsigned int)body;
            wave->data_bytes = (unsigned int)bytes;
            wave->found = 1;
        }
        at = body + bytes + (bytes & 1ULL);
    }
    if (!inside || !wave->formatted || !wave->found)
    {
        return AUDIO_NOT_WAVE;
    }
    const int taken = (wave->format == WAVE_PCM) && (wave->channels >= 1u) && (wave->channels <= AUDIO_CHANNELS) &&
                      ((wave->bits == 8u) || (wave->bits == 16u)) && (wave->rate >= WAVE_RATE_LEAST) &&
                      (wave->rate <= WAVE_RATE_MOST) && (wave->align == (wave->channels * wave->bits) / 8u);
    if (!taken)
    {
        return AUDIO_FORMAT;
    }
    wave->frames = wave->data_bytes / wave->align;
    return AUDIO_READ;
}

// the rate of the call, AUDIO_RATE where it gives none
static unsigned int wave_rate(const AudioCfg *args)
{
    return (args->rate != 0u) ? args->rate : AUDIO_RATE;
}

// The frames of the sound of `wave` at the rate `rate`: the last frame of the sound falls on the last frame of the
// file. The answer is the count, or AUDIO_FRAMES_MOST + 1 where it is past the most
static unsigned long long wave_frames_made(const AudioWave *wave, unsigned int rate)
{
    if (wave->frames == 0u)
    {
        return 0ULL;
    }
    const unsigned long long made = (((unsigned long long)(wave->frames - 1u) * rate) / wave->rate) + 1ULL;
    return (made > AUDIO_FRAMES_MOST) ? (unsigned long long)AUDIO_FRAMES_MOST + 1ULL : made;
}

unsigned int audio_wave_counted(const AudioCfg *args)
{
    AudioWave wave;
    const unsigned int answer = wave_walked(args->text, args->length, &wave);
    if (answer != AUDIO_READ)
    {
        return answer;
    }
    const unsigned long long frames = wave_frames_made(&wave, wave_rate(args));
    if (frames > AUDIO_FRAMES_MOST)
    {
        return AUDIO_TOO_LARGE;
    }
    // the count is AUDIO_FRAMES_MOST at most, which an unsigned int holds
    *args->frames_out = (unsigned int)frames;
    return AUDIO_READ;
}

// The sample of the channel `channel` of the frame `frame` of `wave` in the text `text`, in 16 bits with a sign. A
// file of one channel gives its one sample to each channel
static embed_i32 wave_sample(const unsigned char *text, const AudioWave *wave, unsigned int frame, unsigned int channel)
{
    const unsigned int taken = (channel < wave->channels) ? channel : wave->channels - 1u;
    const unsigned char *const at = text + wave->data + (frame * wave->align) + ((taken * wave->bits) / 8u);
    // a sample of 16 bits with a sign is low byte first, and its top bit is its sign
    const embed_i32 wide = (embed_i32)(embed_i16)wave_u16(at);
    return (wave->bits == 16u) ? wide : ((embed_i32)at[0] - 128) * 256;
}

// The samples of `wave` in the text `text` into the frames of the call, whose count is that of wave_frames_made
static void wave_resampled(const AudioCfg *args, const unsigned char *text, const AudioWave *wave)
{
    const unsigned int last = (wave->frames != 0u) ? wave->frames - 1u : 0u;
    const unsigned int rate = wave_rate(args);
    // each frame of the sound is one step of the resample, and that step is the work of the read
    for (unsigned int frame = 0u; frame < args->frames_count; frame += 1u)
    {
        const unsigned long long place = ((unsigned long long)frame * wave->rate * 65536ULL) / rate;
        // the place falls on a frame of the file, whose count is an unsigned int
        const unsigned int before = (unsigned int)(place >> 16u);
        const unsigned int after = (before < last) ? before + 1u : last;
        const embed_i64 share = (embed_i64)(place & 0xffffULL);
        for (unsigned int channel = 0u; channel < AUDIO_CHANNELS; channel += 1u)
        {
            const embed_i64 from = wave_sample(text, wave, before, channel);
            const embed_i64 to = wave_sample(text, wave, after, channel);
            // a point between two samples of 16 bits lies between them, inside 16 bits
            args->frames[(frame * AUDIO_CHANNELS) + channel] = (embed_i16)(from + (((to - from) * share) >> 16));
        }
    }
}

unsigned int audio_wave_read(const AudioCfg *args)
{
    AudioWave wave;
    unsigned int answer = wave_walked(args->text, args->length, &wave);
    const unsigned long long frames = (answer == AUDIO_READ) ? wave_frames_made(&wave, wave_rate(args)) : 0ULL;
    answer = ((answer == AUDIO_READ) && (frames != args->frames_count)) ? AUDIO_TOO_LARGE : answer;
    if (answer == AUDIO_READ)
    {
        wave_resampled(args, args->text, &wave);
    }
    return answer;
}

// The samples of `pcm` as a WAV file of 16 bits has them, into `wave`. The answer is 1, or 0 for a rate or a count of
// channels that the read of a WAV file does not take
static int wave_of_pcm(const AudioPcm *pcm, AudioWave *wave)
{
    *wave = (AudioWave){.format = WAVE_PCM,
                        .channels = pcm->channels,
                        .rate = pcm->rate,
                        .bits = 16u,
                        .align = pcm->channels * 2u,
                        .frames = pcm->count};
    return (pcm->channels >= 1u) && (pcm->channels <= AUDIO_CHANNELS) && (pcm->rate >= WAVE_RATE_LEAST) &&
           (pcm->rate <= WAVE_RATE_MOST);
}

unsigned int audio_pcm_counted(const AudioCfg *args)
{
    AudioWave wave;
    if (!wave_of_pcm(args->pcm, &wave))
    {
        return AUDIO_FORMAT;
    }
    const unsigned long long frames = wave_frames_made(&wave, wave_rate(args));
    if (frames > AUDIO_FRAMES_MOST)
    {
        return AUDIO_TOO_LARGE;
    }
    // the count is AUDIO_FRAMES_MOST at most, which an unsigned int holds
    *args->frames_out = (unsigned int)frames;
    return AUDIO_READ;
}

unsigned int audio_pcm_read(const AudioCfg *args)
{
    AudioWave wave;
    if (!wave_of_pcm(args->pcm, &wave))
    {
        return AUDIO_FORMAT;
    }
    if (wave_frames_made(&wave, wave_rate(args)) != args->frames_count)
    {
        return AUDIO_TOO_LARGE;
    }
    // each machine of the tree keeps a number of 16 bits low byte first, as a WAV file does
    wave_resampled(args, (const unsigned char *)args->pcm->samples, &wave);
    return AUDIO_READ;
}
