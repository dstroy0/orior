// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// jpeg.c: a JPEG file read into a raster, as ITU-T T.81 gives the format. A first walk of the markers reads the frame,
// and gives the bytes of the one cell of the call. A second walk reads the tables and the scans in their order. Each
// scan adds to the coefficients of its components, which serves the baseline and the progressive forms alike.
//
// The inverse cosine transform then gives each component its plane of samples. A component with fewer samples than the
// image takes each pixel from its four nearest samples. The colors of the pixels go into the boxes of the raster, and a
// pixel of the raster is the mean of its box
#include "jpeg.h"

#include "../../platform/platform_pool.h"
#include "memoria_operor/memoria_operor.h"

// the components of a frame, the tables of each class, and the coefficients of a block
#define JPEG_PARTS 4u
#define JPEG_TABLES 4u
#define JPEG_BLOCK 64u
// the longest Huffman code, and the bits that a code's first lookup takes
#define JPEG_CODE_BITS 16u
#define JPEG_LOOK_BITS 8u
// the largest blocks of a component across or down one unit of an interleaved scan
#define JPEG_SAMPLING 4u

// the markers that the walk acts on
#define JPEG_SOF0 0xc0u
#define JPEG_SOF1 0xc1u
#define JPEG_SOF2 0xc2u
#define JPEG_DHT 0xc4u
#define JPEG_SOF15 0xcfu
#define JPEG_JPG 0xc8u
#define JPEG_DAC 0xccu
#define JPEG_RST0 0xd0u
#define JPEG_RST7 0xd7u
#define JPEG_SOI 0xd8u
#define JPEG_EOI 0xd9u
#define JPEG_SOS 0xdau
#define JPEG_DQT 0xdbu
#define JPEG_DRI 0xddu
#define JPEG_APP0 0xe0u
#define JPEG_APP14 0xeeu
#define JPEG_TEM 0x01u

// the place in a block of each coefficient in the order of the scans
static const unsigned char s_natural[JPEG_BLOCK] = {
    0u,  1u,  8u,  16u, 9u,  2u,  3u,  10u, 17u, 24u, 32u, 25u, 18u, 11u, 4u,  5u,  12u, 19u, 26u, 33u, 40u, 48u,
    41u, 34u, 27u, 20u, 13u, 6u,  7u,  14u, 21u, 28u, 35u, 42u, 49u, 56u, 57u, 50u, 43u, 36u, 29u, 22u, 15u, 23u,
    30u, 37u, 44u, 51u, 58u, 59u, 52u, 45u, 38u, 31u, 39u, 46u, 53u, 60u, 61u, 54u, 47u, 55u, 62u, 63u};

// One Huffman table. The codes of each length run from `first` for `count` codes, and their symbols start at `place`.
// `look` takes the next JPEG_LOOK_BITS bits. It gives the code that they start with, as its length times 256 and its
// symbol. It is 0 where that code is longer
typedef struct
{
    unsigned int first[JPEG_CODE_BITS + 1u];
    unsigned int count[JPEG_CODE_BITS + 1u];
    unsigned int place[JPEG_CODE_BITS + 1u];
    unsigned char symbol[256];
    unsigned short look[1u << JPEG_LOOK_BITS];
    int set;
} JpegCodes;

// One component of the frame. It holds its name, its samples across and down a unit, and its table of steps. Then its
// blocks across and down, of whole units, and those that its own samples fill. Then its steps, as its first scan finds
// them, its coefficients and its samples. Last, the tables of the scan now, and the DC value before
typedef struct
{
    unsigned int name;
    unsigned int across;
    unsigned int down;
    unsigned int table;
    unsigned int blocks_across;
    unsigned int blocks_down;
    unsigned int own_across;
    unsigned int own_down;
    unsigned short step[JPEG_BLOCK];
    int stepped;
    short *coefficient;
    unsigned char *sample;
    unsigned int dc_table;
    unsigned int ac_table;
    int before;
} JpegPart;

// The image as the walk reads it: the file, the head, and whether the frame is progressive. Then the Adobe marker's
// transform, and whether there is one. Then the tables, the components, and the most samples across and down a unit.
// Then the units across and down, and the units between two restarts.
//
// Then the bits of the scan now: the place of the next byte, the bits read ahead, and their count. Then the blocks that
// an end of band still runs over. Then the scan's components, its first and last coefficients, and its two shifts
typedef struct
{
    const unsigned char *bytes;
    unsigned long long size;
    JpegHead head;
    int framed;
    int progressive;
    int adobe;
    unsigned int transform;
    unsigned short step[JPEG_TABLES][JPEG_BLOCK];
    JpegCodes codes[2][JPEG_TABLES];
    JpegPart part[JPEG_PARTS];
    unsigned int parts;
    unsigned int most_across;
    unsigned int most_down;
    unsigned int units_across;
    unsigned int units_down;
    unsigned int restart;
    unsigned long long at;
    unsigned long long ahead;
    unsigned int ahead_bits;
    unsigned int band_run;
    JpegPart *scanned[JPEG_PARTS];
    unsigned int scanned_parts;
    unsigned int band_first;
    unsigned int band_last;
    unsigned int shift_high;
    unsigned int shift_low;
    unsigned int scans;
} JpegImage;

