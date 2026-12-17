// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// relation_fields.c: the relation: the fields queried
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "khw_learn_internal.h"
#include "memoria_operor/memoria_operor.h"

// The runs of a predicate form, read from its own encoding, with no question queried:
//
// - a run inside a field that the .ksc names for a predicate that holds P0 is the destination, the place of the
//   answer, a predicate. One that holds another predicate is an operand with no place.
// - a run inside a register field that holds the register of the first word is the place of the first word. One that
//   holds the register of the second word is the place of the second. It is the other way round where the form reads
//   the words swapped.
// - every other run is an operand with no place, kept as seen.
//
// The phase reads as classified where a run is at every place of the tuple of the relation, and as void otherwise
static void khw_predicate_runs_read(KhwAnswered *form)
{
    static const char *const s_predicate_fields[] = {"guard", "pl", "pu", "pv", "pg", "po", "pt"};
    const unsigned int words = s_ladder_words[form->anchor];
    for (unsigned int run = 0u; run < form->runs; run += 1u)
    {
        char field[64] = "";
        unsigned int first = 0u;
        unsigned int bits = 0u;
        form->place[run] = KHW_PLACE_NONE;
        form->type[run] = KHW_TYPE_REGISTER;
        if (!khw_field_covering(form->first[run], form->last[run], field, sizeof(field), &first, &bits))
        {
            continue;
        }
        const unsigned long long value = khw_run_read(form->low, form->high, first, first + bits - 1u);
        int predicate = 0;
        for (unsigned int each = 0u; each < (sizeof(s_predicate_fields) / sizeof(s_predicate_fields[0])); each += 1u)
        {
            predicate =
                predicate || (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = field, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                         .other = s_predicate_fields[each], .ci = EMBED_FALSE));
        }
        if (predicate)
        {
            form->type[run] = KHW_TYPE_PREDICATE;
            form->place[run] = ((value == 0ULL) &&
                                (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = field,
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "guard", .ci = EMBED_FALSE)))
                                   ? words
                                   : KHW_PLACE_NONE;
        }
        else if (value == KHW_FIRST_REGISTER)
        {
            form->place[run] = (form->swapped != 0) ? 1u : 0u;
        }
        else if (value == KHW_SECOND_REGISTER)
        {
            form->place[run] = (form->swapped != 0) ? 0u : 1u;
        }
    }
    // a register run at a place goes whole to its register field, as the register pass reads a ladder form
    khw_register_runs_whole(form);
    form->phase = khw_places_whole(form->place, form->runs, words) ? KHW_PHASE_CLASSIFIED : KHW_PHASE_VOID;
}

static void khw_registers_read(KhwAnswered *form, unsigned int at, const KhwStaged *stage, unsigned int stage_number)
{
    if (form->frame != (unsigned int)FRAME_RELATION_COUNT)
    {
        (stage_number == 0u) ? khw_frame_addresses_read(form, at, stage) : khw_frame_registers_read(form, at, stage);
        return;
    }
    if (khw_form_is_wide_frame(form))
    {
        khw_wide_frame_registers_read(form, at, stage);
        return;
    }
    if (khw_form_is_wide(form))
    {
        khw_wide_registers_read(form, at, stage);
        return;
    }
    if (ladder_predicate(form->anchor))
    {
        khw_predicate_runs_read(form);
        return;
    }
    khw_ladder_registers_read(form, at, stage);
}

// The forms of `s_staged` from `first` to `staged`, read from the round carried, each as `stage_number` reads it. The
// questions of a form start at its place in the round. They end at the place of the next form, or at the end.
//
// The call does not read a form with a question that did not reach the part. It marks the form in `unreached` at its
// place in the list of the pass. Thus the form keeps its phase, and a later stage of the pass does not query it. The
// return is the count whose phase then reads as classified
static unsigned int khw_staged_read(KhwStaged *staged_forms, unsigned int first, unsigned int staged,
                                    unsigned int stage_number, unsigned char *unreached)
{
    unsigned int classified = 0u;
    for (unsigned int read = first; read < staged; read += 1u)
    {
        const unsigned int end = ((read + 1u) < staged) ? staged_forms[read + 1u].at : s_pooled;
        if (!khw_round_reached(staged_forms[read].at, end - staged_forms[read].at))
        {
            unreached[staged_forms[read].listed] = 1u;
            continue;
        }
        khw_registers_read(staged_forms[read].form, staged_forms[read].at, &staged_forms[read], stage_number);
        classified += (staged_forms[read].form->phase == KHW_PHASE_CLASSIFIED) ? 1u : 0u;
    }
    return classified;
}

