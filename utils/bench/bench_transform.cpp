// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_transform.cpp
 * @brief The state on its two dimensional boundary, and how many rounds it remembers a rotation.
 * @author dstroy0 (Douglas Quigg (dstroy0)) <dquigg123@gmail.com>
 *
 * @note The premise under test is exact and correct in isolation. Lay the chaining value out as
 *       eight words by thirty-two bits, and transform along the bit axis. A cyclic rotation by r is
 *       multiplication by exp(-2 pi i k r / 32). The magnitude spectrum does not move, and the phase
 *       carries r. Phase correlation registers images with the same identity. Thus the
 *       representation does know a rotation.
 * @note This bench measures how far that knowledge travels. SHA-256 alternates three operations
 *       that no one transform diagonalizes at once. Rotation is diagonal in the discrete
 *       Fourier transform over Z32. Exclusive or is diagonal in the Walsh Hadamard transform over
 *       GF(2)^32 and not in the Fourier one. Addition modulo two to the thirty-second is diagonal in
 *       neither, because carries cross bit positions. Rounds interleave all three.
 * @note Every number below is a measurement on the real function at a stated round count, and not an
 *       argument about it. Where the signal dies, the bench reports the round.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "../../src/cu/transpiler/lstar/protocol/table/table_draw.h"
#include "bench_bound.h"
#include "memoria_operor/memoria_operor.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

#include "embed_turnstile.h"
#include "embed_types.h"

namespace
{

int g_checks_run = 0;
int g_checks_failed = 0;

/** @brief Bits along the boundary's fast axis, which is a machine word. */
const unsigned BOUNDARY_WIDTH = 32u;

/** @brief Words along the slow axis of the boundary: the chaining value. */
const unsigned BOUNDARY_HEIGHT = 8u;

/**
 * @brief A complex value as the compiler holds one. It is the type inside the complex of the C++ library, with its
 *        division, its magnitude and its angle.
 */
typedef __complex__ double Complex;

/**
 * @brief Records one check and prints it.
 *
 * @param[in] name   The name of the check.
 * @param[in] passed Whether the check passed.
 * @param[in] detail The observed result, printed on failure.
 */
void check(const char *name, bool passed, const char *detail = "")
{
    g_checks_run += 1;
    if (passed)
    {
        mmgr_line_put(platform_line_out(), "  [PASS] ");
        mmgr_line_put(platform_line_out(), name);
        mmgr_line_put(platform_line_out(), "\n");
    }
    else
    {
        g_checks_failed += 1;
        mmgr_line_put(platform_line_out(), "  [FAIL] ");
        mmgr_line_put(platform_line_out(), name);
        mmgr_line_put(platform_line_out(), "\n");
        if (detail[0] != '\0')
        {
            mmgr_line_put(platform_line_out(), "         ");
            mmgr_line_put(platform_line_out(), detail);
            mmgr_line_put(platform_line_out(), "\n");
        }
    }
}

/**
 * @brief Rotates a word right, matching the kernel's own rotation.
 *
 * @param[in] value    Word to rotate.
 * @param[in] distance How far.
 * @return             The rotated word.
 */
embed_u32 rotate_right(embed_u32 value, unsigned distance)
{
    distance &= 31u;
    return (distance == 0u) ? value : ((value >> distance) | (value << (32u - distance)));
}

/**
 * @brief Projects one word onto the fast axis of the boundary as a bipolar sequence.
 *
 * @param[in]  value    Word to project.
 * @param[out] boundary Thirty-two values, plus or minus one [BORROWS].
 * @note Bipolar, and not zero and one. Thus a flat spectrum has no constant term that drowns the rest.
 */
void project_word(embed_u32 value, double *boundary)
{
    for (unsigned bit = 0u; bit < BOUNDARY_WIDTH; bit += 1u)
    {
        boundary[bit] = (((value >> bit) & 1u) != 0u) ? 1.0 : -1.0;
    }
}

/**
 * @brief Transforms a boundary row along the bit axis.
 *
 * @param[in]  boundary Thirty-two projected values [BORROWS].
 * @param[out] spectrum Thirty-two complex coefficients [BORROWS].
 * @note Naive and exact. Thirty-two points do not need a fast transform. An exact transform cannot
 *       hide a signal in its own approximation.
 */
void transform_row(const double *boundary, Complex *spectrum)
{
    for (unsigned frequency = 0u; frequency < BOUNDARY_WIDTH; frequency += 1u)
    {
        double total_real = 0.0;
        double total_imaginary = 0.0;

        for (unsigned position = 0u; position < BOUNDARY_WIDTH; position += 1u)
        {
            const double angle =
                -2.0 * 3.14159265358979323846 * (double)frequency * (double)position / (double)BOUNDARY_WIDTH;
            total_real += boundary[position] * arith_cos(angle);
            total_imaginary += boundary[position] * arith_sin(angle);
        }
        __real__ spectrum[frequency] = total_real;
        __imag__ spectrum[frequency] = total_imaginary;
    }
}

/**
 * @brief Confirms the premise on an unmixed word: the magnitude holds still and the phase moves.
 *
 * @note This is the control. If rotation did not show up cleanly here, every later measurement
 *       would measure the instrument, and not the function.
 */
void check_rotation_identity()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  0. Control. Does the boundary see a rotation at all?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    double worst_magnitude_drift = 0.0;
    double worst_phase_error = 0.0;

