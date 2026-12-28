// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_decimal.c: the grammar of a decimal, and its units at a scale
#include "exact_decimal.h"
#include "cellularum_laboro/cellularum_laboro.h"

#include "../exact_rational/exact_rational.h"

#define DECIMAL_DIGITS "0123456789"
#define DECIMAL_SPACE " \t\r\n"
#define DECIMAL_MOST 0x7FFFFFFFFFFFFFFFLL
// a double has every whole number up to this one, and every power of ten up to that of DECIMAL_TENS_WHOLE
#define DECIMAL_WHOLE (1LL << 53u)

static const long long s_tens[EXACT_DECIMAL_PLACES + 1u] = {
    1LL,
    10LL,
    100LL,
    1000LL,
    10000LL,
    100000LL,
    1000000LL,
    10000000LL,
    100000000LL,
    1000000000LL,
    10000000000LL,
    100000000000LL,
    1000000000000LL,
    10000000000000LL,
    100000000000000LL,
    1000000000000000LL,
    10000000000000000LL,
    100000000000000000LL,
    1000000000000000000LL,
};

// how many bytes of the text at `at` are in `set`
static unsigned long long decimal_run(const char *text, unsigned long long length, unsigned long long at,
                                      const char *set)
{
    return (at >= length) ? 0ULL
                          : EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[at], .cap = (embed_word)(length - at),
                                       .other = set, .other_cap = EMBED_SIZEOF(DECIMAL_DIGITS));
}

// The digits of a run put after those of `units`. 1, or 0 where they pass the width
static int decimal_digits(const char *digits, unsigned long long count, long long *units)
{
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        const long long digit = digits[at] - '0';
        if (*units > ((DECIMAL_MOST - digit) / 10LL))
        {
            return 0;
        }
        *units = (*units * 10LL) + digit;
    }
    return 1;
}

ExactDecimalAnswer exact_decimal_read(const char *text, unsigned long long length, ExactDecimal *value)
{
    unsigned long long at = decimal_run(text, length, 0ULL, DECIMAL_SPACE);
    long long sign = 1LL;
    if ((at < length) && ((text[at] == '+') || (text[at] == '-')))
    {
        sign = (text[at] == '-') ? -1LL : 1LL;
        at += 1ULL;
    }
    const char *const whole = &text[at];
    const unsigned long long whole_digits = decimal_run(text, length, at, DECIMAL_DIGITS);
    at += whole_digits;
    const int point = (at < length) && (text[at] == '.');
    at += point ? 1ULL : 0ULL;
    const char *const fraction = &text[at];
    const unsigned long long fraction_digits = point ? decimal_run(text, length, at, DECIMAL_DIGITS) : 0ULL;
    at += fraction_digits;
    if ((whole_digits + fraction_digits) == 0ULL)
    {
        return EXACT_DECIMAL_OTHER;
    }
    if ((at < length) && (text[at] == '('))
    {
        const unsigned long long uncertain = decimal_run(text, length, at + 1ULL, DECIMAL_DIGITS);
        at += uncertain + 1ULL;
        if ((uncertain == 0ULL) || (at >= length) || (text[at] != ')'))
        {
            return EXACT_DECIMAL_OTHER;
        }
        at += 1ULL;
    }
    at += decimal_run(text, length, at, DECIMAL_SPACE);
    if (at != length)
    {
        return EXACT_DECIMAL_OTHER;
    }
    const unsigned long long zeros =
        (fraction_digits == 0ULL) ? 0ULL
                                  : EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = fraction,
                                               .cap = (embed_word)fraction_digits, .other = "0", .other_cap = 2u);
    const unsigned long long places = fraction_digits - zeros;
    long long units = 0LL;
    if ((places > EXACT_DECIMAL_PLACES) || !decimal_digits(whole, whole_digits, &units) ||
        !decimal_digits(fraction, places, &units))
    {
        return EXACT_DECIMAL_WIDE;
    }
    // Explicit cast of a count at most EXACT_DECIMAL_PLACES
    *value = (ExactDecimal){.units = sign * units, .places = (unsigned int)places};
    return EXACT_DECIMAL_READ;
}

long long exact_decimal_ten(unsigned int places)
{
    return s_tens[places];
}

int exact_decimal_times(long long left, long long right, long long *product)
{
    const long long one = (left < 0LL) ? -left : left;
    const long long other = (right < 0LL) ? -right : right;
    if ((other != 0LL) && (one > (DECIMAL_MOST / other)))
    {
        return 0;
    }
    *product = left * right;
    return 1;
}

int exact_decimal_at(const ExactDecimal *value, unsigned int places, long long *units)
{
    return (places <= EXACT_DECIMAL_PLACES) && (places >= value->places) &&
           exact_decimal_times(value->units, s_tens[places - value->places], units);
}

double exact_decimal_value(const ExactDecimal *value)
{
    if ((value->units <= DECIMAL_WHOLE) && (value->units >= -DECIMAL_WHOLE))
    {
        // Explicit casts: a double has both numbers in full, and one division rounds one time
        return (double)value->units / (double)s_tens[value->places];
    }
    const ExactRational ratio = exact_rational(value->units, s_tens[value->places]);
    return exact_rational_value(&ratio);
}
