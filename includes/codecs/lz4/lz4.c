// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "lz4.h"
#include "../../platform/platform.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

#define LZ4_FRAME_MAGIC 0x184D2204u
#define LZ4_SKIPPABLE_MAGIC 0x184D2A50u
#define LZ4_SKIPPABLE_MASK 0xFFFFFFF0u
#define LZ4_MINIMUM_MATCH 4u
#define LZ4_RUN_MASK 15u
#define LZ4_UNCOMPRESSED_BIT 0x80000000u
#define LZ4_PRIME_FIRST 2654435761u
#define LZ4_PRIME_SECOND 2246822519u
#define LZ4_PRIME_THIRD 3266489917u
#define LZ4_PRIME_FOURTH 668265263u
#define LZ4_PRIME_FIFTH 374761393u

_Static_assert(0xFFFFFFFFu == 0xFFFFFFFFu,
               "lz4: unsigned int must be 32 bits wide for the XXH32 lanes and the size words");

typedef struct
{
    const unsigned char *in;
    unsigned long long in_bytes;
    unsigned char *out;
    unsigned long long out_capacity;
    unsigned long long history_start;
    unsigned long long written;
} Lz4Walk;

typedef struct
{
    const EngineBytesRequest *request;
    unsigned long long at;
    unsigned long long written;
} Lz4Frames;

static unsigned int lz4_rotate(unsigned int value, unsigned int count)
{
    return (value << count) | (value >> (32u - count));
}

static unsigned int lz4_xxh32_round(unsigned int accumulator, unsigned int lane)
{
    return lz4_rotate(accumulator + (lane * LZ4_PRIME_SECOND), 13u) * LZ4_PRIME_FIRST;
}

static unsigned int lz4_xxh32(const unsigned char *bytes, unsigned long long count)
{
    unsigned long long at = 0ULL;
    unsigned int hash = LZ4_PRIME_FIFTH;
    if (count >= 16ULL)
    {
        unsigned int lanes[4u] = {LZ4_PRIME_FIRST + LZ4_PRIME_SECOND, LZ4_PRIME_SECOND, 0u, 0u - LZ4_PRIME_FIRST};
        while ((count - at) >= 16ULL)
        {
            for (unsigned int lane = 0u; lane < 4u; lane += 1u)
            {
                const unsigned int word = (unsigned int)EMBED_CALL(
                    parva_extremitas.rd, EndianCfg, .src = bytes + at + (4u * lane), .width = MMGR_ENDIAN_32);
                lanes[lane] = lz4_xxh32_round(lanes[lane], word);
            }
            at += 16ULL;
        }
        hash = lz4_rotate(lanes[0u], 1u) + lz4_rotate(lanes[1u], 7u) + lz4_rotate(lanes[2u], 12u) +
               lz4_rotate(lanes[3u], 18u);
    }
    hash += (unsigned int)(count & 0xFFFFFFFFULL);
    while ((count - at) >= 4ULL)
    {
        const unsigned int word =
            (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = bytes + at, .width = MMGR_ENDIAN_32);
        hash = lz4_rotate(hash + (word * LZ4_PRIME_THIRD), 17u) * LZ4_PRIME_FOURTH;
        at += 4ULL;
    }
    while (at < count)
    {
        hash = lz4_rotate(hash + ((unsigned int)bytes[at] * LZ4_PRIME_FIFTH), 11u) * LZ4_PRIME_FIRST;
        at += 1ULL;
    }
    hash ^= hash >> 15u;
    hash *= LZ4_PRIME_SECOND;
    hash ^= hash >> 13u;
    hash *= LZ4_PRIME_THIRD;
    hash ^= hash >> 16u;
    return hash;
}

static int lz4_extend(const Lz4Walk *walk, unsigned long long *at, unsigned long long *length)
{
    if (*length != LZ4_RUN_MASK)
    {
        return 1;
    }
    unsigned int byte = 255u;
    while (byte == 255u)
    {
        if (*at == walk->in_bytes)
        {
            return 0;
        }
        byte = walk->in[*at];
        *at += 1ULL;
        *length += byte;
    }
    return 1;
}

