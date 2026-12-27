// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// psd_read.c: the read of a PSD file. Its numbers have their high byte first. The parts of the file are its head, the
// table of its colors, its resources, and its layers. The merged image follows, which this read leaves.
//
// Each read of a number goes through a cursor with an end. A read past that end gives 0 and marks the cursor as not
// whole. Thus the reads of a part need one test, at the end of the part
#include "psd_read.h"

#include "../../codecs/inflate/inflate.h"
#include "../../program/command_line/command_line_base_calls.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"
#include "psd.h"

// the bytes of the mark of a part, of the head, and of a guide
#define PSD_MARK_BYTES 4u
#define PSD_HEADER_BYTES 26u
#define PSD_GUIDE_BYTES 5u
// the number of the resource of the guides, and the bytes before the count of them
#define PSD_RESOURCE_GUIDES 1032u
#define PSD_GUIDES_BEFORE 12u
// the colors of a file: gray and RGB
#define PSD_COLORS_GRAY 1u
#define PSD_COLORS_RGB 3u
// the most channels of a layer, and the numbers of the channels that are not a color
#define PSD_CHANNELS_MAX 56u
#define PSD_CHANNEL_ALPHA 0xffffu
#define PSD_CHANNEL_MASK 0xfffeu
// the encoding of a plane that has the change of each pixel from the one before it, in a zlib stream
#define PSD_DELTA 3u
// the flags of a layer that does not show, and of a mask that is off
#define PSD_LAYER_HIDDEN 0x02u
#define PSD_MASK_OFF 0x02u
// the bytes of the place of a record, of a mask with its place, and of a divider with a blend mode
#define PSD_PLACE_BYTES 16ULL
#define PSD_MASK_PLACED 18u
#define PSD_DIVIDER_BLEND 12u
// the character that stands for a unit that is no character
#define PSD_UNPAIRED 0xfffdu

// a part of the file: its place now, its end, and 1 while each read was inside it
typedef struct
{
    const unsigned char *bytes;
    unsigned long long at;
    unsigned long long end;
    int whole;
} PsdCursor;

// the next `count` bytes of the part, or EMBED_NULL past its end
static const unsigned char *psd_taken(PsdCursor *cursor, unsigned long long count)
{
    cursor->whole = cursor->whole && (count <= (cursor->end - cursor->at));
    const unsigned char *const from = cursor->bytes + cursor->at;
    cursor->at += cursor->whole ? count : 0ULL;
    return cursor->whole ? from : EMBED_NULL;
}

static unsigned int psd_byte_read(PsdCursor *cursor)
{
    const unsigned char *const from = psd_taken(cursor, 1ULL);
    return (from != EMBED_NULL) ? from[0] : 0u;
}

static unsigned int psd_half_read(PsdCursor *cursor)
{
    const unsigned char *const from = psd_taken(cursor, 2ULL);
    // the read of 16 bits fits an unsigned int
    return (from != EMBED_NULL)
               ? (unsigned int)EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = from, .width = MMGR_ENDIAN_16)
               : 0u;
}

static unsigned int psd_word_read(PsdCursor *cursor)
{
    const unsigned char *const from = psd_taken(cursor, 4ULL);
    // the read of 32 bits fits an unsigned int
    return (from != EMBED_NULL)
               ? (unsigned int)EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = from, .width = MMGR_ENDIAN_32)
               : 0u;
}

// a length, which has 8 bytes where `large` is 1, and 4 bytes else
static unsigned long long psd_length_read(PsdCursor *cursor, unsigned int large)
{
    if (large == 0u)
    {
        return psd_word_read(cursor);
    }
    const unsigned char *const from = psd_taken(cursor, 8ULL);
    return (from != EMBED_NULL) ? EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = from, .width = MMGR_ENDIAN_64)
                                : 0ULL;
}

// the next `length` bytes as a part of their own, which the cursor passes
static PsdCursor psd_part_taken(PsdCursor *cursor, unsigned long long length)
{
    PsdCursor part = {.bytes = cursor->bytes, .at = cursor->at, .end = cursor->at, .whole = 0};
    part.whole = psd_taken(cursor, length) != EMBED_NULL;
    part.end = cursor->at;
    return part;
}

