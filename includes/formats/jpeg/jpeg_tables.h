// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// jpeg_tables.h: the tables of ITU-T T.81 that the read and the write of a JPEG file share. They are the order of the
// coefficients in a scan, and the cosines of the transform (jpeg.c, jpeg_write.c)
#ifndef JPEG_TABLES_H
#define JPEG_TABLES_H
#include "embed_types.h"

// the coefficients of a block
#define JPEG_BLOCK 64u

// the place in a block of each coefficient in the order of the scans
static const unsigned char s_natural[JPEG_BLOCK] EMBED_UNUSED = {
    0u,  1u,  8u,  16u, 9u,  2u,  3u,  10u, 17u, 24u, 32u, 25u, 18u, 11u, 4u,  5u,  12u, 19u, 26u, 33u, 40u, 48u,
    41u, 34u, 27u, 20u, 13u, 6u,  7u,  14u, 21u, 28u, 35u, 42u, 49u, 56u, 57u, 50u, 43u, 36u, 29u, 22u, 15u, 23u,
    30u, 37u, 44u, 51u, 58u, 59u, 52u, 45u, 38u, 31u, 39u, 46u, 53u, 60u, 61u, 54u, 47u, 55u, 62u, 63u};

// The cosines of T.81 over 2, in parts of 1 << 14. A row is a sample of the first half of a line. A column is an even
// coefficient in the first table and an odd one in the second. The second half of a line has the same shares, and the
// odd ones change their sign there
static const long long s_even[4][4] EMBED_UNUSED = {{5793LL, 7568LL, 5793LL, 3135LL},
                                                    {5793LL, 3135LL, -5793LL, -7568LL},
                                                    {5793LL, -3135LL, -5793LL, 7568LL},
                                                    {5793LL, -7568LL, 5793LL, -3135LL}};
static const long long s_odd[4][4] EMBED_UNUSED = {{8035LL, 6811LL, 4551LL, 1598LL},
                                                   {6811LL, -1598LL, -8035LL, -4551LL},
                                                   {4551LL, -8035LL, 1598LL, 6811LL},
                                                   {1598LL, -4551LL, 6811LL, -8035LL}};

#endif
