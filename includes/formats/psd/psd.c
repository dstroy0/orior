// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// psd.c: the parts of a PSD file. Its numbers have their high byte first. The head has the size, then the empty
// parts of the colors and of the resources, then the count of the layers. The records of the layers follow, each with
// one length for a file. Each call works in the room of its caller.
//
// The name of a layer goes into its record twice, and the second one is UTF-16 (`luni`). The bytes of that block that a
// short name leaves are 0
#include "psd.h"

#include "../../codecs/deflate/deflate.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

// The bytes of a record before its extra data, those of the empty mask and ranges, and those of a block before its data
#define PSD_RECORD_FIXED 58u
#define PSD_EXTRA_EMPTY 8u
#define PSD_BLOCK_HEAD 12u
// the bytes that the lengths in the head do not count: all up to the count of the layers
#define PSD_COUNT_AT 42u
// the bytes of the code before a channel, and those of a zlib stream round its deflate
#define PSD_CODE_BYTES 2ULL
#define PSD_ZLIB_AROUND 6ULL
// The most bytes of a run and of a literal of PackBits. The fewest equal bytes that a run takes out of a literal
#define PSD_RUN_MAX 128u
#define PSD_RUN_LEAST 3u
// the most bytes that a length of the format holds
#define PSD_SIZE_MAX 0xffffffffULL
// the flags of a layer: bit 1 hides it, and bit 3 is 1 in each file after version 4
#define PSD_HIDDEN 0x02u
#define PSD_FLAGS 0x08u
// the character that stands for bytes that are not UTF-8
#define PSD_UNREAD 0xfffdu

_Static_assert(PSD_RECORD_BYTES == (PSD_RECORD_FIXED + PSD_EXTRA_EMPTY + (PSD_NAME_MAX + 1u) + PSD_BLOCK_HEAD + 4u +
                                    (2u * (PSD_NAME_MAX + 1u))),
               "psd.h: PSD_RECORD_BYTES must hold the record of the longest name");

// the numbers of the channels of a layer, and how far each is in a color
static const unsigned int s_channels[PSD_CHANNELS] = {0xffffu, 0u, 1u, 2u};
static const unsigned int s_shifts[PSD_CHANNELS] = {24u, 16u, 8u, 0u};
// the order of the channels of the merged image: red, green, blue, and alpha last
static const unsigned int s_merged[PSD_CHANNELS] = {1u, 2u, 3u, 0u};
static const char s_blends[4][5] = {"norm", "lddg", "mul ", "scrn"};

// where the next bytes go
typedef struct
{
    unsigned char *out;
    unsigned long long at;
} PsdLine;

// the raster and the channel that a deflate reads
typedef struct
{
    const Raster *raster;
    unsigned int shift;
} PsdPlane;

static void psd_word(PsdLine *line, unsigned int value)
{
    line->at +=
        EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = line->out + line->at, .val = value, .width = MMGR_ENDIAN_32);
}

static void psd_half(PsdLine *line, unsigned int value)
{
    line->at +=
        EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = line->out + line->at, .val = value, .width = MMGR_ENDIAN_16);
}

static void psd_bytes(PsdLine *line, const void *from, embed_word count)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line->out + line->at, .src = from, .bytes = count);
    line->at += count;
}

static void psd_zeros(PsdLine *line, embed_word count)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = line->out + line->at, .val = 0u, .bytes = count);
    line->at += count;
}

// `count` up to the next multiple of 4
static unsigned int psd_fours(unsigned int count)
{
    return (count + 3u) & ~3u;
}

// The bytes of the extra data of a record whose name has `names` bytes at most
static unsigned int psd_extra(unsigned int names)
{
    return PSD_EXTRA_EMPTY + psd_fours(1u + names) + PSD_BLOCK_HEAD + psd_fours(4u + (2u * names));
}

