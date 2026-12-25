// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sound_file.c: the read of audio.h counts the frames of the file first. Then one cell at that count takes them, and
// the cell of the file goes back
#include "sound_file.h"

// The read of audio.h gives AUDIO_TOO_LARGE for a sound past AUDIO_FRAMES_MOST. Each other refusal is a file that the
// read does not take
static unsigned int sound_answer(unsigned int answer)
{
    return (answer == AUDIO_READ)        ? REDDO2D_READ
           : (answer == AUDIO_TOO_LARGE) ? REDDO2D_TOO_LARGE
                                         : REDDO2D_SOUND_FORMAT;
}

// The `length` bytes at `text` read into the sound of the call, in a cell at the count of its frames
static unsigned int sound_text_read(const Reddo2dSoundFileCfg *args, const unsigned char *text, unsigned int length)
{
    unsigned int frames = 0u;
    AudioCfg read = {.text = text, .length = length, .rate = args->rate, .frames_out = &frames};
    unsigned int answer = sound_answer(audio.wave_counted(&read));
    // each frame holds AUDIO_CHANNELS samples of 16 bits, and a sound with no frame takes a cell of one
    const size_t bytes = ((size_t)frames + ((frames == 0u) ? 1u : 0u)) * AUDIO_CHANNELS * sizeof(embed_i16);
    void *const cell = (answer == REDDO2D_READ) ? g_platform_guard->persistent_buf_alloc(bytes, args->owner) : NULL;
    answer = ((answer == REDDO2D_READ) && (cell == NULL)) ? REDDO2D_NO_CELL : answer;
    if (answer == REDDO2D_READ)
    {
        read.frames = (embed_i16 *)cell;
        read.frames_count = frames;
        answer = sound_answer(audio.wave_read(&read));
        *args->sound_out = (AudioSound){.frames = read.frames, .count = frames};
        *args->cell_out = cell;
    }
    return answer;
}

unsigned int reddo2d_sound_file_read(const Reddo2dSoundFileCfg *args)
{
    *args->sound_out = (AudioSound){0};
    *args->cell_out = NULL;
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
    unsigned char *const text = (unsigned char *)g_platform_guard->temporary_buf_alloc((size_t)size + 1u, args->owner);
    if (text == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned long long got = 0ULL;
    // the bound of the size fits an unsigned int
    const unsigned int answer = (platform_file_read(args->path, text, size, &got) && (got == size))
                                    ? sound_text_read(args, text, (unsigned int)size)
                                    : REDDO2D_UNREAD;
    g_platform_guard->buf_release(text, args->owner);
    return answer;
}
