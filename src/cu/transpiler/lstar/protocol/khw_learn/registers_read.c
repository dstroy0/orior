// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// registers_read.c: the registers of a form, read from the answers of its questions (registers_read.h)
#include "registers_read.h"
#include "../../../../../../includes/compute/transpiler/transpiler_ladder/transpiler_ladder_calls.h"
#include "../../../../../../includes/compute/transpiler/transpiler_wide_relation/transpiler_wide_relation_calls.h"
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "form_fields.h"
#include "frames_wide.h"
#include "lines_written.h"
#include "part_fields.h"
#include "runs_cases.h"

// The relation: the fields queried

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
void khw_predicate_runs_read(KhwAnswered *form)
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
        if (!khw_field_covering(form->first[run], form->last[run], field, EMBED_SIZEOF(field), &first, &bits))
        {
            continue;
        }
        const unsigned long long value = khw_run_read(form->low, form->high, first, first + bits - 1u);
        int predicate = 0;
        for (unsigned int each = 0u; each < (EMBED_SIZEOF(s_predicate_fields) / EMBED_SIZEOF(s_predicate_fields[0]));
             each += 1u)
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

// The register fields of a ladder form, read from the carried round. Its questions are at `questions` and after, two
// for each field of khw_register_fields. The field goes whole to the first register, then to the second. The call
// reads each at the case of the stage. The call keeps a field that carries a register of an operand. For such a field,
// the part answered its two register questions as two different words with one answer, in one case.
//
// A field can answer one as the form writes its result, and another as the form reads a word. Its place comes from
// which of the two it is. A run of the turns in no register field leaves the form, as the guard, the bit that negates
// it and a flag. The return is the operand fields kept, each with its place in the tuple of the relation, and the phase
// becomes classified
void khw_ladder_registers_read(KhwAnswered *ladder_form, const RunQuestion *questions, const KhwStaged *stage)
{
    unsigned int field_first[KHW_RUNS];
    unsigned int field_bits[KHW_RUNS];
    const unsigned int fields = khw_register_fields(ladder_form, field_first, field_bits);
    const KhwCandidate form = {ladder_form->anchor, ladder_form->swapped, ladder_form->signed_read};
    const unsigned int first_twice[2] = {stage->word[0][0], stage->word[0][0]};
    const unsigned int second_twice[2] = {stage->word[0][1], stage->word[0][1]};
    const unsigned long long answer = khw_candidate_answer(&form, stage->word[0]);
    const unsigned long long first_twice_answer = khw_candidate_answer(&form, first_twice);
    const unsigned long long second_twice_answer = khw_candidate_answer(&form, second_twice);
    ladder_form->runs = 0u;
    for (unsigned int field = 0u; field < fields; field += 1u)
    {
        const RunQuestion *const first_question = &questions[(2u * field)];
        const RunQuestion *const second_question = &questions[(2u * field) + 1u];
        const int first_answered = (first_question->outcome == RUN_ANSWERED);
        const int second_answered = (second_question->outcome == RUN_ANSWERED);
        const unsigned long long first_answer = first_question->answered[stage->read_at];
        const unsigned long long second_answer = second_question->answered[stage->read_at];
        if (first_answered && second_answered && (first_answer != second_answer) && (ladder_form->runs < KHW_RUNS))
        {
            unsigned int place = KHW_PLACE_NONE;
            // the run that leaves the answer at the word that the own register of the kernel still holds wrote
            // nothing. That is where this form writes its result, the place of the answer, past the words. The other
            // register must then give the answer of the relation. A third source can also give that word, as R0 does
            // in -R0 + R7 + RZ, and its other register gives another answer
            const unsigned long long unwritten = (unsigned long long)stage->word[0][1];
            if (((first_answer == unwritten) && (second_answer == answer)) ||
                ((second_answer == unwritten) && (first_answer == answer)))
            {
                place = s_ladder_words[ladder_form->anchor];
            }
            // a run that answers the case at the first register, and the second word twice at the second, reads the
            // first word from the host. The reverse is also true. The host put the words of the relation swapped where
            // the form reads them so
            else if ((first_answer == answer) && (second_answer == second_twice_answer))
            {
                place = (ladder_form->swapped != 0) ? 1u : 0u;
            }
            else if ((second_answer == answer) && (first_answer == first_twice_answer))
            {
                place = (ladder_form->swapped != 0) ? 0u : 1u;
            }
            ladder_form->first[ladder_form->runs] = field_first[field];
            ladder_form->last[ladder_form->runs] = field_first[field] + field_bits[field] - 1u;
            ladder_form->place[ladder_form->runs] = place;
            ladder_form->type[ladder_form->runs] = KHW_TYPE_REGISTER;
            ladder_form->runs += 1u;
        }
    }
    ladder_form->phase = KHW_PHASE_CLASSIFIED;
}

