// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_exact_integer_limbs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/base/includes/base/exact_types/integers/exact_integer_limbs.c
//
// The cases compare the products with a frozen reference: the row by row long product, Karatsuba and the slices. The
// source had them so before the column product and the one workspace a product. A product of two
// integers is one integer. Thus the source and the reference agree limb for limb on every pair, or one of them is
// wrong.
#include "base/exact_types/integers/exact_integer_internal.h"
#include "unity.h"

#define LIMBS_TEST_MAX 20000u

static embed_u32 s_left[LIMBS_TEST_MAX];
static embed_u32 s_right[LIMBS_TEST_MAX];
static embed_u32 s_product[2u * LIMBS_TEST_MAX];
static embed_u32 s_reference[2u * LIMBS_TEST_MAX];
static embed_u64 s_state;

void setUp(void)
{
    s_state = 0x9E3779B97F4A7C15ULL;
}

void tearDown(void)
{
}

static embed_u32 limbs_draw(void)
{
    s_state ^= s_state << 13;
    s_state ^= s_state >> 7;
    s_state ^= s_state << 17;
    return (embed_u32)(s_state >> 16);
}

// the patterns of a limb: every bit set, a draw, or a draw with most limbs 0 and some at the top value
#define PATTERN_ONES 0u
#define PATTERN_DRAWN 1u
#define PATTERN_SPARSE 2u
#define PATTERNS 3u

static void limbs_fill(embed_u32 *limbs, embed_word count, unsigned int pattern)
{
    for (embed_word at = 0u; at < count; at++)
    {
        const embed_u32 drawn = limbs_draw();
        if (pattern == PATTERN_ONES)
        {
            limbs[at] = 0xFFFFFFFFu;
        }
        else if (pattern == PATTERN_DRAWN)
        {
            limbs[at] = drawn;
        }
        else
        {
            limbs[at] = ((drawn & 7u) == 0u) ? 0xFFFFFFFFu : (((drawn & 7u) == 1u) ? drawn : 0u);
        }
    }
}

// ---- the frozen reference, as the source had it ----

static void reference_long_product(embed_u32 *result, const embed_u32 *left, embed_word left_count,
                                   const embed_u32 *right, embed_word right_count)
{
    for (embed_word at = 0u; at < (left_count + right_count); at++)
    {
        result[at] = 0u;
    }
    for (embed_word low = 0u; low < left_count; low++)
    {
        if (left[low] == 0u)
        {
            continue;
        }
        embed_u64 carry = 0u;
        for (embed_word high = 0u; high < right_count; high++)
        {
            const embed_u64 total =
                ((embed_u64)left[low] * (embed_u64)right[high]) + (embed_u64)result[low + high] + carry;
            result[low + high] = (embed_u32)(total & 0xFFFFFFFFu);
            carry = total >> 32u;
        }
        result[low + right_count] = (embed_u32)carry;
    }
}

static int reference_product(embed_u32 *result, const embed_u32 *left, embed_word left_count, const embed_u32 *right,
                             embed_word right_count);

static int reference_karatsuba(embed_u32 *result, const embed_u32 *left, const embed_u32 *right, embed_word count)
{
    const embed_word low = count / 2u;
    const embed_word high = count - low;
    if ((reference_product(result, left, low, right, low) == 0) ||
        (reference_product(&result[2u * low], &left[low], high, &right[low], high) == 0))
    {
        return 0;
    }
    embed_u32 *const work = exact_work_taken(4u * (high + 1u), 0);
    if (work == EMBED_NULL)
    {
        return 0;
    }
    embed_u32 *const left_sum = work;
    embed_u32 *const right_sum = &work[high + 1u];
    embed_u32 *const middle = &work[2u * (high + 1u)];
    for (embed_word at = 0u; at < high; at++)
    {
        left_sum[at] = left[low + at];
        right_sum[at] = right[low + at];
    }
    left_sum[high] = limbs_accumulate(left_sum, high, left, low);
    right_sum[high] = limbs_accumulate(right_sum, high, right, low);
    if (reference_product(middle, left_sum, high + 1u, right_sum, high + 1u) == 0)
    {
        exact_work_released(work);
        return 0;
    }
    (void)limbs_deduct(middle, 2u * (high + 1u), result, 2u * low);
    (void)limbs_deduct(middle, 2u * (high + 1u), &result[2u * low], 2u * high);
    const embed_word remaining = (2u * count) - low;
    const embed_word middle_count = (2u * (high + 1u) < remaining) ? (2u * (high + 1u)) : remaining;
    (void)limbs_accumulate(&result[low], remaining, middle, middle_count);
    exact_work_released(work);
    return 1;
}

static int reference_product(embed_u32 *result, const embed_u32 *left, embed_word left_count, const embed_u32 *right,
                             embed_word right_count)
{
    if (left_count < right_count)
    {
        const embed_u32 *const swap = left;
        left = right;
        right = swap;
        const embed_word count_swap = left_count;
        left_count = right_count;
        right_count = count_swap;
    }
    if (right_count < (embed_word)ORIOR_EXACT_KARATSUBA_LIMBS)
    {
        reference_long_product(result, left, left_count, right, right_count);
        return 1;
    }
    if (left_count == right_count)
    {
        return reference_karatsuba(result, left, right, left_count);
    }
    embed_u32 *const slice = exact_work_taken(2u * right_count, 0);
    if (slice == EMBED_NULL)
    {
        return 0;
    }
    for (embed_word at = 0u; at < (left_count + right_count); at++)
    {
        result[at] = 0u;
    }
    for (embed_word start = 0u; start < left_count; start += right_count)
    {
        const embed_word piece = ((left_count - start) < right_count) ? (left_count - start) : right_count;
        if (reference_product(slice, &left[start], piece, right, right_count) == 0)
        {
            exact_work_released(slice);
            return 0;
        }
        (void)limbs_accumulate(&result[start], (left_count + right_count) - start, slice, piece + right_count);
    }
    exact_work_released(slice);
    return 1;
}

