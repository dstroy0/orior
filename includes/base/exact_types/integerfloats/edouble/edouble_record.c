// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "edouble_record.h"

EdoubleRecord edouble_record_of(unsigned int mantissa, unsigned int exponent)
{
    EdoubleRecord value = {mantissa, exponent};
    return value;
}

EdoubleRecord edouble_record_constant(ExactRecordProgram *program, long long mantissa, long long exponent)
{
    return edouble_record_of(exact_record_signed(program, mantissa), exact_record_signed(program, exponent));
}

EdoubleRecord edouble_record_negate(ExactRecordProgram *program, EdoubleRecord value)
{
    return edouble_record_of(exact_record_negate(program, value.mantissa), value.exponent);
}

EdoubleRecord edouble_record_product(ExactRecordProgram *program, EdoubleRecord a, EdoubleRecord b)
{
    return edouble_record_of(exact_record_product(program, a.mantissa, b.mantissa),
                             exact_record_sum(program, a.exponent, b.exponent));
}

// |from - to|, the width of a known power of two. A size above 2^32 - 1 fails the program, and the call then gives 0
static unsigned int edouble_record_spread_size(ExactRecordProgram *program, long long from, long long to)
{
    // Each operand converts modulo 2^64. The true difference lies below 2^64 in size, and the unsigned difference of
    // the larger less the smaller is that size exactly
    const unsigned long long size = (from >= to) ? ((unsigned long long)from - (unsigned long long)to)
                                                 : ((unsigned long long)to - (unsigned long long)from);
    if (size > 0xFFFFFFFFULL)
    {
        program->failed = 1;
        return 0u;
    }
    // The test above holds the size below 2^32, and the narrowing keeps it
    return (unsigned int)size;
}

// the lift of the side with the larger exponent, 2^|e_a - e_b|, and 1 where the exponent of a is the larger or the two
// are equal. Where the program knows both exponents, the lift is a known power, and `side` is 1 or 0 alike in every
// lane
static void edouble_record_line_up(ExactRecordProgram *program, unsigned int a_exponent, unsigned int b_exponent,
                                   unsigned int spread_bits, unsigned int *lift, unsigned int *a_larger,
                                   int *known_side)
{
    long long a_known = 0LL;
    long long b_known = 0LL;
    if (exact_record_known(program, a_exponent, &a_known) && exact_record_known(program, b_exponent, &b_known))
    {
        *lift = exact_record_power_two(program, edouble_record_spread_size(program, a_known, b_known));
        *a_larger = exact_record_constant(program, (a_known >= b_known) ? 1ULL : 0ULL);
        *known_side = (a_known >= b_known) ? 1 : 0;
        return;
    }
    const unsigned int spread = exact_record_difference(program, a_exponent, b_exponent);
    *a_larger = exact_record_difference(program, exact_record_constant(program, 1ULL),
                                        exact_record_above(program, b_exponent, a_exponent));
    *lift = exact_record_two_to(program, exact_record_absolute(program, spread), spread_bits);
    *known_side = -1;
}

// a + b's mantissa at the smaller exponent, one side lifted: only the side the program knows where it knows it
static unsigned int edouble_record_lined(ExactRecordProgram *program, unsigned int a, unsigned int b, unsigned int lift,
                                         unsigned int a_larger, int known_side)
{
    if (known_side == 1)
    {
        return exact_record_sum(program, exact_record_product(program, a, lift), b);
    }
    if (known_side == 0)
    {
        return exact_record_sum(program, a, exact_record_product(program, b, lift));
    }
    const unsigned int a_lifted = exact_record_sum(program, exact_record_product(program, a, lift), b);
    const unsigned int b_lifted = exact_record_sum(program, a, exact_record_product(program, b, lift));
    return exact_record_select(program, a_larger, a_lifted, b_lifted);
}

