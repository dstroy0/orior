// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qasm_symbolic_polynomial.c: polynomials
#include "../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "qasm_symbolic_internal.h"

int qasm_symbolic_text_put(QasmText *builder, const char *piece)
{
    const embed_word count = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = piece, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if ((builder->fits != 0) && (count < (builder->capacity - builder->length)))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &builder->text[builder->length], .src = piece, .bytes = count);
        builder->length += count;
        builder->text[builder->length] = '\0';
    }
    else
    {
        builder->fits = 0;
    }
    return builder->fits;
}

int qasm_text_exponent(QasmText *builder, int exponent)
{
    char digits[16];
    unsigned int length = 0u;
    // the magnitude is taken in unsigned arithmetic, where negating INT_MIN is defined
    unsigned int left = (exponent < 0) ? (0u - (unsigned int)exponent) : (unsigned int)exponent;
    digits[15] = '\0';
    do
    {
        // a digit is 0 to 9. '0' plus it is an ASCII digit, which a char represents
        digits[14u - length] = (char)('0' + (int)(left % 10u));
        left /= 10u;
        length += 1u;
    } while (left != 0u);
    if (exponent < 0)
    {
        digits[14u - length] = '-';
        length += 1u;
    }
    return qasm_symbolic_text_put(builder, &digits[15u - length]);
}

void qasm_polynomial_release(QasmPolynomial *polynomial)
{
    platform_cell_released(polynomial->coefficients, platform_place_g_program_owner);
    polynomial->coefficients = EMBED_NULL;
    polynomial->count = 0u;
    polynomial->low = 0;
}

// the powers low .. low + count - 1, every coefficient zero; the polynomial is empty on an error
long qasm_polynomial_alloc(long long low, unsigned long long count, QasmPolynomial *polynomial, EngineError *error)
{
    polynomial->low = 0;
    polynomial->count = 0u;
    polynomial->coefficients = EMBED_NULL;
    // the bound is a positive int. It widens to long long exactly and re-signs to unsigned long long exactly
    const long long max = (long long)QASM_EXPONENT_MAX;
    const int count_ok = (count <= (unsigned long long)max);
    // read only once the count is within the bound, below 2^31. It re-signs to long long exactly
    const long long high = count_ok ? (low + (long long)((count > 0ULL) ? (count - 1ULL) : 0ULL)) : 0LL;
    const int ok = count_ok && (low >= -max) && (high <= max);
    if (QASM_CHECK(ok, polynomial, error, ENGINE_ERROR_REQUEST) == 0)
    {
        return QASM_ERROR;
    }
    if (count == 0ULL)
    {
        return 0L;
    }
    // The count is within the exponent bound, below 2^31. It fits in an embed_word. The coefficients last past this
    // call with the polynomial, until the caller gives it back. No call below the caller holds that life: the
    // persistent tier
    QasmNumber *const coefficients = (QasmNumber *)platform_cell_taken(
        (embed_word)count * EMBED_SIZEOF(QasmNumber), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (QASM_CHECK(coefficients != EMBED_NULL, polynomial, error, ENGINE_ERROR_RESOURCE) == 0)
    {
        return QASM_ERROR;
    }
    for (unsigned long long index = 0ULL; index < count; index += 1ULL)
    {
        coefficients[index] = qasm_number_zero;
    }
    // low and count are within the exponent bound, checked above. Each fits its narrower type
    polynomial->low = (int)low;
    polynomial->count = (unsigned int)count;
    polynomial->coefficients = coefficients;
    return 0L;
}

// the zero coefficients at both ends dropped; none left is the zero polynomial
void qasm_polynomial_trim(QasmPolynomial *polynomial)
{
    unsigned int first = 0u;
    while ((first < polynomial->count) && qasm_number_is_zero(&polynomial->coefficients[first]))
    {
        first += 1u;
    }
    if (first == polynomial->count)
    {
        qasm_polynomial_release(polynomial);
        return;
    }
    unsigned int last = polynomial->count - 1u;
    while (qasm_number_is_zero(&polynomial->coefficients[last]))
    {
        last -= 1u;
    }
    const unsigned int length = (last - first) + 1u;
    if (first > 0u)
    {
        // an unsigned int count widens to embed_word exactly
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &polynomial->coefficients[0],
                   .src = &polynomial->coefficients[first], .bytes = (embed_word)length * EMBED_SIZEOF(QasmNumber));
    }
    // first is below the count, and low + first stays within the exponent bound the allocation checked
    polynomial->low += (int)first;
    polynomial->count = length;
}