// ---- the cases ----

// The long product against the rows, at every pair of lengths from 1 to 48 limbs and each pattern. Each column sums
// up to 48 products of 2^64 less 2^33 plus 1 at most, with every bit set
void test_exact_integer_limbs_long_product_matches_the_rows_at_every_pair_of_lengths(void)
{
    for (unsigned int pattern = 0u; pattern < PATTERNS; pattern++)
    {
        for (embed_word left_count = 1u; left_count <= 48u; left_count++)
        {
            for (embed_word right_count = 1u; right_count <= 48u; right_count++)
            {
                limbs_fill(s_left, left_count, pattern);
                limbs_fill(s_right, right_count, pattern);
                limbs_long_product(s_product, s_left, left_count, s_right, right_count);
                reference_long_product(s_reference, s_left, left_count, s_right, right_count);
                TEST_ASSERT_EQUAL_HEX32_ARRAY(s_reference, s_product, left_count + right_count);
            }
        }
    }
}

// The product against the reference at every pair of lengths from 1 to 96. Long multiplication runs below 32 limbs,
// Karatsuba on equal lengths past it, and the slices of the longer operand else
void test_exact_integer_limbs_product_matches_the_reference_at_every_pair_of_lengths(void)
{
    for (unsigned int pattern = 0u; pattern < PATTERNS; pattern++)
    {
        for (embed_word left_count = 1u; left_count <= 96u; left_count++)
        {
            for (embed_word right_count = 1u; right_count <= 96u; right_count++)
            {
                limbs_fill(s_left, left_count, pattern);
                limbs_fill(s_right, right_count, pattern);
                TEST_ASSERT_EQUAL_INT(1, limbs_product(s_product, s_left, left_count, s_right, right_count));
                TEST_ASSERT_EQUAL_INT(1, reference_product(s_reference, s_left, left_count, s_right, right_count));
                TEST_ASSERT_EQUAL_HEX32_ARRAY(s_reference, s_product, left_count + right_count);
            }
        }
    }
}

// Long operands: Karatsuba many levels deep, slices whose last piece is short, and an operand of one limb
void test_exact_integer_limbs_product_matches_the_reference_on_long_operands(void)
{
    static const embed_word PAIRS[][2] = {{1000u, 1000u}, {2500u, 2501u}, {4097u, 333u}, {7000u, 64u},
                                          {5003u, 1u},    {3333u, 3333u}, {6000u, 4000u}};
    for (unsigned int pattern = 0u; pattern < PATTERNS; pattern++)
    {
        for (embed_word pair = 0u; pair < (EMBED_SIZEOF(PAIRS) / EMBED_SIZEOF(PAIRS[0])); pair++)
        {
            const embed_word left_count = PAIRS[pair][0];
            const embed_word right_count = PAIRS[pair][1];
            limbs_fill(s_left, left_count, pattern);
            limbs_fill(s_right, right_count, pattern);
            TEST_ASSERT_EQUAL_INT(1, limbs_product(s_product, s_left, left_count, s_right, right_count));
            TEST_ASSERT_EQUAL_INT(1, reference_product(s_reference, s_left, left_count, s_right, right_count));
            TEST_ASSERT_EQUAL_HEX32_ARRAY(s_reference, s_product, left_count + right_count);
        }
    }
}

// The ladder past the transform's rung. A product has one value. Thus the transform's product of two integers equals
// the reference's
void test_exact_integer_limbs_ladder_matches_the_reference_past_the_transform(void)
{
    static const embed_word PAIRS[][2] = {{8192u, 8192u}, {9000u, 8200u}, {16384u, 12000u}};
    for (unsigned int pattern = 0u; pattern < PATTERNS; pattern++)
    {
        for (embed_word pair = 0u; pair < (EMBED_SIZEOF(PAIRS) / EMBED_SIZEOF(PAIRS[0])); pair++)
        {
            const embed_word left_count = PAIRS[pair][0];
            const embed_word right_count = PAIRS[pair][1];
            limbs_fill(s_left, left_count, pattern);
            limbs_fill(s_right, right_count, pattern);
            limbs_ladder_product(s_product, s_left, left_count, s_right, right_count);
            TEST_ASSERT_EQUAL_INT(1, reference_product(s_reference, s_left, left_count, s_right, right_count));
            TEST_ASSERT_EQUAL_HEX32_ARRAY(s_reference, s_product, left_count + right_count);
        }
    }
}

// A zero operand gives a zero product, whatever the other holds
void test_exact_integer_limbs_product_of_zero_is_zero(void)
{
    limbs_fill(s_left, 70u, PATTERN_ONES);
    for (embed_word at = 0u; at < 70u; at++)
    {
        s_right[at] = 0u;
    }
    TEST_ASSERT_EQUAL_INT(1, limbs_product(s_product, s_left, 70u, s_right, 70u));
    for (embed_word at = 0u; at < 140u; at++)
    {
        TEST_ASSERT_EQUAL_HEX32(0u, s_product[at]);
    }
    limbs_long_product(s_product, s_left, 5u, s_right, 3u);
    for (embed_word at = 0u; at < 8u; at++)
    {
        TEST_ASSERT_EQUAL_HEX32(0u, s_product[at]);
    }
}
