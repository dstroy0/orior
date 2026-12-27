// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// stage_read.c: the answers of a stage read into its forms (stage_read.h)
#include "stage_read.h"
#include "../../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"
#include "part_fields.h"
#include "runs_cases.h"

// The turns of the form of `stage`, read from the carried round. Its turns are at `questions` and
// after, and the call reads each at the case of the stage. A bit whose turn changed the answer goes into the runs that
// the operands can sit in. The call cuts the runs where the fields that the .ksc of the part names end
// (khw_runs_gathered). It does not yet query whether a run carries a register. The runs are the candidates that a
// register pass reads, and the phase becomes turned.
//
// The answer of a wide frame form is the record of its own question (khw_stage_expected). The answer of any other form
// is the base of the stage.
//
// For a predicate form, the turns over a turn case after its first (`turning` above 0) join the
// bits of the runs that its earlier cases turned.
//
// The qualifier runs and the address runs of the form stay as they were (khw_qualifier_address_kept). A turn of a
// qualifier bit is another operation. A turn of an address bit reads through another register.
//
// A turn that did not reach the part shows no bit. Where `reached` is 0, a turn of the form did not reach it. The form
// then goes back to the phase it had when the pass staged it. A discovered form keeps no run, and a later pass turns it
// again. The return is 1, or 0 where the call read no turn
int khw_turns_read(const KhwStaged *stage, const RunQuestion *questions, int reached)
{
    KhwAnswered *const form = stage->form;
    const KhwAnswered before = *form;
    if (!reached)
    {
        form->phase = stage->phase;
        form->runs = (stage->phase == KHW_PHASE_DISCOVERED) ? 0u : form->runs;
        khw_qualifier_address_kept(&before, form);
        return 0;
    }
    int turned[KHW_TURN_LAST + 1u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = turned, .bytes = EMBED_SIZEOF(turned), .val = 0);
    for (unsigned int run = 0u; (stage->turning != 0u) && (form->phase == KHW_PHASE_TURNED) && (run < form->runs);
         run += 1u)
    {
        for (unsigned int bit = form->first[run]; (bit <= form->last[run]) && (bit <= KHW_TURN_LAST); bit += 1u)
        {
            turned[bit] = 1;
        }
    }
    const int wide_frame_form = khw_form_is_wide_frame(form);
    for (unsigned int bit = KHW_TURN_FIRST; bit <= KHW_TURN_LAST; bit += 1u)
    {
        const RunQuestion *const question = &questions[bit - KHW_TURN_FIRST];
        const unsigned long long against = wide_frame_form ? khw_stage_expected(stage, question) : stage->base;
        turned[bit] =
            turned[bit] || ((question->outcome == RUN_ANSWERED) && (question->answered[stage->read_at] != against));
    }
    // a turned bit of a qualifier run or an address run stays in that run, and joins no other run
    for (unsigned int run = 0u; run < before.runs; run += 1u)
    {
        const int kept = (before.type[run] == KHW_TYPE_QUALIFIER) || (before.type[run] == KHW_TYPE_ADDRESS);
        for (unsigned int bit = before.first[run]; kept && (bit <= before.last[run]) && (bit <= KHW_TURN_LAST);
             bit += 1u)
        {
            turned[bit] = 0;
        }
    }
    unsigned int field_first[KHW_FIELDS];
    unsigned int field_bits[KHW_FIELDS];
    const unsigned int fields = khw_fields_listed(field_first, field_bits, KHW_FIELDS);
    khw_runs_gathered(turned, fields, field_first, field_bits, form);
    khw_qualifier_address_kept(&before, form);
    form->phase = KHW_PHASE_TURNED;
    return 1;
}

// The forms of `staged` from `first` to `count` whose turn cases the carried round answered as the host expected.
// Each keeps the answer of the part as its base and goes on. The call leaves a form that the part answered otherwise,
// or not at all, where it is. The return is the count that go on
unsigned int khw_turning_read(const RunQuestion *pool, KhwStaged *staged, unsigned int first, unsigned int count)
{
    unsigned int on = 0u;
    for (unsigned int at = first; at < count; at += 1u)
    {
        const RunQuestion *const question = &pool[staged[at].at];
        const int answered = (question->outcome == RUN_ANSWERED) &&
                             (question->answered[staged[at].read_at] == khw_stage_expected(&staged[at], question));
        staged[at].base = question->answered[staged[at].read_at];
        staged[on] = staged[at];
        on += answered ? 1u : 0u;
    }
    return on;
}

// The ties of the forms of `staged` from `first` to `count`, read from the carried round (khw_ties_read). The return
// is the count of forms with a tied run
unsigned int khw_ties_staged_read(const RunQuestion *pool, const KhwStaged *staged, unsigned int first,
                                  unsigned int count, unsigned int guard_first, unsigned int guard_bits)
{
    unsigned int tied = 0u;
    for (unsigned int at = first; at < count; at += 1u)
    {
        unsigned int not_run = 0u;
        unsigned int candidate[KHW_RUNS];
        const unsigned int candidates =
            khw_tie_candidates(staged[at].form, guard_first, guard_bits, &not_run, candidate);
        tied += (khw_ties_read(staged[at].form, not_run, candidate, candidates, &pool[staged[at].at],
                               staged[at].expected) != 0u)
                    ? 1u
                    : 0u;
    }
    return tied;
}

// The guarded read of `question`, put at `low` and `high`, settled into `related`. A candidate whose plain read
// answered is at `plain_place` in `related`. A candidate whose plain read answered none has `plain_place` at `count`,
// and a guarded answer goes into a new place at `*found`. Where the key writes a predicate (`writes_predicate`), a
// copy that the guarded read does not replace keeps no relation (khw_relation_settled). The return is 1 where the
// guarded read answered
int khw_guarded_settled(const RunQuestion *question, unsigned long long low, unsigned long long high,
                        unsigned int plain_place, unsigned int count, int writes_predicate, KhwAnswered *related,
                        unsigned int *found)
{
    KhwAnswered guarded;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &guarded, .bytes = EMBED_SIZEOF(guarded), .val = 0);
    guarded.low = low;
    guarded.high = high;
    const int guarded_answered = khw_relation_of(question, &guarded, 1);
    if (plain_place < count)
    {
        (void)khw_relation_settled(&related[plain_place], 1, &guarded, guarded_answered, writes_predicate);
    }
    else if (guarded_answered)
    {
        related[*found] = guarded;
        *found += 1u;
    }
    return guarded_answered;
}

int khw_free_apart(const RunQuestion *question, const KhwAnswered *form)
{
    if (question->outcome == RUN_NO_CHANNEL)
    {
        return 0;
    }
    KhwAnswered loaded;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &loaded, .bytes = EMBED_SIZEOF(loaded), .val = 0);
    return !khw_relation_of(question, &loaded, 1) || !khw_answers_alike(form, &loaded);
}
