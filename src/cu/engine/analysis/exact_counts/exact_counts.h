// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_counts.h: the exact counts of C0 in the compression workbook. A group of n values with counts c_v has
// n! / prod c_v! arrangements. The enumerative code of the group spends ceil(log2) of that number in bits. The count
// here is that bit length, of an exact integer. It uses no float, it does not round, and it puts no two values in one
// class.
//
// A frame's multinomial runs to millions of bits, and the engine's exact integer is 8192. Thus each number here is a
// run of limbs as long as its value. The ladder of exact_types multiplies them, and the program links apart from the
// engine library
#ifndef EXACT_COUNTS_H
#define EXACT_COUNTS_H

// The limbs of the largest number, 2^26 bits. A group's number is under K^n for n values over a span of K. A frame of
// 770,000 values over a span of 2^20 stays under it. One binary context of a series stays under it too. By Laplace's
// rule n decisions cost under n + 26 bits, and a knee test series holds under 2^25 values. A product past it returns
// an error
#define EXACT_COUNTS_LIMBS_MAX (1ULL << 21)

// the product tree's levels, past the 2^26 / 62 leaves of the widest product
#define EXACT_COUNTS_LEVELS 48u

// The largest total that a frame's count takes
#define EXACT_COUNTS_TOTAL_MAX (1ULL << 22)

// The largest total that the sieve of the primes runs to: a series' decisions in one context. Each exponent of a total
// below it stays under 2^32
#define EXACT_COUNTS_SIEVE_MAX (1ULL << 25)

// The span of the values in one group, from its least to its greatest
#define EXACT_COUNTS_SPAN_MAX (1ULL << 20)

// The state of the counts. The sieve, the tree's integers and the histogram of a group are cells of the pool
typedef struct ExactCountsCtx ExactCountsCtx;

// The two counts of one group of values. The first is the arrangements of the values. The second states the counts:
// the arrangements of n values over the K values from the least to the greatest, C(n + K - 1, K - 1)
typedef struct
{
    unsigned long long bits;
    unsigned long long count_bits;
} ExactCountsBound;

// The state for totals up to `total_max`, at most EXACT_COUNTS_SIEVE_MAX. EMBED_NULL where the pool cannot hold it
ExactCountsCtx *exact_counts_open(unsigned long long total_max);

void exact_counts_close(ExactCountsCtx *counts);

// ceil(log2(total! / prod parts[i]!)) into `bits`, where the `count` parts sum to `total`. Each prime's exponent is
// Legendre's sum of integer floors, and the number is their exact product. 1, or 0 where the parts do not sum to the
// total, the total passes the sieve, or an exact operation does not fit
int exact_counts_multinomial_bits(ExactCountsCtx *counts, unsigned long long total, const unsigned long long *parts,
                                  unsigned long long count, unsigned long long *bits);

// ceil(log2(prod over c of (n_c + 1)! / (k_c! (n_c - k_c)!))) into `bits`, for `contexts` binary contexts of n_c
// `decisions` and k_c `ones`. Each factor is the code of its context's decisions by Laplace's rule, which counts as it
// goes and so needs no sizes. 1, or 0 where a k passes its n, an n + 1 passes the sieve, or an exact operation does
// not fit
int exact_counts_laplace_bits(ExactCountsCtx *counts, const unsigned long long *decisions,
                              const unsigned long long *ones, unsigned long long contexts, unsigned long long *bits);

// Adds one group's two counts into `bound`. The group is values[index[i]] for i below n, or values[i] where `index` is
// EMBED_NULL. 1, or 0 where its span passes EXACT_COUNTS_SPAN_MAX or a count fails
int exact_counts_group(ExactCountsCtx *counts, const int *values, const unsigned long long *index, unsigned long long n,
                       ExactCountsBound *bound);

// ---- the enumerative code (C0 and C13) ----

// The code of groups of at max `symbols_max` symbols over at max `values_max` values. EMBED_NULL where the pool cannot
// hold it
typedef struct ExactCodeCtx ExactCodeCtx;
ExactCodeCtx *exact_code_open(unsigned long long symbols_max, unsigned long long values_max);
void exact_code_close(ExactCodeCtx *code);

// The rank of `symbols`, n of them, each below `values`, among the arrangements of their counts `counts`. The rank goes
// to `rank` as `rank_limbs` limbs of 32 bits, least first. `bits` gets the bits that every rank of these counts fits:
// ceil(log2(n! / prod counts!)), the count of C0. 1, or 0 where the symbols do not match the counts or the work
// does not fit
int exact_code_encode(ExactCodeCtx *code, const unsigned int *symbols, unsigned long long n,
                      const unsigned long long *counts, unsigned long long values, unsigned int *rank,
                      unsigned long long *rank_limbs, unsigned long long *bits);

// The symbols of the rank `rank`, `rank_limbs` limbs, among the arrangements of `counts`, into `symbols`. 1, or 0
// where the counts do not sum to n or the work does not fit
int exact_code_decode(ExactCodeCtx *code, const unsigned int *rank, unsigned long long rank_limbs, unsigned long long n,
                      const unsigned long long *counts, unsigned long long values, unsigned int *symbols);

// ---- the arithmetic code (C13 against C0's counts) ----

// One stream of groups, each symbol drawn without replacement from its group's counts. The code of a group is at max
// the bit length of C0's number plus its share of the loss. The whole stream ends within 1 bit of the sum of the
// groups' ideal lengths plus the loss. The loss is under 1.443 S / 2^56 bits, where S sums the totals of the coded
// steps, and the finish returns S. A total is at max 2^32
typedef struct ExactArithCtx ExactArithCtx;