    for (unsigned trial = 0u; trial < 256u; trial += 1u)
    {
        const embed_u32 value = table_draw_next(&generator);
        const unsigned shift = 1u + (table_draw_next(&generator) % 31u);
        const embed_u32 rotated = rotate_right(value, shift);

        double plain_boundary[BOUNDARY_WIDTH];
        double rotated_boundary[BOUNDARY_WIDTH];
        Complex plain_spectrum[BOUNDARY_WIDTH];
        Complex rotated_spectrum[BOUNDARY_WIDTH];

        project_word(value, plain_boundary);
        project_word(rotated, rotated_boundary);
        transform_row(plain_boundary, plain_spectrum);
        transform_row(rotated_boundary, rotated_spectrum);

        for (unsigned frequency = 1u; frequency < BOUNDARY_WIDTH; frequency += 1u)
        {
            const double drift =
                arith_abs(__builtin_cabs(plain_spectrum[frequency]) - __builtin_cabs(rotated_spectrum[frequency]));
            worst_magnitude_drift = bench_max(worst_magnitude_drift, drift);

            if (__builtin_cabs(plain_spectrum[frequency]) > 1e-6)
            {
                // A right rotation by s advances the phase by +2 pi k s / 32.
                const Complex ratio = rotated_spectrum[frequency] / plain_spectrum[frequency];
                const double predicted =
                    2.0 * 3.14159265358979323846 * (double)frequency * (double)shift / (double)BOUNDARY_WIDTH;
                double error = __builtin_carg(ratio) - predicted;

                while (error > 3.14159265358979323846)
                {
                    error -= 2.0 * 3.14159265358979323846;
                }
                while (error < -3.14159265358979323846)
                {
                    error += 2.0 * 3.14159265358979323846;
                }
                worst_phase_error = bench_max(worst_phase_error, arith_abs(error));
            }
        }
    }

    mmgr_line_put(platform_line_out(), "\n  Over 256 random words and random rotations:\n");
    mmgr_line_put(platform_line_out(), "    largest magnitude drift : ");
    mmgr_line_exponent(platform_line_out(), (double)(worst_magnitude_drift), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "  (identity predicts 0)\n");
    mmgr_line_put(platform_line_out(), "    largest phase error     : ");
    mmgr_line_exponent(platform_line_out(), (double)(worst_phase_error), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " rad  (identity predicts 0)\n");
    check("magnitude spectrum is rotation invariant", worst_magnitude_drift < 1e-9);
    check("phase advances exactly as 2*pi*k*r/32", worst_phase_error < 1e-9);
    mmgr_line_put(platform_line_out(), "\n  So the representation does know when it was rotated. It reads r off the\n");
    mmgr_line_put(platform_line_out(),
                  "  phase to machine precision, and the magnitude never moves. Everything after\n");
    mmgr_line_put(platform_line_out(), "  this asks how many rounds that survives.\n");
}

/**
 * @brief Recovers a rotation from two boundaries by circular cross correlation.
 *
 * @param[in] left  First word.
 * @param[in] right Second word.
 * @return          The shift whose alignment scores highest.
 * @note Cross correlation is the inverse transform of one spectrum times the conjugate of the
 *       other. Thus this is the phase reading of the premise, computed in the cheapest domain. The
 *       convolution theorem makes the two identical.
 */
