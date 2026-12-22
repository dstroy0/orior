// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// deflate_blocks.c: runs, trees and writing the blocks
#include "../../platform/platform.h"
#include "../zip/zip.h"
#include "deflate_internal.h"
#include "embed_atomic.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

static const unsigned char deflate_length_extra[DEFLATE_LENGTH_CODES] = {
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 3u, 3u, 3u, 3u, 4u, 4u, 4u, 4u, 5u, 5u, 5u, 5u, 0u};

static const unsigned char deflate_distance_extra[DEFLATE_DISTANCE_CODES] = {
    0u, 0u, 0u, 0u, 1u, 1u, 2u, 2u,  3u,  3u,  4u,  4u,  5u,  5u,  6u,
    6u, 7u, 7u, 8u, 8u, 9u, 9u, 10u, 10u, 11u, 11u, 12u, 12u, 13u, 13u};

static const unsigned char deflate_code_length_order[DEFLATE_CODE_LENGTH_CODES] = {
    16u, 17u, 18u, 0u, 8u, 7u, 9u, 6u, 10u, 5u, 11u, 4u, 12u, 3u, 13u, 2u, 14u, 1u, 15u};

static void deflate_run(DeflateTrees *trees, unsigned int symbol, unsigned int extra)
{
    // a code length symbol is below 19 and its extra value below 128, each fits in an unsigned char
    trees->run_symbols[trees->run_count] = (unsigned char)symbol;
    // the extra value is below 128 and fits in an unsigned char
    trees->run_extras[trees->run_count] = (unsigned char)extra;
    trees->run_count += 1u;
}

static void deflate_runs(DeflateTrees *trees)
{
    const unsigned int total = trees->literal_count + trees->distance_count;
    unsigned char joined[DEFLATE_LITERAL_CODES + DEFLATE_DISTANCE_CODES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = joined, .src = trees->lengths, .bytes = trees->literal_count);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = joined + trees->literal_count,
               .src = trees->lengths + DEFLATE_LITERAL_CODES, .bytes = trees->distance_count);
    trees->run_count = 0u;
    unsigned int at = 0u;
    while (at < total)
    {
        const unsigned int value = joined[at];
        // the run of one length, at most the codes that joined holds, which an unsigned int counts
        const unsigned int run = (unsigned int)EMBED_CALL(memor.run, MemoriaCfg, .src = joined + at,
                                                          .bytes = total - at, .val = (embed_u8)value);
        unsigned int rest = run;
        if (value == 0u)
        {
            while (rest >= 11u)
            {
                const unsigned int take = (rest < 138u) ? rest : 138u;
                deflate_run(trees, 18u, take - 11u);
                rest -= take;
            }
            if (rest >= 3u)
            {
                deflate_run(trees, 17u, rest - 3u);
                rest = 0u;
            }
        }
        else
        {
            deflate_run(trees, value, 0u);
            rest -= 1u;
            while (rest >= 3u)
            {
                const unsigned int take = (rest < 6u) ? rest : 6u;
                deflate_run(trees, 16u, take - 3u);
                rest -= take;
            }
        }
        while (rest > 0u)
        {
            deflate_run(trees, value, 0u);
            rest -= 1u;
        }
        at += run;
    }
}

static unsigned int deflate_run_extra_bits(unsigned int symbol)
{
    return (symbol == 16u) ? 2u : ((symbol == 17u) ? 3u : ((symbol == 18u) ? 7u : 0u));
}

// the count of each code of the tokens of the bytes at `in`, and of the one end of the block
static void deflate_counted(const DeflateToken *tokens, unsigned long long count, const unsigned char *in,
                            const DeflateCodes *codes, DeflateCounts *counts)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = counts, .bytes = sizeof(*counts), .val = 0);
    unsigned long long at = 0ULL;
    for (unsigned long long token = 0ULL; token < count; token += 1ULL)
    {
        const unsigned int length = tokens[token].length;
        if (length == 0u)
        {
            counts->literal[tokens[token].value] += 1ULL;
            at += 1ULL;
            continue;
        }
        if ((length & DEFLATE_PLAIN) != 0u)
        {
            for (unsigned int byte = 0u; byte < (length ^ DEFLATE_PLAIN); byte += 1u)
            {
                counts->literal[in[at + byte]] += 1ULL;
            }
            at += length ^ DEFLATE_PLAIN;
            continue;
        }
        counts->literal[DEFLATE_END_OF_BLOCK + 1u + codes->length[length - DEFLATE_MATCH_FLOOR]] += 1ULL;
        counts->distance[deflate_distance_code(codes, tokens[token].value)] += 1ULL;
        at += length;
    }
    counts->literal[DEFLATE_END_OF_BLOCK] += 1ULL;
}

