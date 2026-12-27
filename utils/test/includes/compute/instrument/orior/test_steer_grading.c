
// test_steer_grading.c: counting with probes and grading a field
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "test_steer_internal.h"

/**
 * @brief Counts occurrences by evaluating a probe list in order, verifying every survivor.
 *
 * @param[out] reads         Corpus bytes the probes read.
 * @param[out] verifications Survivors passed to the exact compare, each of which reads at least one
 *                           corpus byte. Counted separately because the read floor below is a bound
 *                           on TOTAL reads, and a probe set of size zero reads nothing through the
 *                           probes while still deciding every alignment through the compare.
 */
static embed_word count_with_probes(const embed_u8 *corpus, embed_word corpus_len, const embed_u8 *needle,
                                    embed_word needle_len, const OriorProbe *probes, embed_word probe_count,
                                    embed_u64 *reads, embed_u64 *verifications)
{
    embed_word found = 0u;
    embed_u64 taken = 0u;
    embed_u64 verified = 0u;

    for (embed_word at = 0u; (at + needle_len) <= corpus_len; at += 1u)
    {
        embed_word index = 0u;
        while (index < probe_count)
        {
            int agrees = 1;
            for (embed_word step = 0u; step < probes[index].length; step += 1u)
            {
                const embed_word offset = probes[index].origin + (step * probes[index].step);
                taken += 1u;
                if (corpus[at + offset] != needle[offset])
                {
                    agrees = 0;
                    break;
                }
            }
            if (agrees == 0)
            {
                break;
            }
            index += 1u;
        }
        if (index == probe_count)
        {
            verified += 1u;
            if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = corpus + at, .other = needle, .bytes = needle_len) == 0)
            {
                found += 1u;
            }
        }
    }
    *reads = taken;
    *verifications = verified;
    return found;
}

