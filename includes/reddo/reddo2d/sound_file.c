// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sound_file.c: the first bytes of a file say its format. A WAV file goes to the read of audio.h. An MP3 file and an
// OGG file go through their decoder first, whose samples lie in a cell of the temporary tier. Each read counts the
// frames before one cell at that count takes them, and the cell of the file goes back
#include "sound_file.h"

#include "../../formats/mp3/mp3.h"
#include "../../formats/ogg/ogg.h"
#include "memoria_operor/memoria_operor.h"

// The read of audio.h gives AUDIO_TOO_LARGE for a sound past AUDIO_FRAMES_MOST. Each other refusal is a file that the
// read does not take
static unsigned int sound_answer(unsigned int answer)
{
    return (answer == AUDIO_READ)        ? REDDO2D_READ
           : (answer == AUDIO_TOO_LARGE) ? REDDO2D_TOO_LARGE
                                         : REDDO2D_SOUND_FORMAT;
}

// The samples of the `length` bytes at `text`, read into the sound of the call in a cell at the count of its frames.
// `pcm` has the samples of a decoder, or is EMBED_NULL for a WAV file
static unsigned int sound_text_read(const Reddo2dSoundFileCfg *args, const unsigned char *text, unsigned int length,
                                    const AudioPcm *pcm)
{
    unsigned int frames = 0u;
    AudioCfg read = {.text = text, .length = length, .pcm = pcm, .rate = args->rate, .frames_out = &frames};
    unsigned int answer = sound_answer((pcm != EMBED_NULL) ? audio.pcm_counted(&read) : audio.wave_counted(&read));
    // each frame holds AUDIO_CHANNELS samples of 16 bits, and a sound with no frame takes a cell of one
    const embed_word bytes =
        ((embed_word)frames + ((frames == 0u) ? 1u : 0u)) * AUDIO_CHANNELS * EMBED_SIZEOF(embed_i16);
    void *const cell =
        (answer == REDDO2D_READ) ? g_platform_guard->persistent_buf_alloc(bytes, args->owner) : EMBED_NULL;
    answer = ((answer == REDDO2D_READ) && (cell == EMBED_NULL)) ? REDDO2D_NO_CELL : answer;
    if (answer == REDDO2D_READ)
    {
        read.frames = (embed_i16 *)cell;
        read.frames_count = frames;
        answer = sound_answer((pcm != EMBED_NULL) ? audio.pcm_read(&read) : audio.wave_read(&read));
        *args->sound_out = (AudioSound){.frames = read.frames, .count = frames};
        *args->cell_out = cell;
    }
    return answer;
}