// 1 where the size, the count and the names of `args` are inside the format
static int psd_whole(const PsdCfg *args)
{
    return (args->layers != 0u) && (args->layers <= PSD_LAYERS_MAX) && (args->names <= PSD_NAME_MAX);
}

static int psd_sized(const PsdCfg *args)
{
    return (args->width != 0u) && (args->height != 0u) && (args->width <= PSD_SIDE_MAX) &&
           (args->height <= PSD_SIDE_MAX) && (args->encoding <= PSD_ZLIB) && (args->level <= DEFLATE_LEVEL_STORED);
}

unsigned long long psd_start(const PsdCfg *args)
{
    return psd_whole(args)
               ? (PSD_HEAD_BYTES + ((unsigned long long)args->layers * (PSD_RECORD_FIXED + psd_extra(args->names))))
               : 0ULL;
}

unsigned long long psd_place(const PsdCfg *args)
{
    return PSD_HEAD_BYTES + ((unsigned long long)args->layer * (PSD_RECORD_FIXED + psd_extra(args->names)));
}

// The most bytes of one channel with its code. A row of PackBits has 2 bytes for its count, and one byte more for each
// PSD_RUN_MAX of its own
static unsigned long long psd_channel_bound(const PsdCfg *args, unsigned int encoding)
{
    // both sides widen before the product
    const unsigned long long plane = (unsigned long long)args->width * args->height;
    const unsigned long long row = 2ULL + args->width + ((args->width + PSD_RUN_MAX - 1u) / PSD_RUN_MAX);
    const unsigned long long packed = (encoding == PSD_RLE) ? (row * args->height) : plane;
    return PSD_CODE_BYTES + ((encoding == PSD_ZLIB) ? (deflate_raw_bound(plane) + PSD_ZLIB_AROUND) : packed);
}

// each bound ends with the room of one row, which PackBits reads its bytes from
unsigned long long psd_layer_bound(const PsdCfg *args)
{
    return psd_sized(args) ? ((psd_channel_bound(args, args->encoding) * PSD_CHANNELS) + args->width) : 0ULL;
}

unsigned long long psd_merged_bound(const PsdCfg *args)
{
    const unsigned int encoding = (args->encoding == PSD_RAW) ? PSD_RAW : PSD_RLE;
    return psd_sized(args) ? ((psd_channel_bound(args, encoding) * PSD_CHANNELS) + args->width) : 0ULL;
}

// The `bytes` bytes of a channel from the pixel `from` on put into `to`
static void psd_plane_put(const PsdPlane *plane, unsigned long long from, unsigned long long bytes, unsigned char *to)
{
    const Color *const pixels = plane->raster->pixels + from;
    for (unsigned long long at = 0ULL; at < bytes; at += 1ULL)
    {
        // the low byte of the shifted color is the channel
        to[at] = (unsigned char)(pixels[at] >> plane->shift);
    }
}

// the call above as the filler of the deflate
static void psd_plane_filled(void *context, void *room, unsigned long long from, unsigned long long bytes,
                             unsigned char *to)
{
    (void)room;
    psd_plane_put((const PsdPlane *)context, from, bytes, to);
}

// The literal of the `count` bytes at `from`, in parts of PSD_RUN_MAX at most
static void psd_literal(PsdLine *line, const unsigned char *from, unsigned int count)
{
    for (unsigned int at = 0u; at < count;)
    {
        const unsigned int part = ((count - at) < PSD_RUN_MAX) ? (count - at) : PSD_RUN_MAX;
        // a part is from 1 to 128
        line->out[line->at] = (unsigned char)(part - 1u);
        line->at += 1ULL;
        psd_bytes(line, from + at, part);
        at += part;
    }
}

