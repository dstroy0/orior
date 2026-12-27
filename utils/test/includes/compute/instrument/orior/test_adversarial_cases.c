
// test_adversarial_cases.c: the adversarial cases: nets, overlaps, boundaries, symbols
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "test_adversarial_internal.h"

/**
 * @brief Next value of the generator, letting a failing case reduce from its printed seed alone.
 *
 * @param[in,out] state Generator state, advanced in place [BORROWS].
 * @return              A value in the low 32 bits.
 * @note Its own generator instead of rand(), because a case that cannot be reproduced from a
 *       printed seed on another machine is not a case anyone can act on.
 */
embed_u32 adversarial_next(embed_u64 *const state)
{
    *state = (*state * 6364136223846793005ULL) + 1442695040888963407ULL;
    return (embed_u32)(*state >> 33);
}

/**
 * @brief Fills a corpus whose symbol skew is chosen, from flat to a single repeated value.
 *
 * @param[out] corpus     Bytes to fill [BORROWS].
 * @param[in]  corpus_len How many.
 * @param[in]  alphabet   Distinct values to draw from, at least one.
 * @param[in]  state      Generator state, advanced in place [BORROWS].
 * @note An alphabet of one produces a constant field, the degenerate case every rule here
 *       has to survive.
 * @note NOT A COPY OF CORPUS_SKEWED, checked against bench_corpora.c before this note was written.
 *       This draws uniformly over an alphabet of N. The knob is the SIZE of the alphabet and the
 *       distribution over it is flat. CORPUS_SKEWED draws uniformly over 256 and maps the result
 *       through a table where each successive symbol takes half the space left, giving a fixed
 *       dyadic skew over 27 symbols with no knob at all. Neither can produce the other. Folding this
 *       onto CORPUS_SKEWED would lose the whole sweep, the constant field at alphabet one included,
 *       the case the line above exists for.
 * @note adversarial_next stays for the same type of reason. bench_build_bytes takes a seed and fills
 *       a corpus, and this suite draws alphabet sizes, needle lengths and origins from one stream, and
 *       a failing case reduces from its printed seed. bench_corpora exports no general generator to
 *       draw those from.
 */
void adversarial_fill_field(embed_u8 *const corpus, const embed_word corpus_len, const embed_u32 alphabet,
                            embed_u64 *const state)
{
    for (embed_word at = 0u; at < corpus_len; at += 1u)
    {
        corpus[at] = (embed_u8)(adversarial_next(state) % alphabet);
    }
}

/**
 * @brief Grades one field and needle against the reference arm, both steered and unsteered.
 *
 * @param[in]  corpus     Bytes to search [BORROWS].
 * @param[in]  corpus_len How many.
 * @param[in]  needle     Bytes to find [BORROWS].
 * @param[in]  needle_len How many.
 * @param[in]  label      What to print on a failure. Never null.
 * @return                0 where every arm agrees with the reference, 1 otherwise.
 * @note The reference is orior_naive and the comparison is EXACT. Counts are integers, and a
 *       tolerance here would be a defect.
 */
static int adversarial_grade_against_reference(const embed_u8 *const corpus, const embed_word corpus_len,
                                               const embed_u8 *const needle, const embed_word needle_len,
                                               const char *const label)
{
    const embed_word expected = orior_naive(corpus, corpus_len, needle, needle_len);
    const embed_word unsteered = orior_steer_count(corpus, corpus_len, needle, needle_len, 0);
    const embed_word steered = orior_steer_count(corpus, corpus_len, needle, needle_len, 1);
    int failed = 0;

    if (unsteered != expected)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL ");
            mmgr_line_put(output_line, label);
            mmgr_line_put(output_line, ": unsteered ");
            mmgr_line_decimal(output_line, unsteered, 1u);
            mmgr_line_put(output_line, " against reference ");
            mmgr_line_decimal(output_line, expected, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }
    if (steered != expected)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL ");
            mmgr_line_put(output_line, label);
            mmgr_line_put(output_line, ": steered ");
            mmgr_line_decimal(output_line, steered, 1u);
            mmgr_line_put(output_line, " against reference ");
            mmgr_line_decimal(output_line, expected, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }
    return failed;
}

/**
 * @brief Case 1. Every arm agrees with the reference across seeds, skews, lengths and origins.
 *
 * @return 0 where every row agrees, 1 otherwise.
 * @note DIFFERENTIAL. No expected count is written down; the reference supplies it. Needles are
 *       drawn FROM the corpus for max rows, because a needle that never occurs exercises only the
 *       rejection path and the interesting failures are in counting the occurrences that exist.
 */
