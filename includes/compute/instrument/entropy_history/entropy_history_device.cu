// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// entropy_history_device.cu: the body of entropy_history_project on the device. A thread counts its voxels with
// entropy_history_voxel, and a block sums the products of their densities in shared memory before one add to the cloud
#include "platform/platform.h"
#include "entropy_history_internal.h"
#include "memoria_operor/memoria_operor.h"

#include "platform/platform_device.h"
static_assert(0 == 0, "the engine reads a CUDA status of 0 as success");

#define ENTROPY_HISTORY_THREADS 256u

PLATFORM_DEVICE_KERNEL(entropy_history_kernel, const unsigned short *lanes, unsigned long long frames,
                       unsigned long long voxels, unsigned int windows, unsigned long long *history,
                       unsigned long long *broken, unsigned long long *cloud)
#if defined(__CUDACC__)
{
    __shared__ unsigned long long overlap[ENGINE_HISTORY_WINDOWS_MAX * ENGINE_HISTORY_WINDOWS_MAX];
    for (unsigned int entry = threadIdx.x; entry < (windows * windows); entry += blockDim.x)
    {
        overlap[entry] = 0ULL;
    }
    __syncthreads();
    const unsigned long long jump = (unsigned long long)gridDim.x * blockDim.x;
    unsigned long long breaks = 0ULL;
    for (unsigned long long voxel = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x; voxel < voxels;
         voxel += jump)
    {
        unsigned int density[ENGINE_HISTORY_WINDOWS_MAX];
        breaks += (entropy_history_voxel(lanes, frames, voxels, voxel, history, density) != 0u) ? 0ULL : 1ULL;
        for (unsigned int one = 0u; one < windows; one += 1u)
        {
            for (unsigned int other = one; other < windows; other += 1u)
            {
                atomicAdd(&overlap[(one * windows) + other], (unsigned long long)density[one] * density[other]);
            }
        }
    }
    if (breaks != 0ULL)
    {
        atomicAdd(broken, breaks);
    }
    __syncthreads();
    for (unsigned int entry = threadIdx.x; entry < (windows * windows); entry += blockDim.x)
    {
        if (overlap[entry] != 0ULL)
        {
            atomicAdd(&cloud[entry], overlap[entry]);
        }
    }
}
#endif

extern "C" unsigned long long entropy_history_project_bytes(const unsigned long long extent[4])
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const long counted = entropy_history_windows(extent, &error);
    if (counted == ENTROPY_HISTORY_ERROR)
    {
        return 0ULL;
    }
    const unsigned long long windows = (unsigned long long)counted;
    const unsigned long long voxels = extent[1] * extent[2] * extent[3];
    // the lanes, the history, the count of the breaks and the cloud, in the order that entropy_history_project takes
    // them
    return platform_cell_bytes(extent[0] * voxels * EMBED_SIZEOF(unsigned short)) +
           platform_cell_bytes(windows * voxels * EMBED_SIZEOF(unsigned long long)) +
           platform_cell_bytes(EMBED_SIZEOF(unsigned long long)) +
           platform_cell_bytes(windows * windows * EMBED_SIZEOF(unsigned long long));
}

extern "C" long entropy_history_project(const EntropyHistoryProjectRequest *request, unsigned long long *broken)
{
    const long counted = entropy_history_begun(request, broken);
    if (counted == ENTROPY_HISTORY_ERROR)
    {
        return ENTROPY_HISTORY_ERROR;
    }
    EngineError *const error = request->error;
    EngineHistory *const history = request->history;
    const unsigned long long windows = (unsigned long long)counted;
    const unsigned long long frames = request->extent[0];
    const unsigned long long voxels = request->extent[1] * request->extent[2] * request->extent[3];
    const unsigned long long history_bytes = windows * voxels * EMBED_SIZEOF(unsigned long long);
    const unsigned long long cloud_bytes = windows * windows * EMBED_SIZEOF(unsigned long long);
    // The lanes cross in. The history, the count of the breaks and the cloud are temporary cells of the pool of the
    // device. Every byte is 0 at the take. The call gives them back last first before it returns, the order that the
    // temporary tier keeps
    const unsigned int place = request->place;
    void *cell[4] = {EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL};
    const unsigned long long cell_bytes[4] = {frames * voxels * EMBED_SIZEOF(unsigned short), history_bytes,
                                              EMBED_SIZEOF(unsigned long long), cloud_bytes};
    // a device that refuses finds no broken voxel. The error of the call names the refusal
    *broken = 0ULL;
    int taken = 1;
    for (unsigned int one = 0u; taken && (one < 4u); one += 1u)
    {
        taken = platform_device_room_taken(cell_bytes[one], place, 1, &cell[one]);
    }
    taken = taken && platform_device_crossed_into(cell[0], request->volume, cell_bytes[0]);
    int ok = ENTROPY_HISTORY_CHECK(taken, request->volume, error, ENGINE_ERROR_RESOURCE);
    // Explicit casts read each cell as the words that it holds
    const unsigned short *const device_lanes = (const unsigned short *)cell[0];
    unsigned long long *const device_history = (unsigned long long *)cell[1];
    unsigned long long *const device_broken = (unsigned long long *)cell[2];
    unsigned long long *const device_cloud = (unsigned long long *)cell[3];
    if (ok != 0)
    {
        const unsigned long long needed = (voxels + ENTROPY_HISTORY_THREADS - 1ULL) / ENTROPY_HISTORY_THREADS;
        const unsigned int blocks = (unsigned int)((needed < 65536ULL) ? needed : 65536ULL);
        PLATFORM_DEVICE_LAUNCH(entropy_history_kernel, blocks, ENTROPY_HISTORY_THREADS, 0u, device_lanes, frames,
                               voxels, (unsigned int)windows, device_history, device_broken, device_cloud);
        ok = ENTROPY_HISTORY_STATUS_CHECK(!platform_device_waited(), device_history, error);
    }
    ok = ok &&
         ENTROPY_HISTORY_CHECK(platform_device_crossed_out(history->history, device_history, history_bytes) &&
                                   platform_device_crossed_out(history->cloud, device_cloud, cloud_bytes) &&
                                   platform_device_crossed_out(broken, device_broken, EMBED_SIZEOF(unsigned long long)),
                               history->history, error, ENGINE_ERROR_RESOURCE);
    for (unsigned int one = 4u; one > 0u; one -= 1u)
    {
        platform_device_given(cell[one - 1u], place);
    }
    return entropy_history_ended(request, windows, ok, *broken);
}
