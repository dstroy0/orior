// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// cycle_launch.cu: keys loaded and the sweep launched
#include "../../../../../includes/platform/platform_device.h"
#include "cycle_internal.h"

#include "../../../../../includes/platform/platform.h"
#include "../../runtime/daemon/tessera_job.h"
#include "memoria_operor/memoria_operor.h"

// the owner that the cells of a loaded key and of a launch count to
#define CYCLE_KEY_PLACE ((unsigned int)platform_place_g_engine_owner)

extern "C" long cycle_key_load(const EngineKeyLayout *layout, CycleKey **key_out, EngineError *error)
{
    if (error == NULL)
    {
        return CYCLE_ERROR;
    }
    if (!CYCLE_CHECK((layout != NULL) && (key_out != NULL), layout, error, ENGINE_ERROR_REQUEST) ||
        !CYCLE_CHECK((layout->term_table != NULL) && (layout->weights != NULL) && (layout->terms != 0u), layout, error,
                     ENGINE_ERROR_REQUEST))
    {
        return CYCLE_ERROR;
    }
    *key_out = NULL;
    // the key is a resource that the caller gives back with cycle_key_release
    CycleKey *const key = (CycleKey *)platform_cell_taken(sizeof(CycleKey), CYCLE_KEY_PLACE, 0);
    int ok = CYCLE_CHECK(key != NULL, key_out, error, ENGINE_ERROR_RESOURCE);
    if (ok)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = key, .bytes = sizeof(CycleKey), .val = 0u);
    }
    // The terms and the weights of the key are persistent cells of the pool of the device. The key holds them from its
    // load to its release, across every run. The weights hold one word past their count, every byte 0 at the take
    void *cell = NULL;
    const unsigned long long term_bytes = (unsigned long long)layout->terms * sizeof(DeviceTerm);
    ok = ok && CYCLE_CHECK(tessera_job_persistent_taken(term_bytes, CYCLE_KEY_PLACE, &cell) &&
                               tessera_job_crossed_into(cell, layout->term_table, term_bytes),
                           layout, error, ENGINE_ERROR_RESOURCE);
    // Explicit casts read each cell as the words that it holds
    key->device_terms = (ok != 0) ? (DeviceTerm *)cell : NULL;
    ok = ok &&
         CYCLE_CHECK(tessera_job_persistent_taken((layout->weight_count + 1ULL) * sizeof(unsigned int), CYCLE_KEY_PLACE,
                                                  &cell) &&
                         tessera_job_crossed_into(cell, layout->weights, layout->weight_count * sizeof(unsigned int)),
                     layout, error, ENGINE_ERROR_RESOURCE);
    key->device_weights = (ok != 0) ? (unsigned int *)cell : NULL;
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
    if (key == NULL)
    {
        return;
    }
    // the persistent cells go back newest first, and tessera_job_given passes over a NULL cell
    tessera_job_given(key->device_weights, CYCLE_KEY_PLACE);
    tessera_job_given(key->device_terms, CYCLE_KEY_PLACE);
    platform_cell_released(key, CYCLE_KEY_PLACE);
}

extern "C" unsigned int cycle_key_scratch_limbs(const CycleKey *key)
{
    return (key != NULL) ? key->planes : 0u;
}

// A run takes its scratch, its table of lanes and its folds on the device as temporary cells, and gives them back
// before it returns. The run keeps nothing between calls, and the release has nothing to give back
extern "C" void cycle_resident_release(void)
{
}