// The matches of fewer than DEFLATE_MATCH_GOOD bytes whose codes in `trees` take more bits than their bytes do, each
// marked plain. A byte with no code takes the longest one. The answer is 1 where a match gave way
static int deflate_dearer_dropped(const DeflateTokens *parse, const unsigned char *in, const DeflateCodes *codes,
                                  const DeflateTrees *trees)
{
    int dropped = 0;
    unsigned long long at = 0ULL;
    for (unsigned long long token = 0ULL; token < parse->count; token += 1ULL)
    {
        const unsigned int length = parse->tokens[token].length;
        if ((length != 0u) && (length < DEFLATE_MATCH_GOOD))
        {
            const unsigned int length_code = codes->length[length - DEFLATE_MATCH_FLOOR];
            const unsigned int distance_code = deflate_distance_code(codes, parse->tokens[token].value);
            const unsigned int match = trees->lengths[DEFLATE_END_OF_BLOCK + 1u + length_code] +
                                       deflate_length_extra[length_code] +
                                       trees->lengths[DEFLATE_LITERAL_CODES + distance_code] +
                                       deflate_distance_extra[distance_code];
            unsigned int bytes = 0u;
            for (unsigned int byte = 0u; byte < length; byte += 1u)
            {
                const unsigned int bits = trees->lengths[in[at + byte]];
                bytes += (bits != 0u) ? bits : DEFLATE_CODE_BITS;
            }
            const int dearer = match > bytes;
            // a length below DEFLATE_MATCH_GOOD and the mark fit an unsigned short
            parse->tokens[token].length = (unsigned short)(dearer ? (length | DEFLATE_PLAIN) : length);
            dropped |= dearer;
        }
        at += (length != 0u) ? length : 1u;
    }
    return dropped;
}

// The tokens of the block at `start` with no match shorter than DEFLATE_LEAST_LONG, put after the
// DEFLATE_BLOCK_TOKENS places of `tokens`. A short match gives way to its bytes. A short match can cover the start of a
// longer one. Thus a match takes back each byte before it that agrees at its distance
static DeflateTokens deflate_rejoined(const DeflateMatcher *matcher, unsigned long long start, DeflateToken *tokens,
                                      unsigned long long count)
{
    const unsigned char *const in = matcher->in;
    DeflateTokens longer = {tokens + DEFLATE_BLOCK_TOKENS, 0ULL};
    unsigned long long at = start;
    for (unsigned long long token = 0ULL; token < count; token += 1ULL)
    {
        const DeflateToken here = tokens[token];
        if (here.length == 0u)
        {
            longer.tokens[longer.count] = here;
            longer.count += 1ULL;
            at += 1ULL;
            continue;
        }
        const unsigned long long distance = here.value;
        unsigned long long from = at;
        const unsigned long long end = at + here.length;
        while ((longer.count != 0ULL) && (longer.tokens[longer.count - 1ULL].length == 0u) && (from > distance) &&
               ((end - from) < DEFLATE_MATCH_CEILING) && (in[from - 1ULL] == in[from - 1ULL - distance]))
        {
            from -= 1ULL;
            longer.count -= 1ULL;
        }
        if ((end - from) >= DEFLATE_LEAST_LONG)
        {
            // a match is at most DEFLATE_MATCH_CEILING bytes, which fit an unsigned short
            longer.tokens[longer.count] = (DeflateToken){(unsigned short)(end - from), here.value};
            longer.count += 1ULL;
        }
        else
        {
            for (unsigned long long byte = from; byte < end; byte += 1ULL)
            {
                longer.tokens[longer.count] = (DeflateToken){0u, in[byte]};
                longer.count += 1ULL;
            }
        }
        at = end;
    }
    return longer;
}