/** @brief Reads a file whole. Returns 0 and leaves `length` at zero where it cannot. */
embed_u8 *read_whole_file(const char *path, embed_word *length)
{
    *length = 0u;
    PlatformFile *handle = platform_file_open(path, "rb");
    if (handle == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    if (platform_file_seek(handle, 0, PLATFORM_FILE_FROM_END) != 0)
    {
        platform_file_close(handle);
        return EMBED_NULL;
    }
    const long span = platform_file_tell(handle);
    if (span <= 0)
    {
        platform_file_close(handle);
        return EMBED_NULL;
    }
    (void)platform_file_seek(handle, 0LL, PLATFORM_FILE_FROM_START);

    // The bytes last past this call until the caller gives them back. No call below the caller holds that life:
    // the persistent tier
    embed_u8 *bytes =
        (embed_u8 *)platform_cell_taken((embed_word)span, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (bytes == EMBED_NULL)
    {
        platform_file_close(handle);
        return EMBED_NULL;
    }
    const embed_word elapsed = platform_file_read_items(bytes, 1u, (embed_word)span, handle);
    platform_file_close(handle);
    if (elapsed == 0u)
    {
        platform_cell_released(bytes, platform_place_g_program_owner);
        return EMBED_NULL;
    }
    *length = elapsed;
    return bytes;
}

/**
 * @brief Grades recursion, coarms, eyes and destruction on one field.
 *
 * @param[in] label      What to print this field as.
 * @param[in] corpus     Bytes to search [BORROWS].
 * @param[in] corpus_len How many.
 * @return               Count of failures.
 *
 * EVERY ROUTE MUST RETURN THE REFERENCE COUNT. Placement and order and shape are all nulls: an
 * alignment survives only when every probe agrees, a conjunction is order independent, and the
 * survivor is verified by a full compare whatever probed it. So the count is the invariant and the
 * reads are the measurement. Anything that moves the count is a defect, and it is graded at exactly
 * zero difference and not against a tolerance.
 */
int grade_field(const char *label, const embed_u8 *corpus, embed_word corpus_len)
{
    int failed = 0;
    const embed_word needle_len = 24u;
    if (corpus_len < (needle_len * 4u))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, label);
            mmgr_line_put(output_line, ": too short to grade");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }

    embed_u8 needle[24];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = needle, .src = corpus + (corpus_len / 3u), .bytes = EMBED_SIZEOF(needle));

    const embed_word alignments = (corpus_len - needle_len) + 1u;
    embed_u8 *survivors =
        (embed_u8 *)platform_cell_taken(alignments, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (survivors == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, label);
            mmgr_line_put(output_line, ": allocation failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }

    const embed_word want = orior_naive(corpus, corpus_len, needle, needle_len);

    /* READS PER ALIGNMENT IS THE MEASURE, AND ITS FLOOR IS EXACTLY ONE. Every alignment has to be
     * looked at at least once to be rejected. No probe arrangement can read fewer than one byte
     * per alignment. Printing the raw reads alone hides how close a route is to that floor; the
     * normalized figure shows whether there is anything left to win. Carried in thousandths by exact
     * integer division, with the numerator and denominator both printed beside it. */
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  FIELD ");
        mmgr_line_put(output_line, label);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, corpus_len, 1u);
        mmgr_line_put(output_line, " bytes, ");
        mmgr_line_decimal(output_line, alignments, 1u);
        mmgr_line_put(output_line, " alignments, reference count ");
        mmgr_line_decimal(output_line, want, 1u);
        mmgr_line_put(output_line, "\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_right(output_line, "route", 26u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "probes", 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "count", 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "reads", 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "per align", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "verdict", 10u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    /* Spatial placement, unsteered, as the engine did before any of this. */
    OriorProbe spatial[ORIOR_STEER_ANCHORS];
    const embed_word cell = needle_len / ORIOR_STEER_ANCHORS;
    for (embed_word at = 0u; at < ORIOR_STEER_ANCHORS; at += 1u)
    {
        spatial[at].origin = (at * cell) + ((cell > 1u) ? ((at * 7u) % cell) : 0u);
        spatial[at].step = 1u;
        spatial[at].length = 1u;
    }
    embed_u64 spatial_reads = 0u;
    embed_u64 spatial_verifications = 0u;
    const embed_word spatial_count = count_with_probes(corpus, corpus_len, needle, needle_len, spatial,
                                                       ORIOR_STEER_ANCHORS, &spatial_reads, &spatial_verifications);
    print_route_row("spatial, unsteered", ORIOR_STEER_ANCHORS, spatial_count, spatial_reads, alignments,
                    spatial_count == want);
    failed += (spatial_count == want) ? 0 : 1;

    /* Recursive reorder of those same placements. */
    embed_word reordered[ORIOR_STEER_ANCHORS];
    for (embed_word at = 0u; at < ORIOR_STEER_ANCHORS; at += 1u)
    {
        reordered[at] = spatial[at].origin;
    }
    const embed_word depth = ORIOR_STEER_CALL(
        orior_steer_plan_recursive, OriorSteerDescent, .place = platform_place_g_program_owner, .offsets = reordered,
        .count = ORIOR_STEER_ANCHORS, .corpus = corpus, .corpus_len = corpus_len, .needle = needle,
        .needle_len = needle_len, .survivors = survivors, .survivors_length = alignments, .sample_stride = 1u);
    OriorProbe recursive[ORIOR_STEER_ANCHORS];
    for (embed_word at = 0u; at < depth; at += 1u)
    {
        recursive[at].origin = reordered[at];
        recursive[at].step = 1u;
        recursive[at].length = 1u;
    }
    embed_u64 recursive_reads = 0u;
    embed_u64 recursive_verifications = 0u;
    const embed_word recursive_count = count_with_probes(corpus, corpus_len, needle, needle_len, recursive, depth,
                                                         &recursive_reads, &recursive_verifications);
    print_route_row("recursive reorder", depth, recursive_count, recursive_reads, alignments, recursive_count == want);
    failed += (recursive_count == want) ? 0 : 1;

    /* Coarms spawned wherever the field specifies, and not where a spread rule put them. */
    embed_word spawned[ORIOR_STEER_ANCHORS];
    const embed_word coarms = ORIOR_STEER_CALL(
        orior_steer_spawn_coarms, OriorSteerDescent, .place = platform_place_g_program_owner, .offsets = spawned,
        .count = ORIOR_STEER_ANCHORS, .corpus = corpus, .corpus_len = corpus_len, .needle = needle,
        .needle_len = needle_len, .survivors = survivors, .survivors_length = alignments, .sample_stride = 1u);
    OriorProbe coarm_probes[ORIOR_STEER_ANCHORS];
    for (embed_word at = 0u; at < coarms; at += 1u)
    {
        coarm_probes[at].origin = spawned[at];
        coarm_probes[at].step = 1u;
        coarm_probes[at].length = 1u;
    }
    embed_u64 coarm_reads = 0u;
    embed_u64 coarm_verifications = 0u;
    const embed_word coarm_count = count_with_probes(corpus, corpus_len, needle, needle_len, coarm_probes, coarms,
                                                     &coarm_reads, &coarm_verifications);
    print_route_row("coarms spawned", coarms, coarm_count, coarm_reads, alignments, coarm_count == want);
    failed += (coarm_count == want) ? 0 : 1;

    /* Eyes allowed. A line probe reads more per alignment and has to prune harder to earn it. */
    OriorProbe swept[ORIOR_STEER_ANCHORS];
    const embed_word eyes =
        ORIOR_STEER_CALL(orior_steer_sweep_probes, OriorSteerSweep, .probes = swept, .count = ORIOR_STEER_ANCHORS,
                         .corpus = corpus, .corpus_len = corpus_len, .needle = needle, .needle_len = needle_len,
                         .max_length = 3u, .survivors = survivors, .survivors_length = alignments, .sample_stride = 1u);
    embed_u64 eye_reads = 0u;
    embed_u64 eye_verifications = 0u;
    const embed_word eye_count =
        count_with_probes(corpus, corpus_len, needle, needle_len, swept, eyes, &eye_reads, &eye_verifications);
    print_route_row("eyes and arms swept", eyes, eye_count, eye_reads, alignments, eye_count == want);
    failed += (eye_count == want) ? 0 : 1;

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    shapes spawned:");
        platform_line_out_ended();
    }
    for (embed_word at = 0u; at < eyes; at += 1u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, (swept[at].length == 1u) ? "arm" : "eye");
        mmgr_line_put(output_line, "(origin ");
        mmgr_line_decimal(output_line, swept[at].origin, 1u);
        mmgr_line_put(output_line, ", step ");
        mmgr_line_decimal(output_line, swept[at].step, 1u);
        mmgr_line_put(output_line, ", length ");
        mmgr_line_decimal(output_line, swept[at].length, 1u);
        mmgr_line_put(output_line, ")");
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    /* THE DEPTH IS A COMPILE TIME FACT AND THIS ASSERTS IT. */
    if ((depth > ORIOR_STEER_ANCHORS) || (coarms > ORIOR_STEER_ANCHORS) || (eyes > ORIOR_STEER_ANCHORS))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    a descent exceeded its compile time bound: FAILS");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += 1;
    }

    // THE READ FLOOR, ASSERTED ON EVERY ROUTE AND ON THE EMPTY PROBE SET BESIDE THEM.
    //
    // The theorem: an engine that decides each alignment from reads taken AT that alignment performs
    // at least one read per alignment. An alignment decided on zero reads is decided by a function
    // whose domain is the empty tuple. Its range contains one value and it answers identically at
    // every alignment. An adversary edits the corpus there and flips whether that alignment matches,
    // the engine observes nothing different, and one of the two answers is wrong. So total reads,
    // probe reads plus the compares that follow them, is at least the alignment count, always.
    //
    // The empty probe set is the sharp case and it is graded here as a route and not described.
    // It takes zero probe reads and sends every alignment to the compare. Its total equals
    // the alignment count. The floor is ATTAINED by the configuration that steers least, and
    // that shows the floor is a property of the problem and not an artifact of the steering.
    embed_u64 bare_reads = 0u;
    embed_u64 bare_verifications = 0u;
    const embed_word bare_count =
        count_with_probes(corpus, corpus_len, needle, needle_len, EMBED_NULL, 0u, &bare_reads, &bare_verifications);
    failed += (bare_count == want) ? 0 : 1;

    // REPORTED OUTSIDE THE TABLE, BECAUSE IT IS NOT IN THE TABLE'S UNITS. Every row above counts
    // PROBE reads. The floor is a statement about TOTAL reads, probe reads plus the compares that
    // follow, and mixing the two down one column would invite a reader to compare a bound against a
    // cost. The empty probe set takes zero probe reads and one compare per alignment. In floor
    // units it sits exactly on the floor. In real bytes it is the max expensive route there is,
    // since every alignment takes a full compare of up to needle_len bytes.
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    read floor: ");
        mmgr_line_decimal(output_line, alignments, 1u);
        mmgr_line_put(output_line, " alignments, empty probe set takes ");
        mmgr_line_decimal(output_line, (unsigned long long)bare_reads, 1u);
        mmgr_line_put(output_line, " probe reads and ");
        mmgr_line_decimal(output_line, (unsigned long long)bare_verifications, 1u);
        mmgr_line_put(output_line, " compares");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    if ((bare_reads != 0u) || (bare_verifications != (embed_u64)alignments))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    the empty probe set did not read exactly once per alignment: FAILS");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += 1;
    }

    const embed_u64 floor_total[5] = {spatial_reads + spatial_verifications, recursive_reads + recursive_verifications,
                                      coarm_reads + coarm_verifications, eye_reads + eye_verifications,
                                      bare_reads + bare_verifications};
    for (embed_word route = 0u; route < 5u; route += 1u)
    {
        if (floor_total[route] < (embed_u64)alignments)
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "    route ");
                mmgr_line_decimal(output_line, route, 1u);
                mmgr_line_put(output_line, " broke the read floor, ");
                mmgr_line_decimal(output_line, (unsigned long long)floor_total[route], 1u);
                mmgr_line_put(output_line, " reads over ");
                mmgr_line_decimal(output_line, alignments, 1u);
                mmgr_line_put(output_line, " alignments: FAILS");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            failed += 1;
        }
    }

    platform_cell_released(survivors, platform_place_g_program_owner);
    return failed;
}

