// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// match_values.c: the bits of each function of arith.c on a fixed set of inputs, one line each, for harness.py arith
// match. The Lean file theory/arith/ArithMatch.lean writes the same lines from the model. A line is the name of the
// function, the round, and the value. The value is the bits in hex, an integer in decimal, or the word nan for a NaN.
// No input takes a function into a conversion that the C leaves undefined. Each line goes out through the platform's
// line, as the checkers of examples/cell_tracking write theirs
#include "includes/base/arith/arith.h"
#include "includes/platform/platform.h"

// the rounds, each a set of inputs
#define MATCH_ROUNDS 600u

// the state of splitmix64
static unsigned long long s_state = 0x0123456789ABCDEFULL;

// the value and the bits of a float over one storage
typedef union {
    float value;
    unsigned int bits;
} MatchFloat;

// the next word of splitmix64
static unsigned long long match_next(void)
{
    s_state += 0x9E3779B97F4A7C15ULL;
    unsigned long long word = s_state;
    word = (word ^ (word >> 30u)) * 0xBF58476D1CE4E5B9ULL;
    word = (word ^ (word >> 27u)) * 0x94D049BB133111EBULL;
    return word ^ (word >> 31u);
}

// a double with the sign and the fraction of `word`, and an exponent field from `low` up, `span` fields wide
static double match_ranged(unsigned long long word, unsigned long long low, unsigned long long span)
{
    return arith_value((word & 0x800FFFFFFFFFFFFFULL) | ((low + (((word >> 52u) & 0x7FFULL) % span)) << 52u));
}

// the float of the bits `bits`
static float match_float(unsigned int bits)
{
    MatchFloat both;
    both.bits = bits;
    return both.value;
}

// the bits of the float `value`
static unsigned int match_float_bits(float value)
{
    MatchFloat both;
    both.value = value;
    return both.bits;
}

// the output line begun with the name and the round, each followed by a space
static VerbaLinea *put_head(const char *name, unsigned int round)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, name);
    mmgr_line_ch(output_line, ' ');
    mmgr_line_decimal(output_line, round, 1u);
    mmgr_line_ch(output_line, ' ');
    return output_line;
}