long qasm_polynomial_copy(const QasmPolynomial *from, QasmPolynomial *to, EngineError *error)
{
    const long status = qasm_polynomial_alloc(from->low, from->count, to, error);
    for (unsigned int index = 0u; (status == 0L) && (index < from->count); index += 1u)
    {
        to->coefficients[index] = from->coefficients[index];
    }
    return status;
}

long long qasm_polynomial_high(const QasmPolynomial *polynomial)
{
    // an int widens to long long exactly, and the count, below 2^31 by the exponent bound, re-signs to it exactly
    return (long long)polynomial->low + (long long)polynomial->count - 1LL;
}

long qasm_polynomial_add(const QasmPolynomial *left, const QasmPolynomial *right, QasmPolynomial *sum,
                         EngineError *error)
{
    if (left->count == 0u)
    {
        return qasm_polynomial_copy(right, sum, error);
    }
    if (right->count == 0u)
    {
        return qasm_polynomial_copy(left, sum, error);
    }
    const long long low = (left->low < right->low) ? left->low : right->low;
    const long long left_high = qasm_polynomial_high(left);
    const long long right_high = qasm_polynomial_high(right);
    const long long high = (left_high > right_high) ? left_high : right_high;
    // high is at least low. The count is positive
    long status = qasm_polynomial_alloc(low, (unsigned long long)((high - low) + 1LL), sum, error);
    for (unsigned int index = 0u; (status == 0L) && (index < left->count); index += 1u)
    {
        // the offset is the difference of two exponents, low the smaller. It is non-negative and below the count
        QasmNumber *const at = &sum->coefficients[(embed_word)((left->low - low) + index)];
        status = qasm_number_add(at, &left->coefficients[index], at, error);
    }
    for (unsigned int index = 0u; (status == 0L) && (index < right->count); index += 1u)
    {
        // as above
        QasmNumber *const at = &sum->coefficients[(embed_word)((right->low - low) + index)];
        status = qasm_number_add(at, &right->coefficients[index], at, error);
    }
    if (status == 0L)
    {
        qasm_polynomial_trim(sum);
    }
    return status;
}

long qasm_polynomial_negate(const QasmPolynomial *value, QasmPolynomial *negated, EngineError *error)
{
    const long status = qasm_polynomial_copy(value, negated, error);
    for (unsigned int index = 0u; (status == 0L) && (index < negated->count); index += 1u)
    {
        qasm_number_negate(&negated->coefficients[index], &negated->coefficients[index]);
    }
    return status;
}

long qasm_polynomial_multiply(const QasmPolynomial *left, const QasmPolynomial *right, QasmPolynomial *product,
                              EngineError *error)
{
    if ((left->count == 0u) || (right->count == 0u))
    {
        return qasm_polynomial_alloc(0, 0ULL, product, error);
    }
    // unsigned int counts widen to unsigned long long exactly, and int lows to long long. Neither sum wraps
    const unsigned long long count = (unsigned long long)left->count + (unsigned long long)right->count - 1ULL;
    long status = qasm_polynomial_alloc((long long)left->low + (long long)right->low, count, product, error);
    for (unsigned int outer = 0u; (status == 0L) && (outer < left->count); outer += 1u)
    {
        for (unsigned int inner = 0u; (status == 0L) && (inner < right->count); inner += 1u)
        {
            QasmNumber term;
            // outer widens to embed_word exactly. The sum of the two indices cannot wrap an unsigned int
            QasmNumber *const at = &product->coefficients[(embed_word)outer + inner];
            status = qasm_number_multiply(&left->coefficients[outer], &right->coefficients[inner], &term, error);
            status = (status == 0L) ? qasm_number_add(at, &term, at, error) : status;
        }
    }
    if (status == 0L)
    {
        qasm_polynomial_trim(product);
    }
    return status;
}

long qasm_polynomial_scale(const QasmPolynomial *value, const QasmNumber *scalar, QasmPolynomial *scaled,
                           EngineError *error)
{
    long status = qasm_polynomial_copy(value, scaled, error);
    for (unsigned int index = 0u; (status == 0L) && (index < scaled->count); index += 1u)
    {
        status = qasm_number_multiply(&scaled->coefficients[index], scalar, &scaled->coefficients[index], error);
    }
    if (status == 0L)
    {
        qasm_polynomial_trim(scaled);
    }
    return status;
}

