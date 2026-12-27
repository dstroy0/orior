// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// inflate_blocks.c: stored, fixed and dynamic blocks, zlib and gzip
#include "../zip/zip.h"
#include "endian/endian.h"
#include "inflate_internal.h"
#include "memoria_operor/memoria_operor.h"

static const unsigned char inflate_code_length_order[INFLATE_CODE_LENGTH_CODES] = {
    16u, 17u, 18u, 0u, 8u, 7u, 9u, 6u, 10u, 5u, 11u, 4u, 12u, 3u, 13u, 2u, 14u, 1u, 15u};

static int inflate_stored(InflateStream *stream)
{
    inflate_align(stream);
    if ((stream->in_bytes - stream->at) < 4ULL)
    {
        return 0;
    }
    const unsigned char *const header = stream->in + stream->at;
    const unsigned int length =
        (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = header, .width = MMGR_ENDIAN_16);
    const unsigned int complement =
        (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = header + 2u, .width = MMGR_ENDIAN_16);
    if ((length ^ 0xFFFFu) != complement)
    {
        return 0;
    }
    stream->at += 4ULL;
    const unsigned long long left = stream->in_bytes - stream->at;
    const unsigned long long room = stream->out_capacity - stream->written;
    const unsigned long long least = (left < room) ? left : room;
    if ((least < length) && (stream->part == 0u))
    {
        return 0;
    }
    const unsigned long long count = (least < length) ? least : length;
    if (count != 0ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = stream->out + stream->written, .src = stream->in + stream->at,
                   .bytes = (embed_word)count);
    }
    stream->at += count;
    stream->written += count;
    return count == length;
}

static int inflate_fixed(InflateStream *stream)
{
    unsigned char lengths[INFLATE_LITERAL_CODES + INFLATE_DISTANCE_CODES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = lengths, .bytes = 144u, .val = 8u);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = lengths + 144u, .bytes = 112u, .val = 9u);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = lengths + 256u, .bytes = 24u, .val = 7u);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = lengths + 280u, .bytes = 8u, .val = 8u);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = lengths + INFLATE_LITERAL_CODES, .bytes = INFLATE_DISTANCE_CODES,
               .val = 5u);
    InflateHuffman literals;
    InflateHuffman distances;
    return inflate_build(&literals, lengths, INFLATE_LITERAL_CODES, 1) &&
           inflate_build(&distances, lengths + INFLATE_LITERAL_CODES, INFLATE_DISTANCE_CODES, 1) &&
           inflate_codes(stream, &literals, &distances);
}

static int inflate_dynamic(InflateStream *stream)
{
    unsigned int literal_count = 0u;
    unsigned int distance_count = 0u;
    unsigned int code_length_count = 0u;
    if (!inflate_take(stream, 5u, &literal_count) || !inflate_take(stream, 5u, &distance_count) ||
        !inflate_take(stream, 4u, &code_length_count))
    {
        return 0;
    }
    literal_count += 257u;
    distance_count += 1u;
    code_length_count += 4u;
    if ((literal_count > INFLATE_LITERAL_LIMIT) || (distance_count > INFLATE_DISTANCE_LIMIT))
    {
        return 0;
    }
    unsigned char code_lengths[INFLATE_CODE_LENGTH_CODES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = code_lengths, .bytes = EMBED_SIZEOF(code_lengths), .val = 0u);
    for (unsigned int at = 0u; at < code_length_count; at += 1u)
    {
        unsigned int value = 0u;
        if (!inflate_take(stream, 3u, &value))
        {
            return 0;
        }
        code_lengths[inflate_code_length_order[at]] = (unsigned char)value;
    }
    InflateHuffman code_huffman;
    if (!inflate_build(&code_huffman, code_lengths, INFLATE_CODE_LENGTH_CODES, 0))
    {
        return 0;
    }
    unsigned char lengths[INFLATE_LITERAL_CODES + INFLATE_DISTANCE_CODES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = lengths, .bytes = EMBED_SIZEOF(lengths), .val = 0u);
    const unsigned int total = literal_count + distance_count;
    unsigned int filled = 0u;
    while (filled < total)
    {
        unsigned int symbol = 0u;
        if (!inflate_symbol(stream, &code_huffman, &symbol))
        {
            return 0;
        }
        if (symbol < 16u)
        {
            lengths[filled] = (unsigned char)symbol;
            filled += 1u;
            continue;
        }
        if ((symbol == 16u) && (filled == 0u))
        {
            return 0;
        }
        const unsigned char repeated = (unsigned char)((symbol == 16u) ? lengths[filled - 1u] : 0u);
        const unsigned int extra_bits = (symbol == 16u) ? 2u : ((symbol == 17u) ? 3u : 7u);
        const unsigned int base = (symbol == 18u) ? 11u : 3u;
        unsigned int extra = 0u;
        if (!inflate_take(stream, extra_bits, &extra))
        {
            return 0;
        }
        const unsigned int repeat = base + extra;
        if (repeat > (total - filled))
        {
            return 0;
        }
        EMBED_CALL(memor.set, MemoriaCfg, .dst = lengths + filled, .bytes = repeat, .val = repeated);
        filled += repeat;
    }
    if (lengths[INFLATE_END_OF_BLOCK] == 0u)
    {
        return 0;
    }
    InflateHuffman literals;
    InflateHuffman distances;
    return inflate_build(&literals, lengths, literal_count, 1) &&
           inflate_build(&distances, lengths + literal_count, distance_count, 1) &&
           inflate_codes(stream, &literals, &distances);
}

