// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef SCHEDULING_H
#define SCHEDULING_H

#include "prologue_epilogue.h"

// The schedule: the body of the lane, its opening, steps and close in the order that they run, split into states of
// one clock each. Then the dispatch state, which sends a lane that errored to the first state of its error

// 1 where the form names a memory address to read, which a clocked target reads by the next state, and the memory
// writes the form makes
CODEGEN_CORE int codegen_touches_memory(unsigned int form)
{
    return (form == OPCODE_LAUNCH_LOAD) || (form == OPCODE_GLOBAL_LOAD) || (form == OPCODE_GLOBAL_LOAD_IF) ||
           (form == OPCODE_GLOBAL_ATOMIC);
}

CODEGEN_CORE unsigned int codegen_writes(unsigned int form)
{
    return ((form == OPCODE_RECORD_STORE_WORD) || (form == OPCODE_GLOBAL_ADD_ATOMIC_WORD)) ? 1u : 0u;
}

// a state begun in the schedule
CODEGEN_CORE void codegen_state_open(MachineFunction *function, Schedule *schedule)
{
    codegen_instr1(function, OPCODE_STATE_OPEN, codegen_number(schedule->state));
    schedule->chained = 0u;
    schedule->writes = 0u;
    schedule->filled = 0u;
    schedule->ending = 0u;
    schedule->left = 0u;
}

// The next state begun. Before the label of the first error, the state before goes on to it unless the lane errored in
// it. A lane that errored goes to the dispatch state. In the states of an error, the lane errored already, and the
// state before goes on to it in every case. Else the dispatch state sends the lane back to the first state of the
// error, and the lane never ends
CODEGEN_CORE void codegen_state_next(MachineFunction *function, Schedule *schedule)
{
    schedule->state += 1u;
    const unsigned int errored = (schedule->handling != 0u) ? schedule->state : SCHEDULE_STATE_DISPATCH;
    codegen_instr2(function, OPCODE_STATE_NEXT, codegen_number(schedule->state), codegen_number(errored));
    codegen_state_open(function, schedule);
}

// the schedule begun: its first state opened. The writes a state may make are at least the one write a form makes
CODEGEN_CORE void codegen_schedule_open(MachineFunction *function, Schedule *schedule, unsigned int writes,
                                        unsigned int ports)
{
    schedule->writes_max = (writes < ports) ? writes : ports;
    schedule->writes_max = (schedule->writes_max == 0u) ? 1u : schedule->writes_max;
    schedule->state = SCHEDULE_STATE_FIRST;
    schedule->max = 0u;
    schedule->over = 0u;
    schedule->dispatch_count = 0u;
    schedule->handling = 0u;
    for (unsigned int loop = 0u; loop < schedule->loop_count; loop += 1u)
    {
        schedule->loop_state[loop] = CODEGEN_UNBEGUN;
    }
    codegen_instr1(function, OPCODE_STATE_START, codegen_number(SCHEDULE_STATE_FIRST));
    codegen_state_open(function, schedule);
}

