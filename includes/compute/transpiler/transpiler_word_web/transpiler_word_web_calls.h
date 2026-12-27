// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// transpiler_word_web_calls.h: the part of word_web.h that the platform and the shared headers under includes/ use.
// The engine includes it too
#ifndef ENGINE_WORD_WEB_CALLS_H
#define ENGINE_WORD_WEB_CALLS_H
#include "../transpiler_precepts/transpiler_precepts_calls.h"
#include "embed_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

    // The word web, the layer above precepts.h. The language's alphabet web comes first, then the word web, and then
    // the coherence the clock measures.
    //
    // A word is an operation that the compiler decides in, written as the tree that it is over the alphabet. The schema
    // names them, and a ruleset gives each a line of the text of the target. Neither one tells what the operation *is*.
    // Then nothing can find whether the single instruction of a target for a word is worth it. Nothing can write a word
    // out for a target that does not have it. The tree tells both:
    //
    //  - A target with no instruction for a word gets the tree of the word, each node a precept that it has. The
    //  alphabet
    //    web also writes out any precept that it does not have. Nobody must write a thing by hand for a target twice.
    //  - The program weighs a word that the target has an instruction for against its own tree, in the clock of the
    //  part.
    //    Where the instruction beats the tree, it is a word of the language of that target. Where it does not, the
    //    target writes that word out node by node, and the .kdm records which. That reading is the coherence, and the
    //    part gives it.
    //
    // The leaves of a word are its operands by place, PRECEPT_ARG_AT(0) first. They are in the order that the form of
    // the schema takes them after the destination. The form of word_bitand is `word_bitand to left right`, which puts
    // left at place 0 and right at place 1. The destination is where the root lands, and is never a leaf.
    typedef struct
    {
        const char *name;
        unsigned char reads;
        unsigned char nodes;
        PreceptNode node[12];
    } Word;

#ifdef __cplusplus
}
#endif

#endif
