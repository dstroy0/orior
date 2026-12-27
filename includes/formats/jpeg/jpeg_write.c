// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// jpeg_write.c: a raster written as a JPEG file, as ITU-T T.81 gives the format. The markers come first, with the steps
// of the quality and the Huffman tables. The image then goes out one unit at a time. A square of its pixels becomes
// blocks of samples, and each block goes through the cosine transform, the steps and the codes. The write works in the
// file and on the stack, and takes no cell
#include "jpeg_write.h"

#include "../../graphics/raster/raster_over.h"
#include "clz/clz.h"
#include "endian/endian.h"
#include "jpeg_tables.h"
#include "memoria_operor/memoria_operor.h"

// the components of the file, and the kinds of the tables: one for the luma and one for both chromas
#define JPEG_WRITE_PARTS 3u
#define JPEG_WRITE_KINDS 2u
// the lengths of a Huffman code, and the most symbols of a table
#define JPEG_WRITE_LENGTHS 16u
#define JPEG_WRITE_SYMBOLS 162u
#define JPEG_WRITE_DC_SYMBOLS 12u
// the samples across a unit of the image at most
#define JPEG_WRITE_UNIT 16u
// The most bytes of a block. Each of its 64 values takes 26 bits at most, and each byte can take a zero byte after it
#define JPEG_WRITE_BLOCK_BYTES 416ULL
// The room of the markers and of the last bits, with room to spare. The markers take 609 bytes
#define JPEG_WRITE_AROUND 1024ULL
// the most of an AC value in the baseline form
#define JPEG_WRITE_AC_MOST 1023
// the symbols of sixteen zeros and of the end of a block
#define JPEG_WRITE_ZEROS 0xf0u
#define JPEG_WRITE_BLOCK_END 0x00u

// the steps of T.81 at quality 50, the luma and then the chroma, in the order of a block's rows
static const unsigned char s_steps[JPEG_WRITE_KINDS][JPEG_BLOCK] = {
    {16u, 11u, 10u, 16u, 24u,  40u,  51u,  61u,  12u, 12u, 14u, 19u, 26u,  58u,  60u,  55u,
     14u, 13u, 16u, 24u, 40u,  57u,  69u,  56u,  14u, 17u, 22u, 29u, 51u,  87u,  80u,  62u,
     18u, 22u, 37u, 56u, 68u,  109u, 103u, 77u,  24u, 35u, 55u, 64u, 81u,  104u, 113u, 92u,
     49u, 64u, 78u, 87u, 103u, 121u, 120u, 101u, 72u, 92u, 95u, 98u, 112u, 100u, 103u, 99u},
    {17u, 18u, 24u, 47u, 99u, 99u, 99u, 99u, 18u, 21u, 26u, 66u, 99u, 99u, 99u, 99u, 24u, 26u, 56u, 99u, 99u, 99u,
     99u, 99u, 47u, 66u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u,
     99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u, 99u}};

// the codes of each length of the tables of T.81, the DC of each kind and then the AC of each kind
static const unsigned char s_lengths[2][JPEG_WRITE_KINDS][JPEG_WRITE_LENGTHS] = {
    {{0u, 1u, 5u, 1u, 1u, 1u, 1u, 1u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 3u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 0u, 0u, 0u, 0u, 0u}},
    {{0u, 2u, 1u, 3u, 3u, 2u, 4u, 3u, 5u, 5u, 4u, 4u, 0u, 0u, 1u, 125u},
     {0u, 2u, 1u, 2u, 4u, 4u, 3u, 4u, 7u, 5u, 4u, 4u, 0u, 1u, 2u, 119u}}};

// the symbols of the DC tables, the same for each kind
static const unsigned char s_dc_symbols[JPEG_WRITE_DC_SYMBOLS] = {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u};

