// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// hcompress.c: the H-compress stream written and read as cfitsio writes and reads it. The array has cfitsio's
// index order: a[rows][columns] with the columns fastest, which its source calls nx and ny
#include "hcompress.h"

#define HC_MAGIC_0 0xDDu
#define HC_MAGIC_1 0x99u

// the fixed Huffman code of the 16 quadtree values and its bit lengths
static const unsigned int hc_code[16] = {0x3Eu, 0x00u, 0x01u, 0x08u, 0x02u, 0x09u, 0x1Au, 0x1Bu,
                                         0x03u, 0x1Cu, 0x0Au, 0x1Du, 0x0Bu, 0x1Eu, 0x3Fu, 0x0Cu};
static const unsigned int hc_code_bits[16] = {6u, 3u, 3u, 4u, 3u, 4u, 5u, 5u, 3u, 5u, 4u, 5u, 4u, 5u, 6u, 4u};

typedef struct
{
    unsigned char *out;
    unsigned long long capacity;
    unsigned long long written;
    unsigned int held;
    unsigned int bits;
    unsigned int overflow;
} HcWriter;

typedef struct
{
    const unsigned char *in;
    unsigned long long bytes;
    unsigned long long at;
    unsigned int held;
    unsigned int bits;
    unsigned int short_read;
} HcReader;

// the bit buffer the quadtree codes gather in before they go out in reverse
typedef struct
{
    unsigned int held;
    unsigned int bits;
} HcGather;

unsigned long long hcompress_work_bytes(unsigned long long pixels)
{
    const unsigned long long line = ((pixels + 1ULL) / 2ULL) + 1ULL;
    return (8ULL * pixels) + (8ULL * line) + (pixels + 8ULL) + (pixels + 8ULL) + ((pixels + 7ULL) / 8ULL) + 1ULL;
}

void hcompress_work_placed(HcompressWork *work, unsigned char *cell, unsigned long long pixels)
{
    const unsigned long long line = ((pixels + 1ULL) / 2ULL) + 1ULL;
    work->coefficients = (long long *)cell;
    work->line = work->coefficients + pixels;
    work->nybbles = (unsigned char *)(work->line + line);
    work->codes = work->nybbles + pixels + 8ULL;
    work->signs = work->codes + pixels + 8ULL;
    work->pixels = pixels;
}

// the least k with 2^k at or above n, which cfitsio reaches through a float logarithm and a correction
static unsigned int hc_log2_ceiling(unsigned int n)
{
    unsigned int k = 0u;
    while ((k < 31u) && ((1u << k) < n))
    {
        k += 1u;
    }
    return k;
}

static void hc_byte(HcWriter *writer, unsigned int value)
{
    if (writer->written < writer->capacity)
    {
        writer->out[writer->written] = (unsigned char)(value & 0xFFu);
    }
    else
    {
        writer->overflow = 1u;
    }
    writer->written += 1ULL;
}

// n bits, at most 8, most significant first
static void hc_bits(HcWriter *writer, unsigned int value, unsigned int n)
{
    writer->held = ((writer->held << n) | (value & ((1u << n) - 1u))) & 0xFFFFu;
    writer->bits += n;
    if (writer->bits >= 8u)
    {
        writer->bits -= 8u;
        hc_byte(writer, writer->held >> writer->bits);
    }
}

static void hc_flush(HcWriter *writer)
{
    if (writer->bits > 0u)
    {
        hc_byte(writer, writer->held << (8u - writer->bits));
        writer->bits = 0u;
    }
}

static void hc_int32(HcWriter *writer, long long value)
{
    for (unsigned int shift = 24u; shift > 0u; shift -= 8u)
    {
        hc_byte(writer, (unsigned int)(((unsigned long long)value >> shift) & 0xFFULL));
    }
    hc_byte(writer, (unsigned int)((unsigned long long)value & 0xFFULL));
}

static void hc_int64(HcWriter *writer, long long value)
{
    for (unsigned int shift = 56u; shift > 0u; shift -= 8u)
    {
        hc_byte(writer, (unsigned int)(((unsigned long long)value >> shift) & 0xFFULL));
    }
    hc_byte(writer, (unsigned int)((unsigned long long)value & 0xFFULL));
}

static unsigned int hc_read_bits(HcReader *reader, unsigned int n)
{
    while (reader->bits < n)
    {
        if (reader->at >= reader->bytes)
        {
            reader->short_read = 1u;
            return 0u;
        }
        reader->held = ((reader->held << 8u) | (unsigned int)reader->in[reader->at]) & 0xFFFFFFu;
        reader->at += 1ULL;
        reader->bits += 8u;
    }
    reader->bits -= n;
    return (reader->held >> reader->bits) & ((1u << n) - 1u);
}

static unsigned int hc_read_byte(HcReader *reader)
{
    if (reader->at >= reader->bytes)
    {
        reader->short_read = 1u;
        return 0u;
    }
    const unsigned int value = reader->in[reader->at];
    reader->at += 1ULL;
    return value;
}

static long long hc_read_int32(HcReader *reader)
{
    unsigned long long value = 0ULL;
    for (unsigned int byte = 0u; byte < 4u; byte += 1u)
    {
        value = (value << 8u) | (unsigned long long)hc_read_byte(reader);
    }
    return ((value & 0x80000000ULL) != 0ULL) ? ((long long)value - 0x100000000LL) : (long long)value;
}