// the questions that a stage queries of `form`, pooled into `staged` where it is not NULL. For the first stage of a
// frame form, they are two for each field of the form at the probe place. The field goes whole to the register of the
// index, and to that of the record. A frame form that holds its address queries none of them.
//
// A wide product form sets each whole register field of khw_register_fields to each setting of the stage. A ladder form
// that is no predicate form does the same. Otherwise they are the settings of each run for the stage, with the run set
// to each. The return is the count
static unsigned int khw_stage_pooled(const KhwAnswered *form, unsigned int stage, const KhwStaged *staged)
{
    unsigned int pooled = 0u;
    const int ladder = (form->frame == (unsigned int)FRAME_RELATION_COUNT) && !khw_form_is_wide(form) &&
                       !ladder_predicate(form->anchor);
    if ((khw_form_is_wide(form) && !khw_form_is_wide_frame(form)) || ladder)
    {
        unsigned int first[KHW_RUNS];
        unsigned int bits[KHW_RUNS];
        unsigned int settings[KHW_SETTINGS];
        const unsigned int fields = khw_register_fields(form, first, bits);
        const unsigned int probes = khw_run_settings(form, stage, 0u, settings);
        for (unsigned int field = 0u; field < fields; field += 1u)
        {
            for (unsigned int setting = 0u; setting < probes; setting += 1u)
            {
                unsigned long long low = form->low;
                unsigned long long high = form->high;
                khw_run_write(&low, &high, first[field], first[field] + bits[field] - 1u, settings[setting]);
                if (staged != NULL)
                {
                    khw_staged_pooled(staged, low, high);
                }
                pooled += 1u;
            }
        }
        return pooled;
    }
    if ((form->frame != (unsigned int)FRAME_RELATION_COUNT) && (stage == 0u))
    {
        // a frame form that holds its address, from the listing, queries nothing in the first stage
        if (khw_frame_addressed(form))
        {
            return 0u;
        }
        unsigned int first[KHW_RUNS];
        unsigned int bits[KHW_RUNS];
        const unsigned int fields = khw_probe_fields(first, bits);
        const unsigned int settings[2] = {khw_fixed_register("index"), khw_fixed_register("record")};
        for (unsigned int field = 0u; field < fields; field += 1u)
        {
            for (unsigned int setting = 0u; setting < 2u; setting += 1u)
            {
                unsigned long long low = form->low;
                unsigned long long high = form->high;
                khw_run_write(&low, &high, first[field], first[field] + bits[field] - 1u, settings[setting]);
                if (staged != NULL)
                {
                    khw_staged_pooled(staged, low, high);
                }
                pooled += 1u;
            }
        }
        return pooled;
    }
    for (unsigned int run = 0u; run < form->runs; run += 1u)
    {
        unsigned int settings[KHW_SETTINGS];
        const unsigned int probes = khw_run_settings(form, stage, run, settings);
        for (unsigned int setting = 0u; setting < probes; setting += 1u)
        {
            unsigned long long low = form->low;
            unsigned long long high = form->high;
            khw_run_write(&low, &high, form->first[run], form->last[run], settings[setting]);
            if (staged != NULL)
            {
                khw_staged_pooled(staged, low, high);
            }
            pooled += 1u;
        }
    }
    return pooled;
}

// The first true case and the first false case of the predicate form `form` (khw_predicate_case), into `on_true` and
// `on_false`, with what the true case writes in `written`. The return is 1, or 0 where the form has no case of either
static int khw_tie_cases(const KhwAnswered *form, unsigned int on_true[1][2], unsigned int on_false[1][2],
                         unsigned long long *written)
{
    int found_true = 0;
    int found_false = 0;
    unsigned int word[2] = {0u, 0u};
    unsigned long long expected = 0ULL;
    for (unsigned int which = 0u;
         !(found_true && found_false) &&
         khw_predicate_case(form->anchor, form->swapped, form->signed_read, which, word, &expected);
         which += 1u)
    {
        const int is_false = (expected == (unsigned long long)RUN_UNWRITTEN_WORD);
        if (!is_false && !found_true)
        {
            on_true[0][0] = word[0];
            on_true[0][1] = word[1];
            *written = expected;
            found_true = 1;
        }
        if (is_false && !found_false)
        {
            on_false[0][0] = word[0];
            on_false[0][1] = word[1];
            found_false = 1;
        }
    }
    return found_true && found_false;
}

