// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// apng.h: the frames of an animation written as an animated PNG file. Each frame comes as a PNG file whose pixels are
// in one IDAT chunk, with its IHDR chunk first. All the frames have one size. A reader with no animation shows the
// first frame.
//
// The order of a write:
// - The head goes first. It takes the IHDR chunk of the PNG of the first frame.
// - For each frame the caller puts its PNG at APNG_FRAME_BEFORE in the room. The call then makes the chunks of the
// frame
//   in place, and gives where they start.
// - The end goes last (apng.c)
#ifndef APNG_H
#define APNG_H
#include "embed_dispatch_layout.h"

typedef struct ApngCfg ApngCfg;

// The bytes of the head, the bytes before the PNG of a frame in its room, and the bytes of the end
#define APNG_HEAD_BYTES 53u
#define APNG_FRAME_BEFORE 16u
#define APNG_END_BYTES 12u
// the longest delay in thousandths of a second
#define APNG_DELAY_MAX 65535u

// the answers of a write: its bytes are there, a value is outside its range, or the bytes do not fit the room
#define APNG_WRITTEN 0u
#define APNG_RANGE 1u
#define APNG_LARGE 2u

// The head of a file of `frames` frames put into `out`, from the PNG file of `png_bytes` bytes at `png`. Where
// `forever` is 1, the frames repeat with no end
unsigned int apng_head(const ApngCfg *args);
// The chunks of the frame `frame`, from 0, made in `out` from its PNG file. That file has `png_bytes` bytes at
// APNG_FRAME_BEFORE. The frame stays for `delay` thousandths of a second. The chunks start at `from_out`. The answer is
// APNG_RANGE for a PNG with other chunks before its IDAT chunk
unsigned int apng_frame(const ApngCfg *args);
// the end of the file put into `out`
unsigned int apng_end(const ApngCfg *args);

// Each write gives the count of its bytes into `size_out`. A refusal gives no count
struct ApngCfg
{
    unsigned int frames;
    int forever;
    const unsigned char *png;
    unsigned long long png_bytes;
    unsigned int frame;
    unsigned int delay;
    unsigned char *out;
    unsigned long long room;
    unsigned long long *from_out;
    unsigned long long *size_out;
};

typedef struct
{
    unsigned int (*head)(const ApngCfg *args);
    unsigned int (*frame)(const ApngCfg *args);
    unsigned int (*end)(const ApngCfg *args);
} ApngNs;
EMBED_TABLE_LAYOUT(ApngNs, head, frame, end);
EMBED_TABLE_STORAGE ApngNs formats_apng EMBED_UNUSED = {
    .head = apng_head,
    .frame = apng_frame,
    .end = apng_end,
};

#endif
