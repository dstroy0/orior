// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// max_tree_objects.cu: roots, peaks, census, packing and retention
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/platform/platform_device.h"
#include "max_tree_device_internal.h"
#include "memoria_operor/memoria_operor.h"

int max_tree_cc(const unsigned char *ranges, unsigned int depth, unsigned int height, unsigned int width,
                unsigned int *parent, unsigned int *moved, EngineError *error)
{
    // Explicit casts give the addresses of the arguments of the kernel as its argument list
    return MAX_TREE_CHECK(platform_device_job_ran(MAX_TREE_BLOCK,
                                                  [&](unsigned int blocks) {
                                                      max_tree_cc_job_kernel<<<blocks, MAX_TREE_BLOCK>>>(
                                                          ranges, depth, height, width, parent, moved);
                                                  }),
                          parent, error, ENGINE_ERROR_RESOURCE);
}

__global__ void max_tree_roots_kernel(const unsigned char *ranges, const unsigned int *label, unsigned int voxels,
                                      unsigned int *roots)
{
    const unsigned int voxel = (blockIdx.x * blockDim.x) + threadIdx.x;
    if ((voxel >= voxels) || (ranges[voxel] == 0u) || (label[voxel] != voxel))
    {
        return;
    }
    atomicAdd(roots, 1u);
}

__device__ static unsigned int max_tree_peak_of(const unsigned long long *best, unsigned int root)
{
    return ~(unsigned int)(best[root] & 0xFFFFFFFFULL);
}

__global__ void max_tree_peak_kernel(const unsigned int *code, const unsigned char *ranges, const unsigned int *label,
                                     unsigned int voxels, unsigned long long *best)
{
    const unsigned int voxel = (blockIdx.x * blockDim.x) + threadIdx.x;
    if ((voxel >= voxels) || (ranges[voxel] == 0u))
    {
        return;
    }
    const unsigned long long key = ((unsigned long long)code[voxel] << 32u) | (unsigned long long)(~voxel);
    unsigned long long *const best_key = &best[label[voxel]];
    if (key > best_key[0])
    {
        atomicMax(best_key, key);
    }
}

__global__ void max_tree_mark_kernel(const unsigned int *residual, unsigned int limb_count, const unsigned int *code,
                                     const unsigned char *ranges, const unsigned int *label,
                                     const unsigned long long *best, unsigned int voxels, unsigned int writing,
                                     unsigned int *at_chunk, unsigned int *body_of, EngineBody *bodies)
{
    const unsigned int chunk = (blockIdx.x * blockDim.x) + threadIdx.x;
    const unsigned int first = chunk * MAX_TREE_CHUNK;
    if (first >= voxels)
    {
        return;
    }
    const unsigned int end = ((voxels - first) < MAX_TREE_CHUNK) ? voxels : (first + MAX_TREE_CHUNK);
    unsigned int body_at = (writing != 0u) ? at_chunk[chunk] : 0u;
    for (unsigned int voxel = first; voxel < end; voxel += 1u)
    {
        const unsigned int inside = (unsigned int)(ranges[voxel] != 0u);
        const unsigned int root = (inside != 0u) ? label[voxel] : voxel;
        const unsigned int peak = inside & (unsigned int)(max_tree_peak_of(best, root) == voxel);
        if ((peak & writing) != 0u)
        {
            EngineBody *const body = &bodies[body_at];
            body->peak = voxel;
            body->code = code[voxel];
            body->parent = 0xFFFFFFFFu;
            body->forward = -1;
            body->backward = -1;
            // a level stored in fewer limbs is above zero, and its limbs past `limb_count` are zeros
            for (unsigned int limb = 0u; limb < ENGINE_RESIDUAL_LIMBS; limb += 1u)
            {
                body->level[limb] = (limb < limb_count) ? residual[((size_t)voxel * limb_count) + limb] : 0u;
            }
            body_of[voxel] = body_at;
        }
        body_at += peak;
    }
    if (writing == 0u)
    {
        at_chunk[chunk] = body_at;
    }
}

