// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// parquet_column.c: one column chunk's pages, decoded to its values' bytes and its levels
#include "../../platform/platform.h"
#include "memoria_operor/memoria_operor.h"
#include "parquet_internal.h"

// page types
#define PARQUET_DATA_PAGE 0u
#define PARQUET_DICTIONARY_PAGE 2u
#define PARQUET_DATA_PAGE_V2 3u

// encodings
#define PARQUET_PLAIN 0u
#define PARQUET_PLAIN_DICTIONARY 2u
#define PARQUET_RLE 3u
#define PARQUET_RLE_DICTIONARY 8u

// the widest level or dictionary index the hybrid decoder carries, in bits
#define PARQUET_HYBRID_BITS_MAX 32u

_Static_assert(PARQUET_HYBRID_BITS_MAX <= (EMBED_SIZEOF(unsigned int) * 8),
               "PARQUET_HYBRID_BITS_MAX: a decoded level or index must fit the unsigned int it is stored in");
_Static_assert((PARQUET_HYBRID_BITS_MAX + 7u) <= 64u,
               "PARQUET_HYBRID_BITS_MAX: a bit-packed value and its 7-bit offset must fit one 64-bit window");

// every field a page header carries that this reader reads
typedef struct
{
    unsigned int page_type;
    unsigned long long uncompressed_bytes;
    unsigned long long compressed_bytes;
    unsigned long long level_count;
    unsigned int encoding;
    unsigned int definition_encoding;
    unsigned int repetition_encoding;
    unsigned long long definition_bytes;
    unsigned long long repetition_bytes;
    unsigned int values_compressed;
} ParquetPageHeader;

// one run of RLE and bit-packed hybrid levels or dictionary indices, and where it decodes to
typedef struct
{
    const unsigned char *bytes;
    unsigned long long byte_count;
    unsigned int bit_width;
    unsigned long long value_count;
    unsigned int *out;
} ParquetHybridRead;

// each thing that the decode of one column chunk carries from page to page. `scratch` holds the levels or indices of
// one page at a time. The column stores the levels of each page at levels_done
typedef struct
{
    const EngineIngestTools *tools;
    const ParquetLeaf *leaf;
    const ParquetChunk *chunk;
    unsigned long long group_rows;
    unsigned int value_width;
    ParquetColumn *column;
    unsigned int *scratch;
    unsigned char *page_bytes;
    unsigned char *dictionary_bytes;
    unsigned long long *dictionary_offset;
    unsigned long long *dictionary_length;
    unsigned long long dictionary_count;
    unsigned long long levels_done;
} ParquetColumnWalk;

// the stored width of one fixed-width value, or zero for a BYTE_ARRAY and a type this reader does not carry
static unsigned int parquet_value_width(const ParquetLeaf *leaf)
{
    switch (leaf->physical)
    {
    case PARQUET_INT32:
    case PARQUET_FLOAT:
        return 4u;
    case PARQUET_INT64:
    case PARQUET_DOUBLE:
        return 8u;
    case PARQUET_INT96:
        return 12u;
    case PARQUET_FIXED_LEN_BYTE_ARRAY:
        return leaf->fixed_bytes;
    default:
        return 0u;
    }
}

// the bit width of a level whose ceiling is `max`: the fewest bits that represent 0 through max
static unsigned int parquet_level_width(unsigned int max)
{
    unsigned int width = 0u;
    while ((1ULL << width) <= max)
    {
        width += 1u;
    }
    return width;
}