EdoubleRecord edouble_record_sum(ExactRecordProgram *program, EdoubleRecord a, EdoubleRecord b,
                                 unsigned int spread_bits)
{
    unsigned int lift = 0u;
    unsigned int a_larger = 0u;
    int known_side = -1;
    edouble_record_line_up(program, a.exponent, b.exponent, spread_bits, &lift, &a_larger, &known_side);
    return edouble_record_of(edouble_record_lined(program, a.mantissa, b.mantissa, lift, a_larger, known_side),
                             exact_record_select(program, a_larger, b.exponent, a.exponent));
}

EdoubleRecord edouble_record_difference(ExactRecordProgram *program, EdoubleRecord a, EdoubleRecord b,
                                        unsigned int spread_bits)
{
    return edouble_record_sum(program, a, edouble_record_negate(program, b), spread_bits);
}

unsigned int edouble_record_above(ExactRecordProgram *program, EdoubleRecord a, EdoubleRecord b,
                                  unsigned int spread_bits)
{
    const EdoubleRecord apart = edouble_record_difference(program, a, b, spread_bits);
    return exact_record_above(program, apart.mantissa, exact_record_constant(program, 0ULL));
}

void edouble_record_floor_ceiling(ExactRecordProgram *program, unsigned int n, unsigned int d, unsigned int *floor,
                                  unsigned int *ceiling)
{
    const unsigned int quotient = exact_record_quotient(program, n, d);
    const unsigned int remainder = exact_record_remainder(program, n, d);
    // the sign of the remainder over d, -1, 0 or 1: the part the quotient dropped toward zero
    const unsigned int zero = exact_record_constant(program, 0ULL);
    const unsigned int dropped =
        exact_record_product(program, exact_record_step(program, ENGINE_RECORD_COMPARE, remainder, zero, 0u),
                             exact_record_step(program, ENGINE_RECORD_COMPARE, d, zero, 0u));
    *floor = exact_record_difference(program, quotient, exact_record_above(program, zero, dropped));
    *ceiling = exact_record_sum(program, quotient, exact_record_above(program, dropped, zero));
}

// k, the largest below 2^range_bits with magnitude >= 2^(width - 1 + k), or 0, found from its top bit down, and 2^k:
// the magnitude is then below 2^(width + k)
static void edouble_record_shift(ExactRecordProgram *program, unsigned int magnitude, unsigned int width,
                                 unsigned int range_bits, unsigned int *shift, unsigned int *power)
{
    // C defines `1u << (bit - 1u)` only for a range of 32 bits or fewer, and `width - 1u` needs a width of 1 bit or
    // more. Each other request fails the program
    if ((width == 0u) || (range_bits > 32u))
    {
        program->failed = 1;
        *shift = 0u;
        *power = 0u;
        return;
    }
    const unsigned int half = exact_record_power_two(program, width - 1u);
    const unsigned int one = exact_record_constant(program, 1ULL);
    *shift = exact_record_constant(program, 0ULL);
    *power = one;
    for (unsigned int bit = range_bits; bit > 0u; bit -= 1u)
    {
        const unsigned int step = 1u << (bit - 1u);
        const unsigned int tried = exact_record_product(program, *power, exact_record_power_two(program, step));
        const unsigned int reached = exact_record_above(
            program, magnitude, exact_record_difference(program, exact_record_product(program, half, tried), one));
        *shift = exact_record_sum(program, *shift,
                                  exact_record_product(program, reached, exact_record_constant(program, step)));
        *power = exact_record_select(program, reached, tried, *power);
    }
}

EdoubleRecordInterval edouble_record_cut(ExactRecordProgram *program, EdoubleRecord value, unsigned int width,
                                         unsigned int range_bits)
{
    return edouble_record_interval_cut(program, edouble_record_interval_of(value), width, range_bits);
}

EdoubleRecordInterval edouble_record_interval_of(EdoubleRecord value)
{
    EdoubleRecordInterval interval = {value.mantissa, value.mantissa, value.exponent};
    return interval;
}

