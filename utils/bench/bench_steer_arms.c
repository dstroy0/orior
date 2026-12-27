// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../includes/compute/instrument/orior/orior.h"
#include "../../includes/platform/platform.h"
#include "embed_types.h"

#define ARMS_CORPUS 1048576u

#define ARMS_MAX 5u

static void build_field(embed_u8 *corpus, embed_word length)
{
    embed_u32 state = 2463534242u;

    for (embed_word at = 0u; at < length; at += 1u)
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;

        const embed_u32 roll = state % 1000u;
        if (roll < 400u)
        {
            corpus[at] = 0x41u;
        }
        else if (roll < 700u)
        {
            corpus[at] = 0x42u;
        }
        else if (roll < 900u)
        {
            corpus[at] = 0x43u;
        }
        else
        {
            corpus[at] = (embed_u8)(0x50u + (state % 40u));
        }
    }
}

typedef enum
{
    MASK_ALL_ALIVE = 0,
    MASK_NONE_ALIVE = 1,
    MASK_ALTERNATING = 2,
    MASK_SPARSE = 3
} MaskType;

static const char *mask_name(MaskType type)
{
    switch (type)
    {
    case MASK_ALL_ALIVE: {
        return "all alive";
    }
    case MASK_NONE_ALIVE: {
        return "none alive";
    }
    case MASK_ALTERNATING: {
        return "alternating";
    }
    case MASK_SPARSE: {
        return "sparse";
    }
    default: {
        return "unknown";
    }
    }
}

