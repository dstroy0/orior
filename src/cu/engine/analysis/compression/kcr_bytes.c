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
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/codecs/deflate/deflate_internal.h"
#include "kcr_codec.h"
#include "memoria_operor/memoria_operor.h"

#define KCR_BYTES_PLACE platform_place_g_program_owner

// the kinds of two tokens, the contexts of the kind decision and the repeat decision
#define KCR_BYTES_KINDS 4u

// the bit lengths of a length or a distance of the matcher, which reaches back 2^15 bytes at most
#define KCR_BYTES_LENGTHS 17u

// the contexts of a distance: the length of its match, capped
#define KCR_BYTES_DISTANCE_CONTEXTS 4u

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
    while ((length < (KCR_BYTES_LENGTHS - 1u)) && (kcr_range_bit(range, &unary[length], (length_in > length) ? 1u : 0u) != 0u))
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

// The cells of the matcher and its tokens, each the caller's to give back. 1, or 0 where the pool refuses one
static int kcr_bytes_matched(const unsigned char *in, unsigned long long count, DeflateMatcher *matcher,
                             DeflateToken **tokens)
{
    const unsigned long long range = (count < DEFLATE_KEYS) ? count : DEFLATE_KEYS;
    unsigned int key_bits = 0u;
    while ((1ULL << key_bits) < range)
    {
        key_bits += 1u;
    }
    const unsigned long long slots = 1ULL << key_bits;
    matcher->in = in;
    matcher->in_bytes = count;
    matcher->heads =
        (unsigned long long *)platform_cell_cleared((size_t)slots, sizeof(unsigned long long), KCR_BYTES_PLACE,
                                                    PLATFORM_TIER_TEMPORARY);
    matcher->previous = (unsigned long long *)platform_cell_cleared((size_t)count + 1u, sizeof(unsigned long long),
                                                                    KCR_BYTES_PLACE, PLATFORM_TIER_TEMPORARY);
    matcher->mask = slots - 1ULL;
    matcher->key_bits = (key_bits == 0u) ? 1u : key_bits;
    *tokens = (DeflateToken *)platform_cell_taken(((size_t)count + 1u) * sizeof(DeflateToken), KCR_BYTES_PLACE,
                                                  PLATFORM_TIER_TEMPORARY);
    return (matcher->heads != NULL) && (matcher->previous != NULL) && (*tokens != NULL);
}

unsigned long long kcr_bytes_encode(const unsigned char *in, unsigned long long count, unsigned char *out,
                                    unsigned long long capacity)
{
    DeflateMatcher matcher;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &matcher, .bytes = sizeof(matcher), .val = 0);
    DeflateToken *tokens = NULL;
    KcrBytesModel *const model =
        (KcrBytesModel *)platform_cell_taken(sizeof(KcrBytesModel), KCR_BYTES_PLACE, PLATFORM_TIER_TEMPORARY);
    const int taken = (model != NULL) && kcr_bytes_matched(in, count, &matcher, &tokens);
    unsigned long long length = ~0ULL;
    if (taken)
    {
        const unsigned long long token_count = (count != 0ULL) ? deflate_parse(&matcher, tokens) : 0ULL;
        kcr_bytes_model_reset(model);
        KcrRange range;
        kcr_range_start(&range, KCR_ROLE_ENCODE, out, capacity);
        unsigned int kinds = 0u;
        unsigned long long last = 0ULL;
        unsigned long long at = 0ULL;
        for (unsigned long long token = 0ULL; token < token_count; token += 1ULL)
        {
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
        }
        length = kcr_range_finish(&range);
    }
    platform_cell_released(tokens, KCR_BYTES_PLACE);
    platform_cell_released(matcher.previous, KCR_BYTES_PLACE);
    platform_cell_released(matcher.heads, KCR_BYTES_PLACE);
    platform_cell_released(model, KCR_BYTES_PLACE);
    return length;
}

int kcr_bytes_decode(const unsigned char *code, unsigned long long length, unsigned char *out, unsigned long long count)
{
    KcrBytesModel *const model =
        (KcrBytesModel *)platform_cell_taken(sizeof(KcrBytesModel), KCR_BYTES_PLACE, PLATFORM_TIER_TEMPORARY);
    if (model == NULL)
    {
        return 0;
    }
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
            const unsigned long long reach = kcr_bytes_number(&range, model->length_unary, model->length_low, 0ULL) + 2ULL;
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
    platform_cell_released(model, KCR_BYTES_PLACE);
    return ok;
}
