// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cycle_launch.cu: keys loaded and the sweep launched
#include "../../../../../includes/platform/platform_device.h"
#include "cycle_internal.h"

#include "../../../../../includes/compute/tessera/tessera_job.h"
#include "../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

// the owner that the cells of a loaded key and of a launch count to
#define CYCLE_KEY_PLACE ((unsigned int)platform_place_g_engine_owner)

extern "C" long cycle_key_load(const EngineKeyLayout *layout, CycleKey **key_out, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return CYCLE_ERROR;
    }
    if (!CYCLE_CHECK((layout != EMBED_NULL) && (key_out != EMBED_NULL), layout, error, ENGINE_ERROR_REQUEST) ||
        !CYCLE_CHECK((layout->term_table != EMBED_NULL) && (layout->weights != EMBED_NULL) && (layout->terms != 0u),
                     layout, error, ENGINE_ERROR_REQUEST))
    {
        return CYCLE_ERROR;
    }
    *key_out = EMBED_NULL;
    // The key is a resource that the caller gives back with cycle_key_release. It lasts past this call, and no call
    // below the caller holds that life: the persistent tier
    CycleKey *const key =
        (CycleKey *)platform_cell_taken(EMBED_SIZEOF(CycleKey), CYCLE_KEY_PLACE, PLATFORM_TIER_PERSISTENT);
    int ok = CYCLE_CHECK(key != EMBED_NULL, key_out, error, ENGINE_ERROR_RESOURCE);
    if (ok)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = key, .bytes = EMBED_SIZEOF(CycleKey), .val = 0u);
    }
    // The terms and the weights of the key are persistent cells of the pool of the device. The key holds them from its
    // load to its release, across every run. The weights hold one word past their count, every byte 0 at the take
    void *cell = EMBED_NULL;
    const unsigned long long term_bytes = (unsigned long long)layout->terms * EMBED_SIZEOF(DeviceTerm);
    ok = ok && CYCLE_CHECK(tessera_job_persistent_taken(term_bytes, CYCLE_KEY_PLACE, &cell) &&
                               tessera_job_crossed_into(cell, layout->term_table, term_bytes),
                           layout, error, ENGINE_ERROR_RESOURCE);
    // Explicit casts read each cell as the words that it holds
    key->device_terms = (ok != 0) ? (DeviceTerm *)cell : EMBED_NULL;
    ok = ok && CYCLE_CHECK(tessera_job_persistent_taken((layout->weight_count + 1ULL) * EMBED_SIZEOF(unsigned int),
                                                        CYCLE_KEY_PLACE, &cell) &&
                               tessera_job_crossed_into(cell, layout->weights,
                                                        layout->weight_count * EMBED_SIZEOF(unsigned int)),
                           layout, error, ENGINE_ERROR_RESOURCE);
    key->device_weights = (ok != 0) ? (unsigned int *)cell : EMBED_NULL;
    if (ok == 0)
    {
        cycle_key_release(key);
        return CYCLE_ERROR;
    }
    key->terms = layout->terms;
    key->bits = layout->bits;
    key->columns = layout->columns;
    key->planes = layout->planes;
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        key->range[axis] = layout->range[axis];
    }
    *key_out = key;
    return (long)layout->bits;
}

extern "C" void cycle_key_release(CycleKey *key)
{
    if (key == EMBED_NULL)
    {
        return;
    }
    // the persistent cells go back newest first, and tessera_job_given passes over an EMBED_NULL cell
    tessera_job_given(key->device_weights, CYCLE_KEY_PLACE);
    tessera_job_given(key->device_terms, CYCLE_KEY_PLACE);
    platform_cell_released(key, CYCLE_KEY_PLACE);
}

extern "C" unsigned int cycle_key_scratch_limbs(const CycleKey *key)
{
    return (key != EMBED_NULL) ? key->planes : 0u;
}

extern "C" unsigned long long cycle_key_bytes(const EngineKeyLayout *layout)
{
    // the terms, and the weights with a word more than their count
    return platform_cell_bytes((unsigned long long)layout->terms * EMBED_SIZEOF(DeviceTerm)) +
           platform_cell_bytes((layout->weight_count + 1ULL) * EMBED_SIZEOF(unsigned int));
}

