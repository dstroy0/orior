// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// period_device.cu: the body of the period on the device. It holds the histogram, agreement and shuffle kernels, and
// the cells of the pool of the device that the reads keep
#include "../../platform/platform_device.h"
#include "period_internal.h"

PLATFORM_DEVICE_KERNEL(period_histogram_kernel, const unsigned short *lanes, unsigned long long voxels,
                       unsigned int *histogram)
#if defined(__CUDACC__)
{
    const unsigned long long jump = (unsigned long long)gridDim.x * blockDim.x;
    for (unsigned long long voxel = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x; voxel < voxels;
         voxel += jump)
    {
        atomicAdd(&histogram[lanes[voxel]], 1u);
    }
}
#endif

PLATFORM_DEVICE_KERNEL(period_agreement_kernel, const unsigned short *lanes, PeriodLattice lattice,
                       unsigned long long begin, unsigned long long end, unsigned long long *agreement)
#if defined(__CUDACC__)
{
    const unsigned long long jump = (unsigned long long)gridDim.x * blockDim.x;
    for (unsigned long long entry = begin + blockIdx.y; entry < end; entry += gridDim.y)
    {
        unsigned int axis = 0u;
        while (((axis + 1u) < lattice.rank) && (entry >= lattice.first[axis + 1u]))
        {
            axis += 1u;
        }
        // entry - first counts this axis's lags, below its extent. It narrows to 32 bits exactly
        const unsigned int lag = (unsigned int)(entry - lattice.first[axis]) + 1u;
        const unsigned int stride = lattice.stride[axis];
        const unsigned int usable = lattice.usable[axis];
        const unsigned int extent = lattice.extent[axis];
        const unsigned int range = lag * stride;
        unsigned int same = 0u;
        for (unsigned long long position = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
             position < lattice.pairs[axis]; position += jump)
        {
            // position is below this axis's pairs, a 32 bit count. It narrows exactly
            const unsigned int place = (unsigned int)position;
            const unsigned int inner = place % stride;
            const unsigned int rest = place / stride;
            const unsigned int along = rest % usable;
            const unsigned int outer = rest / usable;
            const unsigned int voxel = (((outer * extent) + along) * stride) + inner;
            same += (lanes[voxel] == lanes[voxel + range]) ? 1u : 0u;
        }
        for (unsigned int offset = 16u; offset > 0u; offset >>= 1u)
        {
            same += __shfl_down_sync(0xFFFFFFFFu, same, offset);
        }
        if (((threadIdx.x & 31u) == 0u) && (same != 0u))
        {
            atomicAdd(&agreement[entry], (unsigned long long)same);
        }
    }
}
#endif

// The null for one axis: the call permutes each line along that axis alone. The axis loses its own
// coherence, while every other axis keeps its structure and each line keeps its values. A global
// shuffle would break every axis at once. That drops the agreement level, and reads a period on an
// axis that carries none, whenever another axis has a structure (A12).
PLATFORM_DEVICE_KERNEL(period_line_shuffle_kernel, unsigned short *shuffled, PeriodShuffle shuffle,
                       PeriodLattice lattice, unsigned int axis, unsigned long long lines)
#if defined(__CUDACC__)
{
    const unsigned long long jump = (unsigned long long)gridDim.x * blockDim.x;
    const unsigned int stride = lattice.stride[axis];
    const unsigned int extent = lattice.extent[axis];
    for (unsigned long long line = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x; line < lines;
         line += jump)
    {
        const unsigned int inner = (unsigned int)(line % stride);
        const unsigned long long outer = line / stride;
        const unsigned long long base = ((outer * extent) * stride) + inner;
        for (unsigned int step = (extent >= 1u) ? (extent - 1u) : 0u; step >= 1u; step -= 1u)
        {
            const unsigned int other = period_line_random(&shuffle, line, step) % (step + 1u);
            const unsigned long long here = base + ((unsigned long long)step * stride);
            const unsigned long long there = base + ((unsigned long long)other * stride);
            const unsigned short temporary = shuffled[here];
            shuffled[here] = shuffled[there];
            shuffled[there] = temporary;
        }
    }
}
#endif

#define PERIOD_SLICES 3u

// The histogram, the agreement and the shuffled lanes are persistent cells of the pool of the device. They stay after
// the call and hold the max voxels and the max agreement entries that a call asks so far
typedef struct
{
    unsigned int *histogram;
    unsigned long long *agreement;
    unsigned short *shuffled;
    unsigned long long voxels;
    unsigned long long entries;
} PeriodResident;

