// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rice.c: the FITS Rice stream, written and read as cfitsio writes and reads it
#include "rice.h"

#include "memoria_operor/memoria_operor.h"

typedef struct
{
    unsigned char *out;
    unsigned long long capacity;
    unsigned long long written;
    // bits not yet in a byte, the most recent lowest
    unsigned long long held;
    unsigned int held_count;
    unsigned int overflow;
} RiceWriter;

typedef struct
{
    const unsigned char *in;
    unsigned long long in_bytes;
    unsigned long long at;
    unsigned int short_stream;
} RiceReader;

// the split goes out in `fs_bits` bits, and a split of `fs_max` or more means the differences go in whole
static unsigned int rice_fs_bits(unsigned int width)
{
    return (width == 1u) ? 3u : ((width == 2u) ? 4u : 5u);
}

static unsigned int rice_fs_max(unsigned int width)
{
    return (width == 1u) ? 6u : ((width == 2u) ? 14u : 25u);
}

static unsigned int rice_taken(unsigned int width, unsigned int block)
{
    return (((width == 1u) || (width == 2u) || (width == 4u)) && (block >= 1u) && (block <= RICE_BLOCK_MAX)) ? 1u
                                                                                                             : 0u;
}

static void rice_byte_out(RiceWriter *writer, unsigned char byte)
{
    if (writer->written < writer->capacity)
    {
        writer->out[writer->written] = byte;
    }
    else
    {
        writer->overflow = 1u;
    }
    writer->written += 1ULL;
}

// the low `count` bits of `value`, the most significant first. `count` is at most 32
static void rice_bits_out(RiceWriter *writer, unsigned long long value, unsigned int count)
{
    writer->held = (writer->held << count) | (value & ((count == 64u) ? ~0ULL : ((1ULL << count) - 1ULL)));
    writer->held_count += count;
    while (writer->held_count >= 8u)
    {
        writer->held_count -= 8u;
        rice_byte_out(writer, (unsigned char)((writer->held >> writer->held_count) & 0xFFULL));
    }
    writer->held &= (writer->held_count == 0u) ? 0ULL : ((1ULL << writer->held_count) - 1ULL);
}

static void rice_zeros_out(RiceWriter *writer, unsigned long long count)
{
    while (count > 32ULL)
    {
        rice_bits_out(writer, 0ULL, 32u);
        count -= 32ULL;
    }
    rice_bits_out(writer, 0ULL, (unsigned int)count);
}

// the last bits go out in a byte padded with zeros below them (done_outputing_bits)
static void rice_flush(RiceWriter *writer)
{
    if (writer->held_count != 0u)
    {
        rice_bits_out(writer, 0ULL, 8u - writer->held_count);
    }
}

// The difference of two integers at the width, as two's complement of the width, mapped to a non-negative value.
// The map is twice the difference, or twice its magnitude less one below zero. cfitsio takes the difference in a
// C integer of the width. It wraps there
static unsigned long long rice_mapped(int next, int last, unsigned int width)
{
    const unsigned long long mask = (width == 1u) ? 0xFFULL : ((width == 2u) ? 0xFFFFULL : 0xFFFFFFFFULL);
    const unsigned long long top = (width == 1u) ? 0x80ULL : ((width == 2u) ? 0x8000ULL : 0x80000000ULL);
    const unsigned long long difference = ((unsigned long long)(unsigned int)next - (unsigned long long)(unsigned int)last) & mask;
    // the shifted difference stays within the width's bits for the int case, since cfitsio takes ~(x << 1) in 32 bits
    const unsigned long long doubled = (difference << 1u) & mask;
    return ((difference & top) != 0ULL) ? (~doubled & mask) : doubled;
}

