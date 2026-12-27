// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// machine_ir_builder.h: operands and instructions built (machine_ir.h includes the parts in order)
#ifndef MACHINE_IR_BUILDER_H
#define MACHINE_IR_BUILDER_H

#include "machine_ir_types.h"

// the arguments
CODEGEN_CORE MachineOperand codegen_register(unsigned int bank, unsigned int number)
{
    const MachineOperand argument = {OPERAND_REGISTER, bank, number};
    return argument;
}

// the value of a word written into a form, as the bank `immediate` of the ruleset writes a number. A language whose
// bare numbers are narrower than a word writes it as a word
CODEGEN_CORE MachineOperand codegen_immediate(unsigned int value)
{
    return codegen_register(REGCLASS_IMMEDIATE, value);
}

CODEGEN_CORE MachineOperand codegen_physreg(unsigned int fixed)
{
    const MachineOperand argument = {OPERAND_PHYSREG, fixed, 0u};
    return argument;
}

CODEGEN_CORE MachineOperand codegen_number(unsigned int value)
{
    const MachineOperand argument = {OPERAND_NUMBER, 0u, value};
    return argument;
}

// -1, the one negative number that a form uses, as its two's complement word
CODEGEN_CORE MachineOperand codegen_minus_one(void)
{
    const MachineOperand argument = {OPERAND_SIGNED, 0u, 0xFFFFFFFFu};
    return argument;
}

CODEGEN_CORE MachineOperand codegen_zero(void)
{
    return codegen_physreg(PHYSREG_ZERO);
}

CODEGEN_CORE MachineOperand codegen_file(unsigned int place)
{
    return codegen_register(REGCLASS_FILE, place);
}

CODEGEN_CORE MachineOperand codegen_sign(unsigned int place)
{
    return codegen_register(REGCLASS_SIGN, place);
}

// the ranges
CODEGEN_CORE MachineOperandRange codegen_range(MachineOperand first, unsigned int count, unsigned int width)
{
    const MachineOperandRange range = {first, (count < width) ? count : width, width};
    return range;
}

CODEGEN_CORE MachineOperand codegen_at(const MachineOperandRange &range, unsigned int at)
{
    MachineOperand element = range.first;
    element.number += at;
    return (at < range.count) ? element : codegen_zero();
}

// `width` of a range's elements from its element `low`
CODEGEN_CORE MachineOperandRange codegen_slice(const MachineOperandRange &range, unsigned int low, unsigned int width)
{
    const unsigned int count = (range.count > low) ? (range.count - low) : 0u;
    return codegen_range((count != 0u) ? codegen_at(range, low) : codegen_zero(), count, width);
}

// a register alone, and none at all as wide as `width`, which reads 0 throughout
CODEGEN_CORE MachineOperandRange codegen_one(MachineOperand argument)
{
    return codegen_range(argument, 1u, 1u);
}

CODEGEN_CORE MachineOperandRange codegen_none(unsigned int width)
{
    return codegen_range(codegen_zero(), 0u, width);
}

// a register's first `count` limbs at `place`, then the zero register up to `width`: a register read past its limbs
// reads 0
CODEGEN_CORE MachineOperandRange codegen_limbs(unsigned int place, unsigned int count, unsigned int width)
{
    return codegen_range(codegen_file(place), count, width);
}

// a form decided into the sink of the lane, or counted where the sink has room for none. A form that the ruleset gives
// as a construct takes its scratch as the own temporaries, 64-bit temporaries and predicates of the step. They are new
// for it, from where each bank is, and declared with them. A construct that takes scratch of another bank breaks the
// lane
CODEGEN_CORE void codegen_instr(MachineFunction *function, unsigned int form, unsigned int count, MachineOperand first,
                                MachineOperand second, MachineOperand third, MachineOperand fourth)
{
    if ((function->items != EMBED_NULL) && (function->count < function->capacity))
    {
        MachineInstr *const item = &function->items[function->count];
        item->form = form;
        item->count = count;
        item->arguments[0] = first;
        item->arguments[1] = second;
        item->arguments[2] = third;
        item->arguments[3] = fourth;
        item->scratch[0] = function->temps;
        item->scratch[1] = function->wides;
        item->scratch[2] = function->predicates;
    }
    function->count += 1ULL;
    const unsigned int *const scratch = &function->program->scratch[4u * form];
    function->temps += scratch[0];
    function->wides += scratch[1];
    function->predicates += scratch[2];
    function->broken = function->broken | scratch[3];
    function->temps_max = (function->temps > function->temps_max) ? function->temps : function->temps_max;
    function->wides_max = (function->wides > function->wides_max) ? function->wides : function->wides_max;
    function->predicates_max =
        (function->predicates > function->predicates_max) ? function->predicates : function->predicates_max;
}

