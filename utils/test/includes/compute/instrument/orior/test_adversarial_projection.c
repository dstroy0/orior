
// test_adversarial_projection.c: the joint projection and main
#include "../../../../../../includes/platform/platform.h"
#include "embed_types.h"
#include "test_adversarial_internal.h"

/**
 * @brief Case 13. A corpus and needle projected apart lose true occurrences; projected together
 *        they do not.
 *
 * @return 0 where the joint route never undercounts, is exact at 256 classes or fewer, and every
 *         premise is true, 1 otherwise.
 *
 * @note THE DEFECT. A rank is a symbol's place in the rarity order of the population one call
 *       counted. The class comes from the oracle the caller supplies, and it is the same
 *       function on both sides. The place comes from counting, and two calls count two populations.
 *       Their orders disagree, rank disagreement stops proving symbol disagreement, and a probe
 *       refutes an alignment whose symbols match.
 *
 * @note THREE PARTS, EACH WITH ITS PREMISE CHECKED.
 *       Part one is the counterexample in its original form, built by hand. The separate
 *       route MUST return 0 there. If it does not, the case no longer reaches the defect and a
 *       passing joint route proves nothing.
 *       Part two is a seeded sweep, needles cut from the corpus on even seeds and drawn
 *       independently on odd ones, over alphabets from 2 to 399 symbols. It grades the joint route
 *       against a direct symbol count on every seed, and requires that the sweep reached both the
 *       exact regime and the clamped one and that the separate route lost at least one occurrence.
 *       Part three builds a field past 256 classes where the clamp merges the two classes the
 *       needle uses. The joint rank count must stay at or above the truth and must exceed it, or
 *       the upper bound orior_field_pair_project documents has not been measured.
 *
 * @note WHY THE SUITE DID NOT CATCH IT. The one projected search in test_steer builds its rank
 *       needle by copying out of the corpus's own projected ranks
 *       (`utils/test/includes/compute/instrument/orior/test_steer_*.c`, the loop filling `rank_needle`). Its needle and
 *       corpus come from one population by construction and the two orders could never disagree.
 */
