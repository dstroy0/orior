// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_arith.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/base/includes/base/arith/arith.c
//
// Its cases come from the first suite test_arith.
//
// test_arith.c: the arithmetic on a double's bits. The floor, ceiling and rounding at whole values, halves and
// negatives. The absolute value and the remainder, and the root against its square. The sine and cosine at the axes
// and against their identity. The exponential and the logarithm as each other's inverse, and the power.
//
// The floor and the ceiling as integers, the whole root at each square, and the clamp. The cube root, the tangent and
// the arc sine, two to a power and the logarithm of base ten. The logarithm and the root of a subnormal value. The
// scale of a value into the subnormal range, which rounds once
#include "base/arith/arith.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_floor_and_ceiling_cut_at_whole_values(void)
{
    TEST_ASSERT_EQUAL_DOUBLE(2.0, arith_floor(2.7));
    TEST_ASSERT_EQUAL_DOUBLE(-3.0, arith_floor(-2.3));
    TEST_ASSERT_EQUAL_DOUBLE(2.0, arith_floor(2.0));
    TEST_ASSERT_EQUAL_DOUBLE(-2.0, arith_floor(-2.0));
    TEST_ASSERT_EQUAL_DOUBLE(0.0, arith_floor(0.4));
    TEST_ASSERT_EQUAL_DOUBLE(-1.0, arith_floor(-0.4));
    TEST_ASSERT_EQUAL_DOUBLE(3.0, arith_ceil(2.1));
    TEST_ASSERT_EQUAL_DOUBLE(-2.0, arith_ceil(-2.9));
    TEST_ASSERT_EQUAL_DOUBLE(1.0, arith_ceil(0.1));
    TEST_ASSERT_EQUAL_DOUBLE(0.0, arith_ceil(-0.1));
    TEST_ASSERT_EQUAL_DOUBLE(123456789012345.0, arith_floor(123456789012345.5));
    TEST_ASSERT_EQUAL_DOUBLE(9007199254740993.0, arith_floor(9007199254740993.0));
    TEST_ASSERT_EQUAL_FLOAT(4.0F, arith_floor_f32(4.9F));
    TEST_ASSERT_EQUAL_FLOAT(5.0F, arith_ceil_f32(4.1F));
}

void test_round_takes_a_half_away_from_zero(void)
{
    TEST_ASSERT_EQUAL_DOUBLE(3.0, arith_round(2.5));
    TEST_ASSERT_EQUAL_DOUBLE(-3.0, arith_round(-2.5));
    TEST_ASSERT_EQUAL_DOUBLE(2.0, arith_round(2.4999));
    TEST_ASSERT_EQUAL_DOUBLE(-2.0, arith_round(-2.4999));
    TEST_ASSERT_EQUAL_DOUBLE(0.0, arith_round(0.25));
    TEST_ASSERT_EQUAL_DOUBLE(1.0, arith_round(0.5));
    TEST_ASSERT_EQUAL_INT64(-3LL, arith_round_whole(-2.5));
    TEST_ASSERT_EQUAL_INT64(7LL, arith_round_whole(6.75));
    TEST_ASSERT_EQUAL_FLOAT(13.0F, arith_round_f32(12.5F));
}

