// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file device_cuda_miner.cu
 * @brief The same SHA-256 and the same anchor, one nonce per thread on the device.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note This arm must agree with the two CPU arms exactly. The tests check it against the same
 *       published blocks. A disagreement is a defect, and not a tradeoff.
 * @note The anchor is worth more here than on the CPU, for a reason that is about the machine and
 *       not about the mathematics. A warp is thirty-two threads on one instruction pointer, a
 *       branch only costs what its taken lanes cost. The anchor clears every lane in a warp with
 *       probability near one, which turns the exact compare from a per-nonce cost into a per-warp
 *       one. The anchor rule still only promises soundness. The gain comes from the hardware.
 */

#include "../../../includes/platform/platform.h"
#include "../../../includes/platform/platform_device.h"
#include "cuda_miner.h"
#include "embed_types.h"

/** @brief Rounds of the first block that no nonce can reach, hoisted onto the host. */
#define SHARED_ROUNDS 3

/** @brief Schedule words of the first block that no nonce can reach. */
#define SHARED_SCHEDULE 18

/**
 * @brief The standard's round constants.
 *
 * @note One definition, copied to the device symbol at context creation. The host arm needs these
 *       to compute the shared rounds. The host cannot read a __constant__ array. The other choice is
 *       a second copy of the table. Such a copy gets one edit and then disagrees forever.
 */
/** @brief The round constants of the standard, one list that the host table and the device table take. */
#define MINER_ROUND_CONSTANTS                                                                                          \
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,            \
        0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,        \
        0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,        \
        0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,        \
        0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,        \
        0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,        \
        0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,        \
        0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u

static const embed_u32 s_round_constant[64] = {MINER_ROUND_CONSTANTS};

/** @brief The same constants on the device, from the same list at compile time. */
#if defined(__CUDACC__)
__constant__ embed_u32 d_round_constant[64] = {MINER_ROUND_CONSTANTS};
#endif

/** @brief The standard's initial chaining value. */
#if defined(__CUDACC__)
__constant__ embed_u32 d_initial_state[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                                             0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
#endif

/** @brief Rotates right, which the device does in one instruction. */
#if defined(__CUDACC__)
__device__ __forceinline__ embed_u32 rotate_right(embed_u32 value, embed_u32 distance)
{
    return __funnelshift_r(value, value, distance);
}
#endif

/** @brief The message schedule's low spreading function. */
#if defined(__CUDACC__)
__device__ __forceinline__ embed_u32 spread_low(embed_u32 value)
{
    return rotate_right(value, 7u) ^ rotate_right(value, 18u) ^ (value >> 3u);
}
#endif

/** @brief The message schedule's high spreading function. */
#if defined(__CUDACC__)
__device__ __forceinline__ embed_u32 spread_high(embed_u32 value)
{
    return rotate_right(value, 17u) ^ rotate_right(value, 19u) ^ (value >> 10u);
}
#endif

/** @brief One round of the compression function. */
#define DEVICE_ROUND(state_a_, state_b_, state_c_, state_d_, state_e_, state_f_, state_g_, state_h_, round_,           \
                     schedule_word_)                                                                                   \
    do                                                                                                                 \
    {                                                                                                                  \
        const embed_u32 mix_high =                                                                                     \
            rotate_right(state_e_, 6u) ^ rotate_right(state_e_, 11u) ^ rotate_right(state_e_, 25u);                    \
        const embed_u32 choose = state_g_ ^ (state_e_ & (state_f_ ^ state_g_));                                        \
        const embed_u32 carry_one = state_h_ + mix_high + choose + d_round_constant[round_] + (schedule_word_);        \
        const embed_u32 mix_low =                                                                                      \
            rotate_right(state_a_, 2u) ^ rotate_right(state_a_, 13u) ^ rotate_right(state_a_, 22u);                    \
        const embed_u32 majority = (state_a_ & state_b_) | (state_c_ & (state_a_ ^ state_b_));                         \
        state_h_ = state_g_;                                                                                           \
        state_g_ = state_f_;                                                                                           \
        state_f_ = state_e_;                                                                                           \
        state_e_ = state_d_ + carry_one;                                                                               \
        state_d_ = state_c_;                                                                                           \
        state_c_ = state_b_;                                                                                           \
        state_b_ = state_a_;                                                                                           \
        state_a_ = carry_one + mix_low + majority;                                                                     \
    } while (0)

