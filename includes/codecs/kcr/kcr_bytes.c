// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_bytes.c: the code of a run of bytes, such as the side bytes of a construction set. The matcher of deflate
// (deflate_tokens.c) cuts the bytes into literals and matches. The adaptive binary range coder of kcr then codes each
// token in contexts of the tokens before it.
//
// A decision names each token a literal or a match, in the context of the two kinds before it. A literal codes its
// eight bits down a tree, in the context of the byte before it. A match first tells whether it reaches back as far as
// the match before it. A length or a new distance codes its bit length in unary. Two bits below its top bit then go in
// adaptive contexts, and its other bits go at even odds
#include "../../platform/platform.h"
#include "../deflate/deflate_internal.h"
#include "kcr_codec.h"
#include "memoria_operor/memoria_operor.h"

#define KCR_BYTES_PLACE platform_place_g_program_owner

// the kinds of two tokens, the contexts of the kind decision and the repeat decision
#define KCR_BYTES_KINDS 4u

// the bit lengths of a length or a distance of the matcher, which reaches back 2^15 bytes at most
#define KCR_BYTES_LENGTHS 17u

// the contexts of a distance: the length of its match, capped
#define KCR_BYTES_DISTANCE_CONTEXTS 4u

// The most slots of the matcher's heads. Two keys that share a slot put more links on a chain. A find checks the bytes
// of each link, and so the tokens do not change. Thus the heads stay at a bound, whatever the count of bytes
#define KCR_BYTES_KEYS (1ULL << 16u)

// the tokens of one part of the parse. The coder codes each part before the matcher parses the next
#define KCR_BYTES_TOKENS 4096ULL

typedef struct
{
    KcrProb match[KCR_BYTES_KINDS];
    KcrProb repeat[KCR_BYTES_KINDS];
    KcrProb literal[256][256];
    KcrProb length_unary[KCR_BYTES_LENGTHS];
    KcrProb length_low[KCR_BYTES_LENGTHS][4];
    KcrProb distance_unary[KCR_BYTES_DISTANCE_CONTEXTS][KCR_BYTES_LENGTHS];
    KcrProb distance_low[KCR_BYTES_LENGTHS][4];
} KcrBytesModel;

static void kcr_bytes_model_reset(KcrBytesModel *model)
{
    // Explicit cast reads the model as one run of probabilities, since it holds nothing else
    kcr_probs_reset((KcrProb *)model, sizeof(*model) / sizeof(KcrProb));
}

// One number of 1 or more: its bit length in unary by `unary`, then two bits below the top in `low`, then the rest at
// even odds. An encode codes `value`, and a decode ignores it. The answer is the number
static unsigned long long kcr_bytes_number(KcrRange *range, KcrProb *unary, KcrProb (*low)[4], unsigned long long value)
{
    unsigned int length_in = 0u;
    for (unsigned long long rest = value; rest != 0ULL; rest >>= 1)
    {
        length_in += 1u;
    }
    unsigned int length = 1u;
    while ((length < (KCR_BYTES_LENGTHS - 1u)) &&
           (kcr_range_bit(range, &unary[length], (length_in > length) ? 1u : 0u) != 0u))
    {
        length += 1u;
    }
    unsigned long long decoded = 1ULL;
    unsigned int node = 1u;
    for (unsigned int bit = length - 1u; bit > 0u; bit -= 1u)
    {
        const unsigned int bit_in = (unsigned int)((value >> (bit - 1u)) & 1ULL);
        const unsigned int adaptive = (length - 1u - bit) < 2u;
        const unsigned int coded =
            adaptive ? kcr_range_bit(range, &low[length][node], bit_in) : kcr_range_even(range, bit_in);
        node = adaptive ? ((node << 1) | coded) : node;
        decoded = (decoded << 1) | coded;
    }
    return decoded;
}

// One literal down the tree of the byte before it. The answer is the byte
static unsigned int kcr_bytes_literal(KcrRange *range, KcrBytesModel *model, unsigned int before, unsigned int byte)
{
    unsigned int node = 1u;
    for (unsigned int bit = 8u; bit > 0u; bit -= 1u)
    {
        node = (node << 1) | kcr_range_bit(range, &model->literal[before][node], (byte >> (bit - 1u)) & 1u);
    }
    return node & 0xFFu;
}

unsigned long long kcr_bytes_bound(unsigned long long count)
{
    return count + (count / 8ULL) + 64ULL;
}

