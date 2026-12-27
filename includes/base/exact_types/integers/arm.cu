// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/*
 *
 * Every use falls under AGPL-3.0-or-later unless you have explicit permission. That permission is either a
 * negotiated commercial licensing contract or an educator's license issued to you personally.
 */
/**
 * @file arm.cu
 * @brief The exact agreement count on a CUDA device, one position per thread.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note There is no arbitrary precision integer here, and there need not be. A fixed width limb array
 *       holds the same value. A device register file stores one as easily as a host register.
 * @note Fixed width is the only bound, and the build declares it. A value that does not fit gives an
 *       error on the host before the arm copies anything.
 * @note The device arithmetic is a copy of the host arithmetic. The two do not share source, because each
 *       function needs the __device__ qualifier. The two can then drift apart.
 * @note utils/maint/engine/build_gpu_arm.sh builds bench_exact_arms.c with this arm as
 *       bench_exact_gpu.exe, to find a drift. It compares each count of the device against the count of
 *       the portable host arm on the same data.
 * @note The arm sends only ascending positions, and each thread runs a binary search with no coordination.
 *       Threads share nothing. Each writes its own displaced position and one atomic increment at
 *       max.
 * @note After the sort, a repeated position sits in adjacent entries. A thread counts its position only
 *       where it holds the last of those entries. The search returns the last entry equal to the
 *       displaced position.
 * @note The count matches the portable arm, which keeps the last value at a repeated position and
 *       counts it once.
 */

#include "../../../platform/platform.h"
#include "arm.h"
#include "arm_cuda.h"
#include "embed_types.h"

#include "../../../platform/platform_device.h"
/** @brief Threads per block. 256 suits each device of the build, and needs no change here. */
#define ORIOR_GPU_BLOCK 256u

/**
 * @brief Orders two magnitudes on the device, without the sign.
 *
 * @param[in] left  First magnitude [BORROWS].
 * @param[in] right Second magnitude [BORROWS].
 * @return          -1, 0 or 1.
 * @note Walks from the top limb down, in the same direction as the host. The first limb that differs
 *       settles the order, and a scaled value holds its information in the high limbs.
 */
#if defined(__CUDACC__)
__device__ static int device_magnitude_compare(const unsigned int *left, const unsigned int *right)
{
    for (int at = (int)ORIOR_EXACT_LIMBS - 1; at >= 0; at--)
    {
        if (left[at] != right[at])
        {
            return (left[at] < right[at]) ? -1 : 1;
        }
    }
    return 0;
}
#endif

/**
 * @brief Orders two integers on the device, sign included.
 *
 * @param[in] left  First integer [BORROWS].
 * @param[in] right Second integer [BORROWS].
 * @return          -1, 1 or 0, matching orior_exact_compare on the host.
 */
#if defined(__CUDACC__)
__device__ static int device_compare(const OriorExactInteger *left, const OriorExactInteger *right)
{
    if (left->sign != right->sign)
    {
        return (left->sign < right->sign) ? -1 : 1;
    }
    const int order = device_magnitude_compare(left->limb, right->limb);
    if (left->sign < 0)
    {
        // Both negative. The larger magnitude is the smaller value.
        return -order;
    }
    return order;
}
#endif

/**
 * @brief Whether a magnitude is entirely zero, on the device.
 *
 * @param[in] value Magnitude [BORROWS].
 * @return          1 where every limb is zero, 0 otherwise.
 */
#if defined(__CUDACC__)
__device__ static int device_magnitude_is_zero(const unsigned int *value)
{
    for (unsigned int at = 0u; at < ORIOR_EXACT_LIMBS; at++)
    {
        if (value[at] != 0u)
        {
            return 0;
        }
    }
    return 1;
}
#endif

/**
 * @brief Adds two magnitudes on the device.
 *
 * @param[in]  left   First magnitude [BORROWS].
 * @param[in]  right  Second magnitude [BORROWS].
 * @param[out] result Sum [BORROWS].
 * @return            1 where a carry ran off the top limb, 0 otherwise.
 */
