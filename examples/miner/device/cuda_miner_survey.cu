// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// cuda_miner_survey.cu: the survey of the digest bits, and the keyhole scan
#include "cuda_miner_device.h"

/** @brief Warps per survey block. Each keeps its own counter row. Thus the block needs no atomic inside. */
#define SURVEY_WARPS 8u

/** @brief Threads per survey block. */
#define SURVEY_THREADS (SURVEY_WARPS * 32u)

/**
 * @brief Surveys a nonce range, and counts every digest bit without early exit.
 *
 * @param[in]     parameters  Header tail and midstate [BORROWS].
 * @param[in]     nonce_base  First nonce.
 * @param[in]     nonce_count How many.
 * @param[in,out] bit_counts  256 global counters [BORROWS].
 * @param[in,out] zero_counts 33 global counters [BORROWS].
 * @note The count uses warp ballots, and not per-thread atomics. One ballot per bit position gives
 *       all 32 lanes at once. A digest costs eight ballots per thread, and not 256 atomic adds.
 *       Each warp owns a counter row. Thus nothing inside the block contends.
 */
PLATFORM_DEVICE_KERNEL(survey_nonces, CudaScanParameters parameters, embed_u32 nonce_base, embed_u32 nonce_count,
                       unsigned long long *bit_counts, unsigned long long *zero_counts)
#if defined(__CUDACC__)
{
    __shared__ embed_u32 warp_bits[SURVEY_WARPS][256];
    __shared__ embed_u32 warp_zeros[SURVEY_WARPS][33];

    const unsigned lane = threadIdx.x & 31u;
    const unsigned warp = threadIdx.x >> 5;

    for (unsigned slot = lane; slot < 256u; slot += 32u)
    {
        warp_bits[warp][slot] = 0u;
    }
    for (unsigned slot = lane; slot < 33u; slot += 32u)
    {
        warp_zeros[warp][slot] = 0u;
    }
    __syncthreads();

    const embed_u32 stride = gridDim.x * blockDim.x;
    const embed_u32 start = (blockIdx.x * blockDim.x) + threadIdx.x;
    // The trip count is uniform across the warp deliberately. Where the bound of a grid-stride loop
    // depends on the lane, some lanes exit at the tail. Then the standard defines no behavior for
    // __ballot_sync with a full mask. Every lane runs every iteration, and an out-of-range lane simply
    // contributes a zero bit.
    //
    // The round up uses sixty-four bits deliberately. At a nonce_count near the top of the range,
    // nonce_count + stride - 1 wraps in thirty-two bits. The wrapped sum divided by the stride is
    // zero. Thus every lane exits before it does any work.
    //
    // The host still credits the full nonce_count. The run then reports a bit map and a histogram
    // of all zeros. From outside, it looks exactly like a complete run. A survey of 4294967295
    // nonces in thirty-two bits returns every counter at zero, while 2147483648 returns correct
    // counts.
    const embed_u64 iterations = (((embed_u64)nonce_count + (embed_u64)stride) - 1ULL) / stride;

    for (embed_u64 step = 0ULL; step < iterations; step += 1ULL)
    {
        const embed_u64 reach = ((embed_u64)start) + (step * (embed_u64)stride);
        const bool active = (reach < (embed_u64)nonce_count);
        // Narrowing is safe only where the lane is active, and an inactive lane never reads index.
        const embed_u32 index = (embed_u32)reach;
        embed_u32 ordered[8] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};

        if (active)
        {
            digest_for_nonce(parameters, nonce_base + index, ordered);
        }

        // One ballot per bit position collects all 32 lanes, and only lane zero accumulates.
#pragma unroll
        for (int rank = 0; rank < 8; rank += 1)
        {
#pragma unroll
            for (int bit = 0; bit < 32; bit += 1)
            {
                const unsigned set = active ? ((ordered[rank] >> (31 - bit)) & 1u) : 0u;
                const unsigned mask = __ballot_sync(0xFFFFFFFFu, set != 0u);

                if (lane == 0u)
                {
                    warp_bits[warp][(rank * 32) + bit] += (embed_u32)__popc((int)mask);
                }
            }
        }

        if (active)
        {
            unsigned leading = 0u;
#pragma unroll
            for (int rank = 0; rank < 8; rank += 1)
            {
                if (ordered[rank] != 0u)
                {
                    leading += (unsigned)__clz((int)ordered[rank]);
                    break;
                }
                leading += 32u;
            }
            for (unsigned width = 0u; (width <= 32u) && (width <= leading); width += 1u)
            {
                atomicAdd(&warp_zeros[warp][width], 1u);
            }
        }
    }
    __syncthreads();

    // One flush per block. Thus the global counters see a few hundred adds, and not billions.
    for (unsigned slot = threadIdx.x; slot < 256u; slot += blockDim.x)
    {
        unsigned long long total = 0u;
        for (unsigned row = 0u; row < SURVEY_WARPS; row += 1u)
        {
            total += warp_bits[row][slot];
        }
        if (total != 0u)
        {
            atomicAdd(&bit_counts[slot], total);
        }
    }
    for (unsigned slot = threadIdx.x; slot < 33u; slot += blockDim.x)
    {
        unsigned long long total = 0u;
        for (unsigned row = 0u; row < SURVEY_WARPS; row += 1u)
        {
            total += warp_zeros[row][slot];
        }
        if (total != 0u)
        {
            atomicAdd(&zero_counts[slot], total);
        }
    }
}
#endif