/**
 * @brief Rounds of the second block that must run before the code can read the anchor word.
 *
 * @note The round moves e to f to g to h. Thus the final word seven is the e of sixty-one rounds:
 *       S64[7] = S63[6] = S62[5] = S61[4]. The last three rounds cannot change what the anchor
 *       tests. Thus they run only for a nonce that survives it, one in four billion.
 * @note Round r reads schedule[r]. Thus the code expands the schedule to ANCHOR_ROUNDS-1 before the
 *       rounds, and the rest only on the path of a survivor.
 */
#define ANCHOR_ROUNDS 61

/**
 * @brief Compresses one block into a chaining value in registers.
 *
 * @param[in,out] state    Eight chaining words, advanced in place [BORROWS].
 * @param[in,out] schedule Sixteen message words on entry, expanded to sixty-four here [BORROWS].
 */
#if defined(__CUDACC__)
__device__ __forceinline__ void compress_block(embed_u32 *state, embed_u32 *schedule)
{
#pragma unroll
    for (int slot = 16; slot < 64; slot += 1)
    {
        schedule[slot] = spread_high(schedule[slot - 2]) + schedule[slot - 7] + spread_low(schedule[slot - 15]) +
                         schedule[slot - 16];
    }

    embed_u32 state_a = state[0];
    embed_u32 state_b = state[1];
    embed_u32 state_c = state[2];
    embed_u32 state_d = state[3];
    embed_u32 state_e = state[4];
    embed_u32 state_f = state[5];
    embed_u32 state_g = state[6];
    embed_u32 state_h = state[7];

#pragma unroll
    for (int round = 0; round < 64; round += 1)
    {
        DEVICE_ROUND(state_a, state_b, state_c, state_d, state_e, state_f, state_g, state_h, round, schedule[round]);
    }

    state[0] += state_a;
    state[1] += state_b;
    state[2] += state_c;
    state[3] += state_d;
    state[4] += state_e;
    state[5] += state_f;
    state[6] += state_g;
    state[7] += state_h;
}
#endif

/**
 * @brief The golden-spiral step through the nonce space: 2^32 divided by the golden ratio, floored.
 * @note Odd. Thus k -> salt + k * GOLDEN_STEP is a bijection on the 32-bit words. A salted sweep
 *       of all 2^32 positions visits every nonce exactly once, in golden-spiral order from the salt.
 */
#define GOLDEN_STEP 0x9E3779B9u

/**
 * @brief Scans a nonce range, one nonce per thread.
 *
 * @tparam        Salted       False: position k is nonce k. True: position k is the nonce
 *                             salt + k * GOLDEN_STEP. False compiles to the unsalted kernel exactly.
 * @param[in]     parameters   Header tail, midstate and threshold [BORROWS].
 * @param[in]     nonce_base   First position this launch covers.
 * @param[in]     nonce_count  How many positions this launch covers.
 * @param[in]     salt         Where the golden spiral starts. Unread where Salted is false.
 * @param[in,out] found_count  Count of winners written so far [BORROWS].
 * @param[out]    found_nonces Where winners land, as nonces and not as positions [BORROWS].
 * @param[in]     found_limit  How many winners the buffer holds.
 */
