// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// language_sources.h: one language from several places, against several languages from one place.
//
// Four places give the texts, and they share nothing: not the subject, the century, the translator or the type of
// writing. They are novels, an encyclopedia, and two works in many translations. If a measurement belongs to a
// language, one language from two places is closer than two languages from one place. No threshold comes into that
#ifndef LANGUAGE_SOURCES_H
#define LANGUAGE_SOURCES_H
#include "compute/instrument/symbol_web/symbol_web.h"
#include "compute/instrument/text_corpus/text_corpus.h"
#include "platform/platform.h"

#define LANGUAGE_SOURCES 4u

// The texts of one language in one place: `count` rankings from `first`. `several` is 1 where another place has the
// language too
typedef struct
{
    const char *language;
    unsigned int source;
    unsigned int first;
    unsigned int count;
    int several;
} LanguageSourceGroup;

// The rankings of every text, and the groups in the order of the places and then of the languages. `languages` counts
// the languages that more than one place has
typedef struct
{
    SymbolRanking *rankings;
    unsigned int ranking_count;
    LanguageSourceGroup *groups;
    unsigned int group_count;
    unsigned int languages;
} LanguageSources;

// The most symbols to read from a text and the least of a text that counts, where the example has no other ones
#define LANGUAGE_SOURCES_CAP TEXT_CORPUS_CAP
#define LANGUAGE_SOURCES_LEAST 70000u

typedef struct
{
    const char *folder;
    unsigned int cap;
    unsigned int least;
    unsigned int place;
    LanguageSources *sources;
} LanguageSourcesCfg;

// The texts of the four places in the folder, ranked. Each cell stays to the end of the program for the owner at
// `place`. 1, or 0 where the folder does not read or the pool cannot meet a cell
int language_sources_read(const LanguageSourcesCfg *args);

// the name of a place
const char *language_sources_name(unsigned int source);

// A measurement of one text into `values`: 1, or 0 where the text has none
typedef int (*LanguageSourceMaker)(const SymbolRanking *ranking, const void *context, double *values);

// The mean measurement of each group into the `width` values of its row in `values`. `room` holds one row. The answer
// is 1, or 0 where a group has no measurement
int language_sources_measured(const LanguageSources *sources, LanguageSourceMaker maker, const void *context,
                              unsigned int width, double *values, double *room);

typedef struct
{
    double same_language;
    unsigned int same_language_pairs;
    double same_source;
    unsigned int same_source_pairs;
    unsigned int correct;
    unsigned int total;
} LanguageSourcesJudged;

// The two mean distances. Then, of the groups whose language more than one place has, how many are nearest to their own
// language in another place. `nearest` takes the nearest group of another place for each group, or the count of the
// groups where no other place is
LanguageSourcesJudged language_sources_judged(const LanguageSources *sources, const double *values, unsigned int width,
                                              unsigned int *nearest);

// 1 where two groups have one language
int language_sources_same(const LanguageSourceGroup *one, const LanguageSourceGroup *other);

#endif