static int lz4_block(Lz4Walk *walk)
{
    unsigned long long at = 0ULL;
    for (;;)
    {
        if (at == walk->in_bytes)
        {
            return 0;
        }
        const unsigned int token = walk->in[at];
        at += 1ULL;
        unsigned long long literal_length = token >> 4u;
        if (!lz4_extend(walk, &at, &literal_length))
        {
            return 0;
        }
        if ((literal_length > (walk->in_bytes - at)) || (literal_length > (walk->out_capacity - walk->written)))
        {
            return 0;
        }
        if (literal_length != 0ULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walk->out + walk->written, .src = walk->in + at,
                       .bytes = (embed_word)literal_length);
        }
        at += literal_length;
        walk->written += literal_length;
        if (at == walk->in_bytes)
        {
            return 1;
        }
        if ((walk->in_bytes - at) < 2ULL)
        {
            return 0;
        }
        const unsigned long long offset =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = walk->in + at, .width = MMGR_ENDIAN_16);
        at += 2ULL;
        if ((offset == 0ULL) || (offset > (walk->written - walk->history_start)))
        {
            return 0;
        }
        unsigned long long match_length = token & LZ4_RUN_MASK;
        if (!lz4_extend(walk, &at, &match_length))
        {
            return 0;
        }
        match_length += LZ4_MINIMUM_MATCH;
        if (match_length > (walk->out_capacity - walk->written))
        {
            return 0;
        }
        unsigned char *const target = walk->out + walk->written;
        const unsigned char *const source = target - offset;
        if (offset >= match_length)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = target, .src = source, .bytes = (embed_word)match_length);
        }
        else
        {
            for (unsigned long long copied = 0ULL; copied < match_length; copied += 1ULL)
            {
                target[copied] = source[copied];
            }
        }
        walk->written += match_length;
    }
}

static long long lz4_error(const EngineBytesRequest *request, unsigned long long touched)
{
    if (touched != 0ULL)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = request->out, .bytes = (embed_word)touched, .val = 0);
    }
    return ENGINE_BYTES_ERROR;
}

