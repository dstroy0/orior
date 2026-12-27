// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// zstd_frame.c: sequences, XXH64, blocks, frames and the decoder
#include "../../platform/platform.h"
#include "memoria_operor/memoria_operor.h"
#include "zstd_internal.h"

static const ZstdTableType zstd_literal_length_type = {zstd_literal_length_predefined, ZSTD_LITERAL_LENGTH_SYMBOLS, 6u,
                                                       ZSTD_LITERAL_LENGTH_SYMBOLS, 9u};

static const ZstdTableType zstd_match_length_type = {zstd_match_length_predefined, ZSTD_MATCH_LENGTH_SYMBOLS, 6u,
                                                     ZSTD_MATCH_LENGTH_SYMBOLS, 9u};

static const ZstdTableType zstd_offset_type = {zstd_offset_predefined, ZSTD_OFFSET_PREDEFINED_SYMBOLS, 5u,
                                               ZSTD_OFFSET_SYMBOLS, 8u};

static const unsigned int zstd_dictionary_widths[4u] = {0u, 1u, 2u, 4u};

static const unsigned int zstd_content_widths[4u] = {0u, 2u, 4u, 8u};

static int zstd_sequences(ZstdDecoder *decoder, ZstdSpan *input)
{
    if (input->length == 0ULL)
    {
        return 0;
    }
    const unsigned int first = input->bytes[0u];
    const unsigned int header = (first < 128u) ? 1u : ((first < 255u) ? 2u : 3u);
    if (input->length < header)
    {
        return 0;
    }
    const unsigned long long count =
        (header == 1u) ? (unsigned long long)first
        : (header == 2u)
            ? ((((unsigned long long)first - 128ULL) << 8u) + input->bytes[1u])
            : (EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &input->bytes[1u], .width = MMGR_ENDIAN_16) +
               0x7F00ULL);
    zstd_advance(input, header);
    if (count == 0ULL)
    {
        return (input->length == 0ULL) && zstd_literal_copy(decoder, decoder->literal_count);
    }
    if (input->length == 0ULL)
    {
        return 0;
    }
    const unsigned int modes = input->bytes[0u];
    zstd_advance(input, 1ULL);
    if (((modes & 3u) != 0u) ||
        !zstd_table_prepare(input, modes >> 6u, &zstd_literal_length_type, &decoder->literal_lengths) ||
        !zstd_table_prepare(input, (modes >> 4u) & 3u, &zstd_offset_type, &decoder->offsets) ||
        !zstd_table_prepare(input, (modes >> 2u) & 3u, &zstd_match_length_type, &decoder->match_lengths))
    {
        return 0;
    }
    ZstdBackwardStream stream;
    if (!zstd_backward_open(&stream, input->bytes, input->length))
    {
        return 0;
    }
    unsigned int literal_state = (unsigned int)zstd_backward_read(&stream, decoder->literal_lengths.accuracy);
    unsigned int offset_state = (unsigned int)zstd_backward_read(&stream, decoder->offsets.accuracy);
    unsigned int match_state = (unsigned int)zstd_backward_read(&stream, decoder->match_lengths.accuracy);
    for (unsigned long long sequence = 0ULL; sequence < count; sequence += 1ULL)
    {
        const ZstdFseCell literal_cell = decoder->literal_lengths.cells[literal_state];
        const ZstdFseCell offset_cell = decoder->offsets.cells[offset_state];
        const ZstdFseCell match_cell = decoder->match_lengths.cells[match_state];
        const unsigned int offset_code = offset_cell.symbol;
        const unsigned long long offset_value = (1ULL << offset_code) + zstd_backward_read(&stream, offset_code);
        const unsigned long long match_length = zstd_match_length_baselines[match_cell.symbol] +
                                                zstd_backward_read(&stream, zstd_match_length_extra[match_cell.symbol]);
        const unsigned long long literal_length =
            zstd_literal_length_baselines[literal_cell.symbol] +
            zstd_backward_read(&stream, zstd_literal_length_extra[literal_cell.symbol]);
        unsigned long long offset = 0ULL;
        if (!zstd_offset_resolve(decoder, offset_value, literal_length, &offset) ||
            !zstd_literal_copy(decoder, literal_length) || !zstd_match_copy(decoder, offset, match_length))
        {
            return 0;
        }
        if ((sequence + 1ULL) < count)
        {
            literal_state = literal_cell.baseline + (unsigned int)zstd_backward_read(&stream, literal_cell.bits);
            match_state = match_cell.baseline + (unsigned int)zstd_backward_read(&stream, match_cell.bits);
            offset_state = offset_cell.baseline + (unsigned int)zstd_backward_read(&stream, offset_cell.bits);
        }
    }
    return (stream.position == 0LL) && zstd_literal_copy(decoder, decoder->literal_count - decoder->literals_used);
}