// the output line ended with its line feed, and written
static void put_end(VerbaLinea *output_line)
{
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

static void put_double(const char *name, unsigned int round, double value)
{
    VerbaLinea *const output_line = put_head(name, round);
    if (arith_is_nan(value))
    {
        mmgr_line_put(output_line, "nan");
    }
    else
    {
        mmgr_line_hex(output_line, arith_bits(value), 16u);
    }
    put_end(output_line);
}

static void put_float(const char *name, unsigned int round, float value)
{
    const unsigned int bits = match_float_bits(value);
    VerbaLinea *const output_line = put_head(name, round);
    if ((((bits >> 23u) & 0xFFu) == 0xFFu) && ((bits & 0x7FFFFFu) != 0u))
    {
        mmgr_line_put(output_line, "nan");
    }
    else
    {
        mmgr_line_hex(output_line, bits, 8u);
    }
    put_end(output_line);
}

static void put_whole(const char *name, unsigned int round, long long value)
{
    VerbaLinea *const output_line = put_head(name, round);
    mmgr_line_decimal_signed(output_line, value);
    put_end(output_line);
}

static void put_count(const char *name, unsigned int round, unsigned long long value)
{
    VerbaLinea *const output_line = put_head(name, round);
    mmgr_line_decimal(output_line, value, 1u);
    put_end(output_line);
}

// the lines of the double entries on one round's inputs
static void match_doubles(unsigned int round)
{
    const double raw = arith_value(match_next());
    const double moderate = match_ranged(match_next(), 993u, 64u);
    const double other = match_ranged(match_next(), 993u, 64u);
    const double small = match_ranged(match_next(), 1013u, 20u);
    const double unit = match_ranged(match_next(), 990u, 34u);
    // Explicit cast takes a power from -2200 to 2199
    const int power = (int)(match_next() % 4400ULL) - 2200;
    const unsigned long long square = match_next();
    // a subnormal value, or 0: the fraction bits alone, with the exponent field at 0
    const double tiny = arith_value(match_next() & ((1ULL << 52u) - 1ULL));
    put_whole("exponent", round, arith_exponent(raw));
    put_whole("finite", round, arith_finite(raw));
    put_double("abs", round, arith_abs(raw));
    put_whole("sign_bit", round, arith_sign_bit(raw));
    put_double("copysign", round, arith_copysign(raw, moderate));
    put_whole("is_nan", round, arith_is_nan(raw));
    put_whole("is_infinite", round, arith_is_infinite(raw));
    put_double("whole", round, arith_whole(raw));
    put_double("floor", round, arith_floor(raw));
    put_double("ceil", round, arith_ceil(raw));
    put_double("round", round, arith_round(raw));
    put_double("round_even", round, arith_round_even(raw));
    put_double("floor_moderate", round, arith_floor(moderate));
    put_double("ceil_moderate", round, arith_ceil(moderate));
    put_double("round_moderate", round, arith_round(moderate));
    put_double("round_even_moderate", round, arith_round_even(moderate));
    put_whole("round_whole", round, arith_round_whole(moderate));
    put_whole("floor_whole", round, arith_floor_whole(moderate));
    put_whole("ceil_whole", round, arith_ceil_whole(moderate));
    put_double("product_error", round, arith_product_error(moderate, other));
    put_double("min", round, arith_min(raw, moderate));
    put_double("max", round, arith_max(raw, moderate));
    put_double("clamp", round, arith_clamp(raw, -1.0, 1.0));
    put_double("clamp_moderate", round, arith_clamp(moderate, -arith_abs(other), arith_abs(other)));
    put_double("remainder", round, arith_remainder(moderate, arith_abs(other)));
    put_double("root", round, arith_root(raw));
    put_double("root_moderate", round, arith_root(moderate));
    put_double("cbrt", round, arith_cbrt(raw));
    put_double("cbrt_moderate", round, arith_cbrt(moderate));
    put_count("root_whole", round, arith_root_whole(square));
    put_double("sin", round, arith_sin(moderate));
    put_double("cos", round, arith_cos(moderate));
    put_double("tan", round, arith_tan(moderate));
    if (!arith_is_nan(raw))
    {
        put_double("sin_raw", round, arith_sin(raw));
        put_double("exp_raw", round, arith_exp(raw));
    }
    put_double("exp", round, arith_exp(small));
    put_double("exp2", round, arith_exp2(small));
    put_double("exp2_raw", round, arith_exp2(raw));
    put_double("log", round, arith_log(raw));
    put_double("log_moderate", round, arith_log(moderate));
    put_double("log10", round, arith_log10(moderate));
    put_double("log2", round, arith_log2(raw));
    put_double("log2_moderate", round, arith_log2(moderate));
    put_double("pow", round, arith_pow(arith_abs(moderate), unit));
    put_double("hypot", round, arith_hypot(moderate, other));
    put_double("atan", round, arith_atan(moderate));
    put_double("atan_raw", round, arith_atan(raw));
    put_double("atan2", round, arith_atan2(moderate, other));
    put_double("log1p", round, arith_log1p(unit));
    put_double("expm1", round, arith_expm1(unit));
    put_double("acos", round, arith_acos(unit));
    put_double("asin", round, arith_asin(unit));
    put_double("ldexp", round, arith_ldexp(moderate, power));
    put_double("ldexp_raw", round, arith_ldexp(raw, power));
    int exponent = 0;
    put_double("frexp", round, arith_frexp(raw, &exponent));
    put_whole("frexp_power", round, exponent);
    put_double("log_tiny", round, arith_log(tiny));
    put_double("log2_tiny", round, arith_log2(tiny));
    put_double("root_tiny", round, arith_root(tiny));
    put_double("cbrt_tiny", round, arith_cbrt(tiny));
    put_double("frexp_tiny", round, arith_frexp(tiny, &exponent));
    put_whole("frexp_tiny_power", round, exponent);
}

// the lines of the float entries on one round's inputs
static void match_floats(unsigned int round)
{
    // Explicit casts take the low 32 bits of a word as a float, and narrow doubles of a moderate size to floats
    const float raw = match_float((unsigned int)(match_next() & 0xFFFFFFFFULL));
    const float moderate = (float)match_ranged(match_next(), 1003u, 40u);
    const float other = (float)match_ranged(match_next(), 1003u, 40u);
    const float small = (float)match_ranged(match_next(), 1013u, 15u);
    const float unit = (float)match_ranged(match_next(), 990u, 34u);
    put_float("floor_f32", round, arith_floor_f32(raw));
    put_float("ceil_f32", round, arith_ceil_f32(raw));
    put_float("round_f32", round, arith_round_f32(raw));
    put_float("abs_f32", round, arith_abs_f32(raw));
    put_float("min_f32", round, arith_min_f32(raw, moderate));
    put_float("max_f32", round, arith_max_f32(raw, moderate));
    put_float("root_f32", round, arith_root_f32(raw));
    put_float("sin_f32", round, arith_sin_f32(moderate));
    put_float("cos_f32", round, arith_cos_f32(moderate));
    put_float("pow_f32", round, arith_pow_f32(arith_abs_f32(moderate), unit));
    put_float("hypot_f32", round, arith_hypot_f32(moderate, other));
    put_float("acos_f32", round, arith_acos_f32(unit));
    put_float("atan2_f32", round, arith_atan2_f32(moderate, other));
    put_float("exp_f32", round, arith_exp_f32(small));
    put_float("remainder_f32", round, arith_remainder_f32(moderate, arith_abs_f32(other)));
    put_whole("round_whole_f32", round, arith_round_whole_f32(moderate));
    put_whole("floor_whole_f32", round, arith_floor_whole_f32(moderate));
    put_whole("ceil_whole_f32", round, arith_ceil_whole_f32(moderate));
    put_float("clamp_f32", round, arith_clamp_f32(raw, -1.0F, 1.0F));
    put_float("cbrt_f32", round, arith_cbrt_f32(raw));
    put_float("tan_f32", round, arith_tan_f32(moderate));
    put_float("asin_f32", round, arith_asin_f32(unit));
    put_float("atan_f32", round, arith_atan_f32(raw));
    put_float("log_f32", round, arith_log_f32(raw));
    put_float("log2_f32", round, arith_log2_f32(raw));
}

int program_main(int count, char **arguments)
{
    (void)count;
    (void)arguments;
    for (unsigned int round = 0u; round < MATCH_ROUNDS; round += 1u)
    {
        match_doubles(round);
        match_floats(round);
    }
    return 0;
}
