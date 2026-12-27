// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tower.cu: the tower's kernels and plan. The lifting step itself is tower_lifting.h's, which the host's lift shares
#include "../../../../../includes/codecs/tower/tower_lifting.h"
#include "../../../../../includes/compute/tessera/tessera_job.h"
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/platform/platform_device.h"
#include "../../engine_config.h"
#include "tower.h"
#include "tower_internal.h"

#include "memoria_operor/memoria_operor.h"

static unsigned int tower_blocks(unsigned long long count);

static int tower_edge_reserve(unsigned int entries, EngineError *error);

// The bytes of the cells for `lanes`, in the order that the reserve takes them: the coefficients, the scratch, the flag
// and the mismatch count
static void tower_slices(embed_word lanes, unsigned long long bytes[TOWER_SLICES]);

static TowerResident s_tower_resident;

PLATFORM_DEVICE_KERNEL(tower_forward_kernel, const int *from, int *to, TowerStep step, unsigned int *overflow)
#if defined(__CUDACC__)
{
    tower_forward_span(from, to, step, overflow, ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x,
                       (unsigned long long)gridDim.x * blockDim.x);
}
#endif

PLATFORM_DEVICE_KERNEL(tower_inverse_kernel, const int *from, int *to, TowerStep step)
#if defined(__CUDACC__)
{
    tower_inverse_span(from, to, step, ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x,
                       (unsigned long long)gridDim.x * blockDim.x);
}
#endif

PLATFORM_DEVICE_KERNEL(tower_copy_kernel, const int *from, int *to, TowerStep step)
#if defined(__CUDACC__)
{
    tower_copy_span(from, to, step, ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x,
                    (unsigned long long)gridDim.x * blockDim.x);
}

__device__ void tower_edge_span(int *state, TowerStep region, const unsigned int *table, unsigned int index_bits,
                                unsigned long long first, unsigned long long jump)
{
    const unsigned int mask = (1u << index_bits) - 1u;
    for (unsigned long long index = first; index < region.count; index += jump)
    {
        unsigned long long offset = 0ULL;
        unsigned long long rest = index;
        for (unsigned int axis = 4u; axis > 0u; axis -= 1u)
        {
            const unsigned long long digit = rest % region.extent[axis - 1u];
            rest /= region.extent[axis - 1u];
            offset += digit * region.stride[axis - 1u];
        }
        // The table permutes the low index_bits, and the high bits pass through. The map is a bijection on the word
        const unsigned int word = (unsigned int)state[offset];
        state[offset] = (int)((word & ~mask) | table[word & mask]);
    }
}
#endif

PLATFORM_DEVICE_KERNEL(tower_edge_kernel, int *state, TowerStep region, const unsigned int *table,
                       unsigned int index_bits)
#if defined(__CUDACC__)
{
    tower_edge_span(state, region, table, index_bits, ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x,
                    (unsigned long long)gridDim.x * blockDim.x);
}

__device__ void tower_widen_span(const unsigned short *lanes, unsigned long long count, int *to,
                                 unsigned long long first, unsigned long long jump)
{
    for (unsigned long long index = first; index < count; index += jump)
    {
        // a 16-bit lane widens to int exactly
        to[index] = (int)lanes[index];
    }
}
#endif

PLATFORM_DEVICE_KERNEL(tower_widen_kernel, const unsigned short *lanes, unsigned long long count, int *to)
#if defined(__CUDACC__)
{
    tower_widen_span(lanes, count, to, ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x,
                     (unsigned long long)gridDim.x * blockDim.x);
}

__device__ void tower_take_span(const int *values, unsigned long long count, int *to, unsigned int *overflow,
                                unsigned long long first, unsigned long long jump)
{
    for (unsigned long long index = first; index < count; index += jump)
    {
        const int value = values[index];
        if ((value >= TOWER_LIMIT) || (value <= -TOWER_LIMIT))
        {
            atomicOr(overflow, 1u);
        }
        to[index] = value;
    }
}
#endif

PLATFORM_DEVICE_KERNEL(tower_take_kernel, const int *values, unsigned long long count, int *to, unsigned int *overflow)
#if defined(__CUDACC__)
{
    tower_take_span(values, count, to, overflow, ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x,
                    (unsigned long long)gridDim.x * blockDim.x);
}

