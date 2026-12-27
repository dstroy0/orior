// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef PROLOGUE_EPILOGUE_H
#define PROLOGUE_EPILOGUE_H

#include "instruction_selection.h"

// The own forms of the lane, decided after every step from what the steps left in the lane. That is the max of each
// bank that any step took, whether any reads the tables, and which can leave the lane in error.
//
// The core decides each in the order that the lane writes them, because the scratch of a construct goes on from where
// each bank is. The order is the note, the opening of the lane and its declarations, then its opening and its close.
// Where the core splits the body, the schedule comes next, then the opening of the body and the end of the lane. The
// core arranges them into the text in another order (code_generator.cu)

// the program's note, which the assembly printer writes from the step count it stores and the target
CODEGEN_CORE void codegen_note(MachineFunction *function)
{
    const MachineOperand none = codegen_zero();
    codegen_instr(function, OPCODE_PROGRAM_NOTE, 6u, codegen_number(function->program->step_count), none, none, none);
}

// The `count` registers of one bank, declared by `form`. The form takes the count and declares them all. Where the
// language makes each register a variable of its own, the form takes the number of one register and declares that one
CODEGEN_CORE void codegen_declare_bank(MachineFunction *function, unsigned int form, unsigned int count)
{
    if (function->program->scalars == 0u)
    {
        codegen_instr1(function, form, codegen_number(count));
        return;
    }
    for (unsigned int number = 0u; number < count; number += 1u)
    {
        codegen_instr1(function, form, codegen_number(number));
    }
}

// the lane's registers, each bank as many as the lane takes
CODEGEN_CORE void codegen_declare(MachineFunction *function, unsigned int atoms)
{
    const IrProgram *const program = function->program;
    if (function->predicates_max != 0u)
    {
        codegen_declare_bank(function, OPCODE_DECLARE_PREDICATES, function->predicates_max);
    }
    codegen_instr0(function, OPCODE_DECLARE_FIXED_PREDICATES);
    codegen_declare_bank(function, OPCODE_DECLARE_FILE, program->file_limbs);
    codegen_declare_bank(function, OPCODE_DECLARE_SIGNS, program->file_limbs);
    codegen_declare_bank(function, OPCODE_DECLARE_OUT, program->out_limbs);
    if (atoms != 0u)
    {
        codegen_declare_bank(function, OPCODE_DECLARE_ATOMS, atoms);
    }
    codegen_declare_bank(function, OPCODE_DECLARE_TEMPORARIES, function->temps_max);
    codegen_declare_bank(function, OPCODE_DECLARE_WIDES, function->wides_max);
    codegen_instr0(function, OPCODE_DECLARE_FIXED_WORDS);
    codegen_instr0(function, OPCODE_DECLARE_FIXED_WIDES);
    codegen_declare_bank(function, OPCODE_DECLARE_MEMBERS, ENGINE_RECORD_MEMBERS_MAX);
}

// a 64-bit field of the launch read into `to` from its offset: requested, then taken. A language that clocks the lane
// reads its memory a clock after it names the address
CODEGEN_CORE void codegen_launch(MachineFunction *function, MachineOperand to, unsigned int offset)
{
    codegen_instr1(function, OPCODE_LAUNCH_LOAD, codegen_number(offset));
    codegen_instr2(function, OPCODE_LAUNCH_LOAD_WIDE, to, codegen_number(offset));
}