EdoubleRecordInterval edouble_record_interval_negate(ExactRecordProgram *program, EdoubleRecordInterval value)
{
    EdoubleRecordInterval interval = {exact_record_negate(program, value.up), exact_record_negate(program, value.down),
                                      value.exponent};
    return interval;
}

EdoubleRecordInterval edouble_record_interval_sum(ExactRecordProgram *program, EdoubleRecordInterval a,
                                                  EdoubleRecordInterval b, unsigned int spread_bits)
{
    unsigned int lift = 0u;
    unsigned int a_larger = 0u;
    int known_side = -1;
    edouble_record_line_up(program, a.exponent, b.exponent, spread_bits, &lift, &a_larger, &known_side);
    EdoubleRecordInterval interval = {edouble_record_lined(program, a.down, b.down, lift, a_larger, known_side),
                                      edouble_record_lined(program, a.up, b.up, lift, a_larger, known_side),
                                      exact_record_select(program, a_larger, b.exponent, a.exponent)};
    return interval;
}

EdoubleRecordInterval edouble_record_interval_difference(ExactRecordProgram *program, EdoubleRecordInterval a,
                                                         EdoubleRecordInterval b, unsigned int spread_bits)
{
    return edouble_record_interval_sum(program, a, edouble_record_interval_negate(program, b), spread_bits);
}

// the least and the max of the four corner products, whatever the signs
EdoubleRecordInterval edouble_record_interval_product(ExactRecordProgram *program, EdoubleRecordInterval a,
                                                      EdoubleRecordInterval b)
{
    const unsigned int corner[4] = {
        exact_record_product(program, a.down, b.down), exact_record_product(program, a.down, b.up),
        exact_record_product(program, a.up, b.down), exact_record_product(program, a.up, b.up)};
    EdoubleRecordInterval interval;
    interval.down = exact_record_min(program, exact_record_min(program, corner[0], corner[1]),
                                     exact_record_min(program, corner[2], corner[3]));
    interval.up = exact_record_max(program, exact_record_max(program, corner[0], corner[1]),
                                   exact_record_max(program, corner[2], corner[3]));
    interval.exponent = exact_record_sum(program, a.exponent, b.exponent);
    return interval;
}

EdoubleRecordInterval edouble_record_interval_cut(ExactRecordProgram *program, EdoubleRecordInterval value,
                                                  unsigned int width, unsigned int range_bits)
{
    const unsigned int magnitude =
        exact_record_max(program, exact_record_absolute(program, value.down), exact_record_absolute(program, value.up));
    unsigned int shift = 0u;
    unsigned int power = 0u;
    edouble_record_shift(program, magnitude, width, range_bits, &shift, &power);
    // both ends below 2^(width + k) in size, the floor of the lower and the ceiling of the upper over 2^k within
    // [-2^width, 2^width]
    unsigned int down = 0u;
    unsigned int up = 0u;
    unsigned int unused = 0u;
    edouble_record_floor_ceiling(program, value.down, power, &down, &unused);
    edouble_record_floor_ceiling(program, value.up, power, &unused, &up);
    EdoubleRecordInterval interval;
    interval.down = exact_record_wrap(program, down, width + 2u);
    interval.up = exact_record_wrap(program, up, width + 2u);
    interval.exponent = exact_record_sum(program, value.exponent, shift);
    return interval;
}