// The PackBits of the `count` bytes at `row`. Each step goes from one run of equal bytes to the next
static void psd_row_packed(PsdLine *line, const unsigned char *row, unsigned int count)
{
    unsigned int literal = 0u;
    unsigned int at = 0u;
    while (at < count)
    {
        // the run is inside the row, and fits an unsigned int
        unsigned int run =
            (unsigned int)EMBED_CALL(memor.run, MemoriaCfg, .src = row + at, .bytes = count - at, .val = row[at]);
        if (run < PSD_RUN_LEAST)
        {
            at += run;
            continue;
        }
        psd_literal(line, row + literal, at - literal);
        while (run >= PSD_RUN_LEAST)
        {
            const unsigned int part = (run < PSD_RUN_MAX) ? run : PSD_RUN_MAX;
            // a run of 2 to 128 bytes is 257 less its count
            line->out[line->at] = (unsigned char)(257u - part);
            line->out[line->at + 1ULL] = row[at];
            line->at += 2ULL;
            at += part;
            run -= part;
        }
        // one or two bytes that a long run leaves begin the next literal
        literal = at;
        at += run;
    }
    psd_literal(line, row + literal, count - literal);
}

// The rows of the channel `plane` at the line, with their counts from `counts` on. `row` has the room of one row
static void psd_rows_packed(PsdLine *line, const PsdPlane *plane, unsigned long long counts, unsigned char *row)
{
    PsdLine count = {.out = line->out, .at = counts};
    for (unsigned int at = 0u; at < plane->raster->height; at += 1u)
    {
        const unsigned long long before = line->at;
        psd_plane_put(plane, (unsigned long long)at * plane->raster->width, plane->raster->width, row);
        psd_row_packed(line, row, plane->raster->width);
        // a row of 30000 bytes and its PackBits fit 16 bits
        psd_half(&count, (unsigned int)(line->at - before));
    }
}

// The zlib stream of the channel `plane` at the line, of `bound` bytes at most, by the work of `level`. 1, or 0 where
// the pool has no cell
static int psd_plane_deflated(PsdLine *line, PsdPlane *plane, unsigned long long bound, unsigned int level)
{
    unsigned int adler = 0u;
    const unsigned long long bytes = (unsigned long long)plane->raster->width * plane->raster->height;
    psd_half(line, 0x7801u);
    const long long packed = deflate_raw_encode(&(DeflateRequest){.filled = psd_plane_filled,
                                                                  .context = plane,
                                                                  .in_bytes = bytes,
                                                                  .out = line->out + line->at,
                                                                  .out_capacity = bound,
                                                                  .adler_out = &adler,
                                                                  .level = level});
    if (packed == ENGINE_BYTES_ERROR)
    {
        return 0;
    }
    // a count that is not the error is not negative
    line->at += (unsigned long long)packed;
    psd_word(line, adler);
    return 1;
}

unsigned int psd_layer(const PsdCfg *args)
{
    const unsigned long long bound = psd_layer_bound(args);
    if ((bound == 0ULL) || (args->room < bound))
    {
        return (bound == 0ULL) ? PSD_RANGE : PSD_LARGE;
    }
    PsdLine line = {.out = args->out};
    unsigned char *const row = args->out + (bound - args->width);
    int whole = 1;
    for (unsigned int channel = 0u; whole && (channel < PSD_CHANNELS); channel += 1u)
    {
        PsdPlane plane = {.raster = args->raster, .shift = s_shifts[channel]};
        const unsigned long long from = line.at;
        psd_half(&line, args->encoding);
        if (args->encoding == PSD_RLE)
        {
            const unsigned long long counts = line.at;
            line.at += 2ULL * args->height;
            psd_rows_packed(&line, &plane, counts, row);
        }
        else if (args->encoding == PSD_ZLIB)
        {
            whole = psd_plane_deflated(
                &line, &plane, psd_channel_bound(args, PSD_ZLIB) - PSD_CODE_BYTES - PSD_ZLIB_AROUND, args->level);
        }
        else
        {
            const unsigned long long bytes = (unsigned long long)args->width * args->height;
            psd_plane_put(&plane, 0ULL, bytes, line.out + line.at);
            line.at += bytes;
        }
        // a channel of 30000 by 30000 pixels is under 4 GiB
        args->sizes[channel] = (unsigned int)(line.at - from);
    }
    *args->size_out = whole ? line.at : *args->size_out;
    return whole ? PSD_WRITTEN : PSD_NO_CELL;
}