void test_absolute_value_least_max_and_remainder(void)
{
    TEST_ASSERT_EQUAL_DOUBLE(2.5, arith_abs(-2.5));
    TEST_ASSERT_EQUAL_DOUBLE(2.5, arith_abs(2.5));
    TEST_ASSERT_EQUAL_FLOAT(1.25F, arith_abs_f32(-1.25F));
    TEST_ASSERT_EQUAL_DOUBLE(1.0, arith_min(1.0, 2.0));
    TEST_ASSERT_EQUAL_DOUBLE(2.0, arith_max(1.0, 2.0));
    TEST_ASSERT_EQUAL_FLOAT(0.0F, arith_min_f32(0.0F, 0.5F));
    TEST_ASSERT_EQUAL_FLOAT(1.0F, arith_max_f32(0.3F, 1.0F));
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 1.5, arith_remainder(7.5, 3.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 2.0, arith_remainder(14.0, 4.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.25, arith_remainder(1000000.25, 1.0));
}

void test_root_squares_back_to_its_value(void)
{
    const double values[6] = {0.0, 1.0, 2.0, 0.0001, 12345.678, 1.0e12};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        const double root = arith_root(values[at]);
        TEST_ASSERT_DOUBLE_WITHIN(values[at] * 1e-14 + 1e-300, values[at], root * root);
    }
    TEST_ASSERT_EQUAL_DOUBLE(3.0, arith_root(9.0));
    TEST_ASSERT_EQUAL_DOUBLE(0.0, arith_root(-4.0));
    TEST_ASSERT_FLOAT_WITHIN(1e-6F, 1.4142135F, arith_root_f32(2.0F));
}

