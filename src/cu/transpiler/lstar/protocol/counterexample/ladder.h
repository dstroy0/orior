// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef LADDER_H
#define LADDER_H

#include "../../../../../../includes/transpiler_ladder/transpiler_ladder_calls.h"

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

#define LADDER_MEASURED(name_, text_, words_, measured_) measured_,

// whether each anchor's answer is a property of the system and not of the words of its question
static const int s_ladder_measured[] = {LADDER_ANCHORS(LADDER_MEASURED)};

#undef LADDER_MEASURED

#define LADDER_WORDS_OF(name_, text_, words_, measured_) words_,

// how many words a question of each anchor carries, and the place of the answer in its tuple
static const unsigned int s_ladder_words[] = {LADDER_ANCHORS(LADDER_WORDS_OF)};

#undef LADDER_WORDS_OF

// The cases, in the order the ladder climbs. SAME is first: until something comes back, there is no channel and no
// reading of what this system reports for true. PLACES is next, and every case after it uses its count as the width.
// ADD follows, the other necessary anchor. Then the rest follow. Each comes from those two, and the ladder queries it
// all the same: a system that has it outright needs no chain.
//
// The protocol puts each case in its own right, and never in the order of this list. In this order, a part can
// answer the second case from the first. Such an answer shows nothing about whether the part supports the relation.
//
// This list writes true as a word of ones and false as a word of zeroes. That is the anchor of this compiler, and not
// a claim about a system. The ladder queries SAME because what comes back can be a one, a sign bit, or an unknown
// word. Whatever comes back is the true of that system from then on.
static const LadderQuestion s_ladder_cases[] = {
    {LADDER_SAME, {1u, 1u}, 2u, 0xffffffffu, 0u, 0},
    {LADDER_SAME, {0u, 0u}, 2u, 0xffffffffu, 0u, 0},
    {LADDER_SAME, {1u, 0u}, 2u, 0u, 0u, 0},
    {LADDER_SAME, {0u, 1u}, 2u, 0u, 0u, 0},
    {LADDER_SAME, {5u, 5u}, 2u, 0xffffffffu, 0u, 0},
    {LADDER_SAME, {5u, 7u}, 2u, 0u, 0u, 0},
    // two that differ at the end of the word where a system can read a sign. An arrangement that spreads one place
    // across the word answers them wrongly, and the cases above let it through
    {LADDER_SAME, {0x80000000u, 0u}, 2u, 0u, 0u, 0},
    {LADDER_SAME, {0xffffffffu, 0x7fffffffu}, 2u, 0u, 0u, 0},
    {LADDER_SAME, {0x80000000u, 0x80000000u}, 2u, 0xffffffffu, 0u, 0},
    // a one that moves until it goes out. The answer is the count of places, and no arrangement of gates gets it from
    // its word. Only a query measures it, and no computation gets it
    {LADDER_PLACES, {1u}, 1u, 32u, 0u, 0},
    {LADDER_ADD, {1u, 1u}, 2u, 2u, 0u, 0},
    {LADDER_ADD, {1u, 0u}, 2u, 1u, 0u, 0},
    {LADDER_ADD, {0u, 1u}, 2u, 1u, 0u, 0},
    {LADDER_ADD, {0u, 0u}, 2u, 0u, 0u, 0},
    {LADDER_ADD, {3u, 5u}, 2u, 8u, 0u, 0},
    {LADDER_ADD, {7u, 9u}, 2u, 16u, 0u, 0},
    // the two that report what this system does at the end of a word: one place past the largest, and the largest
    // added to itself
    {LADDER_ADD, {0xffffffffu, 1u}, 2u, 0u, 0u, 0},
    {LADDER_ADD, {0x7fffffffu, 1u}, 2u, 0x80000000u, 0u, 0},
    {LADDER_TAKE, {3u, 1u}, 2u, 2u, 0u, 0},
    {LADDER_TAKE, {1u, 1u}, 2u, 0u, 0u, 0},
    {LADDER_TAKE, {5u, 0u}, 2u, 5u, 0u, 0},
    {LADDER_TAKE, {9u, 7u}, 2u, 2u, 0u, 0},
    // one taken from nothing, which reports what this system does at the other end of a word
    {LADDER_TAKE, {0u, 1u}, 2u, 0xffffffffu, 0u, 0},
    {LADDER_TAKE, {0x80000000u, 1u}, 2u, 0x7fffffffu, 0u, 0},
    {LADDER_UP, {1u, 1u}, 2u, 2u, 0u, 0},
    {LADDER_UP, {1u, 2u}, 2u, 4u, 0u, 0},
    {LADDER_UP, {1u, 0u}, 2u, 1u, 0u, 0},
    {LADDER_UP, {3u, 4u}, 2u, 48u, 0u, 0},
    {LADDER_UP, {0x80000000u, 1u}, 2u, 0u, 0u, 0},
    {LADDER_DOWN, {4u, 1u}, 2u, 2u, 0u, 0},
    {LADDER_DOWN, {8u, 3u}, 2u, 1u, 0u, 0},
    {LADDER_DOWN, {5u, 0u}, 2u, 5u, 0u, 0},
    {LADDER_DOWN, {0xffffffffu, 4u}, 2u, 0x0fffffffu, 0u, 0},
    {LADDER_PRODUCT, {3u, 3u}, 2u, 9u, 0u, 0},
    {LADDER_PRODUCT, {0u, 5u}, 2u, 0u, 0u, 0},
    {LADDER_PRODUCT, {1u, 7u}, 2u, 7u, 0u, 0},
    {LADDER_PRODUCT, {6u, 7u}, 2u, 42u, 0u, 0},
    {LADDER_PRODUCT, {11u, 13u}, 2u, 143u, 0u, 0},
    // the two that report what this system does at the end of a word: a product one past the largest, and two times
    // the largest
    {LADDER_PRODUCT, {0x10000u, 0x10000u}, 2u, 0u, 0u, 0},
    {LADDER_PRODUCT, {0xffffffffu, 2u}, 2u, 0xfffffffeu, 0u, 0},
    // the orderings. Each is true and false on small words, and true or false on equal words. Each reads 0xffffffff
    // against 0 one way unsigned and the other way signed
    {LADDER_LESS, {0u, 1u}, 2u, 0xffffffffu, 0u, 0},
    {LADDER_LESS, {1u, 0u}, 2u, 0u, 0u, 0},
    {LADDER_LESS, {1u, 1u}, 2u, 0u, 0u, 0},
    {LADDER_LESS, {3u, 7u}, 2u, 0xffffffffu, 0u, 0},
    {LADDER_LESS, {0xffffffffu, 0u}, 2u, 0u, 0u, 0},
    {LADDER_AT_MAX, {1u, 1u}, 2u, 0xffffffffu, 0u, 0},
    {LADDER_AT_MAX, {0u, 1u}, 2u, 0xffffffffu, 0u, 0},
    {LADDER_AT_MAX, {2u, 1u}, 2u, 0u, 0u, 0},
    {LADDER_AT_MAX, {7u, 3u}, 2u, 0u, 0u, 0},
    {LADDER_AT_MAX, {0xffffffffu, 0u}, 2u, 0u, 0u, 0},
    {LADDER_MORE, {1u, 0u}, 2u, 0xffffffffu, 0u, 0},
    {LADDER_MORE, {0u, 1u}, 2u, 0u, 0u, 0},
    {LADDER_MORE, {1u, 1u}, 2u, 0u, 0u, 0},
    {LADDER_MORE, {7u, 3u}, 2u, 0xffffffffu, 0u, 0},
    {LADDER_MORE, {0xffffffffu, 0u}, 2u, 0xffffffffu, 0u, 0},
    {LADDER_AT_LEAST, {1u, 1u}, 2u, 0xffffffffu, 0u, 0},
    {LADDER_AT_LEAST, {1u, 0u}, 2u, 0xffffffffu, 0u, 0},
    {LADDER_AT_LEAST, {0u, 1u}, 2u, 0u, 0u, 0},
    {LADDER_AT_LEAST, {3u, 7u}, 2u, 0u, 0u, 0},
    {LADDER_AT_LEAST, {0xffffffffu, 0u}, 2u, 0xffffffffu, 0u, 0},
    // the inequality, SAME's complement
    {LADDER_APART, {1u, 0u}, 2u, 0xffffffffu, 0u, 0},
    {LADDER_APART, {1u, 1u}, 2u, 0u, 0u, 0},
    {LADDER_APART, {0u, 0u}, 2u, 0u, 0u, 0},
    {LADDER_APART, {5u, 7u}, 2u, 0xffffffffu, 0u, 0},
    {LADDER_APART, {0x80000000u, 0x80000000u}, 2u, 0u, 0u, 0},
    // the quotient and the remainder: small words, a word into a smaller one, and the high place
    {LADDER_QUOTIENT, {7u, 2u}, 2u, 3u, 0u, 0},
    {LADDER_QUOTIENT, {8u, 2u}, 2u, 4u, 0u, 0},
    {LADDER_QUOTIENT, {9u, 3u}, 2u, 3u, 0u, 0},
    {LADDER_QUOTIENT, {5u, 7u}, 2u, 0u, 0u, 0},
    {LADDER_QUOTIENT, {1u, 1u}, 2u, 1u, 0u, 0},
    {LADDER_QUOTIENT, {0xffffffffu, 2u}, 2u, 0x7fffffffu, 0u, 0},
    {LADDER_QUOTIENT, {0x80000000u, 0x80000000u}, 2u, 1u, 0u, 0},
    {LADDER_REMAINDER, {7u, 2u}, 2u, 1u, 0u, 0},
    {LADDER_REMAINDER, {9u, 3u}, 2u, 0u, 0u, 0},
    {LADDER_REMAINDER, {5u, 7u}, 2u, 5u, 0u, 0},
    {LADDER_REMAINDER, {10u, 4u}, 2u, 2u, 0u, 0},
    {LADDER_REMAINDER, {0xffffffffu, 2u}, 2u, 1u, 0u, 0},
    {LADDER_REMAINDER, {0x80000000u, 3u}, 2u, 2u, 0u, 0},
    // the three of the places: each place read in both words alike, the high place among them
    {LADDER_BOTH, {12u, 10u}, 2u, 8u, 0u, 0},
    {LADDER_BOTH, {0u, 7u}, 2u, 0u, 0u, 0},
    {LADDER_BOTH, {6u, 3u}, 2u, 2u, 0u, 0},
    {LADDER_BOTH, {0xffffffffu, 5u}, 2u, 5u, 0u, 0},
    {LADDER_BOTH, {0x80000000u, 0xffffffffu}, 2u, 0x80000000u, 0u, 0},
    {LADDER_EITHER, {12u, 10u}, 2u, 14u, 0u, 0},
    {LADDER_EITHER, {0u, 7u}, 2u, 7u, 0u, 0},
    {LADDER_EITHER, {6u, 3u}, 2u, 7u, 0u, 0},
    {LADDER_EITHER, {0u, 0u}, 2u, 0u, 0u, 0},
    {LADDER_EITHER, {0x80000000u, 1u}, 2u, 0x80000001u, 0u, 0},
    {LADDER_DIFFER, {12u, 10u}, 2u, 6u, 0u, 0},
    {LADDER_DIFFER, {5u, 5u}, 2u, 0u, 0u, 0},
    {LADDER_DIFFER, {6u, 3u}, 2u, 5u, 0u, 0},
    {LADDER_DIFFER, {0xffffffffu, 1u}, 2u, 0xfffffffeu, 0u, 0},
    {LADDER_DIFFER, {0u, 0x80000000u}, 2u, 0x80000000u, 0u, 0},
    // the anchors of one word
    {LADDER_NEGATE, {1u}, 1u, 0xffffffffu, 0u, 0},
    {LADDER_NEGATE, {0u}, 1u, 0u, 0u, 0},
    {LADDER_NEGATE, {5u}, 1u, 0xfffffffbu, 0u, 0},
    {LADDER_NEGATE, {0x80000000u}, 1u, 0x80000000u, 0u, 0},
    {LADDER_INVERT, {0u}, 1u, 0xffffffffu, 0u, 0},
    {LADDER_INVERT, {5u}, 1u, 0xfffffffau, 0u, 0},
    {LADDER_INVERT, {0xffffffffu}, 1u, 0u, 0u, 0},
    {LADDER_INVERT, {0x80000000u}, 1u, 0x7fffffffu, 0u, 0},
    {LADDER_ZERO, {0u}, 1u, 0xffffffffu, 0u, 0},
    {LADDER_ZERO, {1u}, 1u, 0u, 0u, 0},
    {LADDER_ZERO, {5u}, 1u, 0u, 0u, 0},
    {LADDER_ZERO, {0x80000000u}, 1u, 0u, 0u, 0},
    {LADDER_COPY, {5u}, 1u, 5u, 0u, 0},
    {LADDER_COPY, {0u}, 1u, 0u, 0u, 0},
    {LADDER_COPY, {0xffffffffu}, 1u, 0xffffffffu, 0u, 0},
    {LADDER_COPY, {0x80000000u}, 1u, 0x80000000u, 0u, 0},
};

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