// one hybrid run of RLE runs and bit-packed groups into read->out, up to read->value_count. The call reads bit-packed
// values least significant bit first
static int parquet_hybrid_decode(const ParquetHybridRead *read)
{
    if (read->bit_width > PARQUET_HYBRID_BITS_MAX)
    {
        return 0;
    }
    ParquetCursor cursor = {read->bytes, read->byte_count, 0ULL, 0u};
    unsigned long long written = 0ULL;
    const unsigned int value_bytes = (read->bit_width + 7u) / 8u;
    const unsigned long long mask = (1ULL << read->bit_width) - 1ULL;
    while (written < read->value_count)
    {
        const unsigned long long header = parquet_varint_read(&cursor);
        if (cursor.broken != 0u)
        {
            return 0;
        }
        if ((header & 1ULL) == 0ULL)
        {
            const unsigned long long run = header >> 1u;
            if ((run == 0ULL) || ((cursor.byte_count - cursor.position) < value_bytes))
            {
                return 0;
            }
            const unsigned long long value =
                EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = cursor.bytes + cursor.position,
                           .width = (mmgr_endian_width)value_bytes);
            cursor.position += value_bytes;
            if (value > mask)
            {
                return 0;
            }
            for (unsigned long long step = 0ULL; (step < run) && (written < read->value_count); step += 1ULL)
            {
                // the mask of at max 32 bits limits the value, and it fits an unsigned int
                read->out[written] = (unsigned int)value;
                written += 1ULL;
            }
        }
        else
        {
            const unsigned long long groups = header >> 1u;
            // a group of eight values takes bit_width bytes. At any nonzero width, more groups than bytes left do not
            // fit. A refusal of them first stops a wrap of the product below
            if ((groups == 0ULL) || ((read->bit_width != 0u) && (groups > (cursor.byte_count - cursor.position))))
            {
                return 0;
            }
            const unsigned long long packed_bytes = groups * read->bit_width;
            if ((cursor.byte_count - cursor.position) < packed_bytes)
            {
                return 0;
            }
            const unsigned long long packed_end = cursor.position + packed_bytes;
            const unsigned long long packed_values = groups * 8ULL;
            for (unsigned long long step = 0ULL; (step < packed_values) && (written < read->value_count); step += 1ULL)
            {
                // a value of at max 32 bits starts within the low 7 bits of its first byte. The eight bytes from that
                // byte hold it whole. Only the end of the run cuts the window short
                const unsigned long long first_bit = step * read->bit_width;
                const unsigned long long first_byte = cursor.position + (first_bit >> 3u);
                const unsigned long long bytes_left = packed_end - first_byte;
                // bytes_left is below 8 on the narrowing arm and fits an unsigned int
                const unsigned int window_bytes = (bytes_left < 8ULL) ? (unsigned int)bytes_left : 8u;
                const unsigned long long window =
                    EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = cursor.bytes + first_byte,
                               .width = (mmgr_endian_width)window_bytes);
                // the masked value contains bit_width bits, at max 32, and fits an unsigned int
                read->out[written] = (unsigned int)((window >> (first_bit & 7ULL)) & mask);
                written += 1ULL;
            }
            cursor.position = packed_end;
        }
    }
    return 1;
}

// one page header: its type, sizes, level count and encodings, for all three page types
static int parquet_page_header_read(ParquetCursor *cursor, ParquetPageHeader *header)
{
    long long field_id = 0LL;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = header, .bytes = EMBED_SIZEOF(*header), .val = 0);
    header->values_compressed = 1u;
    for (unsigned int type = parquet_field_read(cursor, &field_id); type != PARQUET_THRIFT_STOP;
         type = parquet_field_read(cursor, &field_id))
    {
        if ((field_id == 1LL) && (type == PARQUET_THRIFT_I32))
        {
            // a page type is 0 through 3, stored as i32; one past an unsigned int is no page this reader carries
            const unsigned long long page_type = parquet_nonnegative_read(cursor);
            header->page_type = (page_type <= 0xFFFFFFFFu) ? (unsigned int)page_type : 0xFFFFFFFFu;
        }
        else if ((field_id == 2LL) && (type == PARQUET_THRIFT_I32))
        {
            header->uncompressed_bytes = parquet_nonnegative_read(cursor);
        }
        else if ((field_id == 3LL) && (type == PARQUET_THRIFT_I32))
        {
            header->compressed_bytes = parquet_nonnegative_read(cursor);
        }
        else if (((field_id == 5LL) || (field_id == 7LL) || (field_id == 8LL)) && (type == PARQUET_THRIFT_STRUCT))
        {
            // field 5 is a V1 data page header, 7 a dictionary page header, 8 a V2 data page header
            const long long page_type = field_id;
            long long inner_id = 0LL;
            for (unsigned int inner = parquet_field_read(cursor, &inner_id); inner != PARQUET_THRIFT_STOP;
                 inner = parquet_field_read(cursor, &inner_id))
            {
                // encodings are 0 through 9, stored as i32; one past an unsigned int is no encoding this reader
                // carries
                const int encoding_field = ((page_type != 8LL) && (inner_id == 2LL)) ||
                                           ((page_type == 5LL) && ((inner_id == 3LL) || (inner_id == 4LL))) ||
                                           ((page_type == 8LL) && (inner_id == 4LL));
                if ((inner_id == 1LL) && (inner == PARQUET_THRIFT_I32))
                {
                    header->level_count = parquet_nonnegative_read(cursor);
                }
                else if (encoding_field && (inner == PARQUET_THRIFT_I32))
                {
                    const unsigned long long read = parquet_nonnegative_read(cursor);
                    const unsigned int encoding = (read <= 0xFFFFFFFFu) ? (unsigned int)read : 0xFFFFFFFFu;
                    if ((page_type == 5LL) && (inner_id == 3LL))
                    {
                        header->definition_encoding = encoding;
                    }
                    else if ((page_type == 5LL) && (inner_id == 4LL))
                    {
                        header->repetition_encoding = encoding;
                    }
                    else
                    {
                        header->encoding = encoding;
                    }
                }
                else if ((page_type == 8LL) && (inner_id == 5LL) && (inner == PARQUET_THRIFT_I32))
                {
                    header->definition_bytes = parquet_nonnegative_read(cursor);
                }
                else if ((page_type == 8LL) && (inner_id == 6LL) && (inner == PARQUET_THRIFT_I32))
                {
                    header->repetition_bytes = parquet_nonnegative_read(cursor);
                }
                else if ((page_type == 8LL) && (inner_id == 7LL) &&
                         ((inner == PARQUET_THRIFT_TRUE) || (inner == PARQUET_THRIFT_FALSE)))
                {
                    header->values_compressed = (inner == PARQUET_THRIFT_TRUE) ? 1u : 0u;
                }
                else
                {
                    parquet_value_skip(cursor, inner);
                }
                if (cursor->broken != 0u)
                {
                    return 0;
                }
            }
        }
        else
        {
            parquet_value_skip(cursor, type);
        }
        if (cursor->broken != 0u)
        {
            return 0;
        }
    }
    return 1;
}

