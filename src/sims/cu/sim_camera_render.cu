// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sim_camera_render.cu: the render kernel of the camera (sim_camera_render.h). It has one definition in the device
// link of each sim. Every sim links this file, as it links sim_job.cu
#include "sim_camera.h"

PLATFORM_DEVICE_KERNEL(sim_render_kernel, SimScene scene, SimCamera camera, unsigned short *lanes, unsigned int *signal,
                       unsigned long long *truth, unsigned long long *clipped)
#if defined(__CUDACC__)
{
    const unsigned long long voxels = sim_scene_voxels(&scene);
    const unsigned long long index = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
    if (index >= (scene.frames * voxels))
    {
        return;
    }
    const unsigned long long frame = index / voxels;
    const unsigned long long voxel = index % voxels;
    long long place[SIM_AXES];
    // each coordinate is below its extent, far under 2^63
    place[0] = (long long)(voxel / (scene.extent[1] * scene.extent[2]));
    place[1] = (long long)((voxel / scene.extent[2]) % scene.extent[1]);
    place[2] = (long long)(voxel % scene.extent[2]);
    const unsigned long long electrons = sim_light(&scene, &camera, frame, place);
    if (signal != EMBED_NULL)
    {
        // the signal of every scene here is far below 2^32
        signal[index] = (unsigned int)electrons;
    }
    // a camera pixel is a (y, x), the same in every plane
    const unsigned long long pixel = voxel % (scene.extent[1] * scene.extent[2]);
    const long long value =
        sim_value(&camera, index, voxel, pixel, electrons) + sim_shared(&camera, &scene, frame, place, voxel, index);
    if ((value < 0LL) || (value > SIM_LANE_MAX))
    {
        atomicAdd(clipped, 1ULL);
    }
    const long long clamped = (value < 0LL) ? 0LL : ((value > SIM_LANE_MAX) ? SIM_LANE_MAX : value);
    // the call clamps the value to the range of the u16 lane just above
    lanes[index] = (unsigned short)clamped;
    if (truth == EMBED_NULL)
    {
        return;
    }
    for (unsigned int body = 0u; body < scene.bodies; body += 1u)
    {
        if (sim_body_inside(&scene.body[body], frame, place) != 0)
        {
            unsigned long long *const field = &truth[((frame * scene.bodies) + body) * SIM_TRUTH_FIELDS];
            atomicAdd(&field[0], 1ULL);
            // each coordinate is non-negative inside the view
            atomicAdd(&field[1], (unsigned long long)place[0]);
            atomicAdd(&field[2], (unsigned long long)place[1]);
            atomicAdd(&field[3], (unsigned long long)place[2]);
        }
    }
}
#endif