static int adversarial_case_joint_projection(void)
{
    const embed_word buffer_positions = ADVERSARIAL_PROJECTED + ADVERSARIAL_PROJECTED_NEEDLE;
    embed_u32 *const corpus = (embed_u32 *)platform_cell_taken(ADVERSARIAL_PROJECTED * EMBED_SIZEOF(embed_u32),
                                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u8 *const corpus_ranks =
        (embed_u8 *)platform_cell_taken(ADVERSARIAL_PROJECTED, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const AdversarialClassBuffers buffers = {
        .class_of_position = (embed_u32 *)platform_cell_taken(buffer_positions * EMBED_SIZEOF(embed_u32),
                                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY),
        .members_in_class = (embed_u32 *)platform_cell_taken(buffer_positions * EMBED_SIZEOF(embed_u32),
                                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY),
        .rarity_place_of_class = (embed_u32 *)platform_cell_taken(
            buffer_positions * EMBED_SIZEOF(embed_u32), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY),
        .classes_length = buffer_positions};
    embed_u32 needle[ADVERSARIAL_PROJECTED_NEEDLE];
    embed_u8 needle_ranks[ADVERSARIAL_PROJECTED_NEEDLE];
    int failed = 0;

    if ((corpus == EMBED_NULL) || (corpus_ranks == EMBED_NULL) || (buffers.class_of_position == EMBED_NULL) ||
        (buffers.members_in_class == EMBED_NULL) || (buffers.rarity_place_of_class == EMBED_NULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    allocation failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(corpus, platform_place_g_program_owner);
        platform_cell_released(corpus_ranks, platform_place_g_program_owner);
        platform_cell_released(buffers.class_of_position, platform_place_g_program_owner);
        platform_cell_released(buffers.members_in_class, platform_place_g_program_owner);
        platform_cell_released(buffers.rarity_place_of_class, platform_place_g_program_owner);
        return 1;
    }

    // PART ONE. The counterexample as reported: one rare symbol, ten of a middle one, a hundred of a
    // common one, and the needle common common middle rare occurring once, at 98.
    const embed_u32 symbol_rare = 0x000A0001u;
    const embed_u32 symbol_middle = 0x000B0002u;
    const embed_u32 symbol_common = 0x000C0003u;
    const embed_word reported_length = 1u + 10u + 100u;
    const embed_word reported_needle_length = 4u;

    for (embed_word at = 0u; at < reported_length; at += 1u)
    {
        corpus[at] = symbol_common;
    }
    for (embed_word at = 0u; at < 9u; at += 1u)
    {
        corpus[at] = symbol_middle;
    }
    corpus[100] = symbol_middle;
    corpus[101] = symbol_rare;
    needle[0] = symbol_common;
    needle[1] = symbol_common;
    needle[2] = symbol_middle;
    needle[3] = symbol_rare;

    const embed_word reported_truth =
        adversarial_count_symbols(corpus, reported_length, needle, reported_needle_length);
    embed_word reported_apart = 0u;
    embed_word reported_together = 0u;
    embed_word reported_distinct = 0u;
    const int reported_apart_ran = adversarial_count_apart(corpus, reported_length, needle, reported_needle_length,
                                                           corpus_ranks, needle_ranks, &buffers, &reported_apart);
    const int reported_together_ran =
        adversarial_count_together(corpus, reported_length, needle, reported_needle_length, corpus_ranks, needle_ranks,
                                   &buffers, &reported_together, &reported_distinct);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_right(output_line, "reported counterexample", 34u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "truth", 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "apart", 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "together", 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "classes", 8u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_right(output_line, "C C B A once, at 98", 34u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, reported_truth, 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, reported_apart, 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, reported_together, 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, reported_distinct, 8u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    if (reported_truth != 1u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL premise: the hand built field contains ");
            mmgr_line_decimal(output_line, reported_truth, 1u);
            mmgr_line_put(output_line, " occurrences, not 1");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }
    if ((reported_apart_ran == 0) || (reported_apart != 0u))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL negative control: the separate route did not lose the occurrence. "
                                       "This case no longer reaches the defect");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }
    if ((reported_together_ran == 0) || (reported_together != reported_truth))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL the joint route returned ");
            mmgr_line_decimal(output_line, reported_together, 1u);
            mmgr_line_put(output_line, " against truth ");
            mmgr_line_decimal(output_line, reported_truth, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }

    // PART TWO. A seeded sweep. Alphabets run from 2 to 399 symbols, which puts 512 positions both
    // under and over 256 classes.
    embed_u64 state = 0x9E3779B97F4A7C15ULL;
    embed_word exact_regime = 0u;
    embed_word clamped_regime = 0u;
    embed_word apart_losses = 0u;

    for (embed_word seed = 0u; seed < ADVERSARIAL_SEEDS; seed += 1u)
    {
        const embed_u32 alphabet = 2u + (adversarial_next(&state) % 398u);
        const embed_word needle_length = 1u + (adversarial_next(&state) % ADVERSARIAL_PROJECTED_NEEDLE);

        for (embed_word at = 0u; at < ADVERSARIAL_PROJECTED; at += 1u)
        {
            corpus[at] = 0x00100000u + (adversarial_next(&state) % alphabet);
        }

        // Even seeds cut the needle out of the corpus. The true count is at least one. Odd seeds draw
        // it independently. The needle contains symbols in proportions the corpus does not.
        if ((seed % 2u) == 0u)
        {
            const embed_word origin = adversarial_next(&state) % ((ADVERSARIAL_PROJECTED - needle_length) + 1u);

            for (embed_word at = 0u; at < needle_length; at += 1u)
            {
                needle[at] = corpus[origin + at];
            }
        }
        else
        {
            for (embed_word at = 0u; at < needle_length; at += 1u)
            {
                needle[at] = 0x00100000u + (adversarial_next(&state) % alphabet);
            }
        }

        const embed_word truth = adversarial_count_symbols(corpus, ADVERSARIAL_PROJECTED, needle, needle_length);
        embed_word apart = 0u;
        embed_word together = 0u;
        embed_word distinct = 0u;
        const int apart_ran = adversarial_count_apart(corpus, ADVERSARIAL_PROJECTED, needle, needle_length,
                                                      corpus_ranks, needle_ranks, &buffers, &apart);
        const int together_ran = adversarial_count_together(corpus, ADVERSARIAL_PROJECTED, needle, needle_length,
                                                            corpus_ranks, needle_ranks, &buffers, &together, &distinct);

        if ((apart_ran == 0) || (together_ran == 0))
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "    FAIL seed ");
                mmgr_line_decimal(output_line, seed, 1u);
                mmgr_line_put(output_line, ": a projection errored on a valid field");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            failed = 1;
            continue;
        }
        if (apart < truth)
        {
            apart_losses += 1u;
        }

        // At 256 classes or fewer no place is clamped. The rank count must equal the truth. Past
        // that the clamp can merge classes and the rank count must not fall below it.
        if (distinct <= 256u)
        {
            exact_regime += 1u;
            if (together != truth)
            {
                {
                    VerbaLinea *const output_line = platform_line_out();
                    mmgr_line_put(output_line, "    FAIL seed ");
                    mmgr_line_decimal(output_line, seed, 1u);
                    mmgr_line_put(output_line, ": ");
                    mmgr_line_decimal(output_line, distinct, 1u);
                    mmgr_line_put(output_line, " classes, joint route ");
                    mmgr_line_decimal(output_line, together, 1u);
                    mmgr_line_put(output_line, " against truth ");
                    mmgr_line_decimal(output_line, truth, 1u);
                    mmgr_line_ch(output_line, '\n');
                    platform_line_out_ended();
                }
                failed = 1;
            }
        }
        else
        {
            clamped_regime += 1u;
            if (together < truth)
            {
                {
                    VerbaLinea *const output_line = platform_line_out();
                    mmgr_line_put(output_line, "    FAIL seed ");
                    mmgr_line_decimal(output_line, seed, 1u);
                    mmgr_line_put(output_line, ": ");
                    mmgr_line_decimal(output_line, distinct, 1u);
                    mmgr_line_put(output_line, " classes, joint route ");
                    mmgr_line_decimal(output_line, together, 1u);
                    mmgr_line_put(output_line, " BELOW truth ");
                    mmgr_line_decimal(output_line, truth, 1u);
                    mmgr_line_ch(output_line, '\n');
                    platform_line_out_ended();
                }
                failed = 1;
            }
        }
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_right(output_line, "seeded sweep", 34u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "exact", 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "clamped", 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "lost", 8u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_right(output_line, "seeds by regime, apart losses", 34u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, exact_regime, 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, clamped_regime, 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, apart_losses, 8u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    if ((exact_regime == 0u) || (clamped_regime == 0u))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL premise: the sweep did not reach both regimes");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }
    if (apart_losses == 0u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line,
                          "    FAIL negative control: the separate route never lost an occurrence across the sweep");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }

    // PART THREE. Three hundred distinct symbols, and a needle cut from positions 260 and 261. Joint
    // places 0 to 254 stay apart and every class from place 255 on takes rank 255, including both of
    // the needle's. Every adjacent pair from position 255 on agrees with the needle on rank.
    const embed_word singleton_length = 300u;

    for (embed_word at = 0u; at < singleton_length; at += 1u)
    {
        // Narrows a position below 300 into 32 bits, which represents it.
        corpus[at] = 0x00200000u + (embed_u32)at;
    }
    needle[0] = corpus[260];
    needle[1] = corpus[261];

    const embed_word clamp_truth = adversarial_count_symbols(corpus, singleton_length, needle, 2u);
    embed_word clamp_together = 0u;
    embed_word clamp_distinct = 0u;
    const int clamp_ran = adversarial_count_together(corpus, singleton_length, needle, 2u, corpus_ranks, needle_ranks,
                                                     &buffers, &clamp_together, &clamp_distinct);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_right(output_line, "clamp merges the needle", 34u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "truth", 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "together", 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "classes", 8u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_right(output_line, "upper bound, never below", 34u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, clamp_truth, 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, clamp_together, 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, clamp_distinct, 8u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    if ((clamp_ran == 0) || (clamp_distinct <= 256u))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL premise: the field did not pass 256 classes");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }
    if (clamp_together < clamp_truth)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL the joint route fell below the truth past the clamp");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }
    if (clamp_together <= clamp_truth)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line,
                          "    FAIL premise: the clamp merged nothing the needle uses. The upper bound is unmeasured");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  joint projection retains every true occurrence, verdict ");
        mmgr_line_put(output_line, (failed == 0) ? "ok" : "FAILS");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    platform_cell_released(corpus, platform_place_g_program_owner);
    platform_cell_released(corpus_ranks, platform_place_g_program_owner);
    platform_cell_released(buffers.class_of_position, platform_place_g_program_owner);
    platform_cell_released(buffers.members_in_class, platform_place_g_program_owner);
    platform_cell_released(buffers.rarity_place_of_class, platform_place_g_program_owner);
    return failed;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    int failed = 0;

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  ADVERSARIAL SUITE, written to break the guarantees and not show them.\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    failed += adversarial_case_differential_net();
    failed += adversarial_case_overlapping();
    failed += adversarial_case_boundaries();
    failed += adversarial_case_absent_symbol();
    failed += adversarial_case_all_survivors_false();
    failed += adversarial_case_family_guard();
    failed += adversarial_case_sampling_cost();
    failed += adversarial_case_permutation_null();
    failed += adversarial_case_empty_plan();
    failed += adversarial_case_growing_plan();
    failed += adversarial_case_stop_equals_continue();
    failed += adversarial_case_trichotomy();
    failed += adversarial_case_joint_projection();

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  ");
        mmgr_line_decimal_signed(output_line, failed);
        mmgr_line_put(output_line, " case(s) failed\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (failed == 0) ? 0 : 1;
}