long long rice_encode(const int *values, unsigned long long count, unsigned int width, unsigned int block,
                      unsigned char *out, unsigned long long capacity)
{
    if (!rice_taken(width, block) || (count == 0ULL) || (values == NULL) || (out == NULL))
    {
        return -1LL;
    }
    const unsigned int fs_bits = rice_fs_bits(width);
    const unsigned int fs_max = rice_fs_max(width);
    const unsigned int direct_bits = 1u << fs_bits;
    const unsigned long long psum_mask = (width == 1u) ? 0xFFULL : ((width == 2u) ? 0xFFFFULL : 0xFFFFFFFFULL);
    RiceWriter writer = {out, capacity, 0ULL, 0ULL, 0u, 0u};
    rice_bits_out(&writer, (unsigned long long)(unsigned int)values[0], 8u * width);
    int last = values[0];
    unsigned long long mapped[RICE_BLOCK_MAX];
    for (unsigned long long first = 0ULL; first < count; first += block)
    {
        const unsigned int this_block = (unsigned int)(((count - first) < block) ? (count - first) : block);
        unsigned long long sum = 0ULL;
        for (unsigned int at = 0u; at < this_block; at += 1u)
        {
            const int next = values[first + at];
            mapped[at] = rice_mapped(next, last, width);
            sum += mapped[at];
            last = next;
        }
        // cfitsio takes (sum - block/2 - 1) / block in a double and truncates it. The sum of at most 64 values of
        // 32 bits is exact in a double, and the quotient's fraction is a multiple of 1/block. The truncation is
        // therefore the integer division. Below zero the quotient is 0
        const unsigned long long less = (unsigned long long)(this_block / 2u) + 1ULL;
        const unsigned long long quotient = (sum < less) ? 0ULL : ((sum - less) / this_block);
        unsigned long long psum = (quotient & psum_mask) >> 1u;
        unsigned int fs = 0u;
        while (psum > 0ULL)
        {
            fs += 1u;
            psum >>= 1u;
        }
        if (fs >= fs_max)
        {
            // too much entropy for a split: the differences go in whole
            rice_bits_out(&writer, (unsigned long long)fs_max + 1ULL, fs_bits);
            for (unsigned int at = 0u; at < this_block; at += 1u)
            {
                rice_bits_out(&writer, mapped[at], direct_bits);
            }
        }
        else if ((fs == 0u) && (sum == 0ULL))
        {
            // a block of no change: one zero
            rice_bits_out(&writer, 0ULL, fs_bits);
        }
        else
        {
            rice_bits_out(&writer, (unsigned long long)fs + 1ULL, fs_bits);
            for (unsigned int at = 0u; at < this_block; at += 1u)
            {
                // the high part as that many zeros and a one, then the low fs bits whole
                rice_zeros_out(&writer, mapped[at] >> fs);
                rice_bits_out(&writer, 1ULL, 1u);
                if (fs > 0u)
                {
                    rice_bits_out(&writer, mapped[at] & ((1ULL << fs) - 1ULL), fs);
                }
            }
        }
    }
    rice_flush(&writer);
    return (writer.overflow != 0u) ? -1LL : (long long)writer.written;
}

static unsigned int rice_byte_in(RiceReader *reader, unsigned long long *byte)
{
    if (reader->at >= reader->in_bytes)
    {
        reader->short_stream = 1u;
        *byte = 0ULL;
        return 0u;
    }
    *byte = (unsigned long long)reader->in[reader->at];
    reader->at += 1ULL;
    return 1u;
}

static unsigned int rice_bit_length(unsigned long long value)
{
    unsigned int length = 0u;
    while (value != 0ULL)
    {
        length += 1u;
        value >>= 1u;
    }
    return length;
}

static int rice_signed(unsigned long long word, unsigned int width)
{
    const unsigned long long mask = (width == 1u) ? 0xFFULL : ((width == 2u) ? 0xFFFFULL : 0xFFFFFFFFULL);
    const unsigned long long top = (width == 1u) ? 0x80ULL : ((width == 2u) ? 0x8000ULL : 0x80000000ULL);
    const unsigned long long kept = word & mask;
    return ((kept & top) != 0ULL) ? (int)((long long)kept - (long long)(mask + 1ULL)) : (int)kept;
}

