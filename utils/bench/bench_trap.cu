// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_trap.cu
 * @brief Whether the state partway through says anything about how the digest ends.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note The round is a bijection, and the mix functions all have full rank. Thus the reachable set
 *       never narrows: 2^32 nonces stay 2^32 distinct states, however many rounds run. That rules
 *       out a funnel in the counting sense. It says nothing about the real question: is the funnel
 *       visible from inside it?
 * @note Suppose that some statistic of the state at round r predicts whether the finished digest
 *       carries leading zeros. Then a nonce can stop at round r, and not at round 128. The cost of
 *       mining falls by the fraction of the rounds skipped.
 * @note The bench bench_renyi surveys the *output* set for structure, and finds none. bench_depth measures how
 * *differences* propagate. Neither asks whether an intermediate value correlates with the final one.
 * @note The test is per bit, because that is the weakest assumption available. The bench does not
 *       guess which function of the state might carry the signal. It scores each of the 256 state
 *       bits separately, for how differently it behaves on nonces whose digest comes out small.
 *       Anything that a simple early-reject rule could use must show up as a bias on at least one bit.
 * @warning A winner here is a digest whose top bits are zero at a threshold far weaker than a real
 *          share. A real one arrives once in 2^32, and no sample reaches that. The weaker threshold
 *          makes the question answerable at all. The bench would miss a correlation that exists only
 *          at the real threshold, and not at this one.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "../../includes/platform/platform_device.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "verba_scribo/verba_linea.h"

