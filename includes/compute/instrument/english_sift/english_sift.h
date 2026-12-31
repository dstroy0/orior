// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// english_sift.h: the lines of a paper that English does not account for.
//
// English has many texts, and the language of a paper can have few. A person thus does not need to know that language.
// A line that English does not explain is the language, a gloss in labels, or damage of the font. The surprise of a
// line against a reference of English is the measurement (byte_pairs.h).
//
// The reference has two parts: ordinary English, and the English spans that readers marked in the papers. Those have
// the type and the damage of the lines under test.
//
// The surprise is high for a line of another language, and for a line whose font gave the wrong characters too. The
// second kind has few letters in it, and english_writing finds it
#ifndef ENGLISH_SIFT_H
#define ENGLISH_SIFT_H
#include "../byte_pairs/byte_pairs.h"

EMBED_BEGIN_DECLS

// the share of its marks that a line of writing has as letters, in hundredths, and the bits between two references that
// decide a line
#define ENGLISH_LETTERS 50u
#define ENGLISH_MARGIN 0.5

// One line of a file with no line end. `symbols` are its code points. `bytes` are the UTF-8 of the line with no white
// space at its ends, and a byte that is no UTF-8 is U+FFFD in both
typedef struct
{
    const unsigned int *symbols;
    unsigned int count;
    const unsigned char *bytes;
    unsigned int length;
} EnglishLine;

// The lines of a file, one after another. The cells are of the owner at `place`, and english_lines_closed gives them
// back
typedef struct
{
    const unsigned char *text;
    unsigned long long size;
    unsigned long long at;
    unsigned int *symbols;
    unsigned char *bytes;
    unsigned int place;
} EnglishLines;

// 1, or 0 where the file is not there or where the pool cannot meet a cell
int english_lines_opened(const char *path, unsigned int place, EnglishLines *lines);
// the next line, or 0 at the end of the file
int english_line_next(EnglishLines *lines, EnglishLine *line);
void english_lines_closed(EnglishLines *lines);

// 1 where at least half of the marks of a line are letters of any script. A line of fewer than three marks is none
int english_writing(const EnglishLine *line);

// The pairs of each line of a file that is not empty into `pairs`, and the count of those lines onto `lines`. 1, or 0
// where the file does not read
int english_file_added(const char *path, unsigned int place, BytePairs *pairs, unsigned int *lines);

// The pairs of the spans of a marked file that are English. A span is N.KIND:{TEXT}, and its kind has the word
// translation or commentary in it. A line from # on is a note
int english_marked_added(const char *path, unsigned int place, BytePairs *pairs, unsigned int *lines);

typedef enum
{
    ENGLISH_RESIDUE, // near neither, as a gloss and a damaged line are
    ENGLISH_ENGLISH,
    ENGLISH_LANGUAGE
} EnglishSide;

// Which of two references a line is nearer to by more than ENGLISH_MARGIN bits
EnglishSide english_side(const EnglishLine *line, const BytePairs *english, const BytePairs *language);

EMBED_END_DECLS
#endif
