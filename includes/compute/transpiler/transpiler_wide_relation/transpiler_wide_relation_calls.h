// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// transpiler_wide_relation_calls.h: the part of wide_relation.h that the platform and the shared headers under
// includes/ use. The engine includes it too
#ifndef TRANSPILER_WIDE_RELATION_CALLS_H
#define TRANSPILER_WIDE_RELATION_CALLS_H
#include "../../../file_defs/kernel_blob/kernel_blob.h"

#ifdef __cplusplus
extern "C"
{
#endif

// the name that a wide relation has in the answers and the working set, beside those of the ladder and the frame
#define WIDE_READS "wide."

// the wide relations and their names, in the order that the program reads the candidates. The first survivor is that
// of the form. The two products compute from the words. The load, the store and the parameter are relations of the
// frame in two words
#define WIDE_RELATIONS(relation_)                                                                                      \
    relation_(PRODUCT, "product") relation_(PRODUCT_ADD, "product_add") relation_(LOAD, "load")                        \
        relation_(STORE, "store") relation_(PARAMETER, "parameter")

#define WIDE_NAMED(name_, text_) WIDE_##name_,

    typedef enum
    {
        WIDE_RELATIONS(WIDE_NAMED) WIDE_RELATION_COUNT
    } WideRelation;

#undef WIDE_NAMED

#define WIDE_TEXT(name_, text_) text_,

    static const char *const s_wide_text[] = {WIDE_RELATIONS(WIDE_TEXT)};

#undef WIDE_TEXT

    // 1 where `relation` is a relation of the frame in two words: the load, the store or the parameter
    static inline int wide_frame(unsigned int relation)
    {
        return (relation == WIDE_LOAD) || (relation == WIDE_STORE) || (relation == WIDE_PARAMETER);
    }

#ifdef __cplusplus
}
#endif

#endif