void test_sine_and_cosine_at_the_axes_and_their_identity(void)
{
    TEST_ASSERT_DOUBLE_WITHIN(1e-15, 0.0, arith_sin(0.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-15, 1.0, arith_cos(0.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-14, 1.0, arith_sin(ARITH_PI / 2.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-14, 0.0, arith_cos(ARITH_PI / 2.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-14, 0.0, arith_sin(ARITH_PI));
    TEST_ASSERT_DOUBLE_WITHIN(1e-14, -1.0, arith_cos(ARITH_PI));
    TEST_ASSERT_DOUBLE_WITHIN(1e-14, -1.0, arith_sin(3.0 * ARITH_PI / 2.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-14, 0.5, arith_sin(ARITH_PI / 6.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-14, 0.5, arith_cos(ARITH_PI / 3.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-14, -0.5, arith_sin(-ARITH_PI / 6.0));
    for (int step = -40; step <= 40; step += 1)
    {
        const double angle = (double)step * 0.37;
        const double sine = arith_sin(angle);
        const double cosine = arith_cos(angle);
        TEST_ASSERT_DOUBLE_WITHIN(1e-13, 1.0, (sine * sine) + (cosine * cosine));
        TEST_ASSERT_DOUBLE_WITHIN(1e-13, arith_sin(angle + ARITH_PI / 2.0), cosine);
    }
    TEST_ASSERT_FLOAT_WITHIN(1e-6F, 0.8414710F, arith_sin_f32(1.0F));
    TEST_ASSERT_FLOAT_WITHIN(1e-6F, 0.5403023F, arith_cos_f32(1.0F));
}

void test_exponential_and_logarithm_invert_each_other(void)
{
    TEST_ASSERT_DOUBLE_WITHIN(1e-15, 1.0, arith_exp(0.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-14, 2.718281828459045, arith_exp(1.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-16, 0.36787944117144233, arith_exp(-1.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-15, 0.0, arith_log(1.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-14, 0.6931471805599453, arith_log(2.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, 2.302585092994046, arith_log(10.0));
    const double values[6] = {0.001, 0.5, 1.5, 10.0, 1234.5, 1.0e10};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        TEST_ASSERT_DOUBLE_WITHIN(values[at] * 1e-13, values[at], arith_exp(arith_log(values[at])));
    }
    for (int step = -20; step <= 20; step += 1)
    {
        const double power = (double)step * 1.7;
        TEST_ASSERT_DOUBLE_WITHIN(1e-13, power, arith_log(arith_exp(power)));
    }
    TEST_ASSERT_EQUAL_DOUBLE(0.0, arith_exp(-800.0));
    TEST_ASSERT_TRUE(arith_exp(800.0) > 1.0e308);
    TEST_ASSERT_TRUE(arith_log(0.0) < -1.0e308);
    TEST_ASSERT_TRUE(arith_is_infinite(arith_log(arith_infinity())));
    TEST_ASSERT_TRUE(arith_is_nan(arith_log(arith_nan())));
    TEST_ASSERT_TRUE(arith_is_nan(arith_log2(arith_nan())));
}

void test_subnormal_logarithm_and_root(void)
{
    const double least = arith_value(1ULL);
    const double below_normal = arith_value(0x000FFFFFFFFFFFFFULL);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, -744.4400719213812, arith_log(least));
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, -708.3964185322641, arith_log(below_normal));
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, -1074.0, arith_log2(least));
    TEST_ASSERT_DOUBLE_WITHIN(2.2227587494850775e-162 * 1e-14, 2.2227587494850775e-162, arith_root(least));
    TEST_ASSERT_DOUBLE_WITHIN(1.4916681462400413e-154 * 1e-14, 1.4916681462400413e-154, arith_root(below_normal));
    TEST_ASSERT_TRUE(arith_is_infinite(arith_root(arith_infinity())));
    TEST_ASSERT_TRUE(arith_is_nan(arith_root(arith_nan())));
}

void test_hypotenuse_arc_tangent_and_arc_cosine(void)
{
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, 5.0, arith_hypot(3.0, 4.0));
    TEST_ASSERT_FLOAT_WITHIN(1e-6F, 13.0F, arith_hypot_f32(5.0F, -12.0F));
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, 0.0, arith_atan(0.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, ARITH_PI / 4.0, arith_atan(1.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, -ARITH_PI / 4.0, arith_atan(-1.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, ARITH_PI / 6.0, arith_atan(1.0 / 1.7320508075688772));
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, ARITH_PI / 3.0, arith_atan(1.7320508075688772));
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 1.4711276743037347, arith_atan(10.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, 0.0, arith_acos(1.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, ARITH_PI / 2.0, arith_acos(0.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, ARITH_PI, arith_acos(-1.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, ARITH_PI / 3.0, arith_acos(0.5));
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, 2.0 * ARITH_PI / 3.0, arith_acos(-0.5));
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, ARITH_PI, arith_acos(-7.0));
    for (int step = -10; step <= 10; step += 1)
    {
        const double cosine = (double)step * 0.099;
        TEST_ASSERT_DOUBLE_WITHIN(1e-12, cosine, arith_cos(arith_acos(cosine)));
    }
    TEST_ASSERT_FLOAT_WITHIN(1e-6F, 1.0471976F, arith_acos_f32(0.5F));
    TEST_ASSERT_EQUAL_INT64(3LL, arith_round_whole_f32(2.5F));
}

void test_power_and_finite(void)
{
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, 8.0, arith_pow(2.0, 3.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, 0.125, arith_pow(2.0, -3.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, 3.0, arith_pow(9.0, 0.5));
    TEST_ASSERT_EQUAL_DOUBLE(0.0, arith_pow(0.0, 0.45));
    TEST_ASSERT_FLOAT_WITHIN(1e-6F, 0.7297400F, arith_pow_f32(0.5F, 0.4545454F));
    TEST_ASSERT_TRUE(arith_finite(1.0));
    TEST_ASSERT_TRUE(arith_finite(-1.0e308));
    TEST_ASSERT_FALSE(arith_finite(arith_value(0x7FF0000000000000ULL)));
    TEST_ASSERT_FALSE(arith_finite(arith_value(0x7FF8000000000000ULL)));
}

void test_floor_and_ceiling_as_integers(void)
{
    TEST_ASSERT_EQUAL_INT64(2LL, arith_floor_whole(2.7));
    TEST_ASSERT_EQUAL_INT64(-3LL, arith_floor_whole(-2.3));
    TEST_ASSERT_EQUAL_INT64(3LL, arith_ceil_whole(2.1));
    TEST_ASSERT_EQUAL_INT64(-2LL, arith_ceil_whole(-2.9));
    TEST_ASSERT_EQUAL_INT64(4503599627370497LL, arith_floor_whole(4503599627370497.0));
    TEST_ASSERT_EQUAL_INT64(-1LL, arith_floor_whole_f32(-0.25F));
    TEST_ASSERT_EQUAL_INT64(1LL, arith_ceil_whole_f32(0.25F));
}

void test_whole_root_is_exact_at_each_square_and_its_neighbors(void)
{
    TEST_ASSERT_EQUAL_UINT64(0ULL, arith_root_whole(0ULL));
    TEST_ASSERT_EQUAL_UINT64(1ULL, arith_root_whole(3ULL));
    TEST_ASSERT_EQUAL_UINT64(2ULL, arith_root_whole(4ULL));
    TEST_ASSERT_EQUAL_UINT64(0xFFFFFFFFULL, arith_root_whole(0xFFFFFFFFFFFFFFFFULL));
    TEST_ASSERT_EQUAL_UINT64(0xFFFFFFFEULL, arith_root_whole(0xFFFFFFFE00000000ULL));
    for (embed_u64 root = 94906260ULL; root < 94906270ULL; root += 1ULL)
    {
        TEST_ASSERT_EQUAL_UINT64(root, arith_root_whole(root * root));
        TEST_ASSERT_EQUAL_UINT64(root - 1ULL, arith_root_whole((root * root) - 1ULL));
        TEST_ASSERT_EQUAL_UINT64(root, arith_root_whole((root * root) + (2ULL * root)));
    }
    for (embed_u64 root = 4294967200ULL; root < 4294967295ULL; root += 1ULL)
    {
        TEST_ASSERT_EQUAL_UINT64(root, arith_root_whole(root * root));
        TEST_ASSERT_EQUAL_UINT64(root - 1ULL, arith_root_whole((root * root) - 1ULL));
    }
}

void test_clamp_holds_a_value_between_its_bounds(void)
{
    TEST_ASSERT_EQUAL_DOUBLE(0.0, arith_clamp(-2.0, 0.0, 1.0));
    TEST_ASSERT_EQUAL_DOUBLE(1.0, arith_clamp(3.0, 0.0, 1.0));
    TEST_ASSERT_EQUAL_DOUBLE(0.25, arith_clamp(0.25, 0.0, 1.0));
    TEST_ASSERT_TRUE(arith_is_nan(arith_clamp(arith_nan(), 0.0, 1.0)));
    TEST_ASSERT_EQUAL_FLOAT(-1.0F, arith_clamp_f32(-7.0F, -1.0F, 1.0F));
    TEST_ASSERT_EQUAL_FLOAT(0.5F, arith_clamp_f32(0.5F, -1.0F, 1.0F));
}

void test_cube_root_cubes_back_to_its_value(void)
{
    TEST_ASSERT_EQUAL_DOUBLE(3.0, arith_cbrt(27.0));
    TEST_ASSERT_EQUAL_DOUBLE(-2.0, arith_cbrt(-8.0));
    TEST_ASSERT_EQUAL_DOUBLE(0.0, arith_cbrt(0.0));
    TEST_ASSERT_TRUE(arith_sign_bit(arith_cbrt(-0.0)));
    TEST_ASSERT_TRUE(arith_is_infinite(arith_cbrt(arith_infinity())));
    const double values[7] = {1.0e-310, 0.001, 0.5, 2.0, 12345.678, 1.0e100, 1.0e300};
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        const double root = arith_cbrt(values[at]);
        TEST_ASSERT_DOUBLE_WITHIN(values[at] * 1e-14, values[at], root * root * root);
    }
    TEST_ASSERT_FLOAT_WITHIN(1e-6F, 1.2599211F, arith_cbrt_f32(2.0F));
}

void test_tangent_and_arc_sine(void)
{
    TEST_ASSERT_DOUBLE_WITHIN(1e-15, 0.0, arith_tan(0.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, 1.0, arith_tan(ARITH_PI / 4.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, -1.0, arith_tan(-ARITH_PI / 4.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, 1.7320508075688772, arith_tan(ARITH_PI / 3.0));
    for (int step = -40; step <= 40; step += 1)
    {
        const double angle = (double)step * 0.37;
        const double cosine = arith_cos(angle);
        if (arith_abs(cosine) > 0.01)
        {
            TEST_ASSERT_DOUBLE_WITHIN(1e-11, arith_sin(angle) / cosine, arith_tan(angle));
        }
    }
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, 0.0, arith_asin(0.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, ARITH_PI / 6.0, arith_asin(0.5));
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, -ARITH_PI / 6.0, arith_asin(-0.5));
    TEST_ASSERT_EQUAL_DOUBLE(ARITH_PI / 2.0, arith_asin(1.0));
    TEST_ASSERT_EQUAL_DOUBLE(-ARITH_PI / 2.0, arith_asin(-3.0));
    for (int step = -10; step <= 10; step += 1)
    {
        const double sine = (double)step * 0.099;
        TEST_ASSERT_DOUBLE_WITHIN(1e-12, sine, arith_sin(arith_asin(sine)));
    }
    TEST_ASSERT_FLOAT_WITHIN(1e-6F, 1.5574077F, arith_tan_f32(1.0F));
    TEST_ASSERT_FLOAT_WITHIN(1e-6F, 0.5235988F, arith_asin_f32(0.5F));
    TEST_ASSERT_FLOAT_WITHIN(1e-6F, 0.7853982F, arith_atan_f32(1.0F));
}

void test_two_to_a_power_and_the_logarithm_of_base_ten(void)
{
    TEST_ASSERT_EQUAL_DOUBLE(8.0, arith_exp2(3.0));
    TEST_ASSERT_EQUAL_DOUBLE(0.125, arith_exp2(-3.0));
    TEST_ASSERT_EQUAL_DOUBLE(arith_value(0x2FF0000000000000ULL), arith_exp2(-256.0));
    TEST_ASSERT_EQUAL_DOUBLE(arith_value(0x7FE0000000000000ULL), arith_exp2(1023.0));
    TEST_ASSERT_EQUAL_DOUBLE(arith_value(1ULL), arith_exp2(-1074.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-14, 1.4142135623730951, arith_exp2(0.5));
    TEST_ASSERT_EQUAL_DOUBLE(ARITH_F64_MAX, arith_exp2(1024.0));
    TEST_ASSERT_EQUAL_DOUBLE(0.0, arith_exp2(-2000.0));
    TEST_ASSERT_TRUE(arith_is_nan(arith_exp2(arith_nan())));
    TEST_ASSERT_DOUBLE_WITHIN(1e-15, 0.0, arith_log10(1.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-14, 3.0, arith_log10(1000.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-14, -2.0, arith_log10(0.01));
    TEST_ASSERT_TRUE(arith_log10(0.0) < -1.0e308);
    TEST_ASSERT_FLOAT_WITHIN(1e-6F, 0.6931472F, arith_log_f32(2.0F));
    TEST_ASSERT_FLOAT_WITHIN(1e-6F, 3.0F, arith_log2_f32(8.0F));
}

void test_scale_into_the_subnormal_range_rounds_once(void)
{
    // (2^52 + 5) * 2^-54 times 2^-1023 is 2^49 + 0.625 units of 2^-1074, and rounds up to 2^49 + 1 units. A step of
    // 2^-1022 must not come first: it rounds to 2^50 + 1 units, and the last product takes that tie down to 2^49
    TEST_ASSERT_EQUAL_UINT64(0x0002000000000001ULL, arith_bits(arith_ldexp(arith_value(0x3FD0000000000005ULL), -1023)));
    TEST_ASSERT_EQUAL_UINT64(1ULL, arith_bits(arith_ldexp(1.0, -1074)));
    TEST_ASSERT_EQUAL_UINT64(0ULL, arith_bits(arith_ldexp(1.0, -1076)));
    TEST_ASSERT_EQUAL_UINT64(0x7FE0000000000000ULL, arith_bits(arith_ldexp(0.5, 1024)));
}