int rice_decode(const unsigned char *in, unsigned long long in_bytes, unsigned int width, unsigned int block,
                int *values, unsigned long long count)
{
    if (!rice_taken(width, block) || (count == 0ULL) || (in == NULL) || (values == NULL) || (in_bytes < width))
    {
        return 0;
    }
    const unsigned int fs_bits = rice_fs_bits(width);
    const unsigned int fs_max = rice_fs_max(width);
    const unsigned int direct_bits = 1u << fs_bits;
    const unsigned long long mask = (width == 1u) ? 0xFFULL : ((width == 2u) ? 0xFFFFULL : 0xFFFFFFFFULL);
    RiceReader reader = {in, in_bytes, 0ULL, 0u};
    unsigned long long last = 0ULL;
    for (unsigned int byte = 0u; byte < width; byte += 1u)
    {
        unsigned long long next = 0ULL;
        (void)rice_byte_in(&reader, &next);
        last = (last << 8u) | next;
    }
    // `held` keeps `held_count` bits not yet read, the most recent lowest
    unsigned long long held = 0ULL;
    (void)rice_byte_in(&reader, &held);
    unsigned int held_count = 8u;
    for (unsigned long long first = 0ULL; first < count; first += block)
    {
        const unsigned long long end = ((count - first) < block) ? count : (first + block);
        while (held_count < fs_bits)
        {
            unsigned long long next = 0ULL;
            (void)rice_byte_in(&reader, &next);
            held = (held << 8u) | next;
            held_count += 8u;
        }
        held_count -= fs_bits;
        const unsigned long long split = (held >> held_count) & ((1ULL << fs_bits) - 1ULL);
        held &= (1ULL << held_count) - 1ULL;
        if (split == 0ULL)
        {
            for (unsigned long long at = first; at < end; at += 1ULL)
            {
                values[at] = rice_signed(last, width);
            }
        }
        else if ((split - 1ULL) == fs_max)
        {
            for (unsigned long long at = first; at < end; at += 1ULL)
            {
                while (held_count < direct_bits)
                {
                    unsigned long long next = 0ULL;
                    (void)rice_byte_in(&reader, &next);
                    held = (held << 8u) | next;
                    held_count += 8u;
                }
                held_count -= direct_bits;
                const unsigned long long whole = (held >> held_count) & ((1ULL << direct_bits) - 1ULL);
                held &= (held_count == 0u) ? 0ULL : ((1ULL << held_count) - 1ULL);
                const unsigned long long difference = ((whole & 1ULL) == 0ULL) ? (whole >> 1u) : (~(whole >> 1u) & mask);
                last = (difference + last) & mask;
                values[at] = rice_signed(last, width);
            }
        }
        else
        {
            const unsigned int fs = (unsigned int)(split - 1ULL);
            for (unsigned long long at = first; at < end; at += 1ULL)
            {
                // zeros up to the one that ends the high part
                unsigned long long zeros = 0ULL;
                while (held == 0ULL)
                {
                    zeros += held_count;
                    if (!rice_byte_in(&reader, &held))
                    {
                        return 0;
                    }
                    held_count = 8u;
                }
                const unsigned int length = rice_bit_length(held);
                zeros += held_count - length;
                held_count = length - 1u;
                held &= (held_count == 0u) ? 0ULL : ((1ULL << held_count) - 1ULL);
                while (held_count < fs)
                {
                    unsigned long long next = 0ULL;
                    (void)rice_byte_in(&reader, &next);
                    held = (held << 8u) | next;
                    held_count += 8u;
                }
                held_count -= fs;
                const unsigned long long low = (fs == 0u) ? 0ULL : ((held >> held_count) & ((1ULL << fs) - 1ULL));
                held &= (held_count == 0u) ? 0ULL : ((1ULL << held_count) - 1ULL);
                const unsigned long long whole = (zeros << fs) | low;
                const unsigned long long difference = ((whole & 1ULL) == 0ULL) ? (whole >> 1u) : (~(whole >> 1u) & mask);
                last = (difference + last) & mask;
                values[at] = rice_signed(last, width);
            }
        }
        if (reader.short_stream != 0u)
        {
            return 0;
        }
    }
    return 1;
}