CODEGEN_CORE void codegen_instr0(MachineFunction *function, unsigned int form)
{
    const MachineOperand none = codegen_zero();
    codegen_instr(function, form, 0u, none, none, none, none);
}

CODEGEN_CORE void codegen_instr1(MachineFunction *function, unsigned int form, MachineOperand first)
{
    const MachineOperand none = codegen_zero();
    codegen_instr(function, form, 1u, first, none, none, none);
}

CODEGEN_CORE void codegen_instr2(MachineFunction *function, unsigned int form, MachineOperand first,
                                 MachineOperand second)
{
    const MachineOperand none = codegen_zero();
    codegen_instr(function, form, 2u, first, second, none, none);
}

CODEGEN_CORE void codegen_instr3(MachineFunction *function, unsigned int form, MachineOperand first,
                                 MachineOperand second, MachineOperand third)
{
    codegen_instr(function, form, 3u, first, second, third, codegen_zero());
}

CODEGEN_CORE void codegen_instr4(MachineFunction *function, unsigned int form, MachineOperand first,
                                 MachineOperand second, MachineOperand third, MachineOperand fourth)
{
    codegen_instr(function, form, 4u, first, second, third, fourth);
}

// a form decided before, into the sink of the lane as it was, with its scratch where it took it
CODEGEN_CORE void codegen_take(MachineFunction *function, const MachineInstr *item)
{
    if ((function->items != EMBED_NULL) && (function->count < function->capacity))
    {
        function->items[function->count] = *item;
    }
    function->count += 1ULL;
}

// the next of a bank's registers for the step, the max any step took retained for the lane to declare
CODEGEN_CORE MachineOperand codegen_temporary(MachineFunction *function)
{
    const MachineOperand taken = codegen_register(REGCLASS_TEMPORARY, function->temps);
    function->temps += 1u;
    function->temps_max = (function->temps > function->temps_max) ? function->temps : function->temps_max;
    return taken;
}

CODEGEN_CORE MachineOperandRange codegen_temporaries(MachineFunction *function, unsigned int count)
{
    const MachineOperandRange taken =
        codegen_range(codegen_register(REGCLASS_TEMPORARY, function->temps), count, count);
    function->temps += count;
    function->temps_max = (function->temps > function->temps_max) ? function->temps : function->temps_max;
    return taken;
}

CODEGEN_CORE MachineOperand codegen_wide(MachineFunction *function)
{
    const MachineOperand taken = codegen_register(REGCLASS_WIDE, function->wides);
    function->wides += 1u;
    function->wides_max = (function->wides > function->wides_max) ? function->wides : function->wides_max;
    return taken;
}

CODEGEN_CORE MachineOperand codegen_predicate(MachineFunction *function)
{
    const MachineOperand taken = codegen_register(REGCLASS_PREDICATE, function->predicates);
    function->predicates += 1u;
    function->predicates_max =
        (function->predicates > function->predicates_max) ? function->predicates : function->predicates_max;
    return taken;
}

// 1 where the step reads its operand whole from an earlier step: a local read past its own limbs is not a register
CODEGEN_CORE int codegen_operand(const IrProgram *program, unsigned int at, unsigned int operand, unsigned int limbs)
{
    return (operand < at) && (limbs != 0u) && (limbs <= program->steps[operand].limbs);
}

