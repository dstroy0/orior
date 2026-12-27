// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_bytes.c: the code of a run of bytes, such as the side bytes of a construction set. A matcher of binary trees
// finds the matches of each place in the whole run. A priced parse then cuts the bytes into literals and matches. The
// adaptive binary range coder of kcr codes each token in contexts of the tokens before it.
//
// A decision names each token a literal or a match, in the context of the two kinds before it. A literal codes its
// eight bits down a tree, in the context of the byte before it. A match first tells whether it takes one of the four
// distances of the last matches. Three decisions then name that distance. A length or a new distance codes its bit
// length in unary. Two bits below its top bit then go in adaptive contexts, and its other bits go at even odds.
//
// The parse prices each path through a part of the run by the model as the part begins. It takes the cheapest path.
// The price of a token is the sum of the prices of its decisions, and so the parse and the coder agree on each token
#include "../../file_defs/kcr/kcr_codec.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "kcr_core.h"
#include "memoria_operor/memoria_operor.h"

#define KCR_BYTES_PLACE platform_place_g_program_owner

// the kinds of two tokens, the contexts of the kind decision and the repeat decisions
#define KCR_BYTES_KINDS 4u

// the distances of the last matches, the nearest in use first
#define KCR_BYTES_REPEATS 4u

// The kind of a token: the index of a repeat distance below KCR_BYTES_REPEATS, then a new distance, then a literal
#define KCR_BYTES_NEW KCR_BYTES_REPEATS
#define KCR_BYTES_LITERAL (KCR_BYTES_REPEATS + 1u)

// The bit lengths of a length or a distance. A distance reaches 2^16 bytes at most, and a length stays below 2^16. Thus
// each has 17 bits at most
#define KCR_BYTES_LENGTHS 18u

// the contexts of a distance: the length of its match, capped
#define KCR_BYTES_DISTANCE_CONTEXTS 4u

// The most slots of the matcher's heads. Two keys that share a slot put their places in one tree. A find checks the
// bytes of each node, and so the tokens do not change. Thus the heads stay at a bound, whatever the count of bytes
#define KCR_BYTES_KEYS (1ULL << 16u)

// the multiplier of the hash of a key: 2^32 over the golden ratio, odd
#define KCR_BYTES_KEY_MULTIPLIER 2654435761ULL

// The reach of a match. The tree is a ring of twice the reach, 1 MiB of links. Each work of the byte form of a
// crystal thus stays within the budget
#define KCR_BYTES_WINDOW (1ULL << 16u)
#define KCR_BYTES_TREE_RING (2ULL * KCR_BYTES_WINDOW)
#define KCR_BYTES_TREE_SLOTS(count_) (((count_) < KCR_BYTES_TREE_RING) ? ((count_) + 1ULL) : KCR_BYTES_TREE_RING)

// the shortest repeat, and the shortest new match: the bytes of a key
#define KCR_BYTES_FLOOR 2ULL
#define KCR_BYTES_KEY_FLOOR 3ULL

// A match of this length or more ends the priced part, and the coder takes it as it is. A find compares the bytes of
// a node to this length, and the parse then reads the longest match to KCR_BYTES_CEILING
#define KCR_BYTES_NICE 256ULL
#define KCR_BYTES_CEILING 65535ULL

// the most nodes of a tree that one find reads
#define KCR_BYTES_DEPTH 48u

// the places of one priced part, and its nodes, which reach past its last place by a match shorter than KCR_BYTES_NICE
#define KCR_BYTES_SPAN 4096ULL
#define KCR_BYTES_NODES (KCR_BYTES_SPAN + KCR_BYTES_NICE)

// the price of a decision at even odds, in sixteenths of a bit
#define KCR_BYTES_EVEN_PRICE 16u

// the price of a node that no path reaches
#define KCR_BYTES_UNREACHED 0xFFFFFFFFu

typedef struct
{
    KcrProb match[KCR_BYTES_KINDS];
    KcrProb repeat[KCR_BYTES_KINDS];
    KcrProb repeat_first[KCR_BYTES_KINDS];
    KcrProb repeat_second[KCR_BYTES_KINDS];
    KcrProb repeat_third[KCR_BYTES_KINDS];
    KcrProb literal[256][256];
    KcrProb length_unary[KCR_BYTES_LENGTHS];
    KcrProb length_low[KCR_BYTES_LENGTHS][4];
    KcrProb distance_unary[KCR_BYTES_DISTANCE_CONTEXTS][KCR_BYTES_LENGTHS];
    KcrProb distance_low[KCR_BYTES_LENGTHS][4];
} KcrBytesModel;

