// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// max_tree_device.cu: the bodies of a residual on the device, their roots, peaks and census, and the grade of the codes
#include "../../engine_config.h"
#include "compute/tessera/tessera_job.h"
#include "max_tree.h"
#include "max_tree_device_internal.h"
#include "platform/platform.h"
#include "platform/platform_device.h"

#include "memoria_operor/memoria_operor.h"

// The grade of the codes

static int max_tree_grade_codes(const unsigned int *residual, unsigned int depth, unsigned int height,
                                unsigned int width, const unsigned char *coded, unsigned int *differ,
                                EngineError *error)
{
    const unsigned long long voxels = (unsigned long long)depth * height * width;
    // The scratch of the grade, temporary cells of the pool of the device, every byte 0 at the take. The call gives
    // them back last first before it returns
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, MAX_TREE_PLACE);
    void *room[7] = {EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL};
    const unsigned long long bytes[7] = {voxels,
                                         voxels * EMBED_SIZEOF(unsigned int),
                                         voxels * MAX_TREE_KEY_WORDS * EMBED_SIZEOF(unsigned long long),
                                         voxels * EMBED_SIZEOF(unsigned int),
                                         voxels * 3ULL,
                                         3ULL * EMBED_SIZEOF(unsigned int),
                                         EMBED_SIZEOF(unsigned int)};
    int ok = 1;
    for (unsigned int at = 0u; (ok != 0) && (at < 7u); at += 1u)
    {
        ok = MAX_TREE_CHECK(tessera_job_cells_room(&cells, bytes[at], &room[at]), coded, error, ENGINE_ERROR_RESOURCE);
    }
    // Explicit casts read each cell as the words that it holds
    unsigned char *const faces = (unsigned char *)room[0];
    unsigned int *const belongs = (unsigned int *)room[1];
    unsigned long long *const strongest = (unsigned long long *)room[2];
    unsigned int *const partner = (unsigned int *)room[3];
    unsigned char *const bound = (unsigned char *)room[4];
    unsigned int *const moved = (unsigned int *)room[5];
    unsigned int *const device_differ = (unsigned int *)room[6];
    ok = ok &&
         max_tree_contract(residual, depth, height, width, faces, belongs, strongest, partner, bound, moved, error);
    const unsigned int face_count = (unsigned int)(voxels * 3u);
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(max_tree_faces_differ_kernel, (face_count + MAX_TREE_BLOCK - 1u) / MAX_TREE_BLOCK,
                               MAX_TREE_BLOCK, 0u, bound, coded, face_count, device_differ);
        ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), device_differ, error);
    }
    ok = ok && MAX_TREE_CHECK(tessera_job_crossed_out(differ, device_differ, EMBED_SIZEOF(unsigned int)), differ, error,
                              ENGINE_ERROR_RESOURCE);
    ok = ok && MAX_TREE_CHECK(*differ == 0u, coded, error, ENGINE_ERROR_LOGIC);
    tessera_job_cells_given(&cells);
    return ok;
}

