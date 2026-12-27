// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file zeta_exact.h
 * @brief The exact arithmetic of the zeta examples: integers, decimal pairs, the natural constants, and zeta.
 *
 * @note Every integer is an OriorExactInteger of includes/base/exact_types. The division here is floor division, and
 *       the remainder takes the sign of the divisor, as the integer arithmetic of Python defines them. The
 *       examples state their rules in that arithmetic, and their reports depend on it to the last digit.
 * @note An operation whose value does not fit the width stops the program with a message. The program prints no
 *       wrong value.
 * @note A decimal pair is a numerator at a count of decimal places, with the zeros at the end of the numerator
 *       dropped. Thus one value has one pair.
 * @note Each natural constant comes from two routes at places + ZETA_GUARD, with the guard dropped. The two
 *       routes must agree, or the program stops.
 */
#ifndef ZETA_EXACT_H
#define ZETA_EXACT_H

#include "../../../includes/base/exact_types/integers/exact_integer.h"
#include "../../../includes/platform/platform.h"
#include "embed_types.h"

/** @brief The guard places of each natural constant, dropped after the two routes agree. */
#define ZETA_GUARD 20

/** @brief The most decimal places that a value may carry. A request past it stops the program. */
#define ZETA_SCALE_DIGITS 1024

/** @brief A decimal value: numerator / 10^places, with the zeros at the end of the numerator dropped. */
typedef struct
{
    OriorExactInteger numerator; /**< The digits. */
    embed_i32 places;            /**< The decimal places. */
} DecimalPair;

/** @brief A point of the complex plane, sigma + i t, each coordinate a decimal pair. */
typedef struct
{
    DecimalPair sigma; /**< The real part. */
    DecimalPair t;     /**< The imaginary part. */
} ZetaPoint;

/** @brief The table of zeta zeros of Odlyzko, zeros1: the first forty ordinates as printed there. */
static const char *const ZETA_PUBLISHED_ZEROS[40] = {
    "14.134725142",  "21.022039639",  "25.010857580",  "30.424876126",  "32.935061588",  "37.586178159",
    "40.918719012",  "43.327073281",  "48.005150881",  "49.773832478",  "52.970321478",  "56.446247697",
    "59.347044003",  "60.831778525",  "65.112544048",  "67.079810529",  "69.546401711",  "72.067157674",
    "75.704690699",  "77.144840069",  "79.337375020",  "82.910380854",  "84.735492981",  "87.425274613",
    "88.809111208",  "92.491899271",  "94.651344041",  "95.870634228",  "98.831194218",  "101.317851006",
    "103.725538040", "105.446623052", "107.168611184", "111.029535543", "111.874659177", "114.320220915",
    "116.226680321", "118.790782866", "121.370125002", "122.946829294"};

/* ---------------------------------------------------------------- integers */

/**
 * @brief Stops the program where an exact operation fails.
 *
 * @param[in] status The status.
 * @param[in] what   The name of the operation [BORROWS].
 */
void zeta_require(OriorExactStatus status, const char *what);

/**
 * @brief Stops the program with a message.
 *
 * @param[in] message The message [BORROWS].
 */
PLATFORM_NORETURN void zeta_stop(const char *message);

/**
 * @brief Sets an integer to the value of a machine integer.
 *
 * @param[out] value  The integer [BORROWS].
 * @param[in]  number The value.
 */
void z_set(OriorExactInteger *value, embed_i64 number);

/**
 * @brief The value of an integer that fits a machine integer. A value that does not fit stops the program.
 *
 * @param[in] value The integer [BORROWS].
 * @return          The value.
 */
embed_i64 z_small(const OriorExactInteger *value);

/**
 * @brief The sum of two integers.
 *
 * @param[in]  left   First addend [BORROWS].
 * @param[in]  right  Second addend [BORROWS].
 * @param[out] result The sum [BORROWS].
 */
void z_add(const OriorExactInteger *left, const OriorExactInteger *right, OriorExactInteger *result);