// one of the forms of the body, arranged into the schedule:
//
// - the label of an error starts a state of its own, which the dispatch state sends the lane to.
// - the label of a loop starts a state that the branch back of the loop goes back to.
// - a form that would take the state past its budget or its writes, or that follows one that ends a state, starts the
//   next state. The state before goes on to it unless the lane errored in it.
// - the test of an error and the address of a memory read end their state.
// - the branch back of a loop ends its state, and goes back or on by its predicate.
// - a return leaves the lane.
//
// A form after a return, other than the label of an error, is a lane that the pass cannot split. So is a branch back
// to a loop that did not start
CODEGEN_CORE void codegen_schedule_instr(MachineFunction *function, Schedule *schedule, const MachineInstr *item)
{
    const unsigned int form = item->form;
    if ((form == OPCODE_LABEL_ERROR_OPEN) || (form == OPCODE_LABEL_ERROR))
    {
        schedule->handling = 1u;
        schedule->state += 1u;
        codegen_state_open(function, schedule);
        if (schedule->dispatch_count < schedule->dispatch_max)
        {
            schedule->dispatch_error[schedule->dispatch_count] =
                (form == OPCODE_LABEL_ERROR_OPEN) ? codegen_minus_one() : item->arguments[0];
            schedule->dispatch_state[schedule->dispatch_count] = schedule->state;
        }
        function->broken = function->broken | ((schedule->dispatch_count < schedule->dispatch_max) ? 0u : 1u);
        schedule->dispatch_count += 1u;
        codegen_take(function, item);
        return;
    }
    if (schedule->left != 0u)
    {
        function->broken = 1u;
        return;
    }
    if (form == OPCODE_LABEL_LOOP)
    {
        if ((schedule->ending != 0u) || (schedule->filled != 0u))
        {
            codegen_state_next(function, schedule);
        }
        const unsigned int loop = item->arguments[0].number;
        if (loop < schedule->loop_count)
        {
            schedule->loop_state[loop] = schedule->state;
        }
        function->broken = function->broken | ((loop < schedule->loop_count) ? 0u : 1u);
        codegen_take(function, item);
        return;
    }
    const unsigned int cost = schedule->cost[form];
    const unsigned int writes = codegen_writes(form);
    // a cost or a count checked against its bound by subtraction, where no sum can pass 2^32
    const int full =
        (cost > (schedule->budget - schedule->chained)) || (writes > (schedule->writes_max - schedule->writes));
    if ((schedule->ending != 0u) || ((schedule->filled != 0u) && full))
    {
        codegen_state_next(function, schedule);
    }
    schedule->over += (cost > schedule->budget) ? 1u : 0u;
    codegen_take(function, item);
    // a form alone past the budget counts as over, and stays alone in its state. The sum also stays under `2^32`
    schedule->chained = (cost > (schedule->budget - schedule->chained)) ? schedule->budget : (schedule->chained + cost);
    schedule->writes += writes;
    schedule->filled = 1u;
    schedule->max = (schedule->chained > schedule->max) ? schedule->chained : schedule->max;
    schedule->ending =
        ((form == OPCODE_ERROR_IF) || (form == OPCODE_ERROR_OPEN_UNLESS) || codegen_touches_memory(form)) ? 1u : 0u;
    if (form == OPCODE_LOOP_BACK_IF)
    {
        const unsigned int loop = item->arguments[0].number;
        const unsigned int begun = (loop < schedule->loop_count) ? schedule->loop_state[loop] : CODEGEN_UNBEGUN;
        if (begun == CODEGEN_UNBEGUN)
        {
            function->broken = 1u;
            return;
        }
        schedule->state += 1u;
        codegen_instr3(function, OPCODE_STATE_LOOP, codegen_number(begun), item->arguments[1],
                       codegen_number(schedule->state));
        codegen_state_open(function, schedule);
    }
    if (form == OPCODE_RETURN)
    {
        codegen_instr0(function, OPCODE_STATE_EXIT);
        schedule->left = 1u;
    }
}

// the schedule ended: the dispatch state, which sends an errored lane to its error's first state. The states are
// schedule->state
CODEGEN_CORE void codegen_schedule_close(MachineFunction *function, const Schedule *schedule)
{
    codegen_instr1(function, OPCODE_STATE_OPEN, codegen_number(SCHEDULE_STATE_DISPATCH));
    const unsigned int recorded =
        (schedule->dispatch_count < schedule->dispatch_max) ? schedule->dispatch_count : schedule->dispatch_max;
    for (unsigned int error = 0u; error < recorded; error += 1u)
    {
        codegen_instr2(function, OPCODE_STATE_DISPATCH, schedule->dispatch_error[error],
                       codegen_number(schedule->dispatch_state[error]));
    }
}

#endif