static int lz4_frame(Lz4Frames *frames)
{
    const EngineBytesRequest *const request = frames->request;
    const unsigned char *const frame = request->in + frames->at;
    const unsigned long long available = request->in_bytes - frames->at;
    if (available < 4ULL)
    {
        return 0;
    }
    const unsigned int magic =
        (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = frame, .width = MMGR_ENDIAN_32);
    if ((magic & LZ4_SKIPPABLE_MASK) == LZ4_SKIPPABLE_MAGIC)
    {
        if (available < 8ULL)
        {
            return 0;
        }
        const unsigned long long skipped =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = frame + 4u, .width = MMGR_ENDIAN_32);
        if ((available - 8ULL) < skipped)
        {
            return 0;
        }
        frames->at += 8ULL + skipped;
        return 1;
    }
    if ((magic != LZ4_FRAME_MAGIC) || (available < 7ULL))
    {
        return 0;
    }
    const unsigned int flags = frame[4u];
    const unsigned int descriptor = frame[5u];
    const unsigned int block_code = (descriptor >> 4u) & 7u;
    if (((flags >> 6u) != 1u) || ((flags & 3u) != 0u) || ((descriptor & 0x8Fu) != 0u) || (block_code < 4u))
    {
        return 0;
    }
    const unsigned long long block_max = 1ULL << (8u + (2u * block_code));
    const int independent = (flags & 0x20u) != 0u;
    const unsigned long long block_checksum = ((flags & 0x10u) != 0u) ? 4ULL : 0ULL;
    const int sized = (flags & 8u) != 0u;
    const int content_checksum = (flags & 4u) != 0u;
    const unsigned long long descriptor_length = sized ? 10ULL : 2ULL;
    if ((available - 4ULL) < (descriptor_length + 1ULL))
    {
        return 0;
    }
    if (frame[4u + descriptor_length] != ((lz4_xxh32(frame + 4u, descriptor_length) >> 8u) & 0xFFu))
    {
        return 0;
    }
    // An unsized frame holds no content size, and its descriptor can end before the eight bytes
    const unsigned long long content_size =
        sized ? EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = frame + 6u, .width = MMGR_ENDIAN_64) : 0ULL;
    if (sized && (content_size > (request->out_capacity - frames->written)))
    {
        return 0;
    }
    unsigned long long cursor = 5ULL + descriptor_length;
    const unsigned long long frame_start = frames->written;
    for (;;)
    {
        if ((available - cursor) < 4ULL)
        {
            return 0;
        }
        const unsigned int block_word =
            (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = frame + cursor, .width = MMGR_ENDIAN_32);
        cursor += 4ULL;
        if (block_word == 0u)
        {
            break;
        }
        const unsigned long long block_size = block_word & ~LZ4_UNCOMPRESSED_BIT;
        if ((block_size > block_max) || ((available - cursor) < (block_size + block_checksum)))
        {
            return 0;
        }
        const unsigned char *const block = frame + cursor;
        if ((block_checksum != 0ULL) &&
            ((unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = block + block_size,
                                      .width = MMGR_ENDIAN_32) != lz4_xxh32(block, block_size)))
        {
            return 0;
        }
        if ((block_word & LZ4_UNCOMPRESSED_BIT) != 0u)
        {
            if (block_size > (request->out_capacity - frames->written))
            {
                return 0;
            }
            if (block_size != 0ULL)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request->out + frames->written, .src = block,
                           .bytes = (embed_word)block_size);
            }
            frames->written += block_size;
        }
        else
        {
            const unsigned long long capacity_left = request->out_capacity - frames->written;
            const unsigned long long capacity =
                frames->written + ((capacity_left < block_max) ? capacity_left : block_max);
            Lz4Walk walk = {
                block,          block_size, request->out, capacity, independent ? frames->written : frame_start,
                frames->written};
            const int decoded = lz4_block(&walk);
            frames->written = walk.written;
            if (!decoded)
            {
                return 0;
            }
        }
        cursor += block_size + block_checksum;
    }
    const unsigned long long produced = frames->written - frame_start;
    if (content_checksum)
    {
        if ((available - cursor) < 4ULL)
        {
            return 0;
        }
        if ((unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = frame + cursor, .width = MMGR_ENDIAN_32) !=
            lz4_xxh32(request->out + frame_start, produced))
        {
            return 0;
        }
        cursor += 4ULL;
    }
    if (sized && (content_size != produced))
    {
        return 0;
    }
    frames->at += cursor;
    return 1;
}

long long lz4_block_decode(const EngineBytesRequest *request)
{
    Lz4Walk walk = {request->in, request->in_bytes, request->out, request->out_capacity, 0ULL, 0ULL};
    if (!lz4_block(&walk))
    {
        return lz4_error(request, walk.written);
    }
    return (long long)walk.written;
}

long long lz4_frame_decode(const EngineBytesRequest *request)
{
    Lz4Frames frames = {request, 0ULL, 0ULL};
    int ok = (request->in_bytes != 0ULL);
    while (ok && (frames.at < request->in_bytes))
    {
        ok = lz4_frame(&frames);
    }
    if (!ok)
    {
        return lz4_error(request, frames.written);
    }
    return (long long)frames.written;
}

long long lz4_numcodecs_decode(const EngineBytesRequest *request)
{
    if (request->in_bytes < 4ULL)
    {
        return ENGINE_BYTES_ERROR;
    }
    const unsigned long long declared =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = request->in, .width = MMGR_ENDIAN_32);
    if (declared > request->out_capacity)
    {
        return ENGINE_BYTES_ERROR;
    }
    Lz4Walk walk = {request->in + 4u, request->in_bytes - 4ULL, request->out, declared, 0ULL, 0ULL};
    if (!lz4_block(&walk) || (walk.written != declared))
    {
        return lz4_error(request, walk.written);
    }
    return (long long)walk.written;
}