// The state that the tokens before a place leave: the kinds of the last two, and the repeat distances, 0 for none
typedef struct
{
    unsigned int kinds;
    unsigned int repeats[KCR_BYTES_REPEATS];
} KcrBytesState;

// one token: its length, 1 for a literal, its kind and the distance of a match
typedef struct
{
    unsigned int length;
    unsigned int kind;
    unsigned int distance;
} KcrBytesToken;

// A place of a priced part: the price of the cheapest path to it, the last token of that path and the state after it
typedef struct
{
    unsigned int price;
    KcrBytesToken token;
    KcrBytesState state;
} KcrBytesNode;

// The matcher of one input. `heads` holds the root of the tree of each key, a place plus 1, and 0 for no root. `tree`
// holds two links of each slot (KCR_BYTES_TREE_SLOTS): the lesser first, then the greater. `found` is the place plus 1
// of the last find, and the pairs hold its matches, each longer than the one before it
typedef struct
{
    const unsigned char *in;
    unsigned long long in_bytes;
    unsigned int *heads;
    unsigned int *tree;
    unsigned long long mask;
    unsigned int key_bits;
    unsigned long long found;
    unsigned int pairs;
    unsigned int lengths[KCR_BYTES_NICE];
    unsigned int distances[KCR_BYTES_NICE];
} KcrBytesMatcher;

// The price of a decision at each chance of the coded bit, in 256 steps of KCR_PROB_ONE. Each entry is -log2 of the
// chance at the middle of its step, in sixteenths of a bit
static const unsigned char kcr_bytes_prices[256] = {
    144u, 119u, 107u, 99u, 93u, 89u, 85u, 81u, 79u, 76u, 74u, 72u, 70u, 68u, 66u, 65u, 63u, 62u, 61u, 59u, 58u, 57u,
    56u,  55u,  54u,  53u, 52u, 51u, 51u, 50u, 49u, 48u, 48u, 47u, 46u, 46u, 45u, 44u, 44u, 43u, 43u, 42u, 41u, 41u,
    40u,  40u,  39u,  39u, 38u, 38u, 37u, 37u, 37u, 36u, 36u, 35u, 35u, 34u, 34u, 34u, 33u, 33u, 33u, 32u, 32u, 31u,
    31u,  31u,  30u,  30u, 30u, 29u, 29u, 29u, 28u, 28u, 28u, 28u, 27u, 27u, 27u, 26u, 26u, 26u, 26u, 25u, 25u, 25u,
    25u,  24u,  24u,  24u, 23u, 23u, 23u, 23u, 23u, 22u, 22u, 22u, 22u, 21u, 21u, 21u, 21u, 20u, 20u, 20u, 20u, 20u,
    19u,  19u,  19u,  19u, 19u, 18u, 18u, 18u, 18u, 18u, 17u, 17u, 17u, 17u, 17u, 16u, 16u, 16u, 16u, 16u, 16u, 15u,
    15u,  15u,  15u,  15u, 15u, 14u, 14u, 14u, 14u, 14u, 14u, 13u, 13u, 13u, 13u, 13u, 13u, 12u, 12u, 12u, 12u, 12u,
    12u,  12u,  11u,  11u, 11u, 11u, 11u, 11u, 10u, 10u, 10u, 10u, 10u, 10u, 10u, 10u, 9u,  9u,  9u,  9u,  9u,  9u,
    9u,   8u,   8u,   8u,  8u,  8u,  8u,  8u,  8u,  7u,  7u,  7u,  7u,  7u,  7u,  7u,  7u,  6u,  6u,  6u,  6u,  6u,
    6u,   6u,   6u,   6u,  5u,  5u,  5u,  5u,  5u,  5u,  5u,  5u,  5u,  4u,  4u,  4u,  4u,  4u,  4u,  4u,  4u,  4u,
    3u,   3u,   3u,   3u,  3u,  3u,  3u,  3u,  3u,  3u,  2u,  2u,  2u,  2u,  2u,  2u,  2u,  2u,  2u,  2u,  1u,  1u,
    1u,   1u,   1u,   1u,  1u,  1u,  1u,  1u,  1u,  0u,  0u,  0u,  0u,  0u};

static void kcr_bytes_model_reset(KcrBytesModel *model)
{
    // Explicit cast reads the model as one run of probabilities, since it holds nothing else
    kcr_probs_reset((KcrProb *)model, EMBED_SIZEOF(*model) / EMBED_SIZEOF(KcrProb));
}

