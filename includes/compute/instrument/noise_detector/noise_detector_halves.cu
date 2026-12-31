// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_detector_halves.cu: halves
#include "memoria_operor/memoria_operor.h"
#include "noise_detector_internal.h"
#include "platform/platform.h"
#include "platform/platform_device.h"

// One thread a camera pixel: its values in the planes below the middle and in those from it up, each summed over the
// frames.
PLATFORM_DEVICE_KERNEL(noise_halves_kernel, const unsigned short *lanes, unsigned long long frames,
                       unsigned long long depth, unsigned long long pixels, unsigned long long *sums)
#if defined(__CUDACC__)
{
    __shared__ unsigned long long cells[NOISE_HALVES_SUMS];
    for (unsigned int entry = threadIdx.x; entry < NOISE_HALVES_SUMS; entry += blockDim.x)
    {
        cells[entry] = 0ULL;
    }
    __syncthreads();
    const unsigned long long voxels = depth * pixels;
    const unsigned long long middle = depth / 2ULL;
    const unsigned long long jump = (unsigned long long)gridDim.x * blockDim.x;
    for (unsigned long long pixel = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x; pixel < pixels;
         pixel += jump)
    {
        unsigned long long lower = 0ULL;
        unsigned long long upper = 0ULL;
        for (unsigned long long frame = 0ULL; frame < frames; frame += 1ULL)
        {
            for (unsigned long long z = 0ULL; z < depth; z += 1ULL)
            {
                const unsigned long long value = lanes[(frame * voxels) + (z * pixels) + pixel];
                lower += (z < middle) ? value : 0ULL;
                upper += (z < middle) ? 0ULL : value;
            }
        }
        atomicAdd(&cells[NOISE_HALVES_LOWER], lower);
        atomicAdd(&cells[NOISE_HALVES_UPPER], upper);
        noise_wide_atomic_add(&cells[NOISE_HALVES_PRODUCT], lower * upper, __umul64hi(lower, upper));
    }
    __syncthreads();
    if (threadIdx.x == 0u)
    {
        atomicAdd(&sums[NOISE_HALVES_LOWER], cells[NOISE_HALVES_LOWER]);
        atomicAdd(&sums[NOISE_HALVES_UPPER], cells[NOISE_HALVES_UPPER]);
        noise_wide_atomic_add(&sums[NOISE_HALVES_PRODUCT], cells[NOISE_HALVES_PRODUCT],
                              cells[NOISE_HALVES_PRODUCT + 1u]);
    }
}
#endif

