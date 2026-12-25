// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "blosc.h"
#include "../../base/error_frame/error_note.h"
#include "../../platform/platform.h"
#include "../lz4/lz4.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

#define BLOSC_HEADER_BYTES 16ULL
#define BLOSC_START_BYTES 4ULL
#define BLOSC_FORMAT_VERSION 2u
#define BLOSC_FORMAT_BLOSC2_FIRST 3u
#define BLOSC_FORMAT_BLOSC2_LAST 6u
#define BLOSC_CODEC_FORMAT_VERSION 1u
#define BLOSC_FLAG_SHUFFLE 0x01u
#define BLOSC_FLAG_COPIED 0x02u
#define BLOSC_FLAG_BIT_SHUFFLE 0x04u
#define BLOSC_FLAG_RESERVED 0x08u
#define BLOSC_FLAG_UNSPLIT 0x10u
#define BLOSC_CODEC_SHIFT 5u
#define BLOSC_CODEC_COUNT 5u
#define BLOSC_SPLIT_ELEMENT_BYTES_MAX 16ULL
#define BLOSC_SPLIT_ELEMENTS_MIN 128ULL
#define BLOSC_BUFFER_MAX (2147483647ULL - BLOSC_HEADER_BYTES)
#define BLOSC_BLOCK_MAX ((2147483647ULL - (255ULL * BLOSC_START_BYTES)) / 3ULL)
#define BLOSC_BIT_GROUP 8ULL
#define BLOSCLZ_FIELD_MASK 0x1Fu
#define BLOSCLZ_MATCH_SHIFT 5u
#define BLOSCLZ_LENGTH_EXTENDED 6ULL
#define BLOSCLZ_LENGTH_MINIMUM 3ULL
#define BLOSCLZ_EXTENSION_MORE 255u
#define BLOSCLZ_FAR_BASE 8191ULL

typedef struct
{
    const unsigned char *chunk;
    unsigned long long chunk_bytes;
    unsigned char *out;
    unsigned long long total_bytes;
    unsigned long long block_bytes;
    unsigned long long element_bytes;
    unsigned int flags;
    unsigned long long streams_from;
    EngineBytesDecode stream_decode;
    unsigned char *shuffled;
} BloscChunk;

static const EngineCodec blosc_engine_codecs[BLOSC_CODEC_COUNT] = {
    ENGINE_CODEC_BLOSCLZ, ENGINE_CODEC_LZ4, ENGINE_CODEC_SNAPPY, ENGINE_CODEC_ZLIB, ENGINE_CODEC_ZSTD};

// The fields of a Blosc1 header, as the decode, the parse and the replay read them
typedef struct
{
    unsigned int flags;
    unsigned int codec;
    unsigned long long element_bytes;
    unsigned long long total_bytes;
    unsigned long long block_bytes;
    unsigned long long chunk_bytes;
    unsigned long long block_count;
    unsigned long long streams_from;
} BloscHead;

