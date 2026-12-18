// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file zeta_exact.c
 * @brief The exact arithmetic of the zeta examples. zeta_exact.h states each rule.
 */
#include "zeta_exact.h"
#include "../../../includes/arith/arith.h"
#include "../../../includes/error_frame/error_note.h"
#include "../../../includes/platform/platform.h"
#include "embed_types.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

/** @brief The table of zeta zeros of Odlyzko, zeros1: the first forty ordinates as printed there. */
const char *const ZETA_PUBLISHED_ZEROS[40] = {
    "14.134725142",  "21.022039639",  "25.010857580",  "30.424876126",  "32.935061588",  "37.586178159",
    "40.918719012",  "43.327073281",  "48.005150881",  "49.773832478",  "52.970321478",  "56.446247697",
    "59.347044003",  "60.831778525",  "65.112544048",  "67.079810529",  "69.546401711",  "72.067157674",
    "75.704690699",  "77.144840069",  "79.337375020",  "82.910380854",  "84.735492981",  "87.425274613",
    "88.809111208",  "92.491899271",  "94.651344041",  "95.870634228",  "98.831194218",  "101.317851006",
    "103.725538040", "105.446623052", "107.168611184", "111.029535543", "111.874659177", "114.320220915",
    "116.226680321", "118.790782866", "121.370125002", "122.946829294"};

/* ---------------------------------------------------------------- integers */

void zeta_require(OriorExactStatus status, const char *what)
{
    if (status != ORIOR_EXACT_OK)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  the exact ");
            mmgr_line_put(&engine_note.line, what);
            mmgr_line_put(&engine_note.line, " failed with status ");
            mmgr_line_decimal_signed(&engine_note.line, (int)status);
            mmgr_line_put(&engine_note.line, ". The value does not fit the width.");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_process_ended(2);
    }
}

void zeta_stop(const char *message)
{
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  ");
        mmgr_line_put(&engine_note.line, message);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    platform_process_ended(2);
}

/**
 * @brief Stops the program where an allocation fails, else returns the block.
 *
 * @param[in] block The block [OWNS].
 * @return          The same block [OWNS].
 */
static void *zeta_memory(void *block)
{
    if (block == NULL)
    {
        zeta_stop("out of memory");
    }
    return block;
}

void z_set(OriorExactInteger *value, embed_i64 number)
{
    orior_exact_zero(value);
    if (number == 0)
    {
        return;
    }
    // The unsigned negation holds the magnitude of every int64_t, INT64_MIN included.
    const embed_u64 magnitude = (number < 0) ? (0u - (embed_u64)number) : (embed_u64)number;
    // Each limb holds 32 bits of the magnitude. The mask and the shift keep each part in range.
    value->limb[0] = (embed_u32)(magnitude & 0xFFFFFFFFu);
    value->limb[1] = (embed_u32)(magnitude >> 32u);
    value->sign = (number < 0) ? -1 : 1;
}

embed_i64 z_small(const OriorExactInteger *value)
{
    for (size_t at = 2u; at < ORIOR_EXACT_LIMBS; at += 1u)
    {
        if (value->limb[at] != 0u)
        {
            zeta_stop("a value does not fit a machine integer");
        }
    }
    const embed_u64 magnitude = ((embed_u64)value->limb[1] << 32u) | (embed_u64)value->limb[0];
    if (magnitude > (embed_u64)0x7FFFFFFFFFFFFFFFLL)
    {
        zeta_stop("a value does not fit a machine integer");
    }
    // The magnitude is at most INT64_MAX, and the signed value fits.
    return (value->sign < 0) ? -(embed_i64)magnitude : (embed_i64)magnitude;
}

void z_add(const OriorExactInteger *left, const OriorExactInteger *right, OriorExactInteger *result)
{
    zeta_require(orior_exact_add(left, right, result), "add");
}

void z_sub(const OriorExactInteger *left, const OriorExactInteger *right, OriorExactInteger *result)
{
    zeta_require(orior_exact_subtract(left, right, result), "subtract");
}

void z_mul(const OriorExactInteger *left, const OriorExactInteger *right, OriorExactInteger *result)
{
    zeta_require(orior_exact_multiply(left, right, result), "multiply");
}

void z_mul_small(const OriorExactInteger *value, embed_i64 factor, OriorExactInteger *result)
{
    OriorExactInteger other;
    z_set(&other, factor);
    z_mul(value, &other, result);
}

void z_floor_div(const OriorExactInteger *numerator, const OriorExactInteger *divisor, OriorExactInteger *quotient)
{
    OriorExactInteger remainder;
    zeta_require(orior_exact_divide(numerator, divisor, quotient, &remainder), "division");
    if ((remainder.sign != 0) && (remainder.sign != divisor->sign))
    {
        OriorExactInteger one;
        z_set(&one, 1);
        z_sub(quotient, &one, quotient);
    }
}

void z_mod(const OriorExactInteger *numerator, const OriorExactInteger *divisor, OriorExactInteger *remainder)
{
    OriorExactInteger quotient;
    zeta_require(orior_exact_divide(numerator, divisor, &quotient, remainder), "division");
    if ((remainder->sign != 0) && (remainder->sign != divisor->sign))
    {
        z_add(remainder, divisor, remainder);
    }
}

int z_cmp(const OriorExactInteger *left, const OriorExactInteger *right)
{
    return orior_exact_compare(left, right);
}

void z_abs(const OriorExactInteger *value, OriorExactInteger *result)
{
    *result = *value;
    if (result->sign < 0)
    {
        result->sign = 1;
    }
}

void z_neg(const OriorExactInteger *value, OriorExactInteger *result)
{
    *result = *value;
    result->sign = -result->sign;
}

void z_ten_to(embed_i32 power, OriorExactInteger *result)
{
    if (power < 0)
    {
        zeta_stop("a negative power of ten");
    }
    z_set(result, 1);
    // The power is at least zero, and fits a uint32_t.
    zeta_require(orior_exact_scale_by_ten(result, (embed_u32)power), "scale");
}

void z_two_to(embed_i64 power, OriorExactInteger *result)
{
    if ((power < 0) || ((embed_u64)power >= (embed_u64)ORIOR_EXACT_BITS))
    {
        zeta_stop("a power of two does not fit the width");
    }
    orior_exact_zero(result);
    // The power is in range, and the limb index and the bit within the limb follow from it.
    result->limb[(size_t)power / 32u] = (embed_u32)1u << ((embed_u32)power % 32u);
    result->sign = 1;
}

embed_i64 z_bit_length(const OriorExactInteger *value)
{
    for (size_t at = ORIOR_EXACT_LIMBS; at > 0u; at -= 1u)
    {
        embed_u32 word = value->limb[at - 1u];
        if (word != 0u)
        {
            embed_i64 bits = 0;
            while (word != 0u)
            {
                bits += 1;
                word >>= 1u;
            }
            // The limb count is far below INT64_MAX / 32.
            return ((embed_i64)(at - 1u) * 32) + bits;
        }
    }
    return 0;
}

void z_gcd(const OriorExactInteger *left, const OriorExactInteger *right, OriorExactInteger *result)
{
    zeta_require(orior_exact_gcd(left, right, result), "gcd");
}

void z_div_exact(const OriorExactInteger *numerator, const OriorExactInteger *divisor, OriorExactInteger *quotient)
{
    zeta_require(orior_exact_divide_exact(numerator, divisor, quotient), "exact division");
}

void z_isqrt(const OriorExactInteger *value, OriorExactInteger *result)
{
    if (value->sign < 0)
    {
        zeta_stop("integer square root of a negative number");
    }
    OriorExactInteger two;
    z_set(&two, 2);
    if (z_cmp(value, &two) < 0)
    {
        *result = *value;
        return;
    }
    OriorExactInteger guess;
    z_two_to((z_bit_length(value) + 1) / 2, &guess);
    for (;;)
    {
        OriorExactInteger share;
        z_floor_div(value, &guess, &share);
        OriorExactInteger stepped;
        z_add(&guess, &share, &stepped);
        z_floor_div(&stepped, &two, &stepped);
        if (z_cmp(&stepped, &guess) >= 0)
        {
            *result = guess;
            return;
        }
        guess = stepped;
    }
}

