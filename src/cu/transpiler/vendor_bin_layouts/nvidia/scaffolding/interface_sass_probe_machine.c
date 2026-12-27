// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// interface_sass_probe_machine.c: the operands: the machine's listing, the same operation root, an operand dropped,
// changed, twinned or gained, a form turned, and a form unprinted
#include "../../../../../../includes/platform/platform.h"
#include "../sass_assemble.h"
#include "../sass_machine.h"
#include "interface_sass_probe.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the carriers that the sweep runs from, at max. Each is a form that the part ran, whose operands have a shape unlike
// those before it. The reason is that an operation that reads an address decodes as nothing from a carrier whose
// operand bits had two registers. More carriers reach more operations, and cost a batch of decodes each
#define SASS_CARRIERS 8u

static unsigned int sass_operand_changed(const SassInstructionParts *base, const char *text);
static unsigned int sass_operand_twin(const SassInstructionParts *base, const char *text, unsigned int operand);
static void sass_form_turned(const SassForm *form);
static int sass_form_unprinted(SassForm *form, const SassInstructionParts *base, const char *architecture,
                               const char *folder, unsigned int number);

// the encodings that the call decodes one form with: itself, and the 128 that are one bit from it
static unsigned long long s_low[SASS_ENCODINGS];

static unsigned long long s_high[SASS_ENCODINGS];

static char s_texts[SASS_ENCODINGS][SASS_TEXT];

void sass_machine_listing(SassMachine *machine, const SassListing *listing)
{
    for (unsigned int number = 0u; number < listing->count; number += 1u)
    {
        const SassInstruction *const instruction = &listing->instructions[number];
        SassForm *found_form = EMBED_NULL;
        // an instruction the listing gave no encoding for shows nothing about how its form encodes
        if ((instruction->low != 0ULL) || (instruction->high != 0ULL))
        {
            sass_machine_take(machine, instruction->text, instruction->low, instruction->high, &found_form);
        }
    }
}

// 1 where two operations share their name up to its first dot: IMAD.IADD, IMAD.MOV and IMAD share IMAD
static int sass_operation_root_same(const char *one, const char *other)
{
    // the two names up to their points, alike in length and in every byte
    const embed_word length =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = one, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".");
    return (EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = other, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = ".") == length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one, .other = other, .bytes = length) == 0);
}

// the immediate or predicate of `base` whose exit from the text gives `parts`, with every other operand as it was. It
// is the operand count where no one of them does. The predicate of a load leaves the text at PT under the same name,
// as the code of BPT.TRAP does at 0. An operand that leaves with the name is a bit of the operation and not of the
// operand. Examples are the carry-in of IMAD.X, which leaves with its .X, and the barrier of BAR.SYNC with BAR.SYNCALL
static unsigned int sass_operand_dropped(const SassInstructionParts *base, const SassInstructionParts *parts)
{
    const int named = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = parts->operation,
                                  .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = base->operation, .ci = EMBED_FALSE));
    for (unsigned int dropped = 0u; dropped < base->operands; dropped += 1u)
    {
        const int type =
            (base->type[dropped] == SASS_OPERAND_IMMEDIATE) || (base->type[dropped] == SASS_OPERAND_PREDICATE);
        int rest = (type && named) ? 1 : 0;
        for (unsigned int place = 0u; rest && (place < parts->operands); place += 1u)
        {
            const unsigned int was = (place < dropped) ? place : (place + 1u);
            rest = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = parts->operand[place],
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = base->operand[was], .ci = EMBED_FALSE)) &&
                   (parts->mark[place] == base->mark[was]);
        }
        if (rest != 0)
        {
            return dropped;
        }
    }
    return base->operands;
}

