// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// raster_entry.cu: the device entry points
#include "compute/tessera/tessera_job.h"
#include "embed_types.h"
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "raster_cuda_internal.h"

// the owner that the cells of the renderer in the pool of the device count to
#define RASTER_PLACE ((unsigned int)platform_place_g_engine_owner)

// The cells of one render on the device. The staging holds a word a cell, and the error a mark of a layout that
// errored. The corpus, the needle, the probes and the counts of the bytes cross in
struct RasterCells
{
    unsigned int *staging;
    int *error;
    const unsigned char *corpus;
    const unsigned char *needle;
    const DeviceProbe *probes;
    const unsigned long long *occurrences;
};

// each word of the staging set to the identity of the reduction
PLATFORM_DEVICE_KERNEL(raster_identity_kernel, unsigned int *staging, unsigned long long cells, unsigned int identity)
#if defined(__CUDACC__)
{
    const unsigned long long jump = (unsigned long long)gridDim.x * blockDim.x;
    for (unsigned long long cell = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x; cell < cells;
         cell += jump)
    {
        staging[cell] = identity;
    }
}
#endif

// The cells of a render taken into `list` as temporary cells of the pool of the device, which the caller gives back
// before it returns. The staging starts at `identity`, and the error at 0. 1, or 0 where a take, a crossing or the
// kernel errors
static int raster_cells_taken(TesseraJobCells *list, embed_word cells, unsigned int identity, const embed_u8 *corpus,
                              embed_word corpus_len, const embed_u8 *needle, embed_word needle_len,
                              const DeviceProbe *staged, embed_word probe_count, const unsigned long long *occurrences,
                              RasterCells *taken)
{
    void *cell[6] = {EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL};
    int ok =
        // the bytes of the staging fit a word
        (cells <= (~0ULL / EMBED_SIZEOF(unsigned int))) &&
        tessera_job_cells_room(list, (unsigned long long)cells * EMBED_SIZEOF(unsigned int), &cell[0]) &&
        tessera_job_cells_room(list, EMBED_SIZEOF(int), &cell[1]) &&
        tessera_job_cells_in(list, corpus, corpus_len, &cell[2]) &&
        tessera_job_cells_in(list, needle, needle_len, &cell[3]) &&
        tessera_job_cells_in(list, staged, (unsigned long long)probe_count * EMBED_SIZEOF(DeviceProbe), &cell[4]) &&
        tessera_job_cells_in(list, occurrences, 256ULL * EMBED_SIZEOF(unsigned long long), &cell[5]);
    // Explicit casts read each cell as the words, the bytes and the records that it holds
    taken->staging = (unsigned int *)cell[0];
    taken->error = (int *)cell[1];
    taken->corpus = (const unsigned char *)cell[2];
    taken->needle = (const unsigned char *)cell[3];
    taken->probes = (const DeviceProbe *)cell[4];
    taken->occurrences = (const unsigned long long *)cell[5];
    if (ok != 0)
    {
        const unsigned long long needed = ((unsigned long long)cells + 255ULL) / 256ULL;
        // Explicit cast takes a count of blocks below 4096
        PLATFORM_DEVICE_LAUNCH(raster_identity_kernel, (unsigned int)((needed < 4096ULL) ? needed : 4096ULL), 256u, 0u,
                               taken->staging, (unsigned long long)cells, identity);
        ok = platform_device_waited();
    }
    return ok;
}

// The staging crossed out and narrowed into `out`, a byte a cell. A cell still at `identity` reads as empty. 1, or 0
// where the host cell or the crossing errors
static int raster_cells_narrowed(const unsigned int *staging, embed_word cells, unsigned int identity, embed_u8 *out)
{
    unsigned int *const result = (unsigned int *)platform_cell_taken(
        (unsigned long long)(cells * EMBED_SIZEOF(unsigned int)), RASTER_PLACE, PLATFORM_TIER_TEMPORARY);
    const int ok = (result != EMBED_NULL) &&
                   tessera_job_crossed_out(result, staging, (unsigned long long)cells * EMBED_SIZEOF(unsigned int));
    for (embed_word cell = 0u; (ok != 0) && (cell < cells); cell += 1u)
    {
        out[cell] = (result[cell] == identity) ? (embed_u8)ORIOR_RASTER_EMPTY : (embed_u8)result[cell];
    }
    platform_cell_released(result, RASTER_PLACE);
    return ok;
}

extern "C" int orior_volume_device_available(void)
{
    int devices = 0;
    if ((!platform_device_counted(&devices)) || (devices < 1))
    {
        return 0;
    }
    return 1;
}

