// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// max_tree_device.cu: the overlap step
#include "../../../../../includes/compute/tessera/tessera_job.h"
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/platform/platform_device.h"
#include "../../engine_config.h"
#include "max_tree.h"
#include "max_tree_device_internal.h"

#include "memoria_operor/memoria_operor.h"

// The components of the range, each voxel in it pointed at the root of its component in `parent`. One cooperative
// launch runs the rounds and decides on the device when they end. `moved` is one word of the device for the mark of a
// round. 1, or 0 with the error set
static int max_tree_cc(const unsigned char *ranges, unsigned int depth, unsigned int height, unsigned int width,
                       unsigned int *parent, unsigned int *moved, EngineError *error);

// A persistent cell of `bytes` of the pool of the device, every byte 0, in `*cell`. The max tree holds it until it
// gives it back with max_tree_cell_given. 1, or 0 with the error set where the pool cannot meet the bytes
static int max_tree_cell_taken(void **cell, unsigned long long bytes, EngineError *error);

// a cell given back to the pool of the device. Nothing goes back where the cell is EMBED_NULL
static void max_tree_cell_given(void *cell);

static void max_tree_release_resident(MaxTreeResident *resident);

static int max_tree_reserve(embed_word voxels, EngineError *error);

static int max_tree_bodies_reserve(embed_word bodies, EngineError *error);

static void max_tree_stage(unsigned int stage, unsigned long long *mark);

static MaxTreeResident s_max_tree_resident;

static int s_max_tree_profile = -1;

