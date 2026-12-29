// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_detector_structure.cu: structure
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "noise_detector_internal.h"

// a 128 bit value times a factor, limited to 128 bits
#if defined(__CUDACC__)
__device__ static void noise_wide_scaled(unsigned long long low, unsigned long long high, unsigned long long factor,
                                         unsigned long long *scaled)
{
    scaled[0] = low * factor;
    scaled[1] = __umul64hi(low, factor) + (high * factor);
}
#endif

// One thread for each voxel and its x neighbor. Their totals over the frames give the level bin, M and q of the pair.
// Then at each lag, the kernel sums the frame pairs of the pair and their y. It adds the nine sums to the lag and bin
// once.
PLATFORM_DEVICE_KERNEL(noise_structure_kernel, const unsigned short *lanes, unsigned long long frames,
                       unsigned long long voxels, unsigned long long width, unsigned int first_bin,
                       unsigned int past_bin, unsigned long long *sums)
#if defined(__CUDACC__)
{
    __shared__ unsigned long long cells[NOISE_STRUCTURE_CELLS];
    for (unsigned int entry = threadIdx.x; entry < NOISE_STRUCTURE_CELLS; entry += blockDim.x)
    {
        cells[entry] = 0ULL;
    }
    __syncthreads();
    const unsigned long long jump = (unsigned long long)gridDim.x * blockDim.x;
    for (unsigned long long voxel = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x; voxel < voxels;
         voxel += jump)
    {
        if (((voxel % width) + 1ULL) >= width)
        {
            continue;
        }
        unsigned long long own = 0ULL;
        unsigned long long beside = 0ULL;
        for (unsigned long long frame = 0ULL; frame < frames; frame += 1ULL)
        {
            own += lanes[(frame * voxels) + voxel];
            beside += lanes[(frame * voxels) + voxel + 1ULL];
        }
        // the pair's mean level is (own + beside) / (2 T), and its bin that over 8
        const unsigned long long level_bin = (own + beside) / (16ULL * frames);
        if ((level_bin < first_bin) || (level_bin >= past_bin))
        {
            continue;
        }
        const unsigned long long apart = (own > beside) ? (own - beside) : (beside - own);
        // apart is at max `65535 T`, below `2^32` for the frames that the bound admits. Q fits one word, and M is at
        // max twice that. Each product below stays inside 128 bits, as its low and high words
        const unsigned long long along = apart * apart;
        const unsigned long long level = own + beside;
        const unsigned long long along_square[2] = {along * along, __umul64hi(along, along)};
        const unsigned long long level_square[2] = {level * level, __umul64hi(level, level)};
        const unsigned long long level_along[2] = {level * along, __umul64hi(level, along)};
        for (unsigned int lag = 0u; lag < NOISE_FLICKER_LAGS; lag += 1u)
        {
            const unsigned long long later = (1ULL << lag) * voxels;
            unsigned long long count = 0ULL;
            unsigned long long measured = 0ULL;
            for (unsigned long long frame = 0ULL; (frame + (1ULL << lag)) < frames; frame += 1ULL)
            {
                const unsigned long long early = (frame * voxels) + voxel;
                const long long moved = ((long long)lanes[early + later] - (long long)lanes[early]) -
                                        ((long long)lanes[early + later + 1ULL] - (long long)lanes[early + 1ULL]);
                count += 1ULL;
                // a square is never negative. It re-signs to unsigned long long exactly
                measured += (unsigned long long)(moved * moved);
            }
            if (count == 0ULL)
            {
                continue;
            }
            unsigned long long *const cell =
                &cells[((lag * NOISE_STRUCTURE_BINS) + (unsigned int)(level_bin - first_bin)) * NOISE_STRUCTURE_WORDS];
            unsigned long long scaled[2];
            atomicAdd(&cell[NOISE_STRUCTURE_PAIRS], count);
            noise_wide_atomic_add(&cell[NOISE_STRUCTURE_LEVEL], count * level, __umul64hi(count, level));
            noise_wide_scaled(level_square[0], level_square[1], count, scaled);
            noise_wide_atomic_add(&cell[NOISE_STRUCTURE_LEVEL_SQUARE], scaled[0], scaled[1]);
            noise_wide_atomic_add(&cell[NOISE_STRUCTURE_ALONG], count * along, __umul64hi(count, along));
            noise_wide_scaled(along_square[0], along_square[1], count, scaled);
            noise_wide_atomic_add(&cell[NOISE_STRUCTURE_ALONG_SQUARE], scaled[0], scaled[1]);
            noise_wide_scaled(level_along[0], level_along[1], count, scaled);
            noise_wide_atomic_add(&cell[NOISE_STRUCTURE_LEVEL_ALONG], scaled[0], scaled[1]);
            noise_wide_atomic_add(&cell[NOISE_STRUCTURE_MEASURED], measured, 0ULL);
            noise_wide_atomic_add(&cell[NOISE_STRUCTURE_LEVEL_MEASURED], level * measured, __umul64hi(level, measured));
            noise_wide_atomic_add(&cell[NOISE_STRUCTURE_CROSS], along * measured, __umul64hi(along, measured));
        }
    }
    __syncthreads();
    for (unsigned int entry = threadIdx.x; entry < (NOISE_FLICKER_LAGS * NOISE_STRUCTURE_BINS); entry += blockDim.x)
    {
        const unsigned long long *const cell = &cells[entry * NOISE_STRUCTURE_WORDS];
        unsigned long long *const sum = &sums[entry * NOISE_STRUCTURE_WORDS];
        if (cell[NOISE_STRUCTURE_PAIRS] == 0ULL)
        {
            continue;
        }
        atomicAdd(&sum[NOISE_STRUCTURE_PAIRS], cell[NOISE_STRUCTURE_PAIRS]);
        for (unsigned int word = NOISE_STRUCTURE_LEVEL; word < NOISE_STRUCTURE_WORDS; word += 2u)
        {
            noise_wide_atomic_add(&sum[word], cell[word], cell[word + 1u]);
        }
    }
}
#endif

