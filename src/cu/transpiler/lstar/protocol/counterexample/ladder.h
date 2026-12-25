// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef LADDER_H
#define LADDER_H

#include "../../../../../../includes/compute/transpiler/transpiler_ladder/transpiler_ladder_calls.h"

// What the compiler knows before it meets a system: relations.
//
// A relation is a tuple of words and the word that goes with them, as 1,1 -> 2. That relation is not an addition,
// because addition is a writing and this file contains none. Every system that computes agrees about 1,1 -> 2. The
// compiler can assume nothing else about a system that nobody met. Arithmetic is the shared ground, and the writing
// that reaches it is the part that differs. The work of the compiler is to find that writing.
//
// The names below are coherence anchors, and only labels. They let the compiler report the relations that it
// found a writing for, and compose them into larger ones. The compiler never gives a target a name, and never queries a
// target about a name.
//
// Two anchors are necessary. A system that supports SAME and ADD can get the rest from them. TAKE is ADD over a
// complement, PRODUCT is UP and ADD stacked, and the gates reach one another through rewrites. The compiler cannot
// address a system that supports neither.

#undef LADDER_NAMED

// the words of a sweep, from a generator in this file. The same words come back on every run, and two runs of the
// builder give the same chains
static inline unsigned int ladder_swept(unsigned int *state)
{
    *state ^= *state << 13;
    *state ^= *state >> 17;
    *state ^= *state << 5;
    return *state;
}

#endif