// The operand that `text` changed against `base`. It is the operand count where the text changed none of them, or more
// than one. The same is true where it changed the guard, or the operation past the first part of its name. The
// disassembler hides a field in two ways, and the call reads both as fields of the operand:
//
// - a value that renames the operation, as the multiplier of IMAD prints IMAD.MOV at 0, IMAD.IADD at 1 and IMAD past
//   them. The name up to its first dot, the count of operands and the type of each stay, and the value of one operand
//   moves.
// - a value that leaves an immediate or a predicate out of the text. The code of BPT.TRAP does that at 0, and the
//   predicate of a load at PT. Every other operand stays as it was.
static unsigned int sass_operand_changed(const SassInstructionParts *base, const char *text)
{
    SassInstructionParts parts;
    sass_instruction_read(text, &parts);
    if ((!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = parts.guard, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                     .other = base->guard, .ci = EMBED_FALSE)) ||
        !sass_operation_root_same(parts.operation, base->operation))
    {
        return base->operands;
    }
    if ((parts.operands + 1u) == base->operands)
    {
        return sass_operand_dropped(base, &parts);
    }
    if (parts.operands != base->operands)
    {
        return base->operands;
    }
    const int renamed = (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = parts.operation,
                                     .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = base->operation, .ci = EMBED_FALSE));
    unsigned int changed = base->operands;
    unsigned int count = 0u;
    // operands that print one field twice, as BAR.SYNC R0, R0 prints its one register. Each that moved carried the text
    // that the first did, and moved to the text that the first did
    int twins = 1;
    for (unsigned int place = 0u; place < base->operands; place += 1u)
    {
        if ((!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = parts.operand[place], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = base->operand[place], .ci = EMBED_FALSE)) ||
            (parts.mark[place] != base->mark[place]))
        {
            changed = (count == 0u) ? place : changed;
            count += 1u;
            twins =
                twins &&
                (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = base->operand[place], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = base->operand[changed], .ci = EMBED_FALSE)) &&
                (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = parts.operand[place], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = parts.operand[changed], .ci = EMBED_FALSE)) &&
                (base->type[place] == base->type[changed]);
        }
    }
    // a renamed operation carries the field only where the operand that moved is still the type it was
    if ((count != 0u) && renamed && (parts.type[changed] != base->type[changed]))
    {
        return base->operands;
    }
    return ((count == 1u) || ((count > 1u) && twins)) ? changed : base->operands;
}

// the operand of `base` past `operand` that `text` moves as it moves `operand`, with the same text before and after.
// It is the operand count where none does
static unsigned int sass_operand_twin(const SassInstructionParts *base, const char *text, unsigned int operand)
{
    SassInstructionParts parts;
    sass_instruction_read(text, &parts);
    for (unsigned int place = operand + 1u; (parts.operands == base->operands) && (place < base->operands); place += 1u)
    {
        if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = base->operand[place], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = base->operand[operand], .ci = EMBED_FALSE)) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = parts.operand[place], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = parts.operand[operand], .ci = EMBED_FALSE)) &&
            (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = parts.operand[place], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = base->operand[place], .ci = EMBED_FALSE)))
        {
            return place;
        }
    }
    return base->operands;
}

// a form's encoding and the 128 that are one bit from it, positioned into s_low and s_high
static void sass_form_turned(const SassForm *form)
{
    s_low[0] = form->low;
    s_high[0] = form->high;
    for (unsigned int bit = 0u; bit < SASS_BITS; bit += 1u)
    {
        s_low[1u + bit] = s_low[0] ^ ((bit < 64u) ? (1ULL << bit) : 0ULL);
        s_high[1u + bit] = s_high[0] ^ ((bit >= 64u) ? (1ULL << (bit - 64u)) : 0ULL);
    }
}