// the price of `bit` by `prob`, in sixteenths of a bit
static unsigned int kcr_bytes_bit_price(const KcrProb *prob, unsigned int bit)
{
    const unsigned int zero = kcr_prob_zero(prob);
    const unsigned int chance = (bit == 0u) ? zero : (KCR_PROB_ONE - zero);
    return kcr_bytes_prices[chance >> 8u];
}

// the bits of `value` up to its top bit set, 0 for 0
static unsigned int kcr_bytes_bit_length(unsigned long long value)
{
    unsigned int length = 0u;
    for (unsigned long long rest = value; rest != 0ULL; rest >>= 1u)
    {
        length += 1u;
    }
    return length;
}

// One number of 1 or more: its bit length in unary by `unary`, then two bits below the top in `low`, then the rest at
// even odds. An encode codes `value`, and a decode ignores it. The answer is the number
static unsigned long long kcr_bytes_number(KcrRange *range, KcrProb *unary, KcrProb (*low)[4], unsigned long long value)
{
    const unsigned int length_in = kcr_bytes_bit_length(value);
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

// the price of the code of `value` by kcr_bytes_number
static unsigned int kcr_bytes_number_price(const KcrProb *unary, const KcrProb (*low)[4], unsigned long long value)
{
    const unsigned int length_in = kcr_bytes_bit_length(value);
    unsigned int price = 0u;
    unsigned int length = 1u;
    while (length < (KCR_BYTES_LENGTHS - 1u))
    {
        const unsigned int more = (length_in > length) ? 1u : 0u;
        price += kcr_bytes_bit_price(&unary[length], more);
        if (more == 0u)
        {
            break;
        }
        length += 1u;
    }
    unsigned int node = 1u;
    for (unsigned int bit = length - 1u; bit > 0u; bit -= 1u)
    {
        const unsigned int bit_in = (unsigned int)((value >> (bit - 1u)) & 1ULL);
        if ((length - 1u - bit) < 2u)
        {
            price += kcr_bytes_bit_price(&low[length][node], bit_in);
            node = (node << 1) | bit_in;
        }
        else
        {
            price += KCR_BYTES_EVEN_PRICE;
        }
    }
    return price;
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

// the price of the code of `byte` by kcr_bytes_literal
static unsigned int kcr_bytes_literal_price(const KcrBytesModel *model, unsigned int before, unsigned int byte)
{
    unsigned int price = 0u;
    unsigned int node = 1u;
    for (unsigned int bit = 8u; bit > 0u; bit -= 1u)
    {
        const unsigned int bit_in = (byte >> (bit - 1u)) & 1u;
        price += kcr_bytes_bit_price(&model->literal[before][node], bit_in);
        node = (node << 1) | bit_in;
    }
    return price;
}

// The index of a repeat distance: first whether it is the first, then the second, then the third or the fourth. An
// encode codes `index`, and a decode ignores it. The answer is the index
static unsigned int kcr_bytes_repeat_index(KcrRange *range, KcrBytesModel *model, unsigned int kinds,
                                           unsigned int index)
{
    if (kcr_range_bit(range, &model->repeat_first[kinds], (index != 0u) ? 1u : 0u) == 0u)
    {
        return 0u;
    }
    if (kcr_range_bit(range, &model->repeat_second[kinds], (index > 1u) ? 1u : 0u) == 0u)
    {
        return 1u;
    }
    return 2u + kcr_range_bit(range, &model->repeat_third[kinds], (index > 2u) ? 1u : 0u);
}

// the price of the code of `index` by kcr_bytes_repeat_index
static unsigned int kcr_bytes_repeat_price(const KcrBytesModel *model, unsigned int kinds, unsigned int index)
{
    const unsigned int first = kcr_bytes_bit_price(&model->repeat_first[kinds], (index != 0u) ? 1u : 0u);
    if (index == 0u)
    {
        return first;
    }
    const unsigned int second = kcr_bytes_bit_price(&model->repeat_second[kinds], (index > 1u) ? 1u : 0u);
    if (index == 1u)
    {
        return first + second;
    }
    return first + second + kcr_bytes_bit_price(&model->repeat_third[kinds], (index > 2u) ? 1u : 0u);
}

// the context of a new distance by the length of its match, 3 or more
static unsigned int kcr_bytes_distance_context(unsigned long long length)
{
    // Explicit cast: the length lies from 3 to 5 on this side, and so the context fits
    return (length < 6ULL) ? (unsigned int)(length - 3ULL) : (KCR_BYTES_DISTANCE_CONTEXTS - 1u);
}

// The state after a token of `kind` at `distance`. A repeat moves its distance to the front, and a new distance goes
// to the front and pushes the last one out
static void kcr_bytes_moved(KcrBytesState *state, unsigned int kind, unsigned int distance)
{
    const unsigned int match = (kind != KCR_BYTES_LITERAL) ? 1u : 0u;
    state->kinds = ((state->kinds << 1) | match) & (KCR_BYTES_KINDS - 1u);
    if (match == 0u)
    {
        return;
    }
    const unsigned int from = (kind == KCR_BYTES_NEW) ? (KCR_BYTES_REPEATS - 1u) : kind;
    for (unsigned int slot = from; slot > 0u; slot -= 1u)
    {
        state->repeats[slot] = state->repeats[slot - 1u];
    }
    state->repeats[0] = distance;
}

// The code of one token at `at` in the state that the tokens before it leave. The state then moves past the token
static void kcr_bytes_token_coded(KcrRange *range, KcrBytesModel *model, KcrBytesState *state, unsigned int before,
                                  unsigned int byte, const KcrBytesToken *token)
{
    const unsigned int match = (token->kind != KCR_BYTES_LITERAL) ? 1u : 0u;
    (void)kcr_range_bit(range, &model->match[state->kinds], match);
    if (match == 0u)
    {
        (void)kcr_bytes_literal(range, model, before, byte);
    }
    else
    {
        const unsigned int repeat = (token->kind != KCR_BYTES_NEW) ? 1u : 0u;
        (void)kcr_range_bit(range, &model->repeat[state->kinds], repeat);
        if (repeat != 0u)
        {
            (void)kcr_bytes_repeat_index(range, model, state->kinds, token->kind);
        }
        (void)kcr_bytes_number(range, model->length_unary, model->length_low, token->length - 1ULL);
        if (repeat == 0u)
        {
            (void)kcr_bytes_number(range, model->distance_unary[kcr_bytes_distance_context(token->length)],
                                   model->distance_low, token->distance);
        }
    }
    kcr_bytes_moved(state, token->kind, token->distance);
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
    return KCR_BYTES_ROUNDED(EMBED_SIZEOF(KcrBytesModel)) + KCR_BYTES_ROUNDED(slots * EMBED_SIZEOF(unsigned int)) +
           KCR_BYTES_ROUNDED(2ULL * KCR_BYTES_TREE_SLOTS(count) * EMBED_SIZEOF(unsigned int)) +
           KCR_BYTES_ROUNDED(KCR_BYTES_NODES * EMBED_SIZEOF(KcrBytesNode)) +
           KCR_BYTES_ROUNDED(KCR_BYTES_SPAN * EMBED_SIZEOF(KcrBytesToken));
}

static unsigned long long kcr_bytes_key(const KcrBytesMatcher *matcher, unsigned long long at)
{
    // The three bytes, high first. Each key goes to one tree, and a find checks the bytes of each node that it reads.
    // Thus the tree of a key changes no token, and the hash only spreads the keys over the trees
    const unsigned long long key =
        EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = matcher->in + at, .width = MMGR_ENDIAN_24);
    // the top `key_bits` of the low 32 bits of the key times Knuth's multiplier
    return (((key * KCR_BYTES_KEY_MULTIPLIER) & 0xFFFFFFFFULL) >> (32u - matcher->key_bits)) & matcher->mask;
}

// The count of the bytes at `earlier` and at `at` that agree, `limit` at most. cellul.diff gives it, a word at a time.
// Its read passes its extent by a word less one byte. It reads in place up to a word short of the input's end. The few
// bytes after that go through it from copies with room after them
static unsigned long long kcr_bytes_agree(const KcrBytesMatcher *matcher, unsigned long long earlier,
                                          unsigned long long at, unsigned long long limit)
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

// The matches of the bytes at `at` in the window, each longer than the one before it and the nearest of its length.
// The bytes at `at` then go into the tree of their key as its root. The tree of a key holds its places in the order of
// their bytes, to KCR_BYTES_NICE bytes. A parent is nearer than its children. The search reads the nodes from the root
// down, nearest first, KCR_BYTES_DEPTH nodes at most.
//
// A node whose bytes agree with those at `at` to the limit goes out of the tree. The place `at` takes its links. A
// node past the window ends the path, and its children are farther still. A search that reads its last node cuts the
// path below `at` there. Thus the tree stays in order, and the nodes below the cut fall out of it
static void kcr_bytes_found(KcrBytesMatcher *matcher, unsigned long long at)
{
    matcher->pairs = 0u;
    matcher->found = at + 1ULL;
    if ((matcher->in_bytes - at) < KCR_BYTES_KEY_FLOOR)
    {
        return;
    }
    const unsigned long long limit =
        ((matcher->in_bytes - at) < KCR_BYTES_NICE) ? (matcher->in_bytes - at) : KCR_BYTES_NICE;
    const unsigned long long key = kcr_bytes_key(matcher, at);
    unsigned long long candidate = matcher->heads[key];
    // Explicit cast: a place plus 1 fits in an unsigned int, as kcr_bytes_encode_in holds the count below 2^32 - 1
    matcher->heads[key] = (unsigned int)(at + 1ULL);
    unsigned int *lesser = &matcher->tree[2ULL * (at & (KCR_BYTES_TREE_RING - 1ULL))];
    unsigned int *greater = lesser + 1;
    // the bytes that agree with the bound on each side: each node between them agrees to the least of the two
    unsigned long long lesser_agreed = 0ULL;
    unsigned long long greater_agreed = 0ULL;
    unsigned long long best = KCR_BYTES_KEY_FLOOR - 1ULL;
    unsigned int depth = KCR_BYTES_DEPTH;
    while ((candidate != 0ULL) && ((at - (candidate - 1ULL)) <= KCR_BYTES_WINDOW) && (depth != 0u))
    {
        depth -= 1u;
        const unsigned long long earlier = candidate - 1ULL;
        unsigned int *const pair = &matcher->tree[2ULL * (earlier & (KCR_BYTES_TREE_RING - 1ULL))];
        const unsigned long long known = (lesser_agreed < greater_agreed) ? lesser_agreed : greater_agreed;
        const unsigned long long length = known + kcr_bytes_agree(matcher, earlier + known, at + known, limit - known);
        if (length > best)
        {
            best = length;
            // Explicit casts: a length is KCR_BYTES_NICE at most, and a distance is within the window
            matcher->lengths[matcher->pairs] = (unsigned int)length;
            matcher->distances[matcher->pairs] = (unsigned int)(at - earlier);
            matcher->pairs += 1u;
        }
        if (length == limit)
        {
            *lesser = pair[0];
            *greater = pair[1];
            return;
        }
        // Explicit cast: a link is a place plus 1, which kcr_bytes_encode_in holds below 2^32
        if (matcher->in[earlier + length] < matcher->in[at + length])
        {
            *lesser = (unsigned int)candidate;
            lesser = &pair[1];
            candidate = *lesser;
            lesser_agreed = length;
        }
        else
        {
            *greater = (unsigned int)candidate;
            greater = &pair[0];
            candidate = *greater;
            greater_agreed = length;
        }
    }
    *lesser = 0u;
    *greater = 0u;
}

// The matcher of `count` bytes at `in` over the caller's `work`: the model first, then the heads, the tree, the nodes
// and the tokens of one part. The heads go to 0. A find writes the links of each node before any find reads them, and
// so the tree stays as it lies
static void kcr_bytes_matched(const unsigned char *in, unsigned long long count, unsigned char *work,
                              KcrBytesMatcher *matcher, KcrBytesNode **nodes, KcrBytesToken **tokens)
{
    const unsigned int key_bits = kcr_bytes_key_bits(count);
    const unsigned long long slots = 1ULL << key_bits;
    unsigned char *const heads = work + KCR_BYTES_ROUNDED(EMBED_SIZEOF(KcrBytesModel));
    unsigned char *const tree = heads + KCR_BYTES_ROUNDED(slots * EMBED_SIZEOF(unsigned int));
    unsigned char *const node_part =
        tree + KCR_BYTES_ROUNDED(2ULL * KCR_BYTES_TREE_SLOTS(count) * EMBED_SIZEOF(unsigned int));
    unsigned char *const token_part = node_part + KCR_BYTES_ROUNDED(KCR_BYTES_NODES * EMBED_SIZEOF(KcrBytesNode));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = heads, .bytes = (embed_word)(slots * EMBED_SIZEOF(unsigned int)),
               .val = 0);
    matcher->in = in;
    matcher->in_bytes = count;
    // Explicit cast reads each part of the work, at a boundary of 16, as the array that it holds
    matcher->heads = (unsigned int *)(void *)heads;
    matcher->tree = (unsigned int *)(void *)tree;
    matcher->mask = slots - 1ULL;
    matcher->key_bits = (key_bits == 0u) ? 1u : key_bits;
    matcher->found = 0ULL;
    matcher->pairs = 0u;
    *nodes = (KcrBytesNode *)(void *)node_part;
    *tokens = (KcrBytesToken *)(void *)token_part;
}

