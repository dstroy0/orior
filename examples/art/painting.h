// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// painting.h: the seven paintings as corpora of one byte for each pixel, and the statistics that more than one example
// takes from them.
//
// `harness.py corpora fetch paintings` gives the pictures, and picture_to_corpus.c makes the corpora from them. A
// corpus that is not there has no row in the measurement
#ifndef PAINTING_H
#define PAINTING_H
#include "platform/platform.h"

#define PAINTING_COUNT 7u
// the width of every one of them, and the fewest rows of a plane that an example measures
#define PAINTING_WIDTH 960u
#define PAINTING_ROWS_LEAST 128u
#define PAINTING_FOLDER "build/corpora/"

// the names in their order
extern const char *const g_paintings[PAINTING_COUNT];

// The values of a corpus as doubles and as symbols. Both are cells of the program, which painting_released gives back.
// `rows` is how many whole rows of PAINTING_WIDTH it has
typedef struct
{
    double *values;
    unsigned int *symbols;
    unsigned int count;
    unsigned int rows;
} Painting;

typedef enum
{
    PAINTING_NO_ROOM = -1, // the pool cannot meet a cell
    PAINTING_ABSENT = 0,   // no corpus is there
    PAINTING_READ = 1
} PaintingAnswer;

// the first `cap` bytes of the corpus `name` of PAINTING_FOLDER, or all of them where the cap is 0
PaintingAnswer painting_read(const char *name, unsigned int cap, Painting *painting);
void painting_released(Painting *painting);

// the pool for the largest picture: `times` cells of a complex number for each of its values, and the small cells
unsigned long long painting_pool(unsigned int times);

// the correlation of two rows of numbers, or 0 where one of them does not change
double painting_correlation(const double *left, const double *right, unsigned int count);

// The correlation of the orders of two rows of at most PAINTING_COUNT numbers (Spearman, 1904). Of two equal numbers
// the first one is the lower one
double painting_rank_correlation(const double *left, const double *right, unsigned int count);

// a number to `decimals` digits, with spaces after it up to `columns`
void painting_number_put(VerbaLinea *line, double value, unsigned int decimals, unsigned int columns);
// the same with the spaces before it
void painting_right_put(VerbaLinea *line, double value, unsigned int decimals, unsigned int columns);
// a text with spaces before it up to `columns`
void painting_text_right_put(VerbaLinea *line, const char *text, unsigned int columns);

#endif
