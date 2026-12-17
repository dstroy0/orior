// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lowering_primitives.h: carry chains, negation, masks, selection, bits, fields and constants (lowering.h includes the
// parts in order)
#ifndef LOWERING_PRIMITIVES_H
#define LOWERING_PRIMITIVES_H

// Each record operation's forms: the carry chains, the selects and tests, and one function an operation, from a
// field to the ladder (codegen_core.h)

#include "machine_ir.h"

// the carry chains: the add chain, the subtract chain, and the subtract chain whose top limb leaves its borrow for
// codegen_borrowed to read. The borrow chain is the first and middle of the subtract chain alone. A register of one
// limb leaves its borrow as the first limb of a longer one does. The top limb leaves it as a middle one does
CODEGEN_CORE CarryChain codegen_add_chain(void)
{
    const CarryChain chain = {OPCODE_WORD_ADD, OPCODE_WORD_ADD_FIRST, OPCODE_WORD_ADD_MIDDLE, OPCODE_WORD_ADD_LAST};
    return chain;
}

CODEGEN_CORE CarryChain codegen_subtract_chain(void)
{
    const CarryChain chain = {OPCODE_WORD_SUB, OPCODE_WORD_SUB_FIRST, OPCODE_WORD_SUB_MIDDLE, OPCODE_WORD_SUB_LAST};
    return chain;
}

CODEGEN_CORE CarryChain codegen_borrow_chain(void)
{
    const CarryChain chain = {OPCODE_WORD_SUB_FIRST, OPCODE_WORD_SUB_FIRST, OPCODE_WORD_SUB_MIDDLE,
                              OPCODE_WORD_SUB_MIDDLE};
    return chain;
}

// the lane leaves the step that the core now decides in error where the predicate `error` is true. It does so for the
// store of the record words that it did not store yet. Those are the words whose last put is in this step or a later
// one
CODEGEN_CORE void codegen_error(MachineFunction *function, MachineOperand error)
{
    function->errors = 1u;
    codegen_instr2(function, OPCODE_ERROR_IF, error, codegen_number(function->at));
}

// one chain emitted through `limbs` limbs from the lowest: each limb of `to` is left's and right's by the chain's form
// for its place in the chain
CODEGEN_CORE void codegen_chain(MachineFunction *function, CarryChain chain, const MachineOperandRange &to,
                                const MachineOperandRange &left, const MachineOperandRange &right, unsigned int limbs)
{
    for (unsigned int at = 0u; at < limbs; at += 1u)
    {
        const unsigned int form = (limbs == 1u)
                                      ? chain.alone
                                      : ((at == 0u) ? chain.first : ((at == (limbs - 1u)) ? chain.last : chain.middle));
        codegen_instr3(function, form, codegen_at(to, at), codegen_at(left, at), codegen_at(right, at));
    }
}

// to = -from modulo 2^(32 limbs), the two's complement, as zero less the register
CODEGEN_CORE void codegen_negate(MachineFunction *function, const MachineOperandRange &to,
                                 const MachineOperandRange &from, unsigned int limbs)
{
    codegen_chain(function, codegen_subtract_chain(), to, codegen_none(limbs), from, limbs);
}

// a predicate set where the borrow chain just emitted borrowed past its top limb, read from the borrow it left
CODEGEN_CORE MachineOperand codegen_borrowed(MachineFunction *function)
{
    const MachineOperand borrow = codegen_temporary(function);
    const MachineOperand borrowed = codegen_predicate(function);
    codegen_instr2(function, OPCODE_WORD_BORROW_READ, borrow, borrowed);
    return borrowed;
}

// a limb limited to its low `bits` bits where bits is under 32. The call counts bits as the interpreter counts it, in
// 32 bits, with a wrap
CODEGEN_CORE void codegen_mask(MachineFunction *function, MachineOperand limb, unsigned int bits)
{
    if (bits < 32u)
    {
        codegen_instr3(function, OPCODE_WORD_BITAND, limb, limb, codegen_immediate((1u << bits) - 1u));
    }
}