// The register fields of a wide form, read from the carried round. Its questions are at `questions` and after,
// three for each field of khw_register_fields. The field goes whole to the low register of the pair, to the high
// register, then to the zero register. The call reads each in the low word at the case of the stage. The call keeps a
// field where two of its questions answer apart. Its place comes from what they answer:
//
// - The answer at the low register, and the answer where a source reads the second word twice at the high register.
//   It is the place of the first word.
// - The answer where a source reads the first word twice at the low register, and the answer at the high register. It
//   is the place of the second word.
// - The answer at the low register, and the first word at the zero register. The form writes nothing, and the low
//   register keeps the first word. It is the place of the answer.
// - The answer at the low register for `product_add`. It is the pair that the form adds.
//
// Any other field that answers apart is an operand with no place. A run of the turns in no register field leaves the
// form. The phase becomes classified, or void where a place of the tuple holds no field
void khw_wide_registers_read(KhwAnswered *wide_form, const RunQuestion *questions, const KhwStaged *stage)
{
    unsigned int field_first[KHW_RUNS];
    unsigned int field_bits[KHW_RUNS];
    unsigned int settings[KHW_SETTINGS];
    const unsigned int fields = khw_register_fields(wide_form, field_first, field_bits);
    const unsigned int probes = khw_run_settings(wide_form, 0u, 0u, settings);
    const unsigned int relation = wide_form->wide;
    const unsigned long long expected = stage->expected;
    const unsigned long long nothing = (unsigned long long)stage->word[0][0];
    unsigned long long first_twice = 0ULL;
    unsigned long long second_twice = 0ULL;
    (void)wide_read_as(relation, stage->word[0], stage->word[0][1], stage->word[0][1], &first_twice);
    (void)wide_read_as(relation, stage->word[0], stage->word[0][0], stage->word[0][0], &second_twice);
    const unsigned long long first_read = (unsigned long long)wide_half(first_twice, WIDE_LOW);
    const unsigned long long second_read = (unsigned long long)wide_half(second_twice, WIDE_LOW);
    wide_form->runs = 0u;
    for (unsigned int field = 0u; (probes == 3u) && (field < fields); field += 1u)
    {
        const RunQuestion *const low_question = &questions[(probes * field)];
        const RunQuestion *const high_question = &questions[(probes * field) + 1u];
        const RunQuestion *const zero_question = &questions[(probes * field) + 2u];
        const int by_low_read = (low_question->outcome == RUN_ANSWERED);
        const int by_high_read = (high_question->outcome == RUN_ANSWERED);
        const int by_zero_read = (zero_question->outcome == RUN_ANSWERED);
        const unsigned long long by_low = low_question->answered[stage->read_at];
        const unsigned long long by_high = high_question->answered[stage->read_at];
        const unsigned long long by_zero = zero_question->answered[stage->read_at];
        const int apart = (by_low_read && by_high_read && (by_low != by_high)) ||
                          (by_low_read && by_zero_read && (by_low != by_zero)) ||
                          (by_high_read && by_zero_read && (by_high != by_zero));
        if (!apart || (wide_form->runs == KHW_RUNS))
        {
            continue;
        }
        const int low_expected = by_low_read && (by_low == expected);
        const unsigned int place = (low_expected && by_high_read && (by_high == first_read)) ? WIDE_PLACE_FIRST
                                   : (by_low_read && by_high_read && (by_high == expected) && (by_low == second_read))
                                       ? WIDE_PLACE_SECOND
                                   : (low_expected && by_zero_read && (by_zero == nothing)) ? WIDE_PLACE_ANSWER
                                   : (low_expected && (relation == WIDE_PRODUCT_ADD))       ? WIDE_PLACE_ADDED
                                                                                            : KHW_PLACE_NONE;
        wide_form->first[wide_form->runs] = field_first[field];
        wide_form->last[wide_form->runs] = field_first[field] + field_bits[field] - 1u;
        wide_form->place[wide_form->runs] = place;
        wide_form->type[wide_form->runs] = KHW_TYPE_REGISTER;
        wide_form->runs += 1u;
    }
    wide_form->phase = khw_places_whole(wide_form->place, wide_form->runs, wide_last_place(relation))
                           ? KHW_PHASE_CLASSIFIED
                           : KHW_PHASE_VOID;
}