// the code of groups over at max `values_max` values. EMBED_NULL where the pool cannot hold it
ExactArithCtx *exact_arith_open(unsigned long long values_max);
void exact_arith_close(ExactArithCtx *arith);

// The encoder writes into `bytes`, at max `capacity` of them
void exact_arith_encode_start(ExactArithCtx *arith, unsigned char *bytes, unsigned long long capacity);

// `value` below `total`, each with the share 1 / total. 1, or 0 where the value or the total is out of range
int exact_arith_encode_uniform(ExactArithCtx *arith, unsigned long long value, unsigned long long total);

// The counts of a group of n symbols over `values` values, as their stars and bars. Each of the
// C(n + values - 1, values - 1) arrangements takes an equal share. 1, or 0 where a count passes the stars left or n +
// values passes 2^32
int exact_arith_encode_counts(ExactArithCtx *arith, const unsigned long long *counts, unsigned long long values,
                              unsigned long long n);

// The n `symbols` of a group whose counts are `counts`, each below `values`. 1, or 0 where a symbol does not match
// the counts
int exact_arith_encode_group(ExactArithCtx *arith, const unsigned int *symbols, unsigned long long n,
                             const unsigned long long *counts, unsigned long long values);

// The stream ends: its length in bits into `bits`, and the sum of its steps' totals into `loss_totals`. 1, or 0 where
// the bytes passed the capacity
int exact_arith_encode_finish(ExactArithCtx *arith, unsigned long long *bits, unsigned long long *loss_totals);

// The decoder reads `bits` bits of `bytes`, and 0 past them
void exact_arith_decode_start(ExactArithCtx *arith, const unsigned char *bytes, unsigned long long bits);

int exact_arith_decode_uniform(ExactArithCtx *arith, unsigned long long total, unsigned long long *value);

// the counts of a group of n symbols over `values` values into `counts`
int exact_arith_decode_counts(ExactArithCtx *arith, unsigned long long values, unsigned long long n,
                              unsigned long long *counts);

// the n symbols of a group with `counts` into `symbols`. 1, or 0 where the counts do not sum to n or the stream is
// wrong
int exact_arith_decode_group(ExactArithCtx *arith, unsigned long long n, const unsigned long long *counts,
                             unsigned long long values, unsigned int *symbols);

// ---- the photon transfer curve as exact sums (C3, C5 and C7 in the compression workbook) ----

// The level of a pixel across two frames is the sum of its two samples, a and b, and its difference d = b - a. A pixel
// and its x neighbor have the sum of their four samples as their level. Their difference is e = d - d_x. Each level
// keys its own sums. Thus no two levels share a sum, and the sums keep no fraction
#define EXACT_TRANSFER_LEVELS (2ULL * 65536ULL)
#define EXACT_TRANSFER_NEIGHBOR_LEVELS (4ULL * 65536ULL)

// The sums of one level: the pairs, the sum of the differences and the sum of their squares. A difference of 16-bit
// samples is under 2^16 and e under 2^17. Thus a square is under 2^34, and 2^29 pairs of a level stay inside 64 bits
typedef struct
{
    unsigned long long pairs;
    long long sum;
    unsigned long long squares;
} ExactTransferSums;

typedef struct ExactTransferCtx ExactTransferCtx;

// The tables, every sum 0. EMBED_NULL where the pool cannot hold them
ExactTransferCtx *exact_transfer_open(void);

void exact_transfer_close(ExactTransferCtx *transfer);

// Adds the pixels of one pair of frames, `before` then `after`, each `width` by `height` samples of 16 bits. Where
// `mask` is not EMBED_NULL, the time and the neighbor tables take only the pixels whose mask is 1. A neighbor pair
// needs both. C18's line sums take every pixel. 1, or 0 where a level's pairs would pass 2^29
int exact_transfer_add(ExactTransferCtx *transfer, const unsigned short *before, const unsigned short *after,
                       unsigned long long width, unsigned long long height, const unsigned char *mask);

// C18's sums over every frame pair added, each an exact integer of EXACT_TRANSFER_LINE_LIMBS limbs of 32 bits, least
// first. They are the sum of d squared, the sum of the rows' sums of d squared, the columns' and the plane's. A row of
// W pixels holds W (W - 1) ordered pairs, a column of H holds H (H - 1), and the plane H W (H W - 1). A = X - T of each
// line is then the sum of its ordered pairs' products
#define EXACT_TRANSFER_LINE_SQUARES 0u
#define EXACT_TRANSFER_LINE_ROWS 1u
#define EXACT_TRANSFER_LINE_COLUMNS 2u
#define EXACT_TRANSFER_LINE_PLANE 3u
#define EXACT_TRANSFER_LINE_SUMS 4u
#define EXACT_TRANSFER_LINE_LIMBS 8u

// the sum `which` of C18 [BORROWS]
const unsigned int *exact_transfer_line(const ExactTransferCtx *transfer, unsigned int which);

// the frame pairs that the sums of C18 hold
unsigned long long exact_transfer_frame_pairs(const ExactTransferCtx *transfer);

// the sums of the time level `level`, below EXACT_TRANSFER_LEVELS [BORROWS]
const ExactTransferSums *exact_transfer_time(const ExactTransferCtx *transfer, unsigned long long level);

// the sums of the neighbor level `level`, below EXACT_TRANSFER_NEIGHBOR_LEVELS [BORROWS]
const ExactTransferSums *exact_transfer_neighbor(const ExactTransferCtx *transfer, unsigned long long level);

#endif