// to = chosen where `where` is true, else otherwise, limb by limb
CODEGEN_CORE void codegen_select(MachineFunction *function, const MachineOperandRange &to,
                                 const MachineOperandRange &chosen, const MachineOperandRange &otherwise,
                                 MachineOperand where, unsigned int limbs)
{
    for (unsigned int at = 0u; at < limbs; at += 1u)
    {
        codegen_instr4(function, OPCODE_WORD_SELECT, codegen_at(to, at), codegen_at(chosen, at),
                       codegen_at(otherwise, at), where);
    }
}

// a predicate set by `test`, TEST_NONZERO or TEST_ZERO, on the first `limbs` limbs or'd together
CODEGEN_CORE MachineOperand codegen_any(MachineFunction *function, const MachineOperandRange &value, unsigned int limbs,
                                        unsigned int test)
{
    const MachineOperand predicate = codegen_predicate(function);
    if (limbs == 1u)
    {
        codegen_instr2(function, test, predicate, codegen_at(value, 0u));
        return predicate;
    }
    const MachineOperand any = codegen_temporary(function);
    codegen_instr3(function, OPCODE_WORD_BITOR, any, codegen_at(value, 0u), codegen_at(value, 1u));
    for (unsigned int at = 2u; at < limbs; at += 1u)
    {
        codegen_instr3(function, OPCODE_WORD_BITOR, any, any, codegen_at(value, at));
    }
    codegen_instr2(function, test, predicate, any);
    return predicate;
}

// a predicate set where any of the first `limbs` limbs is not zero, and one where every one of them is zero
CODEGEN_CORE MachineOperand codegen_nonzero(MachineFunction *function, const MachineOperandRange &value,
                                            unsigned int limbs)
{
    return codegen_any(function, value, limbs, OPCODE_TEST_WORD_NONZERO);
}

CODEGEN_CORE MachineOperand codegen_zeroed(MachineFunction *function, const MachineOperandRange &value,
                                           unsigned int limbs)
{
    return codegen_any(function, value, limbs, OPCODE_TEST_WORD_ZERO);
}

// a predicate set where bit `bit` of the register is 1
CODEGEN_CORE MachineOperand codegen_bit(MachineFunction *function, const MachineOperandRange &value, unsigned int bit)
{
    const MachineOperand operand = codegen_temporary(function);
    const MachineOperand set = codegen_predicate(function);
    codegen_instr3(function, OPCODE_WORD_BITAND, operand, codegen_at(value, bit / 32u),
                   codegen_immediate(1u << (bit % 32u)));
    codegen_instr2(function, OPCODE_TEST_WORD_NONZERO, set, operand);
    return set;
}

// the step's sign: `value`, a register or a number, where its register is not zero, and 0 where it is
CODEGEN_CORE void codegen_signed(MachineFunction *function, const IrStep *at, MachineOperand value)
{
    const unsigned int limbs = at->step->limbs;
    const MachineOperand nonzero = codegen_nonzero(function, codegen_limbs(at->place, limbs, limbs), limbs);
    codegen_instr4(function, OPCODE_SIGN_SELECT, codegen_sign(at->place), value, codegen_number(0u), nonzero);
}

// the step's sign as -1 where `negative` is true and 1 where not, and 0 where its register is zero
CODEGEN_CORE void codegen_signed_negative(MachineFunction *function, const IrStep *at, MachineOperand negative)
{
    const MachineOperand operand = codegen_temporary(function);
    codegen_instr4(function, OPCODE_SIGN_SELECT, operand, codegen_minus_one(), codegen_number(1u), negative);
    codegen_signed(function, at, operand);
}

