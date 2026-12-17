// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// play_sound.c: the sounds of a play. Each WAV file of a `sound` reads once into a cell of the temporary tier. The read
// of audio.h counts its frames at AUDIO_RATE. Then one cell on the persistent tier takes them, and the file goes back
#include "play_internal.h"

// The read of audio.h gives AUDIO_TOO_LARGE for a sound past AUDIO_FRAMES_MOST. Each other refusal is a WAV file that
// the read does not take
static unsigned int sound_answer(unsigned int answer)
{
    return (answer == AUDIO_READ)        ? REDDO2D_READ
           : (answer == AUDIO_TOO_LARGE) ? REDDO2D_TOO_LARGE
                                         : REDDO2D_SOUND_FORMAT;
}

// The sound `file` of the game read from its WAV file into the sounds of `play`. The answer is REDDO2D_READ, or a
// refusal put into the play
static unsigned int sound_read(Reddo2dPlay *play, unsigned int file, const CellOwner *owner)
{
    char path[REDDO2D_MAP_PATH_BYTES];
    const Reddo2dGameFile *const named = &play->game.sounds[file];
    if (play_beside(path, play->game_path, named->path) != REDDO2D_READ)
    {
        return play_refused(play, play->game_path, named->line, REDDO2D_TEXT_LONG);
    }
    char *text = NULL;
    unsigned int length = 0u;
    unsigned int answer = play_file_read(path, owner, &text, &length);
    if (answer != REDDO2D_READ)
    {
        return play_refused(play, path, 0u, answer);
    }
    // the text holds the bytes of the file, which the read of audio.h takes without a sign
    const unsigned char *const bytes = (const unsigned char *)text;
    unsigned int frames = 0u;
    answer =
        sound_answer(EMBED_CALL(audio.wave_counted, AudioCfg, .text = bytes, .length = length, .frames_out = &frames));
    // each frame holds AUDIO_CHANNELS samples of 16 bits
    const size_t cell_bytes = (size_t)frames * AUDIO_CHANNELS * sizeof(embed_i16);
    play->sound_cells[file] =
        (answer == REDDO2D_READ) ? g_platform_guard->persistent_buf_alloc(cell_bytes, owner) : NULL;
    answer = ((answer == REDDO2D_READ) && (play->sound_cells[file] == NULL)) ? REDDO2D_NO_CELL : answer;
    if (answer == REDDO2D_READ)
    {
        embed_i16 *const samples = (embed_i16 *)play->sound_cells[file];
        answer = sound_answer(EMBED_CALL(audio.wave_read, AudioCfg, .text = bytes, .length = length, .frames = samples,
                                         .frames_count = frames));
        play->sounds[file] = (AudioSound){.frames = samples, .count = frames};
    }
    g_platform_guard->buf_release(text, owner);
    return (answer == REDDO2D_READ) ? answer : play_refused(play, path, 0u, answer);
}

unsigned int play_sounds_read(Reddo2dPlay *play, const CellOwner *owner)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int file = 0u; (answer == REDDO2D_READ) && (file < play->game.count.sounds); file += 1u)
    {
        answer = sound_read(play, file, owner);
        play->sounds_read += 1u;
    }
    return answer;
}

void play_sounds_ended(Reddo2dPlay *play, const CellOwner *owner)
{
    for (unsigned int file = 0u; file < play->sounds_read; file += 1u)
    {
        g_platform_guard->buf_release(play->sound_cells[file], owner);
        play->sound_cells[file] = NULL;
        play->sounds[file] = (AudioSound){0};
    }
    play->sounds_read = 0u;
}
