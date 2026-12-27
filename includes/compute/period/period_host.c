// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// period_host.c: the body of the period on a host with no device, for arto. The loops take the steps of the kernels of
// period_device.cu in the same order. Each key of a shuffle comes from period_line_random, which the kernel also calls.
// An integer count has no order, and so the histogram, the agreement and each band equal those of the device
#include "memoria_operor/memoria_operor.h"
#include "period_internal.h"

// The shuffled lanes are a persistent cell of the host pool, and the process holds it to its end. Thus a job over
// several extents takes it once at the max of each, as the device body does
typedef struct
{
    unsigned short *shuffled;
    unsigned long long voxels;
} PeriodHostResident;

static PeriodHostResident s_period_host_resident;

int period_reserve(unsigned long long voxels, unsigned long long entries, EngineError *error)
{
    (void)entries;
    PeriodHostResident *const resident = &s_period_host_resident;
    if (voxels <= resident->voxels)
    {
        return 1;
    }
    if (!PERIOD_CHECK(resident->voxels == 0ULL, &resident->voxels, error, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }
    resident->shuffled = (unsigned short *)platform_cell_taken(voxels * EMBED_SIZEOF(unsigned short), PERIOD_PLACE,
                                                               PLATFORM_TIER_PERSISTENT);
    const int ok = PERIOD_CHECK(resident->shuffled != EMBED_NULL, &resident->shuffled, error, ENGINE_ERROR_RESOURCE);
    resident->voxels = (ok != 0) ? voxels : 0ULL;
    return ok;
}

unsigned long long period_reserve_bytes(unsigned long long voxels, unsigned long long entries)
{
    (void)entries;
    if ((voxels == 0ULL) || (voxels > PERIOD_VOXELS_MAX))
    {
        return 0ULL;
    }
    return platform_cell_bytes(voxels * EMBED_SIZEOF(unsigned short));
}

unsigned int period_columns(const PeriodLattice *lattice, EngineError *error)
{
    (void)lattice;
    (void)error;
    return 1u;
}

int period_count(const PeriodPass *pass, const PeriodLattice *lattice, unsigned long long begin, unsigned long long end,
                 EngineError *error)
{
    (void)error;
    const unsigned short *const lanes = pass->lanes;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = pass->histogram, .bytes = PERIOD_VALUES * EMBED_SIZEOF(unsigned int),
               .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = pass->agreement,
               .bytes = pass->agreement_entries * EMBED_SIZEOF(unsigned long long), .val = 0);
    for (unsigned long long voxel = 0ULL; voxel < pass->voxels; voxel += 1ULL)
    {
        pass->histogram[lanes[voxel]] += 1u;
    }
    unsigned int axis = 0u;
    for (unsigned long long entry = begin; entry < end; entry += 1ULL)
    {
        while (((axis + 1u) < lattice->rank) && (entry >= lattice->first[axis + 1u]))
        {
            axis += 1u;
        }
        // entry - first counts this axis's lags, below its extent. It narrows to 32 bits exactly
        const unsigned int lag = (unsigned int)(entry - lattice->first[axis]) + 1u;
        const unsigned long long stride = lattice->stride[axis];
        const unsigned long long usable = lattice->usable[axis];
        const unsigned long long extent = lattice->extent[axis];
        const unsigned long long range = lag * stride;
        const unsigned long long outers = lattice->pairs[axis] / (usable * stride);
        unsigned long long same = 0ULL;
        for (unsigned long long outer = 0ULL; outer < outers; outer += 1ULL)
        {
            for (unsigned long long along = 0ULL; along < usable; along += 1ULL)
            {
                const unsigned short *const row = &lanes[((outer * extent) + along) * stride];
                for (unsigned long long inner = 0ULL; inner < stride; inner += 1ULL)
                {
                    same += (row[inner] == row[inner + range]) ? 1ULL : 0ULL;
                }
            }
        }
        pass->agreement[entry] = same;
    }
    return 1;
}

int period_shuffled(const PeriodRequest *request, const PeriodLattice *lattice, const PeriodShuffle *shuffle,
                    unsigned int axis, EngineError *error)
{
    (void)error;
    unsigned short *const shuffled = s_period_host_resident.shuffled;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shuffled, .src = request->lanes,
               .bytes = (embed_word)lattice->voxels * EMBED_SIZEOF(unsigned short));
    const unsigned long long stride = lattice->stride[axis];
    const unsigned int extent = lattice->extent[axis];
    const unsigned long long lines = lattice->voxels / extent;
    for (unsigned long long line = 0ULL; line < lines; line += 1ULL)
    {
        const unsigned long long inner = line % stride;
        const unsigned long long outer = line / stride;
        const unsigned long long base = ((outer * extent) * stride) + inner;
        for (unsigned int step = (extent >= 1u) ? (extent - 1u) : 0u; step >= 1u; step -= 1u)
        {
            const unsigned int other = period_line_random(shuffle, line, step) % (step + 1u);
            const unsigned long long here = base + ((unsigned long long)step * stride);
            const unsigned long long there = base + ((unsigned long long)other * stride);
            const unsigned short temporary = shuffled[here];
            shuffled[here] = shuffled[there];
            shuffled[there] = temporary;
        }
    }
    return 1;
}

const unsigned short *period_shuffled_lanes(void)
{
    return s_period_host_resident.shuffled;
}

int period_lanes_crossed(const unsigned short *host_lanes, unsigned long long voxels, const unsigned short **lanes,
                         EngineError *error)
{
    const int ok = PERIOD_CHECK((host_lanes != EMBED_NULL) && (voxels != 0ULL), lanes, error, ENGINE_ERROR_REQUEST);
    *lanes = (ok != 0) ? host_lanes : EMBED_NULL;
    return ok;
}

void period_lanes_released(const unsigned short *lanes)
{
    (void)lanes;
}