static unsigned long long zstd_rotate(unsigned long long value, unsigned int bits)
{
    return (value << bits) | (value >> (64u - bits));
}

static unsigned long long zstd_xxh64_round(unsigned long long accumulator, unsigned long long lane)
{
    const unsigned long long mixed = accumulator + (lane * ZSTD_XXH64_PRIME_TWO);
    return zstd_rotate(mixed, 31u) * ZSTD_XXH64_PRIME_ONE;
}

static unsigned long long zstd_xxh64_merge(unsigned long long hash, unsigned long long lane)
{
    const unsigned long long mixed = hash ^ zstd_xxh64_round(0ULL, lane);
    return (mixed * ZSTD_XXH64_PRIME_ONE) + ZSTD_XXH64_PRIME_FOUR;
}

unsigned long long zstd_xxh64(const unsigned char *bytes, unsigned long long length)
{
    unsigned long long at = 0ULL;
    unsigned long long hash = ZSTD_XXH64_PRIME_FIVE;
    if (length >= 32ULL)
    {
        unsigned long long lanes[4u] = {ZSTD_XXH64_PRIME_ONE + ZSTD_XXH64_PRIME_TWO, ZSTD_XXH64_PRIME_TWO, 0ULL,
                                        0ULL - ZSTD_XXH64_PRIME_ONE};
        while ((length - at) >= 32ULL)
        {
            for (unsigned int lane = 0u; lane < 4u; lane += 1u)
            {
                lanes[lane] = zstd_xxh64_round(lanes[lane],
                                               EMBED_CALL(parva_extremitas.rd, EndianCfg,
                                                          .src = &bytes[at + (8ULL * lane)], .width = MMGR_ENDIAN_64));
            }
            at += 32ULL;
        }
        hash = zstd_rotate(lanes[0u], 1u) + zstd_rotate(lanes[1u], 7u) + zstd_rotate(lanes[2u], 12u) +
               zstd_rotate(lanes[3u], 18u);
        for (unsigned int lane = 0u; lane < 4u; lane += 1u)
        {
            hash = zstd_xxh64_merge(hash, lanes[lane]);
        }
    }
    hash += length;
    while ((length - at) >= 8ULL)
    {
        hash ^= zstd_xxh64_round(
            0ULL, EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &bytes[at], .width = MMGR_ENDIAN_64));
        hash = (zstd_rotate(hash, 27u) * ZSTD_XXH64_PRIME_ONE) + ZSTD_XXH64_PRIME_FOUR;
        at += 8ULL;
    }
    if ((length - at) >= 4ULL)
    {
        hash ^= EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &bytes[at], .width = MMGR_ENDIAN_32) *
                ZSTD_XXH64_PRIME_ONE;
        hash = (zstd_rotate(hash, 23u) * ZSTD_XXH64_PRIME_TWO) + ZSTD_XXH64_PRIME_THREE;
        at += 4ULL;
    }
    while (at < length)
    {
        hash ^= (unsigned long long)bytes[at] * ZSTD_XXH64_PRIME_FIVE;
        hash = zstd_rotate(hash, 11u) * ZSTD_XXH64_PRIME_ONE;
        at += 1ULL;
    }
    hash ^= hash >> 33u;
    hash *= ZSTD_XXH64_PRIME_TWO;
    hash ^= hash >> 29u;
    hash *= ZSTD_XXH64_PRIME_THREE;
    hash ^= hash >> 32u;
    return hash;
}

