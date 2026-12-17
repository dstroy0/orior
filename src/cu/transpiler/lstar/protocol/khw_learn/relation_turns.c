// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// relation_turns.c: the relation: the turn case, and the turns queried
#include "khw_learn_internal.h"
#include "memoria_operor/memoria_operor.h"

// The turn case of `form` into `stage`. For a ladder form, it is the first case of its relation that the register
// pass reads apart (khw_turning_words). The words go in the order that the form reads them. Thus a changed answer is
// a real change and not a coincidence. For a frame form, it is the words 3 and 5 over the shape of the frame, and for a
// parameter over every case of the frame. For a wide form, it is the turn words of the wide relations
// (WIDE_TURN_FIRST), read in the low word.
//
// The return is 1, or 0 where the relation holds no such case
int khw_turning_case(KhwAnswered *form, KhwStaged *stage)
{
    stage->form = form;
    stage->at = 0u;
    stage->base = 0ULL;
    if (form->frame != (unsigned int)FRAME_RELATION_COUNT)
    {
        stage->word[0][0] = 3u;
        stage->word[0][1] = 5u;
        // a parameter's answer is the count the launch passes the kernel, which the frame's cases set
        stage->count = (form->frame == (unsigned int)FRAME_PARAMETER) ? FRAME_CASES : (FRAME_READ_AT + 1u);
        stage->read_at = FRAME_READ_AT;
        return frame_answer(form->frame, FRAME_READ_AT, stage->word[0], form->reading, &stage->expected);
    }
    stage->count = 1u;
    stage->read_at = 0u;
    if (khw_form_is_wide(form))
    {
        // the turn words of a wide form, read in the low word of the answer
        stage->word[0][0] = WIDE_TURN_FIRST;
        stage->word[0][1] = WIDE_TURN_SECOND;
        stage->expected = khw_stage_expected(stage, NULL);
        return 1;
    }
    unsigned int gave = 0u;
    if (ladder_predicate(form->anchor))
    {
        // the case of a predicate form: the turn case of the stage for its relation (khw_predicate_case). On a true
        // case the guarded store writes the second word, and on a false case it writes nothing. A turn that changes
        // the result, or moves a word, changes what the store writes
        return khw_predicate_case(form->anchor, form->swapped, form->signed_read, stage->turning, stage->word[0],
                                  &stage->expected);
    }
    const int found = khw_turning_words(form->anchor, form->swapped, stage->word[0], &gave);
    stage->expected = gave;
    return found;
}

unsigned long long khw_stage_expected(const KhwStaged *stage, const RunQuestion *question)
{
    if (!khw_form_is_wide(stage->form))
    {
        return stage->expected;
    }
    unsigned int word[WIDE_CASE_WORDS] = {stage->word[0][0], stage->word[0][1], 0u, 0u};
    wide_case_words(word);
    unsigned long long answered = 0ULL;
    (void)wide_answer(stage->form->wide, word, (question != NULL) ? question->cases_address : 0ULL, &answered);
    return wide_recorded(stage->form->wide, word, answered, WIDE_LOW);
}

// `low` and `high` pooled as a question of the shape of `stage`. A ladder form goes at the probe place over its one
// case, and a frame form goes whole over its cases. Each case has the words of the stage. A question of a wide frame
// form goes over the wide cases (khw_wide_cases)
unsigned int khw_staged_pooled(const KhwStaged *stage, unsigned long long low, unsigned long long high)
{
    static unsigned int s_words[RUN_CASES_MAX][2];
    for (unsigned int at = 0u; at < stage->count; at += 1u)
    {
        s_words[at][0] = stage->word[0][0];
        s_words[at][1] = stage->word[0][1];
    }
    if (stage->form->frame != (unsigned int)FRAME_RELATION_COUNT)
    {
        return khw_frame_pooled(low, high, s_words, stage->count);
    }
    if (khw_form_is_wide(stage->form))
    {
        // the question of a wide form reads the low word in the wide kernel. Where the frame forms do not arrange it,
        // the question reads the plain kernel, and the turn case does not answer as the host expects
        (void)khw_wide_put(WIDE_LOW);
        khw_wide_cases(khw_form_is_wide_frame(stage->form));
        const unsigned int wide_at = khw_pooled(s_probe_place, low, high, s_words, stage->count);
        khw_wide_cases(0);
        (void)khw_wide_put(WIDE_NONE);
        return wide_at;
    }
    // the call puts the questions of a predicate form with the predicate that the form writes as the guard of the store
    khw_store_guarded(ladder_predicate(stage->form->anchor));
    const unsigned int at = khw_pooled(s_probe_place, low, high, s_words, stage->count);
    khw_store_guarded(0);
    return at;
}

