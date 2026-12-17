// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef CRC_H
#define CRC_H

#include "crc_key.h"

#ifdef __CUDACC__
#define CRC_FUNCTION __host__ __device__ static inline
#else
#define CRC_FUNCTION static inline
#endif

#define CRC_SEGMENT_PIXELS 64ULL

#define CRC_SEGMENT_POWER 7u

#define CRC_CHECK 0x995DC9BBDF1939FAULL

// C has no constexpr function. The check of the key below thus compiles in C++ alone. A C part reads the same
// tables, and every C++ part that includes this header checks them
#if defined(__cplusplus)
#define CRC_TABLE_CONSTANT static constexpr
#else
#define CRC_TABLE_CONSTANT static const
#endif

CRC_TABLE_CONSTANT unsigned long long CRC_TABLE[256] = CRC_KEY_TABLE;

CRC_TABLE_CONSTANT unsigned long long CRC_ADVANCE[CRC_KEY_POWERS][64] = CRC_KEY_ADVANCE;

#ifdef __CUDACC__
__device__ static const unsigned long long CRC_TABLE_DEVICE[256] = CRC_KEY_TABLE;

__device__ static const unsigned long long CRC_ADVANCE_DEVICE[CRC_KEY_POWERS][64] = CRC_KEY_ADVANCE;
#endif

CRC_FUNCTION unsigned long long crc_step(const unsigned long long *table, unsigned long long crc, unsigned int byte)
{
    return table[(crc ^ byte) & 0xFFULL] ^ (crc >> 8u);
}

CRC_FUNCTION unsigned long long crc_pixel(const unsigned long long *table, unsigned long long crc, unsigned int pixel)
{
    return crc_step(table, crc_step(table, crc, pixel & 0xFFu), (pixel >> 8u) & 0xFFu);
}

CRC_FUNCTION unsigned long long crc_words(const unsigned long long *table, const unsigned long long *words,
                                          unsigned long long count)
{
    unsigned long long crc = ~0ULL;
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        for (unsigned int place = 0u; place < 8u; place += 1u)
        {
            crc = crc_step(table, crc, (unsigned int)((words[at] >> (8u * place)) & 0xFFULL));
        }
    }
    return ~crc;
}

CRC_FUNCTION unsigned long long crc_apply(const unsigned long long *columns, unsigned long long crc)
{
    unsigned long long carried = 0ULL;
    for (unsigned int column = 0u; column < 64u; column += 1u)
    {
        carried ^= (((crc >> column) & 1ULL) != 0ULL) ? columns[column] : 0ULL;
    }
    return carried;
}

CRC_FUNCTION unsigned long long crc_finish(const unsigned long long (*advance)[64], unsigned long long from_zero,
                                           unsigned long long bytes)
{
    unsigned long long start = ~0ULL;
    for (unsigned int power = 0u; (power < CRC_KEY_POWERS) && ((bytes >> power) != 0ULL); power += 1u)
    {
        start = (((bytes >> power) & 1ULL) != 0ULL) ? crc_apply(advance[power], start) : start;
    }
    return ~(from_zero ^ start);
}

#if defined(__cplusplus)
static constexpr unsigned long long crc_check_carry(unsigned long long crc, const char *bytes, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        crc = CRC_TABLE[(crc ^ (unsigned long long)(unsigned char)bytes[at]) & 0xFFULL] ^ (crc >> 8u);
    }
    return crc;
}

static constexpr unsigned long long crc_check_apply(unsigned int power, unsigned long long crc)
{
    unsigned long long carried = 0ULL;
    for (unsigned int column = 0u; column < 64u; column += 1u)
    {
        carried ^= (((crc >> column) & 1ULL) != 0ULL) ? CRC_ADVANCE[power][column] : 0ULL;
    }
    return carried;
}

static_assert((crc_check_carry(~0ULL, "123456789", 9u) ^ ~0ULL) == CRC_CHECK,
              "the CRC key must give CRC-64/XZ's published check value for 123456789");
static_assert(crc_check_carry(0ULL, "123456789", 9u) ==
                  (crc_check_apply(2u, crc_check_apply(0u, crc_check_carry(0ULL, "1234", 4u))) ^
                   crc_check_carry(0ULL, "56789", 5u)),
              "a fold of the CRC key must equal the message taken in order");
#endif

#endif