static long long hc_read_int64(HcReader *reader)
{
    unsigned long long value = 0ULL;
    for (unsigned int byte = 0u; byte < 8u; byte += 1u)
    {
        value = (value << 8u) | (unsigned long long)hc_read_byte(reader);
    }
    return (long long)value;
}

// The fixed code read a bit at a time: three bits name 1, 2, 4 and 8 outright, and longer codes the rest
static unsigned int hc_read_huffman(HcReader *reader)
{
    unsigned int c = hc_read_bits(reader, 3u);
    if (c < 4u)
    {
        return 1u << c;
    }
    c = hc_read_bits(reader, 1u) | (c << 1u);
    if (c < 13u)
    {
        static const unsigned int four[5] = {3u, 5u, 10u, 12u, 15u};
        return four[c - 8u];
    }
    c = hc_read_bits(reader, 1u) | (c << 1u);
    if (c < 31u)
    {
        static const unsigned int five[5] = {6u, 7u, 9u, 11u, 13u};
        return five[c - 26u];
    }
    c = hc_read_bits(reader, 1u) | (c << 1u);
    return (c == 62u) ? 0u : 14u;
}

// Every other element of n, strided by n2, gathered into the second half: the H-transform groups coefficients by
// order this way after each reduction
static void hc_shuffle(long long *a, unsigned int n, unsigned int n2, long long *tmp)
{
    unsigned int count = 0u;
    for (unsigned int i = 1u; i < n; i += 2u)
    {
        tmp[count] = a[(unsigned long long)i * n2];
        count += 1u;
    }
    unsigned int to = 1u;
    for (unsigned int i = 2u; i < n; i += 2u)
    {
        a[(unsigned long long)to * n2] = a[(unsigned long long)i * n2];
        to += 1u;
    }
    for (unsigned int i = 0u; i < count; i += 1u)
    {
        a[(unsigned long long)to * n2] = tmp[i];
        to += 1u;
    }
}

static void hc_unshuffle(long long *a, unsigned int n, unsigned int n2, long long *tmp)
{
    const unsigned int nhalf = (n + 1u) >> 1u;
    unsigned int count = 0u;
    for (unsigned int i = nhalf; i < n; i += 1u)
    {
        tmp[count] = a[(unsigned long long)i * n2];
        count += 1u;
    }
    for (unsigned int i = nhalf; i > 0u; i -= 1u)
    {
        a[(unsigned long long)(2u * (i - 1u)) * n2] = a[(unsigned long long)(i - 1u) * n2];
    }
    unsigned int from = 0u;
    for (unsigned int i = 1u; i < n; i += 2u)
    {
        a[(unsigned long long)i * n2] = tmp[from];
        from += 1u;
    }
}

static long long hc_rounded(long long value, long long positive_round, long long negative_round, long long mask)
{
    return ((value >= 0LL) ? (value + positive_round) : (value + negative_round)) & mask;
}

// the H-transform in place. Each reduction takes 2 by 2 blocks to a sum and three differences and drops their low
// bits with a round. It then shuffles the coefficients so that the sums lead
static void hc_transform(long long *a, unsigned int nx, unsigned int ny, long long *tmp)
{
    const unsigned int log2n = hc_log2_ceiling((nx > ny) ? nx : ny);
    unsigned int shift = 0u;
    long long mask = -2LL;
    long long mask2 = mask << 1;
    long long prnd = 1LL;
    long long prnd2 = prnd << 1;
    long long nrnd2 = prnd2 - 1LL;
    unsigned int nxtop = nx;
    unsigned int nytop = ny;
    for (unsigned int k = 0u; k < log2n; k += 1u)
    {
        const unsigned int oddx = nxtop % 2u;
        const unsigned int oddy = nytop % 2u;
        unsigned int i = 0u;
        for (; (i + oddx) < nxtop; i += 2u)
        {
            unsigned long long s00 = (unsigned long long)i * ny;
            unsigned long long s10 = s00 + ny;
            unsigned int j = 0u;
            for (; (j + oddy) < nytop; j += 2u)
            {
                const long long h0 = (a[s10 + 1] + a[s10] + a[s00 + 1] + a[s00]) >> shift;
                const long long hx = (a[s10 + 1] + a[s10] - a[s00 + 1] - a[s00]) >> shift;
                const long long hy = (a[s10 + 1] - a[s10] + a[s00 + 1] - a[s00]) >> shift;
                const long long hc = (a[s10 + 1] - a[s10] - a[s00 + 1] + a[s00]) >> shift;
                a[s10 + 1] = hc;
                a[s10] = hc_rounded(hx, prnd, 0LL, mask);
                a[s00 + 1] = hc_rounded(hy, prnd, 0LL, mask);
                a[s00] = hc_rounded(h0, prnd2, nrnd2, mask2);
                s00 += 2ULL;
                s10 += 2ULL;
            }
            if (oddy != 0u)
            {
                const long long h0 = (a[s10] + a[s00]) << (1u - shift);
                const long long hx = (a[s10] - a[s00]) << (1u - shift);
                a[s10] = hc_rounded(hx, prnd, 0LL, mask);
                a[s00] = hc_rounded(h0, prnd2, nrnd2, mask2);
            }
        }
        if (oddx != 0u)
        {
            unsigned long long s00 = (unsigned long long)i * ny;
            unsigned int j = 0u;
            for (; (j + oddy) < nytop; j += 2u)
            {
                const long long h0 = (a[s00 + 1] + a[s00]) << (1u - shift);
                const long long hy = (a[s00 + 1] - a[s00]) << (1u - shift);
                a[s00 + 1] = hc_rounded(hy, prnd, 0LL, mask);
                a[s00] = hc_rounded(h0, prnd2, nrnd2, mask2);
                s00 += 2ULL;
            }
            if (oddy != 0u)
            {
                const long long h0 = a[s00] << (2u - shift);
                a[s00] = hc_rounded(h0, prnd2, nrnd2, mask2);
            }
        }
        for (unsigned int row = 0u; row < nxtop; row += 1u)
        {
            hc_shuffle(a + ((unsigned long long)ny * row), nytop, 1u, tmp);
        }
        for (unsigned int column = 0u; column < nytop; column += 1u)
        {
            hc_shuffle(a + column, nxtop, ny, tmp);
        }
        nxtop = (nxtop + 1u) >> 1u;
        nytop = (nytop + 1u) >> 1u;
        shift = 1u;
        mask = mask2;
        prnd = prnd2;
        mask2 = mask2 << 1;
        prnd2 = prnd2 << 1;
        nrnd2 = prnd2 - 1LL;
    }
}