// One priced part: what the parse reads, and the nodes of its places. The prices of the lengths come from the model at
// the place `priced`, and a part that begins KCR_BYTES_SPAN places past it prices them again
typedef struct
{
    KcrBytesMatcher *matcher;
    const KcrBytesModel *model;
    KcrBytesNode *nodes;
    unsigned long long farthest;
    unsigned long long priced;
    unsigned int length_prices[KCR_BYTES_NICE];
} KcrBytesParse;

// A path to the node `place` at `price` by `token`, which it takes where no path to the node is cheaper. The nodes
// past the farthest that a path reached take no path until this call
static void kcr_bytes_relaxed(KcrBytesParse *parse, unsigned long long place, unsigned int price,
                              unsigned long long length, unsigned int kind, unsigned int distance)
{
    while (parse->farthest < place)
    {
        parse->farthest += 1ULL;
        parse->nodes[parse->farthest].price = KCR_BYTES_UNREACHED;
    }
    KcrBytesNode *const node = &parse->nodes[place];
    if (price < node->price)
    {
        node->price = price;
        // Explicit cast: a length below KCR_BYTES_NICE fits in an unsigned int
        node->token.length = (unsigned int)length;
        node->token.kind = kind;
        node->token.distance = distance;
    }
}

// the length of the longest match of the bytes at `at` at `distance`, past KCR_BYTES_NICE to KCR_BYTES_CEILING
static unsigned long long kcr_bytes_longest(const KcrBytesMatcher *matcher, unsigned long long at,
                                            unsigned long long distance)
{
    const unsigned long long left = matcher->in_bytes - at;
    const unsigned long long limit = (left < KCR_BYTES_CEILING) ? left : KCR_BYTES_CEILING;
    return KCR_BYTES_NICE +
           kcr_bytes_agree(matcher, at - distance + KCR_BYTES_NICE, at + KCR_BYTES_NICE, limit - KCR_BYTES_NICE);
}

