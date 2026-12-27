// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// zstd_literals.c: Huffman streams, literals, tables and copies
#include "memoria_operor/memoria_operor.h"
#include "zstd_internal.h"

static const ZstdTableType zstd_weight_type = {EMBED_NULL, 0u, 0u, ZSTD_WEIGHT_SYMBOLS, ZSTD_WEIGHT_ACCURACY_MAXIMUM};

static int zstd_huffman_describe(ZstdDecoder *decoder, ZstdSpan *input)
{
    if (input->length == 0ULL)
    {
        return 0;
    }
    unsigned char weights[ZSTD_HUFFMAN_WEIGHTS];
    unsigned int described = 0u;
    const unsigned int header = input->bytes[0u];
    zstd_advance(input, 1ULL);
    if (header >= 128u)
    {
        described = header - 127u;
        const unsigned long long packed = (described + 1u) / 2u;
        if (packed > input->length)
        {
            return 0;
        }
        for (unsigned int symbol = 0u; symbol < described; symbol += 1u)
        {
            const unsigned int byte = input->bytes[symbol / 2u];
            weights[symbol] = (unsigned char)(((symbol & 1u) != 0u) ? (byte & 15u) : (byte >> 4u));
        }
        zstd_advance(input, packed);
    }
    else
    {
        if ((header == 0u) || (header > input->length))
        {
            return 0;
        }
        ZstdSpan payload = {input->bytes, header};
        long counts[ZSTD_WEIGHT_SYMBOLS];
        unsigned int accuracy = 0u;
        ZstdFseTable table;
        if (!zstd_fse_describe(&payload, &zstd_weight_type, counts, &accuracy) ||
            !zstd_fse_build(&table, counts, ZSTD_WEIGHT_SYMBOLS, accuracy) ||
            !zstd_weights_decode(&table, &payload, weights, &described))
        {
            return 0;
        }
        zstd_advance(input, header);
    }
    unsigned int ranks[ZSTD_HUFFMAN_BITS_MAXIMUM + 1u];
    for (unsigned int weight = 0u; weight <= ZSTD_HUFFMAN_BITS_MAXIMUM; weight += 1u)
    {
        ranks[weight] = 0u;
    }
    unsigned long total = 0UL;
    for (unsigned int symbol = 0u; symbol < described; symbol += 1u)
    {
        const unsigned int weight = weights[symbol];
        if (weight > ZSTD_HUFFMAN_BITS_MAXIMUM)
        {
            return 0;
        }
        ranks[weight] += 1u;
        total += (1UL << weight) >> 1u;
    }
    if (total == 0UL)
    {
        return 0;
    }
    const unsigned int bits = zstd_high_bit(total) + 1u;
    if (bits > ZSTD_HUFFMAN_BITS_MAXIMUM)
    {
        return 0;
    }
    const unsigned long rest = (1UL << bits) - total;
    const unsigned int last = zstd_high_bit(rest) + 1u;
    if ((1UL << (last - 1u)) != rest)
    {
        return 0;
    }
    weights[described] = (unsigned char)last;
    ranks[last] += 1u;
    if ((ranks[1u] < 2u) || ((ranks[1u] & 1u) != 0u))
    {
        return 0;
    }
    unsigned long starts[ZSTD_HUFFMAN_BITS_MAXIMUM + 1u];
    unsigned long running = 0UL;
    for (unsigned int weight = 1u; weight <= bits; weight += 1u)
    {
        starts[weight] = running;
        running += (unsigned long)ranks[weight] << (weight - 1u);
    }
    for (unsigned int symbol = 0u; symbol <= described; symbol += 1u)
    {
        const unsigned int weight = weights[symbol];
        if (weight == 0u)
        {
            continue;
        }
        const unsigned long length = 1UL << (weight - 1u);
        for (unsigned long fill = 0UL; fill < length; fill += 1UL)
        {
            decoder->huffman[starts[weight] + fill].symbol = (unsigned char)symbol;
            decoder->huffman[starts[weight] + fill].bits = (unsigned char)(bits + 1u - weight);
        }
        starts[weight] += length;
    }
    decoder->huffman_bits = bits;
    decoder->huffman_ready = 1;
    return 1;
}

