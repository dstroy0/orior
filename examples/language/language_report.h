// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// language_report.h: the parts of a report that more than one language example writes, and the square of one text
#ifndef LANGUAGE_REPORT_H
#define LANGUAGE_REPORT_H
#include "compute/instrument/language_family/language_family.h"
#include "compute/instrument/symbol_web/symbol_web.h"
#include "compute/instrument/text_corpus/text_corpus.h"
#include "platform/platform.h"

// the answers of language_report_web
#define LANGUAGE_WEB_NONE 0
#define LANGUAGE_WEB_MADE 1
#define LANGUAGE_WEB_NO_ROOM (-1)

// The square of `ranks` ranks of a text into `web`: LANGUAGE_WEB_MADE, LANGUAGE_WEB_NONE where the text has no pair, or
// LANGUAGE_WEB_NO_ROOM where the pool cannot meet the ranks
int language_report_web(const unsigned int *symbols, unsigned int count, unsigned int ranks, unsigned int place,
                        double *web);

// The path of the file `prefix``name`.txt in `folder` into the `room` bytes of `path`. 1, or 0 where it does not fit
int language_report_path(char *path, unsigned int room, const char *folder, const char *prefix, const char *name);

// `value` to `decimals` digits, with spaces after it up to `columns`
void language_report_number(VerbaLinea *line, double value, unsigned int decimals, unsigned int columns);

// "`found` of `total`" with spaces after it up to `columns`, then the share in percent and the end of the line
void language_report_share(VerbaLinea *line, unsigned int found, unsigned int total, unsigned int columns);

// `count` with spaces after it up to `columns`, and one space more
void language_report_count(VerbaLinea *line, unsigned int count, unsigned int columns);

// `name` with spaces after it up to `columns`, and one space more
void language_report_name(VerbaLinea *line, const char *name, unsigned int columns);

// the distance of each language from each other one, a line for each language under a line of the names
void language_report_distances(VerbaLinea *line, const LanguageFamilyCfg *family);

// The same table with `name_columns` for a name at the start of a line, and `cell_columns` for a distance
void language_report_table(VerbaLinea *line, const LanguageFamilyCfg *family, unsigned int name_columns,
                           unsigned int cell_columns);

// a code point as UTF-8
void language_report_symbol(VerbaLinea *line, unsigned int symbol);

// the Dravidian order and its distances in the languages, under `label`
void language_report_dravidian(VerbaLinea *line, const LanguageFamilyCfg *family, const char *label);

// The texts that a leave-one-out put in a wrong language, and the title that comes before them. `most` is how many
// pairs go out, 8 where it is 0, and `columns` is the width of a name, 14 where it is 0
typedef struct
{
    VerbaLinea *line;
    const char *title;
    const TextCorpus *corpus;
    const SymbolWebRow *rows;
    const unsigned int *found;
    unsigned int row_count;
    unsigned int most;
    unsigned int columns;
    unsigned int place;
} LanguageConfusedCfg;

// The title and the most common pairs of a language and the wrong one, in a line for each. Nothing goes out where
// no text is wrong. The answer is the count of the pairs, or -1 where the pool cannot meet a cell
int language_report_confused(const LanguageConfusedCfg *args);

// the distance between two rows of the languages
double language_report_apart(const LanguageFamilyCfg *family, unsigned int one, unsigned int other);

// the row of the language `name`, or the count of the rows where none has it
unsigned int language_report_row(const LanguageFamilyCfg *family, const char *name);

// The order of two rows by the bytes of their names, for a sort
int language_report_row_order(const void *left, const void *right);

#endif
