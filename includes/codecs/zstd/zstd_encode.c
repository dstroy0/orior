// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// zstd_encode.c: a frame of RFC 8878 written. The frame is one segment, and its header names the size of its content.
// Each block of 128 KiB at most goes compressed where that is smaller, and raw where it is not. A compressed block
// holds its literals raw. Its sequences take the predefined distributions, and they come from a search of the earlier
// bytes, as the matcher of deflate_tokens.c searches. The encoder takes the tables of the states from the decoder's own
// build (zstd_fse_build), and so the two agree on every state
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "verbum_scrutor/verbum_scrutor.h"
#include "zstd_internal.h"

// The distance that a match reaches back at most, the size of the ring of earlier places too. Then come the bits
// of the key of 4 bytes, the earlier places of a key that the search tries at most, and the shortest match
#define ZSTD_ENCODE_WINDOW (1ULL << 20u)
#define ZSTD_ENCODE_KEY_BITS 16u
#define ZSTD_ENCODE_CHAIN 32u
#define ZSTD_ENCODE_MATCH_FLOOR 4ULL
// the sequences of a block at most, one for each shortest match that the block holds, and one more
#define ZSTD_ENCODE_SEQUENCES ((ZSTD_BLOCK_MAXIMUM / ZSTD_ENCODE_MATCH_FLOOR) + 1ULL)
// the cells of the largest predefined table, accuracy 6
#define ZSTD_ENCODE_STATES 64u
// the bytes of a block's header and of the largest frame header with its magic number
#define ZSTD_ENCODE_BLOCK_HEAD 3ULL
#define ZSTD_ENCODE_FRAME_HEAD 13ULL

// One sequence: the literals before it, the length of its match, and how far back the match is
typedef struct
{
    unsigned int literals;
    unsigned int match;
    unsigned int offset;
} ZstdSequence;

// The table of a code's states as the encoder reads it. It holds the decoder's table. For each symbol and each next
// state, it holds the cell whose symbol it is and whose span of next states holds that state. It also holds one cell of
// each symbol, which the last sequence starts from
typedef struct
{
    ZstdFseTable table;
    unsigned char cell_of[ZSTD_MATCH_LENGTH_SYMBOLS][ZSTD_ENCODE_STATES];
    unsigned char first[ZSTD_MATCH_LENGTH_SYMBOLS];
} ZstdEncodeTable;

// What one encode takes: the tables of the three codes, then the sequences of the block and its literals
typedef struct
{
    ZstdEncodeTable literal_lengths;
    ZstdEncodeTable match_lengths;
    ZstdEncodeTable offsets;
    ZstdSequence sequences[ZSTD_ENCODE_SEQUENCES];
    unsigned char literals[ZSTD_BLOCK_MAXIMUM];
} ZstdEncodeWork;

// The search of the earlier bytes. `heads` holds the place after the latest place of each key, 0 where none is.
// `previous` holds the place after the place before each place with the same key, by the place within the ring
typedef struct
{
    const unsigned char *in;
    unsigned long long in_bytes;
    unsigned int *heads;
    unsigned int *previous;
} ZstdMatcher;

// The bits written forward, the low bit of each byte first
typedef struct
{
    unsigned char *out;
    unsigned long long capacity;
    unsigned long long written;
    unsigned long long bits;
    unsigned int count;
    int overflow;
} ZstdWriter;

// the low `count` bits of `value` put after the bits before them, `count` 32 at most
static void zstd_bits_put(ZstdWriter *writer, unsigned long long value, unsigned int count)
{
    const unsigned long long kept = (count >= 64u) ? ~0ULL : ((1ULL << count) - 1ULL);
    writer->bits |= (value & kept) << writer->count;
    writer->count += count;
    while (writer->count >= 8u)
    {
        if (writer->written < writer->capacity)
        {
            // the low eight bits, one byte
            writer->out[writer->written] = (unsigned char)(writer->bits & 0xFFULL);
            writer->written += 1ULL;
        }
        else
        {
            writer->overflow = 1;
        }
        writer->bits >>= 8u;
        writer->count -= 8u;
    }
}

// `value` put as `count` whole bytes, the low byte first
static void zstd_bytes_put(ZstdWriter *writer, unsigned long long value, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        zstd_bits_put(writer, (value >> (8u * at)) & 0xFFULL, 8u);
    }
}

