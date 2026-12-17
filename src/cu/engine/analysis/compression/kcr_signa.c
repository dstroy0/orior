// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_signa.c: the code of a run of signa, such as a seal's nodes. Each signum is one of three kinds: the one before
// it again, a new one, or a signum that came before. Two adaptive decisions name the kind, in the context of the kind
// before. A new signum codes at even odds, since a hash has no shape for a model to learn. A signum that came before
// codes its distance back among the distinct signa. The distance codes its bit length in unary, then its low bits.
//
// The encoder finds each repeat through one sort of the signa with their places. Each signum then reads the first place
// of its run of equals in the sorted order, and the code needs no search
#include "../../../../../includes/platform/platform.h"
#include "kcr_codec.h"
#include "memoria_operor/memoria_operor.h"

// the kinds of a signum, and the context of the first signum
#define KCR_SIGNUM_SAME 0u
#define KCR_SIGNUM_NEW 1u
#define KCR_SIGNUM_EARLIER 2u
#define KCR_SIGNUM_KINDS 3u

// the bit lengths of a distance back, a count below 2^64
#define KCR_SIGNUM_LENGTHS 65u

#define KCR_SIGNA_PLACE platform_place_g_program_owner

// the model of the code: the two decisions in each context, and the unary steps of a distance's length
typedef struct
{
    KcrProb same[KCR_SIGNUM_KINDS];
    KcrProb fresh[KCR_SIGNUM_KINDS];
    KcrProb length[KCR_SIGNUM_LENGTHS];
} KcrSignaModel;

// one signum with its place, the element of the encoder's sort
typedef struct
{
    unsigned char signum[ENGINE_SIGNUM_BYTES];
    unsigned long long place;
} KcrSignumPlace;

static void kcr_signa_model_reset(KcrSignaModel *model)
{
    kcr_probs_reset(model->same, KCR_SIGNUM_KINDS);
    kcr_probs_reset(model->fresh, KCR_SIGNUM_KINDS);
    kcr_probs_reset(model->length, KCR_SIGNUM_LENGTHS);
}

// the order of the sort: the signum's bytes, then its place
static int kcr_signum_order(const void *left, const void *right)
{
    const KcrSignumPlace *const first = (const KcrSignumPlace *)left;
    const KcrSignumPlace *const second = (const KcrSignumPlace *)right;
    const embed_iword bytes =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = first->signum, .other = second->signum, .bytes = ENGINE_SIGNUM_BYTES);
    if (bytes != 0)
    {
        return (bytes < 0) ? -1 : 1;
    }
    return (first->place <= second->place) ? -1 : 1;
}

// One signum's kind, and its bytes or its distance back. `distinct` is the count of distinct signa before it, and
// `previous` the kind before it. The answer is the kind
static unsigned int kcr_signum_coded(KcrRange *range, KcrSignaModel *model, unsigned int previous, unsigned int kind,
                                     unsigned char *signum, unsigned long long *distance)
{
    if (kcr_range_bit(range, &model->same[previous], (kind == KCR_SIGNUM_SAME) ? 1u : 0u) != 0u)
    {
        return KCR_SIGNUM_SAME;
    }
    if (kcr_range_bit(range, &model->fresh[previous], (kind == KCR_SIGNUM_NEW) ? 1u : 0u) != 0u)
    {
        for (unsigned int at = 0u; at < ENGINE_SIGNUM_BYTES; at += 1u)
        {
            unsigned int byte = 0u;
            for (unsigned int bit = 8u; bit > 0u; bit -= 1u)
            {
                byte = (byte << 1) | kcr_range_even(range, ((unsigned int)signum[at] >> (bit - 1u)) & 1u);
            }
            signum[at] = (unsigned char)byte;
        }
        return KCR_SIGNUM_NEW;
    }
    // the distance back plus 1: its bit length in unary, then its bits below the top one
    const unsigned long long value = *distance + 1ULL;
    unsigned int length_in = 0u;
    for (unsigned long long rest = value; rest != 0ULL; rest >>= 1)
    {
        length_in += 1u;
    }
    unsigned int length = 1u;
    while ((length < (KCR_SIGNUM_LENGTHS - 1u)) &&
           (kcr_range_bit(range, &model->length[length], (length_in > length) ? 1u : 0u) != 0u))
    {
        length += 1u;
    }
    unsigned long long decoded = 1ULL;
    for (unsigned int bit = length - 1u; bit > 0u; bit -= 1u)
    {
        decoded = (decoded << 1) | kcr_range_even(range, (unsigned int)((value >> (bit - 1u)) & 1ULL));
    }
    *distance = decoded - 1ULL;
    return KCR_SIGNUM_EARLIER;
}

unsigned long long kcr_signa_bound(unsigned long long count)
{
    return (count * (ENGINE_SIGNUM_BYTES + 16ULL)) + 64ULL;
}