// The stack that a launch grew past `before`, given back once its work ends. The runtime raises the stack limit to the
// widest frame that a kernel launches with. It reserves that frame for every thread that the device keeps resident, and
// it keeps the reservation until the call sets the limit back. A `before` of 0 is a limit that the launch never read,
// and the call then sets nothing.
int cycle_stack_return(size_t before, const void *evacaddr, EngineError *error)
{
    if (before == 0u)
    {
        return 1;
    }
    size_t after = 0u;
    if (!CYCLE_STATUS_CHECK(cudaDeviceGetLimit(&after, cudaLimitStackSize), &after, error))
    {
        return 0;
    }
    return (after <= before) || (CYCLE_STATUS_CHECK(!platform_device_waited(), evacaddr, error) &&
                                 CYCLE_STATUS_CHECK(cudaDeviceSetLimit(cudaLimitStackSize, before), evacaddr, error));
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

template <unsigned int WIDE> static int cycle_launch(CycleLaunch launch, EngineError *error)
{
    int device = 0;
    int cooperative = 0;
    int processors = 0;
    int per_processor = 0;
    int ok = CYCLE_STATUS_CHECK(cudaGetDevice(&device), &device, error);
    ok = ok && CYCLE_STATUS_CHECK(cudaDeviceGetAttribute(&cooperative, cudaDevAttrCooperativeLaunch, device),
                                  &cooperative, error);
    ok = ok && CYCLE_STATUS_CHECK(cudaDeviceGetAttribute(&processors, cudaDevAttrMultiProcessorCount, device),
                                  &processors, error);
    // the block size is 256. It converts to int exactly
    ok = ok && CYCLE_STATUS_CHECK(cudaOccupancyMaxActiveBlocksPerMultiprocessor(&per_processor, cycle_kernel<WIDE>,
                                                                                (int)CYCLE_BLOCK, 0u),
                                  &per_processor, error);
    if (ok == 0)
    {
        return 0;
    }
    const unsigned long long needed = (launch.total + CYCLE_BLOCK - 1u) / CYCLE_BLOCK;
    if ((cooperative != 0) && (per_processor > 0))
    {
        const unsigned long long resident = (unsigned long long)per_processor * (unsigned long long)processors;
        const unsigned int blocks = (unsigned int)((needed < resident) ? needed : resident);
        cycle_step_digits(launch, (unsigned long long)blocks * CYCLE_BLOCK);
        launch.sweep_first = 0u;
        launch.sweep_last = ENGINE_AXES - 1u;
        void *arguments[1] = {&launch};
        return CYCLE_STATUS_CHECK(cudaLaunchCooperativeKernel((const void *)cycle_kernel<WIDE>, dim3(blocks),
                                                              dim3(CYCLE_BLOCK), arguments, 0u, 0),
                                  launch.out, error);
    }
    const unsigned int blocks = (unsigned int)((needed < 0x7FFFFFFFULL) ? needed : 0x7FFFFFFFULL);
    cycle_step_digits(launch, (unsigned long long)blocks * CYCLE_BLOCK);
    for (unsigned int sweep = 0u; (sweep < ENGINE_AXES) && (ok != 0); sweep += 1u)
    {
        launch.sweep_first = sweep;
        launch.sweep_last = sweep;
        cycle_kernel<WIDE><<<blocks, CYCLE_BLOCK>>>(launch);
        ok = CYCLE_STATUS_CHECK(!platform_device_waited(), launch.out, error);
    }
    return ok;
}

extern "C" long cycle_run(const CycleRunRequest *request)
{
    if ((request == NULL) || (request->error == NULL))
    {
        return CYCLE_ERROR;
    }
    EngineError *const error = request->error;
    if (!CYCLE_CHECK((request->key != NULL) && (request->atoms != NULL) && (request->count != 0ULL) &&
                         (request->device_out != NULL),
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
        if (!CYCLE_CHECK((each->lanes != NULL) && (each->depth == extent->depth) && (each->height == extent->height) &&
                             (each->width == extent->width),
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
    void *cell = NULL;
    const unsigned long long scratch_words = total * request->key->planes;
    int ok = CYCLE_CHECK(tessera_job_cells_room(&cells, scratch_words * sizeof(unsigned int), &cell), request, error,
                         ENGINE_ERROR_RESOURCE);
    // Explicit cast reads the cell as the words of the scratch
    unsigned int *const device_scratch = (unsigned int *)cell;
    // the table of lanes on the host, ephemeral work that the run crosses in and gives back
    const unsigned short **const table = (const unsigned short **)platform_cell_taken(
        (unsigned long long)request->count * sizeof(const unsigned short *), CYCLE_KEY_PLACE, 1);
    ok = ok && CYCLE_CHECK(table != NULL, request, error, ENGINE_ERROR_RESOURCE);
    for (size_t atom = 0u; (ok != 0) && (atom < (size_t)request->count); atom += 1u)
    {
        table[atom] = request->atoms[atom].lanes;
    }
    ok = ok && CYCLE_CHECK(tessera_job_cells_in(&cells, table, request->count * sizeof(const unsigned short *), &cell),
                           request, error, ENGINE_ERROR_RESOURCE);
    // Explicit cast reads the cell as the table of the addresses of the lanes
    const unsigned short *const *const device_table = (const unsigned short *const *)cell;
    platform_cell_released(table, CYCLE_KEY_PLACE);

    CycleLaunch launch;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &launch, .bytes = sizeof(launch), .val = 0u);
    launch.extent[0] = extent->depth;
    launch.extent[1] = extent->height;
    launch.extent[2] = extent->width;
    launch.stride[0] = extent->height * extent->width;
    launch.stride[1] = extent->width;
    launch.stride[2] = 1ULL;
    PlatformArray folds;
    platform_array_begun(&folds, sizeof(unsigned long long), CYCLE_KEY_PLACE, 1);
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        launch.fold_start[axis] = folds.count;
        launch.range[axis] = request->key->range[axis];
        const unsigned long long span = launch.extent[axis] + (2ULL * launch.range[axis]);
        for (unsigned long long entry = 0ULL; (ok != 0) && (entry < span); entry += 1ULL)
        {
            const long long position = (long long)entry - (long long)launch.range[axis];
            const unsigned long long fold =
                cycle_reflect(position, (long long)launch.extent[axis]) * launch.stride[axis];
            ok = CYCLE_CHECK(platform_array_appended(&folds, &fold), request, error, ENGINE_ERROR_RESOURCE);
        }
    }
    ok = ok && CYCLE_CHECK(tessera_job_cells_in(&cells, folds.cell, folds.count * sizeof(unsigned long long), &cell),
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
    size_t stack = 0u;
    if (!CYCLE_STATUS_CHECK(cudaDeviceGetLimit(&stack, cudaLimitStackSize), &stack, error))
    {
        tessera_job_cells_given(&cells);
        return CYCLE_ERROR;
    }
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
