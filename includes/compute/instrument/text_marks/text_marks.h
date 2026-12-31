// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// text_marks.h: a text with its marks taken off, or with one set of them taken off and every letter in its place.
//
// A shuffle takes an arrangement away and cannot say which one. This takes away one part of a script by name.
// Vietnamese writes its six tones as five marks and an absence, apart from the marks of its vowels. No other language
// here lets its tone come off alone
#ifndef TEXT_MARKS_H
#define TEXT_MARKS_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// the marks of the tones of Vietnamese: acute, grave, hook above, tilde and dot below
#define TEXT_MARKS_TONES 5u
extern const unsigned int text_marks_tones[TEXT_MARKS_TONES];

// The text, and the `mark_count` marks to take off. EMBED_NULL for `marks` is every mark of category Mn. The result is
// `*form_count` code points of form D at `*form`, a cell of the owner at `place` that the caller gives back. `carried`
// takes how many marks came off
typedef struct
{
    const unsigned int *symbols;
    unsigned int count;
    const unsigned int *marks;
    unsigned int mark_count;
    unsigned int place;
    unsigned int **form;
    unsigned int *form_count;
    unsigned int *carried;
} TextMarksCfg;

// The text with the marks off, in form D. 1, or 0 where the pool cannot meet the cell. At 0 there is no cell
int text_marks_off(const TextMarksCfg *args);

// The text in the twenty-six letters that every Latin alphabet has, in lower case, with one space between two words.
// `bare` has room for `count` code points. It holds only for a text in Latin letters, as another script loses all of
// its letters. The count of the code points
unsigned int text_marks_bare(const unsigned int *symbols, unsigned int count, unsigned int *bare);

// the count of the letters of a text that are in the twenty-six, and the count of all its letters into `letters`
unsigned int text_marks_latin(const unsigned int *symbols, unsigned int count, unsigned int *letters);

EMBED_END_DECLS
#endif