// The paths from the node `step` of a part at `at`: a literal, a repeat of each distance of its state, and each new
// match. A token of KCR_BYTES_NICE bytes or more goes to `taken` as the longest of them, and takes no node
static void kcr_bytes_paths(KcrBytesParse *parse, unsigned long long at, unsigned long long step, KcrBytesToken *taken)
{
    const KcrBytesMatcher *const matcher = parse->matcher;
    const KcrBytesModel *const model = parse->model;
    const KcrBytesNode *const node = &parse->nodes[step];
    const unsigned long long here = at + step;
    const unsigned int kinds = node->state.kinds;
    const unsigned int before = (here != 0ULL) ? matcher->in[here - 1ULL] : 0u;
    kcr_bytes_relaxed(parse, step + 1ULL,
                      node->price + kcr_bytes_bit_price(&model->match[kinds], 0u) +
                          kcr_bytes_literal_price(model, before, matcher->in[here]),
                      1ULL, KCR_BYTES_LITERAL, 0u);
    const unsigned long long left = matcher->in_bytes - here;
    const unsigned long long limit = (left < KCR_BYTES_NICE) ? left : KCR_BYTES_NICE;
    const unsigned int match_price = node->price + kcr_bytes_bit_price(&model->match[kinds], 1u);
    const unsigned int repeat_price = match_price + kcr_bytes_bit_price(&model->repeat[kinds], 1u);
    for (unsigned int index = 0u; (index < KCR_BYTES_REPEATS) && (limit >= KCR_BYTES_FLOOR); index += 1u)
    {
        const unsigned long long distance = node->state.repeats[index];
        // A repeat whose first two bytes differ gives no match, and the compare of the rest then does not run
        const int opens = (distance != 0ULL) && (distance <= here) &&
                          (matcher->in[here - distance] == matcher->in[here]) &&
                          (matcher->in[here - distance + 1ULL] == matcher->in[here + 1ULL]);
        const unsigned long long length = opens ? kcr_bytes_agree(matcher, here - distance, here, limit) : 0ULL;
        if (length == KCR_BYTES_NICE)
        {
            const unsigned long long longest = kcr_bytes_longest(matcher, here, distance);
            if (longest > taken->length)
            {
                // Explicit casts: a length and a distance of the window each fit in an unsigned int
                *taken = (KcrBytesToken){(unsigned int)longest, index, (unsigned int)distance};
            }
            continue;
        }
        const unsigned int index_price = repeat_price + kcr_bytes_repeat_price(model, kinds, index);
        for (unsigned long long reach = KCR_BYTES_FLOOR; reach <= length; reach += 1ULL)
        {
            // Explicit cast: the distance of a state is within the window
            kcr_bytes_relaxed(parse, step + reach, index_price + parse->length_prices[reach], reach, index,
                              (unsigned int)distance);
        }
    }
    const unsigned int new_price = match_price + kcr_bytes_bit_price(&model->repeat[kinds], 0u);
    unsigned long long reach = KCR_BYTES_KEY_FLOOR;
    for (unsigned int pair = 0u; pair < matcher->pairs; pair += 1u)
    {
        const unsigned long long length = matcher->lengths[pair];
        const unsigned int distance = matcher->distances[pair];
        if (length == KCR_BYTES_NICE)
        {
            const unsigned long long longest = kcr_bytes_longest(matcher, here, distance);
            if (longest > taken->length)
            {
                // Explicit cast: a length below 2^16 fits in an unsigned int
                *taken = (KcrBytesToken){(unsigned int)longest, KCR_BYTES_NEW, distance};
            }
            continue;
        }
        // each length below 6 has a context of its own, and the longer lengths share the last
        const unsigned int last = KCR_BYTES_DISTANCE_CONTEXTS - 1u;
        for (; (reach <= length) && (kcr_bytes_distance_context(reach) != last); reach += 1ULL)
        {
            const unsigned int price =
                new_price + kcr_bytes_number_price(model->distance_unary[kcr_bytes_distance_context(reach)],
                                                   model->distance_low, distance);
            kcr_bytes_relaxed(parse, step + reach, price + parse->length_prices[reach], reach, KCR_BYTES_NEW, distance);
        }
        const unsigned int long_price =
            (reach <= length)
                ? (new_price + kcr_bytes_number_price(model->distance_unary[last], model->distance_low, distance))
                : 0u;
        for (; reach <= length; reach += 1ULL)
        {
            kcr_bytes_relaxed(parse, step + reach, long_price + parse->length_prices[reach], reach, KCR_BYTES_NEW,
                              distance);
        }
    }
}

