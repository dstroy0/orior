// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_detector_crosstalk.cu: crosstalk and charge
#include "../../../platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"
#include "noise_detector_internal.h"

// One thread for each voxel. Along y and along x, where the voxel three steps on is inside the view, the kernel squares
// the difference of every frame pair. It multiplies that by the differences one, two and three steps on. It keeps the
// sign of each product by a sum of the raised and lowered products apart.
PLATFORM_DEVICE_KERNEL(noise_crosstalk_kernel, const unsigned short *lanes, unsigned long long frames,
                       unsigned long long depth, unsigned long long height, unsigned long long width,
                       unsigned long long *sums)
#if defined(__CUDACC__)
{
    __shared__ unsigned long long cells[NOISE_CROSSTALK_CELLS];
    for (unsigned int entry = threadIdx.x; entry < NOISE_CROSSTALK_CELLS; entry += blockDim.x)
    {
        cells[entry] = 0ULL;
    }
    __syncthreads();
    const unsigned long long voxels = depth * height * width;
    const unsigned long long jump = (unsigned long long)gridDim.x * blockDim.x;
    for (unsigned long long voxel = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x; voxel < voxels;
         voxel += jump)
    {
        const unsigned long long place[NOISE_CROSSTALK_AXES] = {(voxel / width) % height, voxel % width};
        const unsigned long long extent[NOISE_CROSSTALK_AXES] = {height, width};
        const unsigned long long stride[NOISE_CROSSTALK_AXES] = {width, 1ULL};
        for (unsigned int axis = 0u; axis < NOISE_CROSSTALK_AXES; axis += 1u)
        {
            if ((place[axis] + NOISE_CROSSTALK_STEPS) >= extent[axis])
            {
                continue;
            }
            unsigned long long run[NOISE_CROSSTALK_SUMS];
            for (unsigned int sum = 0u; sum < NOISE_CROSSTALK_SUMS; sum += 1u)
            {
                run[sum] = 0ULL;
            }
            for (unsigned long long frame = 0ULL; (frame + 1ULL) < frames; frame += 1ULL)
            {
                const unsigned long long early = (frame * voxels) + voxel;
                const unsigned long long late = early + voxels;
                const long long moved = (long long)lanes[late] - (long long)lanes[early];
                run[0] += 1ULL;
                // a square is never negative. It re-signs to unsigned long long exactly
                run[1] += (unsigned long long)(moved * moved);
                for (unsigned int step = 1u; step <= NOISE_CROSSTALK_STEPS; step += 1u)
                {
                    const unsigned long long apart = step * stride[axis];
                    const long long other = (long long)lanes[late + apart] - (long long)lanes[early + apart];
                    const long long product = moved * other;
                    // a product's magnitude re-signs to unsigned long long exactly
                    run[2u * step] += (product > 0LL) ? (unsigned long long)product : 0ULL;
                    run[(2u * step) + 1u] += (product < 0LL) ? (unsigned long long)(-product) : 0ULL;
                }
            }
            for (unsigned int sum = 0u; sum < NOISE_CROSSTALK_SUMS; sum += 1u)
            {
                if (run[sum] != 0ULL)
                {
                    atomicAdd(&cells[(axis * NOISE_CROSSTALK_SUMS) + sum], run[sum]);
                }
            }
        }
    }
    __syncthreads();
    for (unsigned int entry = threadIdx.x; entry < NOISE_CROSSTALK_CELLS; entry += blockDim.x)
    {
        if (cells[entry] != 0ULL)
        {
            atomicAdd(&sums[entry], cells[entry]);
        }
    }
}
#endif