/**
 * @brief Salts a nonce and measures which output bits respond: the keyhole scan.
 *
 * @param[in]     parameters   Header tail and midstate [BORROWS].
 * @param[in]     nonce_base   First nonce.
 * @param[in]     nonce_count  How many.
 * @param[in]     salt         The input difference applied to the nonce.
 * @param[in]     rounds_first Rounds to run in the first compression, 64 for the real function.
 * @param[in,out] bit_counts   256 counters, one per output bit. Each counts the differences that came out as one.
 * @note A keyhole is an output position whose difference bit is not a fair coin under a fixed input
 *       salt. This counts exactly that, for one salt, over a whole range.
 */
PLATFORM_DEVICE_KERNEL(keyhole_scan, CudaScanParameters parameters, embed_u32 nonce_base, embed_u32 nonce_count,
                       embed_u32 salt, unsigned long long *bit_counts)
#if defined(__CUDACC__)
{
    __shared__ embed_u32 warp_bits[SURVEY_WARPS][256];

    const unsigned lane = threadIdx.x & 31u;
    const unsigned warp = threadIdx.x >> 5;

    for (unsigned slot = lane; slot < 256u; slot += 32u)
    {
        warp_bits[warp][slot] = 0u;
    }
    __syncthreads();

    const embed_u32 stride = gridDim.x * blockDim.x;
    const embed_u32 start = (blockIdx.x * blockDim.x) + threadIdx.x;
    // Uniform trip count, for the reason that survey_nonces states: a ballot needs every lane.
    //
    // The round up uses sixty-four bits deliberately. At a nonce_count near the top of the range,
    // nonce_count + stride - 1 wraps in thirty-two bits. The wrapped sum divided by the stride is
    // zero. Thus every lane exits before it does any work.
    //
    // The host still credits the full nonce_count. The run then reports a bit map and a histogram
    // of all zeros. From outside, it looks exactly like a complete run. A survey of 4294967295
    // nonces in thirty-two bits returns every counter at zero, while 2147483648 returns correct
    // counts.
    const embed_u64 iterations = (((embed_u64)nonce_count + (embed_u64)stride) - 1ULL) / stride;

    for (embed_u64 step = 0ULL; step < iterations; step += 1ULL)
    {
        const embed_u64 reach = ((embed_u64)start) + (step * (embed_u64)stride);
        const bool active = (reach < (embed_u64)nonce_count);
        // Narrowing is safe only where the lane is active, and an inactive lane never reads index.
        const embed_u32 index = (embed_u32)reach;
        embed_u32 plain[8] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
        embed_u32 salted[8] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};

        if (active)
        {
            const embed_u32 nonce = nonce_base + index;
            digest_for_nonce(parameters, nonce, plain);
            digest_for_nonce(parameters, nonce ^ salt, salted);
        }

#pragma unroll
        for (int rank = 0; rank < 8; rank += 1)
        {
            const embed_u32 difference = plain[rank] ^ salted[rank];
#pragma unroll
            for (int bit = 0; bit < 32; bit += 1)
            {
                const unsigned set = active ? ((difference >> (31 - bit)) & 1u) : 0u;
                const unsigned mask = __ballot_sync(0xFFFFFFFFu, set != 0u);

                if (lane == 0u)
                {
                    warp_bits[warp][(rank * 32) + bit] += (embed_u32)__popc((int)mask);
                }
            }
        }
    }
    __syncthreads();

    for (unsigned slot = threadIdx.x; slot < 256u; slot += blockDim.x)
    {
        unsigned long long total = 0u;
        for (unsigned row = 0u; row < SURVEY_WARPS; row += 1u)
        {
            total += warp_bits[row][slot];
        }
        if (total != 0u)
        {
            atomicAdd(&bit_counts[slot], total);
        }
    }
}
#endif

// the counters a kernel writes at max, one a bit of a digest, that the host's table holds
#define MINER_COUNTERS_MAX 256u