static long long hc_min(long long left, long long right)
{
    return (left < right) ? left : right;
}

static long long hc_max(long long left, long long right)
{
    return (left > right) ? left : right;
}

// the coefficients of a quantized transform moved toward the values that interpolate their neighbors. The move is
// at most half the scale, as the decoder does under SMOOTH
static void hc_smooth(long long *a, unsigned int nxtop, unsigned int nytop, unsigned int ny, int scale)
{
    const long long smax = (long long)(scale >> 1);
    if (smax <= 0LL)
    {
        return;
    }
    const unsigned long long ny2 = (unsigned long long)ny << 1u;
    for (unsigned int i = 2u; (i + 2u) < nxtop; i += 2u)
    {
        unsigned long long s00 = (unsigned long long)ny * i;
        unsigned long long s10 = s00 + ny;
        for (unsigned int j = 0u; j < nytop; j += 2u)
        {
            const long long hm = a[s00 - ny2];
            const long long h0 = a[s00];
            const long long hp = a[s00 + ny2];
            long long diff = hp - hm;
            const long long dmax = hc_max(hc_min(hp - h0, h0 - hm), 0LL) << 2;
            const long long dmin = hc_min(hc_max(hp - h0, h0 - hm), 0LL) << 2;
            if (dmin < dmax)
            {
                diff = hc_max(hc_min(diff, dmax), dmin);
                long long s = diff - (a[s10] << 3);
                s = (s >= 0LL) ? (s >> 3) : ((s + 7LL) >> 3);
                s = hc_max(hc_min(s, smax), -smax);
                a[s10] = a[s10] + s;
            }
            s00 += 2ULL;
            s10 += 2ULL;
        }
    }
    for (unsigned int i = 0u; i < nxtop; i += 2u)
    {
        unsigned long long s00 = ((unsigned long long)ny * i) + 2ULL;
        for (unsigned int j = 2u; (j + 2u) < nytop; j += 2u)
        {
            const long long hm = a[s00 - 2];
            const long long h0 = a[s00];
            const long long hp = a[s00 + 2];
            long long diff = hp - hm;
            const long long dmax = hc_max(hc_min(hp - h0, h0 - hm), 0LL) << 2;
            const long long dmin = hc_min(hc_max(hp - h0, h0 - hm), 0LL) << 2;
            if (dmin < dmax)
            {
                diff = hc_max(hc_min(diff, dmax), dmin);
                long long s = diff - (a[s00 + 1] << 3);
                s = (s >= 0LL) ? (s >> 3) : ((s + 7LL) >> 3);
                s = hc_max(hc_min(s, smax), -smax);
                a[s00 + 1] = a[s00 + 1] + s;
            }
            s00 += 2ULL;
        }
    }
    for (unsigned int i = 2u; (i + 2u) < nxtop; i += 2u)
    {
        unsigned long long s00 = ((unsigned long long)ny * i) + 2ULL;
        unsigned long long s10 = s00 + ny;
        for (unsigned int j = 2u; (j + 2u) < nytop; j += 2u)
        {
            const long long hmm = a[s00 - ny2 - 2];
            const long long hpm = a[s00 + ny2 - 2];
            const long long hmp = a[s00 - ny2 + 2];
            const long long hpp = a[s00 + ny2 + 2];
            const long long h0 = a[s00];
            long long diff = hpp + hmm - hmp - hpm;
            const long long hx2 = a[s10] << 1;
            const long long hy2 = a[s00 + 1] << 1;
            long long m1 = hc_min(hc_max(hpp - h0, 0LL) - hx2 - hy2, hc_max(h0 - hpm, 0LL) + hx2 - hy2);
            long long m2 = hc_min(hc_max(h0 - hmp, 0LL) - hx2 + hy2, hc_max(hmm - h0, 0LL) + hx2 + hy2);
            const long long dmax = hc_min(m1, m2) << 4;
            m1 = hc_max(hc_min(hpp - h0, 0LL) - hx2 - hy2, hc_min(h0 - hpm, 0LL) + hx2 - hy2);
            m2 = hc_max(hc_min(h0 - hmp, 0LL) - hx2 + hy2, hc_min(hmm - h0, 0LL) + hx2 + hy2);
            const long long dmin = hc_max(m1, m2) << 4;
            if (dmin < dmax)
            {
                diff = hc_max(hc_min(diff, dmax), dmin);
                long long s = diff - (a[s10 + 1] << 6);
                s = (s >= 0LL) ? (s >> 6) : ((s + 63LL) >> 6);
                s = hc_max(hc_min(s, smax), -smax);
                a[s10 + 1] = a[s10 + 1] + s;
            }
            s00 += 2ULL;
            s10 += 2ULL;
        }
    }
}

