// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ogg.h: an Ogg file with Vorbis sound read into samples of 16 bits, as RFC 3533 and the Vorbis I specification give
// them. The read takes the first Vorbis stream of the file, with 1 to 8 channels and the floor of type 1. Each encoder
// since the first release of Vorbis writes that floor (ogg.c)
#ifndef OGG_H
#define OGG_H
#include "embed_dispatch_layout.h"
#include "embed_types.h"

typedef struct OggCfg OggCfg;

// the bytes of the cell that ogg_counted works in, at the alignment of a double
#define OGG_COUNT_BYTES 1048576u
// the most bytes of the cell that a read works in
#define OGG_READ_BYTES 33554432u
#define OGG_CHANNELS 8u

// The answers. The file reads, or it has no Vorbis stream that the read takes. Last is a stream whose tables pass
// OGG_READ_BYTES, or that passes 2^32 samples of a channel
#define OGG_READ 0u
#define OGG_NOT 1u
#define OGG_LARGE 2u

// The samples of a file: their rate in a second, the channels, and the count of the samples of each channel. `cell` is
// the bytes of the cell that ogg_read works in
typedef struct
{
    unsigned int rate;
    unsigned int channels;
    unsigned int count;
    unsigned int cell;
} OggSound;

// The rate, the channels and the count of the samples of the `length` bytes at `text`, into `sound_out`. `cell` has
// OGG_COUNT_BYTES
unsigned int ogg_counted(const OggCfg *args);
// The samples of the `length` bytes at `text` into `samples`, the channels of each sample side by side. It has room for
// `count` samples of each channel, the count that ogg_counted gives. `cell` has the `cell_bytes` that ogg_counted
// gives. A sample that the file does not give is silence
unsigned int ogg_read(const OggCfg *args);

struct OggCfg
{
    const unsigned char *text;
    unsigned int length;
    OggSound *sound_out;
    embed_i16 *samples;
    unsigned int count;
    void *cell;
    unsigned int cell_bytes;
};

typedef struct
{
    unsigned int (*counted)(const OggCfg *args);
    unsigned int (*read)(const OggCfg *args);
} OggNs;
EMBED_TABLE_LAYOUT(OggNs, counted, read);
EMBED_TABLE_STORAGE OggNs ogg EMBED_UNUSED = {
    .counted = ogg_counted,
    .read = ogg_read,
};

#endif