extern "C" long noise_halves_volume(const unsigned short *volume, const unsigned long long extent[4],
                                    NoiseHalvesMeasurement *measurement, unsigned int place, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return NOISE_DETECTOR_ERROR;
    }
    if (!NOISE_DETECTOR_CHECK((volume != EMBED_NULL) && (extent != EMBED_NULL) && (measurement != EMBED_NULL), volume,
                              error, ENGINE_ERROR_REQUEST))
    {
        return NOISE_DETECTOR_ERROR;
    }
    const unsigned long long frames = extent[0];
    const unsigned long long depth = extent[1];
    const unsigned long long voxels = noise_frame_voxels(extent);
    // no wrap: the frame has its voxels in a word, and the pixels are fewer
    const unsigned long long pixels = (voxels != 0ULL) ? (extent[2] * extent[3]) : 0ULL;
    // sum lo and sum hi are at max the voxel-frames times 65535, below 2^64. Sum lo hi is at max that times one
    // pixel's frames and planes times 65535, below 2^128 with it
    const int bounded = (depth >= 2ULL) && (frames != 0ULL) && (voxels != 0ULL) && (frames <= (~0ULL / voxels)) &&
                        ((frames * voxels) <= (~0ULL / 65535ULL));
    if (!NOISE_DETECTOR_CHECK(bounded, extent, error, ENGINE_ERROR_REQUEST))
    {
        return NOISE_DETECTOR_ERROR;
    }
    const unsigned long long lane_bytes = frames * voxels * EMBED_SIZEOF(unsigned short);
    const unsigned long long sum_bytes = (unsigned long long)NOISE_HALVES_SUMS * EMBED_SIZEOF(unsigned long long);
    unsigned long long sums[NOISE_HALVES_SUMS];
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, place);
    unsigned short *device_lanes = EMBED_NULL;
    unsigned long long *device_sums = EMBED_NULL;
    int ok = noise_lanes_crossed(&cells, volume, lane_bytes, sum_bytes, &device_lanes, &device_sums, error);
    if (ok != 0)
    {
        const unsigned long long needed = (pixels + NOISE_DETECTOR_THREADS - 1ULL) / NOISE_DETECTOR_THREADS;
        const unsigned int blocks = (unsigned int)((needed < 65536ULL) ? needed : 65536ULL);
        PLATFORM_DEVICE_LAUNCH(noise_halves_kernel, blocks, NOISE_DETECTOR_THREADS, 0u, device_lanes, frames, depth,
                               pixels, device_sums);
        ok = NOISE_DETECTOR_STATUS_CHECK(!platform_device_waited(), device_sums, error) &&
             NOISE_DETECTOR_CHECK(tessera_job_crossed_out(sums, device_sums, sum_bytes), sums, error,
                                  ENGINE_ERROR_RESOURCE);
    }
    tessera_job_cells_given(&cells);
    if (ok == 0)
    {
        return NOISE_DETECTOR_ERROR;
    }
    NoiseHalvesMeasurement read;
    OriorExactInteger lower;
    OriorExactInteger upper;
    OriorExactInteger count;
    OriorExactInteger term;
    noise_exact_word(&lower, sums[NOISE_HALVES_LOWER]);
    noise_exact_word(&upper, sums[NOISE_HALVES_UPPER]);
    noise_exact_words(&read.covariance, &sums[NOISE_HALVES_PRODUCT]);
    noise_exact_word(&count, pixels);
    // P sum lo hi - sum lo sum hi over P^2 n_lo n_hi, then sum (lo + hi) over P T Z
    const unsigned long long middle = depth / 2ULL;
    int formed = (orior_exact_multiply(&read.covariance, &count, &read.covariance) == ORIOR_EXACT_OK) &&
                 (orior_exact_multiply(&lower, &upper, &term) == ORIOR_EXACT_OK) &&
                 (orior_exact_subtract(&read.covariance, &term, &read.covariance) == ORIOR_EXACT_OK) &&
                 (orior_exact_multiply(&count, &count, &read.covariance_denominator) == ORIOR_EXACT_OK) &&
                 (orior_exact_add(&lower, &upper, &read.level) == ORIOR_EXACT_OK);
    noise_exact_word(&term, frames * middle);
    formed = formed && (orior_exact_multiply(&read.covariance_denominator, &term, &read.covariance_denominator) ==
                        ORIOR_EXACT_OK);
    noise_exact_word(&term, frames * (depth - middle));
    formed = formed && (orior_exact_multiply(&read.covariance_denominator, &term, &read.covariance_denominator) ==
                        ORIOR_EXACT_OK);
    noise_exact_word(&term, frames * depth);
    formed = formed && (orior_exact_multiply(&count, &term, &read.level_denominator) == ORIOR_EXACT_OK);
    if (!NOISE_DETECTOR_CHECK(formed, &read, error, ENGINE_ERROR_RESOURCE))
    {
        return NOISE_DETECTOR_ERROR;
    }
    *measurement = read;
    return 0L;
}

extern "C" long noise_flicker_volume(const unsigned short *volume, const unsigned long long extent[4],
                                     const NoiseSettings *settings, unsigned long long per_mille[NOISE_FLICKER_LAGS],
                                     unsigned long long neighbor_per_mille[NOISE_FLICKER_LAGS], unsigned int place,
                                     EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return NOISE_DETECTOR_ERROR;
    }
    unsigned long long *const sums = (unsigned long long *)platform_cell_taken(
        (unsigned long long)((embed_word)NOISE_FLICKER_CELLS * EMBED_SIZEOF(unsigned long long)), place,
        PLATFORM_TIER_TEMPORARY);
    int ok = NOISE_DETECTOR_CHECK(noise_settings_valid(settings) && (volume != EMBED_NULL) && (extent != EMBED_NULL) &&
                                      (per_mille != EMBED_NULL) && (neighbor_per_mille != EMBED_NULL),
                                  volume, error, ENGINE_ERROR_REQUEST) &&
             NOISE_DETECTOR_CHECK(sums != EMBED_NULL, &sums, error, ENGINE_ERROR_RESOURCE) &&
             (noise_flicker_sample(volume, extent, sums, place, error) == 0L);
    if (ok != 0)
    {
        unsigned long long pooled[NOISE_FLICKER_LAGS][NOISE_FLICKER_SUMS];
        noise_flicker_pooled(sums, settings, pooled);
        for (unsigned int lag = 0u; lag < NOISE_FLICKER_LAGS; lag += 1u)
        {
            if (noise_per_mille(pooled[lag][NOISE_FLICKER_SQUARES], pooled[lag][NOISE_FLICKER_PAIRS],
                                pooled[0][NOISE_FLICKER_SQUARES], pooled[0][NOISE_FLICKER_PAIRS], &per_mille[lag]) == 0)
            {
                per_mille[lag] = 0ULL;
            }
            if (noise_per_mille(pooled[lag][NOISE_FLICKER_NEIGHBOR_SQUARES], pooled[lag][NOISE_FLICKER_NEIGHBOR_PAIRS],
                                pooled[0][NOISE_FLICKER_NEIGHBOR_SQUARES], pooled[0][NOISE_FLICKER_NEIGHBOR_PAIRS],
                                &neighbor_per_mille[lag]) == 0)
            {
                neighbor_per_mille[lag] = 0ULL;
            }
        }
    }
    platform_cell_released(sums, place);
    return (ok != 0) ? 0L : NOISE_DETECTOR_ERROR;
}