// over a divisor that contains no 0 the quotient is monotone in each operand, and its least and max lie at the corners
EdoubleRecordInterval edouble_record_interval_quotient(ExactRecordProgram *program, EdoubleRecordInterval a,
                                                       EdoubleRecordInterval b, unsigned int width,
                                                       unsigned int divisor_bits)
{
    const unsigned int lift = width + divisor_bits;
    const unsigned int scale = exact_record_power_two(program, lift);
    const unsigned int numerator[2] = {exact_record_product(program, a.down, scale),
                                       exact_record_product(program, a.up, scale)};
    const unsigned int divisor[2] = {b.down, b.up};
    unsigned int floor[4];
    unsigned int ceiling[4];
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        edouble_record_floor_ceiling(program, numerator[corner / 2u], divisor[corner % 2u], &floor[corner],
                                     &ceiling[corner]);
    }
    EdoubleRecordInterval interval;
    interval.down = exact_record_min(program, exact_record_min(program, floor[0], floor[1]),
                                     exact_record_min(program, floor[2], floor[3]));
    interval.up = exact_record_max(program, exact_record_max(program, ceiling[0], ceiling[1]),
                                   exact_record_max(program, ceiling[2], ceiling[3]));
    interval.exponent = exact_record_difference(program, exact_record_difference(program, a.exponent, b.exponent),
                                                exact_record_constant(program, (unsigned long long)lift));
    return interval;
}

unsigned int edouble_record_interval_above(ExactRecordProgram *program, EdoubleRecordInterval a,
                                           EdoubleRecordInterval b, unsigned int spread_bits)
{
    return edouble_record_above(program, edouble_record_of(a.down, a.exponent), edouble_record_of(b.up, b.exponent),
                                spread_bits);
}

EdoubleRecordInterval edouble_record_interval_times_two_to(ExactRecordProgram *program, EdoubleRecordInterval value,
                                                           long long power)
{
    EdoubleRecordInterval interval = {value.down, value.up,
                                      exact_record_sum(program, value.exponent, exact_record_signed(program, power))};
    return interval;
}

EdoubleRecordInterval edouble_record_interval_at(ExactRecordProgram *program, EdoubleRecordInterval value,
                                                 long long exponent, unsigned int bits, unsigned int range_bits)
{
    const unsigned int target = exact_record_signed(program, exponent);
    unsigned int down = 0u;
    unsigned int up = 0u;
    unsigned int unused = 0u;
    long long known = 0LL;
    if (exact_record_known(program, value.exponent, &known))
    {
        const unsigned int power =
            exact_record_power_two(program, edouble_record_spread_size(program, known, exponent));
        if (known >= exponent)
        {
            down = exact_record_product(program, value.down, power);
            up = exact_record_product(program, value.up, power);
        }
        else
        {
            edouble_record_floor_ceiling(program, value.down, power, &down, &unused);
            edouble_record_floor_ceiling(program, value.up, power, &unused, &up);
        }
    }
    else
    {
        // the lane's own spread: the ends lifted where it is 0 or more, and their floor and ceiling below it
        const unsigned int spread = exact_record_difference(program, value.exponent, target);
        const unsigned int lifting = exact_record_difference(program, exact_record_constant(program, 1ULL),
                                                             exact_record_above(program, target, value.exponent));
        const unsigned int power = exact_record_two_to(program, exact_record_absolute(program, spread), range_bits);
        unsigned int floor = 0u;
        unsigned int ceiling = 0u;
        edouble_record_floor_ceiling(program, value.down, power, &floor, &unused);
        edouble_record_floor_ceiling(program, value.up, power, &unused, &ceiling);
        down = exact_record_select(program, lifting, exact_record_product(program, value.down, power), floor);
        up = exact_record_select(program, lifting, exact_record_product(program, value.up, power), ceiling);
    }
    EdoubleRecordInterval interval = {exact_record_wrap(program, down, bits), exact_record_wrap(program, up, bits),
                                      target};
    return interval;
}

EdoubleRecordInterval edouble_record_quotient(ExactRecordProgram *program, EdoubleRecord a, EdoubleRecord b,
                                              unsigned int width, unsigned int divisor_bits)
{
    const unsigned int lift = width + divisor_bits;
    const unsigned int lifted = exact_record_product(program, a.mantissa, exact_record_power_two(program, lift));
    EdoubleRecordInterval interval;
    edouble_record_floor_ceiling(program, lifted, b.mantissa, &interval.down, &interval.up);
    interval.exponent = exact_record_difference(program, exact_record_difference(program, a.exponent, b.exponent),
                                                exact_record_constant(program, (unsigned long long)lift));
    return interval;
}