void z_text(const OriorExactInteger *value, char *text, size_t capacity)
{
    if (value->sign == 0)
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(text, capacity);
            mmgr_line_put(&buffer_line, "0");
            (void)mmgr_line_finish(&buffer_line);
        }
        return;
    }
    enum
    {
        CHUNKS = 4096
    };
    static embed_u32 chunk[CHUNKS];
    size_t chunks = 0u;
    OriorExactInteger rest;
    z_abs(value, &rest);
    OriorExactInteger billion;
    z_set(&billion, 1000000000);
    while (rest.sign != 0)
    {
        OriorExactInteger quotient;
        OriorExactInteger remainder;
        zeta_require(orior_exact_divide(&rest, &billion, &quotient, &remainder), "division");
        if (chunks >= CHUNKS)
        {
            zeta_stop("a number is too long to print");
        }
        chunk[chunks] = remainder.limb[0];
        chunks += 1u;
        rest = quotient;
    }
    size_t used = 0u;
    if (value->sign < 0)
    {
        VerbaLinea formed_line_1 = mmgr_line_over(text + used, capacity - used);
        mmgr_line_put(&formed_line_1, "-");
        (void)mmgr_line_finish(&formed_line_1);
        used += (size_t)(int)formed_line_1.at;
    }
    VerbaLinea formed_line_2 = mmgr_line_over(text + used, capacity - used);
    mmgr_line_decimal(&formed_line_2, (unsigned)chunk[chunks - 1u], 1u);
    (void)mmgr_line_finish(&formed_line_2);
    used += (size_t)(int)formed_line_2.at;
    for (size_t at = chunks - 1u; (at > 0u) && (used < capacity); at -= 1u)
    {
        VerbaLinea formed_line_3 = mmgr_line_over(text + used, capacity - used);
        mmgr_line_decimal(&formed_line_3, (unsigned)chunk[at - 1u], 9u);
        (void)mmgr_line_finish(&formed_line_3);
        used += (size_t)(int)formed_line_3.at;
    }
}

void z_print(const OriorExactInteger *value, PlatformFile *out)
{
    static char text[40000];
    z_text(value, text, sizeof(text));
    platform_file_text_put(text, out);
}

/* ---------------------------------------------------------------- decimal pairs */

void pair_make(const OriorExactInteger *numerator, embed_i32 places, DecimalPair *pair)
{
    if (numerator->sign == 0)
    {
        orior_exact_zero(&pair->numerator);
        pair->places = 0;
        return;
    }
    OriorExactInteger value = *numerator;
    OriorExactInteger ten;
    z_set(&ten, 10);
    embed_i32 retained = places;
    while (retained > 0)
    {
        OriorExactInteger quotient;
        OriorExactInteger remainder;
        zeta_require(orior_exact_divide(&value, &ten, &quotient, &remainder), "division");
        if (remainder.sign != 0)
        {
            break;
        }
        value = quotient;
        retained -= 1;
    }
    pair->numerator = value;
    pair->places = retained;
}

void pair_small(embed_i64 numerator, embed_i32 places, DecimalPair *pair)
{
    OriorExactInteger value;
    z_set(&value, numerator);
    pair_make(&value, places, pair);
}

embed_i32 pair_common(const DecimalPair *left, const DecimalPair *right, OriorExactInteger *left_value,
                      OriorExactInteger *right_value)
{
    const embed_i32 places = (left->places > right->places) ? left->places : right->places;
    *left_value = left->numerator;
    *right_value = right->numerator;
    // Each difference is at least zero, and fits a uint32_t.
    zeta_require(orior_exact_scale_by_ten(left_value, (embed_u32)(places - left->places)), "scale");
    zeta_require(orior_exact_scale_by_ten(right_value, (embed_u32)(places - right->places)), "scale");
    return places;
}

void pair_plus(const DecimalPair *left, const DecimalPair *right, DecimalPair *result)
{
    OriorExactInteger first;
    OriorExactInteger second;
    const embed_i32 places = pair_common(left, right, &first, &second);
    z_add(&first, &second, &first);
    pair_make(&first, places, result);
}

void pair_minus(const DecimalPair *left, const DecimalPair *right, DecimalPair *result)
{
    OriorExactInteger first;
    OriorExactInteger second;
    const embed_i32 places = pair_common(left, right, &first, &second);
    z_sub(&first, &second, &first);
    pair_make(&first, places, result);
}

void pair_half(const DecimalPair *value, DecimalPair *result)
{
    OriorExactInteger numerator;
    z_mul_small(&value->numerator, 5, &numerator);
    pair_make(&numerator, value->places + 1, result);
}

void pair_twice(const DecimalPair *value, DecimalPair *result)
{
    OriorExactInteger numerator;
    z_mul_small(&value->numerator, 2, &numerator);
    pair_make(&numerator, value->places, result);
}

void pair_middle(const DecimalPair *left, const DecimalPair *right, DecimalPair *result)
{
    DecimalPair sum;
    pair_plus(left, right, &sum);
    pair_half(&sum, result);
}

int pair_below(const DecimalPair *left, const DecimalPair *right)
{
    OriorExactInteger first;
    OriorExactInteger second;
    (void)pair_common(left, right, &first, &second);
    return z_cmp(&first, &second) < 0;
}

int pair_equal(const DecimalPair *left, const DecimalPair *right)
{
    return (left->places == right->places) && orior_exact_equal(&left->numerator, &right->numerator);
}

int pair_order(const DecimalPair *left, const DecimalPair *right)
{
    if (left->places != right->places)
    {
        return (left->places < right->places) ? -1 : 1;
    }
    return z_cmp(&left->numerator, &right->numerator);
}

void pair_units(const char *text, DecimalPair *pair)
{
    OriorExactInteger value;
    orior_exact_zero(&value);
    OriorExactInteger ten;
    z_set(&ten, 10);
    int negative = 0;
    embed_i32 places = 0;
    int after = 0;
    int digits = 0;
    const char *at = text + EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                       .other = " \t");
    if ((*at == '+') || (*at == '-'))
    {
        negative = *at == '-';
        at += 1;
    }
    for (; *at != '\0'; at += 1)
    {
        if (*at == '.')
        {
            if (after)
            {
                zeta_stop("decimal text with two points");
            }
            after = 1;
            continue;
        }
        // Explicit cast reads the byte as its code point
        if (!EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)*at))
        {
            zeta_stop("text that is not plain decimal");
        }
        OriorExactInteger digit;
        z_set(&digit, *at - '0');
        z_mul(&value, &ten, &value);
        z_add(&value, &digit, &value);
        digits += 1;
        places += after ? 1 : 0;
    }
    if (digits == 0)
    {
        zeta_stop("decimal text with no digit");
    }
    if (negative)
    {
        value.sign = -value.sign;
    }
    pair_make(&value, places, pair);
}

void pair_text(const DecimalPair *value, embed_i32 places, char *text, size_t capacity)
{
    OriorExactInteger scaled = value->numerator;
    zeta_require(orior_exact_scale_by_ten(&scaled, (embed_u32)places), "scale");
    OriorExactInteger under;
    z_ten_to(value->places, &under);
    z_floor_div(&scaled, &under, &scaled);
    OriorExactInteger unit;
    z_ten_to(places, &unit);
    OriorExactInteger whole;
    OriorExactInteger part;
    z_floor_div(&scaled, &unit, &whole);
    z_mod(&scaled, &unit, &part);
    static char whole_text[4096];
    static char part_text[4096];
    z_text(&whole, whole_text, sizeof(whole_text));
    z_text(&part, part_text, sizeof(part_text));
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = part_text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    // The places are at least zero here, and the pad count fits an int.
    const int pad = (length < (size_t)places) ? (int)((size_t)places - length) : 0;
    if (pad == 0)
    {
        VerbaLinea buffer_line = mmgr_line_over(text, capacity);
        mmgr_line_put(&buffer_line, whole_text);
        mmgr_line_put(&buffer_line, ".");
        mmgr_line_put(&buffer_line, part_text);
        (void)mmgr_line_finish(&buffer_line);
    }
    else
    {
        VerbaLinea formed_line_4 = mmgr_line_over(text, capacity);
        mmgr_line_put(&formed_line_4, whole_text);
        mmgr_line_put(&formed_line_4, ".");
        (void)mmgr_line_finish(&formed_line_4);
        size_t used = (size_t)(int)formed_line_4.at;
        for (int count = 0; (count < pad) && (used + 1u < capacity); count += 1)
        {
            text[used] = '0';
            used += 1u;
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(text + used, capacity - used);
            mmgr_line_put(&buffer_line, part_text);
            (void)mmgr_line_finish(&buffer_line);
        }
    }
}