// 1 where `text` is `base` under another name, with one operand more at its end. The guard, and the name of the
// operation before its first dot, stay. The name past it changes. Every operand that `base` prints is still there, a
// mark aside: IMAD.X prints as ~R the register that IMAD.IADD prints as -R.
//
// Where the same operation prints one operand more, that is the operand at a value that the text leaves out. A load
// prints its predicate so, past PT. The form carries it as its own bits
static int sass_operand_gained(const SassInstructionParts *base, const char *text)
{
    SassInstructionParts parts;
    sass_instruction_read(text, &parts);
    int same_base = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = parts.guard, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .other = base->guard, .ci = EMBED_FALSE)) &&
                    sass_operation_root_same(parts.operation, base->operation) &&
                    (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = parts.operation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                 .other = base->operation, .ci = EMBED_FALSE)) &&
                    (parts.operands == (base->operands + 1u));
    for (unsigned int place = 0u; same_base && (place < base->operands); place += 1u)
    {
        same_base = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = parts.operand[place],
                                .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = base->operand[place], .ci = EMBED_FALSE));
    }
    return same_base;
}

// The operand that a form carries and does not print, with its run stored as operand `base->operands`, one past those
// that it prints. A turned bit that adds one operand at the end and keeps the rest names it. Bit 74 of IMAD.IADD does
// that, and prints IMAD.X with its carry-in predicate. The own bits of that encoding, turned over, give the run of the
// operand that it added. The form takes the first such bit and one unprinted operand. The return is 1, or 0 where the
// disassembler failed on the turned bits
static int sass_form_unprinted(SassForm *form, const SassInstructionParts *base, const char *architecture,
                               const char *folder, unsigned int number)
{
    unsigned int gained = SASS_BITS;
    for (unsigned int bit = 0u; (gained == SASS_BITS) && (bit < SASS_BITS); bit += 1u)
    {
        gained = sass_operand_gained(base, s_texts[1u + bit]) ? bit : gained;
    }
    if (gained == SASS_BITS)
    {
        return 1;
    }
    SassForm sibling = *form;
    sibling.low = s_low[1u + gained];
    sibling.high = s_high[1u + gained];
    sass_form_turned(&sibling);
    char path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, folder);
        mmgr_line_put(&buffer_line, "/form_");
        mmgr_line_decimal(&buffer_line, number, 3u);
        mmgr_line_put(&buffer_line, "_unprinted");
        (void)mmgr_line_finish(&buffer_line);
    }
    if (!sass_decode(architecture, path, s_low, s_high, SASS_ENCODINGS, s_texts))
    {
        return 0;
    }
    SassInstructionParts with;
    sass_instruction_read(s_texts[0], &with);
    const unsigned int added = base->operands;
    unsigned int first = 0u;
    int running = 0;
    for (unsigned int bit = 0u; bit <= SASS_BITS; bit += 1u)
    {
        const int changes = (bit < SASS_BITS) && (sass_operand_changed(&with, s_texts[1u + bit]) == added);
        // a run ends where the operand stops its change, and the two words never share one
        if (running && (!changes || (bit == 64u)) && (form->runs < SASS_MACHINE_RUNS))
        {
            form->run[form->runs].operand = added;
            form->run[form->runs].first = first;
            form->run[form->runs].last = bit - 1u;
            form->run[form->runs].place = SASS_RUN_NO_PLACE;
            form->run[form->runs].tied = 0u;
            form->runs += 1u;
            running = 0;
        }
        if (changes && !running)
        {
            first = bit;
            running = 1;
        }
    }
    return 1;
}

// The machine widened. It holds a form's fields, an operation named, what a widening contains, and the
// machine widened. Also its fields, the sweep's carriers, the machine swept, and two machines the same.