static void deflate_trees(const DeflateCounts *counts, DeflateTrees *trees, DeflateLengthsRoom *room)
{
    unsigned long long code_length_frequency[DEFLATE_CODE_LENGTH_CODES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = code_length_frequency, .bytes = sizeof(code_length_frequency), .val = 0);
    deflate_lengths(counts->literal, DEFLATE_LITERAL_CODES, DEFLATE_CODE_BITS, trees->lengths, room);
    deflate_lengths(counts->distance, DEFLATE_DISTANCE_CODES, DEFLATE_CODE_BITS, trees->lengths + DEFLATE_LITERAL_CODES,
                    room);
    trees->literal_count = DEFLATE_LITERAL_CODES;
    while ((trees->literal_count > (DEFLATE_END_OF_BLOCK + 1u)) && (trees->lengths[trees->literal_count - 1u] == 0u))
    {
        trees->literal_count -= 1u;
    }
    trees->distance_count = DEFLATE_DISTANCE_CODES;
    while ((trees->distance_count > 1u) && (trees->lengths[DEFLATE_LITERAL_CODES + trees->distance_count - 1u] == 0u))
    {
        trees->distance_count -= 1u;
    }
    deflate_codes(trees->lengths, DEFLATE_LITERAL_CODES, trees->codes);
    deflate_codes(trees->lengths + DEFLATE_LITERAL_CODES, DEFLATE_DISTANCE_CODES, trees->codes + DEFLATE_LITERAL_CODES);
    deflate_runs(trees);
    for (unsigned int run = 0u; run < trees->run_count; run += 1u)
    {
        code_length_frequency[trees->run_symbols[run]] += 1ULL;
    }
    deflate_lengths(code_length_frequency, DEFLATE_CODE_LENGTH_CODES, DEFLATE_CODE_LENGTH_BITS,
                    trees->code_length_lengths, room);
    deflate_codes(trees->code_length_lengths, DEFLATE_CODE_LENGTH_CODES, trees->code_length_codes);
    trees->code_length_count = DEFLATE_CODE_LENGTH_CODES;
    while ((trees->code_length_count > 4u) &&
           (trees->code_length_lengths[deflate_code_length_order[trees->code_length_count - 1u]] == 0u))
    {
        trees->code_length_count -= 1u;
    }
}

// the bits of the codes of a block and of the extra bits after them: the count of each code times its bits
static unsigned long long deflate_symbol_bits(const DeflateCounts *counts, const DeflateTrees *trees)
{
    unsigned long long bits = 0ULL;
    for (unsigned int code = 0u; code < DEFLATE_LITERAL_CODES; code += 1u)
    {
        const unsigned int extra =
            (code > DEFLATE_END_OF_BLOCK) ? deflate_length_extra[code - DEFLATE_END_OF_BLOCK - 1u] : 0u;
        bits += counts->literal[code] * (trees->lengths[code] + extra);
    }
    for (unsigned int code = 0u; code < DEFLATE_DISTANCE_CODES; code += 1u)
    {
        bits += counts->distance[code] * (trees->lengths[DEFLATE_LITERAL_CODES + code] + deflate_distance_extra[code]);
    }
    return bits;
}

static unsigned long long deflate_dynamic_bits(const DeflateCounts *counts, const DeflateTrees *trees)
{
    unsigned long long bits = 3ULL + 5ULL + 5ULL + 4ULL + (3ULL * trees->code_length_count);
    for (unsigned int run = 0u; run < trees->run_count; run += 1u)
    {
        bits += trees->code_length_lengths[trees->run_symbols[run]] + deflate_run_extra_bits(trees->run_symbols[run]);
    }
    return bits + deflate_symbol_bits(counts, trees);
}

