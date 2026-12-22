// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// deflate_tokens.c: matching, tokens and Huffman code lengths
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "clz/clz.h"
#include "deflate_internal.h"
#include "embed_lane.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

// the place of the highest set bit of `value`, which is above 0
static unsigned int deflate_top_bit(unsigned int value)
{
    // the count of the zeros is 0 to 63
    return 63u - (unsigned int)EMBED_CALL(clz.lead, ClzCfg, .val = value);
}

static unsigned int deflate_length_made(unsigned int length)
{
    // The codes from 8 up go four to each power of two. The two bits below the top bit pick one of the four. The
    // longest match has a code of its own
    const unsigned int over = length - (unsigned int)DEFLATE_MATCH_FLOOR;
    if (over < 8u)
    {
        return over;
    }
    if (length == DEFLATE_MATCH_CEILING)
    {
        return DEFLATE_LENGTH_CODES - 1u;
    }
    const unsigned int top = deflate_top_bit(over);
    return (4u * (top - 1u)) + ((over >> (top - 2u)) & 3u);
}

static unsigned int deflate_distance_made(unsigned int distance)
{
    // the codes from 2 up go two to each power of two, and the bit below the top bit picks one of the two
    const unsigned int over = distance - 1u;
    if (over < 2u)
    {
        return over;
    }
    const unsigned int top = deflate_top_bit(over);
    return (2u * top) + ((over >> (top - 1u)) & 1u);
}

void deflate_codes_filled(DeflateCodes *codes)
{
    for (unsigned int at = 0u; at < 256u; at += 1u)
    {
        // a code is below 30, and fits a byte
        codes->length[at] = (unsigned char)deflate_length_made(at + (unsigned int)DEFLATE_MATCH_FLOOR);
        codes->near[at] = (unsigned char)deflate_distance_made(at + 1u);
        codes->far[at] = (unsigned char)deflate_distance_made((at << 7u) + 1u);
    }
}

// the four bytes at `at`, which the input holds
EMBED_INLINE embed_u32 deflate_word(const DeflateMatcher *matcher, unsigned long long at)
{
    // the read gives 32 bits
    return (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = matcher->in + at, .width = MMGR_ENDIAN_32);
}

// the root of the key of the first three bytes of `word`
EMBED_INLINE embed_u32 *deflate_short(const DeflateMatcher *matcher, embed_u32 word)
{
    const unsigned long long spread = ((word & 0xFFFFFFu) * DEFLATE_KEY_MULTIPLIER) & 0xFFFFFFFFULL;
    return &matcher->shorts[spread >> (32u - DEFLATE_SHORT_BITS)];
}

// The place `at` put at the head of the chain of its key. The answer is the head before it, a place plus 1, or 0. One
// multiply and one shift give the key: the top bits of the low 32 bits of the word times Knuth's multiplier
EMBED_INLINE unsigned long long deflate_chained(DeflateMatcher *matcher, unsigned long long at)
{
    const embed_u32 word = deflate_word(matcher, at);
    const unsigned long long spread = (word * DEFLATE_KEY_MULTIPLIER) & 0xFFFFFFFFULL;
    embed_u32 *const head = &matcher->heads[spread >> (32u - matcher->key_bits)];
    const embed_u32 before = *head;
    matcher->chain[at & (DEFLATE_WINDOW - 1ULL)] = before;
    // DEFLATE_INPUT_CEILING bounds the input, and a place plus 1 thus fits 32 bits
    *head = (embed_u32)(at + 1ULL);
    *deflate_short(matcher, word) = (embed_u32)(at + 1ULL);
    return before;
}

