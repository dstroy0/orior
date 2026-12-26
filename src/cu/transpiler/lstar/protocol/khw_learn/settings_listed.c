// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// settings_listed.c: the encodings that the register pass and the tie round ask of a form (settings_listed.h)
#include "settings_listed.h"
#include "../../../../../../includes/compute/transpiler/transpiler_ladder/transpiler_ladder_calls.h"
#include "../../../../../../includes/platform/platform.h"
#include "form_fields.h"
#include "runs_cases.h"

// `form` with its bits `first` to `last` set to `setting`, at the next place of `listed`
static void khw_setting_added(const KhwAnswered *form, unsigned int first, unsigned int last, unsigned int setting,
                              KhwSettingTable *listed)
{
    unsigned long long low = form->low;
    unsigned long long high = form->high;
    khw_run_write(&low, &high, first, last, setting);
    listed->low[listed->count] = low;
    listed->high[listed->count] = high;
    listed->count += 1u;
}

// each of the `fields` fields at `first` and `bits`, set whole to each of the `probes` settings
static void khw_fields_set(const KhwAnswered *form, const unsigned int *first, const unsigned int *bits,
                           unsigned int fields, const unsigned int *settings, unsigned int probes,
                           KhwSettingTable *listed)
{
    for (unsigned int field = 0u; field < fields; field += 1u)
    {
        for (unsigned int setting = 0u; setting < probes; setting += 1u)
        {
            khw_setting_added(form, first[field], first[field] + bits[field] - 1u, settings[setting], listed);
        }
    }
}

// For the first stage of a frame form, they are two for each field of the form at the probe place. The field goes whole
// to the register of the index, and to that of the record. A frame form that holds its address asks none of them.
//
// A wide product form sets each whole register field of khw_register_fields to each setting of the stage. A ladder form
// that is no predicate form does the same. Otherwise they are the settings of each run for the stage, with the run set
// to each
void khw_stage_listed(const KhwAnswered *form, unsigned int stage, const KhwAnswered *probed_form,
                      KhwSettingTable *listed)
{
    unsigned int first[KHW_RUNS];
    unsigned int bits[KHW_RUNS];
    unsigned int settings[KHW_SETTINGS];
    listed->count = 0u;
    const int ladder = (form->frame == (unsigned int)FRAME_RELATION_COUNT) && !khw_form_is_wide(form) &&
                       !ladder_predicate(form->anchor);
    if ((khw_form_is_wide(form) && !khw_form_is_wide_frame(form)) || ladder)
    {
        const unsigned int fields = khw_register_fields(form, first, bits);
        const unsigned int probes = khw_run_settings(form, stage, 0u, settings);
        khw_fields_set(form, first, bits, fields, settings, probes, listed);
        return;
    }
    if ((form->frame != (unsigned int)FRAME_RELATION_COUNT) && (stage == 0u))
    {
        // a frame form that holds its address, from the listing, asks nothing in the first stage
        if (khw_frame_addressed(form))
        {
            return;
        }
        const unsigned int fields = khw_probe_fields(probed_form, first, bits);
        settings[0] = khw_fixed_register("index");
        settings[1] = khw_fixed_register("record");
        khw_fields_set(form, first, bits, fields, settings, 2u, listed);
        return;
    }
    for (unsigned int run = 0u; run < form->runs; run += 1u)
    {
        const unsigned int probes = khw_run_settings(form, stage, run, settings);
        for (unsigned int setting = 0u; setting < probes; setting += 1u)
        {
            khw_setting_added(form, form->first[run], form->last[run], settings[setting], listed);
        }
    }
}

void khw_ties_listed(const KhwAnswered *form, unsigned int guard_first, unsigned int guard_bits,
                     KhwSettingTable *listed)
{
    unsigned int not_run = 0u;
    unsigned int candidate[KHW_RUNS];
    const unsigned int candidates = khw_tie_candidates(form, guard_first, guard_bits, &not_run, candidate);
    listed->count = 0u;
    for (unsigned int at = 0u; at < candidates; at += 1u)
    {
        unsigned long long low = form->low;
        unsigned long long high = form->high;
        const unsigned int run = candidate[at];
        khw_run_write(&low, &high, form->first[run], form->first[run],
                      khw_run_read(low, high, form->first[run], form->first[run]) ^ 1ULL);
        khw_run_write(&low, &high, form->first[not_run], form->first[not_run],
                      khw_run_read(low, high, form->first[not_run], form->first[not_run]) ^ 1ULL);
        listed->low[at] = low;
        listed->high[at] = high;
        listed->count += 1u;
    }
}

void khw_run_registers_listed(const KhwAnswered *form, KhwSettingTable *listed)
{
    listed->count = 0u;
    for (unsigned int run = 0u; run < form->runs; run += 1u)
    {
        khw_setting_added(form, form->first[run], form->last[run], KHW_FIRST_REGISTER, listed);
        khw_setting_added(form, form->first[run], form->last[run], KHW_SECOND_REGISTER, listed);
    }
}

void khw_bit_turned(const KhwAnswered *form, unsigned int bit, unsigned long long *low, unsigned long long *high)
{
    *low = form->low;
    *high = form->high;
    khw_run_write(low, high, bit, bit, khw_run_read(*low, *high, bit, bit) ^ 1ULL);
}