/**
 * @brief The difference of two integers.
 *
 * @param[in]  left   The minuend [BORROWS].
 * @param[in]  right  The subtrahend [BORROWS].
 * @param[out] result The difference [BORROWS].
 */
void z_sub(const OriorExactInteger *left, const OriorExactInteger *right, OriorExactInteger *result);

/**
 * @brief The product of two integers.
 *
 * @param[in]  left   First factor [BORROWS].
 * @param[in]  right  Second factor [BORROWS].
 * @param[out] result The product [BORROWS].
 */
void z_mul(const OriorExactInteger *left, const OriorExactInteger *right, OriorExactInteger *result);

/**
 * @brief The product of an integer and a machine integer.
 *
 * @param[in]  value  The integer [BORROWS].
 * @param[in]  factor The machine integer.
 * @param[out] result The product [BORROWS].
 */
void z_mul_small(const OriorExactInteger *value, embed_i64 factor, OriorExactInteger *result);

/**
 * @brief Floor division: the quotient rounded toward minus infinity.
 *
 * @param[in]  numerator The dividend [BORROWS].
 * @param[in]  divisor   The divisor, not zero [BORROWS].
 * @param[out] quotient  The quotient [BORROWS].
 */
void z_floor_div(const OriorExactInteger *numerator, const OriorExactInteger *divisor, OriorExactInteger *quotient);

/**
 * @brief The remainder of floor division, with the sign of the divisor.
 *
 * @param[in]  numerator The dividend [BORROWS].
 * @param[in]  divisor   The divisor, not zero [BORROWS].
 * @param[out] remainder The remainder [BORROWS].
 */
void z_mod(const OriorExactInteger *numerator, const OriorExactInteger *divisor, OriorExactInteger *remainder);

/**
 * @brief Orders two integers.
 *
 * @param[in] left  First integer [BORROWS].
 * @param[in] right Second integer [BORROWS].
 * @return          -1, 0 or 1.
 */
int z_cmp(const OriorExactInteger *left, const OriorExactInteger *right);

/**
 * @brief The magnitude of an integer.
 *
 * @param[in]  value  The integer [BORROWS].
 * @param[out] result The magnitude [BORROWS].
 */
void z_abs(const OriorExactInteger *value, OriorExactInteger *result);

/**
 * @brief The negative of an integer.
 *
 * @param[in]  value  The integer [BORROWS].
 * @param[out] result The negative [BORROWS].
 */
void z_neg(const OriorExactInteger *value, OriorExactInteger *result);

/**
 * @brief Ten raised to a power.
 *
 * @param[in]  power  The power, at least zero.
 * @param[out] result The value [BORROWS].
 */
void z_ten_to(embed_i32 power, OriorExactInteger *result);

/**
 * @brief Two raised to a power.
 *
 * @param[in]  power  The power, at least zero.
 * @param[out] result The value [BORROWS].
 */
void z_two_to(embed_i64 power, OriorExactInteger *result);

/**
 * @brief The count of bits of the magnitude of an integer. Zero has none.
 *
 * @param[in] value The integer [BORROWS].
 * @return          The count.
 */
embed_i64 z_bit_length(const OriorExactInteger *value);

/**
 * @brief The greatest common divisor of the magnitudes of two integers.
 *
 * @param[in]  left   First integer [BORROWS].
 * @param[in]  right  Second integer [BORROWS].
 * @param[out] result The divisor [BORROWS].
 */
void z_gcd(const OriorExactInteger *left, const OriorExactInteger *right, OriorExactInteger *result);

/**
 * @brief The quotient of a division with no remainder.
 *
 * @param[in]  numerator The dividend [BORROWS].
 * @param[in]  divisor   The divisor [BORROWS].
 * @param[out] quotient  The quotient [BORROWS].
 */
void z_div_exact(const OriorExactInteger *numerator, const OriorExactInteger *divisor, OriorExactInteger *quotient);

