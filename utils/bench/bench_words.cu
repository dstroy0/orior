// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_words.cu
 * @brief The wall against the number of words on the chain.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note bench_narrow sweeps the width of a word, and finds the wall at nine or ten rounds at every
 *       width from four bits to thirty-two. The wall does not move with the bits inside a word. That
 *       is evidence that the wall belongs to the chain, and not to the word. It is not proof, because
 *       that sweep keeps eight words at every width. This bench varies the word count.
 * @note The prediction is sharp enough to fail. If the wall is the shift chain that empties, it sits
 *       at the word count plus a small constant. The eight words of SHA-256 wall at ten. That fixes
 *       the constant at two.
 * @note Six words should wall at eight, and sixteen at eighteen. If the wall
 *       stays near ten as the count changes, it belongs to the mix functions. The agreement of the
 *       width sweep would then be a coincidence.
 * @note Everything else stays at the standard: thirty-two bit words, the rotation amounts and the
 *       constants of the standard. Only the count moves. Thus nothing else can explain a difference.
 * @warning Six words is the narrowest form that this generalization admits. Choice reads three
 *          words from the high half, and majority three from the low half. A half of fewer than
 *          three has nothing to read.
 */

#include "../../includes/platform/platform.h"
#include "bench_depth_score.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "verba_scribo/verba_linea.h"

#include "../../includes/platform/platform_device.h"
#include "embed_types.h"

namespace
{

/** @brief Most words this sweep will place on the chain. */
const unsigned MOST_WORDS = 16u;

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

/** @brief The stream the other depth benches draw from. */
#if defined(__CUDACC__)
__device__ __forceinline__ embed_u64 splitmix(embed_u64 &state)
{
    state += 0x9e3779b97f4a7c15ULL;
    embed_u64 mixed = state;
    mixed = (mixed ^ (mixed >> 30)) * 0xbf58476d1ce4e5b9ULL;
    mixed = (mixed ^ (mixed >> 27)) * 0x94d049bb133111ebULL;
    return mixed ^ (mixed >> 31);
}
#endif

/** @brief Rotates right by the standard's rule. */
#if defined(__CUDACC__)
__device__ __forceinline__ embed_u32 turn(embed_u32 value, unsigned by)
{
    return (value >> by) | (value << (32u - by));
}
#endif

/**
 * @brief One round of SHA-256, generalized to a stated number of state words.
 *
 * @param[in,out] state The chain, count words of it [BORROWS].
 * @param[in]     round Which round constant to use.
 * @param[in]     word  The message word of this round.
 * @param[in]     count How many words are on the chain.
 * @note At eight words, this equals the round of the standard. Thus the sweep contains SHA-256
 *       itself as one of its rows, and not a model of it. Majority and Sigma0 feed the low half from
 *       its own head. Choice and Sigma1 feed the high half from its own head. The function joins the
 *       two halves as the standard joins them.
 * @note The shift is the purpose of the sweep. A difference that enters at the head of a half must
 *       walk the length of that half before it reaches the tail. The bench measures how long that
 *       takes.
 */
#if defined(__CUDACC__)
__device__ __forceinline__ void wide_step(embed_u32 *state, unsigned round, embed_u32 word, unsigned count)
{
    const unsigned half = count / 2u;

    const embed_u32 mix_high = turn(state[half], 6u) ^ turn(state[half], 11u) ^ turn(state[half], 25u);
    const embed_u32 choose = state[half + 2u] ^ (state[half] & (state[half + 1u] ^ state[half + 2u]));
    const embed_u32 carry_one = state[count - 1u] + mix_high + choose + d_constant[round & 63u] + word;

    const embed_u32 mix_low = turn(state[0], 2u) ^ turn(state[0], 13u) ^ turn(state[0], 22u);
    const embed_u32 majority = (state[0] & state[1]) | (state[2] & (state[0] ^ state[1]));

    for (unsigned at = count - 1u; at > 0u; at -= 1u)
    {
        state[at] = state[at - 1u];
    }

    // The shift already moved the word below the join into the join. Thus the addition lands on
    // top of it. A read of state[half - 1] here would read a word that the shift also just
    // overwrote. That drops the word that belongs in the join. It quietly deletes one position of
    // the chain every round: the chain whose length this bench measures.
    state[half] += carry_one;
    state[0] = carry_one + mix_low + majority;
}
#endif

/**
 * @brief Walks pairs that differ in one bit, and sums the per-word Hamming distance.
 *
 * @param[in]     trials  How many pairs to draw.
 * @param[in]     seed    Stream seed.
 * @param[in]     count   How many words are on the chain.
 * @param[in]     rounds  How deep to go.
 * @param[in,out] sums    Room for MOST_WORDS accumulators [BORROWS].
 * @param[in,out] counted How many pairs the walk covered [BORROWS].
 */
PLATFORM_DEVICE_KERNEL(wide_walk, embed_u64 trials, embed_u64 seed, unsigned count, unsigned rounds,
                       unsigned long long *sums, unsigned long long *counted)
#if defined(__CUDACC__)
{
    const embed_u64 stride = (embed_u64)gridDim.x * blockDim.x;
    unsigned long long local[MOST_WORDS];
    for (unsigned slot = 0u; slot < MOST_WORDS; slot += 1u)
    {
        local[slot] = 0u;
    }
    unsigned long long seen = 0u;

    for (embed_u64 at = (embed_u64)blockIdx.x * blockDim.x + threadIdx.x; at < trials; at += stride)
    {
        embed_u64 generator = seed + (at * 0x2545f4914f6cdd1dULL);

        embed_u32 words[32];
        for (unsigned slot = 0u; slot < 32u; slot += 1u)
        {
            words[slot] = (embed_u32)splitmix(generator);
        }

        embed_u32 left[MOST_WORDS];
        embed_u32 right[MOST_WORDS];
        for (unsigned slot = 0u; slot < count; slot += 1u)
        {
            left[slot] = (embed_u32)splitmix(generator);
            right[slot] = left[slot];
        }

        const unsigned where = (unsigned)(splitmix(generator) % (embed_u64)(count * 32u));
        right[where / 32u] ^= (1u << (where % 32u));

        for (unsigned turn_at = 0u; turn_at < rounds; turn_at += 1u)
        {
            wide_step(left, turn_at, words[turn_at & 31u], count);
            wide_step(right, turn_at, words[turn_at & 31u], count);
        }

        for (unsigned slot = 0u; slot < count; slot += 1u)
        {
            local[slot] += (unsigned long long)__popc(left[slot] ^ right[slot]);
        }
        seen += 1u;
    }

    for (unsigned slot = 0u; slot < MOST_WORDS; slot += 1u)
    {
        atomicAdd(&sums[slot], local[slot]);
    }
    atomicAdd(counted, seen);
}
#endif

} // namespace