static int max_tree_overlap_step(MaxTreeOverlap *overlap, unsigned int origin, unsigned int level,
                                 MaxTreeOverlapStep *step, MaxTreeOverlapProbe *probes, unsigned char *links_present)
{
    const MaxTreeResident *const resident = &s_max_tree_resident;
    EngineError *const error = overlap->error;
    const unsigned int count = overlap->depth * overlap->height * overlap->width;
    const unsigned int spread = (count + MAX_TREE_BLOCK - 1u) / MAX_TREE_BLOCK;
    const unsigned int origin_place = overlap->frame_place[origin];
    if (!MAX_TREE_CHECK((level != 0u) && (level <= resident->frame_top[origin_place]), step, error,
                        ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    const unsigned int *const value = &resident->frame_values[origin_place][(embed_word)level * ENGINE_RESIDUAL_LIMBS];
    unsigned int thresholds[2] = {0u, 0u};
    int ok = 1;
    for (unsigned int frame = 0u; (ok != 0) && (frame < 2u); frame += 1u)
    {
        const unsigned int place = overlap->frame_place[frame];
        const unsigned int top = resident->frame_top[place];
        thresholds[frame] = top + 1u;
        ok = MAX_TREE_CHECK(
            tessera_job_crossed_into(&overlap->thresholds[frame], &thresholds[frame], EMBED_SIZEOF(unsigned int)),
            &overlap->thresholds[frame], error, ENGINE_ERROR_RESOURCE);
        if (ok != 0)
        {
            PLATFORM_DEVICE_LAUNCH(max_tree_overlap_threshold_kernel, (top + MAX_TREE_BLOCK - 1u) / MAX_TREE_BLOCK,
                                   MAX_TREE_BLOCK, 0u, resident->frame_values[place], top, value,
                                   &overlap->thresholds[frame]);
            ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), &overlap->thresholds[frame], error);
        }
    }
    ok = ok && MAX_TREE_CHECK(
                   tessera_job_crossed_out(thresholds, overlap->thresholds, 2ULL * EMBED_SIZEOF(unsigned int)) &&
                       tessera_job_cleared(overlap->tallies, MAX_TREE_OVERLAP_TALLIES * EMBED_SIZEOF(unsigned int)),
                   overlap->tallies, error, ENGINE_ERROR_RESOURCE);
    for (unsigned int frame = 0u; (ok != 0) && (frame < 2u); frame += 1u)
    {
        PLATFORM_DEVICE_LAUNCH(max_tree_cc_start_kernel, spread, MAX_TREE_BLOCK, 0u,
                               resident->frame_code[overlap->frame_place[frame]], count, thresholds[frame],
                               overlap->ranges[frame], overlap->label[frame]);
        ok =
            MAX_TREE_STATUS_CHECK(!platform_device_waited(), overlap->label[frame], error) &&
            max_tree_cc(overlap->ranges[frame], overlap->depth, overlap->height, overlap->width, overlap->label[frame],
                        overlap->moved, error) &&
            MAX_TREE_CHECK(
                tessera_job_cleared(overlap->partners[frame], (unsigned long long)count * EMBED_SIZEOF(unsigned int)) &&
                    tessera_job_cleared(overlap->backs[frame], (unsigned long long)count * EMBED_SIZEOF(unsigned int)),
                overlap->partners[frame], error, ENGINE_ERROR_RESOURCE);
        if (ok != 0)
        {
            PLATFORM_DEVICE_LAUNCH(max_tree_roots_kernel, spread, MAX_TREE_BLOCK, 0u, overlap->ranges[frame],
                                   overlap->label[frame], count, &overlap->tallies[frame]);
            ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), &overlap->tallies[frame], error);
        }
    }
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(max_tree_overlap_pairs_kernel, spread, MAX_TREE_BLOCK, 0u, overlap->ranges[0],
                               overlap->label[0], overlap->ranges[1], overlap->label[1], overlap->depth,
                               overlap->height, overlap->width, overlap->lag[0], overlap->lag[1], overlap->lag[2],
                               overlap->pairs[1]);
        // the sort ends at pairs[1], through pairs[0]
        ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), overlap->pairs[1], error) &&
             MAX_TREE_STATUS_CHECK(!platform_device_keys_sorted_u64(overlap->pairs[1], overlap->pairs[0], count),
                                   overlap->pairs[1], error);
    }
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(max_tree_overlap_partners_kernel, spread, MAX_TREE_BLOCK, 0u, overlap->pairs[1], count,
                               overlap->partners[0], overlap->partners[1]);
        for (unsigned int frame = 0u; frame < 2u; frame += 1u)
        {
            PLATFORM_DEVICE_LAUNCH(max_tree_overlap_one_kernel, spread, MAX_TREE_BLOCK, 0u, overlap->ranges[frame],
                                   overlap->label[frame], overlap->partners[frame], count,
                                   &overlap->tallies[2u + frame]);
        }
        PLATFORM_DEVICE_LAUNCH(max_tree_overlap_backs_kernel, spread, MAX_TREE_BLOCK, 0u, overlap->pairs[1], count,
                               overlap->partners[0], overlap->partners[1], overlap->backs[0], overlap->backs[1]);
        for (unsigned int frame = 0u; frame < 2u; frame += 1u)
        {
            PLATFORM_DEVICE_LAUNCH(max_tree_overlap_census_kernel, spread, MAX_TREE_BLOCK, 0u, overlap->ranges[frame],
                                   overlap->label[frame], overlap->partners[frame], overlap->backs[frame], count,
                                   &overlap->tallies[4u + (3u * frame)]);
        }
        for (unsigned int frame = 0u; frame < 2u; frame += 1u)
        {
            if (overlap->probe_counts[frame] != 0u)
            {
                PLATFORM_DEVICE_LAUNCH(max_tree_overlap_probe_kernel,
                                       (overlap->probe_counts[frame] + MAX_TREE_BLOCK - 1u) / MAX_TREE_BLOCK,
                                       MAX_TREE_BLOCK, 0u, overlap->probe_voxels[frame], overlap->probe_counts[frame],
                                       overlap->ranges[frame], overlap->label[frame], overlap->partners[frame],
                                       overlap->backs[frame], overlap->probes[frame]);
            }
        }
        if (overlap->link_count != 0u)
        {
            PLATFORM_DEVICE_LAUNCH(max_tree_overlap_link_kernel,
                                   (overlap->link_count + MAX_TREE_BLOCK - 1u) / MAX_TREE_BLOCK, MAX_TREE_BLOCK, 0u,
                                   overlap->probe_links, overlap->link_count, overlap->probes[0], overlap->probes[1],
                                   overlap->pairs[1], count, overlap->links_present);
        }
        ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), overlap->tallies, error);
    }
    unsigned int tallies[MAX_TREE_OVERLAP_TALLIES] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
    ok = ok && MAX_TREE_CHECK(tessera_job_crossed_out(probes, overlap->probes[0],
                                                      (unsigned long long)overlap->probe_counts[0] *
                                                          EMBED_SIZEOF(MaxTreeOverlapProbe)) &&
                                  tessera_job_crossed_out(&probes[overlap->probe_counts[0]], overlap->probes[1],
                                                          (unsigned long long)overlap->probe_counts[1] *
                                                              EMBED_SIZEOF(MaxTreeOverlapProbe)) &&
                                  tessera_job_crossed_out(links_present, overlap->links_present, overlap->link_count) &&
                                  tessera_job_crossed_out(tallies, overlap->tallies,
                                                          MAX_TREE_OVERLAP_TALLIES * EMBED_SIZEOF(unsigned int)),
                              overlap->tallies, error, ENGINE_ERROR_RESOURCE);
    step->origin = origin;
    step->level = level;
    step->earlier_code = thresholds[0];
    step->later_code = thresholds[1];
    step->earlier_components = tallies[0];
    step->later_components = tallies[1];
    step->earlier_one = tallies[2];
    step->later_one = tallies[3];
    step->earlier_unpaired = tallies[4];
    step->earlier_mutual = tallies[5];
    step->earlier_forked = tallies[6];
    step->later_unpaired = tallies[7];
    step->later_mutual = tallies[8];
    step->later_forked = tallies[9];
    return ok;
}