// a 128 bit sum from its low and high words
void noise_exact_words(OriorExactInteger *value, const unsigned long long *words)
{
    NoiseWide wide;
    wide.low = words[0];
    wide.high = words[1];
    noise_exact_wide(value, &wide);
}

// pooled gains a bin's centerd sum N sum u v - sum u sum v, exactly
static int noise_centerd_add(OriorExactInteger *pooled, const OriorExactInteger *count, const OriorExactInteger *first,
                             const OriorExactInteger *second, const OriorExactInteger *product)
{
    OriorExactInteger term;
    return noise_exact_add_product(pooled, count, product) &&
           (orior_exact_multiply(first, second, &term) == ORIOR_EXACT_OK) &&
           (orior_exact_subtract(pooled, &term, pooled) == ORIOR_EXACT_OK);
}

extern "C" long noise_structure_volume(const unsigned short *volume, const unsigned long long extent[4],
                                       const NoiseSettings *settings, NoiseStructureMeasurement *measurement,
                                       unsigned int place, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return NOISE_DETECTOR_ERROR;
    }
    if (!NOISE_DETECTOR_CHECK(noise_settings_valid(settings) &&
                                  ((noise_past_bin(settings) - noise_first_bin(settings)) <= NOISE_STRUCTURE_BINS) &&
                                  (volume != EMBED_NULL) && (extent != EMBED_NULL) && (measurement != EMBED_NULL),
                              volume, error, ENGINE_ERROR_REQUEST))
    {
        return NOISE_DETECTOR_ERROR;
    }
    const unsigned long long frames = extent[0];
    const unsigned long long voxels = extent[1] * extent[2] * extent[3];
    const unsigned long long width = extent[3];
    int bounded =
        (frames >= 2ULL) && (frames <= 65536ULL) && (width >= 2ULL) && (voxels != 0ULL) && (frames <= (~0ULL / voxels));
    // every sum is at max the frame pairs times the widest q^2, (65535 T)^4, which must stay below 2^128. The
    // widest q y, (65535 T)^2 131070^2, is no wider for T of 2 or more
    OriorExactInteger bound;
    OriorExactInteger factor;
    noise_exact_word(&bound, frames * voxels);
    noise_exact_word(&factor, 65535ULL * frames);
    for (unsigned int power = 0u; bounded && (power < 4u); power += 1u)
    {
        bounded = orior_exact_multiply(&bound, &factor, &bound) == ORIOR_EXACT_OK;
    }
    for (unsigned int limb = 4u; bounded && (limb < ORIOR_EXACT_LIMBS); limb += 1u)
    {
        bounded = bound.limb[limb] == 0u;
    }
    if (!NOISE_DETECTOR_CHECK(bounded, extent, error, ENGINE_ERROR_REQUEST))
    {
        return NOISE_DETECTOR_ERROR;
    }
    const unsigned long long lane_bytes = frames * voxels * EMBED_SIZEOF(unsigned short);
    const unsigned long long sum_bytes = (unsigned long long)NOISE_STRUCTURE_CELLS * EMBED_SIZEOF(unsigned long long);
    unsigned long long *const sums =
        (unsigned long long *)platform_cell_taken(sum_bytes, place, PLATFORM_TIER_TEMPORARY);
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, place);
    unsigned short *device_lanes = EMBED_NULL;
    unsigned long long *device_sums = EMBED_NULL;
    int ok = NOISE_DETECTOR_CHECK(sums != EMBED_NULL, &sums, error, ENGINE_ERROR_RESOURCE) &&
             noise_lanes_crossed(&cells, volume, lane_bytes, sum_bytes, &device_lanes, &device_sums, error);
    if (ok != 0)
    {
        const unsigned long long needed = (voxels + NOISE_DETECTOR_THREADS - 1ULL) / NOISE_DETECTOR_THREADS;
        const unsigned int blocks = (unsigned int)((needed < 65536ULL) ? needed : 65536ULL);
        PLATFORM_DEVICE_LAUNCH(noise_structure_kernel, blocks, NOISE_DETECTOR_THREADS, 0u, device_lanes, frames, voxels,
                               width, noise_first_bin(settings), noise_past_bin(settings), device_sums);
        ok = NOISE_DETECTOR_STATUS_CHECK(!platform_device_waited(), device_sums, error) &&
             NOISE_DETECTOR_CHECK(tessera_job_crossed_out(sums, device_sums, sum_bytes), sums, error,
                                  ENGINE_ERROR_RESOURCE);
    }
    tessera_job_cells_given(&cells);
    if (ok == 0)
    {
        platform_cell_released(sums, place);
        return NOISE_DETECTOR_ERROR;
    }
    // the call stores the 28 exact integers of the measurement off the stack
    NoiseStructureMeasurement *const read = (NoiseStructureMeasurement *)platform_cell_taken(
        (unsigned long long)(EMBED_SIZEOF(NoiseStructureMeasurement)), place, PLATFORM_TIER_TEMPORARY);
    if (!NOISE_DETECTOR_CHECK(read != EMBED_NULL, &read, error, ENGINE_ERROR_RESOURCE))
    {
        platform_cell_released(sums, place);
        return NOISE_DETECTOR_ERROR;
    }
    int formed = 1;
    // a bin's sums as exact integers: N, then M, M^2, q, q^2, M q, y, M y and q y
    OriorExactInteger count;
    OriorExactInteger level;
    OriorExactInteger level_square;
    OriorExactInteger along;
    OriorExactInteger along_square;
    OriorExactInteger level_along;
    OriorExactInteger measured;
    OriorExactInteger level_measured;
    OriorExactInteger cross;
    // the centerd sums pooled over the bins: MM, QQ, MQ, MY and QY
    OriorExactInteger centerd[NOISE_STRUCTURE_CENTERD];
    OriorExactInteger term;
    OriorExactInteger numerator;
    OriorExactInteger denominator;
    OriorExactInteger total_along;
    OriorExactInteger total_measured;
    OriorExactInteger scale;
    // D_a is per (L - L_x)^2 = q / T^2. The level scale is T^2
    noise_exact_word(&scale, frames * frames);
    for (unsigned int lag = 0u; formed && (lag < NOISE_FLICKER_LAGS); lag += 1u)
    {
        unsigned long long pairs = 0ULL;
        for (unsigned int entry = 0u; entry < NOISE_STRUCTURE_CENTERD; entry += 1u)
        {
            orior_exact_zero(&centerd[entry]);
        }
        orior_exact_zero(&total_along);
        orior_exact_zero(&total_measured);
        for (unsigned int level_bin = 0u; formed && (level_bin < NOISE_STRUCTURE_BINS); level_bin += 1u)
        {
            const unsigned long long *const cell =
                &sums[((lag * NOISE_STRUCTURE_BINS) + level_bin) * NOISE_STRUCTURE_WORDS];
            pairs += cell[NOISE_STRUCTURE_PAIRS];
            noise_exact_word(&count, cell[NOISE_STRUCTURE_PAIRS]);
            noise_exact_words(&level, &cell[NOISE_STRUCTURE_LEVEL]);
            noise_exact_words(&level_square, &cell[NOISE_STRUCTURE_LEVEL_SQUARE]);
            noise_exact_words(&along, &cell[NOISE_STRUCTURE_ALONG]);
            noise_exact_words(&along_square, &cell[NOISE_STRUCTURE_ALONG_SQUARE]);
            noise_exact_words(&level_along, &cell[NOISE_STRUCTURE_LEVEL_ALONG]);
            noise_exact_words(&measured, &cell[NOISE_STRUCTURE_MEASURED]);
            noise_exact_words(&level_measured, &cell[NOISE_STRUCTURE_LEVEL_MEASURED]);
            noise_exact_words(&cross, &cell[NOISE_STRUCTURE_CROSS]);
            formed = noise_centerd_add(&centerd[0], &count, &level, &level, &level_square) &&
                     noise_centerd_add(&centerd[1], &count, &along, &along, &along_square) &&
                     noise_centerd_add(&centerd[2], &count, &level, &along, &level_along) &&
                     noise_centerd_add(&centerd[3], &count, &level, &measured, &level_measured) &&
                     noise_centerd_add(&centerd[4], &count, &along, &measured, &cross) &&
                     (orior_exact_add(&total_along, &along, &total_along) == ORIOR_EXACT_OK) &&
                     (orior_exact_add(&total_measured, &measured, &total_measured) == ORIOR_EXACT_OK);
        }
        // q's slope with M fixed: Num = MM QY - MQ MY over Den = MM QQ - MQ^2
        formed = formed && (orior_exact_multiply(&centerd[0], &centerd[1], &denominator) == ORIOR_EXACT_OK) &&
                 (orior_exact_multiply(&centerd[2], &centerd[2], &term) == ORIOR_EXACT_OK) &&
                 (orior_exact_subtract(&denominator, &term, &denominator) == ORIOR_EXACT_OK) &&
                 (orior_exact_multiply(&centerd[0], &centerd[4], &numerator) == ORIOR_EXACT_OK) &&
                 (orior_exact_multiply(&centerd[2], &centerd[3], &term) == ORIOR_EXACT_OK) &&
                 (orior_exact_subtract(&numerator, &term, &numerator) == ORIOR_EXACT_OK);
        if (formed == 0)
        {
            break;
        }
        read->pairs[lag] = pairs;
        // the pooled centerd sums are the entries of a Gram matrix. MM QQ - MQ^2 is never negative, and it is 0
        // only where every bin's centerd q is one multiple of its centerd M
        read->read[lag] = denominator.sign > 0;
        orior_exact_zero(&read->slope[lag]);
        orior_exact_zero(&read->slope_denominator[lag]);
        orior_exact_zero(&read->intercept[lag]);
        orior_exact_zero(&read->intercept_denominator[lag]);
        if (read->read[lag] == 0)
        {
            continue;
        }
        // the intercept in q's units: (sum Y Den - Num sum A) / (sum N Den)
        noise_exact_word(&count, pairs);
        formed = (orior_exact_multiply(&numerator, &scale, &read->slope[lag]) == ORIOR_EXACT_OK) &&
                 (orior_exact_multiply(&total_measured, &denominator, &read->intercept[lag]) == ORIOR_EXACT_OK) &&
                 (orior_exact_multiply(&numerator, &total_along, &term) == ORIOR_EXACT_OK) &&
                 (orior_exact_subtract(&read->intercept[lag], &term, &read->intercept[lag]) == ORIOR_EXACT_OK) &&
                 (orior_exact_multiply(&count, &denominator, &read->intercept_denominator[lag]) == ORIOR_EXACT_OK);
        read->slope_denominator[lag] = denominator;
    }
    platform_cell_released(sums, place);
    if (!NOISE_DETECTOR_CHECK(formed, read, error, ENGINE_ERROR_RESOURCE))
    {
        platform_cell_released(read, place);
        return NOISE_DETECTOR_ERROR;
    }
    *measurement = *read;
    platform_cell_released(read, place);
    return 0L;
}