// the opening of the lane:
//
// - its launch and number
// - the record words that no put writes, stored as 0
// - the atom of each member, found as the interpreter finds it. A lane whose atom lies past its member goes in error
//   before any step.
// - the words that an error would leave unwritten, stored as 0
// - the tables of the program, where `tables` is 1
// - where the language holds the file in shared memory, its `places` there, and where its signs start after them
//
// `errors` is 1 for each step that can leave the lane in error
CODEGEN_CORE void codegen_open(MachineFunction *function, const unsigned int *errors, unsigned int tables,
                               unsigned int places)
{
    const IrProgram *const program = function->program;
    const MachineOperand zero = codegen_zero();
    const MachineOperand lane_number = codegen_physreg(PHYSREG_LANE_NUMBER);
    const MachineOperand record = codegen_physreg(PHYSREG_RECORD);
    const MachineOperand index = codegen_physreg(PHYSREG_INDEX);
    const MachineOperand body = codegen_physreg(PHYSREG_BODY);
    const MachineOperand bodies = codegen_physreg(PHYSREG_BODIES);
    const MachineOperand indexed = codegen_physreg(PHYSREG_INDEXED);
    const MachineOperand one = codegen_physreg(PHYSREG_ONE);
    const MachineOperand ok = codegen_physreg(PHYSREG_OK);
    // the own 32- and 64-bit temporaries of the opening, the first of each bank, which no step took yet
    const MachineOperand temporary = codegen_register(REGCLASS_TEMPORARY, 0u);
    const MachineOperand wide = codegen_register(REGCLASS_WIDE, 0u);
    // the launch's offsets are a few dozen bytes
    codegen_instr0(function, OPCODE_LAUNCH_OPEN);
    codegen_launch(function, record, (unsigned int)EMBED_OFFSETOF(CycleCompiledLaunch, out));
    codegen_instr1(function, OPCODE_CAST_GLOBAL, record);
    codegen_instr3(function, OPCODE_WIDE_MUL, wide, lane_number, codegen_immediate(4u * program->out_limbs));
    codegen_instr3(function, OPCODE_WIDE_ADD, record, record, wide);
    // a word that no put writes is 0 on every lane, in error or not, and the lane stores it before anything can give
    // an error
    for (unsigned int word = 0u; word < program->out_limbs; word += 1u)
    {
        if (program->put_last[word] == 0u)
        {
            codegen_instr2(function, OPCODE_RECORD_STORE_WORD, codegen_number(4u * word), zero);
        }
    }
    codegen_launch(function, index, (unsigned int)EMBED_OFFSETOF(CycleCompiledLaunch, index));
    codegen_instr2(function, OPCODE_TEST_WIDE_NONZERO, indexed, index);
    codegen_instr1(function, OPCODE_CAST_GLOBAL, index);
    for (unsigned int member = 0u; member < program->members; member += 1u)
    {
        const MachineOperand address = codegen_register(REGCLASS_MEMBER, member);
        // with no index, lane i reads record i of a member, or its one record where it has one
        codegen_launch(function, bodies, (unsigned int)EMBED_OFFSETOF(CycleCompiledLaunch, bodies) + (8u * member));
        codegen_instr3(function, OPCODE_TEST_WIDE_EQ, one, bodies, codegen_number(1u));
        codegen_instr4(function, OPCODE_WIDE_SELECT, body, codegen_number(0u), lane_number, one);
        codegen_instr3(function, OPCODE_WIDE_MUL, wide, lane_number, codegen_immediate(program->members));
        codegen_instr3(function, OPCODE_WIDE_ADD, wide, wide, codegen_immediate(member));
        codegen_instr3(function, OPCODE_WIDE_SHL, wide, wide, codegen_number(2u));
        codegen_instr3(function, OPCODE_WIDE_ADD, wide, index, wide);
        codegen_instr2(function, OPCODE_GLOBAL_LOAD_IF, indexed, wide);
        codegen_instr3(function, OPCODE_GLOBAL_LOAD_WORD_IF, indexed, temporary, wide);
        codegen_instr3(function, OPCODE_WIDE_FROM_WORD_IF, indexed, body, temporary);
        if (member == 0u)
        {
            codegen_instr3(function, OPCODE_TEST_WIDE_LT, ok, body, bodies);
        }
        else
        {
            codegen_instr4(function, OPCODE_TEST_WIDE_LT_AND, ok, body, bodies, ok);
        }
        codegen_instr4(function, OPCODE_WIDE_SELECT, body, body, codegen_number(0u), ok);
        codegen_launch(function, address, (unsigned int)EMBED_OFFSETOF(CycleCompiledLaunch, in) + (8u * member));
        codegen_instr1(function, OPCODE_CAST_GLOBAL, address);
        codegen_instr3(function, OPCODE_WIDE_MUL, wide, body, codegen_immediate(4u * program->in_limbs[member]));
        codegen_instr3(function, OPCODE_WIDE_ADD, address, address, wide);
    }
    codegen_instr1(function, OPCODE_ERROR_OPEN_UNLESS, ok);
    // a word whose first put is at or after a step that can leave the lane in error is 0 in the record. It stays so
    // until its last put stores it. The error stores only the words that it has in flight
    unsigned int error_first = program->step_count;
    for (unsigned int at = 0u; (at < program->step_count) && (error_first == program->step_count); at += 1u)
    {
        error_first = (errors[at] != 0u) ? at : error_first;
    }
    for (unsigned int word = 0u; word < program->out_limbs; word += 1u)
    {
        if ((program->put_last[word] != 0u) && (program->put_first[word] >= error_first))
        {
            codegen_instr2(function, OPCODE_RECORD_STORE_WORD, codegen_number(4u * word), zero);
        }
    }
    if (tables != 0u)
    {
        const MachineOperand table_address = codegen_physreg(PHYSREG_TABLES);
        codegen_launch(function, table_address, (unsigned int)EMBED_OFFSETOF(CycleCompiledLaunch, tables));
        codegen_instr1(function, OPCODE_CAST_GLOBAL, table_address);
    }
    if (places != 0u)
    {
        // a word's address is its place . threads + thread, a sign's 4 places . threads + place . threads + thread
        const MachineOperand sign_base = codegen_physreg(PHYSREG_SIGN_BASE);
        codegen_instr0(function, OPCODE_SHARED_OPEN);
        codegen_instr4(function, OPCODE_WORD_MUL_ADD, sign_base, codegen_physreg(PHYSREG_THREADS),
                       codegen_immediate(4u * places), sign_base);
        codegen_instr0(function, OPCODE_SHARED_CLOSE);
    }
}

