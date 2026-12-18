// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// deflate_tokens.c: matching, tokens and Huffman code lengths
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "deflate_internal.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

unsigned int deflate_length_code(unsigned int length)
{
    unsigned int code = DEFLATE_LENGTH_CODES - 1u;
    while (deflate_length_base[code] > length)
    {
        code -= 1u;
    }
    return code;
}

unsigned int deflate_distance_code(unsigned int distance)
{
    unsigned int code = DEFLATE_DISTANCE_CODES - 1u;
    while (deflate_distance_base[code] > distance)
    {
        code -= 1u;
    }
    return code;
}

static unsigned long long deflate_key(const DeflateMatcher *matcher, unsigned long long at)
{
    // The three bytes, high first. Each key goes to one tree, and a find checks the bytes of each node that it reads.
    // Thus the tree of a key changes no token, and the hash only spreads the keys over the trees
    const unsigned long long key =
        EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = matcher->in + at, .width = MMGR_ENDIAN_24);
    // the top `key_bits` of the low 32 bits of the key times Knuth's multiplier
    return (((key * DEFLATE_KEY_MULTIPLIER) & 0xFFFFFFFFULL) >> (32u - matcher->key_bits)) & matcher->mask;
}

// The count of the bytes at `earlier` and at `at` that agree, `limit` at most, as zstd_agree counts them. cellul.diff
// gives it, a word at a time. Its read passes its extent by a word less one byte. It reads in place up to a word short
// of the input's end. The few bytes after that go through it from copies with room after them
static unsigned long long deflate_agree(const DeflateMatcher *matcher, unsigned long long earlier,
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

// The longest match of the bytes at `at` in the window, and of the longest the nearest. The bytes at `at` then go into
// the tree of their key as its root. Its answer is a function of the input and `at` alone: the parse puts each place
// before `at` into the trees, and no other. Thus any matcher that finds the same match gives the same tokens.
//
// The tree of a key holds its places in the order of their bytes, to `limit` bytes. A parent is nearer than its
// children. The search reads the nodes from the root down, nearest first. The nearest of the longest has no nearer node
// between it and `at` in the order. It thus lies on the path, and the find takes a longer match alone.
//
// A node whose bytes agree with those at `at` to the limit goes out of the tree. The place `at` takes its links. Each
// later find reads to its own limit, which is at most this limit, and `at` is nearer. A node past the window ends the
// path, and its children are farther still
static unsigned long long deflate_tree_found(DeflateMatcher *matcher, unsigned long long at,
                                             unsigned long long *distance)
{
    const unsigned long long limit =
        ((matcher->in_bytes - at) < DEFLATE_MATCH_CEILING) ? (matcher->in_bytes - at) : DEFLATE_MATCH_CEILING;
    const unsigned long long key = deflate_key(matcher, at);
    unsigned long long candidate = matcher->heads[key];
    matcher->heads[key] = at + 1ULL;
    unsigned long long *lesser = &matcher->tree[2ULL * (at & (DEFLATE_TREE_RING - 1ULL))];
    unsigned long long *greater = lesser + 1ULL;
    // the bytes that agree with the bound on each side: each node between them agrees to the least of the two
    unsigned long long lesser_agreed = 0ULL;
    unsigned long long greater_agreed = 0ULL;
    unsigned long long best = 0ULL;
    *distance = 0ULL;
    while ((candidate != 0ULL) && ((at - (candidate - 1ULL)) <= DEFLATE_WINDOW))
    {
        const unsigned long long earlier = candidate - 1ULL;
        unsigned long long *const pair = &matcher->tree[2ULL * (earlier & (DEFLATE_TREE_RING - 1ULL))];
        const unsigned long long known = (lesser_agreed < greater_agreed) ? lesser_agreed : greater_agreed;
        const unsigned long long length = known + deflate_agree(matcher, earlier + known, at + known, limit - known);
        if (length > best)
        {
            best = length;
            *distance = at - earlier;
        }
        if (length == limit)
        {
            *lesser = pair[0];
            *greater = pair[1];
            return best;
        }
        if (matcher->in[earlier + length] < matcher->in[at + length])
        {
            *lesser = candidate;
            lesser = &pair[1];
            candidate = *lesser;
            lesser_agreed = length;
        }
        else
        {
            *greater = candidate;
            greater = &pair[0];
            candidate = *greater;
            greater_agreed = length;
        }
    }
    *lesser = 0ULL;
    *greater = 0ULL;
    return best;
}

// The match at `at` of deflate_tree_found, 0 for one shorter than the floor. A place within the floor of the end goes
// into no tree. The lazy parse asks for one place twice in turn, and the second ask reads the first answer
static unsigned long long deflate_find(DeflateMatcher *matcher, unsigned long long at, unsigned long long *distance)
{
    if (matcher->ahead == (at + 1ULL))
    {
        *distance = matcher->ahead_distance;
        return matcher->ahead_length;
    }
    *distance = 0ULL;
    if ((matcher->in_bytes - at) < DEFLATE_MATCH_FLOOR)
    {
        return 0ULL;
    }
    const unsigned long long found = deflate_tree_found(matcher, at, distance);
    const unsigned long long length = (found >= DEFLATE_MATCH_FLOOR) ? found : 0ULL;
    *distance = (length != 0ULL) ? *distance : 0ULL;
    matcher->ahead = at + 1ULL;
    matcher->ahead_length = length;
    matcher->ahead_distance = *distance;
    return length;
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

unsigned long long deflate_parse(DeflateMatcher *matcher, DeflateToken *tokens)
{
    unsigned long long at = 0ULL;
    return deflate_parse_part(matcher, &at, tokens, ~0ULL);
}

unsigned long long deflate_parse_part(DeflateMatcher *matcher, unsigned long long *place, DeflateToken *tokens,
                                      unsigned long long room)
{
    unsigned long long count = 0ULL;
    unsigned long long at = *place;
    while ((at < matcher->in_bytes) && (count < room))
    {
        unsigned long long distance = 0ULL;
        const unsigned long long length = deflate_find(matcher, at, &distance);
        if (length == 0ULL)
        {
            deflate_token(tokens, &count, 0ULL, matcher->in[at]);
            at += 1ULL;
            continue;
        }
        unsigned long long later_distance = 0ULL;
        const unsigned long long later =
            ((at + 1ULL) < matcher->in_bytes) ? deflate_find(matcher, at + 1ULL, &later_distance) : 0ULL;
        if (later > length)
        {
            deflate_token(tokens, &count, 0ULL, matcher->in[at]);
            at += 1ULL;
            continue;
        }
        deflate_token(tokens, &count, length, distance);
        // the find at `at` plus 1 put it in its tree, and each other place of the match goes in by its find
        for (unsigned long long step = 2ULL; step < length; step += 1ULL)
        {
            unsigned long long passed = 0ULL;
            (void)deflate_find(matcher, at + step, &passed);
        }
        at += length;
    }
    *place = at;
    return count;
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