// 1 where the mark at `from` is `mark`. EMBED_NULL is no mark
static int psd_marked(const unsigned char *from, const char *mark)
{
    return (from != EMBED_NULL) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = from, .other = mark, .bytes = PSD_MARK_BYTES) == 0);
}

// the first guide of each direction in the resource `part` kept in `file`
static void psd_guides_read(PsdReadFile *file, PsdCursor *part)
{
    (void)psd_taken(part, PSD_GUIDES_BEFORE);
    const unsigned int count = psd_word_read(part);
    for (unsigned int at = 0u; part->whole && (at < count) && ((part->end - part->at) >= PSD_GUIDE_BYTES); at += 1u)
    {
        // Explicit cast keeps the bits of a place, which can be below 0
        const int place = (int)psd_word_read(part);
        // a guide with the direction 0 is vertical, and any other is horizontal
        const unsigned int across = (psd_byte_read(part) != 0u) ? 1u : 0u;
        file->guides[across] = (file->guided[across] != 0u) ? file->guides[across] : place;
        file->guided[across] = 1u;
    }
}

// the resources of the file, where the guides are. A resource that does not fit ends the read of them
static void psd_resources_read(PsdReadFile *file, PsdCursor *part)
{
    while (part->whole && ((part->end - part->at) >= PSD_MARK_BYTES) &&
           psd_marked(psd_taken(part, PSD_MARK_BYTES), "8BIM"))
    {
        const unsigned int number = psd_half_read(part);
        // a name has its count before it, and both have an even count of bytes
        const unsigned int named = psd_byte_read(part);
        (void)psd_taken(part, named + ((named + 1u) & 1u));
        const unsigned long long length = psd_word_read(part);
        PsdCursor own = psd_part_taken(part, length);
        (void)psd_taken(part, length & 1ULL);
        if (own.whole && (number == PSD_RESOURCE_GUIDES))
        {
            psd_guides_read(file, &own);
        }
    }
}

// the layers of the file at `cursor`: their count, the place of their records and the end of their pixels
static void psd_section_read(PsdReadFile *file, PsdCursor *cursor)
{
    // the layers and the global mask, then the layers alone
    PsdCursor section = psd_part_taken(cursor, psd_length_read(cursor, file->large));
    if (!section.whole || (section.at == section.end))
    {
        return;
    }
    PsdCursor layers = psd_part_taken(&section, psd_length_read(&section, file->large));
    // Explicit casts keep the sign of the count. A count below 0 tells of the alpha of the merged image
    const int count = (layers.at < layers.end) ? (int)(short)psd_half_read(&layers) : 0;
    file->layers = (unsigned int)((count < 0) ? -count : count);
    file->records = layers.at;
    file->end = layers.end;
    cursor->whole = layers.whole;
}

unsigned int psd_read_opened(const PsdReadCfg *args)
{
    PsdReadFile *const file = args->file;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = file, .val = 0, .bytes = EMBED_SIZEOF(*file));
    file->bytes = args->bytes;
    file->size = args->size;
    PsdCursor cursor = {.bytes = args->bytes, .end = args->size, .whole = 1};
    const int marked = (args->size >= PSD_HEADER_BYTES) && psd_marked(psd_taken(&cursor, PSD_MARK_BYTES), "8BPS");
    const unsigned int version = psd_half_read(&cursor);
    if (!marked || ((version != 1u) && (version != 2u)))
    {
        return PSD_READ_OTHER;
    }
    file->large = version - 1u;
    // six bytes with no use, and the count of the channels of the merged image
    (void)psd_taken(&cursor, 8ULL);
    file->height = psd_word_read(&cursor);
    file->width = psd_word_read(&cursor);
    const unsigned int depth = psd_half_read(&cursor);
    const unsigned int colors = psd_half_read(&cursor);
    if (depth != 8u)
    {
        return PSD_READ_DEPTH;
    }
    if ((colors != PSD_COLORS_GRAY) && (colors != PSD_COLORS_RGB))
    {
        return PSD_READ_COLORS;
    }
    file->gray = (colors == PSD_COLORS_GRAY) ? 1u : 0u;
    (void)psd_part_taken(&cursor, psd_word_read(&cursor));
    PsdCursor resources = psd_part_taken(&cursor, psd_word_read(&cursor));
    psd_resources_read(file, &resources);
    psd_section_read(file, &cursor);
    const int sized = (file->width != 0u) && (file->height != 0u) && (file->width <= PSD_READ_SIDE_MAX) &&
                      (file->height <= PSD_READ_SIDE_MAX);
    return (cursor.whole && sized) ? PSD_READ_WHOLE : PSD_READ_DAMAGED;
}