void pair_print(const DecimalPair *value, embed_i32 places, PlatformFile *out)
{
    static char text[8192];
    pair_text(value, places, text, sizeof(text));
    platform_file_text_put(text, out);
}

int pair_holds(const DecimalPair *low, const DecimalPair *high, const char *published)
{
    DecimalPair value;
    pair_units(published, &value);
    DecimalPair unit;
    pair_small(5, value.places + 1, &unit);
    DecimalPair top;
    DecimalPair bottom;
    pair_plus(&value, &unit, &top);
    pair_minus(&value, &unit, &bottom);
    return !pair_below(&top, low) && !pair_below(high, &bottom);
}

/* ---------------------------------------------------------------- the natural constants */

/**
 * @brief floor(scale * arctan(1 / denominator)), by the series of terms with alternate signs, in integers.
 *
 * @param[in]  denominator The reciprocal of the argument.
 * @param[in]  scale       The scale [BORROWS].
 * @param[out] result      The value [BORROWS].
 * @note Each term is an exact integer division of the scale. The walk stops when the running power floors to zero.
 */
void zeta_arctan_inverse(embed_i64 denominator, const OriorExactInteger *scale, OriorExactInteger *result)
{
    orior_exact_zero(result);
    OriorExactInteger under;
    z_set(&under, denominator);
    OriorExactInteger power;
    z_floor_div(scale, &under, &power);
    OriorExactInteger squared;
    z_set(&squared, denominator * denominator);
    for (embed_i64 step = 0; power.sign != 0; step += 1)
    {
        OriorExactInteger odd;
        z_set(&odd, (2 * step) + 1);
        OriorExactInteger term;
        z_floor_div(&power, &odd, &term);
        if ((step % 2) == 0)
        {
            z_add(result, &term, result);
        }
        else
        {
            z_sub(result, &term, result);
        }
        z_floor_div(&power, &squared, &power);
    }
}

/**
 * @brief pi by the identity of Machin, pi = 16 arctan(1/5) - 4 arctan(1/239), times the scale.
 *
 * @param[in]  scale  The scale [BORROWS].
 * @param[out] result The value [BORROWS].
 */
void zeta_pi_machin(const OriorExactInteger *scale, OriorExactInteger *result)
{
    OriorExactInteger fifth;
    OriorExactInteger part;
    zeta_arctan_inverse(5, scale, &fifth);
    zeta_arctan_inverse(239, scale, &part);
    z_mul_small(&fifth, 16, &fifth);
    z_mul_small(&part, 4, &part);
    z_sub(&fifth, &part, result);
}

/**
 * @brief pi by the identity of Euler, pi = 4 (arctan(1/2) + arctan(1/3)), times the scale.
 *
 * @param[in]  scale  The scale [BORROWS].
 * @param[out] result The value [BORROWS].
 */
void zeta_pi_euler(const OriorExactInteger *scale, OriorExactInteger *result)
{
    OriorExactInteger half;
    OriorExactInteger third;
    zeta_arctan_inverse(2, scale, &half);
    zeta_arctan_inverse(3, scale, &third);
    z_add(&half, &third, &half);
    z_mul_small(&half, 4, result);
}

void zeta_ln_two_artanh(const OriorExactInteger *scale, OriorExactInteger *result)
{
    OriorExactInteger total;
    orior_exact_zero(&total);
    OriorExactInteger three;
    z_set(&three, 3);
    OriorExactInteger nine;
    z_set(&nine, 9);
    OriorExactInteger power;
    z_floor_div(scale, &three, &power);
    for (embed_i64 step = 0; power.sign != 0; step += 1)
    {
        OriorExactInteger odd;
        z_set(&odd, (2 * step) + 1);
        OriorExactInteger term;
        z_floor_div(&power, &odd, &term);
        z_add(&total, &term, &total);
        z_floor_div(&power, &nine, &power);
    }
    z_mul_small(&total, 2, result);
}

void zeta_artanh(const OriorExactInteger *numerator, const OriorExactInteger *denominator,
                 const OriorExactInteger *scale, OriorExactInteger *result)
{
    orior_exact_zero(result);
    OriorExactInteger power;
    z_mul(scale, numerator, &power);
    z_floor_div(&power, denominator, &power);
    OriorExactInteger top_square;
    OriorExactInteger under_square;
    z_mul(numerator, numerator, &top_square);
    z_mul(denominator, denominator, &under_square);
    for (embed_i64 step = 0; power.sign != 0; step += 1)
    {
        OriorExactInteger odd;
        z_set(&odd, (2 * step) + 1);
        OriorExactInteger term;
        z_floor_div(&power, &odd, &term);
        z_add(result, &term, result);
        z_mul(&power, &top_square, &power);
        z_floor_div(&power, &under_square, &power);
    }
}

/**
 * @brief One route of a constant: its value at a scale, for an argument.
 *
 * @param[in]  argument The argument, or NULL where the constant takes none [BORROWS].
 * @param[in]  scale    The scale [BORROWS].
 * @param[out] result   The value [BORROWS].
 */
typedef void (*ConstantRoute)(const OriorExactInteger *argument, const OriorExactInteger *scale,
                              OriorExactInteger *result);

/**
 * @brief The two routes of a constant at places + ZETA_GUARD, the guard dropped. They must agree.
 *
 * @param[in]  first    The first route [BORROWS].
 * @param[in]  second   The second route [BORROWS].
 * @param[in]  argument The argument of the routes, or NULL [BORROWS].
 * @param[in]  places   The places.
 * @param[in]  name     The name of the constant, for the message [BORROWS].
 * @param[out] result   The agreed value [BORROWS].
 */
static void agree(ConstantRoute first, ConstantRoute second, const OriorExactInteger *argument, embed_i32 places,
                  const char *name, OriorExactInteger *result)
{
    if (places < 1)
    {
        zeta_stop("places must be at least 1");
    }
    OriorExactInteger scale;
    z_ten_to(places + ZETA_GUARD, &scale);
    OriorExactInteger drop;
    z_ten_to(ZETA_GUARD, &drop);
    OriorExactInteger one;
    OriorExactInteger two;
    first(argument, &scale, &one);
    second(argument, &scale, &two);
    z_floor_div(&one, &drop, &one);
    z_floor_div(&two, &drop, &two);
    if (!orior_exact_equal(&one, &two))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, name);
            mmgr_line_put(&engine_note.line, ": the two routes disagree at ");
            mmgr_line_decimal_signed(&engine_note.line, (int)places);
            mmgr_line_put(&engine_note.line, " places");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_process_ended(2);
    }
    *result = one;
}

/**
 * @brief The route of Machin, in the form that agree() calls.
 *
 * @param[in]  argument Unused [BORROWS].
 * @param[in]  scale    The scale [BORROWS].
 * @param[out] result   The value [BORROWS].
 */
static void route_machin(const OriorExactInteger *argument, const OriorExactInteger *scale, OriorExactInteger *result)
{
    (void)argument;
    zeta_pi_machin(scale, result);
}

/**
 * @brief The route of Euler, in the form that agree() calls.
 *
 * @param[in]  argument Unused [BORROWS].
 * @param[in]  scale    The scale [BORROWS].
 * @param[out] result   The value [BORROWS].
 */
static void route_euler(const OriorExactInteger *argument, const OriorExactInteger *scale, OriorExactInteger *result)
{
    (void)argument;
    zeta_pi_euler(scale, result);
}

/**
 * @brief ln n = k ln 2 + 2 artanh((n - 2^k) / (n + 2^k)), with 2^k the power of two at or below n.
 *
 * @param[in]  argument The argument n, at least one [BORROWS].
 * @param[in]  scale    The scale [BORROWS].
 * @param[out] result   The value [BORROWS].
 */