// the symbols of the AC tables of each kind, from the shortest code to the longest
static const unsigned char s_ac_symbols[JPEG_WRITE_KINDS][JPEG_WRITE_SYMBOLS] = {
    {0x01u, 0x02u, 0x03u, 0x00u, 0x04u, 0x11u, 0x05u, 0x12u, 0x21u, 0x31u, 0x41u, 0x06u, 0x13u, 0x51u, 0x61u,
     0x07u, 0x22u, 0x71u, 0x14u, 0x32u, 0x81u, 0x91u, 0xa1u, 0x08u, 0x23u, 0x42u, 0xb1u, 0xc1u, 0x15u, 0x52u,
     0xd1u, 0xf0u, 0x24u, 0x33u, 0x62u, 0x72u, 0x82u, 0x09u, 0x0au, 0x16u, 0x17u, 0x18u, 0x19u, 0x1au, 0x25u,
     0x26u, 0x27u, 0x28u, 0x29u, 0x2au, 0x34u, 0x35u, 0x36u, 0x37u, 0x38u, 0x39u, 0x3au, 0x43u, 0x44u, 0x45u,
     0x46u, 0x47u, 0x48u, 0x49u, 0x4au, 0x53u, 0x54u, 0x55u, 0x56u, 0x57u, 0x58u, 0x59u, 0x5au, 0x63u, 0x64u,
     0x65u, 0x66u, 0x67u, 0x68u, 0x69u, 0x6au, 0x73u, 0x74u, 0x75u, 0x76u, 0x77u, 0x78u, 0x79u, 0x7au, 0x83u,
     0x84u, 0x85u, 0x86u, 0x87u, 0x88u, 0x89u, 0x8au, 0x92u, 0x93u, 0x94u, 0x95u, 0x96u, 0x97u, 0x98u, 0x99u,
     0x9au, 0xa2u, 0xa3u, 0xa4u, 0xa5u, 0xa6u, 0xa7u, 0xa8u, 0xa9u, 0xaau, 0xb2u, 0xb3u, 0xb4u, 0xb5u, 0xb6u,
     0xb7u, 0xb8u, 0xb9u, 0xbau, 0xc2u, 0xc3u, 0xc4u, 0xc5u, 0xc6u, 0xc7u, 0xc8u, 0xc9u, 0xcau, 0xd2u, 0xd3u,
     0xd4u, 0xd5u, 0xd6u, 0xd7u, 0xd8u, 0xd9u, 0xdau, 0xe1u, 0xe2u, 0xe3u, 0xe4u, 0xe5u, 0xe6u, 0xe7u, 0xe8u,
     0xe9u, 0xeau, 0xf1u, 0xf2u, 0xf3u, 0xf4u, 0xf5u, 0xf6u, 0xf7u, 0xf8u, 0xf9u, 0xfau},
    {0x00u, 0x01u, 0x02u, 0x03u, 0x11u, 0x04u, 0x05u, 0x21u, 0x31u, 0x06u, 0x12u, 0x41u, 0x51u, 0x07u, 0x61u,
     0x71u, 0x13u, 0x22u, 0x32u, 0x81u, 0x08u, 0x14u, 0x42u, 0x91u, 0xa1u, 0xb1u, 0xc1u, 0x09u, 0x23u, 0x33u,
     0x52u, 0xf0u, 0x15u, 0x62u, 0x72u, 0xd1u, 0x0au, 0x16u, 0x24u, 0x34u, 0xe1u, 0x25u, 0xf1u, 0x17u, 0x18u,
     0x19u, 0x1au, 0x26u, 0x27u, 0x28u, 0x29u, 0x2au, 0x35u, 0x36u, 0x37u, 0x38u, 0x39u, 0x3au, 0x43u, 0x44u,
     0x45u, 0x46u, 0x47u, 0x48u, 0x49u, 0x4au, 0x53u, 0x54u, 0x55u, 0x56u, 0x57u, 0x58u, 0x59u, 0x5au, 0x63u,
     0x64u, 0x65u, 0x66u, 0x67u, 0x68u, 0x69u, 0x6au, 0x73u, 0x74u, 0x75u, 0x76u, 0x77u, 0x78u, 0x79u, 0x7au,
     0x82u, 0x83u, 0x84u, 0x85u, 0x86u, 0x87u, 0x88u, 0x89u, 0x8au, 0x92u, 0x93u, 0x94u, 0x95u, 0x96u, 0x97u,
     0x98u, 0x99u, 0x9au, 0xa2u, 0xa3u, 0xa4u, 0xa5u, 0xa6u, 0xa7u, 0xa8u, 0xa9u, 0xaau, 0xb2u, 0xb3u, 0xb4u,
     0xb5u, 0xb6u, 0xb7u, 0xb8u, 0xb9u, 0xbau, 0xc2u, 0xc3u, 0xc4u, 0xc5u, 0xc6u, 0xc7u, 0xc8u, 0xc9u, 0xcau,
     0xd2u, 0xd3u, 0xd4u, 0xd5u, 0xd6u, 0xd7u, 0xd8u, 0xd9u, 0xdau, 0xe2u, 0xe3u, 0xe4u, 0xe5u, 0xe6u, 0xe7u,
     0xe8u, 0xe9u, 0xeau, 0xf2u, 0xf3u, 0xf4u, 0xf5u, 0xf6u, 0xf7u, 0xf8u, 0xf9u, 0xfau}};

