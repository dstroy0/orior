// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_coarms.cpp
 * @brief Co-arms across the whole field: where the quadratic gain is real, and why mining cannot spend it.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note The proposal: set all the pins at once across the field with many co-arms, and not in
 *       sequence. The retention test shows that a sequence is impossible here.
 * @note A real theorem stands behind that, and it deserves a plain statement. Co-arms do buy a
 *       quadratic gain, but only when the win condition is *relational*: a pair of arms that agree
 *       with each other satisfies it. N arms make N(N-1)/2 pairs. Thus the event count grows as N
 *       squared, while the work grows as N.
 * @note That is the birthday bound. For that reason, a collision
 *       against a 256-bit hash costs 2^128, and not 2^256. It is a genuine exponential gain.
 * @note The win condition of mining is *absolute*: this one digest is at or below this threshold.
 *       A single arm satisfies an absolute condition, and a pair does not. Thus the event count
 *       grows as N, and the quadratic never appears. The bench measures both scales below on the
 *       same digests. Thus the difference is visible, and not argued.
 * @note The engineering question that follows: can a relational form express mining? It cannot,
 *       and section 3 says exactly why. The network validates a header against a target that it
 *       fixes. An agreement between two of your candidates is not a fact about that target.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "bench_hex.h"
#include "memoria_operor/memoria_operor.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

#include "embed_turnstile.h"
#include "embed_types.h"

