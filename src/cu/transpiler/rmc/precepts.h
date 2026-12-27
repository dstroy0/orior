// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// precepts.h: the alphabet that defines every operation
#ifndef PRECEPTS_H
#define PRECEPTS_H

#include "embed_types.h"

#include "../../../../includes/compute/transpiler/transpiler_precepts/transpiler_precepts_calls.h"

// One precept written as a tree over the others: what a target that does not have it gets instead. These rewrites are
// the difference between a web and a list. Every gate reaches every other gate. A part that answers yes to NAND alone
// can still take compiled code. A part that answers yes to XOR saves the three nodes that XOR costs from NAND.
//
// The compiler walks the web, and never assumes it. Which of these a target has is a question that the probes put to
// it. The compiler takes a rewrite only where the answer was no. The rewrites run both ways by design: NOT comes from
// NAND, and NAND from NOT. Thus what the target answered bounds the walk, and never the order here.
typedef struct
{
    unsigned char precept;
    unsigned char nodes;
    PreceptNode node[8];
} PreceptRewrite;

// What this does not yet hold is the edge of the design, and no omission: ADD, SUB and MUL over gates. An adder is a
// rank of gates for each bit, and a multiply is an adder for each bit again. Their size is the width of the register,
// where a rewrite below has a fixed count of nodes. A rewrite that counts the width is a second type of node, and its
// design is still open. Every rewrite below has a fixed arity and reads without a width
static const PreceptRewrite s_precept_web[] = {
    // NOT a = a NAND a
    {PRECEPT_NOT, 1u, {{PRECEPT_NAND, PRECEPT_LEFT, PRECEPT_LEFT}}},
    // a NAND b = NOT (a AND b)
    {PRECEPT_NAND, 2u, {{PRECEPT_BITAND, PRECEPT_LEFT, PRECEPT_RIGHT}, {PRECEPT_NOT, 0u, PRECEPT_NONE}}},
    // a NOR b = NOT (a OR b)
    {PRECEPT_NOR, 2u, {{PRECEPT_BITOR, PRECEPT_LEFT, PRECEPT_RIGHT}, {PRECEPT_NOT, 0u, PRECEPT_NONE}}},
    // a AND b = NOT (a NAND b)
    {PRECEPT_BITAND, 2u, {{PRECEPT_NAND, PRECEPT_LEFT, PRECEPT_RIGHT}, {PRECEPT_NOT, 0u, PRECEPT_NONE}}},
    // a OR b = (NOT a) NAND (NOT b)
    {PRECEPT_BITOR,
     3u,
     {{PRECEPT_NOT, PRECEPT_LEFT, PRECEPT_NONE}, {PRECEPT_NOT, PRECEPT_RIGHT, PRECEPT_NONE}, {PRECEPT_NAND, 0u, 1u}}},
    // a XOR b = (a AND NOT b) OR (NOT a AND b)
    {PRECEPT_BITXOR,
     5u,
     {{PRECEPT_NOT, PRECEPT_RIGHT, PRECEPT_NONE},
      {PRECEPT_BITAND, PRECEPT_LEFT, 0u},
      {PRECEPT_NOT, PRECEPT_LEFT, PRECEPT_NONE},
      {PRECEPT_BITAND, 2u, PRECEPT_RIGHT},
      {PRECEPT_BITOR, 1u, 3u}}},
    // MOV a = a OR a, the cheapest node that reads one word and writes it back unchanged
    {PRECEPT_MOV, 1u, {{PRECEPT_BITOR, PRECEPT_LEFT, PRECEPT_LEFT}}},
    // `a SUB b = NOT ((NOT a) ADD b)`. The plainer reading of a subtraction is a plus the complement of b plus one. The
    // one is a word that no leaf here carries. A rewrite has a word of zeroes and a word of ones. A single set bit from
    // either takes a shift by the width, the node that counts the width, and this file does not have it.
    //
    // A complement of the other side needs no constant at all. `~(~a + b)` is `-(~a + b) - 1`, with `~a` as `-a - 1`.
    // That leaves `a - b`, with the same three nodes on every width
    {PRECEPT_SUB,
     3u,
     {{PRECEPT_NOT, PRECEPT_LEFT, PRECEPT_NONE}, {PRECEPT_ADD, 0u, PRECEPT_RIGHT}, {PRECEPT_NOT, 1u, PRECEPT_NONE}}},
    // BRA to a label is a JCC whose condition never fails
    {PRECEPT_BRA, 1u, {{PRECEPT_JCC, PRECEPT_ONES, PRECEPT_LEFT}}},
};

#define PRECEPT_WEB_COUNT (EMBED_SIZEOF(s_precept_web) / EMBED_SIZEOF(s_precept_web[0]))

#endif
