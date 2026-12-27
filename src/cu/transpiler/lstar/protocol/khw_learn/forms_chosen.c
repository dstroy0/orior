// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// forms_chosen.c: the forms of the working set that a pass asks (forms_chosen.h)
#include "forms_chosen.h"
#include "../../../../../../includes/compute/transpiler/transpiler_ladder/transpiler_ladder_calls.h"
#include "../../../../../../includes/platform/platform.h"

// the forms of the working set in `phase`, into `forms`, which has room for KHW_FORMS: their count
unsigned int khw_forms_in_phase(KhwAnswered *named, unsigned int names, unsigned int phase, KhwAnswered **forms)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < names; at += 1u)
    {
        if (named[at].phase == phase)
        {
            forms[count] = &named[at];
            count += 1u;
        }
    }
    return count;
}

// The void comparison forms of the working set, added to `forms` after its `count`. The runs of a comparison form are
// what its turns found, and a turn case shows the move of one word and not the other. Thus the call turns a void
// form again over every turn case of its relation (khw_predicate_case), and reads its runs as the part answers
// them. The return is the count with them
unsigned int khw_comparisons_void(KhwAnswered *named, unsigned int names, KhwAnswered **forms, unsigned int count)
{
    for (unsigned int at = 0u; (at < names) && (count < KHW_FORMS); at += 1u)
    {
        KhwAnswered *const form = &named[at];
        if ((form->phase == KHW_PHASE_VOID) && (form->frame == (unsigned int)FRAME_RELATION_COUNT) &&
            ladder_predicate(form->anchor))
        {
            forms[count] = form;
            count += 1u;
        }
    }
    return count;
}

// The turned forms of the working set with no run that the turns read, added to `forms` after its `count`. Such a form
// has turns that showed no bit, or turns that did not reach the part. A qualifier run or an address run from the
// listing is no run that the turns read (khw_qualifier_address_kept). The registers pass queries nothing of a form with
// no such run. Thus the call puts it in each turns pass again. The return is the count with them
unsigned int khw_forms_runless(KhwAnswered *named, unsigned int names, KhwAnswered **forms, unsigned int count)
{
    for (unsigned int at = 0u; (at < names) && (count < KHW_FORMS); at += 1u)
    {
        KhwAnswered *const form = &named[at];
        unsigned int turned_runs = 0u;
        for (unsigned int run = 0u; run < form->runs; run += 1u)
        {
            turned_runs += ((form->type[run] != KHW_TYPE_QUALIFIER) && (form->type[run] != KHW_TYPE_ADDRESS)) ? 1u : 0u;
        }
        if ((form->phase == KHW_PHASE_TURNED) && (turned_runs == 0u))
        {
            forms[count] = form;
            count += 1u;
        }
    }
    return count;
}

// The classified ladder forms of the working set where two runs carry one place of the tuple of the relation, added to
// `forms` after its `count`. Two runs cover a place that a word of a relation takes once only where the turn case
// read a run by a coincidence. The call then queries the register pass of the form again over a case whose readings
// are apart (khw_turning_words). The return is the count with them
unsigned int khw_forms_placed_twice(KhwAnswered *named, unsigned int names, KhwAnswered **forms, unsigned int count)
{
    for (unsigned int at = 0u; (at < names) && (count < KHW_FORMS); at += 1u)
    {
        KhwAnswered *const form = &named[at];
        if ((form->phase != KHW_PHASE_CLASSIFIED) || (form->frame != (unsigned int)FRAME_RELATION_COUNT))
        {
            continue;
        }
        int twice = 0;
        for (unsigned int run = 0u; run < form->runs; run += 1u)
        {
            for (unsigned int other = run + 1u; other < form->runs; other += 1u)
            {
                twice = twice || ((form->place[run] != KHW_PLACE_NONE) && (form->place[run] == form->place[other]));
            }
        }
        if (twice)
        {
            forms[count] = form;
            count += 1u;
        }
    }
    return count;
}

// The classified predicate forms of the working set with no tied run, added to `forms` after its `count`. The tie round
// of the registers pass reads the tied runs of the predicate forms that the pass gets (khw_fields_tied). A form that an
// earlier pass classified does not come to the tie round of a later pass, and the call puts it in again.
//
// The first stage of a predicate form queries nothing. Thus the form costs only the questions of its tie round. A form
// whose tie round tied nothing comes again in each registers pass. The return is the count with them
unsigned int khw_forms_untied(KhwAnswered *named, unsigned int names, KhwAnswered **forms, unsigned int count)
{
    const unsigned int listed = count;
    for (unsigned int at = 0u; (at < names) && (count < KHW_FORMS); at += 1u)
    {
        KhwAnswered *const form = &named[at];
        int tied = 0;
        for (unsigned int run = 0u; run < form->runs; run += 1u)
        {
            tied = tied || (form->type[run] == KHW_TYPE_TIED);
        }
        int held = 0;
        for (unsigned int each = 0u; each < listed; each += 1u)
        {
            held = held || (forms[each] == form);
        }
        if ((form->phase == KHW_PHASE_CLASSIFIED) && (form->frame == (unsigned int)FRAME_RELATION_COUNT) &&
            ladder_predicate(form->anchor) && !tied && !held)
        {
            forms[count] = form;
            count += 1u;
        }
    }
    return count;
}