// the fields of one form. The call turns over each of its 128 bits and decodes it. It keeps each run of bits that
// changes one printed operand as the run of that operand. Then it keeps the run of an operand that the form carries and
// does not print. The return is 1, or 0 where the disassembler failed
static int sass_form_fields(SassForm *form, const char *architecture, const char *folder, unsigned int number)
{
    sass_form_turned(form);
    char path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, folder);
        mmgr_line_put(&buffer_line, "/form_");
        mmgr_line_decimal(&buffer_line, number, 3u);
        (void)mmgr_line_finish(&buffer_line);
    }
    if (!sass_decode(architecture, path, s_low, s_high, SASS_ENCODINGS, s_texts))
    {
        return 0;
    }
    SassInstructionParts base;
    sass_instruction_read(s_texts[0], &base);
    form->runs = 0u;
    unsigned int running = base.operands;
    unsigned int first = 0u;
    for (unsigned int bit = 0u; bit <= SASS_BITS; bit += 1u)
    {
        const unsigned int changed = (bit < SASS_BITS) ? sass_operand_changed(&base, s_texts[1u + bit]) : base.operands;
        // a run ends where the operand it changes does, and the two words never share one
        const int joined = (changed == running) && (changed != base.operands) && (bit != 64u);
        if (!joined && (running != base.operands) && (form->runs < SASS_MACHINE_RUNS))
        {
            form->run[form->runs].operand = running;
            form->run[form->runs].first = first;
            form->run[form->runs].last = bit - 1u;
            form->run[form->runs].place = SASS_RUN_NO_PLACE;
            form->run[form->runs].tied = 0u;
            form->runs += 1u;
            // an operand that prints the same field gets the same run
            const unsigned int twin = sass_operand_twin(&base, s_texts[1u + first], running);
            if ((twin != base.operands) && (form->runs < SASS_MACHINE_RUNS))
            {
                form->run[form->runs] = form->run[form->runs - 1u];
                form->run[form->runs].operand = twin;
                form->runs += 1u;
            }
        }
        if (!joined)
        {
            running = changed;
            first = bit;
        }
    }
    return sass_form_unprinted(form, &base, architecture, folder, number);
}

// 1 where the disassembler named every modifier of `operation`. It reports that it could not in three ways. It prints
// INVALID<n> or ???<n>, or it leaves the last dot with nothing after it. An encoding that the disassembler does not
// define is not a form. An assembly from it would write bits that nothing can show the part reads. The three are one
// refusal with three definitions, and a form stored under any of them is a false branch
static int sass_operation_named(const char *operation)
{
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = operation, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    return (length != 0u) && (operation[length - 1u] != '.') &&
           (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = operation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "INVALID", .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .ci = EMBED_FALSE) == EMBED_NULL) &&
           (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = operation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "???", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) == EMBED_NULL);
}

// 1 where `text` is an instruction that the machine can store a form from. The disassembler took it, and it names an
// operation that the disassembler could define whole. The assembler knows where to put each operand type that it
// prints.
//
// The name of the operation alone does not set which form this is. The key of a form is its operation and the type of
// each operand together, because those decide where the assembler puts a number. SHF.L.U32 with a register in the shift
// field and SHF.L.U32 with a number there are two forms with one name. Thus the call turns nothing away here because it
// names the operation that the turn came from. The call sass_machine_take finds the operation and the types. It turns
// away what is truly the form already in hand, such as one with its registers or control bits moved
static int sass_widened_matches(const char *text, SassInstructionParts *parts)
{
    if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "illegal",
                    .ci = EMBED_FALSE)) ||
        (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "unprinted",
                    .ci = EMBED_FALSE)))
    {
        return 0;
    }
    sass_instruction_read(text, parts);
    if (!sass_operation_named(parts->operation))
    {
        return 0;
    }
    for (unsigned int place = 0u; place < parts->operands; place += 1u)
    {
        if (parts->type[place] == SASS_OPERAND_UNKNOWN)
        {
            return 0;
        }
    }
    return 1;
}