/**
 * @brief floor(sqrt(value)) for an integer of at least zero, by integer Newton steps.
 *
 * @param[in]  value  The integer [BORROWS].
 * @param[out] result The root [BORROWS].
 */
void z_isqrt(const OriorExactInteger *value, OriorExactInteger *result);

/**
 * @brief Writes the decimal text of an integer to a stream.
 *
 * @param[in] value The integer [BORROWS].
 * @param[in] out   The stream [BORROWS].
 */
void z_print(const OriorExactInteger *value, PlatformFile *out);

/**
 * @brief Writes the decimal text of an integer into a buffer.
 *
 * @param[in]  value    The integer [BORROWS].
 * @param[out] text     The buffer [BORROWS].
 * @param[in]  capacity Bytes of the buffer.
 */
void z_text(const OriorExactInteger *value, char *text, embed_word capacity);

/* ---------------------------------------------------------------- decimal pairs */

/**
 * @brief The pair of a numerator at places, with the zeros at the end dropped.
 *
 * @param[in]  numerator The numerator [BORROWS].
 * @param[in]  places    The places.
 * @param[out] pair      The pair [BORROWS].
 */
void pair_make(const OriorExactInteger *numerator, embed_i32 places, DecimalPair *pair);

/**
 * @brief The pair of a machine integer at places.
 *
 * @param[in]  numerator The numerator.
 * @param[in]  places    The places.
 * @param[out] pair      The pair [BORROWS].
 */
void pair_small(embed_i64 numerator, embed_i32 places, DecimalPair *pair);

/**
 * @brief Two pairs brought to one count of places.
 *
 * @param[in]  left        First pair [BORROWS].
 * @param[in]  right       Second pair [BORROWS].
 * @param[out] left_value  The numerator of the first at the common places [BORROWS].
 * @param[out] right_value The numerator of the second at the common places [BORROWS].
 * @return                 The common places.
 */
embed_i32 pair_common(const DecimalPair *left, const DecimalPair *right, OriorExactInteger *left_value,
                      OriorExactInteger *right_value);

/**
 * @brief The sum of two pairs.
 *
 * @param[in]  left   First addend [BORROWS].
 * @param[in]  right  Second addend [BORROWS].
 * @param[out] result The sum [BORROWS].
 */
void pair_plus(const DecimalPair *left, const DecimalPair *right, DecimalPair *result);

/**
 * @brief The difference of two pairs.
 *
 * @param[in]  left   The minuend [BORROWS].
 * @param[in]  right  The subtrahend [BORROWS].
 * @param[out] result The difference [BORROWS].
 */
void pair_minus(const DecimalPair *left, const DecimalPair *right, DecimalPair *result);

/**
 * @brief Half a pair.
 *
 * @param[in]  value  The pair [BORROWS].
 * @param[out] result The half [BORROWS].
 */
void pair_half(const DecimalPair *value, DecimalPair *result);

/**
 * @brief Twice a pair.
 *
 * @param[in]  value  The pair [BORROWS].
 * @param[out] result Twice it [BORROWS].
 */
void pair_twice(const DecimalPair *value, DecimalPair *result);

/**
 * @brief The midpoint of two pairs.
 *
 * @param[in]  left   First pair [BORROWS].
 * @param[in]  right  Second pair [BORROWS].
 * @param[out] result The midpoint [BORROWS].
 */
void pair_middle(const DecimalPair *left, const DecimalPair *right, DecimalPair *result);

/**
 * @brief Whether the first pair is below the second.
 *
 * @param[in] left  First pair [BORROWS].
 * @param[in] right Second pair [BORROWS].
 * @return          1 where left < right, else 0.
 */
int pair_below(const DecimalPair *left, const DecimalPair *right);

/**
 * @brief Whether two pairs are equal.
 *
 * @param[in] left  First pair [BORROWS].
 * @param[in] right Second pair [BORROWS].
 * @return          1 where they are equal.
 */