// p_divmod: ordinary polynomials, no negative power in either, the divisor nonzero
long qasm_polynomial_divide(const QasmPolynomial *numerator, const QasmPolynomial *divisor, QasmPolynomial *quotient,
                            QasmPolynomial *remainder, EngineError *error)
{
    const int ok = (divisor->count > 0u) && (divisor->low >= 0) && ((numerator->count == 0u) || (numerator->low >= 0));
    if (QASM_CHECK(ok, numerator, error, ENGINE_ERROR_LOGIC) == 0)
    {
        return QASM_ERROR;
    }
    if (numerator->count == 0u)
    {
        const long status = qasm_polynomial_alloc(0, 0ULL, quotient, error);
        return (status == 0L) ? qasm_polynomial_alloc(0, 0ULL, remainder, error) : status;
    }
    const long long numerator_degree = qasm_polynomial_high(numerator);
    const long long divisor_degree = qasm_polynomial_high(divisor);
    // the difference is taken only where the numerator's degree is at least the divisor's. It re-signs exactly
    const unsigned long long quotient_count =
        (numerator_degree >= divisor_degree) ? (unsigned long long)((numerator_degree - divisor_degree) + 1LL) : 0ULL;
    // the degree is non-negative here. The power count is positive
    long status = qasm_polynomial_alloc(0, (unsigned long long)numerator_degree + 1ULL, remainder, error);
    status = (status == 0L) ? qasm_polynomial_alloc(0, quotient_count, quotient, error) : status;
    for (unsigned int index = 0u; (status == 0L) && (index < numerator->count); index += 1u)
    {
        // the numerator's lowest power is non-negative, bounded above. It re-signs to embed_word exactly
        remainder->coefficients[(embed_word)numerator->low + index] = numerator->coefficients[index];
    }
    QasmNumber leading_inverse;
    status = (status == 0L) ? qasm_number_invert(&divisor->coefficients[divisor->count - 1u], &leading_inverse, error)
                            : status;
    for (long long degree = numerator_degree; (status == 0L) && (degree >= divisor_degree); degree -= 1LL)
    {
        // a degree here is between the divisor's and the numerator's, both within the remainder's count
        const embed_word at = (embed_word)degree;
        if (!qasm_number_is_zero(&remainder->coefficients[at]))
        {
            QasmNumber coefficient;
            // the loop maintains the degree at or above the divisor's. The shift is non-negative
            const embed_word shift = (embed_word)(degree - divisor_degree);
            status = qasm_number_multiply(&remainder->coefficients[at], &leading_inverse, &coefficient, error);
            status = (status == 0L) ? qasm_number_add(&quotient->coefficients[shift], &coefficient,
                                                      &quotient->coefficients[shift], error)
                                    : status;
            for (unsigned int index = 0u; (status == 0L) && (index < divisor->count); index += 1u)
            {
                QasmNumber term;
                // the divisor's lowest power is non-negative, bounded above. It re-signs to embed_word exactly
                QasmNumber *const target = &remainder->coefficients[(embed_word)divisor->low + index + shift];
                status = qasm_number_multiply(&coefficient, &divisor->coefficients[index], &term, error);
                status = (status == 0L) ? qasm_number_subtract(target, &term, target, error) : status;
            }
        }
    }
    if (status == 0L)
    {
        qasm_polynomial_trim(quotient);
        qasm_polynomial_trim(remainder);
    }
    return status;
}

// p_gcd: Euclid's, made monic; zero where both are zero
long qasm_polynomial_gcd(const QasmPolynomial *left, const QasmPolynomial *right, QasmPolynomial *divisor,
                         EngineError *error)
{
    QasmPolynomial first = QASM_POLYNOMIAL_EMPTY;
    QasmPolynomial second = QASM_POLYNOMIAL_EMPTY;
    long status = qasm_polynomial_copy(left, &first, error);
    status = (status == 0L) ? qasm_polynomial_copy(right, &second, error) : status;
    while ((status == 0L) && (second.count > 0u))
    {
        QasmPolynomial quotient = QASM_POLYNOMIAL_EMPTY;
        QasmPolynomial remainder = QASM_POLYNOMIAL_EMPTY;
        status = qasm_polynomial_divide(&first, &second, &quotient, &remainder, error);
        qasm_polynomial_release(&quotient);
        qasm_polynomial_release(&first);
        first = second;
        second = remainder;
    }
    if ((status == 0L) && (first.count == 0u))
    {
        status = qasm_polynomial_alloc(0, 0ULL, divisor, error);
    }
    else if (status == 0L)
    {
        QasmNumber leading_inverse;
        status = qasm_number_invert(&first.coefficients[first.count - 1u], &leading_inverse, error);
        status = (status == 0L) ? qasm_polynomial_scale(&first, &leading_inverse, divisor, error) : status;
    }
    qasm_polynomial_release(&first);
    qasm_polynomial_release(&second);
    return status;
}

void qasm_function_release_parts(QasmRationalFunction *value)
{
    qasm_polynomial_release(&value->numerator);
    qasm_polynomial_release(&value->denominator);
}