static int zstd_block(ZstdDecoder *decoder, ZstdSpan *input, int *last)
{
    if (input->length < 3ULL)
    {
        return 0;
    }
    const unsigned long long header =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = input->bytes, .width = MMGR_ENDIAN_24);
    const unsigned int type = (unsigned int)((header >> 1u) & 3ULL);
    const unsigned long long size = header >> 3u;
    zstd_advance(input, 3ULL);
    *last = (int)(header & 1ULL);
    decoder->block_start = decoder->written;
    if ((type == 3u) || (size > decoder->block_max))
    {
        return 0;
    }
    if (type == 1u)
    {
        if ((input->length == 0ULL) || !zstd_output_fits(decoder, size))
        {
            return 0;
        }
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &decoder->out[decoder->written], .bytes = (embed_word)size,
                   .val = input->bytes[0u]);
        decoder->written += size;
        zstd_advance(input, 1ULL);
        return 1;
    }
    if (size > input->length)
    {
        return 0;
    }
    ZstdSpan content = {input->bytes, size};
    zstd_advance(input, size);
    if (type == 0u)
    {
        if (!zstd_output_fits(decoder, size))
        {
            return 0;
        }
        (((const unsigned char *)(&decoder->out[decoder->written]) <= (const unsigned char *)(content.bytes))
             ? EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &decoder->out[decoder->written], .src = content.bytes,
                          .bytes = (embed_word)size)
             : EMBED_CALL(memor.move_up, MemoriaCfg, .dst = &decoder->out[decoder->written], .src = content.bytes,
                          .bytes = (embed_word)size));
        decoder->written += size;
        return 1;
    }
    return zstd_literals(decoder, &content) && zstd_sequences(decoder, &content);
}

static int zstd_frame(ZstdDecoder *decoder, ZstdSpan *input)
{
    if (input->length < 5ULL)
    {
        return 0;
    }
    const unsigned int descriptor = input->bytes[4u];
    const unsigned int single = (descriptor >> 5u) & 1u;
    const unsigned int checksum = (descriptor >> 2u) & 1u;
    const unsigned int window_width = (single != 0u) ? 0u : 1u;
    const unsigned int dictionary_width = zstd_dictionary_widths[descriptor & 3u];
    const unsigned int content_width = ((descriptor >> 6u) == 0u) ? single : zstd_content_widths[descriptor >> 6u];
    const unsigned int header = 5u + window_width + dictionary_width + content_width;
    if ((((descriptor >> 3u) & 1u) != 0u) || (input->length < header))
    {
        return 0;
    }
    const unsigned int window_byte = input->bytes[5u];
    const unsigned long long window_base = 1ULL << (10u + (window_byte >> 3u));
    // either field can be absent, a width of 0, and an absent field reads as 0
    const unsigned long long dictionary =
        (dictionary_width == 0u) ? 0ULL
                                 : EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &input->bytes[5u + window_width],
                                              .width = (mmgr_endian_width)dictionary_width);
    const unsigned long long content_field =
        (content_width == 0u)
            ? 0ULL
            : EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &input->bytes[5u + window_width + dictionary_width],
                         .width = (mmgr_endian_width)content_width);
    const unsigned long long content = content_field + ((content_width == 2u) ? 256ULL : 0ULL);
    if ((dictionary != 0ULL) || ((content_width != 0u) && (content > (decoder->out_capacity - decoder->written))))
    {
        return 0;
    }
    decoder->window = (single != 0u) ? content : (window_base + ((window_base >> 3u) * (window_byte & 7u)));
    decoder->block_max = (decoder->window < ZSTD_BLOCK_MAXIMUM) ? decoder->window : ZSTD_BLOCK_MAXIMUM;
    decoder->frame_start = decoder->written;
    decoder->huffman_ready = 0;
    decoder->literal_lengths.ready = 0;
    decoder->match_lengths.ready = 0;
    decoder->offsets.ready = 0;
    decoder->repeat[0u] = 1ULL;
    decoder->repeat[1u] = 4ULL;
    decoder->repeat[2u] = 8ULL;
    zstd_advance(input, header);
    int last = 0;
    while (!last)
    {
        if (!zstd_block(decoder, input, &last))
        {
            return 0;
        }
    }
    const unsigned long long produced = decoder->written - decoder->frame_start;
    if ((content_width != 0u) && (produced != content))
    {
        return 0;
    }
    if (checksum == 0u)
    {
        return 1;
    }
    if (input->length < 4ULL)
    {
        return 0;
    }
    const unsigned long long stored =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = input->bytes, .width = MMGR_ENDIAN_32);
    const unsigned long long hash = zstd_xxh64(&decoder->out[decoder->frame_start], produced);
    zstd_advance(input, 4ULL);
    return stored == (hash & 0xFFFFFFFFULL);
}