// The address of a frame form, read from the round of the first stage. There are two questions for each field of the
// form of the probe place (khw_probe_fields). The field goes whole to the index register, then to the record register,
// and the call reads each at the case of the stage.
//
// A field is the address where the two answer apart and one of them answers the relation. A load reads the word of the
// case through the index register, and the own word of the record through the record register. A store writes the
// record through the record register, and the case through the index register.
//
// The address of a load is a place of its tuple. The address of a store is an operand of the form with no place,
// because the record is where a store writes. The runs that the turns found inside such a field give way to one run,
// the field, marked as an address (khw_field_placed). Every other run stays for the second stage. The turns alone
// cannot find an address field, because each turned bit of it reads through a register that holds no address
void khw_frame_addresses_read(KhwAnswered *form, const RunQuestion *questions, const KhwStaged *stage,
                              const unsigned int *first, const unsigned int *bits, unsigned int fields)
{
    const unsigned long long expected = stage->expected;
    for (unsigned int field = 0u; field < fields; field += 1u)
    {
        const RunQuestion *const by_index = &questions[(2u * field)];
        const RunQuestion *const by_record = &questions[(2u * field) + 1u];
        const int answered = (by_index->outcome == RUN_ANSWERED) && (by_record->outcome == RUN_ANSWERED);
        const unsigned long long from_index = by_index->answered[stage->read_at];
        const unsigned long long from_record = by_record->answered[stage->read_at];
        if (!answered || (from_index == from_record) || ((from_index != expected) && (from_record != expected)))
        {
            continue;
        }
        khw_field_placed(form, first[field], first[field] + bits[field] - 1u, frame_place_address(form->frame),
                         KHW_TYPE_ADDRESS);
    }
}