// The header of the `chunk_bytes` bytes at `chunk` read into `head`. The answer is 1 where its fields agree with each
// other and with the bytes, and 0 otherwise. A chunk of no bytes holds its header alone
static int blosc_head(const unsigned char *chunk, unsigned long long chunk_bytes, BloscHead *head)
{
    if (chunk_bytes < BLOSC_HEADER_BYTES)
    {
        return 0;
    }
    head->flags = chunk[2u];
    head->codec = head->flags >> BLOSC_CODEC_SHIFT;
    head->element_bytes = chunk[3u];
    head->total_bytes = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = chunk + 4u, .width = MMGR_ENDIAN_32);
    head->block_bytes = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = chunk + 8u, .width = MMGR_ENDIAN_32);
    const unsigned long long stated =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = chunk + 12u, .width = MMGR_ENDIAN_32);
    head->chunk_bytes = stated;
    head->block_count = 0ULL;
    head->streams_from = BLOSC_HEADER_BYTES;
    const unsigned int both_shuffles = BLOSC_FLAG_SHUFFLE | BLOSC_FLAG_BIT_SHUFFLE;
    if ((chunk[0u] != BLOSC_FORMAT_VERSION) || (stated != chunk_bytes) || ((head->flags & BLOSC_FLAG_RESERVED) != 0u) ||
        ((head->flags & both_shuffles) == both_shuffles) || (head->element_bytes == 0ULL) ||
        (head->total_bytes > BLOSC_BUFFER_MAX))
    {
        return 0;
    }
    if (head->total_bytes == 0ULL)
    {
        return stated == BLOSC_HEADER_BYTES;
    }
    if ((head->block_bytes == 0ULL) || (head->block_bytes > head->total_bytes) || (head->block_bytes > BLOSC_BLOCK_MAX))
    {
        return 0;
    }
    if ((head->flags & BLOSC_FLAG_COPIED) != 0u)
    {
        return stated == (head->total_bytes + BLOSC_HEADER_BYTES);
    }
    head->block_count = (head->total_bytes + head->block_bytes - 1ULL) / head->block_bytes;
    head->streams_from = BLOSC_HEADER_BYTES + (head->block_count * BLOSC_START_BYTES);
    return (chunk[1u] == BLOSC_CODEC_FORMAT_VERSION) && (head->codec < BLOSC_CODEC_COUNT) &&
           (head->block_count <= ((stated - BLOSC_HEADER_BYTES) / BLOSC_START_BYTES));
}

// The bytes of block `block` and its count of streams. A full block of small elements splits into a stream for each
// byte of an element. The answer is the bytes, or 0 for a split block whose bytes hold no whole count of elements
static unsigned long long blosc_block_shape(unsigned int flags, unsigned long long element_bytes,
                                            unsigned long long total_bytes, unsigned long long block_bytes,
                                            unsigned long long block, unsigned long long *streams)
{
    const unsigned long long remaining = total_bytes - (block * block_bytes);
    const int partial = remaining < block_bytes;
    const unsigned long long bytes = partial ? remaining : block_bytes;
    const int split = ((flags & BLOSC_FLAG_UNSPLIT) == 0u) && (element_bytes <= BLOSC_SPLIT_ELEMENT_BYTES_MAX) &&
                      ((bytes / element_bytes) >= BLOSC_SPLIT_ELEMENTS_MIN) && !partial;
    *streams = split ? element_bytes : 1ULL;
    return (split && ((bytes % element_bytes) != 0ULL)) ? 0ULL : bytes;
}

// The shuffle of a block of `bytes` bytes: 1 for the byte shuffle, 2 for the bit shuffle, 0 for none
static unsigned int blosc_shuffle_kind(unsigned int flags, unsigned long long element_bytes, unsigned long long bytes)
{
    const int byte_shuffled = ((flags & BLOSC_FLAG_SHUFFLE) != 0u) && (element_bytes > 1ULL);
    const int bit_shuffled = ((flags & BLOSC_FLAG_BIT_SHUFFLE) != 0u) && (bytes >= element_bytes);
    return byte_shuffled ? 1u : (bit_shuffled ? 2u : 0u);
}

static unsigned long long blosc_transpose(unsigned long long word)
{
    const unsigned long long first = (word ^ (word >> 7u)) & 0x00AA00AA00AA00AAULL;
    const unsigned long long paired = word ^ first ^ (first << 7u);
    const unsigned long long second = (paired ^ (paired >> 14u)) & 0x0000CCCC0000CCCCULL;
    const unsigned long long quartered = paired ^ second ^ (second << 14u);
    const unsigned long long third = (quartered ^ (quartered >> 28u)) & 0x00000000F0F0F0F0ULL;
    return quartered ^ third ^ (third << 28u);
}