// The table of `type`'s predefined distribution built for the encoder. The decoder's build gives its cells. Each cell
// of a symbol then claims the span of next states that it reads, from its baseline for 2 to the power of its bits
static int zstd_encode_table_built(ZstdEncodeTable *encode, const ZstdTableType *type)
{
    if (!zstd_fse_build(&encode->table, type->predefined, type->predefined_symbols, type->predefined_accuracy))
    {
        return 0;
    }
    const unsigned int size = 1u << type->predefined_accuracy;
    for (unsigned int cell = 0u; cell < size; cell += 1u)
    {
        const ZstdFseCell *const one = &encode->table.cells[cell];
        const unsigned int span = 1u << one->bits;
        for (unsigned int next = one->baseline; next < (one->baseline + span); next += 1u)
        {
            // a cell of a table of 64 cells at most
            encode->cell_of[one->symbol][next] = (unsigned char)cell;
        }
        encode->first[one->symbol] = (unsigned char)cell;
    }
    return 1;
}

// the code of `value` among `symbols` codes with `baselines`: the last code whose baseline `value` reaches
static unsigned int zstd_code_of(const unsigned int *baselines, unsigned int symbols, unsigned long long value)
{
    unsigned int code = symbols - 1u;
    while (baselines[code] > value)
    {
        code -= 1u;
    }
    return code;
}

// the key of the 4 bytes at `at`, below 2 to the power of ZSTD_ENCODE_KEY_BITS
static unsigned int zstd_key(const ZstdMatcher *matcher, unsigned long long at)
{
    const unsigned char *const four = &matcher->in[at];
    const unsigned int word = (unsigned int)four[0] | ((unsigned int)four[1] << 8) | ((unsigned int)four[2] << 16) |
                              ((unsigned int)four[3] << 24);
    // the product of Knuth's multiplicative hash, its high bits the key
    return (unsigned int)(((unsigned long long)word * 2654435761ULL) & 0xFFFFFFFFULL) >> (32u - ZSTD_ENCODE_KEY_BITS);
}

// the place `at` recorded as the latest place of its key
static void zstd_insert(ZstdMatcher *matcher, unsigned long long at)
{
    if ((matcher->in_bytes - at) < ZSTD_ENCODE_MATCH_FLOOR)
    {
        return;
    }
    const unsigned int key = zstd_key(matcher, at);
    matcher->previous[at & (ZSTD_ENCODE_WINDOW - 1ULL)] = matcher->heads[key];
    // a place below the bound that zstd_encode checks, 2^32 - 1 bytes
    matcher->heads[key] = (unsigned int)(at + 1ULL);
}

// The count of the bytes at `earlier` and at `at` that agree, `limit` at most. cellul.diff gives it, a word at a time.
// Its read passes its extent by a word less one byte. It reads in place up to a word short of the input's end.
// The few bytes after that go through it from copies with room after them
static unsigned long long zstd_agree(const ZstdMatcher *matcher, unsigned long long earlier, unsigned long long at,
                                     unsigned long long limit)
{
    const unsigned long long over = MMGR_SWAR_BYTES - 1ULL;
    const unsigned long long readable = matcher->in_bytes - at;
    const unsigned long long in_place =
        (readable > (limit + over)) ? limit : ((readable > over) ? (readable - over) : 0ULL);
    const unsigned long long agreed =
        EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = (const char *)&matcher->in[earlier],
                   .other = (const char *)&matcher->in[at], .cap = in_place);
    if ((agreed < in_place) || (in_place == limit))
    {
        return agreed;
    }
    // the bytes left are fewer than a word, copied with a word of room after them
    char first[2u * MMGR_SWAR_BYTES] = {0};
    char second[2u * MMGR_SWAR_BYTES] = {0};
    const unsigned long long left = limit - in_place;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = first, .src = &matcher->in[earlier + in_place], .bytes = left);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = second, .src = &matcher->in[at + in_place], .bytes = left);
    return in_place + EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = first, .other = second, .cap = left);
}

