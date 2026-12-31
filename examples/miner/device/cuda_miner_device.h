// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file cuda_miner_device.h
 * @brief What the device sources of the miner share: SHA-256, the context and the shared front.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note This arm must agree with the two CPU arms exactly. The tests check it against the same
 *       published blocks. A disagreement is a defect, and not a tradeoff.
 */
#ifndef CUDA_MINER_DEVICE_H
#define CUDA_MINER_DEVICE_H

#include "platform/platform.h"
#include "platform/platform_device.h"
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
static __constant__ embed_u32 d_round_constant[64] = {MINER_ROUND_CONSTANTS};
#endif

/** @brief The standard's initial chaining value. */
#if defined(__CUDACC__)
static __constant__ embed_u32 d_initial_state[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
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

/** @brief The threads of a block of a scan. */
#define SCAN_THREADS 256u

/**
 * @brief Computes the part of the first block that is the same for every nonce.
 *
 * @param[in,out] parameters The launch parameters. This function fills their shared fields [BORROWS].
 */
void miner_shared_front(CudaScanParameters *parameters);

#endif
