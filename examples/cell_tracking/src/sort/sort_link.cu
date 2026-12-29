// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#include "base/error_frame/error_note.h"
#include "platform/platform.h"
#include "../../../../src/cu/engine/nbody/heaviest_matching/heaviest_matching.h"
#include "drift.h"
#include "scan.h"
#include "sort.h"

#include "platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"

#define SORT_THREADS 256u

// the gate reads two ways: forward, each prediction against the targets; backward, each target against the
// predictions. A direction stores its places, their least lengths, their tie counts, the ties' offsets and the tie list
#define SORT_DIRECTIONS 2u

#define SORT_SLICES_A_DIRECTION 5u

#define SORT_SLICES (SORT_SLICES_A_DIRECTION * SORT_DIRECTIONS)

// a tie list stores twice the capacity, and pass 2 fills it a batch of items at a time. One item's ties are at max the
// other frame's points, at max the capacity. Every batch takes at least one item
#define SORT_LIST_CAPACITY(capacity_) (2ULL * (unsigned long long)(capacity_))

// the weighted sum of the squared spans is at max 2^63 - 1, and so is every gate length and every crossing dot
#define SORT_LENGTH_MAX 0x7FFFFFFFFFFFFFFFULL

#define SORT_NONE 0xFFFFFFFFu

// .points opens with frames, depth, height, width, the residual's limbs and the contrast's bits, then the set's
// readings and its cumulative count; a frame is its count, each point's voxel, then each point's levels
#define SORT_POINTS_HEADER_WORDS 6u

// .drift opens with frames, depth, height, width and the three weights; a frame is its positive voxels, and every frame
// after the first the lag (z, y, x) carrying the previous frame onto it and the agreement at that lag
#define SORT_DRIFT_HEADER_WORDS 7u

typedef struct
{
    unsigned int w[ENGINE_AXES];
} SortWeights;

typedef struct
{
    unsigned int capacity;
    int *places[SORT_DIRECTIONS];
    unsigned long long *least[SORT_DIRECTIONS];
    unsigned int *ties[SORT_DIRECTIONS];
    unsigned int *offsets[SORT_DIRECTIONS];
    unsigned int *list[SORT_DIRECTIONS];
} SortResident;

static SortResident s_sort_resident;

// the weighted squared length between two places. Each difference is at max its axis's span. Once the span check
// passed every term and their sum are at max 2^63 - 1
EMBED_HOST_DEVICE static unsigned long long sort_length(const int *one, const int *other, SortWeights weights)
{
    unsigned long long length = 0ULL;
    for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
    {
        const long long difference = (long long)one[axis] - (long long)other[axis];
        // two 32-bit places differ by below 2^32. The size re-signs to unsigned long long exactly
        const unsigned long long size = (unsigned long long)((difference < 0LL) ? -difference : difference);
        length += (unsigned long long)weights.w[axis] * size * size;
    }
    return length;
}

// pass 1: one thread an item of `from`, its least length over every item of `over` and how many items tie at it. The
// items of `over` pass through shared memory a tile at a time
PLATFORM_DEVICE_KERNEL(sort_least_kernel, const int *from, unsigned int from_count, const int *over,
                       unsigned int over_count, SortWeights weights, unsigned long long *least, unsigned int *ties)
#if defined(__CUDACC__)
{
    __shared__ int tile[ENGINE_AXES * SORT_THREADS];
    const unsigned int item = (blockIdx.x * blockDim.x) + threadIdx.x;
    const int live = item < from_count;
    int here[ENGINE_AXES] = {0, 0, 0};
    for (unsigned int axis = 0u; live && (axis < ENGINE_AXES); axis += 1u)
    {
        here[axis] = from[(ENGINE_AXES * item) + axis];
    }
    unsigned long long best = ~0ULL;
    unsigned int count = 0u;
    for (unsigned int base = 0u; base < over_count; base += SORT_THREADS)
    {
        const unsigned int span = ((over_count - base) < SORT_THREADS) ? (over_count - base) : SORT_THREADS;
        __syncthreads();
        for (unsigned int axis = 0u; (threadIdx.x < span) && (axis < ENGINE_AXES); axis += 1u)
        {
            tile[(ENGINE_AXES * threadIdx.x) + axis] = over[(ENGINE_AXES * (base + threadIdx.x)) + axis];
        }
        __syncthreads();
        for (unsigned int at = 0u; live && (at < span); at += 1u)
        {
            const unsigned long long length = sort_length(here, &tile[ENGINE_AXES * at], weights);
            count = (length < best) ? 1u : ((length == best) ? (count + 1u) : count);
            best = (length < best) ? length : best;
        }
    }
    if (live)
    {
        least[item] = best;
        ties[item] = count;
    }
}
#endif

// pass 2: one thread an item of `from` in [first, end), writing the indices of the items of `over` at its least
// length, in their order, from its offset less the batch's first offset
PLATFORM_DEVICE_KERNEL(sort_ties_kernel, const int *from, unsigned int first, unsigned int end, const int *over,
                       unsigned int over_count, SortWeights weights, const unsigned long long *least,
                       const unsigned int *offsets, unsigned int *list)
#if defined(__CUDACC__)
{
    __shared__ int tile[ENGINE_AXES * SORT_THREADS];
    const unsigned int item = first + (blockIdx.x * blockDim.x) + threadIdx.x;
    const int live = item < end;
    int here[ENGINE_AXES] = {0, 0, 0};
    for (unsigned int axis = 0u; live && (axis < ENGINE_AXES); axis += 1u)
    {
        here[axis] = from[(ENGINE_AXES * item) + axis];
    }
    const unsigned long long best = live ? least[item] : 0ULL;
    unsigned int written = live ? (offsets[item] - offsets[first]) : 0u;
    for (unsigned int base = 0u; base < over_count; base += SORT_THREADS)
    {
        const unsigned int span = ((over_count - base) < SORT_THREADS) ? (over_count - base) : SORT_THREADS;
        __syncthreads();
        for (unsigned int axis = 0u; (threadIdx.x < span) && (axis < ENGINE_AXES); axis += 1u)
        {
            tile[(ENGINE_AXES * threadIdx.x) + axis] = over[(ENGINE_AXES * (base + threadIdx.x)) + axis];
        }
        __syncthreads();
        for (unsigned int at = 0u; live && (at < span); at += 1u)
        {
            if (sort_length(here, &tile[ENGINE_AXES * at], weights) == best)
            {
                list[written] = base + at;
                written += 1u;
            }
        }
    }
}
#endif

// the cells of frames of `capacity` points, in their order: each direction's places, least lengths, tie counts, offsets
// and tie list. `cells` takes the address of each cell in the resident, and `bytes` the bytes of each
static void sort_cells(unsigned long long capacity, void **cells[SORT_SLICES], unsigned long long bytes[SORT_SLICES])
{
    SortResident *const resident = &s_sort_resident;
    unsigned int at = 0u;
    for (unsigned int direction = 0u; direction < SORT_DIRECTIONS; direction += 1u)
    {
        // Explicit casts take the address of each typed cell of the resident as the address of a cell
        void **const own[SORT_SLICES_A_DIRECTION] = {
            (void **)&resident->places[direction], (void **)&resident->least[direction],
            (void **)&resident->ties[direction], (void **)&resident->offsets[direction],
            (void **)&resident->list[direction]};
        const unsigned long long own_bytes[SORT_SLICES_A_DIRECTION] = {
            ENGINE_AXES * capacity * EMBED_SIZEOF(int), capacity * EMBED_SIZEOF(unsigned long long),
            capacity * EMBED_SIZEOF(unsigned int), capacity * EMBED_SIZEOF(unsigned int),
            SORT_LIST_CAPACITY(capacity) * EMBED_SIZEOF(unsigned int)};
        for (unsigned int cell = 0u; cell < SORT_SLICES_A_DIRECTION; cell += 1u)
        {
            cells[at] = own[cell];
            bytes[at] = own_bytes[cell];
            at += 1u;
        }
    }
}

// every cell of the resident back to the pool of the device, and the resident then holds none
static void sort_given(void)
{
    void **cells[SORT_SLICES];
    unsigned long long bytes[SORT_SLICES];
    sort_cells(0ULL, cells, bytes);
    for (unsigned int at = 0u; at < SORT_SLICES; at += 1u)
    {
        platform_device_given(*cells[at], platform_place_g_program_owner);
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_sort_resident, .bytes = EMBED_SIZEOF(s_sort_resident), .val = 0);
}

// The cells of a sample, taken once at the max points of a frame of the sample, which sort_points_max counts first.
// They last from one pair to the next until sort_sample gives them back: the persistent tier of the pool of the device
extern "C" int sort_reserve(unsigned int capacity)
{
    SortResident *const resident = &s_sort_resident;
    sort_given();
    void **cells[SORT_SLICES];
    unsigned long long bytes[SORT_SLICES];
    sort_cells(capacity, cells, bytes);
    // the pair errors as a refusal where the pool of the device refuses a cell
    int ok = 1;
    for (unsigned int at = 0u; (ok != 0) && (at < SORT_SLICES); at += 1u)
    {
        ok = platform_device_room_taken(bytes[at], platform_place_g_program_owner, 0, cells[at]);
    }
    if (ok == 0)
    {
        sort_given();
        return 0;
    }
    resident->capacity = capacity;
    return 1;
}

extern "C" unsigned long long sort_reserve_bytes(unsigned int max)
{
    // a frame past the matching's bound errors and stores nothing
    void **cells[SORT_SLICES];
    unsigned long long bytes[SORT_SLICES];
    if ((max == 0u) || (max > SORT_COUNT_MAX))
    {
        return 0ULL;
    }
    sort_cells(max, cells, bytes);
    // each cell with its header and its owner word, as the pool of the device takes it
    unsigned long long sum = 0ULL;
    for (unsigned int at = 0u; at < SORT_SLICES; at += 1u)
    {
        sum += platform_cell_bytes(bytes[at]);
    }
    return sum;
}

extern "C" void sort_release(void)
{
    sort_given();
}

extern "C" void sort_links_release(SortLinks *links)
{
    platform_cell_released(links->source, platform_place_g_program_owner);
    platform_cell_released(links->target, platform_place_g_program_owner);
    platform_cell_released(links->cost, platform_place_g_program_owner);
    platform_cell_released(links->weight, platform_place_g_program_owner);
    platform_cell_released(links->component, platform_place_g_program_owner);
    platform_cell_released(links->flags, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = links, .bytes = EMBED_SIZEOF(*links), .val = 0);
}

