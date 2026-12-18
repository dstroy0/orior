// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
//
// The sort's S5 (cell_tracking/src/sort/sort_link). The gate on the device is checked against a host brute force, pair
// by pair, flag by flag and cost by cost: frames of no points and of one, lattice ties, predictions outside the view, a
// pile of equal places whose ties pass 2 takes in batches, drawn small frames, and 6031 points against 6031 in a
// 64 x 256 x 256 view, under the weights 16, 1, 1 and 1, 1, 1. The host numbers the support components by a breadth
// first walk in gate order and finds them the device's. Each gate pair's weight is K - cost, K one more than its
// component's summed costs, and at least 1. The chosen links are gate pairs, one to one, as many as the max any
// matching of the gate admits (augmenting paths on the host); on every component of at max 25 gate pairs an
// enumeration of every matching finds the chosen links' count and cost the max links, then the least cost. The
// crossing counts are recounted on the host. A synthetic chain written as .points and .drift runs through
// sort_link_set: its .links reads back with its header, the predictions p = x + d_t + (x - x_prev - d_{t-1}), their
// flags, and the chosen links following each body. A .drift of other weights errors and leaves no .links, and so does
// a component whose K passes 32 bits. A span past 2^63 - 1 errors, a K past 32 bits or past 64 is named, and
// malformed requests error. The gate's own error, ties past 2^30 pairs, is not forced: it would need frames past
// what a test covers, and the output reports so. O7's pooling is checked on a hand count, on two counts whose cross
// products pass 64 bits, on its errors and on drawn counts against the host's min-max form of the regression; a drawn
// sample of 40 frames sorts plain and with O7, and the pooled .links is checked against the plain one frame pair by
// frame pair: each cost its distance's level, K - cost, the chosen links the max links at the least cost on every
// component, the crossings recounted. The test is one job on the device's tessera daemon, submitted before its first
// device work.
//
// The test links no engine_*.cu. Engine_sample_path below restates engine/engine_*.cu's, and sort_link.cu's paths
// are built by the restatement here: a change to either format must be made in both. The test prints one path it
// builds.
#include "../../../../../includes/platform/platform.h"
#include "scan.h"
#include "sim.h"
#include "sort.h"

#include "memoria_operor/memoria_operor.h"


#define SORT_TEST_POINTS_MAX 6031u

// a component of at max 25 gate pairs is enumerated whole; a drawn frame of at max 5 points against 5 has at max
// 25. Every drawn component is
#define SORT_TEST_ENUMERATED_MAX 25u

#define SORT_TEST_DRAWN_MAX 5ULL

#define SORT_TEST_SMALL_DRAWS 400u

#define SORT_TEST_NONE 0xFFFFFFFFu

#define SORT_TEST_PILE_SOURCES 3u

#define SORT_TEST_PILE_TARGETS 50u

// the synthetic chain: 5 frames of 4 bodies in an 8 x 32 x 32 view
#define SORT_TEST_FRAMES 5u

#define SORT_TEST_BODIES 4u

#define SORT_TEST_DEPTH 8u

#define SORT_TEST_SIDE 32u

// .points opens with frames, depth, height, width, limbs and bits, then the readings and the cumulative count, 64 bits
// each
#define SORT_TEST_POINTS_HEAD_WORDS (6u + 2u + (2u * SCAN_READINGS))

// O7's pooling: drawn counts of at max 30 distances, and the host's room for a sample's distinct distances
#define SORT_TEST_POOL_DRAWS 300u

#define SORT_TEST_POOL_DRAWN_MAX 30u

#define SORT_TEST_DISTANCES_MAX 1024u

// O7's drawn sample: 40 frames of at max 5 points in a 2 x 8 x 8 view, frame 7 empty; a frame pair has at max 25
// gate pairs, and its .links at max 8 + 39 * (11 + 4 * 5 + 7 * 25) = 8042 words
#define SORT_TEST_FIRST_FRAMES 40u

#define SORT_TEST_FIRST_POINTS 5u

#define SORT_TEST_FIRST_EMPTY 7u

#define SORT_TEST_FIRST_DEPTH 2u

#define SORT_TEST_FIRST_SIDE 8u

#define SORT_TEST_FIRST_VOXELS (SORT_TEST_FIRST_DEPTH * SORT_TEST_FIRST_SIDE * SORT_TEST_FIRST_SIDE)

#define SORT_TEST_FIRST_PAIRS_MAX (SORT_TEST_FIRST_POINTS * SORT_TEST_FIRST_POINTS)

#define SORT_TEST_LINKS_CAPACITY 16384u

// the test links no engine_*.cu: the engine's sample path, restated as cu/engine/engine_files.cu's engine_sample_path
// writes it. A change to that format must be made here too
extern "C" int engine_sample_path(char *out, size_t capacity, const char *set, const char *sample, const char *suffix)
{
    VerbaLinea formed_line_1 = mmgr_line_over(out, capacity);
    mmgr_line_put(&formed_line_1, set);
    mmgr_line_put(&formed_line_1, "/");
    mmgr_line_put(&formed_line_1, sample);
    mmgr_line_put(&formed_line_1, "/");
    mmgr_line_put(&formed_line_1, sample);
    mmgr_line_put(&formed_line_1, suffix);
    (void)mmgr_line_finish(&formed_line_1);
    const int written = (int)formed_line_1.at;
    // a non-negative length is compared whole against the capacity
    return (written > 0) && ((size_t)written < capacity);
}

typedef struct
{
    unsigned int weights[ENGINE_AXES];
    unsigned int sources;
    unsigned int targets;
    int *source_places;
    int *predictions;
    int *target_places;
} SortTestPair;

typedef struct
{
    unsigned long long cases;
    unsigned long long agreed;
    unsigned long long gate;
    unsigned long long forward;
    unsigned long long backward;
    unsigned long long both;
    unsigned long long components;
    unsigned long long enumerated;
    unsigned long long chosen;
    unsigned long long retained;
    unsigned long long level;
    unsigned long long crossed;
} SortTestSums;

