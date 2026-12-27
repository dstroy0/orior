// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// machine.c: the machine file. The module holds a form of the machine, the exit encoding, the operations that
// transfer control or wait, and the barrier. It takes the machine from text, writes and reads the runs, the types and
// the answers, and writes and reads the file. The schedule is in schedule.c.
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/text/parsers/line_read.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "sass_machine_internal.h"
#include "verba_scribo/verba_linea.h"

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int machine_text_order(const char *left, const char *right, embed_word cap)
{
    const embed_word left_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = cap);
    const embed_word right_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = cap);
    const embed_word shorter = (left_length < right_length) ? left_length : right_length;
    const embed_word reach = (shorter < cap) ? (shorter + 1u) : cap;
    const embed_word differs =
        EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = left, .cap = reach, .other = right, .ci = EMBED_FALSE);
    if (differs >= reach)
    {
        return 0;
    }
    // a byte of a text read as unsigned, and its order as a signed count
    return (int)(unsigned char)left[differs] - (int)(unsigned char)right[differs];
}

const SassForm *sass_machine_form_before(const SassMachine *machine, const SassInstructionParts *parts,
                                         const SassForm *before)
{
    // Explicit cast: a form of the machine stands at a place below machine->forms
    const unsigned int end = (before == EMBED_NULL) ? machine->forms : (unsigned int)(before - machine->form);
    for (unsigned int number = end; number > 0u; number -= 1u)
    {
        if (sass_form_same(&machine->form[number - 1u], parts))
        {
            return &machine->form[number - 1u];
        }
    }
    return EMBED_NULL;
}

const SassForm *sass_machine_form(const SassMachine *machine, const SassInstructionParts *parts)
{
    return sass_machine_form_before(machine, parts, EMBED_NULL);
}

unsigned long long sass_exit_encoding(const SassMachine *machine)
{
    unsigned long long found = 0ULL;
    for (unsigned int number = 0u; number < machine->forms; number += 1u)
    {
        found = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = machine->form[number].operation,
                            .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "EXIT", .ci = EMBED_FALSE))
                    ? machine->form[number].low
                    : found;
    }
    return found;
}

int sass_operation_control_or_wait(const char *operation)
{
    static const char *const s_unsafe[] = {
        "BRA",      "BRX",   "JMP", "JMX",    "CALL",      "RET", "EXIT", "BSSY", "BSYNC",  "BREAK",  "BMOV",
        "WARPSYNC", "YIELD", "BAR", "DEPBAR", "NANOSLEEP", "BPT", "RTT",  "KILL", "RPCMOV", "RETIRE", "PMTRIG"};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_unsafe) / EMBED_SIZEOF(s_unsafe[0])); at += 1u)
    {
        if (machine_text_order(operation, s_unsafe[at],
                               (embed_word)(EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_unsafe[at],
                                                       .cap = PLATFORM_TEXT_TO_TERMINATOR))) == 0)
        {
            return 1;
        }
    }
    return 0;
}

int sass_barrier_set(unsigned long long high, unsigned int first)
{
    return (unsigned int)((high >> (first - 64u)) & 7ULL) != SASS_BARRIER_NONE;
}

int sass_machine_take(SassMachine *machine, const char *text, unsigned long long low, unsigned long long high,
                      SassForm **taken)
{
    SassInstructionParts parts;
    sass_instruction_read(text, &parts);
    const SassForm *const found = sass_machine_form(machine, &parts);
    if (found != EMBED_NULL)
    {
        *taken = &machine->form[found - machine->form];
        return 1;
    }
    if (machine->forms == SASS_MACHINE_FORMS)
    {
        machine->refused += 1u;
        *taken = EMBED_NULL;
        return 0;
    }
    SassForm *const form = &machine->form[machine->forms];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = form, .bytes = EMBED_SIZEOF(*form), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = form->operation, .src = parts.operation,
               .bytes = EMBED_SIZEOF(form->operation));
    form->operands = parts.operands;
    for (unsigned int place = 0u; place < parts.operands; place += 1u)
    {
        form->type[place] = parts.type[place];
        form->mark[place] = parts.mark[place];
    }
    form->low = low;
    form->high = high;
    {
        VerbaLinea buffer_line = mmgr_line_over(form->text, EMBED_SIZEOF(form->text));
        mmgr_line_put(&buffer_line, text);
        (void)mmgr_line_finish(&buffer_line);
    }
    machine->forms += 1u;
    *taken = form;
    return 1;
}

