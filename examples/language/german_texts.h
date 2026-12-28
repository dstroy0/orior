// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// german_texts.h: the texts of the Deutsches Textarchiv by century, each with its author, its year and its square. The
// name of a text is its author, a title and its year, with "_" between them
#ifndef GERMAN_TEXTS_H
#define GERMAN_TEXTS_H
#include "compute/instrument/text_corpus/text_corpus.h"

// one length for every text, as a measurement over more text is steadier
#define GERMAN_LENGTH 60000u
#define GERMAN_RANKS 64u
#define GERMAN_WIDTH (GERMAN_RANKS * GERMAN_RANKS)
#define GERMAN_CENTURIES 3u
// the most texts of the three centuries together. The archive has 1452
#define GERMAN_TEXTS_MOST 2048u

typedef struct
{
    TextCorpusLanguage author;
    unsigned int year;
    unsigned int century;
    const double *web;
} GermanText;

// The folder of the corpora, the century, and the most texts to take from it. With 1 in `drawn` the texts come in the
// order that random.Random(0x51F7).shuffle of Python gives them, and else in the order of their names. `webs` has room
// for a square for each text, and `symbols` for GERMAN_LENGTH symbols of each. Either is EMBED_NULL where the caller
// does not ask for it
typedef struct
{
    const char *folder;
    unsigned int century;
    int drawn;
    unsigned int most;
    unsigned int place;
    GermanText *texts;
    double *webs;
    unsigned int *symbols;
} GermanTextsCfg;

// the name of a century, as "1600-1699"
const char *german_century(unsigned int century);

// The texts of a century that have a year and are long enough. The count of them, 0 where the archive is not there, or
// -1 where it does not read or the pool cannot meet a cell
int german_texts_read(const GermanTextsCfg *args);

#endif