__global__ void max_tree_object_census_kernel(const unsigned char *ranges, const unsigned int *label,
                                              const unsigned long long *best, const unsigned int *body_of,
                                              unsigned int depth, unsigned int height, unsigned int width,
                                              EngineBody *bodies, unsigned int *labels)
{
    const unsigned int voxels = depth * height * width;
    const unsigned int voxel = (blockIdx.x * blockDim.x) + threadIdx.x;
    if (voxel >= voxels)
    {
        return;
    }
    if (ranges[voxel] == 0u)
    {
        labels[voxel] = voxel;
        return;
    }
    const unsigned int peak = max_tree_peak_of(best, label[voxel]);
    labels[voxel] = peak;
    EngineBody *const body = &bodies[body_of[peak]];
    const unsigned int plane = height * width;
    const unsigned long long z = (unsigned long long)(voxel / plane);
    const unsigned long long y = (unsigned long long)((voxel % plane) / width);
    const unsigned long long x = (unsigned long long)(voxel % width);
    atomicAdd(&body->mass, 1u);
    atomicAdd(&body->sums[0], z);
    atomicAdd(&body->sums[1], y);
    atomicAdd(&body->sums[2], x);
    atomicAdd(&body->moments[0], z * z);
    atomicAdd(&body->moments[1], y * y);
    atomicAdd(&body->moments[2], x * x);
    atomicAdd(&body->moments[3], z * y);
    atomicAdd(&body->moments[4], z * x);
    atomicAdd(&body->moments[5], y * x);
    const unsigned int faces = (unsigned int)(z == 0ULL) | ((unsigned int)(z + 1ULL == depth) << 1u) |
                               ((unsigned int)(y == 0ULL) << 2u) | ((unsigned int)(y + 1ULL == height) << 3u) |
                               ((unsigned int)(x == 0ULL) << 4u) | ((unsigned int)(x + 1ULL == width) << 5u);
    if (faces != 0u)
    {
        atomicOr(&body->touches, faces);
    }
}

__global__ void max_tree_pack_kernel(const unsigned int *residual, unsigned int limb_count, unsigned int voxels,
                                     unsigned int words, unsigned long long *packed)
{
    const unsigned int word = (blockIdx.x * blockDim.x) + threadIdx.x;
    if (word >= words)
    {
        return;
    }
    const unsigned int first = word * 64u;
    const unsigned int end = ((voxels - first) < 64u) ? voxels : (first + 64u);
    unsigned long long bits = 0ULL;
    for (unsigned int voxel = first; voxel < end; voxel += 1u)
    {
        bits |= (unsigned long long)max_tree_selected(residual, voxel, limb_count) << (voxel - first);
    }
    packed[word] = bits;
}

__global__ void max_tree_code_values_kernel(const unsigned int *residual, const unsigned int *order,
                                            const unsigned int *flags, const unsigned int *code, unsigned int voxels,
                                            unsigned int *values)
{
    const unsigned int place = (blockIdx.x * blockDim.x) + threadIdx.x;
    if (place >= voxels)
    {
        return;
    }
    const unsigned int voxel = order[place];
    const unsigned int first = (unsigned int)((place == 0u) || (flags[place] != 0u));
    if ((first & max_tree_selected(residual, voxel)) == 0u)
    {
        return;
    }
    for (unsigned int limb = 0u; limb < ENGINE_RESIDUAL_LIMBS; limb += 1u)
    {
        values[((size_t)code[voxel] * ENGINE_RESIDUAL_LIMBS) + limb] =
            residual[((size_t)voxel * ENGINE_RESIDUAL_LIMBS) + limb];
    }
}

MaxTreeResident g_max_tree_resident;