/**
 * @brief Runs one kernel that accumulates, and folds its counters into a host array.
 *
 * @param[in]     counter_count How many counters the kernel writes.
 * @param[in,out] destination   Host counters, added to [BORROWS].
 * @param[in]     launch        Callable that launches the kernel given the device pointer.
 * @return                      Nonzero on success.
 */
template <typename Launch>
static int accumulate_counters(unsigned counter_count, unsigned long long *destination, Launch launch)
{
    if (counter_count > MINER_COUNTERS_MAX)
    {
        return 0;
    }
    unsigned long long *device_counters = nullptr;

    if (!platform_device_room_taken(counter_count * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, 1,
                                    (void **)&device_counters))
    {
        return 0;
    }
    if (!platform_device_filled(device_counters, (unsigned char)(0), counter_count * EMBED_SIZEOF(unsigned long long)))
    {
        platform_device_given(device_counters, platform_place_g_program_owner);
        return 0;
    }

    launch(device_counters);

    if (!platform_device_waited())
    {
        platform_device_given(device_counters, platform_place_g_program_owner);
        return 0;
    }
    const int status = (platform_device_waited() ? 0 : 1);
    if (status != 0)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "[cuda] kernel failed: ");
            mmgr_line_decimal_signed(output_line, (embed_i64)(status));
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_device_given(device_counters, platform_place_g_program_owner);
        return 0;
    }

    unsigned long long host_counters[MINER_COUNTERS_MAX] = {0ULL};
    if (!platform_device_crossed_out(host_counters, device_counters, counter_count * EMBED_SIZEOF(unsigned long long)))
    {
        platform_device_given(device_counters, platform_place_g_program_owner);
        return 0;
    }
    platform_device_given(device_counters, platform_place_g_program_owner);

    for (unsigned slot = 0u; slot < counter_count; slot += 1u)
    {
        destination[slot] += host_counters[slot];
    }
    return 1;
}

/** @brief Blocks to launch for the kernels that accumulate, sized to the device. */
static unsigned survey_block_count()
{
    PlatformDeviceFacts facts;

    if (!platform_device_facts_read(&facts))
    {
        return 256u;
    }
    // Enough blocks to fill every multiprocessor several times over, and few enough that the final
    // flush is a few hundred atomic adds instead of millions.
    return (unsigned)facts.processors * 8u;
}

int cuda_miner_survey(CudaMinerContext *context, const CudaScanParameters *parameters, embed_u32 nonce_base,
                      embed_u32 nonce_count, CudaSurvey *survey)
{
    (void)context;
    if ((parameters == nullptr) || (survey == nullptr))
    {
        return 0;
    }

    const unsigned blocks = survey_block_count();
    unsigned long long bit_counts[256] = {0u};
    unsigned long long zero_counts[33] = {0u};

    if (accumulate_counters(256u, bit_counts, [&](unsigned long long *device_bits) {
            unsigned long long *device_zeros = nullptr;
            (void)platform_device_room_taken(33u * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, 1,
                                             (void **)&device_zeros);
            (void)platform_device_filled(device_zeros, (unsigned char)(0), 33u * EMBED_SIZEOF(unsigned long long));
            PLATFORM_DEVICE_LAUNCH(survey_nonces, blocks, SURVEY_THREADS, 0u, *parameters, nonce_base, nonce_count,
                                   device_bits, device_zeros);
            (void)platform_device_crossed_out(zero_counts, device_zeros, 33u * EMBED_SIZEOF(unsigned long long));
            // This lambda frees device_zeros. Thus it must wait for its own work first.
            (void)platform_device_waited();
            platform_device_given(device_zeros, platform_place_g_program_owner);
        }) == 0)
    {
        return 0;
    }

    survey->nonces_evaluated += (unsigned long long)nonce_count;
    for (unsigned slot = 0u; slot < 256u; slot += 1u)
    {
        survey->bit_one_count[slot] += bit_counts[slot];
    }
    for (unsigned slot = 0u; slot < 33u; slot += 1u)
    {
        survey->leading_zero_count[slot] += zero_counts[slot];
    }
    return 1;
}

int cuda_miner_keyhole(CudaMinerContext *context, const CudaScanParameters *parameters, embed_u32 nonce_base,
                       embed_u32 nonce_count, embed_u32 salt, unsigned long long *difference_one_count)
{
    (void)context;
    if ((parameters == nullptr) || (difference_one_count == nullptr))
    {
        return 0;
    }

    const unsigned blocks = survey_block_count();
    return accumulate_counters(256u, difference_one_count, [&](unsigned long long *device_bits) {
        PLATFORM_DEVICE_LAUNCH(keyhole_scan, blocks, SURVEY_THREADS, 0u, *parameters, nonce_base, nonce_count, salt,
                               device_bits);
    });
}
