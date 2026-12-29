// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// climb_machine_run.cu: the options of where to land, the spiral, pending pairs and the run
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "climb_machine_internal.h"

extern "C" void climb_machine_land_by_mass(ClimbMachine *machine, unsigned int by_mass)
{
    if (machine != EMBED_NULL)
    {
        machine->land_by_mass = (by_mass != 0u) ? 1u : 0u;
    }
}

extern "C" int climb_machine_spiral(ClimbMachine *machine, const ClimbMachineSpiral *spiral)
{
    if (machine == EMBED_NULL)
    {
        return 0;
    }
    if (!MACHINE_CHECK((spiral->tries <= spiral->steps) && ((spiral->tries == 0u) || (spiral->offsets != EMBED_NULL)),
                       machine, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    machine->spiral_tries = spiral->tries + 1u;
    if (spiral->tries == 0u)
    {
        return 1;
    }
    // the offsets of the spiral, a persistent cell of the pool of the device that the machine holds until it closes. A
    // longer table takes a new cell
    const unsigned long long bytes = (unsigned long long)spiral->tries * 3ULL * EMBED_SIZEOF(int);
    if (machine->spiral_steps < spiral->tries)
    {
        machine_cell_given((void **)&machine->device_spiral);
        machine->spiral_steps = (machine_cell_taken((void **)&machine->device_spiral, bytes) != 0) ? spiral->tries : 0u;
    }
    return MACHINE_CHECK((machine->spiral_steps != 0u) &&
                             (tessera_job_crossed_into(machine->device_spiral, spiral->offsets, bytes) != 0),
                         machine, ENGINE_ERROR_RESOURCE)
               ? 1
               : 0;
}

extern "C" const unsigned int *climb_machine_labels(const ClimbMachine *machine, unsigned int frame)
{
    if (machine == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    const unsigned int resident = (unsigned int)(machine->scratch_frame[1] == frame);
    const unsigned int has = (unsigned int)((frame != CLIMB_MACHINE_EMPTY) && ((machine->scratch_frame[0] == frame) ||
                                                                               (machine->scratch_frame[1] == frame)));
    return (has != 0u) ? &machine->scratch_labels[(embed_word)resident * (embed_word)machine->geometry.voxels]
                       : EMBED_NULL;
}

extern "C" const unsigned long long *climb_machine_positive(const ClimbMachine *machine, unsigned int frame)
{
    const unsigned int resident = (machine != EMBED_NULL) ? machine_resident_of(machine, frame) : CLIMB_MACHINE_EMPTY;
    return (resident == CLIMB_MACHINE_EMPTY)
               ? EMBED_NULL
               : &machine->positive[(embed_word)resident * (embed_word)machine->geometry.words];
}

extern "C" int climb_machine_pend(ClimbMachine *machine, const ClimbMachinePair *pair)
{
    if (machine == EMBED_NULL)
    {
        return 0;
    }
    if (!MACHINE_CHECK((pair != EMBED_NULL) && (machine_resident_of(machine, pair->earlier) != CLIMB_MACHINE_EMPTY) &&
                           (machine_resident_of(machine, pair->later) != CLIMB_MACHINE_EMPTY),
                       machine, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    // the pair goes in at the count pended since the last run, over a pair of a run before it
    const unsigned long long at = (unsigned long long)machine->pending_count;
    const int room = (at < machine->pending.count) || platform_array_counted(&machine->pending, at + 1ULL);
    if (!MACHINE_CHECK(room && platform_array_written(&machine->pending, at, pair), machine, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }
    machine->pending_count += 1u;
    return 1;
}

extern "C" int climb_machine_run(ClimbMachine *machine)
{
    if (machine == EMBED_NULL)
    {
        return 0;
    }
    const unsigned int pairs = machine->pending_count;
    if (pairs == 0u)
    {
        return 1;
    }
    const MachineGeometry geometry = machine->geometry;
    const embed_word sides = 2u * (embed_word)pairs;
    embed_word climbers = 0u;
    embed_word entries = 0u;
    for (unsigned int pair = 0u; pair < pairs; pair += 1u)
    {
        ClimbMachinePair pending_pair;
        if (!MACHINE_CHECK(platform_array_read(&machine->pending, pair, &pending_pair), machine, ENGINE_ERROR_LOGIC))
        {
            return 0;
        }
        const ClimbMachinePair *const pending = &pending_pair;
        const unsigned int residents[2] = {machine_resident_of(machine, pending->earlier),
                                           machine_resident_of(machine, pending->later)};
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            const unsigned int resident = residents[side];
            const unsigned int *const leaf_bundles = machine->resident_leaf_bundles[resident];
            const unsigned int *const contact_start = machine->resident_contact_start[resident];
            if (!MACHINE_CHECK(leaf_bundles != EMBED_NULL, machine, ENGINE_ERROR_REQUEST))
            {
                return 0;
            }
            climbers += (embed_word)machine->resident_leaves[resident];
            entries += (embed_word)leaf_bundles[machine->resident_leaves[resident]];
            for (unsigned int leaf = 0u; (contact_start != EMBED_NULL) && (leaf < machine->resident_leaves[resident]);
                 leaf += 1u)
            {
                for (unsigned int contact = contact_start[leaf]; contact < contact_start[leaf + 1u]; contact += 1u)
                {
                    const unsigned int near = machine->resident_contacts[resident][contact];
                    entries += (embed_word)(leaf_bundles[near + 1u] - leaf_bundles[near]);
                }
            }
        }
    }
    int ok = 1;
    if (sides > machine->side_capacity)
    {
        ok = ok && machine_grow((void **)&machine->side_residents, (void **)&machine->device_side_residents,
                                sides * 2u * EMBED_SIZEOF(unsigned int));
        machine->side_capacity = (ok != 0) ? sides : 0u;
    }
    if ((ok != 0) && (climbers + 1u > machine->climber_capacity))
    {
        const embed_word capacity = climbers + (climbers / 2u) + 1u;
        ok = ok && machine_grow((void **)&machine->climber_side, (void **)&machine->device_climber_side,
                                capacity * EMBED_SIZEOF(unsigned int));
        ok = ok && machine_grow((void **)&machine->climber_peak, (void **)&machine->device_climber_peak,
                                capacity * EMBED_SIZEOF(unsigned int));
        ok = ok && machine_grow((void **)&machine->climber_entry_start, (void **)&machine->device_climber_entry_start,
                                (capacity + 1u) * EMBED_SIZEOF(unsigned int));
        ok = ok && machine_grow((void **)&machine->centers, (void **)&machine->device_centers,
                                capacity * 3u * EMBED_SIZEOF(int));
        ok = ok && machine_grow((void **)&machine->active, (void **)&machine->device_active,
                                capacity * EMBED_SIZEOF(unsigned int));
        ok = ok && machine_grow((void **)&machine->landed, (void **)&machine->device_landed,
                                capacity * EMBED_SIZEOF(unsigned int));
        ok = ok && machine_grow((void **)&machine->final_score, (void **)&machine->device_final_score,
                                capacity * EMBED_SIZEOF(unsigned int));
        machine->climber_capacity = (ok != 0) ? capacity : 0u;
    }
    if ((ok != 0) && (entries + 1u > machine->entry_capacity))
    {
        const embed_word capacity = entries + (entries / 2u) + 1u;
        ok = ok && machine_grow((void **)&machine->entry_first, (void **)&machine->device_entry_first,
                                capacity * EMBED_SIZEOF(unsigned int));
        ok = ok && machine_grow((void **)&machine->entry_end, (void **)&machine->device_entry_end,
                                capacity * EMBED_SIZEOF(unsigned int));
        ok = ok && machine_grow((void **)&machine->entry_climber, (void **)&machine->device_entry_climber,
                                capacity * EMBED_SIZEOF(unsigned int));
        machine_cell_given((void **)&machine->device_scores);
        ok = ok &&
             machine_cell_taken((void **)&machine->device_scores,
                                (unsigned long long)capacity * CLIMB_MACHINE_CANDIDATES * EMBED_SIZEOF(unsigned int));
        machine->entry_capacity = (ok != 0) ? capacity : 0u;
    }
    if (!MACHINE_CHECK(ok, machine, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }

    unsigned int climber = 0u;
    unsigned int entry = 0u;
    for (unsigned int pair = 0u; pair < pairs; pair += 1u)
    {
        ClimbMachinePair pending_pair;
        if (!MACHINE_CHECK(platform_array_read(&machine->pending, pair, &pending_pair), machine, ENGINE_ERROR_LOGIC))
        {
            return 0;
        }
        const ClimbMachinePair *const pending = &pending_pair;
        const unsigned int earlier = machine_resident_of(machine, pending->earlier);
        const unsigned int later = machine_resident_of(machine, pending->later);
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            const unsigned int index = (2u * pair) + side;
            const unsigned int own = (side == 0u) ? earlier : later;
            const int sign = (side == 0u) ? 1 : -1;
            const unsigned int *const peaks = (side == 0u) ? pending->earlier_peaks : pending->later_peaks;
            const unsigned int *const leaf_bundles = machine->resident_leaf_bundles[own];
            const unsigned int *const contact_start = machine->resident_contact_start[own];
            const unsigned int run_base = (unsigned int)((embed_word)own * machine->run_capacity);
            machine->side_residents[2u * index] = own;
            machine->side_residents[(2u * index) + 1u] = (side == 0u) ? later : earlier;
            for (unsigned int leaf = 0u; leaf < machine->resident_leaves[own]; leaf += 1u)
            {
                machine->climber_side[climber] = index;
                machine->climber_peak[climber] = peaks[leaf];
                machine->climber_entry_start[climber] = entry;
                machine->centers[3u * climber] = sign * pending->lag[0];
                machine->centers[(3u * climber) + 1u] = sign * pending->lag[1];
                machine->centers[(3u * climber) + 2u] = sign * pending->lag[2];
                machine->active[climber] = 1u;
                unsigned int part = leaf;
                unsigned int next_contact = (contact_start != EMBED_NULL) ? contact_start[leaf] : 0u;
                const unsigned int last_contact = (contact_start != EMBED_NULL) ? contact_start[leaf + 1u] : 0u;
                for (;;)
                {
                    for (unsigned int bundle = leaf_bundles[part]; bundle < leaf_bundles[part + 1u]; bundle += 1u)
                    {
                        machine->entry_first[entry] = run_base + machine->resident_bundle_first[own][bundle];
                        machine->entry_end[entry] = run_base + machine->resident_bundle_end[own][bundle];
                        machine->entry_climber[entry] = climber;
                        entry += 1u;
                    }
                    if (next_contact >= last_contact)
                    {
                        break;
                    }
                    part = machine->resident_contacts[own][next_contact];
                    next_contact += 1u;
                }
                climber += 1u;
            }
        }
    }
    machine->climber_entry_start[climber] = entry;
    const unsigned long long climber_words = (unsigned long long)climbers * EMBED_SIZEOF(unsigned int);
    const unsigned long long entry_words = (unsigned long long)entries * EMBED_SIZEOF(unsigned int);
    ok = ok &&
         tessera_job_crossed_into(machine->device_side_residents, machine->side_residents,
                                  (unsigned long long)sides * 2ULL * EMBED_SIZEOF(unsigned int)) &&
         tessera_job_crossed_into(machine->device_climber_side, machine->climber_side, climber_words) &&
         tessera_job_crossed_into(machine->device_climber_peak, machine->climber_peak, climber_words) &&
         tessera_job_crossed_into(machine->device_climber_entry_start, machine->climber_entry_start,
                                  climber_words + EMBED_SIZEOF(unsigned int)) &&
         tessera_job_crossed_into(machine->device_centers, machine->centers,
                                  (unsigned long long)climbers * 3ULL * EMBED_SIZEOF(int)) &&
         tessera_job_crossed_into(machine->device_active, machine->active, climber_words) &&
         tessera_job_crossed_into(machine->device_entry_first, machine->entry_first, entry_words) &&
         tessera_job_crossed_into(machine->device_entry_end, machine->entry_end, entry_words) &&
         tessera_job_crossed_into(machine->device_entry_climber, machine->entry_climber, entry_words);

    const unsigned int climber_blocks = (climber + CLIMB_MACHINE_BLOCK - 1u) / CLIMB_MACHINE_BLOCK;
    if ((ok != 0) && (climber != 0u))
    {
        const MachineClimbJob job = {machine->run_start,
                                     machine->run_length,
                                     machine->device_entry_first,
                                     machine->device_entry_end,
                                     machine->device_entry_climber,
                                     entry,
                                     machine->device_climber_side,
                                     machine->device_side_residents,
                                     machine->device_climber_entry_start,
                                     climber,
                                     machine->device_centers,
                                     machine->device_active,
                                     machine->positive,
                                     geometry,
                                     machine->device_scores,
                                     machine->device_moved,
                                     machine->device_final_score};
        ok = machine_climbed(&job);
    }

    if ((ok != 0) && (climber != 0u))
    {
        if (machine->land_by_mass != 0u)
        {
            PLATFORM_DEVICE_LAUNCH(
                machine_land_mass_kernel, climber_blocks, CLIMB_MACHINE_BLOCK, 0u, machine->device_climber_side,
                machine->device_side_residents, machine->device_climber_entry_start, machine->device_entry_first,
                machine->device_entry_end, machine->device_centers, machine->row_first, machine->run_at_row,
                machine->run_start, machine->run_length, machine->run_leaf, (unsigned int)machine->run_capacity,
                climber, machine->device_spiral, (machine->spiral_tries != 0u) ? machine->spiral_tries : 1u, geometry,
                machine->device_landed);
        }
        else
        {
            PLATFORM_DEVICE_LAUNCH(machine_land_kernel, climber_blocks, CLIMB_MACHINE_BLOCK, 0u,
                                   machine->device_climber_side, machine->device_side_residents,
                                   machine->device_climber_peak, machine->device_centers, machine->row_first,
                                   machine->run_at_row, machine->run_start, machine->run_length, machine->run_leaf,
                                   (unsigned int)machine->run_capacity, climber, geometry, machine->device_landed);
        }
        ok = machine_launched();
    }
    ok = ok &&
         tessera_job_crossed_out(machine->centers, machine->device_centers,
                                 (unsigned long long)climbers * 3ULL * EMBED_SIZEOF(int)) &&
         tessera_job_crossed_out(machine->landed, machine->device_landed, climber_words) &&
         tessera_job_crossed_out(machine->final_score, machine->device_final_score, climber_words);

    climber = 0u;
    for (unsigned int pair = 0u; (ok != 0) && (pair < pairs); pair += 1u)
    {
        ClimbMachinePair pending_pair;
        if (!MACHINE_CHECK(platform_array_read(&machine->pending, pair, &pending_pair), machine, ENGINE_ERROR_LOGIC))
        {
            ok = 0;
            break;
        }
        const ClimbMachinePair *const pending = &pending_pair;
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            const unsigned int leaves = (side == 0u) ? pending->earlier_leaves : pending->later_leaves;
            int *const lag_out = (side == 0u) ? pending->forward_lags : pending->backward_lags;
            int *const landing_out = (side == 0u) ? pending->forward : pending->backward;
            unsigned int *const final_score_out =
                (side == 0u) ? pending->forward_final_score : pending->backward_final_score;
            for (unsigned int leaf = 0u; leaf < leaves; leaf += 1u)
            {
                if (final_score_out != EMBED_NULL)
                {
                    final_score_out[leaf] = machine->final_score[climber];
                }
                lag_out[3u * leaf] = machine->centers[3u * climber];
                lag_out[(3u * leaf) + 1u] = machine->centers[(3u * climber) + 1u];
                lag_out[(3u * leaf) + 2u] = machine->centers[(3u * climber) + 2u];
                landing_out[leaf] = (machine->landed[climber] == CLIMB_MACHINE_OUTSIDE) ? CLIMB_MACHINE_NO_LEAF
                                                                                        : (int)machine->landed[climber];
                climber += 1u;
            }
        }
    }
    ok = MACHINE_CHECK(ok, machine, ENGINE_ERROR_RESOURCE);
    machine->ran_count = (ok != 0) ? pairs : 0u;
    machine->pending_count = 0u;
    return ok;
}
