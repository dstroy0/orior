// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_depth_cuda.cu
 * @brief The depth sweep on the device, deep enough to find where the inverse direction dies.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note In bench_depth, the forward direction dies at nine rounds, and the inverse still reads 51.8
 *       standard errors at twelve. That bench stops at twelve for want of samples. Thus a host
 *       figure for the inverse is a lower bound, and not a measurement. This bench goes deeper.
 * @note Only the count moves to the device. bench_depth_score.h does the score, and both arms
 *       include it. A sum of Hamming distances turned into standard errors is four lines of
 *       arithmetic. A second copy of it would be failure mode fifteen.
 * @note The bench reads every word, and not one. A readout chosen in advance can drive a result. The
 *       word that survives is the least overwritten end of the shift chain, and not the most mixed.
 *       Thus a read of the most mixed word understates both directions.
 * @note The bench checks the round trip on the device before any measurement with it. An inverse
 *       that is not the inverse would make every number below meaningless. One kernel rules it out.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "bench_depth_score.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "verba_scribo/verba_linea.h"

#include "../../includes/platform/platform_device.h"
#ifdef _MSC_VER
#include <intrin.h>
#endif

#include "embed_types.h"

namespace
{

/** @brief Words in a chaining value. */
const unsigned WORDS = 8u;

/** @brief The standard's round constants. */
#if defined(__CUDACC__)
__constant__ embed_u32 d_constant[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};

__device__ __forceinline__ embed_u32 turn(embed_u32 value, embed_u32 by)
{
    return __funnelshift_r(value, value, by);
}

__device__ __forceinline__ embed_u32 mix_high(embed_u32 value)
{
    return turn(value, 6u) ^ turn(value, 11u) ^ turn(value, 25u);
}

__device__ __forceinline__ embed_u32 mix_low(embed_u32 value)
{
    return turn(value, 2u) ^ turn(value, 13u) ^ turn(value, 22u);
}
#endif

/** @brief One round forward. */
#if defined(__CUDACC__)
__device__ __forceinline__ void step(embed_u32 *state, unsigned round, embed_u32 word)
{
    const embed_u32 choose = state[6] ^ (state[4] & (state[5] ^ state[6]));
    const embed_u32 carry_one = state[7] + mix_high(state[4]) + choose + d_constant[round] + word;
    const embed_u32 majority = (state[0] & state[1]) | (state[2] & (state[0] ^ state[1]));
    const embed_u32 carry_two = mix_low(state[0]) + majority;

    state[7] = state[6];
    state[6] = state[5];
    state[5] = state[4];
    state[4] = state[3] + carry_one;
    state[3] = state[2];
    state[2] = state[1];
    state[1] = state[0];
    state[0] = carry_one + carry_two;
}
#endif

/** @brief One round backward, which the bijection guarantees exists. */
#if defined(__CUDACC__)
__device__ __forceinline__ void unstep(embed_u32 *state, unsigned round, embed_u32 word)
{
    const embed_u32 before_a = state[1];
    const embed_u32 before_b = state[2];
    const embed_u32 before_c = state[3];
    const embed_u32 before_e = state[5];
    const embed_u32 before_f = state[6];
    const embed_u32 before_g = state[7];

    const embed_u32 majority = (before_a & before_b) | (before_c & (before_a ^ before_b));
    const embed_u32 carry_two = mix_low(before_a) + majority;
    const embed_u32 carry_one = state[0] - carry_two;
    const embed_u32 before_d = state[4] - carry_one;
    const embed_u32 choose = before_g ^ (before_e & (before_f ^ before_g));
    const embed_u32 before_h = carry_one - mix_high(before_e) - choose - d_constant[round] - word;

    state[0] = before_a;
    state[1] = before_b;
    state[2] = before_c;
    state[3] = before_d;
    state[4] = before_e;
    state[5] = before_f;
    state[6] = before_g;
    state[7] = before_h;
}

__device__ __forceinline__ embed_u64 splitmix(embed_u64 &state)
{
    state += 0x9e3779b97f4a7c15ULL;
    embed_u64 mixed = state;
    mixed = (mixed ^ (mixed >> 30)) * 0xbf58476d1ce4e5b9ULL;
    mixed = (mixed ^ (mixed >> 27)) * 0x94d049bb133111ebULL;
    return mixed ^ (mixed >> 31);
}
#endif

/**
 * @brief Checks that the inverse returns what the forward step produced.
 *
 * @param[in]     trials How many random states to try.
 * @param[in]     seed   Where the generator starts.
 * @param[in,out] wrong  Counts the states that did not return [BORROWS].
 * @note Run this before any measurement. An inverse that is not the inverse makes every reading below
 *       it meaningless. One kernel rules it out.
 */
PLATFORM_DEVICE_KERNEL(round_trip, embed_u64 trials, embed_u64 seed, unsigned long long *wrong)
#if defined(__CUDACC__)
{
    const embed_u64 stride = (embed_u64)gridDim.x * blockDim.x;
    for (embed_u64 at = (embed_u64)blockIdx.x * blockDim.x + threadIdx.x; at < trials; at += stride)
    {
        embed_u64 generator = seed + at;
        embed_u32 state[WORDS];
        embed_u32 retained[WORDS];
        for (unsigned slot = 0u; slot < WORDS; slot += 1u)
        {
            state[slot] = (embed_u32)splitmix(generator);
            retained[slot] = state[slot];
        }
        const embed_u32 word = (embed_u32)splitmix(generator);
        const unsigned round = (unsigned)(splitmix(generator) % 64u);

        step(state, round, word);
        unstep(state, round, word);

        for (unsigned slot = 0u; slot < WORDS; slot += 1u)
        {
            if (state[slot] != retained[slot])
            {
                atomicAdd(wrong, 1ULL);
                break;
            }
        }
    }
}
#endif

/**
 * @brief Runs pairs at a given weight and depth, and accumulates Hamming distance per word.
 *
 * @param[in]     trials      How many pairs.
 * @param[in]     seed        Where the generator starts.
 * @param[in]     weight_low  Fewest bits to differ.
 * @param[in]     weight_high Most bits to differ.
 * @param[in]     rounds      How many rounds.
 * @param[in]     backward    Nonzero to walk the inverse.
 * @param[in,out] sums        Eight accumulators, one per state word [BORROWS].
 * @param[in,out] counted     How many pairs the kernel actually used [BORROWS].
 * @note The flipped positions are distinct. Independent draws let two land on the same bit and
 *       cancel. A request for sixteen then delivers fourteen, and the pair lands in the wrong
 *       stratum. That gives a wrong label to every row of a table stratified by weight.
 */
PLATFORM_DEVICE_KERNEL(walk, embed_u64 trials, embed_u64 seed, unsigned weight_low, unsigned weight_high,
                       unsigned rounds, int backward, unsigned long long *sums, unsigned long long *counted)
#if defined(__CUDACC__)
{
    const embed_u64 stride = (embed_u64)gridDim.x * blockDim.x;
    unsigned long long local[WORDS];
    for (unsigned slot = 0u; slot < WORDS; slot += 1u)
    {
        local[slot] = 0u;
    }
    unsigned long long seen = 0u;

    for (embed_u64 at = (embed_u64)blockIdx.x * blockDim.x + threadIdx.x; at < trials; at += stride)
    {
        embed_u64 generator = seed + (at * 0x2545f4914f6cdd1dULL);

        embed_u32 words[24];
        for (unsigned slot = 0u; slot < 24u; slot += 1u)
        {
            words[slot] = (embed_u32)splitmix(generator);
        }

        embed_u32 left[WORDS];
        embed_u32 right[WORDS];
        for (unsigned slot = 0u; slot < WORDS; slot += 1u)
        {
            left[slot] = (embed_u32)splitmix(generator);
            right[slot] = left[slot];
        }

        const unsigned span = weight_high - weight_low + 1u;
        const unsigned flips = weight_low + (unsigned)(splitmix(generator) % span);
        unsigned chosen[32];
        unsigned placed = 0u;
        while (placed < flips)
        {
            const unsigned where = (unsigned)(splitmix(generator) % 256u);
            int already = 0;
            for (unsigned seen_at = 0u; seen_at < placed; seen_at += 1u)
            {
                already |= (chosen[seen_at] == where) ? 1 : 0;
            }
            if (already == 0)
            {
                chosen[placed] = where;
                placed += 1u;
            }
        }
        for (unsigned bit = 0u; bit < flips; bit += 1u)
        {
            right[chosen[bit] / 32u] ^= (1u << (chosen[bit] % 32u));
        }

        for (unsigned turn_at = 0u; turn_at < rounds; turn_at += 1u)
        {
            if (backward != 0)
            {
                const unsigned which = rounds - 1u - turn_at;
                unstep(left, which, words[which]);
                unstep(right, which, words[which]);
            }
            else
            {
                step(left, turn_at, words[turn_at]);
                step(right, turn_at, words[turn_at]);
            }
        }

        for (unsigned slot = 0u; slot < WORDS; slot += 1u)
        {
            local[slot] += (unsigned long long)__popc(left[slot] ^ right[slot]);
        }
        seen += 1u;
    }

    for (unsigned slot = 0u; slot < WORDS; slot += 1u)
    {
        atomicAdd(&sums[slot], local[slot]);
    }
    atomicAdd(counted, seen);
}
#endif

/**
 * @brief The same walk, read one bit position at a time instead of one word at a time.
 *
 * @param[in]     trials      How many pairs to draw.
 * @param[in]     seed        Stream seed.
 * @param[in]     weight_low  Fewest bits to flip.
 * @param[in]     weight_high Most bits to flip.
 * @param[in]     rounds      How deep to go.
 * @param[in]     backward    Nonzero to run the inverse.
 * @param[in,out] differed    Room for 256 counters, one per bit position [BORROWS].
 * @param[in,out] counted     How many pairs the kernel actually used [BORROWS].
 * @note The mean Hamming distance of a word is the sum of thirty-two bit rates. Thus two positions
 *       that lean opposite ways cancel in the word reading, and survive here. This is the same
 *       experiment without the sum. That is the only relevant difference.
 * @note Shared counters, and one global atomic per position at the end. Two hundred and fifty-six
 *       global atomics per pair would cost more than the SHA-256 rounds under measurement.
 */
PLATFORM_DEVICE_KERNEL(walk_bits, embed_u64 trials, embed_u64 seed, unsigned weight_low, unsigned weight_high,
                       unsigned rounds, int backward, unsigned long long *differed, unsigned long long *counted)
#if defined(__CUDACC__)
{
    __shared__ unsigned long long tally[256];
    for (unsigned at = threadIdx.x; at < 256u; at += blockDim.x)
    {
        tally[at] = 0u;
    }
    __syncthreads();

    const embed_u64 stride = (embed_u64)gridDim.x * blockDim.x;
    unsigned long long seen = 0u;

    for (embed_u64 at = (embed_u64)blockIdx.x * blockDim.x + threadIdx.x; at < trials; at += stride)
    {
        embed_u64 generator = seed + (at * 0x2545f4914f6cdd1dULL);

        embed_u32 words[24];
        for (unsigned slot = 0u; slot < 24u; slot += 1u)
        {
            words[slot] = (embed_u32)splitmix(generator);
        }

        embed_u32 left[WORDS];
        embed_u32 right[WORDS];
        for (unsigned slot = 0u; slot < WORDS; slot += 1u)
        {
            left[slot] = (embed_u32)splitmix(generator);
            right[slot] = left[slot];
        }

        const unsigned span = weight_high - weight_low + 1u;
        const unsigned flips = weight_low + (unsigned)(splitmix(generator) % span);
        unsigned chosen[32];
        unsigned placed = 0u;
        while (placed < flips)
        {
            const unsigned where = (unsigned)(splitmix(generator) % 256u);
            int already = 0;
            for (unsigned seen_at = 0u; seen_at < placed; seen_at += 1u)
            {
                already |= (chosen[seen_at] == where) ? 1 : 0;
            }
            if (already == 0)
            {
                chosen[placed] = where;
                placed += 1u;
            }
        }
        for (unsigned bit = 0u; bit < flips; bit += 1u)
        {
            right[chosen[bit] / 32u] ^= (1u << (chosen[bit] % 32u));
        }

        for (unsigned turn_at = 0u; turn_at < rounds; turn_at += 1u)
        {
            if (backward != 0)
            {
                const unsigned which = rounds - 1u - turn_at;
                unstep(left, which, words[which]);
                unstep(right, which, words[which]);
            }
            else
            {
                step(left, turn_at, words[turn_at]);
                step(right, turn_at, words[turn_at]);
            }
        }

        for (unsigned slot = 0u; slot < WORDS; slot += 1u)
        {
            embed_u32 apart = left[slot] ^ right[slot];
            while (apart != 0u)
            {
                const unsigned bit = (unsigned)__ffs((int)apart) - 1u;
                atomicAdd(&tally[(slot * 32u) + bit], 1ULL);
                apart &= apart - 1u;
            }
        }
        seen += 1u;
    }
    __syncthreads();

    for (unsigned at = threadIdx.x; at < 256u; at += blockDim.x)
    {
        atomicAdd(&differed[at], tally[at]);
    }

    // Every thread carries its own count, exactly as the word kernel does. An add of this from one
    // thread of the block would divide the denominator by the block size, and inflate every score
    // by eleven.
    atomicAdd(counted, seen);
}
#endif

/**
 * @brief The message schedule of the standard, expanded from sixteen words to sixty-four.
 *
 * @param[in,out] schedule Sixty-four words, the first sixteen already filled [BORROWS].
 * @note Every arm above feeds twenty-four independent uniform words. That differs from SHA-256 in
 *       the relevant way. The same word goes to both members of a pair, and therefore cancels out of
 *       the additive difference exactly. Thus the schedule contributes nothing, and those arms
 *       measure state diffusion alone.
 * @note A difference in the message does not cancel, because expansion carries it into every later
 *       word. A miner actually varies that difference.
 */
EMBED_HOST_DEVICE inline void expand(embed_u32 *schedule)
{
    for (unsigned at = 16u; at < 64u; at += 1u)
    {
        const embed_u32 behind_fifteen = schedule[at - 15u];
        const embed_u32 behind_two = schedule[at - 2u];
        const embed_u32 low = ((behind_fifteen >> 7) | (behind_fifteen << 25)) ^
                              ((behind_fifteen >> 18) | (behind_fifteen << 14)) ^ (behind_fifteen >> 3);
        const embed_u32 high =
            ((behind_two >> 17) | (behind_two << 15)) ^ ((behind_two >> 19) | (behind_two << 13)) ^ (behind_two >> 10);
        schedule[at] = schedule[at - 16u] + low + schedule[at - 7u] + high;
    }
}

/**
 * @brief The forward walk with the difference in the message instead of in the state.
 *
 * @param[in]     trials   How many pairs to draw.
 * @param[in]     seed     Stream seed.
 * @param[in]     rounds   How deep to go.
 * @param[in]     where    Which bit of the nonce word to flip, 0 to 31.
 * @param[in,out] sums     Room for WORDS accumulators [BORROWS].
 * @param[in,out] counted  How many pairs the kernel actually used [BORROWS].
 * @note Both members start from an identical chaining state, and an identical message. Only one bit
 *       of word three differs: where the nonce of a Bitcoin header sits. The schedule is that of the
 *       standard. Thus that one bit expands, and does not elide.
 */
PLATFORM_DEVICE_KERNEL(walk_nonce, embed_u64 trials, embed_u64 seed, unsigned rounds, unsigned where,
                       unsigned long long *sums, unsigned long long *counted)
#if defined(__CUDACC__)
{
    const embed_u64 stride = (embed_u64)gridDim.x * blockDim.x;
    unsigned long long local[WORDS];
    for (unsigned slot = 0u; slot < WORDS; slot += 1u)
    {
        local[slot] = 0u;
    }
    unsigned long long seen = 0u;

    for (embed_u64 at = (embed_u64)blockIdx.x * blockDim.x + threadIdx.x; at < trials; at += stride)
    {
        embed_u64 generator = seed + (at * 0x2545f4914f6cdd1dULL);

        embed_u32 left_schedule[64];
        embed_u32 right_schedule[64];
        for (unsigned slot = 0u; slot < 16u; slot += 1u)
        {
            left_schedule[slot] = (embed_u32)splitmix(generator);
            right_schedule[slot] = left_schedule[slot];
        }

        // Word three is the nonce in a Bitcoin header's second block. One bit of it, expanded by
        // the standard's schedule, is the whole difference.
        right_schedule[3] ^= (1u << where);
        expand(left_schedule);
        expand(right_schedule);

        embed_u32 left[WORDS];
        embed_u32 right[WORDS];
        for (unsigned slot = 0u; slot < WORDS; slot += 1u)
        {
            left[slot] = (embed_u32)splitmix(generator);
            right[slot] = left[slot];
        }

        for (unsigned turn_at = 0u; turn_at < rounds; turn_at += 1u)
        {
            step(left, turn_at, left_schedule[turn_at]);
            step(right, turn_at, right_schedule[turn_at]);
        }

        for (unsigned slot = 0u; slot < WORDS; slot += 1u)
        {
            local[slot] += (unsigned long long)__popc(left[slot] ^ right[slot]);
        }
        seen += 1u;
    }

    for (unsigned slot = 0u; slot < WORDS; slot += 1u)
    {
        atomicAdd(&sums[slot], local[slot]);
    }
    atomicAdd(counted, seen);
}
#endif

/** @brief A straight line fitted to log2 of a decay, and the window of the fit. */
struct Decay
{
    double per_round; ///< Slope in bits per round. Negative, because a decay falls.
    double at_zero;   ///< Where the line sits at round zero, in bits.
    unsigned first;   ///< First round in the fit window.
    unsigned last;    ///< Last round in the fit window.
    unsigned used;    ///< How many rounds the fit used.
};

/**
 * @brief Fits a straight line to the logarithm of a decay, over the rounds that are clearly signal.
 *
 * @param[in] readings One reading per round, indexed by round [BORROWS].
 * @param[in] deepest  Highest round present in the array.
 * @param[in] floor    The noise floor, measured, and not assumed.
 * @return             The fitted line and the window used.
 * @note The window is every contiguous round whose reading stands at least a hundredfold above the
 *       floor, from the shallowest such round. That threshold makes the fit a statement about the
 *       decay, and not about the floor. A reading near the floor is mostly noise, and would drag the
 *       slope toward zero.
 * @note The fit is on log2. A geometric decay is a straight line, and the slope is the factor per
 *       round. A fit to the readings themselves would weight the deep rounds at nothing.
 */
Decay fit_decay(const double *readings, unsigned deepest, double floor_at, double ceiling)
{
    Decay out = {0.0, 0.0, 0u, 0u, 0u};
    const double wanted = floor_at * 100.0;
    const double pinned = ceiling * 0.95;

    // Rounds where no difference reached the least-diffused word all read the ceiling, identically.
    // Thus they describe the chain length, and not any decay. A fit through them drags the slope
    // toward zero: it can report 1.469 per round for a decay whose own ratios reach 30.
    unsigned first = 0u;
    while ((first <= deepest) && ((readings[first] < wanted) || (readings[first] >= pinned)))
    {
        first += 1u;
    }
    unsigned last = first;
    while (((last + 1u) <= deepest) && (readings[last + 1u] >= wanted))
    {
        last += 1u;
    }
    if ((first > deepest) || ((last - first) < 1u))
    {
        return out;
    }

    double sum_round = 0.0;
    double sum_bits = 0.0;
    double sum_both = 0.0;
    double sum_square = 0.0;
    double counted = 0.0;
    for (unsigned round_at = first; round_at <= last; round_at += 1u)
    {
        const double bits = (arith_log(readings[round_at]) / arith_log(2.0));
        const double where = (double)round_at;
        sum_round += where;
        sum_bits += bits;
        sum_both += where * bits;
        sum_square += where * where;
        counted += 1.0;
    }

    const double spread = (counted * sum_square) - (sum_round * sum_round);
    if (spread == 0.0)
    {
        return out;
    }
    out.per_round = ((counted * sum_both) - (sum_round * sum_bits)) / spread;
    out.at_zero = (sum_bits - (out.per_round * sum_round)) / counted;
    out.first = first;
    out.last = last;
    out.used = (unsigned)counted;
    return out;
}

} // namespace