extern "C" long max_tree_overlap(const MaxTreeOverlapRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return MAX_TREE_ERROR;
    }
    EngineError *const error = request->error;
    const MaxTreeResident *const resident = &s_max_tree_resident;
    int valid =
        MAX_TREE_CHECK((request->step_count != EMBED_NULL) && (request->steps != EMBED_NULL), request, error,
                       ENGINE_ERROR_REQUEST) &&
        MAX_TREE_CHECK((resident->retaining_frames != 0) && (resident->frame_ready[0] != 0u) &&
                           (resident->frame_ready[1] != 0u) && (resident->last_depth != 0u),
                       resident, error, ENGINE_ERROR_REQUEST) &&
        MAX_TREE_CHECK((request->earlier_level_count == 0u) || (request->earlier_levels != EMBED_NULL),
                       &request->earlier_levels, error, ENGINE_ERROR_REQUEST) &&
        MAX_TREE_CHECK((request->later_level_count == 0u) || (request->later_levels != EMBED_NULL),
                       &request->later_levels, error, ENGINE_ERROR_REQUEST) &&
        MAX_TREE_CHECK((request->probe_counts[0] == 0u) || (request->probe_voxels[0] != EMBED_NULL),
                       &request->probe_voxels[0], error, ENGINE_ERROR_REQUEST) &&
        MAX_TREE_CHECK((request->probe_counts[1] == 0u) || (request->probe_voxels[1] != EMBED_NULL),
                       &request->probe_voxels[1], error, ENGINE_ERROR_REQUEST) &&
        MAX_TREE_CHECK(((request->probe_counts[0] + request->probe_counts[1]) == 0u) || (request->probes != EMBED_NULL),
                       &request->probes, error, ENGINE_ERROR_REQUEST) &&
        MAX_TREE_CHECK((request->link_count == 0u) ||
                           ((request->probe_links != EMBED_NULL) && (request->links_present != EMBED_NULL)),
                       &request->probe_links, error, ENGINE_ERROR_REQUEST) &&
        MAX_TREE_CHECK((request->earlier_level_count + request->later_level_count) <= request->step_capacity,
                       &request->step_capacity, error, ENGINE_ERROR_REQUEST);
    const embed_word voxels = resident->voxels;
    for (unsigned int frame = 0u; (valid != 0) && (frame < 2u); frame += 1u)
    {
        for (unsigned int probe = 0u; (valid != 0) && (probe < request->probe_counts[frame]); probe += 1u)
        {
            valid = MAX_TREE_CHECK(request->probe_voxels[frame][probe] < voxels, &request->probe_voxels[frame][probe],
                                   error, ENGINE_ERROR_REQUEST);
        }
    }
    for (unsigned int link = 0u; (valid != 0) && (link < request->link_count); link += 1u)
    {
        valid = MAX_TREE_CHECK((request->probe_links[2u * link] < request->probe_counts[0]) &&
                                   (request->probe_links[(2u * link) + 1u] < request->probe_counts[1]),
                               &request->probe_links[2u * link], error, ENGINE_ERROR_REQUEST);
    }
    if (valid == 0)
    {
        return MAX_TREE_ERROR;
    }
    MaxTreeOverlap overlap;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &overlap, .bytes = EMBED_SIZEOF(overlap), .val = 0);
    overlap.depth = resident->last_depth;
    overlap.height = resident->last_height;
    overlap.width = resident->last_width;
    overlap.frame_place[0] = resident->frame_current ^ 1u;
    overlap.frame_place[1] = resident->frame_current;
    overlap.link_count = request->link_count;
    overlap.error = error;
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        overlap.lag[axis] = request->lag[axis];
    }
    // Every buffer of the overlap is a temporary cell of the pool of the device, every byte 0 at the take. The call
    // gives them back last first before it returns
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, MAX_TREE_PLACE);
    void *cell = EMBED_NULL;
    int ok = 1;
    for (unsigned int frame = 0u; frame < 2u; frame += 1u)
    {
        const unsigned long long probes = request->probe_counts[frame];
        overlap.probe_counts[frame] = request->probe_counts[frame];
        ok = ok && MAX_TREE_CHECK(tessera_job_cells_in(&cells, request->probe_voxels[frame],
                                                       probes * EMBED_SIZEOF(unsigned int), &cell),
                                  &request->probe_voxels[frame], error, ENGINE_ERROR_RESOURCE);
        // Explicit casts read each cell as the words that it holds
        overlap.probe_voxels[frame] = (const unsigned int *)cell;
        ok = ok && MAX_TREE_CHECK(tessera_job_cells_room(&cells, probes * EMBED_SIZEOF(MaxTreeOverlapProbe), &cell),
                                  &request->probes, error, ENGINE_ERROR_RESOURCE);
        overlap.probes[frame] = (MaxTreeOverlapProbe *)cell;
    }
    const unsigned long long link_words = (unsigned long long)request->link_count * 2ULL;
    ok = ok && MAX_TREE_CHECK(
                   tessera_job_cells_in(&cells, request->probe_links, link_words * EMBED_SIZEOF(unsigned int), &cell),
                   &request->probe_links, error, ENGINE_ERROR_RESOURCE);
    overlap.probe_links = (const unsigned int *)cell;
    ok = ok && MAX_TREE_CHECK(tessera_job_cells_room(&cells, request->link_count, &cell), &request->links_present,
                              error, ENGINE_ERROR_RESOURCE);
    overlap.links_present = (unsigned char *)cell;
    ok = ok && MAX_TREE_CHECK(tessera_job_cells_room(&cells, 2ULL * EMBED_SIZEOF(unsigned int), &cell), request, error,
                              ENGINE_ERROR_RESOURCE);
    overlap.thresholds = (unsigned int *)cell;
    ok = ok &&
         MAX_TREE_CHECK(tessera_job_cells_room(&cells, MAX_TREE_OVERLAP_TALLIES * EMBED_SIZEOF(unsigned int), &cell),
                        request, error, ENGINE_ERROR_RESOURCE);
    overlap.tallies = (unsigned int *)cell;
    ok = ok && MAX_TREE_CHECK(tessera_job_cells_room(&cells, 3ULL * EMBED_SIZEOF(unsigned int), &cell), request, error,
                              ENGINE_ERROR_RESOURCE);
    overlap.moved = (unsigned int *)cell;
    const unsigned long long lanes = (unsigned long long)voxels;
    for (unsigned int frame = 0u; frame < 2u; frame += 1u)
    {
        ok = ok && MAX_TREE_CHECK(tessera_job_cells_room(&cells, lanes, &cell), request, error, ENGINE_ERROR_RESOURCE);
        overlap.ranges[frame] = (unsigned char *)cell;
        ok = ok && MAX_TREE_CHECK(tessera_job_cells_room(&cells, lanes * EMBED_SIZEOF(unsigned int), &cell), request,
                                  error, ENGINE_ERROR_RESOURCE);
        overlap.label[frame] = (unsigned int *)cell;
        ok = ok && MAX_TREE_CHECK(tessera_job_cells_room(&cells, lanes * EMBED_SIZEOF(unsigned int), &cell), request,
                                  error, ENGINE_ERROR_RESOURCE);
        overlap.partners[frame] = (unsigned int *)cell;
        ok = ok && MAX_TREE_CHECK(tessera_job_cells_room(&cells, lanes * EMBED_SIZEOF(unsigned int), &cell), request,
                                  error, ENGINE_ERROR_RESOURCE);
        overlap.backs[frame] = (unsigned int *)cell;
        ok = ok && MAX_TREE_CHECK(tessera_job_cells_room(&cells, lanes * EMBED_SIZEOF(unsigned long long), &cell),
                                  request, error, ENGINE_ERROR_RESOURCE);
        overlap.pairs[frame] = (unsigned long long *)cell;
    }
    const embed_word probes_a_step = (embed_word)request->probe_counts[0] + request->probe_counts[1];
    unsigned int written = 0u;
    for (unsigned int taken = 0u; (ok != 0) && (taken < request->earlier_level_count); taken += 1u)
    {
        ok = max_tree_overlap_step(&overlap, 0u, request->earlier_levels[taken], &request->steps[written],
                                   &request->probes[written * probes_a_step],
                                   &request->links_present[(embed_word)written * request->link_count]);
        written += 1u;
    }
    for (unsigned int taken = 0u; (ok != 0) && (taken < request->later_level_count); taken += 1u)
    {
        ok = max_tree_overlap_step(&overlap, 1u, request->later_levels[taken], &request->steps[written],
                                   &request->probes[written * probes_a_step],
                                   &request->links_present[(embed_word)written * request->link_count]);
        written += 1u;
    }
    tessera_job_cells_given(&cells);
    if (ok == 0)
    {
        return MAX_TREE_ERROR;
    }
    *request->step_count = written;
    return 0L;
}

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
    if (s_max_tree_profile < 0)
    {
        char profile_text[PLATFORM_ENVIRONMENT_BYTES];
        s_max_tree_profile =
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
    const embed_word voxels = (embed_word)depth * height * width;
    const unsigned int limb_count = (request->limbs != 0u) ? request->limbs : ENGINE_RESIDUAL_LIMBS;
    const int whole = (limb_count == ENGINE_RESIDUAL_LIMBS) ? 1 : 0;
    const int valid =
        MAX_TREE_CHECK(request->device_residual != EMBED_NULL, &request->device_residual, error,
                       ENGINE_ERROR_REQUEST) &&
        MAX_TREE_CHECK((limb_count <= ENGINE_RESIDUAL_LIMBS) &&
                           ((whole != 0) || ((request->grade == 0u) && (s_max_tree_resident.retaining_frames == 0))),
                       &request->limbs, error, ENGINE_ERROR_REQUEST) &&
        MAX_TREE_CHECK((request->capacity == 0u) || (request->bodies != EMBED_NULL), &request->bodies, error,
                       ENGINE_ERROR_REQUEST) &&
        MAX_TREE_CHECK((voxels != 0u) && ((voxels * 3u) < 0xFFFFFFFFULL), &request->depth, error, ENGINE_ERROR_REQUEST);
    if (valid == 0)
    {
        return MAX_TREE_ERROR;
    }
    MaxTreeResident *const resident = &s_max_tree_resident;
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

static int max_tree_cc(const unsigned char *ranges, unsigned int depth, unsigned int height, unsigned int width,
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

static void max_tree_release_resident(MaxTreeResident *resident)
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

static int max_tree_reserve(embed_word voxels, EngineError *error)
{
    MaxTreeResident *const resident = &s_max_tree_resident;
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
    max_tree_release_resident(&s_max_tree_resident);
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

static int max_tree_bodies_reserve(embed_word bodies, EngineError *error)
{
    MaxTreeResident *const resident = &s_max_tree_resident;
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

static void max_tree_stage(unsigned int stage, unsigned long long *mark)
{
    if (s_max_tree_profile <= 0)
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
    for (unsigned int stage = 0u; (s_max_tree_profile > 0) && (stage < MAX_TREE_STAGES); stage += 1u)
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

// Packing the bodies

static unsigned int max_tree_bits_for(unsigned long long bound)
{
    unsigned int bits = 1u;
    while ((bits < 64u) && ((bound >> bits) != 0ULL))
    {
        bits += 1u;
    }
    return bits;
}

extern "C" void max_tree_layout(unsigned int depth, unsigned int height, unsigned int width, unsigned int frames,
                                unsigned int samples, MaxTreeLayout *layout)
{
    const unsigned long long voxels = (unsigned long long)depth * height * width;
    const unsigned long long range[3] = {(depth > 0u) ? (depth - 1u) : 0u, (height > 0u) ? (height - 1u) : 0u,
                                         (width > 0u) ? (width - 1u) : 0u};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = layout, .bytes = EMBED_SIZEOF(*layout), .val = 0);
    layout->bits[MAX_TREE_FIELD_MOMENT_ZZ] = max_tree_bits_for(voxels * range[0] * range[0]);
    layout->bits[MAX_TREE_FIELD_MOMENT_YY] = max_tree_bits_for(voxels * range[1] * range[1]);
    layout->bits[MAX_TREE_FIELD_MOMENT_XX] = max_tree_bits_for(voxels * range[2] * range[2]);
    layout->bits[MAX_TREE_FIELD_MOMENT_ZY] = max_tree_bits_for(voxels * range[0] * range[1]);
    layout->bits[MAX_TREE_FIELD_MOMENT_ZX] = max_tree_bits_for(voxels * range[0] * range[2]);
    layout->bits[MAX_TREE_FIELD_MOMENT_YX] = max_tree_bits_for(voxels * range[1] * range[2]);
    layout->bits[MAX_TREE_FIELD_SUM_Z] = max_tree_bits_for(voxels * range[0]);
    layout->bits[MAX_TREE_FIELD_SUM_Y] = max_tree_bits_for(voxels * range[1]);
    layout->bits[MAX_TREE_FIELD_SUM_X] = max_tree_bits_for(voxels * range[2]);
    layout->bits[MAX_TREE_FIELD_PEAK] = max_tree_bits_for((voxels > 0ULL) ? (voxels - 1ULL) : 0ULL);
    layout->bits[MAX_TREE_FIELD_TOUCHES] = 6u;
    layout->bits[MAX_TREE_FIELD_MASS] = max_tree_bits_for(voxels);
    layout->bits[MAX_TREE_FIELD_LEVEL] = (ENGINE_RESIDUAL_LIMBS * 32u) - 1u;
    layout->bits[MAX_TREE_FIELD_FRAME] = max_tree_bits_for((frames > 0u) ? (frames - 1u) : 0u);
    layout->bits[MAX_TREE_FIELD_SAMPLE] = max_tree_bits_for((samples > 0u) ? (samples - 1u) : 0u);
    unsigned int at = 0u;
    for (unsigned int field = 0u; field < MAX_TREE_FIELDS; field += 1u)
    {
        layout->offset[field] = at;
        at += layout->bits[field];
    }
    layout->total_bits = at;
    layout->limbs = (at + 31u) / 32u;
}

#if defined(__CUDACC__)
__device__ static unsigned int max_tree_put_field(unsigned int *magnitude, unsigned int offset, unsigned int bits,
                                                  const unsigned int *value, unsigned int limbs)
{
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        const unsigned int within = (unsigned int)(bit < (limbs * 32u));
        const unsigned int set = ((value[(bit / 32u) * within] >> (bit % 32u)) & 1u) & within;
        const unsigned int to = offset + bit;
        magnitude[to / 32u] |= set << (to % 32u);
    }
    unsigned int lost = 0u;
    for (unsigned int bit = 0u; bit < (limbs * 32u); bit += 1u)
    {
        const unsigned int set = (value[bit / 32u] >> (bit % 32u)) & 1u;
        const unsigned int to = offset + bit;
        const unsigned int inside = (unsigned int)(bit < bits);
        const unsigned int magnitude_bit = inside & ((magnitude[(to / 32u) * inside] >> (to % 32u)) & 1u);
        lost += set ^ magnitude_bit;
    }
    return lost;
}
#endif

PLATFORM_DEVICE_KERNEL(max_tree_pack_bodies_kernel, const EngineBody *bodies, unsigned int count, MaxTreeLayout layout,
                       unsigned int sample, unsigned int frame, unsigned int *magnitudes,
                       unsigned long long *mismatches)
#if defined(__CUDACC__)
{
    const unsigned int at = (blockIdx.x * blockDim.x) + threadIdx.x;
    if (at >= count)
    {
        return;
    }
    const EngineBody *const body = &bodies[at];
    unsigned int *const magnitude = &magnitudes[(embed_word)at * layout.limbs];
    for (unsigned int limb = 0u; limb < layout.limbs; limb += 1u)
    {
        magnitude[limb] = 0u;
    }
    unsigned int lost = 0u;
    for (unsigned int moment = 0u; moment < 6u; moment += 1u)
    {
        const unsigned int limbs[2] = {(unsigned int)(body->moments[moment] & 0xFFFFFFFFULL),
                                       (unsigned int)(body->moments[moment] >> 32u)};
        lost += max_tree_put_field(magnitude, layout.offset[MAX_TREE_FIELD_MOMENT_ZZ + moment],
                                   layout.bits[MAX_TREE_FIELD_MOMENT_ZZ + moment], limbs, 2u);
    }
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        const unsigned int limbs[2] = {(unsigned int)(body->sums[axis] & 0xFFFFFFFFULL),
                                       (unsigned int)(body->sums[axis] >> 32u)};
        lost += max_tree_put_field(magnitude, layout.offset[MAX_TREE_FIELD_SUM_Z + axis],
                                   layout.bits[MAX_TREE_FIELD_SUM_Z + axis], limbs, 2u);
    }
    lost += max_tree_put_field(magnitude, layout.offset[MAX_TREE_FIELD_PEAK], layout.bits[MAX_TREE_FIELD_PEAK],
                               &body->peak, 1u);
    lost += max_tree_put_field(magnitude, layout.offset[MAX_TREE_FIELD_TOUCHES], layout.bits[MAX_TREE_FIELD_TOUCHES],
                               &body->touches, 1u);
    lost += max_tree_put_field(magnitude, layout.offset[MAX_TREE_FIELD_MASS], layout.bits[MAX_TREE_FIELD_MASS],
                               &body->mass, 1u);
    lost += max_tree_put_field(magnitude, layout.offset[MAX_TREE_FIELD_LEVEL], layout.bits[MAX_TREE_FIELD_LEVEL],
                               body->level, ENGINE_RESIDUAL_LIMBS);
    lost += max_tree_put_field(magnitude, layout.offset[MAX_TREE_FIELD_FRAME], layout.bits[MAX_TREE_FIELD_FRAME],
                               &frame, 1u);
    lost += max_tree_put_field(magnitude, layout.offset[MAX_TREE_FIELD_SAMPLE], layout.bits[MAX_TREE_FIELD_SAMPLE],
                               &sample, 1u);
    if (lost != 0u)
    {
        atomicAdd(mismatches, (unsigned long long)lost);
    }
}
#endif

extern "C" long max_tree_pack(const MaxTreePackRequest *request)
{
    MaxTreeResident *const resident = &s_max_tree_resident;
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return MAX_TREE_ERROR;
    }
    EngineError *const error = request->error;
    const int valid =
        MAX_TREE_CHECK(request->layout != EMBED_NULL, &request->layout, error, ENGINE_ERROR_REQUEST) &&
        MAX_TREE_CHECK(request->device_magnitudes != EMBED_NULL, &request->device_magnitudes, error,
                       ENGINE_ERROR_REQUEST) &&
        MAX_TREE_CHECK(request->mismatches != EMBED_NULL, &request->mismatches, error, ENGINE_ERROR_REQUEST) &&
        MAX_TREE_CHECK(resident->voxels != 0u, &resident->voxels, error, ENGINE_ERROR_REQUEST);
    if (valid == 0)
    {
        return MAX_TREE_ERROR;
    }
    const unsigned int bodies = (unsigned int)resident->last_bodies;
    // Temporary cells of the pool of the device, 0 at the take. The call gives them back last first before it returns.
    // They are the count of the fields that the pack loses, and a copy of the bodies of the last grade
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, MAX_TREE_PLACE);
    void *lost_cell = EMBED_NULL;
    void *body_cell = EMBED_NULL;
    const unsigned long long body_bytes = (unsigned long long)bodies * EMBED_SIZEOF(EngineBody);
    int ok = MAX_TREE_CHECK(tessera_job_cells_room(&cells, EMBED_SIZEOF(unsigned long long), &lost_cell), request,
                            error, ENGINE_ERROR_RESOURCE);
    ok = ok &&
         ((bodies == 0u) || MAX_TREE_CHECK(tessera_job_cells_room(&cells, body_bytes, &body_cell) &&
                                               tessera_job_movable_copied_out(body_cell, resident->bodies, body_bytes),
                                           &resident->bodies, error, ENGINE_ERROR_RESOURCE));
    // Explicit casts read the cells as the count and the bodies that they hold
    unsigned long long *const device_lost = (unsigned long long *)lost_cell;
    const EngineBody *const working = (const EngineBody *)body_cell;
    if ((ok != 0) && (bodies != 0u))
    {
        PLATFORM_DEVICE_LAUNCH(max_tree_pack_bodies_kernel, (bodies + MAX_TREE_BLOCK - 1u) / MAX_TREE_BLOCK,
                               MAX_TREE_BLOCK, 0u, working, bodies, *request->layout, request->sample, request->frame,
                               request->device_magnitudes, device_lost);
        ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), request->device_magnitudes, error);
    }
    unsigned long long lost = 0ULL;
    ok = ok && MAX_TREE_CHECK(tessera_job_crossed_out(&lost, device_lost, EMBED_SIZEOF(unsigned long long)),
                              device_lost, error, ENGINE_ERROR_RESOURCE);
    tessera_job_cells_given(&cells);
    *request->mismatches = lost;
    ok = ok && MAX_TREE_CHECK(lost == 0ULL, request->device_magnitudes, error, ENGINE_ERROR_LOGIC);
    return (ok != 0) ? (long)bodies : MAX_TREE_ERROR;
}

