// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_renyi_cuda.cu
 * @brief The count of the Renyi enumeration, on the device, and only the count.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note Only the count lives here. Deficits, predictions, controls and reports stay on the host,
 *       written once. A second implementation of a statistic is failure mode fifteen.
 * @note The layout of the three histograms follows their traffic, and not appearance. Byte windows
 *       are 32 KB. A block keeps them in shared memory, and pays one global write per bin at the end.
 *       Sixteen-bit windows are four megabytes: the size of the level two cache of this part.
 * @note Thus their atomics complete without a trip to memory. The wide window is four gigabytes, and its
 *       atomics do reach memory. For that reason, it is optional.
 * @note This architecture has no byte atomics. Preimage counts here are Poisson about a mean of
 *       one, and the largest over 2^32 draws sits near fourteen. Thus a byte cannot carry into its
 *       neighbor, and an atomicAdd on the 32-bit word that contains it, with a shifted increment,
 *       is exact.
 * @note That is an argument from the distribution. Thus the host checks the assumption, and does
 *       not trust it. If any count reaches 255, the run prints a warning, and does not report
 *       wrapped figures.
 */

#include "../../includes/platform/platform.h"
#include "../../includes/platform/platform_device.h"
#include "bench_renyi_cuda.h"
#include "verba_scribo/verba_linea.h"

/**
 * @brief The pool of the device. It holds the 32-bit window of four gigabytes, and the byte, word and leading zero
 *        windows beside it.
 */
extern "C" unsigned long long device_pool_bytes(void)
{
    return (4ULL << 30u) + (64ULL << 20u);
}