// The sums of one box of pixels: each color, and the pixels
typedef struct
{
    unsigned long long red;
    unsigned long long green;
    unsigned long long blue;
    unsigned long long count;
} JpegBox;

// the big-endian half word at `bytes`
static unsigned int jpeg_half(const unsigned char *bytes)
{
    return ((unsigned int)bytes[0] << 8u) | (unsigned int)bytes[1];
}

// ---- the markers ----

// The tables of steps in `length` bytes of `data` read. 1, or 0 where they do not read
static int jpeg_steps_read(JpegImage *image, const unsigned char *data, unsigned long long length)
{
    unsigned long long at = 0ULL;
    while (at < length)
    {
        const unsigned int wide = (unsigned int)data[at] >> 4u;
        const unsigned int table = data[at] & 15u;
        const unsigned long long bytes = (unsigned long long)JPEG_BLOCK * (wide + 1u);
        if ((wide > 1u) || (table >= JPEG_TABLES) || ((length - at - 1ULL) < bytes))
        {
            return 0;
        }
        for (unsigned int place = 0u; place < JPEG_BLOCK; place += 1u)
        {
            const unsigned char *const from = data + at + 1u + ((unsigned long long)place * (wide + 1u));
            // a step is at most 16 bits
            image->step[table][s_natural[place]] = (unsigned short)((wide != 0u) ? jpeg_half(from) : from[0]);
        }
        at += 1ULL + bytes;
    }
    return 1;
}

// The Huffman tables in `length` bytes of `data` read. 1, or 0 where they do not read
static int jpeg_codes_read(JpegImage *image, const unsigned char *data, unsigned long long length)
{
    unsigned long long at = 0ULL;
    while (at < length)
    {
        const unsigned int type = (unsigned int)data[at] >> 4u;
        const unsigned int table = data[at] & 15u;
        if ((type > 1u) || (table >= JPEG_TABLES) || ((length - at) < (1ULL + JPEG_CODE_BITS)))
        {
            return 0;
        }
        JpegCodes *const codes = &image->codes[type][table];
        memor.set(&(MemoriaCfg){.dst = codes, .val = 0, .bytes = sizeof(*codes)});
        unsigned int total = 0u;
        unsigned int code = 0u;
        for (unsigned int bits = 1u; bits <= JPEG_CODE_BITS; bits += 1u)
        {
            codes->first[bits] = code;
            codes->count[bits] = data[at + bits];
            codes->place[bits] = total;
            total += codes->count[bits];
            code += codes->count[bits];
            if (code > (1u << bits))
            {
                return 0;
            }
            code <<= 1u;
        }
        at += 1ULL + JPEG_CODE_BITS;
        if ((total > 256u) || ((length - at) < total))
        {
            return 0;
        }
        memor.cpy(&(MemoriaCfg){.dst = codes->symbol, .src = data + at, .bytes = total});
        at += total;
        for (unsigned int bits = 1u; bits <= JPEG_LOOK_BITS; bits += 1u)
        {
            const unsigned int spread = 1u << (JPEG_LOOK_BITS - bits);
            for (unsigned int one = 0u; one < codes->count[bits]; one += 1u)
            {
                const unsigned int start = (codes->first[bits] + one) * spread;
                // a length is at most 8 and a symbol is a byte
                const unsigned short entry =
                    (unsigned short)((bits << 8u) | codes->symbol[codes->place[bits] + one]);
                for (unsigned int look = 0u; look < spread; look += 1u)
                {
                    codes->look[start + look] = entry;
                }
            }
        }
        codes->set = 1;
    }
    return 1;
}

// the least whole number that `count` over `parts` does not pass
static unsigned int jpeg_ceiling(unsigned int count, unsigned int parts)
{
    return (count + (parts - 1u)) / parts;
}

// The frame in `length` bytes of `data` read, with the size and the blocks of each component. 1, or 0 where it does not
// read
static int jpeg_frame_read(JpegImage *image, const unsigned char *data, unsigned long long length)
{
    if (image->framed || (length < 6ULL) || (data[0] != 8u))
    {
        return 0;
    }
    const unsigned int parts = data[5];
    image->head.height = jpeg_half(data + 1u);
    image->head.width = jpeg_half(data + 3u);
    image->head.components = parts;
    if ((image->head.width == 0u) || (image->head.height == 0u) || ((parts != 1u) && (parts != 3u) && (parts != 4u)) ||
        (length < (6ULL + (3ULL * parts))))
    {
        return 0;
    }
    image->parts = parts;
    image->most_across = 1u;
    image->most_down = 1u;
    for (unsigned int at = 0u; at < parts; at += 1u)
    {
        JpegPart *const part = &image->part[at];
        const unsigned char *const from = data + 6u + (3u * at);
        part->name = from[0];
        // one component alone has one block to a unit, whatever its samples say
        part->across = (parts == 1u) ? 1u : ((unsigned int)from[1] >> 4u);
        part->down = (parts == 1u) ? 1u : (from[1] & 15u);
        part->table = from[2];
        if ((part->across == 0u) || (part->across > JPEG_SAMPLING) || (part->down == 0u) ||
            (part->down > JPEG_SAMPLING) || (part->table >= JPEG_TABLES))
        {
            return 0;
        }
        image->most_across = (part->across > image->most_across) ? part->across : image->most_across;
        image->most_down = (part->down > image->most_down) ? part->down : image->most_down;
    }
    image->units_across = jpeg_ceiling(image->head.width, 8u * image->most_across);
    image->units_down = jpeg_ceiling(image->head.height, 8u * image->most_down);
    for (unsigned int at = 0u; at < parts; at += 1u)
    {
        JpegPart *const part = &image->part[at];
        part->blocks_across = image->units_across * part->across;
        part->blocks_down = image->units_down * part->down;
        part->own_across = jpeg_ceiling(jpeg_ceiling(image->head.width * part->across, image->most_across), 8u);
        part->own_down = jpeg_ceiling(jpeg_ceiling(image->head.height * part->down, image->most_down), 8u);
    }
    image->framed = 1;
    return 1;
}

