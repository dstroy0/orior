// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/*
 *
 * Every use falls under AGPL-3.0-or-later unless you have explicit permission. That permission is either a
 * negotiated commercial licensing contract or an educator's license issued to you personally.
 */
/**
 * @file test_o2_spawn.c
 * @brief The engine turned onto itself: a descent that resumes from another descent's survivors.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 * @date 2026-09-17
 *
 * WHAT THIS PROVES. A single descent places at max ORIOR_STEER_ANCHORS probes and resets its
 * survivor vector to all located on entry. That caps one descent at four conditions. The resume
 * member of OriorSteerDescent lifts the cap by composition: run a descent, then run the next over
 * the survivors the last one left. Each level reads only what its parent left located and the
 * depth is data-dependent and unbounded. This suite drives that composition and grades it against the
 * controls a recursive search needs.
 *
 *   POSITIVE CONTROL. A field with one planted occurrence over N alignments. A probe poses every
 *   survivor one yes-or-no question, whether its byte at one offset is the needle's, and retains the
 *   target's side. Sides that halved the survivors would take log2(N) probes, eleven with N past
 *   2000. The descent places the probe that prunes max and a side can be under half: a given
 *   target can take fewer; the run prints how many. Isolating the target composes past one
 *   descent's cap of four, which the case checks. The lone survivor is then verified against the
 *   whole needle with a full compare before it is called found, which is this tree's rule that a
 *   survivor is not a match until the exact compare confirms it, carried into the recursive setting.
 *   The premise that the target is unique is checked instead of assumed: a repeated target would stall the
 *   descent at its true-occurrence count, and that is a different outcome.
 *
 *   EMBED_NULL. A flat field matches the needle at every alignment. No probe prunes anything and the
 *   destroy rule ends the composition at depth zero with every alignment still located. A field with
 *   no cheap condition errors, it does not answer.
 *
 *   ANYTIME. Stopped early, before the target is isolated, the survivor set is still a superset that
 *   contains the target. Containment is preserved at every level because a probe only ever turns an
 *   alignment off, never on.
 *
 *   COST. The read cost of the composition is the sum of the survivor counts down the levels, not the
 *   universe times the depth, because a resumed level reads only its parent's survivors. Reported for
 *   a pruning field and for a field whose conditions barely prune, the honest boundary: where
 *   nothing prunes cheaply the sum approaches the universe times the depth and the recursion saves
 *   nothing.
 *
 * @note No double, no float, nothing outside the C11 standard headers below. The composition is a
 *       plain loop over orior_steer_spawn_coarms with resume set after the first call.
 */

#include "../../../../../../includes/compute/instrument/orior/orior.h"
#include "../../../../../../includes/platform/platform.h"
#include "embed_types.h"

#include "memoria_operor/memoria_operor.h"

/** @brief Corpus bytes every field carries. */
#define O2_CORPUS 2048u

/** @brief Needle length, long enough that a binary field rarely repeats a gram. */
#define O2_NEEDLE 20u

/**
 * @brief Next value of the generator. A failing run reduces from its printed seed alone.
 *
 * @param[in,out] state Generator state, advanced in place [BORROWS].
 * @return              A value in the low 32 bits.
 */
static embed_u32 o2_next(embed_u64 *const state)
{
    *state = (*state * 6364136223846793005ULL) + 1442695040888963407ULL;
    return (embed_u32)(*state >> 33);
}

/** @brief Located alignments in a survivor buffer. */
static embed_word o2_alive(const embed_u8 *const survivors, const embed_word alignments)
{
    embed_word alive = 0u;
    for (embed_word at = 0u; at < alignments; at += 1u)
    {
        if (survivors[at] != 0u)
        {
            alive += 1u;
        }
    }
    return alive;
}

/**
 * @brief Composes a recursive spawn, one probe per level, resuming from the last level's survivors.
 *
 * @param[in]  corpus     Bytes the search runs over [BORROWS].
 * @param[in]  needle     Bytes to find [BORROWS].
 * @param[out] survivors  One byte per alignment, the composition's output [BORROWS].
 * @param[in]  alignments How many.
 * @param[in]  max_depth  Levels to run at max. The anytime control passes a small one.
 * @param[out] depth_out  Probes actually placed [BORROWS].
 * @param[out] sum_out    Sum of the survivors each placed level read, the read cost [BORROWS].
 * @return                Alignments still located when the composition stopped.
 * @note The first call resets, every later call resumes. The loop stops when a level prunes nothing,
 *       the destroy rule, or when one alignment is left, or at the depth ceiling.
 */