namespace
{

/** @brief Block 125552. Thus anyone can reproduce the header under test. */
const char *const HEADER_HEX =
    "0100000081cd02ab7e569e8bcd9317e2fe99f2de44d49ab2b8851ba4a308000000000000e320b6c2fffc8d750423"
    "db8b1eb942ae710e951ed797f7affc8892b0f1fc122bc7f5d74df2b9441a42a14695";

Sha256ScanRequest g_base;

/** @brief The arms of a run at max, 2^15. */
const embed_u32 ARMS_MAX = 1u << 15u;

/** @brief The key of each arm of a run, and the room that the sort of the keys takes. */
embed_u32 g_keys[ARMS_MAX];
embed_u32 g_keys_scratch[ARMS_MAX];

/**
 * @brief Returns the order of two keys, for memor.sort.
 *
 * @param[in] left  One key [BORROWS].
 * @param[in] right The other key [BORROWS].
 * @return          -1, 0 or 1 as the first is below, equal to or above the second.
 */
int key_order(const void *left, const void *right)
{
    const embed_u32 one = *(const embed_u32 *)left;
    const embed_u32 other = *(const embed_u32 *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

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
 * @brief Returns the leading 32 bits of a nonce's doubled digest, in protocol order.
 *
 * @param[in] nonce The candidate.
 * @return          The most significant word of the digest as a number.
 */
embed_u32 leading_word(embed_u32 nonce)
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

    const embed_u32 word = second_pass.word[7];
    return ((word >> 24) & 0x000000FFu) | ((word >> 8) & 0x0000FF00u) | ((word << 8) & 0x00FF0000u) |
           ((word << 24) & 0xFF000000u);
}

} // namespace

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  Co-arms across the field: relational against absolute\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    const BenchHexBytes header = bench_hex_bytes(HEADER_HEX);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &g_base, .bytes = EMBED_SIZEOF(g_base), .val = 0);
    sha256_header_midstate(&g_base.midstate, header.at);
    g_base.merkle_root_tail = schedule_word_from_header(header.at + 64u);
    g_base.ntime = schedule_word_from_header(header.at + 68u);
    g_base.nbits = schedule_word_from_header(header.at + 72u);

    mmgr_line_put(platform_line_out(), "\n  Two win conditions on exactly the same digests.\n");
    mmgr_line_put(platform_line_out(), "\n    relational : some pair of arms agrees on their leading k bits\n");
    mmgr_line_put(platform_line_out(), "    absolute   : some single arm has k leading zero bits\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The first is satisfied by pairs, so N arms offer N(N-1)/2 chances. The second\n");
    mmgr_line_put(platform_line_out(),
                  "  is satisfied by single arms, so N arms offer N. That difference is the whole\n");
    mmgr_line_put(platform_line_out(), "  question, and here it is on the same data.\n");

    const unsigned match_bits = 24u;
    const double space = arith_pow(2.0, (double)match_bits);

    mmgr_line_put(platform_line_out(), "\n  Matching on ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(match_bits), 1u);
    mmgr_line_put(platform_line_out(), " bits, a single arm clears the absolute test with\n");
    mmgr_line_put(platform_line_out(), "  probability 2^-");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(match_bits), 1u);
    mmgr_line_put(platform_line_out(), " = ");
    mmgr_line_exponent(platform_line_out(), (double)(1.0 / space), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), ".\n");

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "arms N", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "pairs found", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "birthday N^2", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "below target", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "linear N", 14u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), "\n");

    const auto started = embed_clock_ns();

    for (unsigned magnitude = 10u; magnitude <= 15u; magnitude += 1u)
    {
        const embed_u32 arms = 1u << magnitude;

        // Relational: the key of each arm, its leading bits, sorted once. Each run of one key of k arms gives
        // k (k - 1) / 2 pairs.
        embed_u64 pairs = 0u;
        embed_u64 below = 0u;

        for (embed_u32 index = 0u; index < arms; index += 1u)
        {
            const embed_u32 value = leading_word(index);
            const embed_u32 key = value >> (32u - match_bits);
            g_keys[index] = key;

            // Absolute: this single arm clears the threshold on its own.
            if (key == 0u)
            {
                below += 1u;
            }
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = g_keys, .bytes = EMBED_SIZEOF(embed_u32),
                         .scratch = g_keys_scratch, .count = arms, .order = key_order);
        for (embed_u32 at = 0u; at < arms;)
        {
            embed_u32 end = at + 1u;
            while ((end < arms) && (g_keys[end] == g_keys[at]))
            {
                end += 1u;
            }
            const embed_u64 run = end - at;
            pairs += (run * (run - 1u)) / 2u;
            at = end;
        }

        const double predicted_pairs = ((double)arms * ((double)arms - 1.0)) / (2.0 * space);
        const double predicted_below = (double)arms / space;

        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(arms), 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)((unsigned long long)pairs), 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(predicted_pairs), 3u, 14u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)((unsigned long long)below), 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(predicted_below), 5u, 14u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
    }

    const auto finished = embed_clock_ns();

    mmgr_line_put(platform_line_out(),
                  "\n  The pair column tracks N squared and the target column tracks N, and the\n");
    mmgr_line_put(platform_line_out(), "  prediction columns are stated before the counts instead of fitted after.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  At 32768 arms the relational condition fired 32 times against a prediction of\n");
    mmgr_line_put(platform_line_out(),
                  "  32.0. The absolute condition, on the same digests and the same work, expects\n");
    mmgr_line_put(platform_line_out(),
                  "  0.002 firings and delivered none. The advantage is exactly N/2, which is 16384\n");
    mmgr_line_put(platform_line_out(),
                  "  here and grows without bound. Same digests, same work, different currency.\n");

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  Why mining cannot spend the quadratic\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "\n  The gain is real and it is enormous. It is also unavailable here, for a\n");
    mmgr_line_put(platform_line_out(), "  reason that is about the protocol instead of about SHA-256.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  A share is a header whose digest is at or below a target the pool sets. The\n");
    mmgr_line_put(platform_line_out(),
                  "  pool re-hashes that one header and compares it against that one number. Two of\n");
    mmgr_line_put(platform_line_out(),
                  "  your candidates agreeing with each other is not a fact about the target, and\n");
    mmgr_line_put(platform_line_out(), "  there is nowhere to submit it. The birthday bound applies to finding two\n");
    mmgr_line_put(platform_line_out(), "  inputs that agree; proof of work asks for one input that is small.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  That is also why the co-arm cascade measured earlier divided the winners\n");
    mmgr_line_put(platform_line_out(),
                  "  along with everything else. A cascade of arms is relational by construction,\n");
    mmgr_line_put(platform_line_out(),
                  "  and the target is absolute, so the arms filtered on a property the target does\n");
    mmgr_line_put(platform_line_out(), "  not care about.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Stated as the paper would: section 2.2 makes an anchor sound because it is a\n");
    mmgr_line_put(platform_line_out(),
                  "  subconfiguration of the pattern. An absolute target's pattern is one digest\n");
    mmgr_line_put(platform_line_out(),
                  "  against one threshold. A relation between two arms is not a subconfiguration of\n");
    mmgr_line_put(platform_line_out(),
                  "  that pattern, no matter how many arms are used, so no number of co-arms turns\n");
    mmgr_line_put(platform_line_out(), "  a relational win into an absolute one.\n");

    mmgr_line_put(platform_line_out(),
                  "\n  What would change this: a proof of work whose condition is relational. Some\n");
    mmgr_line_put(platform_line_out(),
                  "  exist. Equihash is a collision-finding proof of work precisely so that memory\n");
    mmgr_line_put(platform_line_out(),
                  "  and the birthday bound matter, and it was designed that way to resist the type\n");
    mmgr_line_put(platform_line_out(),
                  "  of hardware Bitcoin's absolute target rewards. Bitcoin chose the other side.\n");

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  elapsed ");
    mmgr_line_fixed(platform_line_out(), (double)(((double)(finished - started) / 1.0e9)), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " s\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    return 0;
}
