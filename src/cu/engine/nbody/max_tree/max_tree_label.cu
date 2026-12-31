// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// max_tree_label.cu: labeling
#include "max_tree_device_internal.h"
#include "platform/platform.h"
#include "platform/platform_device.h"

PLATFORM_DEVICE_KERNEL(max_tree_ranges_kernel, const unsigned int *residual, unsigned int voxels, unsigned int level,
                       unsigned char *ranges)
#if defined(__CUDACC__)
{
    const unsigned int voxel = (blockIdx.x * blockDim.x) + threadIdx.x;
    if (voxel >= voxels)
    {
        return;
    }
    ranges[voxel] = (unsigned char)(max_tree_selected(residual, voxel) & (max_tree_below(residual, voxel, level) ^ 1u));
}

__device__ static void max_tree_spread_voxel(const unsigned char *ranges, const unsigned char *bound,
                                             unsigned int every, unsigned int depth, unsigned int height,
                                             unsigned int width, unsigned int *label, unsigned int *moved,
                                             unsigned int voxel)
{
    const unsigned int plane = height * width;
    const unsigned int z = voxel / plane;
    const unsigned int y = (voxel % plane) / width;
    const unsigned int x = voxel % width;
    const unsigned int inside[3] = {(unsigned int)((z + 1u) < depth), (unsigned int)((y + 1u) < height),
                                    (unsigned int)((x + 1u) < width)};
    const unsigned int stride[3] = {plane, width, 1u};
    const unsigned int here = ranges[voxel];
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        const unsigned int beside = voxel + (stride[axis] * inside[axis]);
        const unsigned int crosses = inside[axis] & here & (unsigned int)ranges[beside] &
                                     (every | (unsigned int)bound[((embed_word)voxel * 3u) + axis]);
        if (crosses == 0u)
        {
            continue;
        }
        const unsigned int mine = label[voxel];
        const unsigned int theirs = label[beside];
        if (mine == theirs)
        {
            continue;
        }
        const unsigned int was_mine = atomicMin(&label[voxel], theirs);
        const unsigned int was_theirs = atomicMin(&label[beside], mine);
        if ((theirs < was_mine) || (mine < was_theirs))
        {
            moved[0] = 1u;
        }
    }
}

__device__ static void max_tree_label_jump_voxel(unsigned int *label, unsigned int voxel)
{
    const unsigned int target = label[voxel];
    if (target != MAX_TREE_ABSENT)
    {
        label[voxel] = label[target];
    }
}
#endif

PLATFORM_DEVICE_KERNEL(max_tree_differ_kernel, const unsigned int *across_every, const unsigned int *across_chosen,
                       unsigned int voxels, unsigned int *differ)
#if defined(__CUDACC__)
{
    const unsigned int voxel = (blockIdx.x * blockDim.x) + threadIdx.x;
    if (voxel >= voxels)
    {
        return;
    }
    if (across_every[voxel] != across_chosen[voxel])
    {
        atomicAdd(differ, 1u);
    }
}
#endif

// The arguments of a labeling, which the job kernel takes by value
struct MaxTreeLabelJob
{
    const unsigned char *ranges;
    const unsigned char *bound;
    unsigned int every;
    unsigned int depth;
    unsigned int height;
    unsigned int width;
    unsigned int *label;
    unsigned int *moved;
};

// The labels of the range as one job of the device. Each voxel in the range starts as its own label. Each round clears
// the mark, then runs MAX_TREE_TICKS ticks of a spread across the faces and MAX_TREE_JUMPS jumps. A sync of the grid
// follows each step. With `every` set, the spread crosses every face, and else only the bound faces. The grid reads the
// mark after the round, and a round that moved no label ends the loop
PLATFORM_DEVICE_JOB_KERNEL(MAX_TREE_BLOCK, max_tree_label_job_kernel, MaxTreeLabelJob job)
#if defined(__CUDACC__)
{
    const PlatformDeviceGrid grid = platform_device_this_grid();
    const unsigned long long first = grid.thread_rank();
    const unsigned long long jump = grid.size();
    const unsigned int voxels = job.depth * job.height * job.width;
    for (unsigned long long voxel = first; voxel < voxels; voxel += jump)
    {
        // Explicit cast takes a voxel below the count, which an unsigned int holds
        job.label[voxel] = (job.ranges[voxel] != 0u) ? (unsigned int)voxel : MAX_TREE_ABSENT;
    }
    int settled = 0;
    while (settled == 0)
    {
        if (first == 0ULL)
        {
            job.moved[0] = 0u;
        }
        grid.sync();
        for (unsigned int tick = 0u; tick < MAX_TREE_TICKS; tick += 1u)
        {
            for (unsigned long long voxel = first; voxel < voxels; voxel += jump)
            {
                max_tree_spread_voxel(job.ranges, job.bound, job.every, job.depth, job.height, job.width, job.label,
                                      job.moved, (unsigned int)voxel);
            }
            grid.sync();
            for (unsigned int step = 0u; step < MAX_TREE_JUMPS; step += 1u)
            {
                for (unsigned long long voxel = first; voxel < voxels; voxel += jump)
                {
                    max_tree_label_jump_voxel(job.label, (unsigned int)voxel);
                }
                grid.sync();
            }
        }
        settled = (job.moved[0] == 0u) ? 1 : 0;
        // each thread reads the mark before the first thread clears it for the next round
        grid.sync();
    }
}
#endif