extern "C" long noise_crosstalk_volume(const unsigned short *volume, const unsigned long long extent[4],
                                       NoiseCrosstalkMeasurement *measurement, unsigned int place, EngineError *error)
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
    const unsigned long long voxels = extent[1] * extent[2] * extent[3];
    // every sum is at max one sample's pairs times the widest product, 65535 squared
    const int bounded = (frames >= 2ULL) && (voxels != 0ULL) && (frames <= (~0ULL / voxels)) &&
                        ((frames * voxels) <= (~0ULL / (65535ULL * 65535ULL)));
    if (!NOISE_DETECTOR_CHECK(bounded, extent, error, ENGINE_ERROR_REQUEST))
    {
        return NOISE_DETECTOR_ERROR;
    }
    const unsigned long long lane_bytes = frames * voxels * EMBED_SIZEOF(unsigned short);
    const unsigned long long sum_bytes = (unsigned long long)NOISE_CROSSTALK_CELLS * EMBED_SIZEOF(unsigned long long);
    unsigned long long sums[NOISE_CROSSTALK_CELLS];
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, place);
    unsigned short *device_lanes = EMBED_NULL;
    unsigned long long *device_sums = EMBED_NULL;
    int ok = noise_lanes_crossed(&cells, volume, lane_bytes, sum_bytes, &device_lanes, &device_sums, error);
    if (ok != 0)
    {
        const unsigned long long needed = (voxels + NOISE_DETECTOR_THREADS - 1ULL) / NOISE_DETECTOR_THREADS;
        const unsigned int blocks = (unsigned int)((needed < 65536ULL) ? needed : 65536ULL);
        PLATFORM_DEVICE_LAUNCH(noise_crosstalk_kernel, blocks, NOISE_DETECTOR_THREADS, 0u, device_lanes, frames,
                               extent[1], extent[2], extent[3], device_sums);
        ok = NOISE_DETECTOR_STATUS_CHECK(!platform_device_waited(), device_sums, error) &&
             NOISE_DETECTOR_CHECK(tessera_job_crossed_out(sums, device_sums, sum_bytes), sums, error,
                                  ENGINE_ERROR_RESOURCE);
    }
    tessera_job_cells_given(&cells);
    if (ok == 0)
    {
        return NOISE_DETECTOR_ERROR;
    }
    NoiseCrosstalkMeasurement read;
    int formed = 1;
    for (unsigned int axis = 0u; axis < NOISE_CROSSTALK_AXES; axis += 1u)
    {
        const unsigned long long *const cell = &sums[axis * NOISE_CROSSTALK_SUMS];
        read.pairs[axis] = cell[0];
        noise_exact_word(&read.squares[axis], cell[1]);
        for (unsigned int step = 0u; step < NOISE_CROSSTALK_STEPS; step += 1u)
        {
            OriorExactInteger lowered;
            noise_exact_word(&read.steps[axis][step], cell[2u + (2u * step)]);
            noise_exact_word(&lowered, cell[3u + (2u * step)]);
            formed = formed && (orior_exact_subtract(&read.steps[axis][step], &lowered, &read.steps[axis][step]) ==
                                ORIOR_EXACT_OK);
        }
        // V = sum d'^2 - 2 C2
        OriorExactInteger twice;
        formed = formed && (orior_exact_add(&read.steps[axis][1], &read.steps[axis][1], &twice) == ORIOR_EXACT_OK) &&
                 (orior_exact_subtract(&read.squares[axis], &twice, &read.spread[axis]) == ORIOR_EXACT_OK);
    }
    if (!NOISE_DETECTOR_CHECK(formed, &read, error, ENGINE_ERROR_RESOURCE))
    {
        return NOISE_DETECTOR_ERROR;
    }
    *measurement = read;
    return 0L;
}

// One thread a voxel: its frames summed, and its frame differences squared and summed.
PLATFORM_DEVICE_KERNEL(noise_charge_kernel, const unsigned short *lanes, unsigned long long frames,
                       unsigned long long voxels, unsigned long long *sums)
#if defined(__CUDACC__)
{
    __shared__ unsigned long long cells[NOISE_CHARGE_SUMS];
    for (unsigned int entry = threadIdx.x; entry < NOISE_CHARGE_SUMS; entry += blockDim.x)
    {
        cells[entry] = 0ULL;
    }
    __syncthreads();
    const unsigned long long jump = (unsigned long long)gridDim.x * blockDim.x;
    for (unsigned long long voxel = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x; voxel < voxels;
         voxel += jump)
    {
        unsigned long long total = lanes[voxel];
        unsigned long long squares = 0ULL;
        for (unsigned long long frame = 1ULL; frame < frames; frame += 1ULL)
        {
            const unsigned long long here = (frame * voxels) + voxel;
            const long long moved = (long long)lanes[here] - (long long)lanes[here - voxels];
            total += lanes[here];
            // a square is never negative. It re-signs to unsigned long long exactly
            squares += (unsigned long long)(moved * moved);
        }
        if (total != 0ULL)
        {
            atomicAdd(&cells[0], total);
        }
        if (squares != 0ULL)
        {
            atomicAdd(&cells[1], squares);
        }
    }
    __syncthreads();
    for (unsigned int entry = threadIdx.x; entry < NOISE_CHARGE_SUMS; entry += blockDim.x)
    {
        if (cells[entry] != 0ULL)
        {
            atomicAdd(&sums[entry], cells[entry]);
        }
    }
}
#endif