// the place of the form of `machine` at the encoding `low` and `high` that answers `relation`, or machine->forms where
// no form does
static unsigned int machine_question_place(const SassMachine *machine, unsigned long long low, unsigned long long high,
                                           const char *relation)
{
    unsigned int place = machine->forms;
    for (unsigned int number = 0u; (number < machine->forms) && (place == machine->forms); number += 1u)
    {
        const SassForm *const form = &machine->form[number];
        place = ((form->low == low) && (form->high == high) && (form->relation[0] != '\0') &&
                 (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = form->relation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = relation, .ci = EMBED_FALSE)))
                    ? number
                    : place;
    }
    return place;
}

// the form at `place` out of `machine`. The forms after it move up one place
static void machine_form_out(SassMachine *machine, unsigned int place)
{
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &machine->form[place], .src = &machine->form[place + 1u],
               .bytes = (embed_word)(machine->forms - place - 1u) * EMBED_SIZEOF(machine->form[0]));
    machine->forms -= 1u;
}

int sass_machine_form_left(SassMachine *machine, unsigned long long low, unsigned long long high, const char *relation)
{
    const unsigned int place = machine_question_place(machine, low, high, relation);
    if (place == machine->forms)
    {
        return 0;
    }
    machine_form_out(machine, place);
    return 1;
}

int sass_machine_take_related(SassMachine *machine, const char *text, unsigned long long low, unsigned long long high,
                              const char *relation, SassForm **taken)
{
    SassInstructionParts parts;
    sass_instruction_read(text, &parts);
    // A form at this encoding that answers this relation is the same question
    unsigned int place_taken = machine_question_place(machine, low, high, relation);
    for (unsigned int number = 0u; number < machine->forms; number += 1u)
    {
        if (sass_form_same(&machine->form[number], &parts) &&
            ((machine->form[number].relation[0] == '\0') ||
             (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = machine->form[number].relation,
                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = relation, .ci = EMBED_FALSE))))
        {
            // The part answered the question at `place_taken` again, and it now prints this shape. That answer stays.
            // The form here holds an earlier answer of the shape and the relation, and it leaves the machine. The
            // forms after it move up one place, and the walk goes on at the form that took its place
            if ((place_taken != machine->forms) && (place_taken != number) &&
                (machine->form[number].relation[0] != '\0'))
            {
                machine_form_out(machine, number);
                place_taken -= (number < place_taken) ? 1u : 0u;
                number -= 1u;
                continue;
            }
            *taken = &machine->form[number];
            return 1;
        }
    }
    // the later answer replaces the same question at its place. Otherwise the instruction goes in a new form after the
    // others
    if (place_taken == SASS_MACHINE_FORMS)
    {
        machine->refused += 1u;
        *taken = EMBED_NULL;
        return 0;
    }
    SassForm *const form = &machine->form[place_taken];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = form, .bytes = EMBED_SIZEOF(*form), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = form->operation, .src = parts.operation,
               .bytes = EMBED_SIZEOF(form->operation));
    form->operands = parts.operands;
    for (unsigned int place = 0u; place < parts.operands; place += 1u)
    {
        form->type[place] = parts.type[place];
        form->mark[place] = parts.mark[place];
    }
    form->low = low;
    form->high = high;
    {
        VerbaLinea buffer_line = mmgr_line_over(form->text, EMBED_SIZEOF(form->text));
        mmgr_line_put(&buffer_line, text);
        (void)mmgr_line_finish(&buffer_line);
    }
    machine->forms += (place_taken == machine->forms) ? 1u : 0u;
    *taken = form;
    return 1;
}