int program_main(int argc, char **argv)
{
    const unsigned trial_bits =
        (argc > 1) ? (unsigned)(int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = argv[1]) : 24u;
    const unsigned deepest =
        (argc > 2) ? (unsigned)(int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = argv[2]) : 24u;
    const embed_u64 trials = (embed_u64)1u << trial_bits;

    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  The depth sweep on the device, deep enough to find the end\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "\n  The host sweep found the forward direction dying at nine rounds and the\n");
    mmgr_line_put(platform_line_out(),
                  "  inverse still reading 51.8 standard errors at twelve, where it stopped for want\n");
    mmgr_line_put(platform_line_out(),
                  "  of samples. Every envelope figure quoting the inverse is therefore a lower\n");
    mmgr_line_put(platform_line_out(), "  bound instead of a measurement, and this exists to end that.\n");
    mmgr_line_put(platform_line_out(), "\n  Pairs per cell: 2^");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(trial_bits), 1u);
    mmgr_line_put(platform_line_out(), " = ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)((unsigned long long)trials), 1u);
    mmgr_line_put(platform_line_out(), ". Depth swept to ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(deepest), 1u);
    mmgr_line_put(platform_line_out(), " rounds. Every word read.\n");

    unsigned long long *device_wrong = nullptr;
    unsigned long long *device_sums = nullptr;
    unsigned long long *device_counted = nullptr;
    (void)platform_device_room_taken(EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, 1,
                                     (void **)&device_wrong);
    (void)platform_device_room_taken(WORDS * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, 1,
                                     (void **)&device_sums);
    (void)platform_device_room_taken(EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, 1,
                                     (void **)&device_counted);

    (void)platform_device_filled(device_wrong, (unsigned char)(0), EMBED_SIZEOF(unsigned long long));
    PLATFORM_DEVICE_LAUNCH(round_trip, 1024, 256, 0u, 1000000ULL, 20260908ULL, device_wrong);
    (void)platform_device_waited();
    unsigned long long wrong = 0u;
    (void)platform_device_crossed_out(&wrong, device_wrong, EMBED_SIZEOF(wrong));
    mmgr_line_put(platform_line_out(), "\n  round trips forward then back : 1000000, of those that did not return: ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(wrong), 1u);
    mmgr_line_put(platform_line_out(), "\n");
    if (wrong != 0u)
    {
        mmgr_line_put(platform_line_out(),
                      "\n  [!] the inverse is not the inverse, so nothing below it means anything.\n");
        return 1;
    }

    const unsigned STRATA = 5u;
    const unsigned low[STRATA] = {1u, 2u, 3u, 5u, 9u};
    const unsigned high[STRATA] = {1u, 2u, 4u, 8u, 16u};

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "bits differ", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "forward dies", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "inverted dies", 16u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------", 16u);
    mmgr_line_put(platform_line_out(), "\n");

    for (unsigned band = 0u; band < STRATA; band += 1u)
    {
        unsigned dies[2] = {0u, 0u};

        for (int backward = 0; backward < 2; backward += 1)
        {
            for (unsigned rounds = 1u; rounds <= deepest; rounds += 1u)
            {
                (void)platform_device_filled(device_sums, (unsigned char)(0), WORDS * EMBED_SIZEOF(unsigned long long));
                (void)platform_device_filled(device_counted, (unsigned char)(0), EMBED_SIZEOF(unsigned long long));
                PLATFORM_DEVICE_LAUNCH(walk, 2048, 128, 0u, trials, 20260908ULL + (rounds * 7919ULL) + band, low[band],
                                       high[band], rounds, backward, device_sums, device_counted);
                (void)platform_device_waited();

                unsigned long long sums[WORDS];
                unsigned long long counted = 0u;
                (void)platform_device_crossed_out(sums, device_sums, EMBED_SIZEOF(sums));
                (void)platform_device_crossed_out(&counted, device_counted, EMBED_SIZEOF(counted));

                // Every word, and the strongest taken. The word that survives is the least overwritten
                // end of the shift chain: the opposite of a choice of the most mixed word.
                double strongest = 0.0;
                for (unsigned slot = 0u; slot < WORDS; slot += 1u)
                {
                    const double score = bench_depth_score((double)sums[slot], (double)counted);
                    const double size = (score < 0.0) ? -score : score;
                    strongest = (size > strongest) ? size : strongest;
                }

                if ((dies[backward] == 0u) && (strongest < 4.0))
                {
                    dies[backward] = rounds;
                }
            }
        }

        char label[16];
        if (low[band] == high[band])
        {
            {
                VerbaLinea text_line = mmgr_line_over(label, EMBED_SIZEOF(label));
                mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(low[band]), 1u);
                (void)mmgr_line_finish(&text_line);
            }
        }
        else
        {
            {
                VerbaLinea text_line = mmgr_line_over(label, EMBED_SIZEOF(label));
                mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(low[band]), 1u);
                mmgr_line_put(&text_line, " to ");
                mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(high[band]), 1u);
                (void)mmgr_line_finish(&text_line);
            }
        }

        char forward_label[16];
        char backward_label[16];
        {
            VerbaLinea text_line = mmgr_line_over(forward_label, EMBED_SIZEOF(forward_label));
            mmgr_line_put(&text_line, (dies[0] == 0u) ? "past " : "");
            mmgr_line_decimal(&text_line, (embed_u64)(unsigned)((dies[0] == 0u) ? deepest : dies[0]), 1u);
            (void)mmgr_line_finish(&text_line);
        }
        {
            VerbaLinea text_line = mmgr_line_over(backward_label, EMBED_SIZEOF(backward_label));
            mmgr_line_put(&text_line, (dies[1] == 0u) ? "past " : "");
            mmgr_line_decimal(&text_line, (embed_u64)(unsigned)((dies[1] == 0u) ? deepest : dies[1]), 1u);
            (void)mmgr_line_finish(&text_line);
        }

        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_right(platform_line_out(), label, 12u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), forward_label, 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), backward_label, 16u);
        mmgr_line_put(platform_line_out(), "\n");
    }

    // ---------------------------------------------------------------------------------------
    // Exactly zero, or merely tiny?
    //
    // The statistic scales as the square root of the sample. More pairs can never push a signal
    // that is exactly zero past a threshold. They can always push one that is small but nonzero.
    // Forward stops at ten rounds, and stays there under sixty-four times the samples, while the
    // inverse keeps a rise. Those two cases differ in that way, and not in depth.
    //
    // A direct check is possible. Read the statistic itself, and not where it crosses four. A
    // column flat near zero across sample sizes is exactly zero. A column that grows like the
    // square root of the sample is nonzero, and merely small.
    // ---------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  Exactly zero, or merely tiny\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The statistic grows as the square root of the sample, an exactly zero signal\n");
    mmgr_line_put(platform_line_out(),
                  "  cannot be pushed past a threshold by more pairs and a small nonzero one always\n");
    mmgr_line_put(platform_line_out(), "  can. Reading the statistic instead of its crossing separates the two.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Weight one. Doubling the pairs multiplies a real signal by 1.414 and leaves a\n");
    mmgr_line_put(platform_line_out(), "  zero one alone.\n");

    for (int backward = 0; backward < 2; backward += 1)
    {
        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put(platform_line_out(), (backward != 0) ? "inverse" : "forward");
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_right(platform_line_out(), "rounds", 8u);
        for (unsigned shift = 0u; shift < 3u; shift += 1u)
        {
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_put_right(platform_line_out(),
                                (shift == 0u) ? "at 2^22" : ((shift == 1u) ? "at 2^24" : "at 2^26"), 14u);
        }
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "ratio", 12u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_right(platform_line_out(), "--------", 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "--------------", 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "--------------", 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "--------------", 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "------------", 12u);
        mmgr_line_put(platform_line_out(), "\n");

        for (unsigned rounds = 9u; rounds <= 18u; rounds += 1u)
        {
            double seen[3];
            for (unsigned shift = 0u; shift < 3u; shift += 1u)
            {
                const embed_u64 many = (embed_u64)1u << (22u + (shift * 2u));
                (void)platform_device_filled(device_sums, (unsigned char)(0), WORDS * EMBED_SIZEOF(unsigned long long));
                (void)platform_device_filled(device_counted, (unsigned char)(0), EMBED_SIZEOF(unsigned long long));
                PLATFORM_DEVICE_LAUNCH(walk, 2048, 128, 0u, many, 20260908ULL + (rounds * 7919ULL), 1u, 1u, rounds,
                                       backward, device_sums, device_counted);
                (void)platform_device_waited();

                unsigned long long sums[WORDS];
                unsigned long long counted = 0u;
                (void)platform_device_crossed_out(sums, device_sums, EMBED_SIZEOF(sums));
                (void)platform_device_crossed_out(&counted, device_counted, EMBED_SIZEOF(counted));

                double strongest = 0.0;
                for (unsigned slot = 0u; slot < WORDS; slot += 1u)
                {
                    const double score = bench_depth_score((double)sums[slot], (double)counted);
                    const double size = (score < 0.0) ? -score : score;
                    strongest = (size > strongest) ? size : strongest;
                }
                seen[shift] = strongest;
            }

            // Sixteenfold more pairs multiplies a real signal by four and a zero one by nothing.
            const double ratio = (seen[0] > 0.0) ? (seen[2] / seen[0]) : 0.0;
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(rounds), 8u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(seen[0]), 3u, 14u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(seen[1]), 3u, 14u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(seen[2]), 3u, 14u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(ratio), 2u, 12u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "\n");
        }
    }

    mmgr_line_put(platform_line_out(),
                  "\n  Sixteen times the pairs multiplies a real signal by four. A ratio near four is\n");
    mmgr_line_put(platform_line_out(),
                  "  a signal that was always there and was merely under the threshold; a ratio near\n");
    mmgr_line_put(platform_line_out(), "  one is noise, and noise means exactly zero instead of small.\n");

    // ---------------------------------------------------------------------------------------
    // Is the forward zero the function, or the statistic?
    //
    // The forward reading falls from sixty-nine standard errors to noise in one round. A statistic
    // does not decay that way. The inverse beside it falls by a factor near three and a half per
    // round, and takes seven rounds to do the same. An exact zero after a sixty-nine sigma reading
    // is a structural fact, and not a sample size.
    //
    // One candidate: the statistic goes blind, and the function does not go ideal. The mean Hamming
    // distance of a word is the sum of thirty-two bit rates. A sum cancels a pair of positions that
    // lean opposite ways. Thus the bench reads the same walk one bit position at a time. That sees
    // everything that the word reading sees, plus what the sum throws away.
    //
    // If the zero is blindness, the bit reading carries past the stop of the word reading. If the
    // zero is the function, both stop in the same round, and the candidate drops out.
    // ---------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  The function, or the statistic\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Forward fell from sixty-nine standard errors to noise in one round. The inverse\n");
    mmgr_line_put(platform_line_out(),
                  "  beside it falls by about three and a half per round and needs seven rounds to\n");
    mmgr_line_put(platform_line_out(),
                  "  cover the same ground. A cliff after a sixty-nine sigma reading is structure,\n");
    mmgr_line_put(platform_line_out(), "  not sample size, and there are two candidates for what the structure is.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  A word's mean Hamming distance is the sum of thirty-two bit rates, and summing\n");
    mmgr_line_put(platform_line_out(),
                  "  cancels two positions leaning opposite ways. Reading the same walk one bit\n");
    mmgr_line_put(platform_line_out(),
                  "  position at a time removes only the summation. If the word statistic went blind,\n");
    mmgr_line_put(platform_line_out(),
                  "  this carries past where it stopped; if the function did, both stop together.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The bit null is a coin, so the noise floor is the largest of 256 draws rather\n");
    mmgr_line_put(platform_line_out(),
                  "  than of 8, near 2.9 instead of near 1.9. Both columns are strongest of their\n");
    mmgr_line_put(platform_line_out(), "  own type, so they are compared by where each leaves its own floor.\n");

    unsigned long long *device_bits = nullptr;
    (void)platform_device_room_taken(256u * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, 1,
                                     (void **)&device_bits);

    for (int backward = 0; backward < 2; backward += 1)
    {
        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put(platform_line_out(), (backward != 0) ? "inverse" : "forward");
        mmgr_line_put(platform_line_out(), ", at 2^24 pairs, one bit flipped\n");
        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_right(platform_line_out(), "rounds", 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "by word", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "by bit position", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "which sees", 14u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_right(platform_line_out(), "--------", 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------------", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------------", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "--------------", 14u);
        mmgr_line_put(platform_line_out(), "\n");

        for (unsigned rounds = 8u; rounds <= 18u; rounds += 1u)
        {
            const embed_u64 many = (embed_u64)1u << 24u;
            const embed_u64 stream = 20260908ULL + (rounds * 7919ULL);

            (void)platform_device_filled(device_sums, (unsigned char)(0), WORDS * EMBED_SIZEOF(unsigned long long));
            (void)platform_device_filled(device_counted, (unsigned char)(0), EMBED_SIZEOF(unsigned long long));
            PLATFORM_DEVICE_LAUNCH(walk, 2048, 128, 0u, many, stream, 1u, 1u, rounds, backward, device_sums,
                                   device_counted);
            (void)platform_device_waited();

            unsigned long long sums[WORDS];
            unsigned long long counted = 0u;
            (void)platform_device_crossed_out(sums, device_sums, EMBED_SIZEOF(sums));
            (void)platform_device_crossed_out(&counted, device_counted, EMBED_SIZEOF(counted));

            double by_word = 0.0;
            for (unsigned slot = 0u; slot < WORDS; slot += 1u)
            {
                const double score = bench_depth_score((double)sums[slot], (double)counted);
                const double size = (score < 0.0) ? -score : score;
                by_word = (size > by_word) ? size : by_word;
            }

            // The same seed and the same depth. Thus the two columns read one experiment, and not
            // two. A different stream here would leave a disagreement with no clear cause.
            (void)platform_device_filled(device_bits, (unsigned char)(0), 256u * EMBED_SIZEOF(unsigned long long));
            (void)platform_device_filled(device_counted, (unsigned char)(0), EMBED_SIZEOF(unsigned long long));
            PLATFORM_DEVICE_LAUNCH(walk_bits, 2048, 128, 0u, many, stream, 1u, 1u, rounds, backward, device_bits,
                                   device_counted);
            (void)platform_device_waited();

            unsigned long long tally[256];
            unsigned long long bit_counted = 0u;
            (void)platform_device_crossed_out(tally, device_bits, EMBED_SIZEOF(tally));
            (void)platform_device_crossed_out(&bit_counted, device_counted, EMBED_SIZEOF(bit_counted));

            double by_bit = 0.0;
            for (unsigned at = 0u; at < 256u; at += 1u)
            {
                const double score = bench_depth_bit_score((double)tally[at], (double)bit_counted);
                const double size = (score < 0.0) ? -score : score;
                by_bit = (size > by_bit) ? size : by_bit;
            }

            const char *reads = "neither";
            if ((by_word >= 4.0) && (by_bit >= 5.0))
            {
                reads = "both";
            }
            else if (by_bit >= 5.0)
            {
                reads = "bit only";
            }
            else if (by_word >= 4.0)
            {
                reads = "word only";
            }
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(rounds), 8u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(by_word), 3u, 16u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(by_bit), 3u, 16u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_put_right(platform_line_out(), reads, 14u);
            mmgr_line_put(platform_line_out(), "\n");
        }
    }

    platform_device_given(device_bits, platform_place_g_program_owner);

    mmgr_line_put(platform_line_out(), "\n  A row reading bit only is the word statistic going blind instead of the\n");
    mmgr_line_put(platform_line_out(),
                  "  function going ideal, and the envelope quoted from the word reading is short by\n");
    mmgr_line_put(platform_line_out(), "  however many such rows there are. A table with no such row subtracts the\n");
    mmgr_line_put(platform_line_out(), "  candidate and leaves the cliff standing as a fact about SHA-256.\n");

    // ---------------------------------------------------------------------------------------
    // A cliff, or a steeper slope?
    //
    // An exact forward zero is one step further than the samples go. Forward falls from 1071 to 36
    // between rounds eight and nine, a factor near thirty per round. The inverse falls by about two.
    // A slope that steep leaves round ten at 36/30: 1.2, under the 1.9 noise floor of a
    // largest-of-eight statistic.
    //
    // An exact zero, and a slope fifteen times steeper than the inverse, predict the same unreadable
    // row. The ratio test cannot tell them apart at its sample size. More pairs tell them apart,
    // because the two predictions diverge. A continued slope scales with the square root of the
    // sample, and a zero does not. At 2^30, the slope predicts near ten, and the zero predicts the
    // floor. That is not a close call.
    // ---------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  A cliff, or a steeper slope\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Forward falls by a factor near thirty per round where the inverse falls by two.\n");
    mmgr_line_put(platform_line_out(), "  A slope that steep puts round ten at 1.2, underneath the 1.9 floor of a\n");
    mmgr_line_put(platform_line_out(),
                  "  largest-of-eight statistic, a genuine zero and a merely steeper slope predict\n");
    mmgr_line_put(platform_line_out(), "  the same unreadable row and the sweep above cannot separate them.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  More pairs separate them, because only one of the two grows. The slope column\n");
    mmgr_line_put(platform_line_out(), "  is what round nine would become at this depth if the factor held.\n");

    {
        const double anchor[2] = {36.035, 8428.069}; // round nine at 2^24, both directions.
        const double factor[2] = {29.7, 2.10};       // rounds eight to nine, both directions.

        for (int backward = 0; backward < 2; backward += 1)
        {
            mmgr_line_put(platform_line_out(), "\n  ");
            mmgr_line_put(platform_line_out(), (backward != 0) ? "inverse" : "forward");
            mmgr_line_put(platform_line_out(), ", round ten, one bit flipped\n");
            mmgr_line_put(platform_line_out(), "\n  ");
            mmgr_line_put_right(platform_line_out(), "pairs", 10u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_put_right(platform_line_out(), "observed", 14u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_put_right(platform_line_out(), "if slope held", 14u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_put_right(platform_line_out(), "verdict", 14u);
            mmgr_line_put(platform_line_out(), "\n");
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_put_right(platform_line_out(), "----------", 10u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_put_right(platform_line_out(), "--------------", 14u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_put_right(platform_line_out(), "--------------", 14u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_put_right(platform_line_out(), "--------------", 14u);
            mmgr_line_put(platform_line_out(), "\n");

            for (unsigned power = 26u; power <= 30u; power += 2u)
            {
                const embed_u64 many = (embed_u64)1u << power;
                (void)platform_device_filled(device_sums, (unsigned char)(0), WORDS * EMBED_SIZEOF(unsigned long long));
                (void)platform_device_filled(device_counted, (unsigned char)(0), EMBED_SIZEOF(unsigned long long));
                PLATFORM_DEVICE_LAUNCH(walk, 4096, 128, 0u, many, 20260908ULL + (10ULL * 7919ULL), 1u, 1u, 10u,
                                       backward, device_sums, device_counted);
                (void)platform_device_waited();

                unsigned long long sums[WORDS];
                unsigned long long counted = 0u;
                (void)platform_device_crossed_out(sums, device_sums, EMBED_SIZEOF(sums));
                (void)platform_device_crossed_out(&counted, device_counted, EMBED_SIZEOF(counted));

                double strongest = 0.0;
                for (unsigned slot = 0u; slot < WORDS; slot += 1u)
                {
                    const double score = bench_depth_score((double)sums[slot], (double)counted);
                    const double size = (score < 0.0) ? -score : score;
                    strongest = (size > strongest) ? size : strongest;
                }

                // Round nine's reading, divided by one more round of its own decay, then carried
                // from 2^24 to here by the square root of the sample ratio.
                const double carried = arith_root((double)many / (double)((embed_u64)1u << 24u));
                const double predicted = (anchor[backward] / factor[backward]) * carried;

                const char *verdict = "floor";
                if (strongest > (predicted * 0.5))
                {
                    verdict = "slope holds";
                }
                else if (strongest > 6.0)
                {
                    verdict = "something";
                }
                mmgr_line_put(platform_line_out(), "  ");
                mmgr_line_put_right(platform_line_out(), (power == 26u) ? "2^26" : ((power == 28u) ? "2^28" : "2^30"),
                                    10u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_fixed(platform_line_out(), (double)(strongest), 3u, 14u, EMBED_FALSE);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_fixed(platform_line_out(), (double)(predicted), 3u, 14u, EMBED_FALSE);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_put_right(platform_line_out(), verdict, 14u);
                mmgr_line_put(platform_line_out(), "\n");
            }
        }
    }

    mmgr_line_put(platform_line_out(),
                  "\n  The inverse row is the control: its slope is known to hold at round ten, a\n");
    mmgr_line_put(platform_line_out(),
                  "  reading near its prediction says the method works and a forward row at the floor\n");
    mmgr_line_put(platform_line_out(), "  beneath a prediction near ten is a cliff instead of a slope.\n");

    // ---------------------------------------------------------------------------------------
    // Each slope, projected onto the cliff.
    //
    // A cliff is only a cliff against a trend. Everything above measures decay from round eight:
    // one round of forward slope before it ends. That is not enough to say what the trend is. Thus
    // the bench sweeps both directions from round one, and measures the noise floor. It fits a
    // line to the rounds that are clearly signal, and asks where the fitted lines cross things.
    //
    // Three intersections, and each says something different:
    //
    //   Own line against the floor: where a direction would die, had it kept its own trend. The
    //     gap to where it actually dies is the cliff, in rounds.
    //   The two lines against each other: the round where both directions are equally visible.
    //   Each line at the wall of the other: what one direction predicts at the depth of the other.
    // ---------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  Projecting each slope onto the cliff\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  A cliff is only a cliff against a trend, and everything above measured the\n");
    mmgr_line_put(platform_line_out(),
                  "  forward trend from a single round. Both directions are swept from round one at\n");
    mmgr_line_put(platform_line_out(),
                  "  2^26 pairs, the floor is measured instead of assumed, and a line is fitted to\n");
    mmgr_line_put(platform_line_out(), "  the rounds standing a hundredfold clear of that floor.\n");

    {
        const unsigned PROJECT_DEEPEST = 20u;
        const unsigned FLOOR_FROM = 21u;
        const unsigned FLOOR_TO = 26u;
        const embed_u64 many = (embed_u64)1u << 26u;

        double curve[2][PROJECT_DEEPEST + 1u];
        double floor_at = 0.0;
        double floor_count = 0.0;

        for (int backward = 0; backward < 2; backward += 1)
        {
            for (unsigned rounds = 1u; rounds <= FLOOR_TO; rounds += 1u)
            {
                (void)platform_device_filled(device_sums, (unsigned char)(0), WORDS * EMBED_SIZEOF(unsigned long long));
                (void)platform_device_filled(device_counted, (unsigned char)(0), EMBED_SIZEOF(unsigned long long));
                PLATFORM_DEVICE_LAUNCH(walk, 4096, 128, 0u, many, 20260908ULL + (rounds * 7919ULL), 1u, 1u, rounds,
                                       backward, device_sums, device_counted);
                (void)platform_device_waited();

                unsigned long long sums[WORDS];
                unsigned long long counted = 0u;
                (void)platform_device_crossed_out(sums, device_sums, EMBED_SIZEOF(sums));
                (void)platform_device_crossed_out(&counted, device_counted, EMBED_SIZEOF(counted));

                double strongest = 0.0;
                for (unsigned slot = 0u; slot < WORDS; slot += 1u)
                {
                    const double score = bench_depth_score((double)sums[slot], (double)counted);
                    const double size = (score < 0.0) ? -score : score;
                    strongest = (size > strongest) ? size : strongest;
                }

                if (rounds <= PROJECT_DEEPEST)
                {
                    curve[backward][rounds] = strongest;
                }

                // The floor is the same statistic at depths where nothing survives, in both
                // directions. Thus it is the own floor of this experiment, and not a table value for
                // the largest of eight half-normals.
                if (rounds >= FLOOR_FROM)
                {
                    floor_at += strongest;
                    floor_count += 1.0;
                }
            }
        }
        floor_at = (floor_count > 0.0) ? (floor_at / floor_count) : 1.86;
        curve[0][0] = 0.0;
        curve[1][0] = 0.0;

        mmgr_line_put(platform_line_out(), "\n  Measured noise floor, rounds ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(FLOOR_FROM), 1u);
        mmgr_line_put(platform_line_out(), " to ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(FLOOR_TO), 1u);
        mmgr_line_put(platform_line_out(), ", both directions: ");
        mmgr_line_fixed(platform_line_out(), (double)(floor_at), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");

        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_right(platform_line_out(), "rounds", 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "forward", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "fwd x/rd", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "inverse", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "inv x/rd", 10u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_right(platform_line_out(), "--------", 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------------", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------------", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------", 10u);
        mmgr_line_put(platform_line_out(), "\n");
        for (unsigned rounds = 1u; rounds <= PROJECT_DEEPEST; rounds += 1u)
        {
            char forward_step[16];
            char inverse_step[16];
            for (int backward = 0; backward < 2; backward += 1)
            {
                char *const into = (backward != 0) ? inverse_step : forward_step;
                if ((rounds > 1u) && (curve[backward][rounds] > 0.0))
                {
                    {
                        VerbaLinea text_line = mmgr_line_over(into, EMBED_SIZEOF(forward_step));
                        mmgr_line_fixed(&text_line, (double)(curve[backward][rounds - 1u] / curve[backward][rounds]),
                                        2u, 0u, EMBED_FALSE);
                        (void)mmgr_line_finish(&text_line);
                    }
                }
                else
                {
                    {
                        VerbaLinea text_line = mmgr_line_over(into, EMBED_SIZEOF(forward_step));
                        mmgr_line_put(&text_line, "-");
                        (void)mmgr_line_finish(&text_line);
                    }
                }
            }
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(rounds), 8u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(curve[0][rounds]), 3u, 16u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_put_right(platform_line_out(), forward_step, 10u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(curve[1][rounds]), 3u, 16u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_put_right(platform_line_out(), inverse_step, 10u);
            mmgr_line_put(platform_line_out(), "\n");
        }

        const double ceiling = bench_depth_ceiling((double)many, BENCH_DEPTH_WORD_BITS);
        mmgr_line_put(platform_line_out(), "  Saturation ceiling, a word no difference has reached yet: ");
        mmgr_line_fixed(platform_line_out(), (double)(ceiling), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(),
                      "\n  A run of rounds pinned at that ceiling is the shift chain holding an\n");
        mmgr_line_put(platform_line_out(), "  untouched word, not a decay, and it is kept out of the fit below.\n");

        const Decay forward_line = fit_decay(curve[0], PROJECT_DEEPEST, floor_at, ceiling);
        const Decay inverse_line = fit_decay(curve[1], PROJECT_DEEPEST, floor_at, ceiling);

        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_right(platform_line_out(), "direction", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "factor/round", 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "fitted over", 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "rounds", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "at round 0", 10u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_right(platform_line_out(), "----------", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "--------------", 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "--------------", 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------", 10u);
        mmgr_line_put(platform_line_out(), "\n");
        for (int backward = 0; backward < 2; backward += 1)
        {
            const Decay line = (backward != 0) ? inverse_line : forward_line;
            char window[16];
            {
                VerbaLinea text_line = mmgr_line_over(window, EMBED_SIZEOF(window));
                mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(line.first), 1u);
                mmgr_line_put(&text_line, "-");
                mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(line.last), 1u);
                (void)mmgr_line_finish(&text_line);
            }
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_put_right(platform_line_out(), (backward != 0) ? "inverse" : "forward", 10u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(arith_pow(2.0, -line.per_round)), 3u, 14u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_put_right(platform_line_out(), window, 14u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(line.used), 10u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(line.at_zero), 1u, 10u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "\n");
        }

        // Where a fitted line falls to the floor. This is the round where the direction would die,
        // had it kept its trend. The distance from where it actually dies is what "cliff" means.
        const double floor_bits = (arith_log(floor_at) / arith_log(2.0));
        mmgr_line_put(platform_line_out(), "\n  Intersections\n");
        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_columns(platform_line_out(), "what crosses what", 44u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "at round", 12u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "actually", 12u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "shortfall", 10u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "--------------------------------------------", 44u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "------------", 12u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "------------", 12u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------", 10u);
        mmgr_line_put(platform_line_out(), "\n");

        const unsigned died[2] = {10u, 15u};
        for (int backward = 0; backward < 2; backward += 1)
        {
            const Decay line = (backward != 0) ? inverse_line : forward_line;
            if (line.used < 2u)
            {
                continue;
            }
            const double crosses = (floor_bits - line.at_zero) / line.per_round;
            char label[64];
            {
                VerbaLinea text_line = mmgr_line_over(label, EMBED_SIZEOF(label));
                mmgr_line_put(&text_line, (backward != 0) ? "inverse" : "forward");
                mmgr_line_put(&text_line, " trend, projected onto the floor");
                (void)mmgr_line_finish(&text_line);
            }
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_put_columns(platform_line_out(), label, 44u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(crosses), 2u, 12u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(died[backward]), 12u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(crosses - (double)died[backward]), 2u, 10u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "\n");
        }

        if ((forward_line.used >= 2u) && (inverse_line.used >= 2u))
        {
            const double apart = forward_line.per_round - inverse_line.per_round;
            if (apart != 0.0)
            {
                const double meets = (inverse_line.at_zero - forward_line.at_zero) / apart;
                const double height = (forward_line.per_round * meets) + forward_line.at_zero;
                mmgr_line_put(platform_line_out(), "  ");
                mmgr_line_put_columns(platform_line_out(), "the two trends, against each other", 44u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_fixed(platform_line_out(), (double)(meets), 2u, 12u, EMBED_FALSE);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_put_right(platform_line_out(), "-", 12u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_put_right(platform_line_out(), "-", 10u);
                mmgr_line_put(platform_line_out(), "\n");
                mmgr_line_put(platform_line_out(), "  ");
                mmgr_line_put_columns(platform_line_out(), "  ...where they read (bits)", 44u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_fixed(platform_line_out(), (double)(height), 2u, 12u, EMBED_FALSE);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_put_right(platform_line_out(), "-", 12u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_put_right(platform_line_out(), "-", 10u);
                mmgr_line_put(platform_line_out(), "\n");
            }

            // What each direction's trend predicts at the depth the other actually reached. A trend
            // that predicts something readable where the other direction stopped is a statement
            // about which direction to spend samples on.
            for (int backward = 0; backward < 2; backward += 1)
            {
                const Decay line = (backward != 0) ? inverse_line : forward_line;
                const unsigned there = died[1 - backward];
                const double bits = (line.per_round * (double)there) + line.at_zero;
                char label[64];
                {
                    VerbaLinea text_line = mmgr_line_over(label, EMBED_SIZEOF(label));
                    mmgr_line_put(&text_line, (backward != 0) ? "inverse" : "forward");
                    mmgr_line_put(&text_line, " trend, at the ");
                    mmgr_line_put(&text_line, (backward != 0) ? "forward" : "inverse");
                    mmgr_line_put(&text_line, " wall (round ");
                    mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(there), 1u);
                    mmgr_line_put(&text_line, ")");
                    (void)mmgr_line_finish(&text_line);
                }
                mmgr_line_put(platform_line_out(), "  ");
                mmgr_line_put_columns(platform_line_out(), label, 44u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_fixed(platform_line_out(), (double)(arith_pow(2.0, bits)), 3u, 12u, EMBED_FALSE);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_put_right(platform_line_out(), "-", 12u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_put_right(platform_line_out(), "-", 10u);
                mmgr_line_put(platform_line_out(), "\n");
            }
        }

        mmgr_line_put(platform_line_out(),
                      "\n  A shortfall near zero says a direction died where its own trend said it\n");
        mmgr_line_put(platform_line_out(),
                      "  would, which is a sample limit and no structure at all. A large negative\n");
        mmgr_line_put(platform_line_out(),
                      "  shortfall says it died early against its own trend, and that is the cliff.\n");
    }

    // ---------------------------------------------------------------------------------------
    // The nonce, which does not elide.
    //
    // Every arm above hands the same schedule word to both members of a pair. In the additive
    // difference, that word cancels identically: (h + S + Ch + K + W) minus (h' + S' + Ch' + K + W)
    // contains no W. Thus the schedule contributes exactly nothing, and those arms measure the
    // state chain as it unwinds on its own. For that reason, it comes out a smooth slope: it holds
    // only one mechanism.
    //
    // A miner does not vary the state. A miner varies the nonce, which enters the schedule, and
    // expands into every later word. Thus it cannot cancel. This arm puts one bit of difference in
    // message word three, where the nonce of a header sits. It runs the expansion of the standard,
    // and reads the same statistic. The question: is the wall in the same place?
    // ---------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  The nonce, which does not elide\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Every arm above hands both members of a pair the same schedule word, and in\n");
    mmgr_line_put(platform_line_out(),
                  "  the additive difference that word cancels identically. The schedule contributed\n");
    mmgr_line_put(platform_line_out(),
                  "  nothing, so those arms measured the state chain unwinding alone - one mechanism,\n");
    mmgr_line_put(platform_line_out(), "  which is why it comes out a smooth slope.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  A miner varies the nonce, not the state. One bit of message word three, run\n");
    mmgr_line_put(platform_line_out(),
                  "  through the standard's expansion, cannot cancel and reaches every later word.\n");

    // Which words the nonce reaches is exact, and not statistical. Thus the bench computes it, and
    // does not sample it. W[at] draws on at-16, at-15, at-7 and at-2. Thus taint propagates by those
    // four edges from word three. A round whose word no nonce reaches does identical work for every
    // nonce.
    {
        int tainted[64];
        for (unsigned at = 0u; at < 16u; at += 1u)
        {
            tainted[at] = (at == 3u) ? 1 : 0;
        }
        for (unsigned at = 16u; at < 64u; at += 1u)
        {
            tainted[at] = (tainted[at - 16u] | tainted[at - 15u] | tainted[at - 7u] | tainted[at - 2u]);
        }

        unsigned first_touched = 64u;
        unsigned clean_count = 0u;
        unsigned last_clean = 0u;
        for (unsigned at = 0u; at < 64u; at += 1u)
        {
            if (tainted[at] == 0)
            {
                clean_count += 1u;
                last_clean = at;
            }
            else if (first_touched == 64u)
            {
                first_touched = at;
            }
        }

        mmgr_line_put(platform_line_out(), "\n  Exact schedule dependency, one nonce word\n");
        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_columns(platform_line_out(), "first schedule word the nonce reaches", 46u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(first_touched), 14u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "schedule words independent of the nonce", 46u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(clean_count), 14u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "deepest nonce-independent word", 46u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(last_clean), 14u);
        mmgr_line_put(platform_line_out(), "\n");

        mmgr_line_put(platform_line_out(), "\n  ");
        for (unsigned at = 0u; at < 64u; at += 1u)
        {
            mmgr_line_ch(platform_line_out(), (char)((tainted[at] != 0) ? 'n' : '.'));
            if (((at + 1u) % 16u) == 0u)
            {
                mmgr_line_put(platform_line_out(), "\n  ");
            }
        }
        mmgr_line_put(platform_line_out(),
                      "\n  A dot is a schedule word every nonce shares, computed once per header\n");
        mmgr_line_put(platform_line_out(),
                      "  instead of once per nonce. Rounds before the first n do identical state\n");
        mmgr_line_put(platform_line_out(),
                      "  work for every nonce and belong outside the inner loop with the midstate.\n");

        // The other side of the same curve. Forward taint says which rounds every nonce shares. The
        // backward cone says which rounds do not need all eight words, because the difficulty test
        // reads one word, and not the digest. Bitcoin compares the hash as a little-endian number.
        // Thus the leading zeros land in word seven, and a rejection needs only that word.
        //
        // The round moves a to b, b to c and so on. A word at the output reaches back one position
        // per round, until it arrives at e or a, which draw on five and seven words. Until then,
        // the tail is narrower than the function.
        const unsigned needs[WORDS] = {
            0xf7u, // Word a' takes a, b, c, e, f, g, h: every word but d.
            0x01u, // Word b' is a.
            0x02u, // Word c' is b.
            0x04u, // Word d' is c.
            //
            0xf8u, // Word e' takes d, e, f, g, h.
            0x10u, // Word f' is e.
            0x20u, // Word g' is f.
            0x40u  // Word h' is g.
        };

        mmgr_line_put(platform_line_out(), "\n  Exact backward cone, from the one word a rejection reads\n");
        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_columns(platform_line_out(), "rounds from the end", 22u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "words needed", 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "of eight", 14u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "----------------------", 22u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "--------------", 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "--------------", 14u);
        mmgr_line_put(platform_line_out(), "\n");

        unsigned wanted = 1u << 7;
        unsigned narrow_area = 0u;
        unsigned narrow_rounds = 0u;
        for (unsigned back = 1u; back <= 12u; back += 1u)
        {
            unsigned earlier = 0u;
            for (unsigned slot = 0u; slot < WORDS; slot += 1u)
            {
                if ((wanted & (1u << slot)) != 0u)
                {
                    earlier |= needs[slot];
                }
            }
            wanted = earlier;

            // Only the tail counts. An add of the full width for rounds past the cone would sum a
            // longer span than narrow_rounds names. A subtraction of the two would then underflow.
            const unsigned width = (unsigned)__popcnt(wanted);
            if ((width < WORDS) && (narrow_rounds == (back - 1u)))
            {
                narrow_area += width;
                narrow_rounds = back;
            }
            if (back <= 10u)
            {
                mmgr_line_put(platform_line_out(), "  ");
                {
                    char piece_1[64];
                    VerbaLinea piece_1_line = mmgr_line_over(piece_1, EMBED_SIZEOF(piece_1));
                    mmgr_line_decimal(&piece_1_line, (embed_u64)(unsigned)(back), 1u);
                    (void)mmgr_line_finish(&piece_1_line);
                    mmgr_line_put_columns(platform_line_out(), piece_1, 22u);
                }
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(width), 14u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(WORDS), 14u);
                mmgr_line_put(platform_line_out(), "\n");
            }
        }

        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_columns(platform_line_out(), "tail rounds needing fewer than eight words", 46u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(narrow_rounds), 14u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "word-rounds in that tail, against eight each", 46u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(narrow_area), 14u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "front rounds every nonce shares", 46u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(first_touched), 14u);
        mmgr_line_put(platform_line_out(), "\n");

        // What a nonce cannot avoid: the sixty-four rounds, less the shared front rounds, and less
        // the words that the tail never needs.
        const unsigned full = 64u * WORDS;
        const unsigned saved_front = first_touched * WORDS;
        const unsigned saved_tail = (narrow_rounds * WORDS) - narrow_area;
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "word-rounds per nonce, all sixty-four rounds", 46u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(full), 14u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "  less the shared front", 46u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(saved_front), 14u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "  less the narrow tail", 46u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(saved_tail), 14u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "smallest area a nonce must actually cross", 46u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(full - saved_front - saved_tail), 14u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(),
                      "\n  That last figure is the floor this arithmetic gives for one SHA-256 block\n");
        mmgr_line_put(platform_line_out(),
                      "  of a nonce loop. It is a count of word-rounds, not of instructions, and\n");
        mmgr_line_put(platform_line_out(),
                      "  nothing here has yet checked it against what the miner does per nonce.\n");
    }

    {
        const embed_u64 many = (embed_u64)1u << 24u;
        const double ceiling = bench_depth_ceiling((double)many, BENCH_DEPTH_WORD_BITS);

        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_right(platform_line_out(), "rounds", 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "state difference", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "x/round", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "nonce difference", 14u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_right(platform_line_out(), "--------", 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------------", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "--------------", 14u);
        mmgr_line_put(platform_line_out(), "\n");

        double before_state = 0.0;
        for (unsigned rounds = 1u; rounds <= 20u; rounds += 1u)
        {
            double reading[2];
            for (int is_nonce = 0; is_nonce < 2; is_nonce += 1)
            {
                (void)platform_device_filled(device_sums, (unsigned char)(0), WORDS * EMBED_SIZEOF(unsigned long long));
                (void)platform_device_filled(device_counted, (unsigned char)(0), EMBED_SIZEOF(unsigned long long));
                if (is_nonce != 0)
                {
                    PLATFORM_DEVICE_LAUNCH(walk_nonce, 4096, 128, 0u, many, 20260908ULL + (rounds * 7919ULL), rounds,
                                           7u, device_sums, device_counted);
                }
                else
                {
                    PLATFORM_DEVICE_LAUNCH(walk, 4096, 128, 0u, many, 20260908ULL + (rounds * 7919ULL), 1u, 1u, rounds,
                                           0, device_sums, device_counted);
                }
                (void)platform_device_waited();

                unsigned long long sums[WORDS];
                unsigned long long counted = 0u;
                (void)platform_device_crossed_out(sums, device_sums, EMBED_SIZEOF(sums));
                (void)platform_device_crossed_out(&counted, device_counted, EMBED_SIZEOF(counted));

                double strongest = 0.0;
                for (unsigned slot = 0u; slot < WORDS; slot += 1u)
                {
                    const double score = bench_depth_score((double)sums[slot], (double)counted);
                    const double size = (score < 0.0) ? -score : score;
                    strongest = (size > strongest) ? size : strongest;
                }
                reading[is_nonce] = strongest;
            }

            char step_size[16];
            if ((rounds > 1u) && (reading[0] > 0.0) && (before_state < ceiling * 0.95))
            {
                {
                    VerbaLinea text_line = mmgr_line_over(step_size, EMBED_SIZEOF(step_size));
                    mmgr_line_fixed(&text_line, (double)(before_state / reading[0]), 2u, 0u, EMBED_FALSE);
                    (void)mmgr_line_finish(&text_line);
                }
            }
            else
            {
                {
                    VerbaLinea text_line = mmgr_line_over(step_size, EMBED_SIZEOF(step_size));
                    mmgr_line_put(&text_line, "-");
                    (void)mmgr_line_finish(&text_line);
                }
            }
            before_state = reading[0];

            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(rounds), 8u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(reading[0]), 3u, 16u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_put_right(platform_line_out(), step_size, 10u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(reading[1]), 3u, 14u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "\n");
        }

        mmgr_line_put(platform_line_out(),
                      "\n  A nonce column that stays at the ceiling for longer than the state column\n");
        mmgr_line_put(platform_line_out(),
                      "  is the expansion delaying arrival instead of the round function mixing\n");
        mmgr_line_put(platform_line_out(),
                      "  harder, and a nonce column that outlives the state column is the schedule\n");
        mmgr_line_put(platform_line_out(), "  carrying difference the state chain had already destroyed.\n");
    }

    mmgr_line_put(platform_line_out(),
                  "\n  A column reading past the sweep is still a lower bound and says so. A column\n");
    mmgr_line_put(platform_line_out(),
                  "  with a number in it is where four standard errors was no longer cleared, at\n");
    mmgr_line_put(platform_line_out(), "  this many pairs, reading whichever word held the difference longest.\n");

    platform_device_given(device_wrong, platform_place_g_program_owner);
    platform_device_given(device_sums, platform_place_g_program_owner);
    platform_device_given(device_counted, platform_place_g_program_owner);
    return 0;
}
