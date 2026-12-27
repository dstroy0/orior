// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file torus_fields.c
 * @brief The exact ring of fields on the unit torus: polynomials in pi, ratios, fields and the recurrences.
 *
 * @note torus_fields.h states the ring and its invariants. This file keeps each invariant at each write. A
 *       polynomial holds no zero term, and a field holds no zero mode. Terms and modes are in ascending order.
 *       A denominator is positive, and shares no divisor with the integers of the value.
 *
 * @note This file holds the integers, the polynomials, the ratios and the scalars. The file
 *       torus_fields_vectors.c holds the vectors, their operators and the fields.
 */
#include "torus_fields_internal.h"

/* ---------------------------------------------------------------- exact integers */

void ring_require(OriorExactStatus status, const char *what)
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

/**
 * @brief Stops the program where an allocation fails, else returns the block.
 *
 * @param[in] block The block from malloc or realloc [OWNS].
 * @return          The same block [OWNS].
 */
void *ring_memory(void *block)
{
    if (block == EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  out of memory");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_process_ended(2);
    }
    return block;
}

void big_set(OriorExactInteger *value, embed_i64 number)
{
    orior_exact_zero(value);
    if (number == 0)
    {
        return;
    }
    // The magnitude of INT64_MIN does not fit embed_i64. The unsigned negation holds every magnitude.
    const embed_u64 magnitude = (number < 0) ? (0u - (embed_u64)number) : (embed_u64)number;
    // Each limb holds 32 bits of the magnitude. The mask and the shift keep each part in range.
    value->limb[0] = (embed_u32)(magnitude & 0xFFFFFFFFu);
    if (ORIOR_EXACT_LIMBS > 1u)
    {
        value->limb[1] = (embed_u32)(magnitude >> 32u);
    }
    value->sign = (number < 0) ? -1 : 1;
}

/**
 * @brief Whether an exact integer is zero.
 *
 * @param[in] value The integer [BORROWS].
 * @return          1 where it is zero, else 0.
 */
static int big_is_zero(const OriorExactInteger *value)
{
    return value->sign == 0;
}

/**
 * @brief Whether an exact integer is one.
 *
 * @param[in] value The integer [BORROWS].
 * @return          1 where it is one, else 0.
 */
static int big_is_one(const OriorExactInteger *value)
{
    OriorExactInteger one;
    big_set(&one, 1);
    return orior_exact_equal(value, &one);
}

/**
 * @brief The sum of two exact integers.
 *
 * @param[in]  left   First addend [BORROWS].
 * @param[in]  right  Second addend [BORROWS].
 * @param[out] result The sum [BORROWS].
 */
static void big_add(const OriorExactInteger *left, const OriorExactInteger *right, OriorExactInteger *result)
{
    ring_require(orior_exact_add(left, right, result), "add");
}

/**
 * @brief The difference of two exact integers.
 *
 * @param[in]  left   The minuend [BORROWS].
 * @param[in]  right  The subtrahend [BORROWS].
 * @param[out] result The difference [BORROWS].
 */
static void big_sub(const OriorExactInteger *left, const OriorExactInteger *right, OriorExactInteger *result)
{
    ring_require(orior_exact_subtract(left, right, result), "subtract");
}

/**
 * @brief The product of two exact integers.
 *
 * @param[in]  left   First factor [BORROWS].
 * @param[in]  right  Second factor [BORROWS].
 * @param[out] result The product [BORROWS].
 */
void big_mul(const OriorExactInteger *left, const OriorExactInteger *right, OriorExactInteger *result)
{
    ring_require(orior_exact_multiply(left, right, result), "multiply");
}

/**
 * @brief The quotient of a division that leaves no remainder.
 *
 * @param[in]  numerator The dividend [BORROWS].
 * @param[in]  divisor   The divisor [BORROWS].
 * @param[out] quotient  The quotient [BORROWS].
 */
void big_div_exact(const OriorExactInteger *numerator, const OriorExactInteger *divisor, OriorExactInteger *quotient)
{
    ring_require(orior_exact_divide_exact(numerator, divisor, quotient), "exact division");
}

/**
 * @brief The greatest common divisor of the magnitudes of two exact integers.
 *
 * @param[in]  left   First integer [BORROWS].
 * @param[in]  right  Second integer [BORROWS].
 * @param[out] result The divisor [BORROWS].
 */
static void big_gcd(const OriorExactInteger *left, const OriorExactInteger *right, OriorExactInteger *result)
{
    ring_require(orior_exact_gcd(left, right, result), "gcd");
}

/**
 * @brief The least common multiple of two positive exact integers.
 *
 * @param[in]  left   First integer [BORROWS].
 * @param[in]  right  Second integer [BORROWS].
 * @param[out] result The multiple [BORROWS].
 */
void big_lcm(const OriorExactInteger *left, const OriorExactInteger *right, OriorExactInteger *result)
{
    OriorExactInteger divisor;
    big_gcd(left, right, &divisor);
    OriorExactInteger product;
    big_mul(left, right, &product);
    big_div_exact(&product, &divisor, result);
}

/**
 * @brief The product of an exact integer and a machine integer.
 *
 * @param[in]  value  The exact integer [BORROWS].
 * @param[in]  factor The machine integer.
 * @param[out] result The product [BORROWS].
 */