unsigned recover_rotation(embed_u32 left, embed_u32 right)
{
    double left_boundary[BOUNDARY_WIDTH];
    double right_boundary[BOUNDARY_WIDTH];

    project_word(left, left_boundary);
    project_word(right, right_boundary);

    unsigned best_shift = 0u;
    double best_score = -1e300;

    // The word right equals left rotated right by s. Thus right[i] == left[(i + s) mod 32]. The
    // correlation that peaks at s is therefore right against left displaced, and not left against
    // right. The other order peaks at 32 - s, and never matches the shift to find.
    for (unsigned shift = 0u; shift < BOUNDARY_WIDTH; shift += 1u)
    {
        double score = 0.0;

        for (unsigned position = 0u; position < BOUNDARY_WIDTH; position += 1u)
        {
            score += right_boundary[position] * left_boundary[(position + shift) % BOUNDARY_WIDTH];
        }
        if (score > best_score)
        {
            best_score = score;
            best_shift = shift;
        }
    }
    return best_shift;
}

/**
 * @brief Builds a header tail block around one nonce.
 *
 * @param[out] block Sixteen words [BORROWS].
 * @param[in]  nonce The nonce to carry.
 */
void fill_tail_block(embed_u32 *block, embed_u32 nonce)
{
    block[0] = 0xc7f5d74du;
    block[1] = 0xf2b9441au;
    block[2] = 0x42a14695u;
    block[3] = nonce;
    block[4] = 0x80000000u;
    for (unsigned slot = 5u; slot < 15u; slot += 1u)
    {
        block[slot] = 0u;
    }
    block[15] = 0x00000280u;
}

/**
 * @brief Asks how many rounds a rotation in the input remains readable in the output.
 */
void measure_rotation_memory()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  1. How many rounds does it remember the rotation?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Two chaining values differing by a rotation of one word, same message block.\n");
    mmgr_line_put(platform_line_out(), "  Run both through r rounds, then read the rotation back off the boundary.\n");
    mmgr_line_put(platform_line_out(),
                  "  Chance is 1/32 = 3.1%. Round zero must read 100% by construction, which is\n");
    mmgr_line_put(platform_line_out(), "  what makes this a decay curve instead of an assertion.\n");
    mmgr_line_put(platform_line_out(), "\n  The rotation is applied to the chaining value and not to the nonce. The\n");
    mmgr_line_put(platform_line_out(),
                  "  nonce sits at schedule word three and does not enter until round three, so\n");
    mmgr_line_put(platform_line_out(), "  rotating it would report zero recovery for the first three rounds through\n");
    mmgr_line_put(platform_line_out(), "  absence instead of through diffusion, and read as a decay that never was.\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "rounds", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "recovered", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "vs chance", 12u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), "\n");

    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    const unsigned trials = 4096u;
    unsigned last_informative_round = 0u;
    bool ever_informative = false;

    const unsigned listed_rounds[] = {0u, 1u, 2u, 3u, 4u, 5u, 6u, 8u, 10u, 12u, 16u, 20u, 24u, 32u, 48u, 64u};
    for (unsigned rounds : listed_rounds)
    {
        unsigned recovered = 0u;

        for (unsigned trial = 0u; trial < trials; trial += 1u)
        {
            const unsigned shift = 1u + (table_draw_next(&generator) % 31u);

            embed_u32 block[SHA256_BLOCK_WORDS];
            fill_tail_block(block, table_draw_next(&generator));

            Sha256State plain_state;
            Sha256State rotated_state;
            for (unsigned slot = 0u; slot < BOUNDARY_HEIGHT; slot += 1u)
            {
                const embed_u32 word = table_draw_next(&generator);
                plain_state.word[slot] = word;
                rotated_state.word[slot] = word;
            }
            rotated_state.word[0] = rotate_right(plain_state.word[0], shift);

            sha256_block_compress_partial(&plain_state, block, rounds);
            sha256_block_compress_partial(&rotated_state, block, rounds);

            // Read the shift off the word where the rotation entered: the most favorable place for
            // it to still be visible.
            if (recover_rotation(plain_state.word[0], rotated_state.word[0]) == shift)
            {
                recovered += 1u;
            }
        }

        const double rate = (double)recovered / (double)trials;
        const double chance = 1.0 / (double)BOUNDARY_WIDTH;
        const double standard_error = arith_root(chance * (1.0 - chance) / (double)trials);
        const double score = (rate - chance) / standard_error;

        if (score > 5.0)
        {
            last_informative_round = rounds;
            ever_informative = true;
        }
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(rounds), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(rate * 100.0), 2u, 13u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "% ");
        mmgr_line_fixed(platform_line_out(), (double)(score), 1u, 11u, EMBED_TRUE);
        mmgr_line_put(platform_line_out(), " sigma\n");
    }

    if (ever_informative)
    {
        mmgr_line_put(platform_line_out(), "\n  Last round still above chance: ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(last_informative_round), 1u);
        mmgr_line_put(platform_line_out(), ".\n");
    }
    else
    {
        mmgr_line_put(platform_line_out(), "\n  Never above chance, which would mean the control itself is broken.\n");
    }
    mmgr_line_put(platform_line_out(), "  SHA-256 runs 64 rounds and Bitcoin runs it twice, a header hash is 128\n");
    mmgr_line_put(platform_line_out(), "  rounds deep. Compare that against the round the signal died at.\n");
}