// The tokens of one priced part from `at` in `state`, into `tokens`. The answer is their count. The part ends where
// every path meets, at KCR_BYTES_SPAN places, at the end of the input, or before a match of KCR_BYTES_NICE bytes. A
// part that begins at such a match is that match alone
static unsigned long long kcr_bytes_part_parsed(KcrBytesParse *parse, unsigned long long at, const KcrBytesState *state,
                                                KcrBytesToken *tokens)
{
    KcrBytesMatcher *const matcher = parse->matcher;
    const KcrBytesModel *const model = parse->model;
    KcrBytesNode *const nodes = parse->nodes;
    if ((at == 0ULL) || (at >= (parse->priced + KCR_BYTES_SPAN)))
    {
        parse->priced = at;
        for (unsigned long long reach = KCR_BYTES_FLOOR; reach < KCR_BYTES_NICE; reach += 1ULL)
        {
            parse->length_prices[reach] = kcr_bytes_number_price(model->length_unary, model->length_low, reach - 1ULL);
        }
    }
    nodes[0].price = 0u;
    nodes[0].state = *state;
    parse->farthest = 0ULL;
    unsigned long long end = 0ULL;
    for (unsigned long long step = 0ULL;; step += 1ULL)
    {
        const unsigned long long here = at + step;
        if ((step != 0ULL) && ((step == parse->farthest) || (step >= KCR_BYTES_SPAN) || (here == matcher->in_bytes)))
        {
            end = step;
            break;
        }
        if (step != 0ULL)
        {
            KcrBytesNode *const node = &nodes[step];
            node->state = nodes[step - node->token.length].state;
            kcr_bytes_moved(&node->state, node->token.kind, node->token.distance);
        }
        if (matcher->found != (here + 1ULL))
        {
            kcr_bytes_found(matcher, here);
        }
        KcrBytesToken taken = {0u, 0u, 0u};
        kcr_bytes_paths(parse, at, step, &taken);
        if ((taken.length != 0u) && (step == 0ULL))
        {
            tokens[0] = taken;
            return 1ULL;
        }
        if (taken.length != 0u)
        {
            end = step;
            break;
        }
    }
    unsigned long long count = 0ULL;
    for (unsigned long long place = end; place != 0ULL; place -= nodes[place].token.length)
    {
        count += 1ULL;
    }
    unsigned long long slot = count;
    for (unsigned long long place = end; place != 0ULL; place -= nodes[place].token.length)
    {
        slot -= 1ULL;
        tokens[slot] = nodes[place].token;
    }
    return count;
}

