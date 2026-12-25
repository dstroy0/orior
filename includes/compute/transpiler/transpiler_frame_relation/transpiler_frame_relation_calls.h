// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// transpiler_frame_relation_calls.h: the part of frame_relation.h that the platform and the shared headers under
// includes/ use. The engine includes it too
#ifndef TRANSPILER_FRAME_RELATION_CALLS_H
#define TRANSPILER_FRAME_RELATION_CALLS_H
#include "../../../file_defs/kernel_blob/kernel_blob.h"

#ifdef __cplusplus
extern "C"
{
#endif

// the name that a frame relation has in the answers and the working set, beside those of the ladder
#define FRAME_READS "frame."

// The frame relations and their names, in the order that the program reads the candidates. The first survivor is
// that of the form. The branch is last. The frame round does not ask it, and the branch pass answers it (khw_learn.c)
#define FRAME_RELATIONS(relation_)                                                                                     \
    relation_(LANE, "lane") relation_(BLOCK, "block") relation_(LOAD, "load") relation_(STORE, "store")                \
        relation_(EXIT, "exit") relation_(NUMBER, "number") relation_(DIM, "dim") relation_(PARAMETER, "parameter")    \
            relation_(BRANCH, "branch")

#define FRAME_NAMED(name_, text_) FRAME_##name_,

    typedef enum
    {
        FRAME_RELATIONS(FRAME_NAMED) FRAME_RELATION_COUNT
    } FrameRelation;

#undef FRAME_NAMED

// the count of the relations that the frame round asks: every relation before the branch
#define FRAME_ROUND_RELATIONS ((unsigned int)FRAME_BRANCH)

#define FRAME_TEXT(name_, text_) text_,

    static const char *const s_frame_text[] = {FRAME_RELATIONS(FRAME_TEXT)};

#undef FRAME_TEXT

#ifdef __cplusplus
}
#endif

#endif
