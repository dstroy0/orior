// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// png_art.c: the parts of art drawn as PNG files. A path becomes the chain of its part, with its frame index cut from
// the end of its file name. The parts sort through the sort of the decoder in a cell of the temporary tier, as the
// regions of an atlas do (atlas.c). Then each find is a binary search. The read of a PNG takes its size from the head
// chunk, then reads its pixels through the reader of the window (png.h)
#include "png_art.h"
#include "../../formats/png/png.h"
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the end of the path of a PNG, and its bytes
static const char s_png_end[] = ".png";
#define PNG_ART_END_BYTES 4u
// the bytes that no link of a chain holds, and the digits of an index
static const char s_not_link[] = "\t\r\"";
static const char s_decimal[] = "0123456789";
// the bytes of the head of a PNG up to the end of its width and its height
#define PNG_ART_HEAD_BYTES 24u

// the order of two parts: by name, then by index
static int png_part_order(const void *left, const void *right)
{
    const Reddo2dPngPart *const one = (const Reddo2dPngPart *)left;
    const Reddo2dPngPart *const other = (const Reddo2dPngPart *)right;
    const int names =
        (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->name, .other = other->name, .bytes = REDDO2D_CHAIN_BYTES);
    return (names != 0) ? names : ((one->index < other->index) ? -1 : ((one->index > other->index) ? 1 : 0));
}

// each byte `from` of the `length` bytes at `text` put as a dot, each found by a jump to it
static void png_art_dotted(char *text, unsigned int length, char from)
{
    unsigned int at = 0u;
    while (at < length)
    {
        const char *const found =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + at, .cap = length - at, .byte = (embed_u8)from);
        if (found == EMBED_NULL)
        {
            return;
        }
        // the byte lies inside the text
        const unsigned int place = (unsigned int)(found - text);
        text[place] = '.';
        at = place + 1u;
    }
}

unsigned int reddo2d_png_part_named(const Reddo2dPngArtCfg *args)
{
    const char *const path = args->path;
    const unsigned int length = args->length;
    if ((length <= PNG_ART_END_BYTES) ||
        !EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = path + length - PNG_ART_END_BYTES, .cap = PNG_ART_END_BYTES,
                    .other = s_png_end, .ci = 1))
    {
        return REDDO2D_UNKNOWN;
    }
    const unsigned int body = length - PNG_ART_END_BYTES;
    if (EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = path, .cap = body, .other = s_not_link) != (embed_word)body)
    {
        return REDDO2D_UNKNOWN;
    }
    // the digits after the last `_` of the path, where nothing but digits follows it, give the index
    const char *const mark = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = body, .byte = '_');
    // the mark lies inside the path
    const unsigned int mark_at = (mark != EMBED_NULL) ? (unsigned int)(mark - path) : body;
    const unsigned int digits = (mark != EMBED_NULL) ? (body - mark_at - 1u) : 0u;
    const unsigned int framed = (digits != 0u) && (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = path + mark_at + 1u,
                                                              .cap = digits, .other = s_decimal) == (embed_word)digits);
    if ((framed == 1u) && (digits > REDDO2D_PNG_INDEX_DIGITS))
    {
        return REDDO2D_RANGE;
    }
    const unsigned int name_length = (framed == 1u) ? mark_at : body;
    if (name_length >= REDDO2D_CHAIN_BYTES)
    {
        return REDDO2D_TEXT_LONG;
    }
    Reddo2dPngPart *const part = args->part_out;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = part, .val = 0, .bytes = EMBED_SIZEOF(*part));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = part->name, .src = path, .bytes = name_length);
    png_art_dotted(part->name, name_length, '/');
    png_art_dotted(part->name, name_length, '\\');
    const unsigned int empty_link =
        (name_length == 0u) || (part->name[0] == '.') || (part->name[name_length - 1u] == '.') ||
        EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = part->name, .cap = name_length, .other = "..", .other_len = 2u);
    if (empty_link == 1u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = part, .val = 0, .bytes = EMBED_SIZEOF(*part));
        return REDDO2D_UNKNOWN;
    }
    char number[REDDO2D_PNG_INDEX_DIGITS + 1u] = {0};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = number, .src = path + mark_at + 1u, .bytes = (framed == 1u) ? digits : 0u);
    // an index of REDDO2D_PNG_INDEX_DIGITS digits lies far inside an embed_i32
    part->index = (framed == 1u) ? (embed_i32)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = number,
                                                         .end = EMBED_NULL, .base = 10u)
                                 : -1;
    part->file = args->file;
    return REDDO2D_READ;
}

