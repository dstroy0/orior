// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// treebank_report.h: the treebanks of the corpora by their languages, what typology says of each, and a matrix of
// distances with its tree
#ifndef TREEBANK_REPORT_H
#define TREEBANK_REPORT_H
#include "compute/instrument/clustering/clustering.h"
#include "compute/instrument/treebank/treebank.h"
#include "platform/platform.h"

// the languages of the treebanks, in the order of their names, and the fewest words that a measurement takes
#define TREEBANK_LANGUAGES 19u
#define TREEBANK_WORDS_LEAST 5000u

// What typology says of a language: its family and what it capitalizes, how it makes a word, and its long family. The
// last two are "" where the table has none. No measurement gives any of it
typedef struct
{
    const char *language;
    const char *capitals;
    const char *morphology;
    const char *family;
} TreebankLanguage;

const TreebankLanguage *treebank_language(unsigned int language);

// The treebank of a language in `folder`. 1, 0 where the file is not there, or -1 where it does not read or the pool
// cannot meet a cell
int treebank_language_read(const char *folder, unsigned int language, unsigned int cap, unsigned int place,
                           Treebank *treebank);

// The distances of `count` items of `width` values, their tree, and the cophenetic correlation. `names` and `values`
// have one row for each. 1, or 0 where the items pass the bound of a tree or the pool cannot meet a cell
typedef struct
{
    VerbaLinea *line;
    const char *title;
    const char *const *names;
    const double *values;
    unsigned int count;
    unsigned int width;
    unsigned int place;
} TreebankTreeCfg;

int treebank_tree_put(const TreebankTreeCfg *args);

// The tree from the join `join` down, as brackets in brackets, with a name for each item
void treebank_brackets_put(VerbaLinea *line, const char *const *names, const ClusteringJoin *joins, unsigned int join);

#endif
