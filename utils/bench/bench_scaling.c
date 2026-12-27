// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational

#include "../../includes/base/error_frame/error_note.h"
#include "../../includes/compute/instrument/orior/orior.h"
#include "../../includes/platform/platform.h"
#include "bench_corpora.h"
#include "embed_types.h"

#if !ORIOR_COUNT_READS
#if defined(__x86_64__) || defined(__i386__)
#include <x86intrin.h>
#define CYCLES_ARE_REAL 1
#elif defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
#include <intrin.h>
#define CYCLES_ARE_REAL 1
#else
#define CYCLES_ARE_REAL 0
#endif
#endif

static const embed_word CORPUS_LENGTHS[] = {4096u, 16384u, 65536u, 262144u, 1048576u, 4194304u};

#define NEEDLES_PER_ROW 32u

static const embed_word NEEDLE_LENGTHS[] = {4u, 8u, 16u, 32u, 64u, 128u, 256u};

#define TIMED_TRIALS 5u

#define CORPUS_SEED 0xD7723247ULL

#define ABSENT_SEED 0x9E3779B97F4A7C15ULL

#if !ORIOR_COUNT_READS
static embed_u64 cycles_now(void)
{
#if CYCLES_ARE_REAL
#if defined(__x86_64__) || defined(__i386__)
    __asm__ __volatile__("" ::: "memory");
    const embed_u64 taken = (embed_u64)__rdtsc();
    __asm__ __volatile__("" ::: "memory");
    return taken;
#else
    _ReadWriteBarrier();
    const embed_u64 taken = (embed_u64)__rdtsc();
    _ReadWriteBarrier();
    return taken;
#endif
#else
    return (embed_u64)platform_clock_ns();
#endif
}
#endif

typedef struct
{
    const char *name;
    OriorEngine run;
} Arm;

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    static const Arm ARMS[] = {
        {"exact_compare", orior_naive},
        {"orior_inorder", orior_inorder},
        {"orior_free", orior_free},
    };
    static const CorpusType TYPES[] = {CORPUS_UNIFORM, CORPUS_SKEWED, CORPUS_PERIODIC};

    const embed_word arm_count = EMBED_SIZEOF(ARMS) / EMBED_SIZEOF(ARMS[0]);
    const embed_word type_count = EMBED_SIZEOF(TYPES) / EMBED_SIZEOF(TYPES[0]);
    const embed_word length_count = EMBED_SIZEOF(CORPUS_LENGTHS) / EMBED_SIZEOF(CORPUS_LENGTHS[0]);
    const embed_word needle_count = EMBED_SIZEOF(NEEDLE_LENGTHS) / EMBED_SIZEOF(NEEDLE_LENGTHS[0]);
    const embed_word longest = CORPUS_LENGTHS[length_count - 1u];

    embed_u8 *const corpus =
        (embed_u8 *)platform_cell_taken(longest, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u8 *const absent = (embed_u8 *)platform_cell_taken(NEEDLE_LENGTHS[needle_count - 1u] * NEEDLES_PER_ROW,
                                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int disagreed = 0;

    if ((corpus == EMBED_NULL) || (absent == EMBED_NULL))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  could not take ");
            mmgr_line_decimal(&engine_note.line, (unsigned long long)longest, 1u);
            mmgr_line_put(&engine_note.line, " bytes for the longest corpus");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_cell_released(corpus, platform_place_g_program_owner);
        platform_cell_released(absent, platform_place_g_program_owner);
        return 2;
    }
    const embed_word absent_bytes = NEEDLE_LENGTHS[needle_count - 1u] * NEEDLES_PER_ROW;

#if ORIOR_COUNT_READS
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "bench,corpus,corpus_bytes,needle_len,present,arm,h2,distinct,probes_per_alignment,"
                                   "verifications_per_alignment,predicted_rate,found");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
#else
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(
            output_line,
            "bench,corpus,corpus_bytes,needle_len,present,arm,h2,distinct,cycles_per_alignment,predicted_rate,found");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