// a part of the work, at a boundary of 16 bytes
#define KCR_BYTES_ROUNDED(bytes_) (((bytes_) + 15ULL) & ~15ULL)

// the bits of a key's slot among the heads of a coder of `count` bytes
static unsigned int kcr_bytes_key_bits(unsigned long long count)
{
    const unsigned long long range = (count < KCR_BYTES_KEYS) ? count : KCR_BYTES_KEYS;
    unsigned int key_bits = 0u;
    while ((1ULL << key_bits) < range)
    {
        key_bits += 1u;
    }
    return key_bits;
}

unsigned long long kcr_bytes_work_bytes(unsigned long long count)
{
    const unsigned long long slots = 1ULL << kcr_bytes_key_bits(count);
    return KCR_BYTES_ROUNDED(sizeof(KcrBytesModel)) + KCR_BYTES_ROUNDED(slots * sizeof(unsigned long long)) +
           KCR_BYTES_ROUNDED(2ULL * DEFLATE_TREE_SLOTS(count) * sizeof(unsigned long long)) +
           KCR_BYTES_ROUNDED(KCR_BYTES_TOKENS * sizeof(DeflateToken));
}

// The matcher of `count` bytes at `in` over the caller's `work`: the model first, then the heads, the tree and one
// part of the tokens. The heads go to 0. The tree is a ring of twice the window, and the heads stay at KCR_BYTES_KEYS.
// A find writes the links of each node before any find reads them, and so the tree stays as it lies
static void kcr_bytes_matched(const unsigned char *in, unsigned long long count, unsigned char *work,
                              DeflateMatcher *matcher, DeflateToken **tokens)
{
    const unsigned int key_bits = kcr_bytes_key_bits(count);
    const unsigned long long slots = 1ULL << key_bits;
    unsigned char *const heads = work + KCR_BYTES_ROUNDED(sizeof(KcrBytesModel));
    unsigned char *const tree = heads + KCR_BYTES_ROUNDED(slots * sizeof(unsigned long long));
    unsigned char *const part = tree + KCR_BYTES_ROUNDED(2ULL * DEFLATE_TREE_SLOTS(count) * sizeof(unsigned long long));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = heads, .bytes = (size_t)(slots * sizeof(unsigned long long)), .val = 0);
    matcher->in = in;
    matcher->in_bytes = count;
    // Explicit cast reads each part of the work, at a boundary of 16, as the array that it holds
    matcher->heads = (unsigned long long *)(void *)heads;
    matcher->tree = (unsigned long long *)(void *)tree;
    matcher->mask = slots - 1ULL;
    matcher->key_bits = (key_bits == 0u) ? 1u : key_bits;
    matcher->ahead = 0ULL;
    *tokens = (DeflateToken *)(void *)part;
}

unsigned long long kcr_bytes_encode(const unsigned char *in, unsigned long long count, unsigned char *out,
                                    unsigned long long capacity)
{
    unsigned char *const work = (unsigned char *)platform_cell_taken((size_t)kcr_bytes_work_bytes(count),
                                                                     KCR_BYTES_PLACE, PLATFORM_TIER_TEMPORARY);
    const unsigned long long length = (work != NULL) ? kcr_bytes_encode_in(in, count, out, capacity, work) : ~0ULL;
    platform_cell_released(work, KCR_BYTES_PLACE);
    return length;
}