// one page body through the codec of the chunk, which fills request->out_capacity exactly. The call reads
// uncompressed, Snappy and Zstd pages, through the own decoders of the engine
static int parquet_body_inflate(const EngineIngestTools *tools, const EngineBytesRequest *request, ParquetCodec codec)
{
    const int carried = (codec == PARQUET_UNCOMPRESSED) || (codec == PARQUET_SNAPPY) || (codec == PARQUET_ZSTD);
    const EngineCodec engine_codec = (codec == PARQUET_SNAPPY)
                                         ? ENGINE_CODEC_SNAPPY
                                         : ((codec == PARQUET_ZSTD) ? ENGINE_CODEC_ZSTD : ENGINE_CODEC_RAW);
    const EngineBytesDecode decode = carried ? tools->decode[engine_codec] : EMBED_NULL;
    const long long written = (decode != EMBED_NULL) ? decode(request) : ENGINE_BYTES_ERROR;
    // a refusal is negative, and only a count of zero or more reaches the comparison as unsigned
    return (written >= 0LL) && ((unsigned long long)written == request->out_capacity);
}

// a dictionary page, decoded into bytes of its own. A BYTE_ARRAY dictionary stores each entry as the offset past its
// four-byte length, and the length. A fixed-width dictionary is its entries one after the other
static int parquet_dictionary_page_decode(ParquetColumnWalk *walk, const ParquetPageHeader *header,
                                          const unsigned char *body)
{
    if ((header->encoding != PARQUET_PLAIN) && (header->encoding != PARQUET_PLAIN_DICTIONARY))
    {
        return 0;
    }
    platform_cell_released(walk->dictionary_bytes, platform_place_g_program_owner);
    platform_cell_released(walk->dictionary_offset, platform_place_g_program_owner);
    platform_cell_released(walk->dictionary_length, platform_place_g_program_owner);
    walk->dictionary_offset = EMBED_NULL;
    walk->dictionary_length = EMBED_NULL;
    walk->dictionary_count = 0ULL;
    // the dictionary goes back before parquet_column_read returns: the temporary tier
    walk->dictionary_bytes = (unsigned char *)platform_cell_taken(
        (embed_word)header->uncompressed_bytes + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (walk->dictionary_bytes == EMBED_NULL)
    {
        return 0;
    }
    const EngineBytesRequest request = {body, header->compressed_bytes, walk->dictionary_bytes,
                                        header->uncompressed_bytes};
    if (!parquet_body_inflate(walk->tools, &request, walk->chunk->codec))
    {
        return 0;
    }
    const unsigned long long entries = header->level_count;
    if (walk->value_width != 0u)
    {
        // a fixed-width dictionary is the bytes of its entries and nothing past them. A division leaves the product
        // unformed
        walk->dictionary_count = entries;
        return entries <= (header->uncompressed_bytes / walk->value_width);
    }
    // each BYTE_ARRAY entry takes at least its four-byte length, which bounds the tables before the call makes them
    if (entries > (header->uncompressed_bytes / 4ULL))
    {
        return 0;
    }
    walk->dictionary_offset =
        (unsigned long long *)platform_cell_taken(((embed_word)entries + 1u) * EMBED_SIZEOF(unsigned long long),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    walk->dictionary_length =
        (unsigned long long *)platform_cell_taken(((embed_word)entries + 1u) * EMBED_SIZEOF(unsigned long long),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((walk->dictionary_offset == EMBED_NULL) || (walk->dictionary_length == EMBED_NULL))
    {
        return 0;
    }
    unsigned long long at = 0ULL;
    for (unsigned long long entry = 0ULL; entry < entries; entry += 1ULL)
    {
        if ((header->uncompressed_bytes - at) < 4ULL)
        {
            return 0;
        }
        const unsigned long long length =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = walk->dictionary_bytes + at, .width = MMGR_ENDIAN_32);
        at += 4ULL;
        if (length > (header->uncompressed_bytes - at))
        {
            return 0;
        }
        walk->dictionary_offset[entry] = at;
        walk->dictionary_length[entry] = length;
        at += length;
    }
    walk->dictionary_count = entries;
    return 1;
}

// the levels of one page, decoded into the scratch and stored in `levels` at levels_done, each a byte. The call does
// not store a level whose ceiling is zero, and that level decodes to zeros. The call refuses a level past its ceiling
static int parquet_levels_store(const ParquetColumnWalk *walk, const ParquetHybridRead *read, unsigned int max,
                                unsigned char *levels)
{
    unsigned char *const into = levels + walk->levels_done;
    if (max == 0u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = into, .bytes = (embed_word)read->value_count, .val = 0);
        return 1;
    }
    if (!parquet_hybrid_decode(read))
    {
        return 0;
    }
    for (unsigned long long level = 0ULL; level < read->value_count; level += 1ULL)
    {
        if (walk->scratch[level] > max)
        {
            return 0;
        }
        // a level at max its ceiling, which the schema's depth limits to a byte (parquet_internal.h)
        into[level] = (unsigned char)walk->scratch[level];
    }
    return 1;
}

// one V1 page's levels at page->position: a four-byte length, then that many bytes of hybrid run
static int parquet_levels_v1_store(ParquetColumnWalk *walk, ParquetCursor *page, unsigned int max,
                                   unsigned long long level_count, unsigned char *levels)
{
    ParquetHybridRead read = {page->bytes, 0ULL, parquet_level_width(max), level_count, walk->scratch};
    if (max != 0u)
    {
        if ((page->byte_count - page->position) < 4ULL)
        {
            return 0;
        }
        const unsigned long long length =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = page->bytes + page->position, .width = MMGR_ENDIAN_32);
        page->position += 4ULL;
        if (length > (page->byte_count - page->position))
        {
            return 0;
        }
        read.bytes = page->bytes + page->position;
        read.byte_count = length;
        page->position += length;
    }
    return parquet_levels_store(walk, &read, max, levels);
}

