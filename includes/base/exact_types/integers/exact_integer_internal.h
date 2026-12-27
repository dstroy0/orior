// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// What the exact_integer_*.c pieces share: its includes, types and the functions one piece calls in another
#ifndef EXACT_INTEGER_INTERNAL_H
#define EXACT_INTEGER_INTERNAL_H

/*
 *
 * Every use falls under AGPL-3.0-or-later unless you have explicit permission. That permission is either a
 * negotiated commercial licensing contract or an educator's license issued to you personally.
 */
/**
 * @file exact_integer_internal.h
 * @brief The portable C11 reference for the limb transform, the check for each other arm.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note Nothing here uses an intrinsic, a compiler extension or a 128 bit type. A target with a
 *       C11 compiler builds this and gets the right answer, and the vectorized arms exist only to
 *       get the same answer sooner.
 */
#include "embed_types.h"
#include "exact_integer.h"

#include "exact_cells.h"

/** @brief Bits per limb. */
#define LIMB_BITS 32u

/** @brief The base a limb counts in, stored as 64 bit, wide enough that two limbs multiply cleanly. */
#define LIMB_BASE ((embed_u64)1u << LIMB_BITS)

/** @brief All below the limb boundary, to take the low half of a 64 bit accumulator. */
#define LIMB_MASK ((embed_u64)0xFFFFFFFFu)

/** @brief Max decimal digits one limb takes in a single multiply, since 10^9 is below 2^32. */
#define LIMB_DECIMAL_DIGITS 9u

#define EXACT_LIMBS ((embed_word)ORIOR_EXACT_LIMBS)

// The work copies of a call at the width are one block, which the build places. The block is on the local stack while
// the width is at max ORIOR_EXACT_STACK_LIMBS, and on the temporary tier of the pool past it. No stack bounds a width.
// Where the pool cannot meet a block, the call gives ORIOR_EXACT_WILL_NOT_FIT.
#if (ORIOR_EXACT_LIMBS) <= (ORIOR_EXACT_STACK_LIMBS)
#define EXACT_SCRATCH(name_, count_)                                                                                   \
    embed_u32 name_##_on_stack[count_];                                                                                \
    embed_u32 *const name_ = name_##_on_stack
#define EXACT_SCRATCH_VALID(name_) (1)
#define EXACT_SCRATCH_RELEASE(name_) ((void)(name_))
#define EXACT_VALUE(name_)                                                                                             \
    OriorExactInteger name_##_on_stack;                                                                                \
    OriorExactInteger *const name_ = &name_##_on_stack
#define EXACT_VALUE_RELEASE(name_) ((void)(name_))
#else
#define EXACT_SCRATCH(name_, count_) embed_u32 *const name_ = exact_work_taken((embed_word)(count_), 0)
#define EXACT_SCRATCH_VALID(name_) ((name_) != EMBED_NULL)
#define EXACT_SCRATCH_RELEASE(name_) exact_work_released(name_)
#define EXACT_VALUE(name_)                                                                                             \
    OriorExactInteger *const name_ =                                                                                   \
        (OriorExactInteger *)g_exact_guard->temporary_buf_alloc(EMBED_SIZEOF(OriorExactInteger), g_exact_owner)
#define EXACT_VALUE_RELEASE(name_) g_exact_guard->buf_release((name_), g_exact_owner)
#endif

void orior_exact_zero(OriorExactInteger *value);

int magnitude_compare(const embed_u32 *left, const embed_u32 *right);

int magnitude_is_zero(const embed_u32 *value);

embed_word magnitude_used(const embed_u32 *value);

int orior_exact_equal(const OriorExactInteger *left, const OriorExactInteger *right);

void settle_sign(OriorExactInteger *result, embed_i32 sign);

OriorExactStatus orior_exact_add(const OriorExactInteger *left, const OriorExactInteger *right,
                                 OriorExactInteger *result);

embed_u32 limbs_add(embed_u32 *result, const embed_u32 *left, const embed_u32 *right, embed_word count);

embed_u32 limbs_subtract(embed_u32 *result, const embed_u32 *left, const embed_u32 *right, embed_word count);

embed_u32 limbs_accumulate(embed_u32 *value, embed_word count, const embed_u32 *added, embed_word added_count);

embed_u32 limbs_deduct(embed_u32 *value, embed_word count, const embed_u32 *taken, embed_word taken_count);

void limbs_long_product(embed_u32 *result, const embed_u32 *left, embed_word left_count, const embed_u32 *right,
                        embed_word right_count);

int limbs_product(embed_u32 *result, const embed_u32 *left, embed_word left_count, const embed_u32 *right,
                  embed_word right_count);

// A ring element modulo 2^n + 1, n = 32 limbs, is limbs + 1 words that hold a value from 0 to 2^n. In this ring 2 is a
// root of unity (2^(2n) = 1). Each twiddle of the transform is a shift, and the code rounds nothing.
#define TRANSFORM_BASE_LIMBS 64u

unsigned int bits_ceiling_log(embed_word value);

void fermat_add(embed_u32 *result, const embed_u32 *left, const embed_u32 *right, embed_word limbs);

void fermat_subtract(embed_u32 *result, const embed_u32 *left, const embed_u32 *right, embed_word limbs);

void fermat_negate(embed_u32 *value, embed_word limbs);

void fermat_shift(embed_u32 *result, const embed_u32 *value, embed_word shift, embed_word limbs, embed_u32 *scratch);

int transform_product(embed_u32 *wide, const embed_u32 *left, embed_word left_used, const embed_u32 *right,
                      embed_word right_used);

unsigned int limb_leading_zeros(embed_u32 word);

embed_word limbs_used(const embed_u32 *value, embed_word count);

void magnitude_divide(const embed_u32 *top, const embed_u32 *bottom, embed_u32 *quotient, embed_u32 *rest,
                      embed_u32 *work);

void limbs_ladder_product(embed_u32 *result, const embed_u32 *left, embed_word left_count, const embed_u32 *right,
                          embed_word right_count);

// quotient = floor(top / bottom) and rest = top - quotient bottom, on operands of any length, by the division that
// magnitude_divide would choose for them. The quotient takes top - bottom + 1 limbs of their used lengths, or 1 where
// the top is the shorter, and rest takes the bottom's used limbs. 1, or 0 where the bottom is zero or the pool cannot
// meet the workspace
int limbs_ladder_divide(const embed_u32 *top, embed_word top_used, const embed_u32 *bottom, embed_word bottom_used,
                        embed_u32 *quotient, embed_u32 *rest);

/**
 * @brief Where each part of a decimal text sits, found before the arithmetic starts.
 *
 * @note Every range is a pair of byte offsets into the text, the second one past the last byte. An
 *       empty range has both offsets equal.
 */
typedef struct
{
    embed_i32 sign;              /**< -1 where the text opened with '-', 1 otherwise. */
    embed_word integer_from;     /**< First digit before the point. */
    embed_word integer_to;       /**< One past the last digit before the point. */
    embed_word fraction_from;    /**< First digit after the point. */
    embed_word fraction_to;      /**< One past the last digit after the point. */
    embed_word uncertainty_from; /**< First digit inside the brackets. */
    embed_word uncertainty_to;   /**< One past the last digit inside the brackets. */
    int carried;                 /**< 1 where the text carried a bracketed uncertainty, else 0. */
} DecimalLayout;

#endif