static int zstd_huffman_stream(const ZstdDecoder *decoder, const unsigned char *bytes, unsigned long long length,
                               unsigned char *out, unsigned long long count)
{
    ZstdBackwardStream stream;
    if (!zstd_backward_open(&stream, bytes, length))
    {
        return 0;
    }
    const unsigned int bits = decoder->huffman_bits;
    for (unsigned long long produced = 0ULL; produced < count; produced += 1ULL)
    {
        const ZstdHuffmanCell cell = decoder->huffman[zstd_backward_peek(&stream, bits)];
        out[produced] = cell.symbol;
        stream.position -= (long long)cell.bits;
    }
    return stream.position == 0LL;
}

int zstd_literals(ZstdDecoder *decoder, ZstdSpan *input)
{
    if (input->length == 0ULL)
    {
        return 0;
    }
    const unsigned int first = input->bytes[0u];
    const unsigned int type = first & 3u;
    const unsigned int format = (first >> 2u) & 3u;
    decoder->literals_used = 0ULL;
    if (type < 2u)
    {
        const unsigned int header = ((format & 1u) == 0u) ? 1u : ((format == 1u) ? 2u : 3u);
        if (input->length < header)
        {
            return 0;
        }
        const unsigned long long value =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = input->bytes, .width = (mmgr_endian_width)header);
        const unsigned long long regenerated = (header == 1u) ? (value >> 3u) : (value >> 4u);
        if (regenerated > decoder->block_max)
        {
            return 0;
        }
        zstd_advance(input, header);
        const unsigned long long needed = (type == 0u) ? regenerated : 1ULL;
        if (input->length < needed)
        {
            return 0;
        }
        if (type == 0u)
        {
            decoder->literals = input->bytes;
        }
        else
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = decoder->literal_buffer, .bytes = (embed_word)regenerated,
                       .val = input->bytes[0u]);
            decoder->literals = decoder->literal_buffer;
        }
        decoder->literal_count = regenerated;
        zstd_advance(input, needed);
        return 1;
    }
    const unsigned int header = (format < 2u) ? 3u : ((format == 2u) ? 4u : 5u);
    const unsigned int width = (format < 2u) ? 10u : ((format == 2u) ? 14u : 18u);
    if (input->length < header)
    {
        return 0;
    }
    const unsigned long long value =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = input->bytes, .width = (mmgr_endian_width)header);
    const unsigned long long mask = (1ULL << width) - 1ULL;
    const unsigned long long regenerated = (value >> 4u) & mask;
    const unsigned long long compressed = (value >> (4u + width)) & mask;
    zstd_advance(input, header);
    if ((regenerated > decoder->block_max) || (compressed > input->length))
    {
        return 0;
    }
    ZstdSpan payload = {input->bytes, compressed};
    zstd_advance(input, compressed);
    if (type == 2u)
    {
        if (!zstd_huffman_describe(decoder, &payload))
        {
            return 0;
        }
    }
    else if (!decoder->huffman_ready)
    {
        return 0;
    }
    decoder->literals = decoder->literal_buffer;
    decoder->literal_count = regenerated;
    if (format == 0u)
    {
        return zstd_huffman_stream(decoder, payload.bytes, payload.length, decoder->literal_buffer, regenerated);
    }
    if (payload.length < 6ULL)
    {
        return 0;
    }
    const unsigned long long first_size =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = payload.bytes, .width = MMGR_ENDIAN_16);
    const unsigned long long second_size =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &payload.bytes[2u], .width = MMGR_ENDIAN_16);
    const unsigned long long third_size =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &payload.bytes[4u], .width = MMGR_ENDIAN_16);
    zstd_advance(&payload, 6ULL);
    const unsigned long long leading = first_size + second_size + third_size;
    const unsigned long long segment = (regenerated + 3ULL) / 4ULL;
    if ((leading > payload.length) || ((3ULL * segment) > regenerated))
    {
        return 0;
    }
    const unsigned long long sizes[4u] = {first_size, second_size, third_size, payload.length - leading};
    const unsigned long long lengths[4u] = {segment, segment, segment, regenerated - (3ULL * segment)};
    unsigned long long produced = 0ULL;
    for (unsigned int stream = 0u; stream < 4u; stream += 1u)
    {
        if (!zstd_huffman_stream(decoder, payload.bytes, sizes[stream], &decoder->literal_buffer[produced],
                                 lengths[stream]))
        {
            return 0;
        }
        zstd_advance(&payload, sizes[stream]);
        produced += lengths[stream];
    }
    return 1;
}

