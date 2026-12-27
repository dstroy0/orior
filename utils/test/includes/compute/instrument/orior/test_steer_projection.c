
// test_steer_projection.c: projection and type agreement, and main
#include "../../../../../../includes/platform/platform.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "test_steer_internal.h"

/**
 * @brief Grades the projection under a predicate that is not transitive.
 *
 * @return Count of failures.
 *
 * THE CASE THAT WAS SILENTLY WRONG. Classes are the transitive closure of the predicate.
 * Agreement must imply a shared rank even where the predicate chains. The check builds a chain,
 * 0 1 2 3 4, where each value agrees with its neighbors at a tolerance of 2 and the ends do not
 * agree with each other at all. The closure is one component. Every position must carry one rank.
 *
 * A grouping that stopped at the first matching representative would have produced more than one
 * class here, and a rank probe built on it would have refuted an alignment containing a true
 * occurrence. This asserts the closure and not the first match, the difference between
 * useless and wrong.
 */
static int check_projection_closes(void)
{
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  PROJECTION UNDER A PREDICATE THAT IS NOT TRANSITIVE.\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    int failed = 0;
    const embed_word length = 5u;
    const embed_u32 chain[5] = {0u, 1u, 2u, 3u, 4u};
    embed_u8 ranks[5];
    embed_u32 class_of[5];
    embed_u32 members[5];
    embed_u32 place[5];
    embed_word classes = 0u;

    const OriorFieldProjection loose = {
        near_same_in_field, chain, length, ranks, class_of, members, place, length, &classes};

    if (orior_field_project(&loose) == 0)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the projection errored on the chain: FAILS");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }

    // The ends disagree, and that makes the predicate non-transitive and not merely coarse.
    if (near_same_in_field(chain, 0u, 4u) != 0)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the chain ends agree. This is not the case under test: FAILS");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += 1;
    }

    embed_word differing = 0u;
    for (embed_word at = 1u; at < length; at += 1u)
    {
        if (ranks[at] != ranks[0])
        {
            differing += 1u;
        }
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_right(output_line, "chain of 5, tolerance 2, classes", 38u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, classes, 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "1", 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, (classes == 1u) ? "closed" : "SPLIT", 10u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    failed += (classes == 1u) ? 0 : 1;

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_right(output_line, "positions carrying a different rank", 38u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, differing, 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "0", 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, (differing == 0u) ? "sound" : "UNSOUND", 10u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    failed += (differing == 0u) ? 0 : 1;

    // A FIELD WITH MORE CLASSES THAN A BYTE RANK CAN NAME MUST BE ERROR AND NOT DEGRADED. The
    // degradation it replaces was measured: the overflow was decided at discovery, before
    // the rarity sort. The merged set was chosen by arrival order, and since a rare class arrives
    // late the overflow ate the rarest classes. Two fields with identical histograms merged sets
    // whose mean occupancies differed by a factor of 8.5. Erroring is checked here because a silent
    // degradation is indistinguishable from a good projection at the call site.
    const embed_word wide_len = 400u;
    embed_u32 *const wide = (embed_u32 *)platform_cell_taken(wide_len * EMBED_SIZEOF(embed_u32),
                                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u8 *const wide_ranks =
        (embed_u8 *)platform_cell_taken(wide_len, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u32 *const wide_class_of = (embed_u32 *)platform_cell_taken(
        wide_len * EMBED_SIZEOF(embed_u32), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u32 *const wide_members = (embed_u32 *)platform_cell_taken(
        wide_len * EMBED_SIZEOF(embed_u32), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u32 *const wide_place = (embed_u32 *)platform_cell_taken(
        wide_len * EMBED_SIZEOF(embed_u32), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);

    if ((wide == EMBED_NULL) || (wide_ranks == EMBED_NULL) || (wide_class_of == EMBED_NULL) ||
        (wide_members == EMBED_NULL) || (wide_place == EMBED_NULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  allocation failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += 1;
    }
    else
    {
        for (embed_word at = 0u; at < wide_len; at += 1u)
        {
            wide[at] = (embed_u32)at;
        }

        embed_word wide_classes = 0u;
        const OriorFieldProjection wide_args = {sample_same_in_field, wide,       wide_len, wide_ranks,   wide_class_of,
                                                wide_members,         wide_place, wide_len, &wide_classes};
        const int elapsed = orior_field_project(&wide_args);

        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_right(output_line, "400 classes, counted not capped", 38u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, wide_classes, 8u);
            mmgr_line_put(output_line, " ");
            mmgr_line_put_right(output_line, "400", 8u);
            mmgr_line_put(output_line, " ");
            mmgr_line_put_right(output_line, ((elapsed != 0) && (wide_classes == wide_len)) ? "ok" : "FAILS", 10u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += ((elapsed != 0) && (wide_classes == wide_len)) ? 0 : 1;

        // THE RAREST 255 RETAIN THEIR OWN RANKS AND THE COMMONEST MERGE. Every class here contains one
        // member. Ties break by class index and the first 255 positions take ranks 0 to 254 while
        // the rest share 255. The form this replaced capped during discovery and merged by ARRIVAL,
        // which on a natural field eats the rarest classes instead of the commonest.
        embed_word distinct_ranks = 0u;
        int seen[256];
        for (embed_word index = 0u; index < 256u; index += 1u)
        {
            seen[index] = 0;
        }
        for (embed_word at = 0u; at < wide_len; at += 1u)
        {
            if (seen[wide_ranks[at]] == 0)
            {
                seen[wide_ranks[at]] = 1;
                distinct_ranks += 1u;
            }
        }

        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_right(output_line, "ranks used, rarest separated", 38u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, distinct_ranks, 8u);
            mmgr_line_put(output_line, " ");
            mmgr_line_put_right(output_line, "256", 8u);
            mmgr_line_put(output_line, " ");
            mmgr_line_put_right(output_line, (distinct_ranks == 256u) ? "ok" : "FAILS", 10u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += (distinct_ranks == 256u) ? 0 : 1;
    }

    platform_cell_released(wide, platform_place_g_program_owner);
    platform_cell_released(wide_ranks, platform_place_g_program_owner);
    platform_cell_released(wide_class_of, platform_place_g_program_owner);
    platform_cell_released(wide_members, platform_place_g_program_owner);
    platform_cell_released(wide_place, platform_place_g_program_owner);

    // A ERROR WRITES NOTHING, AND THAT IS CHECKED BY PLANTING A SENTINEL. Fail closed means a
    // request that cannot be met changes no state. The undersize path used to zero `distinct` while
    // the null and zero-length paths left it alone. A caller could not distinguish an errored zero from a
    // measured zero. The realistic caller error sizes the buffers by an expected class count
    // and not by `length`, which passes over buffers correct for the field they had in mind.
    {
        const embed_word sentinel_count = 43981u;
        embed_word planted = sentinel_count;
        const OriorFieldProjection undersize = {near_same_in_field, chain,   length, ranks, class_of, members, place,
                                                length - 1u,        &planted};

        const int error = orior_field_project(&undersize);

        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_right(output_line, "buffers one short, errored", 38u);
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                const embed_i64 linea_value = (embed_i64)(error);
                mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_right(output_line, linea_piece, 8u);
            }
            mmgr_line_put(output_line, " ");
            mmgr_line_put_right(output_line, "0", 8u);
            mmgr_line_put(output_line, " ");
            mmgr_line_put_right(output_line, (error == 0) ? "errored" : "RAN", 10u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += (error == 0) ? 0 : 1;

        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_right(output_line, "and distinct left untouched", 38u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, planted, 8u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, sentinel_count, 8u);
            mmgr_line_put(output_line, " ");
            mmgr_line_put_right(output_line, (planted == sentinel_count) ? "ok" : "WROTE", 10u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += (planted == sentinel_count) ? 0 : 1;
    }

    // The exact predicate on the same field must NOT collapse, or the check above would pass for
    // the wrong reason: a projection that always returned one class would satisfy it.
    embed_word exact_classes = 0u;
    const OriorFieldProjection strict = {sample_same_in_field, chain, length, ranks, class_of, members, place, length,
                                         &exact_classes};

    if (orior_field_project(&strict) == 0)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the projection errored on the exact predicate: FAILS");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += 1;
    }
    else
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_right(output_line, "same field, exact predicate, classes", 38u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, exact_classes, 8u);
            mmgr_line_put(output_line, " ");
            mmgr_line_put_right(output_line, "5", 8u);
            mmgr_line_put(output_line, " ");
            mmgr_line_put_right(output_line, (exact_classes == 5u) ? "distinct" : "FAILS", 10u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += (exact_classes == 5u) ? 0 : 1;
    }
    return failed;
}

/**
 * @brief Grades the any-type path against the byte path, and the projection against the truth.
 *
 * @return Count of failures.
 *
 * TWO CLAIMS, AND ONLY THE SECOND COULD BE WRONG.
 *
 * First, that reaching a byte field through an equality oracle places the SAME offsets as reading it
 * as bytes. The oracle hides only the representation. A different answer would mean
 * the byte path was using something the proof does not license.
 *
 * Second, that projecting a field of any symbol type onto rarity ranks preserves soundness. Two
 * positions carrying the same symbol necessarily carry the same rank. Rank disagreement proves
 * symbol disagreement and a rank probe is a necessary condition. Rank agreement proves nothing,
 * and survivors therefore still reach an exact compare. The check is therefore NOT that the projected
 * count equals the true count: it is that the projected engine loses no true occurrence, the
 * only claim soundness makes. A projection that lost one would be a broken necessary condition
 * and the whole construction with it.
 *
 * The 32 bit sample field is here because a byte engine cannot read it at all. If the projection
 * works the sample field searches at full speed on the same loop bytes use, the point.
 */
static int check_any_type_agrees(void)
{
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  ANY SYMBOL TYPE, AGAINST THE BYTE PATH AND AGAINST THE TRUTH.\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    int failed = 0;
    const embed_word length = 16384u;
    embed_u8 *const corpus =
        (embed_u8 *)platform_cell_taken(length, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (corpus == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  allocation failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }
    build_skewed_field(corpus, length);

    embed_u8 needle[24];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = needle, .src = corpus + 2048u, .bytes = EMBED_SIZEOF(needle));

    const embed_word alignments = (length - EMBED_SIZEOF(needle)) + 1u;
    embed_u8 *const survivors =
        (embed_u8 *)platform_cell_taken(alignments, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (survivors == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  allocation failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(corpus, platform_place_g_program_owner);
        return 1;
    }

    embed_word by_bytes[ORIOR_STEER_ANCHORS];
    const embed_word placed_bytes =
        ORIOR_STEER_CALL(orior_steer_spawn_coarms, OriorSteerDescent, .place = platform_place_g_program_owner,
                         .offsets = by_bytes, .count = ORIOR_STEER_ANCHORS, .corpus = corpus, .corpus_len = length,
                         .needle = needle, .needle_len = EMBED_SIZEOF(needle), .survivors = survivors,
                         .survivors_length = alignments, .sample_stride = 1u);

    const ByteField byte_field = {corpus, needle};
    const OriorField as_any = {byte_same_at, &byte_field, alignments, EMBED_SIZEOF(needle)};

    embed_word by_oracle[ORIOR_STEER_ANCHORS];
    const embed_word placed_oracle =
        ORIOR_STEER_CALL(orior_steer_spawn_coarms, OriorSteerDescent, .place = platform_place_g_program_owner,
                         .offsets = by_oracle, .count = ORIOR_STEER_ANCHORS, .survivors = survivors,
                         .survivors_length = alignments, .sample_stride = 1u, .any = &as_any);

    if (placed_bytes != placed_oracle)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the oracle placed ");
            mmgr_line_decimal(output_line, placed_oracle, 1u);
            mmgr_line_put(output_line, " where bytes placed ");
            mmgr_line_decimal(output_line, placed_bytes, 1u);
            mmgr_line_put(output_line, ": FAILS");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += 1;
    }
    else
    {
        embed_word differing = 0u;
        for (embed_word index = 0u; index < placed_bytes; index += 1u)
        {
            if (by_bytes[index] != by_oracle[index])
            {
                differing += 1u;
            }
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_right(output_line, "offsets placed, bytes against oracle", 38u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, placed_bytes, 8u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, placed_oracle, 8u);
            mmgr_line_put(output_line, " ");
            mmgr_line_put_right(output_line, (differing == 0u) ? "identical" : "DIFFER", 10u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += (differing == 0u) ? 0 : 1;
    }

    // A field no byte engine can read. Projected to ranks it becomes one that every byte engine can.
    const embed_word sample_len = 4096u;
    embed_u32 *const samples = (embed_u32 *)platform_cell_taken(
        sample_len * EMBED_SIZEOF(embed_u32), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (samples == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  allocation failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(survivors, platform_place_g_program_owner);
        platform_cell_released(corpus, platform_place_g_program_owner);
        return 1;
    }

    embed_u64 state = 0x5EEDu;
    for (embed_word at = 0u; at < sample_len; at += 1u)
    {
        state = (state * 6364136223846793005ULL) + 1442695040888963407ULL;

        // Six distinct values at wildly different rates, each far outside a byte. The rarity
        // ordering has something to order and no byte engine could have read them.
        const embed_u32 roll = (embed_u32)(state >> 33) % 1000u;
        if (roll < 500u)
        {
            samples[at] = 0xDEADBEEFu;
        }
        else if (roll < 800u)
        {
            samples[at] = 0xFEEDFACEu;
        }
        else if (roll < 950u)
        {
            samples[at] = 0x0BADC0DEu;
        }
        else if (roll < 990u)
        {
            samples[at] = 0xCAFEBABEu;
        }
        else if (roll < 999u)
        {
            samples[at] = 0x8BADF00Du;
        }
        else
        {
            samples[at] = 0xABADCAFEu;
        }
    }

    embed_u32 sample_needle[8];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = sample_needle, .src = samples + 1024u,
               .bytes = EMBED_SIZEOF(sample_needle));

    const embed_word sample_needle_len = EMBED_SIZEOF(sample_needle) / EMBED_SIZEOF(sample_needle[0]);
    const embed_word sample_alignments = (sample_len - sample_needle_len) + 1u;

    const SampleField sample_field = {samples, sample_needle};
    const OriorField sample_any = {sample_same_at, &sample_field, sample_alignments, sample_needle_len};

    // The true count, taken through the oracle alone with no projection and no probes. This is what
    // the projected engine is graded against.
    embed_word truth = 0u;
    for (embed_word at = 0u; at < sample_alignments; at += 1u)
    {
        embed_word agreed = 0u;
        while (agreed < sample_needle_len)
        {
            if (sample_same_at(&sample_field, at + agreed, agreed) == 0)
            {
                break;
            }
            agreed += 1u;
        }
        if (agreed == sample_needle_len)
        {
            truth += 1u;
        }
    }

    embed_u8 *const ranks =
        (embed_u8 *)platform_cell_taken(sample_len, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u32 *const class_of = (embed_u32 *)platform_cell_taken(
        sample_len * EMBED_SIZEOF(embed_u32), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u32 *const members = (embed_u32 *)platform_cell_taken(
        sample_len * EMBED_SIZEOF(embed_u32), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u32 *const place = (embed_u32 *)platform_cell_taken(sample_len * EMBED_SIZEOF(embed_u32),
                                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_word classes = 0u;
    if ((ranks == EMBED_NULL) || (class_of == EMBED_NULL) || (members == EMBED_NULL) || (place == EMBED_NULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  allocation failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(ranks, platform_place_g_program_owner);
        platform_cell_released(class_of, platform_place_g_program_owner);
        platform_cell_released(members, platform_place_g_program_owner);
        platform_cell_released(place, platform_place_g_program_owner);
        platform_cell_released(samples, platform_place_g_program_owner);
        platform_cell_released(survivors, platform_place_g_program_owner);
        platform_cell_released(corpus, platform_place_g_program_owner);
        return 1;
    }

    const OriorFieldProjection sample_projection = {
        sample_same_in_field, samples, sample_len, ranks, class_of, members, place, sample_len, &classes};

    if (orior_field_project(&sample_projection) == 0)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the projection errored on the sample field: FAILS");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += 1;
    }
    else
    {
        embed_u8 rank_needle[8];
        for (embed_word at = 0u; at < sample_needle_len; at += 1u)
        {
            rank_needle[at] = ranks[1024u + at];
        }

        // The projected field run on the ordinary byte engine, the whole point: a 32 bit
        // alphabet reaching the same loop bytes use, AVX2 scan included.
        const embed_word projected = orior_naive(ranks, sample_len, rank_needle, sample_needle_len);

        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_right(output_line, "classes found, true count", 38u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, classes, 8u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, truth, 8u);
            mmgr_line_put(output_line, " ");
            mmgr_line_put_right(output_line, (classes == 6u) ? "ok" : "CLASSES", 10u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += (classes == 6u) ? 0 : 1;

        // SOUNDNESS IS THE CLAIM, AND THE CLAIM IS ONE SIDED. The projected engine may return MORE than the
        // truth, because two symbols sharing a rank survive a rank probe. It may never return less,
        // because same symbol implies same rank. Fewer would mean a true occurrence was lost and the
        // necessary condition was not one.
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_right(output_line, "projected survivors, never below truth", 38u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, projected, 8u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, truth, 8u);
            mmgr_line_put(output_line, " ");
            mmgr_line_put_right(output_line, (projected >= truth) ? "sound" : "UNSOUND", 10u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += (projected >= truth) ? 0 : 1;
    }

    platform_cell_released(ranks, platform_place_g_program_owner);
    platform_cell_released(samples, platform_place_g_program_owner);
    platform_cell_released(survivors, platform_place_g_program_owner);
    platform_cell_released(corpus, platform_place_g_program_owner);
    return failed;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    embed_u8 *corpus =
        (embed_u8 *)platform_cell_taken(STEER_CORPUS, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (corpus == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  allocation failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }
    build_skewed_field(corpus, STEER_CORPUS);

    /* The needle is taken FROM the field. It occurs at least once and the counts are not all
     * zero. A needle that never occurs grades the rejection path only and never the verification
     * path, and the two are where the arms could disagree. */
    embed_u8 needle[64];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = needle, .src = corpus + 4096u, .bytes = EMBED_SIZEOF(needle));

    OriorFieldCensus census;
    orior_field_census(corpus, STEER_CORPUS, &census);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  field: ");
        mmgr_line_decimal(output_line, STEER_CORPUS, 1u);
        mmgr_line_put(output_line, " bytes, ");
        mmgr_line_decimal(output_line, census.distinct, 1u);
        mmgr_line_put(output_line, " distinct symbols, prefers ");
        mmgr_line_put(output_line, orior_steer_prefers_free(&census) ? "free order" : "short circuiting");
        mmgr_line_put(output_line, " arm");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    int failed = 0;
    failed += check_counts_agree(corpus, STEER_CORPUS, needle);
    failed += check_ordering_pays(corpus, STEER_CORPUS, needle, EMBED_SIZEOF(needle));
    failed += check_dispatch_exact();
    failed += check_exact_matches_double();
    failed += check_arm_is_wired(corpus, STEER_CORPUS, needle, EMBED_SIZEOF(needle));
    failed += check_any_type_agrees();
    failed += check_projection_closes();

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  ARMS, EYES AND COARMS, spawned and swept against a reference count.");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    failed += grade_field("synthetic skewed", corpus, STEER_CORPUS);

    // THE CORPUS FAMILY AND NOT ONE CORPUS. The ordering was built against the field
    // above, and a route graded only there reports the tuning instead of the route. These three
    // span what a byte field can be: no structure to find, rarity that varies, and a field that
    // repeats. A route that pays on one of them and costs on another is a route with a domain, and
    // the domain is what a reader needs.
    embed_u8 *swept =
        (embed_u8 *)platform_cell_taken(STEER_CORPUS, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (swept == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  allocation failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(corpus, platform_place_g_program_owner);
        return 1;
    }
    for (CorpusType type = CORPUS_UNIFORM; type <= CORPUS_PERIODIC; type += 1)
    {
        bench_build_bytes(swept, STEER_CORPUS, type, 0x5EEDu + (embed_u64)type);
        failed += grade_field(bench_corpus_name(type), swept, STEER_CORPUS);
    }
    platform_cell_released(swept, platform_place_g_program_owner);

    /* A REAL NATURAL OBJECT AND NOT A GENERATOR. Everything above runs on bytes this file wrote,
     * which share whatever structure the generator happens to have. English prose is a field
     * nobody here designed: its character frequencies span three decades, it repeats at no fixed
     * period, and its correlations between positions are real and not planted. The license
     * text is tracked in this repository. The grader needs no network and no dataset fetch and
     * runs from a fresh clone. */
    embed_word natural_len = 0u;
    embed_u8 *natural = read_whole_file(ORIOR_SOURCE_ROOT "/LICENSES/AGPL-3.0-or-later.txt", &natural_len);
    if (natural != EMBED_NULL)
    {
        failed += grade_field("natural, AGPL English text", natural, natural_len);
        platform_cell_released(natural, platform_place_g_program_owner);
    }
    else
    {
        // A FAILURE AND NOT A SKIP. The path is compiled in. The file is either there or the
        // repository is not what this binary was built against. Printing a skip and returning zero
        // is how the natural field went ungraded without anybody being informed.
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "\n  natural field absent at ");
            mmgr_line_put(output_line, ORIOR_SOURCE_ROOT "/LICENSES/AGPL-3.0-or-later.txt");
            mmgr_line_put(output_line, ", FAILS");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += 1;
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
    return (failed == 0) ? 0 : 1;
}
