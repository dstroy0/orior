// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// sound_file.h: a recording as one line of samples from -1 to 1, out of a WAV, an MP3 or an Ogg Vorbis file. The sample
// is the mean of its channels.
//
// A WAV has whole numbers of 8, 16, 24 or 32 bits, or floats of 32 or 64. An MP3 and an Ogg give 16 bits
#ifndef SOUND_FILE_H
#define SOUND_FILE_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

typedef struct
{
    unsigned int rate;
    unsigned int channels;
    unsigned int count;
} SoundFile;

typedef enum
{
    SOUND_FILE_NO_ROOM = -1, // the pool cannot meet a cell
    SOUND_FILE_UNREAD = 0,   // no file, or a form that the call does not read
    SOUND_FILE_READ = 1
} SoundFileAnswer;

// the rate, the channels and the samples of each channel, with no cell of the pool
SoundFileAnswer sound_file_sized(const char *path, SoundFile *sound);

// The samples of a file into `samples`, which has room for the count that sound_file_sized gave. The cells of the call
// are of the owner at `place`
SoundFileAnswer sound_file_read(const char *path, unsigned int place, const SoundFile *sound, double *samples);

EMBED_END_DECLS
#endif