unsigned int psd_merged(const PsdCfg *args)
{
    const unsigned long long bound = psd_merged_bound(args);
    if ((bound == 0ULL) || (args->room < bound))
    {
        return (bound == 0ULL) ? PSD_RANGE : PSD_LARGE;
    }
    const unsigned int encoding = (args->encoding == PSD_RAW) ? PSD_RAW : PSD_RLE;
    PsdLine line = {.out = args->out};
    unsigned char *const row = args->out + (bound - args->width);
    psd_half(&line, encoding);
    // the counts of the rows of all channels come before the first row
    const unsigned long long counts = line.at;
    line.at += (encoding == PSD_RLE) ? (2ULL * args->height * PSD_CHANNELS) : 0ULL;
    for (unsigned int channel = 0u; channel < PSD_CHANNELS; channel += 1u)
    {
        PsdPlane plane = {.raster = args->raster, .shift = s_shifts[s_merged[channel]]};
        if (encoding == PSD_RLE)
        {
            psd_rows_packed(&line, &plane, counts + (2ULL * args->height * channel), row);
        }
        else
        {
            const unsigned long long bytes = (unsigned long long)args->width * args->height;
            psd_plane_put(&plane, 0ULL, bytes, line.out + line.at);
            line.at += bytes;
        }
    }
    *args->size_out = line.at;
    return PSD_WRITTEN;
}

// The character of the `left` bytes of UTF-8 at `from`, and its bytes into `taken`. A sequence that UTF-8 does not have
// gives PSD_UNREAD and takes one byte
static unsigned int psd_character(const unsigned char *from, embed_word left, embed_word *taken)
{
    const unsigned int first = from[0];
    const embed_word length = (first < 0x80u) ? 1u : ((first < 0xe0u) ? 2u : ((first < 0xf0u) ? 3u : 4u));
    static const unsigned int s_least[5] = {0u, 0u, 0x80u, 0x800u, 0x10000u};
    int whole = (length <= left) && ((first < 0x80u) || ((first >= 0xc2u) && (first < 0xf5u)));
    unsigned int character = (length == 1u) ? first : (first & (0x7fu >> length));
    for (embed_word at = 1u; whole && (at < length); at += 1u)
    {
        whole = (from[at] & 0xc0u) == 0x80u;
        character = (character << 6u) | (from[at] & 0x3fu);
    }
    whole = whole && (character >= s_least[length]) && (character < 0x110000u) && ((character & ~0x7ffu) != 0xd800u);
    *taken = whole ? length : 1u;
    return whole ? character : PSD_UNREAD;
}

// The `length` bytes of UTF-8 at `name` put as UTF-16, with their count of units first
static void psd_units(PsdLine *line, const char *name, embed_word length)
{
    PsdLine count = *line;
    unsigned int units = 0u;
    line->at += 4ULL;
    for (embed_word at = 0u; at < length;)
    {
        embed_word taken = 1u;
        const unsigned int character = psd_character((const unsigned char *)name + at, length - at, &taken);
        const unsigned int past = character - 0x10000u;
        const int paired = character >= 0x10000u;
        psd_half(line, paired ? (0xd800u | (past >> 10u)) : character);
        if (paired)
        {
            psd_half(line, 0xdc00u | (past & 0x3ffu));
        }
        units += paired ? 2u : 1u;
        at += taken;
    }
    psd_word(&count, units);
}