// the rectangle at the cursor: its top, its left, its foot and its right
static PsdReadRect psd_rect_read(PsdCursor *cursor)
{
    // Explicit casts keep the bits of each side, which can be below 0
    const long long top = (int)psd_word_read(cursor);
    const long long left = (int)psd_word_read(cursor);
    const long long height = (long long)(int)psd_word_read(cursor) - top;
    const long long width = (long long)(int)psd_word_read(cursor) - left;
    cursor->whole = cursor->whole && (width >= 0) && (height >= 0) && (width <= (long long)PSD_READ_SIDE_MAX) &&
                    (height <= (long long)PSD_READ_SIDE_MAX);
    // the sides are inside their bounds, as the line above checks
    return cursor->whole ? (PsdReadRect){(int)left, (int)top, (unsigned int)width, (unsigned int)height}
                         : (PsdReadRect){0, 0, 0u, 0u};
}

// the blend mode of the mark `mark`, PSD_NORMAL where psd.h has none
static unsigned int psd_blend_read(const unsigned char *mark)
{
    return psd_marked(mark, "lddg")   ? PSD_ADDITIVE
           : psd_marked(mark, "mul ") ? PSD_MULTIPLY
           : psd_marked(mark, "scrn") ? PSD_SCREEN
                                      : PSD_NORMAL;
}

// The name in the block `part`, as UTF-16 with the count of its units first, into `layer` as UTF-8. A name past its
// bound leaves the part not whole
static void psd_name_read(PsdReadLayer *layer, PsdCursor *part)
{
    const unsigned int units = psd_word_read(part);
    VerbaLinea line = mmgr_line_over(layer->name, EMBED_SIZEOF(layer->name));
    unsigned int high = 0u;
    for (unsigned int at = 0u; part->whole && (at < units); at += 1u)
    {
        const unsigned int unit = psd_half_read(part);
        const int low = (unit >= 0xdc00u) && (unit < 0xe000u);
        const int opens = (unit >= 0xd800u) && (unit < 0xdc00u);
        if ((high != 0u) && !low)
        {
            EMBED_CALL(line_character_internal.utf8_append, LineLetterCtx, .line = &line, .character = PSD_UNPAIRED);
        }
        const unsigned int pair = 0x10000u + ((high - 0xd800u) * 0x400u) + (unit - 0xdc00u);
        const unsigned int alone = low ? ((high != 0u) ? pair : PSD_UNPAIRED) : unit;
        // some programs put a 0 after the name
        if (!opens && (unit != 0u))
        {
            EMBED_CALL(line_character_internal.utf8_append, LineLetterCtx, .line = &line, .character = alone);
        }
        high = opens ? unit : 0u;
    }
    const int fits = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    part->whole = part->whole && fits;
}

// 1 where the length of the block `mark` has 8 bytes in a PSB file
static int psd_block_wide(const unsigned char *mark)
{
    static const char *const s_wide[13] = {"LMsk", "Lr16", "Lr32", "Layr", "Mt16", "Mt32", "Mtrn",
                                           "Alph", "FMsk", "lnk2", "FEid", "FXid", "PxSD"};
    int wide = 0;
    for (unsigned int at = 0u; at < 13u; at += 1u)
    {
        wide = wide || psd_marked(mark, s_wide[at]);
    }
    return wide;
}

