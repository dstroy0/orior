// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#include "base/error_frame/error_note.h"
#include "platform/platform.h"
#include "relate_frames.h"

#include "../../../../src/cu/engine/analysis/golden_bands/golden_bands.h"
#include "../../../../src/cu/engine/analysis/shift_agreement/shift_agreement.h"
#include "../../../../src/cu/engine/nbody/body_overlap/body_overlap.h"
#include "../../../../src/cu/engine/nbody/climb_machine/climb_machine.h"
#include "track.h"

#include "memoria_operor/memoria_operor.h"

static int land_peak(const EngineBuffers *buffers, unsigned int peak, const int *lag, const unsigned int *labels,
                     const TreeFrame *other)
{
    const unsigned int plane = buffers->height * buffers->width;
    const unsigned int rest = peak % plane;
    const long z = (long)(peak / plane) + (long)lag[0];
    const long y = (long)(rest / buffers->width) + (long)lag[1];
    const long x = (long)(rest % buffers->width) + (long)lag[2];
    if ((z < 0L) || (z >= (long)buffers->depth) || (y < 0L) || (y >= (long)buffers->height) || (x < 0L) ||
        (x >= (long)buffers->width))
    {
        return -1;
    }
    const unsigned int voxel = (unsigned int)((z * (long)buffers->height + y) * (long)buffers->width + x);
    return engine_leaf_of_peak(other->peaks, other->leaf_count, labels[voxel]);
}

static long long body_coherence(const EngineBuffers *buffers, const unsigned int *body, unsigned int count,
                                const unsigned long long *own_positive, const unsigned long long *other_positive,
                                const int *lag)
{
    const unsigned int plane = buffers->height * buffers->width;
    long long score = 0LL;
    for (unsigned int member = 0u; member < count; member += 1u)
    {
        const unsigned int voxel = body[member];
        const unsigned int rest = voxel % plane;
        const long z = (long)(voxel / plane) + (long)lag[0];
        const long y = (long)(rest / buffers->width) + (long)lag[1];
        const long x = (long)(rest % buffers->width) + (long)lag[2];
        if ((z < 0L) || (z >= (long)buffers->depth) || (y < 0L) || (y >= (long)buffers->height) || (x < 0L) ||
            (x >= (long)buffers->width))
        {
            continue;
        }
        const unsigned int landed = (unsigned int)((z * (long)buffers->height + y) * (long)buffers->width + x);
        const unsigned long long own = (own_positive[voxel / 64u] >> (voxel % 64u)) & 1ULL;
        const unsigned long long other = (other_positive[landed / 64u] >> (landed % 64u)) & 1ULL;
        score += (own == other) ? 1LL : 0LL;
    }
    return score;
}

static void climb_lag(const EngineBuffers *buffers, unsigned int buffer_at, unsigned int leaf,
                      const unsigned int *contact_start, const unsigned int *contacts,
                      const unsigned long long *own_positive, const unsigned long long *other_positive,
                      const int *start, int *climbed)
{
    const auto patch_coherence = [&](const int *lag) -> long long {
        const unsigned int *const leaf_start = buffers->leaf_start[buffer_at];
        long long total = body_coherence(buffers, &buffers->leaf_voxels[buffer_at][leaf_start[leaf]],
                                         leaf_start[leaf + 1u] - leaf_start[leaf], own_positive, other_positive, lag);
        for (unsigned int contact = (contact_start != EMBED_NULL) ? contact_start[leaf] : 0u;
             (contact_start != EMBED_NULL) && (contact < contact_start[leaf + 1u]); contact += 1u)
        {
            const unsigned int near = contacts[contact];
            total += body_coherence(buffers, &buffers->leaf_voxels[buffer_at][leaf_start[near]],
                                    leaf_start[near + 1u] - leaf_start[near], own_positive, other_positive, lag);
        }
        return total;
    };
    int here[3] = {start[0], start[1], start[2]};
    long long here_score = patch_coherence(here);
    for (;;)
    {
        int best[3] = {here[0], here[1], here[2]};
        long long best_score = here_score;
        unsigned long long best_length = 0ULL;
        int moved = 0;
        for (int step_z = -1; step_z <= 1; step_z += 1)
        {
            for (int step_y = -1; step_y <= 1; step_y += 1)
            {
                for (int step_x = -1; step_x <= 1; step_x += 1)
                {
                    if ((step_z == 0) && (step_y == 0) && (step_x == 0))
                    {
                        continue;
                    }
                    const int candidate[3] = {here[0] + step_z, here[1] + step_y, here[2] + step_x};
                    const long long score = patch_coherence(candidate);
                    const unsigned long long length =
                        (unsigned long long)AXIS_WEIGHTS[0] * (unsigned long long)(candidate[0] * candidate[0]) +
                        (unsigned long long)(candidate[1] * candidate[1]) +
                        (unsigned long long)(candidate[2] * candidate[2]);
                    if ((score > best_score) || ((moved != 0) && (score == best_score) && (length < best_length)))
                    {
                        best[0] = candidate[0];
                        best[1] = candidate[1];
                        best[2] = candidate[2];
                        best_score = score;
                        best_length = length;
                        moved = 1;
                    }
                }
            }
        }
        if (moved == 0)
        {
            break;
        }
        here[0] = best[0];
        here[1] = best[1];
        here[2] = best[2];
        here_score = best_score;
    }
    climbed[0] = here[0];
    climbed[1] = here[1];
    climbed[2] = here[2];
}