// the inverse H-transform in place, the low bits each coefficient dropped put back from the parity of the others
// so that the inversion is exact
static void hc_inverse(long long *a, unsigned int nx, unsigned int ny, int smooth, int scale, long long *tmp)
{
    const unsigned int log2n = hc_log2_ceiling((nx > ny) ? nx : ny);
    if (log2n == 0u)
    {
        return;
    }
    unsigned int shift = 1u;
    long long bit0 = 1LL << (log2n - 1u);
    long long bit1 = bit0 << 1;
    long long bit2 = bit0 << 2;
    long long mask0 = -bit0;
    long long mask1 = mask0 << 1;
    long long mask2 = mask0 << 2;
    long long prnd0 = bit0 >> 1;
    long long prnd1 = bit1 >> 1;
    long long prnd2 = bit2 >> 1;
    long long nrnd0 = prnd0 - 1LL;
    long long nrnd1 = prnd1 - 1LL;
    long long nrnd2 = prnd2 - 1LL;
    a[0] = hc_rounded(a[0], prnd2, nrnd2, mask2);
    unsigned int nxtop = 1u;
    unsigned int nytop = 1u;
    unsigned int nxf = nx;
    unsigned int nyf = ny;
    unsigned int c = 1u << log2n;
    for (unsigned int k = log2n; k > 0u; k -= 1u)
    {
        c = c >> 1u;
        nxtop = nxtop << 1u;
        nytop = nytop << 1u;
        if (nxf <= c)
        {
            nxtop -= 1u;
        }
        else
        {
            nxf -= c;
        }
        if (nyf <= c)
        {
            nytop -= 1u;
        }
        else
        {
            nyf -= c;
        }
        if (k == 1u)
        {
            nrnd0 = 0LL;
            shift = 2u;
        }
        for (unsigned int row = 0u; row < nxtop; row += 1u)
        {
            hc_unshuffle(a + ((unsigned long long)ny * row), nytop, 1u, tmp);
        }
        for (unsigned int column = 0u; column < nytop; column += 1u)
        {
            hc_unshuffle(a + column, nxtop, ny, tmp);
        }
        if (smooth != 0)
        {
            hc_smooth(a, nxtop, nytop, ny, scale);
        }
        const unsigned int oddx = nxtop % 2u;
        const unsigned int oddy = nytop % 2u;
        unsigned int i = 0u;
        for (; (i + oddx) < nxtop; i += 2u)
        {
            unsigned long long s00 = (unsigned long long)ny * i;
            unsigned long long s10 = s00 + ny;
            unsigned int j = 0u;
            for (; (j + oddy) < nytop; j += 2u)
            {
                long long h0 = a[s00];
                long long hx = a[s10];
                long long hy = a[s00 + 1];
                long long hc = a[s10 + 1];
                hx = hc_rounded(hx, prnd1, nrnd1, mask1);
                hy = hc_rounded(hy, prnd1, nrnd1, mask1);
                hc = hc_rounded(hc, prnd0, nrnd0, mask0);
                const long long lowbit0 = hc & bit0;
                hx = (hx >= 0LL) ? (hx - lowbit0) : (hx + lowbit0);
                hy = (hy >= 0LL) ? (hy - lowbit0) : (hy + lowbit0);
                const long long lowbit1 = (hc ^ hx ^ hy) & bit1;
                h0 = (h0 >= 0LL) ? (h0 + lowbit0 - lowbit1)
                                 : (h0 + ((lowbit0 == 0LL) ? lowbit1 : (lowbit0 - lowbit1)));
                a[s10 + 1] = (h0 + hx + hy + hc) >> shift;
                a[s10] = (h0 + hx - hy - hc) >> shift;
                a[s00 + 1] = (h0 - hx + hy - hc) >> shift;
                a[s00] = (h0 - hx - hy + hc) >> shift;
                s00 += 2ULL;
                s10 += 2ULL;
            }
            if (oddy != 0u)
            {
                long long h0 = a[s00];
                long long hx = a[s10];
                hx = hc_rounded(hx, prnd1, nrnd1, mask1);
                const long long lowbit1 = hx & bit1;
                h0 = (h0 >= 0LL) ? (h0 - lowbit1) : (h0 + lowbit1);
                a[s10] = (h0 + hx) >> shift;
                a[s00] = (h0 - hx) >> shift;
            }
        }
        if (oddx != 0u)
        {
            unsigned long long s00 = (unsigned long long)ny * i;
            unsigned int j = 0u;
            for (; (j + oddy) < nytop; j += 2u)
            {
                long long h0 = a[s00];
                long long hy = a[s00 + 1];
                hy = hc_rounded(hy, prnd1, nrnd1, mask1);
                const long long lowbit1 = hy & bit1;
                h0 = (h0 >= 0LL) ? (h0 - lowbit1) : (h0 + lowbit1);
                a[s00 + 1] = (h0 + hy) >> shift;
                a[s00] = (h0 - hy) >> shift;
                s00 += 2ULL;
            }
            if (oddy != 0u)
            {
                a[s00] = a[s00] >> shift;
            }
        }
        bit2 = bit1;
        bit1 = bit0;
        bit0 = bit0 >> 1;
        mask1 = mask0;
        mask0 = mask0 >> 1;
        prnd1 = prnd0;
        prnd0 = prnd0 >> 1;
        nrnd1 = nrnd0;
        nrnd0 = prnd0 - 1LL;
    }
}