// Return the bytes of the constant operand `text` that come before its immediate: the bank, the base and the `+`.
// Return the bytes up to the second bracket's inside if the operand has no `+`. Return 0 if the text is not a constant
// of the form `c[<bank>][<offset>]`.
static embed_word sass_constant_head(const char *text)
{
    const char *const first_close =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ']');
    const char *const second = (first_close != EMBED_NULL)
                                   ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = first_close + 1,
                                                .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '[')
                                   : EMBED_NULL;
    if (second == EMBED_NULL)
    {
        return 0u;
    }
    const char *const plus =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = second, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '+');
    // The head is a few bytes of a short operand.
    return (embed_word)(((plus != EMBED_NULL) ? plus : second) + 1 - text);
}

int sass_text_placed(const SassForm *form, char *written, embed_word room)
{
    SassInstructionParts parts;
    sass_instruction_read(form->text, &parts);
    // A guard run with a place gets its place before the operation, in the guard's position.
    unsigned int guard_place = SASS_RUN_NO_PLACE;
    for (unsigned int number = 0u; number < form->runs; number += 1u)
    {
        guard_place =
            ((form->run[number].operand == SASS_MACHINE_OPERANDS) && (form->run[number].place != SASS_RUN_NO_PLACE))
                ? form->run[number].place
                : guard_place;
    }
    char guard[SASS_MACHINE_TOKEN];
    if (guard_place != SASS_RUN_NO_PLACE)
    {
        VerbaLinea buffer_line = mmgr_line_over(guard, EMBED_SIZEOF(guard));
        mmgr_line_put(&buffer_line, "@{");
        mmgr_line_decimal(&buffer_line, guard_place, 1u);
        mmgr_line_put(&buffer_line, "}");
        (void)mmgr_line_finish(&buffer_line);
    }
    else
    {
        VerbaLinea buffer_line = mmgr_line_over(guard, EMBED_SIZEOF(guard));
        mmgr_line_put(&buffer_line, parts.guard);
        (void)mmgr_line_finish(&buffer_line);
    }
    VerbaLinea formed_line_1 = mmgr_line_over(written, room);
    mmgr_line_put(&formed_line_1, guard);
    mmgr_line_put(&formed_line_1, (guard[0] != '\0') ? " " : "");
    mmgr_line_put(&formed_line_1, parts.operation);
    (void)mmgr_line_finish(&formed_line_1);
    int printed = (int)formed_line_1.at;
    embed_word at = (printed > 0) ? (embed_word)printed : room;
    for (unsigned int operand = 0u; (operand < parts.operands) && (at < room); operand += 1u)
    {
        unsigned int place = SASS_RUN_NO_PLACE;
        for (unsigned int number = 0u; number < form->runs; number += 1u)
        {
            place = ((form->run[number].operand == operand) && (form->run[number].place != SASS_RUN_NO_PLACE))
                        ? form->run[number].place
                        : place;
        }
        const char *const between = (operand == 0u) ? " " : ", ";
        const char *const mark = s_mark_names[parts.mark[operand]];
        const char *const text = parts.operand[operand];
        // A placed address keeps its brackets and what follows its register inside them, `[{<place>}.64]`. The
        // operand then reads as an address after the place takes its value.
        const int address = (parts.type[operand] == SASS_OPERAND_ADDRESS) && (text[0] == '[');
        const embed_word inner = address ? (1u + EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + 1,
                                                            .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".+]"))
                                         : 0u;
        // A placed constant keeps its bank and its base and places its immediate, `c[0x0][0x160+{<place>}]`. The
        // operand then reads as a constant after the place takes its value.
        const embed_word head = (parts.type[operand] == SASS_OPERAND_CONSTANT) ? sass_constant_head(text) : 0u;
        VerbaLinea operand_line = mmgr_line_over(written + at, room - at);
        mmgr_line_put(&operand_line, between);
        mmgr_line_put(&operand_line, mark);
        if (place == SASS_RUN_NO_PLACE)
        {
            mmgr_line_put(&operand_line, text);
        }
        else if (address)
        {
            mmgr_line_put(&operand_line, "[{");
            mmgr_line_decimal(&operand_line, place, 1u);
            mmgr_line_put(&operand_line, "}");
            mmgr_line_put(&operand_line, text + inner);
        }
        else if (head != 0u)
        {
            mmgr_line_put_max(&operand_line, text, head);
            mmgr_line_put(&operand_line, "{");
            mmgr_line_decimal(&operand_line, place, 1u);
            mmgr_line_put(&operand_line, "}]");
        }
        else
        {
            mmgr_line_put(&operand_line, "{");
            mmgr_line_decimal(&operand_line, place, 1u);
            mmgr_line_put(&operand_line, "}");
        }
        (void)mmgr_line_finish(&operand_line);
        // an operand is far shorter than an int holds
        printed = (int)operand_line.at;
        at += (printed > 0) ? (embed_word)printed : room;
    }
    return (at < room) ? 1 : 0;
}

