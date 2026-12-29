// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// max_tree_device_slide.cu: the slide search, the threshold that parts or joins the probes
#include "compute/tessera/tessera_job.h"
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "../../engine_config.h"
#include "max_tree.h"
#include "max_tree_device_internal.h"

#include "memoria_operor/memoria_operor.h"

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
    const MaxTreeResident *const resident = &g_max_tree_resident;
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
    const MaxTreeResident *const resident = &g_max_tree_resident;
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
