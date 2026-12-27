// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// form_text.c: the text of a form. It finds the runs that print an operand, and composes the text of a form from them.
// It stores a form in the machine under that text.
#include "../../../compute/transpiler/transpiler_run_channel/transpiler_run_channel_calls.h"
#include "../../../compute/transpiler/transpiler_sass_assemble/transpiler_sass_assemble_calls.h"
#include "../../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "khw_machine_write_internal.h"
#include "memoria_operor/memoria_operor.h"

// 1 where `run` of `form` is a flag: one bit with no place, or a qualifier run of any width. The form's encoding
// contains it, and no operand prints it. The instruction set prints the qualifier of the encoding
static int khw_flag(const KhwForm *form, unsigned int run)
{
    return (form->place[run] == SASS_RUN_NO_PLACE) &&
           ((form->first[run] == form->last[run]) || (form->type[run] == KHW_TYPE_QUALIFIER));
}

// 1 where `run` of `form` prints no operand of its own. That is a flag, or a run where a run before it is at the same
// place of the tuple of the relation. Two runs of one place are one operand, which the first prints once.
// A wider run with no place prints as its type reads its bits, as a register where the table names nothing for it. Two
// forms that differ in such a run then read apart
static int khw_place_printed(const KhwForm *form, unsigned int run)
{
    if (khw_flag(form, run))
    {
        return 1;
    }
    for (unsigned int before = 0u; before < run; before += 1u)
    {
        if ((form->place[run] != SASS_RUN_NO_PLACE) && (form->place[before] == form->place[run]))
        {
            return 1;
        }
    }
    return 0;
}

// 1 where `run` of `form` is a constant run after the first of the form. The first constant run prints the operand of
// the constant bank once, as the offset. The bank comes from the second run, where the form has one
static int khw_constant_later(const KhwForm *form, unsigned int run)
{
    if (form->type[run] != KHW_TYPE_CONSTANT)
    {
        return 0;
    }
    for (unsigned int before = 0u; before < run; before += 1u)
    {
        if (form->type[before] == KHW_TYPE_CONSTANT)
        {
            return 1;
        }
    }
    return 0;
}

// The bank that the constant operand of `form` reads. It is the value of the next constant run at another place than
// `first_run`. A run at the place of the first run is part of the offset. The bank is 0 where the form has no such run
static unsigned long long khw_constant_bank(const KhwForm *form, unsigned int first_run)
{
    for (unsigned int run = first_run + 1u; run < form->runs; run += 1u)
    {
        const int offset_part =
            (form->place[first_run] != SASS_RUN_NO_PLACE) && (form->place[run] == form->place[first_run]);
        if ((form->type[run] == KHW_TYPE_CONSTANT) && !offset_part)
        {
            return khw_bits_read(form->low, form->high, form->first[run], form->last[run]);
        }
    }
    return 0ULL;
}

// One parameter relation and the byte place, among the parameters of the launch, of the parameter that it answers
typedef struct
{
    const char *relation;
    unsigned int place;
} KhwParameterPlace;

// The frame relation answers the count. The wide relation answers the address of the cases, the first parameter
static const KhwParameterPlace s_parameter_places[] = {{"frame.parameter", RUN_COUNT_PLACE}, {"wide.parameter", 0u}};

// 1 where `relation` is a parameter relation, with the byte place of its parameter through `place`. Else 0
static int khw_parameter_place(const char *relation, unsigned int *place)
{
    for (unsigned int at = 0u;
         at < (unsigned int)(EMBED_SIZEOF(s_parameter_places) / EMBED_SIZEOF(s_parameter_places[0])); at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = relation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = s_parameter_places[at].relation, .ci = EMBED_FALSE))
        {
            *place = s_parameter_places[at].place;
            return 1;
        }
    }
    return 0;
}

// the field of the instruction word that the .ksc of the part names the guard, as khw_guard_field_set gives it. A
// predicate run inside it is the guard, which prints before the operation. A predicate run outside it is an operand in
// its order
static unsigned int s_guard_first;
static unsigned int s_guard_bits;

void khw_guard_field_set(unsigned int first, unsigned int bits)
{
    s_guard_first = first;
    s_guard_bits = bits;
}

// 1 where `run` of `form` is the guard: a predicate run inside the guard field, or any predicate run where the code
// knows no guard field
static int khw_guard(const KhwForm *form, unsigned int run)
{
    return (form->type[run] == KHW_TYPE_PREDICATE) &&
           ((s_guard_bits == 0u) ||
            ((form->first[run] >= s_guard_first) && (form->first[run] < (s_guard_first + s_guard_bits))));
}