// one value's bytes after the ones stored, and a BYTE_ARRAY value's length after the lengths stored
static int parquet_value_store(ParquetColumnWalk *walk, const unsigned char *bytes, unsigned long long length)
{
    unsigned char little[4];
    for (unsigned int place = 0u; place < 4u; place += 1u)
    {
        // a BYTE_ARRAY length is four bytes, and the code read it from them. The code takes each byte whole
        little[place] = (unsigned char)((length >> (8u * place)) & 0xFFULL);
    }
    return parquet_bytes_append(&walk->column->values, bytes, length) &&
           ((walk->value_width != 0u) || parquet_bytes_append(&walk->column->lengths, little, 4u));
}

// the present values of one page's value section, PLAIN or dictionary indices
static int parquet_values_decode(ParquetColumnWalk *walk, unsigned int encoding, const ParquetCursor *values,
                                 unsigned long long present)
{
    const unsigned int width = walk->value_width;
    if ((encoding == PARQUET_PLAIN_DICTIONARY) || (encoding == PARQUET_RLE_DICTIONARY))
    {
        if (present == 0ULL)
        {
            return 1;
        }
        if (values->byte_count == 0ULL)
        {
            return 0;
        }
        // the first byte is the index bit width, and the hybrid decoder refuses one past 32 bits
        const ParquetHybridRead read = {values->bytes + 1u, values->byte_count - 1ULL, values->bytes[0], present,
                                        walk->scratch};
        if (!parquet_hybrid_decode(&read))
        {
            return 0;
        }
        for (unsigned long long value = 0ULL; value < present; value += 1ULL)
        {
            const unsigned long long entry = walk->scratch[value];
            if (entry >= walk->dictionary_count)
            {
                return 0;
            }
            const int stored = (width != 0u)
                                   ? parquet_value_store(walk, walk->dictionary_bytes + (entry * width), width)
                                   : parquet_value_store(walk, walk->dictionary_bytes + walk->dictionary_offset[entry],
                                                         walk->dictionary_length[entry]);
            if (!stored)
            {
                return 0;
            }
        }
        return 1;
    }
    if (encoding != PARQUET_PLAIN)
    {
        return 0;
    }
    if (width != 0u)
    {
        // present is at max the level count of the chunk, which the bytes of the page bound before the code forms the
        // product
        return (present <= (values->byte_count / width)) &&
               parquet_bytes_append(&walk->column->values, values->bytes, present * width);
    }
    ParquetCursor plain = *values;
    for (unsigned long long value = 0ULL; value < present; value += 1ULL)
    {
        if ((plain.byte_count - plain.position) < 4ULL)
        {
            return 0;
        }
        const unsigned long long length =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = plain.bytes + plain.position, .width = MMGR_ENDIAN_32);
        plain.position += 4ULL;
        if ((length > (plain.byte_count - plain.position)) ||
            !parquet_value_store(walk, plain.bytes + plain.position, length))
        {
            return 0;
        }
        plain.position += length;
    }
    return 1;
}