int pair_equal(const DecimalPair *left, const DecimalPair *right);

/**
 * @brief The order of two pairs as written: by their places, and then by their numerators.
 *
 * @param[in] left  First pair [BORROWS].
 * @param[in] right Second pair [BORROWS].
 * @return          -1, 0 or 1. 0 where pair_equal answers 1.
 * @note The order is total, for a sort and a search by halves. It is not the order of the values: 0.5 and 0.50
 *       are two pairs.
 */
int pair_order(const DecimalPair *left, const DecimalPair *right);

/**
 * @brief Reads plain decimal text into a pair, with the zeros at the end dropped.
 *
 * @param[in]  text The text [BORROWS].
 * @param[out] pair The pair [BORROWS].
 */
void pair_units(const char *text, DecimalPair *pair);

/**
 * @brief Writes a pair at a count of places, cut toward minus infinity, as whole.part, into a buffer.
 *
 * @param[in]  value    The pair [BORROWS].
 * @param[in]  places   The places to show.
 * @param[out] text     The buffer [BORROWS].
 * @param[in]  capacity Bytes of the buffer.
 */
void pair_text(const DecimalPair *value, embed_i32 places, char *text, embed_word capacity);

/**
 * @brief Writes a pair at a count of places, cut toward minus infinity, as whole.part.
 *
 * @param[in] value  The pair [BORROWS].
 * @param[in] places The places to show.
 * @param[in] out    The stream [BORROWS].
 */
void pair_print(const DecimalPair *value, embed_i32 places, PlatformFile *out);

/* ---------------------------------------------------------------- the natural constants */

/** @brief The kind of a natural constant. */
typedef enum
{
    ZETA_CONSTANT_PI = 0, /**< pi, with no argument. */
    ZETA_CONSTANT_LN = 1  /**< The natural log of its argument. */
} ZetaConstantKind;

/** @brief The key of a natural constant: its kind, its argument and its places. */
typedef struct
{
    ZetaConstantKind kind;      /**< The kind. */
    OriorExactInteger argument; /**< The argument of a log, and zero for pi. */
    embed_i32 places;           /**< The places. */
} ZetaConstantKey;

/**
 * @brief The key of a constant with an argument that fits a machine integer.
 *
 * @param[in] kind     The kind.
 * @param[in] argument The argument of a log, and zero for pi.
 * @param[in] places   The places.
 * @return             The key.
 */
ZetaConstantKey zeta_constant_key(ZetaConstantKind kind, embed_i64 argument, embed_i32 places);

/**
 * @brief The constants that the program keeps for its run. The program states them once, before its first call of
 *        zeta_pi, zeta_ln or zeta_ln_big.
 *
 * @note The call takes one table at the count, sorts it once, and later calls search it by halves. The first call
 *       that asks for a stated key fills its value, and the later calls read it. A call computes an unstated key
 *       each time, and keeps nothing.
 * @note A second call stops the program.
 *
 * @param[in] keys  The keys [BORROWS].
 * @param[in] count How many keys.
 */
void zeta_constants_stated(const ZetaConstantKey *keys, embed_word count);

/** @brief A range of constants at one count of places: pi, and ln n for each n from 1 to the top. */
typedef struct
{
    embed_i32 places; /**< The places. */
    embed_i64 top;    /**< The last n of the logs, zero for pi alone. */
} ZetaConstantRange;

/**
 * @brief zeta_constants_stated over the keys of each range.
 *
 * @param[in] ranges The ranges [BORROWS].
 * @param[in] count  How many ranges.
 */
void zeta_constant_ranges_stated(const ZetaConstantRange *ranges, embed_word count);

/**
 * @brief floor(pi * 10^places), by the identities of Machin and Euler, which must agree.
 *
 * @param[in]  places The places.
 * @param[out] result The value [BORROWS].
 */
void zeta_pi(embed_i32 places, OriorExactInteger *result);