// The questions of the tie round of `form`, pooled with the store guarded, and their count. For each candidate run
// (khw_tie_candidates), the call turns the run and the bit past the combined predicate together. It puts that over the
// true case and then over the false case. The call pools nothing where `pool` is 0, and counts only
static unsigned int khw_ties_pooled(const KhwAnswered *form, unsigned int guard_first, unsigned int guard_bits,
                                    int pool)
{
    unsigned int on_true[1][2];
    unsigned int on_false[1][2];
    unsigned long long written = 0ULL;
    unsigned int not_run = 0u;
    unsigned int candidate[KHW_RUNS];
    const unsigned int candidates = khw_tie_candidates(form, guard_first, guard_bits, &not_run, candidate);
    if ((candidates == 0u) || !khw_tie_cases(form, on_true, on_false, &written))
    {
        return 0u;
    }
    for (unsigned int at = 0u; pool && (at < candidates); at += 1u)
    {
        unsigned long long low = form->low;
        unsigned long long high = form->high;
        const unsigned int run = candidate[at];
        khw_run_write(&low, &high, form->first[run], form->first[run],
                      khw_run_read(low, high, form->first[run], form->first[run]) ^ 1ULL);
        khw_run_write(&low, &high, form->first[not_run], form->first[not_run],
                      khw_run_read(low, high, form->first[not_run], form->first[not_run]) ^ 1ULL);
        khw_store_guarded(1);
        khw_pooled(s_probe_place, low, high, on_true, 1u);
        khw_pooled(s_probe_place, low, high, on_false, 1u);
        khw_store_guarded(0);
    }
    return 2u * candidates;
}

// The ties of the forms of `staged` from `first` to `count`, read from the carried round (khw_ties_read). The return
// is the count of forms with a tied run
static unsigned int khw_ties_staged_read(const KhwStaged *staged, unsigned int first, unsigned int count,
                                         unsigned int guard_first, unsigned int guard_bits)
{
    unsigned int tied = 0u;
    for (unsigned int at = first; at < count; at += 1u)
    {
        unsigned int not_run = 0u;
        unsigned int candidate[KHW_RUNS];
        const unsigned int candidates =
            khw_tie_candidates(staged[at].form, guard_first, guard_bits, &not_run, candidate);
        tied += (khw_ties_read(staged[at].form, not_run, candidate, candidates, &s_pool[staged[at].at],
                               staged[at].expected) != 0u)
                    ? 1u
                    : 0u;
    }
    return tied;
}

// The tie round over the classified predicate forms of `forms`, `count` of them, with `staged` as the table of the
// forms of a round. A form that combines a predicate turns each of its one-bit runs with the bit past that predicate,
// in shared rounds. A run that answers as the form on both cases ties to that bit (khw_ties_read). The return is
// the count of forms with a tied run
static unsigned int khw_fields_tied(KhwAnswered *const *forms, unsigned int count, KhwStaged *staged)
{
    unsigned int guard_first = 0u;
    unsigned int guard_bits = 0u;
    if (!khw_field_read("guard", &guard_first, &guard_bits))
    {
        return 0u;
    }
    unsigned int tied = 0u;
    unsigned int staged_count = 0u;
    unsigned int first = 0u;
    for (unsigned int at = 0u; (at < count) && (staged_count < KHW_FORMS); at += 1u)
    {
        KhwAnswered *const form = forms[at];
        if ((form->phase != KHW_PHASE_CLASSIFIED) || (form->frame != (unsigned int)FRAME_RELATION_COUNT) ||
            !ladder_predicate(form->anchor))
        {
            continue;
        }
        const unsigned int pooled = khw_ties_pooled(form, guard_first, guard_bits, 0);
        if (pooled == 0u)
        {
            continue;
        }
        if (!khw_round_room(pooled, 1u))
        {
            khw_round_carried();
            tied += khw_ties_staged_read(staged, first, staged_count, guard_first, guard_bits);
            first = staged_count;
            khw_round_emptied();
        }
        unsigned int on_true[1][2];
        unsigned int on_false[1][2];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &staged[staged_count], .bytes = sizeof(staged[0]), .val = 0);
        staged[staged_count].form = form;
        staged[staged_count].at = s_pooled;
        (void)khw_tie_cases(form, on_true, on_false, &staged[staged_count].expected);
        khw_ties_pooled(form, guard_first, guard_bits, 1);
        staged_count += 1u;
    }
    if (staged_count != first)
    {
        khw_round_carried();
        tied += khw_ties_staged_read(staged, first, staged_count, guard_first, guard_bits);
        khw_round_emptied();
    }
    return tied;
}