static void ln_by_two(const OriorExactInteger *argument, const OriorExactInteger *scale, OriorExactInteger *result)
{
    const embed_i64 k = z_bit_length(argument) - 1;
    OriorExactInteger power;
    z_two_to(k, &power);
    OriorExactInteger two;
    zeta_ln_two_artanh(scale, &two);
    z_mul_small(&two, k, &two);
    OriorExactInteger below;
    OriorExactInteger above;
    z_sub(argument, &power, &below);
    z_add(argument, &power, &above);
    OriorExactInteger rest;
    zeta_artanh(&below, &above, scale, &rest);
    z_mul_small(&rest, 2, &rest);
    z_add(&two, &rest, result);
}

/**
 * @brief ln n = j ln 3 + 2 artanh((n - 3^j) / (n + 3^j)), with ln 3 = 2 artanh(1/2).
 *
 * @param[in]  argument The argument n, at least one [BORROWS].
 * @param[in]  scale    The scale [BORROWS].
 * @param[out] result   The value [BORROWS].
 */
static void ln_by_three(const OriorExactInteger *argument, const OriorExactInteger *scale, OriorExactInteger *result)
{
    embed_i64 j = 0;
    OriorExactInteger power;
    z_set(&power, 1);
    for (;;)
    {
        OriorExactInteger next;
        z_mul_small(&power, 3, &next);
        if (z_cmp(&next, argument) > 0)
        {
            break;
        }
        power = next;
        j += 1;
    }
    OriorExactInteger one;
    OriorExactInteger two;
    z_set(&one, 1);
    z_set(&two, 2);
    OriorExactInteger three;
    zeta_artanh(&one, &two, scale, &three);
    z_mul_small(&three, 2 * j, &three);
    OriorExactInteger below;
    OriorExactInteger above;
    z_sub(argument, &power, &below);
    z_add(argument, &power, &above);
    OriorExactInteger rest;
    zeta_artanh(&below, &above, scale, &rest);
    z_mul_small(&rest, 2, &rest);
    z_add(&three, &rest, result);
}

/** @brief One stated constant: its key, and its value once the first call that asks for it fills it. */
typedef struct
{
    ZetaConstantKey key;     /**< The key that the program stated. */
    int filled;              /**< Nonzero where the value holds the constant. */
    OriorExactInteger value; /**< The value. */
} ConstantEntry;

/** @brief The constants that the program stated, in the order of their keys. */
typedef struct
{
    ConstantEntry *entries; /**< The entries, sorted by key [OWNS]. */
    size_t count;           /**< How many entries. */
    int stated;             /**< Nonzero after the program states its set. */
} ConstantTable;

/** @brief The stated constants of the run. */
static ConstantTable s_constants = {NULL, 0u, 0};

/**
 * @brief The order of two keys: the kind, then the places, then the argument.
 *
 * @param[in] left  The first key [BORROWS].
 * @param[in] right The second key [BORROWS].
 * @return          Less than, equal to or more than zero.
 */
static int constant_key_order(const ZetaConstantKey *left, const ZetaConstantKey *right)
{
    if (left->kind != right->kind)
    {
        return (left->kind < right->kind) ? -1 : 1;
    }
    if (left->places != right->places)
    {
        return (left->places < right->places) ? -1 : 1;
    }
    return z_cmp(&left->argument, &right->argument);
}

/**
 * @brief The order of two entries for the sort of MMgr, by their keys.
 *
 * @param[in] left  The first entry [BORROWS].
 * @param[in] right The second entry [BORROWS].
 * @return          Less than, equal to or more than zero.
 */
static int constant_entry_order(const void *left, const void *right)
{
    return constant_key_order(&((const ConstantEntry *)left)->key, &((const ConstantEntry *)right)->key);
}

ZetaConstantKey zeta_constant_key(ZetaConstantKind kind, embed_i64 argument, embed_i32 places)
{
    ZetaConstantKey key;
    key.kind = kind;
    z_set(&key.argument, argument);
    key.places = places;
    return key;
}

