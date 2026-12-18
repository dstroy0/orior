// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// record.h: the program format of the record machine. A program is its steps, its tables and the fields it reads.
// The engine runs it on each lane. The calls of exact_types write such programs, and the engine compiles and runs
// them. The format thus lies below both
#ifndef RECORD_H
#define RECORD_H

#ifdef __cplusplus
extern "C"
{
#endif

    typedef enum
    {
        ENGINE_RECORD_FIELD = 1,
        ENGINE_RECORD_CONSTANT = 2,
        ENGINE_RECORD_PRODUCT = 3,
        ENGINE_RECORD_SUM = 4,
        ENGINE_RECORD_DIFFERENCE = 5,
        ENGINE_RECORD_LADDER = 6,
        ENGINE_RECORD_ABSOLUTE = 7,
        ENGINE_RECORD_COMPARE = 8,
        ENGINE_RECORD_FIELD_SIGNED = 9,
        ENGINE_RECORD_TABLE = 10,
        // the division of the exact integer as register operations. The quotient rounds toward zero, and the
        // remainder carries the sign of the numerator (`left = quotient * right + remainder`). The gcd is never
        // negative. The exact quotient is the multiply-and-mask division, and a remainder gives an error on the lane.
        // A zero divisor gives an error on the lane.
        ENGINE_RECORD_QUOTIENT = 11,
        ENGINE_RECORD_REMAINDER = 12,
        ENGINE_RECORD_GCD = 13,
        ENGINE_RECORD_EXACT_QUOTIENT = 14,
        // the bitwise operations on the two's complement of the exact integers, as if each had a sign extension with
        // no end. The xor is negative where exactly one operand is, and the and where both are. Each is one bit wider
        // than its wider operand, because `-1 xor (2^n - 1)` is `-2^n`.
        ENGINE_RECORD_XOR = 15,
        ENGINE_RECORD_AND = 16,
        // the two's complement wrap of the left register to `right` bits, ENGINE_RECORD_WRAP_BITS_LEAST or more: the
        // value modulo 2^right, read back signed, in [-2^(right - 1), 2^(right - 1)). The unsigned residue is the and
        // with the mask 2^right - 1.
        ENGINE_RECORD_WRAP = 17,
        // the lane's own number, the one a sweep runs the lane as, never negative and ENGINE_RECORD_LANE_BITS wide. It
        // reads no register and no field. One shared record and the lanes enumerate a range with nothing stored a
        // lane.
        ENGINE_RECORD_LANE = 18
    } EngineRecordOperation;

// The register file: ENGINE_RECORD_LIMBS_MAX limbs of live registers, with the sign of each register stored beside
// it. It is the only resource of the record machine that binds. The step count is the n of the scheduler, and has no
// bound of its own. Floors of steps stack in one step table, and the reuse of registers frees a register after its
// last reader. A lane runs the whole stack in one launch.
#define ENGINE_RECORD_LIMBS_MAX 256u

// A lookup table's index is the low bits of one register. It fits a single limb.
#define ENGINE_RECORD_TABLE_INDEX_BITS_MAX 32u

// The narrowest two's complement wrap, a nibble.
#define ENGINE_RECORD_WRAP_BITS_LEAST 4u

// A lane's number is a sweep's 64-bit count, and its register is that wide: two limbs.
#define ENGINE_RECORD_LANE_BITS 64u

#define ENGINE_RECORD_MEMBERS_MAX 3u

    typedef struct
    {
        EngineRecordOperation operation;
        unsigned int left;
        unsigned int right;
        unsigned int member;
    } EngineRecordStep;

    // One lookup table: the low `index_bits` of the source register select one of `1 << index_bits` entries, each
    // `out_bits` wide, arranged as `(1 << index_bits)` rows of `((out_bits + 31) / 32)` limbs. This is the nonlinear
    // edge of the engine (kolmogorov_arnold.md): a general one-variable function over the alphabet of a lane. The
    // engine builds it once, and composes it with another table by a read of one through the other.
    typedef struct
    {
        unsigned int index_bits;
        unsigned int out_bits;
        const unsigned int *values;
    } EngineRecordTable;

    typedef struct
    {
        const EngineRecordStep *steps;
        unsigned int count;
        const unsigned int *field_bits;
        const unsigned int *field_offset;
        unsigned int fields;
        unsigned int in_limbs[ENGINE_RECORD_MEMBERS_MAX];
        unsigned int members;
        const unsigned int *outputs;
        unsigned int output_count;
        unsigned int *output_offset;
        unsigned int *output_bits;
        const EngineRecordTable *tables;
        unsigned int table_count;
        int reuse;
    } EngineRecordRequest;

#ifdef __cplusplus
}
#endif

#endif