extern "C" unsigned long long cycle_run_bytes(const EngineKeyLayout *layout, const Atom *extent,
                                              unsigned long long count)
{
    // the scratch, the table of lanes, and the folds of the three axes
    const unsigned long long total = count * extent->depth * extent->height * extent->width;
    const unsigned long long folds =
        extent->depth + extent->height + extent->width +
        (2ULL * ((unsigned long long)layout->range[0] + layout->range[1] + layout->range[2]));
    return platform_cell_bytes(total * layout->planes * EMBED_SIZEOF(unsigned int)) +
           platform_cell_bytes(count * EMBED_SIZEOF(const unsigned short *)) +
           platform_cell_bytes(folds * EMBED_SIZEOF(unsigned long long));
}

// The stack that a launch grew, given back once its work ends. A launch of a frame past the stack of the platform
// raises the stack of every resident thread, and the platform gives the rest back. A `before` of 0 is a stack that the
// launch never read, and the call then gives nothing back.
int cycle_stack_return(embed_word before, const void *evacaddr, EngineError *error)
{
    return (before == 0u) || CYCLE_STATUS_CHECK(!platform_device_stack_given(), evacaddr, error);
}

static void cycle_step_digits(CycleLaunch &launch, unsigned long long step)
{
    launch.step = step;
    launch.step_digit[0] = step / launch.voxels;
    const unsigned long long within = step - (launch.step_digit[0] * launch.voxels);
    const unsigned long long line = within / launch.extent[2];
    launch.step_digit[3] = within - (line * launch.extent[2]);
    launch.step_digit[1] = line / launch.extent[1];
    launch.step_digit[2] = line - (launch.step_digit[1] * launch.extent[1]);
}

// the kernels of the cycle, one for each width of cycle_launch
PLATFORM_DEVICE_JOB_KERNEL(CYCLE_BLOCK, cycle_16_kernel, CycleLaunch launch)
#if defined(__CUDACC__)
{
    cycle_sweeps<16u>(launch);
}
#endif

PLATFORM_DEVICE_JOB_KERNEL(CYCLE_BLOCK, cycle_64_kernel, CycleLaunch launch)
#if defined(__CUDACC__)
{
    cycle_sweeps<64u>(launch);
}
#endif

PLATFORM_DEVICE_JOB_KERNEL(CYCLE_BLOCK, cycle_256_kernel, CycleLaunch launch)
#if defined(__CUDACC__)
{
    cycle_sweeps<256u>(launch);
}
#endif

// the launch of the kernel of the width WIDE
template <unsigned int WIDE> static void cycle_kernel_launched(unsigned int blocks, CycleLaunch launch)
{
    if constexpr (WIDE == 16u)
    {
        PLATFORM_DEVICE_LAUNCH(cycle_16_kernel, blocks, CYCLE_BLOCK, 0u, launch);
    }
    else if constexpr (WIDE == 64u)
    {
        PLATFORM_DEVICE_LAUNCH(cycle_64_kernel, blocks, CYCLE_BLOCK, 0u, launch);
    }
    else
    {
        static_assert(WIDE == 256u, "cycle: the kernels hold the widths 16, 64 and 256");
        PLATFORM_DEVICE_LAUNCH(cycle_256_kernel, blocks, CYCLE_BLOCK, 0u, launch);
    }
}

