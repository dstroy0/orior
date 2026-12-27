// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_cosalt.cpp
 * @brief Many salts at once. Do they combine independently, and does the tail fall as predicted?
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note This is the anchor cascade of the anchor sift, on salts in place of corpus positions.
 *       With k anchors at rate q, q^k survivors remain. A cascade drives the tail to zero exponentially.
 *       That part is arithmetic and is not in question.
 * @note The question, and the measurement here, is independence. The exponential fall assumes that
 *       the anchors are independent. Where the responses of two salts correlate, the product rule
 *       fails, and the tail departs from q^k. That departure is structure. For corpus anchors, the
 *       same measurement goes by the name dependence in anchor cascades.
 * @note A tail that falls exactly as predicted is a null result. A tail that falls faster or slower
 *       than predicted is a finding. Every table below states the prediction before the measurement.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "bench_hex.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

#include "embed_turnstile.h"
#include "embed_types.h"

#include "bench_job_ring.h"
#include "bench_load_limit.h"

namespace
{

/** @brief Block 125552. Thus anyone can reproduce the header under test. */
const char *const HEADER_HEX =
    "0100000081cd02ab7e569e8bcd9317e2fe99f2de44d49ab2b8851ba4a308000000000000e320b6c2fffc8d750423"
    "db8b1eb942ae710e951ed797f7affc8892b0f1fc122bc7f5d74df2b9441a42a14695";

/** @brief Salts drawn from the algorithm's own structure, as co-arms of one cascade. */
const embed_u32 CO_SALTS[] = {
    0x00000001u,                          // single bit
    (1u << 2) | (1u << 13) | (1u << 22),  // Sigma0 rotation set
    (1u << 6) | (1u << 11) | (1u << 25),  // Sigma1 rotation set
    (1u << 7) | (1u << 18) | (1u << 3),   // sigma0 set with its shift
    (1u << 17) | (1u << 19) | (1u << 10), // sigma1 set with its shift
    0x428a2f98u,                          // round constant K[0]
};
const unsigned SALT_COUNT = (unsigned)(EMBED_SIZEOF(CO_SALTS) / EMBED_SIZEOF(CO_SALTS[0]));

/** @brief The cells of the joint response pattern, 2^SALT_COUNT. */
const embed_word JOINT_CELLS = (embed_word)1u << SALT_COUNT;

Sha256ScanRequest g_base;

/**
 * @brief Reads four header bytes as the big-endian word SHA-256 schedules.
 *
 * @param[in] bytes Four bytes [BORROWS].
 * @return          The schedule word.
 */
embed_u32 schedule_word_from_header(const embed_u8 *bytes)
{
    return ((embed_u32)bytes[0] << 24) | ((embed_u32)bytes[1] << 16) | ((embed_u32)bytes[2] << 8) | (embed_u32)bytes[3];
}

/**
 * @brief Hashes one nonce and returns the digest words in protocol order.
 *
 * @param[in]  nonce   The candidate.
 * @param[out] ordered Eight words, most significant first [BORROWS].
 */
void digest_for_nonce(embed_u32 nonce, embed_u32 *ordered)
{
    embed_u32 block[SHA256_BLOCK_WORDS];
    Sha256State first_pass = g_base.midstate;

    block[0] = g_base.merkle_root_tail;
    block[1] = g_base.ntime;
    block[2] = g_base.nbits;
    block[3] =
        ((nonce >> 24) & 0xFFu) | ((nonce >> 8) & 0xFF00u) | ((nonce << 8) & 0xFF0000u) | ((nonce << 24) & 0xFF000000u);
    block[4] = 0x80000000u;
    for (unsigned slot = 5u; slot < 15u; slot += 1u)
    {
        block[slot] = 0u;
    }
    block[15] = 0x00000280u;
    sha256_block_compress(&first_pass, block);

    Sha256State second_pass;
    sha256_state_init(&second_pass);
    for (unsigned slot = 0u; slot < 8u; slot += 1u)
    {
        block[slot] = first_pass.word[slot];
    }
    block[8] = 0x80000000u;
    for (unsigned slot = 9u; slot < 15u; slot += 1u)
    {
        block[slot] = 0u;
    }
    block[15] = 0x00000100u;
    sha256_block_compress(&second_pass, block);

    for (unsigned rank = 0u; rank < 8u; rank += 1u)
    {
        const embed_u32 word = second_pass.word[7u - rank];
        ordered[rank] = ((word >> 24) & 0x000000FFu) | ((word >> 8) & 0x0000FF00u) | ((word << 8) & 0x00FF0000u) |
                        ((word << 24) & 0xFF000000u);
    }
}

/** @brief What one worker accumulates. */
struct Tally
{
    // Joint occupancy of the k-salt response pattern at the leading bit, 2^SALT_COUNT cells.
    embed_u64 joint[JOINT_CELLS] = {};
    // Pairwise agreement between salt i and salt j at the leading bit.
    embed_u64 pair_agree[SALT_COUNT * SALT_COUNT] = {};
    // How many candidates survived a cascade of the first k salts, where all differences must clear.
    embed_u64 cascade[SALT_COUNT + 1u] = {};
    embed_u64 evaluated = 0u;
};

/**
 * @brief Runs one worker's share of the range.
 *
 * @param[in]  start  First nonce.
 * @param[in]  count  How many.
 * @param[out] tally  Where the counts land [BORROWS].
 */
void run_share(embed_u32 start, embed_u32 count, Tally &tally)
{
    for (embed_u32 step = 0u; step < count; step += 1u)
    {
        const embed_u32 nonce = start + step;
        embed_u32 plain[8];
        digest_for_nonce(nonce, plain);

        unsigned pattern = 0u;
        unsigned response[16];

        for (unsigned index = 0u; index < SALT_COUNT; index += 1u)
        {
            embed_u32 salted[8];
            digest_for_nonce(nonce ^ CO_SALTS[index], salted);

            // The target looks first at the leading bit of the difference.
            const unsigned bit = ((plain[0] ^ salted[0]) >> 31) & 1u;
            response[index] = bit;
            pattern |= (bit << index);
        }

        tally.joint[pattern] += 1u;
        for (unsigned left = 0u; left < SALT_COUNT; left += 1u)
        {
            for (unsigned right = 0u; right < SALT_COUNT; right += 1u)
            {
                if (response[left] == response[right])
                {
                    tally.pair_agree[(left * SALT_COUNT) + right] += 1u;
                }
            }
        }

        // The cascade: require the first k responses all clear. Section 2.5 predicts the survivor
        // count falls by a factor of two per arm added, if the arms are independent.
        unsigned depth = 0u;
        while ((depth < SALT_COUNT) && (response[depth] == 0u))
        {
            depth += 1u;
        }
        for (unsigned width = 0u; width <= depth; width += 1u)
        {
            tally.cascade[width] += 1u;
        }
        tally.evaluated += 1u;
    }
}

/** @brief The shares of the seats: a tally for each seat, and the candidates of each seat. */
struct SeatShares
{
    Tally *tallies;  /**< A tally for each seat [BORROWS]. */
    embed_u32 share; /**< The candidates of each seat. */
};

} // namespace

