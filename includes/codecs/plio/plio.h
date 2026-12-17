// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// The IRAF PLIO line list of a tile of integers, as FITS tile compression names it PLIO_1 (FITS Standard 4.0,
// Sect. 10.4.3): runs of zeros and of one value as 16-bit words with an opcode in their top bits. The list matches
// fpack's (cfitsio pliocomp.c, D. Tody, NRAO) word for word, so that a bridge gives a file back from its
// integers. The values are 0 to 2^24 - 1
#ifndef PLIO_H
#define PLIO_H

#ifdef __cplusplus
extern "C"
{
#endif

    // the words of the list, or -1 where a value is outside 0 to 2^24 - 1 or `capacity` words are too few. The
    // list of `count` values is at most 7 + 2 * count + 2 * count / 4095 words
    long long plio_encode(const int *values, unsigned long long count, short *out, unsigned long long capacity);

    // 1 where the list of `words` gives `count` values; 0 where the list reaches past its words
    int plio_decode(const short *list, unsigned long long words, int *values, unsigned long long count);

#ifdef __cplusplus
}
#endif

#endif