static int sort_test_pair_reserve(SortTestPair *pair, unsigned int sources, unsigned int targets,
                                  const unsigned int weights[ENGINE_AXES])
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = pair, .bytes = sizeof(*pair), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = pair->weights, .src = weights, .bytes = sizeof(pair->weights));
    pair->sources = sources;
    pair->targets = targets;
    // The pair's cells last past this call until sort_test_pair_release. No call below the caller holds that life:
    // the persistent tier
    pair->source_places = (int *)platform_cell_taken((ENGINE_AXES * (size_t)sources + 1u) * sizeof(int),
                                                     platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    pair->predictions = (int *)platform_cell_taken((ENGINE_AXES * (size_t)sources + 1u) * sizeof(int),
                                                   platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    pair->target_places = (int *)platform_cell_taken((ENGINE_AXES * (size_t)targets + 1u) * sizeof(int),
                                                     platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    return (pair->source_places != NULL) && (pair->predictions != NULL) && (pair->target_places != NULL);
}

static void sort_test_pair_release(SortTestPair *pair)
{
    platform_cell_released(pair->source_places, platform_place_g_program_owner);
    platform_cell_released(pair->predictions, platform_place_g_program_owner);
    platform_cell_released(pair->target_places, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = pair, .bytes = sizeof(*pair), .val = 0);
}

// the weighted squared length, as the gate defines it
static unsigned long long sort_test_length(const int *one, const int *other, const unsigned int weights[ENGINE_AXES])
{
    unsigned long long length = 0ULL;
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        const long long difference = (long long)one[axis] - (long long)other[axis];
        // a difference of two 32-bit places is below 2^32 in size. It re-signs to unsigned long long exactly
        const unsigned long long size = (unsigned long long)((difference < 0LL) ? -difference : difference);
        length += (unsigned long long)weights[axis] * size * size;
    }
    return length;
}

typedef struct
{
    const SortLinks *links;
    const unsigned int *members;
    unsigned int count;
    unsigned char *source_used;
    unsigned char *target_used;
    unsigned int best_links;
    unsigned long long best_cost;
} SortTestEnumeration;

// every matching of a component's gate pairs, each pair taken or passed over: the max links, then the least cost
static void sort_test_enumerate(SortTestEnumeration *enumeration, unsigned int at, unsigned int taken,
                                unsigned long long cost)
{
    if (at == enumeration->count)
    {
        const int better = (taken > enumeration->best_links) ||
                           ((taken == enumeration->best_links) && (cost < enumeration->best_cost));
        enumeration->best_links = better ? taken : enumeration->best_links;
        enumeration->best_cost = better ? cost : enumeration->best_cost;
        return;
    }
    sort_test_enumerate(enumeration, at + 1u, taken, cost);
    const unsigned int pair = enumeration->members[at];
    const unsigned int source = enumeration->links->source[pair];
    const unsigned int target = enumeration->links->target[pair];
    if ((enumeration->source_used[source] == 0u) && (enumeration->target_used[target] == 0u))
    {
        enumeration->source_used[source] = 1u;
        enumeration->target_used[target] = 1u;
        sort_test_enumerate(enumeration, at + 1u, taken + 1u, cost + enumeration->links->cost[pair]);
        enumeration->source_used[source] = 0u;
        enumeration->target_used[target] = 0u;
    }
}

typedef struct
{
    const SortLinks *links;
    const unsigned int *start;
    unsigned int *matched;
    unsigned int *seen;
} SortTestAugment;

// an augmenting path from `source` over the gate's pairs, as Kuhn's algorithm walks it
static int sort_test_augment(SortTestAugment *augment, unsigned int source, unsigned int stamp)
{
    for (unsigned int pair = augment->start[source]; pair < augment->start[source + 1u]; pair += 1u)
    {
        const unsigned int target = augment->links->target[pair];
        if (augment->seen[target] == stamp)
        {
            continue;
        }
        augment->seen[target] = stamp;
        if ((augment->matched[target] == SORT_TEST_NONE) ||
            (sort_test_augment(augment, augment->matched[target], stamp) != 0))
        {
            augment->matched[target] = source;
            return 1;
        }
    }
    return 0;
}

// the max links any matching of the gate admits, by augmenting paths; the gate is in source order
static unsigned int sort_test_max_links(const SortLinks *links, unsigned int sources, unsigned int targets)
{
    unsigned int *const start = (unsigned int *)platform_cell_cleared((size_t)sources + 2u, sizeof(unsigned int),
                                                                      platform_place_g_program_owner,
                                                                      PLATFORM_TIER_TEMPORARY);
    unsigned int *const matched = (unsigned int *)platform_cell_taken(((size_t)targets + 1u) * sizeof(unsigned int),
                                                                      platform_place_g_program_owner,
                                                                      PLATFORM_TIER_TEMPORARY);
    unsigned int *const seen = (unsigned int *)platform_cell_taken(((size_t)targets + 1u) * sizeof(unsigned int),
                                                                   platform_place_g_program_owner,
                                                                   PLATFORM_TIER_TEMPORARY);
    unsigned int max = SORT_TEST_NONE;
    if ((start != NULL) && (matched != NULL) && (seen != NULL))
    {
        for (unsigned int pair = 0u; pair < links->pairs; pair += 1u)
        {
            start[links->source[pair] + 1u] += 1u;
        }
        for (unsigned int source = 0u; source < sources; source += 1u)
        {
            start[source + 1u] += start[source];
        }
        for (unsigned int target = 0u; target < targets; target += 1u)
        {
            matched[target] = SORT_TEST_NONE;
            seen[target] = SORT_TEST_NONE;
        }
        SortTestAugment augment = {links, start, matched, seen};
        max = 0u;
        for (unsigned int source = 0u; source < sources; source += 1u)
        {
            max += (unsigned int)sort_test_augment(&augment, source, source);
        }
    }
    platform_cell_released(start, platform_place_g_program_owner);
    platform_cell_released(matched, platform_place_g_program_owner);
    platform_cell_released(seen, platform_place_g_program_owner);
    return max;
}

// one pair through the sort, checked against the host: the gate by brute force, the components by a breadth first walk,
// K and the weights, the chosen links, the max links, the enumerated matchings and the crossings
static int sort_test_prove(const SortTestPair *pair, SortLinks *links, SortTestSums *sums)
{
    const SortPairRequest request = {{pair->weights[0], pair->weights[1], pair->weights[2]},
                                     pair->sources,
                                     pair->targets,
                                     pair->source_places,
                                     pair->predictions,
                                     pair->target_places};
    const long chosen = sort_link_pair(&request, links);
    const unsigned int sources = pair->sources;
    const unsigned int targets = pair->targets;
    unsigned long long *const forward = (unsigned long long *)platform_cell_taken(
        ((size_t)sources + 1u) * sizeof(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const backward = (unsigned long long *)platform_cell_taken(
        ((size_t)targets + 1u) * sizeof(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = (chosen >= 0L) && (forward != NULL) && (backward != NULL);
    for (unsigned int source = 0u; ok && (source < sources); source += 1u)
    {
        forward[source] = ~0ULL;
    }
    for (unsigned int target = 0u; ok && (target < targets); target += 1u)
    {
        backward[target] = ~0ULL;
    }
    for (unsigned int source = 0u; ok && (source < sources); source += 1u)
    {
        for (unsigned int target = 0u; target < targets; target += 1u)
        {
            const unsigned long long length =
                sort_test_length(&pair->predictions[ENGINE_AXES * (size_t)source],
                                 &pair->target_places[ENGINE_AXES * (size_t)target], pair->weights);
            forward[source] = (length < forward[source]) ? length : forward[source];
            backward[target] = (length < backward[target]) ? length : backward[target];
        }
    }
    unsigned int at = 0u;
    for (unsigned int source = 0u; ok && (source < sources); source += 1u)
    {
        for (unsigned int target = 0u; ok && (target < targets); target += 1u)
        {
            const unsigned long long length =
                sort_test_length(&pair->predictions[ENGINE_AXES * (size_t)source],
                                 &pair->target_places[ENGINE_AXES * (size_t)target], pair->weights);
            const unsigned int flags = ((length == forward[source]) ? SORT_GATE_FORWARD : 0u) |
                                       ((length == backward[target]) ? SORT_GATE_BACKWARD : 0u);
            if (flags == 0u)
            {
                continue;
            }
            ok = (at < links->pairs) && (links->source[at] == source) && (links->target[at] == target) &&
                 (links->cost[at] == length) &&
                 ((links->flags[at] & (SORT_GATE_FORWARD | SORT_GATE_BACKWARD)) == flags) &&
                 ((links->flags[at] & ~(SORT_GATE_CHOSEN | SORT_GATE_FORWARD | SORT_GATE_BACKWARD)) == 0u);
            sums->forward += (flags == SORT_GATE_FORWARD) ? 1ULL : 0ULL;
            sums->backward += (flags == SORT_GATE_BACKWARD) ? 1ULL : 0ULL;
            sums->both += (flags == (SORT_GATE_FORWARD | SORT_GATE_BACKWARD)) ? 1ULL : 0ULL;
            at += 1u;
        }
    }
    ok = ok && (at == links->pairs);
    platform_cell_released(forward, platform_place_g_program_owner);
    platform_cell_released(backward, platform_place_g_program_owner);
    // the components by a breadth first walk from each gate pair's source in gate order
    const unsigned int nodes = sources + targets;
    unsigned int *const label = (unsigned int *)platform_cell_taken(((size_t)nodes + 1u) * sizeof(unsigned int),
                                                                    platform_place_g_program_owner,
                                                                    PLATFORM_TIER_TEMPORARY);
    unsigned int *const queue = (unsigned int *)platform_cell_taken(((size_t)nodes + 1u) * sizeof(unsigned int),
                                                                    platform_place_g_program_owner,
                                                                    PLATFORM_TIER_TEMPORARY);
    unsigned int *const by_source = (unsigned int *)platform_cell_cleared((size_t)sources + 2u, sizeof(unsigned int),
                                                                          platform_place_g_program_owner,
                                                                          PLATFORM_TIER_TEMPORARY);
    unsigned int *const by_target = (unsigned int *)platform_cell_cleared((size_t)targets + 2u, sizeof(unsigned int),
                                                                          platform_place_g_program_owner,
                                                                          PLATFORM_TIER_TEMPORARY);
    unsigned int *const target_pairs = (unsigned int *)platform_cell_taken(
        ((size_t)links->pairs + 1u) * sizeof(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    ok = ok && (label != NULL) && (queue != NULL) && (by_source != NULL) && (by_target != NULL) &&
         (target_pairs != NULL);
    for (unsigned int pair_at = 0u; ok && (pair_at < links->pairs); pair_at += 1u)
    {
        by_source[links->source[pair_at] + 1u] += 1u;
        by_target[links->target[pair_at] + 2u] += 1u;
    }
    for (unsigned int source = 0u; ok && (source < sources); source += 1u)
    {
        by_source[source + 1u] += by_source[source];
    }
    for (unsigned int target = 0u; ok && (target < targets); target += 1u)
    {
        by_target[target + 2u] += by_target[target + 1u];
    }
    for (unsigned int pair_at = 0u; ok && (pair_at < links->pairs); pair_at += 1u)
    {
        target_pairs[by_target[links->target[pair_at] + 1u]] = pair_at;
        by_target[links->target[pair_at] + 1u] += 1u;
    }
    for (unsigned int node = 0u; ok && (node < nodes); node += 1u)
    {
        label[node] = SORT_TEST_NONE;
    }
    unsigned int components = 0u;
    for (unsigned int pair_at = 0u; ok && (pair_at < links->pairs); pair_at += 1u)
    {
        if (label[links->source[pair_at]] != SORT_TEST_NONE)
        {
            continue;
        }
        unsigned int head = 0u;
        unsigned int tail = 1u;
        queue[0] = links->source[pair_at];
        label[links->source[pair_at]] = components;
        while (head < tail)
        {
            const unsigned int node = queue[head];
            head += 1u;
            const unsigned int first = (node < sources) ? by_source[node] : by_target[node - sources];
            const unsigned int end = (node < sources) ? by_source[node + 1u] : by_target[node - sources + 1u];
            for (unsigned int edge = first; edge < end; edge += 1u)
            {
                const unsigned int other =
                    (node < sources) ? (sources + links->target[edge]) : links->source[target_pairs[edge]];
                if (label[other] == SORT_TEST_NONE)
                {
                    label[other] = components;
                    queue[tail] = other;
                    tail += 1u;
                }
            }
        }
        components += 1u;
    }
    ok = ok && (components == links->components);
    unsigned long long *const need = (unsigned long long *)platform_cell_taken(
        ((size_t)components + 1u) * sizeof(unsigned long long), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    ok = ok && (need != NULL);
    for (unsigned int component = 0u; ok && (component < components); component += 1u)
    {
        need[component] = 1ULL;
    }
    for (unsigned int pair_at = 0u; ok && (pair_at < links->pairs); pair_at += 1u)
    {
        ok = (links->component[pair_at] == label[links->source[pair_at]]);
        need[label[links->source[pair_at]]] += links->cost[pair_at];
    }
    for (unsigned int pair_at = 0u; ok && (pair_at < links->pairs); pair_at += 1u)
    {
        const unsigned long long weight = need[links->component[pair_at]] - links->cost[pair_at];
        ok = (need[links->component[pair_at]] <= 0xFFFFFFFFULL) && (weight >= 1ULL) &&
             (links->weight[pair_at] == weight);
    }
    // the chosen links: one to one, as many as the sort reports, and as many as any matching of the gate admits
    unsigned char *const source_used = (unsigned char *)platform_cell_cleared(
        (size_t)sources + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const target_used = (unsigned char *)platform_cell_cleared(
        (size_t)targets + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    ok = ok && (source_used != NULL) && (target_used != NULL);
    unsigned int counted = 0u;
    for (unsigned int pair_at = 0u; ok && (pair_at < links->pairs); pair_at += 1u)
    {
        if ((links->flags[pair_at] & SORT_GATE_CHOSEN) == 0u)
        {
            continue;
        }
        ok = (source_used[links->source[pair_at]] == 0u) && (target_used[links->target[pair_at]] == 0u);
        source_used[links->source[pair_at]] = 1u;
        target_used[links->target[pair_at]] = 1u;
        counted += 1u;
    }
    // a chosen count that is not an error is below 2^30. It re-signs to unsigned long long exactly
    ok = ok && (counted == links->chosen) && ((unsigned long long)chosen == counted) &&
         (sort_test_max_links(links, sources, targets) == counted);
    // each component's gate pairs and chosen links, grouped by the host's labels
    unsigned int *const group_start = (unsigned int *)platform_cell_cleared(
        (size_t)components + 2u, sizeof(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const group = (unsigned int *)platform_cell_taken(((size_t)links->pairs + 1u) * sizeof(unsigned int),
                                                                    platform_place_g_program_owner,
                                                                    PLATFORM_TIER_TEMPORARY);
    ok = ok && (group_start != NULL) && (group != NULL);
    for (unsigned int pair_at = 0u; ok && (pair_at < links->pairs); pair_at += 1u)
    {
        group_start[label[links->source[pair_at]] + 2u] += 1u;
    }
    for (unsigned int component = 0u; ok && (component < components); component += 1u)
    {
        group_start[component + 2u] += group_start[component + 1u];
    }
    for (unsigned int pair_at = 0u; ok && (pair_at < links->pairs); pair_at += 1u)
    {
        group[group_start[label[links->source[pair_at]] + 1u]] = pair_at;
        group_start[label[links->source[pair_at]] + 1u] += 1u;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = source_used, .bytes = (size_t)sources + 1u, .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = target_used, .bytes = (size_t)targets + 1u, .val = 0);
    unsigned long long retained = 0ULL;
    unsigned long long level = 0ULL;
    unsigned long long crossed = 0ULL;
    for (unsigned int component = 0u; ok && (component < components); component += 1u)
    {
        const unsigned int first = group_start[component];
        const unsigned int end = group_start[component + 1u];
        unsigned int chosen_links = 0u;
        unsigned long long chosen_cost = 0ULL;
        for (unsigned int one = first; one < end; one += 1u)
        {
            const unsigned int a = group[one];
            if ((links->flags[a] & SORT_GATE_CHOSEN) == 0u)
            {
                continue;
            }
            chosen_links += 1u;
            chosen_cost += links->cost[a];
            for (unsigned int other = one + 1u; other < end; other += 1u)
            {
                const unsigned int b = group[other];
                if ((links->flags[b] & SORT_GATE_CHOSEN) == 0u)
                {
                    continue;
                }
                long long dot = 0LL;
                for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
                {
                    const long long before =
                        (long long)pair->source_places[(ENGINE_AXES * (size_t)links->source[a]) + axis] -
                        (long long)pair->source_places[(ENGINE_AXES * (size_t)links->source[b]) + axis];
                    const long long after =
                        (long long)pair->target_places[(ENGINE_AXES * (size_t)links->target[a]) + axis] -
                        (long long)pair->target_places[(ENGINE_AXES * (size_t)links->target[b]) + axis];
                    dot += (long long)pair->weights[axis] * before * after;
                }
                retained += (dot > 0LL) ? 1ULL : 0ULL;
                level += (dot == 0LL) ? 1ULL : 0ULL;
                crossed += (dot < 0LL) ? 1ULL : 0ULL;
            }
        }
        if ((end - first) <= SORT_TEST_ENUMERATED_MAX)
        {
            SortTestEnumeration enumeration = {links, &group[first], end - first, source_used, target_used, 0u, 0ULL};
            sort_test_enumerate(&enumeration, 0u, 0u, 0ULL);
            ok = (enumeration.best_links == chosen_links) && (enumeration.best_cost == chosen_cost);
            sums->enumerated += 1ULL;
        }
    }
    ok = ok && (retained == links->retained) && (level == links->level) && (crossed == links->crossed);
    platform_cell_released(label, platform_place_g_program_owner);
    platform_cell_released(queue, platform_place_g_program_owner);
    platform_cell_released(by_source, platform_place_g_program_owner);
    platform_cell_released(by_target, platform_place_g_program_owner);
    platform_cell_released(target_pairs, platform_place_g_program_owner);
    platform_cell_released(need, platform_place_g_program_owner);
    platform_cell_released(source_used, platform_place_g_program_owner);
    platform_cell_released(target_used, platform_place_g_program_owner);
    platform_cell_released(group_start, platform_place_g_program_owner);
    platform_cell_released(group, platform_place_g_program_owner);
    sums->cases += 1ULL;
    sums->agreed += (ok != 0) ? 1ULL : 0ULL;
    sums->gate += links->pairs;
    sums->components += links->components;
    sums->chosen += links->chosen;
    sums->retained += links->retained;
    sums->level += links->level;
    sums->crossed += links->crossed;
    return ok;
}

static void sort_test_sums_print(SimResults *results, const char *what, const SortTestSums *sums)
{
    mmgr_line_put(&results->line, "  ");
    mmgr_line_put(&results->line, what);
    mmgr_line_put(&results->line, ": ");
    mmgr_line_decimal(&results->line, sums->agreed, 1u);
    mmgr_line_put(&results->line, " of ");
    mmgr_line_decimal(&results->line, sums->cases, 1u);
    mmgr_line_put(&results->line, " pairs the host's; ");
    mmgr_line_decimal(&results->line, sums->gate, 1u);
    mmgr_line_put(&results->line, " gate pairs (");
    mmgr_line_decimal(&results->line, sums->forward, 1u);
    mmgr_line_put(&results->line, " forward, ");
    mmgr_line_decimal(&results->line, sums->backward, 1u);
    mmgr_line_put(&results->line, " backward, ");
    mmgr_line_decimal(&results->line, sums->both, 1u);
    mmgr_line_put(&results->line, " both), ");
    mmgr_line_decimal(&results->line, sums->components, 1u);
    mmgr_line_put(&results->line, " components, ");
    mmgr_line_decimal(&results->line, sums->enumerated, 1u);
    mmgr_line_put(&results->line, " enumerated; ");
    mmgr_line_decimal(&results->line, sums->chosen, 1u);
    mmgr_line_put(&results->line, " chosen; ");
    mmgr_line_decimal(&results->line, sums->retained, 1u);
    mmgr_line_put(&results->line, " retained, ");
    mmgr_line_decimal(&results->line, sums->level, 1u);
    mmgr_line_put(&results->line, " level, ");
    mmgr_line_decimal(&results->line, sums->crossed, 1u);
    mmgr_line_put(&results->line, " crossed\n");
    sim_flush(results);
}

static void sort_test_place(int *place, unsigned long long key, unsigned long long counter, const long long low[3],
                            const long long span[3])
{
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        // a draw below the span, from a low bound, lies in the test's views, well inside int
        place[axis] = (int)(low[axis] + (long long)sim_draw_below(key, (counter * ENGINE_AXES) + axis,
                                                                  (unsigned long long)span[axis]));
    }
}

// no points on either side, one on each, and the host's gate on every one
static void sort_test_small_frames(SimResults *results, SortLinks *links)
{
    const unsigned int weights[3] = {16u, 1u, 1u};
    const unsigned int hessians[3][2] = {{0u, 3u}, {3u, 0u}, {1u, 1u}};
    SortTestSums sums;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &sums, .bytes = sizeof(sums), .val = 0);
    int ok = 1;
    for (unsigned int extent = 0u; extent < 3u; extent += 1u)
    {
        SortTestPair pair;
        if (sort_test_pair_reserve(&pair, hessians[extent][0], hessians[extent][1], weights) == 0)
        {
            ok = 0;
            sort_test_pair_release(&pair);
            continue;
        }
        const long long low[3] = {0LL, 0LL, 0LL};
        const long long span[3] = {4LL, 9LL, 9LL};
        for (unsigned int source = 0u; source < pair.sources; source += 1u)
        {
            sort_test_place(&pair.source_places[ENGINE_AXES * source], 0x50E7ULL, source, low, span);
            sort_test_place(&pair.predictions[ENGINE_AXES * source], 0x50E8ULL, source, low, span);
        }
        for (unsigned int target = 0u; target < pair.targets; target += 1u)
        {
            sort_test_place(&pair.target_places[ENGINE_AXES * target], 0x50E9ULL, target, low, span);
        }
        ok = sort_test_prove(&pair, links, &sums) && ok;
        ok = ok && (links->pairs == ((extent == 2u) ? 1u : 0u));
        sort_test_pair_release(&pair);
    }
    sim_check(results, ok, "frames of no points give no gate, and one point against one gives one chosen link");
    sort_test_sums_print(results, "no points, and one against one", &sums);
}

// targets on a lattice of even places and predictions at its odd midpoints: under 1, 1, 1 each prediction ties with
// eight targets
static void sort_test_lattice(SimResults *results, SortLinks *links)
{
    const unsigned int weight_sets[2][3] = {{1u, 1u, 1u}, {16u, 1u, 1u}};
    SortTestSums sums;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &sums, .bytes = sizeof(sums), .val = 0);
    int ok = 1;
    for (unsigned int set = 0u; set < 2u; set += 1u)
    {
        SortTestPair pair;
        if (sort_test_pair_reserve(&pair, 2u * 3u * 3u, 3u * 4u * 4u, weight_sets[set]) == 0)
        {
            ok = 0;
            sort_test_pair_release(&pair);
            continue;
        }
        unsigned int target = 0u;
        for (int z = 0; z <= 4; z += 2)
        {
            for (int y = 0; y <= 6; y += 2)
            {
                for (int x = 0; x <= 6; x += 2)
                {
                    pair.target_places[(ENGINE_AXES * target) + 0u] = z;
                    pair.target_places[(ENGINE_AXES * target) + 1u] = y;
                    pair.target_places[(ENGINE_AXES * target) + 2u] = x;
                    target += 1u;
                }
            }
        }
        unsigned int source = 0u;
        for (int z = 1; z <= 3; z += 2)
        {
            for (int y = 1; y <= 5; y += 2)
            {
                for (int x = 1; x <= 5; x += 2)
                {
                    const int place[3] = {z, y, x};
                    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
                    {
                        pair.predictions[(ENGINE_AXES * source) + axis] = place[axis];
                        pair.source_places[(ENGINE_AXES * source) + axis] = place[axis] - ((axis == 2u) ? 1 : 0);
                    }
                    source += 1u;
                }
            }
        }
        ok = sort_test_prove(&pair, links, &sums) && ok;
        sort_test_pair_release(&pair);
    }
    sim_check(results, ok, "a lattice's tied gate is the host's under 1, 1, 1 and 16, 1, 1");
    sort_test_sums_print(results, "lattice ties", &sums);
}

// predictions drawn past every face of the view; the gate reads them as they are
static void sort_test_outside(SimResults *results, SortLinks *links)
{
    const unsigned int weights[3] = {16u, 1u, 1u};
    SortTestSums sums;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &sums, .bytes = sizeof(sums), .val = 0);
    SortTestPair pair;
    int ok = sort_test_pair_reserve(&pair, 200u, 180u, weights);
    const long long view_low[3] = {0LL, 0LL, 0LL};
    const long long view_span[3] = {8LL, 40LL, 40LL};
    const long long wide_low[3] = {-6LL, -20LL, -20LL};
    const long long wide_span[3] = {20LL, 80LL, 80LL};
    unsigned long long outside = 0ULL;
    for (unsigned int source = 0u; ok && (source < pair.sources); source += 1u)
    {
        sort_test_place(&pair.source_places[ENGINE_AXES * source], 0x0875ULL, source, view_low, view_span);
        sort_test_place(&pair.predictions[ENGINE_AXES * source], 0x0876ULL, source, wide_low, wide_span);
        const int *const predicted = &pair.predictions[ENGINE_AXES * source];
        outside += ((predicted[0] < 0) || (predicted[0] >= 8) || (predicted[1] < 0) || (predicted[1] >= 40) ||
                    (predicted[2] < 0) || (predicted[2] >= 40))
                       ? 1ULL
                       : 0ULL;
    }
    for (unsigned int target = 0u; ok && (target < pair.targets); target += 1u)
    {
        sort_test_place(&pair.target_places[ENGINE_AXES * target], 0x0877ULL, target, view_low, view_span);
    }
    ok = ok && sort_test_prove(&pair, links, &sums);
    sort_test_pair_release(&pair);
    sim_check(results, ok && (outside != 0ULL), "predictions outside the view are gated as the host gates them");
    mmgr_line_put(&results->line, "  ");
    mmgr_line_decimal(&results->line, outside, 1u);
    mmgr_line_put(&results->line, " of 200 predictions outside the view\n");
    sort_test_sums_print(results, "outside the view", &sums);
}

// three sources predicted at one place and fifty targets at one place: every pair ties both ways, 150 each way, past
// the tie list's capacity of twice the 50 points. Pass 2 takes each direction in batches
static void sort_test_pile(SimResults *results, SortLinks *links)
{
    const unsigned int weights[3] = {16u, 1u, 1u};
    SortTestSums sums;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &sums, .bytes = sizeof(sums), .val = 0);
    SortTestPair pair;
    int ok = sort_test_pair_reserve(&pair, SORT_TEST_PILE_SOURCES, SORT_TEST_PILE_TARGETS, weights);
    for (unsigned int source = 0u; ok && (source < pair.sources); source += 1u)
    {
        const int place[3] = {2, 7, 9};
        const int predicted[3] = {3, 5, 11};
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &pair.source_places[ENGINE_AXES * source], .src = place,
                   .bytes = sizeof(place));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &pair.predictions[ENGINE_AXES * source], .src = predicted,
                   .bytes = sizeof(predicted));
    }
    for (unsigned int target = 0u; ok && (target < pair.targets); target += 1u)
    {
        const int place[3] = {4, 6, 10};
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &pair.target_places[ENGINE_AXES * target], .src = place,
                   .bytes = sizeof(place));
    }
    // the test gives back the pool first. The pile takes it for its own 50 points
    sort_release();
    ok = ok && sort_reserve(SORT_TEST_PILE_TARGETS) && sort_test_prove(&pair, links, &sums);
    ok = ok && (links->pairs == (SORT_TEST_PILE_SOURCES * SORT_TEST_PILE_TARGETS)) &&
         (links->chosen == SORT_TEST_PILE_SOURCES) && (links->components == 1u);
    sort_test_pair_release(&pair);
    sim_check(results, ok, "a pile of 150 ties each way, past the tie list's capacity, is gated whole in batches");
    sort_test_sums_print(results, "a pile of ties in batches", &sums);
    sim_check(results, sort_reserve(SORT_TEST_POINTS_MAX), "the gate's cells for 6031 points come back after the pile");
}

// small drawn frames whose components are small enough to enumerate every matching
static void sort_test_small_draws(SimResults *results, SortLinks *links)
{
    const unsigned int weight_sets[2][3] = {{16u, 1u, 1u}, {1u, 1u, 1u}};
    SortTestSums sums;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &sums, .bytes = sizeof(sums), .val = 0);
    int ok = 1;
    for (unsigned int draw = 0u; draw < SORT_TEST_SMALL_DRAWS; draw += 1u)
    {
        const unsigned long long key = 0x5A11ULL + draw;
        // draws below 5, plus one, fit unsigned int
        const unsigned int sources = 1u + (unsigned int)sim_draw_below(key, 0ULL, SORT_TEST_DRAWN_MAX);
        const unsigned int targets = 1u + (unsigned int)sim_draw_below(key, 1ULL, SORT_TEST_DRAWN_MAX);
        SortTestPair pair;
        if (sort_test_pair_reserve(&pair, sources, targets, weight_sets[draw % 2u]) == 0)
        {
            ok = 0;
            sort_test_pair_release(&pair);
            continue;
        }
        const long long view_low[3] = {0LL, 0LL, 0LL};
        const long long view_span[3] = {3LL, 5LL, 5LL};
        const long long wide_low[3] = {-1LL, -1LL, -1LL};
        const long long wide_span[3] = {5LL, 7LL, 7LL};
        for (unsigned int source = 0u; source < sources; source += 1u)
        {
            sort_test_place(&pair.source_places[ENGINE_AXES * source], key ^ 0x100ULL, source, view_low, view_span);
            sort_test_place(&pair.predictions[ENGINE_AXES * source], key ^ 0x200ULL, source, wide_low, wide_span);
        }
        for (unsigned int target = 0u; target < targets; target += 1u)
        {
            sort_test_place(&pair.target_places[ENGINE_AXES * target], key ^ 0x300ULL, target, view_low, view_span);
        }
        ok = sort_test_prove(&pair, links, &sums) && ok;
        sort_test_pair_release(&pair);
    }
    sim_check(results, ok, "small drawn frames: the gate, K, the matching and the crossings are the host's");
    sim_check(results, sums.enumerated == sums.components,
              "every small drawn component is enumerated, and the chosen links are its max links at its least cost");
    sort_test_sums_print(results, "small drawn frames", &sums);
}

// 6031 points against 6031, the max a frame of the scanned set contains, in a 64 x 256 x 256 view: max targets lie
// near a prediction and the rest are drawn anywhere
static void sort_test_large(SimResults *results, SortLinks *links)
{
    const unsigned int weight_sets[2][3] = {{16u, 1u, 1u}, {1u, 1u, 1u}};
    const long long view_low[3] = {0LL, 0LL, 0LL};
    const long long view_span[3] = {64LL, 256LL, 256LL};
    const long long noise_low[3] = {-2LL, -2LL, -2LL};
    const long long noise_span[3] = {5LL, 5LL, 5LL};
    const int drift[3] = {1, -3, 2};
    for (unsigned int set = 0u; set < 2u; set += 1u)
    {
        SortTestSums sums;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &sums, .bytes = sizeof(sums), .val = 0);
        SortTestPair pair;
        int ok = sort_test_pair_reserve(&pair, SORT_TEST_POINTS_MAX, SORT_TEST_POINTS_MAX, weight_sets[set]);
        for (unsigned int source = 0u; ok && (source < pair.sources); source += 1u)
        {
            int noise[3];
            sort_test_place(&pair.source_places[ENGINE_AXES * source], 0x1A7EULL, source, view_low, view_span);
            sort_test_place(noise, 0x1A7FULL, source, noise_low, noise_span);
            for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
            {
                pair.predictions[(ENGINE_AXES * source) + axis] =
                    pair.source_places[(ENGINE_AXES * source) + axis] + drift[axis] + noise[axis];
            }
        }
        for (unsigned int target = 0u; ok && (target < pair.targets); target += 1u)
        {
            int noise[3];
            sort_test_place(noise, 0x1A80ULL, target, noise_low, noise_span);
            const int near = sim_draw_below(0x1A81ULL, target, 10ULL) != 0ULL;
            if (near)
            {
                for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
                {
                    pair.target_places[(ENGINE_AXES * target) + axis] =
                        pair.predictions[(ENGINE_AXES * target) + axis] + noise[axis];
                }
            }
            else
            {
                sort_test_place(&pair.target_places[ENGINE_AXES * target], 0x1A82ULL, target, view_low, view_span);
            }
        }
        ok = ok && sort_test_prove(&pair, links, &sums);
        sort_test_pair_release(&pair);
        sim_check(results, ok,
                  (set == 0u) ? "6031 against 6031 under 16, 1, 1 is the host's"
                              : "6031 against 6031 under 1, 1, 1 is the host's");
        sort_test_sums_print(
            results, (set == 0u) ? "6031 against 6031, weights 16, 1, 1" : "6031 against 6031, weights 1, 1, 1", &sums);
    }
}

// one pair built from explicit places, each source predicted at its own place
static long sort_test_explicit(SortLinks *links, const unsigned int weights[3], unsigned int sources,
                               const int *source_places, unsigned int targets, const int *target_places)
{
    const SortPairRequest request = {
        {weights[0], weights[1], weights[2]}, sources, targets, source_places, source_places, target_places};
    return sort_link_pair(&request, links);
}

static void sort_test_errors(SimResults *results, SortLinks *links)
{
    const unsigned int ones[3] = {1u, 1u, 1u};
    const int origin[3] = {0, 0, 0};
    sim_check(results, sort_link_pair(NULL, links) == SORT_ERROR, "no request errors");
    const SortPairRequest none = {{1u, 1u, 1u}, 1u, 1u, NULL, origin, origin};
    sim_check(results, sort_link_pair(&none, NULL) == SORT_ERROR, "nowhere to write the links errors");
    sim_check(results, (sort_link_pair(&none, links) == SORT_ERROR) && (links->why == SORT_WHY_REQUEST),
              "sources with no places error as a request");
    const SortPairRequest crowded = {{1u, 1u, 1u}, SORT_COUNT_MAX + 1u, 1u, origin, origin, origin};
    sim_check(results, (sort_link_pair(&crowded, links) == SORT_ERROR) && (links->why == SORT_WHY_REQUEST),
              "more sources than the matching takes error as a request");
    // one axis's span of 3037000500 squares past 2^63 - 1; 3037000499 squares to 9223372030926249001, below it
    const int far_source[3] = {0, 0, -1518500250};
    const int far_target[3] = {0, 0, 1518500250};
    const int near_target[3] = {0, 0, 1518500249};
    sim_check(results,
              (sort_test_explicit(links, ones, 1u, far_source, 1u, far_target) == SORT_ERROR) &&
                  (links->why == SORT_WHY_SPAN),
              "a span of 3037000500 on one axis squares past 2^63 - 1 and errors");
    const long wide = sort_test_explicit(links, ones, 1u, far_source, 1u, near_target);
    sim_check(results,
              (wide == SORT_ERROR) && (links->why == SORT_WHY_WIDE) && (links->wide_component == 0u) &&
                  (links->needs == 9223372030926249002ULL) && (links->needs_past_64 == 0),
              "a cost of 9223372030926249001 needs K = 9223372030926249002, named, past 32 bits");
    mmgr_line_put(&results->line, "  one link across 3037000499 needs K = ");
    mmgr_line_decimal(&results->line, links->needs, 1u);
    mmgr_line_put(&results->line, "\n");
    const int far_sources[9] = {0, 0, -1518500250, 0, 0, -1518500250, 0, 0, -1518500250};
    const long over_limit = sort_test_explicit(links, ones, 3u, far_sources, 1u, near_target);
    sim_check(results, (over_limit == SORT_ERROR) && (links->why == SORT_WHY_WIDE) && (links->needs_past_64 != 0),
              "three such costs in one component need K past 64 bits, named as such");
    // 5^2 + 362^2 + 65535^2 = 4294967294: K = 2^32 - 1 fits, and one more cost unit in the component does not
    const int edge_source[3] = {0, 0, 0};
    const int edge_target[3] = {5, 362, 65535};
    const long fits = sort_test_explicit(links, ones, 1u, edge_source, 1u, edge_target);
    sim_check(results, (fits == 1L) && (links->weight[0] == 1u) && (links->cost[0] == 4294967294ULL),
              "a cost of 4294967294 gives K = 4294967295, the widest that fits, and the weight 1");
    const int edge_sources[6] = {0, 0, 0, 5, 362, 65534};
    const long over = sort_test_explicit(links, ones, 2u, edge_sources, 1u, edge_target);
    sim_check(results, (over == SORT_ERROR) && (links->why == SORT_WHY_WIDE) && (links->needs == 4294967296ULL),
              "costs of 4294967294 and 1 in one component need K = 4294967296 and error");
    mmgr_line_put(&results->line, "  costs 4294967294 and 1 need K = ");
    mmgr_line_decimal(&results->line, links->needs, 1u);
    mmgr_line_put(&results->line, "\n");
    mmgr_line_put(&results->line, "  not forced here: the gate's error when its ties pass 2^30 pairs (why ");
    mmgr_line_decimal(&results->line, SORT_WHY_GATE, 1u);
    mmgr_line_put(&results->line, "), which needs frames past what a test covers\n");
    sim_flush(results);
}

static void sort_test_reserve_bytes(SimResults *results)
{
    const unsigned long long max = sort_reserve_bytes(SORT_TEST_POINTS_MAX);
    // Each direction holds 3 places, a least length, a tie count, an offset and 2 list entries for each point. Each of
    // its 5 cells adds its header and its owner word
    const unsigned long long points = SORT_TEST_POINTS_MAX;
    const unsigned long long direction =
        platform_cell_bytes(3ULL * sizeof(int) * points) + platform_cell_bytes(sizeof(unsigned long long) * points) +
        (2ULL * platform_cell_bytes(sizeof(unsigned int) * points)) +
        platform_cell_bytes(2ULL * sizeof(unsigned int) * points);
    sim_check(results, max == (2ULL * direction),
              "the gate's cells for 6031 points are 72 bytes a point, and each of the 10 cells has its header");
    sim_check(results, sort_reserve_bytes(0u) == 0ULL, "no points reserve nothing");
    sim_check(results, sort_reserve_bytes(SORT_COUNT_MAX + 1u) == 0ULL,
              "points past the matching's bound reserve nothing");
    mmgr_line_put(&results->line, "  the gate reserves ");
    mmgr_line_decimal(&results->line, max, 1u);
    mmgr_line_put(&results->line, " bytes for 6031 points a frame, ");
    mmgr_line_decimal(&results->line, sort_reserve_bytes(1u), 1u);
    mmgr_line_put(&results->line, " for one\n");
    sim_flush(results);
}

typedef struct
{
    unsigned int *words;
    size_t count;
    size_t capacity;
} SortTestWords;

static void sort_test_put(SortTestWords *words, unsigned int word)
{
    if (words->count < words->capacity)
    {
        words->words[words->count] = word;
    }
    words->count += 1u;
}

static int sort_test_file(const char *set, const char *sample, const char *suffix, const SortTestWords *words)
{
    char path[ENGINE_PATH_CAPACITY];
    PlatformFile *const file =
        engine_sample_path(path, sizeof(path), set, sample, suffix) ? platform_file_open(path, "wb") : NULL;
    const int written =
        (file != NULL) && (words->count <= words->capacity) &&
        (platform_file_write_items(words->words, sizeof(unsigned int), words->count, file) == words->count);
    const int closed = (file != NULL) && (platform_file_close(file) == 0);
    return written && closed;
}

static int sort_test_directory(const char *set, const char *sample)
{
    char path[ENGINE_PATH_CAPACITY];
    (void)platform_folder_made(set);
    VerbaLinea formed_line_2 = mmgr_line_over(path, sizeof(path));
    mmgr_line_put(&formed_line_2, set);
    mmgr_line_put(&formed_line_2, "/");
    mmgr_line_put(&formed_line_2, sample);
    (void)mmgr_line_finish(&formed_line_2);
    const int written = (int)formed_line_2.at;
    // a non-negative length is compared whole against the capacity
    if ((written <= 0) || ((size_t)written >= sizeof(path)))
    {
        return 0;
    }
    (void)platform_folder_made(path);
    return 1;
}

// the whole file, as words; returns the words read, or SORT_TEST_NONE
static unsigned int sort_test_read(const char *set, const char *sample, const char *suffix, unsigned int *words,
                                   unsigned int capacity)
{
    char path[ENGINE_PATH_CAPACITY];
    PlatformFile *const file =
        engine_sample_path(path, sizeof(path), set, sample, suffix) ? platform_file_open(path, "rb") : NULL;
    if (file == NULL)
    {
        return SORT_TEST_NONE;
    }
    const size_t read = platform_file_read_items(words, sizeof(unsigned int), capacity, file);
    const int ended = (read < capacity) && (platform_file_ended(file) != 0);
    platform_file_close(file);
    // a count below the capacity fits unsigned int
    return ended ? (unsigned int)read : SORT_TEST_NONE;
}

static int sort_test_exists(const char *set, const char *sample, const char *suffix)
{
    char path[ENGINE_PATH_CAPACITY];
    PlatformFile *const file =
        engine_sample_path(path, sizeof(path), set, sample, suffix) ? platform_file_open(path, "rb") : NULL;
    if (file != NULL)
    {
        platform_file_close(file);
    }
    return file != NULL;
}

// the lag the .drift records at frame t + 1, carrying frame t onto it
static const int SORT_TEST_LAG[SORT_TEST_FRAMES - 1u][3] = {{0, 1, 0}, {0, 1, 1}, {1, 0, 0}, {0, -1, 0}};

static const int SORT_TEST_START[SORT_TEST_BODIES][3] = {{1, 3, 3}, {3, 20, 5}, {5, 5, 22}, {6, 22, 2}};

// each body's own step from frame t to t + 1 on top of the lag; body 3 stops after its first
static const int SORT_TEST_STEP[SORT_TEST_BODIES][3] = {{0, 1, 1}, {0, 0, 2}, {0, -1, 0}, {0, 0, -2}};

static int sort_test_step(unsigned int body, unsigned int frame, unsigned int axis)
{
    return ((body == 3u) && (frame > 0u)) ? 0 : SORT_TEST_STEP[body][axis];
}

// body b's place at frame t; frame t lists body (k + t) % 4 at index k
static void sort_test_chain_places(int places[SORT_TEST_FRAMES][SORT_TEST_BODIES][3])
{
    for (unsigned int body = 0u; body < SORT_TEST_BODIES; body += 1u)
    {
        for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
        {
            places[0][body][axis] = SORT_TEST_START[body][axis];
            for (unsigned int frame = 0u; (frame + 1u) < SORT_TEST_FRAMES; frame += 1u)
            {
                places[frame + 1u][body][axis] =
                    places[frame][body][axis] + SORT_TEST_LAG[frame][axis] + sort_test_step(body, frame, axis);
            }
        }
    }
}

// the chain's .points and a .drift of the given weights
static int sort_test_chain_write(const char *set, const char *sample, const unsigned int weights[3],
                                 SortTestWords *words)
{
    int places[SORT_TEST_FRAMES][SORT_TEST_BODIES][3];
    sort_test_chain_places(places);
    words->count = 0u;
    const unsigned int head[6] = {SORT_TEST_FRAMES, SORT_TEST_DEPTH, SORT_TEST_SIDE, SORT_TEST_SIDE, 1u, 1u};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        sort_test_put(words, head[at]);
    }
    for (unsigned int at = 0u; at < (2u + (2u * SCAN_READINGS)); at += 1u)
    {
        sort_test_put(words, 0u);
    }
    for (unsigned int frame = 0u; frame < SORT_TEST_FRAMES; frame += 1u)
    {
        sort_test_put(words, SORT_TEST_BODIES);
        for (unsigned int index = 0u; index < SORT_TEST_BODIES; index += 1u)
        {
            const int *const place = places[frame][(index + frame) % SORT_TEST_BODIES];
            // a place inside the 8 x 32 x 32 view gives a voxel below 8192
            sort_test_put(words, (unsigned int)((((place[0] * (int)SORT_TEST_SIDE) + place[1]) * (int)SORT_TEST_SIDE) +
                                                place[2]));
        }
        for (unsigned int index = 0u; index < SORT_TEST_BODIES; index += 1u)
        {
            sort_test_put(words, 7u + index);
        }
    }
    int ok = sort_test_file(set, sample, ".points", words);
    words->count = 0u;
    const unsigned int drift_head[7] = {SORT_TEST_FRAMES, SORT_TEST_DEPTH, SORT_TEST_SIDE, SORT_TEST_SIDE,
                                        weights[0],       weights[1],      weights[2]};
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        sort_test_put(words, drift_head[at]);
    }
    for (unsigned int frame = 0u; frame < SORT_TEST_FRAMES; frame += 1u)
    {
        sort_test_put(words, 100u + frame);
        for (unsigned int axis = 0u; (frame != 0u) && (axis < ENGINE_AXES); axis += 1u)
        {
            // a signed lag is written as its two's complement word
            sort_test_put(words, (unsigned int)SORT_TEST_LAG[frame - 1u][axis]);
        }
        if (frame != 0u)
        {
            sort_test_put(words, 50u);
        }
    }
    ok = ok && sort_test_file(set, sample, ".drift", words);
    return ok;
}