static int sort_links_taken(SortLinks *links, unsigned int pairs)
{
    // The links of a pair last until the caller of the pair gives them back with sort_links_release: the temporary
    // tier
    const embed_word count = (embed_word)pairs + 1u;
    links->source = (unsigned int *)platform_cell_taken(count * EMBED_SIZEOF(unsigned int),
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    links->target = (unsigned int *)platform_cell_taken(count * EMBED_SIZEOF(unsigned int),
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    links->cost = (unsigned long long *)platform_cell_taken(count * EMBED_SIZEOF(unsigned long long),
                                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    links->weight = (unsigned int *)platform_cell_taken(count * EMBED_SIZEOF(unsigned int),
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    links->component = (unsigned int *)platform_cell_taken(count * EMBED_SIZEOF(unsigned int),
                                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    links->flags = (unsigned int *)platform_cell_taken(count * EMBED_SIZEOF(unsigned int),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    return (links->source != EMBED_NULL) && (links->target != EMBED_NULL) && (links->cost != EMBED_NULL) &&
           (links->weight != EMBED_NULL) && (links->component != EMBED_NULL) && (links->flags != EMBED_NULL);
}

// the host's arrays for one pair, freed whole at its end. The still ties, offsets and list are allocated only with the
// still term: each still place's nearest targets
typedef struct
{
    unsigned int *ties[SORT_DIRECTIONS];
    unsigned int *offsets[SORT_DIRECTIONS];
    unsigned int *list[SORT_DIRECTIONS];
    unsigned int *still_ties;
    unsigned int *still_offsets;
    unsigned int *still_list;
    unsigned int *back_start;
    unsigned int *back_list;
    unsigned int *parent;
    unsigned int *label;
    unsigned long long *need;
    unsigned char *passed;
    unsigned char *chosen;
    unsigned int *group_start;
    unsigned int *group;
} SortScratch;

static void sort_scratch_free(SortScratch *scratch)
{
    for (unsigned int direction = 0u; direction < SORT_DIRECTIONS; direction += 1u)
    {
        platform_cell_released(scratch->ties[direction], platform_place_g_program_owner);
        platform_cell_released(scratch->offsets[direction], platform_place_g_program_owner);
        platform_cell_released(scratch->list[direction], platform_place_g_program_owner);
    }
    platform_cell_released(scratch->still_ties, platform_place_g_program_owner);
    platform_cell_released(scratch->still_offsets, platform_place_g_program_owner);
    platform_cell_released(scratch->still_list, platform_place_g_program_owner);
    platform_cell_released(scratch->back_start, platform_place_g_program_owner);
    platform_cell_released(scratch->back_list, platform_place_g_program_owner);
    platform_cell_released(scratch->parent, platform_place_g_program_owner);
    platform_cell_released(scratch->label, platform_place_g_program_owner);
    platform_cell_released(scratch->need, platform_place_g_program_owner);
    platform_cell_released(scratch->passed, platform_place_g_program_owner);
    platform_cell_released(scratch->chosen, platform_place_g_program_owner);
    platform_cell_released(scratch->group_start, platform_place_g_program_owner);
    platform_cell_released(scratch->group, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = scratch, .bytes = EMBED_SIZEOF(*scratch), .val = 0);
}

// the places' span on each axis over the sources, the predictions, the still places when there are any, and the
// targets together. Every gate length and every crossing dot is at max the weighted sum of the squared spans, which
// must be at max 2^63 - 1
static int sort_span_fits(const SortPairRequest *request)
{
    unsigned long long remaining = SORT_LENGTH_MAX;
    int fits = 1;
    for (unsigned int axis = 0u; fits && (axis < ENGINE_AXES); axis += 1u)
    {
        long long least = request->target_places[axis];
        long long max = least;
        for (unsigned int source = 0u; source < request->sources; source += 1u)
        {
            const long long place = request->source_places[(ENGINE_AXES * (embed_word)source) + axis];
            const long long predicted = request->predictions[(ENGINE_AXES * (embed_word)source) + axis];
            least = (place < least) ? place : least;
            max = (place > max) ? place : max;
            least = (predicted < least) ? predicted : least;
            max = (predicted > max) ? predicted : max;
            if (request->stills != EMBED_NULL)
            {
                const long long stilled = request->stills[(ENGINE_AXES * (embed_word)source) + axis];
                least = (stilled < least) ? stilled : least;
                max = (stilled > max) ? stilled : max;
            }
        }
        for (unsigned int target = 0u; target < request->targets; target += 1u)
        {
            const long long place = request->target_places[(ENGINE_AXES * (embed_word)target) + axis];
            least = (place < least) ? place : least;
            max = (place > max) ? place : max;
        }
        // two 32-bit places differ by below 2^32. The span re-signs exactly and squares below 2^64
        const unsigned long long span = (unsigned long long)(max - least);
        const unsigned long long square = span * span;
        fits = (square == 0ULL) || (request->weights[axis] <= (remaining / square));
        remaining -= fits ? ((unsigned long long)request->weights[axis] * square) : 0ULL;
    }
    return fits;
}

// the still pass, after both directions are read: each still place's nearest targets, its two passes run on direction
// 0's slices once the predictions there are spent, into the scratch's still ties, offsets and list. `total` is the
// list's length; past SORT_COUNT_MAX the list is not read, and the caller errors on the gate
static int sort_gate_still(const SortPairRequest *request, SortWeights weights, SortScratch *scratch,
                           unsigned long long *total)
{
    SortResident *const resident = &s_sort_resident;
    const unsigned int sources = request->sources;
    const unsigned int targets = request->targets;
    *total = 0ULL;
    // The scratch lasts until the pair gives it back with sort_scratch_free: the temporary tier
    scratch->still_ties = (unsigned int *)platform_cell_taken(((embed_word)sources + 1u) * EMBED_SIZEOF(unsigned int),
                                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    scratch->still_offsets =
        (unsigned int *)platform_cell_taken(((embed_word)sources + 1u) * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = (scratch->still_ties != EMBED_NULL) && (scratch->still_offsets != EMBED_NULL) &&
             (platform_device_crossed_into(resident->places[0], request->stills,
                                           ENGINE_AXES * (embed_word)sources * EMBED_SIZEOF(int)));
    if (ok != 0)
    {
        // the sources are at max 2^30. The blocks fit unsigned int
        const unsigned int blocks = (sources + SORT_THREADS - 1u) / SORT_THREADS;
        PLATFORM_DEVICE_LAUNCH(sort_least_kernel, blocks, SORT_THREADS, 0u, resident->places[0], sources,
                               resident->places[1], targets, weights, resident->least[0], resident->ties[0]);
        ok = (platform_device_waited()) &&
             (platform_device_crossed_out(scratch->still_ties, resident->ties[0],
                                          (embed_word)sources * EMBED_SIZEOF(unsigned int)));
    }
    for (unsigned int item = 0u; (ok != 0) && (item < sources); item += 1u)
    {
        *total += scratch->still_ties[item];
    }
    if ((ok == 0) || (*total > SORT_COUNT_MAX))
    {
        return ok;
    }
    unsigned int running = 0u;
    for (unsigned int item = 0u; item < sources; item += 1u)
    {
        scratch->still_offsets[item] = running;
        // the running sum is at max the total, below 2^30
        running += scratch->still_ties[item];
    }
    scratch->still_list = (unsigned int *)platform_cell_taken(((embed_word)*total + 1u) * EMBED_SIZEOF(unsigned int),
                                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    ok = (scratch->still_list != EMBED_NULL) &&
         (platform_device_crossed_into(resident->offsets[0], scratch->still_offsets,
                                       (embed_word)sources * EMBED_SIZEOF(unsigned int)));
    const unsigned long long list_capacity = SORT_LIST_CAPACITY(resident->capacity);
    unsigned int first = 0u;
    while ((ok != 0) && (first < sources))
    {
        unsigned int end = first;
        unsigned long long taken = 0ULL;
        while ((end < sources) && ((taken + scratch->still_ties[end]) <= list_capacity))
        {
            taken += scratch->still_ties[end];
            end += 1u;
        }
        const unsigned int blocks = ((end - first) + SORT_THREADS - 1u) / SORT_THREADS;
        PLATFORM_DEVICE_LAUNCH(sort_ties_kernel, blocks, SORT_THREADS, 0u, resident->places[0], first, end,
                               resident->places[1], targets, weights, resident->least[0], resident->offsets[0],
                               resident->list[0]);
        ok = (platform_device_waited()) &&
             (platform_device_crossed_out(&scratch->still_list[scratch->still_offsets[first]], resident->list[0],
                                          (embed_word)taken * EMBED_SIZEOF(unsigned int)));
        first = end;
    }
    return ok;
}

// the gate on the device, two passes each way and with the still term the still pass, then merged on the host into
// (source, target) order with each pair's directions flagged and its cost
static int sort_gate(const SortPairRequest *request, SortLinks *links, SortScratch *scratch)
{
    const unsigned int counts[SORT_DIRECTIONS] = {request->sources, request->targets};
    const int *const places[SORT_DIRECTIONS] = {request->predictions, request->target_places};
    const unsigned int capacity = (counts[0] > counts[1]) ? counts[0] : counts[1];
    const SortWeights weights = {{request->weights[0], request->weights[1], request->weights[2]}};
    SortResident *const resident = &s_sort_resident;
    // the caller takes the cells of the device at the max points of a frame. The gate refuses a frame past them
    int ok = (resident->capacity != 0u) && (capacity <= resident->capacity);
    for (unsigned int direction = 0u; (ok != 0) && (direction < SORT_DIRECTIONS); direction += 1u)
    {
        // The scratch lasts until the pair gives it back with sort_scratch_free: the temporary tier
        scratch->ties[direction] =
            (unsigned int *)platform_cell_taken(((embed_word)counts[direction] + 1u) * EMBED_SIZEOF(unsigned int),
                                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        scratch->offsets[direction] =
            (unsigned int *)platform_cell_taken(((embed_word)counts[direction] + 1u) * EMBED_SIZEOF(unsigned int),
                                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        ok = (scratch->ties[direction] != EMBED_NULL) && (scratch->offsets[direction] != EMBED_NULL) &&
             (platform_device_crossed_into(resident->places[direction], places[direction],
                                           ENGINE_AXES * (embed_word)counts[direction] * EMBED_SIZEOF(int)));
    }
    for (unsigned int direction = 0u; (ok != 0) && (direction < SORT_DIRECTIONS); direction += 1u)
    {
        const unsigned int other = 1u - direction;
        // the counts are at max 2^30. The blocks fit unsigned int
        const unsigned int blocks = (counts[direction] + SORT_THREADS - 1u) / SORT_THREADS;
        PLATFORM_DEVICE_LAUNCH(sort_least_kernel, blocks, SORT_THREADS, 0u, resident->places[direction],
                               counts[direction], resident->places[other], counts[other], weights,
                               resident->least[direction], resident->ties[direction]);
        ok = (platform_device_waited()) &&
             (platform_device_crossed_out(scratch->ties[direction], resident->ties[direction],
                                          (embed_word)counts[direction] * EMBED_SIZEOF(unsigned int)));
    }
    if (ok == 0)
    {
        links->why = SORT_WHY_DEVICE;
        return 0;
    }
    // the gate is at max both tie lists, which the matching bounds
    unsigned long long totals[SORT_DIRECTIONS] = {0ULL, 0ULL};
    for (unsigned int direction = 0u; direction < SORT_DIRECTIONS; direction += 1u)
    {
        for (unsigned int item = 0u; item < counts[direction]; item += 1u)
        {
            totals[direction] += scratch->ties[direction][item];
        }
    }
    if ((totals[0] + totals[1]) > SORT_COUNT_MAX)
    {
        links->why = SORT_WHY_GATE;
        return 0;
    }
    for (unsigned int direction = 0u; (ok != 0) && (direction < SORT_DIRECTIONS); direction += 1u)
    {
        unsigned int running = 0u;
        for (unsigned int item = 0u; item < counts[direction]; item += 1u)
        {
            scratch->offsets[direction][item] = running;
            // the running sum is at max the total, below 2^30
            running += scratch->ties[direction][item];
        }
        scratch->list[direction] =
            (unsigned int *)platform_cell_taken(((embed_word)totals[direction] + 1u) * EMBED_SIZEOF(unsigned int),
                                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        ok = (scratch->list[direction] != EMBED_NULL) &&
             (platform_device_crossed_into(resident->offsets[direction], scratch->offsets[direction],
                                           (embed_word)counts[direction] * EMBED_SIZEOF(unsigned int)));
    }
    const unsigned long long list_capacity = SORT_LIST_CAPACITY(resident->capacity);
    for (unsigned int direction = 0u; (ok != 0) && (direction < SORT_DIRECTIONS); direction += 1u)
    {
        const unsigned int other = 1u - direction;
        unsigned int first = 0u;
        while ((ok != 0) && (first < counts[direction]))
        {
            unsigned int end = first;
            unsigned long long taken = 0ULL;
            while ((end < counts[direction]) && ((taken + scratch->ties[direction][end]) <= list_capacity))
            {
                taken += scratch->ties[direction][end];
                end += 1u;
            }
            const unsigned int blocks = ((end - first) + SORT_THREADS - 1u) / SORT_THREADS;
            PLATFORM_DEVICE_LAUNCH(sort_ties_kernel, blocks, SORT_THREADS, 0u, resident->places[direction], first, end,
                                   resident->places[other], counts[other], weights, resident->least[direction],
                                   resident->offsets[direction], resident->list[direction]);
            ok = (platform_device_waited()) &&
                 (platform_device_crossed_out(&scratch->list[direction][scratch->offsets[direction][first]],
                                              resident->list[direction],
                                              (embed_word)taken * EMBED_SIZEOF(unsigned int)));
            first = end;
        }
    }
    unsigned long long still_total = 0ULL;
    if ((ok != 0) && (request->stills != EMBED_NULL))
    {
        ok = sort_gate_still(request, weights, scratch, &still_total);
    }
    if ((ok != 0) && ((totals[0] + totals[1] + still_total) > SORT_COUNT_MAX))
    {
        links->why = SORT_WHY_GATE;
        return 0;
    }
    const unsigned int sources = counts[0];
    scratch->back_start =
        (ok != 0) ? (unsigned int *)platform_cell_cleared((embed_word)sources + 2u, EMBED_SIZEOF(unsigned int),
                                                          platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                  : EMBED_NULL;
    scratch->back_list =
        (ok != 0) ? (unsigned int *)platform_cell_taken(((embed_word)totals[1] + 1u) * EMBED_SIZEOF(unsigned int),
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                  : EMBED_NULL;
    // the gate's pairs are at max the three totals, below 2^30. The device counts them before the gate takes the links
    ok = ok && (scratch->back_start != EMBED_NULL) && (scratch->back_list != EMBED_NULL) &&
         sort_links_taken(links, (unsigned int)(totals[0] + totals[1] + still_total));
    if (ok == 0)
    {
        links->why = SORT_WHY_DEVICE;
        return 0;
    }
    // each backward tie, a target naming a source, regrouped by the source with its targets retained in order
    for (unsigned int target = 0u; target < counts[1]; target += 1u)
    {
        for (unsigned int tie = 0u; tie < scratch->ties[1][target]; tie += 1u)
        {
            scratch->back_start[scratch->list[1][scratch->offsets[1][target] + tie] + 2u] += 1u;
        }
    }
    for (unsigned int source = 0u; source < sources; source += 1u)
    {
        scratch->back_start[source + 2u] += scratch->back_start[source + 1u];
    }
    // back_start[source + 1] is where the source's regrouped targets are written next, and after the scatter it is
    // where they end
    for (unsigned int target = 0u; target < counts[1]; target += 1u)
    {
        for (unsigned int tie = 0u; tie < scratch->ties[1][target]; tie += 1u)
        {
            const unsigned int source = scratch->list[1][scratch->offsets[1][target] + tie];
            scratch->back_list[scratch->back_start[source + 1u]] = target;
            scratch->back_start[source + 1u] += 1u;
        }
    }
    unsigned int pairs = 0u;
    for (unsigned int source = 0u; source < sources; source += 1u)
    {
        const unsigned int *const ahead = &scratch->list[0][scratch->offsets[0][source]];
        const unsigned int ahead_count = scratch->ties[0][source];
        const unsigned int *const back = &scratch->back_list[scratch->back_start[source]];
        const unsigned int back_count = scratch->back_start[source + 1u] - scratch->back_start[source];
        const unsigned int *const still =
            (request->stills != EMBED_NULL) ? &scratch->still_list[scratch->still_offsets[source]] : EMBED_NULL;
        const unsigned int still_count = (request->stills != EMBED_NULL) ? scratch->still_ties[source] : 0u;
        unsigned int at_ahead = 0u;
        unsigned int at_back = 0u;
        unsigned int at_still = 0u;
        while ((at_ahead < ahead_count) || (at_back < back_count) || (at_still < still_count))
        {
            // each list ascends. The pair's target is the least at their heads, and each list whose head it is
            // names a direction
            unsigned int target = SORT_NONE;
            target = ((at_ahead < ahead_count) && (ahead[at_ahead] < target)) ? ahead[at_ahead] : target;
            target = ((at_back < back_count) && (back[at_back] < target)) ? back[at_back] : target;
            target = ((at_still < still_count) && (still[at_still] < target)) ? still[at_still] : target;
            const int forward = (at_ahead < ahead_count) && (ahead[at_ahead] == target);
            const int backward = (at_back < back_count) && (back[at_back] == target);
            const int stilled = (at_still < still_count) && (still[at_still] == target);
            const int *const place = &request->target_places[ENGINE_AXES * (embed_word)target];
            const unsigned long long moved =
                sort_length(&request->predictions[ENGINE_AXES * (embed_word)source], place, weights);
            // with the still term a pair's cost is the lesser of its lengths from the prediction and the still place
            const unsigned long long resting =
                (request->stills != EMBED_NULL)
                    ? sort_length(&request->stills[ENGINE_AXES * (embed_word)source], place, weights)
                    : moved;
            links->source[pairs] = source;
            links->target[pairs] = target;
            links->cost[pairs] = (resting < moved) ? resting : moved;
            links->weight[pairs] = 0u;
            links->component[pairs] = 0u;
            links->flags[pairs] = (forward ? SORT_GATE_FORWARD : 0u) | (backward ? SORT_GATE_BACKWARD : 0u) |
                                  (stilled ? SORT_GATE_STILL : 0u);
            pairs += 1u;
            at_ahead += forward ? 1u : 0u;
            at_back += backward ? 1u : 0u;
            at_still += stilled ? 1u : 0u;
        }
    }
    links->pairs = pairs;
    return 1;
}

// the support components, numbered by first appearance in gate order, and each pair's weight K - cost, with K one more
// than its component's summed costs: in a component, any matching of more links outweighs every matching of fewer,
// and among matchings of as many links the lighter cost weighs more
static int sort_weigh(const SortPairRequest *request, SortLinks *links, SortScratch *scratch)
{
    const unsigned int sources = request->sources;
    // the sources and targets are at max 2^30 each. Their nodes fit unsigned int
    const unsigned int nodes = sources + request->targets;
    // The scratch lasts until the pair gives it back with sort_scratch_free: the temporary tier
    scratch->parent = (unsigned int *)platform_cell_taken(((embed_word)nodes + 1u) * EMBED_SIZEOF(unsigned int),
                                                          platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    scratch->label = (unsigned int *)platform_cell_taken(((embed_word)nodes + 1u) * EMBED_SIZEOF(unsigned int),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((scratch->parent == EMBED_NULL) || (scratch->label == EMBED_NULL))
    {
        links->why = SORT_WHY_DEVICE;
        return 0;
    }
    for (unsigned int node = 0u; node < nodes; node += 1u)
    {
        scratch->parent[node] = node;
        scratch->label[node] = SORT_NONE;
    }
    for (unsigned int pair = 0u; pair < links->pairs; pair += 1u)
    {
        const unsigned int left = engine_find_root(scratch->parent, links->source[pair]);
        const unsigned int right = engine_find_root(scratch->parent, sources + links->target[pair]);
        if (left != right)
        {
            scratch->parent[right] = left;
        }
    }
    unsigned int components = 0u;
    for (unsigned int pair = 0u; pair < links->pairs; pair += 1u)
    {
        const unsigned int root = engine_find_root(scratch->parent, links->source[pair]);
        if (scratch->label[root] == SORT_NONE)
        {
            scratch->label[root] = components;
            components += 1u;
        }
        links->component[pair] = scratch->label[root];
    }
    links->components = components;
    scratch->need =
        (unsigned long long *)platform_cell_taken(((embed_word)components + 1u) * EMBED_SIZEOF(unsigned long long),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    scratch->passed = (unsigned char *)platform_cell_cleared((embed_word)components + 1u, 1u,
                                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((scratch->need == EMBED_NULL) || (scratch->passed == EMBED_NULL))
    {
        links->why = SORT_WHY_DEVICE;
        return 0;
    }
    for (unsigned int component = 0u; component < components; component += 1u)
    {
        scratch->need[component] = 1ULL;
    }
    for (unsigned int pair = 0u; pair < links->pairs; pair += 1u)
    {
        const unsigned int component = links->component[pair];
        const int passes = links->cost[pair] > (~0ULL - scratch->need[component]);
        scratch->passed[component] = passes ? 1u : scratch->passed[component];
        scratch->need[component] += ((passes == 0) && (scratch->passed[component] == 0u)) ? links->cost[pair] : 0ULL;
    }
    for (unsigned int component = 0u; component < components; component += 1u)
    {
        if ((scratch->passed[component] != 0u) || (scratch->need[component] > 0xFFFFFFFFULL))
        {
            links->why = SORT_WHY_WIDE;
            links->wide_component = component;
            links->needs = (scratch->passed[component] != 0u) ? 0ULL : scratch->need[component];
            links->needs_past_64 = (scratch->passed[component] != 0u) ? 1 : 0;
            return 0;
        }
    }
    for (unsigned int pair = 0u; pair < links->pairs; pair += 1u)
    {
        // K is at max 2^32 - 1 and past every cost in its component. K - cost is 1 or more and fits unsigned int
        links->weight[pair] = (unsigned int)(scratch->need[links->component[pair]] - links->cost[pair]);
    }
    return 1;
}

static int sort_match(const SortPairRequest *request, SortLinks *links, SortScratch *scratch)
{
    // The scratch lasts until the pair gives it back with sort_scratch_free: the temporary tier
    scratch->chosen = (unsigned char *)platform_cell_cleared((embed_word)links->pairs + 1u, 1u,
                                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (scratch->chosen == EMBED_NULL)
    {
        links->why = SORT_WHY_DEVICE;
        return 0;
    }
    EngineError matching_error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &matching_error, .bytes = EMBED_SIZEOF(matching_error), .val = 0);
    const HeaviestMatchingRequest matching = {links->source,    links->target,    links->weight,   links->pairs,
                                              request->sources, request->targets, scratch->chosen, &matching_error};
    const long picked = heaviest_matching_run(&matching);
    if (picked < 0L)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  the matching of a pair: error type ");
        mmgr_line_decimal(&engine_note.line, (unsigned int)matching_error.type, 1u);
        mmgr_line_put(&engine_note.line, " at site ");
        mmgr_line_decimal(&engine_note.line, matching_error.site, 1u);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
        links->why = SORT_WHY_MATCHING;
        return 0;
    }
    for (unsigned int pair = 0u; pair < links->pairs; pair += 1u)
    {
        links->flags[pair] |= (scratch->chosen[pair] != 0u) ? SORT_GATE_CHOSEN : 0u;
    }
    // the chosen links are at max the gate's pairs, below 2^30. They narrow to unsigned int exactly
    links->chosen = (unsigned int)picked;
    return 1;
}

// every two chosen links A -> A' and B -> B' in one component: their sources' difference dotted with their targets',
// each axis weighted. Positive preserves their order, zero is level, negative crosses. Each difference is at max its
// axis's span. Every term and the dot are at max 2^63 - 1 in size
static int sort_cross(const SortPairRequest *request, SortLinks *links, SortScratch *scratch)
{
    // The scratch lasts until the pair gives it back with sort_scratch_free: the temporary tier
    scratch->group_start =
        (unsigned int *)platform_cell_cleared((embed_word)links->components + 2u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    scratch->group = (unsigned int *)platform_cell_taken(((embed_word)links->chosen + 1u) * EMBED_SIZEOF(unsigned int),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((scratch->group_start == EMBED_NULL) || (scratch->group == EMBED_NULL))
    {
        links->why = SORT_WHY_DEVICE;
        return 0;
    }
    for (unsigned int pair = 0u; pair < links->pairs; pair += 1u)
    {
        scratch->group_start[links->component[pair] + 2u] += scratch->chosen[pair];
    }
    for (unsigned int component = 0u; component < links->components; component += 1u)
    {
        scratch->group_start[component + 2u] += scratch->group_start[component + 1u];
    }
    for (unsigned int pair = 0u; pair < links->pairs; pair += 1u)
    {
        if (scratch->chosen[pair] != 0u)
        {
            scratch->group[scratch->group_start[links->component[pair] + 1u]] = pair;
            scratch->group_start[links->component[pair] + 1u] += 1u;
        }
    }
    for (unsigned int component = 0u; component < links->components; component += 1u)
    {
        const unsigned int end = scratch->group_start[component + 1u];
        for (unsigned int one = scratch->group_start[component]; one < end; one += 1u)
        {
            const unsigned int a = scratch->group[one];
            for (unsigned int other = one + 1u; other < end; other += 1u)
            {
                const unsigned int b = scratch->group[other];
                long long dot = 0LL;
                for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
                {
                    const long long before =
                        (long long)request->source_places[(ENGINE_AXES * (embed_word)links->source[a]) + axis] -
                        (long long)request->source_places[(ENGINE_AXES * (embed_word)links->source[b]) + axis];
                    const long long after =
                        (long long)request->target_places[(ENGINE_AXES * (embed_word)links->target[a]) + axis] -
                        (long long)request->target_places[(ENGINE_AXES * (embed_word)links->target[b]) + axis];
                    dot += (long long)request->weights[axis] * (before * after);
                }
                links->retained += (dot > 0LL) ? 1ULL : 0ULL;
                links->level += (dot == 0LL) ? 1ULL : 0ULL;
                links->crossed += (dot < 0LL) ? 1ULL : 0ULL;
            }
        }
    }
    return 1;
}

// everything a pair's run sets, cleared; the gate's pairs are retained
static void sort_links_clear(SortLinks *links)
{
    links->components = 0u;
    links->chosen = 0u;
    links->retained = 0ULL;
    links->level = 0ULL;
    links->crossed = 0ULL;
    links->why = SORT_WHY_NONE;
    links->wide_component = 0u;
    links->needs = 0ULL;
    links->needs_past_64 = 0;
    links->gate_microseconds = 0ULL;
    links->match_microseconds = 0ULL;
}

extern "C" long sort_link_pair(const SortPairRequest *request, SortLinks *links)
{
    if (links == EMBED_NULL)
    {
        return SORT_ERROR;
    }
    // the links of an earlier pair go back before this pair takes its own
    sort_links_release(links);
    const int placed = (request != EMBED_NULL) &&
                       ((request->sources == 0u) ||
                        ((request->source_places != EMBED_NULL) && (request->predictions != EMBED_NULL))) &&
                       ((request->targets == 0u) || (request->target_places != EMBED_NULL));
    if ((placed == 0) || (request->sources > SORT_COUNT_MAX) || (request->targets > SORT_COUNT_MAX))
    {
        links->why = SORT_WHY_REQUEST;
        return SORT_ERROR;
    }
    if ((request->sources == 0u) || (request->targets == 0u))
    {
        return 0L;
    }
    if (sort_span_fits(request) == 0)
    {
        links->why = SORT_WHY_SPAN;
        return SORT_ERROR;
    }
    SortScratch scratch;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &scratch, .bytes = EMBED_SIZEOF(scratch), .val = 0);
    unsigned long long mark = engine_clock_microseconds();
    int ok = sort_gate(request, links, &scratch);
    links->gate_microseconds = engine_clock_microseconds() - mark;
    mark = engine_clock_microseconds();
    ok = ok && sort_weigh(request, links, &scratch) && sort_match(request, links, &scratch) &&
         sort_cross(request, links, &scratch);
    links->match_microseconds = engine_clock_microseconds() - mark;
    sort_scratch_free(&scratch);
    // the chosen links are below 2^30. They widen to long exactly
    return ok ? (long)links->chosen : SORT_ERROR;
}

// O7's second pass on one frame pair whose gate `links` contains, its sources, targets, costs and flags with the chosen
// flag clear: the components, the weights K - cost, the matching and the crossings made again. The predictions are not
// read. Returns the chosen links, or SORT_ERROR with `why` set
static long sort_link_again(const SortPairRequest *request, SortLinks *links)
{
    sort_links_clear(links);
    if (links->pairs == 0u)
    {
        return 0L;
    }
    SortScratch scratch;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &scratch, .bytes = EMBED_SIZEOF(scratch), .val = 0);
    const unsigned long long mark = engine_clock_microseconds();
    const int ok = sort_weigh(request, links, &scratch) && sort_match(request, links, &scratch) &&
                   sort_cross(request, links, &scratch);
    links->match_microseconds = engine_clock_microseconds() - mark;
    sort_scratch_free(&scratch);
    // the chosen links are below 2^30. They widen to long exactly
    return ok ? (long)links->chosen : SORT_ERROR;
}

// a * b whole, as its high and low 64 bits. Each product of two 32-bit halves is below 2^64, and the middle sum of
// three values below 2^32 is below 2^34
static void sort_product(unsigned long long a, unsigned long long b, unsigned long long *high, unsigned long long *low)
{
    const unsigned long long a_low = a & 0xFFFFFFFFULL;
    const unsigned long long a_high = a >> 32u;
    const unsigned long long b_low = b & 0xFFFFFFFFULL;
    const unsigned long long b_high = b >> 32u;
    const unsigned long long low_low = a_low * b_low;
    const unsigned long long low_high = a_low * b_high;
    const unsigned long long high_low = a_high * b_low;
    const unsigned long long middle = (low_low >> 32u) + (low_high & 0xFFFFFFFFULL) + (high_low & 0xFFFFFFFFULL);
    *low = (middle << 32u) | (low_low & 0xFFFFFFFFULL);
    // the whole product is below 2^128. Its high word fits
    *high = (a_high * b_high) + (low_high >> 32u) + (high_low >> 32u) + (middle >> 32u);
}

// f / a against g / b, a and b not zero, as f * b against g * a whole: 1 when f / a is the greater, -1 the lesser,
// 0 equal
static int sort_ratio_order(unsigned long long f, unsigned long long a, unsigned long long g, unsigned long long b)
{
    unsigned long long left_high = 0ULL;
    unsigned long long left_low = 0ULL;
    unsigned long long right_high = 0ULL;
    unsigned long long right_low = 0ULL;
    sort_product(f, b, &left_high, &left_low);
    sort_product(g, a, &right_high, &right_low);
    if (left_high != right_high)
    {
        return (left_high > right_high) ? 1 : -1;
    }
    return (left_low > right_low) ? 1 : ((left_low < right_low) ? -1 : 0);
}

// a block of the pooling: its summed firsts and pairs, and its first distance's index
typedef struct
{
    unsigned long long firsts;
    unsigned long long pairs;
    unsigned long long first;
} SortBlock;

extern "C" int sort_first_pool(SortFirstCount *counts, unsigned long long count, unsigned long long *blocks,
                               unsigned long long *levels)
{
    if (((counts == EMBED_NULL) && (count != 0ULL)) || (blocks == EMBED_NULL) || (levels == EMBED_NULL))
    {
        return 0;
    }
    // every block's sums are at max the pairs' total, which must fit 64 bits
    unsigned long long total = 0ULL;
    int ok = 1;
    for (unsigned long long at = 0ULL; ok && (at < count); at += 1ULL)
    {
        ok = (counts[at].pairs != 0ULL) && (counts[at].firsts <= counts[at].pairs) &&
             ((at == 0ULL) || (counts[at - 1ULL].length < counts[at].length)) && (counts[at].pairs <= (~0ULL - total));
        total += ok ? counts[at].pairs : 0ULL;
    }
    SortBlock *const stack =
        ok ? (SortBlock *)platform_cell_taken(((embed_word)count + 1u) * EMBED_SIZEOF(SortBlock),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    if (stack == EMBED_NULL)
    {
        return 0;
    }
    unsigned long long depth = 0ULL;
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        stack[depth].firsts = counts[at].firsts;
        stack[depth].pairs = counts[at].pairs;
        stack[depth].first = at;
        depth += 1ULL;
        // the last block's share above the one before it is a violation: the two pool
        while ((depth >= 2ULL) && (sort_ratio_order(stack[depth - 1ULL].firsts, stack[depth - 1ULL].pairs,
                                                    stack[depth - 2ULL].firsts, stack[depth - 2ULL].pairs) > 0))
        {
            stack[depth - 2ULL].firsts += stack[depth - 1ULL].firsts;
            stack[depth - 2ULL].pairs += stack[depth - 1ULL].pairs;
            depth -= 1ULL;
        }
    }
    unsigned long long level = 0ULL;
    for (unsigned long long block = 0ULL; block < depth; block += 1ULL)
    {
        // a block whose share is below the one before it opens a new level; an equal one shares it
        if ((block != 0ULL) && (sort_ratio_order(stack[block].firsts, stack[block].pairs, stack[block - 1ULL].firsts,
                                                 stack[block - 1ULL].pairs) < 0))
        {
            level += 1ULL;
        }
        const unsigned long long end = ((block + 1ULL) < depth) ? stack[block + 1ULL].first : count;
        for (unsigned long long at = stack[block].first; at < end; at += 1ULL)
        {
            counts[at].level = level;
        }
    }
    *blocks = depth;
    *levels = (depth == 0ULL) ? 0ULL : (level + 1ULL);
    platform_cell_released(stack, platform_place_g_program_owner);
    return 1;
}

static int sort_read(PlatformFile *file, void *words, embed_word bytes)
{
    return (bytes == 0u) || (platform_file_read_items(words, 1u, bytes, file) == bytes);
}

static int sort_write(PlatformFile *file, const void *words, embed_word bytes)
{
    return (bytes == 0u) || (platform_file_write_items(words, 1u, bytes, file) == bytes);
}

// a skip past 2^63 - 1 bytes is no file this reads
static int sort_skip(PlatformFile *file, unsigned long long bytes)
{
    return (bytes <= 0x7FFFFFFFFFFFFFFFULL) &&
           (platform_file_seek(file, (long long)bytes, PLATFORM_FILE_FROM_HERE) == 0);
}

// `count` points of `words` 32-bit words each, in bytes, or all ones when that passes 2^63 - 1
static unsigned long long sort_frame_bytes(unsigned long long count, unsigned long long words)
{
    return ((count != 0ULL) && (words > ((0x7FFFFFFFFFFFFFFFULL / 4ULL) / count))) ? ~0ULL : (count * words * 4ULL);
}

extern "C" int sort_points_max(const char *set, char *const *samples, unsigned int count, unsigned int *max)
{
    if ((set == EMBED_NULL) || (samples == EMBED_NULL) || (max == EMBED_NULL))
    {
        return 0;
    }
    unsigned int found = 0u;
    int ok = 1;
    for (unsigned int at = 0u; ok && (at < count); at += 1u)
    {
        char path[ENGINE_PATH_CAPACITY];
        PlatformFile *const file = engine_sample_path(path, EMBED_SIZEOF(path), set, samples[at], ".points")
                                       ? platform_file_open(path, "rb")
                                       : EMBED_NULL;
        unsigned int head[SORT_POINTS_HEADER_WORDS];
        ok = (file != EMBED_NULL) && sort_read(file, head, EMBED_SIZEOF(head)) &&
             sort_skip(file, (1ULL + SCAN_READINGS) * EMBED_SIZEOF(unsigned long long));
        for (unsigned int frame = 0u; ok && (frame < head[0]); frame += 1u)
        {
            unsigned int points = 0u;
            ok = sort_read(file, &points, EMBED_SIZEOF(points)) &&
                 sort_skip(file, sort_frame_bytes(points, 1ULL + (unsigned long long)head[4]));
            found = (ok && (points > found)) ? points : found;
        }
        if (file != EMBED_NULL)
        {
            platform_file_close(file);
        }
        if (ok == 0)
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  sort: ");
            mmgr_line_put(&engine_note.line, samples[at]);
            mmgr_line_put(&engine_note.line, ": its .points in ");
            mmgr_line_put(&engine_note.line, set);
            mmgr_line_put(&engine_note.line, " did not read for the max points a frame");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
    }
    *max = ok ? found : 0u;
    return ok;
}

// a frame as the sort reads it: its points' voxels and places, the lag its .drift record carries the previous frame
// onto it by, and for each point whether a chosen link reached it and that link's motion less the drift. As the
// sources it also stores each point's prediction and flags, and with the still term each point's still place
typedef struct
{
    unsigned int capacity;
    unsigned int count;
    int lag[ENGINE_AXES];
    unsigned int *voxels;
    int *places;
    unsigned int *carried;
    long long *motion;
    int *predictions;
    unsigned int *flags;
    int *stills;
} SortFrame;

// with O7, `counts` holds the count of the gate pairs of the sample's first pass, one entry a distinct distance
typedef struct
{
    SortFrame frames[2];
    SortLinks links;
    SortFirstCount *counts;
    embed_word counted;
} SortWalk;

typedef struct
{
    unsigned long long frames;
    unsigned long long pairs;
    unsigned long long sources;
    unsigned long long gate;
    unsigned long long components;
    unsigned long long chosen;
    unsigned long long retained;
    unsigned long long level;
    unsigned long long crossed;
    unsigned long long outside;
    unsigned long long carried;
    unsigned long long gate_microseconds;
    unsigned long long match_microseconds;
    unsigned long long distinct;
    unsigned long long blocks;
    unsigned long long levels;
    unsigned long long changed;
} SortResults;

static int sort_frame_taken(SortFrame *frame, unsigned int capacity)
{
    // sort_sample takes the frame once at the max points of a frame of the sample. The frame lasts across the frames of
    // the sample until sort_sample gives it back with sort_frame_free: the temporary tier
    const embed_word count = (embed_word)capacity + 1u;
    frame->voxels = (unsigned int *)platform_cell_taken(count * EMBED_SIZEOF(unsigned int),
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    frame->places = (int *)platform_cell_taken(ENGINE_AXES * count * EMBED_SIZEOF(int), platform_place_g_program_owner,
                                               PLATFORM_TIER_TEMPORARY);
    frame->carried = (unsigned int *)platform_cell_taken(count * EMBED_SIZEOF(unsigned int),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    frame->motion = (long long *)platform_cell_taken(ENGINE_AXES * count * EMBED_SIZEOF(long long),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    frame->predictions = (int *)platform_cell_taken(ENGINE_AXES * count * EMBED_SIZEOF(int),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    frame->flags = (unsigned int *)platform_cell_taken(count * EMBED_SIZEOF(unsigned int),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    frame->stills = (int *)platform_cell_taken(ENGINE_AXES * count * EMBED_SIZEOF(int), platform_place_g_program_owner,
                                               PLATFORM_TIER_TEMPORARY);
    const int ok = (frame->voxels != EMBED_NULL) && (frame->places != EMBED_NULL) && (frame->carried != EMBED_NULL) &&
                   (frame->motion != EMBED_NULL) && (frame->predictions != EMBED_NULL) &&
                   (frame->flags != EMBED_NULL) && (frame->stills != EMBED_NULL);
    frame->capacity = ok ? capacity : 0u;
    return ok;
}

static void sort_frame_free(SortFrame *frame)
{
    platform_cell_released(frame->voxels, platform_place_g_program_owner);
    platform_cell_released(frame->places, platform_place_g_program_owner);
    platform_cell_released(frame->carried, platform_place_g_program_owner);
    platform_cell_released(frame->motion, platform_place_g_program_owner);
    platform_cell_released(frame->predictions, platform_place_g_program_owner);
    platform_cell_released(frame->flags, platform_place_g_program_owner);
    platform_cell_released(frame->stills, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = frame, .bytes = EMBED_SIZEOF(*frame), .val = 0);
}

// frame `frame` of the .points and its record in the .drift. The levels are passed over, and every voxel must lie in
// the view of `voxels`
static int sort_frame_read(PlatformFile *points, PlatformFile *drift, const unsigned int head[SORT_POINTS_HEADER_WORDS],
                           unsigned int frame, SortFrame *read)
{
    const unsigned int plane = head[2] * head[3];
    const unsigned int voxels = head[1] * plane;
    unsigned int count = 0u;
    int ok = sort_read(points, &count, EMBED_SIZEOF(count)) && (count <= voxels) && (count <= SORT_COUNT_MAX) &&
             (count <= read->capacity) &&
             sort_read(points, read->voxels, (embed_word)count * EMBED_SIZEOF(unsigned int)) &&
             sort_skip(points, sort_frame_bytes(count, head[4]));
    unsigned int positives = 0u;
    unsigned int agreement = 0u;
    int lag[ENGINE_AXES] = {0, 0, 0};
    ok = ok && sort_read(drift, &positives, EMBED_SIZEOF(positives));
    ok = ok && ((frame == 0u) ||
                (sort_read(drift, lag, EMBED_SIZEOF(lag)) && sort_read(drift, &agreement, EMBED_SIZEOF(agreement))));
    for (unsigned int point = 0u; ok && (point < count); point += 1u)
    {
        const unsigned int voxel = read->voxels[point];
        ok = voxel < voxels;
        // a voxel below the view's voxels, below 2^31, gives places below 2^31, each fitting int
        read->places[(ENGINE_AXES * (embed_word)point) + 0u] = (int)(voxel / plane);
        read->places[(ENGINE_AXES * (embed_word)point) + 1u] = (int)((voxel % plane) / head[3]);
        read->places[(ENGINE_AXES * (embed_word)point) + 2u] = (int)(voxel % head[3]);
        read->carried[point] = 0u;
        for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
        {
            read->motion[(ENGINE_AXES * (embed_word)point) + axis] = 0LL;
        }
    }
    read->count = ok ? count : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = read->lag, .src = lag, .bytes = EMBED_SIZEOF(lag));
    return ok;
}

// each source's prediction: its place, the drift onto the next frame, and the motion its chosen link brought, less
// the drift then. A prediction outside the view is retained and flagged; one past 32 bits errors. With `still` set,
// each source's still place too: its place and the drift alone, no motion; one past 32 bits errors as well
static int sort_predict(const unsigned int head[SORT_POINTS_HEADER_WORDS], SortFrame *now, const SortFrame *next,
                        unsigned int still, SortResults *results)
{
    const long long extent[ENGINE_AXES] = {head[1], head[2], head[3]};
    int ok = 1;
    for (unsigned int point = 0u; ok && (point < now->count); point += 1u)
    {
        unsigned int flags = (now->carried[point] != 0u) ? SORT_SOURCE_CARRIED : 0u;
        for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
        {
            const embed_word at = (ENGINE_AXES * (embed_word)point) + axis;
            const long long predicted = (long long)now->places[at] + (long long)next->lag[axis] + now->motion[at];
            ok = ok && (predicted >= -0x80000000LL) && (predicted <= 0x7FFFFFFFLL);
            // a prediction represented in [-2^31, 2^31) narrows to int exactly
            now->predictions[at] = ok ? (int)predicted : 0;
            flags |= ((predicted < 0LL) || (predicted >= extent[axis])) ? SORT_SOURCE_OUTSIDE : 0u;
            if (still != 0u)
            {
                const long long stilled = (long long)now->places[at] + (long long)next->lag[axis];
                ok = ok && (stilled >= -0x80000000LL) && (stilled <= 0x7FFFFFFFLL);
                // a still place represented in [-2^31, 2^31) narrows to int exactly
                now->stills[at] = ok ? (int)stilled : 0;
            }
        }
        now->flags[point] = flags;
        results->outside += ((flags & SORT_SOURCE_OUTSIDE) != 0u) ? 1ULL : 0ULL;
        results->carried += ((flags & SORT_SOURCE_CARRIED) != 0u) ? 1ULL : 0ULL;
    }
    return ok;
}

// the pair's record, its sources' records and its gate's records, as one run of words
static int sort_pair_write(PlatformFile *file, const SortWalk *walk, const SortFrame *now, const SortFrame *next)
{
    const SortLinks *const links = &walk->links;
    const embed_word words =
        SORT_PAIR_WORDS + (SORT_SOURCE_WORDS * (embed_word)now->count) + (SORT_GATE_WORDS * (embed_word)links->pairs);
    // This call gives back the words of the pair's records before it returns: the temporary tier
    unsigned int *const run = (unsigned int *)platform_cell_taken(
        words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (run == EMBED_NULL)
    {
        return 0;
    }
    unsigned int *word = run;
    const unsigned long long counted[3] = {links->retained, links->level, links->crossed};
    word[0] = now->count;
    word[1] = next->count;
    word[2] = links->pairs;
    word[3] = links->components;
    word[4] = links->chosen;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        // a 64-bit count as its low word, then its high
        word[5u + (2u * at)] = (unsigned int)(counted[at] & 0xFFFFFFFFULL);
        word[6u + (2u * at)] = (unsigned int)(counted[at] >> 32u);
    }
    word += SORT_PAIR_WORDS;
    for (unsigned int point = 0u; point < now->count; point += 1u)
    {
        for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
        {
            // a signed prediction is written as its two's complement word
            word[axis] = (unsigned int)now->predictions[(ENGINE_AXES * (embed_word)point) + axis];
        }
        word[ENGINE_AXES] = now->flags[point];
        word += SORT_SOURCE_WORDS;
    }
    for (unsigned int pair = 0u; pair < links->pairs; pair += 1u)
    {
        word[0] = links->source[pair];
        word[1] = links->target[pair];
        // the cost as its low word, then its high
        word[2] = (unsigned int)(links->cost[pair] & 0xFFFFFFFFULL);
        word[3] = (unsigned int)(links->cost[pair] >> 32u);
        word[4] = links->weight[pair];
        word[5] = links->component[pair];
        word[6] = links->flags[pair];
        word += SORT_GATE_WORDS;
    }
    const int written = sort_write(file, run, words * EMBED_SIZEOF(unsigned int));
    platform_cell_released(run, platform_place_g_program_owner);
    return written;
}

static void sort_error_print(const char *sample, unsigned int frame, const SortLinks *links)
{
    if ((links->why == SORT_WHY_WIDE) && (links->needs_past_64 != 0))
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  sort: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": frames ");
        mmgr_line_decimal(&engine_note.line, frame, 1u);
        mmgr_line_put(&engine_note.line, " and ");
        mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
        mmgr_line_put(&engine_note.line, ": component ");
        mmgr_line_decimal(&engine_note.line, links->wide_component, 1u);
        mmgr_line_put(&engine_note.line, " needs K past 64 bits, past 32 bits");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    else if (links->why == SORT_WHY_WIDE)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  sort: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": frames ");
        mmgr_line_decimal(&engine_note.line, frame, 1u);
        mmgr_line_put(&engine_note.line, " and ");
        mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
        mmgr_line_put(&engine_note.line, ": component ");
        mmgr_line_decimal(&engine_note.line, links->wide_component, 1u);
        mmgr_line_put(&engine_note.line, " needs K = ");
        mmgr_line_decimal(&engine_note.line, links->needs, 1u);
        mmgr_line_put(&engine_note.line, ", past 32 bits");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    else if (links->why == SORT_WHY_SPAN)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  sort: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": frames ");
        mmgr_line_decimal(&engine_note.line, frame, 1u);
        mmgr_line_put(&engine_note.line, " and ");
        mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
        mmgr_line_put(&engine_note.line, ": the places' weighted squared spans sum past 2^63 - 1");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    else if (links->why == SORT_WHY_GATE)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  sort: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": frames ");
        mmgr_line_decimal(&engine_note.line, frame, 1u);
        mmgr_line_put(&engine_note.line, " and ");
        mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
        mmgr_line_put(&engine_note.line, ": the gate's ties pass ");
        mmgr_line_decimal(&engine_note.line, SORT_COUNT_MAX, 1u);
        mmgr_line_put(&engine_note.line, " pairs");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    else if (links->why == SORT_WHY_MATCHING)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  sort: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": frames ");
        mmgr_line_decimal(&engine_note.line, frame, 1u);
        mmgr_line_put(&engine_note.line, " and ");
        mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
        mmgr_line_put(&engine_note.line, ": the matching errored");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    else
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  sort: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": frames ");
        mmgr_line_decimal(&engine_note.line, frame, 1u);
        mmgr_line_put(&engine_note.line, " and ");
        mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
        mmgr_line_put(&engine_note.line, ": the gate's memory could not be reserved or the device errored (why ");
        mmgr_line_decimal(&engine_note.line, links->why, 1u);
        mmgr_line_put(&engine_note.line, ")");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
}

// the file's place is its end: every frame read whole, and nothing past the last
static int sort_at_end(PlatformFile *file)
{
    const long long place = platform_file_tell(file);
    const int ended = (place >= 0LL) && (platform_file_seek(file, 0LL, PLATFORM_FILE_FROM_END) == 0);
    return ended && (platform_file_tell(file) == place);
}

// the sample's first pass, written whole. With `first` set the header names O7's term, which the second pass makes
// true, and every pair's gate is retained for O7's count
static int sort_frames(const char *sample, const unsigned int weights[ENGINE_AXES], unsigned int still,
                       unsigned int first, PlatformFile *points, PlatformFile *drift, PlatformFile *links_file,
                       SortWalk *walk, SortResults *results)
{
    unsigned int head[SORT_POINTS_HEADER_WORDS];
    unsigned int drift_head[SORT_DRIFT_HEADER_WORDS];
    int ok = sort_read(points, head, EMBED_SIZEOF(head)) &&
             sort_skip(points, (1ULL + SCAN_READINGS) * EMBED_SIZEOF(unsigned long long)) &&
             sort_read(drift, drift_head, EMBED_SIZEOF(drift_head));
    if (ok == 0)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  sort: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": its .points or .drift head did not read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    const int agree = (head[0] == drift_head[0]) && (head[1] == drift_head[1]) && (head[2] == drift_head[2]) &&
                      (head[3] == drift_head[3]);
    const int weighed = (drift_head[4] == weights[0]) && (drift_head[5] == weights[1]) && (drift_head[6] == weights[2]);
    const unsigned long long plane = (unsigned long long)head[2] * head[3];
    const int sized = (head[1] != 0u) && (plane != 0ULL) && (plane <= (0x7FFFFFFFULL / head[1]));
    if (agree == 0)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  sort: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": its .points reads ");
        mmgr_line_decimal(&engine_note.line, head[0], 1u);
        mmgr_line_put(&engine_note.line, " frames of ");
        mmgr_line_decimal(&engine_note.line, head[1], 1u);
        mmgr_line_put(&engine_note.line, " x ");
        mmgr_line_decimal(&engine_note.line, head[2], 1u);
        mmgr_line_put(&engine_note.line, " x ");
        mmgr_line_decimal(&engine_note.line, head[3], 1u);
        mmgr_line_put(&engine_note.line, ", its .drift ");
        mmgr_line_decimal(&engine_note.line, drift_head[0], 1u);
        mmgr_line_put(&engine_note.line, " frames of ");
        mmgr_line_decimal(&engine_note.line, drift_head[1], 1u);
        mmgr_line_put(&engine_note.line, " x ");
        mmgr_line_decimal(&engine_note.line, drift_head[2], 1u);
        mmgr_line_put(&engine_note.line, " x ");
        mmgr_line_decimal(&engine_note.line, drift_head[3], 1u);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    else if (weighed == 0)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  sort: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": its .drift weights ");
        mmgr_line_decimal(&engine_note.line, drift_head[4], 1u);
        mmgr_line_put(&engine_note.line, ", ");
        mmgr_line_decimal(&engine_note.line, drift_head[5], 1u);
        mmgr_line_put(&engine_note.line, ", ");
        mmgr_line_decimal(&engine_note.line, drift_head[6], 1u);
        mmgr_line_put(&engine_note.line, " are not voxel_pm's ");
        mmgr_line_decimal(&engine_note.line, weights[0], 1u);
        mmgr_line_put(&engine_note.line, ", ");
        mmgr_line_decimal(&engine_note.line, weights[1], 1u);
        mmgr_line_put(&engine_note.line, ", ");
        mmgr_line_decimal(&engine_note.line, weights[2], 1u);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    else if (sized == 0)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  sort: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": its view ");
        mmgr_line_decimal(&engine_note.line, head[1], 1u);
        mmgr_line_put(&engine_note.line, " x ");
        mmgr_line_decimal(&engine_note.line, head[2], 1u);
        mmgr_line_put(&engine_note.line, " x ");
        mmgr_line_decimal(&engine_note.line, head[3], 1u);
        mmgr_line_put(&engine_note.line, " passes 2^31 - 1 voxels");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    const unsigned int header[SORT_HEADER_WORDS] = {
        head[0],    head[1],
        head[2],    head[3],
        weights[0], weights[1],
        weights[2], SORT_TERMS | ((still != 0u) ? SORT_TERM_STILL : 0u) | ((first != 0u) ? SORT_TERM_FIRST : 0u)};
    // a head that errored has reported why above; the header's write and frame 0's read each report their own
    const int headed = agree && weighed && sized;
    const int written = headed && sort_write(links_file, header, EMBED_SIZEOF(header));
    ok = written && ((head[0] == 0u) || sort_frame_read(points, drift, head, 0u, &walk->frames[0]));
    if (headed && (written == 0))
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  sort: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": its .links header could not be written");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    else if (written && (ok == 0))
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  sort: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": frame 0 did not read, or a voxel lies outside the view");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    results->frames = (ok && (head[0] != 0u)) ? 1ULL : 0ULL;
    SortFrame *now = &walk->frames[0];
    SortFrame *next = &walk->frames[1];
    for (unsigned int frame = 0u; ok && ((frame + 1u) < head[0]); frame += 1u)
    {
        const int read_complete = sort_frame_read(points, drift, head, frame + 1u, next);
        ok = read_complete && sort_predict(head, now, next, still, results);
        if (read_complete == 0)
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  sort: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": frame ");
            mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
            mmgr_line_put(&engine_note.line, " did not read, or a voxel lies outside the view");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        else if (ok == 0)
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  sort: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": frames ");
            mmgr_line_decimal(&engine_note.line, frame, 1u);
            mmgr_line_put(&engine_note.line, " and ");
            mmgr_line_decimal(&engine_note.line, frame + 1u, 1u);
            mmgr_line_put(&engine_note.line, ": a prediction passes 32 bits");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        const SortPairRequest pair = {{weights[0], weights[1], weights[2]},
                                      now->count,
                                      next->count,
                                      now->places,
                                      now->predictions,
                                      next->places,
                                      (still != 0u) ? now->stills : EMBED_NULL};
        const long chosen = ok ? sort_link_pair(&pair, &walk->links) : SORT_ERROR;
        if (ok && (chosen == SORT_ERROR))
        {
            sort_error_print(sample, frame, &walk->links);
        }
        ok = ok && (chosen != SORT_ERROR) && sort_pair_write(links_file, walk, now, next);
        // each chosen link carries its motion, less the drift, to its target
        for (unsigned int at = 0u; ok && (at < walk->links.pairs); at += 1u)
        {
            if ((walk->links.flags[at] & SORT_GATE_CHOSEN) == 0u)
            {
                continue;
            }
            const unsigned int source = walk->links.source[at];
            const unsigned int target = walk->links.target[at];
            next->carried[target] = 1u;
            for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
            {
                next->motion[(ENGINE_AXES * (embed_word)target) + axis] =
                    (long long)next->places[(ENGINE_AXES * (embed_word)target) + axis] -
                    (long long)now->places[(ENGINE_AXES * (embed_word)source) + axis] - (long long)next->lag[axis];
            }
        }
        results->frames += ok ? 1ULL : 0ULL;
        results->pairs += ok ? 1ULL : 0ULL;
        results->sources += ok ? now->count : 0ULL;
        results->gate += ok ? walk->links.pairs : 0ULL;
        results->components += ok ? walk->links.components : 0ULL;
        results->chosen += ok ? walk->links.chosen : 0ULL;
        results->retained += ok ? walk->links.retained : 0ULL;
        results->level += ok ? walk->links.level : 0ULL;
        results->crossed += ok ? walk->links.crossed : 0ULL;
        results->gate_microseconds += walk->links.gate_microseconds;
        results->match_microseconds += walk->links.match_microseconds;
        sort_links_release(&walk->links);
        SortFrame *const passed = now;
        now = next;
        next = passed;
    }
    const int ended = ok && sort_at_end(points) && sort_at_end(drift);
    if (ok && (ended == 0))
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  sort: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": its .points or .drift does not end at its last frame");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    if ((agree != 0) && (weighed != 0) && (sized != 0) && (ended == 0))
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  sort: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": the links stopped at frame ");
        mmgr_line_decimal(&engine_note.line, results->frames, 1u);
        mmgr_line_put(&engine_note.line, " of ");
        mmgr_line_decimal(&engine_note.line, head[0], 1u);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    return ended;
}

static int sort_key_order(const void *one, const void *other)
{
    const unsigned long long left = *(const unsigned long long *)one;
    const unsigned long long right = *(const unsigned long long *)other;
    return (left < right) ? -1 : ((left > right) ? 1 : 0);
}

static int sort_count_find(const void *key, const void *entry)
{
    const unsigned long long length = *(const unsigned long long *)key;
    const unsigned long long there = ((const SortFirstCount *)entry)->length;
    return (length < there) ? -1 : ((length > there) ? 1 : 0);
}

// O7's keys from the `frame_pairs` pair records of the written first pass, the .links after its header. A key is a
// gate pair's distance doubled, plus 1 when the pair is first-rank. Every distance is at max 2^63 - 1, and doubled it
// fits 64 bits. A pass over the .links counts the gate pairs into `key_count`. This call then takes the keys once at
// that count, and a second pass fills them. EMBED_NULL where a record does not read or the pool refuses a cell
static unsigned long long *sort_first_keys(PlatformFile *links_file, unsigned int frame_pairs, embed_word *key_count)
{
    const long long start = (long long)(SORT_HEADER_WORDS * EMBED_SIZEOF(unsigned int));
    int ok = platform_file_seek(links_file, start, PLATFORM_FILE_FROM_START) == 0;
    embed_word counted = 0u;
    for (unsigned int pair = 0u; ok && (pair < frame_pairs); pair += 1u)
    {
        unsigned int record[SORT_PAIR_WORDS];
        ok = sort_read(links_file, record, EMBED_SIZEOF(record)) &&
             sort_skip(links_file, ((SORT_SOURCE_WORDS * (unsigned long long)record[0]) +
                                    (SORT_GATE_WORDS * (unsigned long long)record[2])) *
                                       EMBED_SIZEOF(unsigned int));
        counted += ok ? (embed_word)record[2] : 0u;
    }
    *key_count = counted;
    // The keys last until sort_first_count makes the count from them and gives them back: the temporary tier
    unsigned long long *const keys =
        ok ? (unsigned long long *)platform_cell_taken((counted + 1u) * EMBED_SIZEOF(unsigned long long),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    ok = (keys != EMBED_NULL) && (platform_file_seek(links_file, start, PLATFORM_FILE_FROM_START) == 0);
    embed_word filled = 0u;
    for (unsigned int pair = 0u; ok && (pair < frame_pairs); pair += 1u)
    {
        unsigned int record[SORT_PAIR_WORDS];
        ok = sort_read(links_file, record, EMBED_SIZEOF(record)) &&
             sort_skip(links_file, SORT_SOURCE_WORDS * (unsigned long long)record[0] * EMBED_SIZEOF(unsigned int)) &&
             (record[2] <= (counted - filled));
        const embed_word gate_words = SORT_GATE_WORDS * (embed_word)(ok ? record[2] : 0u);
        // This loop gives back the gate records of a pair before the next pair: the temporary tier
        unsigned int *const gate =
            ok ? (unsigned int *)platform_cell_taken((gate_words + 1u) * EMBED_SIZEOF(unsigned int),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
               : EMBED_NULL;
        ok = (gate != EMBED_NULL) && sort_read(links_file, gate, gate_words * EMBED_SIZEOF(unsigned int));
        for (unsigned int at = 0u; ok && (at < record[2]); at += 1u)
        {
            const unsigned int *const word = &gate[SORT_GATE_WORDS * (embed_word)at];
            // the cost as its low word, then its high
            const unsigned long long length = (unsigned long long)word[2] | ((unsigned long long)word[3] << 32u);
            keys[filled] = (length << 1u) | (((word[6] & SORT_GATE_FORWARD) != 0u) ? 1ULL : 0ULL);
            filled += 1u;
        }
        platform_cell_released(gate, platform_place_g_program_owner);
    }
    if ((ok == 0) || (filled != counted))
    {
        platform_cell_released(keys, platform_place_g_program_owner);
        return EMBED_NULL;
    }
    return keys;
}

// O7's count over the keys of the sample's first pass, sorted: each distinct distance with its pairs and first-rank
// pairs, in ascending order, then pooled. This call takes the count once at the distinct distances. The count lasts
// until sort_first gives it back
static int sort_first_count(PlatformFile *links_file, unsigned int frame_pairs, SortWalk *walk, SortResults *results,
                            embed_word *key_count)
{
    unsigned long long *const keys = sort_first_keys(links_file, frame_pairs, key_count);
    if (keys == EMBED_NULL)
    {
        return 0;
    }
    const embed_word keyed = *key_count;
    {
        // the sort of MMgr, a merge through a temporary cell of every element
        void *const sort_scratch = platform_cell_taken((unsigned long long)keyed * EMBED_SIZEOF(unsigned long long),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (sort_scratch == EMBED_NULL)
        {
            platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
            platform_process_ended(1);
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = keys, .bytes = EMBED_SIZEOF(unsigned long long),
                         .scratch = sort_scratch, .count = keyed, .order = sort_key_order);
        platform_cell_released(sort_scratch, platform_place_g_program_owner);
    }
    embed_word distinct = 0u;
    for (embed_word at = 0u; at < keyed; at += 1u)
    {
        distinct += ((at == 0u) || ((keys[at] >> 1u) != (keys[at - 1u] >> 1u))) ? 1u : 0u;
    }
    // The count lasts across the second pass of the sample until sort_first gives it back: the temporary tier
    walk->counts = (SortFirstCount *)platform_cell_taken((distinct + 1u) * EMBED_SIZEOF(SortFirstCount),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    walk->counted = 0u;
    for (embed_word at = 0u; (walk->counts != EMBED_NULL) && (at < keyed); at += 1u)
    {
        const unsigned long long length = keys[at] >> 1u;
        if ((walk->counted == 0u) || (walk->counts[walk->counted - 1u].length != length))
        {
            SortFirstCount *const opened = &walk->counts[walk->counted];
            opened->length = length;
            opened->firsts = 0ULL;
            opened->pairs = 0ULL;
            opened->level = 0ULL;
            walk->counted += 1u;
        }
        walk->counts[walk->counted - 1u].firsts += keys[at] & 1ULL;
        walk->counts[walk->counted - 1u].pairs += 1ULL;
    }
    platform_cell_released(keys, platform_place_g_program_owner);
    results->distinct = walk->counted;
    return (walk->counts != EMBED_NULL) &&
           sort_first_pool(walk->counts, walk->counted, &results->blocks, &results->levels);
}

// O7 on one frame pair of the written first pass, the .links at its pair record: each gate pair's cost becomes its
// distance's level, the pair is weighed, matched and its crossings counted again, and its pair record and gate records
// are rewritten in place. Its source records are passed over as they are
static int sort_first_pair(const char *sample, unsigned int frame, const unsigned int weights[ENGINE_AXES],
                           const SortFrame *now, const SortFrame *next, PlatformFile *links_file, SortWalk *walk,
                           SortResults *results)
{
    SortLinks *const links = &walk->links;
    const long long start = platform_file_tell(links_file);
    unsigned int record[SORT_PAIR_WORDS];
    int ok = (start >= 0LL) && sort_read(links_file, record, EMBED_SIZEOF(record)) && (record[0] == now->count) &&
             (record[1] == next->count);
    const unsigned int pairs = ok ? record[2] : 0u;
    const unsigned long long source_bytes =
        SORT_SOURCE_WORDS * (unsigned long long)now->count * EMBED_SIZEOF(unsigned int);
    const embed_word gate_words = SORT_GATE_WORDS * (embed_word)pairs;
    // This call gives back the gate records of the pair before it returns: the temporary tier
    unsigned int *const gate =
        ok ? (unsigned int *)platform_cell_taken((gate_words + 1u) * EMBED_SIZEOF(unsigned int),
                                                 platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    ok = (gate != EMBED_NULL) && sort_skip(links_file, source_bytes) && sort_links_taken(links, pairs) &&
         sort_read(links_file, gate, gate_words * EMBED_SIZEOF(unsigned int));
    for (unsigned int pair = 0u; ok && (pair < pairs); pair += 1u)
    {
        const unsigned int *const word = &gate[SORT_GATE_WORDS * (embed_word)pair];
        // the cost as its low word, then its high
        const unsigned long long length = (unsigned long long)word[2] | ((unsigned long long)word[3] << 32u);
        const SortFirstCount *const found = (const SortFirstCount *)platform_sorted_found(
            &length, walk->counts, walk->counted, EMBED_SIZEOF(SortFirstCount), sort_count_find);
        ok = found != EMBED_NULL;
        links->source[pair] = word[0];
        links->target[pair] = word[1];
        links->cost[pair] = ok ? found->level : 0ULL;
        links->flags[pair] = word[6] & ~SORT_GATE_CHOSEN;
    }
    links->pairs = ok ? pairs : 0u;
    const SortPairRequest request = {{weights[0], weights[1], weights[2]},
                                     now->count,
                                     next->count,
                                     now->places,
                                     EMBED_NULL,
                                     next->places,
                                     EMBED_NULL};
    const long chosen = ok ? sort_link_again(&request, links) : SORT_ERROR;
    if (ok && (chosen == SORT_ERROR))
    {
        sort_error_print(sample, frame, links);
    }
    // the components are the gate's, which the costs do not change
    ok = ok && (chosen != SORT_ERROR) && (links->components == record[3]);
    const unsigned long long counted[3] = {links->retained, links->level, links->crossed};
    record[4] = links->chosen;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        // a 64-bit count as its low word, then its high
        record[5u + (2u * at)] = (unsigned int)(counted[at] & 0xFFFFFFFFULL);
        record[6u + (2u * at)] = (unsigned int)(counted[at] >> 32u);
    }
    for (unsigned int pair = 0u; ok && (pair < pairs); pair += 1u)
    {
        unsigned int *const word = &gate[SORT_GATE_WORDS * (embed_word)pair];
        results->changed += (((word[6] ^ links->flags[pair]) & SORT_GATE_CHOSEN) != 0u) ? 1ULL : 0ULL;
        // the cost as its low word, then its high
        word[2] = (unsigned int)(links->cost[pair] & 0xFFFFFFFFULL);
        word[3] = (unsigned int)(links->cost[pair] >> 32u);
        word[4] = links->weight[pair];
        word[5] = links->component[pair];
        word[6] = links->flags[pair];
    }
    // a stream read and then written is placed between the two, and again before the next read
    ok = ok && (platform_file_seek(links_file, start, PLATFORM_FILE_FROM_START) == 0) &&
         sort_write(links_file, record, EMBED_SIZEOF(record)) && sort_skip(links_file, source_bytes) &&
         sort_write(links_file, gate, gate_words * EMBED_SIZEOF(unsigned int)) &&
         (platform_file_seek(links_file, 0LL, PLATFORM_FILE_FROM_HERE) == 0);
    results->components += ok ? links->components : 0ULL;
    results->chosen += ok ? links->chosen : 0ULL;
    results->retained += ok ? links->retained : 0ULL;
    results->level += ok ? links->level : 0ULL;
    results->crossed += ok ? links->crossed : 0ULL;
    results->match_microseconds += links->match_microseconds;
    sort_links_release(links);
    platform_cell_released(gate, platform_place_g_program_owner);
    return ok;
}

// O7's second pass over a sample whose first pass is written whole: the count, pooled, then each frame pair again from
// the .points' places and the .links' gates, its records rewritten in place. The predictions and the source records
// stay the first pass's, and the results' components, chosen links and crossings become the second pass's
static int sort_first(const char *sample, const unsigned int weights[ENGINE_AXES], PlatformFile *points,
                      PlatformFile *drift, PlatformFile *links_file, SortWalk *walk, SortResults *results)
{
    unsigned int head[SORT_POINTS_HEADER_WORDS];
    unsigned int drift_head[SORT_DRIFT_HEADER_WORDS];
    // the first pass read both files whole and checked their heads. This pass reads them again from their starts
    const int headed = (platform_file_seek(points, 0LL, PLATFORM_FILE_FROM_START) == 0) &&
                       (platform_file_seek(drift, 0LL, PLATFORM_FILE_FROM_START) == 0) &&
                       sort_read(points, head, EMBED_SIZEOF(head)) &&
                       sort_skip(points, (1ULL + SCAN_READINGS) * EMBED_SIZEOF(unsigned long long)) &&
                       sort_read(drift, drift_head, EMBED_SIZEOF(drift_head));
    // the first pass wrote a pair record for each frame but the last
    const unsigned int frame_pairs = (headed && (head[0] != 0u)) ? (head[0] - 1u) : 0u;
    embed_word key_count = 0u;
    if ((headed == 0) || (sort_first_count(links_file, frame_pairs, walk, results, &key_count) == 0))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  sort: ");
            mmgr_line_put(&engine_note.line, sample);
            mmgr_line_put(&engine_note.line, ": O7's count of ");
            mmgr_line_decimal(&engine_note.line, (unsigned long long)key_count, 1u);
            mmgr_line_put(&engine_note.line, " gate pairs could not be reserved or did not pool");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_cell_released(walk->counts, platform_place_g_program_owner);
        walk->counts = EMBED_NULL;
        walk->counted = 0u;
        return 0;
    }
    int ok = (platform_file_seek(links_file, (long long)(SORT_HEADER_WORDS * EMBED_SIZEOF(unsigned int)),
                                 PLATFORM_FILE_FROM_START) == 0) &&
             ((head[0] == 0u) || sort_frame_read(points, drift, head, 0u, &walk->frames[0]));
    results->components = 0ULL;
    results->chosen = 0ULL;
    results->retained = 0ULL;
    results->level = 0ULL;
    results->crossed = 0ULL;
    results->changed = 0ULL;
    SortFrame *now = &walk->frames[0];
    SortFrame *next = &walk->frames[1];
    unsigned int frame = 0u;
    while (ok && ((frame + 1u) < head[0]))
    {
        ok = sort_frame_read(points, drift, head, frame + 1u, next) &&
             sort_first_pair(sample, frame, weights, now, next, links_file, walk, results);
        SortFrame *const passed = now;
        now = next;
        next = passed;
        frame += ok ? 1u : 0u;
    }
    ok = ok && sort_at_end(links_file);
    if (ok == 0)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  sort: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": O7's second pass stopped at frame ");
        mmgr_line_decimal(&engine_note.line, frame, 1u);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    platform_cell_released(walk->counts, platform_place_g_program_owner);
    walk->counts = EMBED_NULL;
    walk->counted = 0u;
    return ok;
}

// one sample. Its frames and the cells of the device come once at `max_points`, the max points of a frame of the
// sample. sort_points_max counts it first
static int sort_sample(const SortRequest *request, const char *sample, unsigned int max_points,
                       const unsigned int weights[ENGINE_AXES], SortWalk *walk, SortResults *results)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = results, .bytes = EMBED_SIZEOF(*results), .val = 0);
    char points_path[ENGINE_PATH_CAPACITY];
    char drift_path[ENGINE_PATH_CAPACITY];
    char links_path[ENGINE_PATH_CAPACITY];
    PlatformFile *const points =
        engine_sample_path(points_path, EMBED_SIZEOF(points_path), request->set, sample, ".points")
            ? platform_file_open(points_path, "rb")
            : EMBED_NULL;
    PlatformFile *const drift = engine_sample_path(drift_path, EMBED_SIZEOF(drift_path), request->set, sample, ".drift")
                                    ? platform_file_open(drift_path, "rb")
                                    : EMBED_NULL;
    const int named = engine_sample_path(links_path, EMBED_SIZEOF(links_path), request->set, sample, ".links");
    // opened for update: O7's second pass reads the written first pass back and rewrites it in place
    PlatformFile *const links_file =
        ((points != EMBED_NULL) && (drift != EMBED_NULL) && named) ? platform_file_open(links_path, "w+b") : EMBED_NULL;
    if (links_file == EMBED_NULL)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  sort: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": its .points or .drift in ");
        mmgr_line_put(&engine_note.line, request->set);
        mmgr_line_put(&engine_note.line, " did not open, or its .links could not be made");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    // a frame past the matching's bound errors at its read. The cells stop at that bound
    const unsigned int capacity = (max_points <= SORT_COUNT_MAX) ? max_points : SORT_COUNT_MAX;
    const int taken = (links_file != EMBED_NULL) && sort_frame_taken(&walk->frames[0], capacity) &&
                      sort_frame_taken(&walk->frames[1], capacity) && ((capacity == 0u) || sort_reserve(capacity));
    if ((links_file != EMBED_NULL) && (taken == 0))
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  sort: ");
        mmgr_line_put(&engine_note.line, sample);
        mmgr_line_put(&engine_note.line, ": the pool refused the frames or the cells of the device at ");
        mmgr_line_decimal(&engine_note.line, capacity, 1u);
        mmgr_line_put(&engine_note.line, " points");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    const int ok =
        taken &&
        sort_frames(sample, weights, request->still, request->first, points, drift, links_file, walk, results) &&
        ((request->first == 0u) || sort_first(sample, weights, points, drift, links_file, walk, results));
    sort_links_release(&walk->links);
    sort_given();
    sort_frame_free(&walk->frames[1]);
    sort_frame_free(&walk->frames[0]);
    const int closed = (links_file != EMBED_NULL) && (platform_file_close(links_file) == 0);
    if (points != EMBED_NULL)
    {
        platform_file_close(points);
    }
    if (drift != EMBED_NULL)
    {
        platform_file_close(drift);
    }
    // a sample that errors leaves no .links, not even one an earlier run wrote
    if (named && ((ok == 0) || (closed == 0)))
    {
        (void)platform_file_removed(links_path);
    }
    return ok && closed;
}

extern "C" long sort_link_set(const SortRequest *request)
{
    if ((request == EMBED_NULL) || (request->set == EMBED_NULL) || (request->samples == EMBED_NULL) ||
        (request->count == 0u) || (request->error == EMBED_NULL))
    {
        return SORT_ERROR;
    }
    unsigned int weights[ENGINE_AXES];
    if (drift_weights(request->voxel_pm, weights) == 0)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  sort: voxel_pm ");
            mmgr_line_decimal(&engine_note.line, request->voxel_pm[0], 1u);
            mmgr_line_put(&engine_note.line, ", ");
            mmgr_line_decimal(&engine_note.line, request->voxel_pm[1], 1u);
            mmgr_line_put(&engine_note.line, ", ");
            mmgr_line_decimal(&engine_note.line, request->voxel_pm[2], 1u);
            mmgr_line_put(
                &engine_note.line,
                " gives no weights: a size is zero, or a size over their greatest common divisor squares past 32 bits");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return SORT_ERROR;
    }
    const unsigned int terms =
        SORT_TERMS | ((request->still != 0u) ? SORT_TERM_STILL : 0u) | ((request->first != 0u) ? SORT_TERM_FIRST : 0u);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the sort's weights: ");
        mmgr_line_decimal(output_line, weights[0], 1u);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, weights[1], 1u);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, weights[2], 1u);
        mmgr_line_put(output_line, ", each the square of voxel_pm ");
        mmgr_line_decimal(output_line, request->voxel_pm[0], 1u);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, request->voxel_pm[1], 1u);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, request->voxel_pm[2], 1u);
        mmgr_line_put(output_line, " over their greatest common divisor; the cost's terms ");
        mmgr_line_decimal(output_line, terms, 1u);
        mmgr_line_put(output_line, ": the weighted squared distance, ");
        mmgr_line_put(output_line, (request->still != 0u) ? "the still term, " : "");
        mmgr_line_put(output_line, (request->first != 0u) ? "O7's first term, " : "");
        mmgr_line_put(output_line, "and no shape term");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    if (request->still != 0u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the still term: the gate also takes each source's still place, its place carried "
                                   "by the lag alone, forward to its nearest targets, and a pair's cost is the lesser "
                                   "of its distances from the prediction and from the still place");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    if (request->first != 0u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line,
                      "  O7's first term: once a sample's first pass is written, each gate pair's cost is its "
                      "distance's level in the sample's share of first-rank pairs at that distance, pooled by "
                      "pool-adjacent-violators until it never rises with the distance, the max first; each frame pair "
                      "is weighed and matched again on those costs, its predictions the first pass's");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "sample", 24u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "frames", 6u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "chosen", 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, "gate pairs, components, sources; retained, level,"
                                   " crossed; outside, carried; gate us, match us");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    SortWalk walk;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &walk, .bytes = EMBED_SIZEOF(walk), .val = 0);
    SortResults totals;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &totals, .bytes = EMBED_SIZEOF(totals), .val = 0);
    unsigned int failed = 0u;
    for (unsigned int at = 0u; at < request->count; at += 1u)
    {
        SortResults results;
        const char *const sample = request->samples[at];
        unsigned int max_points = 0u;
        const int counted = sort_points_max(request->set, &request->samples[at], 1u, &max_points);
        if ((counted == 0) || (sort_sample(request, sample, max_points, weights, &walk, &results) == 0))
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  sort: ");
                mmgr_line_put(&engine_note.line, sample);
                mmgr_line_put(&engine_note.line, " failed");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            failed += 1u;
            continue;
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, sample, 24u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, results.frames, 6u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, results.chosen, 10u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal(output_line, results.gate, 1u);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, results.components, 1u);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, results.sources, 1u);
            mmgr_line_put(output_line, "; ");
            mmgr_line_decimal(output_line, results.retained, 1u);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, results.level, 1u);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, results.crossed, 1u);
            mmgr_line_put(output_line, "; ");
            mmgr_line_decimal(output_line, results.outside, 1u);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, results.carried, 1u);
            mmgr_line_put(output_line, "; ");
            mmgr_line_decimal(output_line, results.gate_microseconds, 1u);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, results.match_microseconds, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        if (request->first != 0u)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, sample, 24u);
            mmgr_line_put(output_line, " O7: ");
            mmgr_line_decimal(output_line, results.distinct, 1u);
            mmgr_line_put(output_line, " distinct distances pooled into ");
            mmgr_line_decimal(output_line, results.blocks, 1u);
            mmgr_line_put(output_line, " blocks at ");
            mmgr_line_decimal(output_line, results.levels, 1u);
            mmgr_line_put(output_line, " levels; ");
            mmgr_line_decimal(output_line, results.changed, 1u);
            mmgr_line_put(output_line, " chosen flags changed from the first pass");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        totals.changed += results.changed;
        totals.frames += results.frames;
        totals.pairs += results.pairs;
        totals.sources += results.sources;
        totals.gate += results.gate;
        totals.components += results.components;
        totals.chosen += results.chosen;
        totals.retained += results.retained;
        totals.level += results.level;
        totals.crossed += results.crossed;
        totals.outside += results.outside;
        totals.carried += results.carried;
        totals.gate_microseconds += results.gate_microseconds;
        totals.match_microseconds += results.match_microseconds;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  sorted ");
        mmgr_line_decimal(output_line, request->count - failed, 1u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, request->count, 1u);
        mmgr_line_put(output_line, " samples: ");
        mmgr_line_decimal(output_line, totals.frames, 1u);
        mmgr_line_put(output_line, " frames, ");
        mmgr_line_decimal(output_line, totals.pairs, 1u);
        mmgr_line_put(output_line, " frame pairs; ");
        mmgr_line_decimal(output_line, totals.sources, 1u);
        mmgr_line_put(output_line, " sources, ");
        mmgr_line_decimal(output_line, totals.gate, 1u);
        mmgr_line_put(output_line, " gate pairs, ");
        mmgr_line_decimal(output_line, totals.components, 1u);
        mmgr_line_put(output_line, " components, ");
        mmgr_line_decimal(output_line, totals.chosen, 1u);
        mmgr_line_put(output_line, " chosen; ");
        mmgr_line_decimal(output_line, totals.retained, 1u);
        mmgr_line_put(output_line, " retained, ");
        mmgr_line_decimal(output_line, totals.level, 1u);
        mmgr_line_put(output_line, " level, ");
        mmgr_line_decimal(output_line, totals.crossed, 1u);
        mmgr_line_put(output_line, " crossed; ");
        mmgr_line_decimal(output_line, totals.outside, 1u);
        mmgr_line_put(output_line, " outside, ");
        mmgr_line_decimal(output_line, totals.carried, 1u);
        mmgr_line_put(output_line, " carried; gate ");
        mmgr_line_decimal(output_line, totals.gate_microseconds, 1u);
        mmgr_line_put(output_line, " us, match ");
        mmgr_line_decimal(output_line, totals.match_microseconds, 1u);
        mmgr_line_put(output_line, " us");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    if (request->first != 0u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  O7 over the samples sorted: ");
        mmgr_line_decimal(output_line, totals.changed, 1u);
        mmgr_line_put(output_line, " chosen flags changed from the first pass");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (failed == 0u) ? 0L : SORT_ERROR;
}