// the divider of a group in the block `part`: the kind of the record, and the blend mode of the group where it has one
static void psd_divider_read(PsdReadLayer *layer, PsdCursor *part)
{
    const int blends = (part->end - part->at) >= PSD_DIVIDER_BLEND;
    const unsigned int type = psd_word_read(part);
    // a group is open or closed in the list of Photoshop, and the last type is its lower record
    layer->kind =
        ((type == 1u) || (type == 2u)) ? PSD_READ_GROUP : ((type == 3u) ? PSD_READ_GROUP_END : PSD_READ_LAYER);
    if (blends && psd_marked(psd_taken(part, PSD_MARK_BYTES), "8BIM"))
    {
        layer->blend = psd_blend_read(psd_taken(part, PSD_MARK_BYTES));
    }
}

// The id of the source of a smart object in the block `part`. With `placed` it is the block of files before the
// descriptors, whose id has one byte for its length. Else the id is the first value of the descriptor, a text in
// UTF-16. That id wins, as a file with both blocks has it too. A block of another form gives no id
static void psd_source_read(PsdReadLayer *layer, PsdCursor *part, int placed)
{
    // the mark of the block and its version
    (void)psd_taken(part, 2ULL * PSD_MARK_BYTES);
    int named = placed && (layer->source_bytes == 0ULL);
    unsigned long long length = named ? psd_byte_read(part) : 0ULL;
    if (!placed)
    {
        // the version of the descriptor, its name in UTF-16, its class, and the count of its values
        (void)psd_word_read(part);
        (void)psd_taken(part, 2ULL * psd_word_read(part));
        const unsigned int kind = psd_word_read(part);
        (void)psd_taken(part, (kind != 0u) ? kind : PSD_MARK_BYTES);
        (void)psd_word_read(part);
        // a key with the length 0 has the 4 bytes of a mark
        const int keyed = psd_word_read(part) == 0u;
        const int own = psd_marked(psd_taken(part, PSD_MARK_BYTES), "Idnt");
        named = psd_marked(psd_taken(part, PSD_MARK_BYTES), "TEXT") && keyed && own;
        length = named ? (2ULL * psd_word_read(part)) : 0ULL;
    }
    const unsigned long long at = part->at;
    if (named && (length != 0ULL) && (psd_taken(part, length) != EMBED_NULL))
    {
        layer->source_at = at;
        layer->source_bytes = length;
    }
}

// The blocks after the short name of a record. They are its name as UTF-16, the divider of a group, and the source of a
// smart object
static void psd_blocks_read(const PsdReadFile *file, PsdReadLayer *layer, PsdCursor *extra)
{
    int goes = 1;
    while (goes && extra->whole && ((extra->end - extra->at) >= PSD_DIVIDER_BLEND))
    {
        const unsigned char *const mark = psd_taken(extra, PSD_MARK_BYTES);
        const unsigned char *const name = psd_taken(extra, PSD_MARK_BYTES);
        goes = psd_marked(mark, "8BIM") || psd_marked(mark, "8B64");
        const unsigned int wide = ((file->large != 0u) && psd_block_wide(name)) ? 1u : 0u;
        const unsigned long long length = goes ? psd_length_read(extra, wide) : 0ULL;
        PsdCursor part = psd_part_taken(extra, length);
        // a block ends at an even byte, and the last one can end with the record
        (void)psd_taken(extra, (extra->at < extra->end) ? (length & 1ULL) : 0ULL);
        if (goes && psd_marked(name, "luni"))
        {
            psd_name_read(layer, &part);
            extra->whole = extra->whole && part.whole;
        }
        else if (goes && (psd_marked(name, "lsct") || psd_marked(name, "lsdk")))
        {
            psd_divider_read(layer, &part);
        }
        else if (goes && (psd_marked(name, "SoLd") || psd_marked(name, "SoLE") || psd_marked(name, "PlLd")))
        {
            psd_source_read(layer, &part, psd_marked(name, "PlLd"));
        }
    }
}

// the mask of a record in the part `part`
static void psd_mask_read(PsdReadLayer *layer, PsdCursor *part)
{
    if ((part->end - part->at) >= PSD_MASK_PLACED)
    {
        layer->mask = psd_rect_read(part);
        layer->outside = psd_byte_read(part);
        layer->masked = ((psd_byte_read(part) & PSD_MASK_OFF) == 0u) ? 1u : 0u;
    }
}