// ---- balls ----

EdoubleRecordBall edouble_record_ball_of(EdoubleRecord center, EdoubleRecord radius)
{
    EdoubleRecordBall ball = {center, radius};
    return ball;
}

EdoubleRecordBall edouble_record_ball_exact(ExactRecordProgram *program, EdoubleRecord value)
{
    return edouble_record_ball_of(value, edouble_record_of(exact_record_constant(program, 0ULL), value.exponent));
}

EdoubleRecordBall edouble_record_ball_negate(ExactRecordProgram *program, EdoubleRecordBall value)
{
    return edouble_record_ball_of(edouble_record_negate(program, value.center), value.radius);
}

EdoubleRecordBall edouble_record_ball_sum(ExactRecordProgram *program, EdoubleRecordBall a, EdoubleRecordBall b,
                                          unsigned int spread_bits)
{
    return edouble_record_ball_of(edouble_record_sum(program, a.center, b.center, spread_bits),
                                  edouble_record_sum(program, a.radius, b.radius, spread_bits));
}

EdoubleRecordBall edouble_record_ball_difference(ExactRecordProgram *program, EdoubleRecordBall a, EdoubleRecordBall b,
                                                 unsigned int spread_bits)
{
    return edouble_record_ball_sum(program, a, edouble_record_ball_negate(program, b), spread_bits);
}

static EdoubleRecord edouble_record_size(ExactRecordProgram *program, EdoubleRecord value)
{
    return edouble_record_of(exact_record_absolute(program, value.mantissa), value.exponent);
}

// x y - c_a c_b = c_a (y - c_b) + c_b (x - c_a) + (x - c_a)(y - c_b), each part within its bound
EdoubleRecordBall edouble_record_ball_product(ExactRecordProgram *program, EdoubleRecordBall a, EdoubleRecordBall b,
                                              unsigned int spread_bits)
{
    const EdoubleRecord first = edouble_record_product(program, edouble_record_size(program, a.center), b.radius);
    const EdoubleRecord second = edouble_record_product(program, edouble_record_size(program, b.center), a.radius);
    const EdoubleRecord third = edouble_record_product(program, a.radius, b.radius);
    const EdoubleRecord radius =
        edouble_record_sum(program, edouble_record_sum(program, first, second, spread_bits), third, spread_bits);
    return edouble_record_ball_of(edouble_record_product(program, a.center, b.center), radius);
}

EdoubleRecordBall edouble_record_ball_times_two_to(ExactRecordProgram *program, EdoubleRecordBall value,
                                                   long long power)
{
    const unsigned int moved = exact_record_signed(program, power);
    return edouble_record_ball_of(
        edouble_record_of(value.center.mantissa, exact_record_sum(program, value.center.exponent, moved)),
        edouble_record_of(value.radius.mantissa, exact_record_sum(program, value.radius.exponent, moved)));
}