int adversarial_case_differential_net(void)
{
    embed_u8 *const corpus =
        (embed_u8 *)platform_cell_taken(ADVERSARIAL_CORPUS, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u8 needle[ADVERSARIAL_NEEDLE];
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

    for (embed_u32 seed = 0u; seed < ADVERSARIAL_SEEDS; seed += 1u)
    {
        embed_u64 state = 0x9E3779B97F4A7C15ULL ^ (embed_u64)seed;
        const embed_u32 alphabet = 1u + (adversarial_next(&state) % ADVERSARIAL_SYMBOLS);
        const embed_word needle_len = 1u + (embed_word)(adversarial_next(&state) % ADVERSARIAL_NEEDLE);

        adversarial_fill_field(corpus, ADVERSARIAL_CORPUS, alphabet, &state);

        // Three rows in four take the needle from the corpus. Occurrences exist to be counted.
        if ((seed % 4u) != 0u)
        {
            const embed_word origin = (embed_word)(adversarial_next(&state) % (ADVERSARIAL_CORPUS - needle_len));
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = needle, .src = corpus + origin, .bytes = needle_len);
        }
        else
        {
            for (embed_word at = 0u; at < needle_len; at += 1u)
            {
                needle[at] = (embed_u8)(adversarial_next(&state) % alphabet);
            }
        }

        char label[64];
        {
            VerbaLinea buffer_line = mmgr_line_over(label, EMBED_SIZEOF(label));
            mmgr_line_put(&buffer_line, "seed ");
            mmgr_line_decimal(&buffer_line, seed, 1u);
            mmgr_line_put(&buffer_line, " alphabet ");
            mmgr_line_decimal(&buffer_line, alphabet, 1u);
            mmgr_line_put(&buffer_line, " needle ");
            mmgr_line_decimal(&buffer_line, needle_len, 1u);
            (void)mmgr_line_finish(&buffer_line);
        }
        failed += adversarial_grade_against_reference(corpus, ADVERSARIAL_CORPUS, needle, needle_len, label);
    }

    platform_cell_released(corpus, platform_place_g_program_owner);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, ADVERSARIAL_SEEDS, 1u);
        mmgr_line_put(output_line, " seeds against the reference, verdict ");
        mmgr_line_put(output_line, (failed == 0) ? "ok" : "FAILS");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (failed == 0) ? 0 : 1;
}

/**
 * @brief Case 2. Overlapping occurrences, where a count that skips after a match goes wrong.
 *
 * @return 0 where every row matches its derived count, 1 otherwise.
 * @note The expected counts are derived by hand from the definition instead of read off a run.
 *       "aaa" in five a's occupies alignments 0, 1 and 2. The answer is 3 and an engine
 *       advancing past a match would report 1.
 */
int adversarial_case_overlapping(void)
{
    static const struct
    {
        const char *corpus;
        const char *needle;
        embed_word expected;
    } rows[] = {
        {"aaaaa", "aaa", 3u}, {"aaaa", "aa", 3u},          {"ababab", "abab", 2u},
        {"aaaa", "aaaa", 1u}, {"abcabcabc", "abcabc", 2u},
    };
    int failed = 0;

    for (embed_word row = 0u; row < (EMBED_SIZEOF(rows) / EMBED_SIZEOF(rows[0])); row += 1u)
    {
        const embed_u8 *const corpus = (const embed_u8 *)rows[row].corpus;
        const embed_u8 *const needle = (const embed_u8 *)rows[row].needle;
        const embed_word corpus_len =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = rows[row].corpus, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        const embed_word needle_len =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = rows[row].needle, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        const embed_word reference = orior_naive(corpus, corpus_len, needle, needle_len);
        const embed_word steered = orior_steer_count(corpus, corpus_len, needle, needle_len, 1);

        if ((reference != rows[row].expected) || (steered != rows[row].expected))
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "    FAIL \"");
                mmgr_line_put(output_line, rows[row].needle);
                mmgr_line_put(output_line, "\" in \"");
                mmgr_line_put(output_line, rows[row].corpus);
                mmgr_line_put(output_line, "\": derived ");
                mmgr_line_decimal(output_line, rows[row].expected, 1u);
                mmgr_line_put(output_line, ", reference ");
                mmgr_line_decimal(output_line, reference, 1u);
                mmgr_line_put(output_line, ", steered ");
                mmgr_line_decimal(output_line, steered, 1u);
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            failed = 1;
        }
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  overlapping occurrences, verdict ");
        mmgr_line_put(output_line, (failed == 0) ? "ok" : "FAILS");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return failed;
}

/**
 * @brief Case 3. Degenerate lengths and both boundary alignments.
 *
 * @return 0 where every row matches its derived count, 1 otherwise.
 * @note The final alignment is the row that matters. An off-by-one in the alignment bound is
 *       invisible everywhere else, because every other occurrence has a successor to mask it.
 */