// a view one voxel deep and high and 2^31 - 1 wide: one point at x = 0, then one at x = 100000, and no drift; under
// 16, 1, 1 the link costs 10^10, and its component needs K = 10000000001
static int sort_test_wide_write(const char *set, const char *sample, SortTestWords *words)
{
    words->count = 0u;
    const unsigned int head[6] = {2u, 1u, 1u, 0x7FFFFFFFu, 1u, 1u};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        sort_test_put(words, head[at]);
    }
    for (unsigned int at = 0u; at < (2u + (2u * SCAN_READINGS)); at += 1u)
    {
        sort_test_put(words, 0u);
    }
    const unsigned int frames[2][3] = {{1u, 0u, 9u}, {1u, 100000u, 9u}};
    for (unsigned int frame = 0u; frame < 2u; frame += 1u)
    {
        for (unsigned int at = 0u; at < 3u; at += 1u)
        {
            sort_test_put(words, frames[frame][at]);
        }
    }
    int ok = sort_test_file(set, sample, ".points", words);
    words->count = 0u;
    const unsigned int drift[7 + 1 + 5] = {2u, 1u, 1u, 0x7FFFFFFFu, 16u, 1u, 1u, 1u, 1u, 0u, 0u, 0u, 1u};
    for (unsigned int at = 0u; at < (7u + 1u + 5u); at += 1u)
    {
        sort_test_put(words, drift[at]);
    }
    ok = ok && sort_test_file(set, sample, ".drift", words);
    return ok;
}