// word `word` of the atom of a member, loaded at its first reader, and the zero register past the limbs of the atom.
// The lane runs its steps in one straight line, which a lane in error leaves for good. Every later reader follows the
// load. A field reads its words in order: a word that the step already read is below the one past the last it read
CODEGEN_CORE MachineOperand codegen_atom(MachineFunction *function, unsigned int member, unsigned int word)
{
    const IrProgram *const program = function->program;
    if (word >= program->in_limbs[member])
    {
        return codegen_zero();
    }
    const unsigned int at = program->atom_first[member] + word;
    const MachineOperand name = codegen_register(REGCLASS_ATOM, at);
    if ((program->atom_reader[at] == function->at) && (at >= function->atom_seen))
    {
        const MachineOperand address = codegen_register(REGCLASS_MEMBER, member);
        codegen_instr2(function, OPCODE_GLOBAL_LOAD, address, codegen_number(4u * word));
        codegen_instr3(function, OPCODE_GLOBAL_LOAD_CONSTANT_WORD, name, address, codegen_number(4u * word));
    }
    function->atom_seen = (at >= function->atom_seen) ? (at + 1u) : function->atom_seen;
    return name;
}

// a field, unsigned or signed, gathered as cycle_record_field gathers it. Each limb is its two atom words
// funnel-shifted, masked to the bits that remain where fewer than 32 do. The call negates a signed field whose top bit
// is on within its bits, keeps the magnitude, and sets the sign to -1
CODEGEN_CORE void codegen_field(MachineFunction *function, const IrStep *at)
{
    const DeviceRecordStep *const step = at->step;
    const unsigned int limbs = step->limbs;
    const unsigned int bits = step->right;
    const MachineOperandRange value = codegen_limbs(at->place, limbs, limbs);
    for (unsigned int limb = 0u; limb < limbs; limb += 1u)
    {
        const unsigned int bit = step->left + (32u * limb);
        const unsigned int shift = bit % 32u;
        const MachineOperand low = codegen_atom(function, step->member, bit / 32u);
        if (shift == 0u)
        {
            codegen_instr2(function, OPCODE_WORD_COPY, codegen_at(value, limb), low);
        }
        else
        {
            const MachineOperand high = codegen_atom(function, step->member, (bit / 32u) + 1u);
            codegen_instr4(function, OPCODE_WORD_FUNNEL_RIGHT, codegen_at(value, limb), low, high,
                           codegen_number(shift));
        }
        codegen_mask(function, codegen_at(value, limb), bits - (32u * limb));
    }
    if (step->operation == ENGINE_RECORD_FIELD)
    {
        codegen_signed(function, at, codegen_number(1u));
        return;
    }
    const MachineOperand negative = codegen_bit(function, value, bits - 1u);
    const MachineOperandRange negated = codegen_temporaries(function, limbs);
    codegen_negate(function, negated, value, limbs);
    codegen_mask(function, codegen_at(negated, limbs - 1u), bits - (32u * (limbs - 1u)));
    codegen_select(function, value, negated, value, negative, limbs);
    codegen_signed_negative(function, at, negative);
}

// the two words of a constant, with every limb above them cleared, and its sign known as the program writes it
CODEGEN_CORE void codegen_constant(MachineFunction *function, const IrStep *at)
{
    const DeviceRecordStep *const step = at->step;
    for (unsigned int limb = 0u; limb < step->limbs; limb += 1u)
    {
        const unsigned int word = (limb == 0u) ? step->left : ((limb == 1u) ? step->right : 0u);
        codegen_instr2(function, OPCODE_WORD_SET, codegen_file(at->place + limb), codegen_immediate(word));
    }
    const int nonzero = (step->left != 0u) || ((step->limbs > 1u) && (step->right != 0u));
    codegen_instr2(function, OPCODE_SIGN_SET, codegen_sign(at->place), codegen_number(nonzero ? 1u : 0u));
}

