// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_decimal.h: a number that a source wrote in decimal, as a whole number and its count of decimal places.
//
// A text such as 4.76050(5) is a whole number of units and a count of places, and nothing of it rounds. A zero at the
// end of the fraction is no digit of the number, and it adds no place. The number in brackets is the uncertainty of
// the last digit. It is not a part of the number.
//
// A product adds the places of its factors. The units have 63 bits, and a number that passes them is a refusal
#ifndef EXACT_DECIMAL_H
#define EXACT_DECIMAL_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// the most places that a scale can have, as ten to a higher power passes 63 bits
#define EXACT_DECIMAL_PLACES 18u

typedef struct
{
    long long units;
    unsigned int places;
} ExactDecimal;

typedef enum
{
    EXACT_DECIMAL_WIDE = -1, // a decimal that passes the width
    EXACT_DECIMAL_OTHER = 0, // a text that is no plain decimal
    EXACT_DECIMAL_READ = 1
} ExactDecimalAnswer;

// The number of `length` bytes of text. White space can be on each side of it. The text has an optional sign, digits
// with at most one point, and an optional uncertainty in brackets
ExactDecimalAnswer exact_decimal_read(const char *text, unsigned long long length, ExactDecimal *value);

// Ten to `places`, for places up to EXACT_DECIMAL_PLACES
long long exact_decimal_ten(unsigned int places);

// `left` times `right` into `product`. 1, or 0 where it passes the width
int exact_decimal_times(long long left, long long right, long long *product);

// The units of a number at a scale of `places`, no fewer than its own. 1, or 0 where they pass the width
int exact_decimal_at(const ExactDecimal *value, unsigned int places, long long *units);

// the double nearest to the number
double exact_decimal_value(const ExactDecimal *value);

EMBED_END_DECLS
#endif