// the chain's .links read back: its header, each pair's counts, each source's prediction and flags, the chosen links
// following each body with their costs, the crossings recounted, and nothing past the last record
static int sort_test_chain_read(SimResults *results, const unsigned int *links, unsigned int count)
{
    int places[SORT_TEST_FRAMES][SORT_TEST_BODIES][3];
    sort_test_chain_places(places);
    const unsigned int weights[3] = {16u, 1u, 1u};
    const unsigned int header[SORT_HEADER_WORDS] = {
        SORT_TEST_FRAMES, SORT_TEST_DEPTH, SORT_TEST_SIDE, SORT_TEST_SIDE, 16u, 1u, 1u, SORT_TERMS};
    int ok = (count >= SORT_HEADER_WORDS) &&
             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = links, .other = header, .bytes = sizeof(header)) == 0);
    sim_check(results, ok, "the chain's .links opens with its frames, view, weights 16, 1, 1 and terms 1");
    unsigned int at = SORT_HEADER_WORDS;
    unsigned int predicted = 0u;
    unsigned int outside = 0u;
    unsigned int carried = 0u;
    unsigned int followed = 0u;
    unsigned int zero_cost = 0u;
    for (unsigned int frame = 0u; ok && ((frame + 1u) < SORT_TEST_FRAMES); frame += 1u)
    {
        ok = (at + SORT_PAIR_WORDS) <= count;
        const unsigned int *const record = &links[at];
        ok =
            ok && (record[0] == SORT_TEST_BODIES) && (record[1] == SORT_TEST_BODIES) && (record[4] == SORT_TEST_BODIES);
        const unsigned int pairs = ok ? record[2] : 0u;
        const unsigned long long counted[3] = {ok ? (record[5] | ((unsigned long long)record[6] << 32u)) : 0ULL,
                                               ok ? (record[7] | ((unsigned long long)record[8] << 32u)) : 0ULL,
                                               ok ? (record[9] | ((unsigned long long)record[10] << 32u)) : 0ULL};
        at += SORT_PAIR_WORDS;
        ok = ok && ((at + (SORT_SOURCE_WORDS * SORT_TEST_BODIES) + (SORT_GATE_WORDS * (size_t)pairs)) <= count);
        int source_places[SORT_TEST_BODIES][3];
        int target_places[SORT_TEST_BODIES][3];
        for (unsigned int index = 0u; ok && (index < SORT_TEST_BODIES); index += 1u)
        {
            const unsigned int body = (index + frame) % SORT_TEST_BODIES;
            const unsigned int *const source = &links[at + (SORT_SOURCE_WORDS * index)];
            unsigned int flags = (frame != 0u) ? SORT_SOURCE_CARRIED : 0u;
            const int extent[3] = {(int)SORT_TEST_DEPTH, (int)SORT_TEST_SIDE, (int)SORT_TEST_SIDE};
            for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
            {
                const int want = places[frame][body][axis] + SORT_TEST_LAG[frame][axis] +
                                 ((frame != 0u) ? sort_test_step(body, frame - 1u, axis) : 0);
                flags |= ((want < 0) || (want >= extent[axis])) ? SORT_SOURCE_OUTSIDE : 0u;
                // a prediction word is read back as the two's complement it was written as
                ok = ok && ((int)source[axis] == want);
                source_places[index][axis] = places[frame][body][axis];
                target_places[index][axis] = places[frame + 1u][(index + frame + 1u) % SORT_TEST_BODIES][axis];
            }
            ok = ok && (source[ENGINE_AXES] == flags);
            predicted += ok ? 1u : 0u;
            outside += ((flags & SORT_SOURCE_OUTSIDE) != 0u) ? 1u : 0u;
            carried += ((flags & SORT_SOURCE_CARRIED) != 0u) ? 1u : 0u;
        }
        at += SORT_SOURCE_WORDS * SORT_TEST_BODIES;
        unsigned long long retained = 0ULL;
        unsigned long long level = 0ULL;
        unsigned long long crossed = 0ULL;
        for (unsigned int one = 0u; ok && (one < pairs); one += 1u)
        {
            const unsigned int *const gate = &links[at + (SORT_GATE_WORDS * one)];
            ok = (gate[0] < SORT_TEST_BODIES) && (gate[1] < SORT_TEST_BODIES);
            if ((gate[6] & SORT_GATE_CHOSEN) == 0u)
            {
                continue;
            }
            const unsigned long long cost = gate[2] | ((unsigned long long)gate[3] << 32u);
            const unsigned int *const prediction =
                &links[at - (SORT_SOURCE_WORDS * SORT_TEST_BODIES) + (SORT_SOURCE_WORDS * gate[0])];
            const int predicted_place[3] = {(int)prediction[0], (int)prediction[1], (int)prediction[2]};
            ok = ok && (gate[1] == ((gate[0] + SORT_TEST_BODIES - 1u) % SORT_TEST_BODIES)) &&
                 (cost == sort_test_length(predicted_place, target_places[gate[1]], weights));
            followed += ok ? 1u : 0u;
            zero_cost += (ok && (cost == 0ULL)) ? 1u : 0u;
            for (unsigned int other = one + 1u; ok && (other < pairs); other += 1u)
            {
                const unsigned int *const next = &links[at + (SORT_GATE_WORDS * other)];
                if (((next[6] & SORT_GATE_CHOSEN) == 0u) || (next[5] != gate[5]))
                {
                    continue;
                }
                long long dot = 0LL;
                for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
                {
                    dot += (long long)weights[axis] *
                           (long long)(source_places[gate[0]][axis] - source_places[next[0]][axis]) *
                           (long long)(target_places[gate[1]][axis] - target_places[next[1]][axis]);
                }
                retained += (dot > 0LL) ? 1ULL : 0ULL;
                level += (dot == 0LL) ? 1ULL : 0ULL;
                crossed += (dot < 0LL) ? 1ULL : 0ULL;
            }
        }
        ok = ok && (retained == counted[0]) && (level == counted[1]) && (crossed == counted[2]);
        at += SORT_GATE_WORDS * pairs;
    }
    ok = ok && (at == count);
    sim_check(results, ok, "the chain's .links reads back whole, record by record, with nothing past its last");
    sim_check(results,
              (predicted == (SORT_TEST_BODIES * (SORT_TEST_FRAMES - 1u))) && (outside == 1u) &&
                  (carried == (SORT_TEST_BODIES * (SORT_TEST_FRAMES - 2u))),
              "each prediction is x + d_t + (x - x_prev - d_{t-1}), one outside the view, and every source after the"
              " first frame carried");
    sim_check(results, followed == (SORT_TEST_BODIES * (SORT_TEST_FRAMES - 1u)),
              "every chosen link follows its body, at the cost from its prediction");
    mmgr_line_put(&results->line, "  the chain: ");
    mmgr_line_decimal(&results->line, predicted, 1u);
    mmgr_line_put(&results->line, " predictions as drawn, ");
    mmgr_line_decimal(&results->line, outside, 1u);
    mmgr_line_put(&results->line, " outside, ");
    mmgr_line_decimal(&results->line, carried, 1u);
    mmgr_line_put(&results->line, " carried; ");
    mmgr_line_decimal(&results->line, followed, 1u);
    mmgr_line_put(&results->line, " chosen links follow their bodies, ");
    mmgr_line_decimal(&results->line, zero_cost, 1u);
    mmgr_line_put(&results->line, " of them at cost 0\n");
    sim_flush(results);
    return ok;
}

