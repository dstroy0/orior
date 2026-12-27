// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "hessian.h"

#include "../../../../includes/platform/platform_device.h"
#define HESSIAN_THREADS 256u

#define HESSIAN_ALL_ONES 0xFFFFFFFFu

typedef struct
{
    unsigned int *voxels;
    unsigned int *faces;
    unsigned int *differences;
    embed_word point_capacity;
    embed_word difference_capacity;
} HessianResident;

static HessianResident s_hessian_resident;

// Adds a term of `limbs` limbs into a sum of limbs + 1. The sign of the term widens it. `flip` is 0 to add the term,
// and all ones to take it away, since sum - term is sum + ~term + 1
#if defined(__CUDACC__)
__device__ static void hessian_add(unsigned int *sum, const unsigned int *term, unsigned int limbs, unsigned int flip)
{
    const unsigned int extension = ((term[limbs - 1u] >> 31u) != 0u) ? HESSIAN_ALL_ONES : 0u;
    unsigned int carry = flip & 1u;
    for (unsigned int limb = 0u; limb <= limbs; limb += 1u)
    {
        const unsigned int word = ((limb < limbs) ? term[limb] : extension) ^ flip;
        const unsigned long long sum_word = (unsigned long long)sum[limb] + word + carry;
        // the low half of the sum is the limb
        sum[limb] = (unsigned int)(sum_word & 0xFFFFFFFFULL);
        // the high half is the carry, 0 or 1
        carry = (unsigned int)(sum_word >> 32u);
    }
}
#endif

// one thread a point's entry; the entry's first thread writes the point's faces. Four terms of a residual below
// 2^(32 limbs - 1) in size sum below 2^(32 limbs + 1). Limbs + 1 limbs represent every difference exactly
PLATFORM_DEVICE_KERNEL(hessian_kernel, const unsigned int *residual, unsigned int depth, unsigned int height,
                       unsigned int width, unsigned int limbs, unsigned int count, const unsigned int *voxels,
                       unsigned int *faces, unsigned int *differences)
#if defined(__CUDACC__)
{
    const unsigned long long thread = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
    if (thread >= ((unsigned long long)count * HESSIAN_ENTRIES))
    {
        return;
    }
    // the thread is below count * 6. Its point is below count and its entry below 6. Each fits unsigned int
    const unsigned int point = (unsigned int)(thread / HESSIAN_ENTRIES);
    const unsigned int entry = (unsigned int)(thread % HESSIAN_ENTRIES);
    const unsigned int plane = height * width;
    const unsigned int voxel = voxels[point];
    const unsigned int place[3] = {voxel / plane, (voxel % plane) / width, voxel % width};
    const unsigned int extent[3] = {depth, height, width};
    const unsigned int stride[3] = {plane, width, 1u};
    unsigned int face_bits = 0u;
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        face_bits |= ((place[axis] == 0u) ? 1u : 0u) << (2u * axis);
        face_bits |= (((place[axis] + 1u) == extent[axis]) ? 2u : 0u) << (2u * axis);
    }
    if (entry == 0u)
    {
        faces[point] = face_bits;
    }
    // the pure entries read one axis each; the mixed ones read the pairs (z, y), (z, x) and (y, x)
    const unsigned int first = (entry < 3u) ? entry : ((entry == 5u) ? 1u : 0u);
    const unsigned int second = (entry < 3u) ? entry : ((entry == 3u) ? 1u : 2u);
    const unsigned int wide = limbs + 1u;
    unsigned int *const sum = &differences[thread * wide];
    for (unsigned int limb = 0u; limb < wide; limb += 1u)
    {
        sum[limb] = 0u;
    }
    const int defined = (((face_bits >> (2u * first)) & 3u) == 0u) && (((face_bits >> (2u * second)) & 3u) == 0u);
    if (defined == 0)
    {
        return;
    }
    // an axis that neither face cuts has a neighbor on both sides. Every index read is inside the frame
    if (entry < 3u)
    {
        const unsigned int step = stride[first];
        hessian_add(sum, &residual[(embed_word)(voxel + step) * limbs], limbs, 0u);
        hessian_add(sum, &residual[(embed_word)(voxel - step) * limbs], limbs, 0u);
        hessian_add(sum, &residual[(embed_word)voxel * limbs], limbs, HESSIAN_ALL_ONES);
        hessian_add(sum, &residual[(embed_word)voxel * limbs], limbs, HESSIAN_ALL_ONES);
    }
    else
    {
        const unsigned int one = stride[first];
        const unsigned int other = stride[second];
        hessian_add(sum, &residual[(embed_word)((voxel + one) + other) * limbs], limbs, 0u);
        hessian_add(sum, &residual[(embed_word)((voxel + one) - other) * limbs], limbs, HESSIAN_ALL_ONES);
        hessian_add(sum, &residual[(embed_word)((voxel - one) + other) * limbs], limbs, HESSIAN_ALL_ONES);
        hessian_add(sum, &residual[(embed_word)((voxel - one) - other) * limbs], limbs, 0u);
    }
}
#endif