// The longest match at `at` that ends by `end`, ZSTD_ENCODE_MATCH_FLOOR at least, and how far back it is into
// `offset`. 0 where none is. The places of a key fall as the search goes back, and a place that does not fall is one
// that the ring wrote again
static unsigned long long zstd_find(const ZstdMatcher *matcher, unsigned long long at, unsigned long long end,
                                    unsigned long long *offset)
{
    *offset = 0ULL;
    if (((end - at) < ZSTD_ENCODE_MATCH_FLOOR) || ((matcher->in_bytes - at) < ZSTD_ENCODE_MATCH_FLOOR))
    {
        return 0ULL;
    }
    const unsigned long long limit = end - at;
    unsigned long long best = 0ULL;
    unsigned long long candidate = matcher->heads[zstd_key(matcher, at)];
    unsigned long long before = at + 1ULL;
    // the chain ends past the window, and at a match as long as the limit
    int open = 1;
    for (unsigned int tries = 0u; open && (candidate != 0ULL) && (candidate < before) && (tries < ZSTD_ENCODE_CHAIN);
         tries += 1u)
    {
        const unsigned long long earlier = candidate - 1ULL;
        if ((at - earlier) > ZSTD_ENCODE_WINDOW)
        {
            open = 0;
            continue;
        }
        const unsigned long long length = zstd_agree(matcher, earlier, at, limit);
        if (length > best)
        {
            best = length;
            *offset = at - earlier;
            if (best == limit)
            {
                open = 0;
                continue;
            }
        }
        before = candidate;
        candidate = matcher->previous[earlier & (ZSTD_ENCODE_WINDOW - 1ULL)];
    }
    return (best >= ZSTD_ENCODE_MATCH_FLOOR) ? best : 0ULL;
}

// The sequences and the literals of the block from `start` to `end` into `work`. The search tries each place, and a
// longer match one place later wins over the match here. The count of the sequences into `count` and the count of the
// literals into `literal_count`
static void zstd_block_parsed(ZstdMatcher *matcher, ZstdEncodeWork *work, unsigned long long start,
                              unsigned long long end, unsigned long long *count, unsigned long long *literal_count)
{
    unsigned long long sequences = 0ULL;
    unsigned long long literals = 0ULL;
    unsigned long long run = 0ULL;
    unsigned long long at = start;
    while (at < end)
    {
        unsigned long long offset = 0ULL;
        const unsigned long long length = zstd_find(matcher, at, end, &offset);
        zstd_insert(matcher, at);
        unsigned long long later_offset = 0ULL;
        const unsigned long long later =
            ((length != 0ULL) && ((at + 1ULL) < end)) ? zstd_find(matcher, at + 1ULL, end, &later_offset) : 0ULL;
        if ((length == 0ULL) || (later > length))
        {
            work->literals[literals] = matcher->in[at];
            literals += 1ULL;
            run += 1ULL;
            at += 1ULL;
            continue;
        }
        // a run of literals, a match and a distance within one block of 128 KiB, or of the ring of 1 MiB
        work->sequences[sequences] = (ZstdSequence){(unsigned int)run, (unsigned int)length, (unsigned int)offset};
        sequences += 1ULL;
        run = 0ULL;
        for (unsigned long long step = 1ULL; step < length; step += 1ULL)
        {
            zstd_insert(matcher, at + step);
        }
        at += length;
    }
    *count = sequences;
    *literal_count = literals;
}

// the section of the literals of a compressed block, its literals raw, with the header that their count takes
static void zstd_literals_put(ZstdWriter *writer, const unsigned char *literals, unsigned long long count)
{
    if (count < 32ULL)
    {
        zstd_bits_put(writer, count << 3u, 8u);
    }
    else if (count < 4096ULL)
    {
        zstd_bits_put(writer, (count << 4u) | (1ULL << 2u), 16u);
    }
    else
    {
        zstd_bits_put(writer, (count << 4u) | (3ULL << 2u), 24u);
    }
    if ((writer->written + count) > writer->capacity)
    {
        writer->overflow = 1;
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &writer->out[writer->written], .src = literals, .bytes = count);
    writer->written += count;
}

// the next state of the code at `table` for `symbol` before the state `state`: its bits put, the cell the answer
static unsigned int zstd_state_put(ZstdWriter *writer, const ZstdEncodeTable *table, unsigned int symbol,
                                   unsigned int state)
{
    const unsigned int cell = table->cell_of[symbol][state];
    const ZstdFseCell *const one = &table->table.cells[cell];
    zstd_bits_put(writer, state - one->baseline, one->bits);
    return cell;
}

// The codes of the sequence `sequence` into `codes`, and the values of their extra bits into `extra`. Each goes in the
// order literal length, match length, offset
static void zstd_sequence_coded(const ZstdSequence *sequence, unsigned int codes[3], unsigned long long extra[3])
{
    codes[0] = zstd_code_of(zstd_literal_length_baselines, ZSTD_LITERAL_LENGTH_SYMBOLS, sequence->literals);
    extra[0] = sequence->literals - zstd_literal_length_baselines[codes[0]];
    codes[1] = zstd_code_of(zstd_match_length_baselines, ZSTD_MATCH_LENGTH_SYMBOLS, sequence->match);
    extra[1] = sequence->match - zstd_match_length_baselines[codes[1]];
    // the offset's value is past the three that name the repeated offsets
    const unsigned long long value = (unsigned long long)sequence->offset + ZSTD_REPEATS;
    codes[2] = zstd_high_bit(value);
    extra[2] = value - (1ULL << codes[2]);
}