// the head of a scan in `length` bytes of `data` read. 1, or 0 where it does not read or names a table that is not there
static int jpeg_scan_head_read(JpegImage *image, const unsigned char *data, unsigned long long length)
{
    const unsigned int count = (length != 0ULL) ? data[0] : 0u;
    if (!image->framed || (count == 0u) || (count > image->parts) || (length < (4ULL + (2ULL * count))))
    {
        return 0;
    }
    const unsigned char *const band = data + 1u + (2u * count);
    image->band_first = image->progressive ? band[0] : 0u;
    image->band_last = image->progressive ? band[1] : (JPEG_BLOCK - 1u);
    image->shift_high = image->progressive ? ((unsigned int)band[2] >> 4u) : 0u;
    image->shift_low = image->progressive ? (band[2] & 15u) : 0u;
    if ((image->band_last >= JPEG_BLOCK) || (image->band_first > image->band_last) || (image->shift_low > 13u) ||
        ((image->band_first != 0u) && (count != 1u)) ||
        (image->progressive && (image->band_first == 0u) && (image->band_last != 0u)))
    {
        return 0;
    }
    unsigned int blocks = 0u;
    for (unsigned int one = 0u; one < count; one += 1u)
    {
        const unsigned int name = data[1u + (2u * one)];
        const unsigned int tables = data[2u + (2u * one)];
        unsigned int at = 0u;
        while ((at < image->parts) && (image->part[at].name != name))
        {
            at += 1u;
        }
        if ((at == image->parts) || ((tables >> 4u) >= JPEG_TABLES) || ((tables & 15u) >= JPEG_TABLES))
        {
            return 0;
        }
        JpegPart *const part = &image->part[at];
        part->dc_table = tables >> 4u;
        part->ac_table = tables & 15u;
        const int dc = (image->band_first == 0u) && (image->shift_high == 0u);
        const int ac = image->band_last != 0u;
        if ((dc && !image->codes[0][part->dc_table].set) || (ac && !image->codes[1][part->ac_table].set))
        {
            return 0;
        }
        if (!part->stepped)
        {
            memor.cpy(&(MemoriaCfg){.dst = part->step, .src = image->step[part->table], .bytes = sizeof(part->step)});
            part->stepped = 1;
        }
        image->scanned[one] = part;
        blocks += part->across * part->down;
    }
    image->scanned_parts = count;
    // the format gives an interleaved unit ten blocks at most
    return (count == 1u) || (blocks <= 10u);
}

// ---- the bits of a scan ----

// `count` bits or more read ahead, at most 32. A marker and the end of the file give zeros, and the place stays on them
static void jpeg_bits_filled(JpegImage *image, unsigned int count)
{
    while (image->ahead_bits < count)
    {
        unsigned int byte = 0u;
        if (image->at < image->size)
        {
            byte = image->bytes[image->at];
            const int marked = byte == 0xffu;
            const int stuffed = marked && ((image->at + 1ULL) < image->size) && (image->bytes[image->at + 1ULL] == 0u);
            if (marked && !stuffed)
            {
                byte = 0u;
            }
            else
            {
                image->at += stuffed ? 2ULL : 1ULL;
            }
        }
        image->ahead = (image->ahead << 8u) | byte;
        image->ahead_bits += 8u;
    }
}

// the next `count` bits of the scan, at most 16, the first the highest
static unsigned int jpeg_bits(JpegImage *image, unsigned int count)
{
    if (count == 0u)
    {
        return 0u;
    }
    jpeg_bits_filled(image, count);
    image->ahead_bits -= count;
    // the mask keeps 16 bits at most
    return (unsigned int)((image->ahead >> image->ahead_bits) & ((1ULL << count) - 1ULL));
}

