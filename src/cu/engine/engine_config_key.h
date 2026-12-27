// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// engine_config_key.h: atoms, steps, keys and the record machine's types (engine_config.h includes the parts in order)
#ifndef ENGINE_CONFIG_KEY_H
#define ENGINE_CONFIG_KEY_H

#include "engine_config_platform.h"
// the record machine's program format
#include "../../../includes/base/exact_types/integers/record/record.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define ENGINE_FROM_ATOM 0xFFFFFFFFu

    typedef struct
    {
        const unsigned short *lanes;
        unsigned long long depth;
        unsigned long long height;
        unsigned long long width;
    } Atom;

    typedef enum
    {
        ENGINE_SMOOTH = 1,
        ENGINE_SAVE = 2,
        ENGINE_SCALE_SUBTRACT = 3,
        // a running sum of `orders[axis]` voxels along each axis; 0 and 1 leave the axis as it is
        ENGINE_COMB = 4,
        // `orders[axis]` pairs [1, 2, 1] along each axis whose taps are 2^shift voxels apart
        ENGINE_SPACED = 5
    } EngineOperation;

    typedef struct
    {
        EngineOperation operation;
        unsigned int orders[3];
        unsigned int shift;
    } EngineStep;

    typedef struct
    {
        unsigned long long taps;
        unsigned long long limbs;
        unsigned long long first;
        unsigned long long growth_bits;
    } EngineKeyRow;

    typedef struct
    {
        unsigned int negative;
        unsigned long long shift;
        EngineKeyRow row[ENGINE_AXES];
    } EngineKeyTerm;

    typedef struct
    {
        unsigned int terms;
        EngineKeyTerm *term;
        unsigned int *limbs;
        unsigned long long limb_count;
    } EngineKey;

    typedef struct
    {
        unsigned int axis;
        unsigned int taps;
        unsigned int row_limbs;
        unsigned int in_limbs;
        unsigned int out_limbs;
        unsigned int in_plane;
        unsigned int out_plane;
        unsigned int reserved;
        unsigned long long weights;
    } DeviceSweep;

    typedef struct
    {
        unsigned int negative;
        unsigned int shift;
        DeviceSweep sweep[ENGINE_AXES];
    } DeviceTerm;

    typedef struct CycleKey CycleKey;

    typedef struct
    {
        unsigned int terms;
        unsigned int bits;
        unsigned int columns;
        unsigned int planes;
        unsigned long long range[3];
        DeviceTerm *term_table;
        unsigned int *weights;
        unsigned long long weight_count;
    } EngineKeyLayout;

#define ENGINE_GOLDEN_RUNGS 92u

    typedef struct
    {
        EngineRecordOperation operation;
        unsigned int left;
        unsigned int right;
        unsigned int bits;
        unsigned int member;
        unsigned long long constant;
    } EngineRecordTerm;

    typedef struct
    {
        unsigned int steps;
        unsigned int members;
        EngineRecordTerm *term;
        unsigned int outputs;
        unsigned int *output;
        unsigned int tables;
        EngineRecordTable *table;
        unsigned int *table_values;
        unsigned long long table_word_count;
        // the terms of the arena of the encode that met the program, after the arenas before it filled. The device
        // encode takes the same arenas, and its count of bytes comes from this
        unsigned long long arena_capacity;
    } EngineRecordKey;

    typedef struct
    {
        unsigned int operation;
        unsigned int left;
        unsigned int right;
        unsigned int limbs;
        unsigned int place;
        unsigned int left_limbs;
        unsigned int right_limbs;
        unsigned int out_offset;
        unsigned int out_bits;
        unsigned int member;
        unsigned int table_offset;
        unsigned int index_bits;
        unsigned int wrap_bits;
    } DeviceRecordStep;

    typedef struct CycleRecord CycleRecord;

    typedef struct
    {
        unsigned int steps;
        unsigned int members;
        unsigned int file_limbs;
        unsigned int in_limbs[ENGINE_RECORD_MEMBERS_MAX];
        unsigned int out_bits;
        unsigned int out_limbs;
        DeviceRecordStep *step_table;
        unsigned int *table_values;
        unsigned long long table_word_count;
    } EngineRecordLayout;

#ifdef __cplusplus
}
#endif

#endif
