// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// byte_pairs.h: a body of texts as the counts of its pairs of bytes, and the distance of two bodies.
//
// A pair of bytes one after another is one of 65536 cells, and nothing in it knows a character or a language. No pair
// goes over the end of one text into the next one.
//
// The distance is the total variation: one half of the sum of the differences of the two shares over all cells. It is 0
// for two equal bodies and 1 for two with no pair in common, and it does not change with the size of a body.
//
// A body against itself, one half of its texts against the other, gives the resolution at its size. A distance to
// another body says something only where it is well above that. A corpus is a sample, and its support still goes up
// with more texts. The curve of these numbers over its size shows where a corpus is
#ifndef BYTE_PAIRS_H
#define BYTE_PAIRS_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

#define BYTE_PAIRS_CELLS 65536u
// the bytes of a block that the method resolves at
#define BYTE_PAIRS_BLOCK 6707u

typedef struct
{
    unsigned int counts[BYTE_PAIRS_CELLS];
    unsigned long long total;
} BytePairs;

// one text of a body, as UTF-8
typedef struct
{
    const unsigned char *bytes;
    unsigned int length;
} BytePairsText;

void byte_pairs_cleared(BytePairs *pairs);
void byte_pairs_added(BytePairs *pairs, const unsigned char *bytes, unsigned int length);

// how many cells have a pair, and the entropy of the shares in bits
unsigned int byte_pairs_support(const BytePairs *pairs);
double byte_pairs_entropy(const BytePairs *pairs);

// the total variation of two bodies. A body with no pair has no share in any cell
double byte_pairs_distance(const BytePairs *one, const BytePairs *other);

// The mean bits for each pair of a text by the shares of a reference, with one count more in every cell. A text that
// the reference accounts for has a low number. It is 0 for a text of fewer than two bytes
double byte_pairs_surprise(const BytePairs *reference, const unsigned char *bytes, unsigned int length);

// `times` times the counts of `other` into `pairs`. The answer is 0 with nothing changed where a count passes 32 bits
int byte_pairs_joined(BytePairs *pairs, const BytePairs *other, unsigned int times);

// The first half of the texts against the second half, with no empty text in the count. It is 1 where a half has no
// pair. `halves` has room for two bodies
double byte_pairs_self(const BytePairsText *texts, unsigned int count, BytePairs halves[2]);

// The numbers of a corpus at one size: its texts, its pairs, its distance from itself, its support and its entropy
typedef struct
{
    unsigned int texts;
    unsigned long long pairs;
    double self;
    unsigned int support;
    double entropy;
} BytePairsStep;

// The curve at `steps` even parts of the texts, each part from the first text on, into `curve`. Fewer than four texts
// that are not empty have none. The answer is how many steps there are. `room` has room for three bodies
unsigned int byte_pairs_curve(const BytePairsText *texts, unsigned int count, unsigned int steps, BytePairs room[3],
                              BytePairsStep *curve);

// The first text past a block that starts at `from`: the texts up to it have at least `least` bytes together. A rest at
// the end with less than half of that is no block. The answer is `from` where there is no block
unsigned int byte_pairs_block(const BytePairsText *texts, unsigned int count, unsigned int from, unsigned int least);

EMBED_END_DECLS
#endif