void zeta_constants_stated(const ZetaConstantKey *keys, size_t count)
{
    if (s_constants.stated)
    {
        platform_terminal_write(1, "the program states its constants once\n", 38ULL);
        platform_process_ended(1);
    }
    s_constants.stated = 1;
    if (count == 0u)
    {
        return;
    }
    // The values serve each call of the run that asks for them, and no caller holds the run's span: the persistent tier
    ConstantEntry *const entries = (ConstantEntry *)zeta_memory(platform_cell_cleared(
        count, sizeof(ConstantEntry), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    for (size_t at = 0u; at < count; at += 1u)
    {
        entries[at].key = keys[at];
    }
    {
        // the sort of MMgr, a merge through a temporary cell of every element
        void *const sort_scratch = platform_cell_taken((unsigned long long)(count) * (sizeof(ConstantEntry)),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (sort_scratch == NULL)
        {
            platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
            platform_process_ended(1);
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = entries, .bytes = sizeof(ConstantEntry),
                         .scratch = sort_scratch, .count = count, .order = constant_entry_order);
        platform_cell_released(sort_scratch, platform_place_g_program_owner);
    }
    // A key that the program states twice keeps one entry
    size_t kept = 1u;
    for (size_t at = 1u; at < count; at += 1u)
    {
        if (constant_key_order(&entries[at].key, &entries[kept - 1u].key) != 0)
        {
            entries[kept] = entries[at];
            kept += 1u;
        }
    }
    s_constants.entries = entries;
    s_constants.count = kept;
}

void zeta_constant_ranges_stated(const ZetaConstantRange *ranges, size_t count)
{
    size_t keys_count = 0u;
    for (size_t range = 0u; range < count; range += 1u)
    {
        keys_count += 1u + (size_t)((ranges[range].top > 0) ? ranges[range].top : 0);
    }
    // The keys serve this call alone, which gives them to zeta_constants_stated: the temporary tier
    ZetaConstantKey *const keys = (ZetaConstantKey *)zeta_memory(platform_cell_taken(
        (keys_count + 1u) * sizeof(ZetaConstantKey), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    size_t at = 0u;
    for (size_t range = 0u; range < count; range += 1u)
    {
        keys[at] = zeta_constant_key(ZETA_CONSTANT_PI, 0, ranges[range].places);
        at += 1u;
        for (embed_i64 n = 1; n <= ranges[range].top; n += 1)
        {
            keys[at] = zeta_constant_key(ZETA_CONSTANT_LN, n, ranges[range].places);
            at += 1u;
        }
    }
    zeta_constants_stated(keys, keys_count);
    platform_cell_released(keys, platform_place_g_program_owner);
}

/**
 * @brief The entry of a key among the stated constants, by halves, or NULL where the program did not state it.
 *
 * @param[in] key The key [BORROWS].
 * @return        The entry, or NULL [BORROWS].
 */
static ConstantEntry *constant_found(const ZetaConstantKey *key)
{
    size_t low = 0u;
    size_t high = s_constants.count;
    while (low < high)
    {
        const size_t middle = (low + high) / 2u;
        if (constant_key_order(&s_constants.entries[middle].key, key) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    if ((low < s_constants.count) && (constant_key_order(&s_constants.entries[low].key, key) == 0))
    {
        return &s_constants.entries[low];
    }
    return NULL;
}

/**
 * @brief The value of a constant at a key, by its two routes.
 *
 * @param[in]  key    The key [BORROWS].
 * @param[out] result The value [BORROWS].
 */
static void constant_computed(const ZetaConstantKey *key, OriorExactInteger *result)
{
    if (key->kind == ZETA_CONSTANT_PI)
    {
        agree(route_machin, route_euler, NULL, key->places, "pi", result);
        return;
    }
    if (z_bit_length(&key->argument) > 62)
    {
        agree(ln_by_two, ln_by_three, &key->argument, key->places, "ln of a large integer", result);
        return;
    }
    char name[32];
    {
        VerbaLinea buffer_line = mmgr_line_over(name, sizeof(name));
        mmgr_line_put(&buffer_line, "ln ");
        mmgr_line_decimal_signed(&buffer_line, (long long)z_small(&key->argument));
        (void)mmgr_line_finish(&buffer_line);
    }
    agree(ln_by_two, ln_by_three, &key->argument, key->places, name, result);
}

/**
 * @brief The value of a constant at a key. A stated key keeps its value after the first call. The call computes an
 *        unstated key each time, and keeps nothing.
 *
 * @param[in]  key    The key [BORROWS].
 * @param[out] result The value [BORROWS].
 */
static void constant_value(const ZetaConstantKey *key, OriorExactInteger *result)
{
    ConstantEntry *const entry = constant_found(key);
    if (entry == NULL)
    {
        constant_computed(key, result);
        return;
    }
    if (!entry->filled)
    {
        constant_computed(key, &entry->value);
        entry->filled = 1;
    }
    *result = entry->value;
}

void zeta_pi(embed_i32 places, OriorExactInteger *result)
{
    const ZetaConstantKey key = zeta_constant_key(ZETA_CONSTANT_PI, 0, places);
    constant_value(&key, result);
}

void zeta_ln(embed_i64 n, embed_i32 places, OriorExactInteger *result)
{
    const ZetaConstantKey key = zeta_constant_key(ZETA_CONSTANT_LN, n, places);
    constant_value(&key, result);
}

void zeta_ln_big(const OriorExactInteger *n, embed_i32 places, OriorExactInteger *result)
{
    ZetaConstantKey key;
    key.kind = ZETA_CONSTANT_LN;
    key.argument = *n;
    key.places = places;
    constant_value(&key, result);
}

/* ---------------------------------------------------------------- n^-s at a point */

/**
 * @brief exp(x) at the places: x = r - k ln 2 with 0 < r <= ln 2, then a Taylor series in r.
 *
 * @param[in]  x      The argument times 10^digits [BORROWS].
 * @param[in]  digits The places.
 * @param[in]  ln_two ln 2 times 10^digits [BORROWS].
 * @param[out] result The value [BORROWS].
 */
static void exp_of(const OriorExactInteger *x, embed_i32 digits, const OriorExactInteger *ln_two,
                   OriorExactInteger *result)
{
    OriorExactInteger scale;
    z_ten_to(digits, &scale);
    OriorExactInteger negative;
    z_neg(x, &negative);
    OriorExactInteger count;
    z_floor_div(&negative, ln_two, &count);
    const embed_i64 k = z_small(&count) + 1;
    OriorExactInteger r;
    z_mul_small(ln_two, k, &r);
    z_add(x, &r, &r);
    OriorExactInteger total = scale;
    OriorExactInteger term = scale;
    for (embed_i64 step = 1; term.sign != 0; step += 1)
    {
        z_mul(&term, &r, &term);
        OriorExactInteger under;
        z_mul_small(&scale, step, &under);
        z_floor_div(&term, &under, &term);
        z_add(&total, &term, &total);
    }
    OriorExactInteger up;
    OriorExactInteger down;
    z_two_to((k < 0) ? -k : 0, &up);
    z_two_to((k > 0) ? k : 0, &down);
    z_mul(&total, &up, &total);
    z_floor_div(&total, &down, result);
}

/**
 * @brief zeta_cos_sin, with pi at the places from the caller.
 *
 * @param[in]  y         The angle times 10^digits [BORROWS].
 * @param[in]  digits    The places.
 * @param[in]  half_turn pi times 10^digits [BORROWS].
 * @param[out] cosine    The cosine [BORROWS].
 * @param[out] sine      The sine [BORROWS].
 */
static void cos_sin_turned(const OriorExactInteger *y, embed_i32 digits, const OriorExactInteger *half_turn,
                           OriorExactInteger *cosine, OriorExactInteger *sine)
{
    static const int cos_sign[4] = {1, 0, -1, 0};
    static const int sin_sign[4] = {0, 1, 0, -1};
    OriorExactInteger scale;
    z_ten_to(digits, &scale);
    OriorExactInteger turn;
    z_mul_small(half_turn, 2, &turn);
    OriorExactInteger angle;
    z_mod(y, &turn, &angle);
    if (z_cmp(&angle, half_turn) >= 0)
    {
        z_sub(&angle, &turn, &angle);
    }
    orior_exact_zero(cosine);
    orior_exact_zero(sine);
    OriorExactInteger term = scale;
    for (embed_i64 step = 0; term.sign != 0;)
    {
        if (cos_sign[step % 4] > 0)
        {
            z_add(cosine, &term, cosine);
        }
        else if (cos_sign[step % 4] < 0)
        {
            z_sub(cosine, &term, cosine);
        }
        if (sin_sign[step % 4] > 0)
        {
            z_add(sine, &term, sine);
        }
        else if (sin_sign[step % 4] < 0)
        {
            z_sub(sine, &term, sine);
        }
        step += 1;
        z_mul(&term, &angle, &term);
        OriorExactInteger under;
        z_mul_small(&scale, step, &under);
        z_floor_div(&term, &under, &term);
    }
}

void zeta_cos_sin(const OriorExactInteger *y, embed_i32 digits, OriorExactInteger *cosine, OriorExactInteger *sine)
{
    OriorExactInteger half_turn;
    zeta_pi(digits, &half_turn);
    cos_sin_turned(y, digits, &half_turn, cosine, sine);
}

/**
 * @brief n^-s and its slope at a point, from ln n, with pi and ln 2 from a walk at the places.
 *
 * @param[in]  log   ln n times 10^digits [BORROWS].
 * @param[in]  point The point [BORROWS].
 * @param[in]  walk  The walk [BORROWS].
 * @param[out] out   The real and imaginary parts of n^-s, then of its slope [BORROWS].
 */
static void power_minus_s_of_log(const OriorExactInteger *log, const ZetaPoint *point, const ZetaPowerWalk *walk,
                                 OriorExactInteger out[4])
{
    const embed_i32 digits = walk->digits;
    OriorExactInteger scale;
    z_ten_to(digits, &scale);
    OriorExactInteger product;
    z_mul(&point->sigma.numerator, log, &product);
    z_neg(&product, &product);
    OriorExactInteger under;
    z_ten_to(point->sigma.places, &under);
    z_floor_div(&product, &under, &product);
    OriorExactInteger size;
    exp_of(&product, digits, &walk->ln_two, &size);
    z_mul(&point->t.numerator, log, &product);
    z_ten_to(point->t.places, &under);
    z_floor_div(&product, &under, &product);
    OriorExactInteger cosine;
    OriorExactInteger sine;
    cos_sin_turned(&product, digits, &walk->half_turn, &cosine, &sine);
    z_mul(&size, &cosine, &out[0]);
    z_floor_div(&out[0], &scale, &out[0]);
    z_mul(&size, &sine, &out[1]);
    z_floor_div(&out[1], &scale, &out[1]);
    z_neg(&out[1], &out[1]);
    z_mul(log, &out[0], &out[2]);
    z_neg(&out[2], &out[2]);
    z_floor_div(&out[2], &scale, &out[2]);
    z_mul(log, &out[1], &out[3]);
    z_neg(&out[3], &out[3]);
    z_floor_div(&out[3], &scale, &out[3]);
}

void zeta_power_walk_begun(ZetaPowerWalk *walk, embed_i32 digits)
{
    walk->digits = digits;
    // The logs grow as the walk reads further n, and end with it: the movable tier
    platform_array_begun(&walk->logs, sizeof(OriorExactInteger), platform_place_g_program_owner,
                         PLATFORM_TIER_MOVABLE);
    zeta_pi(digits, &walk->half_turn);
    zeta_ln(2, digits, &walk->ln_two);
}

void zeta_power_walk_grown(ZetaPowerWalk *walk, embed_i64 count)
{
    const size_t held = (size_t)walk->logs.count;
    const size_t wanted = (size_t)count;
    if (held >= wanted)
    {
        return;
    }
    if (platform_array_counted(&walk->logs, wanted) == 0)
    {
        zeta_stop("out of memory");
    }
    for (size_t at = held; at < wanted; at += 1u)
    {
        OriorExactInteger log;
        // The index is below the count, which is an embed_i64
        zeta_ln((embed_i64)at + 1, walk->digits, &log);
        if (platform_array_written(&walk->logs, at, &log) == 0)
        {
            zeta_stop("a log of the walk did not write");
        }
    }
}

void zeta_power_walked(ZetaPowerWalk *walk, embed_i64 n, const ZetaPoint *point, OriorExactInteger out[4])
{
    zeta_power_walk_grown(walk, n);
    OriorExactInteger log;
    // n is at least one, and below the count that the walk grew to
    if (platform_array_read(&walk->logs, (size_t)(n - 1), &log) == 0)
    {
        zeta_stop("a log of the walk did not read");
    }
    power_minus_s_of_log(&log, point, walk, out);
}

void zeta_power_of_log(const ZetaPowerWalk *walk, const OriorExactInteger *log, const ZetaPoint *point,
                       OriorExactInteger out[4])
{
    power_minus_s_of_log(log, point, walk, out);
}

void zeta_power_walk_ended(ZetaPowerWalk *walk)
{
    platform_array_ended(&walk->logs);
}

void zeta_power_minus_s(embed_i64 n, const ZetaPoint *point, embed_i32 digits, OriorExactInteger out[4])
{
    // One power reads its own ln n, and the walk holds no logs
    ZetaPowerWalk walk;
    walk.digits = digits;
    zeta_pi(digits, &walk.half_turn);
    zeta_ln(2, digits, &walk.ln_two);
    OriorExactInteger log;
    zeta_ln(n, digits, &log);
    power_minus_s_of_log(&log, point, &walk, out);
}

/* ---------------------------------------------------------------- Euler-Maclaurin, every coefficient an exact rational
 */

/**
 * @brief The Bernoulli numbers found so far, B_0 first.
 *
 * @note The table grows across the run, and nothing gives it back. It takes the movable tier, where an old cell leaves
 *       no hole. A call that asks past the count grows it once, to the count that the call needs.
 */
static PlatformArray bernoulli_values;

/** @brief Nonzero after the first call begins the table of the Bernoulli numbers. */
static int bernoulli_begun = 0;

/**
 * @brief The Bernoulli number at an index of the table.
 *
 * @param[in]  at    The index.
 * @param[out] value The number [BORROWS].
 */
static void bernoulli_read(size_t at, ZetaRational *value)
{
    if (platform_array_read(&bernoulli_values, at, value) == 0)
    {
        zeta_stop("a Bernoulli number did not read");
    }
}

/**
 * @brief Writes the Bernoulli number at an index of the table.
 *
 * @param[in] at    The index.
 * @param[in] value The number [BORROWS].
 */
static void bernoulli_written(size_t at, const ZetaRational *value)
{
    if (platform_array_written(&bernoulli_values, at, value) == 0)
    {
        zeta_stop("a Bernoulli number did not write");
    }
}

/**
 * @brief C(row, column), exactly.
 *
 * @param[in]  row    The row.
 * @param[in]  column The column.
 * @param[out] result The binomial coefficient [BORROWS].
 */
static void binomial_exact(embed_i64 row, embed_i64 column, OriorExactInteger *result)
{
    z_set(result, 1);
    for (embed_i64 index = 0; index < column; index += 1)
    {
        z_mul_small(result, row - index, result);
        OriorExactInteger under;
        z_set(&under, index + 1);
        z_div_exact(result, &under, result);
    }
}

void zeta_bernoulli(embed_i64 k, ZetaRational *result)
{
    if (bernoulli_begun == 0)
    {
        platform_array_begun(&bernoulli_values, sizeof(ZetaRational), platform_place_g_program_owner,
                             PLATFORM_TIER_MOVABLE);
        bernoulli_begun = 1;
    }
    // The table holds the numbers that the calls of the run ask for, which fit the memory of the machine.
    size_t bernoulli_count = (size_t)bernoulli_values.count;
    const size_t wanted = (size_t)(2 * k) + 1u;
    if ((bernoulli_count < wanted) && (platform_array_counted(&bernoulli_values, wanted) == 0))
    {
        zeta_stop("out of memory");
    }
    if (bernoulli_count == 0u)
    {
        ZetaRational first;
        z_set(&first.top, 1);
        z_set(&first.under, 1);
        bernoulli_written(0u, &first);
        bernoulli_count = 1u;
    }
    ZetaRational term_value;
    while (bernoulli_count < wanted)
    {
        const embed_i64 n = (embed_i64)bernoulli_count;
        OriorExactInteger top;
        OriorExactInteger under;
        z_set(&top, 0);
        z_set(&under, 1);
        // C(n + 1, j), advanced one step per j: C(n + 1, j + 1) = C(n + 1, j) (n + 1 - j) / (j + 1).
        OriorExactInteger choose;
        binomial_exact(n + 1, 0, &choose);
        for (embed_i64 j = 0; j < n; j += 1)
        {
            bernoulli_read((size_t)j, &term_value);
            const ZetaRational *const term = &term_value;
            OriorExactInteger first;
            OriorExactInteger second;
            z_mul(&top, &term->under, &first);
            z_mul(&choose, &term->top, &second);
            z_mul(&second, &under, &second);
            z_add(&first, &second, &top);
            z_mul(&under, &term->under, &under);
            OriorExactInteger divisor;
            z_gcd(&top, &under, &divisor);
            z_div_exact(&top, &divisor, &top);
            z_div_exact(&under, &divisor, &under);
            z_mul_small(&choose, (n + 1) - j, &choose);
            OriorExactInteger step;
            z_set(&step, j + 1);
            z_div_exact(&choose, &step, &choose);
        }
        OriorExactInteger wide;
        z_mul_small(&under, n + 1, &wide);
        OriorExactInteger divisor;
        z_gcd(&top, &wide, &divisor);
        z_neg(&top, &top);
        ZetaRational next;
        z_floor_div(&top, &divisor, &next.top);
        z_floor_div(&wide, &divisor, &next.under);
        bernoulli_written(bernoulli_count, &next);
        bernoulli_count += 1u;
    }
    ZetaRational asked;
    bernoulli_read((size_t)(2 * k), &asked);
    const ZetaRational *const value = &asked;
    OriorExactInteger factorial;
    z_set(&factorial, 1);
    for (embed_i64 j = 2; j <= (2 * k); j += 1)
    {
        z_mul_small(&factorial, j, &factorial);
    }
    OriorExactInteger wide;
    z_mul(&value->under, &factorial, &wide);
    OriorExactInteger divisor;
    z_gcd(&value->top, &wide, &divisor);
    z_floor_div(&value->top, &divisor, &result->top);
    z_floor_div(&wide, &divisor, &result->under);
}

/**
 * @brief The sum of two exact complex rationals (re, im, den), reduced by the gcd of all three.
 *
 * @param[in]  left   First addend [BORROWS].
 * @param[in]  right  Second addend [BORROWS].
 * @param[out] result The sum [BORROWS].
 */
static void complex_add(const OriorExactInteger left[3], const OriorExactInteger right[3], OriorExactInteger result[3])
{
    OriorExactInteger re;
    OriorExactInteger im;
    OriorExactInteger den;
    OriorExactInteger product;
    z_mul(&left[0], &right[2], &re);
    z_mul(&right[0], &left[2], &product);
    z_add(&re, &product, &re);
    z_mul(&left[1], &right[2], &im);
    z_mul(&right[1], &left[2], &product);
    z_add(&im, &product, &im);
    z_mul(&left[2], &right[2], &den);
    OriorExactInteger divisor;
    z_gcd(&re, &im, &divisor);
    z_gcd(&divisor, &den, &divisor);
    z_floor_div(&re, &divisor, &result[0]);
    z_floor_div(&im, &divisor, &result[1]);
    z_floor_div(&den, &divisor, &result[2]);
}

/**
 * @brief C and its derivative C' in s, each an exact (re, im, den), where C N^-s is the tail.
 *
 * @param[in]  point    The point [BORROWS].
 * @param[in]  n_sum    The cut N.
 * @param[in]  integral 1 to keep N/(s-1), 0 to drop it.
 * @param[out] total    C [BORROWS].
 * @param[out] slope    C' [BORROWS].
 * @note C is N/(s-1), gated by the integral, plus 1/2, plus the sum of B_2k/(2k)! s(s+1)...(s+2k-2) N^(1-2k) for
 *       k = 1 .. N. The product s(s+1)...(s+2k-2) and its derivative advance together.
 */
static void tail_coefficient(const ZetaPoint *point, embed_i64 n_sum, int integral, OriorExactInteger total[3],
                             OriorExactInteger slope[3])
{
    OriorExactInteger xs;
    OriorExactInteger xt;
    const embed_i32 places = pair_common(&point->sigma, &point->t, &xs, &xt);
    OriorExactInteger unit;
    z_ten_to(places, &unit);
    OriorExactInteger shifted;
    z_sub(&xs, &unit, &shifted);
    OriorExactInteger size;
    OriorExactInteger product;
    z_mul(&shifted, &shifted, &size);
    z_mul(&xt, &xt, &product);
    z_add(&size, &product, &size);

    OriorExactInteger gated;
    z_mul_small(&unit, (embed_i64)integral * n_sum, &gated);
    OriorExactInteger half[3];
    z_set(&half[0], 1);
    z_set(&half[1], 0);
    z_set(&half[2], 2);
    OriorExactInteger integral_term[3];
    z_mul(&gated, &shifted, &integral_term[0]);
    z_mul(&gated, &xt, &integral_term[1]);
    z_neg(&integral_term[1], &integral_term[1]);
    integral_term[2] = size;
    complex_add(half, integral_term, total);

    OriorExactInteger gated_square;
    z_mul(&gated, &unit, &gated_square);
    OriorExactInteger difference;
    z_mul(&shifted, &shifted, &difference);
    z_mul(&xt, &xt, &product);
    z_sub(&difference, &product, &difference);
    z_mul(&gated_square, &difference, &slope[0]);
    z_neg(&slope[0], &slope[0]);
    z_mul(&gated_square, &shifted, &slope[1]);
    z_mul(&slope[1], &xt, &slope[1]);
    z_mul_small(&slope[1], 2, &slope[1]);
    z_mul(&size, &size, &slope[2]);

    OriorExactInteger rising_re = xs;
    OriorExactInteger rising_im = xt;
    OriorExactInteger rising_den = unit;
    OriorExactInteger turning_re = unit;
    OriorExactInteger turning_im;
    z_set(&turning_im, 0);
    OriorExactInteger power_of_n;
    z_set(&power_of_n, n_sum);
    OriorExactInteger n_value;
    z_set(&n_value, n_sum);
    OriorExactInteger n_square;
    z_set(&n_square, n_sum * n_sum);
    for (embed_i64 k = 1; k <= n_sum; k += 1)
    {
        ZetaRational bernoulli;
        zeta_bernoulli(k, &bernoulli);
        OriorExactInteger den;
        z_mul(&bernoulli.under, &rising_den, &den);
        z_mul(&den, &power_of_n, &den);
        OriorExactInteger term[3];
        z_mul(&bernoulli.top, &rising_re, &term[0]);
        z_mul(&bernoulli.top, &rising_im, &term[1]);
        term[2] = den;
        OriorExactInteger sum[3];
        complex_add(total, term, sum);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = total, .src = sum, .bytes = sizeof(sum));
        z_mul(&bernoulli.top, &turning_re, &term[0]);
        z_mul(&bernoulli.top, &turning_im, &term[1]);
        complex_add(slope, term, sum);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = slope, .src = sum, .bytes = sizeof(sum));
        for (embed_i64 j = (2 * k) - 1; j <= (2 * k); j += 1)
        {
            OriorExactInteger re;
            z_mul_small(&unit, j, &re);
            z_add(&xs, &re, &re);
            OriorExactInteger next_re;
            OriorExactInteger next_im;
            OriorExactInteger part;
            z_mul(&turning_re, &re, &next_re);
            z_mul(&turning_im, &xt, &part);
            z_sub(&next_re, &part, &next_re);
            z_mul(&rising_re, &unit, &part);
            z_add(&next_re, &part, &next_re);
            z_mul(&turning_re, &xt, &next_im);
            z_mul(&turning_im, &re, &part);
            z_add(&next_im, &part, &next_im);
            z_mul(&rising_im, &unit, &part);
            z_add(&next_im, &part, &next_im);
            turning_re = next_re;
            turning_im = next_im;
            z_mul(&rising_re, &re, &next_re);
            z_mul(&rising_im, &xt, &part);
            z_sub(&next_re, &part, &next_re);
            z_mul(&rising_re, &xt, &next_im);
            z_mul(&rising_im, &re, &part);
            z_add(&next_im, &part, &next_im);
            rising_re = next_re;
            rising_im = next_im;
            z_mul(&rising_den, &unit, &rising_den);
        }
        z_mul(&power_of_n, &n_square, &power_of_n);
    }
    (void)n_value;
}

/**
 * @brief (a + i b) times the exact complex rational c = (re, im, den), each part cut toward minus infinity.
 *
 * @param[in]  a      The real part [BORROWS].
 * @param[in]  b      The imaginary part [BORROWS].
 * @param[in]  c      The rational [BORROWS].
 * @param[out] result The real and imaginary parts [BORROWS].
 */
static void times_rational(const OriorExactInteger *a, const OriorExactInteger *b, const OriorExactInteger c[3],
                           OriorExactInteger result[2])
{
    OriorExactInteger first;
    OriorExactInteger second;
    z_mul(a, &c[0], &first);
    z_mul(b, &c[1], &second);
    z_sub(&first, &second, &first);
    z_floor_div(&first, &c[2], &result[0]);
    z_mul(a, &c[1], &first);
    z_mul(b, &c[0], &second);
    z_add(&first, &second, &first);
    z_floor_div(&first, &c[2], &result[1]);
}

/**
 * @brief zeta(s) and zeta'(s) by Euler-Maclaurin cut at N. The entry powers[n - 1] holds n^-s and its derivative.
 *
 * @param[in]  point    The point [BORROWS].
 * @param[in]  n_sum    The cut N.
 * @param[in]  integral 1 to keep the integral of the rest, 0 to drop it.
 * @param[in]  powers   The powers, four values each [BORROWS].
 * @param[out] result   Re, Im, Re', Im' [BORROWS].
 */
static void zeta_at(const ZetaPoint *point, embed_i64 n_sum, int integral, const OriorExactInteger (*powers)[4],
                    OriorExactInteger result[4])
{
    for (unsigned part = 0u; part < 4u; part += 1u)
    {
        orior_exact_zero(&result[part]);
        for (embed_i64 n = 0; n < (n_sum - 1); n += 1)
        {
            z_add(&result[part], &powers[n][part], &result[part]);
        }
    }
    const OriorExactInteger *const last = powers[n_sum - 1];
    OriorExactInteger total[3];
    OriorExactInteger slope[3];
    tail_coefficient(point, n_sum, integral, total, slope);
    OriorExactInteger value[2];
    OriorExactInteger first_slope[2];
    OriorExactInteger second_slope[2];
    times_rational(&last[0], &last[1], total, value);
    times_rational(&last[0], &last[1], slope, first_slope);
    times_rational(&last[2], &last[3], total, second_slope);
    z_add(&result[0], &value[0], &result[0]);
    z_add(&result[1], &value[1], &result[1]);
    z_add(&result[2], &first_slope[0], &result[2]);
    z_add(&result[2], &second_slope[0], &result[2]);
    z_add(&result[3], &first_slope[1], &result[3]);
    z_add(&result[3], &second_slope[1], &result[3]);
}

/**
 * @brief zeta_routes, with ln n, pi and ln 2 from a walk at places + ZETA_GUARD.
 *
 * @param[in]     point    The point [BORROWS].
 * @param[in]     n_sum    The cut N.
 * @param[in]     integral Nonzero for the integral of the tail.
 * @param[in,out] walk     The walk, begun at places + ZETA_GUARD [BORROWS].
 * @param[out]    values   The values of zeta_routes [BORROWS].
 */
static void routes_walked(const ZetaPoint *point, embed_i64 n_sum, int integral, ZetaPowerWalk *walk,
                          OriorExactInteger values[8])
{
    // The count of powers is 2N, which fits size_t.
    const size_t count = (size_t)(2 * n_sum);
    zeta_power_walk_grown(walk, 2 * n_sum);
    OriorExactInteger(*const powers)[4] = (OriorExactInteger(*)[4])zeta_memory(
        platform_cell_taken(count * sizeof(OriorExactInteger[4]), platform_place_g_program_owner,
                            PLATFORM_TIER_TEMPORARY));
    for (size_t at = 0u; at < count; at += 1u)
    {
        OriorExactInteger log;
        if (platform_array_read(&walk->logs, at, &log) == 0)
        {
            zeta_stop("a log of the walk did not read");
        }
        power_minus_s_of_log(&log, point, walk, powers[at]);
    }
    zeta_at(point, n_sum, integral, (const OriorExactInteger(*)[4])powers, &values[0]);
    zeta_at(point, 2 * n_sum, integral, (const OriorExactInteger(*)[4])powers, &values[4]);
    platform_cell_released(powers, platform_place_g_program_owner);
    OriorExactInteger drop;
    z_ten_to(ZETA_GUARD, &drop);
    for (unsigned at = 0u; at < 8u; at += 1u)
    {
        const embed_i32 sign = values[at].sign;
        OriorExactInteger size;
        z_abs(&values[at], &size);
        z_floor_div(&size, &drop, &values[at]);
        if (sign < 0)
        {
            values[at].sign = -values[at].sign;
        }
    }
}

void zeta_routes(const ZetaPoint *point, embed_i32 places, embed_i64 n_sum, int integral, OriorExactInteger values[8])
{
    // A walk of one pass
    ZetaPowerWalk walk;
    zeta_power_walk_begun(&walk, places + ZETA_GUARD);
    routes_walked(point, n_sum, integral, &walk, values);
    zeta_power_walk_ended(&walk);
}

/**
 * @brief zeta_gap, with ln n, pi and ln 2 from a walk at places + ZETA_GUARD.
 *
 * @param[in]     point    The point [BORROWS].
 * @param[in]     n_sum    The cut N.
 * @param[in]     integral Nonzero for the integral of the tail.
 * @param[in,out] walk     The walk, begun at places + ZETA_GUARD [BORROWS].
 * @param[out]    gap      The gap between the two cuts [BORROWS].
 * @param[out]    value    The value at the cut N [BORROWS].
 */
static void gap_walked(const ZetaPoint *point, embed_i64 n_sum, int integral, ZetaPowerWalk *walk,
                       OriorExactInteger *gap, OriorExactInteger value[2])
{
    OriorExactInteger values[8];
    routes_walked(point, n_sum, integral, walk, values);
    OriorExactInteger part;
    z_sub(&values[0], &values[4], &part);
    z_abs(&part, gap);
    z_sub(&values[1], &values[5], &part);
    z_abs(&part, &part);
    z_add(gap, &part, gap);
    value[0] = values[0];
    value[1] = values[1];
}

void zeta_gap(const ZetaPoint *point, embed_i32 places, embed_i64 n_sum, int integral, OriorExactInteger *gap,
              OriorExactInteger value[2])
{
    // A walk of one pass
    ZetaPowerWalk walk;
    zeta_power_walk_begun(&walk, places + ZETA_GUARD);
    gap_walked(point, n_sum, integral, &walk, gap, value);
    zeta_power_walk_ended(&walk);
}

embed_i64 zeta_agreed_value(const ZetaPoint *point, embed_i32 places, OriorExactInteger value[2],
                            OriorExactInteger gaps[64], size_t *count)
{
    // The walk holds ln n for each n that its passes read, with pi and ln 2. Each pass doubles N and grows the logs to
    // 2N
    ZetaPowerWalk walk;
    zeta_power_walk_begun(&walk, places + ZETA_GUARD);
    embed_i64 n_sum = 1;
    *count = 0u;
    for (;;)
    {
        // N doubles each pass, and 2^62 is the last N that an embed_i64 doubles to: the 63rd pass ends the walk
        if (*count >= 63u)
        {
            zeta_stop("the two routes do not meet by N = 2^62");
        }
        gap_walked(point, n_sum, 1, &walk, &gaps[*count], value);
        *count += 1u;
        if (gaps[*count - 1u].sign == 0)
        {
            zeta_power_walk_ended(&walk);
            return n_sum;
        }
        n_sum *= 2;
    }
}

/* ---------------------------------------------------------------- exact rationals */

void rational_make(const OriorExactInteger *top, const OriorExactInteger *under, ZetaRational *result)
{
    if (under->sign == 0)
    {
        zeta_stop("a rational with a zero denominator");
    }
    OriorExactInteger numerator = *top;
    OriorExactInteger denominator = *under;
    if (denominator.sign < 0)
    {
        numerator.sign = -numerator.sign;
        denominator.sign = 1;
    }
    OriorExactInteger divisor;
    z_gcd(&numerator, &denominator, &divisor);
    if (divisor.sign == 0)
    {
        z_set(&divisor, 1);
    }
    z_div_exact(&numerator, &divisor, &result->top);
    z_div_exact(&denominator, &divisor, &result->under);
}

void rational_small(embed_i64 top, embed_i64 under, ZetaRational *result)
{
    OriorExactInteger numerator;
    OriorExactInteger denominator;
    z_set(&numerator, top);
    z_set(&denominator, under);
    rational_make(&numerator, &denominator, result);
}

void rational_add(const ZetaRational *left, const ZetaRational *right, ZetaRational *result)
{
    OriorExactInteger first;
    OriorExactInteger second;
    OriorExactInteger under;
    z_mul(&left->top, &right->under, &first);
    z_mul(&right->top, &left->under, &second);
    z_add(&first, &second, &first);
    z_mul(&left->under, &right->under, &under);
    rational_make(&first, &under, result);
}

void rational_sub(const ZetaRational *left, const ZetaRational *right, ZetaRational *result)
{
    ZetaRational negative = *right;
    negative.top.sign = -negative.top.sign;
    rational_add(left, &negative, result);
}

void rational_mul(const ZetaRational *left, const ZetaRational *right, ZetaRational *result)
{
    OriorExactInteger top;
    OriorExactInteger under;
    z_mul(&left->top, &right->top, &top);
    z_mul(&left->under, &right->under, &under);
    rational_make(&top, &under, result);
}

void rational_div(const ZetaRational *left, const ZetaRational *right, ZetaRational *result)
{
    OriorExactInteger top;
    OriorExactInteger under;
    z_mul(&left->top, &right->under, &top);
    z_mul(&left->under, &right->top, &under);
    rational_make(&top, &under, result);
}

int rational_cmp(const ZetaRational *left, const ZetaRational *right)
{
    OriorExactInteger first;
    OriorExactInteger second;
    z_mul(&left->top, &right->under, &first);
    z_mul(&right->top, &left->under, &second);
    return z_cmp(&first, &second);
}

double rational_to_double(const ZetaRational *value)
{
    if (value->top.sign == 0)
    {
        return 0.0;
    }
    OriorExactInteger size;
    z_abs(&value->top, &size);
    // A quotient of 55 bits: 54 for the double and its rounding bit, and one more. The rest decides a tie.
    const embed_i64 shift = 55 - (z_bit_length(&size) - z_bit_length(&value->under));
    OriorExactInteger top = size;
    OriorExactInteger under = value->under;
    if (shift >= 0)
    {
        OriorExactInteger power;
        z_two_to(shift, &power);
        z_mul(&top, &power, &top);
    }
    else
    {
        OriorExactInteger power;
        z_two_to(-shift, &power);
        z_mul(&under, &power, &under);
    }
    OriorExactInteger quotient;
    OriorExactInteger remainder;
    zeta_require(orior_exact_divide(&top, &under, &quotient, &remainder), "division");
    embed_i64 mantissa = z_small(&quotient);
    embed_i64 exponent = -shift;
    // The quotient has 55 or 56 bits. Bring it to 54: 53 bits and the rounding bit.
    int sticky = remainder.sign != 0;
    while (mantissa >= ((embed_i64)1 << 54))
    {
        sticky = sticky || ((mantissa & 1) != 0);
        mantissa >>= 1;
        exponent += 1;
    }
    const int round_bit = (int)(mantissa & 1);
    mantissa >>= 1;
    exponent += 1;
    if (round_bit && (sticky || ((mantissa & 1) != 0)))
    {
        mantissa += 1;
    }
    // The exponent of a value in this tree fits an int.
    const double magnitude = arith_ldexp((double)mantissa, (int)exponent);
    return (value->top.sign < 0) ? -magnitude : magnitude;
}

void rational_text(const ZetaRational *value, char *text, size_t capacity)
{
    static char top_text[8192];
    static char under_text[8192];
    z_text(&value->top, top_text, sizeof(top_text));
    OriorExactInteger one;
    z_set(&one, 1);
    if (orior_exact_equal(&value->under, &one))
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(text, capacity);
            mmgr_line_put(&buffer_line, top_text);
            (void)mmgr_line_finish(&buffer_line);
        }
        return;
    }
    z_text(&value->under, under_text, sizeof(under_text));
    {
        VerbaLinea buffer_line = mmgr_line_over(text, capacity);
        mmgr_line_put(&buffer_line, top_text);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, under_text);
        (void)mmgr_line_finish(&buffer_line);
    }
}
