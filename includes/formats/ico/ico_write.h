// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ico_write.h: an icon written as an ICO file, which a program of Windows holds. The file has one image for each size.
// Each image is a bitmap of 32 bits with its alpha and an empty mask. The caller draws each size as the write asks for
// it (ico_write.c)
#ifndef ICO_WRITE_H
#define ICO_WRITE_H
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"

typedef struct IcoWriteCfg IcoWriteCfg;

// the most pixels of a side of an image, and the most images of a file
#define ICO_WRITE_SIDE 256u
#define ICO_WRITE_IMAGES 64u

// The answers of a write. The first is a write that put the file. Then a side or a count outside its range, and a room
// below the bytes of the file. Last is an image that the caller did not draw
#define ICO_WRITTEN 0u
#define ICO_WRITE_RANGE 1u
#define ICO_WRITE_LARGE 2u
#define ICO_WRITE_UNDRAWN 3u

// the icon drawn at `size` by `size` into `pixels`, its rows from the top down: 1, or 0
typedef int(IcoWriteDrawn)(unsigned int size, Color *pixels);

// the bytes of the file of the `count` images with the sides `sizes`, 0 for a side or a count outside its range
unsigned long long ico_write_bound(const IcoWriteCfg *args);
// The file of the `count` images with the sides `sizes` written into `out` of `room` bytes, its bytes into `size_out`.
// `drawn` draws each image into `pixels`, which has room for the largest side. The call takes no cell. The answer is
// ICO_WRITTEN, or why not, and a refusal writes no size
unsigned int ico_written(const IcoWriteCfg *args);

struct IcoWriteCfg
{
    const unsigned int *sizes;
    unsigned int count;
    IcoWriteDrawn *drawn;
    Color *pixels;
    unsigned char *out;
    unsigned long long room;
    unsigned long long *size_out;
};

typedef struct
{
    unsigned long long (*bound)(const IcoWriteCfg *args);
    unsigned int (*written)(const IcoWriteCfg *args);
} IcoWriteNs;
EMBED_TABLE_LAYOUT(IcoWriteNs, bound, written);
EMBED_TABLE_STORAGE IcoWriteNs formats_ico_write EMBED_UNUSED = {
    .bound = ico_write_bound,
    .written = ico_written,
};

#endif