int program_main(int argument_count, char **arguments)
{
    embed_u32 total = (argument_count > 1)
                          ? (embed_u32)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = arguments[1], .base = 10u)
                          : (1u << 21);

    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  Co-arm salts: do they combine independently?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(SALT_COUNT), 1u);
    mmgr_line_put(platform_line_out(), " salts, most read off the algorithm's own rotation sets.\n");
    mmgr_line_put(platform_line_out(), "  Each candidate costs ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(SALT_COUNT + 1u), 1u);
    mmgr_line_put(platform_line_out(), " hashes, so ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(total), 1u);
    mmgr_line_put(platform_line_out(), " candidates is ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(total * (SALT_COUNT + 1u)), 1u);
    mmgr_line_put(platform_line_out(), " hashes.\n");

    const BenchHexBytes header = bench_hex_bytes(HEADER_HEX);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &g_base, .bytes = EMBED_SIZEOF(g_base), .val = 0);
    sha256_header_midstate(&g_base.midstate, header.at);
    g_base.merkle_root_tail = schedule_word_from_header(header.at + 64u);
    g_base.ntime = schedule_word_from_header(header.at + 68u);
    g_base.nbits = schedule_word_from_header(header.at + 72u);

    const unsigned available = (bench_processors() > 1u) ? (bench_processors() - 1u) : 1u;
    // a tally for each seat, at most BENCH_JOBS_MAX of them, static for its size
    static Tally tallies[BENCH_JOBS_MAX];
    if (available > BENCH_JOBS_MAX)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "bench_cosalt: ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(available), 1u);
            mmgr_line_put(&error_line, " seats, past the ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(BENCH_JOBS_MAX), 1u);
            mmgr_line_put(&error_line, " the ring holds\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        return 1;
    }
    SeatShares seat_shares = {tallies, total / available};

    const auto started = embed_clock_ns();
    bench_jobs_run(
        [](void *context, unsigned seat) {
            SeatShares *const shares = (SeatShares *)context;
            run_share(seat * shares->share, shares->share, shares->tallies[seat]);
        },
        &seat_shares, available, available);
    const auto finished = embed_clock_ns();

    Tally combined;
    for (unsigned seat = 0u; seat < available; seat += 1u)
    {
        const Tally &partial = tallies[seat];
        combined.evaluated += partial.evaluated;
        for (embed_word at = 0u; at < JOINT_CELLS; at += 1u)
        {
            combined.joint[at] += partial.joint[at];
        }
        for (embed_word at = 0u; at < (embed_word)(SALT_COUNT * SALT_COUNT); at += 1u)
        {
            combined.pair_agree[at] += partial.pair_agree[at];
        }
        for (embed_word at = 0u; at < (embed_word)(SALT_COUNT + 1u); at += 1u)
        {
            combined.cascade[at] += partial.cascade[at];
        }
    }

    const double samples = (double)combined.evaluated;
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)((unsigned long long)combined.evaluated), 1u);
    mmgr_line_put(platform_line_out(), " candidates in ");
    mmgr_line_fixed(platform_line_out(), (double)(((double)(finished - started) / 1.0e9)), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " s\n");

    // --- The cascade tail -------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  1. The cascade tail. Does it fall as 2^-k?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Requiring the first k salt responses all clear. Independent arms halve the\n");
    mmgr_line_put(platform_line_out(),
                  "  survivor count per arm, so the prediction is stated before the measurement.\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "arms", 6u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "predicted", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "measured", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "ratio", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "sigma", 10u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "------", 6u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), "\n");

    for (unsigned width = 0u; width <= SALT_COUNT; width += 1u)
    {
        const double rate = arith_pow(0.5, (double)width);
        const double predicted = samples * rate;
        const double measured = (double)combined.cascade[width];
        const double standard_error = arith_root(samples * rate * (1.0 - rate));
        const double score = (standard_error > 0.0) ? ((measured - predicted) / standard_error) : 0.0;

        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(width), 6u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(predicted), 1u, 16u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(measured), 0u, 16u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)((predicted > 0.0) ? (measured / predicted) : 0.0), 5u, 10u,
                        EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(score), 2u, 10u, EMBED_TRUE);
        mmgr_line_put(platform_line_out(), "\n");
    }
    mmgr_line_put(platform_line_out(),
                  "\n  The tail does fall to zero, and that is arithmetic instead of a finding.\n");
    mmgr_line_put(platform_line_out(),
                  "  What would be a finding is a ratio away from one, meaning the arms are not\n");
    mmgr_line_put(platform_line_out(), "  independent and the product rule does not hold.\n");

    // --- Pairwise independence --------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  2. Are the arms independent of each other?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Agreement between each pair of salt responses. Independent arms agree half\n");
    mmgr_line_put(platform_line_out(), "  the time. Standard error is ");
    mmgr_line_exponent(platform_line_out(), (double)(0.5 / arith_root(samples)), 2u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), ".\n");

    double worst_pair = 0.0;
    unsigned worst_left = 0u;
    unsigned worst_right = 0u;

    for (unsigned left = 0u; left < SALT_COUNT; left += 1u)
    {
        for (unsigned right = left + 1u; right < SALT_COUNT; right += 1u)
        {
            const double agreement = (double)combined.pair_agree[(left * SALT_COUNT) + right] / samples;
            const double score = (agreement - 0.5) / (0.5 / arith_root(samples));

            if (arith_abs(score) > arith_abs(worst_pair))
            {
                worst_pair = score;
                worst_left = left;
                worst_right = right;
            }
        }
    }
    mmgr_line_put(platform_line_out(), "\n  largest departure: salts ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(worst_left), 1u);
    mmgr_line_put(platform_line_out(), " and ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(worst_right), 1u);
    mmgr_line_put(platform_line_out(), " at ");
    mmgr_line_fixed(platform_line_out(), (double)(worst_pair), 2u, 0u, EMBED_TRUE);
    mmgr_line_put(platform_line_out(), " sigma\n");
    mmgr_line_put(platform_line_out(), "  pairs tested     : ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)((SALT_COUNT * (SALT_COUNT - 1u)) / 2u), 1u);
    mmgr_line_put(platform_line_out(), ", so the expected worst by chance is near ");
    mmgr_line_fixed(platform_line_out(),
                    (double)(arith_root(2.0 * arith_log((double)((SALT_COUNT * (SALT_COUNT - 1u)) / 2u)))), 1u, 0u,
                    EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " sigma\n");
    mmgr_line_put(platform_line_out(), "  verdict          : ");
    mmgr_line_put(platform_line_out(),
                  (arith_abs(worst_pair) < 5.0) ? "arms are independent" : "ARMS ARE COUPLED, worth investigating");
    mmgr_line_put(platform_line_out(), "\n");

    // --- Joint occupancy --------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  3. Joint occupancy of the response pattern\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "\n  All ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(JOINT_CELLS), 1u);
    mmgr_line_put(platform_line_out(), " response patterns should be equally likely. Chi-square against that.\n");

    const double expected = samples / (double)JOINT_CELLS;
    double chi_square = 0.0;
    for (embed_word cell = 0u; cell < JOINT_CELLS; cell += 1u)
    {
        const double residual = (double)combined.joint[cell] - expected;
        chi_square += (residual * residual) / expected;
    }
    const double degrees = (double)JOINT_CELLS - 1.0;
    const double chi_score = (chi_square - degrees) / arith_root(2.0 * degrees);

    mmgr_line_put(platform_line_out(), "\n  chi-square ");
    mmgr_line_fixed(platform_line_out(), (double)(chi_square), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " on ");
    mmgr_line_fixed(platform_line_out(), (double)(degrees), 0u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " df (expected ");
    mmgr_line_fixed(platform_line_out(), (double)(degrees), 0u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "), z = ");
    mmgr_line_fixed(platform_line_out(), (double)(chi_score), 2u, 0u, EMBED_TRUE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  verdict   : ");
    mmgr_line_put(platform_line_out(), (arith_abs(chi_score) < 5.0) ? "no response pattern is preferred"
                                                                    : "A PATTERN IS PREFERRED, worth investigating");
    mmgr_line_put(platform_line_out(), "\n");

    // --- Does the sieve keep the winners? ---------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  4. The survivor divider. Does it divide the winners too?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  A cascade halves the survivor count per arm, which sections 1 to 3 confirm.\n");
    mmgr_line_put(platform_line_out(), "  The question that decides whether it is worth anything is whether the\n");
    mmgr_line_put(platform_line_out(), "  candidates it keeps are enriched in winners, or merely fewer.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Section 2.2 of anchor-sift.md is the test. An anchor is sound because it is\n");
    mmgr_line_put(platform_line_out(), "  a subconfiguration of the pattern, an occurrence must satisfy it and no\n");
    mmgr_line_put(platform_line_out(),
                  "  occurrence can be lost. A salt response is not a member of that set: it is a\n");
    mmgr_line_put(platform_line_out(),
                  "  property of a difference between two candidates, not a condition the target\n");
    mmgr_line_put(platform_line_out(), "  imposes on one. So the theorem does not cover it, and whether it keeps\n");
    mmgr_line_put(platform_line_out(), "  winners has to be measured.\n");

    // An easy target so winners are common enough to count: 12 leading zero bits, about 1 in 4096.
    const unsigned target_bits = 12u;
    embed_u64 survivors[SALT_COUNT + 1u] = {0u};
    embed_u64 winners[SALT_COUNT + 1u] = {0u};
    const embed_u32 audit = total;

    for (embed_u32 step = 0u; step < audit; step += 1u)
    {
        embed_u32 plain[8];
        digest_for_nonce(step, plain);

        unsigned leading = 0u;
        for (unsigned rank = 0u; rank < 8u; rank += 1u)
        {
            if (plain[rank] != 0u)
            {
                unsigned bit = 31u;
                while ((bit < 32u) && (((plain[rank] >> bit) & 1u) == 0u))
                {
                    leading += 1u;
                    bit -= 1u;
                }
                break;
            }
            leading += 32u;
        }
        const bool is_winner = (leading >= target_bits);

        unsigned depth = 0u;
        while (depth < SALT_COUNT)
        {
            embed_u32 salted[8];
            digest_for_nonce(step ^ CO_SALTS[depth], salted);
            if ((((plain[0] ^ salted[0]) >> 31) & 1u) != 0u)
            {
                break;
            }
            depth += 1u;
        }
        for (unsigned width = 0u; width <= depth; width += 1u)
        {
            survivors[width] += 1u;
            if (is_winner)
            {
                winners[width] += 1u;
            }
        }
    }

    mmgr_line_put(platform_line_out(), "\n  Target is ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(target_bits), 1u);
    mmgr_line_put(platform_line_out(), " leading zero bits, about one candidate in ");
    mmgr_line_fixed(platform_line_out(), (double)(arith_pow(2.0, (double)target_bits)), 0u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), ".\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "arms", 6u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "survivors", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "winners", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "winner rate", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "enriched", 10u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "------", 6u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), "\n");

    const double base_rate = (survivors[0] > 0u) ? ((double)winners[0] / (double)survivors[0]) : 0.0;

    for (unsigned width = 0u; width <= SALT_COUNT; width += 1u)
    {
        const double rate = (survivors[width] > 0u) ? ((double)winners[width] / (double)survivors[width]) : 0.0;
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(width), 6u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)((unsigned long long)survivors[width]), 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)((unsigned long long)winners[width]), 12u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(rate), 8u, 16u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)((base_rate > 0.0) ? (rate / base_rate) : 0.0), 4u, 10u,
                        EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
    }

    mmgr_line_put(platform_line_out(),
                  "\n  Enrichment near 1.0 at every depth means the cascade threw away winners at\n");
    mmgr_line_put(platform_line_out(),
                  "  exactly the rate it threw away everything else. It is a survivor divider that\n");
    mmgr_line_put(platform_line_out(), "  divides the survivors you want along with the rest, so it costs ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(SALT_COUNT), 1u);
    mmgr_line_put(platform_line_out(), " extra\n");
    mmgr_line_put(platform_line_out(), "  hashes per candidate and buys no concentration.\n");
    mmgr_line_put(platform_line_out(), "\n  Enrichment rising with depth would be the finding: a filter that keeps\n");
    mmgr_line_put(platform_line_out(),
                  "  winners preferentially, which is what a sound anchor does by construction and\n");
    mmgr_line_put(platform_line_out(), "  what a salt response would have to be shown to do by measurement.\n");

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    return 0;
}