// the record at `cursor` into `layer`, with no place for its planes, as those come after the last record
static void psd_record_read(const PsdReadFile *file, PsdCursor *cursor, PsdReadLayer *layer)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = layer, .val = 0, .bytes = EMBED_SIZEOF(*layer));
    layer->place = psd_rect_read(cursor);
    const unsigned int channels = psd_half_read(cursor);
    cursor->whole = cursor->whole && (channels <= PSD_CHANNELS_MAX);
    // a channel has its number and its bytes
    (void)psd_taken(cursor, ((file->large != 0u) ? 10ULL : 6ULL) * channels);
    cursor->whole = cursor->whole && psd_marked(psd_taken(cursor, PSD_MARK_BYTES), "8BIM");
    layer->blend = psd_blend_read(psd_taken(cursor, PSD_MARK_BYTES));
    layer->opacity = psd_byte_read(cursor);
    layer->clipped = (psd_byte_read(cursor) != 0u) ? 1u : 0u;
    layer->shown = ((psd_byte_read(cursor) & PSD_LAYER_HIDDEN) == 0u) ? 1u : 0u;
    (void)psd_byte_read(cursor);
    PsdCursor extra = psd_part_taken(cursor, psd_word_read(cursor));
    PsdCursor mask = psd_part_taken(&extra, psd_word_read(&extra));
    psd_mask_read(layer, &mask);
    (void)psd_part_taken(&extra, psd_word_read(&extra));
    // the short name has its count before it, and both have a count of bytes that is a multiple of 4
    const unsigned int named = psd_byte_read(&extra);
    const unsigned char *const name = psd_taken(&extra, named);
    (void)psd_taken(&extra, (4u - ((named + 1u) & 3u)) & 3u);
    if (name != EMBED_NULL)
    {
        // a short name has 255 bytes at most
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = layer->name, .src = name, .bytes = named);
    }
    psd_blocks_read(file, layer, &extra);
    cursor->whole = cursor->whole && extra.whole && mask.whole;
}

// The places of the planes of `layer`, whose record is at `record`. The channels stand in the file from `at` on, in the
// order of the record. The answer is the place after them, or 0 where they do not fit
static unsigned long long psd_planes_placed(const PsdReadFile *file, unsigned long long record, PsdReadLayer *layer,
                                            unsigned long long at)
{
    PsdCursor cursor = {.bytes = file->bytes, .at = record + PSD_PLACE_BYTES, .end = file->end, .whole = 1};
    PsdCursor pixels = {.bytes = file->bytes, .at = at, .end = file->end, .whole = 1};
    const unsigned int channels = psd_half_read(&cursor);
    for (unsigned int channel = 0u; pixels.whole && (channel < channels); channel += 1u)
    {
        const unsigned int number = psd_half_read(&cursor);
        const PsdCursor part = psd_part_taken(&pixels, psd_length_read(&cursor, file->large));
        const unsigned int plane = (number == PSD_CHANNEL_ALPHA)  ? 0u
                                   : (number == PSD_CHANNEL_MASK) ? PSD_READ_MASK
                                   : (number < 3u)                ? (number + 1u)
                                                                  : PSD_READ_PLANES;
        if (plane < PSD_READ_PLANES)
        {
            layer->at[plane] = part.at;
            layer->bytes[plane] = part.end - part.at;
        }
    }
    return pixels.whole ? pixels.at : 0ULL;
}

unsigned int psd_read_layers(const PsdReadCfg *args)
{
    const PsdReadFile *const file = args->file_read;
    PsdCursor cursor = {.bytes = file->bytes, .at = file->records, .end = file->end, .whole = 1};
    for (unsigned int at = 0u; cursor.whole && (at < file->layers); at += 1u)
    {
        // the place of the record waits in its first plane, until the read knows the end of the records
        const unsigned long long record = cursor.at;
        psd_record_read(file, &cursor, &args->layers[at]);
        args->layers[at].at[0] = record;
    }
    // no plane stands at the place 0, which has the head of the file
    unsigned long long place = cursor.whole ? cursor.at : 0ULL;
    for (unsigned int at = 0u; (place != 0ULL) && (at < file->layers); at += 1u)
    {
        PsdReadLayer *const layer = &args->layers[at];
        const unsigned long long record = layer->at[0];
        layer->at[0] = 0ULL;
        place = psd_planes_placed(file, record, layer, place);
        layer->masked = (layer->bytes[PSD_READ_MASK] != 0ULL) ? layer->masked : 0u;
    }
    return ((place != 0ULL) || (file->layers == 0u)) ? PSD_READ_WHOLE : PSD_READ_DAMAGED;
}

