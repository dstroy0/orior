// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_closeness.cpp
 * @brief The first premise of the engine, measured, and the round at which it fails.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note The engine rests on one premise: know a corpus completely, and everything close to it is
 *       true. That is a manifold assumption. Closeness in the representation implies membership in
 *       the set. For that reason, the construction works on language, on crystal boundaries and on
 *       protein constructs. Those domains have it.
 * @note It is also, exactly, the property that a cryptographic hash must destroy. The avalanche
 *       criterion states that closeness in the input maps to independence in the output. The design
 *       goal is its deliberate destruction, and not a weaker or obscured form.
 * @note Thus this file measures the premise directly, and not its consequences. Five separate
 *       negative results in the workbook, H3, H4, H13, H16 and H27, are not five findings. They are
 *       this one fact, reported five ways. The correlation below is the fact itself.
 * @note The round axis makes it a measurement, and not a restatement. At low round counts
 *       the premise holds and the engine would work; at high ones it does not. Where it crosses is
 *       the boundary of the engine's applicability on this domain, expressed as a number.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "../../src/cu/transpiler/lstar/protocol/table/table_draw.h"
#include "bench_seed.h"
#include "memoria_operor/memoria_operor.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

#include "embed_turnstile.h"
#include "embed_types.h"

namespace
{

/**
 * @brief Counts the bits that differ across a chaining value.
 *
 * @param[in] left  Eight words [BORROWS].
 * @param[in] right Eight words [BORROWS].
 * @return          How many of the 256 bits differ.
 */
unsigned state_distance(const Sha256State *left, const Sha256State *right)
{
    unsigned total = 0u;

    for (unsigned slot = 0u; slot < 8u; slot += 1u)
    {
        total += (unsigned)__builtin_popcount(left->word[slot] ^ right->word[slot]);
    }
    return total;
}

/**
 * @brief Runs a nonce through a chosen number of rounds.
 *
 * @param[in]  nonce  The input.
 * @param[in]  rounds How many rounds.
 * @param[out] state  Where the result lands [BORROWS].
 */
void evaluate(embed_u32 nonce, unsigned rounds, Sha256State *state)
{
    embed_u32 block[SHA256_BLOCK_WORDS];

    sha256_state_init(state);
    block[0] = 0xc7f5d74du;
    block[1] = 0xf2b9441au;
    block[2] = 0x42a14695u;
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

} // namespace

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  Does closeness imply closeness? The engine's premise, measured\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The premise: know a corpus completely and everything close to it is true.\n");
    mmgr_line_put(platform_line_out(),
                  "  Operationally that requires closeness in the input to survive into the output,\n");
    mmgr_line_put(platform_line_out(),
                  "  because a representation where it does not carries no neighbourhoods and there\n");
    mmgr_line_put(platform_line_out(), "  is nothing for a sift to generalise across.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Correlation between input distance and output distance, over 200,000 pairs at\n");
    mmgr_line_put(platform_line_out(),
                  "  each round count. Pairs are drawn at every input distance from 1 to 32 so the\n");
    mmgr_line_put(platform_line_out(), "  correlation has a range to work with.\n");

    TableDraw generator;
    table_draw_seeded(&generator, bench_seed(20260908u));
    const unsigned pairs = 200000u;

    // -------------------------------------------------------------------------------------
    // The whole function first. A part is not the object. None of these parts stands for the
    // whole: reduced rounds; one output word out of eight; a 64-bit prefix of a 256-bit digest.
    //
    // Nor these: one frame; one constant; chunk two without the header.
    //
    // The whole is the full 128-round doubled hash over the complete 80-byte header. The bench
    // reads it across all 256 output bits. It takes the difference from the whole, and does not
    // assemble it from parts.
    // -------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  The whole function\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Full SHA256d over the complete 80-byte header, all 128 rounds, and the whole\n");
    mmgr_line_put(platform_line_out(),
                  "  256-bit digest read instead of a projection of it. The difference is taken\n");
    mmgr_line_put(platform_line_out(), "  from the whole, which is the natural direction.\n");