extern "C" long noise_lines_volume(const unsigned short *volume, const unsigned long long extent[4],
                                   const NoiseSettings *settings, long long readings[NOISE_PLANE_READINGS],
                                   unsigned int place, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return NOISE_DETECTOR_ERROR;
    }
    NoiseLineCell *const cells = (NoiseLineCell *)platform_cell_taken(
        (unsigned long long)((embed_word)NOISE_LINE_CELLS * EMBED_SIZEOF(NoiseLineCell)), place,
        PLATFORM_TIER_TEMPORARY);
    // four exact integers, stored apart from the stack
    NoisePlanePool *const pool = (NoisePlanePool *)platform_cell_taken(
        (unsigned long long)(EMBED_SIZEOF(NoisePlanePool)), place, PLATFORM_TIER_TEMPORARY);
    NoiseStaticPool still;
    // a volume read alone writes no plane table and so needs no name
    int ok =
        NOISE_DETECTOR_CHECK(noise_settings_valid(settings) && (volume != EMBED_NULL) && (extent != EMBED_NULL) &&
                                 (readings != EMBED_NULL),
                             volume, error, ENGINE_ERROR_REQUEST) &&
        NOISE_DETECTOR_CHECK((cells != EMBED_NULL) && (pool != EMBED_NULL), &cells, error, ENGINE_ERROR_RESOURCE) &&
        (noise_lines_sample(volume, extent, settings, cells, pool, &still, EMBED_NULL, EMBED_NULL, place, error) == 0L);
    if (ok != 0)
    {
        int valid[NOISE_PLANE_READINGS];
        noise_planes_readings(pool, readings, valid);
        noise_static_readings(&still, &readings[NOISE_STATIC_ROWS], &valid[NOISE_STATIC_ROWS]);
    }
    platform_cell_released(cells, place);
    platform_cell_released(pool, place);
    return (ok != 0) ? 0L : NOISE_DETECTOR_ERROR;
}

extern "C" long noise_neighbors_volume(const unsigned short *volume, const unsigned long long extent[4],
                                       const NoiseSettings *settings, long long per_mille[NOISE_NEIGHBOR_RADII],
                                       unsigned int place, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return NOISE_DETECTOR_ERROR;
    }
    unsigned long long *const sums = (unsigned long long *)platform_cell_taken(
        (unsigned long long)((embed_word)NOISE_NEIGHBORS_CELLS * EMBED_SIZEOF(unsigned long long)), place,
        PLATFORM_TIER_TEMPORARY);
    int ok = NOISE_DETECTOR_CHECK(noise_settings_valid(settings) && (volume != EMBED_NULL) && (extent != EMBED_NULL) &&
                                      (per_mille != EMBED_NULL),
                                  volume, error, ENGINE_ERROR_REQUEST) &&
             NOISE_DETECTOR_CHECK(sums != EMBED_NULL, &sums, error, ENGINE_ERROR_RESOURCE) &&
             (noise_neighbors_sample(volume, extent, sums, place, error) == 0L);
    for (unsigned int radius = 0u; ok && (radius < NOISE_NEIGHBOR_RADII); radius += 1u)
    {
        // each radius's sums pooled over the levels of the settings
        unsigned long long pooled[NOISE_NEIGHBORS_SUMS];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = pooled, .bytes = EMBED_SIZEOF(pooled), .val = 0);
        for (unsigned int level_bin = noise_first_bin(settings); level_bin < noise_past_bin(settings); level_bin += 1u)
        {
            for (unsigned int sum = 0u; sum < NOISE_NEIGHBORS_SUMS; sum += 1u)
            {
                pooled[sum] += sums[(((radius * NOISE_LEVEL_BINS) + level_bin) * NOISE_NEIGHBORS_SUMS) + sum];
            }
        }
        if (noise_neighbors_per_mille(pooled, &per_mille[radius]) == 0)
        {
            per_mille[radius] = 0LL;
        }
    }
    platform_cell_released(sums, place);
    return (ok != 0) ? 0L : NOISE_DETECTOR_ERROR;
}