extern "C" long max_tree_objects(const MaxTreeObjectsRequest *request)
{
    if (g_max_tree_profile < 0)
    {
        char profile_text[PLATFORM_ENVIRONMENT_BYTES];
        g_max_tree_profile =
            (platform_environment("MAX_TREE_PROFILE", profile_text, EMBED_SIZEOF(profile_text)) != 0ULL) ? 1 : 0;
    }
    unsigned long long stage_mark = engine_clock_microseconds();
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return MAX_TREE_ERROR;
    }
    EngineError *const error = request->error;
    const unsigned int depth = request->depth;
    const unsigned int height = request->height;
    const unsigned int width = request->width;
    const embed_word voxels = (embed_word)max_tree_voxels(depth, height, width);
    const unsigned int limb_count = (request->limbs != 0u) ? request->limbs : ENGINE_RESIDUAL_LIMBS;
    const int whole = (limb_count == ENGINE_RESIDUAL_LIMBS) ? 1 : 0;
    const int valid =
        MAX_TREE_CHECK(request->device_residual != EMBED_NULL, &request->device_residual, error,
                       ENGINE_ERROR_REQUEST) &&
        MAX_TREE_CHECK((limb_count <= ENGINE_RESIDUAL_LIMBS) &&
                           ((whole != 0) || ((request->grade == 0u) && (g_max_tree_resident.retaining_frames == 0))),
                       &request->limbs, error, ENGINE_ERROR_REQUEST) &&
        MAX_TREE_CHECK((request->capacity == 0u) || (request->bodies != EMBED_NULL), &request->bodies, error,
                       ENGINE_ERROR_REQUEST) &&
        MAX_TREE_CHECK((voxels != 0u) && ((voxels * 3u) < 0xFFFFFFFFULL), &request->depth, error, ENGINE_ERROR_REQUEST);
    if (valid == 0)
    {
        return MAX_TREE_ERROR;
    }
    MaxTreeResident *const resident = &g_max_tree_resident;
    int ok = max_tree_reserve(voxels, error);
    const unsigned int count = (unsigned int)voxels;
    const unsigned int spread = (count + MAX_TREE_BLOCK - 1u) / MAX_TREE_BLOCK;
    const unsigned int chunks = (count + MAX_TREE_CHUNK - 1u) / MAX_TREE_CHUNK;
    const unsigned int chunk_spread = (chunks + MAX_TREE_BLOCK - 1u) / MAX_TREE_BLOCK;
    const unsigned int words = (count + 63u) / 64u;
    const unsigned int *const residual = request->device_residual;

    unsigned int *const keys = resident->keys[0];
    unsigned int *const order = resident->order[0];
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(max_tree_iota_kernel, spread, MAX_TREE_BLOCK, 0u, count, order);
        ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), order, error);
    }
    for (unsigned int limb = 0u; (ok != 0) && (limb < limb_count); limb += 1u)
    {
        PLATFORM_DEVICE_LAUNCH(max_tree_code_gather_kernel, spread, MAX_TREE_BLOCK, 0u, residual, limb_count, order,
                               count, limb, keys);
        ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), keys, error) &&
             MAX_TREE_STATUS_CHECK(
                 !platform_device_pairs_sorted_u32(keys, resident->keys[1], order, resident->order[1], count), keys,
                 error);
    }
    unsigned int *const flags = keys;
    unsigned int *const ranks = resident->keys[1];
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(max_tree_code_flags_kernel, spread, MAX_TREE_BLOCK, 0u, residual, limb_count, order,
                               count, flags);
        ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), flags, error) &&
             MAX_TREE_STATUS_CHECK(!platform_device_scanned(flags, ranks, count, 1), ranks, error);
    }
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(max_tree_code_scatter_kernel, spread, MAX_TREE_BLOCK, 0u, residual, limb_count, order,
                               ranks, count, resident->code);
        ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), resident->code, error);
    }
    unsigned int top = 0u;
    ok = ok && MAX_TREE_CHECK(tessera_job_crossed_out(&top, &ranks[count - 1u], EMBED_SIZEOF(unsigned int)),
                              &ranks[count - 1u], error, ENGINE_ERROR_RESOURCE);
    top += 1u;
    max_tree_stage(0u, &stage_mark);

    ok = ok && MAX_TREE_CHECK(tessera_job_cleared(resident->moved, 3ULL * EMBED_SIZEOF(unsigned int)), resident->moved,
                              error, ENGINE_ERROR_RESOURCE);
    ok = ok && max_tree_code_contract(resident->code, depth, height, width, resident->faces, resident->belongs,
                                      resident->best, resident->partner, resident->bound, resident->moved, error);
    max_tree_stage(1u, &stage_mark);
    unsigned int faces_differ = 0u;
    ok = ok && ((request->grade == 0u) ||
                max_tree_grade_codes(residual, depth, height, width, resident->bound, &faces_differ, error));
    max_tree_stage(8u, &stage_mark);

    ok = ok &&
         MAX_TREE_CHECK(tessera_job_cleared(resident->change, ((unsigned long long)top + 1ULL) * EMBED_SIZEOF(int)),
                        resident->change, error, ENGINE_ERROR_RESOURCE);
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(max_tree_code_levels_kernel, spread, MAX_TREE_BLOCK, 0u, resident->code, resident->bound,
                               depth, height, width, resident->change);
        PLATFORM_DEVICE_LAUNCH(max_tree_reverse_kernel, (top + MAX_TREE_BLOCK - 1u) / MAX_TREE_BLOCK, MAX_TREE_BLOCK,
                               0u, resident->change, top, resident->counts);
        ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), resident->counts, error);
    }
    if (ok != 0)
    {
        // the counts are never negative, and their sum is the same in the unsigned words of their bits
        ok = MAX_TREE_STATUS_CHECK(
                 !platform_device_scanned((unsigned int *)resident->counts, (unsigned int *)resident->counts, top, 1),
                 resident->counts, error) &&
             MAX_TREE_STATUS_CHECK(!platform_device_most_i32(resident->counts, resident->max, top), resident->max,
                                   error);
    }
    // the level starts at all ones, the mark of no level that the pick finds
    const unsigned int no_level = 0xFFFFFFFFu;
    ok = ok && MAX_TREE_CHECK(tessera_job_crossed_into(resident->level, &no_level, EMBED_SIZEOF(no_level)),
                              resident->level, error, ENGINE_ERROR_RESOURCE);
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(max_tree_level_pick_kernel, (top + MAX_TREE_BLOCK - 1u) / MAX_TREE_BLOCK, MAX_TREE_BLOCK,
                               0u, resident->counts, top, resident->max, resident->level);
        ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), resident->level, error);
    }
    int expected = 0;
    unsigned int level_code = 0u;
    ok = ok && MAX_TREE_CHECK(tessera_job_crossed_out(&expected, resident->max, EMBED_SIZEOF(int)) &&
                                  tessera_job_crossed_out(&level_code, resident->level, EMBED_SIZEOF(unsigned int)),
                              resident->level, error, ENGINE_ERROR_RESOURCE);
    level_code = ((top > 1u) && (level_code != 0xFFFFFFFFu)) ? level_code : 1u;
    max_tree_stage(2u, &stage_mark);

    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(max_tree_cc_start_kernel, spread, MAX_TREE_BLOCK, 0u, resident->code, count, level_code,
                               resident->ranges, resident->label);
        ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), resident->label, error);
    }
    ok = ok && max_tree_cc(resident->ranges, depth, height, width, resident->label, resident->moved, error);
    unsigned int found = 0u;
    ok = ok && MAX_TREE_CHECK(tessera_job_cleared(resident->roots, EMBED_SIZEOF(unsigned int)), resident->roots, error,
                              ENGINE_ERROR_RESOURCE);
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(max_tree_roots_kernel, spread, MAX_TREE_BLOCK, 0u, resident->ranges, resident->label,
                               count, resident->roots);
        ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), resident->roots, error);
    }
    ok = ok && MAX_TREE_CHECK(tessera_job_crossed_out(&found, resident->roots, EMBED_SIZEOF(unsigned int)),
                              resident->roots, error, ENGINE_ERROR_RESOURCE);
    max_tree_stage(3u, &stage_mark);

    ok = ok && MAX_TREE_CHECK(tessera_job_cleared(resident->best, voxels * EMBED_SIZEOF(unsigned long long)),
                              resident->best, error, ENGINE_ERROR_RESOURCE);
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(max_tree_peak_kernel, spread, MAX_TREE_BLOCK, 0u, resident->code, resident->ranges,
                               resident->label, count, resident->best);
        ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), resident->best, error);
    }
    max_tree_stage(4u, &stage_mark);

    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(max_tree_mark_kernel, chunk_spread, MAX_TREE_BLOCK, 0u, residual, limb_count,
                               resident->code, resident->ranges, resident->label, resident->best, count, 0u,
                               resident->at_chunk, EMBED_NULL, EMBED_NULL);
        ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), resident->at_chunk, error);
    }
    ok = ok && MAX_TREE_CHECK(tessera_job_crossed_out(resident->host_chunks, resident->at_chunk,
                                                      (unsigned long long)chunks * EMBED_SIZEOF(unsigned int)),
                              resident->host_chunks, error, ENGINE_ERROR_RESOURCE);
    unsigned long long bodies = 0ULL;
    for (unsigned int chunk = 0u; (ok != 0) && (chunk < chunks); chunk += 1u)
    {
        const unsigned int here = resident->host_chunks[chunk];
        resident->host_chunks[chunk] = (unsigned int)bodies;
        bodies += (unsigned long long)here;
    }
    ok = ok && max_tree_bodies_reserve((embed_word)bodies, error);
    // The kernels write the bodies into a temporary cell of the call, every byte 0 at the take. The call copies them
    // into the movable cell of the resident, and gives the cell back before it returns
    const unsigned long long body_bytes = (bodies + 1ULL) * EMBED_SIZEOF(EngineBody);
    void *body_cell = EMBED_NULL;
    ok = ok && MAX_TREE_CHECK(tessera_job_cell_taken(body_bytes, MAX_TREE_PLACE, &body_cell), &resident->bodies, error,
                              ENGINE_ERROR_RESOURCE);
    // Explicit cast reads the cell as the bodies that it holds
    EngineBody *const working = (EngineBody *)body_cell;
    ok = ok && MAX_TREE_CHECK(tessera_job_crossed_into(resident->at_chunk, resident->host_chunks,
                                                       (unsigned long long)chunks * EMBED_SIZEOF(unsigned int)),
                              resident->at_chunk, error, ENGINE_ERROR_RESOURCE);
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(max_tree_mark_kernel, chunk_spread, MAX_TREE_BLOCK, 0u, residual, limb_count,
                               resident->code, resident->ranges, resident->label, resident->best, count, 1u,
                               resident->at_chunk, resident->partner, working);
        ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), working, error);
    }
    max_tree_stage(5u, &stage_mark);
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(max_tree_object_census_kernel, spread, MAX_TREE_BLOCK, 0u, resident->ranges,
                               resident->label, resident->best, resident->partner, depth, height, width, working,
                               resident->belongs);
        if (request->positive_words != EMBED_NULL)
        {
            PLATFORM_DEVICE_LAUNCH(max_tree_pack_kernel, (words + MAX_TREE_BLOCK - 1u) / MAX_TREE_BLOCK, MAX_TREE_BLOCK,
                                   0u, residual, limb_count, count, words, resident->packed);
        }
        ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), working, error);
    }
    ok = ok && MAX_TREE_CHECK(tessera_job_movable_copied_in(resident->bodies, working, body_bytes), &resident->bodies,
                              error, ENGINE_ERROR_RESOURCE);
    max_tree_stage(6u, &stage_mark);
    ok = ok && MAX_TREE_CHECK(((long long)found == (long long)expected) && ((unsigned long long)found == bodies),
                              resident->roots, error, ENGINE_ERROR_LOGIC);
    ok = ok && MAX_TREE_CHECK((request->bodies == EMBED_NULL) || (bodies <= (unsigned long long)request->capacity),
                              &request->capacity, error, ENGINE_ERROR_REQUEST);
    ok = ok && ((request->labels == EMBED_NULL) ||
                MAX_TREE_CHECK(
                    tessera_job_crossed_out(request->labels, resident->belongs, voxels * EMBED_SIZEOF(unsigned int)),
                    request->labels, error, ENGINE_ERROR_RESOURCE));
    ok = ok && ((request->positive_words == EMBED_NULL) ||
                MAX_TREE_CHECK(tessera_job_crossed_out(request->positive_words, resident->packed,
                                                       (unsigned long long)words * EMBED_SIZEOF(unsigned long long)),
                               request->positive_words, error, ENGINE_ERROR_RESOURCE));
    ok = ok && ((request->bodies == EMBED_NULL) || (bodies == 0ULL) ||
                MAX_TREE_CHECK(tessera_job_crossed_out(request->bodies, working, bodies * EMBED_SIZEOF(EngineBody)),
                               request->bodies, error, ENGINE_ERROR_RESOURCE));
    if (body_cell != EMBED_NULL)
    {
        tessera_job_given(body_cell, MAX_TREE_PLACE);
    }
    max_tree_stage(7u, &stage_mark);
    const unsigned int frame_place = resident->frame_current ^ 1u;
    if ((ok != 0) && (resident->retaining_frames != 0))
    {
        resident->frame_ready[frame_place] = 0u;
        ok = MAX_TREE_CHECK(tessera_job_copied(resident->frame_code[frame_place], resident->code,
                                               voxels * EMBED_SIZEOF(unsigned int)) &&
                                tessera_job_cleared(resident->frame_values[frame_place],
                                                    ((unsigned long long)top + 1ULL) * ENGINE_RESIDUAL_LIMBS *
                                                        EMBED_SIZEOF(unsigned int)),
                            resident->frame_code[frame_place], error, ENGINE_ERROR_RESOURCE);
    }
    if ((ok != 0) && (resident->retaining_frames != 0))
    {
        PLATFORM_DEVICE_LAUNCH(max_tree_code_values_kernel, spread, MAX_TREE_BLOCK, 0u, residual, order, flags,
                               resident->code, count, resident->frame_values[frame_place]);
        ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), resident->frame_values[frame_place], error);
        resident->frame_top[frame_place] = top;
        resident->frame_ready[frame_place] = (unsigned int)ok;
        resident->frame_current = frame_place;
    }
    if (request->level_code != EMBED_NULL)
    {
        *request->level_code = level_code;
    }
    if (request->faces_differ != EMBED_NULL)
    {
        *request->faces_differ = faces_differ;
    }
    if (request->proof_count != EMBED_NULL)
    {
        *request->proof_count = (unsigned int)(ok != 0);
    }
    if (ok == 0)
    {
        max_tree_release_resident(resident);
        return MAX_TREE_ERROR;
    }
    resident->last_bodies = (embed_word)bodies;
    resident->top = top;
    resident->threshold = level_code;
    resident->last_depth = depth;
    resident->last_height = height;
    resident->last_width = width;
    return (long)bodies;
}