static void hc_digitize(long long *a, unsigned long long count, int scale)
{
    if (scale <= 1)
    {
        return;
    }
    const long long d = (long long)((scale + 1) / 2 - 1);
    const long long divisor = (long long)scale;
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        a[at] = ((a[at] > 0LL) ? (a[at] + d) : (a[at] - d)) / divisor;
    }
}

static void hc_undigitize(long long *a, unsigned long long count, int scale)
{
    if (scale <= 1)
    {
        return;
    }
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        a[at] = a[at] * (long long)scale;
    }
}

// Bit `bit` of each 2 by 2 block of a[nx][ny], row stride n, as one nybble. The top bit of the nybble comes from
// a[i][j], then a[i][j+1], a[i+1][j] and a[i+1][j+1]
static void hc_plane_nybbles(const long long *a, unsigned int n, unsigned int nx, unsigned int ny, unsigned char *b,
                             unsigned int bit)
{
    const long long b0 = 1LL << bit;
    const long long b1 = b0 << 1;
    const long long b2 = b0 << 2;
    const long long b3 = b0 << 3;
    unsigned long long k = 0ULL;
    unsigned int i = 0u;
    for (; (i + 1u) < nx; i += 2u)
    {
        unsigned long long s00 = (unsigned long long)n * i;
        unsigned long long s10 = s00 + n;
        unsigned int j = 0u;
        for (; (j + 1u) < ny; j += 2u)
        {
            b[k] = (unsigned char)(((a[s10 + 1] & b0) | ((a[s10] << 1) & b1) | ((a[s00 + 1] << 2) & b2) |
                                    ((a[s00] << 3) & b3)) >>
                                   bit);
            k += 1ULL;
            s00 += 2ULL;
            s10 += 2ULL;
        }
        if (j < ny)
        {
            b[k] = (unsigned char)((((a[s10] << 1) & b1) | ((a[s00] << 3) & b3)) >> bit);
            k += 1ULL;
        }
    }
    if (i < nx)
    {
        unsigned long long s00 = (unsigned long long)n * i;
        unsigned int j = 0u;
        for (; (j + 1u) < ny; j += 2u)
        {
            b[k] = (unsigned char)((((a[s00 + 1] << 2) & b2) | ((a[s00] << 3) & b3)) >> bit);
            k += 1ULL;
            s00 += 2ULL;
        }
        if (j < ny)
        {
            b[k] = (unsigned char)(((a[s00] << 3) & b3) >> bit);
            k += 1ULL;
        }
    }
}

// one quadtree reduction of the nybbles a[nx][ny], row stride n, in place. The result is a nybble per 2 by 2 block,
// each bit whether the block's nybble is other than 0
static void hc_reduce(unsigned char *a, unsigned int n, unsigned int nx, unsigned int ny)
{
    unsigned long long k = 0ULL;
    unsigned int i = 0u;
    for (; (i + 1u) < nx; i += 2u)
    {
        unsigned long long s00 = (unsigned long long)n * i;
        unsigned long long s10 = s00 + n;
        unsigned int j = 0u;
        for (; (j + 1u) < ny; j += 2u)
        {
            a[k] = (unsigned char)((a[s10 + 1] != 0u) | ((a[s10] != 0u) << 1u) | ((a[s00 + 1] != 0u) << 2u) |
                                   ((a[s00] != 0u) << 3u));
            k += 1ULL;
            s00 += 2ULL;
            s10 += 2ULL;
        }
        if (j < ny)
        {
            a[k] = (unsigned char)(((a[s10] != 0u) << 1u) | ((a[s00] != 0u) << 3u));
            k += 1ULL;
        }
    }
    if (i < nx)
    {
        unsigned long long s00 = (unsigned long long)n * i;
        unsigned int j = 0u;
        for (; (j + 1u) < ny; j += 2u)
        {
            a[k] = (unsigned char)(((a[s00 + 1] != 0u) << 2u) | ((a[s00] != 0u) << 3u));
            k += 1ULL;
            s00 += 2ULL;
        }
        if (j < ny)
        {
            a[k] = (unsigned char)((a[s00] != 0u) << 3u);
            k += 1ULL;
        }
    }
}

// The codes of the nonzero nybbles gathered least significant bit first into bytes of `buffer`, which go out in
// reverse. 1 where the buffer fills, which means the quadtree would grow the plane: it then goes out direct
static unsigned int hc_gather(const unsigned char *a, unsigned long long n, unsigned char *buffer,
                              unsigned long long *b, unsigned long long bmax, HcGather *gather)
{
    for (unsigned long long i = 0ULL; i < n; i += 1ULL)
    {
        if (a[i] != 0u)
        {
            gather->held |= hc_code[a[i]] << gather->bits;
            gather->bits += hc_code_bits[a[i]];
            if (gather->bits >= 8u)
            {
                buffer[*b] = (unsigned char)(gather->held & 0xFFu);
                *b += 1ULL;
                if (*b >= bmax)
                {
                    return 1u;
                }
                gather->held >>= 8u;
                gather->bits -= 8u;
            }
        }
    }
    return 0u;
}

static void hc_plane_direct(HcWriter *writer, const long long *a, unsigned int n, unsigned int nqx,
                            unsigned int nqy, unsigned char *scratch, unsigned int bit)
{
    hc_bits(writer, 0u, 4u);
    hc_plane_nybbles(a, n, nqx, nqy, scratch, bit);
    const unsigned long long count = (unsigned long long)((nqx + 1u) / 2u) * ((nqy + 1u) / 2u);
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        hc_bits(writer, scratch[at], 4u);
    }
}