// The symbol of the next code of the table `codes` into `symbol_out`. 1, or 0 where no code of the table is there
static int jpeg_symbol(JpegImage *image, const JpegCodes *codes, unsigned int *symbol_out)
{
    jpeg_bits_filled(image, JPEG_CODE_BITS);
    const unsigned int next = (unsigned int)((image->ahead >> (image->ahead_bits - JPEG_CODE_BITS)) & 0xffffULL);
    const unsigned int look = codes->look[next >> (JPEG_CODE_BITS - JPEG_LOOK_BITS)];
    if (look != 0u)
    {
        image->ahead_bits -= look >> 8u;
        *symbol_out = look & 0xffu;
        return 1;
    }
    for (unsigned int bits = JPEG_LOOK_BITS + 1u; bits <= JPEG_CODE_BITS; bits += 1u)
    {
        const unsigned int code = next >> (JPEG_CODE_BITS - bits);
        if ((code >= codes->first[bits]) && ((code - codes->first[bits]) < codes->count[bits]))
        {
            image->ahead_bits -= bits;
            *symbol_out = codes->symbol[codes->place[bits] + (code - codes->first[bits])];
            return 1;
        }
    }
    return 0;
}

// the signed value that the next `bits` bits give, as the format extends it
static int jpeg_value(JpegImage *image, unsigned int bits)
{
    if (bits == 0u)
    {
        return 0;
    }
    // a value is at most 16 bits
    const int value = (int)jpeg_bits(image, bits);
    return (value < (1 << (bits - 1u))) ? value - ((1 << bits) - 1) : value;
}

// ---- the blocks of a scan ----

// `value` as a coefficient, no further than what a short holds
static short jpeg_coefficient(int value)
{
    return (short)((value > 32767) ? 32767 : ((value < -32768) ? -32768 : value));
}

// The DC coefficient of the block `block` of `part` read, or one more bit of it. 1, or 0 where no code reads
static int jpeg_dc_read(JpegImage *image, JpegPart *part, short *block)
{
    if (image->shift_high != 0u)
    {
        if (jpeg_bits(image, 1u) != 0u)
        {
            block[0] = (short)(block[0] | (1 << image->shift_low));
        }
        return 1;
    }
    unsigned int bits = 0u;
    if (!jpeg_symbol(image, &image->codes[0][part->dc_table], &bits) || (bits > 15u))
    {
        return 0;
    }
    part->before = jpeg_coefficient(part->before + jpeg_value(image, bits));
    block[0] = jpeg_coefficient(part->before * (1 << image->shift_low));
    return 1;
}

// The first bits of the coefficients of the block `block` from `from` to the band's last read. 1, or 0 where no code
// reads
static int jpeg_ac_read(JpegImage *image, const JpegPart *part, short *block, unsigned int from)
{
    if (image->band_run != 0u)
    {
        image->band_run -= 1u;
        return 1;
    }
    const JpegCodes *const codes = &image->codes[1][part->ac_table];
    unsigned int place = from;
    while (place <= image->band_last)
    {
        unsigned int symbol = 0u;
        if (!jpeg_symbol(image, codes, &symbol))
        {
            return 0;
        }
        const unsigned int run = symbol >> 4u;
        const unsigned int bits = symbol & 15u;
        if (bits != 0u)
        {
            place += run;
            const int value = jpeg_value(image, bits);
            if (place > image->band_last)
            {
                return 0;
            }
            block[s_natural[place]] = jpeg_coefficient(value * (1 << image->shift_low));
            place += 1u;
        }
        else if (run == 15u)
        {
            place += 16u;
        }
        else
        {
            // an end of band, which a progressive scan runs over more blocks
            image->band_run = image->progressive ? (((1u << run) + jpeg_bits(image, run)) - 1u) : 0u;
            return 1;
        }
    }
    return 1;
}

// One more bit for the coefficients of the block `block` in the band. A coefficient that is not 0 takes a bit of its
// own. A code gives a new coefficient after a run of those that are 0. 1, or 0 where no code reads
static int jpeg_ac_refined(JpegImage *image, const JpegPart *part, short *block)
{
    const JpegCodes *const codes = &image->codes[1][part->ac_table];
    const int one = 1 << image->shift_low;
    unsigned int place = image->band_first;
    int ended = image->band_run != 0u;
    while (place <= image->band_last)
    {
        // the zeros to pass, and the new coefficient after them
        unsigned int run = JPEG_BLOCK;
        int made = 0;
        if (!ended)
        {
            unsigned int symbol = 0u;
            if (!jpeg_symbol(image, codes, &symbol))
            {
                return 0;
            }
            run = symbol >> 4u;
            if ((symbol & 15u) != 0u)
            {
                made = (jpeg_bits(image, 1u) != 0u) ? one : -one;
            }
            else if (run != 15u)
            {
                image->band_run = (1u << run) + jpeg_bits(image, run);
                ended = 1;
                run = JPEG_BLOCK;
            }
        }
        int passed = 0;
        while (!passed && (place <= image->band_last))
        {
            short *const coefficient = &block[s_natural[place]];
            if (*coefficient != 0)
            {
                const int more = (jpeg_bits(image, 1u) != 0u) && ((*coefficient & one) == 0);
                *coefficient = jpeg_coefficient(*coefficient + (more ? ((*coefficient > 0) ? one : -one) : 0));
            }
            else if (run == 0u)
            {
                // a coefficient is 0 where the code gives 16 zeros
                *coefficient = jpeg_coefficient(made);
                passed = 1;
            }
            else
            {
                run -= 1u;
            }
            place += 1u;
        }
    }
    image->band_run -= ended ? 1u : 0u;
    return 1;
}

