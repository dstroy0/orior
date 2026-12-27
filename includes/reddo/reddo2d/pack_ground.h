// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pack_ground.h: the ground of a page as a map of bits, for images that take only a part of their box. A bit of the
// ground is 1 where an image or its padding has the pixel. A mask has a bit for each pixel of its box, in rows of whole
// words, with the first pixel in the lowest bit (pack_ground.c)
#ifndef REDDO2D_PACK_GROUND_H
#define REDDO2D_PACK_GROUND_H
#include "embed_dispatch_layout.h"
#include "embed_types.h"

// the pixels of a word of a mask
#define PACK_GROUND_BITS 64u
// the words of a row of `width` pixels
#define PACK_GROUND_WORDS(width_) (((width_) + (PACK_GROUND_BITS - 1u)) / PACK_GROUND_BITS)
// The words of a row of a ground of `width` pixels. The row has two words more, as a read past a pixel takes the next
// word too
#define PACK_GROUND_STRIDE(width_) (PACK_GROUND_WORDS(width_) + 2u)

// a mask: its size in pixels, and its bits, EMBED_NULL for a mask that has each pixel of its box
typedef struct
{
    unsigned int width;
    unsigned int height;
    const embed_u64 *bits;
} PackMask;

// A ground: its size in pixels, the padding round an image, and its bits. The room of the bits is `height` rows of
// PACK_GROUND_STRIDE words, for the greatest width that the ground takes
typedef struct
{
    unsigned int width;
    unsigned int height;
    unsigned int padding[2];
    embed_u64 *bits;
} PackGround;

typedef struct PackGroundCfg PackGroundCfg;

// each pixel of `ground` free
void pack_ground_cleared(const PackGroundCfg *args);
// The first place of `ground_read` that has each pixel of `mask` free, by the row and then by the column, into `x_out`
// and `y_out`. The box of the mask is inside the ground. 1, or 0 with no such place
int pack_ground_fit(const PackGroundCfg *args);
// the pixels of `mask` at `x`, `y` and the padding round them taken from `ground`
void pack_ground_taken(const PackGroundCfg *args);
// the pixels `from` up to `to` of the row at `bits` set, where `from` is below `to`
void pack_ground_filled(const PackGroundCfg *args);
// the count of the pixels of `mask`
unsigned long long pack_ground_counted(const PackGroundCfg *args);

struct PackGroundCfg
{
    PackGround *ground;
    const PackGround *ground_read;
    PackMask mask;
    embed_u64 *bits;
    unsigned int from;
    unsigned int to;
    unsigned int x;
    unsigned int y;
    unsigned int *x_out;
    unsigned int *y_out;
};

typedef struct
{
    void (*cleared)(const PackGroundCfg *args);
    int (*fit)(const PackGroundCfg *args);
    void (*taken)(const PackGroundCfg *args);
    void (*filled)(const PackGroundCfg *args);
    unsigned long long (*counted)(const PackGroundCfg *args);
} PackGroundNs;
EMBED_TABLE_LAYOUT(PackGroundNs, cleared, fit, taken, filled, counted);
EMBED_TABLE_STORAGE PackGroundNs reddo2d_pack_ground EMBED_UNUSED = {
    .cleared = pack_ground_cleared,
    .fit = pack_ground_fit,
    .taken = pack_ground_taken,
    .filled = pack_ground_filled,
    .counted = pack_ground_counted,
};

#endif
