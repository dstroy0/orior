// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// zip_crc.c: the CRC-32 of zip. It needs no other part of zip, and a program that reads no archive can take it alone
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
