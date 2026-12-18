// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// krep_sections.h: the sections that a crystal's k-files hold. They hold the parent, the coded stream, a signum,
// the seal's roots, the history and the bodies. The calls of krep write and read them, and the engine fills them
#ifndef KREP_SECTIONS_H
#define KREP_SECTIONS_H

// the crystal's names of a parent's format and words, which EngineParent holds
#include "../kcr/kcr.h"

#ifdef __cplusplus
extern "C"
{
#endif

    // The file that the lanes came from, in the words of the crystal's head that kcr.h names. They give its format,
    // its element and its axes in their own order. They also give the size of its c axis and the channel of the lanes.
    // A bridge undoes the source read with them
    typedef struct
    {
        unsigned long long format;
        unsigned long long element;
        unsigned long long axes;
        unsigned long long channels;
        unsigned long long channel;
    } EngineParent;

    typedef struct
    {
        unsigned long long extent[4];
        unsigned long long chunks;
        unsigned long long bits;
        unsigned long long lane_offset;
        // the parent's members that the crystal's construction set rebuilds, 0 where it has none (kcr.h)
        unsigned long long leaves;
        EngineParent parent;
        // 0, or the rule and the crystal whose level the stream's lanes take away (kcr.h)
        unsigned long long basis;
        // 0, or the count of the element's distinct values and the bits of the ranks' part of the stream (kcr.h)
        unsigned long long ranks;
        unsigned long long rank_bits;
        const unsigned long long *offsets;
        const unsigned int *stream;
    } EngineStream;

#define ENGINE_SIGNUM_BYTES 32u

    typedef struct
    {
        unsigned char bytes[ENGINE_SIGNUM_BYTES];
    } EngineSignum;

    typedef enum
    {
        ENGINE_SEAL_SAMPLE = 0,
        ENGINE_SEAL_STREAM = 1,
        ENGINE_SEAL_SIDE = 2,
        ENGINE_SEAL_MEMBERS = 3,
        ENGINE_SEAL_ROOTS = 4
    } EngineSealRoot;

    typedef struct
    {
        EngineSignum roots[ENGINE_SEAL_ROOTS];
        EngineSignum *lane_nodes;
        unsigned long long lane_count;
        EngineSignum *chunk_leaves;
        unsigned long long chunk_count;
    } EngineSeal;

#define ENGINE_HISTORY_WINDOW 11u

#define ENGINE_HISTORY_BITS 16u

#define ENGINE_HISTORY_WINDOWS_MAX 16u

    typedef struct
    {
        unsigned long long extent[4];
        unsigned long long windows;
        EngineSignum sample;
        unsigned long long payload_crc;
        unsigned long long cloud_crc;
        unsigned long long *cloud;
        unsigned long long *history;
    } EngineHistory;

#define ENGINE_BODY_WORDS 11u

#define ENGINE_BODY_PEAK 0u

#define ENGINE_BODY_MASS 1u

#define ENGINE_BODY_SUMS 2u

#define ENGINE_BODY_MOMENTS 5u

    typedef struct
    {
        unsigned long long extent[4];
        unsigned long long frames;
        unsigned long long bodies;
        unsigned long long crc;
        unsigned long long *frame_start;
        unsigned long long *words;
    } EngineBodyTable;

#ifdef __cplusplus
}
#endif

#endif