// Write the runs of `form` into `written` as one column, each with its place, "none" if the probe found none. A tied
// run writes SASS_RUN_TIED_TEXT in the place of its place
static void sass_runs_write(const SassForm *form, char *written, embed_word room)
{
    embed_word at = 0u;
    written[0] = '\0';
    for (unsigned int number = 0u; number < form->runs; number += 1u)
    {
        const SassRun *const run = &form->run[number];
        char place[16];
        if (run->tied != 0u)
        {
            VerbaLinea buffer_line = mmgr_line_over(place, EMBED_SIZEOF(place));
            mmgr_line_put(&buffer_line, SASS_RUN_TIED_TEXT);
            (void)mmgr_line_finish(&buffer_line);
        }
        else if (run->place == SASS_RUN_NO_PLACE)
        {
            VerbaLinea buffer_line = mmgr_line_over(place, EMBED_SIZEOF(place));
            mmgr_line_put(&buffer_line, SASS_RUN_NO_PLACE_TEXT);
            (void)mmgr_line_finish(&buffer_line);
        }
        else
        {
            VerbaLinea buffer_line = mmgr_line_over(place, EMBED_SIZEOF(place));
            mmgr_line_decimal(&buffer_line, run->place, 1u);
            (void)mmgr_line_finish(&buffer_line);
        }
        VerbaLinea formed_line_2 = mmgr_line_over(written + at, room - at);
        mmgr_line_put(&formed_line_2, (number == 0u) ? "" : ";");
        mmgr_line_decimal(&formed_line_2, run->operand, 1u);
        mmgr_line_put(&formed_line_2, ":");
        mmgr_line_decimal(&formed_line_2, run->first, 1u);
        mmgr_line_put(&formed_line_2, "-");
        mmgr_line_decimal(&formed_line_2, run->last, 1u);
        mmgr_line_put(&formed_line_2, ":");
        mmgr_line_put(&formed_line_2, place);
        (void)mmgr_line_finish(&formed_line_2);
        const int printed = (int)formed_line_2.at;
        // snprintf gives the characters of the whole text, and the room below bounds them.
        at += ((printed > 0) && ((embed_word)printed < (room - at))) ? (embed_word)printed : 0u;
    }
    if (form->runs == 0u)
    {
        VerbaLinea buffer_line = mmgr_line_over(written, room);
        mmgr_line_put(&buffer_line, "none");
        (void)mmgr_line_finish(&buffer_line);
    }
}