// The count, the rate and the channels of the samples of an MP3 file or an OGG file, into `pcm`. The bytes of the cell
// that the decoder works in go into `cell`
static unsigned int sound_coded_counted(const Reddo2dSoundFileCfg *args, const unsigned char *text, unsigned int length,
                                        int is_ogg, AudioPcm *pcm, unsigned int *cell)
{
    if (!is_ogg)
    {
        Mp3Sound sound = {0};
        const unsigned int answer =
            EMBED_CALL(mp3.counted, Mp3Cfg, .text = text, .length = length, .sound_out = &sound);
        *pcm = (AudioPcm){.count = sound.count, .rate = sound.rate, .channels = sound.channels};
        *cell = MP3_CELL_BYTES;
        return (answer == MP3_READ) ? REDDO2D_READ : (answer == MP3_LARGE) ? REDDO2D_TOO_LARGE : REDDO2D_SOUND_FORMAT;
    }
    void *const work = g_platform_guard->temporary_buf_alloc(OGG_COUNT_BYTES, args->owner);
    if (work == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    OggSound sound = {0};
    const unsigned int answer =
        EMBED_CALL(ogg.counted, OggCfg, .text = text, .length = length, .sound_out = &sound, .cell = work);
    g_platform_guard->buf_release(work, args->owner);
    *pcm = (AudioPcm){.count = sound.count, .rate = sound.rate, .channels = sound.channels};
    *cell = sound.cell;
    return (answer == OGG_READ) ? REDDO2D_READ : ((answer == OGG_LARGE) ? REDDO2D_TOO_LARGE : REDDO2D_SOUND_FORMAT);
}

// The `length` bytes at `text` of an MP3 file or an OGG file decoded, and read into the sound of the call. The bound
// of a sound stands before a cell for its samples
static unsigned int sound_coded_read(const Reddo2dSoundFileCfg *args, const unsigned char *text, unsigned int length,
                                     int is_ogg)
{
    AudioPcm pcm = {0};
    unsigned int cell = 0u;
    unsigned int answer = sound_coded_counted(args, text, length, is_ogg, &pcm, &cell);
    unsigned int frames = 0u;
    answer = (answer == REDDO2D_READ) ? sound_answer(EMBED_CALL(audio.pcm_counted, AudioCfg, .pcm = &pcm,
                                                                .rate = args->rate, .frames_out = &frames))
                                      : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    // a sound with no frame takes a cell of one
    const embed_word bytes =
        ((embed_word)pcm.count + ((pcm.count == 0u) ? 1u : 0u)) * pcm.channels * EMBED_SIZEOF(embed_i16);
    embed_i16 *const samples = (embed_i16 *)g_platform_guard->temporary_buf_alloc(bytes, args->owner);
    void *const work = (samples != EMBED_NULL) ? g_platform_guard->temporary_buf_alloc(cell, args->owner) : EMBED_NULL;
    answer = (work == EMBED_NULL) ? REDDO2D_NO_CELL : answer;
    if (work != EMBED_NULL)
    {
        const int whole = is_ogg ? (EMBED_CALL(ogg.read, OggCfg, .text = text, .length = length, .samples = samples,
                                               .count = pcm.count, .cell = work, .cell_bytes = cell) == OGG_READ)
                                 : (EMBED_CALL(mp3.read, Mp3Cfg, .text = text, .length = length, .samples = samples,
                                               .count = pcm.count, .cell = work) == MP3_READ);
        g_platform_guard->buf_release(work, args->owner);
        pcm.samples = samples;
        answer = whole ? sound_text_read(args, text, length, &pcm) : REDDO2D_SOUND_FORMAT;
    }
    if (samples != EMBED_NULL)
    {
        g_platform_guard->buf_release(samples, args->owner);
    }
    return answer;
}

// The `length` bytes at `text` read into the sound of the call, by the format that the first 4 bytes say. An MP3 file
// has no word of its own at its start, and its read looks for a frame
static unsigned int sound_read(const Reddo2dSoundFileCfg *args, const unsigned char *text, unsigned int length)
{
    const int named = length >= 4u;
    if (named && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text, .other = "RIFF", .bytes = 4u) == 0))
    {
        return sound_text_read(args, text, length, EMBED_NULL);
    }
    const int is_ogg = named && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text, .other = "OggS", .bytes = 4u) == 0);
    return sound_coded_read(args, text, length, is_ogg);
}

unsigned int reddo2d_sound_file_read(const Reddo2dSoundFileCfg *args)
{
    *args->sound_out = (AudioSound){0};
    *args->cell_out = EMBED_NULL;
    unsigned long long size = 0ULL;
    if (!platform_file_size(args->path, &size))
    {
        return REDDO2D_UNREAD;
    }
    if (size > REDDO2D_SOUND_FILE_BYTES)
    {
        return REDDO2D_TOO_LARGE;
    }
    // the bytes are at most the bound above, which a size holds. The byte past them keeps an empty file from no cell
    unsigned char *const text =
        (unsigned char *)g_platform_guard->temporary_buf_alloc((embed_word)size + 1u, args->owner);
    if (text == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned long long got = 0ULL;
    // the bound of the size fits an unsigned int
    const unsigned int answer = (platform_file_read(args->path, text, size, &got) && (got == size))
                                    ? sound_read(args, text, (unsigned int)size)
                                    : REDDO2D_UNREAD;
    g_platform_guard->buf_release(text, args->owner);
    return answer;
}
