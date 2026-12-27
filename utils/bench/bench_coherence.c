// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational

#include "../../includes/base/error_frame/error_note.h"
#include "../../includes/compute/instrument/orior/orior.h"
#include "../../includes/platform/platform.h"
#include "bench_corpora.h"
#include "embed_types.h"

#if !ORIOR_COUNT_READS
#error "bench_coherence counts probes and must link the counted kernel"
#endif

#define CORPUS_BYTES 262144u

#define NEEDLES_PER_ROW 32u

#define NEEDLE_BYTES 64u

#define CORPUS_SEED 0xD7723247ULL

#define ABSENT_SEED 0x9E3779B97F4A7C15ULL

static const CorpusType TYPES[] = {CORPUS_UNIFORM, CORPUS_SKEWED, CORPUS_PERIODIC};

static double independent_anchors(const BenchPeriod *found, double placed)
{
    return (found->period != 0u) ? 1.0 : placed;
}

static embed_word spacing_for(const BenchPeriod *found, embed_word needle_len, embed_word placed)
{
    const embed_word even = (placed != 0u) ? (needle_len / placed) : needle_len;

    if ((found->period == 0u) || (even == 0u))
    {
        return even;
    }
    embed_word stride = even;

    while ((stride < needle_len) && ((stride % found->period) == 0u))
    {
        stride += 1u;
    }
    return stride;
}