#if defined(__CUDACC__)
template <bool Salted>
static __device__ void scan_nonces(CudaScanParameters parameters, embed_u32 nonce_base, embed_u32 nonce_count,
                                   embed_u32 salt, embed_u32 *found_count, embed_u32 *found_nonces,
                                   embed_u32 found_limit, unsigned long long *anchor_survivors)
{
    const embed_u32 index = (blockIdx.x * blockDim.x) + threadIdx.x;

    if (index >= nonce_count)
    {
        return;
    }
    // Unsigned arithmetic wraps mod 2^32: the space that the spiral walks.
    const embed_u32 nonce = Salted ? (salt + ((nonce_base + index) * GOLDEN_STEP)) : (nonce_base + index);

    embed_u32 schedule[64];
    embed_u32 state[8];

    schedule[0] = parameters.merkle_root_tail;
    schedule[1] = parameters.ntime;
    schedule[2] = parameters.nbits;
    // The header stores the nonce little-endian, and SHA-256 reads its message big-endian. Thus the
    // scheduled word is the nonce byte-reversed. __byte_perm does that in one instruction.
    schedule[3] = __byte_perm(nonce, 0u, 0x0123u);
    schedule[4] = 0x80000000u;
#pragma unroll
    for (int slot = 5; slot < 15; slot += 1)
    {
        schedule[slot] = 0u;
    }
    schedule[15] = 0x00000280u;

    // The first block, resumed past the rounds and schedule words that no nonce reaches. The host
    // computes those once, and no thread repeats them.
    schedule[16] = parameters.shared_schedule[0];
    schedule[17] = parameters.shared_schedule[1];

#pragma unroll
    for (int slot = SHARED_SCHEDULE; slot < 64; slot += 1)
    {
        schedule[slot] = spread_high(schedule[slot - 2]) + schedule[slot - 7] + spread_low(schedule[slot - 15]) +
                         schedule[slot - 16];
    }

    embed_u32 first_a = parameters.shared_state[0];
    embed_u32 first_b = parameters.shared_state[1];
    embed_u32 first_c = parameters.shared_state[2];
    embed_u32 first_d = parameters.shared_state[3];
    embed_u32 first_e = parameters.shared_state[4];
    embed_u32 first_f = parameters.shared_state[5];
    embed_u32 first_g = parameters.shared_state[6];
    embed_u32 first_h = parameters.shared_state[7];

#pragma unroll
    for (int round = SHARED_ROUNDS; round < 64; round += 1)
    {
        DEVICE_ROUND(first_a, first_b, first_c, first_d, first_e, first_f, first_g, first_h, round, schedule[round]);
    }

    // Davies-Meyer adds the value that the block started from: the midstate, and not the state
    // after the shared rounds. An addition of the advanced state would give a wrong digest, equally
    // wrong for almost every nonce. The anchor could not see that error.
    state[0] = parameters.midstate[0] + first_a;
    state[1] = parameters.midstate[1] + first_b;
    state[2] = parameters.midstate[2] + first_c;
    state[3] = parameters.midstate[3] + first_d;
    state[4] = parameters.midstate[4] + first_e;
    state[5] = parameters.midstate[5] + first_f;
    state[6] = parameters.midstate[6] + first_g;
    state[7] = parameters.midstate[7] + first_h;

    // The first hash's chaining value becomes the second hash's message, in place.
#pragma unroll
    for (int slot = 0; slot < 8; slot += 1)
    {
        schedule[slot] = state[slot];
        state[slot] = d_initial_state[slot];
    }
    schedule[8] = 0x80000000u;
#pragma unroll
    for (int slot = 9; slot < 15; slot += 1)
    {
        schedule[slot] = 0u;
    }
    schedule[15] = 0x00000100u;

    // The second block, stopped where the code can already read the anchor. The round moves e to f
    // to g to h. Thus the final word seven is the e of ANCHOR_ROUNDS rounds, and the last three
    // rounds cannot change it. They run only for a nonce that survives, one in four billion.
    //
    // Round r reads schedule[r]. Thus rounds 0 through ANCHOR_ROUNDS-1 need the schedule expanded to
    // ANCHOR_ROUNDS-1, and no further.
#pragma unroll
    for (int slot = 16; slot < ANCHOR_ROUNDS; slot += 1)
    {
        schedule[slot] = spread_high(schedule[slot - 2]) + schedule[slot - 7] + spread_low(schedule[slot - 15]) +
                         schedule[slot - 16];
    }

    embed_u32 pass_a = state[0];
    embed_u32 pass_b = state[1];
    embed_u32 pass_c = state[2];
    embed_u32 pass_d = state[3];
    embed_u32 pass_e = state[4];
    embed_u32 pass_f = state[5];
    embed_u32 pass_g = state[6];
    embed_u32 pass_h = state[7];

#pragma unroll
    for (int round = 0; round < ANCHOR_ROUNDS; round += 1)
    {
        DEVICE_ROUND(pass_a, pass_b, pass_c, pass_d, pass_e, pass_f, pass_g, pass_h, round, schedule[round]);
    }

    // The anchor. This refusal is exact and final. A warp whose thirty-two lanes all refuse skips
    // the compare entirely, and does not serialize through it.
    if (parameters.anchor_is_sound != 0u)
    {
        if ((state[7] + pass_e) != 0u)
        {
            return;
        }

        // This count lets the device report the same diagnostic as the CPU arm. A survivor is a one
        // in four billion event. Thus this atomic fires about once per four billion nonces, and costs
        // nothing measurable. Without it, the client must report the winner count under the name of
        // the anchor. That is a different quantity, and the device would seem to find no survivors.
        if (anchor_survivors != nullptr)
        {
            atomicAdd(anchor_survivors, 1ULL);
        }
    }

    // Only a survivor gets here. Thus the code finishes now the three rounds that the anchor could
    // not read, and not for every nonce. From here on, the code needs the whole digest.
#pragma unroll
    for (int slot = ANCHOR_ROUNDS; slot < 64; slot += 1)
    {
        schedule[slot] = spread_high(schedule[slot - 2]) + schedule[slot - 7] + spread_low(schedule[slot - 15]) +
                         schedule[slot - 16];
    }
#pragma unroll
    for (int round = ANCHOR_ROUNDS; round < 64; round += 1)
    {
        DEVICE_ROUND(pass_a, pass_b, pass_c, pass_d, pass_e, pass_f, pass_g, pass_h, round, schedule[round]);
    }

    state[0] += pass_a;
    state[1] += pass_b;
    state[2] += pass_c;
    state[3] += pass_d;
    state[4] += pass_e;
    state[5] += pass_f;
    state[6] += pass_g;
    state[7] += pass_h;

    // A survivor proves nothing. Thus order the whole digest against the threshold.
#pragma unroll
    for (int rank = 0; rank < 8; rank += 1)
    {
        const embed_u32 digest_word = __byte_perm(state[7 - rank], 0u, 0x0123u);

        if (digest_word != parameters.share_target[rank])
        {
            if (digest_word > parameters.share_target[rank])
            {
                return;
            }
            break;
        }
    }

    const embed_u32 slot = atomicAdd(found_count, 1u);
    if (slot < found_limit)
    {
        found_nonces[slot] = nonce;
    }
}
#endif