// an errored lane counted in the launch's errors
CODEGEN_CORE void codegen_count_error(MachineFunction *function)
{
    const MachineOperand wide = codegen_register(REGCLASS_WIDE, 0u);
    codegen_launch(function, wide, (unsigned int)EMBED_OFFSETOF(CycleCompiledLaunch, error));
    codegen_instr1(function, OPCODE_CAST_GLOBAL, wide);
    codegen_instr1(function, OPCODE_GLOBAL_ATOMIC, wide);
    codegen_instr1(function, OPCODE_GLOBAL_ADD_ATOMIC_WORD, wide);
}

// the close of the lane. A lane that ran every step stored each record word as its last put wrote it, and returns. A
// lane in error leaves its record as its puts wrote it before it ended, as the interpreter does. In error at the open,
// every word that the steps write is 0. In error at a step, it stores the words that it has in flight. Their first put
// is before that step, and their last put is that step or a later one.
//
// Every other word is already in the record, written or 0
CODEGEN_CORE void codegen_close(MachineFunction *function, const unsigned int *errors)
{
    const IrProgram *const program = function->program;
    codegen_instr0(function, OPCODE_RETURN);
    codegen_instr0(function, OPCODE_LABEL_ERROR_OPEN);
    codegen_count_error(function);
    for (unsigned int word = 0u; word < program->out_limbs; word += 1u)
    {
        if (program->put_last[word] != 0u)
        {
            codegen_instr2(function, OPCODE_RECORD_STORE_WORD, codegen_number(4u * word), codegen_zero());
        }
    }
    codegen_instr0(function, OPCODE_RETURN);
    for (unsigned int at = 0u; at < program->step_count; at += 1u)
    {
        if (errors[at] == 0u)
        {
            continue;
        }
        codegen_instr1(function, OPCODE_LABEL_ERROR, codegen_number(at));
        codegen_count_error(function);
        for (unsigned int word = 0u; word < program->out_limbs; word += 1u)
        {
            // put_last is 1 past the last put's step
            if ((program->put_last[word] > at) && (program->put_first[word] < at))
            {
                codegen_instr2(function, OPCODE_RECORD_STORE_WORD, codegen_number(4u * word),
                               codegen_register(REGCLASS_OUT, word));
            }
        }
        codegen_instr0(function, OPCODE_RETURN);
    }
}

// the opening of the body: where the core splits it, the states that it split it into, declared first. Then the end of
// the lane: its close, and the program resident around it. That is the kernel or the circuit that runs the lanes of a
// launch. The assembly printer writes it from the layout of the launch (codegen_unit)
CODEGEN_CORE void codegen_body_open(MachineFunction *function, int scheduled, unsigned int states)
{
    if (scheduled != 0)
    {
        codegen_instr1(function, OPCODE_DECLARE_STATES, codegen_number(states));
    }
    codegen_instr0(function, OPCODE_LANE_BODY);
}

CODEGEN_CORE void codegen_end(MachineFunction *function)
{
    const MachineOperand none = codegen_zero();
    codegen_instr0(function, OPCODE_LANE_CLOSE);
    codegen_instr(function, OPCODE_PROGRAM_UNIT, PROGRAM_UNIT_PARAMETERS, none, none, none, none);
}

#endif