static void blosc_byte_unshuffle(const unsigned char *shuffled, unsigned char *out, unsigned long long bytes,
                                 unsigned long long element_bytes)
{
    const unsigned long long elements = bytes / element_bytes;
    for (unsigned long long lane = 0ULL; lane < element_bytes; lane += 1ULL)
    {
        const unsigned char *const plane = shuffled + (lane * elements);
        for (unsigned long long element = 0ULL; element < elements; element += 1ULL)
        {
            out[(element * element_bytes) + lane] = plane[element];
        }
    }
    const unsigned long long total_bytes = elements * element_bytes;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + total_bytes, .src = shuffled + total_bytes,
               .bytes = (size_t)(bytes - total_bytes));
}

static void blosc_bit_unshuffle(const unsigned char *shuffled, unsigned char *out, unsigned long long bytes,
                                unsigned long long element_bytes)
{
    const unsigned long long elements = bytes / element_bytes;
    if ((elements % BLOSC_BIT_GROUP) != 0ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = shuffled, .bytes = (size_t)bytes);
        return;
    }
    const unsigned long long row_bytes = elements / BLOSC_BIT_GROUP;
    for (unsigned long long lane = 0ULL; lane < element_bytes; lane += 1ULL)
    {
        const unsigned char *const rows = shuffled + (lane * BLOSC_BIT_GROUP * row_bytes);
        for (unsigned long long group = 0ULL; group < row_bytes; group += 1ULL)
        {
            unsigned long long gathered = 0ULL;
            for (unsigned long long bit = 0ULL; bit < BLOSC_BIT_GROUP; bit += 1ULL)
            {
                gathered |= (unsigned long long)rows[(bit * row_bytes) + group] << (bit * 8ULL);
            }
            const unsigned long long transposed = blosc_transpose(gathered);
            unsigned char *const lanes = out + (group * BLOSC_BIT_GROUP * element_bytes) + lane;
            for (unsigned long long element = 0ULL; element < BLOSC_BIT_GROUP; element += 1ULL)
            {
                lanes[element * element_bytes] = (unsigned char)((transposed >> (element * 8ULL)) & 0xFFULL);
            }
        }
    }
    const unsigned long long total_bytes = elements * element_bytes;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + total_bytes, .src = shuffled + total_bytes,
               .bytes = (size_t)(bytes - total_bytes));
}

static int blosc_stream(const BloscChunk *chunk, unsigned long long *at, unsigned char *target,
                        unsigned long long stream_bytes)
{
    if ((*at > chunk->chunk_bytes) || ((chunk->chunk_bytes - *at) < BLOSC_START_BYTES))
    {
        return 0;
    }
    const unsigned long long packed_bytes =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = chunk->chunk + *at, .width = MMGR_ENDIAN_32);
    const unsigned long long packed_from = *at + BLOSC_START_BYTES;
    if (packed_bytes > (chunk->chunk_bytes - packed_from))
    {
        return 0;
    }
    *at = packed_from + packed_bytes;
    if (packed_bytes == stream_bytes)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = target, .src = chunk->chunk + packed_from,
                   .bytes = (size_t)stream_bytes);
        return 1;
    }
    const EngineBytesRequest inner = {chunk->chunk + packed_from, packed_bytes, target, stream_bytes};
    return chunk->stream_decode(&inner) == (long long)stream_bytes;
}

static int blosc_block(const BloscChunk *chunk, unsigned long long block)
{
    const unsigned long long start =
        EMBED_CALL(parva_extremitas.rd, EndianCfg,
                   .src = chunk->chunk + BLOSC_HEADER_BYTES + (block * BLOSC_START_BYTES), .width = MMGR_ENDIAN_32);
    if ((start < chunk->streams_from) || (start >= chunk->chunk_bytes))
    {
        return 0;
    }
    const unsigned long long offset = block * chunk->block_bytes;
    const unsigned long long element_bytes = chunk->element_bytes;
    unsigned long long streams = 1ULL;
    const unsigned long long bytes =
        blosc_block_shape(chunk->flags, element_bytes, chunk->total_bytes, chunk->block_bytes, block, &streams);
    if (bytes == 0ULL)
    {
        return 0;
    }
    const unsigned int kind = blosc_shuffle_kind(chunk->flags, element_bytes, bytes);
    const int byte_shuffled = kind == 1u;
    const int bit_shuffled = kind == 2u;
    unsigned char *const destination = chunk->out + offset;
    unsigned char *const target = (byte_shuffled || bit_shuffled) ? chunk->shuffled : destination;
    const unsigned long long stream_bytes = bytes / streams;
    unsigned long long at = start;
    for (unsigned long long stream = 0ULL; stream < streams; stream += 1ULL)
    {
        if (!blosc_stream(chunk, &at, target + (stream * stream_bytes), stream_bytes))
        {
            return 0;
        }
    }
    if (byte_shuffled)
    {
        blosc_byte_unshuffle(target, destination, bytes, element_bytes);
    }
    else if (bit_shuffled)
    {
        blosc_bit_unshuffle(target, destination, bytes, element_bytes);
    }
    return 1;
}

