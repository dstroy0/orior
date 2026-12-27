
// test_adversarial_joint.c: trichotomy and joint symbols
#include "../../../../../../includes/platform/platform.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "test_adversarial_internal.h"

/**
 * @brief Runs every case and returns how many failed.
 *
 * @return 0 where every case passes, otherwise the count that failed.
 * @note Order matters only in that the differential net runs first. It is the cheapest case that
 *       can fail for the widest set of reasons, and a failure there makes the designed cases below
 *       it easier to read.
 */
/**
 * @brief Case 12. A descent stops, recurses, or errors, and never revisits a state.
 *
 * @return Count of failures.
 *
 * THE TRICHOTOMY IS A CLAIM, AND THIS TEST ATTACKS IT. The guide states that a descent takes
 * one of exactly three branches. It stops when the destroy test fires, it recurses when a level
 * prunes, and it errors, not running at all, when the question is malformed. The fourth branch it denies
 * is cycling, returning to a state already occupied.
 *
 * Each branch is checked separately and the error is checked hardest, because an error that
 * returns zero while having already written to the caller's buffer is indistinguishable from a
 * error that wrote nothing, unless somebody looks at the buffer. Every malformed call below is
 * made against a buffer filled with a sentinel, and the sentinel has to survive.
 *
 * No-revisiting is checked by requiring the placed offsets to be pairwise distinct. A descent that
 * placed the same offset twice would have returned to a state it already occupied, since placing a probe
 * that is already placed leaves the survivor set exactly as it was.
 */
