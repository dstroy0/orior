// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../includes/base/exact_types/integers/arm.h"
#include "../../includes/platform/platform.h"
#include "embed_types.h"
#if defined(ORIOR_EXACT_HAVE_CUDA) && ORIOR_EXACT_HAVE_CUDA
#include "../../includes/base/exact_types/integers/arm_cuda.h"
#endif

#include "cellularum_laboro/cellularum_laboro.h"

#define RUN_PLACES 65536u

#define RUN_DEFAULT 4096u

#define RUN_CYCLE 4u

#define PLACES_EXACT ((((unsigned long long)ORIOR_EXACT_BITS - 15ULL) * 30102ULL) / 100000ULL)

#define PLACES ((PLACES_EXACT < 24ULL) ? (embed_u32)PLACES_EXACT : 24u)

#if defined(__cplusplus)
static_assert(PLACES_EXACT >= 2ULL, "the narrowest width must fit the two places a quarter step takes");
#elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
_Static_assert(PLACES_EXACT >= 2ULL, "the narrowest width must fit the two places a quarter step takes");
#else
typedef char bench_exact_arms_places_fit_a_quarter[(PLACES_EXACT >= 2ULL) ? 1 : -1];
#endif

#define LAGS 24u

#define REPEATS 3u

static int plant(OriorExactInteger *positions, embed_u64 *values, unsigned int places)
{
    for (unsigned int at = 0u; at < places; at++)
    {
        char text[64];
        {
            VerbaLinea buffer_line = mmgr_line_over(text, EMBED_SIZEOF(text));
            mmgr_line_decimal(&buffer_line, at / 4u, 1u);
            mmgr_line_put(&buffer_line, ".");
            mmgr_line_decimal(&buffer_line, (at % 4u) * 25u, 2u);
            (void)mmgr_line_finish(&buffer_line);
        }
        if (orior_exact_from_decimal(
                text, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR), PLACES,
                &positions[at]) != ORIOR_EXACT_OK)
        {
            return 0;
        }
        values[at] = (embed_u64)(at % RUN_CYCLE);
    }
    return 1;
}

static double sweep(const OriorExactArm *arm, const OriorExactInteger *positions, const embed_u64 *values,
                    const OriorExactInteger *lags, embed_word *answers, unsigned int places)
{
    const unsigned long long started = platform_clock_ns();
    for (unsigned int again = 0u; again < REPEATS; again++)
    {
        for (unsigned int at = 0u; at < LAGS; at++)
        {
            answers[at] = arm->agreement(positions, values, (embed_word)places, &lags[at]);
        }
    }
    return (double)(platform_clock_ns() - started) / 1.0e9;
}

static int grade_arms(const OriorExactArm *const *arms, unsigned int count, const OriorExactInteger *positions,
                      const embed_u64 *values, const OriorExactInteger *lags, const embed_word *reference,
                      embed_word *matched, unsigned int places, double portable_seconds, const char *portable_name)
{
    int wrong = 0;
    for (unsigned int which = 0u; which < count; which++)
    {
        const OriorExactArm *arm = arms[which];
        const double seconds = sweep(arm, positions, values, lags, matched, places);

        unsigned int differs = 0u;
        for (unsigned int at = 0u; at < LAGS; at++)
        {
            if (matched[at] != reference[at])
            {
                differs++;
            }
        }
        if (differs != 0u)
        {
            wrong = 1;
        }

        char verdict[96];
        if (differs != 0u)
        {
            VerbaLinea buffer_line = mmgr_line_over(verdict, EMBED_SIZEOF(verdict));
            mmgr_line_put(&buffer_line, "DISAGREES on ");
            mmgr_line_decimal(&buffer_line, differs, 1u);
            mmgr_line_put(&buffer_line, " of ");
            mmgr_line_decimal(&buffer_line, LAGS, 1u);
            mmgr_line_put(&buffer_line, " lags");
            (void)mmgr_line_finish(&buffer_line);
        }
        else if (seconds > 0.0)
        {
            VerbaLinea buffer_line = mmgr_line_over(verdict, EMBED_SIZEOF(verdict));
            mmgr_line_put(&buffer_line, "agrees, ");
            mmgr_line_fixed(&buffer_line, (double)(portable_seconds / seconds), 2u, 0u, EMBED_FALSE);
            mmgr_line_put(&buffer_line, "x");
            (void)mmgr_line_finish(&buffer_line);
        }
        else
        {
            VerbaLinea buffer_line = mmgr_line_over(verdict, EMBED_SIZEOF(verdict));
            mmgr_line_put(&buffer_line, "agrees, too fast to time");
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, arm->name, 14u);
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[48];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_fixed(&linea_piece_line, (double)(seconds), 3u, 0u, EMBED_FALSE);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 10u);
            }
            mmgr_line_put(output_line, " ");
            mmgr_line_put_columns(output_line, portable_name, 12u);
            mmgr_line_put(output_line, " ");
            mmgr_line_put(output_line, verdict);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    return wrong;
}