// The turns of the form of `stage`. Each bit from KHW_TURN_FIRST to KHW_TURN_LAST turns one at a time over its case.
// Each turn is a question of the shape of the stage, pooled into the round that the call now writes. The code of a
// turned bit is the code of the form with that one bit turned over.
//
// The call needs no answer to put it. The carrier, with all of them, waits on the reader of the vendor before the part
// sees them. The pooled question of the first turn is at `at` in s_pool, and the rest follow it in their order
static void khw_turns_pooled(const KhwStaged *stage)
{
    for (unsigned int bit = KHW_TURN_FIRST; bit <= KHW_TURN_LAST; bit += 1u)
    {
        unsigned long long low = stage->form->low;
        unsigned long long high = stage->form->high;
        khw_run_write(&low, &high, bit, bit, khw_run_read(low, high, bit, bit) ^ 1ULL);
        khw_staged_pooled(stage, low, high);
    }
}

// The turns of the form of `stage`, read from the carried round. Its turns are at the place of the stage in s_pool and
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
// A turn that did not reach the part shows no bit. A form can have a turn of this stage that did not reach the part.
// Or an earlier stage of the form did not reach it, and then `unreached` is the form. In each case the form goes back
// to the phase it had when the pass staged it. A discovered form keeps no run, and a later pass turns it again. The
// return is 1, or 0 where the call read no turn
static int khw_turns_read(const KhwStaged *stage, const KhwAnswered *unreached)
{
    KhwAnswered *const form = stage->form;
    const KhwAnswered before = *form;
    if ((form == unreached) || !khw_round_reached(stage->at, KHW_TURNS))
    {
        form->phase = stage->phase;
        form->runs = (stage->phase == KHW_PHASE_DISCOVERED) ? 0u : form->runs;
        khw_qualifier_address_kept(&before, form);
        return 0;
    }
    int turned[KHW_TURN_LAST + 1u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = turned, .bytes = sizeof(turned), .val = 0);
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
        const RunQuestion *const question = &s_pool[stage->at + (bit - KHW_TURN_FIRST)];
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

// The turns of `form` over `word`, put and carried as a round of their own. What came back stays in s_pool, one
// question for each turned bit in its order, in the shape that the relation of the form takes
void khw_turns_queried(KhwAnswered *form, const unsigned int word[1][2])
{
    KhwStaged stage;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stage, .bytes = sizeof(stage), .val = 0);
    if (!khw_turning_case(form, &stage))
    {
        stage.word[0][0] = word[0][0];
        stage.word[0][1] = word[0][1];
    }
    khw_round_emptied();
    khw_turns_pooled(&stage);
    khw_round_carried();
}

// the forms of the working set in `phase`, into `forms`, which has room for KHW_FORMS: their count
unsigned int khw_forms_in_phase(unsigned int phase, KhwAnswered **forms)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < s_names; at += 1u)
    {
        if (s_named[at].phase == phase)
        {
            forms[count] = &s_named[at];
            count += 1u;
        }
    }
    return count;
}