/**
 * @brief Asserts that the arm this machine carries was actually taken as well as compiled.
 *
 * @return Count of failures.
 *
 * THIS IS NOT A CORRECTNESS CHECK AND IT CANNOT BE ONE. An arm that is compiled, graded and never
 * called produces no wrong answer. Every count stays identical, every differential passes, and the
 * suite reports green while the engine runs the scalar path it always ran. That happened here: the
 * AVX2 arm was built, graded against portable and benched at thirty-three times its rate while
 * orior_steer.c went on calling its own loop, and nothing in the suite could detect so, because
 * identical counts are exactly what an unused implementation produces.
 *
 * The claim asserted here is about the WIRING. Run the planner, then require that the scan counter
 * shows the widest arm reporting itself present ran. A machine with no wide arm passes
 * on the portable count alone, which is correct and not a waiver: there is nothing to have
 * failed to wire.
 */
int check_arm_is_wired(const embed_u8 *corpus, embed_word corpus_len, const embed_u8 *needle, embed_word needle_len)
{
    int failed = 0;
    const embed_word alignments = (corpus_len - needle_len) + 1u;
    embed_u8 *survivors =
        (embed_u8 *)platform_cell_taken(alignments, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (survivors == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  allocation failed in the wiring check");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }

    const OriorSteerEngine *best = orior_steer_best_engine();
    const int wide_present = (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = best->name,
                                          .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "portable", .ci = EMBED_FALSE))
                                 ? 1
                                 : 0;

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  THE ARM IS WIRED, not merely compiled.\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    orior_steer_scan_counters_reset();
    embed_word spawned[ORIOR_STEER_ANCHORS];
    (void)ORIOR_STEER_CALL(orior_steer_spawn_coarms, OriorSteerDescent, .place = platform_place_g_program_owner,
                           .offsets = spawned, .count = ORIOR_STEER_ANCHORS, .corpus = corpus, .corpus_len = corpus_len,
                           .needle = needle, .needle_len = needle_len, .survivors = survivors,
                           .survivors_length = alignments, .sample_stride = 1u);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_right(output_line, "widest arm", 18u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "scans", 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "wide scans", 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "share", 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "verdict", 10u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    /* A COUNT SHOWS THE ARM RAN. A SHARE SHOWS IT RAN ON THE WORK IT WAS GIVEN. The distinction
     * matters because they fail differently: a count above zero is satisfied by a single dispatch,
     * and a change that accidentally routed almost every sweep to the scalar fall-through would stay
     * the count non-zero and be entirely wrong. This whole planner run is at stride one, the
     * only stride an arm serves. Every scan in it should reach the wide arm and the share
     * should be the full hundred. */
    const embed_u64 share =
        (orior_steer_scan_count() > 0u) ? ((orior_steer_wide_count() * 100u) / orior_steer_scan_count()) : 0u;

    const int ok = (orior_steer_scan_count() > 0u) && ((wide_present == 0) || (share == 100u));
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_right(output_line, best->name, 18u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, (unsigned long long)orior_steer_scan_count(), 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, (unsigned long long)orior_steer_wide_count(), 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, (unsigned long long)share, 9u);
        mmgr_line_ch(output_line, '%');
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, ok ? "ok" : "FAILS", 10u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    if (orior_steer_scan_count() == 0u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    the planner served no scan through an arm at all");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += 1;
    }
    else if ((wide_present != 0) && (orior_steer_wide_count() == 0u))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    ");
            mmgr_line_put(output_line, best->name);
            mmgr_line_put(output_line, " reports present and the planner never called it");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += 1;
    }
    else if ((wide_present != 0) && (share != 100u))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    ");
            mmgr_line_put(output_line, best->name);
            mmgr_line_put(output_line, " ran on ");
            mmgr_line_decimal(output_line, (unsigned long long)share, 1u);
            mmgr_line_ch(output_line, '%');
            mmgr_line_put(output_line, " of the scans at stride one. The rest fell through");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += 1;
    }
    else if (wide_present == 0)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    no wide arm on this machine. The portable count is the whole claim");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    platform_cell_released(survivors, platform_place_g_program_owner);
    return failed;
}