// the block of `part` at `across` and `down` of its blocks read in the scan now. 1, or 0 where it does not read
static int jpeg_block_read(JpegImage *image, JpegPart *part, unsigned int across, unsigned int down)
{
    short *const block =
        part->coefficient + ((((unsigned long long)down * part->blocks_across) + across) * JPEG_BLOCK);
    if (!image->progressive)
    {
        return jpeg_dc_read(image, part, block) && jpeg_ac_read(image, part, block, 1u);
    }
    if (image->band_first == 0u)
    {
        return jpeg_dc_read(image, part, block);
    }
    return (image->shift_high == 0u) ? jpeg_ac_read(image, part, block, image->band_first)
                                     : jpeg_ac_refined(image, part, block);
}

// the bits ahead and the values before let go, as a scan and a restart begin
static void jpeg_scan_begun(JpegImage *image)
{
    image->ahead = 0ULL;
    image->ahead_bits = 0u;
    image->band_run = 0u;
    for (unsigned int part = 0u; part < image->parts; part += 1u)
    {
        image->part[part].before = 0;
    }
}

// The place of the next marker's 0xff from `at` on, past the bytes of a scan. It is the end of the file where there is
// none
static unsigned long long jpeg_marker_next(const JpegImage *image, unsigned long long at)
{
    while ((at + 1ULL) < image->size)
    {
        const unsigned char *const mark =
            memor.chr(&(MemoriaCfg){.src = image->bytes + at, .val = 0xff, .bytes = image->size - at - 1ULL});
        if (mark == NULL)
        {
            return image->size;
        }
        // the place is inside the file
        at = (unsigned long long)(mark - image->bytes);
        if ((mark[1] != 0u) && (mark[1] != 0xffu))
        {
            return at;
        }
        at += (mark[1] == 0u) ? 2ULL : 1ULL;
    }
    return image->size;
}

// The scan at the place now read into the coefficients. A scan of one component goes over the blocks that its samples
// fill, and any other goes over whole units. 1, or 0 where a code does not read
static int jpeg_scan_read(JpegImage *image)
{
    const int alone = image->scanned_parts == 1u;
    const unsigned int across = alone ? image->scanned[0]->own_across : image->units_across;
    const unsigned int down = alone ? image->scanned[0]->own_down : image->units_down;
    unsigned int left = image->restart;
    jpeg_scan_begun(image);
    for (unsigned int row = 0u; row < down; row += 1u)
    {
        for (unsigned int column = 0u; column < across; column += 1u)
        {
            if ((image->restart != 0u) && (left == 0u))
            {
                const unsigned long long mark = jpeg_marker_next(image, image->at);
                const int restarts = ((mark + 1ULL) < image->size) && (image->bytes[mark + 1ULL] >= JPEG_RST0) &&
                                     (image->bytes[mark + 1ULL] <= JPEG_RST7);
                image->at = restarts ? mark + 2ULL : mark;
                jpeg_scan_begun(image);
                left = image->restart;
            }
            left -= (image->restart != 0u) ? 1u : 0u;
            if (alone)
            {
                if (!jpeg_block_read(image, image->scanned[0], column, row))
                {
                    return 0;
                }
                continue;
            }
            for (unsigned int one = 0u; one < image->scanned_parts; one += 1u)
            {
                JpegPart *const part = image->scanned[one];
                for (unsigned int block = 0u; block < (part->across * part->down); block += 1u)
                {
                    if (!jpeg_block_read(image, part, (column * part->across) + (block % part->across),
                                         (row * part->down) + (block / part->across)))
                    {
                        return 0;
                    }
                }
            }
        }
    }
    return 1;
}

// The marker `type` with `length` bytes of `data` read into the image. 1, or 0 where it does not read or the call does
// not read its form
static int jpeg_marker_read(JpegImage *image, unsigned int type, const unsigned char *data, unsigned long long length)
{
    switch (type)
    {
    case JPEG_DQT:
        return jpeg_steps_read(image, data, length);
    case JPEG_DHT:
        return jpeg_codes_read(image, data, length);
    case JPEG_DRI:
        image->restart = (length >= 2ULL) ? jpeg_half(data) : 0u;
        return length >= 2ULL;
    case JPEG_SOF0:
    case JPEG_SOF1:
    case JPEG_SOF2:
        image->progressive = type == JPEG_SOF2;
        return jpeg_frame_read(image, data, length);
    case JPEG_APP0:
        if ((length >= 12ULL) && (memor.cmp(&(MemoriaCfg){.src = data, .other = "JFIF\0", .bytes = 5u}) == 0))
        {
            image->head.density_unit = data[7];
            image->head.density_across = jpeg_half(data + 8u);
            image->head.density_down = jpeg_half(data + 10u);
        }
        return 1;
    case JPEG_APP14:
        if ((length >= 12ULL) && (memor.cmp(&(MemoriaCfg){.src = data, .other = "Adobe", .bytes = 5u}) == 0))
        {
            image->adobe = 1;
            image->transform = data[11];
        }
        return 1;
    default:
        // the frames of the lossless and the arithmetic forms
        return (type < JPEG_SOF0) || (type > JPEG_SOF15) || (type == JPEG_JPG) || (type == JPEG_DAC);
    }
}