static int inflate_blocks(InflateStream *stream)
{
    unsigned int last_block = 0u;
    while (last_block == 0u)
    {
        unsigned int header = 0u;
        if (!inflate_take(stream, 3u, &header))
        {
            return 0;
        }
        last_block = header & 1u;
        const unsigned int block_type = header >> 1u;
        const int ok = (block_type == 0u)   ? inflate_stored(stream)
                       : (block_type == 1u) ? inflate_fixed(stream)
                       : (block_type == 2u) ? inflate_dynamic(stream)
                                            : 0;
        if (!ok)
        {
            return 0;
        }
    }
    inflate_align(stream);
    return 1;
}

static unsigned long long inflate_skip_string(const unsigned char *bytes, unsigned long long cursor,
                                              unsigned long long available)
{
    // the string's terminator, past which the next field starts; 0 where the bytes hold none
    const unsigned char *const ended =
        (const unsigned char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = bytes + cursor,
                                          .bytes = (cursor < available) ? (available - cursor) : 0ULL, .val = 0u);
    return (ended != EMBED_NULL) ? ((unsigned long long)(ended - bytes) + 1ULL) : 0ULL;
}

static long long inflate_error(const EngineBytesRequest *request, unsigned long long touched)
{
    if (touched != 0ULL)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = request->out, .bytes = (embed_word)touched, .val = 0);
    }
    return ENGINE_BYTES_ERROR;
}

long long inflate_raw_decode(const EngineBytesRequest *request)
{
    InflateStream stream = {request->in,  request->in_bytes,     0ULL, 0ULL, 0u,
                            request->out, request->out_capacity, 0ULL, 0u};
    if (!inflate_blocks(&stream) || (stream.at != stream.in_bytes))
    {
        return inflate_error(request, stream.written);
    }
    return (long long)stream.written;
}

// whether the bytes of `request` begin with a zlib header
static int inflate_zlib_headed(const EngineBytesRequest *request)
{
    if (request->in_bytes < 2ULL)
    {
        return 0;
    }
    const unsigned int method = request->in[0u];
    const unsigned int flags = request->in[1u];
    return ((method & 15u) == 8u) && ((method >> 4u) <= 7u) && ((((method << 8u) | flags) % 31u) == 0u) &&
           ((flags & 0x20u) == 0u);
}

long long inflate_zlib_part(const EngineBytesRequest *request)
{
    if (!inflate_zlib_headed(request))
    {
        return 0;
    }
    InflateStream stream = {.in = request->in + 2u,
                            .in_bytes = request->in_bytes - 2ULL,
                            .out = request->out,
                            .out_capacity = request->out_capacity,
                            .part = 1u};
    (void)inflate_blocks(&stream);
    // the count is the capacity at the most, which is far below 63 bits
    return (long long)stream.written;
}