// A walk that writes a record, or counts its bytes where `record` is EMBED_NULL
typedef struct
{
    unsigned char *record;
    unsigned long long capacity;
    unsigned long long written;
    int ok;
} Lz4Record;

static void lz4_record_number(Lz4Record *record, unsigned long long value)
{
    do
    {
        const unsigned int low = (unsigned int)(value & 0x7FULL);
        value >>= 7u;
        const unsigned int byte = low | ((value != 0ULL) ? 0x80u : 0u);
        record->ok = record->ok && ((record->record == EMBED_NULL) || (record->written < record->capacity));
        if (record->ok && (record->record != EMBED_NULL))
        {
            record->record[record->written] = (unsigned char)byte;
        }
        record->written += 1ULL;
    } while (value != 0ULL);
}

long long lz4_block_parse(const Lz4ParseRequest *request)
{
    const Lz4Walk walk = {request->in, request->in_bytes, EMBED_NULL, 0ULL, 0ULL, 0ULL};
    // the first pass counts the sequences, and the second writes them after the count
    unsigned long long sequences = 0ULL;
    Lz4Record record = {request->record, request->record_capacity, 0ULL, 1};
    for (unsigned int pass = 0u; pass < 2u; pass += 1u)
    {
        if (pass == 1u)
        {
            lz4_record_number(&record, sequences);
        }
        unsigned long long at = 0ULL;
        unsigned long long made = 0ULL;
        unsigned long long counted = 0ULL;
        int ended = 0;
        while (!ended)
        {
            if (at == walk.in_bytes)
            {
                return ENGINE_BYTES_ERROR;
            }
            const unsigned int token = walk.in[at];
            at += 1ULL;
            unsigned long long literal_length = token >> 4u;
            if (!lz4_extend(&walk, &at, &literal_length) || (literal_length > (walk.in_bytes - at)) ||
                (literal_length > (request->out_bytes - made)))
            {
                return ENGINE_BYTES_ERROR;
            }
            at += literal_length;
            made += literal_length;
            counted += 1ULL;
            if (pass == 1u)
            {
                lz4_record_number(&record, literal_length);
            }
            if (at == walk.in_bytes)
            {
                ended = 1;
                if (pass == 1u)
                {
                    lz4_record_number(&record, token & LZ4_RUN_MASK);
                }
                continue;
            }
            if ((walk.in_bytes - at) < 2ULL)
            {
                return ENGINE_BYTES_ERROR;
            }
            const unsigned long long offset =
                EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = walk.in + at, .width = MMGR_ENDIAN_16);
            at += 2ULL;
            unsigned long long match_length = token & LZ4_RUN_MASK;
            if ((offset == 0ULL) || (offset > made) || !lz4_extend(&walk, &at, &match_length) ||
                ((match_length + LZ4_MINIMUM_MATCH) > (request->out_bytes - made)))
            {
                return ENGINE_BYTES_ERROR;
            }
            made += match_length + LZ4_MINIMUM_MATCH;
            if (pass == 1u)
            {
                lz4_record_number(&record, match_length);
                lz4_record_number(&record, offset);
            }
        }
        sequences = counted;
        if (made != request->out_bytes)
        {
            return ENGINE_BYTES_ERROR;
        }
    }
    return record.ok ? (long long)record.written : ENGINE_BYTES_ERROR;
}

// A walk that reads a record's numbers
typedef struct
{
    const unsigned char *record;
    unsigned long long bytes;
    unsigned long long at;
    int ok;
} Lz4Numbers;

static unsigned long long lz4_number(Lz4Numbers *numbers)
{
    unsigned long long value = 0ULL;
    unsigned int shift = 0u;
    unsigned int byte = 0x80u;
    while (numbers->ok && ((byte & 0x80u) != 0u))
    {
        // a number past 63 bits is no length of a block
        numbers->ok = (numbers->at < numbers->bytes) && (shift < 63u);
        byte = numbers->ok ? numbers->record[numbers->at] : 0u;
        numbers->at += numbers->ok ? 1ULL : 0ULL;
        value |= (unsigned long long)(byte & 0x7Fu) << shift;
        shift += 7u;
    }
    return numbers->ok ? value : 0ULL;
}