// 1 where the operation reads a right register, and where it reads a left one: every one but the fields, the constant
// and the lane's number
CODEGEN_CORE int codegen_reads_right(unsigned int operation)
{
    return (operation == ENGINE_RECORD_PRODUCT) || (operation == ENGINE_RECORD_SUM) ||
           (operation == ENGINE_RECORD_DIFFERENCE) || (operation == ENGINE_RECORD_LADDER) ||
           (operation == ENGINE_RECORD_COMPARE) || (operation == ENGINE_RECORD_XOR) ||
           (operation == ENGINE_RECORD_AND) || (operation == ENGINE_RECORD_QUOTIENT) ||
           (operation == ENGINE_RECORD_REMAINDER) || (operation == ENGINE_RECORD_GCD) ||
           (operation == ENGINE_RECORD_EXACT_QUOTIENT);
}

CODEGEN_CORE int codegen_reads_left(unsigned int operation)
{
    return (operation != ENGINE_RECORD_FIELD) && (operation != ENGINE_RECORD_FIELD_SIGNED) &&
           (operation != ENGINE_RECORD_CONSTANT) && (operation != ENGINE_RECORD_LANE);
}

// 1 where a compiled program supports the step as arranged. Its operands are earlier steps, each read whole. A table
// reads the low limb of its source alone, and key_schedule leaves its left_limbs 0. Its own limbs lie inside the file.
// A field reads a member that the program has, with the top bit of a signed field inside its limbs. A step that fails
// this leaves the whole program on the interpreter
CODEGEN_CORE int codegen_step_valid(const IrProgram *program, unsigned int at)
{
    const DeviceRecordStep *const step = &program->steps[at];
    const unsigned int operation = step->operation;
    const int reads_left = codegen_reads_left(operation);
    const int reads_left_all = reads_left && (operation != ENGINE_RECORD_TABLE);
    const int field = (operation == ENGINE_RECORD_FIELD) || (operation == ENGINE_RECORD_FIELD_SIGNED);
    return (step->limbs != 0u) && !(reads_left && (step->left >= at)) &&
           !(reads_left_all && !codegen_operand(program, at, step->left, step->left_limbs)) &&
           !(codegen_reads_right(operation) && !codegen_operand(program, at, step->right, step->right_limbs)) &&
           (((unsigned long long)step->place + step->limbs) <= (unsigned long long)program->file_limbs) &&
           (!field || (step->member < program->members)) &&
           ((operation != ENGINE_RECORD_FIELD_SIGNED) ||
            ((step->right != 0u) && (((step->right - 1u) / 32u) < step->limbs)));
}

// the atom words that a field step reads, `[*low, *high)` of those of its member. They are the word of each limb, and
// the word after it where the field shifts within a word, below the limbs of the member. There are none for any other
// step, or for one that the lane does not support
CODEGEN_CORE void codegen_atom_words(const IrProgram *program, unsigned int at, unsigned int *low, unsigned int *high)
{
    const DeviceRecordStep *const step = &program->steps[at];
    const int field = (step->operation == ENGINE_RECORD_FIELD) || (step->operation == ENGINE_RECORD_FIELD_SIGNED);
    *low = 0u;
    *high = 0u;
    if (!field || !codegen_step_valid(program, at))
    {
        return;
    }
    const unsigned long long first = step->left / 32u;
    const unsigned long long end = first + step->limbs + (((step->left % 32u) != 0u) ? 1u : 0u);
    const unsigned long long limbs = program->in_limbs[step->member];
    // clipped to the member's limbs, 32-bit counts
    *low = (unsigned int)((first < limbs) ? first : limbs);
    *high = (unsigned int)((end < limbs) ? end : limbs);
}

// the record words that the put of a step writes, `[*low, *high)`. They are the words of its out_bits from
// `out_offset / 32`, and one more where the put shifts within a word. None is at or past the limbs of the record. They
// are empty for a step that puts nothing
CODEGEN_CORE void codegen_put_words(const IrProgram *program, const DeviceRecordStep *step, unsigned int *low,
                                    unsigned int *high)
{
    const unsigned int words = (step->out_bits + 31u) / 32u;
    const unsigned int first = step->out_offset / 32u;
    const unsigned long long words_end =
        (unsigned long long)first + words + (((step->out_offset % 32u) != 0u) ? 1u : 0u);
    // clipped to the record's limbs, a 32-bit count
    const unsigned int end = (unsigned int)((words_end < program->out_limbs) ? words_end : program->out_limbs);
    *low = (step->out_bits == 0u) ? 0u : ((first < end) ? first : end);
    *high = (step->out_bits == 0u) ? 0u : end;
}

