// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// symbol_web.h: which symbol follows which, as a square over the ranks of frequency.
//
// A rank is the place of a symbol in the order of its count, the most common first. Two symbols of one count keep the
// order that the text gives them. A rank names the same thing in every language. Thus a Greek square and a Japanese
// one compare with no translation.
//
// The ranks of a text serve every measurement here. Each one counts over the ranks, and reads no symbol again.
//
// The word web (word_web_corpus.h) is a different thing. It joins the forms of a corpus, and this counts the symbols
// of a text
#ifndef SYMBOL_WEB_H
#define SYMBOL_WEB_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// The ranks of a text: the rank of the symbol at each place, and the count of each rank. The two arrays are cells of
// the owner at `place`, which symbol_ranking_released gives back
typedef struct
{
    unsigned int *ranks;
    unsigned int count;
    unsigned int *counts;
    unsigned int distinct;
    unsigned int place;
} SymbolRanking;

typedef struct
{
    const unsigned int *symbols;
    unsigned int count;
    unsigned int place;
    SymbolRanking *ranking;
} SymbolRankingCfg;

// The ranks of `count` code points. 1, or 0 where a symbol is no code point or the pool cannot meet a cell. At 0 the
// result holds no cell
int symbol_ranking_made(const SymbolRankingCfg *args);
void symbol_ranking_released(SymbolRanking *ranking);

// The shares of the pairs into the `ranks` x `ranks` values of `web`. A row holds one rank of the first symbol, and a
// column one rank of the second. A symbol of a rank past them has no place, and no pair crosses it. The
// shares are of the whole square, which keeps a longer text at one scale. 1, or 0 where the text has no pair
int symbol_web(const SymbolRanking *ranking, unsigned int ranks, double *web);

// The share of each rank below `ranks` in the count of those ranks, into the `ranks` values of `shares`. A rank that
// the text does not reach is 0. 1, or 0 where the text has no symbol
int symbol_web_marginal(const SymbolRanking *ranking, unsigned int ranks, double *shares);

// One alphabet for every script. A symbol takes the code of how far its rank is through the alphabet of its text, in
// `bits` bits. Thus a script of three thousand symbols and one of eighty have the same codes. The share of each pair
// of codes goes into the values of `square`, 2 to the 2 `bits` of them. 1, or 0 where the text holds fewer than four
// symbols for each of those values
int symbol_web_codes(const SymbolRanking *ranking, unsigned int bits, double *square);

// the widths that the square of every width has, and the count of its values
#define SYMBOL_WEB_BITS_LEAST 3u
#define SYMBOL_WEB_BITS_MOST 7u
#define SYMBOL_WEB_SQUASHED 21824u

// The squares of 3 to 7 bits, one after another, into the SYMBOL_WEB_SQUASHED values of `squares`. 1, or 0 where one of
// them has no square
int symbol_web_squashed(const SymbolRanking *ranking, double *squares);

// An order of a run and the ranks that it keeps
typedef struct
{
    unsigned int order;
    unsigned int ranks;
} SymbolWebOrder;

// the least runs of an order that have a share. An order with fewer is 0 everywhere
#define SYMBOL_WEB_RUNS_LEAST 1000u

// the values that the `count` orders take: the sum of the ranks raised to each order
unsigned long long symbol_web_deep_width(const SymbolWebOrder *orders, unsigned int count);

// The share of each run of symbols in the runs of its length, the orders one after another, into `runs`. The place of a
// run is its ranks as the digits of a number in the base of the ranks. A run counts where every symbol of it has a rank
// below the ranks
void symbol_web_deep(const SymbolRanking *ranking, const SymbolWebOrder *orders, unsigned int count, double *runs);

// How far each pair is from what its two frequencies give alone, as a logarithm of base 2, into the `ranks` x `ranks`
// values of `web`. Every cell starts at `smooth`, which gives a pair that the text does not have a finite value.
// `sums` is room for twice the ranks
void symbol_web_structural(const SymbolRanking *ranking, unsigned int ranks, double smooth, double *web, double *sums);

// A measurement of one text, with the label that it must find
typedef struct
{
    const double *values;
    unsigned int label;
} SymbolWebRow;

// a row with no other row of any label, which finds no label
#define SYMBOL_WEB_UNPLACED 0xFFFFFFFFu

typedef struct
{
    const SymbolWebRow *rows;
    unsigned int row_count;
    unsigned int label_count;
    unsigned int width;
    unsigned int *found;
    unsigned int *before; // or EMBED_NULL, where the caller asks for the nearest label alone
    unsigned int place;
} SymbolWebLeaveCfg;

// Each row against the mean of the other rows of each label. The label of the nearest mean goes into `found`, and the
// lower label where two are as near. A row never counts in its own mean. `before` takes how many labels are nearer than
// the row's own one, or the count of the labels where that one has no other row. 1, or 0 where the pool cannot meet the
// mean
int symbol_web_leave_one_out(const SymbolWebLeaveCfg *args);

typedef struct
{
    const SymbolWebRow *rows;
    unsigned int row_count;
    unsigned int label_count;
    unsigned int width;
    double *means;
    unsigned int *held;
} SymbolWebMeansCfg;

// The mean of the rows of each label, `width` values of `means` for each, and the count of its rows into `held`
void symbol_web_means(const SymbolWebMeansCfg *args);

// the distance between two measurements of `width` values: the root of the sum of the squares of their differences
double symbol_web_distance(const double *left, const double *right, unsigned int width);

EMBED_END_DECLS
#endif