long long blosc_decode(const BloscDecodeRequest *request)
{
    if (request->bytes.in_bytes < BLOSC_HEADER_BYTES)
    {
        return ENGINE_BYTES_ERROR;
    }
    const EngineBytesRequest *const bytes = &request->bytes;
    const unsigned char *const header = bytes->in;
    const unsigned int version = header[0u];
    if ((version >= BLOSC_FORMAT_BLOSC2_FIRST) && (version <= BLOSC_FORMAT_BLOSC2_LAST))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "blosc: errored on a Blosc2 chunk (format version ");
            mmgr_line_decimal(&engine_note.line, version, 1u);
            mmgr_line_put(&engine_note.line, "); only Blosc1 chunks, format version 2, are decoded");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return ENGINE_BYTES_ERROR;
    }
    BloscHead head;
    if (!blosc_head(header, bytes->in_bytes, &head))
    {
        return ENGINE_BYTES_ERROR;
    }
    const unsigned int flags = head.flags;
    const unsigned long long element_bytes = head.element_bytes;
    const unsigned long long total_bytes = head.total_bytes;
    const unsigned long long block_bytes = head.block_bytes;
    const unsigned long long chunk_bytes = head.chunk_bytes;
    if (total_bytes == 0ULL)
    {
        return 0LL;
    }
    if (total_bytes > bytes->out_capacity)
    {
        return ENGINE_BYTES_ERROR;
    }
    if ((flags & BLOSC_FLAG_COPIED) != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes->out, .src = header + BLOSC_HEADER_BYTES,
                   .bytes = (size_t)total_bytes);
        return (long long)total_bytes;
    }
    const EngineBytesDecode stream_decode = request->decode[blosc_engine_codecs[head.codec]];
    const unsigned long long block_count = head.block_count;
    if (stream_decode == NULL)
    {
        return ENGINE_BYTES_ERROR;
    }
    const unsigned int both_shuffles = BLOSC_FLAG_SHUFFLE | BLOSC_FLAG_BIT_SHUFFLE;
    const int shuffled = (flags & both_shuffles) != 0u;
    unsigned char *const scratch = shuffled ? (unsigned char *)platform_cell_taken((size_t)block_bytes,
                                                                                   platform_place_g_program_owner,
                                                                                   PLATFORM_TIER_TEMPORARY)
                                            : NULL;
    if (shuffled && (scratch == NULL))
    {
        return ENGINE_BYTES_ERROR;
    }
    const BloscChunk chunk = {header,        chunk_bytes, bytes->out,        total_bytes,   block_bytes,
                              element_bytes, flags,       head.streams_from, stream_decode, scratch};
    int decoded = 1;
    for (unsigned long long block = 0ULL; decoded && (block < block_count); block += 1ULL)
    {
        decoded = blosc_block(&chunk, block);
    }
    platform_cell_released(scratch, platform_place_g_program_owner);
    if (!decoded)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = bytes->out, .bytes = (size_t)total_bytes, .val = 0);
        return ENGINE_BYTES_ERROR;
    }
    return (long long)total_bytes;
}

