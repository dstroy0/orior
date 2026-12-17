// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// H-compress of a two-dimensional tile of integers, as FITS tile compression names it HCOMPRESS_1 (FITS Standard
// 4.0, Sect. 10.4). The Haar-like H-transform comes first, its coefficients quantized by a scale. Then each bit plane
// of each quadrant goes out as a quadtree with a fixed Huffman code, and the signs at the end. The stream matches
// fpack's (cfitsio fits_hcompress.c, R. White, 1991-1994) bit for bit, so that a bridge gives a file back from its
// integers.
//
// The coefficients are 64-bit here as in cfitsio's 64-bit variant, which the 32-bit one equals wherever it does not
// overflow. `rows` and `columns` are the tile's two dimensions, the columns fastest, as cfitsio collapses a tile.
// The first tile extent above 1 is the columns and the product of the others the rows
#ifndef HCOMPRESS_H
#define HCOMPRESS_H

#ifdef __cplusplus
extern "C"
{
#endif

    // The room the coder works in for a tile of up to `pixels` integers, carved from one cell the caller owns
    typedef struct
    {
        long long *coefficients;
        long long *line;
        unsigned char *nybbles;
        unsigned char *codes;
        unsigned char *signs;
        unsigned long long pixels;
    } HcompressWork;

    // the bytes of a cell that holds the work for `pixels`
    unsigned long long hcompress_work_bytes(unsigned long long pixels);

    // the work carved from `cell`, which hcompress_work_bytes(pixels) sized
    void hcompress_work_placed(HcompressWork *work, unsigned char *cell, unsigned long long pixels);

    // The bytes of the stream, or -1 where the tile is larger than the work, or `capacity` is short. `scale` 0
    // codes the tile losslessly; a scale above 1 quantizes the coefficients as cfitsio does
    long long hcompress_encode(const int *values, unsigned int rows, unsigned int columns, int scale,
                               HcompressWork *work, unsigned char *out, unsigned long long capacity);

    // 1 where the stream gives `count` integers, with the dimensions and scale it carries. `smooth` other than 0
    // interpolates the coefficients of a quantized stream back, as cfitsio does under ZNAME SMOOTH. 0 where the
    // stream is broken, ends short, or does not give `count` integers
    int hcompress_decode(const unsigned char *in, unsigned long long in_bytes, int smooth, HcompressWork *work,
                         int *values, unsigned long long count, unsigned int *rows, unsigned int *columns,
                         int *scale);

#ifdef __cplusplus
}
#endif

#endif
