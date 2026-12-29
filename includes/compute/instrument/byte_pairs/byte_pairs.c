// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// byte_pairs.c: the counts of the cells, and the sums over them
#include "byte_pairs.h"
#include "base/arith/arith.h"
#include "memoria_operor/memoria_operor.h"

void byte_pairs_cleared(BytePairs *pairs)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = pairs, .bytes = EMBED_SIZEOF(BytePairs), .val = 0u);
}

void byte_pairs_added(BytePairs *pairs, const unsigned char *bytes, unsigned int length)
{
    for (unsigned int at = 1u; at < length; at += 1u)
    {
        pairs->counts[((unsigned int)bytes[at - 1u] << 8u) | bytes[at]] += 1u;
    }
    pairs->total += (length > 1u) ? (length - 1u) : 0u;
}

unsigned int byte_pairs_support(const BytePairs *pairs)
{
    unsigned int held = 0u;
    for (unsigned int cell = 0u; cell < BYTE_PAIRS_CELLS; cell += 1u)
    {
        held += (pairs->counts[cell] != 0u) ? 1u : 0u;
    }
    return held;
}

double byte_pairs_entropy(const BytePairs *pairs)
{
    double bits = 0.0;
    for (unsigned int cell = 0u; cell < BYTE_PAIRS_CELLS; cell += 1u)
    {
        if (pairs->counts[cell] != 0u)
        {
            const double share = (double)pairs->counts[cell] / (double)pairs->total;
            bits -= share * arith_log2(share);
        }
    }
    return bits;
}

double byte_pairs_distance(const BytePairs *one, const BytePairs *other)
{
    const double first = (one->total != 0ULL) ? (double)one->total : 1.0;
    const double second = (other->total != 0ULL) ? (double)other->total : 1.0;
    double apart = 0.0;
    for (unsigned int cell = 0u; cell < BYTE_PAIRS_CELLS; cell += 1u)
    {
        apart += arith_abs(((double)one->counts[cell] / first) - ((double)other->counts[cell] / second));
    }
    return apart / 2.0;
}

double byte_pairs_surprise(const BytePairs *reference, const unsigned char *bytes, unsigned int length)
{
    const double whole = (double)reference->total + (double)BYTE_PAIRS_CELLS;
    double bits = 0.0;
    for (unsigned int at = 1u; at < length; at += 1u)
    {
        const unsigned int cell = ((unsigned int)bytes[at - 1u] << 8u) | bytes[at];
        bits -= arith_log2(((double)reference->counts[cell] + 1.0) / whole);
    }
    return (length > 1u) ? (bits / (double)(length - 1u)) : 0.0;
}

static unsigned int pairs_held(const BytePairsText *texts, unsigned int count)
{
    unsigned int held = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        held += (texts[at].length != 0u) ? 1u : 0u;
    }
    return held;
}

double byte_pairs_self(const BytePairsText *texts, unsigned int count, BytePairs halves[2])
{
    const unsigned int held = pairs_held(texts, count);
    unsigned int seen = 0u;
    byte_pairs_cleared(&halves[0]);
    byte_pairs_cleared(&halves[1]);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        byte_pairs_added(&halves[(seen < (held / 2u)) ? 0u : 1u], texts[at].bytes, texts[at].length);
        seen += (texts[at].length != 0u) ? 1u : 0u;
    }
    return ((halves[0].total != 0ULL) && (halves[1].total != 0ULL)) ? byte_pairs_distance(&halves[0], &halves[1]) : 1.0;
}

unsigned int byte_pairs_curve(const BytePairsText *texts, unsigned int count, unsigned int steps, BytePairs room[3],
                              BytePairsStep *curve)
{
    const unsigned int held = pairs_held(texts, count);
    unsigned int found = 0u;
    for (unsigned int step = 1u; (held >= 4u) && (step <= steps); step += 1u)
    {
        // Explicit cast of a part of the count of the texts
        const unsigned int part = (unsigned int)(((unsigned long long)held * step) / steps);
        const unsigned int wanted = (part > 2u) ? part : 2u;
        unsigned int seen = 0u;
        unsigned int end = 0u;
        byte_pairs_cleared(&room[2]);
        while (seen < wanted)
        {
            byte_pairs_added(&room[2], texts[end].bytes, texts[end].length);
            seen += (texts[end].length != 0u) ? 1u : 0u;
            end += 1u;
        }
        if (room[2].total != 0ULL)
        {
            curve[found] = (BytePairsStep){.texts = wanted,
                                           .pairs = room[2].total,
                                           .self = byte_pairs_self(texts, end, room),
                                           .support = byte_pairs_support(&room[2]),
                                           .entropy = byte_pairs_entropy(&room[2])};
            found += 1u;
        }
    }
    return found;
}

unsigned int byte_pairs_block(const BytePairsText *texts, unsigned int count, unsigned int from, unsigned int least)
{
    unsigned long long bytes = 0ULL;
    unsigned int at = from;
    while ((at < count) && (bytes < least))
    {
        bytes += texts[at].length;
        at += 1u;
    }
    return ((bytes >= least) || ((at > from) && (bytes >= (least / 2u)))) ? at : from;
}
