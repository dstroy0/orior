// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// language_family.h: the relations of languages as philology states them, and a measurement scored against them.
//
// No measurement here gives the relations, and none can change them. A family tree is a reconstruction from cognates
// and from the correspondence of sounds. Agreement with it is agreement with scholars, and not with a fact.
//
// Dravidian has a graded order. Tamil and Malayalam are the nearest, as they split near the ninth century. Kannada
// comes next to that pair, and Telugu is the furthest. Hindi, Bengali and Marathi are Indo-Aryan languages of one
// subcontinent, in related scripts. They must fall outside, or the measurement follows the scripts of a region
#ifndef LANGUAGE_FAMILY_H
#define LANGUAGE_FAMILY_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

#define LANGUAGE_FAMILY_DRAVIDIAN 4u

// a language by its name, and the measurement of it
typedef struct
{
    const char *name;
    const double *values;
} LanguageFamilyRow;

// The rows in the order of their names, each name once, and the count of the values of a row
typedef struct
{
    const LanguageFamilyRow *rows;
    unsigned int row_count;
    unsigned int width;
} LanguageFamilyCfg;

// The Dravidian order against a measurement.
//
// `graded` is 1 where all four languages are there. Then `pair` is Tamil to Malayalam. `kannada` and `telugu` are the
// distance of each to the nearer of those two, and `order_holds` is 1 where the three rise in that order.
//
// `within` is the mean distance of `within_count` Dravidian pairs, and `across` is that of the `across_count` pairs
// with an Indo-Aryan language. `apart_holds` is 1 where the first is the smaller. Each count is 0 where no pair is.
//
// `strays` are the rows of the Dravidian languages whose nearest row is not Dravidian. `nearest_known` is 1 where a
// Dravidian and an Indo-Aryan language are there, and only then do the strays have a value
typedef struct
{
    int graded;
    double pair;
    double kannada;
    double telugu;
    int order_holds;
    double within;
    unsigned int within_count;
    double across;
    unsigned int across_count;
    int apart_holds;
    int nearest_known;
    unsigned int strays[LANGUAGE_FAMILY_DRAVIDIAN];
    unsigned int stray_count;
} LanguageFamilyDravidian;

LanguageFamilyDravidian language_family_dravidian(const LanguageFamilyCfg *args);

// The row nearest to `row`, the lower one where two are as near. It is `row_count` where the row is alone
unsigned int language_family_nearest(const LanguageFamilyCfg *args, unsigned int row);

// the tables of families: the languages of the books, and those with the languages that the translated works add
typedef enum
{
    LANGUAGE_FAMILY_BOOKS,
    LANGUAGE_FAMILY_EVERY
} LanguageFamilyTable;

// the family of a language in a table, one pointer for each family, or EMBED_NULL where the table has none
const char *language_family_of(const char *language, LanguageFamilyTable table);

// The families scored by the nearest row. A family with one language in the rows has no neighbor inside it, and no
// score. `scored` counts the languages with a relative there, and `right` the ones that are nearest to a relative.
// `misses` takes the rows of the others in their order, and has room for every row
typedef struct
{
    unsigned int right;
    unsigned int scored;
    unsigned int miss_count;
} LanguageFamilyScore;

LanguageFamilyScore language_family_score(const LanguageFamilyCfg *args, LanguageFamilyTable table,
                                          unsigned int *misses);

// how many rows are of the family `family`
unsigned int language_family_members(const LanguageFamilyCfg *args, LanguageFamilyTable table, const char *family);

EMBED_END_DECLS
#endif