static int max_tree_label(const unsigned char *ranges, const unsigned char *bound, unsigned int every,
                          unsigned int depth, unsigned int height, unsigned int width, unsigned int *label,
                          unsigned int *moved, EngineError *error)
{
    MaxTreeLabelJob job = {ranges, bound, every, depth, height, width, label, moved};
    // Explicit cast gives the address of the record of the job as the one argument of the kernel
    return MAX_TREE_CHECK(platform_device_job_ran(MAX_TREE_BLOCK,
                                                  [&](unsigned int blocks) {
                                                      PLATFORM_DEVICE_LAUNCH(max_tree_label_job_kernel, blocks,
                                                                             MAX_TREE_BLOCK, 0u, job);
                                                  }),
                          label, error, ENGINE_ERROR_RESOURCE);
}

extern "C" long max_tree_bind(const MaxTreeBindRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return MAX_TREE_ERROR;
    }
    EngineError *const error = request->error;
    const embed_word voxels = (embed_word)max_tree_voxels(request->depth, request->height, request->width);
    int valid =
        MAX_TREE_CHECK(request->residual != EMBED_NULL, &request->residual, error, ENGINE_ERROR_REQUEST) &&
        MAX_TREE_CHECK(request->bound != EMBED_NULL, &request->bound, error, ENGINE_ERROR_REQUEST) &&
        MAX_TREE_CHECK((request->level_count == 0u) || (request->levels != EMBED_NULL), &request->levels, error,
                       ENGINE_ERROR_REQUEST) &&
        MAX_TREE_CHECK((voxels != 0u) && ((voxels * 3u) < 0xFFFFFFFFULL), &request->depth, error, ENGINE_ERROR_REQUEST);
    // a level is a voxel of the lattice, and the kernel of the ranges reads its lane
    for (unsigned int taken = 0u; (valid != 0) && (taken < request->level_count); taken += 1u)
    {
        valid = MAX_TREE_CHECK(request->levels[taken] < voxels, &request->levels[taken], error, ENGINE_ERROR_REQUEST);
    }
    if (valid == 0)
    {
        return MAX_TREE_ERROR;
    }
    const unsigned int depth = request->depth;
    const unsigned int height = request->height;
    const unsigned int width = request->width;
    const unsigned int proved_at = (request->level_count != 0u) ? request->level_count : 1u;
    const unsigned long long lanes = (unsigned long long)voxels;
    // The residual crosses in, and the scratch of the bind is temporary cells of the pool of the device, every byte 0
    // at the take. The call gives them back last first before it returns
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, MAX_TREE_PLACE);
    void *cell = EMBED_NULL;
    int ok = MAX_TREE_CHECK(tessera_job_cells_in(&cells, request->residual,
                                                 lanes * ENGINE_RESIDUAL_LIMBS * EMBED_SIZEOF(unsigned int), &cell),
                            &request->residual, error, ENGINE_ERROR_RESOURCE);
    // Explicit casts read each cell as the words that it holds
    const unsigned int *const device_residual = (const unsigned int *)cell;
    void *room[9] = {EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL,
                     EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL};
    const unsigned long long bytes[9] = {lanes,
                                         lanes * EMBED_SIZEOF(unsigned int),
                                         lanes * MAX_TREE_KEY_WORDS * EMBED_SIZEOF(unsigned long long),
                                         lanes * EMBED_SIZEOF(unsigned int),
                                         lanes * 3ULL,
                                         3ULL * EMBED_SIZEOF(unsigned int),
                                         (unsigned long long)proved_at * EMBED_SIZEOF(unsigned int),
                                         (request->level_count != 0u) ? lanes : 0ULL,
                                         (request->level_count != 0u) ? (2ULL * lanes * EMBED_SIZEOF(unsigned int))
                                                                      : 0ULL};
    for (unsigned int at = 0u; (ok != 0) && (at < 9u); at += 1u)
    {
        ok =
            MAX_TREE_CHECK(tessera_job_cells_room(&cells, bytes[at], &room[at]), request, error, ENGINE_ERROR_RESOURCE);
    }
    unsigned char *const device_faces = (unsigned char *)room[0];
    unsigned int *const device_belongs = (unsigned int *)room[1];
    unsigned long long *const device_strongest = (unsigned long long *)room[2];
    unsigned int *const device_partner = (unsigned int *)room[3];
    unsigned char *const device_bound = (unsigned char *)room[4];
    unsigned int *const device_moved = (unsigned int *)room[5];
    unsigned int *const device_differ = (unsigned int *)room[6];
    unsigned char *const device_ranges = (unsigned char *)room[7];
    // the labels across every face, then the labels across the chosen faces, in one cell
    unsigned int *const device_across_every = (unsigned int *)room[8];
    unsigned int *const device_across_chosen =
        (device_across_every != EMBED_NULL) ? &device_across_every[voxels] : EMBED_NULL;
    const unsigned long long began = engine_clock_microseconds();
    const unsigned int count = (unsigned int)voxels;
    const unsigned int spread = (count + MAX_TREE_BLOCK - 1u) / MAX_TREE_BLOCK;
    ok = ok && max_tree_contract(device_residual, depth, height, width, device_faces, device_belongs, device_strongest,
                                 device_partner, device_bound, device_moved, error);
    const unsigned long long bound_at = engine_clock_microseconds();

    for (unsigned int taken = 0u; (ok != 0) && (taken < request->level_count); taken += 1u)
    {
        PLATFORM_DEVICE_LAUNCH(max_tree_ranges_kernel, spread, MAX_TREE_BLOCK, 0u, device_residual, count,
                               request->levels[taken], device_ranges);
        ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), device_ranges, error);
        ok = ok && max_tree_label(device_ranges, device_bound, 1u, depth, height, width, device_across_every,
                                  device_moved, error);
        ok = ok && max_tree_label(device_ranges, device_bound, 0u, depth, height, width, device_across_chosen,
                                  device_moved, error);
        if (ok != 0)
        {
            PLATFORM_DEVICE_LAUNCH(max_tree_differ_kernel, spread, MAX_TREE_BLOCK, 0u, device_across_every,
                                   device_across_chosen, count, &device_differ[taken]);
            ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), &device_differ[taken], error);
        }
    }
    ok = ok && MAX_TREE_STATUS_CHECK(!platform_device_waited(), device_differ, error);
    const unsigned long long proved_at_end = engine_clock_microseconds();

    unsigned int last = 0u;
    unsigned int *const differ =
        (unsigned int *)platform_cell_taken((unsigned long long)(proved_at * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    ok = ok && MAX_TREE_CHECK(differ != EMBED_NULL, &differ, error, ENGINE_ERROR_RESOURCE) &&
         MAX_TREE_CHECK(tessera_job_crossed_out(request->bound, device_bound, lanes * 3ULL) &&
                            tessera_job_crossed_out(&last, &device_moved[2], EMBED_SIZEOF(unsigned int)) &&
                            tessera_job_crossed_out(differ, device_differ,
                                                    (unsigned long long)proved_at * EMBED_SIZEOF(unsigned int)),
                        request->bound, error, ENGINE_ERROR_RESOURCE);
    long chosen = MAX_TREE_ERROR;
    unsigned int levels_equal = 0u;
    if (ok != 0)
    {
        chosen = 0L;
        for (embed_word face = 0u; face < (voxels * 3u); face += 1u)
        {
            chosen += (long)(request->bound[face] != 0u);
        }
        for (unsigned int taken = 0u; taken < request->level_count; taken += 1u)
        {
            levels_equal += (unsigned int)(differ[taken] == 0u);
        }
        ok = MAX_TREE_CHECK(levels_equal == request->level_count, differ, error, ENGINE_ERROR_LOGIC);
        chosen = (ok != 0) ? chosen : MAX_TREE_ERROR;
    }
    if (request->rounds != EMBED_NULL)
    {
        *request->rounds = last;
    }
    if (request->levels_equal != EMBED_NULL)
    {
        *request->levels_equal = levels_equal;
    }
    if (request->bound_microseconds != EMBED_NULL)
    {
        *request->bound_microseconds = bound_at - began;
    }
    if (request->proved_microseconds != EMBED_NULL)
    {
        *request->proved_microseconds = proved_at_end - bound_at;
    }
    platform_cell_released(differ, (unsigned int)platform_place_g_engine_owner);
    tessera_job_cells_given(&cells);
    return chosen;
}