// The markers walked from the start of the file. The walk ends at the frame's end where `scans` is 0, so that the frame
// gives its size. Else it reads each scan up to the end of the image. A file that ends inside a scan keeps the
// blocks before the end. The answer is JPEG_READ or JPEG_UNREAD
static unsigned int jpeg_walked(JpegImage *image, int scans)
{
    if ((image->size < 4ULL) || (image->bytes[0] != 0xffu) || (image->bytes[1] != JPEG_SOI))
    {
        return JPEG_UNREAD;
    }
    // the count of bytes is a place in the file
    unsigned long long at = 2ULL;
    while (((at = jpeg_marker_next(image, at)) + 1ULL) < image->size)
    {
        const unsigned int type = image->bytes[at + 1ULL];
        at += 2ULL;
        if (type == JPEG_EOI)
        {
            break;
        }
        if ((type == JPEG_TEM) || (type == JPEG_SOI) || ((type >= JPEG_RST0) && (type <= JPEG_RST7)))
        {
            continue;
        }
        const unsigned long long length = ((image->size - at) >= 2ULL) ? jpeg_half(image->bytes + at) : 0ULL;
        if ((length < 2ULL) || (length > (image->size - at)))
        {
            break;
        }
        const unsigned char *const data = image->bytes + at + 2ULL;
        at += length;
        if (type != JPEG_SOS)
        {
            if (!jpeg_marker_read(image, type, data, length - 2ULL))
            {
                return JPEG_UNREAD;
            }
            continue;
        }
        if (!scans)
        {
            break;
        }
        if (!jpeg_scan_head_read(image, data, length - 2ULL))
        {
            return JPEG_UNREAD;
        }
        image->at = at;
        if (!jpeg_scan_read(image))
        {
            return JPEG_UNREAD;
        }
        image->scans += 1u;
        at = image->at;
    }
    image->head.inverted = image->adobe && (image->head.components == 4u);
    return (image->framed && (!scans || (image->scans != 0u))) ? JPEG_READ : JPEG_UNREAD;
}

// ---- the samples ----

// The eight values of `from`, `apart` places from one to the next, transformed back into `to` with the same places. The
// shares of each output are the cosines of T.81 over 2, in parts of 1 << 14. The result drops `shift` bits
static void jpeg_line_transformed(const long long *from, long long *to, unsigned int apart, unsigned int shift)
{
    // cos(k pi / 16) / 2 for k from 1 to 7, in parts of 1 << 14
    static const long long s_even[4][4] = {{5793LL, 7568LL, 5793LL, 3135LL},
                                           {5793LL, 3135LL, -5793LL, -7568LL},
                                           {5793LL, -3135LL, -5793LL, 7568LL},
                                           {5793LL, -7568LL, 5793LL, -3135LL}};
    static const long long s_odd[4][4] = {{8035LL, 6811LL, 4551LL, 1598LL},
                                          {6811LL, -1598LL, -8035LL, -4551LL},
                                          {4551LL, -8035LL, 1598LL, 6811LL},
                                          {1598LL, -4551LL, 6811LL, -8035LL}};
    const long long half = 1LL << (shift - 1u);
    for (unsigned int out = 0u; out < 4u; out += 1u)
    {
        const long long even = (from[0] * s_even[out][0]) + (from[2u * apart] * s_even[out][1]) +
                               (from[4u * apart] * s_even[out][2]) + (from[6u * apart] * s_even[out][3]);
        const long long odd = (from[apart] * s_odd[out][0]) + (from[3u * apart] * s_odd[out][1]) +
                              (from[5u * apart] * s_odd[out][2]) + (from[7u * apart] * s_odd[out][3]);
        to[out * apart] = (even + odd + half) >> shift;
        to[(7u - out) * apart] = ((even - odd) + half) >> shift;
    }
}

// The coefficients of `part` times its steps, transformed back into its plane of samples. The columns of a block keep
// three more bits for its rows
static void jpeg_part_transformed(const JpegPart *part)
{
    const unsigned long long stride = (unsigned long long)part->blocks_across * 8ULL;
    for (unsigned int row = 0u; row < part->blocks_down; row += 1u)
    {
        for (unsigned int column = 0u; column < part->blocks_across; column += 1u)
        {
            const short *const block =
                part->coefficient + ((((unsigned long long)row * part->blocks_across) + column) * JPEG_BLOCK);
            long long value[JPEG_BLOCK];
            long long columns[JPEG_BLOCK];
            long long rows[JPEG_BLOCK];
            for (unsigned int place = 0u; place < JPEG_BLOCK; place += 1u)
            {
                value[place] = (long long)block[place] * part->step[place];
            }
            for (unsigned int line = 0u; line < 8u; line += 1u)
            {
                jpeg_line_transformed(value + line, columns + line, 8u, 11u);
            }
            for (unsigned int line = 0u; line < 8u; line += 1u)
            {
                jpeg_line_transformed(columns + (8u * line), rows + (8u * line), 1u, 17u);
            }
            unsigned char *const sample =
                part->sample + ((unsigned long long)row * 8ULL * stride) + ((unsigned long long)column * 8ULL);
            for (unsigned int place = 0u; place < JPEG_BLOCK; place += 1u)
            {
                const long long level = rows[place] + 128LL;
                // a sample is a byte
                sample[((unsigned long long)(place / 8u) * stride) + (place % 8u)] =
                    (unsigned char)((level < 0LL) ? 0LL : ((level > 255LL) ? 255LL : level));
            }
        }
    }
}