// The slide search

PLATFORM_DEVICE_KERNEL(max_tree_slide_gather_kernel, const unsigned int *probe_voxels, unsigned int probes,
                       const unsigned char *ranges, const unsigned int *label, unsigned int *probe_labels)
#if defined(__CUDACC__)
{
    const unsigned int probe = (blockIdx.x * blockDim.x) + threadIdx.x;
    if (probe >= probes)
    {
        return;
    }
    const unsigned int voxel = probe_voxels[probe];
    probe_labels[probe] = (ranges[voxel] != 0u) ? label[voxel] : MAX_TREE_ABSENT;
}
#endif

static int max_tree_slide_partition(MaxTreeSlide *slide, unsigned int level, unsigned int *partition,
                                    MaxTreeSlideStep *step)
{
    const MaxTreeResident *const resident = &s_max_tree_resident;
    EngineError *const error = slide->error;
    const unsigned int count = slide->depth * slide->height * slide->width;
    const unsigned int spread = (count + MAX_TREE_BLOCK - 1u) / MAX_TREE_BLOCK;
    step->level = level;
    step->components = 0u;
    int ok = 1;
    if (level > slide->top)
    {
        for (unsigned int probe = 0u; probe < slide->probes; probe += 1u)
        {
            slide->raw[probe] = MAX_TREE_ABSENT;
        }
    }
    else
    {
        PLATFORM_DEVICE_LAUNCH(max_tree_cc_start_kernel, spread, MAX_TREE_BLOCK, 0u, resident->code, count, level,
                               slide->ranges, slide->label);
        ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), slide->label, error) &&
             max_tree_cc(slide->ranges, slide->depth, slide->height, slide->width, slide->label, slide->moved, error) &&
             MAX_TREE_CHECK(tessera_job_cleared(slide->roots, EMBED_SIZEOF(unsigned int)), slide->roots, error,
                            ENGINE_ERROR_RESOURCE);
        if (ok != 0)
        {
            PLATFORM_DEVICE_LAUNCH(max_tree_roots_kernel, spread, MAX_TREE_BLOCK, 0u, slide->ranges, slide->label,
                                   count, slide->roots);
            if (slide->probes != 0u)
            {
                PLATFORM_DEVICE_LAUNCH(max_tree_slide_gather_kernel,
                                       (slide->probes + MAX_TREE_BLOCK - 1u) / MAX_TREE_BLOCK, MAX_TREE_BLOCK, 0u,
                                       slide->device_probes, slide->probes, slide->ranges, slide->label,
                                       slide->probe_labels);
            }
            ok = MAX_TREE_STATUS_CHECK(!platform_device_waited(), slide->probe_labels, error);
        }
        unsigned int roots = 0u;
        int components = 0;
        ok = ok &&
             MAX_TREE_CHECK(
                 tessera_job_crossed_out(&roots, slide->roots, EMBED_SIZEOF(unsigned int)) &&
                     tessera_job_crossed_out(&components, &resident->counts[slide->top - level], EMBED_SIZEOF(int)) &&
                     tessera_job_crossed_out(slide->raw, slide->probe_labels,
                                             (unsigned long long)slide->probes * EMBED_SIZEOF(unsigned int)),
                 slide->roots, error, ENGINE_ERROR_RESOURCE);
        // components counts the superlevel set's pieces, never negative. It re-signs to unsigned int exactly
        step->components = (unsigned int)components;
        ok = ok && MAX_TREE_CHECK(roots == step->components, slide->roots, error, ENGINE_ERROR_LOGIC);
        slide->labelings += 1u;
    }
    for (unsigned int probe = 0u; probe < slide->probes; probe += 1u)
    {
        unsigned int first = probe;
        for (unsigned int earlier = probe; earlier > 0u; earlier -= 1u)
        {
            first = (slide->raw[earlier - 1u] == slide->raw[probe]) ? (earlier - 1u) : first;
        }
        partition[probe] = (slide->raw[probe] == MAX_TREE_ABSENT) ? MAX_TREE_ABSENT : first;
    }
    return ok;
}