// Read one form's runs column into `form`. Each run's place comes after its last bit if the column contains one,
// and is SASS_RUN_NO_PLACE if it does not. A place of SASS_RUN_TIED_TEXT is a tied run with no place. Return 1, or 0
// if a run does not read.
static int sass_runs_read(SassForm *form, const char *column)
{
    form->runs = 0u;
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = column, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "none",
                   .ci = EMBED_FALSE))
    {
        return 1;
    }
    const char *at = column;
    while (*at != '\0')
    {
        unsigned int operand = 0u;
        unsigned int first = 0u;
        unsigned int last = 0u;
        // A run is `<operand>:<first>-<last>`.
        const char *walk = at;
        int whole = line_unsigned(&walk, &operand) && (*walk == ':');
        walk += whole ? 1 : 0;
        whole = whole && line_unsigned(&walk, &first) && (*walk == '-');
        walk += whole ? 1 : 0;
        whole = whole && line_unsigned(&walk, &last);
        if (!whole || (form->runs == SASS_MACHINE_RUNS))
        {
            return 0;
        }
        // A run's characters are within its column, and an int counts them.
        const int read = (int)(walk - at);
        unsigned int place = SASS_RUN_NO_PLACE;
        const int tied =
            (at[read] == ':') &&
            (machine_text_order(&at[read + 1], SASS_RUN_TIED_TEXT,
                                (embed_word)(EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = SASS_RUN_TIED_TEXT,
                                                        .cap = PLATFORM_TEXT_TO_TERMINATOR))) == 0);
        if ((at[read] == ':') && !tied &&
            (machine_text_order(&at[read + 1], SASS_RUN_NO_PLACE_TEXT,
                                (embed_word)(EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = SASS_RUN_NO_PLACE_TEXT,
                                                        .cap = PLATFORM_TEXT_TO_TERMINATOR))) != 0))
        {
            place = (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = &at[read + 1],
                                             .end = EMBED_NULL, .base = 10);
        }
        form->run[form->runs].operand = operand;
        form->run[form->runs].first = first;
        form->run[form->runs].last = last;
        form->run[form->runs].place = place;
        form->run[form->runs].tied = tied ? 1u : 0u;
        form->runs += 1u;
        const embed_word length =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ";");
        at += length + ((at[length] == ';') ? 1u : 0u);
    }
    return 1;
}

// Write the types and marks of `form` into `written` as one column, "none" if it takes no operand.
static void sass_types_write(const SassForm *form, char *written, embed_word room)
{
    embed_word at = 0u;
    written[0] = '\0';
    for (unsigned int place = 0u; place < form->operands; place += 1u)
    {
        VerbaLinea formed_line_3 = mmgr_line_over(written + at, room - at);
        mmgr_line_put(&formed_line_3, (place == 0u) ? "" : ",");
        mmgr_line_put(&formed_line_3, s_type_names[form->type[place]]);
        mmgr_line_put(&formed_line_3, s_mark_names[form->mark[place]]);
        (void)mmgr_line_finish(&formed_line_3);
        const int printed = (int)formed_line_3.at;
        // snprintf gives the characters of the whole text, and the room below bounds them.
        at += ((printed > 0) && ((embed_word)printed < (room - at))) ? (embed_word)printed : 0u;
    }
    if (form->operands == 0u)
    {
        VerbaLinea buffer_line = mmgr_line_over(written, room);
        mmgr_line_put(&buffer_line, "none");
        (void)mmgr_line_finish(&buffer_line);
    }
}