// one series' two sums, read on the device
static long noise_charge_sample(const unsigned short *volume, unsigned long long frames, unsigned long long voxels,
                                unsigned long long sums[NOISE_CHARGE_SUMS], unsigned int place, EngineError *error)
{
    const unsigned long long lane_bytes = frames * voxels * EMBED_SIZEOF(unsigned short);
    const unsigned long long sum_bytes = (unsigned long long)NOISE_CHARGE_SUMS * EMBED_SIZEOF(unsigned long long);
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, place);
    unsigned short *device_lanes = EMBED_NULL;
    unsigned long long *device_sums = EMBED_NULL;
    int ok = noise_lanes_crossed(&cells, volume, lane_bytes, sum_bytes, &device_lanes, &device_sums, error);
    if (ok != 0)
    {
        const unsigned long long needed = (voxels + NOISE_DETECTOR_THREADS - 1ULL) / NOISE_DETECTOR_THREADS;
        const unsigned int blocks = (unsigned int)((needed < 65536ULL) ? needed : 65536ULL);
        PLATFORM_DEVICE_LAUNCH(noise_charge_kernel, blocks, NOISE_DETECTOR_THREADS, 0u, device_lanes, frames, voxels,
                               device_sums);
        ok = NOISE_DETECTOR_STATUS_CHECK(!platform_device_waited(), device_sums, error) &&
             NOISE_DETECTOR_CHECK(tessera_job_crossed_out(sums, device_sums, sum_bytes), sums, error,
                                  ENGINE_ERROR_RESOURCE);
    }
    tessera_job_cells_given(&cells);
    return (ok != 0) ? 0L : NOISE_DETECTOR_ERROR;
}

extern "C" long noise_charge_series(const unsigned short *bias, const unsigned short *dark,
                                    const unsigned long long extent[4], NoiseChargeMeasurement *measurement,
                                    unsigned int place, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return NOISE_DETECTOR_ERROR;
    }
    if (!NOISE_DETECTOR_CHECK((bias != EMBED_NULL) && (dark != EMBED_NULL) && (extent != EMBED_NULL) &&
                                  (measurement != EMBED_NULL),
                              bias, error, ENGINE_ERROR_REQUEST))
    {
        return NOISE_DETECTOR_ERROR;
    }
    const unsigned long long frames = extent[0];
    const unsigned long long voxels = extent[1] * extent[2] * extent[3];
    // every sum is at max a series' voxel-frames times the widest square, 65535 squared, and twice the frame
    // differences is below 2^64 with it
    const int bounded = (frames >= 2ULL) && (voxels != 0ULL) && (frames <= (~0ULL / voxels)) &&
                        ((frames * voxels) <= (~0ULL / (65535ULL * 65535ULL)));
    if (!NOISE_DETECTOR_CHECK(bounded, extent, error, ENGINE_ERROR_REQUEST))
    {
        return NOISE_DETECTOR_ERROR;
    }
    unsigned long long bias_sums[NOISE_CHARGE_SUMS];
    unsigned long long dark_sums[NOISE_CHARGE_SUMS];
    if ((noise_charge_sample(bias, frames, voxels, bias_sums, place, error) != 0L) ||
        (noise_charge_sample(dark, frames, voxels, dark_sums, place, error) != 0L))
    {
        return NOISE_DETECTOR_ERROR;
    }
    NoiseChargeMeasurement read;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &read, .bytes = EMBED_SIZEOF(read), .val = 0);
    OriorExactInteger dark_total;
    OriorExactInteger dark_squares;
    noise_exact_word(&read.offset, bias_sums[0]);
    noise_exact_word(&read.offset_denominator, frames * voxels);
    noise_exact_word(&read.level_free, bias_sums[1]);
    noise_exact_word(&read.level_free_denominator, 2ULL * (frames - 1ULL) * voxels);
    noise_exact_word(&dark_total, dark_sums[0]);
    noise_exact_word(&dark_squares, dark_sums[1]);
    read.dark_level_denominator = read.offset_denominator;
    read.dark_square_denominator = read.level_free_denominator;
    int formed = (orior_exact_subtract(&dark_total, &read.offset, &read.dark_level) == ORIOR_EXACT_OK) &&
                 (orior_exact_subtract(&dark_squares, &read.level_free, &read.dark_square) == ORIOR_EXACT_OK);
    // g = (Q_d - Q_b) M / (2 P (A_d - A_b)), turned to a positive denominator
    read.gain_read = formed && (read.dark_level.sign != 0);
    if (read.gain_read != 0)
    {
        formed = (orior_exact_multiply(&read.dark_square, &read.offset_denominator, &read.gain) == ORIOR_EXACT_OK) &&
                 (orior_exact_multiply(&read.level_free_denominator, &read.dark_level, &read.gain_denominator) ==
                  ORIOR_EXACT_OK);
        if (read.dark_level.sign < 0)
        {
            read.gain.sign = -read.gain.sign;
            read.gain_denominator.sign = -read.gain_denominator.sign;
        }
    }
    if (!NOISE_DETECTOR_CHECK(formed, &read, error, ENGINE_ERROR_RESOURCE))
    {
        return NOISE_DETECTOR_ERROR;
    }
    *measurement = read;
    return 0L;
}