static double two_to_the(double exponent)
{
    double power = 1.0;
    double remaining = exponent;

    while (remaining >= 1.0)
    {
        power *= 2.0;
        remaining -= 1.0;
    }
    while (remaining < 0.0)
    {
        power *= 0.5;
        remaining += 1.0;
    }
    power *= 1.0 + (remaining * 0.6931472) + (remaining * remaining * 0.2402265);
    return power;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    const embed_word type_count = EMBED_SIZEOF(TYPES) / EMBED_SIZEOF(TYPES[0]);
    embed_u8 *const corpus =
        (embed_u8 *)platform_cell_taken(CORPUS_BYTES, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u8 *const absent = (embed_u8 *)platform_cell_taken(NEEDLE_BYTES * NEEDLES_PER_ROW,
                                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);

    if ((corpus == EMBED_NULL) || (absent == EMBED_NULL))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  could not take ");
            mmgr_line_decimal(&engine_note.line, (unsigned long long)CORPUS_BYTES, 1u);
            mmgr_line_put(&engine_note.line, " bytes");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_cell_released(corpus, platform_place_g_program_owner);
        platform_cell_released(absent, platform_place_g_program_owner);
        return 2;
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  Coherence read before the search, at N=");
        mmgr_line_decimal(output_line, (unsigned long long)CORPUS_BYTES, 1u);
        mmgr_line_put(output_line, " with ");
        mmgr_line_decimal(output_line, (unsigned long long)NEEDLE_BYTES, 1u);
        mmgr_line_put(output_line, " byte needles.");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  ");
        mmgr_line_put_columns(output_line, "corpus", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "h2", 7u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "period", 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "agrees", 9u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "at chance", 9u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "margin", 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, "spacing");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    double predicted_flat[3];
    double predicted_coherent[3];
    double independent[3];
    BenchPeriod periods[3];

    for (embed_word which = 0u; which < type_count; which += 1u)
    {
        bench_build_bytes(corpus, CORPUS_BYTES, TYPES[which], CORPUS_SEED);

        embed_word distinct = 0u;
        const double entropy = bench_collision_entropy(corpus, CORPUS_BYTES, &distinct);
        const BenchPeriod found = bench_recover_period(corpus, CORPUS_BYTES);
        const double placed = (double)ORIOR_ANCHORS;

        periods[which] = found;
        independent[which] = independent_anchors(&found, placed);
        predicted_flat[which] = two_to_the(-placed * entropy);
        predicted_coherent[which] = two_to_the(-independent[which] * entropy);

        char period_text[24];

        if (found.period == 0u)
        {
            VerbaLinea buffer_line = mmgr_line_over(period_text, EMBED_SIZEOF(period_text));
            mmgr_line_put(&buffer_line, "none");
            (void)mmgr_line_finish(&buffer_line);
        }
        else
        {
            VerbaLinea buffer_line = mmgr_line_over(period_text, EMBED_SIZEOF(period_text));
            mmgr_line_decimal(&buffer_line, (unsigned long long)found.period, 1u);
            (void)mmgr_line_finish(&buffer_line);
        }

        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, bench_corpus_name(TYPES[which]), 12u);
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[48];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_fixed(&linea_piece_line, (double)(entropy), 3u, 0u, EMBED_FALSE);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 7u);
            }
            mmgr_line_put(output_line, " ");
            mmgr_line_put_columns(output_line, period_text, 8u);
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[48];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_fixed(&linea_piece_line, (double)(found.agreement), 4u, 0u, EMBED_FALSE);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 9u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[48];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_fixed(&linea_piece_line, (double)(found.at_chance), 4u, 0u, EMBED_FALSE);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 9u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[48];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_fixed(&linea_piece_line, (double)(found.margin), 4u, 0u, EMBED_FALSE);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 8u);
            }
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal(output_line, (unsigned long long)spacing_for(&found, NEEDLE_BYTES, ORIOR_ANCHORS), 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  ");
        mmgr_line_put_columns(output_line, "corpus", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "anchors", 9u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "histogram reads", 15u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "coherence reads", 15u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "measured", 15u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, "which one was right");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    int disagreed = 0;

    for (embed_word which = 0u; which < type_count; which += 1u)
    {
        bench_build_bytes(corpus, CORPUS_BYTES, TYPES[which], CORPUS_SEED);
        bench_build_bytes(absent, NEEDLE_BYTES * NEEDLES_PER_ROW, TYPES[which], ABSENT_SEED);

        orior_counters_reset();

        embed_word found_total = 0u;
        embed_word reference = 0u;

        for (embed_word draw = 0u; draw < NEEDLES_PER_ROW; draw += 1u)
        {
            const embed_u8 *const needle = absent + (draw * NEEDLE_BYTES);

            found_total += orior_inorder(corpus, CORPUS_BYTES, needle, NEEDLE_BYTES);
        }

        const embed_u64 survivors = orior_verification_count();

        for (embed_word draw = 0u; draw < NEEDLES_PER_ROW; draw += 1u)
        {
            const embed_u8 *const needle = absent + (draw * NEEDLE_BYTES);

            reference += orior_naive(corpus, CORPUS_BYTES, needle, NEEDLE_BYTES);
        }
        if (found_total != reference)
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  ");
                mmgr_line_put(&engine_note.line, bench_corpus_name(TYPES[which]));
                mmgr_line_put(&engine_note.line, ": ");
                mmgr_line_decimal(&engine_note.line, (unsigned long long)found_total, 1u);
                mmgr_line_put(&engine_note.line, " against ");
                mmgr_line_decimal(&engine_note.line, (unsigned long long)reference, 1u);
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            disagreed = 1;
        }

        const double alignments = (double)(CORPUS_BYTES - NEEDLE_BYTES + 1u) * (double)NEEDLES_PER_ROW;
        const double measured = (double)survivors / alignments;
        const double off_flat = (predicted_flat[which] > 0.0) ? (measured / predicted_flat[which]) : 0.0;
        const double off_coherent = (predicted_coherent[which] > 0.0) ? (measured / predicted_coherent[which]) : 0.0;

        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, bench_corpus_name(TYPES[which]), 12u);
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[48];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_fixed(&linea_piece_line, (double)(independent[which]), 0u, 0u, EMBED_FALSE);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 9u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[48];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_fixed(&linea_piece_line, (double)(predicted_flat[which]), 9u, 0u, EMBED_FALSE);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 15u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[48];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_fixed(&linea_piece_line, (double)(predicted_coherent[which]), 9u, 0u, EMBED_FALSE);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 15u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[48];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_fixed(&linea_piece_line, (double)(measured), 9u, 0u, EMBED_FALSE);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 15u);
            }
            mmgr_line_put(output_line, " ");
            mmgr_line_put(output_line, (periods[which].period != 0u) ? "coherence" : "they agree");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, "", 12u);
            mmgr_line_put(output_line, " ");
            mmgr_line_put_columns(output_line, "", 9u);
            mmgr_line_put(output_line, " off the histogram by ");
            mmgr_line_fixed(output_line, (double)(off_flat), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, ", off coherence by ");
            mmgr_line_fixed(output_line, (double)(off_coherent), 2u, 0u, EMBED_FALSE);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line,
                      "\n  Where a period is found the histogram overstates the filter by 2^((k-1) * H2),");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  which is what the ratio in the second line comes to. Coherence is one pass over");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  lags and is available before any search. The miss is computed and not met.");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  What setting the anchor count from the recovered size is worth");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "corpus", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "anchors", 9u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "probes/align 4", 15u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "probes/align k", 15u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "saved", 9u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, "survivors move");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    for (embed_word which = 0u; which < type_count; which += 1u)
    {
        bench_build_bytes(corpus, CORPUS_BYTES, TYPES[which], CORPUS_SEED);
        bench_build_bytes(absent, NEEDLE_BYTES * NEEDLES_PER_ROW, TYPES[which], ABSENT_SEED);

        OriorFieldCensus census;
        orior_field_census(corpus, CORPUS_BYTES, &census);
        const OriorPlan plan = {&census, NEEDLE_BYTES, periods[which].period};
        const OriorPlan flat_plan = {&census, NEEDLE_BYTES, 0u};
        const double alignments = (double)(CORPUS_BYTES - NEEDLE_BYTES + 1u) * (double)NEEDLES_PER_ROW;

        orior_counters_reset();
        for (embed_word draw = 0u; draw < NEEDLES_PER_ROW; draw += 1u)
        {
            (void)orior_run(&flat_plan, corpus, CORPUS_BYTES, absent + (draw * NEEDLE_BYTES), NEEDLE_BYTES);
        }
        const double probes_four = (double)orior_probe_count() / alignments;
        const double survivors_four = (double)orior_verification_count() / alignments;

        orior_counters_reset();
        for (embed_word draw = 0u; draw < NEEDLES_PER_ROW; draw += 1u)
        {
            (void)orior_run(&plan, corpus, CORPUS_BYTES, absent + (draw * NEEDLE_BYTES), NEEDLE_BYTES);
        }
        const double probes_chosen = (double)orior_probe_count() / alignments;
        const double survivors_chosen = (double)orior_verification_count() / alignments;

        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, bench_corpus_name(TYPES[which]), 12u);
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_decimal(&linea_piece_line, (embed_u64)((unsigned long long)orior_anchors_for(&plan)), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 9u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[48];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_fixed(&linea_piece_line, (double)(probes_four), 6u, 0u, EMBED_FALSE);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 15u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[48];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_fixed(&linea_piece_line, (double)(probes_chosen), 6u, 0u, EMBED_FALSE);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 15u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[48];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_fixed(
                    &linea_piece_line,
                    (double)((probes_four > 0.0) ? (100.0 * (probes_four - probes_chosen) / probes_four) : 0.0), 1u, 0u,
                    EMBED_FALSE);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 9u);
            }
            mmgr_line_ch(output_line, '%');
            mmgr_line_put(output_line, " ");
            mmgr_line_put(output_line, (survivors_four == survivors_chosen) ? "not at all" : "they moved");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  Survivors have to stay put. The anchors dropped were refuting nothing. Dropping");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  them may not let one alignment through that four anchors blocked.");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    platform_cell_released(corpus, platform_place_g_program_owner);
    platform_cell_released(absent, platform_place_g_program_owner);
    return disagreed;
}