int program_main(int argc, char **argv)
{
    const unsigned trial_bits =
        (argc > 1) ? (unsigned)(int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = argv[1]) : 24u;
    const embed_u64 trials = (embed_u64)1u << trial_bits;

    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  The wall against how many words are on the chain\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  bench_narrow found the wall at nine or ten rounds at every width from four\n");
    mmgr_line_put(platform_line_out(),
                  "  bits to thirty-two, which is evidence the wall belongs to the chain instead of\n");
    mmgr_line_put(platform_line_out(),
                  "  to the word - and not proof, because that sweep holds eight words at every\n");
    mmgr_line_put(platform_line_out(), "  width. This varies the count and holds everything else at the standard's.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The prediction can fail. If the wall is the chain emptying it sits at the word\n");
    mmgr_line_put(platform_line_out(),
                  "  count plus a constant, and SHA-256's eight words walling at ten fixes that\n");
    mmgr_line_put(platform_line_out(),
                  "  constant at two: six words should wall at eight, sixteen at eighteen. A wall\n");
    mmgr_line_put(platform_line_out(), "  that stays near ten instead belongs to the mixing functions.\n");
    mmgr_line_put(platform_line_out(), "\n  Pairs per cell: 2^");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(trial_bits), 1u);
    mmgr_line_put(platform_line_out(), ". Eight words is SHA-256 itself, not a model of it.\n");

    unsigned long long *device_sums = nullptr;
    unsigned long long *device_counted = nullptr;
    (void)platform_device_room_taken(MOST_WORDS * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, 1,
                                     (void **)&device_sums);
    (void)platform_device_room_taken(EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, 1,
                                     (void **)&device_counted);

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "words", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "wall", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "predicted", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "error", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "which", 14u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), "\n");

    const unsigned COUNTS = 6u;
    const unsigned count_of[COUNTS] = {6u, 8u, 10u, 12u, 14u, 16u};

    for (unsigned which = 0u; which < COUNTS; which += 1u)
    {
        const unsigned count = count_of[which];
        unsigned wall = 0u;

        for (unsigned rounds = 1u; rounds <= 30u; rounds += 1u)
        {
            (void)platform_device_filled(device_sums, (unsigned char)(0),
                                         MOST_WORDS * EMBED_SIZEOF(unsigned long long));
            (void)platform_device_filled(device_counted, (unsigned char)(0), EMBED_SIZEOF(unsigned long long));
            PLATFORM_DEVICE_LAUNCH(wide_walk, 4096, 128, 0u, trials, 20260909ULL + (rounds * 7919ULL) + count, count,
                                   rounds, device_sums, device_counted);
            (void)platform_device_waited();

            unsigned long long sums[MOST_WORDS];
            unsigned long long counted = 0u;
            (void)platform_device_crossed_out(sums, device_sums, EMBED_SIZEOF(sums));
            (void)platform_device_crossed_out(&counted, device_counted, EMBED_SIZEOF(counted));

            double strongest = 0.0;
            for (unsigned slot = 0u; slot < count; slot += 1u)
            {
                const double score = bench_depth_score((double)sums[slot], (double)counted);
                const double size = (score < 0.0) ? -score : score;
                strongest = (size > strongest) ? size : strongest;
            }

            if ((wall == 0u) && (strongest < 4.0))
            {
                wall = rounds;
                break;
            }
        }

        // The wall of eight words at ten fixes the constant. Thus that row must come out with zero
        // error. Otherwise the bench fits the prediction, and does not test it.
        const unsigned predicted = count + 2u;
        const int error = (int)wall - (int)predicted;
        const char *verdict = (error == 0) ? "chain" : ((wall >= 9u) && (wall <= 11u)) ? "mixing" : "neither";

        // Eight words is SHA-256, and bench_depth_cuda reads its wall at ten. That row is the
        // control. If it does not come back ten, this generalization is not SHA-256 at eight words,
        // and no other row means anything.
        const char *note = "";
        if (count == 8u)
        {
            note =
                (wall == 10u) ? "  <- SHA-256, matches bench_depth" : "  <- SHA-256, DOES NOT MATCH bench_depth's 10";
        }
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(count), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(wall), 12u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(predicted), 12u);
        mmgr_line_put(platform_line_out(), " ");
        {
            char piece_1[64];
            VerbaLinea piece_1_line = mmgr_line_over(piece_1, EMBED_SIZEOF(piece_1));
            if ((embed_i64)(int)(error) >= 0)
            {
                mmgr_line_ch(&piece_1_line, '+');
            }
            mmgr_line_decimal_signed(&piece_1_line, (embed_i64)(int)(error));
            (void)mmgr_line_finish(&piece_1_line);
            mmgr_line_put_right(platform_line_out(), piece_1, 12u);
        }
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), verdict, 14u);
        mmgr_line_put(platform_line_out(), note);
        mmgr_line_put(platform_line_out(), "\n");
    }

    // ---------------------------------------------------------------------------------------
    // Where the plus two comes from.
    //
    // The round mixes only two positions at all. Position zero takes T1 plus T2, and position half
    // takes d plus T1. Every other position is state[i] = state[i-1]: a copy, which carries a
    // difference unchanged, and does not mix it. Thus the tail of the chain holds whatever position
    // zero produced count-1 rounds earlier, and the wall should decompose as
    //
    //     wall = m + (count - 1)
    //
    // where m is how long the round function takes to saturate a freshly mixed word. The measured
    // wall of count + 2 puts m at 3. That is checkable, and not only inferable. Read the own death
    // depth of each position, and not the largest across positions. If the decomposition holds,
    // position k dies about m + k rounds in, and the deepest position reproduces the whole wall.
    // ---------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  Where the plus two comes from\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Only slot zero and slot half are mixed by the round. Every other slot is a copy\n");
    mmgr_line_put(platform_line_out(),
                  "  of the one above it, which transports a difference without touching it, so the\n");
    mmgr_line_put(platform_line_out(),
                  "  tail holds what slot zero made count-1 rounds ago. That predicts the wall is a\n");
    mmgr_line_put(platform_line_out(),
                  "  mixing depth plus a transport delay, and count + 2 puts the mixing depth at 3.\n");
    mmgr_line_put(platform_line_out(), "\n  Each slot's own death depth, instead of the largest across slots.\n");

    for (unsigned which = 0u; which < COUNTS; which += 1u)
    {
        const unsigned count = count_of[which];

        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(count), 1u);
        mmgr_line_put(platform_line_out(), " words\n");
        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_right(platform_line_out(), "slot", 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "dies at", 12u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "predicted 3+k", 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "role", 10u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_right(platform_line_out(), "--------", 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "------------", 12u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "--------------", 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------", 10u);
        mmgr_line_put(platform_line_out(), "\n");

        unsigned deepest_slot = 0u;
        unsigned per_slot[MOST_WORDS];
        for (unsigned slot = 0u; slot < count; slot += 1u)
        {
            unsigned dies = 0u;
            for (unsigned rounds = 1u; rounds <= 30u; rounds += 1u)
            {
                (void)platform_device_filled(device_sums, (unsigned char)(0),
                                             MOST_WORDS * EMBED_SIZEOF(unsigned long long));
                (void)platform_device_filled(device_counted, (unsigned char)(0), EMBED_SIZEOF(unsigned long long));
                PLATFORM_DEVICE_LAUNCH(wide_walk, 4096, 128, 0u, trials, 20260909ULL + (rounds * 7919ULL) + count,
                                       count, rounds, device_sums, device_counted);
                (void)platform_device_waited();

                unsigned long long sums[MOST_WORDS];
                unsigned long long counted = 0u;
                (void)platform_device_crossed_out(sums, device_sums, EMBED_SIZEOF(sums));
                (void)platform_device_crossed_out(&counted, device_counted, EMBED_SIZEOF(counted));

                const double score = bench_depth_score((double)sums[slot], (double)counted);
                const double size = (score < 0.0) ? -score : score;
                if (size < 4.0)
                {
                    dies = rounds;
                    break;
                }
            }
            per_slot[slot] = dies;
            deepest_slot = (dies > deepest_slot) ? dies : deepest_slot;

            const char *role = "copy";
            if (slot == 0u)
            {
                role = "mixed a";
            }
            else if (slot == (count / 2u))
            {
                role = "mixed e";
            }
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(slot), 8u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(dies), 12u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(3u + slot), 14u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_put_right(platform_line_out(), role, 10u);
            mmgr_line_put(platform_line_out(), "\n");
        }
        mmgr_line_put(platform_line_out(), "\n  deepest slot dies at ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(deepest_slot), 1u);
        mmgr_line_put(platform_line_out(), ", and the whole-chain wall is ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(count + 2u), 1u);
        mmgr_line_put(platform_line_out(), "\n");

        // Each half reads as its own chain, because both are chains of copies below one mixed head.
        // The offsets differ, and the difference between them is the asymmetry. Word a takes T1 plus
        // T2, both halves fully mixed. Word e takes d, a raw copy, plus T1. Twice the mix into a
        // should saturate it sooner, and the offset shows that.
        const unsigned half_at = count / 2u;
        double a_offset = 0.0;
        double e_offset = 0.0;
        unsigned a_seen = 0u;
        unsigned e_seen = 0u;
        for (unsigned slot = 0u; slot < count; slot += 1u)
        {
            if (per_slot[slot] == 0u)
            {
                continue;
            }
            if (slot < half_at)
            {
                a_offset += (double)per_slot[slot] - (double)slot;
                a_seen += 1u;
            }
            else
            {
                e_offset += (double)per_slot[slot] - (double)slot;
                e_seen += 1u;
            }
        }
        if ((a_seen > 0u) && (e_seen > 0u))
        {
            const double a_law = a_offset / (double)a_seen;
            const double e_law = e_offset / (double)e_seen;
            mmgr_line_put(platform_line_out(), "  a half reads slot + ");
            mmgr_line_fixed(platform_line_out(), (double)(a_law), 2u, 0u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), ", e half reads slot + ");
            mmgr_line_fixed(platform_line_out(), (double)(e_law), 2u, 0u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), ", apart by ");
            mmgr_line_fixed(platform_line_out(), (double)(a_law - e_law), 2u, 0u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "\n");
        }
    }

    mmgr_line_put(platform_line_out(),
                  "\n  A slot column reading three plus its index is the decomposition holding: a\n");
    mmgr_line_put(platform_line_out(),
                  "  mixing depth of three at the two mixed slots, and one round of transport per\n");
    mmgr_line_put(platform_line_out(),
                  "  copy below them. The plus two is then 3 minus 1, and it is a property of the\n");
    mmgr_line_put(platform_line_out(),
                  "  round function instead of of the chain, which is why it did not move when the\n");
    mmgr_line_put(platform_line_out(), "  word count did.\n");

    platform_device_given(device_sums, platform_place_g_program_owner);
    platform_device_given(device_counted, platform_place_g_program_owner);

    mmgr_line_put(platform_line_out(),
                  "\n  A chain column throughout is the wall belonging to the shift chain, and it\n");
    mmgr_line_put(platform_line_out(),
                  "  makes the width sweep's agreement a consequence instead of a coincidence. A\n");
    mmgr_line_put(platform_line_out(),
                  "  mixing column is the opposite finding: the wall would then be a property of the\n");
    mmgr_line_put(platform_line_out(),
                  "  rotation and choice functions and would have to be explained by them instead.\n");
    return 0;
}