// The runs of `form` that print an operand, in their print order, into `order`, which has room for SASS_MACHINE_RUNS.
// The result is the count.
//
// The guard, a flag, a run of a place that an earlier run prints, and the bank run of a constant print none. The rest
// are in ascending order of their first bits.
//
// Where the table gives the relation an `order` piece, that piece has a character an operand: P a predicate and R any
// other, in that order. Each character takes the next run of its type by its first bit.
static unsigned int khw_printed_runs(const KhwForm *form, unsigned int *order)
{
    unsigned int count = 0u;
    for (unsigned int run = 0u; (run < form->runs) && (count < SASS_MACHINE_RUNS); run += 1u)
    {
        if (!khw_guard(form, run) && !khw_place_printed(form, run) && !khw_constant_later(form, run))
        {
            order[count] = run;
            count += 1u;
        }
    }
    const char *const pattern = khw_piece_reading("order", form->relation);
    if ((pattern == EMBED_NULL) ||
        (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = pattern, .cap = PLATFORM_TEXT_TO_TERMINATOR) != count))
    {
        return count;
    }
    unsigned int ordered[SASS_MACHINE_RUNS];
    unsigned int taken[SASS_MACHINE_RUNS] = {0u};
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        const int predicate = (pattern[each] == 'P');
        unsigned int found = count;
        for (unsigned int at = 0u; (at < count) && (found == count); at += 1u)
        {
            const int type_matches = (form->type[order[at]] == KHW_TYPE_PREDICATE) == predicate;
            found = (!taken[at] && type_matches) ? at : found;
        }
        if (found == count)
        {
            // the pattern requests a type the form has no more runs of: the bit order is
            return count;
        }
        taken[found] = 1u;
        ordered[each] = order[found];
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = order, .src = ordered, .bytes = count * EMBED_SIZEOF(order[0]));
    return count;
}