unsigned long long psd_read_room(const PsdReadCfg *args)
{
    const PsdReadLayer *const layer = args->layer_read;
    // each side is PSD_READ_SIDE_MAX at most, and both widen before the product
    const unsigned long long own = (unsigned long long)layer->place.width * layer->place.height;
    const unsigned long long mask = (unsigned long long)layer->mask.width * layer->mask.height;
    return ((layer->masked != 0u) && (mask > own)) ? mask : own;
}

// The `width` bytes of a row at `out` from the `length` bytes of PackBits at `from`. 1, or 0 where they do not give the
// row
static int psd_row_unpacked(const unsigned char *from, unsigned long long length, unsigned char *out,
                            unsigned int width)
{
    unsigned long long at = 0ULL;
    unsigned int put = 0u;
    int whole = 1;
    while (whole && (put < width) && (at < length))
    {
        const unsigned int code = from[at];
        const int literal = code < 128u;
        // the code 128 puts nothing
        const unsigned int count = literal ? (code + 1u) : ((code > 128u) ? (257u - code) : 0u);
        const unsigned int reads = literal ? count : ((count != 0u) ? 1u : 0u);
        at += 1ULL;
        whole = (count <= (width - put)) && (reads <= (length - at));
        if (whole && literal)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + put, .src = from + at, .bytes = count);
        }
        else if (whole && (count != 0u))
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = out + put, .val = from[at], .bytes = count);
        }
        at += reads;
        put += whole ? count : 0u;
    }
    return whole && (put == width);
}

// the rows of PackBits at `cursor`, whose counts come first, into the plane at `out`. 1, or 0 where one does not read
static int psd_rows_read(const PsdReadFile *file, PsdCursor *cursor, PsdReadRect place, unsigned char *out)
{
    PsdCursor counts = psd_part_taken(cursor, ((file->large != 0u) ? 4ULL : 2ULL) * place.height);
    int whole = counts.whole;
    for (unsigned int row = 0u; whole && (row < place.height); row += 1u)
    {
        const unsigned int length = (file->large != 0u) ? psd_word_read(&counts) : psd_half_read(&counts);
        const unsigned char *const from = psd_taken(cursor, length);
        whole = (from != EMBED_NULL) &&
                psd_row_unpacked(from, length, out + ((unsigned long long)row * place.width), place.width);
    }
    return whole;
}

// The plane `plane` of `layer`, with the size of `place`, into `out`. 1, or 0 where its bytes do not give it
static int psd_plane_read(const PsdReadFile *file, const PsdReadLayer *layer, unsigned int plane, PsdReadRect place,
                          unsigned char *out)
{
    PsdCursor cursor = {
        .bytes = file->bytes, .at = layer->at[plane], .end = layer->at[plane] + layer->bytes[plane], .whole = 1};
    const unsigned int encoding = psd_half_read(&cursor);
    const unsigned long long bytes = (unsigned long long)place.width * place.height;
    if (encoding == PSD_RAW)
    {
        const unsigned char *const from = psd_taken(&cursor, bytes);
        if (from != EMBED_NULL)
        {
            // the bytes of a plane are in memory, and thus their count fits a size
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = from, .bytes = (embed_word)bytes);
        }
        return from != EMBED_NULL;
    }
    if (encoding == PSD_RLE)
    {
        return psd_rows_read(file, &cursor, place, out);
    }
    const EngineBytesRequest request = {cursor.bytes + cursor.at, cursor.end - cursor.at, out, bytes};
    // the bytes of a plane are far inside a long long
    const int whole = (bytes == 0ULL) ||
                      (cursor.whole && (encoding <= PSD_DELTA) && (inflate_zlib_part(&request) == (long long)bytes));
    for (unsigned int row = 0u; whole && (encoding == PSD_DELTA) && (row < place.height); row += 1u)
    {
        unsigned char *const line = out + ((unsigned long long)row * place.width);
        for (unsigned int at = 1u; at < place.width; at += 1u)
        {
            // Explicit cast keeps the low byte, as the sum goes round at 256
            line[at] = (unsigned char)(line[at] + line[at - 1u]);
        }
    }
    return whole;
}

