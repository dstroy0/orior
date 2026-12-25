// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sound_file.h: a sound file of the disk read into a sound of the mixer (audio.h). A game and the events of a skeleton
// read their sounds through it. The file reads once into a cell of the temporary tier. Its samples take one cell of the
// persistent tier, as the device plays them long after the call returns (sound_file.c)
#ifndef REDDO2D_SOUND_FILE_H
#define REDDO2D_SOUND_FILE_H
#include "../../platform/platform_pool.h"
#include "../audio/audio.h"
#include "embed_dispatch_layout.h"
#include "reddo2d.h"

typedef struct Reddo2dSoundFileCfg Reddo2dSoundFileCfg;

// the bytes of a sound file at most
#define REDDO2D_SOUND_FILE_BYTES (64ULL << 20u)

// The file at `path` read as a sound of `rate` samples a second, AUDIO_RATE for 0. The sound goes into `sound_out` and
// its cell into `cell_out`, which the caller gives back to `owner`. A refusal gives no cell. The answer is
// REDDO2D_READ, or one of these refusals:
// - REDDO2D_UNREAD for a file that is not there or does not read.
// - REDDO2D_TOO_LARGE for a file past its bound, or a sound past AUDIO_FRAMES_MOST.
// - REDDO2D_SOUND_FORMAT for a file that is not a WAV file of audio.h, an MP3 file of mp3.h or an OGG file of ogg.h. A
// sound of more than two channels has this answer too.
// - REDDO2D_NO_CELL where the pool has no cell.
unsigned int reddo2d_sound_file_read(const Reddo2dSoundFileCfg *args);

struct Reddo2dSoundFileCfg
{
    const char *path;
    unsigned int rate;
    AudioSound *sound_out;
    void **cell_out;
    const CellOwner *owner;
};

typedef struct
{
    unsigned int (*read)(const Reddo2dSoundFileCfg *args);
} Reddo2dSoundFileNs;
EMBED_TABLE_LAYOUT(Reddo2dSoundFileNs, read);
EMBED_TABLE_STORAGE Reddo2dSoundFileNs reddo2d_sound_file EMBED_UNUSED = {
    .read = reddo2d_sound_file_read,
};

#endif
