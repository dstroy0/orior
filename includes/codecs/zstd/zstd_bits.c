// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// zstd_bits.c: bit readers, FSE tables and Huffman weights
#include "clz/clz.h"
#include "zstd_internal.h"

void zstd_advance(ZstdSpan *span, unsigned long long count)
{
    span->bytes += count;
    span->length -= count;
}

// The place of the highest set bit, and 0 for a value of 0 or 1. The coders take it once for each offset of up to 31
// bits, and MMgr's count takes a fixed number of steps whatever the value
unsigned int zstd_high_bit(unsigned long long value)
{
    return 63u - (unsigned int)EMBED_CALL(clz.lead, ClzCfg, .val = value);
}

static unsigned long long zstd_bits_at(const unsigned char *bytes, unsigned long long length, unsigned long long first,
                                       unsigned int count)
{
    const unsigned long long byte = first >> 3u;
    const unsigned int skip = (unsigned int)(first & 7ULL);
    // the 8 bytes at `byte`, or the bytes left before the end of the stream, and none past it. Each read but the last
    // few of a stream has 8 bytes, and a read of that fixed width folds to one load
    const unsigned long long left = (byte < length) ? (length - byte) : 0ULL;
    unsigned long long word = 0ULL;
    if (left >= 8ULL)
    {
        word = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &bytes[byte], .width = MMGR_ENDIAN_64);
    }
    else if (left != 0ULL)
    {
        word = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &bytes[byte], .width = (mmgr_endian_width)left);
    }
    const unsigned long long mask = (1ULL << count) - 1ULL;
    return (word >> skip) & mask;
}

static unsigned long long zstd_forward_peek(const ZstdForwardStream *stream, unsigned int count)
{
    return zstd_bits_at(stream->bytes, stream->length, stream->position, count);
}

static int zstd_forward_skip(ZstdForwardStream *stream, unsigned int count)
{
    stream->position += count;
    const unsigned long long byte_position = stream->position >> 3u;
    const unsigned long long partial = ((stream->position & 7ULL) != 0ULL) ? 1ULL : 0ULL;
    return (byte_position + partial) <= stream->length;
}

int zstd_backward_open(ZstdBackwardStream *stream, const unsigned char *bytes, unsigned long long length)
{
    stream->bytes = bytes;
    stream->length = length;
    stream->position = 0LL;
    if ((length == 0ULL) || (length > ZSTD_BLOCK_MAXIMUM) || (bytes[length - 1ULL] == 0u))
    {
        return 0;
    }
    const unsigned int marker = zstd_high_bit(bytes[length - 1ULL]);
    stream->position = (long long)(((length - 1ULL) * 8ULL) + marker);
    return 1;
}

unsigned long long zstd_backward_peek(const ZstdBackwardStream *stream, unsigned int count)
{
    if ((count == 0u) || (stream->position <= 0LL))
    {
        return 0ULL;
    }
    const long long low = stream->position - (long long)count;
    if (low >= 0LL)
    {
        return zstd_bits_at(stream->bytes, stream->length, (unsigned long long)low, count);
    }
    const unsigned int missing = (unsigned int)(0LL - low);
    return zstd_bits_at(stream->bytes, stream->length, 0ULL, count - missing) << missing;
}

unsigned long long zstd_backward_read(ZstdBackwardStream *stream, unsigned int count)
{
    const unsigned long long value = zstd_backward_peek(stream, count);
    stream->position -= (long long)count;
    return value;
}

int zstd_fse_describe(ZstdSpan *input, const ZstdTableType *type, long *counts, unsigned int *accuracy)
{
    ZstdForwardStream stream = {input->bytes, input->length, 0ULL};
    const unsigned int found = (unsigned int)zstd_forward_peek(&stream, 4u) + 5u;
    int ok = zstd_forward_skip(&stream, 4u) && (found <= type->accuracy);
    for (unsigned int symbol = 0u; symbol < type->symbols; symbol += 1u)
    {
        counts[symbol] = 0L;
    }
    long remaining = (1L << found) + 1L;
    long threshold = 1L << found;
    unsigned int width = found + 1u;
    unsigned int symbol = 0u;
    int previous_zero = 0;
    int measurement = ok;
    while (measurement)
    {
        if (previous_zero)
        {
            unsigned int flag = (unsigned int)zstd_forward_peek(&stream, 2u);
            ok = zstd_forward_skip(&stream, 2u);
            while (ok && (flag == 3u))
            {
                symbol += 3u;
                flag = (unsigned int)zstd_forward_peek(&stream, 2u);
                ok = zstd_forward_skip(&stream, 2u) && (symbol < type->symbols);
            }
            symbol += flag;
            ok = ok && (symbol < type->symbols);
            if (!ok)
            {
                break;
            }
        }
        const long max = ((2L * threshold) - 1L) - remaining;
        const long peeked = (long)zstd_forward_peek(&stream, width);
        const long low = peeked & (threshold - 1L);
        const long full = peeked & ((2L * threshold) - 1L);
        const int short_form = (low < max);
        const long value = short_form ? low : ((full >= threshold) ? (full - max) : full);
        ok = zstd_forward_skip(&stream, short_form ? (width - 1u) : width);
        const long count = value - 1L;
        remaining -= (count >= 0L) ? count : 1L;
        counts[symbol] = count;
        symbol += 1u;
        previous_zero = (count == 0L);
        if ((remaining < threshold) && (remaining > 1L))
        {
            width = zstd_high_bit((unsigned long long)remaining) + 1u;
            threshold = 1L << (width - 1u);
        }
        measurement = ok && (remaining > 1L) && (symbol < type->symbols);
    }
    const unsigned long long consumed = (stream.position + 7ULL) >> 3u;
    ok = ok && (remaining == 1L) && (consumed <= input->length);
    if (ok)
    {
        zstd_advance(input, consumed);
    }
    *accuracy = found;
    return ok;
}

