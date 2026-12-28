// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// word_length.h: how long the words of a text are. A word is a run of symbols with a space of Unicode at each end.
//
// The measurement does not exist for a script that marks no end of a word, as those of Chinese, Japanese and Thai
#ifndef WORD_LENGTH_H
#define WORD_LENGTH_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// A longer word counts at this length. One long run of symbols then does not move the measurement
#define WORD_LENGTH_LONGEST 20u
// the shares of the lengths from 0 to the longest
#define WORD_LENGTH_SHARES (WORD_LENGTH_LONGEST + 1u)
// The fewest words that the lengths come from, where a caller has no reason for another count
#define WORD_LENGTH_WORDS_LEAST 5000u

// the mean length and its deviation, and the share of the words of each length
typedef struct
{
    double mean_and_deviation[2];
    double shares[WORD_LENGTH_SHARES];
} WordLength;

// The lengths of the words of a text. 1, or 0 where it has fewer than `least` words
int word_length_read(const unsigned int *symbols, unsigned int count, unsigned int least, WordLength *lengths);

// 1 where the script of a language marks the ends of its words
int word_length_marked(const char *language);

EMBED_END_DECLS
#endif