static void sort_test_walk(SimResults *results, const char *set)
{
    const unsigned int weights[3] = {16u, 1u, 1u};
    const unsigned int others[3] = {1u, 1u, 1u};
    SortTestWords words;
    words.capacity = SORT_TEST_POINTS_HEAD_WORDS + 64u;
    words.count = 0u;
    words.words = (unsigned int *)platform_cell_taken(words.capacity * sizeof(unsigned int),
                                                      platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const read = (unsigned int *)platform_cell_taken(4096u * sizeof(unsigned int),
                                                                   platform_place_g_program_owner,
                                                                   PLATFORM_TIER_TEMPORARY);
    unsigned int *const again = (unsigned int *)platform_cell_taken(4096u * sizeof(unsigned int),
                                                                    platform_place_g_program_owner,
                                                                    PLATFORM_TIER_TEMPORARY);
    const char *const names[3] = {"chain", "weighed", "wide"};
    int ok = (set != NULL) && (words.words != NULL) && (read != NULL) && (again != NULL);
    for (unsigned int at = 0u; ok && (at < 3u); at += 1u)
    {
        ok = sort_test_directory(set, names[at]);
    }
    ok = ok && sort_test_chain_write(set, "chain", weights, &words) &&
         sort_test_chain_write(set, "weighed", others, &words) && sort_test_wide_write(set, "wide", &words);
    // stale .links from an earlier run, which an erroring sample must not leave behind
    words.count = 0u;
    sort_test_put(&words, 0xDEADu);
    ok = ok && sort_test_file(set, "weighed", ".links", &words) && sort_test_file(set, "wide", ".links", &words);
    sim_check(results, ok, "the synthetic set is written: a chain, a chain of other weights, and a wide pair");
    char displayed[ENGINE_PATH_CAPACITY];
    if (ok && engine_sample_path(displayed, sizeof(displayed), set, "chain", ".links"))
    {
        mmgr_line_put(&results->line, "  the chain's .links, by the restated engine_sample_path: ");
        mmgr_line_put(&results->line, displayed);
        mmgr_line_put(&results->line, "\n");
    }
    unsigned int max = 0u;
    char *const every[3] = {(char *)"chain", (char *)"weighed", (char *)"wide"};
    char *const missing[1] = {(char *)"absent"};
    sim_check(results, ok && sort_points_max(set, every, 3u, &max) && (max == SORT_TEST_BODIES),
              "the max points a frame over the synthetic set is 4");
    sim_check(results, ok && (sort_points_max(set, missing, 1u, &max) == 0),
              "a sample with no .points gives no max points a frame");
    sim_flush(results);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    const unsigned long long voxel_pm[3] = {1625000ULL, 406250ULL, 406250ULL};
    SortRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = sizeof(request), .val = 0);
    request.set = set;
    request.samples = every;
    request.count = 1u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request.voxel_pm, .src = voxel_pm, .bytes = sizeof(voxel_pm));
    request.error = &error;
    platform_line_flushed();
    const long alone = ok ? sort_link_set(&request) : SORT_ERROR;
    platform_line_flushed();
    sim_check(results, alone == 0L, "the chain alone sorts");
    const unsigned int count = (alone == 0L) ? sort_test_read(set, "chain", ".links", read, 4096u) : SORT_TEST_NONE;
    ok = (count != SORT_TEST_NONE) && sort_test_chain_read(results, read, count);
    request.count = 3u;
    const long all = ok ? sort_link_set(&request) : 0L;
    platform_line_flushed();
    const unsigned int count_again = sort_test_read(set, "chain", ".links", again, 4096u);
    sim_check(results, all == SORT_ERROR, "a set with an erroring sample errors");
    sim_check(results,
              (count_again == count) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = read, .other = again,
                                                    .bytes = (size_t)count * sizeof(unsigned int)) == 0),
              "the chain's .links, sorted again beside erroring samples, is the same to the word");
    sim_check(results, sort_test_exists(set, "weighed", ".links") == 0,
              "a .drift of weights 1, 1, 1 under voxel_pm's 16, 1, 1 errors and leaves no .links");
    sim_check(results, sort_test_exists(set, "wide", ".links") == 0,
              "a component needing K = 10000000001 errors and leaves no .links");
    request.count = 0u;
    sim_check(results, sort_link_set(&request) == SORT_ERROR, "a set of no samples errors");
    sim_check(results, sort_link_set(NULL) == SORT_ERROR, "no request errors");
    platform_cell_released(words.words, platform_place_g_program_owner);
    platform_cell_released(read, platform_place_g_program_owner);
    platform_cell_released(again, platform_place_g_program_owner);
}