// The code of each symbol of a table, and its bits
typedef struct
{
    unsigned short code[256];
    unsigned char bits[256];
} JpegWriteCodes;

// The file as it goes out: the place of the next byte, the bits that wait for a whole byte, and their count. Then the
// steps of each kind in the order of a block, and the codes of each group and kind. Last, the DC value before of each
// part
typedef struct
{
    unsigned char *out;
    unsigned long long at;
    unsigned long long waits;
    unsigned int held;
    unsigned int steps[JPEG_WRITE_KINDS][JPEG_BLOCK];
    JpegWriteCodes codes[2][JPEG_WRITE_KINDS];
    int before[JPEG_WRITE_PARTS];
} JpegWriteFile;

// whether the size and the quality of a call are ones that the write takes
static int jpeg_write_taken(const JpegWriteCfg *args)
{
    return (args->width != 0u) && (args->height != 0u) && (args->width <= JPEG_WRITE_SIDE) &&
           (args->height <= JPEG_WRITE_SIDE) && (args->quality != 0u) && (args->quality <= JPEG_WRITE_BEST);
}

unsigned long long jpeg_write_bound(const JpegWriteCfg *args)
{
    if (!jpeg_write_taken(args))
    {
        return 0ULL;
    }
    // a unit has a block of each part, or four of the luma and one of each chroma
    const int whole = args->quality >= JPEG_WRITE_WHOLE;
    const unsigned long long side = whole ? 8ULL : 16ULL;
    const unsigned long long units = ((args->width + side - 1ULL) / side) * ((args->height + side - 1ULL) / side);
    return JPEG_WRITE_AROUND + (units * (whole ? 3ULL : 6ULL) * JPEG_WRITE_BLOCK_BYTES);
}

// ---- the markers ----

static void jpeg_write_byte(JpegWriteFile *file, unsigned int value)
{
    // the mask keeps a byte
    file->out[file->at] = (unsigned char)(value & 0xffu);
    file->at += 1ULL;
}

static void jpeg_write_bytes(JpegWriteFile *file, const unsigned char *bytes, unsigned int count)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = file->out + file->at, .src = bytes, .bytes = count);
    file->at += count;
}

static void jpeg_write_half(JpegWriteFile *file, unsigned int value)
{
    file->at +=
        EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = file->out + file->at, .val = value, .width = MMGR_ENDIAN_16);
}

// the marker `type` whose data is `bytes` bytes. The length of a marker counts its own two bytes
static void jpeg_write_marker(JpegWriteFile *file, unsigned int type, unsigned int bytes)
{
    jpeg_write_byte(file, 0xffu);
    jpeg_write_byte(file, type);
    jpeg_write_half(file, bytes + 2u);
}

// The steps of the kind `kind` at `quality`, into the file and its marker. A quality of 50 takes the steps of T.81
static void jpeg_write_steps(JpegWriteFile *file, unsigned int kind, unsigned int quality)
{
    const unsigned int scale = (quality < 50u) ? (5000u / quality) : (200u - (2u * quality));
    for (unsigned int place = 0u; place < JPEG_BLOCK; place += 1u)
    {
        const unsigned int step = ((s_steps[kind][place] * scale) + 50u) / 100u;
        file->steps[kind][place] = (step == 0u) ? 1u : ((step > 255u) ? 255u : step);
    }
    jpeg_write_byte(file, kind);
    for (unsigned int place = 0u; place < JPEG_BLOCK; place += 1u)
    {
        jpeg_write_byte(file, file->steps[kind][s_natural[place]]);
    }
}