unsigned int sass_machine_widen(SassMachine *machine, const char *architecture, const char *folder)
{
    // the forms that the listings gave, before the forms that this pass adds. The widen step starts a form from an
    // instruction that the part ran
    const unsigned int listed = machine->forms;
    unsigned int failed = 0u;
    unsigned int rounds = 0u;
    // A form one bit from a listed form is a form that the next round can start one bit from. A widen step over the
    // listings alone reaches what is one bit out and stops. A form two bits out stays out of reach, even where the bit
    // between them is a form that the part takes. The type of a field is such a field, and the lane is short of it.
    //
    // The low word picks a register, a number or a constant for the second and the third operand. On sm_86 those read
    // 0x2 for a register in both, and 0xa and 0x8 for a constant and a number in the second. They read 0x6 and 0x4 for
    // a constant and a number in the third. A register to a number is two bits either way, through the constant that
    // lies between. One round reaches the constant, and the round after it reaches the number.
    //
    // SASS_WIDEN_ROUNDS is that reach. A walk that runs to its own end does not close, and finds more and more. The set
    // of encodings that a walk can reach one bit at a time is most of what the part decodes.
    //
    // Two things are wrong with a walk over all of it. First, it does not close near the 16384 forms that a machine
    // holds: the run ends in `refused` and reports nothing. Second, a form far out carries the operand bits of a chain
    // of unrelated forms. The PLOP3.LUT reading below is such a form: it decodes, and no operation can come from it.
    // The bound is the measured field that the lane is short of. No guess sets how far is far enough
    unsigned int done = 0u;
    while ((done < machine->forms) && (rounds < SASS_WIDEN_ROUNDS))
    {
        const unsigned int reach = machine->forms;
        for (unsigned int number = done; number < reach; number += 1u)
        {
            sass_form_turned(&machine->form[number]);
            char path[1024];
            {
                VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
                mmgr_line_put(&buffer_line, folder);
                mmgr_line_put(&buffer_line, "/widen_");
                mmgr_line_decimal(&buffer_line, number, 4u);
                (void)mmgr_line_finish(&buffer_line);
            }
            if (!sass_decode(architecture, path, s_low, s_high, SASS_ENCODINGS, s_texts))
            {
                failed += 1u;
                continue;
            }
            for (unsigned int bit = 0u; bit < SASS_BITS; bit += 1u)
            {
                SassInstructionParts parts;
                SassForm *found_form = EMBED_NULL;
                const char *const text = s_texts[1u + bit];
                // what the decoder reported about this one bit, for the .ksc. It refused the encoding, took it and
                // printed no line, or named it. Every bit of every form goes through here. The call counts them, and
                // does not store them whole
                sass_class_count(
                    SASS_CHANNEL_DECODE,
                    (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .other = "illegal", .ci = EMBED_FALSE))
                        ? SASS_CLASS_ILLEGAL
                    : (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = "unprinted", .ci = EMBED_FALSE))
                        ? SASS_CLASS_NOTHING
                        : SASS_CLASS_ANSWERS);
                if (sass_widened_matches(text, &parts))
                {
                    sass_machine_take(machine, text, s_low[1u + bit], s_high[1u + bit], &found_form);
                }
            }
        }
        done = reach;
        rounds += 1u;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "interface sass widen: ");
        mmgr_line_decimal(output_line, listed, 1u);
        mmgr_line_put(output_line, " forms listed, ");
        mmgr_line_decimal(output_line, machine->forms - listed, 1u);
        mmgr_line_put(output_line, " a bit at a time from them over ");
        mmgr_line_decimal(output_line, rounds, 1u);
        mmgr_line_put(output_line, " rounds, ");
        mmgr_line_decimal(output_line, failed, 1u);
        mmgr_line_put(output_line, " forms the disassembler failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return machine->forms - listed;
}