template <unsigned int WIDE> static int cycle_launch(CycleLaunch launch, EngineError *error)
{
    int ok = 1;
    const unsigned long long needed = (launch.total + CYCLE_BLOCK - 1u) / CYCLE_BLOCK;
    // one launch over every sweep, the grid of the platform with its barrier between the sweeps
    unsigned int resident = 0u;
    if (platform_device_grid_begun((unsigned int)((needed < 0xFFFFFFFFULL) ? needed : 0xFFFFFFFFULL), CYCLE_BLOCK,
                                   &resident))
    {
        cycle_step_digits(launch, (unsigned long long)resident * CYCLE_BLOCK);
        launch.sweep_first = 0u;
        launch.sweep_last = ENGINE_AXES - 1u;
        cycle_kernel_launched<WIDE>(resident, launch);
        return CYCLE_STATUS_CHECK(!platform_device_waited(), launch.out, error);
    }
    const unsigned int blocks = (unsigned int)((needed < 0x7FFFFFFFULL) ? needed : 0x7FFFFFFFULL);
    cycle_step_digits(launch, (unsigned long long)blocks * CYCLE_BLOCK);
    for (unsigned int sweep = 0u; (sweep < ENGINE_AXES) && (ok != 0); sweep += 1u)
    {
        launch.sweep_first = sweep;
        launch.sweep_last = sweep;
        cycle_kernel_launched<WIDE>(blocks, launch);
        ok = CYCLE_STATUS_CHECK(!platform_device_waited(), launch.out, error);
    }
    return ok;
}