// The text of a form that the part answered `form` of. Each run reads from the encoding through its own run, by its
// type. In order:
//   - a predicate run inside the guard field, as the vendor writes a guard: `@P<n>` before the operation. It is
//     `@!P<n>` where the bit past the three of the predicate is 1, and nothing where it is every predicate.
//   - its name.
//   - each other run in ascending order of its first bit, the print order. The runs of one place are one
//     operand, which the first prints.
//
// The operand types:
//   - a register `R<n>`, or the name under which the tree writes a register that the part answers nothing at.
//   - a predicate `P<n>`, or `PT` where it is every predicate.
//   - an address `[R<n>.64]`.
//   - a number `0x<n>`. The distance of a branch is `0x<n>` or `-0x<n>`, its signed count of bytes.
//   - the operand of the constant bank, `c[0x<bank>][0x<offset>]`, which its offset run prints once. A parameter
//     relation prints `c[0x<bank>][0x<base>+0x<place>]`, with the byte place of the parameter that it answers.
void khw_text_composed(const KhwForm *form, char *written, embed_word room)
{
    char name[KHW_NAME];
    khw_name_composed(form, name, EMBED_SIZEOF(name));
    written[0] = '\0';
    if (name[0] == '\0')
    {
        return;
    }
    embed_word at = 0u;
    for (unsigned int run = 0u; (run < form->runs) && (at < room); run += 1u)
    {
        if (!khw_guard(form, run) || khw_place_printed(form, run))
        {
            continue;
        }
        const unsigned long long guard = khw_bits_read(form->low, form->high, form->first[run], form->last[run]);
        const unsigned long long predicate = guard & 7ULL;
        if (predicate != 7ULL)
        {
            VerbaLinea formed_line_6 = mmgr_line_over(&written[at], room - at);
            mmgr_line_put(&formed_line_6, "@");
            mmgr_line_put(&formed_line_6, ((guard & 8ULL) != 0ULL) ? "!" : "");
            mmgr_line_put(&formed_line_6, "P");
            mmgr_line_decimal(&formed_line_6, predicate, 1u);
            mmgr_line_put(&formed_line_6, " ");
            (void)mmgr_line_finish(&formed_line_6);
            at += (embed_word)(int)formed_line_6.at;
        }
    }
    VerbaLinea formed_line_7 = mmgr_line_over(&written[at], room - at);
    mmgr_line_put(&formed_line_7, name);
    (void)mmgr_line_finish(&formed_line_7);
    at += (embed_word)(int)formed_line_7.at;
    // the mark the vendor writes before the operand at the relation's second word, where the table gives one
    const char *const marked = khw_piece_reading("mark", form->relation);
    unsigned int printed = 0u;
    unsigned int order[SASS_MACHINE_RUNS];
    const unsigned int operands = khw_printed_runs(form, order);
    for (unsigned int each = 0u; (each < operands) && (at < room); each += 1u)
    {
        const unsigned int run = order[each];
        const unsigned long long number = khw_bits_read(form->low, form->high, form->first[run], form->last[run]);
        const char *const mark = ((marked != EMBED_NULL) && (form->place[run] == 1u)) ? marked : "";
        char between[8];
        {
            VerbaLinea buffer_line = mmgr_line_over(between, EMBED_SIZEOF(between));
            mmgr_line_put(&buffer_line, (printed == 0u) ? " " : ", ");
            mmgr_line_put(&buffer_line, mark);
            (void)mmgr_line_finish(&buffer_line);
        }
        if (form->type[run] == KHW_TYPE_PREDICATE)
        {
            VerbaLinea formed_line_70 = mmgr_line_over(&written[at], room - at);
            mmgr_line_put(&formed_line_70, between);
            // predicate 7 is the true predicate, PT, and the others are P0 to P6
            if ((number & 7ULL) == 7ULL)
            {
                mmgr_line_put(&formed_line_70, "PT");
            }
            else
            {
                mmgr_line_put(&formed_line_70, "P");
                mmgr_line_decimal(&formed_line_70, number & 7ULL, 1u);
            }
            (void)mmgr_line_finish(&formed_line_70);
            at += formed_line_70.at;
        }
        else if (form->type[run] == KHW_TYPE_CONSTANT)
        {
            // The offset is the whole constant field that the run lies in, as the assembler writes it. A run outside
            // that field reads as its own bits
            unsigned long long offset = number;
            (void)sass_constant_offset_read(form->low, form->high, form->first[run], form->last[run], &offset);
            // A placed run of a parameter relation prints its offset as a base and the byte place of the parameter.
            // An offset below that place reads no such parameter, and the form gets no text
            unsigned int parameter = 0u;
            const int split =
                (form->place[run] != SASS_RUN_NO_PLACE) && khw_parameter_place(form->relation, &parameter);
            if (split && (offset < (unsigned long long)parameter))
            {
                written[0] = '\0';
                return;
            }
            VerbaLinea formed_line_8 = mmgr_line_over(&written[at], room - at);
            mmgr_line_put(&formed_line_8, between);
            mmgr_line_put(&formed_line_8, "c[0x");
            mmgr_line_hex(&formed_line_8, khw_constant_bank(form, run), 1u);
            mmgr_line_put(&formed_line_8, "][0x");
            mmgr_line_hex(&formed_line_8, split ? (offset - (unsigned long long)parameter) : offset, 1u);
            if (split)
            {
                mmgr_line_put(&formed_line_8, "+0x");
                mmgr_line_hex(&formed_line_8, parameter, 1u);
            }
            mmgr_line_put(&formed_line_8, "]");
            (void)mmgr_line_finish(&formed_line_8);
            at += (embed_word)(int)formed_line_8.at;
        }
        else if (form->type[run] == KHW_TYPE_IMMEDIATE)
        {
            // The distance of a branch prints as its signed count of bytes, as the assembler reads it back. Another
            // number prints as its own bits
            const int branch = sass_branch_run(form->first[run], form->last[run]);
            const long long distance = branch ? sass_branch_distance(form->low, form->high) : 0LL;
            // Explicit cast takes the size of a distance below 0 as a count of bytes
            const unsigned long long printed_number =
                branch ? (unsigned long long)((distance < 0LL) ? -distance : distance) : number;
            VerbaLinea formed_line_9 = mmgr_line_over(&written[at], room - at);
            mmgr_line_put(&formed_line_9, between);
            mmgr_line_put(&formed_line_9, (distance < 0LL) ? "-0x" : "0x");
            mmgr_line_hex(&formed_line_9, printed_number, 1u);
            (void)mmgr_line_finish(&formed_line_9);
            at += (embed_word)(int)formed_line_9.at;
        }
        else if (form->type[run] == KHW_TYPE_ADDRESS)
        {
            VerbaLinea formed_line_10 = mmgr_line_over(&written[at], room - at);
            mmgr_line_put(&formed_line_10, between);
            mmgr_line_put(&formed_line_10, "[R");
            mmgr_line_decimal(&formed_line_10, number, 1u);
            mmgr_line_put(&formed_line_10, ".64]");
            (void)mmgr_line_finish(&formed_line_10);
            at += (embed_word)(int)formed_line_10.at;
        }
        else if (number == KHW_REGISTER_NONE)
        {
            VerbaLinea formed_line_11 = mmgr_line_over(&written[at], room - at);
            mmgr_line_put(&formed_line_11, between);
            mmgr_line_put(&formed_line_11, KHW_REGISTER_NONE_TEXT);
            (void)mmgr_line_finish(&formed_line_11);
            at += (embed_word)(int)formed_line_11.at;
        }
        else
        {
            VerbaLinea formed_line_12 = mmgr_line_over(&written[at], room - at);
            mmgr_line_put(&formed_line_12, between);
            mmgr_line_put(&formed_line_12, "R");
            mmgr_line_decimal(&formed_line_12, number, 1u);
            (void)mmgr_line_finish(&formed_line_12);
            at += (embed_word)(int)formed_line_12.at;
        }
        printed += 1u;
    }
}

