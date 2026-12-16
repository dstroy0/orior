// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// zip_crc.c: the CRC-32 of zip and the Adler-32 of zlib. It needs no other part of zip, and a program that reads no
// archive can take it alone
#include "zip.h"
#include "zip_crc_tables.h"

// eight bytes a step through the precomputed tables (zip_crc_tables.h). The call reads each byte through the row of
// the bytes after it. Then it reads each byte short of eight through row 0. The CRC goes on from `crc_before`, the CRC
// of the bytes before these (0 for none). A file read in parts thus takes the CRC of the whole
unsigned long long zip_crc32_continue(unsigned long long crc_before, const unsigned char *bytes,
                                      unsigned long long length)
{
    unsigned int crc = (unsigned int)(crc_before & 0xFFFFFFFFULL) ^ 0xFFFFFFFFu;
    unsigned long long at = 0ULL;
    for (; (length - at) >= 8ULL; at += 8ULL)
    {
        // the eight bytes as two little-endian words, assembled byte by byte. Thus `bytes` needs no alignment
        const unsigned int low =
            crc ^ ((unsigned int)bytes[at] | ((unsigned int)bytes[at + 1ULL] << 8u) |
                   ((unsigned int)bytes[at + 2ULL] << 16u) | ((unsigned int)bytes[at + 3ULL] << 24u));
        const unsigned int high = (unsigned int)bytes[at + 4ULL] | ((unsigned int)bytes[at + 5ULL] << 8u) |
                                  ((unsigned int)bytes[at + 6ULL] << 16u) | ((unsigned int)bytes[at + 7ULL] << 24u);
        crc = zip_crc_slices[7][low & 0xFFu] ^ zip_crc_slices[6][(low >> 8u) & 0xFFu] ^
              zip_crc_slices[5][(low >> 16u) & 0xFFu] ^ zip_crc_slices[4][low >> 24u] ^
              zip_crc_slices[3][high & 0xFFu] ^ zip_crc_slices[2][(high >> 8u) & 0xFFu] ^
              zip_crc_slices[1][(high >> 16u) & 0xFFu] ^ zip_crc_slices[0][high >> 24u];
    }
    for (; at < length; at += 1ULL)
    {
        crc = zip_crc_slices[0][(crc ^ bytes[at]) & 0xFFu] ^ (crc >> 8u);
    }
    return (unsigned long long)(crc ^ 0xFFFFFFFFu);
}

unsigned long long zip_crc32(const unsigned char *bytes, unsigned long long length)
{
    return zip_crc32_continue(0ULL, bytes, length);
}

// the reflected polynomial of CRC-32, as zip_crc_tables.h holds its rows
#define ZIP_CRC_POLY 0xEDB88320u

// The product of two polynomials modulo the CRC's, each as the CRC holds it: bit 31 the term x^0 and bit 0 x^31
static unsigned int zip_crc_product(unsigned int left, unsigned int right)
{
    unsigned int product = 0u;
    unsigned int multiplier = right;
    for (unsigned int bit = 0x80000000u; bit != 0u; bit >>= 1u)
    {
        product ^= ((left & bit) != 0u) ? multiplier : 0u;
        // the multiplier times x, which shifts it one term up and folds x^32 back by the polynomial
        multiplier = ((multiplier & 1u) != 0u) ? ((multiplier >> 1u) ^ ZIP_CRC_POLY) : (multiplier >> 1u);
    }
    return product;
}

// x to the power 8 * `bytes`, modulo the CRC's polynomial: the move of a CRC past `bytes` zero bytes. Each bit of the
// count multiplies in x^(8 * 2^k), which squares from x^8
static unsigned int zip_crc_shift(unsigned long long bytes)
{
    // x^8 as the CRC holds it: the term x^8 at bit 31 - 8
    unsigned int square = 0x00800000u;
    unsigned int power = 0x80000000u;
    for (unsigned long long count = bytes; count != 0ULL; count >>= 1u)
    {
        power = ((count & 1ULL) != 0ULL) ? zip_crc_product(square, power) : power;
        square = zip_crc_product(square, square);
    }
    return power;
}

unsigned long long zip_crc32_combined(unsigned long long crc_before, unsigned long long crc_after,
                                      unsigned long long length_after)
{
    // The CRC of the whole, less its conditioning, is the first part's moved past the second's bytes, plus the second
    // part's. The conditioning of the two parts then cancels as the zip CRC's does
    const unsigned int moved = zip_crc_product(zip_crc_shift(length_after), (unsigned int)(crc_before & 0xFFFFFFFFULL));
    return (unsigned long long)(moved ^ (unsigned int)(crc_after & 0xFFFFFFFFULL));
}

// the modulus of Adler-32, the largest prime below 65536
#define ZIP_ADLER_MODULUS 65521ULL

// the most bytes the sums take before they reduce. The high sum stays far below 64 bits after this many
#define ZIP_ADLER_RUN 1048576ULL

unsigned long long zip_adler32(const unsigned char *bytes, unsigned long long length)
{
    unsigned long long low = 1ULL;
    unsigned long long high = 0ULL;
    unsigned long long at = 0ULL;
    while (at < length)
    {
        const unsigned long long run_end = ((length - at) > ZIP_ADLER_RUN) ? (at + ZIP_ADLER_RUN) : length;
        while (at < run_end)
        {
            low += bytes[at];
            high += low;
            at += 1ULL;
        }
        low %= ZIP_ADLER_MODULUS;
        high %= ZIP_ADLER_MODULUS;
    }
    return (high << 16u) | low;
}