static void blosc_match_copy(unsigned char *out, unsigned long long written, unsigned long long distance,
                             unsigned long long length)
{
    unsigned char *const to = out + written;
    const unsigned char *const from = to - distance;
    if (distance >= length)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to, .src = from, .bytes = (size_t)length);
        return;
    }
    for (unsigned long long step = 0ULL; step < length; step += 1ULL)
    {
        to[step] = from[step];
    }
}

long long blosclz_decode(const EngineBytesRequest *request)
{
    const unsigned char *const in = request->in;
    const unsigned long long in_bytes = request->in_bytes;
    unsigned char *const out = request->out;
    const unsigned long long capacity = request->out_capacity;
    if (in_bytes == 0ULL)
    {
        return 0LL;
    }
    unsigned long long at = 1ULL;
    unsigned long long written = 0ULL;
    unsigned int control = in[0u] & BLOSCLZ_FIELD_MASK;
    for (;;)
    {
        if (control <= BLOSCLZ_FIELD_MASK)
        {
            const unsigned long long literal = (unsigned long long)control + 1ULL;
            if ((literal > (capacity - written)) || (literal > (in_bytes - at)))
            {
                return ENGINE_BYTES_ERROR;
            }
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + written, .src = in + at, .bytes = (size_t)literal);
            written += literal;
            at += literal;
            if (at >= in_bytes)
            {
                return (long long)written;
            }
            control = in[at];
            at += 1ULL;
            continue;
        }
        unsigned long long length = (unsigned long long)(control >> BLOSCLZ_MATCH_SHIFT) - 1ULL;
        const unsigned int near_high = control & BLOSCLZ_FIELD_MASK;
        if (length == BLOSCLZ_LENGTH_EXTENDED)
        {
            unsigned int extension = BLOSCLZ_EXTENSION_MORE;
            while (extension == BLOSCLZ_EXTENSION_MORE)
            {
                if ((at + 1ULL) >= in_bytes)
                {
                    return ENGINE_BYTES_ERROR;
                }
                extension = in[at];
                at += 1ULL;
                length += extension;
            }
        }
        else if ((at + 1ULL) >= in_bytes)
        {
            return ENGINE_BYTES_ERROR;
        }
        const unsigned int code = in[at];
        at += 1ULL;
        length += BLOSCLZ_LENGTH_MINIMUM;
        unsigned long long distance = ((unsigned long long)near_high << 8u) + code + 1ULL;
        if ((code == BLOSCLZ_EXTENSION_MORE) && (near_high == BLOSCLZ_FIELD_MASK))
        {
            if ((at + 1ULL) >= in_bytes)
            {
                return ENGINE_BYTES_ERROR;
            }
            distance = EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = in + at, .width = MMGR_ENDIAN_16) +
                       BLOSCLZ_FAR_BASE + 1ULL;
            at += 2ULL;
        }
        if ((length > (capacity - written)) || (distance > written) || (at >= in_bytes))
        {
            return ENGINE_BYTES_ERROR;
        }
        control = in[at];
        at += 1ULL;
        blosc_match_copy(out, written, distance, length);
        written += length;
    }
}

// The forward byte shuffle of blosc_byte_unshuffle: each byte of an element into the plane of its place
static void blosc_byte_shuffle(const unsigned char *in, unsigned char *shuffled, unsigned long long bytes,
                               unsigned long long element_bytes)
{
    const unsigned long long elements = bytes / element_bytes;
    for (unsigned long long lane = 0ULL; lane < element_bytes; lane += 1ULL)
    {
        unsigned char *const plane = shuffled + (lane * elements);
        for (unsigned long long element = 0ULL; element < elements; element += 1ULL)
        {
            plane[element] = in[(element * element_bytes) + lane];
        }
    }
    const unsigned long long total_bytes = elements * element_bytes;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shuffled + total_bytes, .src = in + total_bytes,
               .bytes = (size_t)(bytes - total_bytes));
}