// The register runs of every turned form of `forms`, `count` of them: the second field pass, in shared rounds over
// KHW_STAGES stages. In each stage, the call sets the turns found of each form to each setting that the stage gives the
// run (khw_run_settings). That is over the same case, one question for each setting of each run, with as many forms in
// a round as the pool holds.
//
// The call reads what came back into the operand runs of each form. It reads the addresses of the frame forms after
// the first stage, and the phase of every form, classified or void, after its last. Then the tie round
// (khw_fields_tied) reads the tied runs of the classified predicate forms. The return is the count of forms classified
unsigned int khw_fields_registers(KhwAnswered *const *forms, unsigned int count)
{
    static KhwStaged s_staged[KHW_FORMS];
    // each form of the list with a question that did not reach the part, at its place in the list
    static unsigned char s_unreached[KHW_FORMS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_unreached, .bytes = sizeof(s_unreached), .val = 0);
    unsigned int classified = 0u;
    for (unsigned int stage_number = 0u; stage_number < KHW_STAGES; stage_number += 1u)
    {
        unsigned int staged = 0u;
        unsigned int first = 0u;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            KhwStaged *const stage = &s_staged[staged];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = stage, .bytes = sizeof(*stage), .val = 0);
            stage->listed = at;
            if (s_unreached[at] != 0u)
            {
                continue;
            }
            // a wide frame form queries nothing in the first stage. Its address comes from the kept form, because a
            // 64-bit access through the index or the record register is not always at a multiple of 8. Its register
            // fields come whole, so that the second stage writes a whole register into each
            if ((stage_number == 0u) && khw_form_is_wide_frame(forms[at]))
            {
                (void)khw_wide_address_read(forms[at]);
                (void)khw_wide_frame_fields_read(forms[at]);
                continue;
            }
            // the register fields of a frame form come whole after the first stage reads its address. Thus the second
            // stage writes a whole register into each, and a register run in part of a field does not stay
            if ((stage_number != 0u) && (forms[at]->frame != (unsigned int)FRAME_RELATION_COUNT))
            {
                (void)khw_frame_fields_read(forms[at]);
            }
            const unsigned int pooled = khw_stage_pooled(forms[at], stage_number, NULL);
            // a predicate form queries nothing. The call reads its runs from its own encoding in the first stage
            if ((pooled == 0u) && (stage_number == 0u) && (forms[at]->frame == (unsigned int)FRAME_RELATION_COUNT) &&
                ladder_predicate(forms[at]->anchor))
            {
                khw_predicate_runs_read(forms[at]);
                classified += (forms[at]->phase == KHW_PHASE_CLASSIFIED) ? 1u : 0u;
                continue;
            }
            if ((pooled == 0u) || !khw_turning_case(forms[at], stage))
            {
                continue;
            }
            if (!khw_round_room(pooled, stage->count))
            {
                khw_round_carried();
                classified += khw_staged_read(s_staged, first, staged, stage_number, s_unreached);
                first = staged;
                khw_round_emptied();
            }
            stage->at = s_pooled;
            khw_stage_pooled(forms[at], stage_number, stage);
            staged += 1u;
        }
        if (staged != first)
        {
            if (s_pooled != 0u)
            {
                khw_round_carried();
            }
            classified += khw_staged_read(s_staged, first, staged, stage_number, s_unreached);
            khw_round_emptied();
        }
    }
    // the tie round reads the types that the predicate forms got above, and so it comes after them
    (void)khw_fields_tied(forms, count, s_staged);
    return classified;
}

// A form's fields queried whole, the turns then the register-runs, for the learn loop that queries both of a form in
// one run. The split passes query them apart over every form at once, a cross-check reading the register-runs the turns
// find between
void khw_fields_queried(KhwAnswered *form)
{
    KhwAnswered *const one[1] = {form};
    if (khw_fields_turns(one, 1u) != 0u)
    {
        khw_fields_registers(one, 1u);
    }
}