static PeriodResident s_period_resident;

// The bytes of the slices for `voxels` and `entries`, in the order that the reserve takes them: the histogram, the
// agreement and the shuffled lanes
static void period_slices(unsigned long long voxels, unsigned long long entries,
                          unsigned long long bytes[PERIOD_SLICES])
{
    bytes[0] = PERIOD_VALUES * EMBED_SIZEOF(unsigned int);
    bytes[1] = entries * EMBED_SIZEOF(unsigned long long);
    bytes[2] = voxels * EMBED_SIZEOF(unsigned short);
}

// The cells taken once to contain `voxels` and `entries`. Cells that already contain both stay as they are. Cells that
// contain less refuse the call, and the call takes nothing again. The cells are persistent cells of the pool of the
// device, which the process holds to its end
extern "C" int period_reserve(unsigned long long voxels, unsigned long long entries, EngineError *error)
{
    PeriodResident *const resident = &s_period_resident;
    if ((voxels <= resident->voxels) && (entries <= resident->entries))
    {
        return 1;
    }
    if (!PERIOD_CHECK(resident->voxels == 0ULL, &resident->voxels, error, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }
    void **const cells[PERIOD_SLICES] = {(void **)&resident->histogram, (void **)&resident->agreement,
                                         (void **)&resident->shuffled};
    unsigned long long bytes[PERIOD_SLICES];
    period_slices(voxels, entries, bytes);
    int ok = 1;
    for (unsigned int at = 0u; (ok != 0) && (at < PERIOD_SLICES); at += 1u)
    {
        ok = PERIOD_CHECK(platform_device_room_taken(bytes[at], PERIOD_PLACE, 0, cells[at]), cells[at], error,
                          ENGINE_ERROR_RESOURCE);
    }
    resident->voxels = (ok != 0) ? voxels : 0ULL;
    resident->entries = (ok != 0) ? entries : 0ULL;
    return ok;
}

extern "C" unsigned long long period_reserve_bytes(unsigned long long voxels, unsigned long long entries)
{
    if ((voxels == 0ULL) || (voxels > PERIOD_VOXELS_MAX))
    {
        return 0ULL;
    }
    // the agreement's slice contains one entry at the least, as the calls size it
    unsigned long long bytes[PERIOD_SLICES];
    period_slices(voxels, (entries != 0ULL) ? entries : 1ULL, bytes);
    // each slice is a cell with its header and its owner word
    unsigned long long sum = 0ULL;
    for (unsigned int at = 0u; at < PERIOD_SLICES; at += 1u)
    {
        sum += platform_cell_bytes(bytes[at]);
    }
    return sum;
}

extern "C" unsigned int period_columns(const PeriodLattice *lattice, EngineError *error)
{
    PlatformDeviceFacts facts;
    if (!PERIOD_STATUS_CHECK(!platform_device_facts_read(&facts), &facts, error))
    {
        return 0u;
    }
    const unsigned int processors = facts.processors;
    const unsigned int threads_each = facts.threads_each_processor;
    // both facts are positive counts that the device measures
    const unsigned long long resident =
        (unsigned long long)processors * ((unsigned long long)threads_each / PERIOD_THREADS);
    unsigned long long widest = 0ULL;
    for (unsigned int axis = 0u; axis < lattice->rank; axis += 1u)
    {
        widest = (lattice->pairs[axis] > widest) ? lattice->pairs[axis] : widest;
    }
    const unsigned long long needed = (widest + PERIOD_THREADS - 1ULL) / PERIOD_THREADS;
    const unsigned long long columns = (needed < resident) ? needed : resident;
    // columns is at max the resident block count, far below 2^32
    return (unsigned int)((columns != 0ULL) ? columns : 1ULL);
}

extern "C" int period_count(const PeriodPass *pass, const PeriodLattice *lattice, unsigned long long begin,
                            unsigned long long end, EngineError *error)
{
    const PeriodResident *const resident = &s_period_resident;
    const unsigned long long histogram_bytes = PERIOD_VALUES * EMBED_SIZEOF(unsigned int);
    const unsigned long long agreement_bytes =
        (unsigned long long)pass->agreement_entries * EMBED_SIZEOF(unsigned long long);
    int ok = PERIOD_CHECK(platform_device_filled(resident->histogram, 0u, histogram_bytes) &&
                              platform_device_filled(resident->agreement, 0u, agreement_bytes),
                          resident->histogram, error, ENGINE_ERROR_RESOURCE);
    if (ok != 0)
    {
        const unsigned long long needed = (pass->voxels + PERIOD_THREADS - 1ULL) / PERIOD_THREADS;
        // the resident count bounds the block count, far below 2^32
        const unsigned int blocks =
            (unsigned int)((needed < (unsigned long long)pass->columns) ? needed : pass->columns);
        PLATFORM_DEVICE_LAUNCH(period_histogram_kernel, blocks, PERIOD_THREADS, 0u, pass->lanes, pass->voxels,
                               resident->histogram);
        ok = PERIOD_STATUS_CHECK(!platform_device_waited(), resident->histogram, error);
    }
    if ((ok != 0) && (end > begin))
    {
        const unsigned long long entries = end - begin;
        // the grid's row limit bounds the row count
        const unsigned int rows = (unsigned int)((entries < PERIOD_GRID_ROWS_MAX) ? entries : PERIOD_GRID_ROWS_MAX);
        const PlatformDeviceDims grid = {pass->columns, rows, 1u};
        PLATFORM_DEVICE_LAUNCH(period_agreement_kernel, grid, PERIOD_THREADS, 0u, pass->lanes, *lattice, begin, end,
                               resident->agreement);
        ok = PERIOD_STATUS_CHECK(!platform_device_waited(), resident->agreement, error);
    }
    return ok && PERIOD_CHECK(platform_device_crossed_out(pass->histogram, resident->histogram, histogram_bytes) &&
                                  platform_device_crossed_out(pass->agreement, resident->agreement, agreement_bytes),
                              pass->histogram, error, ENGINE_ERROR_RESOURCE);
}

extern "C" int period_shuffled(const PeriodRequest *request, const PeriodLattice *lattice, const PeriodShuffle *shuffle,
                               unsigned int axis, EngineError *error)
{
    unsigned short *const shuffled = s_period_resident.shuffled;
    if (!PERIOD_CHECK(platform_device_copied(shuffled, request->lanes, lattice->voxels * EMBED_SIZEOF(unsigned short)),
                      shuffled, error, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }
    const unsigned int columns = period_columns(lattice, error);
    const unsigned long long lines = lattice->voxels / lattice->extent[axis];
    const unsigned long long needed = (lines + PERIOD_THREADS - 1ULL) / PERIOD_THREADS;
    // the resident count bounds the block count, far below 2^32
    const unsigned int blocks = (unsigned int)((needed < (unsigned long long)columns) ? needed : columns);
    PLATFORM_DEVICE_LAUNCH(period_line_shuffle_kernel, (blocks != 0u) ? blocks : 1u, PERIOD_THREADS, 0u, shuffled,
                           *shuffle, *lattice, axis, lines);
    return (columns != 0u) && PERIOD_STATUS_CHECK(!platform_device_waited(), shuffled, error);
}

extern "C" const unsigned short *period_shuffled_lanes(void)
{
    return s_period_resident.shuffled;
}

extern "C" int period_lanes_crossed(const unsigned short *host_lanes, unsigned long long voxels,
                                    const unsigned short **lanes, EngineError *error)
{
    void *cell = EMBED_NULL;
    const unsigned long long bytes = voxels * EMBED_SIZEOF(unsigned short);
    const int ok = PERIOD_CHECK((host_lanes != EMBED_NULL) && (voxels != 0ULL) &&
                                    platform_device_room_taken(bytes, PERIOD_PLACE, 1, &cell) &&
                                    platform_device_crossed_into(cell, host_lanes, bytes),
                                &cell, error, ENGINE_ERROR_RESOURCE);
    if ((ok == 0) && (cell != EMBED_NULL))
    {
        platform_device_given(cell, PERIOD_PLACE);
    }
    // the cell holds the lanes that crossed in, and the request reads it as lanes
    *lanes = (ok != 0) ? (const unsigned short *)cell : EMBED_NULL;
    return ok;
}

extern "C" void period_lanes_released(const unsigned short *lanes)
{
    if (lanes != EMBED_NULL)
    {
        // the cell came from period_lanes_crossed, which took it writable
        platform_device_given((void *)lanes, PERIOD_PLACE);
    }
}