int zstd_fse_build(ZstdFseTable *table, const long *counts, unsigned int symbols, unsigned int accuracy)
{
    table->ready = 0;
    const unsigned long size = 1UL << accuracy;
    unsigned long total = 0UL;
    for (unsigned int symbol = 0u; symbol < symbols; symbol += 1u)
    {
        total += (counts[symbol] < 0L) ? 1UL : (unsigned long)counts[symbol];
    }
    if ((accuracy > ZSTD_FSE_ACCURACY_MAXIMUM) || (symbols > ZSTD_FSE_SYMBOLS) || (total != size))
    {
        return 0;
    }
    unsigned long next[ZSTD_FSE_SYMBOLS];
    long high = (long)size - 1L;
    for (unsigned int symbol = 0u; symbol < symbols; symbol += 1u)
    {
        next[symbol] = (counts[symbol] < 0L) ? 1UL : (unsigned long)counts[symbol];
        if (counts[symbol] < 0L)
        {
            table->cells[high].symbol = (unsigned char)symbol;
            high -= 1L;
        }
    }
    const unsigned long step = (size >> 1u) + (size >> 3u) + 3UL;
    const unsigned long mask = size - 1UL;
    unsigned long position = 0UL;
    for (unsigned int symbol = 0u; symbol < symbols; symbol += 1u)
    {
        for (long copy = 0L; copy < counts[symbol]; copy += 1L)
        {
            table->cells[position].symbol = (unsigned char)symbol;
            position = (position + step) & mask;
            while ((long)position > high)
            {
                position = (position + step) & mask;
            }
        }
    }
    if (position != 0UL)
    {
        return 0;
    }
    for (unsigned long cell = 0UL; cell < size; cell += 1UL)
    {
        const unsigned int symbol = table->cells[cell].symbol;
        const unsigned long state = next[symbol];
        next[symbol] += 1UL;
        const unsigned int bits = accuracy - zstd_high_bit(state);
        table->cells[cell].bits = (unsigned char)bits;
        table->cells[cell].baseline = (unsigned short)((state << bits) - size);
    }
    table->accuracy = accuracy;
    table->ready = 1;
    return 1;
}

int zstd_weights_decode(const ZstdFseTable *table, const ZstdSpan *payload, unsigned char *weights,
                        unsigned int *described)
{
    ZstdBackwardStream stream;
    if (!zstd_backward_open(&stream, payload->bytes, payload->length))
    {
        return 0;
    }
    unsigned int states[2u];
    states[0u] = (unsigned int)zstd_backward_read(&stream, table->accuracy);
    states[1u] = (unsigned int)zstd_backward_read(&stream, table->accuracy);
    unsigned int count = 0u;
    unsigned int turn = 0u;
    int decoding = 1;
    while (decoding)
    {
        if (count >= ZSTD_HUFFMAN_DESCRIBED_MAXIMUM)
        {
            return 0;
        }
        const ZstdFseCell cell = table->cells[states[turn]];
        weights[count] = cell.symbol;
        count += 1u;
        states[turn] = cell.baseline + (unsigned int)zstd_backward_read(&stream, cell.bits);
        if (stream.position < 0LL)
        {
            if (count >= ZSTD_HUFFMAN_DESCRIBED_MAXIMUM)
            {
                return 0;
            }
            weights[count] = table->cells[states[1u - turn]].symbol;
            count += 1u;
            decoding = 0;
        }
        turn = 1u - turn;
    }
    *described = count;
    return 1;
}

// the low `count` bits of `value` put after the bits before them, `count` 32 at most
void zstd_bits_put(ZstdWriter *writer, unsigned long long value, unsigned int count)
{
    // A byte stored through `out` may alias the writer's own fields. The loop therefore keeps them in locals, and the
    // compiler need not read them again after each byte
    const unsigned long long kept = (count >= 64u) ? ~0ULL : ((1ULL << count) - 1ULL);
    unsigned char *const out = writer->out;
    const unsigned long long capacity = writer->capacity;
    unsigned long long bits = writer->bits | ((value & kept) << writer->count);
    unsigned int pending = writer->count + count;
    unsigned long long written = writer->written;
    int overflow = writer->overflow;
    while (pending >= 8u)
    {
        if (written < capacity)
        {
            // the low eight bits, one byte
            out[written] = (unsigned char)(bits & 0xFFULL);
            written += 1ULL;
        }
        else
        {
            overflow = 1;
        }
        bits >>= 8u;
        pending -= 8u;
    }
    writer->bits = bits;
    writer->count = pending;
    writer->written = written;
    writer->overflow = overflow;
}

// `value` put as `count` whole bytes, the low byte first
void zstd_bytes_put(ZstdWriter *writer, unsigned long long value, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        zstd_bits_put(writer, (value >> (8u * at)) & 0xFFULL, 8u);
    }
}