int max_tree_cell_taken(void **cell, unsigned long long bytes, EngineError *error)
{
    *cell = NULL;
    return MAX_TREE_CHECK(tessera_job_persistent_taken(bytes, MAX_TREE_PLACE, cell), cell, error,
                          ENGINE_ERROR_RESOURCE);
}

void max_tree_cell_given(void *cell)
{
    tessera_job_given(cell, MAX_TREE_PLACE);
}

void max_tree_release_resident(MaxTreeResident *resident)
{
    // the cells go back newest first, and max_tree_cell_given passes over a NULL cell
    for (unsigned int body_at = 2u; body_at > 0u; body_at -= 1u)
    {
        max_tree_cell_given(resident->frame_values[body_at - 1u]);
        max_tree_cell_given(resident->frame_code[body_at - 1u]);
    }
    max_tree_cell_given(resident->bodies);
    max_tree_cell_given(resident->packed);
    platform_cell_released(resident->host_chunks, platform_place_g_program_owner);
    max_tree_cell_given(resident->at_chunk);
    max_tree_cell_given(resident->roots);
    max_tree_cell_given(resident->moved);
    max_tree_cell_given(resident->level);
    max_tree_cell_given(resident->max);
    max_tree_cell_given(resident->counts);
    max_tree_cell_given(resident->change);
    max_tree_cell_given(resident->label);
    max_tree_cell_given(resident->ranges);
    max_tree_cell_given(resident->bound);
    max_tree_cell_given(resident->partner);
    max_tree_cell_given(resident->best);
    max_tree_cell_given(resident->belongs);
    max_tree_cell_given(resident->faces);
    max_tree_cell_given(resident->scratch);
    max_tree_cell_given(resident->keys[1]);
    max_tree_cell_given(resident->keys[0]);
    max_tree_cell_given(resident->order[1]);
    max_tree_cell_given(resident->order[0]);
    max_tree_cell_given(resident->code);
    const int retaining = resident->retaining_frames;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = resident, .bytes = sizeof(*resident), .val = 0);
    resident->retaining_frames = retaining;
}

