// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// share_row.h: a row of shares, each a count over one whole, and the distances between such rows.
//
// A share is a fraction, and a row holds its integers. Thus the square of the distance between two rows is a fraction
// too, and nothing here rounds. The nearest of several rows comes from the squares, which have the order of the
// distances.
//
// The sum of the products of two rows has 64 bits. A row must thus have counts whose sum is at most its whole. The
// shares of one count always do
#ifndef SHARE_ROW_H
#define SHARE_ROW_H
#include "../exact_rational/exact_rational.h"
#include "base/exact_types/bounds/exact_bounds.h"

EMBED_BEGIN_DECLS

// a row of counts over the whole `whole`, with the label that a search must find
typedef struct
{
    const unsigned int *counts;
    unsigned int whole;
    unsigned int label;
} ShareRow;

// The square of the distance between two rows of `width` shares: the sum of the squares of their differences. 1, or 0
// where a whole is 0
int share_row_squared(const ShareRow *one, const ShareRow *other, unsigned int width, ExactRational *squared);

// The distance itself between two integers at `bits` bits (exact_bounds.h), as a root has no last digit. 1, or 0 where
// a whole is 0 or the bits pass the width
int share_row_distance(const ShareRow *one, const ShareRow *other, unsigned int width, unsigned int bits,
                       ExactBounds *distance);

// The row of `rows` nearest to the row `row`, the lower one where two are as near. It is `row_count` where the row is
// alone or a whole is 0
unsigned int share_row_nearest(const ShareRow *rows, unsigned int row_count, unsigned int width, unsigned int row);

// a row with no other row of any label, which finds no label
#define SHARE_ROW_UNPLACED 0xFFFFFFFFu

typedef struct
{
    const ShareRow *rows;
    unsigned int row_count;
    unsigned int label_count;
    unsigned int width;
    unsigned int *found;
    unsigned int *before; // or EMBED_NULL, where the caller asks for the nearest label alone
    unsigned int place;
} ShareRowLeaveCfg;

// Each row against the mean of the other rows of each label. The label of the nearest mean goes into `found`, and the
// lower label where two are as near. A row never counts in its own mean. `before` takes how many labels are nearer than
// the own one of the row. Where that one has no other row, it takes the count of the labels.
//
// The mean of a label has the least common multiple of the wholes of its rows for a whole. 1, or 0 where the pool
// cannot meet a cell, or a whole is 0. It is 0 too where a label is not below `label_count`, or that multiple passes
// the width of the exact integer
int share_row_leave_one_out(const ShareRowLeaveCfg *args);

EMBED_END_DECLS
#endif