unsigned long long kcr_bytes_encode_in(const unsigned char *in, unsigned long long count, unsigned char *out,
                                       unsigned long long capacity, unsigned char *work)
{
    DeflateMatcher matcher;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &matcher, .bytes = sizeof(matcher), .val = 0);
    DeflateToken *tokens = NULL;
    kcr_bytes_matched(in, count, work, &matcher, &tokens);
    // Explicit cast reads the first part of the work as the model
    KcrBytesModel *const model = (KcrBytesModel *)(void *)work;
    kcr_bytes_model_reset(model);
    KcrRange range;
    kcr_range_start(&range, KCR_ROLE_ENCODE, out, capacity);
    unsigned int kinds = 0u;
    unsigned long long last = 0ULL;
    unsigned long long at = 0ULL;
    unsigned long long parsed = 0ULL;
    unsigned long long token_count = 0ULL;
    unsigned long long token = 0ULL;
    // Each part of the parse ends at a whole token. The coder codes the tokens of a part, then the matcher parses the
    // next part
    while ((token < token_count) || (parsed < count))
    {
        if (token == token_count)
        {
            token_count = deflate_parse_part(&matcher, &parsed, tokens, KCR_BYTES_TOKENS);
            token = 0ULL;
            continue;
        }
        const unsigned int match = (tokens[token].length != 0u) ? 1u : 0u;
        (void)kcr_range_bit(&range, &model->match[kinds], match);
        if (match == 0u)
        {
            const unsigned int before = (at != 0ULL) ? in[at - 1ULL] : 0u;
            (void)kcr_bytes_literal(&range, model, before, tokens[token].value);
            at += 1ULL;
        }
        else
        {
            const unsigned long long distance = tokens[token].value;
            const unsigned int repeat = (distance == last) ? 1u : 0u;
            (void)kcr_range_bit(&range, &model->repeat[kinds], repeat);
            const unsigned long long reach = tokens[token].length;
            (void)kcr_bytes_number(&range, model->length_unary, model->length_low, reach - 2ULL);
            if (repeat == 0u)
            {
                const unsigned int context = (reach < 6ULL) ? (unsigned int)(reach - 3ULL) : 3u;
                (void)kcr_bytes_number(&range, model->distance_unary[context], model->distance_low, distance);
            }
            last = distance;
            at += reach;
        }
        kinds = ((kinds << 1) | match) & (KCR_BYTES_KINDS - 1u);
        token += 1ULL;
    }
    return kcr_range_finish(&range);
}

int kcr_bytes_decode(const unsigned char *code, unsigned long long length, unsigned char *out, unsigned long long count)
{
    // the decode reads the model alone, the first part of the work
    unsigned char *const work = (unsigned char *)platform_cell_taken(KCR_BYTES_ROUNDED(sizeof(KcrBytesModel)),
                                                                     KCR_BYTES_PLACE, PLATFORM_TIER_TEMPORARY);
    const int ok = (work != NULL) && kcr_bytes_decode_in(code, length, out, count, work);
    platform_cell_released(work, KCR_BYTES_PLACE);
    return ok;
}

int kcr_bytes_decode_in(const unsigned char *code, unsigned long long length, unsigned char *out,
                        unsigned long long count, unsigned char *work)
{
    // Explicit cast reads the first part of the work as the model
    KcrBytesModel *const model = (KcrBytesModel *)(void *)work;
    kcr_bytes_model_reset(model);
    KcrRange range;
    // Explicit cast: a decode reads the bytes and writes none
    kcr_range_start(&range, KCR_ROLE_DECODE, (unsigned char *)code, length);
    unsigned int kinds = 0u;
    unsigned long long last = 0ULL;
    unsigned long long at = 0ULL;
    int ok = 1;
    while (ok && (at < count))
    {
        const unsigned int match = kcr_range_bit(&range, &model->match[kinds], 0u);
        if (match == 0u)
        {
            const unsigned int before = (at != 0ULL) ? out[at - 1ULL] : 0u;
            out[at] = (unsigned char)kcr_bytes_literal(&range, model, before, 0u);
            at += 1ULL;
        }
        else
        {
            const unsigned int repeat = kcr_range_bit(&range, &model->repeat[kinds], 0u);
            const unsigned long long reach =
                kcr_bytes_number(&range, model->length_unary, model->length_low, 0ULL) + 2ULL;
            const unsigned int context = (reach < 6ULL) ? (unsigned int)(reach - 3ULL) : 3u;
            const unsigned long long distance =
                (repeat != 0u) ? last
                               : kcr_bytes_number(&range, model->distance_unary[context], model->distance_low, 0ULL);
            ok = (reach >= DEFLATE_MATCH_FLOOR) && (distance != 0ULL) && (distance <= at) && (reach <= (count - at));
            if (ok && (distance >= reach))
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &out[at], .src = &out[at - distance], .bytes = (size_t)reach);
            }
            else if (ok)
            {
                // a match that overlaps itself reads each byte that it wrote a distance before
                for (unsigned long long step = 0ULL; step < reach; step += 1ULL)
                {
                    out[at + step] = out[at + step - distance];
                }
            }
            last = distance;
            at += ok ? reach : 0ULL;
        }
        kinds = ((kinds << 1) | match) & (KCR_BYTES_KINDS - 1u);
    }
    return ok;
}