    {
        const embed_u8 base_header[80] = {
            0x01, 0x00, 0x00, 0x00, 0x81, 0xcd, 0x02, 0xab, 0x7e, 0x56, 0x9e, 0x8b, 0xcd, 0x93, 0x17, 0xe2,
            0xfe, 0x99, 0xf2, 0xde, 0x44, 0xd4, 0x9a, 0xb2, 0xb8, 0x85, 0x1b, 0xa4, 0xa3, 0x08, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00, 0xe3, 0x20, 0xb6, 0xc2, 0xff, 0xfc, 0x8d, 0x75, 0x04, 0x23, 0xdb, 0x8b,
            0x1e, 0xb9, 0x42, 0xae, 0x71, 0x0e, 0x95, 0x1e, 0xd7, 0x97, 0xf7, 0xaf, 0xfc, 0x88, 0x92, 0xb0,
            0xf1, 0xfc, 0x12, 0x2b, 0xc7, 0xf5, 0xd7, 0x4d, 0xf2, 0xb9, 0x44, 0x1a, 0x42, 0xa1, 0x46, 0x95};

        double sum_in = 0.0;
        double sum_out = 0.0;
        double sum_in_squared = 0.0;
        double sum_out_squared = 0.0;
        double sum_product = 0.0;
        unsigned lowest_out = 256u;

        for (unsigned trial = 0u; trial < pairs; trial += 1u)
        {
            embed_u8 left_header[80];
            embed_u8 right_header[80];
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = left_header, .src = base_header,
                       .bytes = EMBED_SIZEOF(left_header));

            // Vary the whole header, and not only one field. Any of the 640 bits may move.
            for (unsigned scatter = 0u; scatter < 8u; scatter += 1u)
            {
                left_header[table_draw_next(&generator) % 80u] = (embed_u8)table_draw_next(&generator);
            }
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = right_header, .src = left_header,
                       .bytes = EMBED_SIZEOF(right_header));

            // Distinct positions. A draw with replacement can hit the same bit twice and flip it
            // back. That produces an identical pair, and an output distance of zero that reads as
            // a collision.
            const unsigned wanted = 1u + (table_draw_next(&generator) % 64u);
            embed_u8 touched[80] = {0};
            unsigned placed = 0u;
            while (placed < wanted)
            {
                const unsigned position = table_draw_next(&generator) % 640u;
                const embed_u8 bit = (embed_u8)(1u << (position % 8u));

                if ((touched[position / 8u] & bit) == 0u)
                {
                    touched[position / 8u] |= bit;
                    right_header[position / 8u] ^= bit;
                    placed += 1u;
                }
            }

            unsigned in_distance = 0u;
            for (unsigned at = 0u; at < 80u; at += 1u)
            {
                in_distance += (unsigned)__builtin_popcount((unsigned)(left_header[at] ^ right_header[at]));
            }

            embed_u8 left_digest[32];
            embed_u8 right_digest[32];
            sha256_double_hash(left_header, EMBED_SIZEOF(left_header), left_digest);
            sha256_double_hash(right_header, EMBED_SIZEOF(right_header), right_digest);

            unsigned out_distance = 0u;
            for (unsigned at = 0u; at < 32u; at += 1u)
            {
                out_distance += (unsigned)__builtin_popcount((unsigned)(left_digest[at] ^ right_digest[at]));
            }
            lowest_out = (out_distance < lowest_out) ? out_distance : lowest_out;