unsigned long long kcr_signa_encode(const unsigned char *signa, unsigned long long count, unsigned char *bytes,
                                    unsigned long long capacity)
{
    KcrSignumPlace *const sorted = (KcrSignumPlace *)platform_cell_taken(
        (size_t)(count + 1ULL) * sizeof(KcrSignumPlace), KCR_SIGNA_PLACE, PLATFORM_TIER_TEMPORARY);
    KcrSignumPlace *const scratch = (KcrSignumPlace *)platform_cell_taken(
        (size_t)(count + 1ULL) * sizeof(KcrSignumPlace), KCR_SIGNA_PLACE, PLATFORM_TIER_TEMPORARY);
    // the first place of each signum's run of equals, then each signum's number among the distinct signa
    unsigned long long *const first = (unsigned long long *)platform_cell_taken(
        (size_t)(2ULL * (count + 1ULL)) * sizeof(unsigned long long), KCR_SIGNA_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned long long length = 0ULL;
    if ((sorted != 0) && (scratch != 0) && (first != 0))
    {
        unsigned long long *const number = first + count + 1ULL;
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = sorted[at].signum, .src = &signa[at * ENGINE_SIGNUM_BYTES],
                       .bytes = ENGINE_SIGNUM_BYTES);
            sorted[at].place = at;
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = sorted, .bytes = sizeof(KcrSignumPlace), .scratch = scratch,
                         .count = (size_t)count, .order = kcr_signum_order);
        unsigned long long run = 0ULL;
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            const int equal = (at != 0ULL) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = sorted[at].signum,
                                                          .other = sorted[at - 1ULL].signum,
                                                          .bytes = ENGINE_SIGNUM_BYTES) == 0);
            run = equal ? run : at;
            first[sorted[at].place] = sorted[run].place;
        }
        KcrSignaModel model;
        kcr_signa_model_reset(&model);
        KcrRange range;
        kcr_range_start(&range, KCR_ROLE_ENCODE, bytes, capacity);
        unsigned long long distinct = 0ULL;
        unsigned int previous = KCR_SIGNUM_NEW;
        unsigned char signum[ENGINE_SIGNUM_BYTES];
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            const int fresh = first[at] == at;
            number[at] = fresh ? distinct : number[first[at]];
            const unsigned int kind = ((at != 0ULL) && (number[at] == number[at - 1ULL])) ? KCR_SIGNUM_SAME
                                      : fresh                                            ? KCR_SIGNUM_NEW
                                                                                         : KCR_SIGNUM_EARLIER;
            unsigned long long distance = fresh ? 0ULL : (distinct - 1ULL - number[at]);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = signum, .src = &signa[at * ENGINE_SIGNUM_BYTES],
                       .bytes = ENGINE_SIGNUM_BYTES);
            previous = kcr_signum_coded(&range, &model, previous, kind, signum, &distance);
            distinct += fresh ? 1ULL : 0ULL;
        }
        length = kcr_range_finish(&range);
    }
    const int taken = (sorted != 0) && (scratch != 0) && (first != 0);
    platform_cell_released(first, KCR_SIGNA_PLACE);
    platform_cell_released(scratch, KCR_SIGNA_PLACE);
    platform_cell_released(sorted, KCR_SIGNA_PLACE);
    return taken ? length : ~0ULL;
}

int kcr_signa_decode(const unsigned char *bytes, unsigned long long length, unsigned char *signa,
                     unsigned long long count)
{
    // the place of each distinct signum, in the order they came
    unsigned long long *const places = (unsigned long long *)platform_cell_taken(
        (size_t)(count + 1ULL) * sizeof(unsigned long long), KCR_SIGNA_PLACE, PLATFORM_TIER_TEMPORARY);
    if (places == 0)
    {
        return 0;
    }
    KcrSignaModel model;
    kcr_signa_model_reset(&model);
    KcrRange range;
    // Explicit cast: a decode reads the bytes and writes none
    kcr_range_start(&range, KCR_ROLE_DECODE, (unsigned char *)bytes, length);
    unsigned long long distinct = 0ULL;
    unsigned int previous = KCR_SIGNUM_NEW;
    int ok = 1;
    for (unsigned long long at = 0ULL; ok && (at < count); at += 1ULL)
    {
        unsigned char *const signum = &signa[at * ENGINE_SIGNUM_BYTES];
        unsigned long long distance = 0ULL;
        const unsigned int kind = kcr_signum_coded(&range, &model, previous, KCR_SIGNUM_NEW, signum, &distance);
        if (kind == KCR_SIGNUM_NEW)
        {
            places[distinct] = at;
            distinct += 1ULL;
        }
        else
        {
            const unsigned long long from = (kind == KCR_SIGNUM_SAME) ? (at - 1ULL) : 0ULL;
            ok = (kind == KCR_SIGNUM_SAME) ? (at != 0ULL) : (distance < distinct);
            const unsigned long long source = (kind == KCR_SIGNUM_SAME) ? from
                                              : ok ? places[distinct - 1ULL - distance]
                                                   : 0ULL;
            if (ok)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = signum, .src = &signa[source * ENGINE_SIGNUM_BYTES],
                           .bytes = ENGINE_SIGNUM_BYTES);
            }
        }
        previous = kind;
    }
    platform_cell_released(places, KCR_SIGNA_PLACE);
    return ok;
}
