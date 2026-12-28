// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// interlinear_gloss.h: the glossed examples of a volume of papers, as the analysis of the linguists who wrote them.
//
// An example has three lines. The first is the form with the bounds of its morphemes. The second names each morpheme,
// and the third is an English translation in quotes. The second line is what the word composes, and the third is what
// English keeps of it. The reader takes those two, as the text of a page loses consonants of the first.
//
// The signs of a bound belong to authors. One author writes "=" for a lexical suffix, and another writes it for a
// reduplication. Thus the count takes every sign of a bound together
#ifndef INTERLINEAR_GLOSS_H
#define INTERLINEAR_GLOSS_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// `count` code points from `first` in the symbols of the volume
typedef struct
{
    unsigned int first;
    unsigned int count;
} InterlinearSpan;

typedef struct
{
    InterlinearSpan span;
    unsigned int page;
} InterlinearLine;

// The lines of every page, in order, and their symbols. The two arrays are cells of the owner at `place`, which
// interlinear_volume_released gives back
typedef struct
{
    unsigned int *symbols;
    InterlinearLine *lines;
    unsigned int line_count;
    unsigned int page_count;
    unsigned int place;
} InterlinearVolume;

// The volume at `path`, as text. A line "===== page 12 =====" starts a page, and what comes before the first page has
// no place. 1, or 0 where the system does not map the file or the pool cannot meet a cell. At 0 it holds no cell
int interlinear_volume_read(const char *path, unsigned int place, InterlinearVolume *volume);
void interlinear_volume_released(InterlinearVolume *volume);

// the page of an example, the line of its morphemes and the English inside the quotes
typedef struct
{
    unsigned int page;
    InterlinearSpan gloss;
    InterlinearSpan english;
} InterlinearExample;

// The examples of the volume into `examples`, and their count. With EMBED_NULL for `examples` it only counts
unsigned int interlinear_examples(const InterlinearVolume *volume, InterlinearExample *examples);

// how many morphemes a line of a gloss has, by every sign of a bound
unsigned int interlinear_morphemes(const unsigned int *symbols, unsigned int count);

// how many words a line has, with a space of Unicode between two of them
unsigned int interlinear_words(const unsigned int *symbols, unsigned int count);

EMBED_END_DECLS
#endif