int adversarial_case_boundaries(void)
{
    static const embed_u8 field[] = {'x', 'y', 'z', 'q', 'x', 'y'};
    const embed_word field_len = EMBED_SIZEOF(field);
    int failed = 0;

    // A match at alignment zero, and a match at the final alignment, in one field.
    static const embed_u8 leading[] = {'x', 'y'};
    const embed_word first_count = orior_steer_count(field, field_len, leading, EMBED_SIZEOF(leading), 1);
    if (first_count != 2u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL leading and trailing match: ");
            mmgr_line_decimal(output_line, first_count, 1u);
            mmgr_line_put(output_line, " against 2");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }

    // A needle occupying the whole field occurs exactly once, at the only alignment there is.
    const embed_word self_count = orior_steer_count(field, field_len, field, field_len, 1);
    if (self_count != 1u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL needle equals corpus: ");
            mmgr_line_decimal(output_line, self_count, 1u);
            mmgr_line_put(output_line, " against 1");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }

    // A needle longer than the corpus has no alignment to sit at.
    static const embed_u8 overlong[] = {'x', 'y', 'z', 'q', 'x', 'y', 'z'};
    const embed_word none = orior_steer_count(field, field_len, overlong, EMBED_SIZEOF(overlong), 1);
    if (none != 0u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL needle longer than corpus: ");
            mmgr_line_decimal(output_line, none, 1u);
            mmgr_line_put(output_line, " against 0");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }

    // A single byte needle counts its symbol, the shortest probe the engine can place.
    static const embed_u8 single[] = {'x'};
    const embed_word singles = orior_steer_count(field, field_len, single, EMBED_SIZEOF(single), 1);
    if (singles != 2u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL single byte needle: ");
            mmgr_line_decimal(output_line, singles, 1u);
            mmgr_line_put(output_line, " against 2");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  degenerate lengths and boundaries, verdict ");
        mmgr_line_put(output_line, (failed == 0) ? "ok" : "FAILS");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return failed;
}

/**
 * @brief Case 4. A symbol the field never produces, graded on the count and on the ordering paying.
 *
 * @return 0 where both arms count zero and the steered arm reads strictly fewer, 1 otherwise.
 * @note TWO CLAIMS, GRADED SEPARATELY. The count being zero shows the answer is right. The steered
 *       arm reading fewer bytes than the spatial arm shows the ordering put the absent symbol first,
 *       as the magnitude rule promises. An engine passing the first and failing the
 *       second is correct and is not steering, and one assertion covering both would hide it.
 * @note THE SECOND CLAIM IS A RELATIONSHIP, and an earlier version of this case made it a CONSTANT.
 *       It asserted at max one read an alignment, passed at exactly that bound with no margin, and
 *       was therefore one read away from failing. A vectorized arm examines a whole vector whether
 *       the ordering needed it or not. An arm doing strictly less work can read more bytes and
 *       break an assertion that a scalar arm satisfies. A case that fails on a correct
 *       implementation is a case somebody disables during a vectorization pass and never restores.
 *       Comparing the two arms survives whatever read accounting either of them uses, because both
 *       are counted the same way.
 * @note THE FIELD CARRIES THREE SYMBOLS so the needle's other bytes are common in it. The spatial
 *       order then pays for its first probe agreeing about a third of the time, which separates the
 *       arms by a margin instead of by a rounding. The absent byte stays absent. The count stays
 *       zero.
 */
int adversarial_case_absent_symbol(void)
{
    embed_u8 *const corpus =
        (embed_u8 *)platform_cell_taken(ADVERSARIAL_CORPUS, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    static const embed_u8 needle[] = {'a', 'b', 'c', 0xFFu};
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

    // Three symbols, all of them carried by the needle, and 0xFF is not one of them.
    embed_u64 state = 0xD1B54A32D192ED03ULL;
    for (embed_word at = 0u; at < ADVERSARIAL_CORPUS; at += 1u)
    {
        corpus[at] = (embed_u8)('a' + (adversarial_next(&state) % 3u));
    }

    const embed_word alignments = ADVERSARIAL_CORPUS - EMBED_SIZEOF(needle) + 1u;

    orior_steer_probes_reset();
    const embed_word plain_count = orior_steer_count(corpus, ADVERSARIAL_CORPUS, needle, EMBED_SIZEOF(needle), 0);
    const embed_u64 plain_reads = orior_steer_probe_count();

    orior_steer_probes_reset();
    const embed_word steered_count = orior_steer_count(corpus, ADVERSARIAL_CORPUS, needle, EMBED_SIZEOF(needle), 1);
    const embed_u64 steered_reads = orior_steer_probe_count();

    if ((plain_count != 0u) || (steered_count != 0u))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL absent symbol count: unsteered ");
            mmgr_line_decimal(output_line, plain_count, 1u);
            mmgr_line_put(output_line, ", steered ");
            mmgr_line_decimal(output_line, steered_count, 1u);
            mmgr_line_put(output_line, ", both should be 0");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }
    if (steered_reads >= plain_reads)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL the ordering did not pay: steered ");
            mmgr_line_decimal(output_line, (unsigned long long)steered_reads, 1u);
            mmgr_line_put(output_line, " reads against unsteered ");
            mmgr_line_decimal(output_line, (unsigned long long)plain_reads, 1u);
            mmgr_line_put(output_line, ". the absent symbol was not tested first");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }

    // Reported and never asserted. A scalar arm puts the steered figure at one read an alignment,
    // and a reader noticing that number move learns something the pass condition deliberately
    // does not depend on.
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  absent symbol over ");
        mmgr_line_decimal(output_line, alignments, 1u);
        mmgr_line_put(output_line, " alignments, steered ");
        mmgr_line_decimal(output_line, (unsigned long long)steered_reads, 1u);
        mmgr_line_put(output_line, " reads against unsteered ");
        mmgr_line_decimal(output_line, (unsigned long long)plain_reads, 1u);
        mmgr_line_put(output_line, ", verdict ");
        mmgr_line_put(output_line, (failed == 0) ? "ok" : "FAILS");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(corpus, platform_place_g_program_owner);
    return failed;
}