int zstd_table_prepare(ZstdSpan *input, unsigned int mode, const ZstdTableType *type, ZstdFseTable *table)
{
    if (mode == 0u)
    {
        return zstd_fse_build(table, type->predefined, type->predefined_symbols, type->predefined_accuracy);
    }
    if (mode == 1u)
    {
        if ((input->length == 0ULL) || (input->bytes[0u] >= type->symbols))
        {
            table->ready = 0;
            return 0;
        }
        table->cells[0u].symbol = input->bytes[0u];
        table->cells[0u].bits = 0u;
        table->cells[0u].baseline = 0u;
        table->accuracy = 0u;
        table->ready = 1;
        zstd_advance(input, 1ULL);
        return 1;
    }
    if (mode == 2u)
    {
        long counts[ZSTD_FSE_SYMBOLS];
        unsigned int accuracy = 0u;
        table->ready = 0;
        return zstd_fse_describe(input, type, counts, &accuracy) &&
               zstd_fse_build(table, counts, type->symbols, accuracy);
    }
    return table->ready;
}

int zstd_output_fits(const ZstdDecoder *decoder, unsigned long long length)
{
    const unsigned long long block_written = decoder->written - decoder->block_start;
    return (length <= (decoder->out_capacity - decoder->written)) && (length <= (decoder->block_max - block_written));
}

int zstd_literal_copy(ZstdDecoder *decoder, unsigned long long length)
{
    if ((length > (decoder->literal_count - decoder->literals_used)) || !zstd_output_fits(decoder, length))
    {
        return 0;
    }
    (((const unsigned char *)(&decoder->out[decoder->written]) <=
      (const unsigned char *)(&decoder->literals[decoder->literals_used]))
         ? EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &decoder->out[decoder->written],
                      .src = &decoder->literals[decoder->literals_used], .bytes = (embed_word)length)
         : EMBED_CALL(memor.move_up, MemoriaCfg, .dst = &decoder->out[decoder->written],
                      .src = &decoder->literals[decoder->literals_used], .bytes = (embed_word)length));
    decoder->literals_used += length;
    decoder->written += length;
    return 1;
}

int zstd_match_copy(ZstdDecoder *decoder, unsigned long long offset, unsigned long long length)
{
    if ((offset > (decoder->written - decoder->frame_start)) || (offset > decoder->window) ||
        !zstd_output_fits(decoder, length))
    {
        return 0;
    }
    unsigned char *const target = &decoder->out[decoder->written];
    const unsigned char *const source = target - offset;
    if (offset >= length)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = target, .src = source, .bytes = (embed_word)length);
    }
    else
    {
        for (unsigned long long place = 0ULL; place < length; place += 1ULL)
        {
            target[place] = source[place];
        }
    }
    decoder->written += length;
    return 1;
}

int zstd_offset_resolve(ZstdDecoder *decoder, unsigned long long offset_value, unsigned long long literal_length,
                        unsigned long long *offset)
{
    if (offset_value > 3ULL)
    {
        *offset = offset_value - 3ULL;
        decoder->repeat[2u] = decoder->repeat[1u];
        decoder->repeat[1u] = decoder->repeat[0u];
        decoder->repeat[0u] = *offset;
        return 1;
    }
    const unsigned long long repeat_at = (offset_value - 1ULL) + ((literal_length == 0ULL) ? 1ULL : 0ULL);
    if (repeat_at == 0ULL)
    {
        *offset = decoder->repeat[0u];
        return 1;
    }
    const unsigned long long chosen = (repeat_at == 3ULL) ? (decoder->repeat[0u] - 1ULL) : decoder->repeat[repeat_at];
    if (chosen == 0ULL)
    {
        return 0;
    }
    if (repeat_at != 1ULL)
    {
        decoder->repeat[2u] = decoder->repeat[1u];
    }
    decoder->repeat[1u] = decoder->repeat[0u];
    decoder->repeat[0u] = chosen;
    *offset = chosen;
    return 1;
}