// rows and present values from the stored levels of one page. A repetition level of zero starts a row. A definition
// level at its ceiling is a present value. The present count returns through *present
static int parquet_rows_count(ParquetColumnWalk *walk, unsigned long long level_count, unsigned long long *present)
{
    ParquetColumn *const column = walk->column;
    const unsigned char *const repetition = column->repetition + walk->levels_done;
    const unsigned char *const definition = column->definition + walk->levels_done;
    unsigned long long counted = 0ULL;
    for (unsigned long long level = 0ULL; level < level_count; level += 1ULL)
    {
        if (repetition[level] == 0u)
        {
            if (column->rows >= walk->group_rows)
            {
                return 0;
            }
            column->rows += 1ULL;
        }
        else if (column->rows == 0ULL)
        {
            return 0;
        }
        counted += (definition[level] == walk->leaf->definition_max) ? 1ULL : 0ULL;
    }
    *present = counted;
    return 1;
}

// one data page, V1 or V2: its levels, its rows and its values
static int parquet_data_page_decode(ParquetColumnWalk *walk, const ParquetPageHeader *header, const unsigned char *body)
{
    if ((header->level_count > (walk->chunk->level_count - walk->levels_done)) ||
        (header->uncompressed_bytes > walk->chunk->uncompressed_bytes))
    {
        return 0;
    }
    ParquetColumn *const column = walk->column;
    ParquetCursor values = {walk->page_bytes, 0ULL, 0ULL, 0u};
    if (header->page_type == PARQUET_DATA_PAGE)
    {
        const EngineBytesRequest request = {body, header->compressed_bytes, walk->page_bytes,
                                            header->uncompressed_bytes};
        if (((walk->leaf->definition_max != 0u) && (header->definition_encoding != PARQUET_RLE)) ||
            ((walk->leaf->repetition_max != 0u) && (header->repetition_encoding != PARQUET_RLE)) ||
            !parquet_body_inflate(walk->tools, &request, walk->chunk->codec))
        {
            return 0;
        }
        ParquetCursor page = {walk->page_bytes, header->uncompressed_bytes, 0ULL, 0u};
        if (!parquet_levels_v1_store(walk, &page, walk->leaf->repetition_max, header->level_count,
                                     column->repetition) ||
            !parquet_levels_v1_store(walk, &page, walk->leaf->definition_max, header->level_count, column->definition))
        {
            return 0;
        }
        values.bytes = page.bytes + page.position;
        values.byte_count = page.byte_count - page.position;
    }
    else
    {
        // a V2 page stores its levels uncompressed and with no prefix ahead of the values. Only the values have
        // compression, and only where the header says so
        const unsigned long long level_bytes = header->repetition_bytes + header->definition_bytes;
        if ((header->repetition_bytes > header->compressed_bytes) ||
            (header->definition_bytes > (header->compressed_bytes - header->repetition_bytes)) ||
            (level_bytes > header->uncompressed_bytes))
        {
            return 0;
        }
        const ParquetHybridRead repetition = {body, header->repetition_bytes,
                                              parquet_level_width(walk->leaf->repetition_max), header->level_count,
                                              walk->scratch};
        const ParquetHybridRead definition = {body + header->repetition_bytes, header->definition_bytes,
                                              parquet_level_width(walk->leaf->definition_max), header->level_count,
                                              walk->scratch};
        if (!parquet_levels_store(walk, &repetition, walk->leaf->repetition_max, column->repetition) ||
            !parquet_levels_store(walk, &definition, walk->leaf->definition_max, column->definition))
        {
            return 0;
        }
        const EngineBytesRequest request = {body + level_bytes, header->compressed_bytes - level_bytes,
                                            walk->page_bytes, header->uncompressed_bytes - level_bytes};
        const ParquetCodec codec = (header->values_compressed != 0u) ? walk->chunk->codec : PARQUET_UNCOMPRESSED;
        if (!parquet_body_inflate(walk->tools, &request, codec))
        {
            return 0;
        }
        values.byte_count = request.out_capacity;
    }
    unsigned long long present = 0ULL;
    if (!parquet_rows_count(walk, header->level_count, &present) ||
        !parquet_values_decode(walk, header->encoding, &values, present))
    {
        return 0;
    }
    column->present += present;
    walk->levels_done += header->level_count;
    return 1;
}