// the scan with the salt and the scan with none
PLATFORM_DEVICE_KERNEL(scan_nonces_salted_kernel, CudaScanParameters parameters, embed_u32 nonce_base,
                       embed_u32 nonce_count, embed_u32 salt, embed_u32 *found_count, embed_u32 *found_nonces,
                       embed_u32 found_limit, unsigned long long *anchor_survivors)
#if defined(__CUDACC__)
{
    scan_nonces<true>(parameters, nonce_base, nonce_count, salt, found_count, found_nonces, found_limit,
                      anchor_survivors);
}
#endif

PLATFORM_DEVICE_KERNEL(scan_nonces_plain_kernel, CudaScanParameters parameters, embed_u32 nonce_base,
                       embed_u32 nonce_count, embed_u32 salt, embed_u32 *found_count, embed_u32 *found_nonces,
                       embed_u32 found_limit, unsigned long long *anchor_survivors)
#if defined(__CUDACC__)
{
    scan_nonces<false>(parameters, nonce_base, nonce_count, salt, found_count, found_nonces, found_limit,
                       anchor_survivors);
}
#endif

/** @brief Warps per survey block. Each keeps its own counter row. Thus the block needs no atomic inside. */
#define SURVEY_WARPS 8u

/** @brief Threads per survey block. */
#define SURVEY_THREADS (SURVEY_WARPS * 32u)

/**
 * @brief Hashes a nonce and returns the digest words in protocol order, most significant first.
 *
 * @param[in]  parameters Header tail and midstate [BORROWS].
 * @param[in]  nonce      The nonce to hash.
 * @param[out] ordered    Eight words, most significant first [BORROWS].
 */