// A length's field of a token, and its extension bytes after `*at`, as the spec writes them
static int lz4_length_written(unsigned char *out, unsigned long long capacity, unsigned long long *at,
                              unsigned long long length)
{
    if (length < LZ4_RUN_MASK)
    {
        return 1;
    }
    unsigned long long rest = length - LZ4_RUN_MASK;
    for (;;)
    {
        if (*at == capacity)
        {
            return 0;
        }
        const unsigned long long byte = (rest < 255ULL) ? rest : 255ULL;
        out[*at] = (unsigned char)byte;
        *at += 1ULL;
        if (byte < 255ULL)
        {
            return 1;
        }
        rest -= 255ULL;
    }
}

long long lz4_block_replay(const Lz4ReplayRequest *request)
{
    Lz4Numbers numbers = {request->record, request->record_bytes, 0ULL, 1};
    const unsigned long long sequences = lz4_number(&numbers);
    unsigned char *const out = request->out;
    const unsigned long long capacity = request->out_capacity;
    unsigned long long at = 0ULL;
    unsigned long long made = 0ULL;
    int ok = numbers.ok && (sequences != 0ULL);
    for (unsigned long long sequence = 0ULL; ok && (sequence < sequences); sequence += 1ULL)
    {
        const int last = (sequence + 1ULL) == sequences;
        const unsigned long long literal_length = lz4_number(&numbers);
        const unsigned long long match_field = lz4_number(&numbers);
        const unsigned long long offset = last ? 0ULL : lz4_number(&numbers);
        ok = numbers.ok && (literal_length <= (request->data_bytes - made)) && (at < capacity) &&
             (last ? (match_field <= LZ4_RUN_MASK)
                   : ((offset != 0ULL) && (offset <= 0xFFFFULL) && (match_field <= (request->data_bytes - made))));
        if (!ok)
        {
            break;
        }
        const unsigned long long low = last ? match_field : ((match_field < LZ4_RUN_MASK) ? match_field : LZ4_RUN_MASK);
        out[at] = (unsigned char)((((literal_length < LZ4_RUN_MASK) ? literal_length : LZ4_RUN_MASK) << 4u) | low);
        at += 1ULL;
        ok = lz4_length_written(out, capacity, &at, literal_length) && (literal_length <= (capacity - at));
        if (ok && (literal_length != 0ULL))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + at, .src = request->data + made,
                       .bytes = (embed_word)literal_length);
        }
        at += ok ? literal_length : 0ULL;
        made += ok ? literal_length : 0ULL;
        if (ok && !last)
        {
            ok = ((capacity - at) >= 2ULL) && (offset <= made) &&
                 ((match_field + LZ4_MINIMUM_MATCH) <= (request->data_bytes - made));
            if (ok)
            {
                (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = out + at, .val = offset,
                                 .width = MMGR_ENDIAN_16);
                at += 2ULL;
                ok = lz4_length_written(out, capacity, &at, match_field);
                made += match_field + LZ4_MINIMUM_MATCH;
            }
        }
    }
    ok = ok && (made == request->data_bytes);
    if (request->record_used != EMBED_NULL)
    {
        *request->record_used = numbers.at;
    }
    return ok ? (long long)at : ENGINE_BYTES_ERROR;
}