// Roots, peaks, census, packing and retention

int max_tree_cc(const unsigned char *ranges, unsigned int depth, unsigned int height, unsigned int width,
                unsigned int *parent, unsigned int *moved, EngineError *error)
{
    // Explicit casts give the addresses of the arguments of the kernel as its argument list
    return MAX_TREE_CHECK(platform_device_job_ran(MAX_TREE_BLOCK,
                                                  [&](unsigned int blocks) {
                                                      PLATFORM_DEVICE_LAUNCH(max_tree_cc_job_kernel, blocks,
                                                                             MAX_TREE_BLOCK, 0u, ranges, depth, height,
                                                                             width, parent, moved);
                                                  }),
                          parent, error, ENGINE_ERROR_RESOURCE);
}

PLATFORM_DEVICE_KERNEL(max_tree_roots_kernel, const unsigned char *ranges, const unsigned int *label,
                       unsigned int voxels, unsigned int *roots)
#if defined(__CUDACC__)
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
#endif

PLATFORM_DEVICE_KERNEL(max_tree_peak_kernel, const unsigned int *code, const unsigned char *ranges,
                       const unsigned int *label, unsigned int voxels, unsigned long long *best)
#if defined(__CUDACC__)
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
#endif

PLATFORM_DEVICE_KERNEL(max_tree_mark_kernel, const unsigned int *residual, unsigned int limb_count,
                       const unsigned int *code, const unsigned char *ranges, const unsigned int *label,
                       const unsigned long long *best, unsigned int voxels, unsigned int writing,
                       unsigned int *at_chunk, unsigned int *body_of, EngineBody *bodies)
#if defined(__CUDACC__)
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
                body->level[limb] = (limb < limb_count) ? residual[((embed_word)voxel * limb_count) + limb] : 0u;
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
#endif

PLATFORM_DEVICE_KERNEL(max_tree_object_census_kernel, const unsigned char *ranges, const unsigned int *label,
                       const unsigned long long *best, const unsigned int *body_of, unsigned int depth,
                       unsigned int height, unsigned int width, EngineBody *bodies, unsigned int *labels)
#if defined(__CUDACC__)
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
#endif

PLATFORM_DEVICE_KERNEL(max_tree_pack_kernel, const unsigned int *residual, unsigned int limb_count, unsigned int voxels,
                       unsigned int words, unsigned long long *packed)
#if defined(__CUDACC__)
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
#endif

PLATFORM_DEVICE_KERNEL(max_tree_code_values_kernel, const unsigned int *residual, const unsigned int *order,
                       const unsigned int *flags, const unsigned int *code, unsigned int voxels, unsigned int *values)
#if defined(__CUDACC__)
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
        values[((embed_word)code[voxel] * ENGINE_RESIDUAL_LIMBS) + limb] =
            residual[((embed_word)voxel * ENGINE_RESIDUAL_LIMBS) + limb];
    }
}
#endif