// The Huffman table of the group `group` and the kind `kind`, into the file and its marker. The codes of a length
// follow one another, and the first code of the next length starts after them
static void jpeg_write_codes(JpegWriteFile *file, unsigned int group, unsigned int kind)
{
    const unsigned char *const lengths = s_lengths[group][kind];
    const unsigned char *const symbols = (group == 0u) ? s_dc_symbols : s_ac_symbols[kind];
    JpegWriteCodes *const codes = &file->codes[group][kind];
    jpeg_write_byte(file, (group << 4u) | kind);
    jpeg_write_bytes(file, lengths, JPEG_WRITE_LENGTHS);
    unsigned int code = 0u;
    unsigned int place = 0u;
    for (unsigned int length = 1u; length <= JPEG_WRITE_LENGTHS; length += 1u)
    {
        for (unsigned int at = 0u; at < lengths[length - 1u]; at += 1u)
        {
            // a code has 16 bits at most
            codes->code[symbols[place]] = (unsigned short)code;
            codes->bits[symbols[place]] = (unsigned char)length;
            code += 1u;
            place += 1u;
        }
        code <<= 1u;
    }
    jpeg_write_bytes(file, symbols, place);
}

// the markers from the start of the file to its scan
static void jpeg_write_begun(JpegWriteFile *file, const JpegWriteCfg *args, unsigned int sampling)
{
    // JFIF 1.1, square pixels with no density, and no small image
    static const unsigned char s_jfif[14] = {'J', 'F', 'I', 'F', 0u, 1u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u};
    jpeg_write_byte(file, 0xffu);
    jpeg_write_byte(file, 0xd8u);
    jpeg_write_marker(file, 0xe0u, EMBED_SIZEOF(s_jfif));
    jpeg_write_bytes(file, s_jfif, EMBED_SIZEOF(s_jfif));
    jpeg_write_marker(file, 0xdbu, JPEG_WRITE_KINDS * (1u + JPEG_BLOCK));
    for (unsigned int kind = 0u; kind < JPEG_WRITE_KINDS; kind += 1u)
    {
        jpeg_write_steps(file, kind, args->quality);
    }
    // the baseline frame at 8 bits a sample
    jpeg_write_marker(file, 0xc0u, 6u + (3u * JPEG_WRITE_PARTS));
    jpeg_write_byte(file, 8u);
    jpeg_write_half(file, args->height);
    jpeg_write_half(file, args->width);
    jpeg_write_byte(file, JPEG_WRITE_PARTS);
    for (unsigned int part = 0u; part < JPEG_WRITE_PARTS; part += 1u)
    {
        jpeg_write_byte(file, part + 1u);
        jpeg_write_byte(file, (part == 0u) ? ((sampling << 4u) | sampling) : 0x11u);
        jpeg_write_byte(file, (part == 0u) ? 0u : 1u);
    }
    jpeg_write_marker(file, 0xc4u,
                      JPEG_WRITE_KINDS *
                          ((2u * (1u + JPEG_WRITE_LENGTHS)) + JPEG_WRITE_DC_SYMBOLS + JPEG_WRITE_SYMBOLS));
    for (unsigned int kind = 0u; kind < JPEG_WRITE_KINDS; kind += 1u)
    {
        jpeg_write_codes(file, 0u, kind);
        jpeg_write_codes(file, 1u, kind);
    }
    // one scan of each part, all of its coefficients at once
    jpeg_write_marker(file, 0xdau, 4u + (2u * JPEG_WRITE_PARTS));
    jpeg_write_byte(file, JPEG_WRITE_PARTS);
    for (unsigned int part = 0u; part < JPEG_WRITE_PARTS; part += 1u)
    {
        jpeg_write_byte(file, part + 1u);
        jpeg_write_byte(file, (part == 0u) ? 0x00u : 0x11u);
    }
    jpeg_write_byte(file, 0u);
    jpeg_write_byte(file, JPEG_BLOCK - 1u);
    jpeg_write_byte(file, 0u);
}

// ---- the blocks ----

// `count` bits of `value` put into the scan, the first the highest. A byte of ones takes a zero byte after it
EMBED_INLINE void jpeg_write_bits(JpegWriteFile *file, unsigned int value, unsigned int count)
{
    // fewer than 8 bits wait, and a code with its value has 27 at most
    file->waits = (file->waits << count) | value;
    file->held += count;
    while (file->held >= 8u)
    {
        file->held -= 8u;
        const unsigned int byte = (unsigned int)(file->waits >> file->held) & 0xffu;
        jpeg_write_byte(file, byte);
        if (byte == 0xffu)
        {
            jpeg_write_byte(file, 0u);
        }
    }
}