/**
 * @brief Case 5. Every survivor false. The count cannot be read off the survivor set.
 *
 * @return 0 where the count is zero AND every alignment survived every probe, 1 otherwise.
 * @note THIS CASE CHECKS ITS OWN PREMISE. It does so because an earlier version did not and
 *       silently stopped testing anything. A field of one repeated symbol and a needle carrying one
 *       different byte only reaches the full compare while no probe reads that byte. The STEERED
 *       arm defeats the construction by design: the odd byte is the rarest symbol the needle
 *       carries. The ordering tests it first and refutes every alignment at the first read. The
 *       case therefore runs UNSTEERED, where the offsets are spatial.
 * @note WHY OFFSET FIVE. `choose_offsets` spreads four anchors over a 32 byte needle to positions
 *       0, 15, 22 and 29. A difference at 5 is never probed, every alignment survives all four
 *       probes, and every one is refuted by the full compare.
 * @note The read count is the premise check. Four probes surviving at every alignment is exactly
 *       four reads an alignment, and anything lower means a probe is refuting and this case has
 *       gone back to proving nothing. An engine counting survivors instead of verified matches
 *       reports the alignment count where the answer is zero.
 */
int adversarial_case_all_survivors_false(void)
{
    embed_u8 *const corpus =
        (embed_u8 *)platform_cell_taken(ADVERSARIAL_CORPUS, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u8 needle[32];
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

    EMBED_CALL(memor.set, MemoriaCfg, .dst = corpus, .bytes = ADVERSARIAL_CORPUS, .val = 'k');
    EMBED_CALL(memor.set, MemoriaCfg, .dst = needle, .bytes = EMBED_SIZEOF(needle), .val = 'k');
    needle[5] = 'z';

    const embed_word alignments = ADVERSARIAL_CORPUS - EMBED_SIZEOF(needle) + 1u;
    const embed_word reference = orior_naive(corpus, ADVERSARIAL_CORPUS, needle, EMBED_SIZEOF(needle));

    orior_steer_probes_reset();
    const embed_word plain = orior_steer_count(corpus, ADVERSARIAL_CORPUS, needle, EMBED_SIZEOF(needle), 0);
    const embed_u64 reads = orior_steer_probe_count();
    const embed_u64 every_probe = (embed_u64)alignments * (embed_u64)ORIOR_STEER_ANCHORS;

    if ((reference != 0u) || (plain != 0u))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL all survivors false: reference ");
            mmgr_line_decimal(output_line, reference, 1u);
            mmgr_line_put(output_line, ", unsteered ");
            mmgr_line_decimal(output_line, plain, 1u);
            mmgr_line_put(output_line, ", both should be 0");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }
    if (reads != every_probe)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    FAIL premise: ");
            mmgr_line_decimal(output_line, (unsigned long long)reads, 1u);
            mmgr_line_put(output_line, " reads against ");
            mmgr_line_decimal(output_line, (unsigned long long)every_probe, 1u);
            mmgr_line_put(output_line,
                          " for every probe at every alignment. a probe is refuting and this case proves nothing");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed = 1;
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  every survivor false, ");
        mmgr_line_decimal(output_line, (unsigned long long)reads, 1u);
        mmgr_line_put(output_line, " reads against ");
        mmgr_line_decimal(output_line, (unsigned long long)every_probe, 1u);
        mmgr_line_put(output_line, " expected, verdict ");
        mmgr_line_put(output_line, (failed == 0) ? "ok" : "FAILS");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(corpus, platform_place_g_program_owner);
    return failed;
}