/**
 * @brief ln n * 10^places, by two series that must agree: k ln 2 plus an artanh, and j ln 3 plus another.
 *
 * @param[in]  n      The argument, at least one.
 * @param[in]  places The places.
 * @param[out] result The value [BORROWS].
 */
void zeta_ln(embed_i64 n, embed_i32 places, OriorExactInteger *result);

/**
 * @brief The cosine and the sine of y, each times 10^digits, with y reduced to [-pi, pi) by whole turns.
 *
 * @param[in]  y      The angle times 10^digits [BORROWS].
 * @param[in]  digits The places.
 * @param[out] cosine The cosine [BORROWS].
 * @param[out] sine   The sine [BORROWS].
 */
void zeta_cos_sin(const OriorExactInteger *y, embed_i32 digits, OriorExactInteger *cosine, OriorExactInteger *sine);

/** @brief A reduced rational number. */
typedef struct
{
    OriorExactInteger top;   /**< The numerator. */
    OriorExactInteger under; /**< The denominator. */
} ZetaRational;

/**
 * @brief B_2k / (2k)! as a reduced pair, the Bernoulli numbers by the standard recurrence.
 *
 * @param[in]  k      The half index.
 * @param[out] result The value [BORROWS].
 */
void zeta_bernoulli(embed_i64 k, ZetaRational *result);

/**
 * @brief floor(scale * arctan(1 / denominator)), by the series of terms with alternate signs, in integers.
 *
 * @param[in]  denominator The reciprocal of the argument.
 * @param[in]  scale       The scale [BORROWS].
 * @param[out] result      The value [BORROWS].
 */
void zeta_arctan_inverse(embed_i64 denominator, const OriorExactInteger *scale, OriorExactInteger *result);

/**
 * @brief pi by the identity of Machin, pi = 16 arctan(1/5) - 4 arctan(1/239), times the scale.
 *
 * @param[in]  scale  The scale [BORROWS].
 * @param[out] result The value [BORROWS].
 */
void zeta_pi_machin(const OriorExactInteger *scale, OriorExactInteger *result);

/**
 * @brief pi by the identity of Euler, pi = 4 (arctan(1/2) + arctan(1/3)), times the scale.
 *
 * @param[in]  scale  The scale [BORROWS].
 * @param[out] result The value [BORROWS].
 */
void zeta_pi_euler(const OriorExactInteger *scale, OriorExactInteger *result);

/**
 * @brief ln n * 10^places for an exact integer n of at least one, by the same two series as zeta_ln.
 *
 * @param[in]  n      The argument [BORROWS].
 * @param[in]  places The places.
 * @param[out] result The value [BORROWS].
 */
void zeta_ln_big(const OriorExactInteger *n, embed_i32 places, OriorExactInteger *result);

/**
 * @brief Whether [low, high] meets the bracket of a published value, half a unit in its last place.
 *
 * @param[in] low       The lower end [BORROWS].
 * @param[in] high      The upper end [BORROWS].
 * @param[in] published The published text [BORROWS].
 * @return              1 where they meet.
 */
int pair_holds(const DecimalPair *low, const DecimalPair *high, const char *published);

/* ---------------------------------------------------------------- zeta */

/**
 * @brief The two routes at a point: N and 2N, each at places + ZETA_GUARD, with the guard dropped.
 *
 * @param[in]  point    The point [BORROWS].
 * @param[in]  places   The places.
 * @param[in]  n_sum    The cut N of the first route.
 * @param[in]  integral 1 to keep the integral of the rest, 0 to drop it.
 * @param[out] values   Eight values: Re, Im, Re', Im' of the first route, then of the second [BORROWS].
 * @note This reads each value toward zero, as its sign times the floor of its size.
 */
void zeta_routes(const ZetaPoint *point, embed_i32 places, embed_i64 n_sum, int integral, OriorExactInteger values[8]);