// every page of the chunk stored in `chunk_bytes`
static int parquet_pages_decode(ParquetColumnWalk *walk, const unsigned char *chunk_bytes)
{
    ParquetCursor pages = {chunk_bytes, walk->chunk->compressed_bytes, 0ULL, 0u};
    while (walk->levels_done < walk->chunk->level_count)
    {
        ParquetPageHeader header;
        if (!parquet_page_header_read(&pages, &header) ||
            (header.compressed_bytes > (pages.byte_count - pages.position)))
        {
            return 0;
        }
        const unsigned char *const body = pages.bytes + pages.position;
        pages.position += header.compressed_bytes;
        if (header.page_type == PARQUET_DICTIONARY_PAGE)
        {
            if (!parquet_dictionary_page_decode(walk, &header, body))
            {
                return 0;
            }
        }
        else if (((header.page_type == PARQUET_DATA_PAGE) || (header.page_type == PARQUET_DATA_PAGE_V2)) &&
                 !parquet_data_page_decode(walk, &header, body))
        {
            return 0;
        }
    }
    return 1;
}

void parquet_column_release(ParquetColumn *column)
{
    platform_cell_released(column->values.bytes, platform_place_g_program_owner);
    platform_cell_released(column->lengths.bytes, platform_place_g_program_owner);
    platform_cell_released(column->definition, platform_place_g_program_owner);
    platform_cell_released(column->repetition, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = column, .bytes = EMBED_SIZEOF(*column), .val = 0);
}

