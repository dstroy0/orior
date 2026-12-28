// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_exact_integer_divide.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/base/includes/base/exact_types/integers/exact_integer_divide.c
//
// A division is right where quotient . bottom + rest = top and rest < bottom. The cases check that definition with the
// product of the same library, limb for limb.
#include "base/exact_types/integers/exact_integer_internal.h"
#include "unity.h"

#define DIVIDE_TEST_MAX 40000u

static embed_u32 s_top[DIVIDE_TEST_MAX];
static embed_u32 s_bottom[DIVIDE_TEST_MAX];
static embed_u32 s_quotient[DIVIDE_TEST_MAX];
static embed_u32 s_rest[DIVIDE_TEST_MAX];
static embed_u32 s_rebuilt[2u * DIVIDE_TEST_MAX];
static embed_u64 s_state;

void setUp(void)
{
    s_state = 0xC2B2AE3D27D4EB4FULL;
}

void tearDown(void)
{
}

static embed_u32 divide_draw(void)
{
    s_state ^= s_state << 13;
    s_state ^= s_state >> 7;
    s_state ^= s_state << 17;
    return (embed_u32)(s_state >> 16);
}

static void divide_fill(embed_u32 *limbs, embed_word count, int ones)
{
    for (embed_word at = 0u; at < count; at++)
    {
        limbs[at] = (ones != 0) ? 0xFFFFFFFFu : divide_draw();
    }
    // the top limb is never zero. Thus the used length is the count
    if (limbs[count - 1u] == 0u)
    {
        limbs[count - 1u] = 1u;
    }
}

// quotient . bottom + rest against the top, and rest against the bottom
static void divide_check(embed_word top_used, embed_word bottom_used)
{
    TEST_ASSERT_EQUAL_INT(1, limbs_ladder_divide(s_top, top_used, s_bottom, bottom_used, s_quotient, s_rest));
    const embed_word quotient_limbs = (top_used >= bottom_used) ? ((top_used - bottom_used) + 1u) : 1u;
    const embed_word limbs = quotient_limbs + bottom_used;
    for (embed_word at = 0u; at < limbs; at++)
    {
        s_rebuilt[at] = 0u;
    }
    limbs_ladder_product(s_rebuilt, s_quotient, quotient_limbs, s_bottom, bottom_used);
    (void)limbs_accumulate(s_rebuilt, limbs, s_rest, bottom_used);
    for (embed_word at = 0u; at < limbs; at++)
    {
        TEST_ASSERT_EQUAL_HEX32((at < top_used) ? s_top[at] : 0u, s_rebuilt[at]);
    }
    // rest < bottom: the first limb from the top where they differ is lower in rest
    embed_word at = bottom_used;
    while ((at > 0u) && (s_rest[at - 1u] == s_bottom[at - 1u]))
    {
        at--;
    }
    TEST_ASSERT_TRUE(at > 0u);
    TEST_ASSERT_TRUE(s_rest[at - 1u] < s_bottom[at - 1u]);
}

// Every pair of lengths from 1 to 40 limbs, drawn and with every bit set. The pairs hold long division, a divisor of
// one limb, and a top shorter than the bottom
void test_exact_integer_divide_ladder_divide_meets_its_definition_at_every_pair_of_lengths(void)
{
    for (int ones = 0; ones <= 1; ones++)
    {
        for (embed_word top_used = 1u; top_used <= 40u; top_used++)
        {
            for (embed_word bottom_used = 1u; bottom_used <= 40u; bottom_used++)
            {
                divide_fill(s_top, top_used, ones);
                divide_fill(s_bottom, bottom_used, 0);
                divide_check(top_used, bottom_used);
            }
        }
    }
}

// Lengths past the Newton rung, where the quotient and the divisor both reach ORIOR_EXACT_NEWTON_LIMBS, and just under
void test_exact_integer_divide_ladder_divide_meets_its_definition_past_the_newton_rung(void)
{
    static const embed_word PAIRS[][2] = {{20000u, 9000u}, {16384u, 8192u}, {30000u, 4000u}, {12000u, 11999u}};
    for (embed_word pair = 0u; pair < (EMBED_SIZEOF(PAIRS) / EMBED_SIZEOF(PAIRS[0])); pair++)
    {
        divide_fill(s_top, PAIRS[pair][0], 0);
        divide_fill(s_bottom, PAIRS[pair][1], 0);
        divide_check(PAIRS[pair][0], PAIRS[pair][1]);
    }
}

// A product divided by one factor gives the other and no rest
void test_exact_integer_divide_ladder_divide_of_a_product_is_exact(void)
{
    divide_fill(s_top, 300u, 0);
    divide_fill(s_bottom, 120u, 0);
    limbs_ladder_product(s_rebuilt, s_top, 300u, s_bottom, 120u);
    TEST_ASSERT_EQUAL_INT(1, limbs_ladder_divide(s_rebuilt, 420u, s_bottom, 120u, s_quotient, s_rest));
    for (embed_word at = 0u; at < 300u; at++)
    {
        TEST_ASSERT_EQUAL_HEX32(s_top[at], s_quotient[at]);
    }
    for (embed_word at = 0u; at < 120u; at++)
    {
        TEST_ASSERT_EQUAL_HEX32(0u, s_rest[at]);
    }
}

// The division refuses a zero divisor
void test_exact_integer_divide_ladder_divide_refuses_zero(void)
{
    s_top[0] = 7u;
    s_bottom[0] = 0u;
    TEST_ASSERT_EQUAL_INT(0, limbs_ladder_divide(s_top, 1u, s_bottom, 1u, s_quotient, s_rest));
}