// 1 where `form` has a register run at a place that is not a whole register field of khw_register_fields. Where
// `inside` is 1, the run must also be in such a field. A stored line keeps the guard of no operand as a register run,
// which no register field holds
int khw_form_parted(const KhwAnswered *form, int inside)
{
    unsigned int first[KHW_RUNS];
    unsigned int bits[KHW_RUNS];
    const unsigned int fields = khw_register_fields(form, first, bits);
    int parted = 0;
    for (unsigned int run = 0u; run < form->runs; run += 1u)
    {
        int whole = 0;
        int held = !inside;
        for (unsigned int field = 0u; field < fields; field += 1u)
        {
            const unsigned int last = first[field] + bits[field] - 1u;
            whole = whole || ((form->first[run] == first[field]) && (form->last[run] == last));
            held = held || ((form->first[run] >= first[field]) && (form->last[run] <= last));
        }
        parted = parted ||
                 ((form->type[run] == KHW_TYPE_REGISTER) && (form->place[run] != KHW_PLACE_NONE) && !whole && held);
    }
    return parted;
}

// The classified forms of the working set with a register run at a place that is part of a register field, added to
// `forms` after its `count`. A form that `forms` holds already does not go in again. The registers pass reads the
// register fields of a form whole. A form that an earlier pass classified from parts of its fields then reads again. R
// answers each question that a pass put before. The return is the count with them
unsigned int khw_forms_parted(KhwAnswered *named, unsigned int names, KhwAnswered **forms, unsigned int count)
{
    const unsigned int listed = count;
    for (unsigned int at = 0u; (at < names) && (count < KHW_FORMS); at += 1u)
    {
        KhwAnswered *const form = &named[at];
        int held = 0;
        for (unsigned int each = 0u; each < listed; each += 1u)
        {
            held = held || (forms[each] == form);
        }
        if ((form->phase == KHW_PHASE_CLASSIFIED) && khw_form_parted(form, 0) && !held)
        {
            forms[count] = form;
            count += 1u;
        }
    }
    return count;
}

int khw_form_among(const KhwAnswered *named, unsigned int names, unsigned long long low, unsigned long long high)
{
    for (unsigned int at = 0u; at < names; at += 1u)
    {
        if ((named[at].low == low) && (named[at].high == high))
        {
            return 1;
        }
    }
    return 0;
}

// 1 where `form` is a classified form with operand runs at the encoding `low` and `high`
static int khw_form_classified_at(const KhwAnswered *form, unsigned long long low, unsigned long long high)
{
    return (form->phase == KHW_PHASE_CLASSIFIED) && (form->runs != 0u) && (form->low == low) && (form->high == high);
}

const KhwAnswered *khw_ladder_form_at(const KhwAnswered *named, unsigned int names, unsigned long long low,
                                      unsigned long long high)
{
    for (unsigned int at = 0u; at < names; at += 1u)
    {
        if (khw_form_classified_at(&named[at], low, high) && (named[at].frame == (unsigned int)FRAME_RELATION_COUNT))
        {
            return &named[at];
        }
    }
    return EMBED_NULL;
}

const KhwAnswered *khw_classified_form_at(const KhwAnswered *named, unsigned int names, unsigned long long low,
                                          unsigned long long high)
{
    const KhwAnswered *found = EMBED_NULL;
    for (unsigned int at = 0u; at < names; at += 1u)
    {
        found = khw_form_classified_at(&named[at], low, high) ? &named[at] : found;
    }
    return found;
}

int khw_form_kept_parted(const KhwAnswered *kept)
{
    // the frame round asks a frame form again. It does not ask a branch, which the branch pass answers
    const int framed = (kept->frame < FRAME_ROUND_RELATIONS);
    const int ladder =
        (kept->frame == (unsigned int)FRAME_RELATION_COUNT) && (kept->anchor < (unsigned int)LADDER_ANCHOR_COUNT);
    return (ladder || framed) && (khw_form_parted(kept, framed) || khw_form_free_held(kept));
}

void khw_form_kept_taken(KhwAnswered *kept, const KhwAnswered *asked)
{
    kept->low = asked->low;
    kept->high = asked->high;
    kept->anchor = asked->anchor;
    kept->frame = asked->frame;
    kept->wide = asked->wide;
    kept->reading = asked->reading;
    kept->swapped = asked->swapped;
    kept->signed_read = asked->signed_read;
    kept->signedness_queried = asked->signedness_queried;
    kept->survivors = asked->survivors;
}