unsigned int reddo2d_png_parts_sorted(const Reddo2dPngArtCfg *args)
{
    Reddo2dPngPart *const parts = args->parts;
    const unsigned int count = args->count;
    if (count >= 2u)
    {
        void *const spare = g_platform_guard->temporary_buf_alloc(
            (unsigned long long)count * EMBED_SIZEOF(Reddo2dPngPart), args->owner);
        if (spare == EMBED_NULL)
        {
            return REDDO2D_NO_CELL;
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = parts, .bytes = EMBED_SIZEOF(Reddo2dPngPart), .scratch = spare,
                         .count = count, .order = png_part_order);
        g_platform_guard->buf_release(spare, args->owner);
    }

    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int same =
            (at != 0u) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = parts[at - 1u].name, .other = parts[at].name,
                                      .bytes = REDDO2D_CHAIN_BYTES) == 0);
        if ((same == 1u) && (parts[at - 1u].index == parts[at].index))
        {
            *args->refused_out = at;
            return REDDO2D_TWICE;
        }
    }
    return REDDO2D_READ;
}

unsigned int reddo2d_png_part_found(const Reddo2dPngArtCfg *args)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->name, .cap = REDDO2D_CHAIN_BYTES);
    if (length >= REDDO2D_CHAIN_BYTES)
    {
        return REDDO2D_NONE;
    }
    Reddo2dPngPart key;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &key, .val = 0, .bytes = EMBED_SIZEOF(key));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key.name, .src = args->name, .bytes = length);
    key.index = args->index;
    unsigned int low = 0u;
    unsigned int high = args->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int below = png_part_order(&args->parts_read[middle], &key) < 0;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return ((low < args->count) && (png_part_order(&args->parts_read[low], &key) == 0)) ? low : REDDO2D_NONE;
}

unsigned int reddo2d_png_part_imaged(const Reddo2dPngArtCfg *args)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->name, .cap = REDDO2D_CHAIN_BYTES);
    const unsigned int alone = EMBED_CALL(reddo2d_png_art.found, Reddo2dPngArtCfg, .parts_read = args->parts_read,
                                          .count = args->count, .name = args->name, .index = -1);
    // the name as the path of its file gives the part that the art has for that file
    char path[REDDO2D_CHAIN_BYTES + PNG_ART_END_BYTES];
    Reddo2dPngPart part;
    if ((alone != REDDO2D_NONE) || (length >= REDDO2D_CHAIN_BYTES))
    {
        return alone;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path, .src = args->name, .bytes = length);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path + length, .src = s_png_end, .bytes = PNG_ART_END_BYTES);
    // the name is below REDDO2D_CHAIN_BYTES bytes
    const unsigned int named = EMBED_CALL(reddo2d_png_art.named, Reddo2dPngArtCfg, .path = path,
                                          .length = (unsigned int)length + PNG_ART_END_BYTES, .part_out = &part);
    return (named != REDDO2D_READ) ? REDDO2D_NONE
                                   : EMBED_CALL(reddo2d_png_art.found, Reddo2dPngArtCfg, .parts_read = args->parts_read,
                                                .count = args->count, .name = part.name, .index = part.index);
}

unsigned int reddo2d_png_read(const Reddo2dPngArtCfg *args)
{
    const unsigned char *const bytes = args->bytes;
    if (args->size < PNG_ART_HEAD_BYTES)
    {
        return REDDO2D_NUMBER;
    }
    // the width and the height of the head chunk of a PNG, each four bytes with the high byte first
    const embed_u32 width = ((embed_u32)bytes[16] << 24u) | ((embed_u32)bytes[17] << 16u) |
                            ((embed_u32)bytes[18] << 8u) | (embed_u32)bytes[19];
    const embed_u32 height = ((embed_u32)bytes[20] << 24u) | ((embed_u32)bytes[21] << 16u) |
                             ((embed_u32)bytes[22] << 8u) | (embed_u32)bytes[23];
    if ((width == 0u) || (height == 0u) || (width > PNG_SIDE_MAX) || (height > PNG_SIDE_MAX))
    {
        return REDDO2D_NUMBER;
    }
    const embed_u64 pixels = (embed_u64)width * height;
    if (pixels > REDDO2D_PNG_PIXELS)
    {
        return REDDO2D_RANGE;
    }
    Raster *const raster = args->raster_out;
    // the pixels of a PNG of art are far inside the range of a size
    const embed_word bytes_of = (embed_word)pixels * EMBED_SIZEOF(Color);
    *raster =
        (Raster){.pixels = (args->persistent != 0u) ? g_platform_guard->persistent_buf_alloc(bytes_of, args->owner)
                                                    : g_platform_guard->temporary_buf_alloc(bytes_of, args->owner)};
    if (raster->pixels == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    const unsigned int answer =
        EMBED_CALL(png_read, PngCfg, .bytes = bytes, .size = args->size, .raster = raster, .capacity = pixels,
                   .width_max = width, .height_max = height, .owner = args->owner);
    if (answer != PNG_READ)
    {
        g_platform_guard->buf_release(raster->pixels, args->owner);
        raster->pixels = EMBED_NULL;
    }
    return (answer == PNG_READ) ? REDDO2D_READ : ((answer == PNG_NO_CELL) ? REDDO2D_NO_CELL : REDDO2D_NUMBER);
}