long long inflate_zlib_decode(const EngineBytesRequest *request)
{
    if (!inflate_zlib_headed(request))
    {
        return ENGINE_BYTES_ERROR;
    }
    InflateStream stream = {request->in + 2u, request->in_bytes - 2ULL, 0ULL, 0ULL, 0u,
                            request->out,     request->out_capacity,    0ULL, 0u};
    if (!inflate_blocks(&stream) || ((stream.in_bytes - stream.at) != 4ULL))
    {
        return inflate_error(request, stream.written);
    }
    const unsigned char *const trailer = stream.in + stream.at;
    const unsigned int stored =
        (unsigned int)EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = trailer, .width = MMGR_ENDIAN_32);
    if (stored != zip_adler32(stream.out, stream.written))
    {
        return inflate_error(request, stream.written);
    }
    return (long long)stream.written;
}

static int inflate_gzip_member(const EngineBytesRequest *request, unsigned long long *at, unsigned long long *total)
{
    const unsigned char *const member = request->in + *at;
    const unsigned long long available = request->in_bytes - *at;
    if (available < INFLATE_GZIP_HEADER)
    {
        return 0;
    }
    const unsigned int flags = member[3u];
    if ((member[0u] != 0x1Fu) || (member[1u] != 0x8Bu) || (member[2u] != 8u) || ((flags & 0xE0u) != 0u))
    {
        return 0;
    }
    unsigned long long cursor = INFLATE_GZIP_HEADER;
    if ((flags & 4u) != 0u)
    {
        if ((available - cursor) < 2ULL)
        {
            return 0;
        }
        const unsigned long long extra_length =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = member + cursor, .width = MMGR_ENDIAN_16);
        cursor += 2ULL;
        if ((available - cursor) < extra_length)
        {
            return 0;
        }
        cursor += extra_length;
    }
    if ((flags & 8u) != 0u)
    {
        cursor = inflate_skip_string(member, cursor, available);
        if (cursor == 0ULL)
        {
            return 0;
        }
    }
    if ((flags & 16u) != 0u)
    {
        cursor = inflate_skip_string(member, cursor, available);
        if (cursor == 0ULL)
        {
            return 0;
        }
    }
    if ((flags & 2u) != 0u)
    {
        if ((available - cursor) < 2ULL)
        {
            return 0;
        }
        const unsigned int header_check =
            (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = member + cursor, .width = MMGR_ENDIAN_16);
        if (header_check != (zip_crc32(member, cursor) & 0xFFFFULL))
        {
            return 0;
        }
        cursor += 2ULL;
    }
    InflateStream stream = {member + cursor,
                            available - cursor,
                            0ULL,
                            0ULL,
                            0u,
                            request->out + *total,
                            request->out_capacity - *total,
                            0ULL};
    const int inflated = inflate_blocks(&stream);
    *total += stream.written;
    if (!inflated || ((stream.in_bytes - stream.at) < INFLATE_GZIP_TRAILER))
    {
        return 0;
    }
    const unsigned char *const trailer = stream.in + stream.at;
    const unsigned int crc =
        (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = trailer, .width = MMGR_ENDIAN_32);
    const unsigned int size =
        (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = trailer + 4u, .width = MMGR_ENDIAN_32);
    const int trailer_ok =
        (crc == zip_crc32(stream.out, stream.written)) && (size == (unsigned int)(stream.written & 0xFFFFFFFFULL));
    *at += cursor + stream.at + INFLATE_GZIP_TRAILER;
    return trailer_ok;
}

long long inflate_gzip_decode(const EngineBytesRequest *request)
{
    unsigned long long at = 0ULL;
    unsigned long long total = 0ULL;
    int ok = (request->in_bytes != 0ULL);
    while (ok && (at < request->in_bytes))
    {
        ok = inflate_gzip_member(request, &at, &total);
    }
    if (!ok)
    {
        return inflate_error(request, total);
    }
    return (long long)total;
}