// The two samples of a line that the pixel `at` stands between, and the share of the second. The line has `own` samples
// at `part` to every `most` pixels. The share is in parts of 2 * `most`
static void jpeg_between(unsigned int at, unsigned int part, unsigned int most, unsigned int own,
                         unsigned int place_out[2], unsigned int *share_out)
{
    // The middle of the pixel in the line of samples, less half a sample, in parts of 2 * most
    const unsigned int middle = ((2u * at) + 1u) * part;
    const unsigned int from = (middle > most) ? middle - most : 0u;
    const unsigned int first = from / (2u * most);
    place_out[0] = (first < own) ? first : own - 1u;
    place_out[1] = ((first + 1u) < own) ? first + 1u : own - 1u;
    *share_out = from % (2u * most);
}

// The sample of `part` for the pixel at `x` and `y` of the image. A component of the image's own size gives its sample
// there, and any other the mean of the four nearest by their distance
static unsigned int jpeg_sample(const JpegImage *image, const JpegPart *part, unsigned int x, unsigned int y)
{
    const unsigned long long stride = (unsigned long long)part->blocks_across * 8ULL;
    if ((part->across == image->most_across) && (part->down == image->most_down))
    {
        return part->sample[((unsigned long long)y * stride) + x];
    }
    unsigned int column[2];
    unsigned int row[2];
    unsigned int right = 0u;
    unsigned int under = 0u;
    jpeg_between(x, part->across, image->most_across,
                 jpeg_ceiling(image->head.width * part->across, image->most_across), column, &right);
    jpeg_between(y, part->down, image->most_down, jpeg_ceiling(image->head.height * part->down, image->most_down), row,
                 &under);
    const unsigned int across = 2u * image->most_across;
    const unsigned int down = 2u * image->most_down;
    const unsigned char *const upper = part->sample + ((unsigned long long)row[0] * stride);
    const unsigned char *const lower = part->sample + ((unsigned long long)row[1] * stride);
    const unsigned int above = (upper[column[0]] * (across - right)) + (upper[column[1]] * right);
    const unsigned int below = (lower[column[0]] * (across - right)) + (lower[column[1]] * right);
    return ((above * (down - under)) + (below * under) + ((across * down) / 2u)) / (across * down);
}

// `value` in parts of 1 << 16, rounded to a byte
static unsigned int jpeg_byte(int value)
{
    const int rounded = (value + 32768) >> 16;
    // the bound keeps a byte
    return (unsigned int)((rounded < 0) ? 0 : ((rounded > 255) ? 255 : rounded));
}

// The color of the pixel at `x` and `y`, opaque. YCbCr goes to RGB as JFIF gives it. CMYK goes to RGB by the light that
// each ink and the black leave
static Color jpeg_pixel(const JpegImage *image, unsigned int x, unsigned int y)
{
    unsigned int level[JPEG_PARTS] = {0u};
    for (unsigned int part = 0u; part < image->parts; part += 1u)
    {
        level[part] = jpeg_sample(image, &image->part[part], x, y);
    }
    if (image->parts == 1u)
    {
        return FORMATS_RGB(level[0], level[0], level[0]);
    }
    const int named = (image->part[0].name == 'R') && (image->part[1].name == 'G') && (image->part[2].name == 'B');
    const int mixed = image->adobe ? (image->transform != 0u) : ((image->parts == 3u) && !named);
    if (mixed)
    {
        // the levels are bytes, and the shares are those of JFIF in parts of 1 << 16
        const int luma = (int)level[0] * 65536;
        const int blue = (int)level[1] - 128;
        const int red = (int)level[2] - 128;
        level[0] = jpeg_byte(luma + (91881 * red));
        level[1] = jpeg_byte(luma - (22554 * blue) - (46802 * red));
        level[2] = jpeg_byte(luma + (116130 * blue));
    }
    if (image->parts == 4u)
    {
        const unsigned int black = image->head.inverted ? level[3] : 255u - level[3];
        for (unsigned int ink = 0u; ink < 3u; ink += 1u)
        {
            const unsigned int light = image->head.inverted ? level[ink] : 255u - level[ink];
            level[ink] = ((light * black) + 127u) / 255u;
        }
    }
    return FORMATS_RGB(level[0], level[1], level[2]);
}

