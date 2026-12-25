// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mp3.h: an MP3 file read into samples of 16 bits, as ISO/IEC 11172-3 and 13818-3 give Layer III. The read takes the
// rates of MPEG 1, 2 and 2.5, one or two channels, and both forms of joint stereo. A tag before the first frame passes.
// Where the encoder says how many samples it added at the start and at the end, those do not come out (mp3.c)
#ifndef MP3_H
#define MP3_H
#include "embed_dispatch_layout.h"
#include "embed_types.h"

typedef struct Mp3Cfg Mp3Cfg;

// the bytes of the cell that a read works in, at the alignment of a double
#define MP3_CELL_BYTES 131072u

// The answers. The file reads, or it has no frame of Layer III. Last is a file past 2^32 samples of a channel
#define MP3_READ 0u
#define MP3_NOT 1u
#define MP3_LARGE 2u

// the samples of a file: their rate in a second, the channels, and the count of the samples of each channel
typedef struct
{
    unsigned int rate;
    unsigned int channels;
    unsigned int count;
} Mp3Sound;

// the rate, the channels and the count of the samples of the `length` bytes at `text`, into `sound_out`
unsigned int mp3_counted(const Mp3Cfg *args);
// The samples of the `length` bytes at `text` into `samples`, the channels of each sample side by side. It has room for
// `count` samples of each channel, the count that mp3_counted gives. `cell` has MP3_CELL_BYTES. A frame that does not
// read gives silence
unsigned int mp3_read(const Mp3Cfg *args);

struct Mp3Cfg
{
    const unsigned char *text;
    unsigned int length;
    Mp3Sound *sound_out;
    embed_i16 *samples;
    unsigned int count;
    void *cell;
};

typedef struct
{
    unsigned int (*counted)(const Mp3Cfg *args);
    unsigned int (*read)(const Mp3Cfg *args);
} Mp3Ns;
EMBED_TABLE_LAYOUT(Mp3Ns, counted, read);
EMBED_TABLE_STORAGE Mp3Ns mp3 EMBED_UNUSED = {
    .counted = mp3_counted,
    .read = mp3_read,
};

#endif