#if defined(__CUDACC__)
__device__ __forceinline__ void digest_for_nonce(const CudaScanParameters &parameters, embed_u32 nonce,
                                                 embed_u32 *ordered)
{
    embed_u32 schedule[64];
    embed_u32 state[8];

#pragma unroll
    for (int slot = 0; slot < 8; slot += 1)
    {
        state[slot] = parameters.midstate[slot];
    }
    schedule[0] = parameters.merkle_root_tail;
    schedule[1] = parameters.ntime;
    schedule[2] = parameters.nbits;
    schedule[3] = __byte_perm(nonce, 0u, 0x0123u);
    schedule[4] = 0x80000000u;
#pragma unroll
    for (int slot = 5; slot < 15; slot += 1)
    {
        schedule[slot] = 0u;
    }
    schedule[15] = 0x00000280u;
    compress_block(state, schedule);

#pragma unroll
    for (int slot = 0; slot < 8; slot += 1)
    {
        schedule[slot] = state[slot];
        state[slot] = d_initial_state[slot];
    }
    schedule[8] = 0x80000000u;
#pragma unroll
    for (int slot = 9; slot < 15; slot += 1)
    {
        schedule[slot] = 0u;
    }
    schedule[15] = 0x00000100u;
    compress_block(state, schedule);

    // The protocol reads the digest little-endian. Thus state word seven, byte-reversed, is the most
    // significant word of the number. Ordering here makes bit index zero the leading bit.
#pragma unroll
    for (int rank = 0; rank < 8; rank += 1)
    {
        ordered[rank] = __byte_perm(state[7 - rank], 0u, 0x0123u);
    }
}
#endif

/**
 * @brief Scans a nonce range with none of the savings, one nonce per thread. The raw search.
 *
 * @param[in]     parameters       Header tail, midstate and threshold [BORROWS].
 * @param[in]     nonce_base       First nonce this launch covers.
 * @param[in]     nonce_count      How many nonces this launch covers.
 * @param[in,out] found_count      Count of winners written so far [BORROWS].
 * @param[out]    found_nonces     Where winners land [BORROWS].
 * @param[in]     found_limit      How many winners the buffer holds.
 * @param[in]     anchor_survivors Unread. Its presence makes the kernel name the only difference
 *                                 between this launch and scan_nonces.
 *
 * @note THE REFERENCE FOR THE MEASUREMENT OF THE SAVINGS. Both compressions run whole from the
 *       midstate through digest_for_nonce, the same code that the survey reads. The kernel orders
 *       the whole digest against the threshold. No round moves to the host, and no anchor refuses
 *       anything early. scan_nonces must return exactly the winners that this returns. The bench
 *       checks both against the same published blocks before it times either.
 */
PLATFORM_DEVICE_KERNEL(scan_nonces_raw, CudaScanParameters parameters, embed_u32 nonce_base, embed_u32 nonce_count,
                       embed_u32 *found_count, embed_u32 *found_nonces, embed_u32 found_limit,
                       unsigned long long *anchor_survivors)
#if defined(__CUDACC__)
{
    (void)anchor_survivors;
    const embed_u32 index = (blockIdx.x * blockDim.x) + threadIdx.x;

    if (index >= nonce_count)
    {
        return;
    }
    const embed_u32 nonce = nonce_base + index;

    embed_u32 ordered[8];
    digest_for_nonce(parameters, nonce, ordered);

#pragma unroll
    for (int rank = 0; rank < 8; rank += 1)
    {
        if (ordered[rank] != parameters.share_target[rank])
        {
            if (ordered[rank] > parameters.share_target[rank])
            {
                return;
            }
            break;
        }
    }

    const embed_u32 slot = atomicAdd(found_count, 1u);
    if (slot < found_limit)
    {
        found_nonces[slot] = nonce;
    }
}
#endif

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

// -------------------------------------------------------------------------------------------
// Host side
// -------------------------------------------------------------------------------------------

/** @brief Device allocations reused across launches. */
struct CudaMinerContext
{
    embed_u32 *found_count = nullptr;
    embed_u32 *found_nonces = nullptr;
    embed_u32 found_limit = 0u;