static int max_tree_slide_search(MaxTreeSlide *slide, unsigned int low, unsigned int high,
                                 const unsigned int *low_partition, const MaxTreeSlideStep *low_step,
                                 const unsigned int *high_partition)
{
    EngineError *const error = slide->error;
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = low_partition, .other = high_partition,
                   .bytes = (embed_word)slide->probes * EMBED_SIZEOF(unsigned int)) == 0)
    {
        return 1;
    }
    if ((high - low) == 1u)
    {
        if (!MAX_TREE_CHECK(slide->step_count < slide->step_capacity, &slide->step_capacity, error,
                            ENGINE_ERROR_REQUEST))
        {
            return 0;
        }
        slide->steps[slide->step_count] = *low_step;
        if (slide->partitions != EMBED_NULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &slide->partitions[(embed_word)slide->step_count * slide->probes],
                       .src = low_partition, .bytes = (embed_word)slide->probes * EMBED_SIZEOF(unsigned int));
        }
        slide->step_count += 1u;
        return 1;
    }
    const unsigned int middle = low + ((high - low) / 2u);
    unsigned int *const middle_partition = (unsigned int *)platform_cell_taken(
        (unsigned long long)(((embed_word)slide->probes + 1u) * EMBED_SIZEOF(unsigned int)),
        (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    MaxTreeSlideStep middle_step;
    const int ok = MAX_TREE_CHECK(middle_partition != EMBED_NULL, &middle_partition, error, ENGINE_ERROR_RESOURCE) &&
                   max_tree_slide_partition(slide, middle, middle_partition, &middle_step) &&
                   max_tree_slide_search(slide, middle, high, middle_partition, &middle_step, high_partition) &&
                   max_tree_slide_search(slide, low, middle, low_partition, low_step, middle_partition);
    platform_cell_released(middle_partition, (unsigned int)platform_place_g_engine_owner);
    return ok;
}

extern "C" long max_tree_slide(const MaxTreeSlideRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return MAX_TREE_ERROR;
    }
    EngineError *const error = request->error;
    const MaxTreeResident *const resident = &s_max_tree_resident;
    int valid = MAX_TREE_CHECK((request->step_count != EMBED_NULL) && (request->steps != EMBED_NULL), request, error,
                               ENGINE_ERROR_REQUEST) &&
                MAX_TREE_CHECK((request->probe_count == 0u) || (request->probe_voxels != EMBED_NULL),
                               &request->probe_voxels, error, ENGINE_ERROR_REQUEST) &&
                MAX_TREE_CHECK((resident->code != EMBED_NULL) && (resident->top != 0u) && (resident->last_depth != 0u),
                               resident, error, ENGINE_ERROR_REQUEST);
    for (unsigned int probe = 0u; (valid != 0) && (probe < request->probe_count); probe += 1u)
    {
        valid = MAX_TREE_CHECK(request->probe_voxels[probe] < resident->voxels, &request->probe_voxels[probe], error,
                               ENGINE_ERROR_REQUEST);
    }
    if (valid == 0)
    {
        return MAX_TREE_ERROR;
    }
    MaxTreeSlide slide;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &slide, .bytes = EMBED_SIZEOF(slide), .val = 0);
    slide.depth = resident->last_depth;
    slide.height = resident->last_height;
    slide.width = resident->last_width;
    slide.top = resident->top;
    slide.probes = request->probe_count;
    slide.steps = request->steps;
    slide.partitions = request->partitions;
    slide.step_capacity = request->step_capacity;
    slide.error = error;
    const unsigned long long voxels = (unsigned long long)resident->voxels;
    const embed_word probe_capacity = (embed_word)request->probe_count + 1u;
    slide.raw = (unsigned int *)platform_cell_taken(probe_capacity * EMBED_SIZEOF(unsigned int),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const low_partition =
        (unsigned int *)platform_cell_taken((unsigned long long)(probe_capacity * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const high_partition =
        (unsigned int *)platform_cell_taken((unsigned long long)(probe_capacity * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    // The probes, their labels, the range, the labels, the count of the roots and the mark of the components are cells.
    // Each is a temporary cell of the pool of the device. The call gives them back last first before it returns
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, MAX_TREE_PLACE);
    void *cell[6] = {EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL};
    const unsigned long long bytes[6] = {probe_capacity * EMBED_SIZEOF(unsigned int),
                                         probe_capacity * EMBED_SIZEOF(unsigned int),
                                         voxels,
                                         voxels * EMBED_SIZEOF(unsigned int),
                                         EMBED_SIZEOF(unsigned int),
                                         3ULL * EMBED_SIZEOF(unsigned int)};
    int ok = MAX_TREE_CHECK(slide.raw != EMBED_NULL, &slide.raw, error, ENGINE_ERROR_RESOURCE) &&
             MAX_TREE_CHECK(low_partition != EMBED_NULL, &low_partition, error, ENGINE_ERROR_RESOURCE) &&
             MAX_TREE_CHECK(high_partition != EMBED_NULL, &high_partition, error, ENGINE_ERROR_RESOURCE);
    for (unsigned int at = 0u; (ok != 0) && (at < 6u); at += 1u)
    {
        ok =
            MAX_TREE_CHECK(tessera_job_cells_room(&cells, bytes[at], &cell[at]), request, error, ENGINE_ERROR_RESOURCE);
    }
    // Explicit casts read each cell as the words that it holds
    unsigned int *const device_probes = (unsigned int *)cell[0];
    slide.probe_labels = (unsigned int *)cell[1];
    slide.ranges = (unsigned char *)cell[2];
    slide.label = (unsigned int *)cell[3];
    slide.roots = (unsigned int *)cell[4];
    slide.moved = (unsigned int *)cell[5];
    ok = ok &&
         MAX_TREE_CHECK(tessera_job_crossed_into(device_probes, request->probe_voxels,
                                                 (unsigned long long)request->probe_count * EMBED_SIZEOF(unsigned int)),
                        device_probes, error, ENGINE_ERROR_RESOURCE);
    slide.device_probes = device_probes;
    MaxTreeSlideStep low_step;
    MaxTreeSlideStep high_step;
    ok = ok && max_tree_slide_partition(&slide, 1u, low_partition, &low_step) &&
         max_tree_slide_partition(&slide, slide.top + 1u, high_partition, &high_step) &&
         max_tree_slide_search(&slide, 1u, slide.top + 1u, low_partition, &low_step, high_partition);
    tessera_job_cells_given(&cells);
    platform_cell_released(slide.raw, platform_place_g_program_owner);
    platform_cell_released(low_partition, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(high_partition, (unsigned int)platform_place_g_engine_owner);
    if (ok == 0)
    {
        return MAX_TREE_ERROR;
    }
    *request->step_count = slide.step_count;
    if (request->top_level != EMBED_NULL)
    {
        *request->top_level = resident->top;
    }
    if (request->threshold != EMBED_NULL)
    {
        *request->threshold = resident->threshold;
    }
    if (request->labelings != EMBED_NULL)
    {
        *request->labelings = slide.labelings;
    }
    return 0L;
}

extern "C" int max_tree_retain_frames(void)
{
    MaxTreeResident *const resident = &s_max_tree_resident;
    if (resident->retaining_frames == 0)
    {
        resident->retaining_frames = 1;
        max_tree_release_resident(resident);
    }
    return 1;
}
