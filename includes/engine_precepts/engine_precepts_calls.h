// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// engine_precepts_calls.h: the part of precepts.h that the platform and the shared headers under includes/ use.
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

#ifdef __cplusplus
}
#endif

#endif