int adversarial_case_trichotomy(void)
{
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  a descent stops, recurses, or errors, and never revisits");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    embed_u8 *const corpus =
        (embed_u8 *)platform_cell_taken(ADVERSARIAL_CORPUS, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u8 needle[16];
    int failed = 0;

    if (corpus == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    allocation failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }

    embed_u64 state = 0xC0FFEEu;
    adversarial_fill_field(corpus, ADVERSARIAL_CORPUS, 6u, &state);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = needle, .src = corpus + 128u, .bytes = EMBED_SIZEOF(needle));

    const embed_word alignments = (ADVERSARIAL_CORPUS - EMBED_SIZEOF(needle)) + 1u;
    embed_u8 *const survivors =
        (embed_u8 *)platform_cell_taken(alignments, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (survivors == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    allocation failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(corpus, platform_place_g_program_owner);
        return 1;
    }

    // ERRORS. Six malformed questions, each against a sentinel filled buffer. The contract is that
    // an errored call returns zero AND writes nothing, and only the second half needs looking for.
    const embed_word sentinel = (embed_word)0xABCDEF01u;
    struct
    {
        const char *what;
        OriorSteerDescent args;
    } errors[6];

    embed_word offsets[ORIOR_STEER_ANCHORS];

    errors[0].what = "null offsets";
    errors[0].args = (OriorSteerDescent){.place = platform_place_g_program_owner,
                                         .offsets = EMBED_NULL,
                                         .count = ORIOR_STEER_ANCHORS,
                                         .corpus = corpus,
                                         .corpus_len = ADVERSARIAL_CORPUS,
                                         .needle = needle,
                                         .needle_len = EMBED_SIZEOF(needle),
                                         .survivors = survivors,
                                         .survivors_length = alignments};
    errors[1].what = "null corpus";
    errors[1].args = (OriorSteerDescent){.place = platform_place_g_program_owner,
                                         .offsets = offsets,
                                         .count = ORIOR_STEER_ANCHORS,
                                         .corpus = EMBED_NULL,
                                         .corpus_len = ADVERSARIAL_CORPUS,
                                         .needle = needle,
                                         .needle_len = EMBED_SIZEOF(needle),
                                         .survivors = survivors,
                                         .survivors_length = alignments};
    errors[2].what = "count over the bound";
    errors[2].args = (OriorSteerDescent){.place = platform_place_g_program_owner,
                                         .offsets = offsets,
                                         .count = ORIOR_STEER_ANCHORS + 1u,
                                         .corpus = corpus,
                                         .corpus_len = ADVERSARIAL_CORPUS,
                                         .needle = needle,
                                         .needle_len = EMBED_SIZEOF(needle),
                                         .survivors = survivors,
                                         .survivors_length = alignments};
    errors[3].what = "needle length zero";
    errors[3].args = (OriorSteerDescent){.place = platform_place_g_program_owner,
                                         .offsets = offsets,
                                         .count = ORIOR_STEER_ANCHORS,
                                         .corpus = corpus,
                                         .corpus_len = ADVERSARIAL_CORPUS,
                                         .needle = needle,
                                         .needle_len = 0u,
                                         .survivors = survivors,
                                         .survivors_length = alignments};
    errors[4].what = "needle longer than corpus";
    errors[4].args = (OriorSteerDescent){.place = platform_place_g_program_owner,
                                         .offsets = offsets,
                                         .count = ORIOR_STEER_ANCHORS,
                                         .corpus = corpus,
                                         .corpus_len = 8u,
                                         .needle = needle,
                                         .needle_len = EMBED_SIZEOF(needle),
                                         .survivors = survivors,
                                         .survivors_length = alignments};
    errors[5].what = "survivor buffer short by one";
    errors[5].args = (OriorSteerDescent){.place = platform_place_g_program_owner,
                                         .offsets = offsets,
                                         .count = ORIOR_STEER_ANCHORS,
                                         .corpus = corpus,
                                         .corpus_len = ADVERSARIAL_CORPUS,
                                         .needle = needle,
                                         .needle_len = EMBED_SIZEOF(needle),
                                         .survivors = survivors,
                                         .survivors_length = alignments - 1u};

    for (embed_word which = 0u; which < 6u; which += 1u)
    {
        for (embed_word at = 0u; at < ORIOR_STEER_ANCHORS; at += 1u)
        {
            offsets[at] = sentinel;
        }

        const embed_word placed = orior_steer_spawn_coarms(&errors[which].args);
        if (placed != 0u)
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "    ");
                mmgr_line_put(output_line, errors[which].what);
                mmgr_line_put(output_line, " ran and placed ");
                mmgr_line_decimal(output_line, placed, 1u);
                mmgr_line_put(output_line, ": FAILS");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            failed += 1;
        }
        for (embed_word at = 0u; at < ORIOR_STEER_ANCHORS; at += 1u)
        {
            if (offsets[at] != sentinel)
            {
                {
                    VerbaLinea *const output_line = platform_line_out();
                    mmgr_line_put(output_line, "    ");
                    mmgr_line_put(output_line, errors[which].what);
                    mmgr_line_put(output_line, " wrote to the caller's buffer: FAILS");
                    mmgr_line_ch(output_line, '\n');
                    platform_line_out_ended();
                }
                failed += 1;
                break;
            }
        }
    }

    // A null argument pointer is the seventh error and cannot be expressed in the table above.
    if (orior_steer_spawn_coarms(EMBED_NULL) != 0u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    a null argument pointer ran: FAILS");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += 1;
    }

    // RECURSES, and NEVER REVISITS. A well formed call places distinct offsets. Forcing full depth
    // takes the branch that ignores the destroy test, the recursing branch by construction.
    const embed_word forced = ORIOR_STEER_CALL(
        orior_steer_spawn_coarms, OriorSteerDescent, .place = platform_place_g_program_owner, .offsets = offsets,
        .count = ORIOR_STEER_ANCHORS, .corpus = corpus, .corpus_len = ADVERSARIAL_CORPUS, .needle = needle,
        .needle_len = EMBED_SIZEOF(needle), .survivors = survivors, .survivors_length = alignments, .sample_stride = 1u,
        .force_full_depth = 1);

    for (embed_word at = 0u; at < forced; at += 1u)
    {
        for (embed_word seen = 0u; seen < at; seen += 1u)
        {
            if (offsets[at] == offsets[seen])
            {
                {
                    VerbaLinea *const output_line = platform_line_out();
                    mmgr_line_put(output_line, "    offset ");
                    mmgr_line_decimal(output_line, offsets[at], 1u);
                    mmgr_line_put(output_line, " placed twice, a state was revisited: FAILS");
                    mmgr_line_ch(output_line, '\n');
                    platform_line_out_ended();
                }
                failed += 1;
            }
        }
        if (offsets[at] >= EMBED_SIZEOF(needle))
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "    offset ");
                mmgr_line_decimal(output_line, offsets[at], 1u);
                mmgr_line_put(output_line, " lies outside the needle: FAILS");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            failed += 1;
        }
    }

    // STOPS. Honoring the destroy test can only place fewer, never more.
    const embed_word stopped =
        ORIOR_STEER_CALL(orior_steer_spawn_coarms, OriorSteerDescent, .place = platform_place_g_program_owner,
                         .offsets = offsets, .count = ORIOR_STEER_ANCHORS, .corpus = corpus,
                         .corpus_len = ADVERSARIAL_CORPUS, .needle = needle, .needle_len = EMBED_SIZEOF(needle),
                         .survivors = survivors, .survivors_length = alignments, .sample_stride = 1u);

    if (stopped > forced)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    stopping placed more than forcing: FAILS");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += 1;
    }
    if (forced > ORIOR_STEER_ANCHORS)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    forcing exceeded the compile time bound: FAILS");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += 1;
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    errored 7 malformed questions, recursed to ");
        mmgr_line_decimal(output_line, forced, 1u);
        mmgr_line_put(output_line, " distinct offsets, stopped at ");
        mmgr_line_decimal(output_line, stopped, 1u);
        mmgr_line_put(output_line, ", verdict ");
        mmgr_line_put(output_line, (failed == 0) ? "ok" : "FAILS");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    platform_cell_released(survivors, platform_place_g_program_owner);
    platform_cell_released(corpus, platform_place_g_program_owner);
    return failed;
}

/**
 * @brief The symbol at one joint position, corpus first and needle after it.
 *
 * @param[in] joint    Both sides [BORROWS].
 * @param[in] position Joint position.
 * @return             The symbol stored there.
 */
