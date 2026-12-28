// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// treebank.h: the words of a treebank in the CoNLL-U format, each with the reading that its sentence gave it.
//
// Every other text here has characters alone. A treebank says what each word was, and so the readings of one form are a
// count and no estimate. It records the reading of a word where the word stood, and not every reading that the word can
// have. A longer treebank then finds more, and two of unlike size do not compare. `cap` cuts each to one size.
//
// A number names each distinct form and each distinct reading. The numbers have no order of their own
#ifndef TREEBANK_H
#define TREEBANK_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// the words that every treebank of a comparison goes down to
#define TREEBANK_CAP 60000u

// The words in the order of the file. `folded` and `written` are the form in lower case and as it stands, and one
// number is one form in both. A reading is the lemma in lower case, the part of speech and the features. `kinds` gives
// the part of speech of each reading. The words of a sentence run from its start to the start of the next, and one
// start more ends the last. Each array is a cell of the owner at `place`, which treebank_released gives back
typedef struct
{
    unsigned int *folded;
    unsigned int *written;
    unsigned int *readings;
    unsigned int word_count;
    unsigned int *starts;
    unsigned int sentence_count;
    unsigned int form_count;
    unsigned int *kinds;
    unsigned int reading_count;
    unsigned int kind_count;
    unsigned int place;
} Treebank;

// The file, and the most words to take from it in whole sentences, or 0 for all. The first word of a sentence is where
// the use of capitals differs, and a cut inside a sentence would make another first word
typedef struct
{
    const char *path;
    unsigned int cap;
    unsigned int place;
    Treebank *treebank;
} TreebankCfg;

// The treebank of a file of UTF-8. A line of a word with several parts, or of a word that is not in the text, takes no
// place. 1, or 0 where the file does not read or the pool cannot meet a cell. At 0 the treebank holds no cell
int treebank_read(const TreebankCfg *args);
void treebank_released(Treebank *treebank);

// How many distinct values each key has, over `count` pairs of a key below `key_count` and a value. `distinct` takes
// one count for each key, 0 where no pair has it. 1, or 0 where the pool cannot meet a cell
typedef struct
{
    const unsigned int *keys;
    const unsigned int *values;
    unsigned int count;
    unsigned int key_count;
    unsigned int *distinct;
    unsigned int place;
} TreebankDistinctCfg;

int treebank_distinct(const TreebankDistinctCfg *args);

EMBED_END_DECLS
#endif