void big_mul_small(const OriorExactInteger *value, embed_i64 factor, OriorExactInteger *result)
{
    OriorExactInteger other;
    big_set(&other, factor);
    big_mul(value, &other, result);
}

embed_word big_text(const OriorExactInteger *value, char *text, embed_word capacity)
{
    if (big_is_zero(value))
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(text, capacity);
            mmgr_line_put(&buffer_line, "0");
            (void)mmgr_line_finish(&buffer_line);
        }
        return 1u;
    }
    // Chunks of nine decimal digits, least significant first. A width of 32 limbs holds 309 digits, thus
    // 35 chunks. The bound below is generous for every width that this ring uses.
    enum
    {
        RING_TEXT_CHUNKS = 2048
    };
    static embed_u32 chunk[RING_TEXT_CHUNKS];
    embed_word chunks = 0u;
    OriorExactInteger rest = *value;
    rest.sign = 1;
    OriorExactInteger billion;
    big_set(&billion, 1000000000);
    while (!big_is_zero(&rest))
    {
        OriorExactInteger quotient;
        OriorExactInteger remainder;
        ring_require(orior_exact_divide(&rest, &billion, &quotient, &remainder), "divide");
        if (chunks >= RING_TEXT_CHUNKS)
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  a number is too long to print");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            platform_process_ended(2);
        }
        chunk[chunks] = remainder.limb[0];
        chunks += 1u;
        rest = quotient;
    }
    embed_word used = 0u;
    if (value->sign < 0)
    {
        VerbaLinea formed_line_1 = mmgr_line_over(text + used, capacity - used);
        mmgr_line_put(&formed_line_1, "-");
        (void)mmgr_line_finish(&formed_line_1);
        used += (embed_word)(int)formed_line_1.at;
    }
    VerbaLinea formed_line_2 = mmgr_line_over(text + used, capacity - used);
    mmgr_line_decimal(&formed_line_2, (unsigned)chunk[chunks - 1u], 1u);
    (void)mmgr_line_finish(&formed_line_2);
    used += (embed_word)(int)formed_line_2.at;
    for (embed_word at = chunks - 1u; at > 0u; at -= 1u)
    {
        VerbaLinea formed_line_3 = mmgr_line_over(text + used, capacity - used);
        mmgr_line_decimal(&formed_line_3, (unsigned)chunk[at - 1u], 9u);
        (void)mmgr_line_finish(&formed_line_3);
        used += (embed_word)(int)formed_line_3.at;
    }
    return used;
}

/**
 * @brief Writes an exact integer to a stream.
 *
 * @param[in] value The integer [BORROWS].
 * @param[in] out   The stream [BORROWS].
 */
static void big_print(const OriorExactInteger *value, PlatformFile *out)
{
    static char text[20000];
    big_text(value, text, EMBED_SIZEOF(text));
    platform_file_text_put(text, out);
}

/* ---------------------------------------------------------------- polynomials */

/**
 * @brief Makes room for a count of terms, counted before the terms fill. Each caller reserves the bound of its terms
 *        before its first push, and so the room grows at most once.
 *
 * @param[in,out] poly  The polynomial [BORROWS].
 * @param[in]     count The count.
 */