// the bit planes of one quadrant a[nqx][nqy], row stride n, from the top plane down, each as a quadtree or direct
static void hc_quadrant_encode(HcWriter *writer, const long long *a, unsigned int n, unsigned int nqx,
                               unsigned int nqy, unsigned int nbitplanes, HcompressWork *work)
{
    const unsigned int log2n = hc_log2_ceiling((nqx > nqy) ? nqx : nqy);
    const unsigned long long nqx2 = (nqx + 1u) / 2u;
    const unsigned long long nqy2 = (nqy + 1u) / 2u;
    const unsigned long long bmax = ((nqx2 * nqy2) + 1ULL) / 2ULL;
    unsigned char *const scratch = work->nybbles;
    unsigned char *const buffer = work->codes;
    for (unsigned int plane = nbitplanes; plane > 0u; plane -= 1u)
    {
        const unsigned int bit = plane - 1u;
        unsigned long long b = 0ULL;
        HcGather gather = {0u, 0u};
        hc_plane_nybbles(a, n, nqx, nqy, scratch, bit);
        unsigned int nx = (nqx + 1u) >> 1u;
        unsigned int ny = (nqy + 1u) >> 1u;
        unsigned int direct = hc_gather(scratch, (unsigned long long)nx * ny, buffer, &b, bmax, &gather);
        for (unsigned int k = 1u; (direct == 0u) && (k < log2n); k += 1u)
        {
            hc_reduce(scratch, ny, nx, ny);
            nx = (nx + 1u) >> 1u;
            ny = (ny + 1u) >> 1u;
            direct = hc_gather(scratch, (unsigned long long)nx * ny, buffer, &b, bmax, &gather);
        }
        if (direct != 0u)
        {
            hc_plane_direct(writer, a, n, nqx, nqy, scratch, bit);
            continue;
        }
        hc_bits(writer, 0xFu, 4u);
        if (b == 0ULL)
        {
            if (gather.bits > 0u)
            {
                hc_bits(writer, gather.held & ((1u << gather.bits) - 1u), gather.bits);
            }
            else
            {
                hc_bits(writer, hc_code[0], hc_code_bits[0]);
            }
            continue;
        }
        if (gather.bits > 0u)
        {
            hc_bits(writer, gather.held & ((1u << gather.bits) - 1u), gather.bits);
        }
        for (unsigned long long i = b; i > 0ULL; i -= 1ULL)
        {
            hc_bits(writer, buffer[i - 1ULL], 8u);
        }
    }
}

long long hcompress_encode(const int *values, unsigned int rows, unsigned int columns, int scale,
                           HcompressWork *work, unsigned char *out, unsigned long long capacity)
{
    const unsigned long long nel = (unsigned long long)rows * columns;
    if ((rows == 0u) || (columns == 0u) || (nel > work->pixels) || (nel > 0x7FFFFFFFULL))
    {
        return -1LL;
    }
    long long *const a = work->coefficients;
    for (unsigned long long at = 0ULL; at < nel; at += 1ULL)
    {
        a[at] = (long long)values[at];
    }
    hc_transform(a, rows, columns, work->line);
    hc_digitize(a, nel, scale);
    HcWriter writer = {out, capacity, 0ULL, 0u, 0u, 0u};
    hc_byte(&writer, HC_MAGIC_0);
    hc_byte(&writer, HC_MAGIC_1);
    hc_int32(&writer, (long long)rows);
    hc_int32(&writer, (long long)columns);
    hc_int32(&writer, (long long)scale);
    hc_int64(&writer, a[0]);
    a[0] = 0LL;
    // the signs, one bit per nonzero coefficient, go after the planes; the coefficients code as magnitudes
    unsigned char *const signs = work->signs;
    unsigned long long nsign = 0ULL;
    unsigned int bits_to_go = 8u;
    signs[0] = 0u;
    for (unsigned long long at = 0ULL; at < nel; at += 1ULL)
    {
        if (a[at] > 0LL)
        {
            signs[nsign] = (unsigned char)(signs[nsign] << 1u);
            bits_to_go -= 1u;
        }
        else if (a[at] < 0LL)
        {
            signs[nsign] = (unsigned char)((signs[nsign] << 1u) | 1u);
            bits_to_go -= 1u;
            a[at] = -a[at];
        }
        if (bits_to_go == 0u)
        {
            bits_to_go = 8u;
            nsign += 1ULL;
            signs[nsign] = 0u;
        }
    }
    if (bits_to_go != 8u)
    {
        signs[nsign] = (unsigned char)(signs[nsign] << bits_to_go);
        nsign += 1ULL;
    }
    // the planes each quadrant needs: the low frequency quadrant, the two mixed ones together, and the high one
    long long vmax[3] = {0LL, 0LL, 0LL};
    const unsigned int nx2 = (rows + 1u) / 2u;
    const unsigned int ny2 = (columns + 1u) / 2u;
    unsigned int j = 0u;
    unsigned int k = 0u;
    for (unsigned long long at = 0ULL; at < nel; at += 1ULL)
    {
        const unsigned int q = ((j >= ny2) ? 1u : 0u) + ((k >= nx2) ? 1u : 0u);
        vmax[q] = (vmax[q] < a[at]) ? a[at] : vmax[q];
        j += 1u;
        if (j >= columns)
        {
            j = 0u;
            k += 1u;
        }
    }
    unsigned int nbitplanes[3];
    for (unsigned int q = 0u; q < 3u; q += 1u)
    {
        nbitplanes[q] = 0u;
        for (long long most = vmax[q]; most > 0LL; most >>= 1)
        {
            nbitplanes[q] += 1u;
        }
        hc_byte(&writer, nbitplanes[q]);
    }
    hc_quadrant_encode(&writer, a, columns, nx2, ny2, nbitplanes[0], work);
    hc_quadrant_encode(&writer, a + ny2, columns, nx2, columns / 2u, nbitplanes[1], work);
    hc_quadrant_encode(&writer, a + ((unsigned long long)columns * nx2), columns, rows / 2u, ny2, nbitplanes[1],
                       work);
    hc_quadrant_encode(&writer, a + ((unsigned long long)columns * nx2) + ny2, columns, rows / 2u, columns / 2u,
                       nbitplanes[2], work);
    hc_bits(&writer, 0u, 4u);
    hc_flush(&writer);
    for (unsigned long long at = 0ULL; at < nsign; at += 1ULL)
    {
        hc_byte(&writer, signs[at]);
    }
    return (writer.overflow != 0u) ? -1LL : (long long)writer.written;
}