int sass_machine_write(const SassMachine *machine, const char *path)
{
    static char s_file_bytes[QRY_WRITER_RING_BYTES / 2ULL];
    VerbaLinea file = mmgr_line_over(s_file_bytes, EMBED_SIZEOF(s_file_bytes));
    mmgr_line_put(&file, "forms 2" SASS_LINE_END);
    mmgr_line_put(&file,
                  "# The instructions of the part as the probes of the cell read them back, one line for each form. "
                  "A" SASS_LINE_END
                  "# line holds an operation, and the type and mark of each printed operand. Then it holds the "
                  "encoding" SASS_LINE_END
                  "# that the probe first saw the form with, and the instruction that it saw it as. The format is "
                  "the" SASS_LINE_END "# comment at the head of sass_machine.h." SASS_LINE_END);
    mmgr_line_put(&file, "part ");
    mmgr_line_put(&file, machine->part);
    mmgr_line_put(&file, SASS_LINE_END);
    for (unsigned int number = 0u; number < machine->forms; number += 1u)
    {
        const SassForm *const form = &machine->form[number];
        char types[SASS_MACHINE_TOKEN * SASS_MACHINE_OPERANDS];
        char runs[SASS_MACHINE_RUNS * 16u];
        sass_types_write(form, types, EMBED_SIZEOF(types));
        sass_runs_write(form, runs, EMBED_SIZEOF(runs));
        const int related = (form->relation[0] != '\0');
        mmgr_line_put(&file, "form ");
        mmgr_line_put(&file, form->operation);
        mmgr_line_put(&file, " ");
        mmgr_line_put(&file, types);
        mmgr_line_put(&file, " 0x");
        mmgr_line_hex(&file, form->low, 16u);
        mmgr_line_put(&file, " 0x");
        mmgr_line_hex(&file, form->high, 16u);
        mmgr_line_put(&file, " ");
        mmgr_line_put(&file, runs);
        mmgr_line_put(&file, " ");
        mmgr_line_put(&file, related ? form->relation : SASS_RUN_NO_PLACE_TEXT);
        mmgr_line_put(&file, " ");
        mmgr_line_put(&file, related ? ((form->signed_read != 0) ? "1" : "0") : SASS_RUN_NO_PLACE_TEXT);
        mmgr_line_put(&file, " ");
        mmgr_line_put(&file, form->text);
        mmgr_line_put(&file, SASS_LINE_END);
    }
    // The whole text goes to the run's writer, which writes it in the file's place (qry_member_filed).
    if (!mmgr_line_ok(&file) || !qry_member_filed(path, file.out, file.at))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  sass_machine: ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be written: no run's writer runs, or it is outside the tree");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    return 1;
}

// Return the place of `word` among the names, or `count` if it is none of them.
static unsigned int sass_name_place(const char *const *names, unsigned int count, const char *word, embed_word length)
{
    unsigned int found = count;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        found = ((EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = names[at], .cap = PLATFORM_TEXT_TO_TERMINATOR) ==
                  length) &&
                 (machine_text_order(names[at], word, (embed_word)(length)) == 0))
                    ? at
                    : found;
    }
    return found;
}

// Read one form's types column into `form`. Return 1, or 0 if a type or a mark is none the writer names.
static int sass_types_read(SassForm *form, const char *column)
{
    form->operands = 0u;
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = column, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "none",
                   .ci = EMBED_FALSE))
    {
        return 1;
    }
    const char *at = column;
    while (*at != '\0')
    {
        const embed_word length =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ",");
        // The mark is the last character if it is one, and the type is the rest.
        const embed_word mark_length = ((length != 0u) && (sass_name_place(s_mark_names, (unsigned int)SASS_MARK_COUNT,
                                                                           at + length - 1u, 1u) != SASS_MARK_COUNT))
                                           ? 1u
                                           : 0u;
        const unsigned int type =
            sass_name_place(s_type_names, (unsigned int)SASS_TYPE_COUNT, at, length - mark_length);
        const unsigned int mark =
            (mark_length == 0u) ? (unsigned int)SASS_MARK_NONE
                                : sass_name_place(s_mark_names, (unsigned int)SASS_MARK_COUNT, at + length - 1u, 1u);
        if ((type == SASS_TYPE_COUNT) || (form->operands == SASS_MACHINE_OPERANDS))
        {
            return 0;
        }
        form->type[form->operands] = type;
        form->mark[form->operands] = mark;
        form->operands += 1u;
        at += length + ((at[length] == ',') ? 1u : 0u);
    }
    return 1;
}