/**
 * @brief Measures diffusion directly: one flipped input bit against output bits moved.
 */
void measure_avalanche()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  2. Diffusion. When does one flipped bit reach half the state?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "\n  Flip one bit of the nonce, run r rounds, count state bits that moved.\n");
    mmgr_line_put(platform_line_out(), "  A function with nothing left to leak sits at 50% and stays there.\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "rounds", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "bits moved", 14u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), "\n");

    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    const unsigned trials = 2048u;
    unsigned saturation_round = 0u;
    bool saturated = false;

    const unsigned listed_rounds[] = {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 10u, 12u, 14u, 16u, 20u, 24u, 32u, 64u};
    for (unsigned rounds : listed_rounds)
    {
        embed_u64 moved_total = 0u;

        for (unsigned trial = 0u; trial < trials; trial += 1u)
        {
            const embed_u32 nonce = table_draw_next(&generator);
            const unsigned bit = table_draw_next(&generator) % 32u;

            embed_u32 plain_block[SHA256_BLOCK_WORDS];
            embed_u32 flipped_block[SHA256_BLOCK_WORDS];
            fill_tail_block(plain_block, nonce);
            fill_tail_block(flipped_block, nonce ^ (1u << bit));

            Sha256State plain_state;
            Sha256State flipped_state;
            sha256_state_init(&plain_state);
            sha256_state_init(&flipped_state);
            sha256_block_compress_partial(&plain_state, plain_block, rounds);
            sha256_block_compress_partial(&flipped_state, flipped_block, rounds);

            for (unsigned slot = 0u; slot < BOUNDARY_HEIGHT; slot += 1u)
            {
                moved_total += (embed_u64)__builtin_popcount(plain_state.word[slot] ^ flipped_state.word[slot]);
            }
        }

        const double fraction = (double)moved_total / ((double)trials * 256.0);
        if (!saturated && (fraction > 0.49) && (fraction < 0.51))
        {
            saturation_round = rounds;
            saturated = true;
        }
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(rounds), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(fraction * 100.0), 2u, 13u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "%\n");
    }

    mmgr_line_put(platform_line_out(), "\n  Half the state moves by round ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(saturation_round), 1u);
    mmgr_line_put(platform_line_out(), ", and the header hash runs 128 rounds.\n");
    mmgr_line_put(platform_line_out(), "  Past saturation the output carries no readable trace of which bit moved.\n");
}

/**
 * @brief Measures how flat the boundary spectrum is, round by round.
 */