// the nybbles a[(nx+1)/2][(ny+1)/2] spread to b[nx][ny], row stride n, each to its 2 by 2 block of bits. The copy
// runs from the end because a and b may be one array
static void hc_expand_nybbles(const unsigned char *a, unsigned int nx, unsigned int ny, unsigned char *b,
                              unsigned int n)
{
    const unsigned int nx2 = (nx + 1u) / 2u;
    const unsigned int ny2 = (ny + 1u) / 2u;
    unsigned long long k = ((unsigned long long)ny2 * (nx2 - 1u)) + ny2 - 1ULL;
    for (unsigned int i = nx2; i > 0u; i -= 1u)
    {
        unsigned long long s00 = 2ULL * (((unsigned long long)n * (i - 1u)) + ny2 - 1ULL);
        for (unsigned int j = ny2; j > 0u; j -= 1u)
        {
            b[s00] = a[k];
            k -= 1ULL;
            s00 -= 2ULL;
        }
    }
    unsigned int i = 0u;
    for (; (i + 1u) < nx; i += 2u)
    {
        unsigned long long s00 = (unsigned long long)n * i;
        unsigned long long s10 = s00 + n;
        unsigned int j = 0u;
        for (; (j + 1u) < ny; j += 2u)
        {
            const unsigned int nybble = b[s00];
            b[s10 + 1] = (unsigned char)(nybble & 1u);
            b[s10] = (unsigned char)((nybble >> 1u) & 1u);
            b[s00 + 1] = (unsigned char)((nybble >> 2u) & 1u);
            b[s00] = (unsigned char)((nybble >> 3u) & 1u);
            s00 += 2ULL;
            s10 += 2ULL;
        }
        if (j < ny)
        {
            const unsigned int nybble = b[s00];
            b[s10] = (unsigned char)((nybble >> 1u) & 1u);
            b[s00] = (unsigned char)((nybble >> 3u) & 1u);
        }
    }
    if (i < nx)
    {
        unsigned long long s00 = (unsigned long long)n * i;
        unsigned int j = 0u;
        for (; (j + 1u) < ny; j += 2u)
        {
            const unsigned int nybble = b[s00];
            b[s00 + 1] = (unsigned char)((nybble >> 2u) & 1u);
            b[s00] = (unsigned char)((nybble >> 3u) & 1u);
            s00 += 2ULL;
        }
        if (j < ny)
        {
            b[s00] = (unsigned char)((b[s00] >> 3u) & 1u);
        }
    }
}

// the nybbles a[(nx+1)/2][(ny+1)/2] set into bit `bit` of b[nx][ny], row stride n
static void hc_insert_plane(const unsigned char *a, unsigned int nx, unsigned int ny, long long *b, unsigned int n,
                            unsigned int bit)
{
    const long long plane = 1LL << bit;
    unsigned long long k = 0ULL;
    unsigned int i = 0u;
    for (; (i + 1u) < nx; i += 2u)
    {
        unsigned long long s00 = (unsigned long long)n * i;
        unsigned int j = 0u;
        for (; (j + 1u) < ny; j += 2u)
        {
            const unsigned int nybble = a[k];
            b[s00 + n + 1] |= ((nybble & 1u) != 0u) ? plane : 0LL;
            b[s00 + n] |= ((nybble & 2u) != 0u) ? plane : 0LL;
            b[s00 + 1] |= ((nybble & 4u) != 0u) ? plane : 0LL;
            b[s00] |= ((nybble & 8u) != 0u) ? plane : 0LL;
            s00 += 2ULL;
            k += 1ULL;
        }
        if (j < ny)
        {
            const unsigned int nybble = a[k];
            b[s00 + n] |= ((nybble & 2u) != 0u) ? plane : 0LL;
            b[s00] |= ((nybble & 8u) != 0u) ? plane : 0LL;
            k += 1ULL;
        }
    }
    if (i < nx)
    {
        unsigned long long s00 = (unsigned long long)n * i;
        unsigned int j = 0u;
        for (; (j + 1u) < ny; j += 2u)
        {
            const unsigned int nybble = a[k];
            b[s00 + 1] |= ((nybble & 4u) != 0u) ? plane : 0LL;
            b[s00] |= ((nybble & 8u) != 0u) ? plane : 0LL;
            s00 += 2ULL;
            k += 1ULL;
        }
        if (j < ny)
        {
            b[s00] |= ((a[k] & 8u) != 0u) ? plane : 0LL;
            k += 1ULL;
        }
    }
}