/**
 * @brief How far apart the two routes land at a cut, in units of the last place.
 *
 * @param[in]  point    The point [BORROWS].
 * @param[in]  places   The places.
 * @param[in]  n_sum    The cut.
 * @param[in]  integral 1 to keep the integral of the rest, 0 to drop it.
 * @param[out] gap      The gap [BORROWS].
 * @param[out] value    Re and Im of the first route [BORROWS].
 */
void zeta_gap(const ZetaPoint *point, embed_i32 places, embed_i64 n_sum, int integral, OriorExactInteger *gap,
              OriorExactInteger value[2]);

/**
 * @brief Zeta where the two routes agree at the places. N doubles while they do not.
 *
 * @param[in]  point  The point [BORROWS].
 * @param[in]  places The places.
 * @param[out] value  Re and Im [BORROWS].
 * @param[out] gaps   The gap at each N, from N = 1 [BORROWS]. 64 entries.
 * @param[out] count  How many gaps [BORROWS].
 * @return            The cut N at which the routes agree.
 */
embed_i64 zeta_agreed_value(const ZetaPoint *point, embed_i32 places, OriorExactInteger value[2],
                            OriorExactInteger gaps[64], embed_word *count);

/* ---------------------------------------------------------------- exact rationals */

/**
 * @brief The reduced rational top / under, with a positive denominator.
 *
 * @param[in]  top    The numerator [BORROWS].
 * @param[in]  under  The denominator. It is not zero [BORROWS].
 * @param[out] result The rational [BORROWS].
 */
void rational_make(const OriorExactInteger *top, const OriorExactInteger *under, ZetaRational *result);

/**
 * @brief The reduced rational of two machine integers.
 *
 * @param[in]  top    The numerator.
 * @param[in]  under  The denominator. It is not zero.
 * @param[out] result The rational [BORROWS].
 */
void rational_small(embed_i64 top, embed_i64 under, ZetaRational *result);

/**
 * @brief The sum of two rationals.
 *
 * @param[in]  left   First addend [BORROWS].
 * @param[in]  right  Second addend [BORROWS].
 * @param[out] result The sum [BORROWS].
 */
void rational_add(const ZetaRational *left, const ZetaRational *right, ZetaRational *result);

/**
 * @brief The difference of two rationals.
 *
 * @param[in]  left   The minuend [BORROWS].
 * @param[in]  right  The subtrahend [BORROWS].
 * @param[out] result The difference [BORROWS].
 */
void rational_sub(const ZetaRational *left, const ZetaRational *right, ZetaRational *result);

/**
 * @brief The product of two rationals.
 *
 * @param[in]  left   First factor [BORROWS].
 * @param[in]  right  Second factor [BORROWS].
 * @param[out] result The product [BORROWS].
 */
void rational_mul(const ZetaRational *left, const ZetaRational *right, ZetaRational *result);

/**
 * @brief The quotient of two rationals.
 *
 * @param[in]  left   The dividend [BORROWS].
 * @param[in]  right  The divisor, not zero [BORROWS].
 * @param[out] result The quotient [BORROWS].
 */
void rational_div(const ZetaRational *left, const ZetaRational *right, ZetaRational *result);

/**
 * @brief Orders two rationals.
 *
 * @param[in] left  First rational [BORROWS].
 * @param[in] right Second rational [BORROWS].
 * @return          -1, 0 or 1.
 */
int rational_cmp(const ZetaRational *left, const ZetaRational *right);

/**
 * @brief A rational as the nearest double, ties to even, as float() of Python rounds a Fraction.
 *
 * @param[in] value The rational [BORROWS].
 * @return          The double.
 */
double rational_to_double(const ZetaRational *value);

/**
 * @brief A rational as Python prints a Fraction: top, or top/under.
 *
 * @param[in]  value    The rational [BORROWS].
 * @param[out] text     The buffer [BORROWS].
 * @param[in]  capacity Bytes of the buffer.
 */
void rational_text(const ZetaRational *value, char *text, embed_word capacity);