int parquet_column_read(const EngineIngestTools *tools, const char *path, const ParquetFooter *footer,
                        unsigned int row_group, unsigned int leaf, ParquetColumn *column, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = column, .bytes = EMBED_SIZEOF(*column), .val = 0);
    if (!PARQUET_CHECK((row_group < footer->row_group_count) && (leaf < footer->leaf_count), footer, error,
                       ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    const ParquetLeaf *const schema_leaf = &footer->leaf[leaf];
    const ParquetChunk *const chunk = &footer->row_group[row_group].chunk[leaf];
    ParquetColumnWalk walk;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &walk, .bytes = EMBED_SIZEOF(walk), .val = 0);
    walk.tools = tools;
    walk.leaf = schema_leaf;
    walk.chunk = chunk;
    walk.group_rows = footer->row_group[row_group].rows;
    walk.value_width = parquet_value_width(schema_leaf);
    walk.column = column;
    if (!PARQUET_CHECK((walk.value_width != 0u) || (schema_leaf->physical == PARQUET_BYTE_ARRAY), schema_leaf, error,
                       ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    // the code stores the levels a byte each, and decodes the levels or indices of a page a word each into the
    // scratch. The chunk, the pages and the scratch end with this call: the temporary tier
    const embed_word levels = (embed_word)chunk->level_count + 1u;
    unsigned char *const chunk_bytes = (unsigned char *)platform_cell_taken(
        (embed_word)chunk->compressed_bytes + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    walk.page_bytes = (unsigned char *)platform_cell_taken((embed_word)chunk->uncompressed_bytes + 1u,
                                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    walk.scratch = (unsigned int *)platform_cell_taken(levels * EMBED_SIZEOF(unsigned int),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    // the column goes back to the caller, which gives it back through parquet_column_release. No call holds that
    // life: the persistent tier
    column->definition =
        (unsigned char *)platform_cell_taken(levels, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    column->repetition =
        (unsigned char *)platform_cell_taken(levels, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    int ok =
        PARQUET_CHECK((chunk_bytes != EMBED_NULL) && (walk.page_bytes != EMBED_NULL) && (walk.scratch != EMBED_NULL) &&
                          (column->definition != EMBED_NULL) && (column->repetition != EMBED_NULL),
                      column, error, ENGINE_ERROR_RESOURCE);
    if (ok)
    {
        EngineFileRange range;
        range.path = path;
        range.offset = chunk->first_byte;
        range.bytes = chunk->compressed_bytes;
        range.out = chunk_bytes;
        // the code above stored the compressed bytes of the chunk in memory, a size that fits a long long
        ok = PARQUET_CHECK(tools->read(&range) == (long long)chunk->compressed_bytes, path, error,
                           ENGINE_ERROR_REQUEST) &&
             PARQUET_CHECK(parquet_pages_decode(&walk, chunk_bytes), chunk, error, ENGINE_ERROR_REQUEST) &&
             PARQUET_CHECK(column->rows == walk.group_rows, &column->rows, error, ENGINE_ERROR_REQUEST);
    }
    // the first pass counted the bytes of the values and of the lengths. The second pass decodes the pages again
    // into cells taken once at those counts
    if (ok)
    {
        column->values.room = column->values.count;
        column->values.bytes = (unsigned char *)platform_cell_taken(
            (embed_word)column->values.room + 1u, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        column->lengths.room = column->lengths.count;
        column->lengths.bytes =
            (walk.value_width == 0u)
                ? (unsigned char *)platform_cell_taken((embed_word)column->lengths.room + 1u,
                                                       platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
                : EMBED_NULL;
        ok = PARQUET_CHECK((column->values.bytes != EMBED_NULL) &&
                               ((walk.value_width != 0u) || (column->lengths.bytes != EMBED_NULL)),
                           column, error, ENGINE_ERROR_RESOURCE);
    }
    if (ok)
    {
        column->values.count = 0ULL;
        column->lengths.count = 0ULL;
        column->rows = 0ULL;
        column->present = 0ULL;
        walk.levels_done = 0ULL;
        ok = PARQUET_CHECK(parquet_pages_decode(&walk, chunk_bytes), chunk, error, ENGINE_ERROR_REQUEST) &&
             PARQUET_CHECK((column->values.count == column->values.room) &&
                               (column->lengths.count == column->lengths.room),
                           &column->values.count, error, ENGINE_ERROR_REQUEST);
    }
    column->levels = walk.levels_done;
    platform_cell_released(chunk_bytes, platform_place_g_program_owner);
    platform_cell_released(walk.page_bytes, platform_place_g_program_owner);
    platform_cell_released(walk.scratch, platform_place_g_program_owner);
    platform_cell_released(walk.dictionary_bytes, platform_place_g_program_owner);
    platform_cell_released(walk.dictionary_offset, platform_place_g_program_owner);
    platform_cell_released(walk.dictionary_length, platform_place_g_program_owner);
    if (!ok)
    {
        parquet_column_release(column);
    }
    return ok;
}