// LZ4's fast compressor's settings (lib/lz4.c of the reference library, 1.9). Its table has 2^14 bytes. Below the
// 64 KiB limit it hashes the 4-byte sequence into 2^13 slots of 16 bits, and above it the 5-byte one into 2^12 slots of
// 32 bits. Its skip grows each 2^6 misses. No match reaches past 65535 bytes or nearer the end than 12 bytes
#define LZ4_FAST_SLOTS (1u << 13u)
#define LZ4_FAST_SMALL_LIMIT (65536ULL + 11ULL)
#define LZ4_FAST_SKIP_TRIGGER 6u
#define LZ4_FAST_MATCH_LIMIT 12ULL
#define LZ4_FAST_LAST_LITERALS 5ULL
#define LZ4_FAST_DISTANCE_MAX 65535ULL
// the most acceleration that liblz4 takes; it treats a larger one as this (LZ4_ACCELERATION_MAX)
#define LZ4_FAST_ACCELERATION_MAX 65537u
#define LZ4_FAST_PRIME_FOUR 2654435761u
#define LZ4_FAST_PRIME_FIVE 889523592379ULL

typedef struct
{
    const unsigned char *data;
    int small;
    unsigned int table[LZ4_FAST_SLOTS];
    unsigned char *out;
    unsigned long long capacity;
    unsigned long long at;
    int ok;
} Lz4Fast;

static unsigned int lz4_fast_hash(const Lz4Fast *fast, unsigned long long place)
{
    if (fast->small)
    {
        const unsigned int sequence = (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg,
                                                               .src = fast->data + place, .width = MMGR_ENDIAN_32);
        return (sequence * LZ4_FAST_PRIME_FOUR) >> (32u - 13u);
    }
    const unsigned long long sequence =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = fast->data + place, .width = MMGR_ENDIAN_64);
    return (unsigned int)(((sequence << 24u) * LZ4_FAST_PRIME_FIVE) >> (64u - 12u));
}

// A place into its slot, as 16 bits in the small table
static void lz4_fast_put(Lz4Fast *fast, unsigned int slot, unsigned long long place)
{
    fast->table[slot] = (unsigned int)(fast->small ? (place & 0xFFFFULL) : (place & 0xFFFFFFFFULL));
}

static int lz4_fast_same(const Lz4Fast *fast, unsigned long long one, unsigned long long other)
{
    return EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = fast->data + one, .width = MMGR_ENDIAN_32) ==
           EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = fast->data + other, .width = MMGR_ENDIAN_32);
}

// One sequence written: its literals from `anchor`, then its match where `match_field` is not past the token's room for
// none. The last sequence's token holds no match
static void lz4_fast_sequence(Lz4Fast *fast, unsigned long long anchor, unsigned long long literal_length,
                              unsigned long long offset, unsigned long long match_field, int last)
{
    fast->ok = fast->ok && (fast->at < fast->capacity);
    if (!fast->ok)
    {
        return;
    }
    const unsigned long long literal_field = (literal_length < LZ4_RUN_MASK) ? literal_length : LZ4_RUN_MASK;
    const unsigned long long low = last ? 0ULL : ((match_field < LZ4_RUN_MASK) ? match_field : LZ4_RUN_MASK);
    fast->out[fast->at] = (unsigned char)((literal_field << 4u) | low);
    fast->at += 1ULL;
    fast->ok = lz4_length_written(fast->out, fast->capacity, &fast->at, literal_length) &&
               (literal_length <= (fast->capacity - fast->at));
    if (fast->ok && (literal_length != 0ULL))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = fast->out + fast->at, .src = fast->data + anchor,
                   .bytes = (embed_word)literal_length);
    }
    fast->at += fast->ok ? literal_length : 0ULL;
    if (fast->ok && !last)
    {
        fast->ok = (fast->capacity - fast->at) >= 2ULL;
        if (fast->ok)
        {
            (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = fast->out + fast->at, .val = offset,
                             .width = MMGR_ENDIAN_16);
            fast->at += 2ULL;
            fast->ok = lz4_length_written(fast->out, fast->capacity, &fast->at, match_field);
        }
    }
}