unsigned long long kcr_bytes_encode(const unsigned char *in, unsigned long long count, unsigned char *out,
                                    unsigned long long capacity)
{
    unsigned char *const work = (unsigned char *)platform_cell_taken((embed_word)kcr_bytes_work_bytes(count),
                                                                     KCR_BYTES_PLACE, PLATFORM_TIER_TEMPORARY);
    const unsigned long long length =
        (work != EMBED_NULL) ? kcr_bytes_encode_in(in, count, out, capacity, work) : ~0ULL;
    platform_cell_released(work, KCR_BYTES_PLACE);
    return length;
}

unsigned long long kcr_bytes_encode_in(const unsigned char *in, unsigned long long count, unsigned char *out,
                                       unsigned long long capacity, unsigned char *work)
{
    // a link holds a place plus 1 in an unsigned int
    if (count >= 0xFFFFFFFFULL)
    {
        return ~0ULL;
    }
    KcrBytesMatcher matcher;
    KcrBytesNode *nodes = EMBED_NULL;
    KcrBytesToken *tokens = EMBED_NULL;
    kcr_bytes_matched(in, count, work, &matcher, &nodes, &tokens);
    // Explicit cast reads the first part of the work as the model
    KcrBytesModel *const model = (KcrBytesModel *)(void *)work;
    kcr_bytes_model_reset(model);
    KcrBytesParse parse = {&matcher, model, nodes, 0ULL, 0ULL, {0u}};
    KcrRange range;
    kcr_range_start(&range, KCR_ROLE_ENCODE, out, capacity);
    KcrBytesState state = {0u, {0u, 0u, 0u, 0u}};
    unsigned long long at = 0ULL;
    // The parse prices each part by the model as the part begins, and the coder then codes its tokens
    while (at < count)
    {
        const unsigned long long token_count = kcr_bytes_part_parsed(&parse, at, &state, tokens);
        for (unsigned long long token = 0ULL; token < token_count; token += 1ULL)
        {
            const unsigned int before = (at != 0ULL) ? in[at - 1ULL] : 0u;
            kcr_bytes_token_coded(&range, model, &state, before, in[at], &tokens[token]);
            at += tokens[token].length;
        }
        // the places within a match that the parse took whole go into the trees
        for (unsigned long long place = matcher.found; place < at; place += 1ULL)
        {
            kcr_bytes_found(&matcher, place);
        }
    }
    return kcr_range_finish(&range);
}