// the distances' levels as the host works them, apart from the pooling: a distance's pooled share is the least, over
// every start at or before it, of the max, over every end at or after it, of the summed firsts over the summed pairs
// from start to end (the min-max form of the regression that never rises), and its level is the number of distinct
// shares above its own. The sums are below 2^32. Every cross product fits 64 bits
static void sort_test_levels(const SortFirstCount *counts, unsigned int count, unsigned long long *levels)
{
    unsigned long long firsts[SORT_TEST_DISTANCES_MAX];
    unsigned long long pairs[SORT_TEST_DISTANCES_MAX];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        firsts[at] = 0ULL;
        pairs[at] = 0ULL;
        for (unsigned int start = 0u; start <= at; start += 1u)
        {
            unsigned long long max_firsts = 0ULL;
            unsigned long long max_pairs = 0ULL;
            unsigned long long summed_firsts = 0ULL;
            unsigned long long summed_pairs = 0ULL;
            for (unsigned int end = start; end < count; end += 1u)
            {
                summed_firsts += counts[end].firsts;
                summed_pairs += counts[end].pairs;
                const int above = (max_pairs == 0ULL) || ((summed_firsts * max_pairs) > (max_firsts * summed_pairs));
                max_firsts = ((end >= at) && above) ? summed_firsts : max_firsts;
                max_pairs = ((end >= at) && above) ? summed_pairs : max_pairs;
            }
            const int below = (pairs[at] == 0ULL) || ((max_firsts * pairs[at]) < (firsts[at] * max_pairs));
            firsts[at] = below ? max_firsts : firsts[at];
            pairs[at] = below ? max_pairs : pairs[at];
        }
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        levels[at] = 0ULL;
        for (unsigned int other = 0u; other < count; other += 1u)
        {
            if ((firsts[other] * pairs[at]) <= (firsts[at] * pairs[other]))
            {
                continue;
            }
            // a share above this one counts once, at its first distance
            int earlier = 0;
            for (unsigned int before = 0u; before < other; before += 1u)
            {
                earlier = earlier || ((firsts[before] * pairs[other]) == (firsts[other] * pairs[before]));
            }
            levels[at] += (earlier == 0) ? 1ULL : 0ULL;
        }
    }
}

// sort_first_pool: a hand count, two counts whose cross products pass 64 bits, the errors, and drawn counts checked
// against the host's min-max levels
static void sort_test_first_pool(SimResults *results)
{
    SortFirstCount hand[8] = {{0ULL, 5ULL, 5ULL, 99ULL}, {1ULL, 3ULL, 4ULL, 99ULL}, {2ULL, 4ULL, 4ULL, 99ULL},
                              {3ULL, 0ULL, 1ULL, 99ULL}, {5ULL, 1ULL, 2ULL, 99ULL}, {7ULL, 1ULL, 1ULL, 99ULL},
                              {9ULL, 1ULL, 2ULL, 99ULL}, {11ULL, 0ULL, 3ULL, 99ULL}};
    const unsigned long long hand_levels[8] = {0ULL, 1ULL, 1ULL, 2ULL, 2ULL, 2ULL, 2ULL, 3ULL};
    unsigned long long blocks = 0ULL;
    unsigned long long levels = 0ULL;
    int ok = sort_first_pool(hand, 8ULL, &blocks, &levels) && (blocks == 5ULL) && (levels == 4ULL);
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        ok = ok && (hand[at].level == hand_levels[at]);
    }
    sim_check(results, ok,
              "a hand count pools 1 with 2 at 7/8 and 3, 5 and 7 at 1/2; 9 stays its own block at 1/2 and"
              " shares their level: 5 blocks at 4 levels");
    // 411991917161190546 / 910402092372200759 is above 839884193750092557 / 2185629813747135544, and the two pool;
    // taken mod 2^64 the cross products point the other way
    SortFirstCount above[2] = {{4ULL, 839884193750092557ULL, 2185629813747135544ULL, 99ULL},
                               {9ULL, 411991917161190546ULL, 910402092372200759ULL, 99ULL}};
    ok = sort_first_pool(above, 2ULL, &blocks, &levels) && (blocks == 1ULL) && (levels == 1ULL) &&
         (above[0].level == 0ULL) && (above[1].level == 0ULL);
    sim_check(results, ok, "a share above the one before it by cross products past 64 bits pools with it");
    // 219052283299494059 / 554932194672511887 is below 956727707341997303 / 964240444945033050, a level of its own;
    // taken mod 2^64 the cross products point the other way
    SortFirstCount below[2] = {{4ULL, 956727707341997303ULL, 964240444945033050ULL, 99ULL},
                               {9ULL, 219052283299494059ULL, 554932194672511887ULL, 99ULL}};
    ok = sort_first_pool(below, 2ULL, &blocks, &levels) && (blocks == 2ULL) && (levels == 2ULL) &&
         (below[0].level == 0ULL) && (below[1].level == 1ULL);
    sim_check(results, ok, "a share below the one before it by cross products past 64 bits opens a level");
    SortFirstCount none[1] = {{0ULL, 0ULL, 0ULL, 99ULL}};
    SortFirstCount over[1] = {{0ULL, 3ULL, 2ULL, 99ULL}};
    SortFirstCount same[2] = {{4ULL, 1ULL, 1ULL, 99ULL}, {4ULL, 1ULL, 2ULL, 99ULL}};
    SortFirstCount down[2] = {{5ULL, 1ULL, 1ULL, 99ULL}, {4ULL, 1ULL, 1ULL, 99ULL}};
    SortFirstCount over_limit[2] = {{0ULL, 1ULL, 0x8000000000000000ULL, 99ULL},
                                    {1ULL, 1ULL, 0x8000000000000000ULL, 99ULL}};
    sim_check(results, sort_first_pool(none, 1ULL, &blocks, &levels) == 0, "a distance with no pairs errors");
    sim_check(results, sort_first_pool(over, 1ULL, &blocks, &levels) == 0, "more firsts than pairs error");
    sim_check(results, sort_first_pool(same, 2ULL, &blocks, &levels) == 0, "a distance given twice errors");
    sim_check(results, sort_first_pool(down, 2ULL, &blocks, &levels) == 0, "distances out of order error");
    sim_check(results,
              (sort_first_pool(over_limit, 2ULL, &blocks, &levels) == 0) && (over_limit[0].level == 99ULL) &&
                  (over_limit[1].level == 99ULL),
              "pairs summing to 2^64 error and set no level");
    sim_check(results, sort_first_pool(hand, 8ULL, NULL, &levels) == 0, "nowhere to write the blocks errors");
    blocks = 7ULL;
    levels = 7ULL;
    sim_check(results, (sort_first_pool(NULL, 0ULL, &blocks, &levels) == 1) && (blocks == 0ULL) && (levels == 0ULL),
              "no distances pool into no blocks at no levels");
    SortFirstCount drawn[SORT_TEST_POOL_DRAWN_MAX];
    unsigned long long host[SORT_TEST_POOL_DRAWN_MAX];
    unsigned long long distances = 0ULL;
    unsigned long long all_blocks = 0ULL;
    unsigned long long all_levels = 0ULL;
    ok = 1;
    for (unsigned int draw = 0u; draw < SORT_TEST_POOL_DRAWS; draw += 1u)
    {
        const unsigned long long key = 0x9001ULL + draw;
        // a draw below 30, plus one, fits unsigned int
        const unsigned int count = 1u + (unsigned int)sim_draw_below(key, 0ULL, SORT_TEST_POOL_DRAWN_MAX);
        unsigned long long length = 0ULL;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            length += 1ULL + sim_draw_below(key, 1ULL + (3ULL * at), 5ULL);
            drawn[at].length = length;
            drawn[at].pairs = 1ULL + sim_draw_below(key, 2ULL + (3ULL * at), 9ULL);
            drawn[at].firsts = sim_draw_below(key, 3ULL + (3ULL * at), drawn[at].pairs + 1ULL);
            drawn[at].level = 99ULL;
        }
        sort_test_levels(drawn, count, host);
        const int pooled = sort_first_pool(drawn, count, &blocks, &levels);
        unsigned long long max = 0ULL;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            ok = ok && pooled && (drawn[at].level == host[at]);
            max = (host[at] > max) ? host[at] : max;
        }
        ok = ok && (levels == (max + 1ULL)) && (blocks >= levels) && (blocks <= count);
        distances += count;
        all_blocks += blocks;
        all_levels += levels;
    }
    sim_check(results, ok, "drawn counts pool to the host's min-max levels, distance by distance");
    mmgr_line_put(&results->line, "  sort_first_pool: ");
    mmgr_line_decimal(&results->line, SORT_TEST_POOL_DRAWS, 1u);
    mmgr_line_put(&results->line, " drawn counts of ");
    mmgr_line_decimal(&results->line, distances, 1u);
    mmgr_line_put(&results->line, " distances pooled into ");
    mmgr_line_decimal(&results->line, all_blocks, 1u);
    mmgr_line_put(&results->line, " blocks at ");
    mmgr_line_decimal(&results->line, all_levels, 1u);
    mmgr_line_put(&results->line, " levels, each the host's\n");
    sim_flush(results);
}

