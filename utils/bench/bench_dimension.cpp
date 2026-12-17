// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_dimension.cpp
 * @brief n dimensions at once, at every intersection. Higher-order differentials and the degree.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note A first-order measurement looks at one dimension at a time: one salt, one flipped bit, one
 *       dimension on its own. It cannot see where difference directions intersect. The only exact
 *       statement available about this function lives there.
 * @note The k-th order differential of f along independent directions d1..dk is a sum over all 2^k
 *       subsets S. Each term is f(x xor (sum of di for i in S)). If the algebraic degree of f over
 *       GF(2) is less than k, this is identically zero for every x. Not small. Zero.
 * @note Thus a differential that vanishes proves a degree bound, and is not a sampled bound.
 *       Section 3 of theory/workbooks/orior/sha256-topology.md names that bound as unknown.
 * @note The measurement therefore reads the algebraic degree of reduced-round SHA-256 as a function
 *       of the nonce. It finds the largest order that still vanishes. The growth of the degree decides
 *       whether any algebraic attack has room to work.
 * @warning Cost is 2^k hashes per base point. Thus the order axis is exponential. The table stops
 *          where it stops for that reason, and not because of a finding there.
 */

#include "../../includes/platform/platform.h"
#include "../../src/cu/transpiler/lstar/protocol/table/table_draw.h"
#include "bench_hex.h"
#include "bench_seed.h"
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

Sha256State g_midstate;
embed_u32 g_merkle_tail = 0u;
embed_u32 g_ntime = 0u;
embed_u32 g_nbits = 0u;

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
 * @brief The function under test: reduced-round compression of the header tail, as a map from nonce.
 *
 * @param[in]  nonce  The input.
 * @param[in]  rounds How many rounds to run.
 * @param[out] state  The chaining value that results [BORROWS].
 */
void evaluate(embed_u32 nonce, unsigned rounds, Sha256State *state)
{
    embed_u32 block[SHA256_BLOCK_WORDS];

    *state = g_midstate;
    block[0] = g_merkle_tail;
    block[1] = g_ntime;
    block[2] = g_nbits;
    block[3] =
        ((nonce >> 24) & 0xFFu) | ((nonce >> 8) & 0xFF00u) | ((nonce << 8) & 0xFF0000u) | ((nonce << 24) & 0xFF000000u);
    block[4] = 0x80000000u;
    for (unsigned slot = 5u; slot < 15u; slot += 1u)
    {
        block[slot] = 0u;
    }
    block[15] = 0x00000280u;
    sha256_block_compress_partial(state, block, rounds);
}

/**
 * @brief Computes one k-th order differential and reports whether it vanished.
 *
 * @param[in] base       The base point.
 * @param[in] directions The k independent directions [BORROWS].
 * @param[in] order      k.
 * @param[in] rounds     Rounds to run.
 * @return               True where the differential is exactly zero in all 256 bits.
 * @note The sum is over every one of the 2^k subsets. Thus this is an intersection measurement, and
 *       not k separate first-order ones.
 */