// `form` stored in `machine` as a form under `text`, with the runs the part answered for its operands. 1, or 0 where
// the machine is full.
//
// Two encodings that print the same text are one form. The assembler builds the form from the encoding that came
// first (sass_machine.h). The runs of the form must be the runs of that encoding. The call stores the runs of `form`
// only where the machine has no such form yet, or holds it at the encoding of `form`. Otherwise it changes nothing
int khw_form_store(SassMachine *machine, const KhwForm *form, const char *text)
{
    SassForm *stored = EMBED_NULL;
    if (!sass_machine_take_related(machine, text, form->low, form->high, form->relation, &stored) ||
        (stored == EMBED_NULL))
    {
        return 0;
    }
    if ((stored->low != form->low) || (stored->high != form->high))
    {
        return 1;
    }
    // the text of the answer, as its runs print it. A form found by its text keeps the text of the earlier runs
    {
        VerbaLinea text_line = mmgr_line_over(stored->text, EMBED_SIZEOF(stored->text));
        mmgr_line_put(&text_line, text);
        (void)mmgr_line_finish(&text_line);
    }
    // the name of the relation fits the room of the form, and the code cuts a longer name to it
    {
        VerbaLinea buffer_line = mmgr_line_over(stored->relation, EMBED_SIZEOF(stored->relation));
        mmgr_line_put_max(&buffer_line, form->relation, (embed_word)((int)(EMBED_SIZEOF(stored->relation) - 1u)));
        (void)mmgr_line_finish(&buffer_line);
    }
    stored->signed_read = form->signed_read;
    stored->runs = 0u;
    // the operand of each run is its order among the printed runs. The runs of one place take the operand of the first.
    // A predicate run inside the guard field is the guard, which prints before the operation and is no operand. A flag
    // prints none. The code stores each of these two under the operand count as its mark
    unsigned int order[SASS_MACHINE_RUNS];
    const unsigned int operands = khw_printed_runs(form, order);
    unsigned int operand_of[SASS_MACHINE_RUNS];
    for (unsigned int run = 0u; (run < form->runs) && (stored->runs < SASS_MACHINE_RUNS); run += 1u)
    {
        // the operand this run prints, where it prints one, as the text orders them
        unsigned int operand = SASS_MACHINE_OPERANDS;
        for (unsigned int each = 0u; each < operands; each += 1u)
        {
            operand = (order[each] == run) ? each : operand;
        }
        // a run of a place an earlier run prints shares that run's operand
        for (unsigned int before = 0u; before < run; before += 1u)
        {
            operand = ((form->place[run] != SASS_RUN_NO_PLACE) && (form->place[before] == form->place[run]))
                          ? operand_of[before]
                          : operand;
        }
        operand_of[run] = operand;
        stored->run[stored->runs].operand = operand;
        stored->run[stored->runs].first = form->first[run];
        stored->run[stored->runs].last = form->last[run];
        stored->run[stored->runs].place = form->place[run];
        stored->run[stored->runs].tied = 0u;
        stored->runs += 1u;
    }
    // A tied run goes under the operand of the predicate that the form combines. That predicate is the first printed
    // predicate run with no place that a tied run follows. Where no tied run follows such a run, it is the first of
    // them. Where the form has no such run, the tied run keeps the mark of a flag
    unsigned int combined = SASS_MACHINE_OPERANDS;
    unsigned int followed = SASS_MACHINE_OPERANDS;
    for (unsigned int run = 0u; run < stored->runs; run += 1u)
    {
        const int printed = (form->type[run] == KHW_TYPE_PREDICATE) && !khw_guard(form, run) &&
                            (form->place[run] == SASS_RUN_NO_PLACE) && (operand_of[run] < SASS_MACHINE_OPERANDS);
        combined = (printed && (combined == SASS_MACHINE_OPERANDS)) ? operand_of[run] : combined;
        for (unsigned int next = 0u; printed && (followed == SASS_MACHINE_OPERANDS) && (next < stored->runs);
             next += 1u)
        {
            followed = ((form->type[next] == KHW_TYPE_TIED) && (form->first[next] == (form->last[run] + 1u)))
                           ? operand_of[run]
                           : followed;
        }
    }
    combined = (followed != SASS_MACHINE_OPERANDS) ? followed : combined;
    for (unsigned int run = 0u; run < stored->runs; run += 1u)
    {
        if (form->type[run] == KHW_TYPE_TIED)
        {
            stored->run[run].operand = combined;
            stored->run[run].tied = 1u;
        }
    }
    return 1;
}