int max_tree_reserve(size_t voxels, EngineError *error)
{
    MaxTreeResident *const resident = &g_max_tree_resident;
    if ((resident->voxels == voxels) && (voxels != 0u))
    {
        return 1;
    }
    max_tree_release_resident(resident);
    const size_t chunks = (voxels + MAX_TREE_CHUNK - 1u) / MAX_TREE_CHUNK;
    const size_t words = (voxels + 63u) / 64u;
    const int items = (int)voxels;
    size_t sort_bytes = 0u;
    size_t scan_bytes = 0u;
    size_t max_bytes = 0u;
    cub::DoubleBuffer<unsigned int> no_keys(NULL, NULL);
    cub::DoubleBuffer<unsigned int> no_values(NULL, NULL);
    int ok = MAX_TREE_STATUS_CHECK(cub::DeviceRadixSort::SortPairs(NULL, sort_bytes, no_keys, no_values, items),
                                   &sort_bytes, error) &&
             MAX_TREE_STATUS_CHECK(cub::DeviceScan::InclusiveSum(NULL, scan_bytes, (const unsigned int *)NULL,
                                                                 (unsigned int *)NULL, items),
                                   &scan_bytes, error) &&
             MAX_TREE_STATUS_CHECK(cub::DeviceReduce::Max(NULL, max_bytes, (const int *)NULL, (int *)NULL, items),
                                   &max_bytes, error);
    resident->scratch_bytes = (sort_bytes > scan_bytes) ? sort_bytes : scan_bytes;
    resident->scratch_bytes = (max_bytes > resident->scratch_bytes) ? max_bytes : resident->scratch_bytes;
    // Each buffer is a persistent cell of the pool of the device, which the max tree holds while the voxels stay the
    // same, across calls. Explicit casts give the address of each pointer as the place of its cell
    const unsigned long long lanes = (unsigned long long)voxels;
    ok = ok && max_tree_cell_taken((void **)&resident->code, lanes * sizeof(unsigned int), error) &&
         max_tree_cell_taken((void **)&resident->order[0], lanes * sizeof(unsigned int), error) &&
         max_tree_cell_taken((void **)&resident->order[1], lanes * sizeof(unsigned int), error) &&
         max_tree_cell_taken((void **)&resident->keys[0], lanes * sizeof(unsigned int), error) &&
         max_tree_cell_taken((void **)&resident->keys[1], lanes * sizeof(unsigned int), error) &&
         max_tree_cell_taken(&resident->scratch, resident->scratch_bytes, error) &&
         max_tree_cell_taken((void **)&resident->faces, lanes, error) &&
         max_tree_cell_taken((void **)&resident->belongs, lanes * sizeof(unsigned int), error) &&
         max_tree_cell_taken((void **)&resident->best, lanes * sizeof(unsigned long long), error) &&
         max_tree_cell_taken((void **)&resident->partner, lanes * sizeof(unsigned int), error) &&
         max_tree_cell_taken((void **)&resident->bound, lanes * 3ULL, error) &&
         max_tree_cell_taken((void **)&resident->ranges, lanes, error) &&
         max_tree_cell_taken((void **)&resident->label, lanes * sizeof(unsigned int), error) &&
         max_tree_cell_taken((void **)&resident->change, (lanes + 2ULL) * sizeof(int), error) &&
         max_tree_cell_taken((void **)&resident->counts, (lanes + 2ULL) * sizeof(int), error) &&
         max_tree_cell_taken((void **)&resident->max, sizeof(int), error) &&
         max_tree_cell_taken((void **)&resident->level, sizeof(unsigned int), error) &&
         max_tree_cell_taken((void **)&resident->moved, 3ULL * sizeof(unsigned int), error) &&
         max_tree_cell_taken((void **)&resident->roots, sizeof(unsigned int), error) &&
         max_tree_cell_taken((void **)&resident->at_chunk, (unsigned long long)chunks * sizeof(unsigned int), error);
    resident->host_chunks =
        (unsigned int *)platform_cell_taken(chunks * sizeof(unsigned int), platform_place_g_program_owner, 0);
    ok = ok && MAX_TREE_CHECK(resident->host_chunks != NULL, &resident->host_chunks, error, ENGINE_ERROR_RESOURCE) &&
         max_tree_cell_taken((void **)&resident->packed, (unsigned long long)words * sizeof(unsigned long long), error);
    for (unsigned int body_at = 0u; (resident->retaining_frames != 0) && (body_at < 2u); body_at += 1u)
    {
        ok = ok && max_tree_cell_taken((void **)&resident->frame_code[body_at], lanes * sizeof(unsigned int), error) &&
             max_tree_cell_taken((void **)&resident->frame_values[body_at],
                                 (lanes + 2ULL) * ENGINE_RESIDUAL_LIMBS * sizeof(unsigned int), error);
    }
    if (ok == 0)
    {
        max_tree_release_resident(resident);
        return 0;
    }
    resident->voxels = voxels;
    return 1;
}

extern "C" void max_tree_resident_release(void)
{
    max_tree_release_resident(&g_max_tree_resident);
}

// an allocation's device bytes: the driver maps it in whole pages
static unsigned long long max_tree_paged(unsigned long long bytes)
{
    return (bytes + (DEVICE_POOL_PAGE_BYTES - 1ULL)) & ~(DEVICE_POOL_PAGE_BYTES - 1ULL);
}