extern "C" long cycle_run(const CycleRunRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return CYCLE_ERROR;
    }
    EngineError *const error = request->error;
    if (!CYCLE_CHECK((request->key != EMBED_NULL) && (request->atoms != EMBED_NULL) && (request->count != 0ULL) &&
                         (request->device_out != EMBED_NULL),
                     request, error, ENGINE_ERROR_REQUEST) ||
        !CYCLE_CHECK(((unsigned long long)request->limbs * 32ULL) >= request->key->bits, &request->limbs, error,
                     ENGINE_ERROR_REQUEST))
    {
        return CYCLE_ERROR;
    }
    const Atom *const extent = &request->atoms[0];
    if (!CYCLE_CHECK((extent->depth != 0ULL) && (extent->height != 0ULL) && (extent->width != 0ULL), extent, error,
                     ENGINE_ERROR_REQUEST))
    {
        return CYCLE_ERROR;
    }
    for (unsigned long long atom = 0ULL; atom < request->count; atom += 1ULL)
    {
        const Atom *const each = &request->atoms[atom];
        if (!CYCLE_CHECK((each->lanes != EMBED_NULL) && (each->depth == extent->depth) &&
                             (each->height == extent->height) && (each->width == extent->width),
                         each, error, ENGINE_ERROR_REQUEST))
        {
            return CYCLE_ERROR;
        }
    }
    const unsigned long long max = 0xFFFFFFFFFFFFFFFFULL;
    if (!CYCLE_CHECK((extent->height <= (max / extent->width)) &&
                         (extent->depth <= (max / (extent->height * extent->width))),
                     extent, error, ENGINE_ERROR_REQUEST))
    {
        return CYCLE_ERROR;
    }
    const unsigned long long voxels = extent->depth * extent->height * extent->width;
    if (!CYCLE_CHECK((request->count <= (max / voxels)) &&
                         ((request->count * voxels) <= (max / 4ULL / (request->key->planes + 1u))),
                     &request->count, error, ENGINE_ERROR_REQUEST))
    {
        return CYCLE_ERROR;
    }
    const unsigned long long total = request->count * voxels;

    // The scratch, the table of lanes and the folds are temporary cells of the pool of the device. The run gives them
    // back last first before it returns, after the sweep that reads them ends
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, CYCLE_KEY_PLACE);
    void *cell = EMBED_NULL;
    const unsigned long long scratch_words = total * request->key->planes;
    int ok = CYCLE_CHECK(tessera_job_cells_room(&cells, scratch_words * EMBED_SIZEOF(unsigned int), &cell), request,
                         error, ENGINE_ERROR_RESOURCE);
    // Explicit cast reads the cell as the words of the scratch
    unsigned int *const device_scratch = (unsigned int *)cell;
    // the table of lanes on the host, ephemeral work that the run crosses in and gives back
    const unsigned short **const table = (const unsigned short **)platform_cell_taken(
        (unsigned long long)request->count * EMBED_SIZEOF(const unsigned short *), CYCLE_KEY_PLACE,
        PLATFORM_TIER_TEMPORARY);
    ok = ok && CYCLE_CHECK(table != EMBED_NULL, request, error, ENGINE_ERROR_RESOURCE);
    for (embed_word atom = 0u; (ok != 0) && (atom < (embed_word)request->count); atom += 1u)
    {
        table[atom] = request->atoms[atom].lanes;
    }
    ok = ok &&
         CYCLE_CHECK(tessera_job_cells_in(&cells, table, request->count * EMBED_SIZEOF(const unsigned short *), &cell),
                     request, error, ENGINE_ERROR_RESOURCE);
    // Explicit cast reads the cell as the table of the addresses of the lanes
    const unsigned short *const *const device_table = (const unsigned short *const *)cell;
    platform_cell_released(table, CYCLE_KEY_PLACE);

    CycleLaunch launch;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &launch, .bytes = EMBED_SIZEOF(launch), .val = 0u);
    launch.extent[0] = extent->depth;
    launch.extent[1] = extent->height;
    launch.extent[2] = extent->width;
    launch.stride[0] = extent->height * extent->width;
    launch.stride[1] = extent->width;
    launch.stride[2] = 1ULL;
    // the folds of each axis, its extent and the range on each side of it, counted before the call takes its single
    // cell
    unsigned long long fold_count = 0ULL;
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        launch.range[axis] = request->key->range[axis];
        fold_count += launch.extent[axis] + (2ULL * launch.range[axis]);
    }
    PlatformArray folds;
    platform_array_begun(&folds, EMBED_SIZEOF(unsigned long long), CYCLE_KEY_PLACE, PLATFORM_TIER_TEMPORARY);
    ok = ok && CYCLE_CHECK(platform_array_counted(&folds, fold_count), request, error, ENGINE_ERROR_RESOURCE);
    unsigned long long fold_at = 0ULL;
    for (unsigned int axis = 0u; (ok != 0) && (axis < 3u); axis += 1u)
    {
        launch.fold_start[axis] = fold_at;
        const unsigned long long span = launch.extent[axis] + (2ULL * launch.range[axis]);
        for (unsigned long long entry = 0ULL; entry < span; entry += 1ULL)
        {
            const long long position = (long long)entry - (long long)launch.range[axis];
            // Explicit cast reads the element as the fold that it holds
            *(unsigned long long *)platform_array_at(&folds, fold_at) =
                cycle_reflect(position, (long long)launch.extent[axis]) * launch.stride[axis];
            fold_at += 1ULL;
        }
    }
    ok = ok &&
         CYCLE_CHECK(tessera_job_cells_in(&cells, folds.cell, folds.count * EMBED_SIZEOF(unsigned long long), &cell),
                     request, error, ENGINE_ERROR_RESOURCE);
    // Explicit cast reads the cell as the folds that crossed into it
    const unsigned long long *const device_folds = (const unsigned long long *)cell;
    platform_array_ended(&folds);
    if (ok == 0)
    {
        tessera_job_cells_given(&cells);
        return CYCLE_ERROR;
    }

    launch.terms = request->key->device_terms;
    launch.weights = request->key->device_weights;
    launch.lanes = device_table;
    launch.folds = device_folds;
    launch.scratch = device_scratch;
    launch.out = request->device_out;
    launch.voxels = voxels;
    launch.total = total;
    launch.term_count = request->key->terms;
    launch.limbs = request->limbs;
    // the stack of the platform, which a wide frame of the kernel raises and cycle_stack_return gives back
    const embed_word stack = PLATFORM_DEVICE_STACK_BYTES;
    const unsigned int need = (request->key->columns > request->limbs) ? request->key->columns : request->limbs;
    if (need <= 16u)
    {
        ok = cycle_launch<16u>(launch, error);
    }
    else if (need <= 64u)
    {
        ok = cycle_launch<64u>(launch, error);
    }
    else if (need <= 256u)
    {
        ok = cycle_launch<256u>(launch, error);
    }
    else
    {
        ok = CYCLE_CHECK(need <= 256u, &request->key->columns, error, ENGINE_ERROR_REQUEST);
    }
    // The sweep runs on after its launch. A grown stack goes back once it ends. Each cell of the run goes back through
    // a kernel on the stream of the sweep, after the sweep ends
    const int returned = cycle_stack_return(stack, request->device_out, error);
    tessera_job_cells_given(&cells);
    return ((ok != 0) && (returned != 0)) ? (long)request->count : CYCLE_ERROR;
}
