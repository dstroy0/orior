// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "snappy.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

#define SNAPPY_PREAMBLE_BYTES 5u
#define SNAPPY_LITERAL 0u
#define SNAPPY_COPY_ONE 1u
#define SNAPPY_COPY_TWO 2u
#define SNAPPY_LONG_LITERAL 60u

typedef struct
{
    const unsigned char *in;
    unsigned long long in_bytes;
    unsigned long long at;
    unsigned char *out;
    unsigned long long expected;
    unsigned long long written;
} SnappyWalk;

static int snappy_preamble(SnappyWalk *walk)
{
    unsigned long long value = 0ULL;
    for (unsigned int byte_count = 0u; byte_count < SNAPPY_PREAMBLE_BYTES; byte_count += 1u)
    {
        if (walk->at == walk->in_bytes)
        {
            return 0;
        }
        const unsigned int byte = walk->in[walk->at];
        walk->at += 1ULL;
        value |= (unsigned long long)(byte & 0x7Fu) << (7u * byte_count);
        if ((byte & 0x80u) == 0u)
        {
            walk->expected = value;
            return value <= 0xFFFFFFFFULL;
        }
    }
    return 0;
}

static int snappy_literal(SnappyWalk *walk, unsigned int tag)
{
    const unsigned int short_length = tag >> 2u;
    unsigned long long length = (unsigned long long)short_length + 1ULL;
    if (short_length >= SNAPPY_LONG_LITERAL)
    {
        const unsigned int length_bytes = short_length - (SNAPPY_LONG_LITERAL - 1u);
        if ((walk->in_bytes - walk->at) < length_bytes)
        {
            return 0;
        }
        length = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = walk->in + walk->at,
                            .width = (mmgr_endian_width)length_bytes) +
                 1ULL;
        walk->at += length_bytes;
    }
    if ((length > (walk->in_bytes - walk->at)) || (length > (walk->expected - walk->written)))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walk->out + walk->written, .src = walk->in + walk->at,
               .bytes = (embed_word)length);
    walk->at += length;
    walk->written += length;
    return 1;
}

static int snappy_copy(SnappyWalk *walk, unsigned int tag)
{
    const unsigned int type = tag & 3u;
    const unsigned int offset_bytes = (type == SNAPPY_COPY_ONE) ? 1u : ((type == SNAPPY_COPY_TWO) ? 2u : 4u);
    if ((walk->in_bytes - walk->at) < offset_bytes)
    {
        return 0;
    }
    // a read of each type's own fixed width folds to one load, where one read of the width as a value would not
    const unsigned char *const at = walk->in + walk->at;
    unsigned long long stored = 0ULL;
    if (type == SNAPPY_COPY_ONE)
    {
        stored = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = at, .width = MMGR_ENDIAN_8);
    }
    else if (type == SNAPPY_COPY_TWO)
    {
        stored = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = at, .width = MMGR_ENDIAN_16);
    }
    else
    {
        stored = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = at, .width = MMGR_ENDIAN_32);
    }
    walk->at += offset_bytes;
    const unsigned long long offset =
        (type == SNAPPY_COPY_ONE) ? (((unsigned long long)(tag >> 5u) << 8u) | stored) : stored;
    const unsigned long long length = (type == SNAPPY_COPY_ONE) ? (4ULL + ((tag >> 2u) & 7u)) : ((tag >> 2u) + 1ULL);
    if ((offset == 0ULL) || (offset > walk->written) || (length > (walk->expected - walk->written)))
    {
        return 0;
    }
    unsigned char *const target = walk->out + walk->written;
    const unsigned char *const source = target - offset;
    if (offset >= length)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = target, .src = source, .bytes = (embed_word)length);
    }
    else
    {
        for (unsigned long long copied = 0ULL; copied < length; copied += 1ULL)
        {
            target[copied] = source[copied];
        }
    }
    walk->written += length;
    return 1;
}

long long snappy_decode(const EngineBytesRequest *request)
{
    SnappyWalk walk = {request->in, request->in_bytes, 0ULL, request->out, 0ULL, 0ULL};
    if (!snappy_preamble(&walk) || (walk.expected > request->out_capacity))
    {
        return ENGINE_BYTES_ERROR;
    }
    int ok = 1;
    while (ok && (walk.at < walk.in_bytes))
    {
        const unsigned int tag = walk.in[walk.at];
        walk.at += 1ULL;
        ok = ((tag & 3u) == SNAPPY_LITERAL) ? snappy_literal(&walk, tag) : snappy_copy(&walk, tag);
    }
    if (!ok || (walk.written != walk.expected))
    {
        if (walk.written != 0ULL)
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = request->out, .bytes = (embed_word)walk.written, .val = 0);
        }
        return ENGINE_BYTES_ERROR;
    }
    return (long long)walk.written;
}