int frame_contacts(const TreeFrame *tree, unsigned int **contact_start, unsigned int **contacts)
{
    // The contacts last past this call until the caller gives them back. No call below the caller holds that life:
    // the persistent tier
    *contact_start =
        (unsigned int *)platform_cell_cleared((embed_word)tree->leaf_count + 2u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    *contacts =
        (unsigned int *)platform_cell_taken(((embed_word)tree->joined_count + 1u) * 2u * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if ((*contact_start == EMBED_NULL) || (*contacts == EMBED_NULL))
    {
        return 0;
    }
    unsigned int *const start = *contact_start;
    for (unsigned int pair = 0u; pair < tree->joined_count; pair += 1u)
    {
        start[tree->joined[2u * pair] + 1u] += 1u;
        start[tree->joined[2u * pair + 1u] + 1u] += 1u;
    }
    for (unsigned int leaf = 0u; leaf < tree->leaf_count; leaf += 1u)
    {
        start[leaf + 1u] += start[leaf];
    }
    for (unsigned int pair = 0u; pair < tree->joined_count; pair += 1u)
    {
        const unsigned int left = tree->joined[2u * pair];
        const unsigned int right = tree->joined[2u * pair + 1u];
        (*contacts)[start[left]] = right;
        start[left] += 1u;
        (*contacts)[start[right]] = left;
        start[right] += 1u;
    }
    for (unsigned int leaf = tree->leaf_count; leaf > 0u; leaf -= 1u)
    {
        start[leaf] = start[leaf - 1u];
    }
    start[0] = 0u;
    return 1;
}

static int cast_triples(EngineBuffers *buffers, TreeFrame *earlier, const TreeFrame *later);

static int still_triples(EngineBuffers *buffers, TreeFrame *earlier, const TreeFrame *later);

int relate_frames(EngineBuffers *buffers, TreeFrame *earlier, TreeFrame *later, const TreeRules *rules,
                  StageClock *clocks)
{
    int lag[3] = {0, 0, 0};
    unsigned long long mark = engine_clock_microseconds();
    if (rules->retain_view == 0)
    {
        ShiftAgreementRequest motion;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &motion, .bytes = EMBED_SIZEOF(motion), .val = 0);
        motion.axes = 3u;
        motion.extents[0] = buffers->depth;
        motion.extents[1] = buffers->height;
        motion.extents[2] = buffers->width;
        for (unsigned int axis = 0u; axis < 3u; axis += 1u)
        {
            motion.weights[axis] = AXIS_WEIGHTS[axis];
        }
        motion.before = buffers->positive[0];
        motion.after = buffers->positive[1];
        motion.counts = EMBED_NULL;
        EngineError motion_error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &motion_error, .bytes = EMBED_SIZEOF(motion_error), .val = 0);
        motion.error = &motion_error;
        ShiftAgreementRequest again = motion;
        embed_word padded_total = 1u;
        for (unsigned int axis = 0u; axis < 3u; axis += 1u)
        {
            unsigned long long power = 1ULL;
            while (power < (2ULL * (unsigned long long)motion.extents[axis]) - 1ULL)
            {
                power <<= 1u;
            }
            padded_total *= (embed_word)power;
        }
        if (rules->motion_check != 0)
        {
            motion.counts = (unsigned int *)platform_cell_taken(
                padded_total * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            again.counts = (unsigned int *)platform_cell_taken(padded_total * EMBED_SIZEOF(unsigned int),
                                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        }
        int moved_ok =
            ((rules->motion_check == 0) || ((motion.counts != EMBED_NULL) && (again.counts != EMBED_NULL))) &&
            (shift_agreement_run(&motion) == 0L);
        if ((moved_ok != 0) && (rules->motion_check != 0))
        {
            moved_ok = (shift_agreement_run(&again) == 0L);
            if ((moved_ok != 0) && ((EMBED_CALL(memor.cmp, MemoriaCfg, .src = motion.counts, .other = again.counts,
                                                .bytes = padded_total * EMBED_SIZEOF(unsigned int)) != 0) ||
                                    (EMBED_CALL(memor.cmp, MemoriaCfg, .src = motion.lag, .other = again.lag,
                                                .bytes = EMBED_SIZEOF(motion.lag)) != 0) ||
                                    (motion.agreement != again.agreement)))
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "    motion disagrees: frame ");
                mmgr_line_decimal(&engine_note.line, earlier->time, 1u);
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
        }
        platform_cell_released(motion.counts, platform_place_g_program_owner);
        platform_cell_released(again.counts, platform_place_g_program_owner);
        if (motion_error.type != ENGINE_ERROR_NONE)
        {
            track_error_report("motion", &motion_error);
        }
        if (moved_ok == 0)
        {
            return 0;
        }
        for (unsigned int axis = 0u; axis < 3u; axis += 1u)
        {
            lag[axis] = motion.lag[axis];
        }
    }
    const int back[3] = {-lag[0], -lag[1], -lag[2]};
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        earlier->lag_to_next[axis] = lag[axis];
    }
    earlier->step_next = later->time - earlier->time;
    later->step_back = later->time - earlier->time;
    clocks->motion += engine_clock_microseconds() - mark;
    mark = engine_clock_microseconds();

    // The links of the frames last past this call with the frames, until each frame goes back. No call below the
    // caller holds that life: the persistent tier
    earlier->forward = (int *)platform_cell_taken(((embed_word)earlier->leaf_count + 1u) * EMBED_SIZEOF(int),
                                                  platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    later->backward = (int *)platform_cell_taken(((embed_word)later->leaf_count + 1u) * EMBED_SIZEOF(int),
                                                 platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if ((earlier->forward == EMBED_NULL) || (later->backward == EMBED_NULL))
    {
        return 0;
    }
    if (rules->climb == 0)
    {
        for (unsigned int leaf = 0u; leaf < earlier->leaf_count; leaf += 1u)
        {
            earlier->forward[leaf] = land_peak(buffers, earlier->peaks[leaf], lag, buffers->labels[1], later);
        }
        for (unsigned int leaf = 0u; leaf < later->leaf_count; leaf += 1u)
        {
            later->backward[leaf] = land_peak(buffers, later->peaks[leaf], back, buffers->labels[0], earlier);
        }
    }
    else
    {
        earlier->forward_lag =
            (int *)platform_cell_taken(((embed_word)earlier->leaf_count + 1u) * 3u * EMBED_SIZEOF(int),
                                       platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        later->backward_lag = (int *)platform_cell_taken(((embed_word)later->leaf_count + 1u) * 3u * EMBED_SIZEOF(int),
                                                         platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        int climbed = (earlier->forward_lag != EMBED_NULL) && (later->backward_lag != EMBED_NULL);
        if ((climbed != 0) && (rules->climb != 2))
        {
            ClimbMachinePair pair;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &pair, .bytes = EMBED_SIZEOF(pair), .val = 0);
            pair.earlier = earlier->time;
            pair.later = later->time;
            for (unsigned int axis = 0u; axis < 3u; axis += 1u)
            {
                pair.lag[axis] = lag[axis];
            }
            pair.earlier_leaves = earlier->leaf_count;
            pair.earlier_peaks = earlier->peaks;
            pair.later_leaves = later->leaf_count;
            pair.later_peaks = later->peaks;
            pair.forward_lags = earlier->forward_lag;
            pair.forward = earlier->forward;
            pair.backward_lags = later->backward_lag;
            pair.backward = later->backward;
            // the frame keeps the scores until score_sample gives them back: the persistent tier
            earlier->forward_final_score =
                (unsigned int *)platform_cell_taken(((embed_word)earlier->leaf_count + 1u) * EMBED_SIZEOF(unsigned int),
                                                    platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
            pair.forward_final_score = earlier->forward_final_score;
            climbed =
                (earlier->forward_final_score != EMBED_NULL) && (climb_machine_pend(buffers->machine, &pair) != 0);
        }
        if ((climbed != 0) && (rules->climb >= 2))
        {
            // the frames keep the lags of the second climb until score_sample gives them back: the persistent tier
            int *const forward_lags =
                (rules->climb == 2)
                    ? earlier->forward_lag
                    : (int *)platform_cell_taken(((embed_word)earlier->leaf_count + 1u) * 3u * EMBED_SIZEOF(int),
                                                 platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
            int *const backward_lags =
                (rules->climb == 2)
                    ? later->backward_lag
                    : (int *)platform_cell_taken(((embed_word)later->leaf_count + 1u) * 3u * EMBED_SIZEOF(int),
                                                 platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
            earlier->check_forward_lag = (rules->climb == 3) ? forward_lags : EMBED_NULL;
            later->check_backward_lag = (rules->climb == 3) ? backward_lags : EMBED_NULL;
            unsigned int *contact_start[2] = {EMBED_NULL, EMBED_NULL};
            unsigned int *contacts[2] = {EMBED_NULL, EMBED_NULL};
            climbed = (forward_lags != EMBED_NULL) && (backward_lags != EMBED_NULL);
            climbed =
                climbed && ((rules->sticky == 0) || ((frame_contacts(earlier, &contact_start[0], &contacts[0]) != 0) &&
                                                     (frame_contacts(later, &contact_start[1], &contacts[1]) != 0)));
            for (unsigned int leaf = 0u; (climbed != 0) && (leaf < earlier->leaf_count); leaf += 1u)
            {
                climb_lag(buffers, 0u, leaf, contact_start[0], contacts[0], buffers->positive[0], buffers->positive[1],
                          lag, &forward_lags[3u * leaf]);
            }
            for (unsigned int leaf = 0u; (climbed != 0) && (leaf < later->leaf_count); leaf += 1u)
            {
                climb_lag(buffers, 1u, leaf, contact_start[1], contacts[1], buffers->positive[1], buffers->positive[0],
                          back, &backward_lags[3u * leaf]);
            }
            for (unsigned int leaf = 0u; (climbed != 0) && (rules->climb == 2) && (leaf < earlier->leaf_count);
                 leaf += 1u)
            {
                earlier->forward[leaf] =
                    land_peak(buffers, earlier->peaks[leaf], &forward_lags[3u * leaf], buffers->labels[1], later);
            }
            for (unsigned int leaf = 0u; (climbed != 0) && (rules->climb == 2) && (leaf < later->leaf_count);
                 leaf += 1u)
            {
                later->backward[leaf] =
                    land_peak(buffers, later->peaks[leaf], &backward_lags[3u * leaf], buffers->labels[0], earlier);
            }
            platform_cell_released(contact_start[0], platform_place_g_program_owner);
            platform_cell_released(contact_start[1], platform_place_g_program_owner);
            platform_cell_released(contacts[0], platform_place_g_program_owner);
            platform_cell_released(contacts[1], platform_place_g_program_owner);
        }
        if (climbed == 0)
        {
            return 0;
        }
    }
    clocks->landing += engine_clock_microseconds() - mark;
    mark = engine_clock_microseconds();

    if (rules->pick == 0)
    {
        return 1;
    }
    long total = -1L;
    for (;;)
    {
        BodyOverlapRequest overlap;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &overlap, .bytes = EMBED_SIZEOF(overlap), .val = 0);
        overlap.labels_before = climb_machine_labels(buffers->machine, earlier->time);
        overlap.positive_before = climb_machine_positive(buffers->machine, earlier->time);
        overlap.labels_after = climb_machine_labels(buffers->machine, later->time);
        overlap.positive_after = climb_machine_positive(buffers->machine, later->time);
        overlap.axes = 3u;
        overlap.extents[0] = buffers->depth;
        overlap.extents[1] = buffers->height;
        overlap.extents[2] = buffers->width;
        for (unsigned int axis = 0u; axis < 3u; axis += 1u)
        {
            overlap.lag[axis] = lag[axis];
        }
        overlap.voxels = buffers->depth * buffers->height * buffers->width;
        overlap.capacity = buffers->overlap_capacity;
        overlap.peaks_before = buffers->overlap_before;
        overlap.peaks_after = buffers->overlap_after;
        overlap.counts = buffers->overlap_shared;
        EngineError overlap_error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &overlap_error, .bytes = EMBED_SIZEOF(overlap_error), .val = 0);
        overlap.error = &overlap_error;
        total = body_overlap_run_on_device(&overlap);
        if (overlap_error.type != ENGINE_ERROR_NONE)
        {
            track_error_report("overlap", &overlap_error);
        }
        if (total < 0L)
        {
            return 0;
        }
        if ((unsigned long)total <= (unsigned long)buffers->overlap_capacity)
        {
            break;
        }
        buffers->overlap_capacity = (unsigned int)total;
        platform_cell_released(buffers->overlap_before, platform_place_g_program_owner);
        platform_cell_released(buffers->overlap_after, platform_place_g_program_owner);
        platform_cell_released(buffers->overlap_shared, platform_place_g_program_owner);
        // The overlap rooms last across the frames of a set until the buffers go back. No call below the
        // caller holds that life: the persistent tier
        buffers->overlap_before =
            (unsigned int *)platform_cell_taken((embed_word)buffers->overlap_capacity * EMBED_SIZEOF(unsigned int),
                                                platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        buffers->overlap_after =
            (unsigned int *)platform_cell_taken((embed_word)buffers->overlap_capacity * EMBED_SIZEOF(unsigned int),
                                                platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        buffers->overlap_shared =
            (unsigned int *)platform_cell_taken((embed_word)buffers->overlap_capacity * EMBED_SIZEOF(unsigned int),
                                                platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        if ((buffers->overlap_before == EMBED_NULL) || (buffers->overlap_after == EMBED_NULL) ||
            (buffers->overlap_shared == EMBED_NULL))
        {
            return 0;
        }
    }
    const unsigned int pairs = (unsigned int)total;
    // The triples last past this call with the frame, until the frame goes back. No call below the caller holds
    // that life: the persistent tier
    earlier->triple_start =
        (unsigned int *)platform_cell_cleared((embed_word)earlier->leaf_count + 1u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    earlier->triple_after =
        (unsigned int *)platform_cell_taken(((embed_word)pairs + 1u) * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    earlier->triple_shared =
        (unsigned int *)platform_cell_taken(((embed_word)pairs + 1u) * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if ((earlier->triple_start == EMBED_NULL) || (earlier->triple_after == EMBED_NULL) ||
        (earlier->triple_shared == EMBED_NULL))
    {
        return 0;
    }
    unsigned int retained = 0u;
    for (unsigned int pair = 0u; pair < pairs; pair += 1u)
    {
        const int before = engine_leaf_of_peak(earlier->peaks, earlier->leaf_count, buffers->overlap_before[pair]);
        const int after = engine_leaf_of_peak(later->peaks, later->leaf_count, buffers->overlap_after[pair]);
        if ((before < 0) || (after < 0))
        {
            continue;
        }
        earlier->triple_start[(unsigned int)before + 1u] += 1u;
        earlier->triple_after[retained] = (unsigned int)after;
        earlier->triple_shared[retained] = buffers->overlap_shared[pair];
        retained += 1u;
    }
    for (unsigned int leaf = 0u; leaf < earlier->leaf_count; leaf += 1u)
    {
        earlier->triple_start[leaf + 1u] += earlier->triple_start[leaf];
    }
    earlier->triple_count = retained;
    clocks->overlap += engine_clock_microseconds() - mark;
    if (rules->cast != 0)
    {
        const unsigned long long casting = engine_clock_microseconds();
        const int made = cast_triples(buffers, earlier, later);
        clocks->overlap += engine_clock_microseconds() - casting;
        return made;
    }
    if (rules->parallax != 0)
    {
        const unsigned long long moving = engine_clock_microseconds();
        const int made = still_triples(buffers, earlier, later);
        clocks->overlap += engine_clock_microseconds() - moving;
        return made;
    }
    return 1;
}

unsigned long long leaf_disagreement(const TreeFrame *earlier, unsigned int leaf, const TreeFrame *later,
                                     unsigned int other, const unsigned int *band)
{
    const int *const lag =
        (earlier->forward_lag != EMBED_NULL) ? &earlier->forward_lag[3u * (embed_word)leaf] : earlier->lag_to_next;
    const int *const came =
        (earlier->backward_lag != EMBED_NULL) ? &earlier->backward_lag[3u * (embed_word)leaf] : EMBED_NULL;
    const int *const back =
        (later->backward_lag != EMBED_NULL) ? &later->backward_lag[3u * (embed_word)other] : EMBED_NULL;
    const int *const onward =
        (later->forward_lag != EMBED_NULL) ? &later->forward_lag[3u * (embed_word)other] : EMBED_NULL;
    const int other_lag[3] = {(back != EMBED_NULL) ? back[0] : -lag[0], (back != EMBED_NULL) ? back[1] : -lag[1],
                              (back != EMBED_NULL) ? back[2] : -lag[2]};
    const long long ahead = (long long)((later->step_back != 0u) ? later->step_back : 1u);
    const long long behind = (long long)((earlier->step_back != 0u) ? earlier->step_back : 1u);
    const long long onwards = (long long)((later->step_next != 0u) ? later->step_next : 1u);
    int lead[3];
    int other_lead[3];
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        const long long mine =
            (came != EMBED_NULL) ? (-(long long)came[axis] * ahead) : ((long long)lag[axis] * behind);
        const long long theirs =
            (onward != EMBED_NULL) ? (-(long long)onward[axis] * ahead) : ((long long)other_lag[axis] * onwards);
        lead[axis] = (int)((mine + ((mine >= 0LL) ? behind : -behind) / 2LL) / behind);
        other_lead[axis] = (int)((theirs + ((theirs >= 0LL) ? onwards : -onwards) / 2LL) / onwards);
    }
    unsigned long long shortest = 0xFFFFFFFFFFFFFFFFULL;
    for (unsigned int pairing = 0u; pairing < 4u; pairing += 1u)
    {
        const int *const mine = ((pairing & 1u) == 0u) ? lag : lead;
        const int *const theirs = ((pairing & 2u) == 0u) ? other_lag : other_lead;
        unsigned long long magnitude = 0ULL;
        unsigned long long widest = 0ULL;
        for (unsigned int axis = 0u; axis < 3u; axis += 1u)
        {
            const long long apart = (long long)mine[axis] + (long long)theirs[axis];
            const unsigned long long spread = (unsigned long long)((apart < 0LL) ? -apart : apart);
            const unsigned int shift = (band != EMBED_NULL) ? band[axis] : 0u;
            magnitude += ((unsigned long long)(apart * apart) * (unsigned long long)AXIS_WEIGHTS[axis]) >> shift;
            widest = (spread > widest) ? spread : widest;
        }
        unsigned int step = 0u;
        for (unsigned int sweep = 0u; sweep < LINK_SWEEP_STEPS; sweep += 1u)
        {
            step += (unsigned int)((1ULL << step) < widest);
        }
        const unsigned long long swept =
            ((unsigned long long)step << LINK_MAGNITUDE_BITS) | (magnitude & LINK_MAGNITUDE_MASK);
        shortest = (swept < shortest) ? swept : shortest;
    }
    return shortest;
}

static int cast_touched_order(const void *left, const void *right)
{
    const unsigned int one = *(const unsigned int *)left;
    const unsigned int other = *(const unsigned int *)right;
    return (one > other) - (one < other);
}

// The later leaves that `leaf` of the earlier frame meets, at the start of `touched`, each one time. `leaf` meets a
// later leaf through a triple of the earlier frame or through a voxel that lands on it at the lag. The return is the
// count. `mark` must differ from each stamp of an earlier call: the stamp tells a fresh leaf from a leaf already met.
static unsigned int cast_touched(const EngineBuffers *buffers, const TreeFrame *earlier, unsigned int leaf,
                                 unsigned int mark, unsigned int *counts, unsigned int *largest_shared,
                                 unsigned int *stamp, unsigned int *touched)
{
    const long long depth = (long long)buffers->depth;
    const long long height = (long long)buffers->height;
    const long long width = (long long)buffers->width;
    const unsigned int plane = buffers->height * buffers->width;
    const unsigned int *const labels = buffers->labels[1];
    const int *const leaf_at_peak = buffers->leaf_at_peak[1];
    const int *const lag =
        (earlier->forward_lag != EMBED_NULL) ? &earlier->forward_lag[3u * (embed_word)leaf] : earlier->lag_to_next;
    unsigned int met = 0u;
    const unsigned int triple_first = (earlier->triple_start != EMBED_NULL) ? earlier->triple_start[leaf] : 0u;
    const unsigned int triple_end = (earlier->triple_start != EMBED_NULL) ? earlier->triple_start[leaf + 1u] : 0u;
    for (unsigned int pair = triple_first; pair < triple_end; pair += 1u)
    {
        const unsigned int found = earlier->triple_after[pair];
        const unsigned int fresh = (unsigned int)(stamp[found] != mark);
        touched[met] = found;
        met += fresh;
        counts[found] = (fresh != 0u) ? 0u : counts[found];
        largest_shared[found] = (fresh != 0u) ? 0u : largest_shared[found];
        stamp[found] = mark;
        largest_shared[found] = (earlier->triple_shared[pair] > largest_shared[found]) ? earlier->triple_shared[pair]
                                                                                       : largest_shared[found];
    }
    for (unsigned int at = buffers->leaf_start[0][leaf]; at < buffers->leaf_start[0][leaf + 1u]; at += 1u)
    {
        const unsigned int voxel = buffers->leaf_voxels[0][at];
        const unsigned int rest = voxel % plane;
        const long long z = (long long)(voxel / plane) + (long long)lag[0];
        const long long y = (long long)(rest / buffers->width) + (long long)lag[1];
        const long long x = (long long)(rest % buffers->width) + (long long)lag[2];
        const int inside = (z >= 0LL) && (z < depth) && (y >= 0LL) && (y < height) && (x >= 0LL) && (x < width);
        const unsigned int landed = (unsigned int)(((z * height) + y) * width + x);
        const int other = (inside != 0) ? leaf_at_peak[labels[landed]] : -1;
        if (other < 0)
        {
            continue;
        }
        const unsigned int found = (unsigned int)other;
        const unsigned int fresh = (unsigned int)(stamp[found] != mark);
        touched[met] = found;
        met += fresh;
        counts[found] = (fresh != 0u) ? 0u : counts[found];
        largest_shared[found] = (fresh != 0u) ? 0u : largest_shared[found];
        stamp[found] = mark;
        counts[found] += 1u;
    }
    return met;
}

static int cast_triples(EngineBuffers *buffers, TreeFrame *earlier, const TreeFrame *later)
{
    int *const leaf_at_peak = buffers->leaf_at_peak[1];
    unsigned int *const counts =
        (unsigned int *)platform_cell_cleared((embed_word)later->leaf_count + 1u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const largest_shared =
        (unsigned int *)platform_cell_cleared((embed_word)later->leaf_count + 1u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const stamp =
        (unsigned int *)platform_cell_cleared((embed_word)later->leaf_count + 1u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const touched =
        (unsigned int *)platform_cell_taken(((embed_word)later->leaf_count + 1u) * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const sort_scratch =
        (unsigned int *)platform_cell_taken(((embed_word)later->leaf_count + 1u) * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    // The starts, the after and the shared become the triples of the frame, and they last until the frame goes back.
    // No call below the caller holds that life: the persistent tier
    unsigned int *const starts =
        (unsigned int *)platform_cell_cleared((embed_word)earlier->leaf_count + 2u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    int ok = (counts != EMBED_NULL) && (largest_shared != EMBED_NULL) && (stamp != EMBED_NULL) &&
             (touched != EMBED_NULL) && (sort_scratch != EMBED_NULL) && (starts != EMBED_NULL);
    for (unsigned int leaf = 0u; (ok != 0) && (leaf < later->leaf_count); leaf += 1u)
    {
        leaf_at_peak[later->peaks[leaf]] = (int)leaf;
    }
    // The first pass counts the triples of each leaf. The after and the shared take their cells one time at the sum
    embed_word total = 0u;
    for (unsigned int leaf = 0u; (ok != 0) && (leaf < earlier->leaf_count); leaf += 1u)
    {
        const unsigned int met =
            cast_touched(buffers, earlier, leaf, leaf + 1u, counts, largest_shared, stamp, touched);
        starts[leaf + 1u] = met;
        total += (embed_word)met;
    }
    if (ok != 0)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = stamp,
                   .bytes = ((embed_word)later->leaf_count + 1u) * EMBED_SIZEOF(unsigned int), .val = 0);
    }
    unsigned int *const after = (unsigned int *)platform_cell_taken(
        (total + 1u) * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    unsigned int *const shared = (unsigned int *)platform_cell_taken(
        (total + 1u) * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    ok = (ok != 0) && (after != EMBED_NULL) && (shared != EMBED_NULL);
    unsigned int retained = 0u;
    for (unsigned int leaf = 0u; (ok != 0) && (leaf < earlier->leaf_count); leaf += 1u)
    {
        const unsigned int met =
            cast_touched(buffers, earlier, leaf, leaf + 1u, counts, largest_shared, stamp, touched);
        // the leaves met in their order, by the sort of MMgr, a merge through the scratch cell
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = touched, .bytes = EMBED_SIZEOF(unsigned int),
                         .scratch = sort_scratch, .count = (embed_word)met, .order = cast_touched_order);
        for (unsigned int step = 0u; (ok != 0) && (step < met); step += 1u)
        {
            after[retained] = touched[step];
            shared[retained] = (counts[touched[step]] > largest_shared[touched[step]]) ? counts[touched[step]]
                                                                                       : largest_shared[touched[step]];
            counts[touched[step]] = 0u;
            largest_shared[touched[step]] = 0u;
            retained += 1u;
        }
        starts[leaf + 1u] = met;
    }
    for (unsigned int leaf = 0u; (ok != 0) && (leaf < earlier->leaf_count); leaf += 1u)
    {
        starts[leaf + 1u] += starts[leaf];
    }
    for (unsigned int leaf = 0u; leaf < later->leaf_count; leaf += 1u)
    {
        leaf_at_peak[later->peaks[leaf]] = -1;
    }
    platform_cell_released(counts, platform_place_g_program_owner);
    platform_cell_released(largest_shared, platform_place_g_program_owner);
    platform_cell_released(stamp, platform_place_g_program_owner);
    platform_cell_released(touched, platform_place_g_program_owner);
    platform_cell_released(sort_scratch, platform_place_g_program_owner);
    if (ok == 0)
    {
        platform_cell_released(starts, platform_place_g_program_owner);
        platform_cell_released(after, platform_place_g_program_owner);
        platform_cell_released(shared, platform_place_g_program_owner);
        return 0;
    }
    platform_cell_released(earlier->triple_start, platform_place_g_program_owner);
    platform_cell_released(earlier->triple_after, platform_place_g_program_owner);
    platform_cell_released(earlier->triple_shared, platform_place_g_program_owner);
    earlier->triple_start = starts;
    earlier->triple_after = after;
    earlier->triple_shared = shared;
    earlier->triple_count = retained;
    return 1;
}

static void object_center(const TreeFrame *frame, unsigned int object, long long *center)
{
    unsigned long long voxels = 0ULL;
    unsigned long long sums[3] = {0ULL, 0ULL, 0ULL};
    for (unsigned int member = frame->member_start[object]; member < frame->member_start[object + 1u]; member += 1u)
    {
        const unsigned int leaf = frame->members[member];
        voxels += (unsigned long long)frame->sizes[leaf];
        for (unsigned int axis = 0u; axis < 3u; axis += 1u)
        {
            sums[axis] += frame->sums[(3u * (embed_word)leaf) + axis];
        }
    }
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        center[axis] = (long long)(((sums[axis] * 2ULL) + voxels) / (voxels * 2ULL));
    }
}

unsigned long long track_bend(const TreeFrame *before, const TreeFrame *earlier, unsigned int object,
                              const TreeFrame *later, unsigned int candidate, const TreeFrame *after,
                              unsigned int by_band)
{
    long long here[3];
    long long there[3];
    object_center(earlier, object, here);
    object_center(later, candidate, there);
    unsigned long long bend = 0ULL;
    unsigned int came_from = 0xFFFFFFFFu;
    unsigned long long widest = 0ULL;
    for (unsigned int member = earlier->member_start[object];
         (before != EMBED_NULL) && (earlier->backward != EMBED_NULL) && (member < earlier->member_start[object + 1u]);
         member += 1u)
    {
        const unsigned int leaf = earlier->members[member];
        const int back = earlier->backward[leaf];
        const unsigned long long voxels = band_or_count(by_band, earlier->sizes[leaf]);
        came_from = ((back >= 0) && (voxels > widest)) ? before->object_of[(unsigned int)back] : came_from;
        widest = ((back >= 0) && (voxels > widest)) ? voxels : widest;
    }
    if (came_from != 0xFFFFFFFFu)
    {
        long long was[3];
        object_center(before, came_from, was);
        for (unsigned int axis = 0u; axis < 3u; axis += 1u)
        {
            const long long turn = (there[axis] - here[axis]) - (here[axis] - was[axis]);
            bend += (unsigned long long)(turn * turn) * (unsigned long long)AXIS_WEIGHTS[axis];
        }
    }
    unsigned int goes_to = 0xFFFFFFFFu;
    widest = 0ULL;
    for (unsigned int member = later->member_start[candidate];
         (after != EMBED_NULL) && (later->forward != EMBED_NULL) && (member < later->member_start[candidate + 1u]);
         member += 1u)
    {
        const unsigned int leaf = later->members[member];
        const int onward = later->forward[leaf];
        const unsigned long long voxels = band_or_count(by_band, later->sizes[leaf]);
        goes_to = ((onward >= 0) && (voxels > widest)) ? after->object_of[(unsigned int)onward] : goes_to;
        widest = ((onward >= 0) && (voxels > widest)) ? voxels : widest;
    }
    if (goes_to != 0xFFFFFFFFu)
    {
        long long will[3];
        object_center(after, goes_to, will);
        for (unsigned int axis = 0u; axis < 3u; axis += 1u)
        {
            const long long turn = (will[axis] - there[axis]) - (there[axis] - here[axis]);
            bend += (unsigned long long)(turn * turn) * (unsigned long long)AXIS_WEIGHTS[axis];
        }
    }
    return bend;
}

static int still_triples(EngineBuffers *buffers, TreeFrame *earlier, const TreeFrame *later)
{
    const long long depth = (long long)buffers->depth;
    const long long height = (long long)buffers->height;
    const long long width = (long long)buffers->width;
    const unsigned int plane = buffers->height * buffers->width;
    const unsigned int *const labels = buffers->labels[1];
    int *const leaf_at_peak = buffers->leaf_at_peak[1];
    platform_cell_released(earlier->triple_still, platform_place_g_program_owner);
    // The still triples last past this call with the frame, until the frame goes back. No call below the caller
    // holds that life: the persistent tier
    earlier->triple_still =
        (unsigned int *)platform_cell_cleared((embed_word)earlier->triple_count + 1u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    int ok = (earlier->triple_still != EMBED_NULL) ? 1 : 0;
    for (unsigned int leaf = 0u; (ok != 0) && (leaf < later->leaf_count); leaf += 1u)
    {
        leaf_at_peak[later->peaks[leaf]] = (int)leaf;
    }
    for (unsigned int leaf = 0u; (ok != 0) && (leaf < earlier->leaf_count); leaf += 1u)
    {
        const unsigned long long own_voxels = (unsigned long long)earlier->sizes[leaf];
        const unsigned int first = earlier->triple_start[leaf];
        const unsigned int end = earlier->triple_start[leaf + 1u];
        for (unsigned int pair = first; pair < end; pair += 1u)
        {
            const unsigned int other = earlier->triple_after[pair];
            const unsigned long long other_voxels = (unsigned long long)later->sizes[other];
            long long step[3];
            for (unsigned int axis = 0u; axis < 3u; axis += 1u)
            {
                const unsigned long long mine = earlier->sums[(3u * (embed_word)leaf) + axis];
                const unsigned long long theirs = later->sums[(3u * (embed_word)other) + axis];
                const long long from = (long long)(((mine * 2ULL) + own_voxels) / (own_voxels * 2ULL));
                const long long to = (long long)(((theirs * 2ULL) + other_voxels) / (other_voxels * 2ULL));
                step[axis] = to - from;
            }
            unsigned int still = 0u;
            for (unsigned int at = buffers->leaf_start[0][leaf]; at < buffers->leaf_start[0][leaf + 1u]; at += 1u)
            {
                const unsigned int voxel = buffers->leaf_voxels[0][at];
                const unsigned int rest = voxel % plane;
                const long long z = (long long)(voxel / plane) + step[0];
                const long long y = (long long)(rest / buffers->width) + step[1];
                const long long x = (long long)(rest % buffers->width) + step[2];
                const int inside = (z >= 0LL) && (z < depth) && (y >= 0LL) && (y < height) && (x >= 0LL) && (x < width);
                const unsigned int moved = (unsigned int)(((z * height) + y) * width + x);
                const int met = (inside != 0) ? leaf_at_peak[labels[moved]] : -1;
                still += (unsigned int)(met == (int)other);
            }
            earlier->triple_still[pair] = still;
        }
    }
    for (unsigned int leaf = 0u; leaf < later->leaf_count; leaf += 1u)
    {
        leaf_at_peak[later->peaks[leaf]] = -1;
    }
    return ok;
}
