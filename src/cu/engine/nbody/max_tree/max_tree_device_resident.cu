// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// max_tree_device_resident.cu: the cells of the device that the max tree holds between its calls, their bytes, and the
// profile of the stages
#include "compute/tessera/tessera_job.h"
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "../../engine_config.h"
#include "max_tree.h"
#include "max_tree_device_internal.h"

#include "memoria_operor/memoria_operor.h"

MaxTreeResident g_max_tree_resident;

int g_max_tree_profile = -1;

static int max_tree_cell_taken(void **cell, unsigned long long bytes, EngineError *error)
{
    *cell = EMBED_NULL;
    return MAX_TREE_CHECK(tessera_job_persistent_taken(bytes, MAX_TREE_PLACE, cell), cell, error,
                          ENGINE_ERROR_RESOURCE);
}

static void max_tree_cell_given(void *cell)
{
    tessera_job_given(cell, MAX_TREE_PLACE);
}

void max_tree_release_resident(MaxTreeResident *resident)
{
    // the cells go back newest first, and max_tree_cell_given passes over an EMBED_NULL cell
    for (unsigned int body_at = 2u; body_at > 0u; body_at -= 1u)
    {
        max_tree_cell_given(resident->frame_values[body_at - 1u]);
        max_tree_cell_given(resident->frame_code[body_at - 1u]);
    }
    tessera_job_movable_given(resident->bodies, MAX_TREE_PLACE);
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
    max_tree_cell_given(resident->keys[1]);
    max_tree_cell_given(resident->keys[0]);
    max_tree_cell_given(resident->order[1]);
    max_tree_cell_given(resident->order[0]);
    max_tree_cell_given(resident->code);
    const int retaining = resident->retaining_frames;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = resident, .bytes = EMBED_SIZEOF(*resident), .val = 0);
    resident->retaining_frames = retaining;
}