static int hessian_reserve(embed_word count, embed_word words)
{
    HessianResident *const resident = &s_hessian_resident;
    int ok = 1;
    if (count > resident->point_capacity)
    {
        platform_device_given(resident->voxels, platform_place_g_program_owner);
        platform_device_given(resident->faces, platform_place_g_program_owner);
        resident->voxels = EMBED_NULL;
        resident->faces = EMBED_NULL;
        ok = (platform_device_room_taken(count * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                         (void **)&resident->voxels)) &&
             (platform_device_room_taken(count * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                         (void **)&resident->faces));
        resident->point_capacity = (ok != 0) ? count : 0u;
    }
    if ((ok != 0) && (words > resident->difference_capacity))
    {
        platform_device_given(resident->differences, platform_place_g_program_owner);
        resident->differences = EMBED_NULL;
        ok = (platform_device_room_taken(words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                         (void **)&resident->differences));
        resident->difference_capacity = (ok != 0) ? words : 0u;
    }
    return ok;
}

extern "C" unsigned long long hessian_bytes(unsigned long long count, unsigned int limbs)
{
    const unsigned long long wide = (unsigned long long)limbs + 1ULL;
    return (2ULL * platform_cell_bytes(count * EMBED_SIZEOF(unsigned int))) +
           platform_cell_bytes(count * HESSIAN_ENTRIES * wide * EMBED_SIZEOF(unsigned int));
}

extern "C" int hessian_points_taken(unsigned long long count, unsigned int limbs)
{
    return hessian_reserve((embed_word)count,
                           (embed_word)(count * HESSIAN_ENTRIES * ((unsigned long long)limbs + 1ULL)));
}

extern "C" void hessian_release(void)
{
    HessianResident *const resident = &s_hessian_resident;
    platform_device_given(resident->differences, platform_place_g_program_owner);
    platform_device_given(resident->faces, platform_place_g_program_owner);
    platform_device_given(resident->voxels, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = resident, .bytes = EMBED_SIZEOF(*resident), .val = 0);
}

extern "C" long hessian_find(const HessianRequest *request)
{
    if ((request == EMBED_NULL) || (request->device_residual == EMBED_NULL) || (request->depth == 0u) ||
        (request->height == 0u) || (request->width == 0u) || (request->limbs == 0u) ||
        (request->limbs == HESSIAN_ALL_ONES))
    {
        return HESSIAN_ERROR;
    }
    const unsigned long long plane = (unsigned long long)request->height * request->width;
    const int sized = (plane <= 0x7FFFFFFFULL) && ((unsigned long long)request->depth <= (0x7FFFFFFFULL / plane));
    const unsigned long long voxels = sized ? ((unsigned long long)request->depth * plane) : 0ULL;
    const unsigned long long wide = (unsigned long long)request->limbs + 1ULL;
    const unsigned long long count = request->count;
    const int placed = (count == 0ULL) || ((request->voxels != EMBED_NULL) && (request->faces != EMBED_NULL) &&
                                           (request->differences != EMBED_NULL));
    if ((sized == 0) || (count > voxels) || (placed == 0) ||
        ((count != 0ULL) &&
         (wide > ((0xFFFFFFFFFFFFFFFFULL / EMBED_SIZEOF(unsigned int)) / (HESSIAN_ENTRIES * count)))))
    {
        return HESSIAN_ERROR;
    }
    for (unsigned long long point = 0ULL; point < count; point += 1ULL)
    {
        if (request->voxels[point] >= voxels)
        {
            return HESSIAN_ERROR;
        }
    }
    if (count == 0ULL)
    {
        return 0L;
    }
    const embed_word words = (embed_word)(count * HESSIAN_ENTRIES * wide);
    HessianResident *const resident = &s_hessian_resident;
    int ok = hessian_reserve((embed_word)count, words) &&
             (platform_device_crossed_into(resident->voxels, request->voxels,
                                           (embed_word)count * EMBED_SIZEOF(unsigned int)));
    const unsigned long long threads = count * HESSIAN_ENTRIES;
    // the count is below 2^31. Its threads are below 6 * 2^31 and its blocks below 2^26. Both fit unsigned int
    const unsigned int blocks = (unsigned int)((threads + HESSIAN_THREADS - 1ULL) / HESSIAN_THREADS);
    if (ok != 0)
    {
        // the count is at max the frame's voxels, below 2^31. It narrows to unsigned int exactly
        PLATFORM_DEVICE_LAUNCH(hessian_kernel, blocks, HESSIAN_THREADS, 0u, request->device_residual, request->depth,
                               request->height, request->width, request->limbs, (unsigned int)count, resident->voxels,
                               resident->faces, resident->differences);
        ok = (platform_device_waited()) &&
             (platform_device_crossed_out(request->faces, resident->faces,
                                          (embed_word)count * EMBED_SIZEOF(unsigned int))) &&
             (platform_device_crossed_out(request->differences, resident->differences,
                                          words * EMBED_SIZEOF(unsigned int)));
    }
    // a count that is at max the frame's voxels is below 2^31. It narrows to long exactly
    return (ok != 0) ? (long)count : HESSIAN_ERROR;
}