// the alpha of the pixels of `raster`, whose place is `place`, times the mask of `layer` at `plane`
static void psd_mask_put(const PsdReadLayer *layer, PsdReadRect place, const unsigned char *plane, Raster *raster)
{
    // a place is far from the ends of a long long
    const long long down = (long long)place.top - layer->mask.top;
    const long long across = (long long)place.left - layer->mask.left;
    for (unsigned int row = 0u; row < raster->height; row += 1u)
    {
        const long long own = down + row;
        const int rowed = (own >= 0) && (own < (long long)layer->mask.height);
        // a row inside the mask is not below 0
        const unsigned char *const line = plane + (rowed ? ((unsigned long long)own * layer->mask.width) : 0ULL);
        Color *const pixels = raster->pixels + ((unsigned long long)row * raster->width);
        for (unsigned int at = 0u; at < raster->width; at += 1u)
        {
            const long long column = across + at;
            const int inside = rowed && (column >= 0) && (column < (long long)layer->mask.width);
            const unsigned int mask = inside ? line[column] : layer->outside;
            // the product over 255, with the rounding of the compositor
            const unsigned int product = ((pixels[at] >> 24u) * mask) + 128u;
            const unsigned int alpha = (product + (product >> 8u)) >> 8u;
            pixels[at] = (pixels[at] & 0x00ffffffu) | (alpha * 0x01000000u);
        }
    }
}

unsigned int psd_read_pixels(const PsdReadCfg *args)
{
    const PsdReadFile *const file = args->file_read;
    const PsdReadLayer *const layer = args->layer_read;
    Raster *const raster = args->raster;
    const unsigned long long count = (unsigned long long)layer->place.width * layer->place.height;
    if ((args->room_bytes < psd_read_room(args)) || (raster->width != layer->place.width) ||
        (raster->height != layer->place.height))
    {
        return PSD_READ_DAMAGED;
    }
    // A byte of a plane times its factor stands at its place in a color. The one plane of gray stands at each color
    static const unsigned int s_factors[2][PSD_READ_MASK] = {{0x01000000u, 0x00010000u, 0x00000100u, 0x00000001u},
                                                             {0x01000000u, 0x00010101u, 0u, 0u}};
    const Color ground = (layer->bytes[0] != 0ULL) ? 0u : 0xff000000u;
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        raster->pixels[at] = ground;
    }
    int whole = 1;
    for (unsigned int plane = 0u; whole && (plane < PSD_READ_MASK); plane += 1u)
    {
        const unsigned int factor = s_factors[file->gray][plane];
        if ((count == 0ULL) || (layer->bytes[plane] == 0ULL) || (factor == 0u))
        {
            continue;
        }
        whole = psd_plane_read(file, layer, plane, layer->place, args->room);
        for (unsigned long long at = 0ULL; whole && (at < count); at += 1ULL)
        {
            raster->pixels[at] |= args->room[at] * factor;
        }
    }
    PsdReadCfg mask = *args;
    mask.place_read = &layer->place;
    return whole ? psd_read_masked(&mask) : PSD_READ_DAMAGED;
}

unsigned int psd_read_masked(const PsdReadCfg *args)
{
    const PsdReadLayer *const layer = args->layer_read;
    if (layer->masked == 0u)
    {
        return PSD_READ_WHOLE;
    }
    if ((args->room_bytes < psd_read_room(args)) ||
        !psd_plane_read(args->file_read, layer, PSD_READ_MASK, layer->mask, args->room))
    {
        return PSD_READ_DAMAGED;
    }
    psd_mask_put(layer, *args->place_read, args->room, args->raster);
    return PSD_READ_WHOLE;
}
