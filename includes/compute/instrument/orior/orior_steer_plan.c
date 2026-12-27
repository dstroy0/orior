// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// orior_steer_plan.c: descent, the recursive plan and the probes
#include "embed_types.h"
#include "orior_internal.h"

/** @brief Shared entry the two planners differ only in their candidate set. */
static embed_word steer_descend(embed_word *offsets, embed_word count, const embed_u8 *corpus, embed_word corpus_len,
                                const embed_u8 *needle, embed_word needle_len, embed_u8 *survivors,
                                embed_word survivors_length, embed_word sample_stride, int spawning,
                                int force_full_depth, const OriorField *any, int resume, unsigned int place)
{
    // A field of any symbol type supplies its own extents and its own validity, and the byte
    // pointers go unread. The call checks it on its own, and does not cast the field into the byte
    // pointers to satisfy a null test. That cast would pass the guard and mean nothing.
    if (any != EMBED_NULL)
    {
        if ((offsets == EMBED_NULL) || (survivors == EMBED_NULL) || (count == 0u) || (any->same == EMBED_NULL) ||
            (any->alignments == 0u) || (any->needle_len == 0u))
        {
            return 0u;
        }
        needle_len = any->needle_len;
        corpus_len = (any->alignments + any->needle_len) - 1u;
    }
    else if ((offsets == EMBED_NULL) || (corpus == EMBED_NULL) || (needle == EMBED_NULL) || (survivors == EMBED_NULL) ||
             (count == 0u) || (needle_len == 0u) || (needle_len > corpus_len))
    {
        return 0u;
    }
    if (count > ORIOR_STEER_ANCHORS)
    {
        return 0u;
    }

    const embed_word alignments = (corpus_len - needle_len) + 1u;
    if (survivors_length < alignments)
    {
        // FAILS CLOSED. The kernel allocates nothing. A buffer that does not reach the alignment
        // count gives an error. The call never works around it with a plan on part of the field.
        return 0u;
    }

    const embed_word stride = (sample_stride == 0u) ? 1u : sample_stride;

    // Every alignment starts truthy, and a probe can only take one down. That direction makes the
    // descent safe to stop at any level: the set shrinks and never grows back.
    //
    // ON RESUME THE SURVIVORS ARE THE INPUT, AND THE CALL DOES NOT RESET THEM. A caller composes a
    // recursive spawn: it runs one descent, then runs the next over the survivors that the last one
    // left. The child reads only what the parent left truthy, and its cost is the survivor count
    // and not the whole field. The engine cannot check that a survivor set that comes in is a valid
    // superset of the true occurrences. That obligation belongs to the caller. A set from an
    // earlier descent on this field meets it.
    //
    // A lone survivor is still not an answer. It passed only the probes placed so far. The caller
    // checks it against the conditions not yet tested, with a full compare, before it calls it
    // found.
    if (resume == 0)
    {
        for (embed_word at = 0u; at < alignments; at += 1u)
        {
            survivors[at] = 1u;
        }
    }

    embed_word chosen[ORIOR_STEER_ANCHORS];
    embed_word placed = 0u;

    // THE BOUNDED DESCENT. One coarm for each level, at max `count` levels, which the guard above
    // bounds at or under ORIOR_STEER_ANCHORS. The corpus picks the offset of a level. Through the
    // destroy rule below, it can end the descent early, unless `force_full_depth` is not zero. The
    // program has the ceiling before it starts. This loop ends for the same reason that a for loop
    // over a fixed array does.

    // The loop ends on its condition, and each early end clears its flag.
    int going = 1;
    while (going && (placed < count))
    {
        embed_word best_offset = 0u;
        embed_word best_located = (embed_word)-1;
        int found = 0;

        const embed_word candidates = spawning ? needle_len : count;
        for (embed_word which = 0u; which < candidates; which += 1u)
        {
            const embed_word offset = spawning ? which : offsets[which];
            if (offset >= needle_len)
            {
                continue;
            }

            int already = 0;
            for (embed_word seen = 0u; seen < placed; seen += 1u)
            {
                if (chosen[seen] == offset)
                {
                    already = 1;
                    break;
                }
            }
            if (already != 0)
            {
                continue;
            }

            const embed_word located =
                steer_truthy_after(corpus, corpus_len, needle, needle_len, survivors, offset, stride, any, place);
            // Strictly fewer survivors wins. A tie retains the earlier candidate, and
            // the descent is therefore deterministic on identical input.
            if ((found == 0) || (located < best_located))
            {
                best_located = located;
                best_offset = offset;
                found = 1;
            }
        }

        if (found == 0)
        {
            going = 0;
            continue;
        }

        // DESTROY WHAT DOES NOT PRUNE. A probe that leaves the truthy population as it found it
        // rejects nothing that an earlier probe did not already reject. To place it would read a
        // byte for each alignment and buy nothing. The descent stops, and destroys every level
        // below it. The call returns `placed`. The caller learns how many probes survived, and
        // never gets dead ones to evaluate.
        //
        // This is the general form of what orior_anchors_for does in one special case. That
        // function returns a single anchor on a periodic corpus. At a period, every anchor tests
        // the same congruence, and the ones after the first are pure cost. Here the call MEASURES
        // the judgment for each level against the field, and does not infer it from a period. That
        // also catches fields whose redundancy no period search would name.
        if ((force_full_depth == 0) && (best_located >= steer_truthy_total(survivors, alignments, stride)))
        {
            going = 0;
            continue;
        }

        chosen[placed] = best_offset;
        placed += 1u;
        steer_make_falsy(corpus, corpus_len, needle, needle_len, survivors, best_offset, any);
    }

    for (embed_word index = 0u; index < placed; index += 1u)
    {
        offsets[index] = chosen[index];
    }
    return placed;
}