int program_main(int argc, char **argv)
{
    static embed_u64 values[RUN_PLACES];
    static OriorExactInteger lags[LAGS];
    static embed_word reference[LAGS];
    static embed_word matched[LAGS];

    unsigned int places = RUN_DEFAULT;
    if (argc > 1)
    {
        const long requested = (long)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = argv[1], .end = EMBED_NULL);
        if ((requested < 16) || (requested > (long)RUN_PLACES))
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  positions must be between 16 and ");
                mmgr_line_decimal(output_line, RUN_PLACES, 1u);
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            return 1;
        }
        places = (unsigned int)requested;
    }

    OriorExactInteger *const positions = (OriorExactInteger *)platform_cell_taken(
        (embed_word)places * EMBED_SIZEOF(OriorExactInteger), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (positions == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_decimal(output_line, places, 1u);
            mmgr_line_put(output_line, " positions of ");
            mmgr_line_decimal(output_line, (unsigned int)ORIOR_EXACT_LIMBS, 1u);
            mmgr_line_put(output_line, " limbs could not be allocated");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }

    if (plant(positions, values, places) == 0)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the run would not fit the scale");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(positions, platform_place_g_program_owner);
        return 1;
    }
    for (unsigned int at = 0u; at < LAGS; at++)
    {
        char text[64];
        {
            VerbaLinea buffer_line = mmgr_line_over(text, EMBED_SIZEOF(text));
            mmgr_line_decimal(&buffer_line, (at + 1u) / 4u, 1u);
            mmgr_line_put(&buffer_line, ".");
            mmgr_line_decimal(&buffer_line, ((at + 1u) % 4u) * 25u, 2u);
            (void)mmgr_line_finish(&buffer_line);
        }
        if (orior_exact_from_decimal(
                text, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR), PLACES,
                &lags[at]) != ORIOR_EXACT_OK)
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  lag ");
                mmgr_line_decimal(output_line, at, 1u);
                mmgr_line_put(output_line, " would not fit the scale");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            platform_cell_released(positions, platform_place_g_program_owner);
            return 1;
        }
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  ");
        mmgr_line_decimal(output_line, places, 1u);
        mmgr_line_put(output_line, " positions, ");
        mmgr_line_decimal(output_line, LAGS, 1u);
        mmgr_line_put(output_line, " lags, ");
        mmgr_line_decimal(output_line, (unsigned int)ORIOR_EXACT_LIMBS, 1u);
        mmgr_line_put(output_line, " limbs of 32 bits, ");
        mmgr_line_decimal(output_line, (unsigned int)PLACES, 1u);
        mmgr_line_put(output_line, " decimal places\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    const OriorExactArm *portable = orior_exact_portable_arm();
    const double portable_seconds = sweep(portable, positions, values, lags, reference, places);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "arm", 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "seconds", 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "against", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, "verdict");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, portable->name, 14u);
        mmgr_line_put(output_line, " ");
        {
            char linea_piece[48];
            VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
            mmgr_line_fixed(&linea_piece_line, (double)(portable_seconds), 3u, 0u, EMBED_FALSE);
            (void)mmgr_line_finish(&linea_piece_line);
            mmgr_line_put_columns(output_line, linea_piece, 10u);
        }
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "itself", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, "the reference");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    const OriorExactArm *arms[6];
    unsigned int count = 0u;