// The void comparison forms of the working set, added to `forms` after its `count`. The runs of a comparison form are
// what its turns found, and a turn case shows the move of one word and not the other. Thus the call turns a void
// form again over every turn case of its relation (khw_predicate_case), and reads its runs as the part answers
// them. The return is the count with them
unsigned int khw_comparisons_void(KhwAnswered **forms, unsigned int count)
{
    for (unsigned int at = 0u; (at < s_names) && (count < KHW_FORMS); at += 1u)
    {
        KhwAnswered *const form = &s_named[at];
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
unsigned int khw_forms_runless(KhwAnswered **forms, unsigned int count)
{
    for (unsigned int at = 0u; (at < s_names) && (count < KHW_FORMS); at += 1u)
    {
        KhwAnswered *const form = &s_named[at];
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
unsigned int khw_forms_placed_twice(KhwAnswered **forms, unsigned int count)
{
    for (unsigned int at = 0u; (at < s_names) && (count < KHW_FORMS); at += 1u)
    {
        KhwAnswered *const form = &s_named[at];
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
unsigned int khw_forms_untied(KhwAnswered **forms, unsigned int count)
{
    const unsigned int listed = count;
    for (unsigned int at = 0u; (at < s_names) && (count < KHW_FORMS); at += 1u)
    {
        KhwAnswered *const form = &s_named[at];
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
static int khw_form_parted(const KhwAnswered *form, int inside)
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

int khw_form_kept_asked(const KhwAnswered *kept)
{
    // the frame round asks a frame form again. It does not ask a branch, which the branch pass answers
    const int framed = (kept->frame < FRAME_ROUND_RELATIONS);
    const int ladder =
        (kept->frame == (unsigned int)FRAME_RELATION_COUNT) && (kept->anchor < (unsigned int)LADDER_ANCHOR_COUNT);
    return (ladder || framed) && !khw_named_already(kept->low, kept->high) && khw_form_parted(kept, framed);
}

int khw_form_kept_answered(const KhwAnswered *kept, int answered, const KhwAnswered *asked)
{
    return answered && (!ladder_predicate(kept->anchor) || ladder_predicate(asked->anchor));
}

int khw_form_kept_left(const KhwAnswered *kept, int answered, const KhwAnswered *asked)
{
    return !answered || (asked->anchor != kept->anchor) || (asked->frame != kept->frame) ||
           (asked->wide != kept->wide) || (asked->low != kept->low) || (asked->high != kept->high);
}

// the line of `kept` that leaves the machine file, printed with the answer of the part. Where `answered` is 0, that is
// no relation. Else it is the relation and the encoding of `asked`
static void khw_kept_left_printed(const KhwAnswered *kept, int answered, const KhwAnswered *asked)
{
    char relation[64];
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  registers: the machine file's ");
    mmgr_line_put(output_line, khw_relation_named(kept, 0, relation, sizeof(relation)));
    mmgr_line_put(output_line, " at 0x");
    mmgr_line_hex(output_line, kept->low, 16u);
    mmgr_line_put(output_line, " 0x");
    mmgr_line_hex(output_line, kept->high, 16u);
    mmgr_line_put(output_line, answered ? " answers " : " answers no relation");
    if (answered)
    {
        mmgr_line_put(output_line, khw_relation_named(asked, 0, relation, sizeof(relation)));
        mmgr_line_put(output_line, " at 0x");
        mmgr_line_hex(output_line, asked->low, 16u);
        mmgr_line_put(output_line, " 0x");
        mmgr_line_hex(output_line, asked->high, 16u);
    }
    mmgr_line_put(output_line, ", and its line leaves");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

unsigned int khw_forms_kept_queried(void)
{
    // the lines that leave the machine file, at most one for each form that the working set can hold
    static KhwLeft s_left[KHW_FORMS];
    unsigned int left = 0u;
    unsigned int entered = 0u;
    unsigned long long at = 0ULL;
    KhwAnswered kept;
    while ((s_names < KHW_FORMS) && (left < KHW_FORMS) && khw_form_kept_next(&at, &kept))
    {
        if (!khw_form_kept_asked(&kept))
        {
            continue;
        }
        KhwAnswered asked;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &asked, .bytes = sizeof(asked), .val = 0);
        // a frame form answers through a frame question, and every other form through the relation of the ladder
        const int queried = (kept.frame != (unsigned int)FRAME_RELATION_COUNT)
                                ? khw_frame_relation_queried(kept.low, kept.high, &asked)
                                : khw_relation_queried(kept.low, kept.high, &asked);
        const int answered = khw_form_kept_answered(&kept, queried, &asked);
        if (khw_form_kept_left(&kept, answered, &asked))
        {
            s_left[left].low = kept.low;
            s_left[left].high = kept.high;
            (void)khw_relation_named(&kept, 0, s_left[left].relation, sizeof(s_left[left].relation));
            left += 1u;
            khw_kept_left_printed(&kept, answered, &asked);
        }
        if (!answered || khw_named_already(asked.low, asked.high))
        {
            continue;
        }
        // the form goes in at the encoding and the relation that the part answered, with the runs of its line
        kept.low = asked.low;
        kept.high = asked.high;
        kept.anchor = asked.anchor;
        kept.frame = asked.frame;
        kept.wide = asked.wide;
        kept.reading = asked.reading;
        kept.swapped = asked.swapped;
        kept.signed_read = asked.signed_read;
        kept.signedness_queried = asked.signedness_queried;
        kept.survivors = asked.survivors;
        s_named[s_names] = kept;
        s_names += 1u;
        entered += 1u;
    }
    // a write that fails prints its reason, and the final mode then keeps every found line
    if (left != 0u)
    {
        (void)khw_forms_left_written(s_left, left);
    }
    return entered;
}

// The classified forms of the working set with a register run at a place that is part of a register field, added to
// `forms` after its `count`. A form that `forms` holds already does not go in again. The registers pass reads the
// register fields of a form whole. A form that an earlier pass classified from parts of its fields then reads again. R
// answers each question that a pass put before. The return is the count with them
unsigned int khw_forms_parted(KhwAnswered **forms, unsigned int count)
{
    const unsigned int listed = count;
    for (unsigned int at = 0u; (at < s_names) && (count < KHW_FORMS); at += 1u)
    {
        KhwAnswered *const form = &s_named[at];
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

// the forms of `staged` from `first` to `count` whose turn cases the carried round answered as the host expected.
// Each keeps the answer of the part as its base and goes on. The call leaves a form that the part answered otherwise,
// or not at all, where it is. The return is the count that go on
static unsigned int khw_turning_read(KhwStaged *staged, unsigned int first, unsigned int count)
{
    unsigned int on = 0u;
    for (unsigned int at = first; at < count; at += 1u)
    {
        const RunQuestion *const question = &s_pool[staged[at].at];
        const int answered = (question->outcome == RUN_ANSWERED) &&
                             (question->answered[staged[at].read_at] == khw_stage_expected(&staged[at], question));
        staged[at].base = question->answered[staged[at].read_at];
        staged[on] = staged[at];
        on += answered ? 1u : 0u;
    }
    return on;
}

// The first field pass over every discovered form of `forms`, `count` of them, in shared rounds, stage by stage. First
// come the turn cases, one question for each form, as many forms to a round as the pool holds. A form that the part
// answers as the host expects goes on. The call leaves each other form where it is.
//
// Then come the turns. The call turns the bits 12 to 104 of each form one at a time over its case. A round takes as
// many forms as the pool holds. It reads what came back into the candidate runs of each form. The call stages a
// predicate form once for each of its turn cases, and the bits that any of them turned are its runs. The return is the
// count of forms turned
unsigned int khw_fields_turns(KhwAnswered *const *forms, unsigned int count)
{
    static KhwStaged s_staged[KHW_FORMS];
    unsigned int staged = 0u;
    unsigned int on = 0u;
    // the turn cases, a round at a time. A carried round leaves the forms that go on packed at the front
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int predicate =
            (forms[at]->frame == (unsigned int)FRAME_RELATION_COUNT) && ladder_predicate(forms[at]->anchor);
        for (unsigned int turning = 0u; staged < KHW_FORMS; turning += 1u)
        {
            KhwStaged stage;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &stage, .bytes = sizeof(stage), .val = 0);
            stage.turning = turning;
            stage.phase = forms[at]->phase;
            if (((turning != 0u) && !predicate) || !khw_turning_case(forms[at], &stage))
            {
                break;
            }
            if (!khw_round_room(1u, stage.count))
            {
                khw_round_carried();
                on = khw_turning_read(s_staged, on, staged);
                staged = on;
                khw_round_emptied();
            }
            stage.at = khw_staged_pooled(&stage, forms[at]->low, forms[at]->high);
            s_staged[staged] = stage;
            staged += 1u;
        }
    }
    if (s_pooled != 0u)
    {
        khw_round_carried();
        on = khw_turning_read(s_staged, on, staged);
        khw_round_emptied();
    }
    // the turns, as many stages to a round as its rows hold. The call reads the stages of a form in the order that it
    // staged them. The stages of a form are next to each other. Thus a stage that did not reach the part names its
    // form for the stages after it, across the rounds
    unsigned int first = 0u;
    const KhwAnswered *unreached = NULL;
    for (unsigned int at = 0u; at < on; at += 1u)
    {
        if (!khw_round_room(KHW_TURNS, s_staged[at].count))
        {
            khw_round_carried();
            for (unsigned int read = first; read < at; read += 1u)
            {
                unreached = khw_turns_read(&s_staged[read], unreached) ? unreached : s_staged[read].form;
            }
            first = at;
            khw_round_emptied();
        }
        s_staged[at].at = s_pooled;
        khw_turns_pooled(&s_staged[at]);
    }
    if (s_pooled != 0u)
    {
        khw_round_carried();
        for (unsigned int read = first; read < on; read += 1u)
        {
            unreached = khw_turns_read(&s_staged[read], unreached) ? unreached : s_staged[read].form;
        }
        khw_round_emptied();
    }
    unsigned int turned = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        turned += (forms[at]->phase == KHW_PHASE_TURNED) ? 1u : 0u;
    }
    return turned;
}

unsigned int khw_turning_cases(const KhwAnswered *form)
{
    if ((form->frame != (unsigned int)FRAME_RELATION_COUNT) || !ladder_predicate(form->anchor))
    {
        return 1u;
    }
    unsigned int cases = 0u;
    unsigned int word[2] = {0u, 0u};
    unsigned long long expected = 0ULL;
    while (khw_predicate_case(form->anchor, form->swapped, form->signed_read, cases, word, &expected))
    {
        cases += 1u;
    }
    return cases;
}