unsigned int psd_record(const PsdCfg *args)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->name, .cap = PSD_NAME_MAX + 1u);
    const unsigned int extra = psd_extra(args->names);
    if (!psd_whole(args) || !psd_sized(args) || (length > args->names) || (args->blend > PSD_SCREEN))
    {
        return PSD_RANGE;
    }
    if (args->room < ((unsigned long long)PSD_RECORD_FIXED + extra))
    {
        return PSD_LARGE;
    }
    PsdLine line = {.out = args->out};
    // the top, the left, the foot and the right
    psd_word(&line, 0u);
    psd_word(&line, 0u);
    psd_word(&line, args->height);
    psd_word(&line, args->width);
    psd_half(&line, PSD_CHANNELS);
    for (unsigned int channel = 0u; channel < PSD_CHANNELS; channel += 1u)
    {
        psd_half(&line, s_channels[channel]);
        psd_word(&line, args->sizes[channel]);
    }
    psd_bytes(&line, "8BIM", 4u);
    psd_bytes(&line, s_blends[args->blend], 4u);
    // the opacity, the clip, the flags and a zero byte
    const unsigned int flags = PSD_FLAGS | ((args->shown != 0u) ? 0u : PSD_HIDDEN);
    psd_word(&line, 0xff000000u | (flags << 8u));
    psd_word(&line, extra);
    psd_zeros(&line, PSD_EXTRA_EMPTY);
    // a name has PSD_NAME_MAX bytes at most, which one byte holds
    const unsigned int short_name = psd_fours(1u + (unsigned int)length);
    line.out[line.at] = (unsigned char)length;
    line.at += 1ULL;
    psd_bytes(&line, args->name, length);
    psd_zeros(&line, short_name - 1u - length);
    psd_bytes(&line, "8BIMluni", 8u);
    const unsigned int block = extra - PSD_EXTRA_EMPTY - short_name - PSD_BLOCK_HEAD;
    psd_word(&line, block);
    const unsigned long long end = line.at + block;
    psd_units(&line, args->name, length);
    // the units of a name are not more than its bytes, and thus end inside the block
    psd_zeros(&line, (embed_word)(end - line.at));
    *args->size_out = line.at;
    return PSD_WRITTEN;
}

unsigned int psd_end(const PsdCfg *args)
{
    // the layers end at an even byte, and each part before the channels has an even count of bytes
    const embed_word zeros = 4u + (embed_word)(args->bytes & 1ULL);
    if (args->room < zeros)
    {
        return PSD_LARGE;
    }
    PsdLine line = {.out = args->out};
    psd_zeros(&line, zeros);
    *args->size_out = line.at;
    return PSD_WRITTEN;
}

unsigned int psd_head(const PsdCfg *args)
{
    if (!psd_whole(args) || !psd_sized(args))
    {
        return PSD_RANGE;
    }
    // the count of the layers, their records and their channels, up to an even byte
    const unsigned long long layers = (psd_start(args) - PSD_COUNT_AT) + args->bytes + (args->bytes & 1ULL);
    if ((args->room < PSD_HEAD_BYTES) || ((layers + 8ULL) > PSD_SIZE_MAX))
    {
        return PSD_LARGE;
    }
    PsdLine line = {.out = args->out};
    psd_bytes(&line, "8BPS", 4u);
    psd_half(&line, 1u);
    psd_zeros(&line, 6u);
    psd_half(&line, PSD_CHANNELS);
    psd_word(&line, args->height);
    psd_word(&line, args->width);
    // the bits of a channel, and the mode RGB
    psd_half(&line, 8u);
    psd_half(&line, 3u);
    // no table of colors and no resources
    psd_zeros(&line, 8u);
    // both lengths are inside PSD_SIZE_MAX, as checked
    psd_word(&line, (unsigned int)(layers + 8ULL));
    psd_word(&line, (unsigned int)layers);
    // a negative count says that the alpha of the merged image is its cover
    psd_half(&line, 0x10000u - args->layers);
    *args->size_out = line.at;
    return PSD_WRITTEN;
}