static embed_u32 adversarial_joint_symbol(const AdversarialJointSymbols *joint, embed_word position)
{
    if (position < joint->corpus_length)
    {
        return joint->corpus[position];
    }
    return joint->needle[position - joint->corpus_length];
}

/** @brief Equality between two joint positions, the oracle orior_field_pair_project queries. */
static int adversarial_same_joint(const void *field, embed_word left, embed_word right)
{
    const AdversarialJointSymbols *const joint = (const AdversarialJointSymbols *)field;

    return (adversarial_joint_symbol(joint, left) == adversarial_joint_symbol(joint, right)) ? 1 : 0;
}

/** @brief Equality between two positions of one symbol array, for projecting one side alone. */
static int adversarial_same_symbol(const void *field, embed_word left, embed_word right)
{
    const embed_u32 *const symbols = (const embed_u32 *)field;

    return (symbols[left] == symbols[right]) ? 1 : 0;
}

/**
 * @brief Exact occurrences of a needle of 32 bit symbols, found by comparing the symbols directly.
 *
 * @param[in] corpus        Symbols searched [BORROWS].
 * @param[in] corpus_length How many.
 * @param[in] needle        Symbols searched for [BORROWS].
 * @param[in] needle_length How many. Non-zero.
 * @return                  Alignments where every symbol agrees.
 * @note The truth both projected routes answer to. It shares no code with the projection or with the
 *       byte engine, and that makes agreement with it agreement between two independent routes.
 */
embed_word adversarial_count_symbols(const embed_u32 *corpus, embed_word corpus_length, const embed_u32 *needle,
                                     embed_word needle_length)
{
    embed_word found = 0u;

    for (embed_word at = 0u; (at + needle_length) <= corpus_length; at += 1u)
    {
        embed_word offset = 0u;

        while ((offset < needle_length) && (corpus[at + offset] == needle[offset]))
        {
            offset += 1u;
        }
        if (offset == needle_length)
        {
            found += 1u;
        }
    }
    return found;
}

/**
 * @brief Counts through two separate projections, one per side. THE BROKEN CONSTRUCTION.
 *
 * @return 1 where both projections ran and `count` was written, 0 where either errored.
 * @note Retained in the suite as the negative control. A case that cannot show this route
 *       losing an occurrence cannot show the joint route recovering one.
 */
int adversarial_count_apart(const embed_u32 *corpus, embed_word corpus_length, const embed_u32 *needle,
                            embed_word needle_length, embed_u8 *corpus_ranks, embed_u8 *needle_ranks,
                            const AdversarialClassBuffers *buffers, embed_word *count)
{
    const OriorFieldProjection corpus_side = {.same_in_field = adversarial_same_symbol,
                                              .field = corpus,
                                              .length = corpus_length,
                                              .ranks = corpus_ranks,
                                              .class_of_position = buffers->class_of_position,
                                              .members_in_class = buffers->members_in_class,
                                              .rarity_place_of_class = buffers->rarity_place_of_class,
                                              .classes_length = buffers->classes_length};
    const OriorFieldProjection needle_side = {.same_in_field = adversarial_same_symbol,
                                              .field = needle,
                                              .length = needle_length,
                                              .ranks = needle_ranks,
                                              .class_of_position = buffers->class_of_position,
                                              .members_in_class = buffers->members_in_class,
                                              .rarity_place_of_class = buffers->rarity_place_of_class,
                                              .classes_length = buffers->classes_length};

    const int corpus_projected = orior_field_project(&corpus_side);
    const int needle_projected = orior_field_project(&needle_side);

    if ((corpus_projected == 0) || (needle_projected == 0))
    {
        return 0;
    }
    *count = orior_steer_count(corpus_ranks, corpus_length, needle_ranks, needle_length, 1);
    return 1;
}

/**
 * @brief Counts through orior_field_pair_project, which numbers both sides in one population.
 *
 * @return 1 where the projection ran and `count` and `distinct` were written, 0 where it errored.
 */
int adversarial_count_together(const embed_u32 *corpus, embed_word corpus_length, const embed_u32 *needle,
                               embed_word needle_length, embed_u8 *corpus_ranks, embed_u8 *needle_ranks,
                               const AdversarialClassBuffers *buffers, embed_word *count, embed_word *distinct)
{
    const AdversarialJointSymbols joint = {.corpus = corpus, .corpus_length = corpus_length, .needle = needle};
    const OriorFieldPairProjection both = {.same_in_field = adversarial_same_joint,
                                           .field = &joint,
                                           .corpus_length = corpus_length,
                                           .needle_length = needle_length,
                                           .corpus_ranks = corpus_ranks,
                                           .needle_ranks = needle_ranks,
                                           .class_of_position = buffers->class_of_position,
                                           .members_in_class = buffers->members_in_class,
                                           .rarity_place_of_class = buffers->rarity_place_of_class,
                                           .classes_length = buffers->classes_length,
                                           .distinct = distinct};

    const int projected = orior_field_pair_project(&both);

    if (projected == 0)
    {
        return 0;
    }
    *count = orior_steer_count(corpus_ranks, corpus_length, needle_ranks, needle_length, 1);
    return 1;
}