static void deflate_fixed_trees(DeflateTrees *fixed)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = fixed, .bytes = sizeof(*fixed), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = fixed->lengths, .bytes = 144u, .val = 8);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = fixed->lengths + 144u, .bytes = 112u, .val = 9);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = fixed->lengths + 256u, .bytes = 24u, .val = 7);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = fixed->lengths + 280u, .bytes = DEFLATE_LITERAL_CODES - 280u, .val = 8);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = fixed->lengths + DEFLATE_LITERAL_CODES, .bytes = DEFLATE_DISTANCE_CODES,
               .val = 5);
    unsigned char literal_lengths[DEFLATE_LITERAL_CODES + 2u];
    unsigned int literal_codes[DEFLATE_LITERAL_CODES + 2u];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = literal_lengths, .src = fixed->lengths, .bytes = DEFLATE_LITERAL_CODES);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = literal_lengths + DEFLATE_LITERAL_CODES, .bytes = 2u, .val = 8);
    deflate_codes(literal_lengths, DEFLATE_LITERAL_CODES + 2u, literal_codes);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = fixed->codes, .src = literal_codes,
               .bytes = sizeof(unsigned int) * DEFLATE_LITERAL_CODES);
    deflate_codes(fixed->lengths + DEFLATE_LITERAL_CODES, DEFLATE_DISTANCE_CODES, fixed->codes + DEFLATE_LITERAL_CODES);
}

// The `count` low bits of `value` put after the bits before them, 48 at most. The bits go out as one word of 8 bytes,
// and the writer then goes past the whole bytes alone. Near the end of the room they go out a byte at a time
EMBED_INLINE void deflate_put(DeflateWriter *writer, unsigned long long value, unsigned int count)
{
    writer->bits |= value << writer->count;
    writer->count += count;
    if ((writer->capacity - writer->written) >= 8ULL)
    {
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = writer->out + writer->written, .val = writer->bits,
                         .width = MMGR_ENDIAN_64);
        writer->written += writer->count >> 3u;
        writer->bits >>= writer->count & ~7u;
        writer->count &= 7u;
        return;
    }
    while (writer->count >= 8u)
    {
        if (writer->written == writer->capacity)
        {
            writer->overflow = 1;
            writer->count = 0u;
            return;
        }
        // the call takes the low byte of the bits whole
        writer->out[writer->written] = (unsigned char)(writer->bits & 0xFFULL);
        writer->written += 1ULL;
        writer->bits >>= 8u;
        writer->count -= 8u;
    }
}

// zeros up to the next whole byte
static void deflate_align(DeflateWriter *writer)
{
    deflate_put(writer, 0ULL, (8u - writer->count) & 7u);
}

// The codes of the tokens of the bytes at `in`, then the end of the block. A match joins its two codes and their extra bits, 48 bits at most,
// and takes one put
static void deflate_write_symbols(DeflateWriter *writer, const DeflateToken *tokens, unsigned long long count,
                                  const unsigned char *in, const DeflateCodes *codes, const DeflateTrees *trees)
{
    unsigned long long at = 0ULL;
    for (unsigned long long token = 0ULL; (token < count) && (writer->overflow == 0); token += 1ULL)
    {
        const unsigned int value = tokens[token].value;
        const unsigned int length = tokens[token].length;
        if (length == 0u)
        {
            deflate_put(writer, trees->codes[value], trees->lengths[value]);
            at += 1ULL;
            continue;
        }
        if ((length & DEFLATE_PLAIN) != 0u)
        {
            for (unsigned int byte = 0u; byte < (length ^ DEFLATE_PLAIN); byte += 1u)
            {
                deflate_put(writer, trees->codes[in[at + byte]], trees->lengths[in[at + byte]]);
            }
            at += length ^ DEFLATE_PLAIN;
            continue;
        }
        at += length;
        const unsigned int length_code = codes->length[length - DEFLATE_MATCH_FLOOR];
        const unsigned int distance_code = deflate_distance_code(codes, value);
        const unsigned int length_symbol = DEFLATE_END_OF_BLOCK + 1u + length_code;
        const unsigned int distance_symbol = DEFLATE_LITERAL_CODES + distance_code;
        unsigned long long bits = trees->codes[length_symbol];
        unsigned int size = trees->lengths[length_symbol];
        bits |= (unsigned long long)(length - deflate_length_base[length_code]) << size;
        size += deflate_length_extra[length_code];
        bits |= (unsigned long long)trees->codes[distance_symbol] << size;
        size += trees->lengths[distance_symbol];
        bits |= (unsigned long long)(value - deflate_distance_base[distance_code]) << size;
        size += deflate_distance_extra[distance_code];
        deflate_put(writer, bits, size);
    }
    deflate_put(writer, trees->codes[DEFLATE_END_OF_BLOCK], trees->lengths[DEFLATE_END_OF_BLOCK]);
}