typedef struct
{
    unsigned int counts[SORT_TEST_FIRST_FRAMES];
    int places[SORT_TEST_FIRST_FRAMES][SORT_TEST_FIRST_POINTS][3];
    int lags[SORT_TEST_FIRST_FRAMES][3];
} SortTestDrawn;

// O7's drawn sample: each frame at max 5 points on distinct voxels of the view, frame 7 none, and each frame after
// the first a lag drawn in -1 to 1 on each axis
static void sort_test_first_draw(SortTestDrawn *drawn)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = drawn, .bytes = sizeof(*drawn), .val = 0);
    const unsigned long long key = 0xF1257ULL;
    unsigned long long counter = 0ULL;
    for (unsigned int frame = 0u; frame < SORT_TEST_FIRST_FRAMES; frame += 1u)
    {
        // a draw below 5, plus one, fits unsigned int
        const unsigned int count = (frame == SORT_TEST_FIRST_EMPTY)
                                       ? 0u
                                       : (1u + (unsigned int)sim_draw_below(key, counter, SORT_TEST_FIRST_POINTS));
        counter += 1ULL;
        unsigned char taken[SORT_TEST_FIRST_VOXELS];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = taken, .bytes = sizeof(taken), .val = 0);
        for (unsigned int point = 0u; point < count; point += 1u)
        {
            unsigned int voxel = SORT_TEST_FIRST_VOXELS;
            while ((voxel == SORT_TEST_FIRST_VOXELS) || (taken[voxel] != 0u))
            {
                // a draw below the view's 128 voxels fits unsigned int
                voxel = (unsigned int)sim_draw_below(key, counter, SORT_TEST_FIRST_VOXELS);
                counter += 1ULL;
            }
            taken[voxel] = 1u;
            const unsigned int plane = SORT_TEST_FIRST_SIDE * SORT_TEST_FIRST_SIDE;
            drawn->places[frame][point][0] = (int)(voxel / plane);
            drawn->places[frame][point][1] = (int)((voxel % plane) / SORT_TEST_FIRST_SIDE);
            drawn->places[frame][point][2] = (int)(voxel % SORT_TEST_FIRST_SIDE);
        }
        for (unsigned int axis = 0u; (frame != 0u) && (axis < ENGINE_AXES); axis += 1u)
        {
            drawn->lags[frame][axis] = (int)sim_draw_below(key, counter, 3ULL) - 1;
            counter += 1ULL;
        }
        drawn->counts[frame] = count;
    }
}

// the drawn sample's .points and a .drift of the weights 16, 1, 1
static int sort_test_first_write(const char *set, const char *sample, const SortTestDrawn *drawn, SortTestWords *words)
{
    words->count = 0u;
    const unsigned int head[6] = {
        SORT_TEST_FIRST_FRAMES, SORT_TEST_FIRST_DEPTH, SORT_TEST_FIRST_SIDE, SORT_TEST_FIRST_SIDE, 1u, 1u};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        sort_test_put(words, head[at]);
    }
    for (unsigned int at = 0u; at < (2u + (2u * SCAN_READINGS)); at += 1u)
    {
        sort_test_put(words, 0u);
    }
    for (unsigned int frame = 0u; frame < SORT_TEST_FIRST_FRAMES; frame += 1u)
    {
        sort_test_put(words, drawn->counts[frame]);
        for (unsigned int point = 0u; point < drawn->counts[frame]; point += 1u)
        {
            const int *const place = drawn->places[frame][point];
            // a place inside the 2 x 8 x 8 view gives a voxel below 128
            sort_test_put(words, (unsigned int)((((place[0] * (int)SORT_TEST_FIRST_SIDE) + place[1]) *
                                                 (int)SORT_TEST_FIRST_SIDE) +
                                                place[2]));
        }
        for (unsigned int point = 0u; point < drawn->counts[frame]; point += 1u)
        {
            sort_test_put(words, 3u + point);
        }
    }
    int ok = sort_test_file(set, sample, ".points", words);
    words->count = 0u;
    const unsigned int drift_head[7] = {
        SORT_TEST_FIRST_FRAMES, SORT_TEST_FIRST_DEPTH, SORT_TEST_FIRST_SIDE, SORT_TEST_FIRST_SIDE, 16u, 1u, 1u};
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        sort_test_put(words, drift_head[at]);
    }
    for (unsigned int frame = 0u; frame < SORT_TEST_FIRST_FRAMES; frame += 1u)
    {
        sort_test_put(words, 100u + frame);
        for (unsigned int axis = 0u; (frame != 0u) && (axis < ENGINE_AXES); axis += 1u)
        {
            // a signed lag is written as its two's complement word
            sort_test_put(words, (unsigned int)drawn->lags[frame][axis]);
        }
        if (frame != 0u)
        {
            sort_test_put(words, 50u);
        }
    }
    ok = ok && sort_test_file(set, sample, ".drift", words);
    return ok;
}

// O7's count of the plain .links as the host takes it: each distinct distance, in ascending order, with its gate pairs
// and its first-rank ones. Returns the distances, or SORT_TEST_NONE when the .links does not walk or they pass the
// capacity
static unsigned int sort_test_first_count(const unsigned int *links, unsigned int count, SortFirstCount *counts)
{
    unsigned int distinct = 0u;
    unsigned int at = SORT_HEADER_WORDS;
    int ok = count >= SORT_HEADER_WORDS;
    for (unsigned int frame = 0u; ok && ((frame + 1u) < SORT_TEST_FIRST_FRAMES); frame += 1u)
    {
        ok = (at + SORT_PAIR_WORDS) <= count;
        const unsigned int sources = ok ? links[at] : 0u;
        const unsigned int pairs = ok ? links[at + 2u] : 0u;
        at += SORT_PAIR_WORDS + (SORT_SOURCE_WORDS * sources);
        ok = ok && ((at + (SORT_GATE_WORDS * pairs)) <= count);
        for (unsigned int pair = 0u; ok && (pair < pairs); pair += 1u)
        {
            const unsigned int *const gate = &links[at + (SORT_GATE_WORDS * pair)];
            const unsigned long long length = gate[2] | ((unsigned long long)gate[3] << 32u);
            unsigned int place = 0u;
            while ((place < distinct) && (counts[place].length < length))
            {
                place += 1u;
            }
            if ((place == distinct) || (counts[place].length != length))
            {
                ok = distinct < SORT_TEST_DISTANCES_MAX;
                if (ok == 0)
                {
                    break;
                }
                for (unsigned int moved = distinct; moved > place; moved -= 1u)
                {
                    counts[moved] = counts[moved - 1u];
                }
                counts[place].length = length;
                counts[place].firsts = 0ULL;
                counts[place].pairs = 0ULL;
                counts[place].level = 0ULL;
                distinct += 1u;
            }
            counts[place].firsts += ((gate[6] & SORT_GATE_FORWARD) != 0u) ? 1ULL : 0ULL;
            counts[place].pairs += 1ULL;
        }
        at += SORT_GATE_WORDS * pairs;
    }
    return (ok && (at == count)) ? distinct : SORT_TEST_NONE;
}

typedef struct
{
    unsigned long long pairs;
    unsigned long long gate;
    unsigned long long changed;
    unsigned long long components;
    unsigned long long enumerated;
    unsigned long long chosen;
} SortTestFirstSums;

// one frame pair of the pooled .links against the plain one: the pair's counts, its source records word for word, each
// gate pair's source, target, component and flags but the chosen one the plain's, its cost its distance's level, its
// weight K - cost, the chosen links one to one and as many as any matching admits, each component's max links at its
// least cost, and the crossings recounted
static int sort_test_first_pair(const SortTestDrawn *drawn, unsigned int frame, const unsigned int *plain,
                                const unsigned int *pooled, const SortFirstCount *counts, unsigned int distinct,
                                const unsigned long long *levels, SortTestFirstSums *sums)
{
    const unsigned int sources = drawn->counts[frame];
    const unsigned int targets = drawn->counts[frame + 1u];
    int ok =
        (plain[0] == sources) && (plain[1] == targets) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = plain, .other = pooled, .bytes = 4u * sizeof(unsigned int)) == 0) &&
        (plain[2] <= SORT_TEST_FIRST_PAIRS_MAX) && (plain[3] <= plain[2]);
    const unsigned int pairs = ok ? plain[2] : 0u;
    const unsigned int components = ok ? plain[3] : 0u;
    ok = ok && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &plain[SORT_PAIR_WORDS], .other = &pooled[SORT_PAIR_WORDS],
                           .bytes = SORT_SOURCE_WORDS * (size_t)sources * sizeof(unsigned int)) == 0);
    const unsigned int *const plain_gate = &plain[SORT_PAIR_WORDS + (SORT_SOURCE_WORDS * sources)];
    const unsigned int *const gate = &pooled[SORT_PAIR_WORDS + (SORT_SOURCE_WORDS * sources)];
    unsigned int source[SORT_TEST_FIRST_PAIRS_MAX];
    unsigned int target[SORT_TEST_FIRST_PAIRS_MAX];
    unsigned long long cost[SORT_TEST_FIRST_PAIRS_MAX];
    unsigned int flags[SORT_TEST_FIRST_PAIRS_MAX];
    unsigned long long need[SORT_TEST_FIRST_PAIRS_MAX];
    for (unsigned int pair = 0u; pair < SORT_TEST_FIRST_PAIRS_MAX; pair += 1u)
    {
        need[pair] = 1ULL;
    }
    for (unsigned int pair = 0u; ok && (pair < pairs); pair += 1u)
    {
        const unsigned int *const was = &plain_gate[SORT_GATE_WORDS * pair];
        const unsigned int *const now = &gate[SORT_GATE_WORDS * pair];
        const unsigned long long length = was[2] | ((unsigned long long)was[3] << 32u);
        unsigned int place = 0u;
        while ((place < distinct) && (counts[place].length != length))
        {
            place += 1u;
        }
        source[pair] = now[0];
        target[pair] = now[1];
        cost[pair] = now[2] | ((unsigned long long)now[3] << 32u);
        flags[pair] = now[6];
        ok = (now[0] == was[0]) && (now[1] == was[1]) && (now[0] < sources) && (now[1] < targets) &&
             (now[5] == was[5]) && (now[5] < components) && (((now[6] ^ was[6]) & ~SORT_GATE_CHOSEN) == 0u) &&
             (place < distinct) && (cost[pair] == levels[place]);
        need[ok ? now[5] : 0u] += ok ? cost[pair] : 0ULL;
        sums->changed += (((now[6] ^ was[6]) & SORT_GATE_CHOSEN) != 0u) ? 1ULL : 0ULL;
    }
    for (unsigned int pair = 0u; ok && (pair < pairs); pair += 1u)
    {
        const unsigned int *const now = &gate[SORT_GATE_WORDS * pair];
        ok = (need[now[5]] - cost[pair]) == now[4];
    }
    unsigned char source_used[SORT_TEST_FIRST_POINTS];
    unsigned char target_used[SORT_TEST_FIRST_POINTS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = source_used, .bytes = sizeof(source_used), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = target_used, .bytes = sizeof(target_used), .val = 0);
    unsigned int chosen = 0u;
    for (unsigned int pair = 0u; ok && (pair < pairs); pair += 1u)
    {
        if ((flags[pair] & SORT_GATE_CHOSEN) == 0u)
        {
            continue;
        }
        ok = (source_used[source[pair]] == 0u) && (target_used[target[pair]] == 0u);
        source_used[source[pair]] = 1u;
        target_used[target[pair]] = 1u;
        chosen += 1u;
    }
    SortLinks links;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &links, .bytes = sizeof(links), .val = 0);
    links.pairs = pairs;
    links.source = source;
    links.target = target;
    links.cost = cost;
    links.flags = flags;
    ok = ok && (pooled[4] == chosen) && (sort_test_max_links(&links, sources, targets) == chosen);
    unsigned long long counted[3] = {0ULL, 0ULL, 0ULL};
    for (unsigned int component = 0u; ok && (component < components); component += 1u)
    {
        unsigned int members[SORT_TEST_FIRST_PAIRS_MAX];
        unsigned int count = 0u;
        unsigned int chosen_links = 0u;
        unsigned long long chosen_cost = 0ULL;
        for (unsigned int pair = 0u; pair < pairs; pair += 1u)
        {
            if (gate[(SORT_GATE_WORDS * pair) + 5u] != component)
            {
                continue;
            }
            members[count] = pair;
            count += 1u;
            chosen_links += ((flags[pair] & SORT_GATE_CHOSEN) != 0u) ? 1u : 0u;
            chosen_cost += ((flags[pair] & SORT_GATE_CHOSEN) != 0u) ? cost[pair] : 0ULL;
        }
        EMBED_CALL(memor.set, MemoriaCfg, .dst = source_used, .bytes = sizeof(source_used), .val = 0);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = target_used, .bytes = sizeof(target_used), .val = 0);
        SortTestEnumeration enumeration = {&links, members, count, source_used, target_used, 0u, 0ULL};
        sort_test_enumerate(&enumeration, 0u, 0u, 0ULL);
        ok = (count != 0u) && (enumeration.best_links == chosen_links) && (enumeration.best_cost == chosen_cost);
        for (unsigned int one = 0u; ok && (one < count); one += 1u)
        {
            const unsigned int a = members[one];
            for (unsigned int other = one + 1u; ((flags[a] & SORT_GATE_CHOSEN) != 0u) && (other < count); other += 1u)
            {
                const unsigned int b = members[other];
                if ((flags[b] & SORT_GATE_CHOSEN) == 0u)
                {
                    continue;
                }
                const int *const source_a = drawn->places[frame][source[a]];
                const int *const source_b = drawn->places[frame][source[b]];
                const int *const target_a = drawn->places[frame + 1u][target[a]];
                const int *const target_b = drawn->places[frame + 1u][target[b]];
                const long long dot = (16LL * (source_a[0] - source_b[0]) * (target_a[0] - target_b[0])) +
                                      ((long long)(source_a[1] - source_b[1]) * (target_a[1] - target_b[1])) +
                                      ((long long)(source_a[2] - source_b[2]) * (target_a[2] - target_b[2]));
                counted[(dot > 0LL) ? 0 : ((dot == 0LL) ? 1 : 2)] += 1ULL;
            }
        }
        sums->enumerated += ok ? 1ULL : 0ULL;
    }
    for (unsigned int at = 0u; ok && (at < 3u); at += 1u)
    {
        ok = (pooled[5u + (2u * at)] | ((unsigned long long)pooled[6u + (2u * at)] << 32u)) == counted[at];
    }
    sums->pairs += 1ULL;
    sums->gate += pairs;
    sums->components += components;
    sums->chosen += chosen;
    return ok;
}