// The count of deflate_agree near the end of the input, where a lane does not fit.
// cellul.diff gives it, a word at a time. Its read passes its extent by a word less one byte. It reads in place up to
// a word short of the input's end. The few bytes after that go through it from copies with room after them
static unsigned long long deflate_agree_end(const DeflateMatcher *matcher, unsigned long long earlier,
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

// The count of the bytes at `earlier` and at `at` that agree, `limit` at most, a lane at a time. The first byte that
// differs is the first set bit of the mask of the two lanes
static unsigned long long deflate_agree(const DeflateMatcher *matcher, unsigned long long earlier,
                                        unsigned long long at, unsigned long long limit)
{
    unsigned long long agreed = 0ULL;
    while ((agreed < limit) && ((matcher->in_bytes - at - agreed) >= EMBED_LANE_BYTES))
    {
        const embed_lane before = EMBED_CALL(embed_lane_load, EmbedLaneLoadCfg, matcher->in + earlier + agreed);
        const embed_lane here = EMBED_CALL(embed_lane_load, EmbedLaneLoadCfg, matcher->in + at + agreed);
        const embed_lane_mask differ =
            EMBED_CALL(embed_lane_bytes_differ, EmbedLaneBytesDifferCfg, .one = before, .other = here);
        if (differ != 0u)
        {
            const unsigned long long length =
                agreed + EMBED_CALL(embed_lane_mask_first, EmbedLaneMaskFirstCfg, .mask = differ);
            return (length < limit) ? length : limit;
        }
        agreed += EMBED_LANE_BYTES;
    }
    return (agreed < limit) ? (agreed + deflate_agree_end(matcher, earlier + agreed, at + agreed, limit - agreed))
                            : limit;
}

// The match at `at` that is longer than `floor`: of the first `places` places of its chain, the longest, and of the
// longest the nearest. A floor of 0 takes any match, one of three bytes too. The place goes into its chain.
// The answer is 0 for no such match, and for a place with no whole word before the end. The lazy parse asks for one
// place twice in turn, and the second ask reads the first answer.
//
// A longer match has the same four bytes up to the byte past the best one. One compare of those words thus
// leaves out most places. The links of a chain go down. A link that does not is from a
// place past the window, and ends the chain
static unsigned long long deflate_find(DeflateMatcher *matcher, unsigned long long at, unsigned int places,
                                       unsigned long long floor, unsigned long long *distance)
{
    if (matcher->ahead == (at + 1ULL))
    {
        *distance = matcher->ahead_distance;
        return matcher->ahead_length;
    }
    *distance = 0ULL;
    const unsigned long long rest = matcher->in_bytes - at;
    if (rest < DEFLATE_WORD_BYTES)
    {
        return 0ULL;
    }
    const unsigned long long limit = (rest < DEFLATE_MATCH_CEILING) ? rest : DEFLATE_MATCH_CEILING;
    // the place that the key of three bytes had, before this place takes its root
    const unsigned long long near = *deflate_short(matcher, deflate_word(matcher, at));
    unsigned long long candidate = deflate_chained(matcher, at);
    // a word finds a match of four bytes or more
    const unsigned long long least = (floor == 0ULL) ? DEFLATE_MATCH_FLOOR : floor;
    unsigned long long best = least;
    // the word ends at the byte past the best match, and inside the limit
    unsigned long long tail = ((best < limit) ? best : (limit - 1ULL)) - (DEFLATE_WORD_BYTES - 1ULL);
    embed_u32 word = deflate_word(matcher, at + tail);
    for (unsigned int left = places; (left != 0u) && (candidate != 0ULL) && (best < limit); left -= 1u)
    {
        const unsigned long long earlier = candidate - 1ULL;
        if ((at - earlier) > DEFLATE_WINDOW)
        {
            break;
        }
        if (deflate_word(matcher, earlier + tail) == word)
        {
            const unsigned long long length = deflate_agree(matcher, earlier, at, limit);
            if (length > best)
            {
                best = length;
                *distance = at - earlier;
                tail = ((best < limit) ? best : (limit - 1ULL)) - (DEFLATE_WORD_BYTES - 1ULL);
                word = deflate_word(matcher, at + tail);
            }
        }
        const unsigned long long link = matcher->chain[earlier & (DEFLATE_WINDOW - 1ULL)];
        candidate = (link < candidate) ? link : 0ULL;
    }
    if (best == least)
    {
        const int three = (floor == 0ULL) && (near != 0ULL) && ((at - (near - 1ULL)) <= DEFLATE_WINDOW) &&
                          (((deflate_word(matcher, near - 1ULL) ^ deflate_word(matcher, at)) & 0xFFFFFFu) == 0u);
        best = three ? DEFLATE_MATCH_FLOOR : 0ULL;
        *distance = three ? (at - (near - 1ULL)) : 0ULL;
    }
    matcher->ahead = at + 1ULL;
    matcher->ahead_length = best;
    matcher->ahead_distance = *distance;
    return matcher->ahead_length;
}

// The places from `from` whose words lie in a run of one byte that ends before `end`, put into their chain. The place
// before `from` is in it already. They all have one key, and the place before each is the place beside it. Thus
// each takes one store. The answer is the first place that is not in yet
static unsigned long long deflate_run_chained(DeflateMatcher *matcher, unsigned long long from, unsigned long long end)
{
    const unsigned long long last = end - DEFLATE_WORD_BYTES;
    if (last <= from)
    {
        return from;
    }
    // `last` alone takes the root of the key of three bytes, as the nearest place
    for (unsigned long long next = from; next < last; next += 1ULL)
    {
        // the place before `next`, plus 1. DEFLATE_INPUT_CEILING bounds the input, and it fits 32 bits
        matcher->chain[next & (DEFLATE_WINDOW - 1ULL)] = (embed_u32)next;
    }
    (void)deflate_chained(matcher, last);
    matcher->chain[last & (DEFLATE_WINDOW - 1ULL)] = (embed_u32)last;
    return last + 1ULL;
}

static void deflate_token(DeflateToken *tokens, unsigned long long *count, unsigned long long length,
                          unsigned long long value)
{
    // a match length is at max 258 and a distance at max 32768, each fits in an unsigned short
    tokens[*count].length = (unsigned short)length;
    // a literal byte or a distance of at max 32768 fits in an unsigned short
    tokens[*count].value = (unsigned short)value;
    *count += 1ULL;
}

unsigned long long deflate_parse_part(DeflateMatcher *matcher, unsigned long long *place, DeflateToken *tokens,
                                      unsigned long long room)
{
    unsigned long long count = 0ULL;
    unsigned long long at = *place;
    while ((at < matcher->in_bytes) && (count < room))
    {
        unsigned long long distance = 0ULL;
        const unsigned long long length = deflate_find(matcher, at, DEFLATE_CHAIN_CEILING, 0ULL, &distance);
        if (length == 0ULL)
        {
            deflate_token(tokens, &count, 0ULL, matcher->in[at]);
            at += 1ULL;
            continue;
        }
        const int asks = (length < DEFLATE_MATCH_LAZY) && ((at + 1ULL) < matcher->in_bytes);
        const unsigned int places =
            (length < DEFLATE_MATCH_GOOD) ? DEFLATE_CHAIN_CEILING : (DEFLATE_CHAIN_CEILING / 4u);
        unsigned long long later_distance = 0ULL;
        const unsigned long long later = asks ? deflate_find(matcher, at + 1ULL, places, length, &later_distance) : 0ULL;
        if (later != 0ULL)
        {
            deflate_token(tokens, &count, 0ULL, matcher->in[at]);
            at += 1ULL;
            continue;
        }
        deflate_token(tokens, &count, length, distance);
        // each place of the match that no find put in its chain goes in now, up to the last whole key
        const unsigned long long keyed =
            (matcher->in_bytes >= DEFLATE_WORD_BYTES) ? (matcher->in_bytes - DEFLATE_WORD_BYTES + 1ULL) : 0ULL;
        const unsigned long long end = ((at + length) < keyed) ? (at + length) : keyed;
        const unsigned long long from = at + (asks ? 2ULL : 1ULL);
        for (unsigned long long next = (distance == 1ULL) ? deflate_run_chained(matcher, from, at + length) : from;
             next < end; next += 1ULL)
        {
            (void)deflate_chained(matcher, next);
        }
        at += length;
    }
    *place = at;
    return count;
}

void deflate_primed(DeflateMatcher *matcher, unsigned long long at)
{
    for (unsigned long long next = (at > DEFLATE_WINDOW) ? (at - DEFLATE_WINDOW) : 0ULL;
         (next < at) && ((next + DEFLATE_WORD_BYTES) <= matcher->in_bytes); next += 1ULL)
    {
        (void)deflate_chained(matcher, next);
    }
}

static unsigned int deflate_count_leaves(const DeflateNode *nodes, unsigned int node, unsigned char *lengths)
{
    if (nodes[node].left == nodes[node].right)
    {
        lengths[nodes[node].leaf] += 1u;
        return 1u;
    }
    return deflate_count_leaves(nodes, nodes[node].left, lengths) +
           deflate_count_leaves(nodes, nodes[node].right, lengths);
}

int deflate_lengths(const unsigned long long *frequency, unsigned int count, unsigned int limit, unsigned char *lengths)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = lengths, .bytes = count, .val = 0);
    unsigned int used = 0u;
    unsigned int only = 0u;
    for (unsigned int symbol = 0u; symbol < count; symbol += 1u)
    {
        used += (frequency[symbol] != 0ULL) ? 1u : 0u;
        only = (frequency[symbol] != 0ULL) ? symbol : only;
    }
    if (used < 2u)
    {
        lengths[only] = 1u;
        lengths[(only == 0u) ? 1u : 0u] = 1u;
        return 1;
    }
    const unsigned int capacity = limit * 2u * used;
    // the nodes, the leaves, the list and the links end with this call: cells of the temporary tier
    DeflateNode *const nodes =
        (DeflateNode *)platform_cell_taken((unsigned long long)(sizeof(DeflateNode) * capacity),
                                           (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const leaves =
        (unsigned int *)platform_cell_taken((unsigned long long)(sizeof(unsigned int) * used),
                                            (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const list =
        (unsigned int *)platform_cell_taken((unsigned long long)(sizeof(unsigned int) * 2u * used),
                                            (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const next =
        (unsigned int *)platform_cell_taken((unsigned long long)(sizeof(unsigned int) * 2u * used),
                                            (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((nodes == NULL) || (leaves == NULL) || (list == NULL) || (next == NULL))
    {
        platform_cell_released(nodes, (unsigned int)platform_place_g_program_owner);
        platform_cell_released(leaves, (unsigned int)platform_place_g_program_owner);
        platform_cell_released(list, (unsigned int)platform_place_g_program_owner);
        platform_cell_released(next, (unsigned int)platform_place_g_program_owner);
        return 0;
    }
    unsigned int made = 0u;
    for (unsigned int symbol = 0u; symbol < count; symbol += 1u)
    {
        if (frequency[symbol] == 0ULL)
        {
            continue;
        }
        unsigned int place = made;
        while ((place > 0u) && (nodes[leaves[place - 1u]].weight > frequency[symbol]))
        {
            leaves[place] = leaves[place - 1u];
            place -= 1u;
        }
        nodes[made].weight = frequency[symbol];
        nodes[made].leaf = symbol;
        nodes[made].left = 0u;
        nodes[made].right = 0u;
        leaves[place] = made;
        made += 1u;
    }
    unsigned int listed = used;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = list, .src = leaves, .bytes = sizeof(unsigned int) * used);
    for (unsigned int level = 1u; level < limit; level += 1u)
    {
        const unsigned int packages = listed / 2u;
        const unsigned int package_first = made;
        for (unsigned int package = 0u; package < packages; package += 1u)
        {
            nodes[made].weight = nodes[list[2u * package]].weight + nodes[list[(2u * package) + 1u]].weight;
            nodes[made].leaf = 0u;
            nodes[made].left = list[2u * package];
            nodes[made].right = list[(2u * package) + 1u];
            made += 1u;
        }
        unsigned int leaf_at = 0u;
        unsigned int package_at = 0u;
        listed = 0u;
        while ((leaf_at < used) || (package_at < packages))
        {
            const int take_leaf =
                (package_at == packages) ||
                ((leaf_at < used) && (nodes[leaves[leaf_at]].weight <= nodes[package_first + package_at].weight));
            next[listed] = take_leaf ? leaves[leaf_at] : (package_first + package_at);
            leaf_at += take_leaf ? 1u : 0u;
            package_at += take_leaf ? 0u : 1u;
            listed += 1u;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = list, .src = next, .bytes = sizeof(unsigned int) * listed);
    }
    for (unsigned int item = 0u; item < ((2u * used) - 2u); item += 1u)
    {
        deflate_count_leaves(nodes, list[item], lengths);
    }
    platform_cell_released(nodes, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(leaves, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(list, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(next, (unsigned int)platform_place_g_program_owner);
    return 1;
}

void deflate_codes(const unsigned char *lengths, unsigned int count, unsigned int *codes)
{
    unsigned int per_length[DEFLATE_CODE_BITS + 1u];
    unsigned int next_code[DEFLATE_CODE_BITS + 1u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = per_length, .bytes = sizeof(per_length), .val = 0);
    for (unsigned int symbol = 0u; symbol < count; symbol += 1u)
    {
        per_length[lengths[symbol]] += 1u;
    }
    per_length[0] = 0u;
    unsigned int code = 0u;
    next_code[0] = 0u;
    for (unsigned int length = 1u; length <= DEFLATE_CODE_BITS; length += 1u)
    {
        code = (code + per_length[length - 1u]) << 1u;
        next_code[length] = code;
    }
    for (unsigned int symbol = 0u; symbol < count; symbol += 1u)
    {
        const unsigned int length = lengths[symbol];
        codes[symbol] = 0u;
        if (length == 0u)
        {
            continue;
        }
        const unsigned int canonical = next_code[length];
        next_code[length] += 1u;
        for (unsigned int bit = 0u; bit < length; bit += 1u)
        {
            codes[symbol] |= ((canonical >> bit) & 1u) << (length - 1u - bit);
        }
    }
}