// The forward bit shuffle of blosc_bit_unshuffle. The transpose of an 8 by 8 bit matrix is its own inverse, and so the
// same groups go back through it
static void blosc_bit_shuffle(const unsigned char *in, unsigned char *shuffled, unsigned long long bytes,
                              unsigned long long element_bytes)
{
    const unsigned long long elements = bytes / element_bytes;
    if ((elements % BLOSC_BIT_GROUP) != 0ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shuffled, .src = in, .bytes = (size_t)bytes);
        return;
    }
    const unsigned long long row_bytes = elements / BLOSC_BIT_GROUP;
    for (unsigned long long lane = 0ULL; lane < element_bytes; lane += 1ULL)
    {
        unsigned char *const rows = shuffled + (lane * BLOSC_BIT_GROUP * row_bytes);
        for (unsigned long long group = 0ULL; group < row_bytes; group += 1ULL)
        {
            const unsigned char *const lanes = in + (group * BLOSC_BIT_GROUP * element_bytes) + lane;
            unsigned long long gathered = 0ULL;
            for (unsigned long long element = 0ULL; element < BLOSC_BIT_GROUP; element += 1ULL)
            {
                gathered |= (unsigned long long)lanes[element * element_bytes] << (element * 8ULL);
            }
            const unsigned long long transposed = blosc_transpose(gathered);
            for (unsigned long long bit = 0ULL; bit < BLOSC_BIT_GROUP; bit += 1ULL)
            {
                rows[(bit * row_bytes) + group] = (unsigned char)((transposed >> (bit * 8ULL)) & 0xFFULL);
            }
        }
    }
    const unsigned long long total_bytes = elements * element_bytes;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shuffled + total_bytes, .src = in + total_bytes,
               .bytes = (size_t)(bytes - total_bytes));
}

// The record's bytes `count` from `from` put at `*at`, or counted alone where the record is NULL. 1, or 0 for no room
static int blosc_recorded(const BloscParseRequest *request, unsigned long long *at, const unsigned char *from,
                          unsigned long long count)
{
    if ((request->record != NULL) && (count > (request->record_capacity - *at)))
    {
        return 0;
    }
    if ((request->record != NULL) && (count != 0ULL))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request->record + *at, .src = from, .bytes = (size_t)count);
    }
    *at += count;
    return 1;
}