// The value `value` after `run` zeros put with the code of its bits. A value below 0 goes out as one less, in as many
// bits as its size takes
EMBED_INLINE void jpeg_write_value(JpegWriteFile *file, const JpegWriteCodes *codes, unsigned int run, int value)
{
    // a value is far inside what an int represents
    const unsigned int size = (unsigned int)((value < 0) ? -value : value);
    const unsigned int bits = (size == 0u) ? 0u : (64u - (unsigned int)EMBED_CALL(clz.lead, ClzCfg, .val = size));
    const unsigned int symbol = (run << 4u) | bits;
    const unsigned int low = (unsigned int)((value < 0) ? (value - 1) : value) & ((1u << bits) - 1u);
    jpeg_write_bits(file, ((unsigned int)codes->code[symbol] << bits) | low, codes->bits[symbol] + bits);
}

// The eight values of `from`, `apart` places from one to the next, transformed into `to` with the same places. The
// result drops `shift` bits
static void jpeg_write_line(const long long *from, long long *to, unsigned int apart, unsigned int shift)
{
    long long sum[4];
    long long difference[4];
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        sum[at] = from[at * apart] + from[(7u - at) * apart];
        difference[at] = from[at * apart] - from[(7u - at) * apart];
    }
    const long long half = 1LL << (shift - 1u);
    for (unsigned int out = 0u; out < 4u; out += 1u)
    {
        const long long even = (sum[0] * s_even[0][out]) + (sum[1] * s_even[1][out]) + (sum[2] * s_even[2][out]) +
                               (sum[3] * s_even[3][out]);
        const long long odd = (difference[0] * s_odd[0][out]) + (difference[1] * s_odd[1][out]) +
                              (difference[2] * s_odd[2][out]) + (difference[3] * s_odd[3][out]);
        to[2u * out * apart] = (even + half) >> shift;
        to[((2u * out) + 1u) * apart] = (odd + half) >> shift;
    }
}

// The block of samples at `sample`, `stride` places a row and each less 128, put into the scan for the part `part`. The
// transform keeps four more bits, and the division by the step rounds them away
static void jpeg_write_block(JpegWriteFile *file, const int *sample, unsigned int stride, unsigned int part)
{
    long long value[JPEG_BLOCK];
    long long rows[JPEG_BLOCK];
    long long columns[JPEG_BLOCK];
    for (unsigned int place = 0u; place < JPEG_BLOCK; place += 1u)
    {
        value[place] = sample[((place / 8u) * stride) + (place % 8u)];
    }
    for (unsigned int line = 0u; line < 8u; line += 1u)
    {
        jpeg_write_line(value + (8u * line), rows + (8u * line), 1u, 11u);
    }
    for (unsigned int line = 0u; line < 8u; line += 1u)
    {
        jpeg_write_line(rows + line, columns + line, 8u, 13u);
    }
    const unsigned int kind = (part == 0u) ? 0u : 1u;
    const JpegWriteCodes *const ac_codes = &file->codes[1][kind];
    unsigned int run = 0u;
    for (unsigned int order = 0u; order < JPEG_BLOCK; order += 1u)
    {
        const unsigned int place = s_natural[order];
        const long long step = (long long)file->steps[kind][place] * 16LL;
        const long long whole = columns[place];
        // the transform of samples of 8 bits gives 11 bits and a sign, and an int holds them
        const int size = (int)((((whole < 0LL) ? -whole : whole) + (step / 2LL)) / step);
        if (order == 0u)
        {
            const int level = (whole < 0LL) ? -size : size;
            jpeg_write_value(file, &file->codes[0][kind], 0u, level - file->before[part]);
            file->before[part] = level;
            continue;
        }
        if (size == 0)
        {
            run += 1u;
            continue;
        }
        for (; run >= 16u; run -= 16u)
        {
            jpeg_write_bits(file, ac_codes->code[JPEG_WRITE_ZEROS], ac_codes->bits[JPEG_WRITE_ZEROS]);
        }
        const int held = (size > JPEG_WRITE_AC_MOST) ? JPEG_WRITE_AC_MOST : size;
        jpeg_write_value(file, ac_codes, run, (whole < 0LL) ? -held : held);
        run = 0u;
    }
    if (run != 0u)
    {
        jpeg_write_bits(file, ac_codes->code[JPEG_WRITE_BLOCK_END], ac_codes->bits[JPEG_WRITE_BLOCK_END]);
    }
}