    /** @brief Device counter for nonces that cleared the anchor in the last scan. */
    unsigned long long *anchor_survivors = nullptr;

    /** @brief What that counter read after the last scan, on the host. */
    unsigned long long last_anchor_survivors = 0u;
};

/** @brief Rotates right on the host, matching the device's funnel shift. */
static embed_u32 host_rotate_right(embed_u32 value, unsigned distance)
{
    return (value >> distance) | (value << (32u - distance));
}

/**
 * @brief Computes the part of the first block that is the same for every nonce.
 *
 * @param[in,out] parameters The launch parameters. This function fills their shared fields [BORROWS].
 * @note Runs once per launch, and not once per thread. Without it, every thread computes these three
 *       rounds and two schedule words identically. At fifteen hundred threads per SM, that is the
 *       same work across the whole device.
 * @note The nonce is message word three. Thus rounds zero through two read only words that no
 *       nonce touches. Schedule words sixteen and seventeen draw on none of it either. Word eighteen
 *       is the first that does.
 */
static void fill_shared_front(CudaScanParameters *parameters)
{
    embed_u32 schedule[SHARED_SCHEDULE];

    schedule[0] = parameters->merkle_root_tail;
    schedule[1] = parameters->ntime;
    schedule[2] = parameters->nbits;
    schedule[3] = 0u; // The nonce, which no shared quantity depends on.
    schedule[4] = 0x80000000u;
    for (unsigned slot = 5u; slot < 15u; slot += 1u)
    {
        schedule[slot] = 0u;
    }
    schedule[15] = 0x00000280u;

    for (unsigned slot = 16u; slot < SHARED_SCHEDULE; slot += 1u)
    {
        const embed_u32 back_fifteen = schedule[slot - 15u];
        const embed_u32 back_two = schedule[slot - 2u];
        const embed_u32 low =
            host_rotate_right(back_fifteen, 7u) ^ host_rotate_right(back_fifteen, 18u) ^ (back_fifteen >> 3u);
        const embed_u32 high = host_rotate_right(back_two, 17u) ^ host_rotate_right(back_two, 19u) ^ (back_two >> 10u);
        schedule[slot] = high + schedule[slot - 7u] + low + schedule[slot - 16u];
    }
    parameters->shared_schedule[0] = schedule[16];
    parameters->shared_schedule[1] = schedule[17];

    embed_u32 state_a = parameters->midstate[0];
    embed_u32 state_b = parameters->midstate[1];
    embed_u32 state_c = parameters->midstate[2];
    embed_u32 state_d = parameters->midstate[3];
    embed_u32 state_e = parameters->midstate[4];
    embed_u32 state_f = parameters->midstate[5];
    embed_u32 state_g = parameters->midstate[6];
    embed_u32 state_h = parameters->midstate[7];

    for (unsigned round = 0u; round < SHARED_ROUNDS; round += 1u)
    {
        const embed_u32 mix_high =
            host_rotate_right(state_e, 6u) ^ host_rotate_right(state_e, 11u) ^ host_rotate_right(state_e, 25u);
        const embed_u32 choose = state_g ^ (state_e & (state_f ^ state_g));
        const embed_u32 carry_one = state_h + mix_high + choose + s_round_constant[round] + schedule[round];
        const embed_u32 mix_low =
            host_rotate_right(state_a, 2u) ^ host_rotate_right(state_a, 13u) ^ host_rotate_right(state_a, 22u);
        const embed_u32 majority = (state_a & state_b) | (state_c & (state_a ^ state_b));

        state_h = state_g;
        state_g = state_f;
        state_f = state_e;
        state_e = state_d + carry_one;
        state_d = state_c;
        state_c = state_b;
        state_b = state_a;
        state_a = carry_one + mix_low + majority;
    }

    parameters->shared_state[0] = state_a;
    parameters->shared_state[1] = state_b;
    parameters->shared_state[2] = state_c;
    parameters->shared_state[3] = state_d;
    parameters->shared_state[4] = state_e;
    parameters->shared_state[5] = state_f;
    parameters->shared_state[6] = state_g;
    parameters->shared_state[7] = state_h;
}