namespace
{

/** @brief Bins in a byte window. */
const unsigned BYTE_BINS = 256u;

/** @brief Aligned byte windows over the 256-bit digest. */
const unsigned BYTE_WINDOWS = 32u;

/** @brief Bins in a sixteen-bit window. */
const unsigned WORD_BINS = 65536u;

/** @brief Aligned sixteen-bit windows over the 256-bit digest. */
const unsigned WORD_WINDOWS = 16u;

/** @brief The standard's round constants. */
#if defined(__CUDACC__)
__constant__ embed_u32 d_round_constant[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};
#endif

/** @brief The standard's initial chaining value. */
#if defined(__CUDACC__)
__constant__ embed_u32 d_initial_state[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                                             0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
#endif

/** @brief Rotates a word right. */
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

/** @brief Compresses one block into a chaining value in registers. */
#if defined(__CUDACC__)
__device__ __forceinline__ void compress_block(embed_u32 *state, embed_u32 *schedule)
{
    EMBED_UNROLL(48)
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

    EMBED_UNROLL(64)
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

/** @brief Advances a splitmix64 state and returns its output. */
#if defined(__CUDACC__)
__device__ __forceinline__ embed_u64 splitmix64(embed_u64 &state)
{
    state += 0x9e3779b97f4a7c15ULL;
    embed_u64 mixed = state;
    mixed = (mixed ^ (mixed >> 30)) * 0xbf58476d1ce4e5b9ULL;
    mixed = (mixed ^ (mixed >> 27)) * 0x94d049bb133111ebULL;
    return mixed ^ (mixed >> 31);
}
#endif

/**
 * @brief Fills the thirty-two digest bytes for one nonce, in the standard's own output order.
 *
 * @param[in]  job    Midstate and header tail [BORROWS].
 * @param[in]  source Which function to evaluate.
 * @param[in]  nonce  The nonce.
 * @param[out] digest Thirty-two bytes [BORROWS].
 * @note Byte order here must match the host exactly. Otherwise the two arms count different events,
 *       and the acceptance test is meaningless. Standard order: the most significant byte of state
 *       word zero first, as sha256_hash would emit.
 */
#if defined(__CUDACC__)
__device__ __forceinline__ void digest_bytes(const RenyiCudaJob &job, int source, embed_u32 nonce,
                                             unsigned char *digest)
{
    if (source == 1)
    {
        EMBED_UNROLL(32)
        for (int at = 0; at < 32; at += 1)
        {
            digest[at] = 0u;
        }
        return;
    }

    if (source == 2)
    {
        EMBED_UNROLL(8)
        for (int copy = 0; copy < 8; copy += 1)
        {
            digest[(copy * 4) + 0] = (unsigned char)(nonce >> 24);
            digest[(copy * 4) + 1] = (unsigned char)(nonce >> 16);
            digest[(copy * 4) + 2] = (unsigned char)(nonce >> 8);
            digest[(copy * 4) + 3] = (unsigned char)nonce;
        }
        return;
    }

    if (source == 3)
    {
        embed_u64 state = (embed_u64)nonce;
        EMBED_UNROLL(4)
        for (int half = 0; half < 4; half += 1)
        {
            const embed_u64 drawn = splitmix64(state);
            EMBED_UNROLL(8)
            for (int byte = 0; byte < 8; byte += 1)
            {
                digest[(half * 8) + byte] = (unsigned char)(drawn >> (56 - (byte * 8)));
            }
        }
        return;
    }

    embed_u32 schedule[64];
    embed_u32 state[8];

    EMBED_UNROLL(8)
    for (int slot = 0; slot < 8; slot += 1)
    {
        state[slot] = job.midstate[slot];
    }
    schedule[0] = job.merkle_root_tail;
    schedule[1] = job.ntime;
    schedule[2] = job.nbits;
    schedule[3] = __byte_perm(nonce, 0u, 0x0123u);
    schedule[4] = 0x80000000u;
    EMBED_UNROLL(10)
    for (int slot = 5; slot < 15; slot += 1)
    {
        schedule[slot] = 0u;
    }
    schedule[15] = 0x00000280u;
    compress_block(state, schedule);

    EMBED_UNROLL(8)
    for (int slot = 0; slot < 8; slot += 1)
    {
        schedule[slot] = state[slot];
        state[slot] = d_initial_state[slot];
    }
    schedule[8] = 0x80000000u;
    EMBED_UNROLL(6)
    for (int slot = 9; slot < 15; slot += 1)
    {
        schedule[slot] = 0u;
    }
    schedule[15] = 0x00000100u;
    compress_block(state, schedule);

    EMBED_UNROLL(8)
    for (int word = 0; word < 8; word += 1)
    {
        digest[(word * 4) + 0] = (unsigned char)(state[word] >> 24);
        digest[(word * 4) + 1] = (unsigned char)(state[word] >> 16);
        digest[(word * 4) + 2] = (unsigned char)(state[word] >> 8);
        digest[(word * 4) + 3] = (unsigned char)state[word];
    }
}
#endif

/** @brief Reads a field of bits from the digest, with the digest as a ring, as the host does. */
#if defined(__CUDACC__)
__device__ __forceinline__ embed_u32 extract_bits(const unsigned char *digest, unsigned start, unsigned width)
{
    embed_u32 value = 0u;
    for (unsigned step = 0u; step < width; step += 1u)
    {
        const unsigned at = (start + step) & 255u;
        value = (value << 1) | (embed_u32)((digest[at >> 3] >> (7u - (at & 7u))) & 1u);
    }
    return value;
}
#endif

/** @brief Counts leading zero bits the way the protocol reads a digest, as the host does. */
#if defined(__CUDACC__)
__device__ __forceinline__ unsigned protocol_leading_zeros(const unsigned char *digest)
{
    unsigned leading = 0u;
    for (unsigned step = 0u; step < 32u; step += 1u)
    {
        const unsigned char value = digest[31u - step];
        if (value != 0u)
        {
            return leading + (unsigned)__clz((int)((unsigned)value << 24));
        }
        leading += 8u;
    }
    return 256u;
}
#endif

/**
 * @brief Enumerates a slice of the nonce domain and counts it.
 *
 * @param[in]     job          Midstate and header tail.
 * @param[in]     source       Which function to evaluate.
 * @param[in]     first        First nonce of this launch.
 * @param[in]     count        How many nonces this launch covers.
 * @param[in]     phase        Bit offset every window starts at.
 * @param[in,out] byte_window  32 by 256 device counters [BORROWS].
 * @param[in,out] word_window  16 by 65536 device counters [BORROWS].
 * @param[in,out] leading_zero 257 device counters [BORROWS].
 * @param[in,out] wide_window  2^32 packed byte counters, or null [BORROWS].
 * @note Byte windows go through shared memory, because 32 KB fits, and the traffic is heavy. The
 *       sixteen-bit windows are four megabytes: the level two cache of this part. Thus their atomics
 *       stay on chip without any help from here.
 */
PLATFORM_DEVICE_KERNEL(count_nonces, RenyiCudaJob job, int source, embed_u64 first, embed_u64 count, unsigned phase,
                       unsigned long long *byte_window, unsigned long long *word_window,
                       unsigned long long *leading_zero, unsigned int *wide_window)
#if defined(__CUDACC__)
{
    __shared__ unsigned int local_byte[BYTE_WINDOWS * BYTE_BINS];
    __shared__ unsigned int local_zero[257];

    for (unsigned slot = threadIdx.x; slot < (BYTE_WINDOWS * BYTE_BINS); slot += blockDim.x)
    {
        local_byte[slot] = 0u;
    }
    for (unsigned slot = threadIdx.x; slot < 257u; slot += blockDim.x)
    {
        local_zero[slot] = 0u;
    }
    __syncthreads();

    const embed_u64 stride = (embed_u64)gridDim.x * blockDim.x;
    for (embed_u64 step = (embed_u64)blockIdx.x * blockDim.x + threadIdx.x; step < count; step += stride)
    {
        unsigned char digest[32];
        const embed_u32 nonce = (embed_u32)(first + step);
        digest_bytes(job, source, nonce, digest);

        if (phase == 0u)
        {
            EMBED_UNROLL(BYTE_WINDOWS)
            for (unsigned window = 0u; window < BYTE_WINDOWS; window += 1u)
            {
                atomicAdd(&local_byte[(window * BYTE_BINS) + digest[window]], 1u);
            }
            for (unsigned window = 0u; window < WORD_WINDOWS; window += 1u)
            {
                const unsigned value = ((unsigned)digest[window * 2u] << 8) | (unsigned)digest[(window * 2u) + 1u];
                atomicAdd(&word_window[(window * WORD_BINS) + value], 1ULL);
            }
        }
        else
        {
            for (unsigned window = 0u; window < BYTE_WINDOWS; window += 1u)
            {
                const unsigned value = extract_bits(digest, (window * 8u) + phase, 8u);
                atomicAdd(&local_byte[(window * BYTE_BINS) + value], 1u);
            }
            for (unsigned window = 0u; window < WORD_WINDOWS; window += 1u)
            {
                const unsigned value = extract_bits(digest, (window * 16u) + phase, 16u);
                atomicAdd(&word_window[(window * WORD_BINS) + value], 1ULL);
            }
        }

        atomicAdd(&local_zero[protocol_leading_zeros(digest)], 1u);

        if (wide_window != nullptr)
        {
            const embed_u32 value = ((embed_u32)digest[0] << 24) | ((embed_u32)digest[1] << 16) |
                                    ((embed_u32)digest[2] << 8) | (embed_u32)digest[3];
            // No byte atomics exist here. The counts are Poisson about one, and the largest over
            // 2^32 draws sits near fourteen. Thus a byte cannot carry into its neighbor, and an add
            // of a shifted one to the word that contains it is exact. The host checks that
            // assumption afterwards, and does not trust it.
            atomicAdd(&wide_window[value >> 2], 1u << ((value & 3u) * 8u));
        }
    }
    __syncthreads();

    for (unsigned slot = threadIdx.x; slot < (BYTE_WINDOWS * BYTE_BINS); slot += blockDim.x)
    {
        if (local_byte[slot] != 0u)
        {
            atomicAdd(&byte_window[slot], (unsigned long long)local_byte[slot]);
        }
    }
    for (unsigned slot = threadIdx.x; slot < 257u; slot += blockDim.x)
    {
        if (local_zero[slot] != 0u)
        {
            atomicAdd(&leading_zero[slot], (unsigned long long)local_zero[slot]);
        }
    }
}
#endif

/** @brief Reports a CUDA failure once, with the call that produced it. */
int complain(const char *what)
{
    {
        char error_text[512];
        VerbaLinea error_line = mmgr_line_over(error_text, sizeof(error_text));
        mmgr_line_put(&error_line, "  [!] ");
        mmgr_line_put(&error_line, what);
        mmgr_line_put(&error_line, "\n");
        platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
    }
    return 0;
}

} // namespace

extern "C" int renyi_cuda_available(char *text, embed_word text_size)
{
    // the device answers where the pool of the device comes from the system
    if (!platform_device_storage_taken())
    {
        return 0;
    }
    if ((text != nullptr) && (text_size != 0u))
    {
        text[0] = '\0';
    }
    return 1;
}

extern "C" int renyi_cuda_count(const RenyiCudaJob *job, int source, embed_u64 domain, unsigned phase,
                                embed_u64 *byte_window, embed_u64 *word_window, embed_u64 *leading_zero,
                                unsigned char *wide_window)
{
    const embed_word byte_bytes = (embed_word)BYTE_WINDOWS * BYTE_BINS * sizeof(unsigned long long);
    const embed_word word_bytes = (embed_word)WORD_WINDOWS * WORD_BINS * sizeof(unsigned long long);
    const embed_word zero_bytes = 257u * sizeof(unsigned long long);
    const embed_word wide_bytes = (embed_word)1u << 32;

    unsigned long long *device_byte = nullptr;
    unsigned long long *device_word = nullptr;
    unsigned long long *device_zero = nullptr;
    unsigned int *device_wide = nullptr;

    // each window a cell of the pool of the device, every byte 0 as the take gives it
    if (!platform_device_room_taken(byte_bytes, platform_place_g_program_owner, 1, (void **)&device_byte))
    {
        return complain("byte window allocation");
    }
    if (!platform_device_room_taken(word_bytes, platform_place_g_program_owner, 1, (void **)&device_word))
    {
        platform_device_given(device_byte, platform_place_g_program_owner);
        return complain("word window allocation");
    }
    if (!platform_device_room_taken(zero_bytes, platform_place_g_program_owner, 1, (void **)&device_zero))
    {
        platform_device_given(device_word, platform_place_g_program_owner);
        platform_device_given(device_byte, platform_place_g_program_owner);
        return complain("leading zero allocation");
    }

    if ((wide_window != nullptr) &&
        !platform_device_room_taken(wide_bytes, platform_place_g_program_owner, 1, (void **)&device_wide))
    {
        platform_device_given(device_zero, platform_place_g_program_owner);
        platform_device_given(device_word, platform_place_g_program_owner);
        platform_device_given(device_byte, platform_place_g_program_owner);
        // Fail loudly, and do not carry on without the family. A family that is silently absent
        // reads exactly like a family that measured nothing.
        return complain("four gigabyte wide window allocation");
    }

    const unsigned threads = 256u;
    const unsigned blocks = 4096u;
    PLATFORM_DEVICE_LAUNCH(count_nonces, blocks, threads, 0u, *job, source, 0ULL, domain, phase, device_byte,
                           device_word, device_zero, device_wide);

    if (!platform_device_waited())
    {
        platform_device_given(device_wide, platform_place_g_program_owner);
        platform_device_given(device_zero, platform_place_g_program_owner);
        platform_device_given(device_word, platform_place_g_program_owner);
        platform_device_given(device_byte, platform_place_g_program_owner);
        return complain("kernel");
    }

    // Read back into scratch and add, because the contract says these counters accumulate. The scratch is a cell of
    // the temporary tier of the host pool, which the call gives back before it returns
    unsigned long long *const scratch =
        (unsigned long long *)platform_cell_taken((embed_word)WORD_WINDOWS * WORD_BINS * sizeof(unsigned long long),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (scratch == nullptr)
    {
        platform_device_given(device_wide, platform_place_g_program_owner);
        platform_device_given(device_zero, platform_place_g_program_owner);
        platform_device_given(device_word, platform_place_g_program_owner);
        platform_device_given(device_byte, platform_place_g_program_owner);
        return complain("scratch of the read back");
    }

    (void)platform_device_crossed_out(scratch, device_byte, byte_bytes);
    for (embed_word slot = 0u; slot < ((embed_word)BYTE_WINDOWS * BYTE_BINS); slot += 1u)
    {
        byte_window[slot] += (embed_u64)scratch[slot];
    }

    (void)platform_device_crossed_out(scratch, device_word, word_bytes);
    for (embed_word slot = 0u; slot < ((embed_word)WORD_WINDOWS * WORD_BINS); slot += 1u)
    {
        word_window[slot] += (embed_u64)scratch[slot];
    }

    (void)platform_device_crossed_out(scratch, device_zero, zero_bytes);
    for (embed_word slot = 0u; slot < 257u; slot += 1u)
    {
        leading_zero[slot] += (embed_u64)scratch[slot];
    }

    platform_cell_released(scratch, platform_place_g_program_owner);

    const int read_back = (wide_window == nullptr) || platform_device_crossed_out(wide_window, device_wide, wide_bytes);
    platform_device_given(device_wide, platform_place_g_program_owner);
    platform_device_given(device_zero, platform_place_g_program_owner);
    platform_device_given(device_word, platform_place_g_program_owner);
    platform_device_given(device_byte, platform_place_g_program_owner);
    return read_back ? 1 : complain("wide window read back");
}