__device__ void tower_differ_span(const int *rebuilt, const unsigned short *lanes, unsigned long long count,
                                  unsigned long long *mismatches, unsigned long long first, unsigned long long jump)
{
    unsigned long long differ = 0ULL;
    for (unsigned long long index = first; index < count; index += jump)
    {
        differ += (rebuilt[index] != (int)lanes[index]) ? 1ULL : 0ULL;
    }
    if (differ != 0ULL)
    {
        atomicAdd(mismatches, differ);
    }
}
#endif

PLATFORM_DEVICE_KERNEL(tower_differ_kernel, const int *rebuilt, const unsigned short *lanes, unsigned long long count,
                       unsigned long long *mismatches)
#if defined(__CUDACC__)
{
    tower_differ_span(rebuilt, lanes, count, mismatches, ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x,
                      (unsigned long long)gridDim.x * blockDim.x);
}

__device__ void tower_narrow_span(const int *rebuilt, unsigned long long count, unsigned short *to,
                                  unsigned int *outside, unsigned long long first, unsigned long long jump)
{
    unsigned int wide = 0u;
    for (unsigned long long index = first; index < count; index += jump)
    {
        const int value = rebuilt[index];
        wide |= ((value & ~0xFFFF) != 0) ? 1u : 0u;
        // The mask keeps the low 16 bits of the value, which an unsigned short represents exactly
        to[index] = (unsigned short)((unsigned int)value & 0xFFFFu);
    }
    if (wide != 0u)
    {
        atomicOr(outside, 1u);
    }
}
#endif

PLATFORM_DEVICE_KERNEL(tower_narrow_kernel, const int *rebuilt, unsigned long long count, unsigned short *to,
                       unsigned int *outside)
#if defined(__CUDACC__)
{
    tower_narrow_span(rebuilt, count, to, outside, ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x,
                      (unsigned long long)gridDim.x * blockDim.x);
}
#endif

static unsigned int tower_blocks(unsigned long long count)
{
    const unsigned long long needed = (count + TOWER_THREADS - 1ULL) / TOWER_THREADS;
    return (unsigned int)((needed < 65536ULL) ? ((needed == 0ULL) ? 1ULL : needed) : 65536ULL);
}

void tower_cells(TowerResident *resident, void **cells[TOWER_SLICES])
{
    cells[0] = (void **)&resident->coefficients;
    cells[1] = (void **)&resident->scratch;
    cells[2] = (void **)&resident->flag;
    cells[3] = (void **)&resident->mismatches;
}

extern "C" void tower_resident_release(void)
{
    TowerResident *const resident = &s_tower_resident;
    tessera_job_given(resident->edge_table, TOWER_PLACE);
    void **cells[TOWER_SLICES];
    tower_cells(resident, cells);
    for (unsigned int at = TOWER_SLICES; at > 0u; at -= 1u)
    {
        tessera_job_given(*cells[at - 1u], TOWER_PLACE);
        *cells[at - 1u] = EMBED_NULL;
    }
    resident->lanes = 0u;
    resident->edge_table = EMBED_NULL;
    resident->edge_entries = 0u;
}

// The edge table, a persistent cell of the pool of the device, which the first call takes for `entries`. A table that
// contains less refuses the call, and no call takes a second table
static int tower_edge_reserve(unsigned int entries, EngineError *error)
{
    TowerResident *const resident = &s_tower_resident;
    if ((embed_word)entries > resident->edge_entries)
    {
        if (!TOWER_CHECK(resident->edge_entries == 0u, &resident->edge_entries, error, ENGINE_ERROR_RESOURCE))
        {
            return 0;
        }
        void *cell = EMBED_NULL;
        if (TOWER_CHECK(tessera_job_persistent_taken((unsigned long long)entries * EMBED_SIZEOF(unsigned int),
                                                     TOWER_PLACE, &cell),
                        &resident->edge_table, error, ENGINE_ERROR_RESOURCE) == 0)
        {
            return 0;
        }
        // Explicit cast reads the cell as the entries that it holds
        resident->edge_table = (unsigned int *)cell;
        resident->edge_entries = entries;
    }
    return 1;
}