long long blosc_parse(const BloscParseRequest *request)
{
    const unsigned char *const chunk = request->chunk;
    BloscHead head;
    if ((chunk == NULL) || !blosc_head(chunk, request->chunk_bytes, &head))
    {
        return ENGINE_BYTES_ERROR;
    }
    const int copied = ((head.flags & BLOSC_FLAG_COPIED) != 0u) || (head.total_bytes == 0ULL);
    // a stream of another codec has a parse of its own, which the record does not hold yet
    if (!copied && (blosc_engine_codecs[head.codec] != ENGINE_CODEC_LZ4))
    {
        return ENGINE_BYTES_ERROR;
    }
    unsigned long long at = 0ULL;
    int ok = blosc_recorded(request, &at, chunk, BLOSC_HEADER_BYTES) &&
             blosc_recorded(request, &at, chunk + BLOSC_HEADER_BYTES, head.streams_from - BLOSC_HEADER_BYTES);
    // a stream decoded and coded again by the fast compressor, to hold against the chunk's own
    const int tried = !copied && (request->acceleration != 0u);
    // the plain block and its code again end with this call: cells of the temporary tier
    unsigned char *const plain = tried ? (unsigned char *)platform_cell_taken((size_t)head.block_bytes + 1u,
                                                                              platform_place_g_program_owner,
                                                                              PLATFORM_TIER_TEMPORARY)
                                       : NULL;
    unsigned char *const again = tried ? (unsigned char *)platform_cell_taken((size_t)head.block_bytes + 1u,
                                                                              platform_place_g_program_owner,
                                                                              PLATFORM_TIER_TEMPORARY)
                                       : NULL;
    ok = ok && (!tried || ((plain != NULL) && (again != NULL)));
    unsigned long long covered = 0ULL;
    for (unsigned long long block = 0ULL; ok && (block < head.block_count); block += 1ULL)
    {
        const unsigned long long start =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = chunk + BLOSC_HEADER_BYTES + (block * BLOSC_START_BYTES),
                       .width = MMGR_ENDIAN_32);
        unsigned long long streams = 1ULL;
        const unsigned long long bytes =
            blosc_block_shape(head.flags, head.element_bytes, head.total_bytes, head.block_bytes, block, &streams);
        ok = (bytes != 0ULL) && (start >= head.streams_from) && (start <= head.chunk_bytes);
        const unsigned long long stream_bytes = ok ? (bytes / streams) : 0ULL;
        unsigned long long place = start;
        for (unsigned long long stream = 0ULL; ok && (stream < streams); stream += 1ULL)
        {
            ok = (head.chunk_bytes - place) >= BLOSC_START_BYTES;
            const unsigned long long packed =
                ok ? EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = chunk + place, .width = MMGR_ENDIAN_32) : 0ULL;
            ok = ok && blosc_recorded(request, &at, chunk + place, BLOSC_START_BYTES) &&
                 (packed <= (head.chunk_bytes - place - BLOSC_START_BYTES));
            place += BLOSC_START_BYTES;
            if (ok && (packed != stream_bytes))
            {
                int same = 0;
                if (tried)
                {
                    const EngineBytesRequest decode = {chunk + place, packed, plain, stream_bytes};
                    const Lz4FastRequest fast = {plain, stream_bytes, request->acceleration, again, packed};
                    same = (lz4_block_decode(&decode) == (long long)stream_bytes) &&
                           (lz4_block_fast(&fast) == (long long)packed) &&
                           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = again, .other = chunk + place,
                                       .bytes = (size_t)packed) == 0);
                }
                unsigned char word[4];
                (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = word, .val = same ? request->acceleration : 0u,
                                 .width = MMGR_ENDIAN_32);
                ok = blosc_recorded(request, &at, word, BLOSC_START_BYTES);
                const Lz4ParseRequest parse = {chunk + place, packed, stream_bytes,
                                               (request->record != NULL) ? (request->record + at) : NULL,
                                               (request->record != NULL) ? (request->record_capacity - at) : 0ULL};
                const long long recorded = (ok && !same) ? lz4_block_parse(&parse) : 0LL;
                ok = ok && (recorded >= 0LL);
                at += ok ? (unsigned long long)recorded : 0ULL;
            }
            place += packed;
        }
        covered += ok ? (place - start) : 0ULL;
    }
    platform_cell_released(again, platform_place_g_program_owner);
    platform_cell_released(plain, platform_place_g_program_owner);
    // The replay writes each block at its start. The blocks of a coded chunk must thus lie over the bytes past the
    // starts, each byte once. The record then leaves out no byte of the chunk. A copied chunk has no blocks, and its
    // bytes past the header are its data
    ok = ok && (copied || (covered == (head.chunk_bytes - head.streams_from)));
    return ok ? (long long)at : ENGINE_BYTES_ERROR;
}