extern "C" long noise_clips_volume(const unsigned short *volume, const unsigned long long extent[4],
                                   const NoiseSettings *settings, unsigned long long counts[NOISE_CLIPS_COUNTS],
                                   unsigned int box[NOISE_CLIPS_BOX], unsigned long long spikes[NOISE_SPIKE_SUMS],
                                   unsigned int place, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return NOISE_DETECTOR_ERROR;
    }
    NoiseClips *const clips = (NoiseClips *)platform_cell_taken((unsigned long long)(EMBED_SIZEOF(NoiseClips)), place,
                                                                PLATFORM_TIER_TEMPORARY);
    int ok = NOISE_DETECTOR_CHECK(noise_settings_valid(settings) && (volume != EMBED_NULL) && (extent != EMBED_NULL) &&
                                      (counts != EMBED_NULL) && (box != EMBED_NULL) && (spikes != EMBED_NULL),
                                  volume, error, ENGINE_ERROR_REQUEST) &&
             NOISE_DETECTOR_CHECK(clips != EMBED_NULL, &clips, error, ENGINE_ERROR_RESOURCE) &&
             (noise_clips_sample(volume, extent, clips, place, error) == 0L);
    if (ok != 0)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = counts, .src = clips->counts, .bytes = EMBED_SIZEOF(clips->counts));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = box, .src = clips->box, .bytes = EMBED_SIZEOF(clips->box));
        noise_spikes_pooled(clips, settings, spikes);
    }
    platform_cell_released(clips, place);
    return (ok != 0) ? 0L : NOISE_DETECTOR_ERROR;
}

extern "C" unsigned long long noise_read_bytes(NoiseRead read, const unsigned long long extent[4])
{
    const unsigned long long frames = extent[0];
    const unsigned long long voxels = noise_frame_voxels(extent);
    const unsigned long long lanes = platform_cell_bytes(frames * voxels * EMBED_SIZEOF(unsigned short));
    const unsigned long long word = EMBED_SIZEOF(unsigned long long);
    if (read == NOISE_READ_LINES)
    {
        // the lanes and the mask cross in, beside the seven sums of the longer of the rows and the columns
        const unsigned long long frame_pairs = (frames != 0ULL) ? (frames - 1ULL) : 0ULL;
        const unsigned long long longer = (extent[2] > extent[3]) ? extent[2] : extent[3];
        const unsigned long long line = platform_cell_bytes(frame_pairs * extent[1] * longer * word);
        return lanes + platform_cell_bytes(voxels) + (7ULL * line);
    }
    if (read == NOISE_READ_CLIPS)
    {
        return lanes + platform_cell_bytes(NOISE_CLIPS_BOX * EMBED_SIZEOF(unsigned int)) +
               platform_cell_bytes(NOISE_CLIPS_COUNTS * word) + (2ULL * platform_cell_bytes(NOISE_VALUES * word)) +
               platform_cell_bytes(NOISE_SPIKE_CELLS * word);
    }
    // the other reads cross the lanes in beside one cell of sums
    const unsigned long long sums[NOISE_READ_HALVES + 1u] = {NOISE_FLICKER_CELLS,   0ULL,
                                                             NOISE_NEIGHBORS_CELLS, 0ULL,
                                                             NOISE_CROSSTALK_CELLS, NOISE_CHARGE_SUMS,
                                                             NOISE_STRUCTURE_CELLS, NOISE_HALVES_SUMS};
    return lanes + platform_cell_bytes(sums[read] * word);
}

// one bit an axis of a box, frames (0), z, y and x (3)
#define NOISE_ROOT_AXIS(axis_) (1u << (axis_))

// the axes along which each term shares its value
static const unsigned int NOISE_ROOT_SHARED[NOISE_ROOT_TERMS] = {
    NOISE_ROOT_AXIS(3u), NOISE_ROOT_AXIS(2u), NOISE_ROOT_AXIS(2u) | NOISE_ROOT_AXIS(3u),
    NOISE_ROOT_AXIS(0u) | NOISE_ROOT_AXIS(1u), NOISE_ROOT_AXIS(1u)};

extern "C" void noise_root_extent(unsigned int term, const unsigned long long box[4], unsigned long long pattern[4])
{
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        const int unshared = (term < NOISE_ROOT_TERMS) && ((NOISE_ROOT_SHARED[term] & NOISE_ROOT_AXIS(axis)) == 0u);
        pattern[axis] = (unshared != 0) ? box[axis] : 1ULL;
    }
}