namespace
{

/** @brief Bits of the finished digest that must be zero for a nonce to count as a winner. */
const unsigned WINNING_ZEROS = 16u;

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
#endif

/** @brief The standard's initial chaining value. */
#if defined(__CUDACC__)
__constant__ embed_u32 d_start[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                                     0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};

__device__ __forceinline__ embed_u32 turn(embed_u32 value, embed_u32 by)
{
    return __funnelshift_r(value, value, by);
}

__device__ __forceinline__ embed_u32 small_zero(embed_u32 value)
{
    return turn(value, 7u) ^ turn(value, 18u) ^ (value >> 3u);
}

__device__ __forceinline__ embed_u32 small_one(embed_u32 value)
{
    return turn(value, 17u) ^ turn(value, 19u) ^ (value >> 10u);
}
#endif

#define TRAP_ROUND(a_, b_, c_, d_, e_, f_, g_, h_, round_, word_)                                                      \
    do                                                                                                                 \
    {                                                                                                                  \
        const embed_u32 high = turn(e_, 6u) ^ turn(e_, 11u) ^ turn(e_, 25u);                                           \
        const embed_u32 choose = g_ ^ (e_ & (f_ ^ g_));                                                                \
        const embed_u32 one = h_ + high + choose + d_constant[round_] + (word_);                                       \
        const embed_u32 low = turn(a_, 2u) ^ turn(a_, 13u) ^ turn(a_, 22u);                                            \
        const embed_u32 many = (a_ & b_) | (c_ & (a_ ^ b_));                                                           \
        h_ = g_;                                                                                                       \
        g_ = f_;                                                                                                       \
        f_ = e_;                                                                                                       \
        e_ = d_ + one;                                                                                                 \
        d_ = c_;                                                                                                       \
        c_ = b_;                                                                                                       \
        b_ = a_;                                                                                                       \
        a_ = one + low + many;                                                                                         \
    } while (0)

/**
 * @brief Hashes a nonce, keeps the state at a chosen round, and scores the finished digest.
 *
 * @param[in]     midstate  Chaining value after the first block of the header [BORROWS].
 * @param[in]     tail      Header words sixty-four through seventy-five [BORROWS].
 * @param[in]     nonces    How many nonces to walk.
 * @param[in]     watch     Which round of the second block to photograph.
 * @param[in,out] ones_all  256 counters, how often each state bit came out as one [BORROWS].
 * @param[in,out] ones_win  The same, over winners only [BORROWS].
 * @param[in,out] winners   How many winners the walk saw [BORROWS].
 * @param[in,out] walked    How many nonces the walk covered [BORROWS].
 * @note The photograph is of the second block, because the test reads its output. A correlation in
 *       the first block would have to survive the second to be usable.
 */
PLATFORM_DEVICE_KERNEL(look_for_the_trap, const embed_u32 *midstate, const embed_u32 *tail, embed_u32 nonces,
                       unsigned watch, unsigned long long *ones_all, unsigned long long *ones_win,
                       unsigned long long *winners, unsigned long long *walked, embed_u32 *winner_photos,
                       embed_u32 *control_photos, unsigned *winner_count_out, unsigned *control_count_out,
                       unsigned photo_limit)
#if defined(__CUDACC__)
{
    __shared__ unsigned long long tally_all[256];
    __shared__ unsigned long long tally_win[256];
    for (unsigned at = threadIdx.x; at < 256u; at += blockDim.x)
    {
        tally_all[at] = 0u;
        tally_win[at] = 0u;
    }
    __syncthreads();

    const embed_u32 stride = gridDim.x * blockDim.x;
    unsigned long long seen = 0u;
    unsigned long long won = 0u;

    for (embed_u32 index = (blockIdx.x * blockDim.x) + threadIdx.x; index < nonces; index += stride)
    {
        embed_u32 schedule[64];
        schedule[0] = tail[0];
        schedule[1] = tail[1];
        schedule[2] = tail[2];
        schedule[3] = __byte_perm(index, 0u, 0x0123u);
        schedule[4] = 0x80000000u;
        for (unsigned slot = 5u; slot < 15u; slot += 1u)
        {
            schedule[slot] = 0u;
        }
        schedule[15] = 0x00000280u;

        for (unsigned slot = 16u; slot < 64u; slot += 1u)
        {
            schedule[slot] = small_one(schedule[slot - 2u]) + schedule[slot - 7u] + small_zero(schedule[slot - 15u]) +
                             schedule[slot - 16u];
        }

        embed_u32 a = midstate[0], b = midstate[1], c = midstate[2], d = midstate[3];
        embed_u32 e = midstate[4], f = midstate[5], g = midstate[6], h = midstate[7];
        for (unsigned round = 0u; round < 64u; round += 1u)
        {
            TRAP_ROUND(a, b, c, d, e, f, g, h, round, schedule[round]);
        }

        schedule[0] = midstate[0] + a;
        schedule[1] = midstate[1] + b;
        schedule[2] = midstate[2] + c;
        schedule[3] = midstate[3] + d;
        schedule[4] = midstate[4] + e;
        schedule[5] = midstate[5] + f;
        schedule[6] = midstate[6] + g;
        schedule[7] = midstate[7] + h;
        schedule[8] = 0x80000000u;
        for (unsigned slot = 9u; slot < 15u; slot += 1u)
        {
            schedule[slot] = 0u;
        }
        schedule[15] = 0x00000100u;
        for (unsigned slot = 16u; slot < 64u; slot += 1u)
        {
            schedule[slot] = small_one(schedule[slot - 2u]) + schedule[slot - 7u] + small_zero(schedule[slot - 15u]) +
                             schedule[slot - 16u];
        }

        a = d_start[0];
        b = d_start[1];
        c = d_start[2];
        d = d_start[3];
        e = d_start[4];
        f = d_start[5];
        g = d_start[6];
        h = d_start[7];

        embed_u32 photo[8];
        for (unsigned round = 0u; round < 64u; round += 1u)
        {
            if (round == watch)
            {
                photo[0] = a;
                photo[1] = b;
                photo[2] = c;
                photo[3] = d;
                photo[4] = e;
                photo[5] = f;
                photo[6] = g;
                photo[7] = h;
            }
            TRAP_ROUND(a, b, c, d, e, f, g, h, round, schedule[round]);
        }

        // Bitcoin reads the hash as a little-endian number. Thus the leading zeros land in word seven,
        // and that word alone decides a rejection.
        const embed_u32 top = __byte_perm(d_start[7] + h, 0u, 0x0123u);
        const int is_winner = (top >> (32u - WINNING_ZEROS)) == 0u;

        for (unsigned slot = 0u; slot < 8u; slot += 1u)
        {
            embed_u32 bits = photo[slot];
            while (bits != 0u)
            {
                const unsigned bit = (unsigned)__ffs((int)bits) - 1u;
                atomicAdd(&tally_all[(slot * 32u) + bit], 1ULL);
                if (is_winner != 0)
                {
                    atomicAdd(&tally_win[(slot * 32u) + bit], 1ULL);
                }
                bits &= bits - 1u;
            }
        }
        // The kernel keeps the photograph, and counts it too. Single bits are unigrams, and a
        // structure can be invisible in those, but plain in pairs. Thus the kernel carries the raw
        // states back, and the host scores every pair. The kernel does not guess at them here.
        if (is_winner != 0)
        {
            const unsigned slot = atomicAdd(winner_count_out, 1u);
            if (slot < photo_limit)
            {
                for (unsigned word = 0u; word < 8u; word += 1u)
                {
                    winner_photos[(slot * 8u) + word] = photo[word];
                }
            }
        }
        else if ((index & 0xffffu) == 0u)
        {
            // A control drawn on a fixed stride, and not at random. Thus it is reproducible, and
            // independent of anything that the digest did.
            const unsigned slot = atomicAdd(control_count_out, 1u);
            if (slot < photo_limit)
            {
                for (unsigned word = 0u; word < 8u; word += 1u)
                {
                    control_photos[(slot * 8u) + word] = photo[word];
                }
            }
        }

        seen += 1u;
        won += (unsigned long long)(is_winner != 0);
    }
    __syncthreads();

    for (unsigned at = threadIdx.x; at < 256u; at += blockDim.x)
    {
        atomicAdd(&ones_all[at], tally_all[at]);
        atomicAdd(&ones_win[at], tally_win[at]);
    }
    atomicAdd(walked, seen);
    atomicAdd(winners, won);
}
#endif

/**
 * @brief Counts which nonces win, by bit position and by how many bits they carry.
 *
 * @param[in]     midstate    Chaining value after the first block of the header [BORROWS].
 * @param[in]     tail        Header words sixty-four through seventy-five [BORROWS].
 * @param[in]     nonces      How many nonces to walk.
 * @param[in,out] by_bit      32 counters, winners whose nonce carried each bit [BORROWS].
 * @param[in,out] by_weight   33 counters, winners at each nonce Hamming weight [BORROWS].
 * @param[in,out] winners     Total winners [BORROWS].
 * @note The totals need no count, because they are exact. Half the nonce space carries any given
 *       bit, and C(32,w) of it has weight w. Only the winners need a count. A measured count against
 *       an exact total is a stronger test than two measured counts against each other.
 * @note This is the scarcity question, aimed at the input, and not at a difference. If a nonce of
 *       low weight wins more often than one of high weight, the search order is not arbitrary. The
 *       search should then try the cheap nonces first.
 */
PLATFORM_DEVICE_KERNEL(which_nonces_win, const embed_u32 *midstate, const embed_u32 *tail, embed_u64 nonces,
                       unsigned long long *by_bit, unsigned long long *by_weight, unsigned long long *winners)
#if defined(__CUDACC__)
{
    // Sixty-four bits of counter. The whole nonce space is 2^32, and an embed_u32 loop cannot express
    // its own bound. A sweep of 2^31 leaves bit thirty-one zero in every sample. That reads as a
    // 180 sigma bias against an expectation over the full space: an artifact of the range, and not a
    // property of SHA-256.
    const embed_u64 stride = (embed_u64)gridDim.x * blockDim.x;

    for (embed_u64 counter = (embed_u64)blockIdx.x * blockDim.x + threadIdx.x; counter < nonces; counter += stride)
    {
        const embed_u32 index = (embed_u32)counter;
        embed_u32 schedule[64];
        schedule[0] = tail[0];
        schedule[1] = tail[1];
        schedule[2] = tail[2];
        schedule[3] = __byte_perm(index, 0u, 0x0123u);
        schedule[4] = 0x80000000u;
        for (unsigned slot = 5u; slot < 15u; slot += 1u)
        {
            schedule[slot] = 0u;
        }
        schedule[15] = 0x00000280u;
        for (unsigned slot = 16u; slot < 64u; slot += 1u)
        {
            schedule[slot] = small_one(schedule[slot - 2u]) + schedule[slot - 7u] + small_zero(schedule[slot - 15u]) +
                             schedule[slot - 16u];
        }

        embed_u32 a = midstate[0], b = midstate[1], c = midstate[2], d = midstate[3];
        embed_u32 e = midstate[4], f = midstate[5], g = midstate[6], h = midstate[7];
        for (unsigned round = 0u; round < 64u; round += 1u)
        {
            TRAP_ROUND(a, b, c, d, e, f, g, h, round, schedule[round]);
        }

        schedule[0] = midstate[0] + a;
        schedule[1] = midstate[1] + b;
        schedule[2] = midstate[2] + c;
        schedule[3] = midstate[3] + d;
        schedule[4] = midstate[4] + e;
        schedule[5] = midstate[5] + f;
        schedule[6] = midstate[6] + g;
        schedule[7] = midstate[7] + h;
        schedule[8] = 0x80000000u;
        for (unsigned slot = 9u; slot < 15u; slot += 1u)
        {
            schedule[slot] = 0u;
        }
        schedule[15] = 0x00000100u;
        for (unsigned slot = 16u; slot < 64u; slot += 1u)
        {
            schedule[slot] = small_one(schedule[slot - 2u]) + schedule[slot - 7u] + small_zero(schedule[slot - 15u]) +
                             schedule[slot - 16u];
        }

        a = d_start[0];
        b = d_start[1];
        c = d_start[2];
        d = d_start[3];
        e = d_start[4];
        f = d_start[5];
        g = d_start[6];
        h = d_start[7];
        for (unsigned round = 0u; round < 64u; round += 1u)
        {
            TRAP_ROUND(a, b, c, d, e, f, g, h, round, schedule[round]);
        }

        const embed_u32 top = __byte_perm(d_start[7] + h, 0u, 0x0123u);
        if ((top >> (32u - WINNING_ZEROS)) != 0u)
        {
            continue;
        }

        atomicAdd(winners, 1ULL);
        atomicAdd(&by_weight[__popc(index)], 1ULL);
        embed_u32 bits = index;
        while (bits != 0u)
        {
            const unsigned bit = (unsigned)__ffs((int)bits) - 1u;
            atomicAdd(&by_bit[bit], 1ULL);
            bits &= bits - 1u;
        }
    }
}
#endif

} // namespace

