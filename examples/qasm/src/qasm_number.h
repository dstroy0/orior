// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qasm_number.h: rationals, reals and the numbers of the field (qasm.h includes the parts in order)
#ifndef QASM_NUMBER_H
#define QASM_NUMBER_H

#include "qasm_circuit.h"

#ifdef __cplusplus
extern "C"
{
#endif

// Exact qubits, ported from exact_qubits.py, mps_qubits.py, symbolic_qubits.py and boundary_lens.py, which sit beside
// this header. An amplitude is an element of Q(sqrt2)[i] represented as four exact rationals. The numbers keep H's
// 1/sqrt2 and T's (1 + i)/sqrt2 exact, with no rounding. A value past the exact integer's width errors, and it never
// wraps.

// The widest dense state: 2^30 amplitudes. The index of an amplitude is an unsigned long long either way.
#define QASM_DENSE_QUBITS_MAX 30u

    // A rational as Python's Fraction stores one: the denominator positive, no factor common to the two, and zero as
    // 0/1.
    typedef struct
    {
        OriorExactInteger numerator;
        OriorExactInteger denominator;
    } QasmRational;

    // A number of Q(sqrt2): rational + sqrt2 x sqrt2.
    typedef struct
    {
        QasmRational rational;
        QasmRational sqrt2;
    } QasmRealNumber;

    // A number of Q(sqrt2)[i]: real + i imaginary.
    typedef struct
    {
        QasmRealNumber real;
        QasmRealNumber imaginary;
    } QasmNumber;

// 0/1, 1/1, -1/1, 1/2, -1/2 and the number one as initializers, for data the build arranges
#define QASM_RATIONAL_ZERO_INITIALIZER {{{0u}, 0}, {{1u}, 1}}
#define QASM_RATIONAL_ONE_INITIALIZER {{{1u}, 1}, {{1u}, 1}}
#define QASM_RATIONAL_MINUS_ONE_INITIALIZER {{{1u}, -1}, {{1u}, 1}}
#define QASM_RATIONAL_HALF_INITIALIZER {{{1u}, 1}, {{2u}, 1}}
#define QASM_RATIONAL_MINUS_HALF_INITIALIZER {{{1u}, -1}, {{2u}, 1}}
#define QASM_NUMBER_ONE_INITIALIZER                                                                                    \
    {                                                                                                                  \
        {QASM_RATIONAL_ONE_INITIALIZER, QASM_RATIONAL_ZERO_INITIALIZER},                                               \
        {                                                                                                              \
            QASM_RATIONAL_ZERO_INITIALIZER, QASM_RATIONAL_ZERO_INITIALIZER                                             \
        }                                                                                                              \
    }

// Room for the text of any number in either form, with its terminator. That is eight integers of the decimal digits of
// the width (log10 2 < 0.302), each with its sign and separator. The characters of the form itself add to them.
#define QASM_NUMBER_TEXT_CAPACITY                                                                                      \
    ((8ULL * ((((unsigned long long)(ORIOR_EXACT_BITS) * 302ULL) / 1000ULL) + 4ULL)) + 32ULL)

    // The arithmetic below reads only the pointers that the caller gives it. `error` is never EMBED_NULL.

    static const QasmNumber qasm_number_zero = {{QASM_RATIONAL_ZERO_INITIALIZER, QASM_RATIONAL_ZERO_INITIALIZER},
                                                {QASM_RATIONAL_ZERO_INITIALIZER, QASM_RATIONAL_ZERO_INITIALIZER}};
    static const QasmNumber qasm_number_one = QASM_NUMBER_ONE_INITIALIZER;
    static const QasmNumber qasm_number_minus_one = {
        {QASM_RATIONAL_MINUS_ONE_INITIALIZER, QASM_RATIONAL_ZERO_INITIALIZER},
        {QASM_RATIONAL_ZERO_INITIALIZER, QASM_RATIONAL_ZERO_INITIALIZER}};
    // 1/sqrt2, represented as sqrt2/2
    static const QasmNumber qasm_number_half_sqrt2 = {{QASM_RATIONAL_ZERO_INITIALIZER, QASM_RATIONAL_HALF_INITIALIZER},
                                                      {QASM_RATIONAL_ZERO_INITIALIZER, QASM_RATIONAL_ZERO_INITIALIZER}};
    // e^{i pi/4} = (1 + i)/sqrt2, the controlled-T phase, and its conjugate e^{-i pi/4}
    static const QasmNumber qasm_number_eighth_turn = {
        {QASM_RATIONAL_ZERO_INITIALIZER, QASM_RATIONAL_HALF_INITIALIZER},
        {QASM_RATIONAL_ZERO_INITIALIZER, QASM_RATIONAL_HALF_INITIALIZER}};
    static const QasmNumber qasm_number_eighth_turn_back = {
        {QASM_RATIONAL_ZERO_INITIALIZER, QASM_RATIONAL_HALF_INITIALIZER},
        {QASM_RATIONAL_ZERO_INITIALIZER, QASM_RATIONAL_MINUS_HALF_INITIALIZER}};

    // numerator / denominator, reduced; a zero denominator errors
    long qasm_rational_set(QasmRational *value, long long numerator, long long denominator, EngineError *error);

    // Each result may alias either operand. On an error the result does not change.
    long qasm_rational_add(const QasmRational *left, const QasmRational *right, QasmRational *sum, EngineError *error);

    long qasm_rational_subtract(const QasmRational *left, const QasmRational *right, QasmRational *difference,
                                EngineError *error);

    long qasm_rational_multiply(const QasmRational *left, const QasmRational *right, QasmRational *product,
                                EngineError *error);

    // a zero divisor errors
    long qasm_rational_divide(const QasmRational *numerator, const QasmRational *divisor, QasmRational *quotient,
                              EngineError *error);

    void qasm_rational_negate(const QasmRational *value, QasmRational *negated);

    int qasm_rational_equal(const QasmRational *left, const QasmRational *right);

    int qasm_rational_is_zero(const QasmRational *value);

    // the text Python's str(Fraction) gives: "numerator" where the denominator is 1, "numerator/denominator" otherwise
    long qasm_rational_text(const QasmRational *value, char *text, embed_word capacity, EngineError *error);

    long qasm_number_add(const QasmNumber *left, const QasmNumber *right, QasmNumber *sum, EngineError *error);

    long qasm_number_subtract(const QasmNumber *left, const QasmNumber *right, QasmNumber *difference,
                              EngineError *error);

    long qasm_number_multiply(const QasmNumber *left, const QasmNumber *right, QasmNumber *product, EngineError *error);

    // the inverse of x is its conjugate over |x|^2. The inverse of r0 + r1 sqrt2 is r0 - r1 sqrt2 over r0^2 - 2 r1^2,
    // and zero errors
    long qasm_number_invert(const QasmNumber *value, QasmNumber *inverse, EngineError *error);

    // x/sqrt2: (a + b sqrt2)/sqrt2 = b + (a/2) sqrt2 on each part, the step H takes
    long qasm_number_half_sqrt2_times(const QasmNumber *value, QasmNumber *product, EngineError *error);

    // |x|^2 = real part squared plus imaginary part squared, a number whose imaginary parts are 0
    long qasm_number_norm(const QasmNumber *value, QasmNumber *norm, EngineError *error);

    void qasm_number_negate(const QasmNumber *value, QasmNumber *negated);

    // i x
    void qasm_number_i_times(const QasmNumber *value, QasmNumber *product);

    void qasm_number_conjugate(const QasmNumber *value, QasmNumber *conjugate);

    int qasm_number_equal(const QasmNumber *left, const QasmNumber *right);

    int qasm_number_is_zero(const QasmNumber *value);

    // The bytes of a number for a seal, little-endian. Each rational gives its numerator, then its denominator. Each of
    // these gives its sign (4 bytes), then its used limbs (a 4-byte count, then 4 bytes a limb). Two equal numbers give
    // the same bytes at any width. With bytes EMBED_NULL it only counts. It returns the count either way.
    embed_word qasm_number_bytes(const QasmNumber *value, unsigned char *bytes);

    // mps_qubits' f_str without its float: "a + b i", each part "p", "q*sqrt2" or "(p + q*sqrt2)"
    long qasm_number_text(const QasmNumber *value, char *text, embed_word capacity, EngineError *error);

    // symbolic_qubits' k_short: "p", "q i" or "p + q i", each part "p", "qsqrt2", "sqrt2" or "(p+qsqrt2)"
    long qasm_number_short_text(const QasmNumber *value, char *text, embed_word capacity, EngineError *error);

    // A field the chain runs over, unchanged: Q(sqrt2)[i] or its rational functions. An element's storage is either
    // filled with zero bytes or contains a live element. Copy and each operation write storage of either type,
    // and they release what it contained. Release frees what the storage contains and leaves it zero bytes. A result
    // may alias an operand.
    typedef struct
    {
        embed_word element_bytes;
        const void *zero;
        const void *one;
        long (*copy)(const void *from, void *to, EngineError *error);
        void (*release)(void *element);
        long (*add)(const void *left, const void *right, void *sum, EngineError *error);
        long (*subtract)(const void *left, const void *right, void *difference, EngineError *error);
        long (*multiply)(const void *left, const void *right, void *product, EngineError *error);
        long (*invert)(const void *value, void *inverse, EngineError *error);
        long (*conjugate)(const void *value, void *conjugate, EngineError *error);
        int (*is_zero)(const void *value);
    } QasmField;

    // Q(sqrt2)[i]; its elements are QasmNumber
    const QasmField *qasm_field_of_numbers(void);

#ifdef __cplusplus
}
#endif

#endif