void measure_spectral_flatness()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  3. The boundary spectrum. Does any frequency stand up?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Mean power per frequency across the 8 by 32 boundary. A structured state\n");
    mmgr_line_put(platform_line_out(), "  concentrates power in a few bins. Flat spectral flatness is 1.0.\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "rounds", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "spectral flatness", 18u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "peak / mean", 14u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------------", 18u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), "\n");

    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    const unsigned trials = 4096u;

    const unsigned listed_rounds[] = {0u, 1u, 2u, 4u, 8u, 16u, 32u, 64u};
    for (unsigned rounds : listed_rounds)
    {
        double power[BOUNDARY_WIDTH];
        for (unsigned frequency = 0u; frequency < BOUNDARY_WIDTH; frequency += 1u)
        {
            power[frequency] = 0.0;
        }

        for (unsigned trial = 0u; trial < trials; trial += 1u)
        {
            embed_u32 block[SHA256_BLOCK_WORDS];
            fill_tail_block(block, table_draw_next(&generator));

            Sha256State state;
            sha256_state_init(&state);
            sha256_block_compress_partial(&state, block, rounds);

            for (unsigned row = 0u; row < BOUNDARY_HEIGHT; row += 1u)
            {
                double boundary[BOUNDARY_WIDTH];
                Complex spectrum[BOUNDARY_WIDTH];

                project_word(state.word[row], boundary);
                transform_row(boundary, spectrum);
                for (unsigned frequency = 0u; frequency < BOUNDARY_WIDTH; frequency += 1u)
                {
                    const double real = __real__ spectrum[frequency];
                    const double imaginary = __imag__ spectrum[frequency];
                    power[frequency] += (real * real) + (imaginary * imaginary);
                }
            }
        }

        // Spectral flatness is the geometric mean over the arithmetic mean, without the constant
        // bin. That bin only reports the bit balance of the state, and not any periodicity.
        double log_sum = 0.0;
        double linear_sum = 0.0;
        double peak = 0.0;
        for (unsigned frequency = 1u; frequency < BOUNDARY_WIDTH; frequency += 1u)
        {
            const double value = power[frequency];
            log_sum += arith_log(bench_max(value, 1e-300));
            linear_sum += value;
            peak = bench_max(peak, value);
        }
        const double count = (double)(BOUNDARY_WIDTH - 1u);
        const double geometric = arith_exp(log_sum / count);
        const double arithmetic = linear_sum / count;
        const double flatness = (arithmetic > 0.0) ? (geometric / arithmetic) : 0.0;

        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(rounds), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(flatness), 6u, 17u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)((arithmetic > 0.0) ? (peak / arithmetic) : 0.0), 4u, 14u,
                        EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
    }

    mmgr_line_put(platform_line_out(),
                  "\n  The nonce enters at word three and the state starts on the fixed initial\n");
    mmgr_line_put(platform_line_out(),
                  "  value, so round zero is highly structured and its flatness is far from one.\n");
    mmgr_line_put(platform_line_out(), "  By the round count a real hash uses there is no bin left standing up.\n");
}

/**
 * @brief Confirms the reduced-round instrument agrees with the real function at full depth.
 */
void check_instrument()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  Instrument check\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    TableDraw generator;
    table_draw_seeded(&generator, 1u);
    bool all_matched = true;

    for (unsigned trial = 0u; trial < 512u; trial += 1u)
    {
        embed_u32 block[SHA256_BLOCK_WORDS];
        for (unsigned slot = 0u; slot < SHA256_BLOCK_WORDS; slot += 1u)
        {
            block[slot] = table_draw_next(&generator);
        }

        Sha256State full;
        Sha256State partial;
        sha256_state_init(&full);
        sha256_state_init(&partial);
        sha256_block_compress(&full, block);
        sha256_block_compress_partial(&partial, block, 64u);

        if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = full.word, .other = partial.word,
                       .bytes = EMBED_SIZEOF(full.word)) != 0)
        {
            all_matched = false;
        }
    }
    check("reduced-round instrument at 64 rounds equals the real compression", all_matched,
          "the instrument has drifted from the function it measures");

    embed_u8 digest[32];
    sha256_hash((const embed_u8 *)"abc", 3u, digest);
    const bool reference_holds =
        (digest[0] == 0xbau) && (digest[1] == 0x78u) && (digest[30] == 0x15u) && (digest[31] == 0xadu);
    check("SHA-256 still matches FIPS 180-4 B.1", reference_holds);
}

} // namespace

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  SHA-256 on its two dimensional boundary\n");
    mmgr_line_put(platform_line_out(), "  Rotation is a phase ramp. How far does the phase travel?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    const auto started = embed_clock_ns();

    check_instrument();
    check_rotation_identity();
    measure_rotation_memory();
    measure_avalanche();
    measure_spectral_flatness();

    const auto finished = embed_clock_ns();

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(g_checks_run));
    mmgr_line_put(platform_line_out(), " checks run, ");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(g_checks_failed));
    mmgr_line_put(platform_line_out(), " failed\n");
    mmgr_line_put(platform_line_out(), "  elapsed ");
    mmgr_line_fixed(platform_line_out(), (double)(((double)(finished - started) / 1.0e9)), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " s\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    return (g_checks_failed == 0) ? 0 : 1;
}
