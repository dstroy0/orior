// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// stalls.c: the stall that an instruction needs before a later one, from the pairs that the part answered.
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "sass_assemble_internal.h"

// the numbers of RZ and PT, which hold no result
#define SASS_REGISTER_ZERO 255ULL
#define SASS_PREDICATE_TRUE 7ULL

// 1 where the registers `one` and `other` can share a word. Either one can be the low register of a pair
static int stalls_registers_share(unsigned long long one, unsigned long long other)
{
    if ((one == SASS_REGISTER_ZERO) || (other == SASS_REGISTER_ZERO))
    {
        return 0;
    }
    return ((one > other) ? (one - other) : (other - one)) <= 1ULL;
}

// the predicate number of the guard `guard`, SASS_PREDICATE_TRUE where the instruction has none
static unsigned long long stalls_guard(const char *guard)
{
    return (guard[0] == '\0') ? SASS_PREDICATE_TRUE : sass_register_value(guard + ((guard[1] == '!') ? 2u : 1u));
}

// 1 where `next` names the predicate `predicate`, as its guard or as an operand
static int stalls_predicate_named(const SassInstructionParts *next, unsigned long long predicate)
{
    if (predicate == SASS_PREDICATE_TRUE)
    {
        return 0;
    }
    int named = stalls_guard(next->guard) == predicate;
    for (unsigned int place = 0u; !named && (place < next->operands); place += 1u)
    {
        named =
            (next->type[place] == SASS_OPERAND_PREDICATE) && (sass_register_value(next->operand[place]) == predicate);
    }
    return named;
}

// 1 where `next` names the register `number`, as an operand or as the register of an address
static int stalls_register_named(const SassInstructionParts *next, unsigned long long number)
{
    int named = 0;
    for (unsigned int place = 0u; !named && (place < next->operands); place += 1u)
    {
        const char *const operand = next->operand[place];
        if (next->type[place] == SASS_OPERAND_REGISTER)
        {
            named = stalls_registers_share(number, sass_register_value(operand));
        }
        else if (next->type[place] == SASS_OPERAND_ADDRESS)
        {
            const char *const open = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = operand,
                                                .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '[');
            named = (open == EMBED_NULL) || (open[1] != 'R') ||
                    stalls_registers_share(number, sass_register_value(open + 1));
        }
        else
        {
            // an operand that the reader does not know can be any register
            named = next->type[place] == SASS_OPERAND_UNKNOWN;
        }
    }
    return named;
}

int sass_result_named(const SassInstructionParts *writer, const SassInstructionParts *next)
{
    int named = 0;
    for (unsigned int place = 0u; !named && (place < writer->operands); place += 1u)
    {
        if (writer->type[place] == SASS_OPERAND_PREDICATE)
        {
            named = stalls_predicate_named(next, sass_register_value(writer->operand[place]));
        }
        else if (place == 0u)
        {
            // the first operand is the register that the instruction writes. A uniform one can stand in a descriptor or
            // in a constant of any later instruction
            named = (writer->type[place] != SASS_OPERAND_REGISTER) ||
                    stalls_register_named(next, sass_register_value(writer->operand[place]));
        }
    }
    return named;
}

unsigned int sass_stall_floor(const SassMachine *machine, const char *operation)
{
    unsigned int soonest = SASS_STALL_MAX_LEN;
    const unsigned int schedule = sass_operation_schedule(machine, operation, &soonest);
    if (schedule != SASS_SCHEDULE_FIXED)
    {
        return SASS_STALL_MAX_LEN;
    }
    return (soonest != 0u) ? soonest : 1u;
}