// The room of a stream's coded bytes: the frame's head at its longest, then one block's header and bytes
#define ZSTD_STREAM_CODED_ROOM (ZSTD_BLOCK_MAXIMUM + 32ULL)

// The stream's coded bytes made to hold `want` bytes past those it used, from the frame's file. The bytes it used go
// first. 1, or 0 where the file ends first
static int zstd_stream_fetched(ZstdStream *stream, unsigned long long want)
{
    const unsigned long long kept = stream->coded_held - stream->coded_used;
    if (kept >= want)
    {
        return 1;
    }
    if ((kept != 0ULL) && (stream->coded_used != 0ULL))
    {
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = stream->coded, .src = &stream->coded[stream->coded_used],
                   .bytes = (embed_word)kept);
    }
    stream->coded_held = kept;
    stream->coded_used = 0ULL;
    const unsigned long long room = ZSTD_STREAM_CODED_ROOM - kept;
    const long long got = stream->fetch(stream->context, stream->fetched, &stream->coded[kept], room);
    if (got < 0LL)
    {
        return 0;
    }
    stream->fetched += (unsigned long long)got;
    stream->coded_held += (unsigned long long)got;
    return stream->coded_held >= want;
}

long zstd_stream_begun(ZstdStream *stream, ZstdStreamFetch fetch, void *context)
{
    if ((stream == EMBED_NULL) || (fetch == EMBED_NULL))
    {
        return -1L;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stream, .bytes = EMBED_SIZEOF(*stream), .val = 0);
    stream->fetch = fetch;
    stream->context = context;
    // The stream's room and decoder last past this call until zstd_stream_released. No call below the caller holds
    // that life: the persistent tier
    stream->coded = (unsigned char *)platform_cell_taken(ZSTD_STREAM_CODED_ROOM, platform_place_g_program_owner,
                                                         PLATFORM_TIER_PERSISTENT);
    ZstdDecoder *const decoder = (ZstdDecoder *)platform_cell_taken(
        EMBED_SIZEOF(ZstdDecoder), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    stream->state = decoder;
    if ((stream->coded == EMBED_NULL) || (decoder == EMBED_NULL) || !zstd_stream_fetched(stream, 6ULL) ||
        (EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = stream->coded, .width = MMGR_ENDIAN_32) != ZSTD_FRAME_MAGIC))
    {
        zstd_stream_released(stream);
        return -1L;
    }
    // the frame's head as zstd_frame reads it. A checksum covers the content whole, which the stream never holds
    const unsigned int descriptor = stream->coded[4u];
    const unsigned int single = (descriptor >> 5u) & 1u;
    const unsigned int window_width = (single != 0u) ? 0u : 1u;
    const unsigned int dictionary_width = zstd_dictionary_widths[descriptor & 3u];
    const unsigned int content_width = ((descriptor >> 6u) == 0u) ? single : zstd_content_widths[descriptor >> 6u];
    const unsigned int header = 5u + window_width + dictionary_width + content_width;
    if ((((descriptor >> 3u) & 1u) != 0u) || (((descriptor >> 2u) & 1u) != 0u) || (dictionary_width != 0u) ||
        !zstd_stream_fetched(stream, header) || ((single != 0u) && (content_width == 0u)))
    {
        zstd_stream_released(stream);
        return -1L;
    }
    const unsigned int window_byte = stream->coded[5u];
    const unsigned long long window_base = 1ULL << (10u + (window_byte >> 3u));
    const unsigned long long content_field =
        (content_width == 0u) ? 0ULL
                              : EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &stream->coded[5u + window_width],
                                           .width = (mmgr_endian_width)content_width);
    const unsigned long long content = content_field + ((content_width == 2u) ? 256ULL : 0ULL);
    stream->window_bytes = (single != 0u) ? content : (window_base + ((window_base >> 3u) * (window_byte & 7u)));
    const unsigned long long block_max =
        (stream->window_bytes < ZSTD_BLOCK_MAXIMUM) ? stream->window_bytes : ZSTD_BLOCK_MAXIMUM;
    // the window keeps the bytes a match may reach, and one block more decodes after them
    stream->capacity = stream->window_bytes + block_max;
    // the window lasts past this call until zstd_stream_released, with the room and the decoder: the persistent tier
    stream->window = (unsigned char *)platform_cell_taken((embed_word)stream->capacity + 1u,
                                                          platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (stream->window == EMBED_NULL)
    {
        zstd_stream_released(stream);
        return -1L;
    }
    stream->coded_used = header;
    decoder->out = stream->window;
    decoder->out_capacity = stream->capacity;
    decoder->written = 0ULL;
    decoder->window = stream->window_bytes;
    decoder->block_max = block_max;
    decoder->frame_start = 0ULL;
    decoder->huffman_ready = 0;
    decoder->literal_lengths.ready = 0;
    decoder->match_lengths.ready = 0;
    decoder->offsets.ready = 0;
    decoder->repeat[0u] = 1ULL;
    decoder->repeat[1u] = 4ULL;
    decoder->repeat[2u] = 8ULL;
    return 0L;
}