static void poly_reserve(PiPoly *poly, embed_word count)
{
    if (count <= poly->capacity)
    {
        return;
    }
    // The terms last in the polynomial until poly_free. No call below the caller holds that life: the persistent tier
    poly->terms = (PiTerm *)ring_memory(platform_cell_grown(poly->terms, poly->capacity * EMBED_SIZEOF(PiTerm),
                                                            count * EMBED_SIZEOF(PiTerm),
                                                            platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    poly->capacity = count;
}

/**
 * @brief Appends a term above every term present. This stores no zero term.
 *
 * @param[in,out] poly      The polynomial [BORROWS].
 * @param[in]     power     The power of pi, above every power present.
 * @param[in]     real      The real part [BORROWS].
 * @param[in]     imaginary The imaginary part [BORROWS].
 */
static void poly_push(PiPoly *poly, embed_i32 power, const OriorExactInteger *real, const OriorExactInteger *imaginary)
{
    if (big_is_zero(real) && big_is_zero(imaginary))
    {
        return;
    }
    poly_reserve(poly, poly->count + 1u);
    poly->terms[poly->count].power = power;
    poly->terms[poly->count].real = *real;
    poly->terms[poly->count].imaginary = *imaginary;
    poly->count += 1u;
}

/**
 * @brief The empty polynomial, which is zero.
 *
 * @param[out] poly The polynomial [BORROWS].
 */
void poly_empty(PiPoly *poly)
{
    poly->terms = EMBED_NULL;
    poly->count = 0u;
    poly->capacity = 0u;
}

void poly_free(PiPoly *poly)
{
    platform_cell_released(poly->terms, platform_place_g_program_owner);
    poly_empty(poly);
}

void poly_term(PiPoly *poly, embed_i32 power, embed_i64 real, embed_i64 imaginary)
{
    poly_empty(poly);
    OriorExactInteger real_value;
    OriorExactInteger imaginary_value;
    big_set(&real_value, real);
    big_set(&imaginary_value, imaginary);
    poly_reserve(poly, 1u);
    poly_push(poly, power, &real_value, &imaginary_value);
}

/**
 * @brief A copy of a polynomial.
 *
 * @param[in]  source The polynomial [BORROWS].
 * @param[out] copy   The copy [BORROWS].
 */
static void poly_copy(const PiPoly *source, PiPoly *copy)
{
    poly_empty(copy);
    poly_reserve(copy, source->count);
    if (source->count > 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = copy->terms, .src = source->terms,
                   .bytes = source->count * EMBED_SIZEOF(PiTerm));
    }
    copy->count = source->count;
}

/**
 * @brief The sum of two polynomials.
 *
 * @param[in]  left  First addend [BORROWS].
 * @param[in]  right Second addend [BORROWS].
 * @param[out] sum   The sum [BORROWS].
 */
void poly_add(const PiPoly *left, const PiPoly *right, PiPoly *sum)
{
    poly_empty(sum);
    poly_reserve(sum, left->count + right->count);
    embed_word left_at = 0u;
    embed_word right_at = 0u;
    while ((left_at < left->count) || (right_at < right->count))
    {
        if ((right_at >= right->count) ||
            ((left_at < left->count) && (left->terms[left_at].power < right->terms[right_at].power)))
        {
            poly_push(sum, left->terms[left_at].power, &left->terms[left_at].real, &left->terms[left_at].imaginary);
            left_at += 1u;
        }
        else if ((left_at >= left->count) || (right->terms[right_at].power < left->terms[left_at].power))
        {
            poly_push(sum, right->terms[right_at].power, &right->terms[right_at].real,
                      &right->terms[right_at].imaginary);
            right_at += 1u;
        }
        else
        {
            OriorExactInteger real;
            OriorExactInteger imaginary;
            big_add(&left->terms[left_at].real, &right->terms[right_at].real, &real);
            big_add(&left->terms[left_at].imaginary, &right->terms[right_at].imaginary, &imaginary);
            poly_push(sum, left->terms[left_at].power, &real, &imaginary);
            left_at += 1u;
            right_at += 1u;
        }
    }
}

void poly_mul(const PiPoly *left, const PiPoly *right, PiPoly *product)
{
    poly_empty(product);
    if ((left->count == 0u) || (right->count == 0u))
    {
        return;
    }
    const embed_i32 lowest = left->terms[0].power + right->terms[0].power;
    const embed_i32 highest = left->terms[left->count - 1u].power + right->terms[right->count - 1u].power;
    // The span is at least one, because highest is never below lowest.
    const embed_word span = (embed_word)(highest - lowest) + 1u;
    OriorExactInteger *const real = (OriorExactInteger *)ring_memory(platform_cell_cleared(
        span, EMBED_SIZEOF(OriorExactInteger), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    OriorExactInteger *const imaginary = (OriorExactInteger *)ring_memory(platform_cell_cleared(
        span, EMBED_SIZEOF(OriorExactInteger), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word left_at = 0u; left_at < left->count; left_at += 1u)
    {
        const PiTerm *const one = &left->terms[left_at];
        for (embed_word right_at = 0u; right_at < right->count; right_at += 1u)
        {
            const PiTerm *const other = &right->terms[right_at];
            // The offset is in range, because each power lies between the lowest and the highest sum.
            const embed_word at = (embed_word)((one->power + other->power) - lowest);
            OriorExactInteger first;
            OriorExactInteger second;
            big_mul(&one->real, &other->real, &first);
            big_mul(&one->imaginary, &other->imaginary, &second);
            big_sub(&first, &second, &first);
            big_add(&real[at], &first, &real[at]);
            big_mul(&one->real, &other->imaginary, &first);
            big_mul(&one->imaginary, &other->real, &second);
            big_add(&first, &second, &first);
            big_add(&imaginary[at], &first, &imaginary[at]);
        }
    }
    poly_reserve(product, span);
    for (embed_word at = 0u; at < span; at += 1u)
    {
        // The offset is below the span, which fits embed_i32, because the powers do.
        poly_push(product, lowest + (embed_i32)at, &real[at], &imaginary[at]);
    }
    platform_cell_released(real, platform_place_g_program_owner);
    platform_cell_released(imaginary, platform_place_g_program_owner);
}

/**
 * @brief A polynomial times an exact integer.
 *
 * @param[in]  poly   The polynomial [BORROWS].
 * @param[in]  factor The factor [BORROWS].
 * @param[out] result The product [BORROWS].
 */
void poly_scale_big(const PiPoly *poly, const OriorExactInteger *factor, PiPoly *result)
{
    poly_empty(result);
    if (big_is_zero(factor))
    {
        return;
    }
    poly_reserve(result, poly->count);
    for (embed_word at = 0u; at < poly->count; at += 1u)
    {
        OriorExactInteger real;
        OriorExactInteger imaginary;
        big_mul(&poly->terms[at].real, factor, &real);
        big_mul(&poly->terms[at].imaginary, factor, &imaginary);
        poly_push(result, poly->terms[at].power, &real, &imaginary);
    }
}

/**
 * @brief A polynomial times a machine integer.
 *
 * @param[in]  poly   The polynomial [BORROWS].
 * @param[in]  factor The factor.
 * @param[out] result The product [BORROWS].
 */
void poly_scale(const PiPoly *poly, embed_i64 factor, PiPoly *result)
{
    OriorExactInteger big_factor;
    big_set(&big_factor, factor);
    poly_scale_big(poly, &big_factor, result);
}

/**
 * @brief Negates a polynomial in place.
 *
 * @param[in,out] poly The polynomial [BORROWS].
 */
void poly_negate(PiPoly *poly)
{
    for (embed_word at = 0u; at < poly->count; at += 1u)
    {
        poly->terms[at].real.sign = -poly->terms[at].real.sign;
        poly->terms[at].imaginary.sign = -poly->terms[at].imaginary.sign;
    }
}

/**
 * @brief The conjugate of a polynomial: each imaginary part negated.
 *
 * @param[in]  poly   The polynomial [BORROWS].
 * @param[out] result The conjugate [BORROWS].
 */
void poly_conj(const PiPoly *poly, PiPoly *result)
{
    poly_copy(poly, result);
    for (embed_word at = 0u; at < result->count; at += 1u)
    {
        result->terms[at].imaginary.sign = -result->terms[at].imaginary.sign;
    }
}

/**
 * @brief The real part of a polynomial.
 *
 * @param[in]  poly   The polynomial [BORROWS].
 * @param[out] result The real part [BORROWS].
 */
static void poly_real(const PiPoly *poly, PiPoly *result)
{
    poly_empty(result);
    OriorExactInteger zero;
    orior_exact_zero(&zero);
    poly_reserve(result, poly->count);
    for (embed_word at = 0u; at < poly->count; at += 1u)
    {
        poly_push(result, poly->terms[at].power, &poly->terms[at].real, &zero);
    }
}

/**
 * @brief Brings a running divisor down to its gcd with every integer of a polynomial.
 *
 * @param[in]     poly    The polynomial [BORROWS].
 * @param[in,out] current The running divisor [BORROWS].
 */
static void poly_gcd(const PiPoly *poly, OriorExactInteger *current)
{
    for (embed_word at = 0u; at < poly->count; at += 1u)
    {
        big_gcd(current, &poly->terms[at].real, current);
        big_gcd(current, &poly->terms[at].imaginary, current);
        if (big_is_one(current))
        {
            return;
        }
    }
}

/**
 * @brief Divides every integer of a polynomial by a divisor of all of them, in place.
 *
 * @param[in,out] poly    The polynomial [BORROWS].
 * @param[in]     divisor The divisor [BORROWS].
 */
static void poly_divide(PiPoly *poly, const OriorExactInteger *divisor)
{
    if (big_is_one(divisor))
    {
        return;
    }
    for (embed_word at = 0u; at < poly->count; at += 1u)
    {
        big_div_exact(&poly->terms[at].real, divisor, &poly->terms[at].real);
        big_div_exact(&poly->terms[at].imaginary, divisor, &poly->terms[at].imaginary);
    }
}

int poly_equal(const PiPoly *left, const PiPoly *right)
{
    if (left->count != right->count)
    {
        return 0;
    }
    for (embed_word at = 0u; at < left->count; at += 1u)
    {
        if ((left->terms[at].power != right->terms[at].power) ||
            !orior_exact_equal(&left->terms[at].real, &right->terms[at].real) ||
            !orior_exact_equal(&left->terms[at].imaginary, &right->terms[at].imaginary))
        {
            return 0;
        }
    }
    return 1;
}

void poly_print(const PiPoly *poly, PlatformFile *out)
{
    if (poly->count == 0u)
    {
        platform_file_text_put("0", out);
        return;
    }
    for (embed_word at = 0u; at < poly->count; at += 1u)
    {
        const PiTerm *const term = &poly->terms[at];
        if (at > 0u)
        {
            platform_file_text_put(" + ", out);
        }
        if (big_is_zero(&term->imaginary))
        {
            big_print(&term->real, out);
        }
        else if (big_is_zero(&term->real))
        {
            big_print(&term->imaginary, out);
            platform_file_text_put(" i", out);
        }
        else
        {
            platform_file_text_put("(", out);
            big_print(&term->real, out);
            platform_file_text_put(" + ", out);
            big_print(&term->imaginary, out);
            platform_file_text_put(" i)", out);
        }
        if (term->power == 1)
        {
            platform_file_text_put(" pi", out);
        }
        else if (term->power != 0)
        {
            mmgr_line_put(platform_file_line(out), " pi^");
            mmgr_line_decimal_signed(platform_file_line(out), (int)term->power);
        }
    }
}

/* ---------------------------------------------------------------- ratios */

void ratio_free(RingRatio *ratio)
{
    poly_free(&ratio->poly);
}

void ratio_make(RingRatio *ratio, PiPoly *poly, const OriorExactInteger *denominator)
{
    ratio->poly = *poly;
    poly_empty(poly);
    ratio->denominator = *denominator;
    if (ratio->denominator.sign < 0)
    {
        poly_negate(&ratio->poly);
        ratio->denominator.sign = 1;
    }
    OriorExactInteger divisor = ratio->denominator;
    if (ratio->poly.count > 0u)
    {
        poly_gcd(&ratio->poly, &divisor);
    }
    poly_divide(&ratio->poly, &divisor);
    big_div_exact(&ratio->denominator, &divisor, &ratio->denominator);
}

int ratio_is_zero(const RingRatio *ratio)
{
    return ratio->poly.count == 0u;
}

int ratio_equal(const RingRatio *left, const RingRatio *right)
{
    return poly_equal(&left->poly, &right->poly) && orior_exact_equal(&left->denominator, &right->denominator);
}

void ratio_add(const RingRatio *left, const RingRatio *right, RingRatio *sum)
{
    OriorExactInteger common;
    big_lcm(&left->denominator, &right->denominator, &common);
    OriorExactInteger left_factor;
    OriorExactInteger right_factor;
    big_div_exact(&common, &left->denominator, &left_factor);
    big_div_exact(&common, &right->denominator, &right_factor);
    PiPoly left_scaled;
    PiPoly right_scaled;
    poly_scale_big(&left->poly, &left_factor, &left_scaled);
    poly_scale_big(&right->poly, &right_factor, &right_scaled);
    PiPoly total;
    poly_add(&left_scaled, &right_scaled, &total);
    poly_free(&left_scaled);
    poly_free(&right_scaled);
    ratio_make(sum, &total, &common);
}

void ratio_mul(const RingRatio *left, const RingRatio *right, RingRatio *product)
{
    PiPoly poly;
    poly_mul(&left->poly, &right->poly, &poly);
    OriorExactInteger denominator;
    big_mul(&left->denominator, &right->denominator, &denominator);
    ratio_make(product, &poly, &denominator);
}

void ratio_scale(const RingRatio *ratio, embed_i64 numerator, embed_i64 denominator, RingRatio *result)
{
    PiPoly poly;
    poly_scale(&ratio->poly, numerator, &poly);
    OriorExactInteger scaled;
    big_mul_small(&ratio->denominator, denominator, &scaled);
    ratio_make(result, &poly, &scaled);
}

/**
 * @brief The real part of a ratio.
 *
 * @param[in]  ratio  The ratio [BORROWS].
 * @param[out] result The real part [BORROWS].
 */
void ratio_real_part(const RingRatio *ratio, RingRatio *result)
{
    PiPoly poly;
    poly_real(&ratio->poly, &poly);
    ratio_make(result, &poly, &ratio->denominator);
}

void ratio_power(const RingRatio *ratio, embed_u32 exponent, RingRatio *result)
{
    PiPoly poly;
    poly_term(&poly, 0, 1, 0);
    OriorExactInteger denominator;
    big_set(&denominator, 1);
    for (embed_u32 step = 0u; step < exponent; step += 1u)
    {
        PiPoly next;
        poly_mul(&poly, &ratio->poly, &next);
        poly_free(&poly);
        poly = next;
        big_mul(&denominator, &ratio->denominator, &denominator);
    }
    ratio_make(result, &poly, &denominator);
}

embed_i32 ratio_pi_degree(const RingRatio *ratio)
{
    return ratio->poly.terms[ratio->poly.count - 1u].power;
}

void ratio_print(const RingRatio *ratio, PlatformFile *out)
{
    if (big_is_one(&ratio->denominator))
    {
        poly_print(&ratio->poly, out);
        return;
    }
    platform_file_text_put("(", out);
    poly_print(&ratio->poly, out);
    platform_file_text_put(") / ", out);
    big_print(&ratio->denominator, out);
}

void decay_rate(Viscosity viscosity, embed_i64 factor, RingRatio *rate)
{
    PiPoly poly;
    poly_term(&poly, 2, factor * viscosity.numerator, 0);
    OriorExactInteger denominator;
    big_set(&denominator, 1);
    ring_require(orior_exact_scale_by_ten(&denominator, viscosity.places), "scale");
    ratio_make(rate, &poly, &denominator);
}

/* ---------------------------------------------------------------- modes */

/**
 * @brief Orders two modes, axis 0 first.
 *
 * @param[in] left  First mode [BORROWS].
 * @param[in] right Second mode [BORROWS].
 * @return          -1, 0 or 1.
 */
int mode_compare(const embed_i32 left[TORUS_AXES], const embed_i32 right[TORUS_AXES])
{
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        if (left[axis] != right[axis])
        {
            return (left[axis] < right[axis]) ? -1 : 1;
        }
    }
    return 0;
}

/**
 * @brief The order of two mode entries, for qsort.
 *
 * @param[in] left  First entry [BORROWS].
 * @param[in] right Second entry [BORROWS].
 * @return          -1, 0 or 1.
 */
static int entry_order(const void *left, const void *right)
{
    return mode_compare(((const ModeEntry *)left)->mode, ((const ModeEntry *)right)->mode);
}

embed_i64 norm_of(const embed_i32 mode[TORUS_AXES])
{
    return ((embed_i64)mode[0] * mode[0]) + ((embed_i64)mode[1] * mode[1]) + ((embed_i64)mode[2] * mode[2]);
}

/* ---------------------------------------------------------------- scalar fields */

/**
 * @brief Makes room for a count of modes, counted before the modes fill. Each caller reserves the bound of its modes
 *        before its first push, and so the room grows at most once.
 *
 * @param[in,out] scalar The field [BORROWS].
 * @param[in]     count  The count.
 */
void scalar_reserve(TorusScalar *scalar, embed_word count)
{
    if (count <= scalar->capacity)
    {
        return;
    }
    // The entries last in the scalar until scalar_free. No call below the caller holds that life: the persistent tier
    scalar->entries = (ModeEntry *)ring_memory(
        platform_cell_grown(scalar->entries, scalar->capacity * EMBED_SIZEOF(ModeEntry),
                            count * EMBED_SIZEOF(ModeEntry), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    scalar->capacity = count;
}

/**
 * @brief Appends a mode and takes its polynomial. This frees a zero polynomial, and does not store it.
 *
 * @param[in,out] scalar The field under assembly [BORROWS].
 * @param[in]     mode   The mode [BORROWS].
 * @param[in,out] poly   The polynomial. The field owns it after the call [OWNS].
 */
void scalar_push(TorusScalar *scalar, const embed_i32 mode[TORUS_AXES], PiPoly *poly)
{
    if (poly->count == 0u)
    {
        poly_free(poly);
        return;
    }
    scalar_reserve(scalar, scalar->count + 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = scalar->entries[scalar->count].mode, .src = mode,
               .bytes = EMBED_SIZEOF(embed_i32) * TORUS_AXES);
    scalar->entries[scalar->count].poly = *poly;
    poly_empty(poly);
    scalar->count += 1u;
}

/**
 * @brief An empty field under assembly, with no modes.
 *
 * @param[out] scalar The field [BORROWS].
 */
void scalar_begin(TorusScalar *scalar)
{
    scalar->entries = EMBED_NULL;
    scalar->count = 0u;
    scalar->capacity = 0u;
    big_set(&scalar->denominator, 1);
}

/**
 * @brief Ends the assembly of a field: sorts the modes and normalizes against a denominator.
 *
 * @param[in,out] scalar      The field, with distinct modes in any order [BORROWS].
 * @param[in]     denominator The denominator, not zero [BORROWS].
 */
void scalar_finish(TorusScalar *scalar, const OriorExactInteger *denominator)
{
    if (scalar->count > 1u)
    {
        {
            // the sort of MMgr, a merge through a temporary cell of every element
            void *const sort_scratch =
                platform_cell_taken((unsigned long long)(scalar->count) * (EMBED_SIZEOF(ModeEntry)),
                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            if (sort_scratch == EMBED_NULL)
            {
                platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
                platform_process_ended(1);
            }
            (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = scalar->entries, .bytes = EMBED_SIZEOF(ModeEntry),
                             .scratch = sort_scratch, .count = scalar->count, .order = entry_order);
            platform_cell_released(sort_scratch, platform_place_g_program_owner);
        }
    }
    scalar->denominator = *denominator;
    if (scalar->denominator.sign < 0)
    {
        for (embed_word at = 0u; at < scalar->count; at += 1u)
        {
            poly_negate(&scalar->entries[at].poly);
        }
        scalar->denominator.sign = 1;
    }
    OriorExactInteger divisor = scalar->denominator;
    for (embed_word at = 0u; (at < scalar->count) && !big_is_one(&divisor); at += 1u)
    {
        poly_gcd(&scalar->entries[at].poly, &divisor);
    }
    for (embed_word at = 0u; at < scalar->count; at += 1u)
    {
        poly_divide(&scalar->entries[at].poly, &divisor);
    }
    big_div_exact(&scalar->denominator, &divisor, &scalar->denominator);
}

/**
 * @brief The entry of a field at a mode, or EMBED_NULL where the field does not carry it.
 *
 * @param[in] scalar The field, with modes in ascending order [BORROWS].
 * @param[in] mode   The mode [BORROWS].
 * @return           The entry, or EMBED_NULL.
 */
const ModeEntry *scalar_find(const TorusScalar *scalar, const embed_i32 mode[TORUS_AXES])
{
    embed_word low = 0u;
    embed_word high = scalar->count;
    while (low < high)
    {
        const embed_word middle = low + ((high - low) / 2u);
        const int order = mode_compare(scalar->entries[middle].mode, mode);
        if (order == 0)
        {
            return &scalar->entries[middle];
        }
        if (order < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return EMBED_NULL;
}

void scalar_free(TorusScalar *scalar)
{
    for (embed_word at = 0u; at < scalar->count; at += 1u)
    {
        poly_free(&scalar->entries[at].poly);
    }
    platform_cell_released(scalar->entries, platform_place_g_program_owner);
    scalar_begin(scalar);
}

void scalar_zero(TorusScalar *scalar)
{
    scalar_begin(scalar);
}

void scalar_copy(const TorusScalar *source, TorusScalar *copy)
{
    scalar_begin(copy);
    scalar_reserve(copy, source->count);
    for (embed_word at = 0u; at < source->count; at += 1u)
    {
        PiPoly poly;
        poly_copy(&source->entries[at].poly, &poly);
        scalar_push(copy, source->entries[at].mode, &poly);
    }
    copy->denominator = source->denominator;
}

int scalar_is_zero(const TorusScalar *scalar)
{
    return scalar->count == 0u;
}

int scalar_equal(const TorusScalar *left, const TorusScalar *right)
{
    if ((left->count != right->count) || !orior_exact_equal(&left->denominator, &right->denominator))
    {
        return 0;
    }
    for (embed_word at = 0u; at < left->count; at += 1u)
    {
        if ((mode_compare(left->entries[at].mode, right->entries[at].mode) != 0) ||
            !poly_equal(&left->entries[at].poly, &right->entries[at].poly))
        {
            return 0;
        }
    }
    return 1;
}

int scalar_has_mode(const TorusScalar *scalar, const embed_i32 mode[TORUS_AXES])
{
    return scalar_find(scalar, mode) != EMBED_NULL;
}

void scalar_add(const TorusScalar *left, const TorusScalar *right, TorusScalar *sum)
{
    OriorExactInteger common;
    big_lcm(&left->denominator, &right->denominator, &common);
    OriorExactInteger left_factor;
    OriorExactInteger right_factor;
    big_div_exact(&common, &left->denominator, &left_factor);
    big_div_exact(&common, &right->denominator, &right_factor);
    scalar_begin(sum);
    scalar_reserve(sum, left->count + right->count);
    embed_word left_at = 0u;
    embed_word right_at = 0u;
    while ((left_at < left->count) || (right_at < right->count))
    {
        const int order = (right_at >= right->count) ? -1
                          : (left_at >= left->count)
                              ? 1
                              : mode_compare(left->entries[left_at].mode, right->entries[right_at].mode);
        PiPoly poly;
        if (order < 0)
        {
            poly_scale_big(&left->entries[left_at].poly, &left_factor, &poly);
            scalar_push(sum, left->entries[left_at].mode, &poly);
            left_at += 1u;
        }
        else if (order > 0)
        {
            poly_scale_big(&right->entries[right_at].poly, &right_factor, &poly);
            scalar_push(sum, right->entries[right_at].mode, &poly);
            right_at += 1u;
        }
        else
        {
            PiPoly left_scaled;
            PiPoly right_scaled;
            poly_scale_big(&left->entries[left_at].poly, &left_factor, &left_scaled);
            poly_scale_big(&right->entries[right_at].poly, &right_factor, &right_scaled);
            poly_add(&left_scaled, &right_scaled, &poly);
            poly_free(&left_scaled);
            poly_free(&right_scaled);
            scalar_push(sum, left->entries[left_at].mode, &poly);
            left_at += 1u;
            right_at += 1u;
        }
    }
    scalar_finish(sum, &common);
}

void scalar_neg(const TorusScalar *scalar, TorusScalar *result)
{
    scalar_copy(scalar, result);
    for (embed_word at = 0u; at < result->count; at += 1u)
    {
        poly_negate(&result->entries[at].poly);
    }
}

/**
 * @brief The difference of two scalar fields.
 *
 * @param[in]  left       The minuend [BORROWS].
 * @param[in]  right      The subtrahend [BORROWS].
 * @param[out] difference The difference [BORROWS].
 */
void scalar_sub(const TorusScalar *left, const TorusScalar *right, TorusScalar *difference)
{
    TorusScalar negative;
    scalar_neg(right, &negative);
    scalar_add(left, &negative, difference);
    scalar_free(&negative);
}

void scalar_scale(const TorusScalar *scalar, embed_i64 numerator, embed_i64 denominator, TorusScalar *result)
{
    scalar_begin(result);
    scalar_reserve(result, scalar->count);
    for (embed_word at = 0u; at < scalar->count; at += 1u)
    {
        PiPoly poly;
        poly_scale(&scalar->entries[at].poly, numerator, &poly);
        scalar_push(result, scalar->entries[at].mode, &poly);
    }
    OriorExactInteger scaled;
    big_mul_small(&scalar->denominator, denominator, &scaled);
    scalar_finish(result, &scaled);
}

void scalar_times(const TorusScalar *scalar, const RingRatio *ratio, TorusScalar *result)
{
    scalar_begin(result);
    scalar_reserve(result, scalar->count);
    for (embed_word at = 0u; at < scalar->count; at += 1u)
    {
        PiPoly poly;
        poly_mul(&scalar->entries[at].poly, &ratio->poly, &poly);
        scalar_push(result, scalar->entries[at].mode, &poly);
    }
    OriorExactInteger scaled;
    big_mul(&scalar->denominator, &ratio->denominator, &scaled);
    scalar_finish(result, &scaled);
}

/**
 * @brief The product of two scalar fields: a linear convolution of their modes, exact and unaliased.
 *
 * @param[in]  left    First factor [BORROWS].
 * @param[in]  right   Second factor [BORROWS].
 * @param[out] product The product [BORROWS].
 */
void scalar_mul(const TorusScalar *left, const TorusScalar *right, TorusScalar *product)
{
    const embed_word pairs = left->count * right->count;
    ModeEntry *const terms =
        (pairs > 0u) ? (ModeEntry *)ring_memory(platform_cell_taken(
                           pairs * EMBED_SIZEOF(ModeEntry), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY))
                     : EMBED_NULL;
    embed_word made = 0u;
    for (embed_word left_at = 0u; left_at < left->count; left_at += 1u)
    {
        for (embed_word right_at = 0u; right_at < right->count; right_at += 1u)
        {
            for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
            {
                terms[made].mode[axis] = left->entries[left_at].mode[axis] + right->entries[right_at].mode[axis];
            }
            poly_mul(&left->entries[left_at].poly, &right->entries[right_at].poly, &terms[made].poly);
            made += 1u;
        }
    }
    if (made > 1u)
    {
        {
            // the sort of MMgr, a merge through a temporary cell of every element
            void *const sort_scratch = platform_cell_taken((unsigned long long)(made) * (EMBED_SIZEOF(ModeEntry)),
                                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            if (sort_scratch == EMBED_NULL)
            {
                platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
                platform_process_ended(1);
            }
            (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = terms, .bytes = EMBED_SIZEOF(ModeEntry),
                             .scratch = sort_scratch, .count = made, .order = entry_order);
            platform_cell_released(sort_scratch, platform_place_g_program_owner);
        }
    }
    scalar_begin(product);
    scalar_reserve(product, made);
    embed_word at = 0u;
    while (at < made)
    {
        PiPoly total = terms[at].poly;
        embed_word next = at + 1u;
        while ((next < made) && (mode_compare(terms[next].mode, terms[at].mode) == 0))
        {
            PiPoly sum;
            poly_add(&total, &terms[next].poly, &sum);
            poly_free(&total);
            poly_free(&terms[next].poly);
            total = sum;
            next += 1u;
        }
        scalar_push(product, terms[at].mode, &total);
        at = next;
    }
    platform_cell_released(terms, platform_place_g_program_owner);
    OriorExactInteger denominator;
    big_mul(&left->denominator, &right->denominator, &denominator);
    scalar_finish(product, &denominator);
}

void scalar_derivative(const TorusScalar *scalar, unsigned axis, TorusScalar *result)
{
    scalar_begin(result);
    scalar_reserve(result, scalar->count);
    for (embed_word at = 0u; at < scalar->count; at += 1u)
    {
        PiPoly factor;
        poly_term(&factor, 1, 0, 2 * (embed_i64)scalar->entries[at].mode[axis]);
        PiPoly poly;
        poly_mul(&scalar->entries[at].poly, &factor, &poly);
        poly_free(&factor);
        scalar_push(result, scalar->entries[at].mode, &poly);
    }
    scalar_finish(result, &scalar->denominator);
}

/**
 * @brief The Laplacian of a scalar field: each mode times -4 pi^2 |k|^2.
 *
 * @param[in]  scalar The field [BORROWS].
 * @param[out] result The Laplacian [BORROWS].
 */
void scalar_laplacian(const TorusScalar *scalar, TorusScalar *result)
{
    scalar_begin(result);
    scalar_reserve(result, scalar->count);
    for (embed_word at = 0u; at < scalar->count; at += 1u)
    {
        PiPoly factor;
        poly_term(&factor, 2, -4 * norm_of(scalar->entries[at].mode), 0);
        PiPoly poly;
        poly_mul(&scalar->entries[at].poly, &factor, &poly);
        poly_free(&factor);
        scalar_push(result, scalar->entries[at].mode, &poly);
    }
    scalar_finish(result, &scalar->denominator);
}

/**
 * @brief A copy of the modes of a field that a test keeps, over the same denominator.
 *
 * @param[in]  scalar The field [BORROWS].
 * @param[in]  keep   Whether to keep a mode [BORROWS].
 * @param[in]  shell  A value that the test reads.
 * @param[in]  other  A mode that the test reads, or EMBED_NULL [BORROWS].
 * @param[out] result The field of kept modes [BORROWS].
 */
void scalar_filter(const TorusScalar *scalar,
                   int (*retain)(const embed_i32 mode[TORUS_AXES], embed_i64 shell, const embed_i32 *other),
                   embed_i64 shell, const embed_i32 *other, TorusScalar *result)
{
    scalar_begin(result);
    scalar_reserve(result, scalar->count);
    for (embed_word at = 0u; at < scalar->count; at += 1u)
    {
        if (retain(scalar->entries[at].mode, shell, other))
        {
            PiPoly poly;
            poly_copy(&scalar->entries[at].poly, &poly);
            scalar_push(result, scalar->entries[at].mode, &poly);
        }
    }
    scalar_finish(result, &scalar->denominator);
}

/**
 * @brief Keeps every mode but the zero mode.
 *
 * @param[in] mode  The mode [BORROWS].
 * @param[in] shell Unused.
 * @param[in] other Unused [BORROWS].
 * @return          1 where the mode is not zero.
 */
static int mode_nonzero(const embed_i32 mode[TORUS_AXES], embed_i64 shell, const embed_i32 *other)
{
    (void)shell;
    (void)other;
    return norm_of(mode) != 0;
}

/**
 * @brief Keeps the modes with |k|^2 equal to the shell.
 *
 * @param[in] mode  The mode [BORROWS].
 * @param[in] shell The shell.
 * @param[in] other Unused [BORROWS].
 * @return          1 where the mode lies on the shell.
 */
static int mode_on_shell(const embed_i32 mode[TORUS_AXES], embed_i64 shell, const embed_i32 *other)
{
    (void)other;
    return norm_of(mode) == shell;
}

/**
 * @brief Keeps every mode but one.
 *
 * @param[in] mode  The mode [BORROWS].
 * @param[in] shell Unused.
 * @param[in] other The mode to drop [BORROWS].
 * @return          1 where the mode is not that one.
 */
static int mode_not_other(const embed_i32 mode[TORUS_AXES], embed_i64 shell, const embed_i32 *other)
{
    (void)shell;
    return mode_compare(mode, other) != 0;
}

void scalar_without_mean(const TorusScalar *scalar, TorusScalar *result)
{
    scalar_filter(scalar, mode_nonzero, 0, EMBED_NULL, result);
}

void scalar_in_shell(const TorusScalar *scalar, embed_i64 shell, TorusScalar *result)
{
    scalar_filter(scalar, mode_on_shell, shell, EMBED_NULL, result);
}

void scalar_without_mode(const TorusScalar *scalar, const embed_i32 mode[TORUS_AXES], TorusScalar *result)
{
    scalar_filter(scalar, mode_not_other, 0, mode, result);
}