static embed_word o2_compose(const embed_u8 *const corpus, const embed_u8 *const needle, embed_u8 *const survivors,
                             const embed_word alignments, const embed_word max_depth, embed_word *const depth_out,
                             embed_u64 *const sum_out)
{
    embed_word depth = 0u;
    embed_u64 survivor_sum = 0u;
    int resume = 0;
    embed_word alive = alignments;

    while (depth < max_depth)
    {
        // What this level reads: every alignment on the first, its parent's survivors after that.
        const embed_word located = alive;
        embed_word offset = 0u;
        const embed_word placed = ORIOR_STEER_CALL(
            orior_steer_spawn_coarms, OriorSteerDescent, .place = platform_place_g_program_owner, .offsets = &offset,
            .count = 1u, .corpus = corpus, .corpus_len = O2_CORPUS, .needle = needle, .needle_len = O2_NEEDLE,
            .survivors = survivors, .survivors_length = alignments, .sample_stride = 1u, .resume = resume);
        resume = 1;
        alive = o2_alive(survivors, alignments);
        if (placed == 0u)
        {
            // The destroy rule: this level's best candidate pruned nothing. No condition left
            // separates the survivors. The composition stops instead of reading for no gain.
            break;
        }
        depth += 1u;
        survivor_sum += (embed_u64)located;
        if (alive <= 1u)
        {
            break;
        }
    }

    *depth_out = depth;
    *sum_out = survivor_sum;
    return alive;
}

/** @brief Fills a corpus over an alphabet of the given size, least value usual where skewed. */
static void o2_fill(embed_u8 *const corpus, const embed_u32 alphabet, embed_u64 *const state)
{
    for (embed_word at = 0u; at < O2_CORPUS; at += 1u)
    {
        corpus[at] = (embed_u8)(o2_next(state) % alphabet);
    }
}

/**
 * @brief Case 1. A unique target is found by composing past one descent's cap, then verified.
 *
 * @return 0 where the composition isolates the planted target at a depth above ORIOR_STEER_ANCHORS
 *         and the full compare confirms it, 1 otherwise.
 */
static int o2_case_found_past_cap(void)
{
    embed_u8 *const corpus =
        (embed_u8 *)platform_cell_taken(O2_CORPUS, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const embed_word alignments = (O2_CORPUS - O2_NEEDLE) + 1u;
    embed_u8 *const survivors =
        (embed_u8 *)platform_cell_taken(alignments, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int failed = 0;

    if ((corpus == EMBED_NULL) || (survivors == EMBED_NULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    allocation failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(corpus, platform_place_g_program_owner);
        platform_cell_released(survivors, platform_place_g_program_owner);
        return 1;
    }

    // A binary field, where a probe retains the survivors whose byte at one offset is the needle's,
    // about half of them: isolating one of N alignments takes more probes than one descent allows.
    embed_u64 state = 0x0123456789ABCDEFULL;
    o2_fill(corpus, 2u, &state);

    // The target is the first alignment whose needle occurs exactly once, searched for and not
    // assumed. The premise the depth bound rests on is a fact of this field and not a hope.
    embed_word origin = alignments;
    for (embed_word candidate = 0u; candidate < alignments; candidate += 1u)
    {
        if (orior_naive(corpus, O2_CORPUS, corpus + candidate, O2_NEEDLE) == 1u)
        {
            origin = candidate;
            break;
        }
    }

    if (origin == alignments)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL premise: no unique target in the field, cannot test isolation");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(corpus, platform_place_g_program_owner);
        platform_cell_released(survivors, platform_place_g_program_owner);
        return 1;
    }

    const embed_u8 *const needle = corpus + origin;

    embed_word depth = 0u;
    embed_u64 survivor_sum = 0u;
    const embed_word left = o2_compose(corpus, needle, survivors, alignments, O2_NEEDLE + 1u, &depth, &survivor_sum);

    if (left != 1u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL the composition left ");
            mmgr_line_decimal(output_line, left, 1u);
            mmgr_line_put(output_line, " located, not the single target");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }
    if (depth <= ORIOR_STEER_ANCHORS)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL depth ");
            mmgr_line_decimal(output_line, depth, 1u);
            mmgr_line_put(output_line, " did not exceed one descent's cap of ");
            mmgr_line_decimal(output_line, ORIOR_STEER_ANCHORS, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }

    // The lone survivor is not a match until the full compare confirms it against the whole needle.
    embed_word survivor = alignments;
    for (embed_word at = 0u; at < alignments; at += 1u)
    {
        if (survivors[at] != 0u)
        {
            survivor = at;
            break;
        }
    }
    if ((survivor == alignments) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = corpus + survivor, .other = needle, .bytes = O2_NEEDLE) != 0))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL the sole survivor did not verify against the needle");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  found past the cap: ");
        mmgr_line_decimal(output_line, alignments, 1u);
        mmgr_line_put(output_line, " alignments isolated to 1 in ");
        mmgr_line_decimal(output_line, depth, 1u);
        mmgr_line_put(output_line, " probes, verdict ");
        mmgr_line_put(output_line, (failed == 0) ? "ok" : "FAILS");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(corpus, platform_place_g_program_owner);
    platform_cell_released(survivors, platform_place_g_program_owner);
    return failed;
}