extern "C" unsigned long long max_tree_objects_bytes(size_t voxels, size_t bodies)
{
    const size_t chunks = (voxels + MAX_TREE_CHUNK - 1u) / MAX_TREE_CHUNK;
    const size_t words = (voxels + 63u) / 64u;
    const int items = (int)voxels;
    size_t sort_bytes = 0u;
    size_t scan_bytes = 0u;
    size_t max_bytes = 0u;
    cub::DoubleBuffer<unsigned int> no_keys(NULL, NULL);
    cub::DoubleBuffer<unsigned int> no_values(NULL, NULL);
    const int sized = (cub::DeviceRadixSort::SortPairs(NULL, sort_bytes, no_keys, no_values, items) == 0) &&
                      (cub::DeviceScan::InclusiveSum(NULL, scan_bytes, (const unsigned int *)NULL, (unsigned int *)NULL,
                                                     items) == 0) &&
                      (cub::DeviceReduce::Max(NULL, max_bytes, (const int *)NULL, (int *)NULL, items) == 0);
    if ((sized == 0) || (voxels == 0u))
    {
        return 0ULL;
    }
    size_t scratch = (sort_bytes > scan_bytes) ? sort_bytes : scan_bytes;
    scratch = (max_bytes > scratch) ? max_bytes : scratch;
    const unsigned long long lanes = (unsigned long long)voxels;
    const unsigned long long words4 = lanes * sizeof(unsigned int);
    // max_tree_reserve's buffers in its order, then the bodies max_tree_grow_bodies allocates for `bodies`
    unsigned long long bytes = max_tree_paged(words4) + (4ULL * max_tree_paged(words4)) + max_tree_paged(scratch) +
                               max_tree_paged(lanes) + max_tree_paged(words4) +
                               max_tree_paged(lanes * sizeof(unsigned long long)) + max_tree_paged(words4) +
                               max_tree_paged(lanes * 3ULL) + max_tree_paged(lanes) + max_tree_paged(words4) +
                               (2ULL * max_tree_paged((lanes + 2ULL) * sizeof(int))) + (4ULL * DEVICE_POOL_PAGE_BYTES) +
                               max_tree_paged((unsigned long long)chunks * sizeof(unsigned int)) +
                               max_tree_paged((unsigned long long)words * sizeof(unsigned long long));
    const unsigned long long capacity =
        ((unsigned long long)bodies + 1ULL) + (((unsigned long long)bodies + 1ULL) / 2ULL);
    bytes += max_tree_paged(capacity * sizeof(EngineBody));
    return bytes;
}

int max_tree_grow_bodies(size_t bodies, EngineError *error)
{
    MaxTreeResident *const resident = &g_max_tree_resident;
    if ((bodies + 1u) <= resident->body_capacity)
    {
        return 1;
    }
    const size_t capacity = (bodies + 1u) + ((bodies + 1u) / 2u);
    max_tree_cell_given(resident->bodies);
    resident->bodies = NULL;
    // Explicit cast gives the address of the pointer as the place of its cell
    const int ok =
        max_tree_cell_taken((void **)&resident->bodies, (unsigned long long)capacity * sizeof(EngineBody), error);
    resident->body_capacity = (ok != 0) ? capacity : 0u;
    return ok;
}

#define MAX_TREE_STAGES 9u
static const char *const MAX_TREE_STAGE_NAMES[MAX_TREE_STAGES] = {"codes", "contract", "levels",   "label", "peak",
                                                                  "mark",  "census",   "download", "grade"};
static unsigned long long s_max_tree_stage_us[MAX_TREE_STAGES];
int g_max_tree_profile = -1;

void max_tree_stage(unsigned int stage, unsigned long long *mark)
{
    if (g_max_tree_profile <= 0)
    {
        return;
    }
    (void)platform_device_waited();
    const unsigned long long now = engine_clock_microseconds();
    s_max_tree_stage_us[stage] += now - *mark;
    *mark = now;
}

extern "C" void max_tree_profile_report(void)
{
    for (unsigned int stage = 0u; (g_max_tree_profile > 0) && (stage < MAX_TREE_STAGES); stage += 1u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    ");
        mmgr_line_put_columns(output_line, MAX_TREE_STAGE_NAMES[stage], 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, s_max_tree_stage_us[stage] / 1000ULL, 8u);
        mmgr_line_put(output_line, " ms");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}