// the loops that step `at` writes. The loop number that each step starts at is the moving sum of these. The gcd writes
// two, and the ladder, a division by more than one limb and a product too wide to unroll each write one
CODEGEN_CORE unsigned int codegen_loops(const IrProgram *program, unsigned int at)
{
    const DeviceRecordStep *const step = &program->steps[at];
    const unsigned int operation = step->operation;
    const int divides = (operation == ENGINE_RECORD_QUOTIENT) || (operation == ENGINE_RECORD_REMAINDER) ||
                        (operation == ENGINE_RECORD_EXACT_QUOTIENT);
    const int wide_product = (operation == ENGINE_RECORD_PRODUCT) &&
                             (((unsigned long long)step->left_limbs * step->right_limbs) > CODEGEN_PRODUCT_MAX);
    return (operation == ENGINE_RECORD_GCD)
               ? 2u
               : (((divides && (step->right_limbs > 1u)) || (operation == ENGINE_RECORD_LADDER) || wide_product) ? 1u
                                                                                                                 : 0u);
}

// the arguments of the resident, in the order of its parameters:
//
// - the size of the launch
// - by their byte offsets, its count, hot words, block, number, time to live and check-in
// - the next lane, start, thread blocks finished and check-ins of the hot words
// - the owner, command, state, offset, step, launch time, run time, check-in and check-in time of the block
// - the commands and states that it reads and writes
CODEGEN_CORE unsigned long long codegen_unit(unsigned int at)
{
    const unsigned long long values[PROGRAM_UNIT_PARAMETERS] = {EMBED_SIZEOF(CycleCompiledLaunch),
                                                                EMBED_OFFSETOF(CycleCompiledLaunch, count),
                                                                EMBED_OFFSETOF(CycleCompiledLaunch, hot),
                                                                EMBED_OFFSETOF(CycleCompiledLaunch, block),
                                                                EMBED_OFFSETOF(CycleCompiledLaunch, launch_number),
                                                                EMBED_OFFSETOF(CycleCompiledLaunch, ttl),
                                                                EMBED_OFFSETOF(CycleCompiledLaunch, checkin_every),
                                                                EMBED_OFFSETOF(CycleHot, next_lane),
                                                                EMBED_OFFSETOF(CycleHot, launch_start),
                                                                EMBED_OFFSETOF(CycleHot, finished),
                                                                EMBED_OFFSETOF(CycleHot, checkins),
                                                                EMBED_OFFSETOF(EngineProgramBlock, owner),
                                                                EMBED_OFFSETOF(EngineProgramBlock, command),
                                                                EMBED_OFFSETOF(EngineProgramBlock, state),
                                                                EMBED_OFFSETOF(EngineProgramBlock, offset),
                                                                EMBED_OFFSETOF(EngineProgramBlock, step),
                                                                EMBED_OFFSETOF(EngineProgramBlock, launch_time),
                                                                EMBED_OFFSETOF(EngineProgramBlock, exectime),
                                                                EMBED_OFFSETOF(EngineProgramBlock, checkin),
                                                                EMBED_OFFSETOF(EngineProgramBlock, checkin_time),
                                                                (unsigned long long)ENGINE_PROGRAM_RUN,
                                                                (unsigned long long)ENGINE_PROGRAM_STOP,
                                                                (unsigned long long)ENGINE_PROGRAM_DONE,
                                                                (unsigned long long)ENGINE_PROGRAM_STOPPED,
                                                                (unsigned long long)ENGINE_PROGRAM_YIELDED};
    return (at < PROGRAM_UNIT_PARAMETERS) ? values[at] : 0ULL;
}

// one register that a lane uses:
//
// - its bank, or REGCLASS_COUNT with the place of the fixed register for a fixed register
// - its number in the bank
// - the step whose own register it is, CODEGEN_NO_ITEM for a register that the lane uses throughout
// - the item that claims it, the first that names it, and the item that releases it, the last
// - the item whose scratch it is, CODEGEN_NO_ITEM where it is the scratch of no item
struct CodegenClaim
{
    unsigned int bank;
    unsigned int number;
    unsigned long long step;
    unsigned long long claimed;
    unsigned long long released;
    unsigned long long scratch_of;
};