embed_word orior_steer_plan_recursive(const OriorSteerDescent *args)
{
    if (args == EMBED_NULL)
    {
        return 0u;
    }

    // The reorder case. `spawning` is 0, and the candidates are the offsets that the caller
    // already placed. The call reads force_full_depth from the argument here too. A caller that
    // checks that a stop equals a continue must be able to force the reorder descent, as well as
    // the spawn descent.
    return steer_descend(args->offsets, args->count, args->corpus, args->corpus_len, args->needle, args->needle_len,
                         args->survivors, args->survivors_length, args->sample_stride, 0, args->force_full_depth,
                         args->any, args->resume, args->place);
}

embed_word orior_steer_spawn_coarms(const OriorSteerDescent *args)
{
    if (args == EMBED_NULL)
    {
        return 0u;
    }

    // The spawn case. `spawning` is 1, and the candidates are every position in the needle.
    return steer_descend(args->offsets, args->count, args->corpus, args->corpus_len, args->needle, args->needle_len,
                         args->survivors, args->survivors_length, args->sample_stride, 1, args->force_full_depth,
                         args->any, args->resume, args->place);
}

int orior_steer_probe_fits(const OriorProbe *probe, embed_word needle_len)
{
    if ((probe == EMBED_NULL) || (probe->length == 0u) || (needle_len == 0u))
    {
        return 0;
    }
    if (probe->origin >= needle_len)
    {
        return 0;
    }
    if (probe->length == 1u)
    {
        return 1;
    }
    if (probe->step == 0u)
    {
        // A line of length greater than one with no step reads one position again and again. That
        // is an arm in the shape of an eye. It gives an error here, and never collapses in silence.
        return 0;
    }

    // The last position is `origin + step*(length-1)`. The call forms it by division against the
    // capacity that stays, which gives an error on a step and length whose product would wrap
    // embed_word. Else it would wrap into a position that passes a bounds test.
    const embed_word range = needle_len - 1u - probe->origin;
    return ((probe->length - 1u) <= (range / probe->step)) ? 1 : 0;
}

/** @brief Whether one alignment agrees with the needle at every position a probe reads. */
static int steer_probe_agrees(const embed_u8 *corpus, const embed_u8 *needle, const OriorProbe *probe, embed_word at)
{
    for (embed_word step = 0u; step < probe->length; step += 1u)
    {
        const embed_word offset = probe->origin + (step * probe->step);
        if (corpus[at + offset] != needle[offset])
        {
            return 0;
        }
    }
    return 1;
}

/** @brief Truthy alignments that stay if the call places `probe`, in the sampled population. */
embed_word steer_truthy_after_probe(const embed_u8 *corpus, embed_word corpus_len, const embed_u8 *needle,
                                    embed_word needle_len, const embed_u8 *alive, const OriorProbe *probe,
                                    embed_word stride)
{
    const embed_word alignments = (corpus_len - needle_len) + 1u;
    embed_word located = 0u;

    for (embed_word at = 0u; at < alignments; at += stride)
    {
        if (alive[at] == 0u)
        {
            continue;
        }
        if (steer_probe_agrees(corpus, needle, probe, at) != 0)
        {
            located += 1u;
        }
    }
    return located;
}

/** @brief Turns falsy every alignment a probe rejects, over the whole population. */
void steer_make_falsy_probe(const embed_u8 *corpus, embed_word corpus_len, const embed_u8 *needle,
                            embed_word needle_len, embed_u8 *alive, const OriorProbe *probe)
{
    const embed_word alignments = (corpus_len - needle_len) + 1u;

    for (embed_word at = 0u; at < alignments; at += 1u)
    {
        if (alive[at] == 0u)
        {
            continue;
        }
        if (steer_probe_agrees(corpus, needle, probe, at) == 0)
        {
            alive[at] = 0u;
        }
    }
}