// the extra bits of a sequence, in the reverse of the order that the decoder reads them
static void zstd_extra_put(ZstdWriter *writer, const unsigned int codes[3], const unsigned long long extra[3])
{
    zstd_bits_put(writer, extra[0], zstd_literal_length_extra[codes[0]]);
    zstd_bits_put(writer, extra[1], zstd_match_length_extra[codes[1]]);
    zstd_bits_put(writer, extra[2], codes[2]);
}

// The section of the sequences of a compressed block. The stream goes from the last sequence to the first, because the
// decoder reads it from its end. The last sequence starts from a cell of each of its symbols. Each sequence before it
// takes the state of each code that leads to the next sequence's state. The first states end the stream
static void zstd_sequences_put(ZstdWriter *writer, const ZstdEncodeWork *work, unsigned long long count)
{
    if (count < 128ULL)
    {
        zstd_bits_put(writer, count, 8u);
    }
    else if (count < 0x7F00ULL)
    {
        zstd_bits_put(writer, (count >> 8u) + 128ULL, 8u);
        zstd_bits_put(writer, count & 0xFFULL, 8u);
    }
    else
    {
        zstd_bits_put(writer, 255ULL, 8u);
        zstd_bytes_put(writer, count - 0x7F00ULL, 2u);
    }
    if (count == 0ULL)
    {
        return;
    }
    // the modes of the literal lengths, the offsets and the match lengths, each predefined
    zstd_bits_put(writer, 0ULL, 8u);
    unsigned int codes[3];
    unsigned long long extra[3];
    zstd_sequence_coded(&work->sequences[count - 1ULL], codes, extra);
    unsigned int literal_state = work->literal_lengths.first[codes[0]];
    unsigned int match_state = work->match_lengths.first[codes[1]];
    unsigned int offset_state = work->offsets.first[codes[2]];
    zstd_extra_put(writer, codes, extra);
    for (unsigned long long left = count - 1ULL; left > 0ULL; left -= 1ULL)
    {
        zstd_sequence_coded(&work->sequences[left - 1ULL], codes, extra);
        offset_state = zstd_state_put(writer, &work->offsets, codes[2], offset_state);
        match_state = zstd_state_put(writer, &work->match_lengths, codes[1], match_state);
        literal_state = zstd_state_put(writer, &work->literal_lengths, codes[0], literal_state);
        zstd_extra_put(writer, codes, extra);
    }
    zstd_bits_put(writer, match_state, work->match_lengths.table.accuracy);
    zstd_bits_put(writer, offset_state, work->offsets.table.accuracy);
    zstd_bits_put(writer, literal_state, work->literal_lengths.table.accuracy);
    // the mark of the stream's end, then the bits to the end of the byte
    zstd_bits_put(writer, 1ULL, 1u);
    if (writer->count > 0u)
    {
        zstd_bits_put(writer, 0ULL, 8u - writer->count);
    }
}

// The block from `start` to `end`, the last where `last` is 1. The block goes compressed where that is smaller than its
// bytes, and raw where it is not
static void zstd_block_put(ZstdWriter *writer, ZstdMatcher *matcher, ZstdEncodeWork *work, unsigned long long start,
                           unsigned long long end, int last)
{
    const unsigned long long size = end - start;
    const unsigned long long head = writer->written;
    unsigned long long count = 0ULL;
    unsigned long long literal_count = 0ULL;
    zstd_block_parsed(matcher, work, start, end, &count, &literal_count);
    ZstdWriter body = {writer->out, writer->capacity, head + ZSTD_ENCODE_BLOCK_HEAD, 0ULL, 0u, 0};
    body.overflow = (body.written > body.capacity) ? 1 : 0;
    if (!body.overflow)
    {
        zstd_literals_put(&body, work->literals, literal_count);
        zstd_sequences_put(&body, work, count);
    }
    const unsigned long long packed = body.written - (head + ZSTD_ENCODE_BLOCK_HEAD);
    const int compressed = !body.overflow && (packed < size);
    writer->written = head;
    const unsigned long long retained = compressed ? packed : size;
    // the block's header: its last flag, its type, raw 0 or compressed 2, and the size of what follows
    zstd_bytes_put(writer, (last ? 1ULL : 0ULL) | ((compressed ? 2ULL : 0ULL) << 1u) | (retained << 3u), 3u);
    if (compressed)
    {
        writer->written += packed;
        return;
    }
    if ((writer->written + size) > writer->capacity)
    {
        writer->overflow = 1;
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &writer->out[writer->written], .src = &matcher->in[start], .bytes = size);
    writer->written += size;
}