#define CODEGEN_NO_ITEM 0xFFFFFFFFFFFFFFFFULL

// register `bank` `number` of step `step`, named by item `at`. The item claims it there where nothing named it before,
// and releases it there, however often a later item names it. `scratch_of` is the item whose scratch it is,
// CODEGEN_NO_ITEM where it is the scratch of no item. An item that names the scratch of another item sets `*collided`
// to itself the first time. The return is the count recorded, never past `capacity`
CODEGEN_CORE unsigned int codegen_claim_named(CodegenClaim *claims, unsigned int count, unsigned int capacity,
                                              unsigned int bank, unsigned int number, unsigned long long step,
                                              unsigned long long at, unsigned long long scratch_of,
                                              unsigned long long *collided)
{
    unsigned int found = count;
    for (unsigned int each = 0u; (found == count) && (each < count); each += 1u)
    {
        found = ((claims[each].bank == bank) && (claims[each].number == number) && (claims[each].step == step)) ? each
                                                                                                                : found;
    }
    if (found == count)
    {
        if (count < capacity)
        {
            const CodegenClaim claimed = {bank, number, step, at, at, scratch_of};
            claims[count] = claimed;
            count += 1u;
        }
        return count;
    }
    claims[found].released = at;
    const int another = ((claims[found].scratch_of != CODEGEN_NO_ITEM) && (claims[found].scratch_of != at)) ||
                        ((scratch_of != CODEGEN_NO_ITEM) && (claims[found].scratch_of != scratch_of));
    *collided = (another && (*collided == CODEGEN_NO_ITEM)) ? at : *collided;
    return count;
}

// Every register that `items` name. The first item that names each claims it, and the last releases it. Then each
// scratch register that an item takes, in the scratch that `scratch` arranges, four words for each form
// (ruleset_scratch), in the banks `scratch_banks`. Only that item uses it.
//
// A temporary, a 64-bit temporary and a predicate belong to the step, a new one at the note of each step. Every other
// register belongs to the lane throughout, and a fixed register goes by its place past the banks. The return is the
// count recorded, at max `capacity`. `*collided` gets the first item that names a register that another item uses as
// its scratch, CODEGEN_NO_ITEM where none does
CODEGEN_CORE unsigned int codegen_claims(const MachineInstr *items, unsigned long long item_count,
                                         const unsigned int *scratch, const unsigned int *scratch_banks,
                                         CodegenClaim *claims, unsigned int capacity, unsigned long long *collided)
{
    *collided = CODEGEN_NO_ITEM;
    unsigned int count = 0u;
    unsigned long long step = 0ULL;
    for (unsigned long long at = 0ULL; at < item_count; at += 1ULL)
    {
        const MachineInstr *const item = &items[at];
        if (item->form >= OPCODE_COUNT)
        {
            continue;
        }
        step = (item->form == OPCODE_STEP_NOTE) ? at : step;
        for (unsigned int bank_index = 0u; bank_index < 3u; bank_index += 1u)
        {
            for (unsigned int taken = 0u; taken < scratch[(4u * item->form) + bank_index]; taken += 1u)
            {
                count = codegen_claim_named(claims, count, capacity, scratch_banks[bank_index],
                                            item->scratch[bank_index] + taken, step, at, at, collided);
            }
        }
        for (unsigned int argument = 0u; (argument < item->count) && (argument < MACHINE_INSTR_OPERANDS);
             argument += 1u)
        {
            const MachineOperand given = item->arguments[argument];
            if ((given.type == OPERAND_REGISTER) && (given.which != REGCLASS_IMMEDIATE))
            {
                const int own = (given.which == REGCLASS_TEMPORARY) || (given.which == REGCLASS_WIDE) ||
                                (given.which == REGCLASS_PREDICATE);
                count = codegen_claim_named(claims, count, capacity, given.which, given.number,
                                            own ? step : CODEGEN_NO_ITEM, at, CODEGEN_NO_ITEM, collided);
            }
            else if (given.type == OPERAND_PHYSREG)
            {
                count = codegen_claim_named(claims, count, capacity, REGCLASS_COUNT + given.which, 0u, CODEGEN_NO_ITEM,
                                            at, CODEGEN_NO_ITEM, collided);
            }
        }
    }
    return count;
}

#endif