int program_main(int argc, char **argv)
{
    const unsigned nonce_bits =
        (argc > 1) ? (unsigned)(int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = argv[1]) : 26u;
    const embed_u32 nonces = (embed_u32)1u << nonce_bits;

    // An arbitrary fixed header. Arbitrary is correct, and not lazy. The question is about the
    // statistics of SHA-256 itself, and not about any block. A fixed header answers it exactly as a
    // published one would. A label of genesis on these would be a claim that the bench does not
    // check.
    const embed_u32 midstate[8] = {0x14a1f4d4u, 0x2a1bcd0cu, 0x0e2c6c6au, 0x6b4d7e78u,
                                   0x6a0d0b47u, 0x8a4c4f1eu, 0xd1f2a5c7u, 0x0be3a6e2u};
    const embed_u32 tail[3] = {0x4b1e5e4au, 0x29ab5f49u, 0xffff001du};

    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  Is the funnel visible from inside it\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The round is a bijection and every mixing function has full rank, so the\n");
    mmgr_line_put(platform_line_out(),
                  "  reachable set never narrows and there is no funnel in the counting sense. The\n");
    mmgr_line_put(platform_line_out(),
                  "  question that is left is whether one is visible from inside: does the state at\n");
    mmgr_line_put(platform_line_out(), "  round r say anything about how the digest ends?\n");
    mmgr_line_put(platform_line_out(),
                  "\n  If it does, a nonce can be refused at round r instead of at round 128 and the\n");
    mmgr_line_put(platform_line_out(),
                  "  cost of mining falls by the rounds skipped. Every one of the 256 state bits is\n");
    mmgr_line_put(platform_line_out(),
                  "  scored separately, anything a simple early-reject rule could use has to show\n");
    mmgr_line_put(platform_line_out(), "  up here as a bias on at least one bit.\n");
    mmgr_line_put(platform_line_out(), "\n  Winner means the digest's top ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(WINNING_ZEROS), 1u);
    mmgr_line_put(platform_line_out(), " bits are zero, which is far weaker than a\n");
    mmgr_line_put(platform_line_out(), "  share and is what makes the question answerable at this sample size.\n");
    mmgr_line_put(platform_line_out(), "\n  Walking 2^");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(nonce_bits), 1u);
    mmgr_line_put(platform_line_out(), " nonces per watched round.\n");

    embed_u32 *device_midstate = nullptr;
    embed_u32 *device_tail = nullptr;
    unsigned long long *device_all = nullptr;
    unsigned long long *device_win = nullptr;
    unsigned long long *device_winners = nullptr;
    unsigned long long *device_walked = nullptr;
    (void)platform_device_room_taken(8u * EMBED_SIZEOF(embed_u32), platform_place_g_program_owner, 1,
                                     (void **)&device_midstate);
    (void)platform_device_room_taken(3u * EMBED_SIZEOF(embed_u32), platform_place_g_program_owner, 1,
                                     (void **)&device_tail);
    (void)platform_device_room_taken(256u * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, 1,
                                     (void **)&device_all);
    (void)platform_device_room_taken(256u * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, 1,
                                     (void **)&device_win);
    (void)platform_device_room_taken(EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, 1,
                                     (void **)&device_winners);
    (void)platform_device_room_taken(EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, 1,
                                     (void **)&device_walked);

    // Room for the photographs themselves. Thus the host can score pairs. A counter update per pair
    // on the device would be thirty-two thousand atomics per winner. The states cost a few megabytes
    // to carry back, and the host scores every pair exactly once.
    const unsigned PHOTO_LIMIT = 40000u;
    embed_u32 *device_winner_photos = nullptr;
    embed_u32 *device_control_photos = nullptr;
    unsigned *device_winner_count = nullptr;
    unsigned *device_control_count = nullptr;
    (void)platform_device_room_taken((embed_word)PHOTO_LIMIT * 8u * EMBED_SIZEOF(embed_u32),
                                     platform_place_g_program_owner, 1, (void **)&device_winner_photos);
    (void)platform_device_room_taken((embed_word)PHOTO_LIMIT * 8u * EMBED_SIZEOF(embed_u32),
                                     platform_place_g_program_owner, 1, (void **)&device_control_photos);
    (void)platform_device_room_taken(EMBED_SIZEOF(unsigned), platform_place_g_program_owner, 1,
                                     (void **)&device_winner_count);
    (void)platform_device_room_taken(EMBED_SIZEOF(unsigned), platform_place_g_program_owner, 1,
                                     (void **)&device_control_count);

    // the photographs that come back, static for their size: PHOTO_LIMIT a kind, eight words each
    static embed_u32 winner_photos[(embed_word)PHOTO_LIMIT * 8u];
    static embed_u32 control_photos[(embed_word)PHOTO_LIMIT * 8u];
    (void)platform_device_crossed_into(device_midstate, midstate, EMBED_SIZEOF(midstate));
    (void)platform_device_crossed_into(device_tail, tail, EMBED_SIZEOF(tail));

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "round", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "winners", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "strongest bit", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "expected max", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "verdict", 12u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), "\n");

    const unsigned WATCHED = 5u;
    const unsigned watch_at[WATCHED] = {8u, 16u, 32u, 48u, 56u};

    for (unsigned which = 0u; which < WATCHED; which += 1u)
    {
        (void)platform_device_filled(device_all, (unsigned char)(0), 256u * EMBED_SIZEOF(unsigned long long));
        (void)platform_device_filled(device_win, (unsigned char)(0), 256u * EMBED_SIZEOF(unsigned long long));
        (void)platform_device_filled(device_winners, (unsigned char)(0), EMBED_SIZEOF(unsigned long long));
        (void)platform_device_filled(device_walked, (unsigned char)(0), EMBED_SIZEOF(unsigned long long));

        (void)platform_device_filled(device_winner_count, (unsigned char)(0), EMBED_SIZEOF(unsigned));
        (void)platform_device_filled(device_control_count, (unsigned char)(0), EMBED_SIZEOF(unsigned));

        PLATFORM_DEVICE_LAUNCH(look_for_the_trap, 2048, 128, 0u, device_midstate, device_tail, nonces, watch_at[which],
                               device_all, device_win, device_winners, device_walked, device_winner_photos,
                               device_control_photos, device_winner_count, device_control_count, PHOTO_LIMIT);
        (void)platform_device_waited();

        unsigned long long ones_all[256];
        unsigned long long ones_win[256];
        unsigned long long winners = 0u;
        unsigned long long walked = 0u;
        (void)platform_device_crossed_out(ones_all, device_all, EMBED_SIZEOF(ones_all));
        (void)platform_device_crossed_out(ones_win, device_win, EMBED_SIZEOF(ones_win));
        (void)platform_device_crossed_out(&winners, device_winners, EMBED_SIZEOF(winners));
        (void)platform_device_crossed_out(&walked, device_walked, EMBED_SIZEOF(walked));

        // Each bit is a two-proportion test: how often it was one among winners, against how often
        // among everything. A rule that rejects early needs at least one bit where those differ.
        double strongest = 0.0;
        unsigned strongest_bit = 0u;
        if ((winners > 0u) && (walked > 0u))
        {
            for (unsigned at = 0u; at < 256u; at += 1u)
            {
                const double overall = (double)ones_all[at] / (double)walked;
                const double among = (double)ones_win[at] / (double)winners;
                const double spread = arith_root((overall * (1.0 - overall)) / (double)winners);
                if (spread <= 0.0)
                {
                    continue;
                }
                const double score = (among - overall) / spread;
                const double size = (score < 0.0) ? -score : score;
                if (size > strongest)
                {
                    strongest = size;
                    strongest_bit = at;
                }
            }
        }

        // The largest of 256 draws from a standard normal sits near 2.9, so that is the figure the
        // strongest bit has to beat before it means anything.
        const double expected_max = 2.89;
        const char *verdict = (strongest > (expected_max + 1.5)) ? "SIGNAL" : "nothing";
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(watch_at[which]), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(winners), 12u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(strongest), 2u, 8u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " (b");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(strongest_bit), 3u);
        mmgr_line_put(platform_line_out(), ") ");
        mmgr_line_fixed(platform_line_out(), (double)(expected_max), 2u, 14u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), verdict, 12u);
        mmgr_line_put(platform_line_out(), "\n");

        // Pairs. Contamination would show there if it crossed a boundary, and did not sit on one
        // bit. Two positions that separately look ordinary can carry the outcome jointly. A per-bit
        // test is blind to exactly that.
        unsigned winners_found = 0u;
        unsigned control_found = 0u;
        (void)platform_device_crossed_out(&winners_found, device_winner_count, EMBED_SIZEOF(winners_found));
        (void)platform_device_crossed_out(&control_found, device_control_count, EMBED_SIZEOF(control_found));
        winners_found = (winners_found < PHOTO_LIMIT) ? winners_found : PHOTO_LIMIT;
        control_found = (control_found < PHOTO_LIMIT) ? control_found : PHOTO_LIMIT;

        if ((winners_found > 200u) && (control_found > 200u))
        {
            (void)platform_device_crossed_out(winner_photos, device_winner_photos,
                                              (embed_word)winners_found * 8u * EMBED_SIZEOF(embed_u32));
            (void)platform_device_crossed_out(control_photos, device_control_photos,
                                              (embed_word)control_found * 8u * EMBED_SIZEOF(embed_u32));

            double loudest_pair = 0.0;
            unsigned loud_left = 0u;
            unsigned loud_right = 0u;

            for (unsigned left = 0u; left < 256u; left += 1u)
            {
                for (unsigned right = left + 1u; right < 256u; right += 1u)
                {
                    unsigned won_ones = 0u;
                    for (unsigned at = 0u; at < winners_found; at += 1u)
                    {
                        const embed_u32 *photo = &winner_photos[(embed_word)at * 8u];
                        const unsigned one = (photo[left / 32u] >> (left % 32u)) & 1u;
                        const unsigned two = (photo[right / 32u] >> (right % 32u)) & 1u;
                        won_ones += (one ^ two);
                    }
                    unsigned con_ones = 0u;
                    for (unsigned at = 0u; at < control_found; at += 1u)
                    {
                        const embed_u32 *photo = &control_photos[(embed_word)at * 8u];
                        const unsigned one = (photo[left / 32u] >> (left % 32u)) & 1u;
                        const unsigned two = (photo[right / 32u] >> (right % 32u)) & 1u;
                        con_ones += (one ^ two);
                    }

                    const double won_rate = (double)won_ones / (double)winners_found;
                    const double con_rate = (double)con_ones / (double)control_found;
                    const double spread = arith_root((0.25 / (double)winners_found) + (0.25 / (double)control_found));
                    if (spread <= 0.0)
                    {
                        continue;
                    }
                    const double score = (won_rate - con_rate) / spread;
                    const double size = (score < 0.0) ? -score : score;
                    if (size > loudest_pair)
                    {
                        loudest_pair = size;
                        loud_left = left;
                        loud_right = right;
                    }
                }
            }

            // Detection reach for the largest of N draws is sqrt(2 ln N), as elsewhere in this tree.
            // There are 32640 pairs. Thus the null peaks near 4.56, whatever is or is not there.
            const double pair_null = arith_root(2.0 * arith_log(32640.0));
            const char *pair_verdict = (loudest_pair > (pair_null + 1.5)) ? "SIGNAL" : "nothing";
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_put_right(platform_line_out(), "  pairs", 8u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(winners_found), 5u);
            mmgr_line_put(platform_line_out(), "/");
            {
                char piece_1[64];
                VerbaLinea piece_1_line = mmgr_line_over(piece_1, EMBED_SIZEOF(piece_1));
                mmgr_line_decimal(&piece_1_line, (embed_u64)(unsigned)(control_found), 1u);
                (void)mmgr_line_finish(&piece_1_line);
                mmgr_line_put_columns(platform_line_out(), piece_1, 6u);
            }
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(loudest_pair), 2u, 8u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " (");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(loud_left), 3u);
            mmgr_line_put(platform_line_out(), "^");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(loud_right), 3u);
            mmgr_line_put(platform_line_out(), ") ");
            mmgr_line_fixed(platform_line_out(), (double)(pair_null), 2u, 10u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_put_right(platform_line_out(), pair_verdict, 12u);
            mmgr_line_put(platform_line_out(), "\n");
        }
    }

    // ---------------------------------------------------------------------------------------
    // Which nonces win.
    //
    // The same question, aimed at the input, and not the middle. If a nonce with few bits wins more
    // often than one with many, the search order is not arbitrary. The search should then try the
    // cheap nonces first: the scarcity argument, applied where it would actually pay.
    //
    // The totals are exact, and not measured. Half the nonce space carries any given bit, and
    // C(32,w) of it has weight w. Only winners need a count. A measured count against an exact total
    // is a stronger test than two measured counts against each other.
    // ---------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  Which nonces win\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  If a nonce carrying few bits wins more often than one carrying many, the cheap\n");
    mmgr_line_put(platform_line_out(),
                  "  nonces should be searched first. The totals here are exact instead of measured:\n");
    mmgr_line_put(platform_line_out(), "  half the space carries any given bit, and C(32,w) of it has weight w.\n");

    {
        unsigned long long *device_by_bit = nullptr;
        unsigned long long *device_by_weight = nullptr;
        unsigned long long *device_won = nullptr;
        (void)platform_device_room_taken(32u * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, 1,
                                         (void **)&device_by_bit);
        (void)platform_device_room_taken(33u * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, 1,
                                         (void **)&device_by_weight);
        (void)platform_device_room_taken(EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, 1,
                                         (void **)&device_won);
        (void)platform_device_filled(device_by_bit, (unsigned char)(0), 32u * EMBED_SIZEOF(unsigned long long));
        (void)platform_device_filled(device_by_weight, (unsigned char)(0), 33u * EMBED_SIZEOF(unsigned long long));
        (void)platform_device_filled(device_won, (unsigned char)(0), EMBED_SIZEOF(unsigned long long));

        // The whole space, always, whatever the sample size above. A partial sweep leaves the high
        // bits unrepresented, and every expectation here covers the full 2^32.
        const embed_u64 whole_space = (embed_u64)1u << 32;
        PLATFORM_DEVICE_LAUNCH(which_nonces_win, 4096, 128, 0u, device_midstate, device_tail, whole_space,
                               device_by_bit, device_by_weight, device_won);
        (void)platform_device_waited();

        unsigned long long by_bit[32];
        unsigned long long by_weight[33];
        unsigned long long won = 0u;
        (void)platform_device_crossed_out(by_bit, device_by_bit, EMBED_SIZEOF(by_bit));
        (void)platform_device_crossed_out(by_weight, device_by_weight, EMBED_SIZEOF(by_weight));
        (void)platform_device_crossed_out(&won, device_won, EMBED_SIZEOF(won));

        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(won), 1u);
        mmgr_line_put(platform_line_out(), " winners over the whole 2^32 nonce space, exhaustively.\n");

        // Half the space carries each nonce bit. Thus half the winners should carry it too.
        double loudest_bit = 0.0;
        unsigned loud_bit = 0u;
        for (unsigned bit = 0u; bit < 32u; bit += 1u)
        {
            const double expected = (double)won / 2.0;
            const double spread = arith_root((double)won * 0.25);
            if (spread <= 0.0)
            {
                continue;
            }
            const double score = ((double)by_bit[bit] - expected) / spread;
            const double size = (score < 0.0) ? -score : score;
            if (size > loudest_bit)
            {
                loudest_bit = size;
                loud_bit = bit;
            }
        }

        // Weight w covers C(32,w) of the space. Thus it should cover that fraction of the winners.
        double loudest_weight = 0.0;
        unsigned loud_weight = 0u;
        double choose = 1.0;
        for (unsigned weight = 0u; weight <= 32u; weight += 1u)
        {
            if (weight > 0u)
            {
                choose = (choose * (double)(33u - weight)) / (double)weight;
            }
            const double share = choose / 4294967296.0;
            const double expected = (double)won * share;
            if (expected < 30.0)
            {
                continue;
            }
            const double spread = arith_root(expected * (1.0 - share));
            const double score = ((double)by_weight[weight] - expected) / spread;
            const double size = (score < 0.0) ? -score : score;
            if (size > loudest_weight)
            {
                loudest_weight = size;
                loud_weight = weight;
            }
        }

        const double bit_null = arith_root(2.0 * arith_log(32.0));
        const double weight_null = arith_root(2.0 * arith_log(33.0));
        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_columns(platform_line_out(), "what", 34u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "loudest", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "null peak", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "verdict", 12u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "----------------------------------", 34u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "------------", 12u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "winners carrying each nonce bit", 34u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(loudest_bit), 2u, 8u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " (b");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(loud_bit), 2u);
        mmgr_line_put(platform_line_out(), ") ");
        mmgr_line_fixed(platform_line_out(), (double)(bit_null), 2u, 10u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), (loudest_bit > (bit_null + 1.5)) ? "SIGNAL" : "nothing", 12u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "winners at each nonce weight", 34u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(loudest_weight), 2u, 8u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " (w");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(loud_weight), 2u);
        mmgr_line_put(platform_line_out(), ") ");
        mmgr_line_fixed(platform_line_out(), (double)(weight_null), 2u, 10u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), (loudest_weight > (weight_null + 1.5)) ? "SIGNAL" : "nothing", 12u);
        mmgr_line_put(platform_line_out(), "\n");

        platform_device_given(device_by_bit, platform_place_g_program_owner);
        platform_device_given(device_by_weight, platform_place_g_program_owner);
        platform_device_given(device_won, platform_place_g_program_owner);

        mmgr_line_put(platform_line_out(),
                      "\n  A signal in either row would mean the nonce space is not flat and the\n");
        mmgr_line_put(platform_line_out(),
                      "  search order matters. Nothing in both means every nonce is equally likely to\n");
        mmgr_line_put(platform_line_out(), "  win whatever it looks like, and enumeration order is free.\n");
    }

    platform_device_given(device_midstate, platform_place_g_program_owner);
    platform_device_given(device_tail, platform_place_g_program_owner);
    platform_device_given(device_all, platform_place_g_program_owner);
    platform_device_given(device_win, platform_place_g_program_owner);
    platform_device_given(device_winners, platform_place_g_program_owner);
    platform_device_given(device_walked, platform_place_g_program_owner);

    mmgr_line_put(platform_line_out(),
                  "\n  The strongest of 256 bits is a maximum, and the largest of 256 standard normal\n");
    mmgr_line_put(platform_line_out(),
                  "  draws sits near 2.89 whether or not anything is there, a column reading near\n");
    mmgr_line_put(platform_line_out(),
                  "  three is the null and not a weak signal. Only a reading well clear of it would\n");
    mmgr_line_put(platform_line_out(),
                  "  be a funnel visible from inside, and it would mean a nonce could be refused at\n");
    mmgr_line_put(platform_line_out(), "  that round instead of at the end.\n");
    return 0;
}
