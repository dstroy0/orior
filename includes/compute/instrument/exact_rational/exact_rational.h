// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_rational.h: a fraction of two exact integers in lowest terms, with a whole above 0.
//
// Two fractions from two routes are equal where their numbers are, with no tolerance. The only bound is the width of
// the exact integer. An operation that passes it answers 0 and leaves its result as it was
#ifndef EXACT_RATIONAL_H
#define EXACT_RATIONAL_H
#include "exact_integer.h"
#include "platform/platform.h"

EMBED_BEGIN_DECLS

typedef struct
{
    OriorExactInteger part;
    OriorExactInteger whole;
} ExactRational;

// `part` / `whole` in lowest terms. A whole of 0 gives 0
ExactRational exact_rational(long long part, long long whole);

// Each result can be one of the inputs. 1, or 0 where a number passes the width, or where the divisor is 0
int exact_rational_sum(const ExactRational *left, const ExactRational *right, ExactRational *result);
int exact_rational_difference(const ExactRational *left, const ExactRational *right, ExactRational *result);
int exact_rational_product(const ExactRational *left, const ExactRational *right, ExactRational *result);
int exact_rational_quotient(const ExactRational *left, const ExactRational *right, ExactRational *result);

// -1, 0 or 1, as the first is below the second, equal to it or above it
int exact_rational_order(const ExactRational *left, const ExactRational *right);

// The double nearest to `part` / `whole`, for a part at or above 0 and a whole above 0
double exact_ratio_value(const OriorExactInteger *part, const OriorExactInteger *whole);
double exact_rational_value(const ExactRational *value);

// the bits of the size of an exact integer, 0 for 0
unsigned int exact_integer_bits(const OriorExactInteger *value);

// an exact integer in decimal
void exact_integer_put(VerbaLinea *line, const OriorExactInteger *value);
// "part/whole", or the part alone where the whole is 1
void exact_rational_put(VerbaLinea *line, const ExactRational *value);
// The value to `places` digits after the point, with every digit past them cut and none rounded
void exact_rational_cut_put(VerbaLinea *line, const ExactRational *value, unsigned int places);

EMBED_END_DECLS
#endif