static void deflate_write_dynamic(DeflateWriter *writer, const DeflateToken *tokens, unsigned long long count,
                                  const unsigned char *in, const DeflateCodes *codes, const DeflateTrees *trees, unsigned int last)
{
    deflate_put(writer, last, 1u);
    deflate_put(writer, 2u, 2u);
    deflate_put(writer, trees->literal_count - 257u, 5u);
    deflate_put(writer, trees->distance_count - 1u, 5u);
    deflate_put(writer, trees->code_length_count - 4u, 4u);
    for (unsigned int at = 0u; at < trees->code_length_count; at += 1u)
    {
        deflate_put(writer, trees->code_length_lengths[deflate_code_length_order[at]], 3u);
    }
    for (unsigned int run = 0u; run < trees->run_count; run += 1u)
    {
        const unsigned int symbol = trees->run_symbols[run];
        deflate_put(writer, trees->code_length_codes[symbol], trees->code_length_lengths[symbol]);
        deflate_put(writer, trees->run_extras[run], deflate_run_extra_bits(symbol));
    }
    deflate_write_symbols(writer, tokens, count, in, codes, trees);
}

static void deflate_write_fixed(DeflateWriter *writer, const DeflateToken *tokens, unsigned long long count,
                                const unsigned char *in, const DeflateCodes *codes, const DeflateTrees *fixed, unsigned int last)
{
    deflate_put(writer, last, 1u);
    deflate_put(writer, 1u, 2u);
    deflate_write_symbols(writer, tokens, count, in, codes, fixed);
}

static void deflate_write_stored(DeflateWriter *writer, const unsigned char *in, unsigned long long in_bytes,
                                 unsigned int last)
{
    unsigned long long at = 0ULL;
    do
    {
        const unsigned long long take =
            ((in_bytes - at) < DEFLATE_STORED_CEILING) ? (in_bytes - at) : DEFLATE_STORED_CEILING;
        const unsigned int ends = ((at + take) == in_bytes) ? last : 0u;
        deflate_put(writer, ends, 1u);
        deflate_put(writer, 0u, 2u);
        deflate_align(writer);
        // a stored block's length is at max 65535, which fits in an unsigned int
        const unsigned int length = (unsigned int)take;
        deflate_put(writer, length, 16u);
        deflate_put(writer, length ^ 0xFFFFu, 16u);
        deflate_align(writer);
        if ((writer->capacity - writer->written) < take)
        {
            writer->overflow = 1;
            return;
        }
        if (take != 0ULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = writer->out + writer->written, .src = in + at,
                       .bytes = (size_t)take);
        }
        writer->written += take;
        at += take;
    } while ((at < in_bytes) && (writer->overflow == 0));
}

unsigned long long deflate_raw_bound(unsigned long long in_bytes)
{
    const unsigned long long blocks = (in_bytes == 0ULL) ? 1ULL : (((in_bytes - 1ULL) / DEFLATE_STORED_CEILING) + 1ULL);
    return in_bytes + (DEFLATE_STORED_FRAME * blocks);
}

// The bits of a parse of a block with own codes. The first codes give the price of each short match, and the codes of
// what stays go into `trees`
static unsigned long long deflate_priced(const DeflateTokens *parse, const unsigned char *in, const DeflateCodes *codes,
                                         DeflateCounts *counts, DeflateTrees *trees, DeflateLengthsRoom *room)
{
    deflate_counted(parse->tokens, parse->count, in, codes, counts);
    deflate_trees(counts, trees, room);
    if (deflate_dearer_dropped(parse, in, codes, trees))
    {
        deflate_counted(parse->tokens, parse->count, in, codes, counts);
        deflate_trees(counts, trees, room);
    }
    return deflate_dynamic_bits(counts, trees);
}