int kcr_bytes_decode(const unsigned char *code, unsigned long long length, unsigned char *out, unsigned long long count)
{
    // the decode reads the model alone, the first part of the work
    unsigned char *const work = (unsigned char *)platform_cell_taken(KCR_BYTES_ROUNDED(EMBED_SIZEOF(KcrBytesModel)),
                                                                     KCR_BYTES_PLACE, PLATFORM_TIER_TEMPORARY);
    const int ok = (work != EMBED_NULL) && kcr_bytes_decode_in(code, length, out, count, work);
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
    KcrBytesState state = {0u, {0u, 0u, 0u, 0u}};
    unsigned long long at = 0ULL;
    int ok = 1;
    while (ok && (at < count))
    {
        const unsigned int match = kcr_range_bit(&range, &model->match[state.kinds], 0u);
        if (match == 0u)
        {
            const unsigned int before = (at != 0ULL) ? out[at - 1ULL] : 0u;
            out[at] = (unsigned char)kcr_bytes_literal(&range, model, before, 0u);
            kcr_bytes_moved(&state, KCR_BYTES_LITERAL, 0u);
            at += 1ULL;
            continue;
        }
        const unsigned int repeat = kcr_range_bit(&range, &model->repeat[state.kinds], 0u);
        const unsigned int kind =
            (repeat != 0u) ? kcr_bytes_repeat_index(&range, model, state.kinds, 0u) : KCR_BYTES_NEW;
        const unsigned long long reach = kcr_bytes_number(&range, model->length_unary, model->length_low, 0ULL) + 1ULL;
        ok = (repeat != 0u) || (reach >= KCR_BYTES_KEY_FLOOR);
        const unsigned long long distance =
            (repeat != 0u) ? state.repeats[kind]
                           : (ok ? kcr_bytes_number(&range, model->distance_unary[kcr_bytes_distance_context(reach)],
                                                    model->distance_low, 0ULL)
                                 : 0ULL);
        ok = ok && (distance != 0ULL) && (distance <= at) && (distance <= KCR_BYTES_WINDOW) && (reach <= (count - at));
        if (ok && (distance >= reach))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &out[at], .src = &out[at - distance], .bytes = (embed_word)reach);
        }
        else if (ok)
        {
            // a match that overlaps itself reads each byte that it wrote a distance before
            for (unsigned long long step = 0ULL; step < reach; step += 1ULL)
            {
                out[at + step] = out[at + step - distance];
            }
        }
        // Explicit cast: a distance within the window fits in an unsigned int
        kcr_bytes_moved(&state, kind, (unsigned int)distance);
        at += ok ? reach : 0ULL;
    }
    return ok;
}