static void tower_slices(embed_word lanes, unsigned long long bytes[TOWER_SLICES])
{
    bytes[0] = (unsigned long long)lanes * EMBED_SIZEOF(int);
    bytes[1] = (unsigned long long)lanes * EMBED_SIZEOF(int);
    bytes[2] = EMBED_SIZEOF(unsigned int);
    bytes[3] = EMBED_SIZEOF(unsigned long long);
}

EMBED_HOST_DEVICE void tower_edge_region(const TowerFloors *floors, const unsigned long long *extent,
                                         unsigned int floor_at, TowerStep *region)
{
    // the strides are the strides of the whole extent, which stay as they are across the levels that a lift works in
    // place
    region->stride[3] = 1ULL;
    region->stride[2] = extent[3];
    region->stride[1] = extent[2] * extent[3];
    region->stride[0] = extent[1] * extent[2] * extent[3];
    region->axis = 0u;
    region->count = 1ULL;
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        // The whole extent where the tower has no floor. Else the extent of the floor that the edges act on, or above
        // the last floor the half of it that the last level leaves
        unsigned long long active = extent[axis];
        if ((floors->count != 0u) && (floor_at < floors->count))
        {
            active = floors->step[floor_at].extent[axis];
        }
        else if (floors->count != 0u)
        {
            active = (floors->step[floors->count - 1u].extent[axis] + 1ULL) / 2ULL;
        }
        region->extent[axis] = active;
        region->count *= active;
    }
}

// Allocation, edges, lifting and lowering

static_assert(EMBED_SIZEOF(embed_word) == EMBED_SIZEOF(unsigned long long),
              "tower_reserve_bytes gives a count of lanes to an embed_word");

// The cells taken once to contain `lanes`. Cells that already contain them stay as they are. Cells that contain less
// refuse the call, and the call takes nothing again
static int tower_lanes_reserve(embed_word lanes, EngineError *error)
{
    TowerResident *const resident = &s_tower_resident;
    if (lanes <= resident->lanes)
    {
        return 1;
    }
    if (!TOWER_CHECK(resident->lanes == 0u, &resident->lanes, error, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }
    void **cells[TOWER_SLICES];
    tower_cells(resident, cells);
    unsigned long long bytes[TOWER_SLICES];
    tower_slices(lanes, bytes);
    int ok = 1;
    for (unsigned int at = 0u; (ok != 0) && (at < TOWER_SLICES); at += 1u)
    {
        ok = TOWER_CHECK(tessera_job_persistent_taken(bytes[at], TOWER_PLACE, cells[at]), cells[at], error,
                         ENGINE_ERROR_RESOURCE);
    }
    resident->lanes = (ok != 0) ? lanes : 0u;
    return ok;
}

extern "C" unsigned long long tower_reserve_bytes(unsigned long long lanes)
{
    // past 2^60 lanes the two int cells alone pass 2^62 bytes, and the call gives 0 before the product can wrap
    if ((lanes == 0ULL) || (lanes > (1ULL << 60u)))
    {
        return 0ULL;
    }
    unsigned long long bytes[TOWER_SLICES];
    // an embed_word holds 64 bits, as the assert at the top of this file proves. The lane count converts exactly
    tower_slices((embed_word)lanes, bytes);
    // each slice is a cell with its header and its owner word
    unsigned long long sum = 0ULL;
    for (unsigned int at = 0u; at < TOWER_SLICES; at += 1u)
    {
        sum += platform_cell_bytes(bytes[at]);
    }
    return sum;
}

extern "C" int tower_reserve(unsigned long long lanes, unsigned int edge_entries, EngineError *error)
{
    // an embed_word holds 64 bits, as the assert at the top of this file proves. The lane count converts exactly
    return tower_lanes_reserve((embed_word)lanes, error) &&
           ((edge_entries == 0u) || tower_edge_reserve(edge_entries, error));
}

unsigned long long tower_lanes(const unsigned long long *extent)
{
    unsigned long long lanes = 1ULL;
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        if ((extent[axis] == 0ULL) || (lanes > (0xFFFFFFFFFFFFFFFFULL / extent[axis])))
        {
            return 0ULL;
        }
        lanes *= extent[axis];
    }
    return lanes;
}