// The block of the bytes of `part`, from the one of its two parses that takes fewer bits. It takes the form of the
// fewest bits: codes of its own, the fixed codes, or stored. `last` is 1 for the last block
static void deflate_block_written(DeflateWriter *writer, const DeflateTokens *parses, const EngineBytesRequest *part,
                                  const DeflateCodes *codes, DeflateRoom *room, unsigned int last)
{
    DeflateTrees *const trees = room->trees;
    DeflateCounts *const counts = room->counts;
    const unsigned long long all =
        deflate_priced(&parses[0], part->in, codes, &counts[0], &trees[0], &room->lengths);
    const unsigned long long longer =
        deflate_priced(&parses[1], part->in, codes, &counts[1], &trees[1], &room->lengths);
    const unsigned int taken = (longer < all) ? 1u : 0u;
    const DeflateToken *const tokens = parses[taken].tokens;
    const unsigned long long count = parses[taken].count;
    const DeflateTrees *const fixed = &trees[2];
    const unsigned long long own = (longer < all) ? longer : all;
    const unsigned long long shared = 3ULL + deflate_symbol_bits(&counts[taken], fixed);
    const unsigned long long stored = 8ULL * deflate_raw_bound(part->in_bytes);
    if ((stored < own) && (stored < shared))
    {
        deflate_write_stored(writer, part->in, part->in_bytes, last);
    }
    else if (shared < own)
    {
        deflate_write_fixed(writer, tokens, count, part->in, codes, fixed, last);
    }
    else
    {
        deflate_write_dynamic(writer, tokens, count, part->in, codes, &trees[taken], last);
    }
}

// The parts of an input as its workers share them. First come the request, the codes of the lengths and the distances,
// and the count of the parts. Then come the next part to take, and the count of the parts that went into the output.
// Last come the bytes and the Adler-32 of each part
typedef struct
{
    const DeflateRequest *request;
    const DeflateCodes *codes;
    unsigned long long count;
    embed_atomic_u64 next;
    embed_atomic_u64 done;
    embed_u32 sizes[DEFLATE_PARTS_CEILING];
    embed_u32 adlers[DEFLATE_PARTS_CEILING];
} DeflateParts;

// The blocks of the input of the matcher from `from` to its end, into the writer. A part that is not the last ends with
// an empty stored block, which ends on a whole byte
static void deflate_part_blocks(DeflateWriter *writer, DeflateMatcher *matcher, unsigned long long from,
                                const DeflateCodes *codes, DeflateRoom *room, unsigned int last)
{
    unsigned long long at = from;
    int whole = 0;
    deflate_primed(matcher, from);
    while (!whole && (writer->overflow == 0))
    {
        const unsigned long long start = at;
        const unsigned long long count = deflate_parse_part(matcher, &at, room->tokens, DEFLATE_BLOCK_TOKENS);
        const EngineBytesRequest block = {.in = matcher->in + start, .in_bytes = at - start};
        whole = at == matcher->in_bytes;
        const DeflateTokens parses[2] = {{room->tokens, count}, deflate_rejoined(matcher, start, room->tokens, count)};
        deflate_block_written(writer, parses, &block, codes, room, whole ? last : 0u);
    }
    if (last == 0u)
    {
        deflate_write_stored(writer, matcher->in, 0ULL, 0u);
    }
    deflate_align(writer);
}

// The part `item` of the input, at the bound of the parts before it in the output. The window before the part comes
// first in the room, and then the part. A part whose blocks pass its own bound goes in stored
static void deflate_part_written(DeflateParts *parts, unsigned long long item, DeflateRoom *room)
{
    const DeflateRequest *const request = parts->request;
    const unsigned long long from = item * DEFLATE_PART_BYTES;
    const unsigned long long rest = request->in_bytes - from;
    const unsigned long long bytes = (rest < DEFLATE_PART_BYTES) ? rest : DEFLATE_PART_BYTES;
    // a part is longer than a window, and each part but the first thus has a whole window before it
    const unsigned long long held = (item == 0ULL) ? 0ULL : DEFLATE_WINDOW;
    const unsigned int last = (bytes == rest) ? 1u : 0u;
    unsigned char *const out = request->out + ((item == 0ULL) ? 0ULL : deflate_raw_bound(from));
    const unsigned long long bound = deflate_raw_bound(bytes);
    unsigned int key_bits = 1u;
    while (((1ULL << key_bits) < request->in_bytes) && ((1ULL << key_bits) < DEFLATE_KEYS))
    {
        key_bits += 1u;
    }
    // the room of the caller of the encoder comes after the room of the encoder
    request->filled(request->context, room + 1, from - held, held + bytes, room->in);
    // the parse reads no link of a chain before it writes it
    EMBED_CALL(memor.set, MemoriaCfg, .dst = room->heads, .bytes = sizeof(embed_u32) << key_bits, .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = room->shorts, .bytes = sizeof(room->shorts), .val = 0);
    // each member with no value here starts at 0
    DeflateMatcher matcher = {.in = room->in,
                              .in_bytes = held + bytes,
                              .heads = room->heads,
                              .chain = room->chain,
                              .shorts = room->shorts,
                              .key_bits = key_bits};
    DeflateWriter writer = {out, bound, 0ULL, 0ULL, 0u, 0};
    deflate_part_blocks(&writer, &matcher, held, parts->codes, room, last);
    if (writer.overflow != 0)
    {
        writer = (DeflateWriter){out, bound, 0ULL, 0ULL, 0u, 0};
        deflate_write_stored(&writer, room->in + held, bytes, last);
    }
    // the bound of a part and an Adler-32 each fit 32 bits
    parts->sizes[item] = (embed_u32)writer.written;
    parts->adlers[item] = (embed_u32)zip_adler32(room->in + held, bytes);
}