long long lz4_block_fast(const Lz4FastRequest *request)
{
    Lz4Fast *const fast = (Lz4Fast *)platform_cell_cleared(1u, EMBED_SIZEOF(Lz4Fast), platform_place_g_program_owner,
                                                           PLATFORM_TIER_TEMPORARY);
    if ((fast == EMBED_NULL) || (request->acceleration == 0u) || (request->data == EMBED_NULL))
    {
        platform_cell_released(fast, platform_place_g_program_owner);
        return ENGINE_BYTES_ERROR;
    }
    const unsigned long long count = request->data_bytes;
    fast->data = request->data;
    fast->small = count < LZ4_FAST_SMALL_LIMIT;
    fast->out = request->out;
    fast->capacity = request->out_capacity;
    fast->ok = 1;
    unsigned long long anchor = 0ULL;
    // a block too short for a match is its literals alone
    if (count > LZ4_FAST_MATCH_LIMIT)
    {
        const unsigned long long search_end = count - LZ4_FAST_MATCH_LIMIT + 1ULL;
        const unsigned long long match_end = count - LZ4_FAST_LAST_LITERALS;
        lz4_fast_put(fast, lz4_fast_hash(fast, 0ULL), 0ULL);
        unsigned long long place = 1ULL;
        unsigned int forward_hash = lz4_fast_hash(fast, place);
        int searching = 1;
        while (searching && fast->ok)
        {
            unsigned long long forward = place;
            unsigned long long step = 1ULL;
            const unsigned int acceleration =
                (request->acceleration < LZ4_FAST_ACCELERATION_MAX) ? request->acceleration : LZ4_FAST_ACCELERATION_MAX;
            unsigned long long misses = (unsigned long long)acceleration << LZ4_FAST_SKIP_TRIGGER;
            unsigned long long match = 0ULL;
            int found = 0;
            while (!found)
            {
                const unsigned int slot = forward_hash;
                const unsigned long long current = forward;
                const unsigned long long candidate = fast->table[slot];
                place = forward;
                forward += step;
                step = misses >> LZ4_FAST_SKIP_TRIGGER;
                misses += 1ULL;
                if (forward > search_end)
                {
                    break;
                }
                forward_hash = lz4_fast_hash(fast, forward);
                lz4_fast_put(fast, slot, current);
                const int near = fast->small || ((candidate + LZ4_FAST_DISTANCE_MAX) >= current);
                found = near && lz4_fast_same(fast, candidate, place);
                match = candidate;
            }
            if (!found)
            {
                break;
            }
            // the match reaches back over the literals while the bytes before both agree
            while ((place > anchor) && (match > 0ULL) && (fast->data[place - 1ULL] == fast->data[match - 1ULL]))
            {
                place -= 1ULL;
                match -= 1ULL;
            }
            unsigned long long literal_length = place - anchor;
            int matching = 1;
            while (matching && fast->ok)
            {
                unsigned long long extra = 0ULL;
                while (((place + LZ4_MINIMUM_MATCH + extra) < match_end) &&
                       (fast->data[place + LZ4_MINIMUM_MATCH + extra] == fast->data[match + LZ4_MINIMUM_MATCH + extra]))
                {
                    extra += 1ULL;
                }
                lz4_fast_sequence(fast, anchor, literal_length, place - match, extra, 0);
                place += LZ4_MINIMUM_MATCH + extra;
                anchor = place;
                if (place >= search_end)
                {
                    searching = 0;
                    break;
                }
                lz4_fast_put(fast, lz4_fast_hash(fast, place - 2ULL), place - 2ULL);
                const unsigned int slot = lz4_fast_hash(fast, place);
                const unsigned long long candidate = fast->table[slot];
                lz4_fast_put(fast, slot, place);
                matching = (fast->small || ((candidate + LZ4_FAST_DISTANCE_MAX) >= place)) &&
                           lz4_fast_same(fast, candidate, place);
                match = candidate;
                literal_length = 0ULL;
            }
            if (searching)
            {
                place += 1ULL;
                forward_hash = lz4_fast_hash(fast, place);
            }
        }
    }
    lz4_fast_sequence(fast, anchor, count - anchor, 0ULL, 0ULL, 1);
    const long long written = fast->ok ? (long long)fast->at : ENGINE_BYTES_ERROR;
    platform_cell_released(fast, platform_place_g_program_owner);
    return written;
}