// The register-runs of a frame form, read from the round of the second stage. The settings of each run
// (khw_run_settings) come in their order, and the call reads each at the case of the stage. The call keeps an address
// run as the first stage marked it. Where the probe place writes nothing, the answer is the second word of the case,
// `nothing`. The answer of the relation is `expected`. The call types each other run as follows:
//
// - A run inside the immediate field is a number where the relation is number and the answers are the settings.
// - A run inside the immediate field is the offset where the relation holds a number place and the two settings answer
//   apart. For a parameter, it is the offset of the operand of the constant bank.
// - Any other run is the destination where 0 leaves `nothing` and the register that the kernel stores answers the
//   relation.
// - Such a run is the guard where the relation is exit, or where the run lies inside the field that the .ksc names the
//   guard. P0 is false at the probe place, and PT is every lane. The guard of exit is a place of its tuple, and the
//   guard of each other relation is a predicate with no place.
// - A run is the register that a store stores where the relation is store and that register answers the relation.
// - A run is an operand with no place where the two settings answer apart. The call keeps its bits as the probe saw
//   them.
//
// The call keeps each run with its type. The phase becomes classified, or void where a place of the tuple holds no
// run
void khw_frame_registers_read(KhwAnswered *form, const RunQuestion *questions, const KhwStaged *stage)
{
    const unsigned int runs = form->runs;
    const unsigned long long nothing = (unsigned long long)stage->word[0][1];
    const unsigned long long expected = stage->expected;
    unsigned int first_at = 0u;
    KhwAnswered copy = *form;
    copy.runs = 0u;
    for (unsigned int run = 0u; run < runs; run += 1u)
    {
        unsigned int place = form->place[run];
        unsigned int type = form->type[run];
        unsigned int settings[KHW_SETTINGS];
        const unsigned int probes = khw_run_settings(form, 1u, run, settings);
        if (probes != 0u)
        {
            int answered[KHW_SETTINGS];
            unsigned long long answer[KHW_SETTINGS];
            for (unsigned int setting = 0u; setting < probes; setting += 1u)
            {
                const RunQuestion *const question = &questions[first_at + setting];
                answered[setting] = (question->outcome == RUN_ANSWERED);
                answer[setting] = question->answered[stage->read_at];
            }
            first_at += probes;
            const int both = answered[0] && answered[1]; // NOSONAR
            const int immediate = (settings[1] == KHW_OFFSET_WORD);
            place = KHW_PLACE_NONE;
            type = KHW_TYPE_REGISTER;
            if (immediate && (form->frame == FRAME_NUMBER) && both && (answer[0] == 0ULL) &&
                (answer[1] == KHW_OFFSET_WORD))
            {
                place = frame_place_number(form->frame);
                type = KHW_TYPE_IMMEDIATE;
            }
            else if (immediate && (form->frame != FRAME_NUMBER) &&
                     (frame_place_number(form->frame) != FRAME_PLACE_NONE) && both && (answer[0] != answer[1]))
            {
                // a parameter's place is the offset of the constant bank's operand it reads, the operand retained whole
                place = frame_place_number(form->frame);
                type = (form->frame == FRAME_PARAMETER) ? KHW_TYPE_CONSTANT : KHW_TYPE_IMMEDIATE;
            }
            else if (immediate && (form->frame == FRAME_DIM) && both && (answer[0] != answer[1]))
            {
                // the operand of the constant bank. Its offset, read from the bank, answers the block size at 0 and
                // the next word of the bank past it. It is a run that the form holds and that no parameter takes
                type = KHW_TYPE_CONSTANT;
            }
            else if (!immediate && both && (answer[0] == nothing) && (answer[1] == expected))
            {
                // a run inside the field that the .ksc names the guard also answers so. P0 is false at the probe place,
                // and PT is every lane. It is the guard: the place of exit where the relation is exit, and a predicate
                // with no place elsewhere. It is never the destination
                unsigned int guard_first = 0u;
                unsigned int guard_bits = 0u;
                const int in_guard = khw_field_read("guard", &guard_first, &guard_bits) &&
                                     (form->first[run] >= guard_first) &&
                                     (form->last[run] < (guard_first + guard_bits));
                place = (form->frame == FRAME_EXIT) ? frame_place_guard(form->frame)
                        : in_guard                  ? KHW_PLACE_NONE
                                                    : frame_place_destination(form->frame);
                type = ((form->frame == FRAME_EXIT) || in_guard) ? KHW_TYPE_PREDICATE : KHW_TYPE_REGISTER;
            }
            else if (!immediate && (form->frame == FRAME_STORE) && both && (answer[1] == expected) &&
                     (answer[0] != answer[1]))
            {
                place = frame_place_register(form->frame);
            }
            else if (immediate || !(both && (answer[0] != answer[1])))
            {
                continue;
            }
            // an operand with no place that reaches into the field that the .ksc names the guard is a predicate. The
            // vendor writes it before the operation, and writes the predicate of every lane as nothing. The bit past
            // the field marks a predicate that reads the other way
            unsigned int guard_first = 0u;
            unsigned int guard_bits = 0u;
            type = ((place == KHW_PLACE_NONE) && khw_field_read("guard", &guard_first, &guard_bits) &&
                    (form->first[run] <= (guard_first + guard_bits - 1u)) && (form->last[run] >= guard_first))
                       ? KHW_TYPE_PREDICATE
                       : type;
        }
        if (copy.runs < KHW_RUNS)
        {
            copy.first[copy.runs] = form->first[run];
            copy.last[copy.runs] = form->last[run];
            copy.place[copy.runs] = place;
            copy.type[copy.runs] = type;
            copy.runs += 1u;
        }
    }
    *form = copy;
    khw_special_register_whole(form);
    form->phase = khw_frame_whole(form) ? KHW_PHASE_CLASSIFIED : KHW_PHASE_VOID;
}

