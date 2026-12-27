// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// transpiler_precept_value_calls.h: the part of precept_value.h that the platform and the shared headers under includes/
// use. The engine includes it too
#ifndef ENGINE_PRECEPT_VALUE_CALLS_H
#define ENGINE_PRECEPT_VALUE_CALLS_H
#include "../transpiler_precepts/transpiler_precepts_calls.h"

#ifdef __cplusplus
extern "C"
{
#endif

// the widths that a case runs at. A word is 32 bits here, as the word bank of every ruleset is
#define PRECEPT_WORD_BITS 32u
#define PRECEPT_WORD_MASK 0xffffffffu
// the max operands a case carries
#define PRECEPT_OPERANDS 8u

    // one case: the operands that the call applies a tree to, by their place
    typedef struct
    {
        unsigned int operand[PRECEPT_OPERANDS];
        unsigned int operands;
    } PreceptCase;

    // the word `leaf` is for: an operand by its place, a word of zeroes, or a word of ones
    static inline unsigned int precept_leaf(unsigned char leaf, const PreceptCase *given)
    {
        if (leaf == PRECEPT_ZERO)
        {
            return 0u;
        }
        if (leaf == PRECEPT_ONES)
        {
            return PRECEPT_WORD_MASK;
        }
        const unsigned int place = (unsigned int)(leaf - PRECEPT_ARG);
        return (place < given->operands) ? given->operand[place] : 0u;
    }

    // `precept` applied to two words. A shift takes its count from the low five bits of the right word, as every part
    // that the program asked does. The count wraps at the width, and a count of 32 answers the word with no shift
    static inline unsigned int precept_applied(unsigned char precept, unsigned int left, unsigned int right)
    {
        const unsigned int count = right & (PRECEPT_WORD_BITS - 1u);
        switch (precept)
        {
        case PRECEPT_NOP:
            return left;
        case PRECEPT_NOT:
            return (~left) & PRECEPT_WORD_MASK;
        case PRECEPT_BITAND:
            return left & right;
        case PRECEPT_BITOR:
            return left | right;
        case PRECEPT_BITXOR:
            return left ^ right;
        case PRECEPT_NAND:
            return (~(left & right)) & PRECEPT_WORD_MASK;
        case PRECEPT_NOR:
            return (~(left | right)) & PRECEPT_WORD_MASK;
        case PRECEPT_MOV:
            return left;
        case PRECEPT_SHL:
            return (count == 0u) ? left : ((left << count) & PRECEPT_WORD_MASK);
        case PRECEPT_SHR:
            return (count == 0u) ? left : (left >> count);
        case PRECEPT_ASR:
            // the sign spread by hand, since C leaves a signed right shift to the implementation
            return (count == 0u)
                       ? left
                       : (((left >> count) |
                           (((left & 0x80000000u) != 0u) ? (PRECEPT_WORD_MASK << (PRECEPT_WORD_BITS - count)) : 0u)) &
                          PRECEPT_WORD_MASK);
        case PRECEPT_ROL:
            return (count == 0u) ? left
                                 : (((left << count) | (left >> (PRECEPT_WORD_BITS - count))) & PRECEPT_WORD_MASK);
        case PRECEPT_ROR:
            return (count == 0u) ? left
                                 : (((left >> count) | (left << (PRECEPT_WORD_BITS - count))) & PRECEPT_WORD_MASK);
        case PRECEPT_ADD:
            return (left + right) & PRECEPT_WORD_MASK;
        case PRECEPT_SUB:
            return (left - right) & PRECEPT_WORD_MASK;
        case PRECEPT_MUL:
            return (left * right) & PRECEPT_WORD_MASK;
        default:
            // ERR, BRA and JCC carry no word. A tree that holds one answers nothing, and no run ever matches it
            return 0u;
        }
    }

    // The word `nodes` of `node` produce for `given`, with the root the last node, through `answered`. 1, or 0 where a
    // node names a child past the nodes before it or a precept that carries no word
    static inline int precept_value(const PreceptNode *node, unsigned int nodes, const PreceptCase *given,
                                    unsigned int *answered)
    {
        unsigned int values[PRECEPT_NODES];
        if ((nodes == 0u) || (nodes > PRECEPT_NODES))
        {
            return 0;
        }
        for (unsigned int at = 0u; at < nodes; at += 1u)
        {
            const unsigned char precept = node[at].precept;
            if ((precept == PRECEPT_ERR) || (precept == PRECEPT_BRA) || (precept == PRECEPT_JCC))
            {
                return 0;
            }
            unsigned int side[2];
            const unsigned char child[2] = {node[at].left, node[at].right};
            for (unsigned int which = 0u; which < 2u; which += 1u)
            {
                if (child[which] >= PRECEPT_ARG)
                {
                    side[which] = (child[which] == PRECEPT_NONE) ? 0u : precept_leaf(child[which], given);
                    continue;
                }
                // a child below the argument mark is a node, and a tree has every node written before its parent
                if (child[which] >= at)
                {
                    return 0;
                }
                side[which] = values[child[which]];
            }
            values[at] = precept_applied(precept, side[0], side[1]);
        }
        *answered = values[nodes - 1u];
        return 1;
    }

#ifdef __cplusplus
}
#endif

#endif