// a mantissa at exponent e, read at the constant exponent `exponent`. The call lifts it exact where e is the larger.
// Else it takes its quotient toward zero, or its ceiling where `ceiling` is not zero. `cut` is 1 where the call divided
// it, in a register
static unsigned int edouble_record_read_at(ExactRecordProgram *program, EdoubleRecord value, long long exponent,
                                           unsigned int range_bits, int ceiling, unsigned int *cut)
{
    long long known = 0LL;
    unsigned int unused = 0u;
    unsigned int up = 0u;
    if (exact_record_known(program, value.exponent, &known))
    {
        const unsigned int power =
            exact_record_power_two(program, edouble_record_spread_size(program, known, exponent));
        *cut = exact_record_constant(program, (known < exponent) ? 1ULL : 0ULL);
        if (known >= exponent)
        {
            return exact_record_product(program, value.mantissa, power);
        }
        if (!ceiling)
        {
            return exact_record_quotient(program, value.mantissa, power);
        }
        edouble_record_floor_ceiling(program, value.mantissa, power, &unused, &up);
        return up;
    }
    const unsigned int target = exact_record_signed(program, exponent);
    const unsigned int lifting = exact_record_difference(program, exact_record_constant(program, 1ULL),
                                                         exact_record_above(program, target, value.exponent));
    const unsigned int power = exact_record_two_to(
        program, exact_record_absolute(program, exact_record_difference(program, value.exponent, target)), range_bits);
    *cut = exact_record_difference(program, exact_record_constant(program, 1ULL), lifting);
    unsigned int divided = 0u;
    if (!ceiling)
    {
        divided = exact_record_quotient(program, value.mantissa, power);
    }
    else
    {
        edouble_record_floor_ceiling(program, value.mantissa, power, &unused, &divided);
    }
    return exact_record_select(program, lifting, exact_record_product(program, value.mantissa, power), divided);
}

// the unit of `exponent` of the center at `radius_exponent`, added to the radius where the call cut the center. Then
// the two checks, and the center wrapped and the radius narrowed
static EdoubleRecordBall edouble_record_ball_close(ExactRecordProgram *program, unsigned int center,
                                                   unsigned int radius, unsigned int cut, long long exponent,
                                                   unsigned int bits, long long radius_exponent,
                                                   unsigned int radius_bits, unsigned int *fits)
{
    // `bits - 1u` needs a width of 1 bit or more. A width of 0 fails the program
    if (bits == 0u)
    {
        program->failed = 1;
        *fits = 0u;
        return edouble_record_ball_of(edouble_record_of(0u, 0u), edouble_record_of(0u, 0u));
    }
    const unsigned int unit =
        (exponent >= radius_exponent)
            ? exact_record_power_two(program, edouble_record_spread_size(program, exponent, radius_exponent))
            : exact_record_constant(program, 1ULL);
    const unsigned int widened = exact_record_sum(program, radius, exact_record_product(program, cut, unit));
    const unsigned int one = exact_record_constant(program, 1ULL);
    const unsigned int center_fits = exact_record_difference(
        program, one,
        exact_record_above(program, exact_record_absolute(program, center), exact_record_mask(program, bits - 1u)));
    const unsigned int radius_fits = exact_record_difference(
        program, one, exact_record_above(program, widened, exact_record_mask(program, radius_bits)));
    *fits = exact_record_product(program, center_fits, radius_fits);
    return edouble_record_ball_of(
        edouble_record_of(exact_record_wrap(program, center, bits), exact_record_signed(program, exponent)),
        edouble_record_of(exact_record_narrow(program, widened, radius_bits),
                          exact_record_signed(program, radius_exponent)));
}

EdoubleRecordBall edouble_record_ball_at(ExactRecordProgram *program, EdoubleRecordBall value, long long exponent,
                                         unsigned int bits, long long radius_exponent, unsigned int radius_bits,
                                         unsigned int range_bits, unsigned int *fits)
{
    unsigned int cut = 0u;
    unsigned int unused = 0u;
    const unsigned int center = edouble_record_read_at(program, value.center, exponent, range_bits, 0, &cut);
    const unsigned int radius = edouble_record_read_at(program, value.radius, radius_exponent, range_bits, 1, &unused);
    return edouble_record_ball_close(program, center, radius, cut, exponent, bits, radius_exponent, radius_bits, fits);
}