// The next block of the stream decoded into its window. The window first moves its oldest bytes out where the block
// may not fit. It keeps the bytes that a match may reach and those it has not given. 1, or 0 for a block not valid
static int zstd_stream_block(ZstdStream *stream)
{
    ZstdDecoder *const decoder = (ZstdDecoder *)stream->state;
    if ((decoder->written + decoder->block_max) > stream->capacity)
    {
        const unsigned long long ungiven = stream->given - stream->shift;
        const unsigned long long past =
            (decoder->written > stream->window_bytes) ? (decoder->written - stream->window_bytes) : 0ULL;
        const unsigned long long move = (ungiven < past) ? ungiven : past;
        if (move == 0ULL)
        {
            return 0;
        }
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = stream->window, .src = &stream->window[move],
                   .bytes = (embed_word)(decoder->written - move));
        decoder->written -= move;
        stream->shift += move;
    }
    if (!zstd_stream_fetched(stream, 3ULL))
    {
        return 0;
    }
    // the block's header gives the bytes of the block, and the stream fetches them whole first
    const unsigned long long head =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &stream->coded[stream->coded_used], .width = MMGR_ENDIAN_24);
    const unsigned long long type = (head >> 1u) & 3ULL;
    const unsigned long long size = (type == 1ULL) ? 1ULL : (head >> 3u);
    if ((size > decoder->block_max) || !zstd_stream_fetched(stream, 3ULL + size))
    {
        return 0;
    }
    ZstdSpan input = {&stream->coded[stream->coded_used], stream->coded_held - stream->coded_used};
    const unsigned long long before = input.length;
    const int ok = zstd_block(decoder, &input, &stream->last);
    stream->coded_used += before - input.length;
    return ok;
}

