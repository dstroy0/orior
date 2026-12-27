// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// transpiler_precepts_calls.h: the part of precepts.h that the platform and the shared headers under includes/ use.
// The engine includes it too
#ifndef ENGINE_PRECEPTS_CALLS_H
#define ENGINE_PRECEPTS_CALLS_H

#ifdef __cplusplus
extern "C"
{
#endif

// A child of a node is another node of the same tree, by its number, or a leaf. The nodes of a tree have numbers from
// 0, and its root is its last node. A child below PRECEPT_ARG reads as a node, and one at or above it as a leaf. The
// leaves are the operands that the tree got, by their place. They are also the two words that a rewrite needs and that
// no operand carries: a word of zeroes and a word of ones
#define PRECEPT_ARG 0xf0u
#define PRECEPT_ARG_AT(place_) ((unsigned char)(PRECEPT_ARG + (place_)))
#define PRECEPT_ZERO 0xfeu
#define PRECEPT_ONES 0xffu
// a node whose precept takes one child leaves the other here
#define PRECEPT_NONE 0xfdu
// the first two operands. That is the own arity of every precept, and how the alphabet web below reads
#define PRECEPT_LEFT PRECEPT_ARG_AT(0u)
#define PRECEPT_RIGHT PRECEPT_ARG_AT(1u)

    typedef struct
    {
        unsigned char precept;
        unsigned char left;
        unsigned char right;
    } PreceptNode;

// the max nodes a tree contains, the Word's own count (word_web.h)
#define PRECEPT_NODES 12u

// The alphabet. A store of operations as a binary tree of primitives makes a language as light as it can be. The
// section The precepts of src/engine_plan.md quotes the floor of universal operations whole, and what every math
// function comes from. This file is that floor, written down.
//
// Every operation that the compiler decides is a binary tree. Its leaves are operands, and its nodes are the precepts
// below. Nothing here comes apart further: each is a gate, a wire, an arithmetic node or a branch. A target that does
// not have one of these cannot take compiled code at all. Each thing above this file, such as a divide, a comparison or
// a carry chain, is a tree over these and carries no new primitive.
//
// The ruleset of a target tells which subtrees it has a single instruction for, and the clock shows which of those are
// worth it. The alphabet itself belongs to us and to no target. It is the irreducible set, and the program never asks a
// part whether it agrees with it.
//
// The arity is how many children a node takes. No precept takes three, and the tree is binary for that reason.
#define PRECEPTS(precept_)                                                                                             \
    /* the two that the metalanguage needs before any gate: nothing to do, and a thing that it cannot do */            \
    precept_(NOP, "nop", 0u) precept_(                                                                                 \
        ERR, "err",                                                                                                    \
        0u) /* the gates. NAND and NOR are each a tree over NOT and BITAND or BITOR. They are precepts all the same,   \
               because a part that builds from them builds all from them, and two nodes each would hide that */        \
        precept_(NOT, "not", 1u) precept_(BITAND, "bitand", 2u) precept_(BITOR, "bitor", 2u)                           \
            precept_(BITXOR, "bitxor", 2u) precept_(NAND, "nand", 2u) precept_(                                        \
                NOR, "nor", 2u) /* the wires: a copy, and the four ways to move a word along itself. ASR carries the   \
                                   sign in, and ROL and ROR carry the bit that left back in at the other end */        \
        precept_(MOV, "mov", 1u) precept_(SHL, "shl", 2u) precept_(SHR, "shr", 2u) precept_(ASR, "asr", 2u)            \
            precept_(ROL, "rol", 2u) precept_(                                                                         \
                ROR, "ror", 2u) /* the arithmetic nodes. A subtract is an add of the negation. It is a precept all the \
                                   same, because a compare is a subtract that discards its difference, and every part  \
                                   has one. A multiply is an adder for each bit again, a tree whose count of nodes is  \
                                   the width of the register. It is a precept because every part has one, and a        \
                                   rewrite over gates counts the width */                                              \
        precept_(ADD, "add", 2u) precept_(SUB, "sub", 2u)                                                              \
            precept_(MUL, "mul", 2u) /* the two branches, and no others. Each reason for a branch in a lane is a tree  \
                                        over these two, and not a precept of its own. An error, the top of a loop and  \
                                        the next state are such reasons */                                             \
        precept_(BRA, "bra", 1u) precept_(JCC, "jcc", 2u)

#define PRECEPT_NAMED(name_, text_, arity_) PRECEPT_##name_,

    enum Precept
    {
        PRECEPTS(PRECEPT_NAMED) PRECEPT_COUNT
    };

#ifdef __cplusplus
}
#endif

#endif