#if defined(__CUDACC__)
__device__ static int device_magnitude_add(const unsigned int *left, const unsigned int *right, unsigned int *result)
{
    unsigned long long carry = 0ULL;
    for (unsigned int at = 0u; at < ORIOR_EXACT_LIMBS; at++)
    {
        const unsigned long long total = (unsigned long long)left[at] + (unsigned long long)right[at] + carry;
        // Explicit narrowing to a limb. The high half is the carry, and the code keeps it.
        result[at] = (unsigned int)(total & 0xFFFFFFFFULL);
        carry = total >> 32;
    }
    return (carry != 0ULL) ? 1 : 0;
}
#endif

/**
 * @brief Subtracts the smaller magnitude from the larger, which the caller has already ordered.
 *
 * @param[in]  left   Magnitude to subtract from, no smaller than right [BORROWS].
 * @param[in]  right  Magnitude to subtract [BORROWS].
 * @param[out] result Difference [BORROWS].
 */
#if defined(__CUDACC__)
__device__ static void device_magnitude_subtract(const unsigned int *left, const unsigned int *right,
                                                 unsigned int *result)
{
    unsigned long long borrow = 0ULL;
    for (unsigned int at = 0u; at < ORIOR_EXACT_LIMBS; at++)
    {
        // The base keeps the arithmetic non negative before the narrowing. No unsigned wrap can occur at
        // the point where the code stores the limb.
        const unsigned long long total =
            (1ULL << 32) + (unsigned long long)left[at] - (unsigned long long)right[at] - borrow;
        result[at] = (unsigned int)(total & 0xFFFFFFFFULL);
        borrow = (total < (1ULL << 32)) ? 1ULL : 0ULL;
    }
}
#endif

/**
 * @brief Adds two integers on the device, sign included.
 *
 * @param[in]  left   First addend [BORROWS].
 * @param[in]  right  Second addend [BORROWS].
 * @param[out] result Sum [BORROWS].
 * @return            1 where the sum fits the fixed width, 0 where it does not.
 */
#if defined(__CUDACC__)
__device__ static int device_add(const OriorExactInteger *left, const OriorExactInteger *right,
                                 OriorExactInteger *result)
{
    if (left->sign == 0)
    {
        *result = *right;
        return 1;
    }
    if (right->sign == 0)
    {
        *result = *left;
        return 1;
    }

    if (left->sign == right->sign)
    {
        if (device_magnitude_add(left->limb, right->limb, result->limb) != 0)
        {
            return 0;
        }
        result->sign = device_magnitude_is_zero(result->limb) ? 0 : left->sign;
        return 1;
    }

    const int order = device_magnitude_compare(left->limb, right->limb);
    if (order == 0)
    {
        for (unsigned int at = 0u; at < ORIOR_EXACT_LIMBS; at++)
        {
            result->limb[at] = 0u;
        }
        result->sign = 0;
        return 1;
    }
    if (order > 0)
    {
        device_magnitude_subtract(left->limb, right->limb, result->limb);
        result->sign = device_magnitude_is_zero(result->limb) ? 0 : left->sign;
    }
    else
    {
        device_magnitude_subtract(right->limb, left->limb, result->limb);
        result->sign = device_magnitude_is_zero(result->limb) ? 0 : right->sign;
    }
    return 1;
}
#endif

/**
 * @brief One thread per position: displace it by the lag and look for where it landed.
 *
 * @param[in]     positions Positions, ascending [BORROWS].
 * @param[in]     values    The value located at each position [BORROWS].
 * @param[in]     count     How many positions.
 * @param[in]     lag       The offset to test [BORROWS].
 * @param[out]    displaced One integer per position, where each thread writes its displaced
 *                          position [BORROWS].
 * @param[in,out] agreed    The count, which the threads add to [BORROWS].
 * @note A thread whose displaced position overruns the fixed width adds nothing. The host does the same:
 *       it skips that position and reports no wrapped position.
 * @note A thread whose position repeats in the next entry adds nothing. The next entry with the same
 *       position counts it once, with the last value at that position.
 * @note The displaced position lives in device memory that the host gives, one per thread. A local
 *       integer has the size of the width, 128 KiB per thread at 32768 limbs.
 * @note The device reserves local memory for each thread that it can keep resident. On an RTX 3070 that
 *       is 1536 threads on each of 46 SMs, 8.6 GiB, more than the 8 GiB of the card.
 */
