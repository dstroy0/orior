// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_bits.h: a set of records of a skeleton as one bit for each, in words of 64 bits. The calls hold no state
// (skeleton_bits.c)
#ifndef R2D_SKELETON_BITS_H
#define R2D_SKELETON_BITS_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"

// the words of a set at most
#define R2D_SKELETON_BITS_WORDS 64u

typedef struct R2dSkeletonBitsCfg R2dSkeletonBitsCfg;

// 1 where the set `bits_read` of `words` words has the record `at`, 0 for a record past the words
int r2d_skeleton_bits_held(const R2dSkeletonBitsCfg *args);
// 1 where the set has a record
int r2d_skeleton_bits_any(const R2dSkeletonBitsCfg *args);
// 1 where the set has one record alone
int r2d_skeleton_bits_single(const R2dSkeletonBitsCfg *args);
// the first record of the set, 0xffffffff for an empty set
unsigned int r2d_skeleton_bits_lowest(const R2dSkeletonBitsCfg *args);
// Each of the first `count` records of the set `bits` put at its new number of `places_read`. A record whose number is
// past the words goes
void r2d_skeleton_bits_moved(const R2dSkeletonBitsCfg *args);
// The end of a put of keys. The set `keying` empties, and with `written` at 1 its records go from the set `bits` of the
// changes
void r2d_skeleton_bits_keyed(const R2dSkeletonBitsCfg *args);

// Into `bits`, the records under `count` that are as the record `at` is in the set `bits_read`: those that the set has,
// or those that it does not have
void r2d_skeleton_bits_alike(const R2dSkeletonBitsCfg *args);

struct R2dSkeletonBitsCfg
{
    const unsigned long long *bits_read;
    unsigned long long *bits;
    unsigned long long *keying;
    unsigned int words;
    unsigned int at;
    const unsigned int *places_read;
    unsigned int count;
    int written;
};

typedef struct
{
    int (*held)(const R2dSkeletonBitsCfg *args);
    int (*any)(const R2dSkeletonBitsCfg *args);
    int (*single)(const R2dSkeletonBitsCfg *args);
    unsigned int (*lowest)(const R2dSkeletonBitsCfg *args);
    void (*moved)(const R2dSkeletonBitsCfg *args);
    void (*keyed)(const R2dSkeletonBitsCfg *args);
    void (*alike)(const R2dSkeletonBitsCfg *args);
} R2dSkeletonBitsNs;
EMBED_TABLE_LAYOUT(R2dSkeletonBitsNs, held, any, single, lowest, moved, keyed, alike);
EMBED_TABLE_STORAGE R2dSkeletonBitsNs r2d_skeleton_bits EMBED_UNUSED = {
    .held = r2d_skeleton_bits_held,
    .any = r2d_skeleton_bits_any,
    .single = r2d_skeleton_bits_single,
    .lowest = r2d_skeleton_bits_lowest,
    .moved = r2d_skeleton_bits_moved,
    .keyed = r2d_skeleton_bits_keyed,
    .alike = r2d_skeleton_bits_alike,
};

#endif