long long zstd_stream_read(ZstdStream *stream, unsigned char *out, unsigned long long count)
{
    if ((stream == EMBED_NULL) || (stream->state == EMBED_NULL))
    {
        return -1LL;
    }
    const ZstdDecoder *const decoder = (const ZstdDecoder *)stream->state;
    unsigned long long done = 0ULL;
    while (done < count)
    {
        const unsigned long long held = (stream->shift + decoder->written) - stream->given;
        if (held == 0ULL)
        {
            if ((stream->last != 0) || !zstd_stream_block(stream))
            {
                return -1LL;
            }
            continue;
        }
        const unsigned long long taken = ((count - done) < held) ? (count - done) : held;
        if (out != EMBED_NULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &out[done], .src = &stream->window[stream->given - stream->shift],
                       .bytes = (embed_word)taken);
        }
        done += taken;
        stream->given += taken;
    }
    return (long long)done;
}

unsigned long long zstd_stream_held(unsigned long long window_bytes)
{
    // the cells of zstd_stream_begun: its coded bytes, its decoder, and the window with one block more
    const unsigned long long block = (window_bytes < ZSTD_BLOCK_MAXIMUM) ? window_bytes : ZSTD_BLOCK_MAXIMUM;
    return ZSTD_STREAM_CODED_ROOM + EMBED_SIZEOF(ZstdDecoder) + window_bytes + block + 1ULL;
}

void zstd_stream_released(ZstdStream *stream)
{
    if (stream == EMBED_NULL)
    {
        return;
    }
    platform_cell_released(stream->window, platform_place_g_program_owner);
    platform_cell_released(stream->state, platform_place_g_program_owner);
    platform_cell_released(stream->coded, platform_place_g_program_owner);
    stream->window = EMBED_NULL;
    stream->state = EMBED_NULL;
    stream->coded = EMBED_NULL;
}

long long zstd_decode(const EngineBytesRequest *request)
{
    if (request->in_bytes == 0ULL)
    {
        return ENGINE_BYTES_ERROR;
    }
    // the decoder ends with this call: a cell of the temporary tier
    ZstdDecoder *const decoder =
        (ZstdDecoder *)platform_cell_taken((unsigned long long)(EMBED_SIZEOF(ZstdDecoder)),
                                           (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (decoder == EMBED_NULL)
    {
        return ENGINE_BYTES_ERROR;
    }
    decoder->out = request->out;
    decoder->out_capacity = request->out_capacity;
    decoder->written = 0ULL;
    ZstdSpan input = {request->in, request->in_bytes};
    int ok = 1;
    while (ok && (input.length > 0ULL))
    {
        const unsigned long long magic =
            (input.length >= 4ULL)
                ? EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = input.bytes, .width = MMGR_ENDIAN_32)
                : 0ULL;
        const unsigned long long skippable =
            (input.length >= 8ULL)
                ? EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &input.bytes[4u], .width = MMGR_ENDIAN_32)
                : 0ULL;
        if ((input.length >= 4ULL) && (magic == ZSTD_FRAME_MAGIC))
        {
            ok = zstd_frame(decoder, &input);
        }
        else if ((input.length >= 8ULL) && ((magic & ZSTD_SKIPPABLE_MASK) == ZSTD_SKIPPABLE_MAGIC) &&
                 (skippable <= (input.length - 8ULL)))
        {
            zstd_advance(&input, 8ULL + skippable);
        }
        else
        {
            ok = 0;
        }
    }
    const unsigned long long written = decoder->written;
    platform_cell_released(decoder, (unsigned int)platform_place_g_program_owner);
    if (!ok || (written > ZSTD_RESULT_MAXIMUM))
    {
        if (written > 0ULL)
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = request->out, .bytes = (embed_word)written, .val = 0);
        }
        return ENGINE_BYTES_ERROR;
    }
    return (long long)written;
}