#if defined(ORIOR_EXACT_HAVE_AVX2) && ORIOR_EXACT_HAVE_AVX2
    arms[count] = orior_exact_avx2_arm();
    if (arms[count] != EMBED_NULL)
    {
        count++;
    }
#endif
#if defined(ORIOR_EXACT_HAVE_AVX512) && ORIOR_EXACT_HAVE_AVX512
    arms[count] = orior_exact_avx512_arm();
    if (arms[count] != EMBED_NULL)
    {
        count++;
    }
#endif
#if defined(ORIOR_EXACT_HAVE_SVE) && ORIOR_EXACT_HAVE_SVE
    arms[count] = orior_exact_sve_arm();
    if (arms[count] != EMBED_NULL)
    {
        count++;
    }
#endif
#if defined(ORIOR_EXACT_HAVE_NEON) && ORIOR_EXACT_HAVE_NEON
    arms[count] = orior_exact_neon_arm();
    if (arms[count] != EMBED_NULL)
    {
        count++;
    }
#endif
#if defined(ORIOR_EXACT_HAVE_CUDA) && ORIOR_EXACT_HAVE_CUDA
    arms[count] = orior_exact_cuda_arm();
    if (arms[count] != EMBED_NULL)
    {
        count++;
    }
#endif

    int wrong =
        grade_arms(arms, count, positions, values, lags, reference, matched, places, portable_seconds, portable->name);

    if (count == 0u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  no arm beyond portable was built into this binary or answered on this machine");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    const embed_word expected_at_period = (embed_word)(places - 4u);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  planted period is lag 4. portable read ");
        mmgr_line_decimal(output_line, (unsigned long long)reference[3], 1u);
        mmgr_line_put(output_line, ", arithmetic reads ");
        mmgr_line_decimal(output_line, (unsigned long long)expected_at_period, 1u);
        mmgr_line_put(output_line, ": ");
        mmgr_line_put(output_line, (reference[3] == expected_at_period) ? "agree" : "DISAGREE");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    if (reference[3] != expected_at_period)
    {
        wrong = 1;
    }

    for (unsigned int at = 7u; at < places; at += 8u)
    {
        positions[at] = positions[at - 1u];
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  the same run with the position before every eighth entry repeated\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    const double repeated_seconds = sweep(portable, positions, values, lags, reference, places);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, portable->name, 14u);
        mmgr_line_put(output_line, " ");
        {
            char linea_piece[48];
            VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
            mmgr_line_fixed(&linea_piece_line, (double)(repeated_seconds), 3u, 0u, EMBED_FALSE);
            (void)mmgr_line_finish(&linea_piece_line);
            mmgr_line_put_columns(output_line, linea_piece, 10u);
        }
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "itself", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, "the reference");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    if (grade_arms(arms, count, positions, values, lags, reference, matched, places, repeated_seconds,
                   portable->name) != 0)
    {
        wrong = 1;
    }

#if defined(ORIOR_EXACT_HAVE_CUDA) && ORIOR_EXACT_HAVE_CUDA
    if (orior_exact_cuda_available() != 0)
    {
        const embed_word device_answer = orior_exact_agreement_cuda(positions, values, (embed_word)places, &lags[3]);
        if (device_answer == (embed_word)-1)
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "\n  the device errored on the run at ");
                mmgr_line_decimal(output_line, (unsigned int)ORIOR_EXACT_LIMBS, 1u);
                mmgr_line_put(output_line, " limbs. The cuda row is the portable arm");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            wrong = 1;
        }
        else
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "\n  the device itself answered lag 4: ");
                mmgr_line_decimal(output_line, (unsigned long long)device_answer, 1u);
                mmgr_line_put(output_line, ", portable reads ");
                mmgr_line_decimal(output_line, (unsigned long long)reference[3], 1u);
                mmgr_line_put(output_line, ": ");
                mmgr_line_put(output_line, (device_answer == reference[3]) ? "agree" : "DISAGREE");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            if (device_answer != reference[3])
            {
                wrong = 1;
            }
        }
    }
#endif

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(positions, platform_place_g_program_owner);
    return wrong;
}