extern "C" int orior_volume_device(embed_u8 *voxels, const OriorVolumeConfig *config, const embed_u8 *corpus,
                                   embed_word corpus_len, const embed_u8 *needle, embed_word needle_len,
                                   const OriorRasterProbe *probes, embed_word probe_count, const void *census)
{
    // RESERVED. The code builds it from the corpus below, exactly as the host arm does. The two
    // agree on rarity, and both discard a census that a caller gives.
    (void)census;

    if ((voxels == EMBED_NULL) || (config == EMBED_NULL) || (corpus == EMBED_NULL) || (needle == EMBED_NULL) ||
        (needle_len == 0u) || (needle_len > corpus_len))
    {
        return 0;
    }
    if ((probes == EMBED_NULL) && (probe_count != 0u))
    {
        return 0;
    }
    if (orior_volume_device_available() == 0)
    {
        return 0;
    }

    const embed_word cells = orior_raster_cells(config->width, config->height, config->depth);
    if (cells == 0u)
    {
        return 0;
    }
    const embed_word alignments = (corpus_len - needle_len) + 1u;

    unsigned long long occurrences[256];
    for (embed_word symbol = 0u; symbol < 256u; symbol += 1u)
    {
        occurrences[symbol] = 0u;
    }
    for (embed_word at = 0u; at < corpus_len; at += 1u)
    {
        occurrences[corpus[at]] += 1u;
    }

    DeviceVolumeConfig plan;
    plan.width = config->width;
    plan.height = config->height;
    plan.depth = config->depth;
    plan.layout = (int)config->layout;
    plan.channel = (int)config->channel;
    plan.reduce = (int)config->reduce;
    plan.gain = config->gain;

    DeviceProbe staged[16];
    if (probe_count > 16u)
    {
        return 0;
    }
    for (embed_word index = 0u; index < probe_count; index += 1u)
    {
        staged[index].origin = probes[index].origin;
        staged[index].step = probes[index].step;
        staged[index].length = probes[index].length;
    }

    // The staging starts at the reduction's identity. The narrowing pass turns any untouched cell back into empty, the
    // same bytes the host's first-arrival fill writes
    const unsigned int identity = (config->reduce == ORIOR_REDUCE_MAX) ? 0u : 0xFFFFFFFFu;
    TesseraJobCells list;
    tessera_job_cells_begun(&list, RASTER_PLACE);
    RasterCells taken;
    int ok = raster_cells_taken(&list, cells, identity, corpus, corpus_len, needle, needle_len, staged, probe_count,
                                occurrences, &taken);
    int error = 0;
    if (ok != 0)
    {
        const unsigned int threads = 256u;
        const unsigned int blocks = (unsigned int)((alignments + threads - 1u) / threads);
        PLATFORM_DEVICE_LAUNCH(render_volume, blocks, threads, 0u, taken.staging, taken.error, plan, taken.corpus,
                               (unsigned long long)corpus_len, taken.needle, (unsigned long long)needle_len,
                               taken.probes, (unsigned long long)probe_count, taken.occurrences,
                               (unsigned long long)corpus_len);
        ok = (platform_device_waited()) && tessera_job_crossed_out(&error, taken.error, EMBED_SIZEOF(int));
    }
    // The layout errored on this configuration, exactly as the host returns 0 without writing a volume
    ok = ok && (error == 0) && raster_cells_narrowed(taken.staging, cells, identity, voxels);
    tessera_job_cells_given(&list);
    return ok;
}

extern "C" int orior_raster_device(embed_u8 *pixels, const OriorRasterConfig *config, const embed_u8 *corpus,
                                   embed_word corpus_len, const embed_u8 *needle, embed_word needle_len,
                                   const OriorRasterProbe *probes, embed_word probe_count)
{
    if ((pixels == EMBED_NULL) || (config == EMBED_NULL) || (corpus == EMBED_NULL) || (needle == EMBED_NULL) ||
        (needle_len == 0u) || (needle_len > corpus_len))
    {
        return 0;
    }
    if ((probes == EMBED_NULL) && (probe_count != 0u))
    {
        return 0;
    }
    if (orior_raster_device_available() == 0)
    {
        return 0;
    }

    const embed_word cells = orior_raster_cells(config->width, config->height, 1u);
    if (cells == 0u)
    {
        return 0;
    }
    const embed_word alignments = (corpus_len - needle_len) + 1u;

    /* The host builds the census and uploads it. It is one pass over the corpus either way, and a
     * build here would add a second reduction to grade against that of the host. */
    unsigned long long occurrences[256];
    for (embed_word symbol = 0u; symbol < 256u; symbol += 1u)
    {
        occurrences[symbol] = 0u;
    }
    for (embed_word at = 0u; at < corpus_len; at += 1u)
    {
        occurrences[corpus[at]] += 1u;
    }

    DeviceConfig plan;
    plan.width = config->width;
    plan.height = config->height;
    plan.layout = (int)config->layout;
    plan.channel = (int)config->channel;
    plan.reduce = (int)config->reduce;
    plan.gain = config->gain;

    DeviceProbe staged[16];
    if (probe_count > 16u)
    {
        return 0;
    }
    for (embed_word index = 0u; index < probe_count; index += 1u)
    {
        staged[index].origin = probes[index].origin;
        staged[index].step = probes[index].step;
        staged[index].length = probes[index].length;
    }

    // An empty cell is the identity for whichever reduction runs. The host marks which cells an arrival reached. Here
    // the staging starts at the identity and the narrowing pass turns any untouched cell back into empty
    const unsigned int identity = (config->reduce == ORIOR_REDUCE_MAX) ? 0u : 0xFFFFFFFFu;
    TesseraJobCells list;
    tessera_job_cells_begun(&list, RASTER_PLACE);
    RasterCells taken;
    int ok = raster_cells_taken(&list, cells, identity, corpus, corpus_len, needle, needle_len, staged, probe_count,
                                occurrences, &taken);
    if (ok != 0)
    {
        const unsigned int threads = 256u;
        const unsigned int blocks = (unsigned int)((alignments + threads - 1u) / threads);
        PLATFORM_DEVICE_LAUNCH(render_alignments, blocks, threads, 0u, taken.staging, plan, taken.corpus,
                               (unsigned long long)corpus_len, taken.needle, (unsigned long long)needle_len,
                               taken.probes, (unsigned long long)probe_count, taken.occurrences,
                               (unsigned long long)corpus_len);
        ok = platform_device_waited();
    }
    ok = ok && raster_cells_narrowed(taken.staging, cells, identity, pixels);
    tessera_job_cells_given(&list);
    return ok;
}