static void build_mask(embed_u8 *alive, embed_word alignments, MaskType type)
{
    for (embed_word at = 0u; at < alignments; at += 1u)
    {
        switch (type)
        {
        case MASK_NONE_ALIVE: {
            alive[at] = 0u;
            break;
        }
        case MASK_ALTERNATING: {
            alive[at] = (embed_u8)(at % 2u);
            break;
        }
        case MASK_SPARSE: {
            alive[at] = (embed_u8)(((at % 97u) == 0u) ? 1u : 0u);
            break;
        }
        case MASK_ALL_ALIVE:
        default: {
            alive[at] = 1u;
            break;
        }
        }
    }
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    int failed = 0;

    const OriorSteerEngine *arms[ARMS_MAX];
    embed_word arm_count = 0u;
    arms[arm_count] = orior_steer_portable_engine();
    arm_count += 1u;

#if defined(ORIOR_STEER_HAVE_AVX512) && ORIOR_STEER_HAVE_AVX512
    {
        const OriorSteerEngine *avx512 = orior_steer_avx512_engine();
        if (avx512 != EMBED_NULL)
        {
            arms[arm_count] = avx512;
            arm_count += 1u;
        }
        else
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  avx512 arm compiled in and reported absent by the processor");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
#endif

#if defined(ORIOR_STEER_HAVE_AVX2) && ORIOR_STEER_HAVE_AVX2
    {
        const OriorSteerEngine *avx2 = orior_steer_avx2_engine();
        if (avx2 != EMBED_NULL)
        {
            arms[arm_count] = avx2;
            arm_count += 1u;
        }
        else
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  avx2 arm compiled in and reported absent by the processor");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
#endif

#if defined(ORIOR_STEER_HAVE_SVE) && ORIOR_STEER_HAVE_SVE
    {
        const OriorSteerEngine *sve = orior_steer_sve_engine();
        if (sve != EMBED_NULL)
        {
            arms[arm_count] = sve;
            arm_count += 1u;
        }
        else
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  sve arm compiled in and reported absent by the kernel");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
#endif

#if defined(ORIOR_STEER_HAVE_NEON) && ORIOR_STEER_HAVE_NEON
    {
        const OriorSteerEngine *neon = orior_steer_neon_engine();
        if (neon != EMBED_NULL)
        {
            arms[arm_count] = neon;
            arm_count += 1u;
        }
    }
#endif

#if defined(ORIOR_STEER_HAVE_CUDA) && ORIOR_STEER_HAVE_CUDA
    {
        const OriorSteerEngine *cuda = orior_steer_cuda_engine();
        if (cuda != EMBED_NULL)
        {
            char device[128];
            if (orior_steer_cuda_describe(device, EMBED_SIZEOF(device)) != 0)
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  cuda device: ");
                mmgr_line_put(output_line, device);
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            arms[arm_count] = cuda;
            arm_count += 1u;
        }
        else
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cuda arm compiled in and no device answered");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
#endif

    embed_u8 *corpus =
        (embed_u8 *)platform_cell_taken(ARMS_CORPUS, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u8 *alive =
        (embed_u8 *)platform_cell_taken(ARMS_CORPUS, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((corpus == EMBED_NULL) || (alive == EMBED_NULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  allocation failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(corpus, platform_place_g_program_owner);
        platform_cell_released(alive, platform_place_g_program_owner);
        return 1;
    }
    build_field(corpus, ARMS_CORPUS);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  STEERING SCAN ARMS, every arm against the portable one.\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  arms present:");
        platform_line_out_ended();
    }
    for (embed_word which = 0u; which < arm_count; which += 1u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, arms[which]->name);
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    const embed_word lengths[] = {1u, 2u, 31u, 32u, 33u, 63u, 64u, 65u, 1000u, 65536u};
    const embed_word length_count = EMBED_SIZEOF(lengths) / EMBED_SIZEOF(lengths[0]);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_right(output_line, "alignments", 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "mask", 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "offset", 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "count", 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "verdict", 10u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    for (embed_word which_length = 0u; which_length < length_count; which_length += 1u)
    {
        const embed_word alignments = lengths[which_length];

        for (unsigned int which_mask = 0u; which_mask < 4u; which_mask += 1u)
        {
            build_mask(alive, alignments, (MaskType)which_mask);

            const embed_word offsets[] = {0u, 7u};
            for (unsigned int which_offset = 0u; which_offset < 2u; which_offset += 1u)
            {
                const embed_word offset = offsets[which_offset];
                const embed_u8 wanted = corpus[offset];

                const embed_word want =
                    arms[0]->count(corpus, alignments, alive, wanted, offset, platform_place_g_program_owner);
                int agreed = 1;
                for (embed_word which_arm = 1u; which_arm < arm_count; which_arm += 1u)
                {
                    const embed_word got = arms[which_arm]->count(corpus, alignments, alive, wanted, offset,
                                                                  platform_place_g_program_owner);
                    if (got != want)
                    {
                        {
                            VerbaLinea *const output_line = platform_line_out();
                            mmgr_line_put(output_line, "  ");
                            mmgr_line_decimal_columns(output_line, alignments, 10u);
                            mmgr_line_put(output_line, " ");
                            mmgr_line_put_right(output_line, mask_name((MaskType)which_mask), 14u);
                            mmgr_line_put(output_line, " ");
                            mmgr_line_decimal_columns(output_line, offset, 8u);
                            mmgr_line_put(output_line, " ");
                            mmgr_line_decimal_columns(output_line, want, 14u);
                            mmgr_line_put(output_line, " ");
                            mmgr_line_put_right(output_line, "FAILS", 10u);
                            mmgr_line_put(output_line, "  ");
                            mmgr_line_put(output_line, arms[which_arm]->name);
                            mmgr_line_put(output_line, " returned ");
                            mmgr_line_decimal(output_line, got, 1u);
                            mmgr_line_ch(output_line, '\n');
                            platform_line_out_ended();
                        }
                        agreed = 0;
                        failed += 1;
                    }
                }
                if (agreed != 0)
                {
                    VerbaLinea *const output_line = platform_line_out();
                    mmgr_line_put(output_line, "  ");
                    mmgr_line_decimal_columns(output_line, alignments, 10u);
                    mmgr_line_put(output_line, " ");
                    mmgr_line_put_right(output_line, mask_name((MaskType)which_mask), 14u);
                    mmgr_line_put(output_line, " ");
                    mmgr_line_decimal_columns(output_line, offset, 8u);
                    mmgr_line_put(output_line, " ");
                    mmgr_line_decimal_columns(output_line, want, 14u);
                    mmgr_line_put(output_line, " ");
                    mmgr_line_put_right(output_line, "ok", 10u);
                    mmgr_line_ch(output_line, '\n');
                    platform_line_out_ended();
                }
            }
        }
    }

    if (arm_count < 2u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  only the portable arm is present. Nothing was graded against it");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  SCAN RATE, ");
        mmgr_line_decimal(output_line, ARMS_CORPUS, 1u);
        mmgr_line_put(output_line, " alignments, all alive, 200 passes each\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_right(output_line, "arm", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "passes", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "seconds", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "alignments/second", 16u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    build_mask(alive, ARMS_CORPUS, MASK_ALL_ALIVE);
    const embed_word passes = 200u;
    double portable_seconds = 0.0;

    for (embed_word which = 0u; which < arm_count; which += 1u)
    {
        volatile embed_word sink = 0u;
        const unsigned long long opened = platform_clock_ns();
        for (embed_word pass = 0u; pass < passes; pass += 1u)
        {
            sink += arms[which]->count(corpus, ARMS_CORPUS - 8u, alive, corpus[0], 0u, platform_place_g_program_owner);
        }
        const unsigned long long closed = platform_clock_ns();
        (void)sink;

        const double seconds = (double)(closed - opened) / 1.0e9;
        if (which == 0u)
        {
            portable_seconds = seconds;
        }
        const double rate = (seconds > 0.0) ? (((double)passes * (double)(ARMS_CORPUS - 8u)) / seconds) : 0.0;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_right(output_line, arms[which]->name, 12u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, passes, 12u);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, (double)(seconds), 3u, 12u, EMBED_FALSE);
            mmgr_line_put(output_line, " ");
            mmgr_line_exponent(output_line, (double)(rate), 3u, 16u, EMBED_FALSE);
            platform_line_out_ended();
        }
        if ((which > 0u) && (seconds > 0.0))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "   ");
            mmgr_line_fixed(output_line, (double)(portable_seconds / seconds), 2u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, "x portable");
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  ");
        mmgr_line_decimal_signed(output_line, failed);
        mmgr_line_put(output_line, " check(s) failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(corpus, platform_place_g_program_owner);
    platform_cell_released(alive, platform_place_g_program_owner);
    return (failed == 0) ? 0 : 1;
}