CudaMinerContext *cuda_miner_create(embed_u32 found_limit)
{
    // The context lasts from its create to its destroy, which the caller holds past any call, on the persistent tier.
    // Explicit cast reads the cleared cell as the context, each of whose fields starts at zero or EMBED_NULL
    CudaMinerContext *const context = (CudaMinerContext *)platform_cell_cleared(
        1ULL, EMBED_SIZEOF(CudaMinerContext), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (context == nullptr)
    {
        return nullptr;
    }

    context->found_limit = found_limit;
    if (!platform_device_room_taken(EMBED_SIZEOF(embed_u32), platform_place_g_program_owner, 1,
                                    (void **)&context->found_count))
    {
        platform_cell_released(context, platform_place_g_program_owner);
        return nullptr;
    }
    if (!platform_device_room_taken(found_limit * EMBED_SIZEOF(embed_u32), platform_place_g_program_owner, 1,
                                    (void **)&context->found_nonces))
    {
        platform_device_given(context->found_count, platform_place_g_program_owner);
        platform_cell_released(context, platform_place_g_program_owner);
        return nullptr;
    }
    if (!platform_device_room_taken(EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, 1,
                                    (void **)&context->anchor_survivors))
    {
        platform_device_given(context->found_nonces, platform_place_g_program_owner);
        platform_device_given(context->found_count, platform_place_g_program_owner);
        platform_cell_released(context, platform_place_g_program_owner);
        return nullptr;
    }
    return context;
}

void cuda_miner_destroy(CudaMinerContext *context)
{
    if (context == nullptr)
    {
        return;
    }
    platform_device_given(context->anchor_survivors, platform_place_g_program_owner);
    platform_device_given(context->found_nonces, platform_place_g_program_owner);
    platform_device_given(context->found_count, platform_place_g_program_owner);
    platform_cell_released(context, platform_place_g_program_owner);
}

unsigned long long cuda_miner_anchor_survivors(const CudaMinerContext *context)
{
    return (context != nullptr) ? context->last_anchor_survivors : 0ULL;
}

/**
 * @brief Launches one scan kernel over a range and collects its winners.
 *
 * @param[in]  context      Device buffers [BORROWS].
 * @param[in]  parameters   Header tail, midstate and threshold [BORROWS].
 * @param[in]  nonce_base   First nonce to evaluate.
 * @param[in]  nonce_count  How many to evaluate.
 * @param[out] found_nonces Where winners land [BORROWS].
 * @param[out] found_count  How many winners the scan wrote [BORROWS].
 * @param[in]  raw          Nonzero launches scan_nonces_raw and skips the shared front, which that
 *                          kernel does not read. Zero launches scan_nonces.
 * @param[in]  salted       Nonzero walks the golden spiral from salt; zero walks positions in
 *                          order. Unread where raw is nonzero.
 * @param[in]  salt         Where the spiral starts. Unread where salted is zero.
 * @return                  Nonzero on success.
 * @note ONE LAUNCH PATH FOR EVERY KERNEL. Thus the resets and the copies back are the
 *       same code. The kernel is the only difference that a timed comparison of them can see.
 */
static int scan_range(CudaMinerContext *context, const CudaScanParameters *parameters, embed_u32 nonce_base,
                      embed_u32 nonce_count, embed_u32 *found_nonces, embed_u32 *found_count, int raw, int salted,
                      embed_u32 salt)
{
    if ((context == nullptr) || (parameters == nullptr))
    {
        return 0;
    }

    const embed_u32 threads_per_block = 256u;
    const embed_u32 blocks = (nonce_count + threads_per_block - 1u) / threads_per_block;

    if (!platform_device_filled(context->found_count, (unsigned char)(0), EMBED_SIZEOF(embed_u32)))
    {
        return 0;
    }

    if (!platform_device_filled(context->anchor_survivors, (unsigned char)(0), EMBED_SIZEOF(unsigned long long)))
    {
        return 0;
    }

    // This fills the shared front here, and not in the caller. Thus every call site gets the gain,
    // and none of them can forget it. The raw search takes no gain, and does not fill it.
    CudaScanParameters launched = *parameters;
    if (raw != 0)
    {
        PLATFORM_DEVICE_LAUNCH(scan_nonces_raw, blocks, threads_per_block, 0u, launched, nonce_base, nonce_count,
                               context->found_count, context->found_nonces, context->found_limit,
                               context->anchor_survivors);
    }
    else if (salted != 0)
    {
        fill_shared_front(&launched);
        PLATFORM_DEVICE_LAUNCH(scan_nonces_salted_kernel, blocks, threads_per_block, 0u, launched, nonce_base,
                               nonce_count, salt, context->found_count, context->found_nonces, context->found_limit,
                               context->anchor_survivors);
    }
    else
    {
        fill_shared_front(&launched);
        PLATFORM_DEVICE_LAUNCH(scan_nonces_plain_kernel, blocks, threads_per_block, 0u, launched, nonce_base,
                               nonce_count, 0u, context->found_count, context->found_nonces, context->found_limit,
                               context->anchor_survivors);
    }

    embed_u32 host_count = 0u;
    if (!platform_device_crossed_out(&host_count, context->found_count, EMBED_SIZEOF(embed_u32)))
    {
        return 0;
    }
    context->last_anchor_survivors = 0u;
    if (!platform_device_crossed_out(&context->last_anchor_survivors, context->anchor_survivors,
                                     EMBED_SIZEOF(unsigned long long)))
    {
        return 0;
    }
    if (!platform_device_waited())
    {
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
        return 0;
    }

    const embed_u32 copied = (host_count < context->found_limit) ? host_count : context->found_limit;
    if (copied > 0u)
    {
        if (!platform_device_crossed_out(found_nonces, context->found_nonces, copied * EMBED_SIZEOF(embed_u32)))
        {
            return 0;
        }
    }
    *found_count = copied;
    return 1;
}

int cuda_miner_scan(CudaMinerContext *context, const CudaScanParameters *parameters, embed_u32 nonce_base,
                    embed_u32 nonce_count, embed_u32 *found_nonces, embed_u32 *found_count)
{
    return scan_range(context, parameters, nonce_base, nonce_count, found_nonces, found_count, 0, 0, 0u);
}

int cuda_miner_scan_salted(CudaMinerContext *context, const CudaScanParameters *parameters, embed_u32 salt,
                           embed_u32 position_base, embed_u32 position_count, embed_u32 *found_nonces,
                           embed_u32 *found_count)
{
    return scan_range(context, parameters, position_base, position_count, found_nonces, found_count, 0, 1, salt);
}

int cuda_miner_scan_raw(CudaMinerContext *context, const CudaScanParameters *parameters, embed_u32 nonce_base,
                        embed_u32 nonce_count, embed_u32 *found_nonces, embed_u32 *found_count)
{
    return scan_range(context, parameters, nonce_base, nonce_count, found_nonces, found_count, 1, 0, 0u);
}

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

int cuda_miner_device_report(char *text, embed_word text_size)
{
    int device_count = 0;

    if ((!platform_device_counted(&device_count)) || (device_count == 0))
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(text, text_size);
            mmgr_line_put(&buffer_line, "no CUDA device");
            (void)mmgr_line_finish(&buffer_line);
        }
        return 0;
    }

    PlatformDeviceFacts facts;
    if (!platform_device_facts_read(&facts))
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(text, text_size);
            mmgr_line_put(&buffer_line, "no CUDA device");
            (void)mmgr_line_finish(&buffer_line);
        }
        return 0;
    }

    {
        VerbaLinea buffer_line = mmgr_line_over(text, text_size);
        mmgr_line_put(&buffer_line, "compute ");
        mmgr_line_decimal(&buffer_line, facts.major, 1u);
        mmgr_line_put(&buffer_line, ".");
        mmgr_line_decimal(&buffer_line, facts.minor, 1u);
        mmgr_line_put(&buffer_line, ", ");
        mmgr_line_decimal(&buffer_line, facts.processors, 1u);
        mmgr_line_put(&buffer_line, " SMs");
        (void)mmgr_line_finish(&buffer_line);
    }
    return (int)facts.processors;
}