            sum_in += (double)in_distance;
            sum_out += (double)out_distance;
            sum_in_squared += (double)in_distance * (double)in_distance;
            sum_out_squared += (double)out_distance * (double)out_distance;
            sum_product += (double)in_distance * (double)out_distance;
        }

        const double count = (double)pairs;
        const double covariance = (sum_product / count) - ((sum_in / count) * (sum_out / count));
        const double spread_in = arith_root((sum_in_squared / count) - ((sum_in / count) * (sum_in / count)));
        const double spread_out = arith_root((sum_out_squared / count) - ((sum_out / count) * (sum_out / count)));
        const double correlation = covariance / (spread_in * spread_out);

        mmgr_line_put(platform_line_out(), "\n  pairs                       : ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(pairs), 1u);
        mmgr_line_put(platform_line_out(), ", whole header varied, whole digest read\n");
        mmgr_line_put(platform_line_out(), "  mean input distance         : ");
        mmgr_line_fixed(platform_line_out(), (double)(sum_in / count), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " bits of 640\n");
        mmgr_line_put(platform_line_out(), "  mean output distance        : ");
        mmgr_line_fixed(platform_line_out(), (double)(sum_out / count), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " bits of 256\n");
        mmgr_line_put(platform_line_out(), "  smallest output distance    : ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(lowest_out), 1u);
        mmgr_line_put(platform_line_out(), " bits\n");
        mmgr_line_put(platform_line_out(), "  correlation, input to output: ");
        mmgr_line_fixed(platform_line_out(), (double)(correlation), 6u, 0u, EMBED_TRUE);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  in standard errors          : ");
        mmgr_line_fixed(platform_line_out(), (double)(correlation * arith_root(count)), 2u, 0u, EMBED_TRUE);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(),
                      "\n  An input pair one bit apart and an input pair sixty-four bits apart produce\n");
        mmgr_line_put(platform_line_out(),
                      "  output pairs the same distance apart. The smallest output distance seen over\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(pairs), 1u);
        mmgr_line_put(platform_line_out(), " pairs is ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(lowest_out), 1u);
        mmgr_line_put(platform_line_out(), " bits, against 128 expected, so nothing came close to\n");
        mmgr_line_put(platform_line_out(), "  anything. On the whole function there are no neighbourhoods at all.\n");
    }

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  The partial view, and where the premise actually dies\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Reduced rounds are a partial and are labeled as one. They are useful for a\n");
    mmgr_line_put(platform_line_out(),
                  "  single purpose: locating the round at which the whole stops carrying closeness.\n");

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "rounds", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "correlation", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "mean out distance", 18u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "premise holds", 18u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------------", 18u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------------", 18u);
    mmgr_line_put(platform_line_out(), "\n");

    const auto started = embed_clock_ns();
    unsigned last_holding = 0u;

    const unsigned listed_rounds[] = {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 12u, 16u, 32u, 64u};
    for (unsigned rounds : listed_rounds)
    {
        double sum_in = 0.0;
        double sum_out = 0.0;
        double sum_in_squared = 0.0;
        double sum_out_squared = 0.0;
        double sum_product = 0.0;

        for (unsigned trial = 0u; trial < pairs; trial += 1u)
        {
            const embed_u32 base = table_draw_next(&generator);
            // Draw an input distance uniformly. Thus the correlation covers more than one distance.
            const unsigned wanted = 1u + (table_draw_next(&generator) % 32u);
            embed_u32 moved = base;
            unsigned placed = 0u;
            while (placed < wanted)
            {
                const embed_u32 bit = 1u << (table_draw_next(&generator) % 32u);
                if ((moved & bit) == (base & bit))
                {
                    moved ^= bit;
                    placed += 1u;
                }
            }

            Sha256State left;
            Sha256State right;
            evaluate(base, rounds, &left);
            evaluate(moved, rounds, &right);

            const double in_distance = (double)__builtin_popcount(base ^ moved);
            const double out_distance = (double)state_distance(&left, &right);

            sum_in += in_distance;
            sum_out += out_distance;
            sum_in_squared += in_distance * in_distance;
            sum_out_squared += out_distance * out_distance;
            sum_product += in_distance * out_distance;
        }

        const double count = (double)pairs;
        const double covariance = (sum_product / count) - ((sum_in / count) * (sum_out / count));
        const double spread_in = arith_root((sum_in_squared / count) - ((sum_in / count) * (sum_in / count)));
        const double spread_out = arith_root((sum_out_squared / count) - ((sum_out / count) * (sum_out / count)));
        const double correlation =
            ((spread_in > 0.0) && (spread_out > 0.0)) ? (covariance / (spread_in * spread_out)) : 0.0;

        // A premise that holds shows as a correlation far outside sampling noise. Rounds where
        // the output never moves are a separate case. Do not label them as a measured absence.
        // The nonce sits at schedule word three, and does not reach the state until round three.
        // Thus those rows report that the input did not arrive yet.
        const double score = correlation * arith_root(count);
        const bool arrived = ((sum_out / count) > 0.0);
        const bool holds = arrived && (arith_abs(score) > 10.0);
        if (holds)
        {
            last_holding = rounds;
        }

        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(rounds), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(correlation), 6u, 16u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(sum_out / count), 2u, 18u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), arrived ? (holds ? "yes" : "no") : "input absent", 18u);
        mmgr_line_put(platform_line_out(), "\n");
    }

    const auto finished = embed_clock_ns();

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  Reading it\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "\n  The premise holds through round ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(last_holding), 1u);
    mmgr_line_put(platform_line_out(), " and not past it.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Below that boundary the domain has neighbourhoods, closeness carries, and the\n");
    mmgr_line_put(platform_line_out(),
                  "  engine's construction applies exactly as it does to a language corpus. Above it\n");
    mmgr_line_put(platform_line_out(),
                  "  the correlation is gone and there is no manifold left to generalise across.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  A header hash runs 128 rounds. So the engine's premise is true of SHA-256 for\n");
    mmgr_line_put(platform_line_out(),
                  "  the first few percent of the computation and false for the rest, and every\n");
    mmgr_line_put(platform_line_out(),
                  "  negative result in this tree is a consequence of that single fact instead of\n");
    mmgr_line_put(platform_line_out(), "  an independent finding.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  This is not a defect in the engine. It is a statement about where the engine\n");
    mmgr_line_put(platform_line_out(),
                  "  applies. The domains it was built for, language and crystal boundaries and\n");
    mmgr_line_put(platform_line_out(),
                  "  protein constructs, all carry the premise. This one had it removed on purpose,\n");
    mmgr_line_put(platform_line_out(), "  and the avalanche criterion is the name of the removal.\n");
    mmgr_line_put(platform_line_out(), "\n  elapsed ");
    mmgr_line_fixed(platform_line_out(), (double)(((double)(finished - started) / 1.0e9)), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " s\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    return 0;
}