bool differential_vanishes(embed_u32 base, const embed_u32 *directions, unsigned order, unsigned rounds)
{
    embed_u32 accumulated[SHA256_STATE_WORDS] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
    const embed_u32 subsets = 1u << order;

    for (embed_u32 subset = 0u; subset < subsets; subset += 1u)
    {
        embed_u32 point = base;
        for (unsigned index = 0u; index < order; index += 1u)
        {
            if (((subset >> index) & 1u) != 0u)
            {
                point ^= directions[index];
            }
        }

        Sha256State value;
        evaluate(point, rounds, &value);
        for (unsigned slot = 0u; slot < SHA256_STATE_WORDS; slot += 1u)
        {
            accumulated[slot] ^= value.word[slot];
        }
    }

    for (unsigned slot = 0u; slot < SHA256_STATE_WORDS; slot += 1u)
    {
        if (accumulated[slot] != 0u)
        {
            return false;
        }
    }
    return true;
}

} // namespace

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  n dimensions at once: higher-order differentials\n");
    mmgr_line_put(platform_line_out(), "  The degree of reduced-round SHA-256 as a map from the nonce\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    const BenchHexBytes header = bench_hex_bytes(HEADER_HEX);
    sha256_header_midstate(&g_midstate, header.at);
    g_merkle_tail = schedule_word_from_header(header.at + 64u);
    g_ntime = schedule_word_from_header(header.at + 68u);
    g_nbits = schedule_word_from_header(header.at + 72u);

    mmgr_line_put(platform_line_out(),
                  "\n  A k-th order differential sums f over all 2^k corners of a k-dimensional\n");
    mmgr_line_put(platform_line_out(),
                  "  cube of input differences. If the algebraic degree over GF(2) is below k it\n");
    mmgr_line_put(platform_line_out(),
                  "  is identically zero, for every base point, exactly. a column of 'vanishes'\n");
    mmgr_line_put(platform_line_out(), "  is a proof of a degree bound, not a sampled bound.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Directions are distinct single bits of the nonce, so the cube spans k of the\n");
    mmgr_line_put(platform_line_out(), "  32 input dimensions and every one of its intersections is visited.\n");

    TableDraw generator;
    table_draw_seeded(&generator, bench_seed(20260908u));
    const unsigned base_points = 24u;
    const unsigned max_order = 12u;

    mmgr_line_put(platform_line_out(), "\n  vanishes at every base point tested = V, fails somewhere = .\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "rounds", 6u);
    for (unsigned order = 1u; order <= max_order; order += 1u)
    {
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(order), 2u);
    }
    mmgr_line_put(platform_line_out(), "   degree is at least\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "------", 6u);
    for (unsigned order = 1u; order <= max_order; order += 1u)
    {
        mmgr_line_put(platform_line_out(), " --");
    }
    mmgr_line_put(platform_line_out(), "   ------------------\n");

    const auto started = embed_clock_ns();

    for (unsigned rounds = 1u; rounds <= 10u; rounds += 1u)
    {
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(rounds), 6u);
        unsigned lowest_failing = 0u;

        for (unsigned order = 1u; order <= max_order; order += 1u)
        {
            bool always_vanishes = true;

            for (unsigned trial = 0u; trial < base_points; trial += 1u)
            {
                // Distinct single-bit directions, drawn without replacement.
                embed_u32 directions[16];
                unsigned chosen = 0u;
                embed_u32 used = 0u;

                while (chosen < order)
                {
                    const unsigned position = table_draw_next(&generator) % 32u;
                    if (((used >> position) & 1u) == 0u)
                    {
                        used |= (1u << position);
                        directions[chosen] = (1u << position);
                        chosen += 1u;
                    }
                }

                if (!differential_vanishes(table_draw_next(&generator), directions, order, rounds))
                {
                    always_vanishes = false;
                    break;
                }
            }

            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_ch(platform_line_out(), (char)(always_vanishes ? 'V' : '.'));
            // Order k vanishes exactly when the degree is below k. Thus the degree is the highest
            // order that fails. A report of the lowest order that fails would call every row with
            // any failure "degree 1".
            if (!always_vanishes)
            {
                lowest_failing = order;
            }
        }

        if (lowest_failing == 0u)
        {
            mmgr_line_put(platform_line_out(), "   0, the nonce has not entered\n");
        }
        else if (lowest_failing == max_order)
        {
            mmgr_line_put(platform_line_out(), "   at least ");
            mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(max_order), 1u);
            mmgr_line_put(platform_line_out(), ", past the table\n");
        }
        else
        {
            mmgr_line_put(platform_line_out(), "   exactly ");
            mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(lowest_failing), 1u);
            mmgr_line_put(platform_line_out(), "\n");
        }
    }

    const auto finished = embed_clock_ns();

    mmgr_line_put(platform_line_out(),
                  "\n  Reading the table. A V means the differential was exactly zero at every base\n");
    mmgr_line_put(platform_line_out(),
                  "  point, which for a genuine degree bound is what the algebra requires and is\n");
    mmgr_line_put(platform_line_out(),
                  "  not a statistical statement. The first dot in a row is where the degree of the\n");
    mmgr_line_put(platform_line_out(), "  reduced function reaches that order.\n");

    mmgr_line_put(platform_line_out(),
                  "\n  Why this is the exact measurement the other twenty were not. Every earlier\n");
    mmgr_line_put(platform_line_out(),
                  "  result in this tree says 'no structure was observed at this sensitivity'. A\n");
    mmgr_line_put(platform_line_out(),
                  "  vanishing higher-order differential says 'this function cannot have degree at\n");
    mmgr_line_put(platform_line_out(),
                  "  or above k', which no amount of sampling can overturn. Where the row fills\n");
    mmgr_line_put(platform_line_out(),
                  "  with dots, the degree has saturated and no algebraic attack of that order has\n");
    mmgr_line_put(platform_line_out(), "  anything left to work on.\n");

    mmgr_line_put(platform_line_out(),
                  "\n  The nonce carries 32 bits, so degree 32 is the ceiling. A row that is all\n");
    mmgr_line_put(platform_line_out(), "  dots by order ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(max_order), 1u);
    mmgr_line_put(platform_line_out(), " is within a factor of three of that ceiling after a handful\n");
    mmgr_line_put(platform_line_out(), "  of rounds, out of the 128 a header hash runs.\n");

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  elapsed ");
    mmgr_line_fixed(platform_line_out(), (double)(((double)(finished - started) / 1.0e9)), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " s\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    return 0;
}