// the pixels of the image put into the raster of `args`, `width` by `height`, each pixel of it the mean of its box
static void jpeg_boxes_read(const JpegCfg *args, const JpegImage *image, JpegBox *boxes, unsigned int width,
                            unsigned int height)
{
    unsigned int y = 0u;
    for (unsigned int row = 0u; row < height; row += 1u)
    {
        memor.set(&(MemoriaCfg){.dst = boxes, .val = 0, .bytes = (unsigned long long)width * sizeof(JpegBox)});
        // the rows of the image whose place in the raster is this row
        for (; (y < image->head.height) && ((((unsigned long long)y * height) / image->head.height) == row); y += 1u)
        {
            for (unsigned int x = 0u; x < image->head.width; x += 1u)
            {
                const Color color = jpeg_pixel(image, x, y);
                JpegBox *const box = &boxes[((unsigned long long)x * width) / image->head.width];
                box->red += RED_OF(color);
                box->green += GREEN_OF(color);
                box->blue += BLUE_OF(color);
                box->count += 1ULL;
            }
        }
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            const JpegBox *const box = &boxes[x];
            const unsigned long long half = box->count / 2ULL;
            // each mean is at most 255, and each box holds a pixel, as the raster is no larger than the image
            args->raster->pixels[((unsigned long long)row * width) + x] =
                FORMATS_RGB((unsigned int)((box->red + half) / box->count), (unsigned int)((box->green + half) / box->count),
                            (unsigned int)((box->blue + half) / box->count));
        }
    }
}

unsigned int jpeg_head(const JpegCfg *args)
{
    JpegImage image;
    memor.set(&(MemoriaCfg){.dst = &image, .val = 0, .bytes = sizeof(image)});
    image.bytes = args->bytes;
    image.size = args->size;
    const unsigned int walked = jpeg_walked(&image, 0);
    if (walked == JPEG_READ)
    {
        *args->head = image.head;
    }
    return walked;
}

unsigned int jpeg_read(const JpegCfg *args)
{
    JpegImage image;
    memor.set(&(MemoriaCfg){.dst = &image, .val = 0, .bytes = sizeof(image)});
    image.bytes = args->bytes;
    image.size = args->size;
    if (jpeg_walked(&image, 0) != JPEG_READ)
    {
        return JPEG_UNREAD;
    }
    // the raster's size: the image's own, or the largest inside the bound with its shape
    unsigned int width = image.head.width;
    unsigned int height = image.head.height;
    if ((width > args->width_max) || (height > args->height_max))
    {
        const int across = ((unsigned long long)image.head.width * args->height_max) >=
                           ((unsigned long long)image.head.height * args->width_max);
        // each side is at most its bound
        width = across ? args->width_max
                       : (unsigned int)(((unsigned long long)image.head.width * args->height_max) / image.head.height);
        height = across ? (unsigned int)(((unsigned long long)image.head.height * args->width_max) / image.head.width)
                        : args->height_max;
        width = (width == 0u) ? 1u : width;
        height = (height == 0u) ? 1u : height;
    }
    if (((unsigned long long)width * height) > args->capacity)
    {
        return JPEG_LARGE;
    }
    // One cell of this call: the boxes of a row of the raster, then the coefficients of each component, then the samples
    // of each
    const unsigned long long boxes_bytes = (unsigned long long)width * sizeof(JpegBox);
    unsigned long long samples = 0ULL;
    for (unsigned int part = 0u; part < image.parts; part += 1u)
    {
        samples += (unsigned long long)image.part[part].blocks_across * image.part[part].blocks_down * JPEG_BLOCK;
    }
    unsigned char *const cell =
        g_platform_guard->temporary_buf_alloc(boxes_bytes + (samples * (sizeof(short) + 1ULL)), args->owner);
    if (cell == NULL)
    {
        return JPEG_NO_CELL;
    }
    short *coefficient = (short *)(void *)(cell + boxes_bytes);
    unsigned char *sample = cell + boxes_bytes + (samples * sizeof(short));
    memor.set(&(MemoriaCfg){.dst = coefficient, .val = 0, .bytes = samples * sizeof(short)});
    // the second walk reads the markers from the start, and each component then takes its place in the cell
    const JpegImage framed = image;
    memor.set(&(MemoriaCfg){.dst = &image, .val = 0, .bytes = sizeof(image)});
    image.bytes = args->bytes;
    image.size = args->size;
    for (unsigned int part = 0u; part < framed.parts; part += 1u)
    {
        const unsigned long long count =
            (unsigned long long)framed.part[part].blocks_across * framed.part[part].blocks_down * JPEG_BLOCK;
        image.part[part].coefficient = coefficient;
        image.part[part].sample = sample;
        coefficient += count;
        sample += count;
    }
    const unsigned int answer = jpeg_walked(&image, 1);
    if (answer == JPEG_READ)
    {
        for (unsigned int part = 0u; part < image.parts; part += 1u)
        {
            jpeg_part_transformed(&image.part[part]);
        }
        jpeg_boxes_read(args, &image, (JpegBox *)(void *)cell, width, height);
        args->raster->width = width;
        args->raster->height = height;
    }
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}