// the drawn sample sorted twice, as plain (the first pass alone) and as pooled (O7): the pooled .links is the plain's
// with O7's term in its header, every frame pair checked against the host by sort_test_first_pair. A sample that
// errors in its first pass still leaves no .links with O7 on
static void sort_test_first_walk(SimResults *results, const char *set)
{
    SortTestDrawn *const drawn =
        (SortTestDrawn *)platform_cell_taken(sizeof(SortTestDrawn), platform_place_g_program_owner,
                                             PLATFORM_TIER_TEMPORARY);
    SortTestWords words;
    words.capacity = SORT_TEST_POINTS_HEAD_WORDS + 1024u;
    words.count = 0u;
    words.words = (unsigned int *)platform_cell_taken(words.capacity * sizeof(unsigned int),
                                                      platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const plain = (unsigned int *)platform_cell_taken(SORT_TEST_LINKS_CAPACITY * sizeof(unsigned int),
                                                                    platform_place_g_program_owner,
                                                                    PLATFORM_TIER_TEMPORARY);
    unsigned int *const pooled = (unsigned int *)platform_cell_taken(SORT_TEST_LINKS_CAPACITY * sizeof(unsigned int),
                                                                     platform_place_g_program_owner,
                                                                     PLATFORM_TIER_TEMPORARY);
    SortFirstCount *const counts = (SortFirstCount *)platform_cell_taken(
        SORT_TEST_DISTANCES_MAX * sizeof(SortFirstCount), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const levels = (unsigned long long *)platform_cell_taken(
        SORT_TEST_DISTANCES_MAX * sizeof(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = (set != NULL) && (drawn != NULL) && (words.words != NULL) && (plain != NULL) && (pooled != NULL) &&
             (counts != NULL) && (levels != NULL);
    if (ok)
    {
        sort_test_first_draw(drawn);
    }
    ok = ok && sort_test_directory(set, "plain") && sort_test_directory(set, "pooled") &&
         sort_test_first_write(set, "plain", drawn, &words) && sort_test_first_write(set, "pooled", drawn, &words);
    sim_check(results, ok, "O7's drawn sample is written twice, as plain and as pooled");
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    const unsigned long long voxel_pm[3] = {1625000ULL, 406250ULL, 406250ULL};
    char *const plain_name[1] = {(char *)"plain"};
    char *const pooled_name[1] = {(char *)"pooled"};
    char *const wide_name[1] = {(char *)"wide"};
    SortRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = sizeof(request), .val = 0);
    request.set = set;
    request.samples = plain_name;
    request.count = 1u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request.voxel_pm, .src = voxel_pm, .bytes = sizeof(voxel_pm));
    request.error = &error;
    platform_line_flushed();
    const long first_pass = ok ? sort_link_set(&request) : SORT_ERROR;
    request.samples = pooled_name;
    request.first = 1u;
    const long second_pass = ok ? sort_link_set(&request) : SORT_ERROR;
    platform_line_flushed();
    sim_check(results, (first_pass == 0L) && (second_pass == 0L), "the drawn sample sorts plain and with O7");
    const unsigned int plain_count =
        (first_pass == 0L) ? sort_test_read(set, "plain", ".links", plain, SORT_TEST_LINKS_CAPACITY) : SORT_TEST_NONE;
    const unsigned int pooled_count = (second_pass == 0L)
                                          ? sort_test_read(set, "pooled", ".links", pooled, SORT_TEST_LINKS_CAPACITY)
                                          : SORT_TEST_NONE;
    ok = (plain_count != SORT_TEST_NONE) && (pooled_count == plain_count) &&
         (EMBED_CALL(memor.cmp, MemoriaCfg, .src = plain, .other = pooled, .bytes = 7u * sizeof(unsigned int)) == 0) &&
         (plain[7] == SORT_TERMS) && (pooled[7] == (SORT_TERMS | SORT_TERM_FIRST));
    sim_check(results, ok, "the pooled .links is the plain's length, its header the plain's with O7's term 8 added");
    const unsigned int distinct = ok ? sort_test_first_count(plain, plain_count, counts) : SORT_TEST_NONE;
    ok = ok && (distinct != SORT_TEST_NONE);
    if (ok)
    {
        sort_test_levels(counts, distinct, levels);
    }
    SortTestFirstSums sums;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &sums, .bytes = sizeof(sums), .val = 0);
    unsigned int at = SORT_HEADER_WORDS;
    for (unsigned int frame = 0u; ok && ((frame + 1u) < SORT_TEST_FIRST_FRAMES); frame += 1u)
    {
        ok = sort_test_first_pair(drawn, frame, &plain[at], &pooled[at], counts, distinct, levels, &sums);
        at += SORT_PAIR_WORDS + (SORT_SOURCE_WORDS * drawn->counts[frame]) + (SORT_GATE_WORDS * plain[at + 2u]);
    }
    ok = ok && (at == plain_count);
    sim_check(results, ok,
              "every pooled frame pair is the host's: the plain pair's gate and source records, each cost"
              " its distance's level, K - cost, and the chosen links the max links at the least cost");
    sim_check(results, ok && (sums.enumerated == sums.components), "every drawn component is enumerated");
    sim_check(results, sums.changed != 0ULL, "O7 changes chosen links of the drawn sample's first pass");
    unsigned long long max = 0ULL;
    for (unsigned int one = 0u; ok && (one < distinct); one += 1u)
    {
        max = (levels[one] > max) ? levels[one] : max;
    }
    mmgr_line_put(&results->line, "  O7's drawn sample: ");
    mmgr_line_decimal(&results->line, sums.pairs, 1u);
    mmgr_line_put(&results->line, " frame pairs, ");
    mmgr_line_decimal(&results->line, sums.gate, 1u);
    mmgr_line_put(&results->line, " gate pairs at ");
    mmgr_line_decimal(&results->line, ok ? distinct : 0u, 1u);
    mmgr_line_put(&results->line, " distances pooled to ");
    mmgr_line_decimal(&results->line, ok ? (max + 1ULL) : 0ULL, 1u);
    mmgr_line_put(&results->line, " levels; ");
    mmgr_line_decimal(&results->line, sums.components, 1u);
    mmgr_line_put(&results->line, " components, all enumerated; ");
    mmgr_line_decimal(&results->line, sums.chosen, 1u);
    mmgr_line_put(&results->line, " chosen, ");
    mmgr_line_decimal(&results->line, sums.changed, 1u);
    mmgr_line_put(&results->line, " chosen flags changed from the first pass\n");
    sim_flush(results);
    // a stale .links, which the wide sample's error in its first pass must remove with O7 on too
    words.count = 0u;
    sort_test_put(&words, 0xDEADu);
    const int stale = (set != NULL) && (words.words != NULL) && sort_test_file(set, "wide", ".links", &words);
    request.samples = wide_name;
    const long wide = stale ? sort_link_set(&request) : 0L;
    platform_line_flushed();
    sim_check(results, stale && (wide == SORT_ERROR) && (sort_test_exists(set, "wide", ".links") == 0),
              "with O7 on, a component needing K = 10000000001 errors in the first pass and leaves no .links");
    platform_cell_released(drawn, platform_place_g_program_owner);
    platform_cell_released(words.words, platform_place_g_program_owner);
    platform_cell_released(plain, platform_place_g_program_owner);
    platform_cell_released(pooled, platform_place_g_program_owner);
    platform_cell_released(counts, platform_place_g_program_owner);
    platform_cell_released(levels, platform_place_g_program_owner);
}

int program_main(int count, char **arguments)
{
    char line_buffer[SIM_LINE_CAPACITY];
    SimResults results;
    sim_open(&results, line_buffer);
    const int admitted =
        sim_job_submit(&results, "sort_test", count, arguments, sort_reserve_bytes(SORT_TEST_POINTS_MAX));
    SortLinks links;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &links, .bytes = sizeof(links), .val = 0);
    if (admitted != 0)
    {
        sort_test_reserve_bytes(&results);
        sim_check(&results, sort_reserve(SORT_TEST_POINTS_MAX), "the gate's cells for 6031 points are taken");
        sort_test_small_frames(&results, &links);
        sort_test_pile(&results, &links);
        sort_test_lattice(&results, &links);
        sort_test_outside(&results, &links);
        sort_test_small_draws(&results, &links);
        sort_test_large(&results, &links);
        sort_test_errors(&results, &links);
        sort_test_walk(&results, (count > 1) ? arguments[1] : NULL);
        sort_test_first_pool(&results);
        sort_test_first_walk(&results, (count > 1) ? arguments[1] : NULL);
    }
    sort_links_release(&links);
    sort_release();
    return sim_close(&results, "sort test");
}