// Read what the part answered on the run channel into `machine`, from the .ksc of the machine file's stem at `path`.
// The answers are the soonest reads, one for each pair of a writer and a reader, and the last register a question's
// code can name. They also say how many registers past the highest named a container declares, and which operations
// come back late. A machine with no .ksc beside it contains no soonest read, every register, no count past and no late
// operation.
static void sass_answers_read(SassMachine *machine, const char *path)
{
    machine->register_last = SASS_MACHINE_UNANSWERED;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &machine->reach, .val = 0, .bytes = EMBED_SIZEOF(machine->reach));
    machine->lates = 0u;
    char ksc[1024];
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const int typed =
        (length > 4u) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = path + length - 4u,
                                     .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".khw", .ci = EMBED_FALSE));
    {
        VerbaLinea buffer_line = mmgr_line_over(ksc, EMBED_SIZEOF(ksc));
        mmgr_line_put_max(&buffer_line, path, (embed_word)((int)(typed ? (length - 4u) : length)));
        mmgr_line_put(&buffer_line, ".ksc");
        (void)mmgr_line_finish(&buffer_line);
    }
    // The .ksc as the run stores it (ksc.h).
    static KscFile s_file;
    static KscRow s_row;
    ksc_read(&s_file, ksc);
    KfileLinesWalk walk = {0};
    for (unsigned int line = 0u; line < s_file.lines; line += 1u)
    {
        char writer[SASS_MACHINE_TOKEN];
        char reader[SASS_MACHINE_TOKEN];
        if (!ksc_row_read(kfile_lines_line(&s_file, &walk, line), "run", &s_row) ||
            (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.answer, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = "answers", .ci = EMBED_FALSE)) ||
            ksc_reach_read(&s_row, &machine->reach))
        {
            continue;
        }
        // A stall and a register are each at max eight hex digits, and an unsigned int represents each.
        const unsigned int answered = (unsigned int)s_row.value;
        if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = s_row.question, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "register last", .ci = EMBED_FALSE))
        {
            machine->register_last = answered;
            continue;
        }
        if (sass_late_answer_read(machine, s_row.question, answered))
        {
            continue;
        }
        const char *question = s_row.question;
        if (!line_characters(&question, "stall ") || !line_word(&question, writer, EMBED_SIZEOF(writer)) ||
            !line_word(&question, reader, EMBED_SIZEOF(reader)))
        {
            continue;
        }
        // a pair past the bound has no row, and the assembler gives it the longest stall
        if (machine->soonests == SASS_MACHINE_SOONEST)
        {
            continue;
        }
        SassSoonest *const pair = &machine->soonest[machine->soonests];
        VerbaLinea writer_line = mmgr_line_over(pair->operation, EMBED_SIZEOF(pair->operation));
        mmgr_line_put(&writer_line, writer);
        (void)mmgr_line_finish(&writer_line);
        VerbaLinea reader_line = mmgr_line_over(pair->reader, EMBED_SIZEOF(pair->reader));
        mmgr_line_put(&reader_line, reader);
        (void)mmgr_line_finish(&reader_line);
        pair->stall = answered;
        machine->soonests += 1u;
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
}

int sass_machine_read(SassMachine *machine, const char *path)
{
    // The machine file as the run stores it (qry_member_file).
    const unsigned char *file_bytes = EMBED_NULL;
    unsigned long long file_size = 0ULL;
    if (!qry_member_file_blob(path, &file_bytes, &file_size))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  sass_machine: ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be read");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    if (!sass_machine_bytes_read(machine, file_bytes, file_size, path))
    {
        return 0;
    }
    sass_answers_read(machine, path);
    return 1;
}