static unsigned int hc_quadrant_decode(HcReader *reader, long long *a, unsigned int n, unsigned int nqx,
                                       unsigned int nqy, unsigned int nbitplanes, unsigned char *scratch)
{
    const unsigned int log2n = hc_log2_ceiling((nqx > nqy) ? nqx : nqy);
    const unsigned long long nqx2 = (nqx + 1u) / 2u;
    const unsigned long long nqy2 = (nqy + 1u) / 2u;
    for (unsigned int plane = nbitplanes; (reader->short_read == 0u) && (plane > 0u); plane -= 1u)
    {
        const unsigned int bit = plane - 1u;
        const unsigned int kind = hc_read_bits(reader, 4u);
        if (kind == 0u)
        {
            for (unsigned long long at = 0ULL; at < (nqx2 * nqy2); at += 1ULL)
            {
                scratch[at] = (unsigned char)hc_read_bits(reader, 4u);
            }
            hc_insert_plane(scratch, nqx, nqy, a, n, bit);
            continue;
        }
        if (kind != 0xFu)
        {
            return 0u;
        }
        scratch[0] = (unsigned char)hc_read_huffman(reader);
        unsigned int nx = 1u;
        unsigned int ny = 1u;
        unsigned int nfx = nqx;
        unsigned int nfy = nqy;
        unsigned int c = 1u << log2n;
        for (unsigned int k = 1u; k < log2n; k += 1u)
        {
            c = c >> 1u;
            nx = nx << 1u;
            ny = ny << 1u;
            if (nfx <= c)
            {
                nx -= 1u;
            }
            else
            {
                nfx -= c;
            }
            if (nfy <= c)
            {
                ny -= 1u;
            }
            else
            {
                nfy -= c;
            }
            hc_expand_nybbles(scratch, nx, ny, scratch, ny);
            for (unsigned long long i = (unsigned long long)nx * ny; i > 0ULL; i -= 1ULL)
            {
                if (scratch[i - 1ULL] != 0u)
                {
                    scratch[i - 1ULL] = (unsigned char)hc_read_huffman(reader);
                }
            }
        }
        hc_insert_plane(scratch, nqx, nqy, a, n, bit);
    }
    return (reader->short_read == 0u) ? 1u : 0u;
}

int hcompress_decode(const unsigned char *in, unsigned long long in_bytes, int smooth, HcompressWork *work,
                     int *values, unsigned long long count, unsigned int *rows, unsigned int *columns, int *scale)
{
    HcReader reader = {in, in_bytes, 0ULL, 0u, 0u, 0u};
    if ((hc_read_byte(&reader) != HC_MAGIC_0) || (hc_read_byte(&reader) != HC_MAGIC_1))
    {
        return 0;
    }
    const long long nx = hc_read_int32(&reader);
    const long long ny = hc_read_int32(&reader);
    const long long given_scale = hc_read_int32(&reader);
    if ((nx <= 0LL) || (ny <= 0LL) || (nx > 0x7FFFFFFFLL) || (ny > 0x7FFFFFFFLL) ||
        ((unsigned long long)nx * (unsigned long long)ny != count) || (count > work->pixels))
    {
        return 0;
    }
    const long long sum = hc_read_int64(&reader);
    unsigned int nbitplanes[3];
    for (unsigned int q = 0u; q < 3u; q += 1u)
    {
        nbitplanes[q] = hc_read_byte(&reader);
    }
    if (reader.short_read != 0u)
    {
        return 0;
    }
    long long *const a = work->coefficients;
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        a[at] = 0LL;
    }
    const unsigned int rows_in = (unsigned int)nx;
    const unsigned int columns_in = (unsigned int)ny;
    const unsigned int nx2 = (rows_in + 1u) / 2u;
    const unsigned int ny2 = (columns_in + 1u) / 2u;
    unsigned char *const scratch = work->nybbles;
    if (!hc_quadrant_decode(&reader, a, columns_in, nx2, ny2, nbitplanes[0], scratch) ||
        !hc_quadrant_decode(&reader, a + ny2, columns_in, nx2, columns_in / 2u, nbitplanes[1], scratch) ||
        !hc_quadrant_decode(&reader, a + ((unsigned long long)columns_in * nx2), columns_in, rows_in / 2u, ny2,
                            nbitplanes[1], scratch) ||
        !hc_quadrant_decode(&reader, a + ((unsigned long long)columns_in * nx2) + ny2, columns_in, rows_in / 2u,
                            columns_in / 2u, nbitplanes[2], scratch))
    {
        return 0;
    }
    // the planes end in a zero nybble, and the signs start at the next byte
    if ((hc_read_bits(&reader, 4u) != 0u) || (reader.short_read != 0u))
    {
        return 0;
    }
    reader.bits = 0u;
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        if ((a[at] != 0LL) && (hc_read_bits(&reader, 1u) != 0u))
        {
            a[at] = -a[at];
        }
    }
    if (reader.short_read != 0u)
    {
        return 0;
    }
    a[0] = sum;
    const int scale_in = (int)given_scale;
    hc_undigitize(a, count, scale_in);
    hc_inverse(a, rows_in, columns_in, smooth, scale_in, work->line);
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        values[at] = (int)a[at];
    }
    *rows = rows_in;
    *columns = columns_in;
    *scale = scale_in;
    return 1;
}