// the quotient n 2^(e_n - e_d - exponent) / d of known exponents, toward zero or its ceiling
static unsigned int edouble_record_ratio_at(ExactRecordProgram *program, EdoubleRecord n, EdoubleRecord d,
                                            long long exponent, int ceiling)
{
    long long e_n = 0LL;
    long long e_d = 0LL;
    if (!exact_record_known(program, n.exponent, &e_n) || !exact_record_known(program, d.exponent, &e_d))
    {
        program->failed = 1;
        return 0u;
    }
    // The program knows e_n and e_d, each below 2^62 in size, and their difference fits a long long
    const long long apart = e_n - e_d;
    const unsigned int power = exact_record_power_two(program, edouble_record_spread_size(program, apart, exponent));
    const unsigned int top = (apart >= exponent) ? exact_record_product(program, n.mantissa, power) : n.mantissa;
    const unsigned int bottom = (apart >= exponent) ? d.mantissa : exact_record_product(program, d.mantissa, power);
    if (!ceiling)
    {
        return exact_record_quotient(program, top, bottom);
    }
    unsigned int unused = 0u;
    unsigned int up = 0u;
    edouble_record_floor_ceiling(program, top, bottom, &unused, &up);
    return up;
}

// the distance from x / y to c_a / c_b is |x c_b - c_a y| over |y c_b|. Where |c_b| passes r_b, that distance is
// at most |c_b| r_a + |c_a| r_b over |c_b| (|c_b| - r_b)
EdoubleRecordBall edouble_record_ball_quotient(ExactRecordProgram *program, EdoubleRecordBall a, EdoubleRecordBall b,
                                               long long exponent, unsigned int bits, long long radius_exponent,
                                               unsigned int radius_bits, unsigned int *fits)
{
    const EdoubleRecord size_a = edouble_record_size(program, a.center);
    const EdoubleRecord size_b = edouble_record_size(program, b.center);
    const EdoubleRecord margin = edouble_record_difference(program, size_b, b.radius, 1u);
    // b's ball contains no 0 where |c_b| - r_b is above 0; where it contains 0 every divisor is 1 and the flag is 0
    const unsigned int clear = exact_record_above(program, margin.mantissa, exact_record_constant(program, 0ULL));
    const unsigned int one = exact_record_constant(program, 1ULL);
    const EdoubleRecord divisor =
        edouble_record_of(exact_record_select(program, clear, b.center.mantissa, one), b.center.exponent);
    const EdoubleRecord numerator = edouble_record_sum(program, edouble_record_product(program, size_b, a.radius),
                                                       edouble_record_product(program, size_a, b.radius), 1u);
    const EdoubleRecord product = edouble_record_product(program, size_b, margin);
    const EdoubleRecord denominator =
        edouble_record_of(exact_record_select(program, clear, product.mantissa, one), product.exponent);
    const unsigned int center = edouble_record_ratio_at(program, a.center, divisor, exponent, 0);
    const unsigned int radius = edouble_record_ratio_at(program, numerator, denominator, radius_exponent, 1);
    unsigned int checked = 0u;
    const EdoubleRecordBall ball =
        edouble_record_ball_close(program, center, radius, one, exponent, bits, radius_exponent, radius_bits, &checked);
    *fits = exact_record_product(program, checked, clear);
    return ball;
}

EdoubleRecord edouble_record_ball_down(ExactRecordProgram *program, EdoubleRecordBall value, unsigned int spread_bits)
{
    return edouble_record_difference(program, value.center, value.radius, spread_bits);
}

EdoubleRecord edouble_record_ball_up(ExactRecordProgram *program, EdoubleRecordBall value, unsigned int spread_bits)
{
    return edouble_record_sum(program, value.center, value.radius, spread_bits);
}

unsigned int edouble_record_ball_above(ExactRecordProgram *program, EdoubleRecordBall a, EdoubleRecordBall b,
                                       unsigned int spread_bits)
{
    return edouble_record_above(program, edouble_record_ball_down(program, a, spread_bits),
                                edouble_record_ball_up(program, b, spread_bits), spread_bits);
}