PLATFORM_DEVICE_KERNEL(agreement_kernel, const OriorExactInteger *positions, const unsigned long long *values,
                       embed_word count, const OriorExactInteger *lag, OriorExactInteger *displaced,
                       unsigned long long *agreed)
#if defined(__CUDACC__)
{
    const embed_word at = (embed_word)blockIdx.x * (embed_word)blockDim.x + (embed_word)threadIdx.x;
    if (at >= count)
    {
        return;
    }
    if (((at + 1u) < count) && (device_compare(&positions[at + 1u], &positions[at]) == 0))
    {
        return;
    }

    OriorExactInteger *const moved = &displaced[at];
    if (device_add(&positions[at], lag, moved) == 0)
    {
        return;
    }

    // Upper bound: the first entry greater than the displaced position. The entry before it is the
    // last one no greater, and it finds the displaced position exactly where the two compare equal.
    embed_word low = 0u;
    embed_word high = count;
    while (low < high)
    {
        const embed_word middle = low + ((high - low) / 2u);
        if (device_compare(&positions[middle], moved) <= 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    embed_word found = count;
    if ((low > 0u) && (device_compare(&positions[low - 1u], moved) == 0))
    {
        found = low - 1u;
    }

    if ((found < count) && (values[found] == values[at]))
    {
        atomicAdd(agreed, 1ULL);
    }
}
#endif

extern "C" int orior_exact_cuda_available(void)
{
    int devices = 0;
    if (!platform_device_counted(&devices))
    {
        return 0;
    }
    return (devices > 0) ? 1 : 0;
}

extern "C" int orior_exact_cuda_describe(char *text, embed_word capacity)
{
    int devices = 0;
    if ((!platform_device_counted(&devices)) || (devices <= 0))
    {
        return 0;
    }
    PlatformDeviceFacts facts;
    if (!platform_device_facts_read(&facts))
    {
        return 0;
    }
    VerbaLinea formed_line_1 = mmgr_line_over(text, capacity);
    mmgr_line_put(&formed_line_1, "compute ");
    mmgr_line_decimal_signed(&formed_line_1, facts.major);
    mmgr_line_put(&formed_line_1, ".");
    mmgr_line_decimal_signed(&formed_line_1, facts.minor);
    mmgr_line_put(&formed_line_1, ", ");
    mmgr_line_decimal_signed(&formed_line_1, facts.processors);
    mmgr_line_put(&formed_line_1, " SMs");
    (void)mmgr_line_finish(&formed_line_1);
    (void)(int)formed_line_1.at;
    return 1;
}

extern "C" embed_word orior_exact_agreement_cuda(const OriorExactInteger *positions, const embed_u64 *values,
                                                 embed_word count, const OriorExactInteger *lag)
{
    if (count == 0u)
    {
        return 0u;
    }
    // A grid holds at most 2^31 - 1 blocks. A longer sweep gives the sentinel, and the arm then counts on the host
    if (count > ((embed_word)0x7FFFFFFFU * (embed_word)ORIOR_GPU_BLOCK))
    {
        return (embed_word)-1;
    }

    OriorExactInteger *device_positions = EMBED_NULL;
    unsigned long long *device_values = EMBED_NULL;
    OriorExactInteger *device_lag = EMBED_NULL;
    OriorExactInteger *device_displaced = EMBED_NULL;
    unsigned long long *device_agreed = EMBED_NULL;
    embed_word answer = (embed_word)-1;

    const embed_word position_bytes = count * EMBED_SIZEOF(OriorExactInteger);
    const embed_word value_bytes = count * EMBED_SIZEOF(unsigned long long);

    // The displaced positions take as much device memory as the positions do. The kernel writes
    // them and nothing reads them back. They are never copied in either direction.
    if ((!platform_device_room_taken(position_bytes, platform_place_g_program_owner, 1, (void **)&device_positions)) ||
        (!platform_device_room_taken(value_bytes, platform_place_g_program_owner, 1, (void **)&device_values)) ||
        (!platform_device_room_taken(EMBED_SIZEOF(OriorExactInteger), platform_place_g_program_owner, 1,
                                     (void **)&device_lag)) ||
        (!platform_device_room_taken(position_bytes, platform_place_g_program_owner, 1, (void **)&device_displaced)) ||
        (!platform_device_room_taken(EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, 1,
                                     (void **)&device_agreed)))
    {
        goto done;
    }

    if ((!platform_device_crossed_into(device_positions, positions, position_bytes)) ||
        (!platform_device_crossed_into(device_values, values, value_bytes)) ||
        (!platform_device_crossed_into(device_lag, lag, EMBED_SIZEOF(OriorExactInteger))) ||
        (!platform_device_filled(device_agreed, (unsigned char)(0), EMBED_SIZEOF(unsigned long long))))
    {
        goto done;
    }

    {
        // The grid test above holds the block count below 2^31, and the narrowing keeps it
        const unsigned int blocks =
            (unsigned int)((count + (embed_word)ORIOR_GPU_BLOCK - 1u) / (embed_word)ORIOR_GPU_BLOCK);
        PLATFORM_DEVICE_LAUNCH(agreement_kernel, blocks, ORIOR_GPU_BLOCK, 0u, device_positions, device_values, count,
                               device_lag, device_displaced, device_agreed);
        if ((!platform_device_waited()) || (!platform_device_waited()))
        {
            goto done;
        }
    }

    {
        unsigned long long agreed = 0ULL;
        if (!platform_device_crossed_out(&agreed, device_agreed, EMBED_SIZEOF(unsigned long long)))
        {
            goto done;
        }
        // The count is at most `count`, an embed_word, and the narrowing keeps it
        answer = (embed_word)agreed;
    }

done:
    platform_device_given(device_positions, platform_place_g_program_owner);
    platform_device_given(device_values, platform_place_g_program_owner);
    platform_device_given(device_lag, platform_place_g_program_owner);
    platform_device_given(device_displaced, platform_place_g_program_owner);
    platform_device_given(device_agreed, platform_place_g_program_owner);
    return answer;
}

/**
 * @brief The agreement count, as the arm table expects it.
 *
 * @param[in] positions Positions, in any order [BORROWS].
 * @param[in] values    The value located at each position [BORROWS].
 * @param[in] count     How many positions.
 * @param[in] lag       The offset to test [BORROWS].
 * @return              The count of the device for ascending positions, else the portable count.
 * @note The binary search of the kernel needs ascending positions. The arm compares each adjacent pair
 *       on the host first. Positions out of order go to the portable count, which takes any order.
 * @note An error falls back to the host, and does not put a sentinel into a table of counts. Else a
 *       driver that compares arms reads the sentinel as a disagreement. It then blames the arithmetic for
 *       an allocation failure.
 */
static embed_word arm_agreement(const OriorExactInteger *positions, const embed_u64 *values, embed_word count,
                                const OriorExactInteger *lag)
{
    for (embed_word at = 1u; at < count; at++)
    {
        if (orior_exact_compare(&positions[at - 1u], &positions[at]) > 0)
        {
            return orior_exact_agreement(positions, values, count, lag);
        }
    }
    const embed_word agreed = orior_exact_agreement_cuda(positions, values, count, lag);
    if (agreed == (embed_word)-1)
    {
        return orior_exact_agreement(positions, values, count, lag);
    }
    return agreed;
}

/**
 * @brief The arm as a driver sees it. Static storage. A return of its address is safe.
 *
 * @note equal and compare are the portable functions. One comparison is far too small for a bus
 *       crossing, and the arm passes only the whole sweep to the device.
 */
static const OriorExactArm CUDA_ARM = {
    "cuda",
    orior_exact_equal,
    orior_exact_compare,
    arm_agreement,
};

extern "C" const OriorExactArm *orior_exact_cuda_arm(void)
{
    return orior_exact_cuda_available() ? &CUDA_ARM : EMBED_NULL;
}