/**
 * @brief Case 2. A flat field errors: no probe prunes, and the composition stops at depth zero.
 *
 * @return 0 where nothing is pruned and no single survivor is claimed, 1 otherwise.
 */
static int o2_case_flat_errors(void)
{
    embed_u8 *const corpus =
        (embed_u8 *)platform_cell_taken(O2_CORPUS, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const embed_word alignments = (O2_CORPUS - O2_NEEDLE) + 1u;
    embed_u8 *const survivors =
        (embed_u8 *)platform_cell_taken(alignments, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int failed = 0;

    if ((corpus == EMBED_NULL) || (survivors == EMBED_NULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    allocation failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(corpus, platform_place_g_program_owner);
        platform_cell_released(survivors, platform_place_g_program_owner);
        return 1;
    }

    // One repeated symbol. The needle matches at every alignment. Every probe agrees everywhere
    // and prunes nothing.
    embed_u8 needle[O2_NEEDLE];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = corpus, .bytes = O2_CORPUS, .val = 'q');
    EMBED_CALL(memor.set, MemoriaCfg, .dst = needle, .bytes = EMBED_SIZEOF(needle), .val = 'q');

    embed_word depth = 0u;
    embed_u64 survivor_sum = 0u;
    const embed_word left = o2_compose(corpus, needle, survivors, alignments, O2_NEEDLE + 1u, &depth, &survivor_sum);

    if (depth != 0u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL a probe was placed on a flat field, depth ");
            mmgr_line_decimal(output_line, depth, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }
    if (left != alignments)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL the flat field pruned ");
            mmgr_line_decimal(output_line, alignments - left, 1u);
            mmgr_line_put(output_line, " of ");
            mmgr_line_decimal(output_line, alignments, 1u);
            mmgr_line_put(output_line, " alignments");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  flat field errors: ");
        mmgr_line_decimal(output_line, left, 1u);
        mmgr_line_put(output_line, " located at depth ");
        mmgr_line_decimal(output_line, depth, 1u);
        mmgr_line_put(output_line, ", verdict ");
        mmgr_line_put(output_line, (failed == 0) ? "ok" : "FAILS");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(corpus, platform_place_g_program_owner);
    platform_cell_released(survivors, platform_place_g_program_owner);
    return failed;
}

/**
 * @brief Case 3. Stopped early, the survivor superset still contains the target.
 *
 * @return 0 where the target is still located after a shallow, incomplete composition, 1 otherwise.
 */
static int o2_case_anytime_superset(void)
{
    embed_u8 *const corpus =
        (embed_u8 *)platform_cell_taken(O2_CORPUS, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const embed_word alignments = (O2_CORPUS - O2_NEEDLE) + 1u;
    embed_u8 *const survivors =
        (embed_u8 *)platform_cell_taken(alignments, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int failed = 0;

    if ((corpus == EMBED_NULL) || (survivors == EMBED_NULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    allocation failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(corpus, platform_place_g_program_owner);
        platform_cell_released(survivors, platform_place_g_program_owner);
        return 1;
    }

    embed_u64 state = 0x0123456789ABCDEFULL;
    o2_fill(corpus, 2u, &state);

    embed_word origin = alignments;
    for (embed_word candidate = 0u; candidate < alignments; candidate += 1u)
    {
        if (orior_naive(corpus, O2_CORPUS, corpus + candidate, O2_NEEDLE) == 1u)
        {
            origin = candidate;
            break;
        }
    }
    if (origin == alignments)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL premise: no unique target in the field");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(corpus, platform_place_g_program_owner);
        platform_cell_released(survivors, platform_place_g_program_owner);
        return 1;
    }

    // Three levels, too few to isolate the target on this field, which the premise check below
    // confirms. The target sits inside a superset larger than one.
    embed_word depth = 0u;
    embed_u64 survivor_sum = 0u;
    const embed_word left = o2_compose(corpus, corpus + origin, survivors, alignments, 3u, &depth, &survivor_sum);

    if (left <= 1u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line,
                          "    FAIL premise: the shallow stop already isolated the target, superset is trivial");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }
    if (survivors[origin] == 0u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line,
                          "    FAIL the target was dropped from the superset by an incomplete composition");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  anytime superset: target still located among ");
        mmgr_line_decimal(output_line, left, 1u);
        mmgr_line_put(output_line, " after ");
        mmgr_line_decimal(output_line, depth, 1u);
        mmgr_line_put(output_line, " probes, verdict ");
        mmgr_line_put(output_line, (failed == 0) ? "ok" : "FAILS");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(corpus, platform_place_g_program_owner);
    platform_cell_released(survivors, platform_place_g_program_owner);
    return failed;
}

/**
 * @brief Case 4. The read cost, reported for a pruning field against a barely pruning one.
 *
 * @return 0 always. The cost is reported and not asserted, since the numbers belong to the fields.
 * @note THE HONEST BOUNDARY. A pruning field collapses the survivors fast. The sum of survivor
 *       counts down the levels stays near twice the universe. A field whose conditions barely prune
 *       runs many levels each reading the majority of the universe. The sum approaches the universe times
 *       the depth and the recursion saves nothing. Both are printed so the boundary is a number.
 */
static int o2_case_cost_boundary(void)
{
    embed_u8 *const corpus =
        (embed_u8 *)platform_cell_taken(O2_CORPUS, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const embed_word alignments = (O2_CORPUS - O2_NEEDLE) + 1u;
    embed_u8 *const survivors =
        (embed_u8 *)platform_cell_taken(alignments, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);

    if ((corpus == EMBED_NULL) || (survivors == EMBED_NULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    allocation failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(corpus, platform_place_g_program_owner);
        platform_cell_released(survivors, platform_place_g_program_owner);
        return 1;
    }

    // Pruning field: a balanced binary alphabet, where each probe removes about half the survivors.
    embed_u64 state = 0x0123456789ABCDEFULL;
    o2_fill(corpus, 2u, &state);
    embed_word prune_origin = alignments;
    for (embed_word candidate = 0u; candidate < alignments; candidate += 1u)
    {
        if (orior_naive(corpus, O2_CORPUS, corpus + candidate, O2_NEEDLE) == 1u)
        {
            prune_origin = candidate;
            break;
        }
    }

    embed_word prune_depth = 0u;
    embed_u64 prune_sum = 0u;
    if (prune_origin != alignments)
    {
        (void)o2_compose(corpus, corpus + prune_origin, survivors, alignments, O2_NEEDLE + 1u, &prune_depth,
                         &prune_sum);
    }

    // Barely pruning field: the least symbol dominates and the needle is all of it. Max
    // alignments agree at max positions and each probe removes few.
    embed_u64 skew_state = 0x0BADC0DE0BADC0DEULL;
    for (embed_word at = 0u; at < O2_CORPUS; at += 1u)
    {
        // Nine tenths the common symbol, one tenth a rare one.
        corpus[at] = (embed_u8)(((o2_next(&skew_state) % 10u) == 0u) ? 1u : 0u);
    }
    embed_u8 common_needle[O2_NEEDLE];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = common_needle, .bytes = EMBED_SIZEOF(common_needle), .val = 0);

    embed_word skew_depth = 0u;
    embed_u64 skew_sum = 0u;
    (void)o2_compose(corpus, common_needle, survivors, alignments, O2_NEEDLE + 1u, &skew_depth, &skew_sum);

    const embed_u64 rescan_prune = (embed_u64)alignments * (embed_u64)prune_depth;
    const embed_u64 rescan_skew = (embed_u64)alignments * (embed_u64)skew_depth;

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  cost, ");
        mmgr_line_decimal(output_line, alignments, 1u);
        mmgr_line_put(output_line, " alignments:");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    pruning field:       ");
        mmgr_line_decimal(output_line, (unsigned long long)prune_sum, 1u);
        mmgr_line_put(output_line, " reads over ");
        mmgr_line_decimal(output_line, prune_depth, 1u);
        mmgr_line_put(output_line, " levels, a re-scan would read ");
        mmgr_line_decimal(output_line, (unsigned long long)rescan_prune, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    barely-pruning field: ");
        mmgr_line_decimal(output_line, (unsigned long long)skew_sum, 1u);
        mmgr_line_put(output_line, " reads over ");
        mmgr_line_decimal(output_line, skew_depth, 1u);
        mmgr_line_put(output_line, " levels, a re-scan would read ");
        mmgr_line_decimal(output_line, (unsigned long long)rescan_skew, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    platform_cell_released(corpus, platform_place_g_program_owner);
    platform_cell_released(survivors, platform_place_g_program_owner);
    return 0;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    int failed = 0;

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  O2 COMPOSITION, a descent resuming from another descent's survivors.\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    failed += o2_case_found_past_cap();
    failed += o2_case_flat_errors();
    failed += o2_case_anytime_superset();
    failed += o2_case_cost_boundary();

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