/** @brief Equality oracle over bytes. The engine never learns that these are bytes. */
int byte_same_at(const void *field, embed_word corpus_at, embed_word needle_at)
{
    const ByteField *const byte_field = (const ByteField *)field;

    return (byte_field->corpus[corpus_at] == byte_field->needle[needle_at]) ? 1 : 0;
}

/** @brief Equality oracle over 32 bit samples, corpus position against needle position. */
int sample_same_at(const void *field, embed_word corpus_at, embed_word needle_at)
{
    const SampleField *const sample_field = (const SampleField *)field;

    return (sample_field->corpus[corpus_at] == sample_field->needle[needle_at]) ? 1 : 0;
}

/**
 * @brief Equality between two positions OF THE FIELD, which is a different oracle.
 *
 * @note Separate from sample_same_at because the two index different spaces. A descent's oracle
 *       takes a corpus position and a needle position; grouping a field into classes takes two
 *       field positions. Handing the first to orior_field_project indexes the needle with a field
 *       position and reads past its end. That is how this was found.
 */
int sample_same_in_field(const void *field, embed_word left, embed_word right)
{
    const embed_u32 *const samples = (const embed_u32 *)field;

    return (samples[left] == samples[right]) ? 1 : 0;
}

/** @brief Tolerance of the non-transitive predicate below, in raw units. */
#define STEER_TOLERANCE 2u

/**
 * @brief Within a tolerance, which is meaningful and is NOT transitive.
 *
 * @note This is the protein case in miniature. A value within 2 of another and that one within 2 of
 *       a third does not put the first within 2 of the third. The relation does not partition the
 *       field and a grouping that stopped at the first matching representative would put agreeing
 *       positions in different classes.
 */
int near_same_in_field(const void *field, embed_word left, embed_word right)
{
    const embed_u32 *const values = (const embed_u32 *)field;
    const embed_u32 a = values[left];
    const embed_u32 b = values[right];
    const embed_u32 gap = (a > b) ? (a - b) : (b - a);

    return (gap <= STEER_TOLERANCE) ? 1 : 0;
}