// The register-runs of a wide frame form, read from the round of the second stage. The settings of each run
// (khw_run_settings) come in their order, and the call reads each at the case of the stage. Each question answers the
// record of its own cases (khw_stage_expected). The call keeps the address run as khw_wide_address_read marked it, and
// drops a run whose two settings answer the same. It types each other run as follows:
//
// - A run inside the immediate field is the offset. For the parameter, it is the offset of the operand of the constant
//   bank.
// - A run inside the field that the .ksc names the guard is a predicate with no place.
// - A run is the pair where the low register of the pair answers the record and the zero register does not. That is
//   the register that the store stores, or the destination of the load and the parameter.
// - Any other run with settings is an operand with no place.
// - Any other run with no setting leaves the form, as a run of the turns in no register field leaves a wide form.
//
// The phase becomes classified, or void where a place of the tuple holds no run
void khw_wide_frame_registers_read(KhwAnswered *form, const RunQuestion *questions, const KhwStaged *stage)
{
    const unsigned int pair_place = (form->wide == (unsigned int)WIDE_STORE) ? wide_frame_place_register(form->wide)
                                                                             : wide_frame_place_destination(form->wide);
    unsigned int guard_first = 0u;
    unsigned int guard_bits = 0u;
    const int guarded = khw_field_read("guard", &guard_first, &guard_bits);
    unsigned int first_at = 0u;
    KhwAnswered copy = *form;
    copy.runs = 0u;
    for (unsigned int run = 0u; run < form->runs; run += 1u)
    {
        unsigned int place = form->place[run];
        unsigned int type = form->type[run];
        unsigned int settings[KHW_SETTINGS];
        const unsigned int probes = khw_run_settings(form, 1u, run, settings);
        const int in_guard =
            guarded && (form->first[run] >= guard_first) && (form->last[run] < (guard_first + guard_bits));
        if ((probes == 0u) && (type != KHW_TYPE_ADDRESS))
        {
            if (!in_guard)
            {
                continue;
            }
            place = KHW_PLACE_NONE;
            type = KHW_TYPE_PREDICATE;
        }
        if (probes != 0u)
        {
            const RunQuestion *const by_low = &questions[first_at];
            const RunQuestion *const by_zero = &questions[first_at + 1u];
            first_at += probes;
            const unsigned long long low_answer = by_low->answered[stage->read_at];
            const unsigned long long zero_answer = by_zero->answered[stage->read_at];
            if ((by_low->outcome != RUN_ANSWERED) || (by_zero->outcome != RUN_ANSWERED) || (low_answer == zero_answer))
            {
                continue;
            }
            const int paired = (low_answer == khw_stage_expected(stage, by_low)) &&
                               (zero_answer != khw_stage_expected(stage, by_zero));
            place = khw_run_immediate(form, run) ? wide_frame_place_offset(form->wide)
                    : (!in_guard && paired)      ? pair_place
                                                 : KHW_PLACE_NONE;
            type = khw_run_immediate(form, run)
                       ? ((form->wide == (unsigned int)WIDE_PARAMETER) ? KHW_TYPE_CONSTANT : KHW_TYPE_IMMEDIATE)
                   : in_guard ? KHW_TYPE_PREDICATE
                              : KHW_TYPE_REGISTER;
        }
        if (copy.runs < KHW_RUNS)
        {
            copy.first[copy.runs] = form->first[run];
            copy.last[copy.runs] = form->last[run];
            copy.place[copy.runs] = place;
            copy.type[copy.runs] = type;
            copy.runs += 1u;
        }
    }
    *form = copy;
    form->phase = khw_wide_frame_whole(form) ? KHW_PHASE_CLASSIFIED : KHW_PHASE_VOID;
}