int tower_edge_check(const TowerEdge *edges, unsigned int edge_count, unsigned int levels, EngineError *error)
{
    for (unsigned int at = 0u; at < edge_count; at += 1u)
    {
        const TowerEdge *const edge = &edges[at];
        if (!TOWER_CHECK((edge->forward != EMBED_NULL) && (edge->index_bits >= 1u) &&
                             (edge->index_bits <= TOWER_EDGE_INDEX_BITS_MAX) && (edge->floor <= levels),
                         edge, error, ENGINE_ERROR_REQUEST))
        {
            return 0;
        }
        const unsigned long long entries = 1ULL << edge->index_bits;
        unsigned char *const seen = (unsigned char *)platform_cell_cleared(
            (unsigned long long)((embed_word)entries), (unsigned long long)(EMBED_SIZEOF(unsigned char)),
            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
        if (!TOWER_CHECK(seen != EMBED_NULL, edge, error, ENGINE_ERROR_RESOURCE))
        {
            return 0;
        }
        int permutation = 1;
        for (unsigned long long index = 0ULL; (permutation != 0) && (index < entries); index += 1ULL)
        {
            const unsigned int value = edge->forward[index];
            if ((value >= entries) || (seen[value] != 0u))
            {
                permutation = 0;
            }
            else
            {
                seen[value] = 1u;
            }
        }
        platform_cell_released(seen, (unsigned int)platform_place_g_engine_owner);
        if (!TOWER_CHECK(permutation != 0, edge, error, ENGINE_ERROR_REQUEST))
        {
            return 0;
        }
    }
    return 1;
}

static int tower_edge_run(const TowerEdge *edges, unsigned int edge_count, const TowerFloors &floors,
                          const unsigned long long *extent, unsigned int floor_at, int inverse, EngineError *error)
{
    TowerResident *const resident = &s_tower_resident;
    TowerStep region;
    tower_edge_region(&floors, extent, floor_at, &region);
    int ok = 1;
    // a lift walks a floor's edges in array order, a lower walks them in reverse. A floor inverts as a stack
    for (unsigned int scan = 0u; (ok != 0) && (scan < edge_count); scan += 1u)
    {
        const unsigned int at = (inverse != 0) ? (edge_count - 1u - scan) : scan;
        const TowerEdge *const edge = &edges[at];
        if (edge->floor != floor_at)
        {
            continue;
        }
        const unsigned long long entries = 1ULL << edge->index_bits;
        if (tower_edge_reserve((unsigned int)entries, error) == 0)
        {
            return 0;
        }
        const unsigned int *upload = edge->forward;
        unsigned int *inverted = EMBED_NULL;
        if (inverse != 0)
        {
            inverted = (unsigned int *)platform_cell_taken(
                (unsigned long long)((embed_word)entries * EMBED_SIZEOF(unsigned int)),
                (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
            if (!TOWER_CHECK(inverted != EMBED_NULL, edge, error, ENGINE_ERROR_RESOURCE))
            {
                return 0;
            }
            for (unsigned long long index = 0ULL; index < entries; index += 1ULL)
            {
                inverted[edge->forward[index]] = (unsigned int)index;
            }
            upload = inverted;
        }
        ok = TOWER_CHECK(tessera_job_crossed_into(resident->edge_table, upload,
                                                  (unsigned long long)entries * EMBED_SIZEOF(unsigned int)),
                         resident->edge_table, error, ENGINE_ERROR_RESOURCE);
        if (ok != 0)
        {
            PLATFORM_DEVICE_LAUNCH(tower_edge_kernel, tower_blocks(region.count), TOWER_THREADS, 0u,
                                   resident->coefficients, region, resident->edge_table, edge->index_bits);
            ok = TOWER_STATUS_CHECK(!platform_device_waited(), resident->coefficients, error);
        }
        platform_cell_released(inverted, (unsigned int)platform_place_g_engine_owner);
    }
    return ok;
}

extern "C" long tower_lift(const TowerLiftRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return TOWER_ERROR;
    }
    EngineError *const error = request->error;
    if (!TOWER_CHECK(((request->device_lanes != EMBED_NULL) || (request->device_values != EMBED_NULL)) &&
                         (request->coefficients != EMBED_NULL) && (request->scratch != EMBED_NULL) &&
                         (request->floors != EMBED_NULL),
                     request, error, ENGINE_ERROR_REQUEST))
    {
        return TOWER_ERROR;
    }
    const unsigned long long lanes = tower_lanes(request->extent);
    TowerResident *const resident = &s_tower_resident;
    if (!TOWER_CHECK(lanes != 0ULL, request->extent, error, ENGINE_ERROR_REQUEST) ||
        (tower_lanes_reserve((embed_word)lanes, error) == 0))
    {
        return TOWER_ERROR;
    }
    TowerFloors floors;
    tower_floors(request->extent, &floors);
    if (tower_edge_check(request->edges, request->edge_count, (unsigned int)floors.count, error) == 0)
    {
        return TOWER_ERROR;
    }
    int ok = TOWER_CHECK(tessera_job_cleared(resident->flag, EMBED_SIZEOF(unsigned int)), resident->flag, error,
                         ENGINE_ERROR_RESOURCE);
    if ((ok != 0) && (request->device_values != EMBED_NULL))
    {
        PLATFORM_DEVICE_LAUNCH(tower_take_kernel, tower_blocks(lanes), TOWER_THREADS, 0u, request->device_values, lanes,
                               resident->coefficients, resident->flag);
        ok = TOWER_STATUS_CHECK(!platform_device_waited(), resident->coefficients, error);
    }
    else if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(tower_widen_kernel, tower_blocks(lanes), TOWER_THREADS, 0u, request->device_lanes, lanes,
                               resident->coefficients);
        ok = TOWER_STATUS_CHECK(!platform_device_waited(), resident->coefficients, error);
    }
    // floor 0 is before the first lifting level
    ok = ok && tower_edge_run(request->edges, request->edge_count, floors, request->extent, 0u, 0, error);
    for (embed_word level = 0u; (ok != 0) && (level < floors.count); level += 1u)
    {
        for (unsigned int axis = 0u; (ok != 0) && (axis < 4u); axis += 1u)
        {
            TowerStep step = floors.step[level];
            if (step.extent[axis] < 2ULL)
            {
                continue;
            }
            step.axis = axis;
            PLATFORM_DEVICE_LAUNCH(tower_forward_kernel, tower_blocks(step.count), TOWER_THREADS, 0u,
                                   resident->coefficients, resident->scratch, step, resident->flag);
            PLATFORM_DEVICE_LAUNCH(tower_copy_kernel, tower_blocks(step.count), TOWER_THREADS, 0u, resident->scratch,
                                   resident->coefficients, step);
            ok = TOWER_STATUS_CHECK(!platform_device_waited(), resident->coefficients, error);
        }
        // The edges of the next floor act on the approximation that this level made
        ok = ok && tower_edge_run(request->edges, request->edge_count, floors, request->extent,
                                  (unsigned int)(level + 1u), 0, error);
    }
    unsigned int overflow = 1u;
    ok = ok &&
         TOWER_CHECK(tessera_job_crossed_out(&overflow, resident->flag, EMBED_SIZEOF(unsigned int)), &overflow, error,
                     ENGINE_ERROR_RESOURCE) &&
         TOWER_CHECK(overflow == 0u, &overflow, error, ENGINE_ERROR_REQUEST);
    if (ok == 0)
    {
        return TOWER_ERROR;
    }
    *request->coefficients = resident->coefficients;
    *request->scratch = (unsigned int *)resident->scratch;
    *request->floors = (unsigned int)floors.count;
    return 0L;
}

extern "C" long tower_capacity(const unsigned long long extent[4], int **coefficients, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return TOWER_ERROR;
    }
    if (!TOWER_CHECK((extent != EMBED_NULL) && (coefficients != EMBED_NULL), &coefficients, error,
                     ENGINE_ERROR_REQUEST))
    {
        return TOWER_ERROR;
    }
    const unsigned long long lanes = tower_lanes(extent);
    if (!TOWER_CHECK(lanes != 0ULL, extent, error, ENGINE_ERROR_REQUEST) ||
        (tower_lanes_reserve((embed_word)lanes, error) == 0))
    {
        return TOWER_ERROR;
    }
    *coefficients = s_tower_resident.coefficients;
    return 0L;
}