// The unit of the image whose first pixel is at `left` and `top`, put into the scan. It is `side` pixels across and
// down. A unit past the edge of the image repeats the last pixel of each row, and the last row
static void jpeg_write_unit(JpegWriteFile *file, const JpegWriteCfg *args, unsigned int left, unsigned int top,
                            unsigned int side)
{
    int sample[JPEG_WRITE_PARTS][JPEG_WRITE_UNIT * JPEG_WRITE_UNIT];
    for (unsigned int y = 0u; y < side; y += 1u)
    {
        const unsigned int row = ((top + y) < args->height) ? (top + y) : (args->height - 1u);
        const Color *const pixels = &args->raster->pixels[(unsigned long long)row * args->width];
        for (unsigned int x = 0u; x < side; x += 1u)
        {
            const unsigned int column = ((left + x) < args->width) ? (left + x) : (args->width - 1u);
            const Color color = raster_over(pixels[column], args->ground);
            // The channels are bytes, and the shares are those of JFIF in parts of 1 << 16. The luma loses 128, and the
            // chromas have their middle at 0
            const int red = (int)RED_OF(color);
            const int green = (int)GREEN_OF(color);
            const int blue = (int)BLUE_OF(color);
            const unsigned int place = (y * side) + x;
            sample[0][place] = (((19595 * red) + (38470 * green) + (7471 * blue) + 32768) >> 16) - 128;
            sample[1][place] = ((32768 * blue) - (11059 * red) - (21709 * green) + 32767) >> 16;
            sample[2][place] = ((32768 * red) - (27439 * green) - (5329 * blue) + 32767) >> 16;
        }
    }
    for (unsigned int block = 0u; block < ((side / 8u) * (side / 8u)); block += 1u)
    {
        const unsigned int across = (block % (side / 8u)) * 8u;
        const unsigned int down = (block / (side / 8u)) * 8u;
        jpeg_write_block(file, &sample[0][(down * side) + across], side, 0u);
    }
    for (unsigned int part = 1u; part < JPEG_WRITE_PARTS; part += 1u)
    {
        if (side == 8u)
        {
            jpeg_write_block(file, sample[part], 8u, part);
            continue;
        }
        int mean[JPEG_BLOCK];
        for (unsigned int place = 0u; place < JPEG_BLOCK; place += 1u)
        {
            const int *const square = &sample[part][((place / 8u) * 2u * side) + ((place % 8u) * 2u)];
            mean[place] = (square[0] + square[1] + square[side] + square[side + 1u] + 2) >> 2;
        }
        jpeg_write_block(file, mean, 8u, part);
    }
}

unsigned int jpeg_written(const JpegWriteCfg *args)
{
    const unsigned long long bound = jpeg_write_bound(args);
    if ((bound == 0ULL) || (args->raster->width != args->width) || (args->raster->height != args->height))
    {
        return JPEG_WRITE_RANGE;
    }
    if (args->room < bound)
    {
        return JPEG_WRITE_LARGE;
    }
    JpegWriteFile file;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &file, .val = 0, .bytes = EMBED_SIZEOF(file));
    file.out = args->out;
    const unsigned int side = (args->quality >= JPEG_WRITE_WHOLE) ? 8u : 16u;
    jpeg_write_begun(&file, args, side / 8u);
    for (unsigned int top = 0u; top < args->height; top += side)
    {
        for (unsigned int left = 0u; left < args->width; left += side)
        {
            jpeg_write_unit(&file, args, left, top, side);
        }
    }
    if (file.held != 0u)
    {
        // ones fill the last byte of a scan
        const unsigned int fill = 8u - file.held;
        jpeg_write_bits(&file, (1u << fill) - 1u, fill);
    }
    jpeg_write_byte(&file, 0xffu);
    jpeg_write_byte(&file, 0xd9u);
    *args->size_out = file.at;
    return JPEG_WRITTEN;
}