/**
 * @brief n^-s = exp(-sigma ln n) (cos(t ln n) - i sin(t ln n)) at the places.
 *
 * @note The values include the derivative of n^-s in s, -ln n n^-s.
 *
 * @param[in]  n      The base.
 * @param[in]  point  The point s [BORROWS].
 * @param[in]  digits The places.
 * @param[out] out    Re, Im, Re', Im' [BORROWS].
 */
void zeta_power_minus_s(embed_i64 n, const ZetaPoint *point, embed_i32 digits, OriorExactInteger out[4]);

/**
 * @brief What a run of powers n^-s at one count of places holds: ln n for each n that it reads, pi and ln 2.
 *
 * @note A loop over n begins a walk, reads each power through it, and ends it. The walk reads pi and ln 2 once, and
 *       each ln n once.
 */
typedef struct
{
    PlatformArray logs;          /**< ln n times 10^digits at index n - 1, on the movable tier. */
    OriorExactInteger half_turn; /**< pi times 10^digits. */
    OriorExactInteger ln_two;    /**< ln 2 times 10^digits. */
    embed_i32 digits;            /**< The places. */
} ZetaPowerWalk;

/**
 * @brief Begins a walk at the places: its pi and ln 2, and no logs.
 *
 * @param[out] walk   The walk [BORROWS].
 * @param[in]  digits The places.
 */
void zeta_power_walk_begun(ZetaPowerWalk *walk, embed_i32 digits);

/**
 * @brief Grows the logs of a walk to ln n for each n from 1 to a count.
 *
 * @param[in,out] walk  The walk [BORROWS].
 * @param[in]     count The count.
 */
void zeta_power_walk_grown(ZetaPowerWalk *walk, embed_i64 count);

/**
 * @brief zeta_power_minus_s at the places of a walk, with ln n, pi and ln 2 from the walk.
 *
 * @param[in,out] walk  The walk [BORROWS].
 * @param[in]     n     The base, at least one.
 * @param[in]     point The point s [BORROWS].
 * @param[out]    out   Re, Im, Re', Im' [BORROWS].
 */
void zeta_power_walked(ZetaPowerWalk *walk, embed_i64 n, const ZetaPoint *point, OriorExactInteger out[4]);

/**
 * @brief zeta_power_minus_s from ln n that the caller holds, with pi and ln 2 from a walk at the places of the log.
 *
 * @param[in]  walk  The walk, which this call reads and does not grow [BORROWS].
 * @param[in]  log   ln n times 10^digits [BORROWS].
 * @param[in]  point The point s [BORROWS].
 * @param[out] out   Re, Im, Re', Im' [BORROWS].
 */
void zeta_power_of_log(const ZetaPowerWalk *walk, const OriorExactInteger *log, const ZetaPoint *point,
                       OriorExactInteger out[4]);

/**
 * @brief Ends a walk and gives back its logs.
 *
 * @param[in,out] walk The walk [BORROWS].
 */
void zeta_power_walk_ended(ZetaPowerWalk *walk);

/**
 * @brief The floor sum of (n/d)^(2k+1) / (2k+1) at the scale, for 0 <= n/d < 1.
 *
 * @param[in]  numerator   The numerator n [BORROWS].
 * @param[in]  denominator The denominator d [BORROWS].
 * @param[in]  scale       The scale [BORROWS].
 * @param[out] result      The value [BORROWS].
 */
void zeta_artanh(const OriorExactInteger *numerator, const OriorExactInteger *denominator,
                 const OriorExactInteger *scale, OriorExactInteger *result);

/**
 * @brief ln 2 = 2 artanh(1/3) = 2 sum over k of 1 / ((2k + 1) 3^(2k + 1)), times the scale.
 *
 * @param[in]  scale  The scale [BORROWS].
 * @param[out] result The value [BORROWS].
 */
void zeta_ln_two_artanh(const OriorExactInteger *scale, OriorExactInteger *result);

#endif