extern "C" long tower_lower(const TowerLowerRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return TOWER_ERROR;
    }
    EngineError *const error = request->error;
    if (!TOWER_CHECK((request->mismatches != EMBED_NULL) && (request->device_rebuilt != EMBED_NULL), request, error,
                     ENGINE_ERROR_REQUEST))
    {
        return TOWER_ERROR;
    }
    const unsigned long long lanes = tower_lanes(request->extent);
    TowerResident *const resident = &s_tower_resident;
    if (!TOWER_CHECK((lanes != 0ULL) && (lanes <= resident->lanes), request->extent, error, ENGINE_ERROR_REQUEST))
    {
        return TOWER_ERROR;
    }
    TowerFloors floors;
    tower_floors(request->extent, &floors);
    if (tower_edge_check(request->edges, request->edge_count, (unsigned int)floors.count, error) == 0)
    {
        return TOWER_ERROR;
    }
    // the collapsed floor's edge is undone first, then each level and the edge that preceded it, in reverse
    int ok = tower_edge_run(request->edges, request->edge_count, floors, request->extent, (unsigned int)floors.count, 1,
                            error);
    for (embed_word level = floors.count; (ok != 0) && (level > 0u); level -= 1u)
    {
        for (unsigned int axis = 4u; (ok != 0) && (axis > 0u); axis -= 1u)
        {
            TowerStep step = floors.step[level - 1u];
            if (step.extent[axis - 1u] < 2ULL)
            {
                continue;
            }
            step.axis = axis - 1u;
            PLATFORM_DEVICE_LAUNCH(tower_inverse_kernel, tower_blocks(step.count), TOWER_THREADS, 0u,
                                   resident->coefficients, resident->scratch, step);
            PLATFORM_DEVICE_LAUNCH(tower_copy_kernel, tower_blocks(step.count), TOWER_THREADS, 0u, resident->scratch,
                                   resident->coefficients, step);
            ok = TOWER_STATUS_CHECK(!platform_device_waited(), resident->coefficients, error);
        }
        // undo the edge that was before this level's lifting on the lift pass
        ok = ok && tower_edge_run(request->edges, request->edge_count, floors, request->extent,
                                  (unsigned int)(level - 1u), 1, error);
    }
    ok = ok && TOWER_CHECK(tessera_job_cleared(resident->mismatches, EMBED_SIZEOF(unsigned long long)),
                           resident->mismatches, error, ENGINE_ERROR_RESOURCE);
    if ((ok != 0) && (request->device_lanes != EMBED_NULL))
    {
        PLATFORM_DEVICE_LAUNCH(tower_differ_kernel, tower_blocks(lanes), TOWER_THREADS, 0u, resident->coefficients,
                               request->device_lanes, lanes, resident->mismatches);
        ok = TOWER_STATUS_CHECK(!platform_device_waited(), resident->mismatches, error);
    }
    ok = ok && TOWER_CHECK(
                   tessera_job_crossed_out(request->mismatches, resident->mismatches, EMBED_SIZEOF(unsigned long long)),
                   request->mismatches, error, ENGINE_ERROR_RESOURCE);
    // the scratch contains lanes ints. Its first half contains the lanes' 16-bit narrowing with room to spare
    unsigned short *const narrowed = (unsigned short *)resident->scratch;
    unsigned int outside = 1u;
    ok = ok && TOWER_CHECK(tessera_job_cleared(resident->flag, EMBED_SIZEOF(unsigned int)), resident->flag, error,
                           ENGINE_ERROR_RESOURCE);
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(tower_narrow_kernel, tower_blocks(lanes), TOWER_THREADS, 0u, resident->coefficients,
                               lanes, narrowed, resident->flag);
        ok = TOWER_STATUS_CHECK(!platform_device_waited(), narrowed, error);
    }
    ok = ok &&
         TOWER_CHECK(tessera_job_crossed_out(&outside, resident->flag, EMBED_SIZEOF(unsigned int)), &outside, error,
                     ENGINE_ERROR_RESOURCE) &&
         TOWER_CHECK(outside == 0u, &outside, error, ENGINE_ERROR_LOGIC);
    if ((ok != 0) && (request->rebuilt != EMBED_NULL))
    {
        ok = TOWER_CHECK(tessera_job_crossed_out(request->rebuilt, narrowed,
                                                 (unsigned long long)lanes * EMBED_SIZEOF(unsigned short)),
                         request->rebuilt, error, ENGINE_ERROR_RESOURCE);
    }
    if (ok == 0)
    {
        return TOWER_ERROR;
    }
    *request->device_rebuilt = narrowed;
    return 0L;
}
