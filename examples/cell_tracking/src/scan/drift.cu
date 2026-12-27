// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "drift.h"

#include "../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"

#define DRIFT_THREADS 256u

#define DRIFT_WARP 32u

#define DRIFT_SIGMA_MAX 0xFFFFULL

typedef struct
{
    unsigned long long *words;
    unsigned long long *positives;
    embed_word word_capacity;
} DriftResident;

static DriftResident s_drift_resident;

// one thread a voxel. Each warp's ballot is 32 bits of the set, which on a little-endian device are the low or high
// half of its 64-bit word. Every thread of the warp votes, and a thread past the frame votes no
PLATFORM_DEVICE_KERNEL(drift_pack_kernel, const unsigned int *residual, unsigned int voxels, unsigned int limbs,
                       unsigned int *halves, unsigned long long *positives)
#if defined(__CUDACC__)
{
    const unsigned int voxel = (blockIdx.x * blockDim.x) + threadIdx.x;
    unsigned int positive = 0u;
    if (voxel < voxels)
    {
        const unsigned int *const here = &residual[(embed_word)voxel * limbs];
        unsigned int any = 0u;
        for (unsigned int limb = 0u; limb < limbs; limb += 1u)
        {
            any |= here[limb];
        }
        positive = (unsigned int)(((here[limbs - 1u] >> 31u) == 0u) && (any != 0u));
    }
    const unsigned int ballot = __ballot_sync(0xFFFFFFFFu, positive != 0u);
    if (((threadIdx.x % DRIFT_WARP) == 0u) && (voxel < voxels))
    {
        halves[voxel / DRIFT_WARP] = ballot;
        // a count of 32 bits at max widens to unsigned long long exactly
        atomicAdd(positives, (unsigned long long)__popc(ballot));
    }
}
#endif

static int drift_reserve(embed_word words)
{
    DriftResident *const resident = &s_drift_resident;
    int ok = (resident->positives != EMBED_NULL) ||
             (platform_device_room_taken(EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, 1,
                                         (void **)&resident->positives));
    if ((ok != 0) && (words > resident->word_capacity))
    {
        platform_device_given(resident->words, platform_place_g_program_owner);
        resident->words = EMBED_NULL;
        ok = (platform_device_room_taken(words * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, 1,
                                         (void **)&resident->words));
        resident->word_capacity = (ok != 0) ? words : 0u;
    }
    return ok;
}

extern "C" unsigned long long drift_bytes(unsigned long long voxels)
{
    return platform_cell_bytes(EMBED_SIZEOF(unsigned long long)) +
           platform_cell_bytes(DRIFT_WORDS(voxels) * EMBED_SIZEOF(unsigned long long));
}

extern "C" void drift_release(void)
{
    DriftResident *const resident = &s_drift_resident;
    platform_device_given(resident->words, platform_place_g_program_owner);
    platform_device_given(resident->positives, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = resident, .bytes = EMBED_SIZEOF(*resident), .val = 0);
}

extern "C" long drift_positive(const DriftPositiveRequest *request)
{
    if ((request == EMBED_NULL) || (request->device_residual == EMBED_NULL) || (request->positive == EMBED_NULL) ||
        (request->depth == 0u) || (request->height == 0u) || (request->width == 0u) || (request->limbs == 0u))
    {
        return DRIFT_ERROR;
    }
    const unsigned long long plane = (unsigned long long)request->height * request->width;
    if ((plane > 0x7FFFFFFFULL) || ((unsigned long long)request->depth > (0x7FFFFFFFULL / plane)))
    {
        return DRIFT_ERROR;
    }
    // the voxels are below 2^31, checked above. They narrow to unsigned int exactly
    const unsigned int voxels = (unsigned int)((unsigned long long)request->depth * plane);
    const embed_word words = (embed_word)DRIFT_WORDS(voxels);
    DriftResident *const resident = &s_drift_resident;
    int ok = drift_reserve(words) &&
             (platform_device_filled(resident->words, (unsigned char)(0), words * EMBED_SIZEOF(unsigned long long))) &&
             (platform_device_filled(resident->positives, (unsigned char)(0), EMBED_SIZEOF(unsigned long long)));
    const unsigned int blocks = (voxels + DRIFT_THREADS - 1u) / DRIFT_THREADS;
    unsigned long long positives = 0ULL;
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(drift_pack_kernel, blocks, DRIFT_THREADS, 0u, request->device_residual, voxels,
                               request->limbs, (unsigned int *)resident->words, resident->positives);
        ok = (platform_device_waited()) &&
             (platform_device_crossed_out(request->positive, resident->words,
                                          words * EMBED_SIZEOF(unsigned long long))) &&
             (platform_device_crossed_out(&positives, resident->positives, EMBED_SIZEOF(positives)));
    }
    // the positives are at max the voxels, below 2^31. They narrow to long exactly
    return (ok != 0) ? (long)positives : DRIFT_ERROR;
}

extern "C" int drift_weights(const unsigned long long voxel_pm[ENGINE_AXES], unsigned int weights[ENGINE_AXES])
{
    int ok = (voxel_pm != EMBED_NULL) && (weights != EMBED_NULL);
    unsigned long long common = 0ULL;
    for (unsigned int axis = 0u; ok && (axis < ENGINE_AXES); axis += 1u)
    {
        ok = (voxel_pm[axis] != 0ULL);
        unsigned long long one = common;
        unsigned long long other = voxel_pm[axis];
        while (other != 0ULL)
        {
            const unsigned long long rest = one % other;
            one = other;
            other = rest;
        }
        common = one;
    }
    unsigned int squared[ENGINE_AXES];
    for (unsigned int axis = 0u; ok && (axis < ENGINE_AXES); axis += 1u)
    {
        const unsigned long long sigma = voxel_pm[axis] / common;
        ok = (sigma <= DRIFT_SIGMA_MAX);
        // a sigma below 2^16 squares below 2^32
        squared[axis] = ok ? (unsigned int)(sigma * sigma) : 0u;
    }
    if (ok)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = weights, .src = squared, .bytes = EMBED_SIZEOF(squared));
    }
    return ok;
}