long long blosc_replay(const BloscReplayRequest *request)
{
    const unsigned char *const record = request->record;
    unsigned char *const out = request->out;
    BloscHead head;
    const unsigned long long stated =
        ((record != NULL) && (request->record_bytes >= BLOSC_HEADER_BYTES))
            ? EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 12u, .width = MMGR_ENDIAN_32)
            : 0ULL;
    int ok = (stated != 0ULL) && (out != NULL) && (stated <= request->out_capacity) &&
             blosc_head(record, stated, &head) && (head.total_bytes == request->data_bytes);
    if (!ok)
    {
        return ENGINE_BYTES_ERROR;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .bytes = (size_t)stated, .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = record, .bytes = (size_t)BLOSC_HEADER_BYTES);
    if (((head.flags & BLOSC_FLAG_COPIED) != 0u) || (head.total_bytes == 0ULL))
    {
        if (head.total_bytes != 0ULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + BLOSC_HEADER_BYTES, .src = request->data,
                       .bytes = (size_t)head.total_bytes);
        }
        return (request->record_bytes == BLOSC_HEADER_BYTES) ? (long long)stated : ENGINE_BYTES_ERROR;
    }
    unsigned long long at = head.streams_from;
    ok = (blosc_engine_codecs[head.codec] == ENGINE_CODEC_LZ4) && (request->record_bytes >= at);
    if (ok)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + BLOSC_HEADER_BYTES, .src = record + BLOSC_HEADER_BYTES,
                   .bytes = (size_t)(at - BLOSC_HEADER_BYTES));
    }
    unsigned char *const shuffled = ok ? (unsigned char *)platform_cell_taken((size_t)head.block_bytes,
                                                                              platform_place_g_program_owner,
                                                                              PLATFORM_TIER_TEMPORARY)
                                       : NULL;
    ok = ok && (shuffled != NULL);
    for (unsigned long long block = 0ULL; ok && (block < head.block_count); block += 1ULL)
    {
        unsigned long long streams = 1ULL;
        const unsigned long long bytes =
            blosc_block_shape(head.flags, head.element_bytes, head.total_bytes, head.block_bytes, block, &streams);
        const unsigned long long start =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + BLOSC_HEADER_BYTES + (block * BLOSC_START_BYTES),
                       .width = MMGR_ENDIAN_32);
        ok = (bytes != 0ULL) && (start >= head.streams_from) && (start <= stated);
        const unsigned char *const plain = request->data + (block * head.block_bytes);
        const unsigned int kind = ok ? blosc_shuffle_kind(head.flags, head.element_bytes, bytes) : 0u;
        if (kind == 1u)
        {
            blosc_byte_shuffle(plain, shuffled, bytes, head.element_bytes);
        }
        else if (kind == 2u)
        {
            blosc_bit_shuffle(plain, shuffled, bytes, head.element_bytes);
        }
        const unsigned char *const source = (kind != 0u) ? shuffled : plain;
        const unsigned long long stream_bytes = ok ? (bytes / streams) : 0ULL;
        unsigned long long place = start;
        for (unsigned long long stream = 0ULL; ok && (stream < streams); stream += 1ULL)
        {
            ok = ((request->record_bytes - at) >= BLOSC_START_BYTES) && ((stated - place) >= BLOSC_START_BYTES);
            const unsigned long long packed =
                ok ? EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + at, .width = MMGR_ENDIAN_32) : 0ULL;
            if (ok)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + place, .src = record + at,
                           .bytes = (size_t)BLOSC_START_BYTES);
            }
            at += BLOSC_START_BYTES;
            place += BLOSC_START_BYTES;
            ok = ok && (packed <= (stated - place));
            const unsigned char *const data = source + (stream * stream_bytes);
            if (ok && (packed == stream_bytes))
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + place, .src = data, .bytes = (size_t)stream_bytes);
            }
            else if (ok)
            {
                ok = (request->record_bytes - at) >= BLOSC_START_BYTES;
                const unsigned int acceleration =
                    ok ? (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + at,
                                                  .width = MMGR_ENDIAN_32)
                       : 0u;
                at += ok ? BLOSC_START_BYTES : 0ULL;
                unsigned long long used = 0ULL;
                const Lz4ReplayRequest replay = {data,  stream_bytes, record + at, request->record_bytes - at,
                                                 &used, out + place,  packed};
                const Lz4FastRequest fast = {data, stream_bytes, acceleration, out + place, packed};
                ok = ok &&
                     (((acceleration != 0u) ? lz4_block_fast(&fast) : lz4_block_replay(&replay)) == (long long)packed);
                at += (acceleration == 0u) ? used : 0ULL;
            }
            place += packed;
        }
    }
    platform_cell_released(shuffled, platform_place_g_program_owner);
    ok = ok && (at == request->record_bytes);
    return ok ? (long long)stated : ENGINE_BYTES_ERROR;
}
