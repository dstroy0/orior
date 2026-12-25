// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mov.h: the frames of an animation written as a QuickTime file of one video track, with a track of sound where it has
// one. A frame is a JPEG file, a PNG file,
// or the pixels of a raster with no code. The caller puts each frame, and holds one frame at a time.
//
// The order of a write:
// - The caller leaves MOV_HEAD_BYTES for the head.
// - It puts the data of each frame right after the data before it. With sound, the sound of the frame follows it.
// - The end puts the description of the track, with the size of each frame.
// - The head goes into its place last, as it holds the size of all the data (mov.c)
#ifndef MOV_H
#define MOV_H
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"

typedef struct MovCfg MovCfg;

// the most pixels of a side of a frame, and the most frames in a second
#define MOV_SIDE_MAX 16384u
#define MOV_RATE_MAX 1000u
// The bytes of the head, the bytes of the end at most, and its bytes for each frame beside them
#define MOV_HEAD_BYTES 36u
#define MOV_END_BYTES 612u
#define MOV_SIZE_BYTES 4u
// the same two for a file with sound, whose end has the place of each run of both tracks
#define MOV_SOUND_END_BYTES 1024u
#define MOV_SOUND_SIZE_BYTES 32u
// The sound is PCM of 16 bits in two channels with the low byte first. This is the count of the bytes of one of its
// samples in both. The most samples in a second follow
#define MOV_SOUND_STEP 4u
#define MOV_SOUND_RATE_MAX 65535u

// the encodings of a frame
#define MOV_RAW 0u
#define MOV_JPEG 1u
#define MOV_PNG 2u

// the answers of a write: its bytes are there, a value is outside its range, or the bytes do not fit the room
#define MOV_WRITTEN 0u
#define MOV_RANGE 1u
#define MOV_LARGE 2u

// The head of a file whose `frames` frames have the bytes at `sizes`, put into `out`. A file with sound has the bytes
// of the sound of each frame at `sounds`
unsigned int mov_head(const MovCfg *args);
// The data of a raw frame put into `out`: the rows of `raster` from the first one down. Each pixel is its alpha, red,
// green and blue, as the raster holds them
unsigned int mov_raw(const MovCfg *args);
// The description of the track put into `out` after the last frame. The `frames` frames have the bytes at `sizes`. They
// are `width` by `height`, `rate` of them a second, in the encoding `encoding`. Where `forever` is 1, the file asks a
// player to repeat it with no end. A file with sound has `sounds`, and its sound has `sound_rate` samples a second
unsigned int mov_end(const MovCfg *args);

// Each write puts its bytes into `out` of `room` bytes, and their count into `size_out`. A refusal writes no count
struct MovCfg
{
    unsigned int width;
    unsigned int height;
    unsigned int rate;
    unsigned int encoding;
    int forever;
    unsigned int frames;
    const unsigned int *sizes;
    const unsigned int *sounds;
    unsigned int sound_rate;
    const Raster *raster;
    unsigned char *out;
    unsigned long long room;
    unsigned long long *size_out;
};

typedef struct
{
    unsigned int (*head)(const MovCfg *args);
    unsigned int (*raw)(const MovCfg *args);
    unsigned int (*end)(const MovCfg *args);
} MovNs;
EMBED_TABLE_LAYOUT(MovNs, head, raw, end);
EMBED_TABLE_STORAGE MovNs formats_mov EMBED_UNUSED = {
    .head = mov_head,
    .raw = mov_raw,
    .end = mov_end,
};

#endif