int sass_machine_fields(SassMachine *machine, const char *architecture, const char *folder)
{
    unsigned int failed = 0u;
    for (unsigned int number = 0u; number < machine->forms; number += 1u)
    {
        failed += sass_form_fields(&machine->form[number], architecture, folder, number) ? 0u : 1u;
    }
    char path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, folder);
        mmgr_line_put(&buffer_line, "/machine");
        (void)mmgr_line_finish(&buffer_line);
    }
    // the disassembler defines the part SM86 and everything else here defines it sm_86
    {
        VerbaLinea buffer_line = mmgr_line_over(machine->part, EMBED_SIZEOF(machine->part));
        mmgr_line_put(&buffer_line, "sm_");
        mmgr_line_put(&buffer_line, architecture + 2);
        (void)mmgr_line_finish(&buffer_line);
    }
    const int written = sass_machine_write(machine, path);
    // the file read back, so that the assembler reading it elsewhere is reading what this wrote
    static SassMachine s_again;
    const int again = written && sass_machine_read(&s_again, path);
    unsigned int differed = again ? 0u : machine->forms;
    for (unsigned int number = 0u; again && (number < machine->forms); number += 1u)
    {
        const SassForm *const was = &machine->form[number];
        const SassForm *const now = &s_again.form[number];
        differed += ((number >= s_again.forms) || (was->low != now->low) || (was->high != now->high) ||
                     (was->runs != now->runs) ||
                     (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = was->text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = now->text, .ci = EMBED_FALSE)))
                        ? 1u
                        : 0u;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "interface sass machine: ");
        mmgr_line_decimal(output_line, machine->forms, 1u);
        mmgr_line_put(output_line, " forms of the ");
        mmgr_line_decimal(output_line, (unsigned int)SASS_MACHINE_FORMS, 1u);
        mmgr_line_put(output_line, " it contains, ");
        mmgr_line_decimal(output_line, failed, 1u);
        mmgr_line_put(output_line, " without fields, ");
        mmgr_line_put(output_line, written ? "written" : "not written");
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, differed, 1u);
        mmgr_line_put(output_line, " differing when read back, ");
        mmgr_line_decimal(output_line, machine->refused, 1u);
        mmgr_line_put(output_line, " forms it had no room for");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    // a machine that filled up does not have forms that nothing named. That is a truncation, not a reading
    return (written != 0) && (failed == 0u) && (differed == 0u) && (machine->refused == 0u);
}

// The carriers that the call picks from the forms in the machine. It takes the first form, then each later form whose
// operands have a new shape. A shape is the count of operands and the type of each. It sets where the bits outside the
// key sit. The return is how many the call took
static unsigned int sass_sweep_carriers(const SassMachine *machine, unsigned int *carrier)
{
    unsigned int taken = 0u;
    for (unsigned int number = 0u; (number < machine->forms) && (taken < SASS_CARRIERS); number += 1u)
    {
        const SassForm *const one = &machine->form[number];
        int seen = 0;
        for (unsigned int at = 0u; at < taken; at += 1u)
        {
            const SassForm *const already = &machine->form[carrier[at]];
            int same = (already->operands == one->operands);
            for (unsigned int place = 0u; same && (place < one->operands); place += 1u)
            {
                same = (already->type[place] == one->type[place]);
            }
            seen = seen || same;
        }
        if (!seen)
        {
            carrier[taken] = number;
            taken += 1u;
        }
    }
    return taken;
}