#endif

    for (embed_word which = 0u; which < type_count; which += 1u)
    {
        for (embed_word step = 0u; step < length_count; step += 1u)
        {
            const embed_word corpus_len = CORPUS_LENGTHS[step];

            bench_build_bytes(corpus, corpus_len, TYPES[which], CORPUS_SEED);
            bench_build_bytes(absent, absent_bytes, TYPES[which], ABSENT_SEED);

            embed_word distinct = 0u;
            const double entropy = bench_collision_entropy(corpus, corpus_len, &distinct);
            const double rate = bench_predicted_rate(entropy, (double)ORIOR_ANCHORS);

            for (embed_word pick = 0u; pick < needle_count; pick += 1u)
            {
                const embed_word needle_len = NEEDLE_LENGTHS[pick];

                if (needle_len >= (corpus_len / 4u))
                {
                    continue;
                }

                const embed_word alignments = corpus_len - needle_len + 1u;

                const embed_word needles = NEEDLES_PER_ROW;

                for (unsigned present = 0u; present <= 1u; present += 1u)
                {
                    embed_word reference = 0u;

                    for (embed_word draw = 0u; draw < needles; draw += 1u)
                    {
                        const embed_u8 *const needle = (present != 0u)
                                                           ? (corpus + ((draw * 977u) % (corpus_len - needle_len)))
                                                           : (absent + (draw * needle_len));

                        reference += orior_naive(corpus, corpus_len, needle, needle_len);
                    }

                    for (embed_word at = 0u; at < arm_count; at += 1u)
                    {
                        embed_word found = 0u;

#if ORIOR_COUNT_READS
                        orior_counters_reset();
                        for (embed_word draw = 0u; draw < needles; draw += 1u)
                        {
                            const embed_u8 *const needle = (present != 0u)
                                                               ? (corpus + ((draw * 977u) % (corpus_len - needle_len)))
                                                               : (absent + (draw * needle_len));

                            found += ARMS[at].run(corpus, corpus_len, needle, needle_len);
                        }
                        const double spread = (double)alignments * (double)needles;

                        {
                            VerbaLinea *const output_line = platform_line_out();
                            mmgr_line_put(output_line, "sift_scaling,");
                            mmgr_line_put(output_line, bench_corpus_name(TYPES[which]));
                            mmgr_line_put(output_line, ",");
                            mmgr_line_decimal(output_line, (unsigned long long)corpus_len, 1u);
                            mmgr_line_put(output_line, ",");
                            mmgr_line_decimal(output_line, (unsigned long long)needle_len, 1u);
                            mmgr_line_put(output_line, ",");
                            mmgr_line_decimal(output_line, present, 1u);
                            mmgr_line_put(output_line, ",");
                            mmgr_line_put(output_line, ARMS[at].name);
                            mmgr_line_put(output_line, ",");
                            mmgr_line_fixed(output_line, (double)(entropy), 4u, 0u, EMBED_FALSE);
                            mmgr_line_put(output_line, ",");
                            mmgr_line_decimal(output_line, (unsigned long long)distinct, 1u);
                            mmgr_line_put(output_line, ",");
                            mmgr_line_fixed(output_line, (double)((double)orior_probe_count() / spread), 6u, 0u,
                                            EMBED_FALSE);
                            mmgr_line_put(output_line, ",");
                            mmgr_line_fixed(output_line, (double)((double)orior_verification_count() / spread), 6u, 0u,
                                            EMBED_FALSE);
                            mmgr_line_put(output_line, ",");
                            mmgr_line_fixed(output_line, (double)(rate), 9u, 0u, EMBED_FALSE);
                            mmgr_line_put(output_line, ",");
                            mmgr_line_decimal(output_line, (unsigned long long)found, 1u);
                            mmgr_line_ch(output_line, '\n');
                            platform_line_out_ended();
                        }
#else
                        embed_u64 best = 0xFFFFFFFFFFFFFFFFULL;

                        for (embed_word trial = 0u; trial < TIMED_TRIALS; trial += 1u)
                        {
                            const embed_u64 opened = cycles_now();
                            embed_word seen = 0u;

                            for (embed_word draw = 0u; draw < needles; draw += 1u)
                            {
                                const embed_u8 *const needle =
                                    (present != 0u) ? (corpus + ((draw * 977u) % (corpus_len - needle_len)))
                                                    : (absent + (draw * needle_len));

                                seen += ARMS[at].run(corpus, corpus_len, needle, needle_len);
                            }

                            const embed_u64 closed = cycles_now();

                            if ((closed - opened) < best)
                            {
                                best = closed - opened;
                            }
                            found = seen;
                        }
                        const double spread = (double)alignments * (double)needles;

                        {
                            VerbaLinea *const output_line = platform_line_out();
                            mmgr_line_put(output_line, "sift_scaling,");
                            mmgr_line_put(output_line, bench_corpus_name(TYPES[which]));
                            mmgr_line_put(output_line, ",");
                            mmgr_line_decimal(output_line, (unsigned long long)corpus_len, 1u);
                            mmgr_line_put(output_line, ",");
                            mmgr_line_decimal(output_line, (unsigned long long)needle_len, 1u);
                            mmgr_line_put(output_line, ",");
                            mmgr_line_decimal(output_line, present, 1u);
                            mmgr_line_put(output_line, ",");
                            mmgr_line_put(output_line, ARMS[at].name);
                            mmgr_line_put(output_line, ",");
                            mmgr_line_fixed(output_line, (double)(entropy), 4u, 0u, EMBED_FALSE);
                            mmgr_line_put(output_line, ",");
                            mmgr_line_decimal(output_line, (unsigned long long)distinct, 1u);
                            mmgr_line_put(output_line, ",");
                            mmgr_line_fixed(output_line, (double)((double)best / spread), 6u, 0u, EMBED_FALSE);
                            mmgr_line_put(output_line, ",");
                            mmgr_line_fixed(output_line, (double)(rate), 9u, 0u, EMBED_FALSE);
                            mmgr_line_put(output_line, ",");
                            mmgr_line_decimal(output_line, (unsigned long long)found, 1u);
                            mmgr_line_ch(output_line, '\n');
                            platform_line_out_ended();
                        }
#endif

                        if (found != reference)
                        {
                            {
                                EngineNote engine_note;
                                engine_note_begun(&engine_note);
                                mmgr_line_put(&engine_note.line, "  ");
                                mmgr_line_put(&engine_note.line, ARMS[at].name);
                                mmgr_line_put(&engine_note.line, " on ");
                                mmgr_line_put(&engine_note.line, bench_corpus_name(TYPES[which]));
                                mmgr_line_put(&engine_note.line, " at N=");
                                mmgr_line_decimal(&engine_note.line, (unsigned long long)corpus_len, 1u);
                                mmgr_line_put(&engine_note.line, " m=");
                                mmgr_line_decimal(&engine_note.line, (unsigned long long)needle_len, 1u);
                                mmgr_line_put(&engine_note.line, " present=");
                                mmgr_line_decimal(&engine_note.line, present, 1u);
                                mmgr_line_put(&engine_note.line, ": ");
                                mmgr_line_decimal(&engine_note.line, (unsigned long long)found, 1u);
                                mmgr_line_put(&engine_note.line, " against ");
                                mmgr_line_decimal(&engine_note.line, (unsigned long long)reference, 1u);
                                mmgr_line_ch(&engine_note.line, '\n');
                                engine_note_written(&engine_note);
                            }
                            disagreed = 1;
                        }
                    }
                }
            }
        }
    }

    platform_cell_released(corpus, platform_place_g_program_owner);
    platform_cell_released(absent, platform_place_g_program_owner);
    return disagreed;
}