unsigned long long zstd_encode_bound(unsigned long long in_bytes)
{
    const unsigned long long blocks = (in_bytes == 0ULL) ? 1ULL : (((in_bytes - 1ULL) / ZSTD_BLOCK_MAXIMUM) + 1ULL);
    return ZSTD_ENCODE_FRAME_HEAD + in_bytes + (ZSTD_ENCODE_BLOCK_HEAD * blocks);
}

long long zstd_encode(const EngineBytesRequest *request)
{
    if ((request == NULL) || ((request->in == NULL) && (request->in_bytes != 0ULL)) || (request->out == NULL) ||
        (request->in_bytes >= 0xFFFFFFFFULL))
    {
        return ENGINE_BYTES_ERROR;
    }
    const unsigned long long in_bytes = request->in_bytes;
    ZstdEncodeWork *const work =
        (ZstdEncodeWork *)platform_cell_taken(sizeof(ZstdEncodeWork), platform_place_g_program_owner, 1);
    unsigned int *const heads = (unsigned int *)platform_cell_cleared(
        1ULL << ZSTD_ENCODE_KEY_BITS, sizeof(unsigned int), platform_place_g_program_owner, 1);
    unsigned int *const previous = (unsigned int *)platform_cell_taken(ZSTD_ENCODE_WINDOW * sizeof(unsigned int),
                                                                       platform_place_g_program_owner, 1);
    static const ZstdTableType s_literal_lengths = {zstd_literal_length_predefined, ZSTD_LITERAL_LENGTH_SYMBOLS, 6u,
                                                    ZSTD_LITERAL_LENGTH_SYMBOLS, 9u};
    static const ZstdTableType s_match_lengths = {zstd_match_length_predefined, ZSTD_MATCH_LENGTH_SYMBOLS, 6u,
                                                  ZSTD_MATCH_LENGTH_SYMBOLS, 9u};
    static const ZstdTableType s_offsets = {zstd_offset_predefined, ZSTD_OFFSET_PREDEFINED_SYMBOLS, 5u,
                                            ZSTD_OFFSET_SYMBOLS, 8u};
    int ok = (work != NULL) && (heads != NULL) && (previous != NULL);
    ok = ok && zstd_encode_table_built(&work->literal_lengths, &s_literal_lengths) &&
         zstd_encode_table_built(&work->match_lengths, &s_match_lengths) &&
         zstd_encode_table_built(&work->offsets, &s_offsets);
    ZstdWriter writer = {request->out, request->out_capacity, 0ULL, 0ULL, 0u, 0};
    if (ok)
    {
        ZstdMatcher matcher = {request->in, in_bytes, heads, previous};
        zstd_bytes_put(&writer, ZSTD_FRAME_MAGIC, 4u);
        // The descriptor: one segment, and the width of the content's size. A size below 256 takes one byte, one below
        // 65792 two bytes less 256, one below 2^32 four bytes, and any other eight
        const unsigned int width_flag = (in_bytes < 256ULL) ? 0u : ((in_bytes < 65792ULL) ? 1u : 2u);
        zstd_bits_put(&writer, ((unsigned long long)width_flag << 6u) | (1ULL << 5u), 8u);
        static const unsigned int s_widths[3] = {1u, 2u, 4u};
        zstd_bytes_put(&writer, (width_flag == 1u) ? (in_bytes - 256ULL) : in_bytes, s_widths[width_flag]);
        unsigned long long start = 0ULL;
        do
        {
            const unsigned long long left = in_bytes - start;
            const unsigned long long size = (left < ZSTD_BLOCK_MAXIMUM) ? left : ZSTD_BLOCK_MAXIMUM;
            zstd_block_put(&writer, &matcher, work, start, start + size, (start + size) == in_bytes);
            start += size;
        } while (!writer.overflow && (start < in_bytes));
    }
    ok = ok && !writer.overflow;
    platform_cell_released(previous, platform_place_g_program_owner);
    platform_cell_released(heads, platform_place_g_program_owner);
    platform_cell_released(work, platform_place_g_program_owner);
    // a count of bytes below the capacity of the out cell, far below what a long long counts
    return ok ? (long long)writer.written : ENGINE_BYTES_ERROR;
}
