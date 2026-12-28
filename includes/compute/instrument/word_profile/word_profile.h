// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// word_profile.h: how often each text uses each word of one shared vocabulary.
//
// The vocabulary is the most common words of every text together. The words of each text alone would ask another
// question, and an easier one. A word is a run of the letters a to z and of the apostrophe, with no regard to case
#ifndef WORD_PROFILE_H
#define WORD_PROFILE_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// the fewest words that a profile comes from
#define WORD_PROFILE_WORDS_LEAST 5000u

typedef struct
{
    const unsigned int *symbols;
    unsigned int count;
} WordProfileText;

// The texts, and the count of the words of the vocabulary. `profiles` takes `vocabulary` shares for each text, each in
// the words of that text. The most common word comes first, and two as common in the order of the texts. `words` takes
// the count of the words of each text
typedef struct
{
    const WordProfileText *texts;
    unsigned int text_count;
    unsigned int vocabulary;
    double *profiles;
    unsigned int *words;
    unsigned int place;
} WordProfileCfg;

// 1, or 0 where the pool cannot meet a cell. A place of the vocabulary past the words of the texts is 0 in each profile
int word_profile_made(const WordProfileCfg *args);

EMBED_END_DECLS
#endif