// 1 added to a count that the workers share, and the count before it as the answer
static unsigned long long deflate_one_added(embed_atomic_u64 *count)
{
    return EMBED_CALL(embed_atomic_u64_table.fetch_add, EmbedAtomicU64FetchAddCfg, .word = count, .value = 1ULL);
}

// A worker of the encoder: one room for all of its parts, taken before the first and given back after the last. The
// room fits the region of the temporary tier that the worker's thread has. A worker with no room leaves its parts to
// the others
static int deflate_worker_ran(void *context, unsigned long long worker)
{
    (void)worker;
    // Explicit cast reads the context as the parts that the call shares
    DeflateParts *const parts = (DeflateParts *)context;
    DeflateRoom *const room = (DeflateRoom *)platform_cell_taken(
        sizeof(DeflateRoom) + parts->request->room_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (room == NULL)
    {
        return 1;
    }
    deflate_fixed_trees(&room->trees[2]);
    for (unsigned long long item = deflate_one_added(&parts->next); item < parts->count;
         item = deflate_one_added(&parts->next))
    {
        deflate_part_written(parts, item, room);
        (void)deflate_one_added(&parts->done);
    }
    platform_cell_released(room, platform_place_g_program_owner);
    return 1;
}

long long deflate_raw_encode(const DeflateRequest *request)
{
    if ((request->in_bytes > DEFLATE_INPUT_CEILING) || (request->out_capacity < deflate_raw_bound(request->in_bytes)))
    {
        return ENGINE_BYTES_ERROR;
    }
    DeflateCodes codes;
    deflate_codes_filled(&codes);
    const unsigned long long whole = (request->in_bytes + DEFLATE_PART_BYTES - 1ULL) / DEFLATE_PART_BYTES;
    DeflateParts parts = {.request = request, .codes = &codes, .count = (whole == 0ULL) ? 1ULL : whole};
    const unsigned int processors = platform_processors();
    const unsigned long long most = (processors < DEFLATE_WORKERS) ? processors : DEFLATE_WORKERS;
    const unsigned long long workers = (parts.count < most) ? parts.count : most;
    (void)platform_each(workers, workers, deflate_worker_ran, &parts);
    // a part stays where no worker had a room
    if (EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &parts.done) != parts.count)
    {
        return ENGINE_BYTES_ERROR;
    }
    // each part goes down to the end of the one before it
    unsigned long long written = parts.sizes[0];
    unsigned long long adler = parts.adlers[0];
    for (unsigned long long item = 1ULL; item < parts.count; item += 1ULL)
    {
        const unsigned long long from = item * DEFLATE_PART_BYTES;
        const unsigned long long rest = request->in_bytes - from;
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = request->out + written,
                   .src = request->out + deflate_raw_bound(from), .bytes = parts.sizes[item]);
        written += parts.sizes[item];
        adler = zip_adler32_combined(adler, parts.adlers[item], (rest < DEFLATE_PART_BYTES) ? rest : DEFLATE_PART_BYTES);
    }
    // an Adler-32 is 32 bits
    *request->adler_out = (unsigned int)adler;
    // the written count is at max the caller's capacity, a size in memory, and fits a long long
    return (long long)written;
}
