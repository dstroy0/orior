// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// bit_volume.h: a corpus as points in a volume of bits, with no dimension that a person chose for it.
//
// Every corpus is bits. Each symbol goes to its Gray code first. Two values one apart then differ in one bit, and a
// distance in the volume is a distance in the alphabet. A window of `width` bits on the stream is one point.
//
// The measurement is how the bits of a point move together. Bits that do not have an even spectrum of correlation, and
// the entropy of that spectrum falls below its most. The shortfall is the gap. A shuffle of the symbols keeps each
// frequency and no arrangement, and the excess is the gap less that of the shuffle
#ifndef BIT_VOLUME_H
#define BIT_VOLUME_H
#include "../pcg64/pcg64.h"

EMBED_BEGIN_DECLS

// the most bits of a point, and the most points that the measurement draws
#define BIT_VOLUME_WIDTH_MOST 64u
#define BIT_VOLUME_POINTS 40000u

// The symbols, each from 0 to 255, the bits of a point, and the seed of each draw
typedef struct
{
    const unsigned int *values;
    unsigned int count;
    unsigned int width;
    embed_u32 seed;
    unsigned int place;
} BitVolumeCfg;

typedef enum
{
    BIT_VOLUME_NO_ROOM = -1, // the pool cannot meet a cell
    BIT_VOLUME_NONE = 0,     // the corpus is too short, or fewer than three bits change
    BIT_VOLUME_MADE = 1
} BitVolumeAnswer;

// the gap of the corpus into `gap`
BitVolumeAnswer bit_volume_gap(const BitVolumeCfg *args, double *gap);

// the gap of the corpus less that of its shuffle into `excess`
BitVolumeAnswer bit_volume_excess(const BitVolumeCfg *args, double *excess);

EMBED_END_DECLS
#endif
