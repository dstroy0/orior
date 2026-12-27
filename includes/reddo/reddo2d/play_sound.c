// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// play_sound.c: the sounds of a play. Each file of a `sound` reads once into a cell of its own (sound_file.h)
#include "play_internal.h"
#include "sound_file.h"

// The sound `file` of the game read from its file into the sounds of `play`. The answer is REDDO2D_READ, or a
// refusal put into the play
static unsigned int sound_read(Reddo2dPlay *play, unsigned int file, const CellOwner *owner)
{
    char path[REDDO2D_MAP_PATH_BYTES];
    const Reddo2dGameFile *const named = &play->game.sounds[file];
    if (play_beside(path, play->game_path, named->path) != REDDO2D_READ)
    {
        return play_refused(play, play->game_path, named->line, REDDO2D_TEXT_LONG);
    }
    const unsigned int answer =
        EMBED_CALL(reddo2d_sound_file.read, Reddo2dSoundFileCfg, .path = path, .sound_out = &play->sounds[file],
                   .cell_out = &play->sound_cells[file], .owner = owner);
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
        play->sound_cells[file] = EMBED_NULL;
        play->sounds[file] = (AudioSound){0};
    }
    play->sounds_read = 0u;
}