// the lane's own number, its two words and every limb above them cleared; never negative
CODEGEN_CORE void codegen_own_number(MachineFunction *function, const IrStep *at)
{
    const unsigned int limbs = at->step->limbs;
    const MachineOperandRange value = codegen_limbs(at->place, limbs, limbs);
    const MachineOperand lane_number = codegen_physreg(PHYSREG_LANE_NUMBER);
    if (limbs == 1u)
    {
        codegen_instr2(function, OPCODE_WORD_FROM_WIDE, codegen_at(value, 0u), lane_number);
    }
    else
    {
        codegen_instr3(function, OPCODE_WIDE_UNPACK, codegen_at(value, 0u), codegen_at(value, 1u), lane_number);
    }
    for (unsigned int limb = 2u; limb < limbs; limb += 1u)
    {
        codegen_instr2(function, OPCODE_WORD_SET, codegen_at(value, limb), codegen_number(0u));
    }
    const MachineOperand counted = codegen_predicate(function);
    codegen_instr2(function, OPCODE_TEST_WIDE_NONZERO, counted, lane_number);
    codegen_instr4(function, OPCODE_SIGN_SELECT, codegen_sign(at->place), codegen_number(1u), codegen_number(0u),
                   counted);
}

// the magnitude, and a sign of 1 for any register not zero
CODEGEN_CORE void codegen_absolute(MachineFunction *function, const IrStep *at)
{
    const DeviceRecordStep *const step = at->step;
    const MachineOperandRange value = codegen_limbs(at->place, step->limbs, step->limbs);
    const MachineOperandRange left = codegen_limbs(at->left_place, step->left_limbs, step->limbs);
    for (unsigned int limb = 0u; limb < step->limbs; limb += 1u)
    {
        codegen_instr2(function, OPCODE_WORD_COPY, codegen_at(value, limb), codegen_at(left, limb));
    }
    codegen_instr2(function, OPCODE_SIGN_ABSOLUTE, codegen_sign(at->place), codegen_sign(at->left_place));
}

// the order of two signed registers, as cycle_record_operate takes it. Signs that differ order the registers alone.
// Signs that agree order them by their magnitudes, read from the borrow of their difference and whether it is zero,
// times the sign. The order is the sign of the step, and its low limb is 1 where the registers differ
CODEGEN_CORE void codegen_compare(MachineFunction *function, const IrStep *at)
{
    const DeviceRecordStep *const step = at->step;
    const unsigned int width = (step->left_limbs > step->right_limbs) ? step->left_limbs : step->right_limbs;
    const MachineOperandRange difference = codegen_temporaries(function, width);
    codegen_chain(function, codegen_borrow_chain(), difference, codegen_limbs(at->left_place, step->left_limbs, width),
                  codegen_limbs(at->right_place, step->right_limbs, width), width);
    const MachineOperand below = codegen_borrowed(function);
    const MachineOperand differs = codegen_nonzero(function, difference, width);
    const MachineOperand left_sign = codegen_sign(at->left_place);
    const MachineOperand right_sign = codegen_sign(at->right_place);
    const MachineOperand sign = codegen_sign(at->place);
    const MachineOperand order = codegen_temporary(function);
    codegen_instr4(function, OPCODE_SIGN_SELECT, order, codegen_minus_one(), codegen_number(1u), below);
    codegen_instr4(function, OPCODE_SIGN_SELECT, order, order, codegen_number(0u), differs);
    codegen_instr3(function, OPCODE_SIGN_MUL, order, left_sign, order);
    const MachineOperand greater = codegen_predicate(function);
    const MachineOperand apart = codegen_temporary(function);
    codegen_instr3(function, OPCODE_TEST_SIGN_GT, greater, left_sign, right_sign);
    codegen_instr4(function, OPCODE_SIGN_SELECT, apart, codegen_number(1u), codegen_minus_one(), greater);
    const MachineOperand unlike = codegen_predicate(function);
    codegen_instr3(function, OPCODE_TEST_SIGN_NE, unlike, left_sign, right_sign);
    codegen_instr4(function, OPCODE_SIGN_SELECT, sign, apart, order, unlike);
    const MachineOperandRange value = codegen_limbs(at->place, step->limbs, step->limbs);
    codegen_instr2(function, OPCODE_SIGN_ABSOLUTE, codegen_at(value, 0u), sign);
    for (unsigned int limb = 1u; limb < step->limbs; limb += 1u)
    {
        codegen_instr2(function, OPCODE_WORD_SET, codegen_at(value, limb), codegen_number(0u));
    }
}