int sass_machine_bytes_read(SassMachine *machine, const unsigned char *file_bytes, unsigned long long file_size,
                            const char *path)
{
    unsigned long long file_at = 0ULL;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = machine, .bytes = EMBED_SIZEOF(*machine), .val = 0);
    char line[SASS_MACHINE_TEXT + (SASS_MACHINE_TOKEN * (SASS_MACHINE_OPERANDS + 4u))];
    unsigned int version = 0u;
    int broken = 0;
    while (line_read(file_bytes, file_size, &file_at, line, EMBED_SIZEOF(line)))
    {
        line[EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "\r\n")] = '\0';
        if ((line[0] == '#') || (line[0] == '\0'))
        {
            continue;
        }
        if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "forms ", .ci = EMBED_FALSE))
        {
            version = (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = line + 6, .end = EMBED_NULL,
                                               .base = 10);
            continue;
        }
        if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "part ", .ci = EMBED_FALSE))
        {
            // A part's name is short, and the field cuts a longer one to what it fits.
            {
                VerbaLinea buffer_line = mmgr_line_over(machine->part, EMBED_SIZEOF(machine->part));
                mmgr_line_put_max(&buffer_line, line + 5, (embed_word)((int)(EMBED_SIZEOF(machine->part) - 1u)));
                (void)mmgr_line_finish(&buffer_line);
            }
            continue;
        }
        if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "form ", .ci = EMBED_FALSE))
        {
            broken = 1;
            continue;
        }
        char operation[SASS_MACHINE_TOKEN];
        char types[SASS_MACHINE_TOKEN * SASS_MACHINE_OPERANDS];
        char runs[SASS_MACHINE_RUNS * 16u];
        char relation[SASS_MACHINE_TOKEN] = "";
        char signed_read[SASS_MACHINE_TOKEN] = "";
        unsigned long long low = 0ULL;
        unsigned long long high = 0ULL;
        // The text past the runs is the instruction the probe read the form as, and it contains spaces. At forms 2
        // it is also past the relation and the signedness.
        const char *seen = line + 5;
        int read = line_word(&seen, operation, EMBED_SIZEOF(operation)) &&
                   line_word(&seen, types, EMBED_SIZEOF(types)) && line_number(&seen, 1, &low) &&
                   line_number(&seen, 1, &high) && line_word(&seen, runs, EMBED_SIZEOF(runs));
        read = read && ((version != 2u) || (line_word(&seen, relation, EMBED_SIZEOF(relation)) &&
                                            line_word(&seen, signed_read, EMBED_SIZEOF(signed_read))));
        seen +=
            EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = seen, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t");
        if (!read)
        {
            broken = 1;
            continue;
        }
        if (machine->forms == SASS_MACHINE_FORMS)
        {
            machine->refused += 1u;
            continue;
        }
        SassForm *const form = &machine->form[machine->forms];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = form, .bytes = EMBED_SIZEOF(*form), .val = 0);
        {
            VerbaLinea buffer_line = mmgr_line_over(form->operation, EMBED_SIZEOF(form->operation));
            mmgr_line_put(&buffer_line, operation);
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(form->text, EMBED_SIZEOF(form->text));
            mmgr_line_put(&buffer_line, seen);
            (void)mmgr_line_finish(&buffer_line);
        }
        form->low = low;
        form->high = high;
        if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = relation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = SASS_RUN_NO_PLACE_TEXT, .ci = EMBED_FALSE))
        {
            {
                VerbaLinea buffer_line = mmgr_line_over(form->relation, EMBED_SIZEOF(form->relation));
                mmgr_line_put(&buffer_line, relation);
                (void)mmgr_line_finish(&buffer_line);
            }
            form->signed_read = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = signed_read,
                                            .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "1", .ci = EMBED_FALSE))
                                    ? 1
                                    : 0;
        }
        broken = sass_types_read(form, types) ? broken : 1;
        broken = sass_runs_read(form, runs) ? broken : 1;
        machine->forms += 1u;
    }
    if (((version != 1u) && (version != 2u)) || broken || (machine->forms == 0u))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  sass_machine: ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " is not a machine file this reads (forms ");
            mmgr_line_decimal(output_line, version, 1u);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, machine->forms, 1u);
            mmgr_line_put(output_line, " read)");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    return 1;
}