int max_tree_reserve(embed_word voxels, EngineError *error)
{
    MaxTreeResident *const resident = &g_max_tree_resident;
    if ((voxels != 0u) && (voxels <= resident->voxel_capacity))
    {
        resident->voxels = voxels;
        return 1;
    }
    // cells that contain fewer voxels refuse the call, and the call takes nothing again
    if (!MAX_TREE_CHECK(resident->voxel_capacity == 0u, &resident->voxel_capacity, error, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }
    const embed_word chunks = (voxels + MAX_TREE_CHUNK - 1u) / MAX_TREE_CHUNK;
    const embed_word words = (voxels + 63u) / 64u;
    int ok = 1;
    // Each buffer is a persistent cell of the pool of the device that the call takes once. The max tree holds it across
    // calls of the same voxels or fewer. Explicit casts give the address of each pointer as the place of its cell
    const unsigned long long lanes = (unsigned long long)voxels;
    ok = ok && max_tree_cell_taken((void **)&resident->code, lanes * EMBED_SIZEOF(unsigned int), error) &&
         max_tree_cell_taken((void **)&resident->order[0], lanes * EMBED_SIZEOF(unsigned int), error) &&
         max_tree_cell_taken((void **)&resident->order[1], lanes * EMBED_SIZEOF(unsigned int), error) &&
         max_tree_cell_taken((void **)&resident->keys[0], lanes * EMBED_SIZEOF(unsigned int), error) &&
         max_tree_cell_taken((void **)&resident->keys[1], lanes * EMBED_SIZEOF(unsigned int), error) &&
         max_tree_cell_taken((void **)&resident->faces, lanes, error) &&
         max_tree_cell_taken((void **)&resident->belongs, lanes * EMBED_SIZEOF(unsigned int), error) &&
         max_tree_cell_taken((void **)&resident->best, lanes * EMBED_SIZEOF(unsigned long long), error) &&
         max_tree_cell_taken((void **)&resident->partner, lanes * EMBED_SIZEOF(unsigned int), error) &&
         max_tree_cell_taken((void **)&resident->bound, lanes * 3ULL, error) &&
         max_tree_cell_taken((void **)&resident->ranges, lanes, error) &&
         max_tree_cell_taken((void **)&resident->label, lanes * EMBED_SIZEOF(unsigned int), error) &&
         max_tree_cell_taken((void **)&resident->change, (lanes + 2ULL) * EMBED_SIZEOF(int), error) &&
         max_tree_cell_taken((void **)&resident->counts, (lanes + 2ULL) * EMBED_SIZEOF(int), error) &&
         max_tree_cell_taken((void **)&resident->max, EMBED_SIZEOF(int), error) &&
         max_tree_cell_taken((void **)&resident->level, EMBED_SIZEOF(unsigned int), error) &&
         max_tree_cell_taken((void **)&resident->moved, 3ULL * EMBED_SIZEOF(unsigned int), error) &&
         max_tree_cell_taken((void **)&resident->roots, EMBED_SIZEOF(unsigned int), error) &&
         max_tree_cell_taken((void **)&resident->at_chunk, (unsigned long long)chunks * EMBED_SIZEOF(unsigned int),
                             error);
    // The host chunks last as long as the resident, past every call until its release. No call below the caller holds
    // that life: the persistent tier
    resident->host_chunks = (unsigned int *)platform_cell_taken(
        chunks * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    ok = ok &&
         MAX_TREE_CHECK(resident->host_chunks != EMBED_NULL, &resident->host_chunks, error, ENGINE_ERROR_RESOURCE) &&
         max_tree_cell_taken((void **)&resident->packed, (unsigned long long)words * EMBED_SIZEOF(unsigned long long),
                             error);
    for (unsigned int body_at = 0u; (resident->retaining_frames != 0) && (body_at < 2u); body_at += 1u)
    {
        ok = ok &&
             max_tree_cell_taken((void **)&resident->frame_code[body_at], lanes * EMBED_SIZEOF(unsigned int), error) &&
             max_tree_cell_taken((void **)&resident->frame_values[body_at],
                                 (lanes + 2ULL) * ENGINE_RESIDUAL_LIMBS * EMBED_SIZEOF(unsigned int), error);
    }
    if (ok == 0)
    {
        max_tree_release_resident(resident);
        return 0;
    }
    resident->voxels = voxels;
    resident->voxel_capacity = voxels;
    return 1;
}

extern "C" void max_tree_resident_release(void)
{
    max_tree_release_resident(&g_max_tree_resident);
}

// a cell's bytes in the device pool, with its header and its owner word
static unsigned long long max_tree_cell_bytes(unsigned long long bytes)
{
    return platform_cell_bytes(bytes);
}

extern "C" unsigned long long max_tree_objects_bytes(embed_word voxels, embed_word bodies)
{
    const embed_word chunks = (voxels + MAX_TREE_CHUNK - 1u) / MAX_TREE_CHUNK;
    const embed_word words = (voxels + 63u) / 64u;
    if (voxels == 0u)
    {
        return 0ULL;
    }
    // the temporary cells of the radix sort of the platform, or of its maximum, the larger of the two. Neither runs
    // while the other holds its cells
    const unsigned long long sorted = platform_device_sorted_bytes((unsigned long long)voxels);
    const unsigned long long most = platform_device_most_bytes((unsigned long long)voxels);
    const unsigned long long scratch = (sorted > most) ? sorted : most;
    const unsigned long long lanes = (unsigned long long)voxels;
    const unsigned long long words4 = lanes * EMBED_SIZEOF(unsigned int);
    // max_tree_reserve's buffers in its order, then the bodies max_tree_bodies_reserve takes for `bodies`
    unsigned long long bytes =
        max_tree_cell_bytes(words4) + (4ULL * max_tree_cell_bytes(words4)) + scratch + max_tree_cell_bytes(lanes) +
        max_tree_cell_bytes(words4) + max_tree_cell_bytes(lanes * EMBED_SIZEOF(unsigned long long)) +
        max_tree_cell_bytes(words4) + max_tree_cell_bytes(lanes * 3ULL) + max_tree_cell_bytes(lanes) +
        max_tree_cell_bytes(words4) + (2ULL * max_tree_cell_bytes((lanes + 2ULL) * EMBED_SIZEOF(int))) +
        max_tree_cell_bytes(EMBED_SIZEOF(int)) + max_tree_cell_bytes(EMBED_SIZEOF(unsigned int)) +
        max_tree_cell_bytes(3ULL * EMBED_SIZEOF(unsigned int)) + max_tree_cell_bytes(EMBED_SIZEOF(unsigned int)) +
        max_tree_cell_bytes((unsigned long long)chunks * EMBED_SIZEOF(unsigned int)) +
        max_tree_cell_bytes((unsigned long long)words * EMBED_SIZEOF(unsigned long long));
    // the movable cell of the bodies, and the cell of a call that holds a copy of them
    bytes += 2ULL * max_tree_cell_bytes(((unsigned long long)bodies + 1ULL) * EMBED_SIZEOF(EngineBody));
    return bytes;
}

extern "C" int max_tree_objects_reserve(embed_word voxels, embed_word bodies, EngineError *error)
{
    return max_tree_reserve(voxels, error) && max_tree_bodies_reserve(bodies, error);
}

int max_tree_bodies_reserve(embed_word bodies, EngineError *error)
{
    MaxTreeResident *const resident = &g_max_tree_resident;
    if ((bodies + 1u) <= resident->body_capacity)
    {
        return 1;
    }
    // The movable cell grows to `bodies` and one more. A grade writes every body again, and so the growth keeps no
    // byte of the cell
    const embed_word capacity = bodies + 1u;
    const int ok = MAX_TREE_CHECK(tessera_job_movable_grown(&resident->bodies, 0ULL,
                                                            (unsigned long long)capacity * EMBED_SIZEOF(EngineBody),
                                                            MAX_TREE_PLACE),
                                  &resident->body_capacity, error, ENGINE_ERROR_RESOURCE);
    resident->body_capacity = (ok != 0) ? capacity : resident->body_capacity;
    return ok;
}

#define MAX_TREE_STAGES 9u
static const char *const MAX_TREE_STAGE_NAMES[MAX_TREE_STAGES] = {"codes", "contract", "levels",   "label", "peak",
                                                                  "mark",  "census",   "download", "grade"};
static unsigned long long s_max_tree_stage_us[MAX_TREE_STAGES];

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

extern "C" int max_tree_retain_frames(void)
{
    MaxTreeResident *const resident = &g_max_tree_resident;
    if (resident->retaining_frames == 0)
    {
        resident->retaining_frames = 1;
        max_tree_release_resident(resident);
    }
    return 1;
}
