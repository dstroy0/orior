// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// Rice coding of a tile of integers, as FITS tile compression names it RICE_1 (FITS Standard 4.0, Sect. 10.4.1): the
// first integer whole, then blocks of differences, each block with its split bits. The stream matches fpack's
// (cfitsio ricecomp.c, R. White, 1999) bit for bit, so that a bridge gives a file back from its integers.
// `width` is the bytes of each integer, 1, 2 or 4 (BYTEPIX), and `block` the integers of one coding block (BLOCKSIZE)
#ifndef RICE_H
#define RICE_H

#ifdef __cplusplus
extern "C"
{
#endif

#define RICE_BLOCK_MAX 64u

    // the bytes of the stream, or -1 where the width or block is not one the coder takes or `capacity` is short.
    // Each value counts to its width: the low 8, 16 or 32 bits of the int
    long long rice_encode(const int *values, unsigned long long count, unsigned int width, unsigned int block,
                          unsigned char *out, unsigned long long capacity);

    // 1 where the stream gives `count` integers, each sign-extended from its width. Bytes after the last block are
    // not an error, as cfitsio takes them. 0 where the stream ends short, or the width or block is not one the
    // coder takes
    int rice_decode(const unsigned char *in, unsigned long long in_bytes, unsigned int width, unsigned int block,
                    int *values, unsigned long long count);

#ifdef __cplusplus
}
#endif

#endif