unsigned int sass_machine_sweep(SassMachine *machine, const char *architecture, const char *folder)
{
    const unsigned int forms_before = machine->forms;
    if (forms_before == 0u)
    {
        return 0u;
    }
    unsigned int carrier[SASS_CARRIERS];
    const unsigned int carriers = sass_sweep_carriers(machine, carrier);
    unsigned int failed = 0u;
    unsigned int named = 0u;
    for (unsigned int which = 0u; which < carriers; which += 1u)
    {
        // a carrier that the part takes, with its operation cut away. Every question below is this encoding with one
        // of the 4096 keys put back. Each bit outside the key stays as a real instruction carried it
        const unsigned long long low = machine->form[carrier[which]].low & ~SASS_OPERATION_MASK;
        const unsigned long long high = machine->form[carrier[which]].high;
        for (unsigned int first = 0u; first <= SASS_OPERATION_MASK; first += SASS_BITS)
        {
            const unsigned int count = (((unsigned long long)first + SASS_BITS) > (SASS_OPERATION_MASK + 1ULL))
                                           ? ((unsigned int)(SASS_OPERATION_MASK + 1ULL) - first)
                                           : SASS_BITS;
            for (unsigned int at = 0u; at < count; at += 1u)
            {
                s_low[at] = low | (unsigned long long)(first + at);
                s_high[at] = high;
            }
            char path[1024];
            {
                VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
                mmgr_line_put(&buffer_line, folder);
                mmgr_line_put(&buffer_line, "/sweep_");
                mmgr_line_decimal(&buffer_line, which, 1u);
                mmgr_line_put(&buffer_line, "_");
                mmgr_line_decimal(&buffer_line, first, 4u);
                (void)mmgr_line_finish(&buffer_line);
            }
            if (!sass_decode(architecture, path, s_low, s_high, count, s_texts))
            {
                failed += 1u;
                continue;
            }
            for (unsigned int at = 0u; at < count; at += 1u)
            {
                const char *const text = s_texts[at];
                sass_class_count(
                    SASS_CHANNEL_DECODE,
                    (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .other = "illegal", .ci = EMBED_FALSE))
                        ? SASS_CLASS_ILLEGAL
                    : (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = "unprinted", .ci = EMBED_FALSE))
                        ? SASS_CLASS_NOTHING
                        : SASS_CLASS_ANSWERS);
                named += ((!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                       .other = "illegal", .ci = EMBED_FALSE)) &&
                          (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                       .other = "unprinted", .ci = EMBED_FALSE)))
                             ? 1u
                             : 0u;
                SassInstructionParts parts;
                SassForm *found_form = EMBED_NULL;
                // a swept encoding came from no form, and the call reads it as it reads a widened one. The call keeps
                // each operation that the decoder names whose operands are all types that the assembler can put
                if (sass_widened_matches(text, &parts))
                {
                    sass_machine_take(machine, text, s_low[at], s_high[at], &found_form);
                }
            }
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "interface sass sweep: ");
        mmgr_line_decimal(output_line, (unsigned int)(SASS_OPERATION_MASK + 1ULL), 1u);
        mmgr_line_put(output_line, " keys put to the disassembler from each of ");
        mmgr_line_decimal(output_line, carriers, 1u);
        mmgr_line_put(output_line, " carriers, ");
        mmgr_line_decimal(output_line, named, 1u);
        mmgr_line_put(output_line, " named, ");
        mmgr_line_decimal(output_line, machine->forms - forms_before, 1u);
        mmgr_line_put(output_line, " forms it had not already, ");
        mmgr_line_decimal(output_line, failed, 1u);
        mmgr_line_put(output_line, " batches the disassembler failed, ");
        mmgr_line_decimal(output_line, machine->refused, 1u);
        mmgr_line_put(output_line, " forms past what the machine contains");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return machine->forms - forms_before;
}

int sass_machine_same(const SassMachine *machine, const char *machines)
{
    char path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, machines);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, machine->part);
        mmgr_line_put(&buffer_line, ".khw");
        (void)mmgr_line_finish(&buffer_line);
    }
    static SassMachine s_tree;
    if (!sass_machine_read(&s_tree, path))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "interface sass machine: the tree contains no ");
            mmgr_line_put(output_line, machine->part);
            mmgr_line_put(output_line, ", so this part's is the probe's alone");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }
    unsigned int differed = (s_tree.forms == machine->forms) ? 0u : 1u;
    for (unsigned int number = 0u; (number < machine->forms) && (number < s_tree.forms); number += 1u)
    {
        const SassForm *const filled = &s_tree.form[number];
        const SassForm *const found = &machine->form[number];
        differed += ((filled->low != found->low) || (filled->high != found->high) ||
                     (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = filled->text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = found->text, .ci = EMBED_FALSE)) ||
                     (filled->runs != found->runs))
                        ? 1u
                        : 0u;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "interface sass machine: the tree's ");
        mmgr_line_put(output_line, machine->part);
        mmgr_line_put(output_line, " contains ");
        mmgr_line_decimal(output_line, s_tree.forms, 1u);
        mmgr_line_put(output_line, " forms, ");
        mmgr_line_decimal(output_line, differed, 1u);
        mmgr_line_put(output_line, " of them differing from this run's");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    if (differed != 0u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the part or its toolchain has moved: copy the run's machine over ");
        mmgr_line_put(output_line, path);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (differed == 0u) ? 1 : 0;
}