// the sum or the difference of two signed registers, with no branch. The call takes the sum of the magnitudes, their
// difference with its borrow, and that difference negated. The signs choose among them as cycle_record_operate does.
// Signs that agree, or either one zero, add, and take the sign of the left where it has one. Signs that differ subtract
// the lesser magnitude from the greater, with the borrow to show which is greater, and take the sign of the greater
CODEGEN_CORE void codegen_sum(MachineFunction *function, const IrStep *at)
{
    const DeviceRecordStep *const step = at->step;
    const unsigned int limbs = step->limbs;
    const unsigned int width = (step->left_limbs > step->right_limbs) ? step->left_limbs : step->right_limbs;
    const unsigned int range = (width > limbs) ? width : limbs;
    const MachineOperandRange value = codegen_limbs(at->place, limbs, limbs);
    const MachineOperand left_sign = codegen_sign(at->left_place);
    codegen_chain(function, codegen_add_chain(), value, codegen_limbs(at->left_place, step->left_limbs, limbs),
                  codegen_limbs(at->right_place, step->right_limbs, limbs), limbs);
    // the difference runs over every limb either operand has, and its borrow is their order
    const MachineOperandRange difference = codegen_temporaries(function, range);
    codegen_chain(function, codegen_borrow_chain(), difference, codegen_limbs(at->left_place, step->left_limbs, range),
                  codegen_limbs(at->right_place, step->right_limbs, range), range);
    const MachineOperand below = codegen_borrowed(function);
    const MachineOperandRange negated = codegen_temporaries(function, limbs);
    codegen_negate(function, negated, difference, limbs);
    MachineOperand addend_sign = codegen_sign(at->right_place);
    if (step->operation == ENGINE_RECORD_DIFFERENCE)
    {
        const MachineOperand turned = codegen_temporary(function);
        codegen_instr2(function, OPCODE_SIGN_NEG, turned, addend_sign);
        addend_sign = turned;
    }
    const MachineOperand signs = codegen_temporary(function);
    const MachineOperand opposed = codegen_predicate(function);
    codegen_instr3(function, OPCODE_SIGN_MUL, signs, left_sign, addend_sign);
    codegen_instr2(function, OPCODE_TEST_SIGNED_WORD_NEGATIVE, opposed, signs);
    codegen_select(function, difference, negated, difference, below, limbs);
    codegen_select(function, value, difference, value, opposed, limbs);
    const MachineOperand greater = codegen_temporary(function);
    codegen_instr4(function, OPCODE_SIGN_SELECT, greater, addend_sign, left_sign, below);
    const MachineOperand leads = codegen_predicate(function);
    const MachineOperand temporary = codegen_temporary(function);
    codegen_instr3(function, OPCODE_TEST_SIGN_NE, leads, left_sign, codegen_number(0u));
    codegen_instr4(function, OPCODE_SIGN_SELECT, temporary, left_sign, addend_sign, leads);
    codegen_instr4(function, OPCODE_SIGN_SELECT, greater, greater, temporary, opposed);
    codegen_signed(function, at, greater);
}

