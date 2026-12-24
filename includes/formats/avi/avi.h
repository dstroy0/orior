// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// avi.h: the frames of an animation written as an AVI file of one video stream. A frame is a JPEG file, a PNG file, or
// the pixels of a raster with no code. The caller puts each frame, and holds one frame at a time.
//
// The order of a write:
// - The caller leaves AVI_HEAD_BYTES for the head.
// - For each frame it puts the data AVI_CHUNK_BYTES into the room, and the call puts the chunk round it.
// - The end puts the index of the frames.
// - The head goes into its place last, as it holds the sizes of all of them (avi.c)
#ifndef AVI_H
#define AVI_H
#include "../../raster/raster.h"
#include "embed_dispatch_layout.h"

typedef struct AviCfg AviCfg;

// the most pixels of a side of a frame, and the most frames in a second
#define AVI_SIDE_MAX 16384u
#define AVI_RATE_MAX 1000u
// The bytes of the head, the bytes of a chunk before its data, and those of the index for each frame. An index has the
// bytes of one chunk before them
#define AVI_HEAD_BYTES 224u
#define AVI_CHUNK_BYTES 8u
#define AVI_INDEX_BYTES 16u

// the encodings of a frame
#define AVI_RAW 0u
#define AVI_JPEG 1u
#define AVI_PNG 2u

// The answers of a write. The first is a write that put its bytes. Then a value outside its range. Last, bytes that do
// not fit the room, or a file past the 4 GiB of the format
#define AVI_WRITTEN 0u
#define AVI_RANGE 1u
#define AVI_LARGE 2u

// The head of a file of `frames` frames put into `out`, whose data has the bytes at `sizes`. The frames are `width` by
// `height`, `rate` of them a second, in the encoding `encoding`
unsigned int avi_head(const AviCfg *args);
// The data of a raw frame: the rows of `raster` from the last one up, as the raster holds its pixels. It goes to
// AVI_CHUNK_BYTES in `out`, and `size_out` takes the bytes of the data
unsigned int avi_raw(const AviCfg *args);
// The chunk round the `bytes` bytes of data at AVI_CHUNK_BYTES in `out`. An odd count takes a zero byte after it. The
// count in `size_out` is that of the whole chunk
unsigned int avi_frame(const AviCfg *args);
// the index of the `frames` frames whose data has the bytes at `sizes`, put into `out` after the last frame
unsigned int avi_end(const AviCfg *args);

// Each write puts its bytes into `out` of `room` bytes, and their count into `size_out`. A refusal writes no count
struct AviCfg
{
    unsigned int width;
    unsigned int height;
    unsigned int rate;
    unsigned int encoding;
    unsigned int frames;
    const unsigned int *sizes;
    const Raster *raster;
    unsigned int bytes;
    unsigned char *out;
    unsigned long long room;
    unsigned long long *size_out;
};

typedef struct
{
    unsigned int (*head)(const AviCfg *args);
    unsigned int (*raw)(const AviCfg *args);
    unsigned int (*frame)(const AviCfg *args);
    unsigned int (*end)(const AviCfg *args);
} AviNs;
EMBED_TABLE_LAYOUT(AviNs, head, raw, frame, end);
EMBED_TABLE_STORAGE AviNs formats_avi EMBED_UNUSED = {
    .head = avi_head,
    .raw = avi_raw,
    .frame = avi_frame,
    .end = avi_end,
};

#endif