// one schoolbook row: `value += multiplier . right` over the `limbs` of value. Each limb product is a low and high pair
// on the carry, with the carry of the row added in. The last carry of the row runs up the limbs above it. `carry` and
// `upper` are the two temporaries of the row
CODEGEN_CORE void codegen_row(MachineFunction *function, const MachineOperandRange &value, MachineOperand multiplier,
                              const MachineOperandRange &right, unsigned int limbs, MachineOperand carry,
                              MachineOperand upper)
{
    const MachineOperand zero = codegen_zero();
    const unsigned int right_limbs = right.width;
    for (unsigned int high = 0u; (high < right_limbs) && (high < limbs); high += 1u)
    {
        const MachineOperand to = codegen_at(value, high);
        codegen_instr4(function, OPCODE_WORD_MUL_LOW, to, multiplier, codegen_at(right, high), to);
        if (high == 0u)
        {
            codegen_instr3(function, OPCODE_WORD_MUL_HIGH, carry, multiplier, codegen_at(right, high));
        }
        else
        {
            codegen_instr3(function, OPCODE_WORD_MUL_HIGH, upper, multiplier, codegen_at(right, high));
            codegen_instr3(function, OPCODE_WORD_ADD_FIRST, to, to, carry);
            codegen_instr3(function, OPCODE_WORD_ADD_LAST, carry, upper, zero);
        }
    }
    if (right_limbs < limbs)
    {
        const unsigned int above = limbs - right_limbs;
        const MachineOperandRange run = codegen_slice(value, right_limbs, above);
        codegen_chain(function, codegen_add_chain(), run, run, codegen_range(carry, 1u, above), above);
    }
}

// value = left . right truncated to value's limbs, cycle_record_product's schoolbook rows unrolled
CODEGEN_CORE void codegen_multiply(MachineFunction *function, const MachineOperandRange &value,
                                   const MachineOperandRange &left, const MachineOperandRange &right)
{
    const unsigned int limbs = value.width;
    for (unsigned int limb = 0u; limb < limbs; limb += 1u)
    {
        codegen_instr2(function, OPCODE_WORD_SET, codegen_at(value, limb), codegen_number(0u));
    }
    const MachineOperand carry = codegen_temporary(function);
    const MachineOperand upper = codegen_temporary(function);
    for (unsigned int low = 0u; (low < left.width) && (low < limbs); low += 1u)
    {
        codegen_row(function, codegen_slice(value, low, limbs - low), codegen_at(left, low), right, limbs - low, carry,
                    upper);
    }
}

// the loops that a lane wrote, each named by its number: a label, and a branch back to it where `where` is true
CODEGEN_CORE MachineOperand codegen_loop_open(MachineFunction *function)
{
    const MachineOperand loop = codegen_number(function->loops);
    function->loops += 1u;
    codegen_instr1(function, OPCODE_LABEL_LOOP, loop);
    return loop;
}

CODEGEN_CORE void codegen_loop_back(MachineFunction *function, MachineOperand loop, MachineOperand where)
{
    codegen_instr2(function, OPCODE_LOOP_BACK_IF, loop, where);
}

// to = from shifted one bit toward the low end, the top limb's bit from 0; in place where to is from
CODEGEN_CORE void codegen_halve(MachineFunction *function, const MachineOperandRange &to,
                                const MachineOperandRange &from)
{
    const unsigned int limbs = to.width;
    for (unsigned int at = 0u; at < limbs; at += 1u)
    {
        const MachineOperand high = ((at + 1u) < limbs) ? codegen_at(from, at + 1u) : codegen_zero();
        codegen_instr4(function, OPCODE_WORD_FUNNEL_RIGHT, codegen_at(to, at), codegen_at(from, at), high,
                       codegen_number(1u));
    }
}

// `to = from` shifted one bit toward the high end, with the bit of the low limb from the top bit of `below`. It works
// in place where to is from, which the limbs, taken from the top down, allow
CODEGEN_CORE void codegen_double(MachineFunction *function, const MachineOperandRange &to,
                                 const MachineOperandRange &from, MachineOperand below)
{
    const unsigned int limbs = to.width;
    for (unsigned int at = limbs; at > 0u; at -= 1u)
    {
        const MachineOperand low = (at > 1u) ? codegen_at(from, at - 2u) : below;
        codegen_instr4(function, OPCODE_WORD_FUNNEL_RIGHT, codegen_at(to, at - 1u), low, codegen_at(from, at - 1u),
                       codegen_number(31u));
    }
}

#endif
