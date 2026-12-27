// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: EXP-x-030
/**
 * @file exact_zeta_miss_map.c
 * @brief Where the machine of Turing misses a zero, seen from the sampler.
 *
 * @note Each cell runs on the device by the multiple evaluation, on a coarse lattice and on a fine one. The run lists
 *       every point: its sign, S, Z and w = exp(i theta) F, with F the main sum. A coarse step hides a pair where it
 *       holds more of the zeros of the fine run than the coarse signs show. Each such pair is a miss.
 * @note Run build_exact_zeta.sh miss_map <binary> [first] [last] [coarse] [fine] [folder], beside this file. The
 *       modes are e <base> <cells> <heights> <rate> [folder] and carrier <base> <cells> <rate> [folder]. The modes
 *       ripple, pulse, source, primes and twist each take <base> <cells> <rate>. A folder without a name goes under
 *       build/miss_map.
 * @note With twist, the run lists each cell with the F'/F of the device. It checks that against the own differences
 *       of w on the fine lattice. It flags each step of the uniform coarse lattice where the step of Newton from either
 *       end places a source. The pulse of that source passes the clock inside the step. The run reads the share of the
 *       flagged steps, and the misses that they hold.
 * @note With ripple, the run locks the misses of the uniform lattice at the rate against the beats ln(n / m) of
 *       |F|^2. It reads the drag and swell of F at their dips against those of every point.
 * @note With pulse, the run reads each place where F passes near a zero of its own against the single pole. Its
 *       twist is a Lorentzian, and (swell, twist) is a circle. The run counts the misses inside each one.
 * @note With source, the run places the source of each pulse, the zero of F that it passes, and locks it against the
 *       beats. It sets the misses and sources against the density that the prime lines of F'/F place.
 * @note With primes, the run locks the sources on ln n for every n to N. The certified zeros of the window read
 *       Lambda(x) at every integer past N by Landau. A sieve grades the calls, and the witness of Proth proves them
 *       where the theorem of Proth reaches. The run sums psi(x) from them.
 * @note With carrier, each cell runs once on its fine lattice, and the run places the coarse lattice several ways.
 *       They are the uniform baseline at the rate, and the lattice even in theta / pi at the rate. They are the trap at
 *       the antinodes where Im(w) crosses zero, and the extrema of Z, where Z' = 0. They are a uniform lattice of the
 *       own point count of each trap, and the {1,1,2} and golden combs at the rate.
 * @note For each lattice, the run reads its points a zero, and its misses a thousand zeros against the floor of the
 *       pigeonhole. It also reads the width of the pickle, the share under us, and the extrema on the wrong side of
 *       zero. The coarse lattice chooses which certified points to compare, and it is not part of the proof.
 * @note With e, the run reads the same fields at heights an e-fold apart in t. The cells start at base, then at
 *       sqrt(e) times it, e times it and on. The coarse lattice of each height is every k-th point of its fine one. The
 *       code chooses k to hold rate points a zero at every height.
 * @note The run reads each field in the units of its height. These are the radius over its median, and the turn over
 *       its median turn a step. Where the fields at every height fall on one another, the shift of a height by e
 * carries them unchanged.
 * @note It sits in 0_experimental, and is an entry in the workbook of analytic number theory, on its rail. It proves
 *       no claim. It reads where the misses fall.
 * @note The ball: Z = 2 Re w + R. w turns with theta, and its size |w| = |F| does not depend on theta at all:
 *       |F|^2 = sum over m, n of (m n)^(-1/2) cos(t ln(m / n)), the beats of the rotations n^(-it).
 * @note The sampler is at its last certified coarse point before the miss, the center of a ball of radius |w| there.
 *       It heads along the step of w from the point before. A miss is the fine point between its two zeros where |Z| is
 *       largest, the bottom of the dip.
 * @note The run places the miss relative to the center, by its direction from the heading, 0 to 360 degrees. It also
 *       gives its distance in radii of the ball and in plain units.
 * @note The ball spins, and a straight heading falls off its curve to one side. Dead reckoning runs a steady arc
 *       through the last two coarse points. It turns at the rate that the heading turned over the last step. The run
 *       places the miss again from that track, with the spin taken out.
 * @note The run draws the curve of the fine points through each miss over and under the plane through the center. Its
 *       height is the change in Z from that of the center, in radii, up away from zero. The misses and the radii go to
 *       files of tab separated values beside the map.
 * @note The radius and the turn over a step at every coarse point are the baselines that the run reads the misses
 *       against. The floating point of the host follows that of CPython. That covers its complex division, its float
 *       repr, its compensated sum, its hypot and its round to even.
 * @note This file holds the parts that every mode reads, the map and the folds. The file
 *       exact_zeta_miss_map_modes.c holds the other modes and the entry.
 */
#include "exact_zeta_miss_map_internal.h"

/* ---------------------------------------------------------------- memory */

/**
 * @brief Stops the program where an allocation fails, else returns the block.
 *
 * @param[in] block The block [OWNS].
 * @return          The same block [OWNS].
 */
void *map_memory(void *block)
{
    if (block == EMBED_NULL)
    {
        zeta_stop("out of memory");
    }
    return block;
}

/* ---------------------------------------------------------------- the floating point of CPython */

/**
 * @brief A complex number from its parts.
 *
 * @param[in] re The real part.
 * @param[in] im The imaginary part.
 * @return       The number.
 */
Complex cx(double re, double im)
{
    const Complex value = {re, im};
    return value;
}

/** @brief The difference of two complex numbers. */
Complex c_sub(Complex left, Complex right)
{
    return cx(left.re - right.re, left.im - right.im);
}

/** @brief The product of two complex numbers, as _Py_c_prod of CPython takes it. */
Complex c_mul(Complex left, Complex right)
{
    return cx((left.re * right.re) - (left.im * right.im), (left.re * right.im) + (left.im * right.re));
}

/**
 * @brief The quotient of two complex numbers, as _Py_c_quot of CPython takes it.
 *
 * @param[in] left  The dividend.
 * @param[in] right The divisor.
 * @return          The quotient, or 0 where the divisor is 0.
 */
Complex c_div(Complex left, Complex right)
{
    const double abs_re = arith_abs(right.re);
    const double abs_im = arith_abs(right.im);
    if (abs_re >= abs_im)
    {
        if (abs_re == 0.0)
        {
            return cx(0.0, 0.0);
        }
        const double ratio = right.im / right.re;
        const double denom = right.re + (right.im * ratio);
        return cx((left.re + (left.im * ratio)) / denom, (left.im - (left.re * ratio)) / denom);
    }
    const double ratio = right.re / right.im;
    const double denom = (right.re * ratio) + right.im;
    return cx(((left.re * ratio) + left.im) / denom, ((left.im * ratio) - left.re) / denom);
}

/** @brief A complex times a real, each part alone, as CPython 3.14 multiplies them. */
Complex c_scale(Complex value, double factor)
{
    return cx(value.re * factor, value.im * factor);
}

/** @brief A complex over a real, each part alone, as CPython 3.14 divides them. */
Complex c_over(Complex value, double divisor)
{
    return cx(value.re / divisor, value.im / divisor);
}

/** @brief A real plus a complex, as CPython 3.14 adds them: the real part alone. */
Complex c_plus_real(double real, Complex value)
{
    return cx(real + value.re, value.im);
}

/** @brief A real less a complex, as CPython 3.14 subtracts them. */
Complex c_real_less(double real, Complex value)
{
    return cx(real - value.re, -value.im);
}

/** @brief The size of a complex, as abs of a complex in CPython takes it, by hypot of the C library. */
double c_abs(Complex value)
{
    return arith_hypot(value.re, value.im);
}

/** @brief The phase of a complex, by atan2. */
double c_angle(Complex value)
{
    return arith_atan2(value.im, value.re);
}

/** @brief Whether a complex is 0, as a comparison with 0j of Python tests it. */
int c_zero(Complex value)
{
    return (value.re == 0.0) && (value.im == 0.0);
}

/** @brief Degrees from radians, as math.degrees of CPython multiplies. */
double degrees(double value)
{
    return value * (180.0 / PI_DOUBLE);
}

/** @brief Radians from degrees, as math.radians of CPython multiplies. */
static double radians(double value)
{
    return value * (PI_DOUBLE / 180.0);
}

/**
 * @brief The remainder of two floats, as x % y of CPython takes it: the sign of the divisor.
 *
 * @param[in] dividend The dividend.
 * @param[in] divisor  The divisor.
 * @return             The remainder.
 */
double py_mod(double dividend, double divisor)
{
    double remainder = arith_remainder(dividend, divisor);
    if (remainder != 0.0)
    {
        if ((divisor < 0.0) != (remainder < 0.0))
        {
            remainder += divisor;
        }
    }
    else
    {
        remainder = arith_copysign(0.0, divisor);
    }
    return remainder;
}

/**
 * @brief The floor of the quotient of two floats, as x // y of CPython takes it.
 *
 * @param[in] dividend The dividend.
 * @param[in] divisor  The divisor.
 * @return             The floor of the quotient.
 */
static double py_floordiv(double dividend, double divisor)
{
    const double remainder = arith_remainder(dividend, divisor);
    double quotient = (dividend - remainder) / divisor;
    if ((remainder != 0.0) && ((divisor < 0.0) != (remainder < 0.0)))
    {
        quotient -= 1.0;
    }
    if (quotient == 0.0)
    {
        return arith_copysign(0.0, dividend / divisor);
    }
    double whole = arith_floor(quotient);
    if ((quotient - whole) > 0.5)
    {
        whole += 1.0;
    }
    return whole;
}

/**
 * @brief The nearest whole number, ties to even, as round(x) of CPython takes it.
 *
 * @param[in] value The value.
 * @return          The whole number.
 */
embed_i64 py_round(double value)
{
    // The values that the run rounds are counts and places, far below 2^63.
    return (embed_i64)arith_round_even(value);
}

/**
 * @brief The shortest digits of a double that read back to it, as repr of CPython writes them.
 *
 * @param[in]  value    The double.
 * @param[in]  dot_zero 1 to write ".0" after a whole number, as repr of a float does; 0 as repr of a complex does.
 * @param[out] text     The buffer [BORROWS].
 * @param[in]  capacity Bytes of the buffer.
 */
void py_repr(double value, int dot_zero, char *text, embed_word capacity)
{
    if (arith_is_nan(value))
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(text, capacity);
            mmgr_line_put(&buffer_line, "nan");
            (void)mmgr_line_finish(&buffer_line);
        }
        return;
    }
    if (arith_is_infinite(value))
    {
        VerbaLinea buffer_line = mmgr_line_over(text, capacity);
        mmgr_line_put(&buffer_line, (value < 0.0) ? "-inf" : "inf");
        (void)mmgr_line_finish(&buffer_line);
        return;
    }
    if (value == 0.0)
    {
        // the sign bit of the zero, the top bit of its 64 bits
        embed_u64 bits = 0ULL;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &bits, .src = &value, .bytes = EMBED_SIZEOF(bits));
        {
            VerbaLinea buffer_line = mmgr_line_over(text, capacity);
            mmgr_line_put(&buffer_line, ((bits >> 63u) != 0ULL) ? "-0" : "0");
            mmgr_line_put(&buffer_line, dot_zero ? ".0" : "");
            (void)mmgr_line_finish(&buffer_line);
        }
        return;
    }
    char digits[64];
    int precision = 1;
    for (; precision <= 17; precision += 1)
    {
        VerbaLinea digits_line = mmgr_line_over(digits, EMBED_SIZEOF(digits));
        // Explicit cast takes the count of decimals, from 0 to 16, as unsigned
        mmgr_line_exponent(&digits_line, value, (unsigned int)(precision - 1), 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&digits_line);
        if (EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = digits, .end = EMBED_NULL) == value)
        {
            break;
        }
    }
    const char *const mark =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = digits, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = 'e');
    const int exponent =
        (mark != EMBED_NULL) ? (int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = mark + 1, .end = EMBED_NULL) : 0;
    if ((exponent < -4) || (exponent >= 16))
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(text, capacity);
            mmgr_line_put(&buffer_line, digits);
            (void)mmgr_line_finish(&buffer_line);
        }
        return;
    }
    // The plain form has the same significant digits as the exponent form, at a point that the exponent moves. The
    // digits are the one before the point of the exponent form and the precision less one after it.
    const int negative = digits[0] == '-';
    char significant[24];
    significant[0] = digits[negative];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = significant + 1, .src = digits + negative + 2,
               // Explicit cast takes the count of the digits after the point, from 0 to 16, as unsigned
               .bytes = (precision > 1) ? (embed_word)(precision - 1) : 0u);
    VerbaLinea buffer_line = mmgr_line_over(text, capacity);
    mmgr_line_put(&buffer_line, negative ? "-" : "");
    if (exponent < 0)
    {
        // a value below 1: a zero, the point, the zeros that the exponent names, and the digits
        mmgr_line_put(&buffer_line, "0.");
        for (int zero = 0; zero < (-exponent - 1); zero += 1)
        {
            mmgr_line_ch(&buffer_line, '0');
        }
        // Explicit cast takes the count of the digits, from 1 to 17, as unsigned
        (void)mmgr_line_put_n(&buffer_line, significant, (embed_word)precision);
    }
    else
    {
        // a value of 1 or more: the digits of the whole part, zeros where the digits run out, then the rest after a
        // point
        for (int at = 0; at <= exponent; at += 1)
        {
            mmgr_line_ch(&buffer_line, (at < precision) ? significant[at] : '0');
        }
        if (exponent < (precision - 1))
        {
            mmgr_line_ch(&buffer_line, '.');
            // Explicit cast takes the count of the digits after the point, from 1 to 16, as unsigned
            (void)mmgr_line_put_n(&buffer_line, significant + exponent + 1, (embed_word)(precision - 1 - exponent));
        }
        else if (dot_zero)
        {
            mmgr_line_put(&buffer_line, ".0");
        }
    }
    (void)mmgr_line_finish(&buffer_line);
}

/**
 * @brief The repr of a complex, as CPython writes it: (re+imj), or imj where the real part is +0.
 *
 * @param[in]  value    The complex.
 * @param[out] text     The buffer [BORROWS].
 * @param[in]  capacity Bytes of the buffer.
 */
void complex_repr(Complex value, char *text, embed_word capacity)
{
    char re[64];
    char im[64];
    py_repr(value.im, 0, im, EMBED_SIZEOF(im));
    if ((value.re == 0.0) && !arith_sign_bit(value.re))
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(text, capacity);
            mmgr_line_put(&buffer_line, im);
            mmgr_line_put(&buffer_line, "j");
            (void)mmgr_line_finish(&buffer_line);
        }
        return;
    }
    py_repr(value.re, 0, re, EMBED_SIZEOF(re));
    const int plus = !arith_sign_bit(value.im) && !arith_is_nan(value.im);
    {
        VerbaLinea buffer_line = mmgr_line_over(text, capacity);
        mmgr_line_put(&buffer_line, "(");
        mmgr_line_put(&buffer_line, re);
        mmgr_line_put(&buffer_line, plus ? "+" : "");
        mmgr_line_put(&buffer_line, im);
        mmgr_line_put(&buffer_line, "j)");
        (void)mmgr_line_finish(&buffer_line);
    }
}

/** @brief A double and the error that its sum drops, as CPython holds them. */
typedef struct
{
    double high; /**< The sum. */
    double low;  /**< The error. */
} DoubleLength;

/** @brief A product and its exact error, as dl_mul of CPython takes them by a fused multiply and add. */
static DoubleLength length_mul(double left, double right)
{
    const double product = left * right;
    const DoubleLength value = {product, arith_product_error(left, right)};
    return value;
}

/** @brief A sum and its exact error where the first term is the larger, as dl_fast_sum of CPython takes them. */
static DoubleLength length_fast_sum(double left, double right)
{
    const double total = left + right;
    const double part = total - left;
    const DoubleLength value = {total, right - part};
    return value;
}

/**
 * @brief The length of a vector of two, as math.hypot of CPython takes it by its vector_norm.
 *
 * @param[in] first  The first part.
 * @param[in] second The second part.
 * @return           The length, correctly rounded in most cases.
 */
double py_hypot(double first, double second)
{
    double values[2] = {arith_abs(first), arith_abs(second)};
    if (arith_is_infinite(values[0]) || arith_is_infinite(values[1]))
    {
        return arith_infinity();
    }
    if (arith_is_nan(values[0]) || arith_is_nan(values[1]))
    {
        return arith_nan();
    }
    const double most = (values[0] > values[1]) ? values[0] : values[1];
    if (most == 0.0)
    {
        return most;
    }
    int max_e = 0;
    (void)arith_frexp(most, &max_e);
    if (max_e < -1023)
    {
        values[0] /= 2.2250738585072014e-308;
        values[1] /= 2.2250738585072014e-308;
        return 2.2250738585072014e-308 * py_hypot(values[0], values[1]);
    }
    const double scale = arith_ldexp(1.0, -max_e);
    double csum = 1.0;
    double frac1 = 0.0;
    double frac2 = 0.0;
    for (int at = 0; at < 2; at += 1)
    {
        const double scaled = values[at] * scale;
        const DoubleLength square = length_mul(scaled, scaled);
        const DoubleLength sum = length_fast_sum(csum, square.high);
        csum = sum.high;
        frac1 += square.low;
        frac2 += sum.low;
    }
    double root = arith_root((csum - 1.0) + (frac1 + frac2));
    const DoubleLength square = length_mul(-root, root);
    const DoubleLength sum = length_fast_sum(csum, square.high);
    csum = sum.high;
    frac1 += square.low;
    frac2 += sum.low;
    const double rest = (csum - 1.0) + (frac1 + frac2);
    root += rest / (2.0 * root);
    return root / scale;
}

/**
 * @brief Adds a double to a compensated sum, by the method of Neumaier.
 *
 * @param[in,out] sum   The sum [BORROWS].
 * @param[in]     value The double.
 */
void sum_add(Sum *sum, double value)
{
    const double total = sum->high + value;
    if (arith_abs(sum->high) >= arith_abs(value))
    {
        sum->low += (sum->high - total) + value;
    }
    else
    {
        sum->low += (value - total) + sum->high;
    }
    sum->high = total;
}

/** @brief The double of a compensated sum. */
double sum_value(const Sum *sum)
{
    if ((sum->low != 0.0) && arith_finite(sum->low))
    {
        return sum->high + sum->low;
    }
    return sum->high;
}

/* ---------------------------------------------------------------- lists */

/**
 * @brief Takes the cell of an empty list once, at the count of its values. The caller counts them before they fill.
 *
 * @param[out] list  The list [BORROWS].
 * @param[in]  count The most values that the list holds.
 * @param[in]  tier  The tier of the cell: temporary where the call that fills it gives it back, else persistent.
 */
void doubles_taken(Doubles *list, embed_word count, int tier)
{
    list->values = (double *)map_memory(
        platform_cell_taken((count + 1u) * EMBED_SIZEOF(double), platform_place_g_program_owner, tier));
    list->count = 0u;
    list->capacity = count;
}

/**
 * @brief Begins a gather of values across the cells of a run. The device run of each cell gives its count, and so no
 *        count comes before the gather fills. The gather grows across many calls: the movable tier.
 *
 * @param[out] gathered The gather [BORROWS].
 * @param[in]  element  The bytes of one value.
 */
void gathered_begun(PlatformArray *gathered, embed_word element)
{
    platform_array_begun(gathered, element, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
}

/**
 * @brief Puts a value after the last value of a gather. A refusal of the pool stops the run.
 *
 * @param[in,out] gathered The gather [BORROWS].
 * @param[in]     value    The value [BORROWS].
 */
void gathered_put(PlatformArray *gathered, const void *value)
{
    if (platform_array_appended(gathered, value) == 0)
    {
        zeta_stop("out of memory");
    }
}

/**
 * @brief Takes one cell at the count of a whole gather, reads the gather into it, and ends the gather.
 *
 * @param[in,out] gathered The gather [BORROWS].
 * @param[out]    count    The values of the cell.
 * @param[in]     tier     The tier of the cell.
 * @return                 The cell [RETURNS OWNERSHIP].
 */
void *gathered_taken(PlatformArray *gathered, embed_word *count, int tier)
{
    // The count and the bytes of a gather fit the memory of the machine, because the gather holds them.
    const embed_word values = (embed_word)gathered->count;
    const embed_word element = (embed_word)gathered->element;
    unsigned char *const cell =
        (unsigned char *)map_memory(platform_cell_taken((values + 1u) * element, platform_place_g_program_owner, tier));
    for (embed_word at = 0u; at < values; at += 1u)
    {
        if (platform_array_read(gathered, at, &cell[at * element]) == 0)
        {
            zeta_stop("a gather did not read");
        }
    }
    platform_array_ended(gathered);
    *count = values;
    return cell;
}

/**
 * @brief Takes a list of doubles once at the count of a whole gather, reads the gather into it, and ends the gather.
 *
 * @param[in,out] gathered The gather of doubles [BORROWS].
 * @param[out]    list     The list [BORROWS].
 * @param[in]     tier     The tier of the list.
 */
void doubles_gathered(PlatformArray *gathered, Doubles *list, int tier)
{
    // The count of a gather fits the memory of the machine, because the gather holds it.
    doubles_taken(list, (embed_word)gathered->count, tier);
    for (unsigned long long at = 0ULL; at < gathered->count; at += 1ULL)
    {
        if (platform_array_read(gathered, at, &list->values[at]) == 0)
        {
            zeta_stop("the gather of doubles did not read");
        }
    }
    list->count = (embed_word)gathered->count;
    platform_array_ended(gathered);
}

/**
 * @brief Adds a double to the end of a list. A list that passes its count stops the run.
 *
 * @param[in,out] list  The list [BORROWS].
 * @param[in]     value The double.
 */
void doubles_push(Doubles *list, double value)
{
    if (list->count >= list->capacity)
    {
        zeta_stop("a list of doubles passed the count that it took");
    }
    list->values[list->count] = value;
    list->count += 1u;
}

/** @brief The order of two doubles, for qsort. */
static int double_order(const void *left, const void *right)
{
    const double first = *(const double *)left;
    const double second = *(const double *)right;
    return (first < second) ? -1 : ((first > second) ? 1 : 0);
}

/** @brief Sorts a list of doubles in place. */
void doubles_sort(Doubles *list)
{
    if (list->count > 1u)
    {
        {
            // the sort of MMgr, a merge through a temporary cell of every element
            void *const sort_scratch = platform_cell_taken((unsigned long long)(list->count) * (EMBED_SIZEOF(double)),
                                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            if (sort_scratch == EMBED_NULL)
            {
                platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
                platform_process_ended(1);
            }
            (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = list->values, .bytes = EMBED_SIZEOF(double),
                             .scratch = sort_scratch, .count = list->count, .order = double_order);
            platform_cell_released(sort_scratch, platform_place_g_program_owner);
        }
    }
}

/**
 * @brief A sorted copy of doubles.
 *
 * @param[in] values The values [BORROWS].
 * @param[in] count  How many.
 * @return           The copy [OWNS].
 */
double *sorted_copy(const double *values, embed_word count)
{
    // The copy lasts past this call until the caller gives it back. No call below the caller holds that life: the
    // persistent tier
    double *const copy = (double *)map_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(double), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    if (count > 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = copy, .src = values, .bytes = count * EMBED_SIZEOF(double));
        {
            // the sort of MMgr, a merge through a temporary cell of every element
            void *const sort_scratch = platform_cell_taken((unsigned long long)(count) * (EMBED_SIZEOF(double)),
                                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            if (sort_scratch == EMBED_NULL)
            {
                platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
                platform_process_ended(1);
            }
            (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = copy, .bytes = EMBED_SIZEOF(double),
                             .scratch = sort_scratch, .count = count, .order = double_order);
            platform_cell_released(sort_scratch, platform_place_g_program_owner);
        }
    }
    return copy;
}

/**
 * @brief The value at a place of the sorted values.
 *
 * @param[in] values The values [BORROWS].
 * @param[in] count  How many.
 * @param[in] at     The place.
 * @return           The value.
 */
double sorted_at(const double *values, embed_word count, embed_word at)
{
    double *const copy = sorted_copy(values, count);
    const double result = copy[at];
    platform_cell_released(copy, platform_place_g_program_owner);
    return result;
}

/** @brief The value at the middle of the sorted values, or 0 where there are none, as median of the Python. */
static double median_of(const double *values, embed_word count)
{
    return (count == 0u) ? 0.0 : sorted_at(values, count, count / 2u);
}

/** @brief The ninety-fifth percentile of values, or 1 where there are none. */
static double ninety_fifth(const double *values, embed_word count)
{
    if (count == 0u)
    {
        return 1.0;
    }
    const embed_word at = (((95u * count) / 100u) < (count - 1u)) ? ((95u * count) / 100u) : (count - 1u);
    return sorted_at(values, count, at);
}

/** @brief The place int(fraction * (count - 1)) of a sorted list, as the quantiles of the Python take it. */
embed_word quantile_at(double fraction, embed_word count)
{
    // The product is a place in the list, below its count.
    return (embed_word)(fraction * (double)(count - 1u));
}

/** @brief Sorts a list of doubles in place, and returns the value at a place. */
double sorted_place(Doubles *values, embed_word at)
{
    doubles_sort(values);
    return values->values[at];
}

/**
 * @brief Takes the cell of an empty list once, at the count of its places. The caller counts them before they fill.
 *
 * @param[out] list  The list [BORROWS].
 * @param[in]  count The most places that the list holds.
 * @param[in]  tier  The tier of the cell: temporary where the call that fills it gives it back, else persistent.
 */
void places_taken(Places *list, embed_word count, int tier)
{
    list->values = (embed_word *)map_memory(
        platform_cell_taken((count + 1u) * EMBED_SIZEOF(embed_word), platform_place_g_program_owner, tier));
    list->count = 0u;
    list->capacity = count;
}

/**
 * @brief Adds a place to the end of a list. A list that passes its count stops the run.
 *
 * @param[in,out] list  The list [BORROWS].
 * @param[in]     value The place.
 */
void places_push(Places *list, embed_word value)
{
    if (list->count >= list->capacity)
    {
        zeta_stop("a list of places passed the count that it took");
    }
    list->values[list->count] = value;
    list->count += 1u;
}

/* ---------------------------------------------------------------- the listed points */

/**
 * @brief A signed hexadecimal integer of up to 128 bits, correctly rounded to a double, as float() of Python rounds.
 *
 * @param[in] text The text [BORROWS].
 * @return         The double.
 */
static double hex_double(const char *text)
{
    const int negative = text[0] == '-';
    embed_u64 high = 0u;
    embed_u64 low = 0u;
    // each hex digit is a step of the 128-bit value. The loop ends at the first byte that is not a hex digit. Explicit
    // cast reads the byte as its code point
    for (const char *at = text + (negative ? 1 : 0);
         EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_HEX, .byte = (embed_u8)*at); at += 1)
    {
        // Explicit casts read the byte as its code point, and the folded letter as a count from 'a'
        const embed_u8 letter = (embed_u8)*at;
        const embed_u64 digit = EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = letter)
                                    ? (embed_u64)(letter - '0')
                                    : 10u + (embed_u64)(EMBED_CALL(ascii.lower, AsciiCfg, .byte = letter) - 'a');
        high = (high << 4u) | (low >> 60u);
        low = (low << 4u) | digit;
    }
    double value = 0.0;
    if (high == 0u)
    {
        // The conversion of a 64-bit integer to a double rounds to the nearest, ties to even.
        value = (double)low;
    }
    else
    {
        unsigned bits = 64u;
        while (((high >> (bits - 1u)) & 1u) == 0u)
        {
            bits -= 1u;
        }
        // The top 64 bits of the value, and one sticky bit for the bits below them. The value then rounds once.
        const embed_u64 top = (bits == 64u) ? high : ((high << (64u - bits)) | (low >> bits));
        const embed_u64 rest = (bits == 64u) ? low : (low & ((1ULL << bits) - 1u));
        // The count of bits is at most 64.
        value = arith_ldexp((double)(top | ((rest != 0u) ? 1u : 0u)), (int)bits);
    }
    return negative ? -value : value;
}

/**
 * @brief The words of a line, cut at spaces and line ends.
 *
 * @param[in,out] line  The line [BORROWS]. The function cuts it in place.
 * @param[out]    words The words [BORROWS]. 16 of them at most.
 * @return              How many.
 */
static embed_word words_of(char *line, char *words[16])
{
    embed_word found = 0u;
    char *cursor = line;
    while ((*cursor != '\0') && (found < 16u))
    {
        // the blanks before the word, each written over with a terminator
        const embed_word blanks = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = cursor,
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \r\n");
        EMBED_CALL(memor.set, MemoriaCfg, .dst = cursor, .bytes = blanks, .val = 0);
        cursor += blanks;
        if (*cursor == '\0')
        {
            break;
        }
        words[found] = cursor;
        found += 1u;
        cursor += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = cursor, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = " \r\n");
    }
    return found;
}

/**
 * @brief The points of a cell from the output of the device.
 *
 * @param[in]  path    The output [BORROWS].
 * @param[in]  listing The listing word: 1 for the plain points, 2 with the twist, 3 with the bounds of theta / pi.
 * @param[out] out     The points [BORROWS].
 */
static void read_listing(const char *path, int listing, Listing *out)
{
    embed_word size = 0u;
    embed_word capacity = 0u;
    char *const text = turing_listing_read(path, &size, &capacity);
    // The points last past this call until the caller gives them back. No call below the caller holds that life: the
    // persistent tier. The read counts them before they fill
    out->points = (MapPoint *)map_memory(platform_cell_taken((capacity + 1u) * EMBED_SIZEOF(MapPoint),
                                                             platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    out->count = 0u;
    out->shift = 0;
    embed_word at = 0u;
    for (char *line = turing_listing_line(text, size, &at); line != EMBED_NULL;
         line = turing_listing_line(text, size, &at))
    {
        const int twist = EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                     .other = "twist", .ci = EMBED_FALSE);
        if (!twist && (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = "point", .ci = EMBED_FALSE)))
        {
            continue;
        }
        char *words[16];
        const embed_word found = words_of(line, words);
        if (twist)
        {
            out->shift = (found > 1u)
                             ? (long long)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = words[1], .end = EMBED_NULL)
                             : 0;
            continue;
        }
        if (found < 6u)
        {
            continue;
        }
        MapPoint *const point = &out->points[out->count];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = point, .bytes = EMBED_SIZEOF(*point), .val = 0);
        // The sign and S are small whole numbers, exact as doubles.
        point->sign = (embed_i64)hex_double(words[1]);
        point->s = (embed_i64)hex_double(words[2]);
        point->z = hex_double(words[3]) / UNIT;
        point->w = cx(hex_double(words[4]) / UNIT, hex_double(words[5]) / UNIT);
        if ((listing == 2) && (found > 7u))
        {
            // The shift is a small count of bits.
            const double power = arith_ldexp(1.0, (int)out->shift);
            const Complex turned = c_scale(cx(hex_double(words[6]) / UNIT, hex_double(words[7]) / UNIT), power);
            point->ratio = (c_abs(point->w) != 0.0) ? c_div(turned, point->w) : cx(0.0, 0.0);
            point->s = 0;
        }
        if ((listing == 3) && (found > 6u))
        {
            VerbaLinea buffer_line = mmgr_line_over(point->low_text, EMBED_SIZEOF(point->low_text));
            mmgr_line_put(&buffer_line, words[6]);
            (void)mmgr_line_finish(&buffer_line);
        }
        out->count += 1u;
    }
    platform_cell_released(text, platform_place_g_program_owner);
}

/**
 * @brief Cell nu at 2^p points by the multiple evaluation, listed.
 *
 * @param[in]  binary    The device program [BORROWS].
 * @param[in]  constants The constants [BORROWS].
 * @param[in]  nu        The cell.
 * @param[in]  bits      The bits of the lattice.
 * @param[in]  listing   The listing word.
 * @param[out] out       The points [BORROWS].
 * @return               The failed host checks.
 */
embed_i64 run_listed(const char *binary, const TuringConstants *constants, embed_i64 nu, embed_i64 bits, int listing,
                     Listing *out)
{
    platform_line_flushed();
    TuringCell *const cell = (TuringCell *)map_memory(
        platform_cell_taken(EMBED_SIZEOF(TuringCell), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    OriorExactInteger bound;
    turing_run_cell(binary, constants, nu, bits, TURING_TRANSFORM, 0, listing, cell, &bound);
    read_listing(cell->path, listing, out);
    (void)platform_file_removed(cell->path);
    const embed_i64 failed = cell->failed;
    platform_cell_released(cell, platform_place_g_program_owner);
    return failed;
}

/** @brief The bits of the fine lattice for a cell at a rate, ceil(log2(8 rate z)). */
embed_i64 fine_bits(double rate, double rise)
{
    // The bits of a lattice are a small count.
    return (embed_i64)arith_ceil(arith_log2((8.0 * rate) * rise));
}

/** @brief The step of the coarse lattice for a cell at a rate, max(2, round(2^fine / (rate z))). */
embed_i64 coarse_step(embed_i64 bits, double rate, double rise)
{
    // The bits of a lattice are a small count.
    const embed_i64 step = py_round(arith_ldexp(1.0, (int)bits) / (rate * rise));
    return (step > 2) ? step : 2;
}

/**
 * @brief x^2 at each fine point of cell nu, nu^2 + j (2 nu + 1) / count, as the Python takes it.
 *
 * @param[in] nu    The cell.
 * @param[in] count The fine points.
 * @return          The values [OWNS].
 */
double *squares_of(embed_i64 nu, embed_word count)
{
    // The squares last past this call until the caller gives them back. No call below the caller holds that life: the
    // persistent tier
    double *const values = (double *)map_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(double), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    for (embed_word lane_index = 0u; lane_index < count; lane_index += 1u)
    {
        // The numerator stays below 2^53, and the quotient rounds once.
        const double part = (double)((embed_i64)lane_index * ((2 * nu) + 1)) / (double)count;
        values[lane_index] = (double)(nu * nu) + part;
    }
    return values;
}

/* ---------------------------------------------------------------- the zeros and the misses */

/**
 * @brief Each sign change between consecutive certified points, and the certified points.
 *
 * @param[in]  points    The points [BORROWS].
 * @param[in]  count     How many.
 * @param[out] zeros     The changes [BORROWS].
 * @param[out] certified The certified points [BORROWS], or EMBED_NULL.
 */
void zeros_of(const MapPoint *points, embed_word count, Zeros *zeros, Places *certified)
{
    Places retained = {EMBED_NULL, 0u, 0u};
    // The certified points are some of the points. They go to the caller where it asks for them: the persistent tier,
    // as no call below the caller holds that life. Else this call gives them back: the temporary tier
    places_taken(&retained, count, (certified != EMBED_NULL) ? PLATFORM_TIER_PERSISTENT : PLATFORM_TIER_TEMPORARY);
    for (embed_word lane_index = 0u; lane_index < count; lane_index += 1u)
    {
        if (points[lane_index].sign != 0)
        {
            places_push(&retained, lane_index);
        }
    }
    // The zeros last past this call until the caller gives them back. No call below the caller holds that life: the
    // persistent tier
    zeros->values = (Zero *)map_memory(platform_cell_taken((retained.count + 1u) * EMBED_SIZEOF(Zero),
                                                           platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    zeros->count = 0u;
    for (embed_word at = 0u; (at + 1u) < retained.count; at += 1u)
    {
        if (points[retained.values[at]].sign != points[retained.values[at + 1u]].sign)
        {
            zeros->values[zeros->count].before = retained.values[at];
            zeros->values[zeros->count].after = retained.values[at + 1u];
            zeros->count += 1u;
        }
    }
    if (certified != EMBED_NULL)
    {
        *certified = retained;
    }
    else
    {
        platform_cell_released(retained.values, platform_place_g_program_owner);
    }
}

/** @brief How many sign changes the points hold. */
embed_word zero_count(const MapPoint *points, embed_word count)
{
    Zeros zeros = {EMBED_NULL, 0u};
    zeros_of(points, count, &zeros, EMBED_NULL);
    const embed_word found = zeros.count;
    platform_cell_released(zeros.values, platform_place_g_program_owner);
    return found;
}

/** @brief A gap between two fine zeros in a step, by its size, for a stable sort. */
typedef struct
{
    embed_i64 size; /**< The gap. */
    embed_word at;  /**< Its place. */
} Gap;

/** @brief The order of two gaps: by size, then by place, as the stable sort of Python keeps them. */
static int gap_order(const void *left, const void *right)
{
    const Gap *const first = (const Gap *)left;
    const Gap *const second = (const Gap *)right;
    if (first->size != second->size)
    {
        return (first->size < second->size) ? -1 : 1;
    }
    return (first->at < second->at) ? -1 : ((first->at > second->at) ? 1 : 0);
}

/**
 * @brief Each pair that a coarse lattice hides: the coarse step it hides in, and the two fine zeros.
 *
 * @param[in]  coarse       The coarse points [BORROWS].
 * @param[in]  coarse_count How many.
 * @param[in]  places       The fine place of each coarse point [BORROWS].
 * @param[in]  fine         The fine points [BORROWS].
 * @param[in]  fine_count   How many.
 * @param[out] misses       The misses [BORROWS].
 * @note In each step, the code pairs the zeros past those the coarse signs show, the nearest gaps first.
 */
static void hidden_pairs(const MapPoint *coarse, embed_word coarse_count, const embed_word *places,
                         const MapPoint *fine, embed_word fine_count, Misses *misses)
{
    Zeros fine_zeros = {EMBED_NULL, 0u};
    zeros_of(fine, fine_count, &fine_zeros, EMBED_NULL);
    Zeros coarse_zeros = {EMBED_NULL, 0u};
    Places certified = {EMBED_NULL, 0u, 0u};
    zeros_of(coarse, coarse_count, &coarse_zeros, &certified);
    platform_cell_released(coarse_zeros.values, platform_place_g_program_owner);
    // Each miss takes two fine zeros that no other miss takes, and so half the fine zeros bound the misses. They last
    // past this call until the caller gives them back. No call below the caller holds that life: the persistent tier
    misses->capacity = fine_zeros.count / 2u;
    misses->values = (Miss *)map_memory(platform_cell_taken((misses->capacity + 1u) * EMBED_SIZEOF(Miss),
                                                            platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    misses->count = 0u;
    Zero *const inside = (Zero *)map_memory(platform_cell_taken(
        (fine_zeros.count + 1u) * EMBED_SIZEOF(Zero), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    Gap *const gaps = (Gap *)map_memory(platform_cell_taken((fine_zeros.count + 1u) * EMBED_SIZEOF(Gap),
                                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    unsigned char *const taken = (unsigned char *)map_memory(
        platform_cell_cleared(fine_zeros.count + 2u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_word at = 0u;
    for (embed_word pair = 0u; (pair + 1u) < certified.count; pair += 1u)
    {
        const embed_word start = certified.values[pair];
        const embed_word finish = certified.values[pair + 1u];
        const embed_word low = places[start];
        const embed_word high = places[finish];
        embed_word inside_count = 0u;
        while ((at < fine_zeros.count) && (fine_zeros.values[at].after <= high))
        {
            if (fine_zeros.values[at].before >= low)
            {
                inside[inside_count] = fine_zeros.values[at];
                inside_count += 1u;
            }
            at += 1u;
        }
        const embed_i64 seen = coarse[start].sign != coarse[finish].sign;
        // The count of zeros in a step is small.
        const embed_i64 extra = (embed_i64)inside_count - seen;
        if (extra < 2)
        {
            continue;
        }
        for (embed_word gap = 0u; (gap + 1u) < inside_count; gap += 1u)
        {
            // The lanes are below 2^63.
            gaps[gap].size = (embed_i64)inside[gap + 1u].before - (embed_i64)inside[gap].before;
            gaps[gap].at = gap;
        }
        {
            // the sort of MMgr, a merge through a temporary cell of every element
            void *const sort_scratch =
                platform_cell_taken((unsigned long long)(inside_count - 1u) * (EMBED_SIZEOF(Gap)),
                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            if (sort_scratch == EMBED_NULL)
            {
                platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
                platform_process_ended(1);
            }
            (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = gaps, .bytes = EMBED_SIZEOF(Gap), .scratch = sort_scratch,
                             .count = inside_count - 1u, .order = gap_order);
            platform_cell_released(sort_scratch, platform_place_g_program_owner);
        }
        EMBED_CALL(memor.set, MemoriaCfg, .dst = taken, .bytes = inside_count + 1u, .val = 0);
        embed_i64 taken_count = 0;
        for (embed_word gap = 0u; gap < (inside_count - 1u); gap += 1u)
        {
            const embed_word first = gaps[gap].at;
            if ((taken_count / 2) >= (extra / 2))
            {
                break;
            }
            if ((taken[first] != 0u) || (taken[first + 1u] != 0u))
            {
                continue;
            }
            taken[first] = 1u;
            taken[first + 1u] = 1u;
            taken_count += 2;
            if (misses->count >= misses->capacity)
            {
                zeta_stop("the misses passed half the fine zeros");
            }
            Miss *const miss = &misses->values[misses->count];
            miss->start = start;
            miss->finish = finish;
            miss->first = inside[first];
            miss->second = inside[first + 1u];
            misses->count += 1u;
        }
    }
    platform_cell_released(inside, platform_place_g_program_owner);
    platform_cell_released(gaps, platform_place_g_program_owner);
    platform_cell_released(taken, platform_place_g_program_owner);
    platform_cell_released(certified.values, platform_place_g_program_owner);
    platform_cell_released(fine_zeros.values, platform_place_g_program_owner);
}

/**
 * @brief The misses of a coarse lattice that is every lift-th fine point, as misses_of of the Python reads them.
 *
 * @param[in]  coarse       The coarse points [BORROWS].
 * @param[in]  coarse_count How many.
 * @param[in]  fine         The fine points [BORROWS].
 * @param[in]  fine_count   How many.
 * @param[in]  lift         The fine steps a coarse step.
 * @param[out] misses       The misses [BORROWS].
 */
static void misses_of(const MapPoint *coarse, embed_word coarse_count, const MapPoint *fine, embed_word fine_count,
                      embed_word lift, Misses *misses)
{
    embed_word *const places = (embed_word *)map_memory(platform_cell_taken(
        (coarse_count + 1u) * EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word at = 0u; at < coarse_count; at += 1u)
    {
        places[at] = at * lift;
    }
    hidden_pairs(coarse, coarse_count, places, fine, fine_count, misses);
    platform_cell_released(places, platform_place_g_program_owner);
}

/**
 * @brief The misses of a coarse lattice of fine places, as misses_on of the Python reads them.
 *
 * @param[in]  places     The fine places [BORROWS].
 * @param[in]  fine       The fine points [BORROWS].
 * @param[in]  fine_count How many.
 * @param[out] misses     The misses [BORROWS].
 */
void misses_on(const Places *places, const MapPoint *fine, embed_word fine_count, Misses *misses)
{
    MapPoint *const coarse = (MapPoint *)map_memory(platform_cell_taken(
        (places->count + 1u) * EMBED_SIZEOF(MapPoint), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word at = 0u; at < places->count; at += 1u)
    {
        coarse[at] = fine[places->values[at]];
    }
    hidden_pairs(coarse, places->count, places->values, fine, fine_count, misses);
    platform_cell_released(coarse, platform_place_g_program_owner);
}

/**
 * @brief The fine point between the two zeros of a miss where |Z| is largest, the first of equals.
 *
 * @param[in] fine The fine points [BORROWS].
 * @param[in] miss The miss [BORROWS].
 * @return         The point.
 */
embed_word dip_of(const MapPoint *fine, const Miss *miss)
{
    embed_word dip = miss->first.after;
    for (embed_word lane_index = miss->first.after; lane_index <= miss->second.before; lane_index += 1u)
    {
        if (arith_abs(fine[lane_index].z) > arith_abs(fine[dip].z))
        {
            dip = lane_index;
        }
    }
    return dip;
}

/* ---------------------------------------------------------------- the misses placed */

/** @brief The direction of a complex in degrees, from 0 to 360. */
static double direction_degrees(Complex value)
{
    return py_mod(degrees(c_angle(value)), 360.0);
}

/** @brief The fields of a placed miss that the figures and medians read. */
typedef enum
{
    FIELD_ANGLE,
    FIELD_RADII,
    FIELD_UNITS,
    FIELD_RESIDUAL_ANGLE,
    FIELD_RESIDUAL_RADII,
    FIELD_RESIDUAL_STEPS,
    FIELD_RADIUS,
    FIELD_SPIN,
    FIELD_SPIN_SIZE,
    FIELD_DIP_RADIUS
} PlacedField;

/** @brief One field of a placed miss. */
static double placed_field(const Placed *placed, PlacedField field)
{
    switch (field)
    {
    case FIELD_ANGLE:
        return placed->angle;
    case FIELD_RADII:
        return placed->radii;
    case FIELD_UNITS:
        return placed->units;
    case FIELD_RESIDUAL_ANGLE:
        return placed->residual_angle;
    case FIELD_RESIDUAL_RADII:
        return placed->residual_radii;
    case FIELD_RESIDUAL_STEPS:
        return placed->residual_steps;
    case FIELD_RADIUS:
        return placed->radius;
    case FIELD_SPIN:
        return placed->spin;
    case FIELD_SPIN_SIZE:
        return arith_abs(placed->spin);
    case FIELD_DIP_RADIUS:
        return placed->dip_radius;
    default:
        return 0.0;
    }
}

/**
 * @brief Takes a list of placed misses once at the count of a whole gather, reads the gather into it, and ends the
 *        gather.
 *
 * @param[in,out] gathered The gather of placed misses [BORROWS].
 * @param[out]    list     The list [BORROWS].
 * @param[in]     tier     The tier of the list.
 */
void placements_gathered(PlatformArray *gathered, Placements *list, int tier)
{
    // The count of a gather fits the memory of the machine, because the gather holds it.
    const embed_word count = (embed_word)gathered->count;
    list->values = (Placed *)map_memory(
        platform_cell_taken((count + 1u) * EMBED_SIZEOF(Placed), platform_place_g_program_owner, tier));
    for (embed_word at = 0u; at < count; at += 1u)
    {
        if (platform_array_read(gathered, at, &list->values[at]) == 0)
        {
            zeta_stop("the gather of placed misses did not read");
        }
    }
    list->count = count;
    list->capacity = count;
    platform_array_ended(gathered);
}

/** @brief Frees the curves and the array of a list of placed misses. */
void placements_free(Placements *list)
{
    for (embed_word at = 0u; at < list->count; at += 1u)
    {
        platform_cell_released(list->values[at].curve, platform_place_g_program_owner);
    }
    platform_cell_released(list->values, platform_place_g_program_owner);
    list->values = EMBED_NULL;
    list->count = 0u;
    list->capacity = 0u;
}

/**
 * @brief The values of one field of the misses.
 *
 * @param[in]  misses The misses [BORROWS].
 * @param[in]  field  The field.
 * @param[out] out    The values [BORROWS]. The function allocates them.
 */
static void field_values(const Placements *misses, PlacedField field, Doubles *out)
{
    // The values last past this call until the caller gives them back. No call below the caller holds that life: the
    // persistent tier
    out->values = (double *)map_memory(platform_cell_taken((misses->count + 1u) * EMBED_SIZEOF(double),
                                                           platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    out->count = misses->count;
    out->capacity = misses->count + 1u;
    for (embed_word at = 0u; at < misses->count; at += 1u)
    {
        out->values[at] = placed_field(&misses->values[at], field);
    }
}

/** @brief The median of one field of the misses, or 0 where there are none. */
static double field_median(const Placements *misses, PlacedField field)
{
    Doubles values = {EMBED_NULL, 0u, 0u};
    field_values(misses, field, &values);
    const double result = median_of(values.values, values.count);
    platform_cell_released(values.values, platform_place_g_program_owner);
    return result;
}

/** @brief The ninety-fifth percentile of one field of the misses. */
static double field_ninety_fifth(const Placements *misses, PlacedField field)
{
    Doubles values = {EMBED_NULL, 0u, 0u};
    field_values(misses, field, &values);
    const double result = ninety_fifth(values.values, values.count);
    platform_cell_released(values.values, platform_place_g_program_owner);
    return result;
}

/** @brief The frame of a coarse point: its center, heading, turn, and the rate of the turn over the last step. */
typedef struct
{
    Complex center;      /**< w at the point. */
    Complex heading;     /**< The step of w into the point. */
    double heading_size; /**< Its size. */
    int unit_turn;       /**< 1 where the heading is 0. The turn is then the number 1 of Python. */
    Complex turn;        /**< The heading over its size. */
    double rate;         /**< The turn of the heading over the last step. */
    double radius;       /**< |w| at the point. */
} Frame;

/**
 * @brief The frame of the sampler at a coarse point.
 *
 * @param[in]  coarse The coarse points [BORROWS].
 * @param[in]  start  The point.
 * @param[out] frame  The frame [BORROWS].
 */
static void frame_at(const MapPoint *coarse, embed_word start, Frame *frame)
{
    frame->center = coarse[start].w;
    const Complex behind = (start > 0u) ? coarse[start - 1u].w : frame->center;
    const Complex before = (start > 1u) ? coarse[start - 2u].w : behind;
    frame->heading = c_sub(frame->center, behind);
    frame->heading_size = c_abs(frame->heading);
    frame->unit_turn = !(frame->heading_size > 0.0);
    frame->turn = frame->unit_turn ? cx(1.0, 0.0) : c_over(frame->heading, frame->heading_size);
    const Complex last = c_sub(behind, before);
    frame->rate = ((c_abs(last) > 0.0) && (frame->heading_size > 0.0)) ? c_angle(c_div(frame->heading, last)) : 0.0;
    frame->radius = c_abs(frame->center);
}

/** @brief A complex in the frame of the heading: over the turn, or over the number 1. */
static Complex in_frame(const Frame *frame, Complex value)
{
    return frame->unit_turn ? c_over(value, 1.0) : c_div(value, frame->turn);
}

/**
 * @brief The track of a steady arc through the last two fixes, at a place of the step.
 *
 * @param[in] frame      The frame [BORROWS].
 * @param[in] step_place The place u in the step.
 * @return               The track.
 * @note The heading is the chord into the point, and the tangent at the point turns half the rate past it. The arc runs
 *       at the length of the chord times (rate / 2) / sin(rate / 2) a step.
 */
static Complex track_of(const Frame *frame, double step_place)
{
    const double rate = frame->rate;
    if (arith_abs(rate) > 1e-12)
    {
        const double arc = (rate / 2.0) / arith_sin(rate / 2.0);
        Complex track = c_mul(frame->heading, cx(arith_cos(rate / 2.0), arith_sin(rate / 2.0)));
        track = c_scale(track, arc);
        track = c_mul(track, cx(arith_cos(rate * step_place) - 1.0, arith_sin(rate * step_place)));
        return c_div(track, cx(0.0, rate));
    }
    return c_scale(frame->heading, step_place);
}

/**
 * @brief A miss seen from the center at its coarse point, with every field of the map.
 *
 * @param[in]  nu     The cell.
 * @param[in]  coarse The coarse points [BORROWS].
 * @param[in]  fine   The fine points [BORROWS].
 * @param[in]  miss   The miss [BORROWS].
 * @param[in]  lift   The fine steps a coarse step.
 * @param[out] placed The miss placed [BORROWS].
 * @note It gives the direction of the dip from the heading, and its distance in radii and in units. It gives the same
 *       from the steady arc that dead reckoning predicts, which takes out the curve of the spin of the ball.
 * @note It also gives the radius, the spin and the speed. Last, it gives the curve of fine points across the step in
 *       the frame of the center. The height of that curve is the change in Z toward zero.
 */
static void place(embed_i64 nu, const MapPoint *coarse, const MapPoint *fine, const Miss *miss, embed_word lift,
                  Placed *placed)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = placed, .bytes = EMBED_SIZEOF(*placed), .val = 0);
    const embed_word start = miss->start;
    const embed_word finish = miss->finish;
    Frame frame;
    frame_at(coarse, start, &frame);
    const embed_i64 toward = (coarse[start].sign > 0) ? -1 : 1;
    const embed_word dip = dip_of(fine, miss);
    // The lanes are below 2^53, exact as doubles.
    const double step_place = (double)((embed_i64)dip - (embed_i64)(start * lift)) / (double)lift;
    const Complex track = track_of(&frame, step_place);
    const Complex offset = c_sub(fine[dip].w, frame.center);
    const Complex from_center = in_frame(&frame, offset);
    const Complex residual = in_frame(&frame, c_sub(offset, track));
    const Complex ahead = c_sub(coarse[finish].w, frame.center);
    const double seen =
        ((frame.heading_size > 0.0) && (c_abs(ahead) > 0.0)) ? c_angle(c_div(ahead, frame.heading)) : 0.0;
    double turned = 0.0;
    int has_prior = 0;
    Complex prior = cx(0.0, 0.0);
    for (embed_word lane_index = start * lift; lane_index < (finish * lift); lane_index += 1u)
    {
        const Complex tangent = c_sub(fine[lane_index + 1u].w, fine[lane_index].w);
        if (has_prior && (c_abs(prior) > 0.0) && (c_abs(tangent) > 0.0))
        {
            turned += c_angle(c_div(tangent, prior));
        }
        prior = tangent;
        has_prior = 1;
    }
    placed->curve_count = ((finish - start) * lift) + 1u;
    // The curve lasts past this call until its list gives it back. No call below the caller holds that life: the
    // persistent tier
    placed->curve = (double (*)[3])map_memory(platform_cell_taken(
        placed->curve_count * EMBED_SIZEOF(double[3]), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    for (embed_word lane_index = start * lift; lane_index <= (finish * lift); lane_index += 1u)
    {
        const Complex shifted = in_frame(&frame, c_sub(fine[lane_index].w, frame.center));
        const Complex scaled = c_over(shifted, frame.radius);
        double *const row = placed->curve[lane_index - (start * lift)];
        row[0] = scaled.re;
        row[1] = scaled.im;
        // The direction toward zero is 1 or -1, exact as a double.
        row[2] = ((double)(-toward) * (fine[lane_index].z - coarse[start].z)) / (2.0 * frame.radius);
    }
    placed->nu = nu;
    placed->dip_s = fine[dip].s;
    placed->step_place = step_place;
    placed->angle = direction_degrees(from_center);
    placed->radii = c_abs(from_center) / frame.radius;
    placed->units = c_abs(from_center);
    placed->residual_angle = direction_degrees(residual);
    placed->residual_radii = c_abs(residual) / frame.radius;
    placed->residual_steps = (frame.heading_size > 0.0) ? (c_abs(residual) / frame.heading_size) : 0.0;
    placed->radius = frame.radius;
    placed->spin = frame.rate;
    placed->seen_turn = seen;
    placed->true_turn = turned;
    placed->speed = frame.heading_size;
    placed->dip_radius = c_abs(fine[dip].w);
}

/**
 * @brief A miss placed from the center at its coarse point of a lattice of fine places, as place_on of the Python.
 *
 * @param[in]  nu     The cell.
 * @param[in]  places The fine places of the coarse lattice [BORROWS].
 * @param[in]  fine   The fine points [BORROWS].
 * @param[in]  miss   The miss [BORROWS].
 * @param[out] placed The miss placed [BORROWS].
 * @note It gives the dip from the steady arc that the last two coarse points turn along. The dip splits into the parts
 *       along the track and across it, in steps of the last coarse chord.
 */
void place_on(embed_i64 nu, const Places *places, const MapPoint *fine, const Miss *miss, Placed *placed)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = placed, .bytes = EMBED_SIZEOF(*placed), .val = 0);
    const embed_word start = miss->start;
    MapPoint window[3];
    const embed_word first = (start > 1u) ? (start - 2u) : 0u;
    for (embed_word at = first; at <= start; at += 1u)
    {
        window[at - first] = fine[places->values[at]];
    }
    Frame frame;
    frame_at(window, start - first, &frame);
    // The places are below 2^53.
    const embed_i64 step_size = (start > 0u)
                                    ? ((embed_i64)places->values[start] - (embed_i64)places->values[start - 1u])
                                    : ((embed_i64)places->values[start + 1u] - (embed_i64)places->values[start]);
    const embed_word dip = dip_of(fine, miss);
    const double step_place =
        (step_size != 0) ? ((double)((embed_i64)dip - (embed_i64)places->values[start]) / (double)step_size) : 0.0;
    const Complex track = track_of(&frame, step_place);
    const Complex offset = c_sub(fine[dip].w, frame.center);
    const Complex from_center = in_frame(&frame, offset);
    const Complex residual = in_frame(&frame, c_sub(offset, track));
    const double steps = (frame.heading_size > 0.0) ? (c_abs(residual) / frame.heading_size) : 0.0;
    const double angle = radians(direction_degrees(residual));
    placed->nu = nu;
    placed->residual_angle = direction_degrees(residual);
    placed->residual_steps = steps;
    placed->radius = frame.radius;
    placed->along = steps * arith_cos(angle);
    placed->cross = steps * arith_sin(angle);
    placed->d_steps = (frame.heading_size > 0.0) ? (c_abs(from_center) / frame.heading_size) : 0.0;
}

/**
 * @brief Joins a folder and a name, as os.path.join of Python joins them.
 *
 * @param[out] path   The path [BORROWS]. PATH_BYTES of them.
 * @param[in]  folder The folder [BORROWS].
 * @param[in]  name   The name [BORROWS].
 */
static void join_path(char path[PATH_BYTES], const char *folder, const char *name)
{
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = folder, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const int ends = (length > 0u) && ((folder[length - 1u] == '/') || (folder[length - 1u] == '\\'));
    {
        VerbaLinea buffer_line = mmgr_line_over(path, PATH_BYTES);
        mmgr_line_put(&buffer_line, folder);
        mmgr_line_put(&buffer_line, ends ? "" : PATH_JOIN);
        mmgr_line_put(&buffer_line, name);
        (void)mmgr_line_finish(&buffer_line);
    }
}

/**
 * @brief One row a miss of the fields of the map, to a file of tab separated values.
 *
 * @param[in] misses The misses [BORROWS].
 * @param[in] path   The path [BORROWS].
 */
static void write_misses(const Placements *misses, const char *path)
{
    PlatformFile *const handle = platform_file_open(path, "w");
    if (handle == EMBED_NULL)
    {
        zeta_stop("cannot write the table of misses");
    }
    platform_file_text_put(
        "nu\tdip_s\tu\tangle\tradii\tunits\tresidual_angle\tresidual_radii\tresidual_steps\tradius\tspin\tseen_turn\t"
        "true_turn\tspeed\tdip_radius\n",
        handle);
    for (embed_word at = 0u; at < misses->count; at += 1u)
    {
        const Placed *const miss = &misses->values[at];
        const double fields[13] = {miss->step_place,     miss->angle,          miss->radii,          miss->units,
                                   miss->residual_angle, miss->residual_radii, miss->residual_steps, miss->radius,
                                   miss->spin,           miss->seen_turn,      miss->true_turn,      miss->speed,
                                   miss->dip_radius};
        {
            mmgr_line_decimal_signed(platform_file_line(handle), (long long)miss->nu);
            mmgr_line_put(platform_file_line(handle), "\t");
            mmgr_line_decimal_signed(platform_file_line(handle), (long long)miss->dip_s);
        }
        for (int field = 0; field < 13; field += 1)
        {
            char text[64];
            py_repr(fields[field], 1, text, EMBED_SIZEOF(text));
            {
                mmgr_line_put(platform_file_line(handle), "\t");
                mmgr_line_put(platform_file_line(handle), text);
            }
        }
        platform_file_text_put("\n", handle);
    }
    platform_file_close(handle);
}

/**
 * @brief The summary of the map over the misses and the radii of every coarse point.
 *
 * @param[in] misses The misses [BORROWS].
 * @param[in] radii  The radii [BORROWS].
 */
static void summary(const Placements *misses, const Doubles *radii)
{
    const embed_word count = radii->count;
    double *const ordered = sorted_copy(radii->values, count);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, (unsigned long long)misses->count, 1u);
        mmgr_line_put(output_line, " misses over ");
        mmgr_line_decimal(output_line, (unsigned long long)count, 1u);
        mmgr_line_put(output_line, " coarse points");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    if (misses->count == 0u)
    {
        platform_cell_released(ordered, platform_place_g_program_owner);
        return;
    }
    const double tenth = ordered[count / 10u];
    const double middle = ordered[count / 2u];
    Doubles taken = {EMBED_NULL, 0u, 0u};
    field_values(misses, FIELD_RADIUS, &taken);
    doubles_sort(&taken);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the ball's radius: median ");
        mmgr_line_fixed(output_line, (double)(middle), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " over every coarse point, ");
        mmgr_line_fixed(output_line, (double)(taken.values[taken.count / 2u]), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " at the misses' centers, ");
        mmgr_line_fixed(output_line, (double)(field_median(misses, FIELD_DIP_RADIUS)), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " at their dips");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    embed_word small_count = 0u;
    for (embed_word at = 0u; at < taken.count; at += 1u)
    {
        small_count += (taken.values[at] <= tenth) ? 1u : 0u;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  misses whose center lies in the smallest tenth of radii: ");
        mmgr_line_fixed(output_line, (double)((100.0 * (double)small_count) / (double)taken.count), 1u, 0u,
                        EMBED_FALSE);
        mmgr_line_ch(output_line, '%');
        mmgr_line_put(output_line, ", against 10");
        mmgr_line_ch(output_line, '%');
        mmgr_line_put(output_line, " were the radius no field");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    static const char *const NAMES[2] = {"from the heading", "from the dead-reckoned track"};
    const PlacedField fields[2] = {FIELD_ANGLE, FIELD_RESIDUAL_ANGLE};
    for (int which = 0; which < 2; which += 1)
    {
        embed_i64 sectors[8] = {0};
        for (embed_word at = 0u; at < misses->count; at += 1u)
        {
            // The sector of a direction from 0 to 360 is a whole number from 0 to 8.
            const embed_i64 sector = (embed_i64)py_floordiv(placed_field(&misses->values[at], fields[which]), 45.0);
            sectors[((sector % 8) + 8) % 8] += 1;
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  direction ");
            mmgr_line_put(output_line, NAMES[which]);
            mmgr_line_put(output_line, ", by 45 degrees from 0: [");
            platform_line_out_ended();
        }
        for (int at = 0; at < 8; at += 1)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, (at > 0) ? ", " : "");
            mmgr_line_decimal_signed(output_line, (long long)sectors[at]);
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "]");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  distance from the dead-reckoned track in radii: median ");
        mmgr_line_fixed(output_line, (double)(field_median(misses, FIELD_RESIDUAL_RADII)), 3u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  distance in radii: median ");
        mmgr_line_fixed(output_line, (double)(field_median(misses, FIELD_RADII)), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, "; in units: median ");
        mmgr_line_fixed(output_line, (double)(field_median(misses, FIELD_UNITS)), 4u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(taken.values, platform_place_g_program_owner);
    platform_cell_released(ordered, platform_place_g_program_owner);
}

/* ---------------------------------------------------------------- the figures */

/** @brief The bytes that a figure grows to at most. */
#define FIGURE_MAX (1ULL << 28u)

/** @brief The bytes that the points of one polyline grow to at most. */
#define POINTS_MAX (1ULL << 24u)

/** @brief A text of the figure, one line after another, each with a line feed at its end. */
typedef PlatformText Figure;

/** @brief A text of the points of a polyline, joined by spaces. */
typedef PlatformText Points;

/**
 * @brief The bytes of a figure or of its points, terminated. A text that passed its bound stops the run.
 *
 * @param[in,out] text The text [BORROWS].
 * @return            The bytes [BORROWS].
 */
static const char *text_read(PlatformText *text)
{
    const char *const bytes = mmgr_line_ok(&text->line) ? platform_text_bytes(text) : EMBED_NULL;
    if (bytes == EMBED_NULL)
    {
        zeta_stop("a text of a figure passed its bound");
    }
    return bytes;
}

/**
 * @brief The space before a point, where a point comes before it.
 *
 * @param[in,out] points The text [BORROWS].
 */
static void points_spaced(Points *points)
{
    if (platform_text_size(points) > 0ULL)
    {
        mmgr_line_ch(&points->line, ' ');
    }
}

/**
 * @brief Writes the figure to a path, its lines joined, with a line feed at the end.
 *
 * @param[in] figure The figure [BORROWS].
 * @param[in] path   The path [BORROWS].
 */
static void figure_write(Figure *figure, const char *path)
{
    PlatformFile *const handle = platform_file_open(path, "w");
    if (handle == EMBED_NULL)
    {
        zeta_stop("cannot write the figure");
    }
    platform_file_text_put(text_read(figure), handle);
    platform_file_close(handle);
}

/**
 * @brief A color from dark blue at 0 to yellow at the top.
 *
 * @param[out] text     The buffer [BORROWS].
 * @param[in]  capacity Bytes of the buffer.
 * @param[in]  value    The value.
 * @param[in]  top      The top.
 */
static void shade(char *text, embed_word capacity, double value, double top)
{
    double share = 0.0;
    if (top > 0.0)
    {
        share = value / top;
        share = (share < 1.0) ? share : 1.0;
        share = (share > 0.0) ? share : 0.0;
    }
    // The parts of a color are from 0 to 255.
    {
        VerbaLinea buffer_line = mmgr_line_over(text, capacity);
        mmgr_line_put(&buffer_line, "rgb(");
        mmgr_line_decimal_signed(&buffer_line, (int)(40.0 + (213.0 * share)));
        mmgr_line_put(&buffer_line, ",");
        mmgr_line_decimal_signed(&buffer_line, (int)(20.0 + (211.0 * share)));
        mmgr_line_put(&buffer_line, ",");
        mmgr_line_decimal_signed(&buffer_line, (int)(110.0 - (75.0 * share)));
        mmgr_line_put(&buffer_line, ")");
        (void)mmgr_line_finish(&buffer_line);
    }
}

/**
 * @brief The polar panel: heading at the top, bearings clockwise, distance out to the 95th percentile of the misses.
 *
 * @param[in,out] out        The figure [BORROWS].
 * @param[in]     panel_left The left of the panel.
 * @param[in]     panel_top  The top of the panel.
 * @param[in]     misses     The misses [BORROWS].
 * @param[in]     angle      The field of the direction.
 * @param[in]     distance   The field of the distance.
 * @param[in]     title      The title [BORROWS].
 * @param[in]     top_radius The radius at the top of the color scale.
 */
static void polar(Figure *out, int panel_left, int panel_top, const Placements *misses, PlacedField angle,
                  PlacedField distance, const char *title, double top_radius)
{
    const double middle_x = panel_left + (PANEL / 2.0);
    const double middle_y = (panel_top + (PANEL / 2.0)) + 10.0;
    const double rim = (PANEL / 2.0) - MARGIN;
    double reach = field_ninety_fifth(misses, distance);
    reach = (reach != 0.0) ? reach : 1.0;
    {
        mmgr_line_put(&out->line, "<text x=\"");
        mmgr_line_decimal_signed(&out->line, panel_left + 10);
        mmgr_line_put(&out->line, "\" y=\"");
        mmgr_line_decimal_signed(&out->line, panel_top + 18);
        mmgr_line_put(&out->line, "\" font-size=\"13\">");
        mmgr_line_put(&out->line, title);
        mmgr_line_put(&out->line, "</text>");
        mmgr_line_ch(&out->line, '\n');
    }
    for (int ring = 1; ring <= 4; ring += 1)
    {
        {
            mmgr_line_put(&out->line, "<circle cx=\"");
            mmgr_line_fixed(&out->line, (double)(middle_x), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(&out->line, "\" cy=\"");
            mmgr_line_fixed(&out->line, (double)(middle_y), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(&out->line, "\" r=\"");
            mmgr_line_fixed(&out->line, (double)((rim * ring) / 4.0), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(&out->line, "\" fill=\"none\" stroke=\"#ccc\"/>");
            mmgr_line_ch(&out->line, '\n');
        }
        {
            mmgr_line_put(&out->line, "<text x=\"");
            mmgr_line_fixed(&out->line, (double)(middle_x + 3.0), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(&out->line, "\" y=\"");
            mmgr_line_fixed(&out->line, (double)((middle_y - ((rim * ring) / 4.0)) - 2.0), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(&out->line, "\" font-size=\"10\" fill=\"#666\">");
            mmgr_line_general(&out->line, (double)((reach * ring) / 4.0), 3u, 0u, EMBED_FALSE);
            mmgr_line_put(&out->line, "</text>");
            mmgr_line_ch(&out->line, '\n');
        }
    }
    for (int spoke = 0; spoke < 360; spoke += 45)
    {
        const double turn = radians((double)spoke);
        {
            mmgr_line_put(&out->line, "<line x1=\"");
            mmgr_line_fixed(&out->line, (double)(middle_x), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(&out->line, "\" y1=\"");
            mmgr_line_fixed(&out->line, (double)(middle_y), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(&out->line, "\" x2=\"");
            mmgr_line_fixed(&out->line, (double)(middle_x + (rim * arith_sin(turn))), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(&out->line, "\" y2=\"");
            mmgr_line_fixed(&out->line, (double)(middle_y - (rim * arith_cos(turn))), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(&out->line, "\" stroke=\"#ddd\"/>");
            mmgr_line_ch(&out->line, '\n');
        }
        {
            mmgr_line_put(&out->line, "<text x=\"");
            mmgr_line_fixed(&out->line, (double)(middle_x + ((rim + 14.0) * arith_sin(turn))), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(&out->line, "\" y=\"");
            mmgr_line_fixed(&out->line, (double)((middle_y - ((rim + 14.0) * arith_cos(turn))) + 4.0), 1u, 0u,
                            EMBED_FALSE);
            mmgr_line_put(&out->line, "\" font-size=\"10\" text-anchor=\"middle\">");
            mmgr_line_decimal_signed(&out->line, spoke);
            mmgr_line_put(&out->line, "</text>");
            mmgr_line_ch(&out->line, '\n');
        }
    }
    for (embed_word at = 0u; at < misses->count; at += 1u)
    {
        const Placed *const miss = &misses->values[at];
        const double turn = radians(placed_field(miss, angle));
        const double ratio = placed_field(miss, distance) / reach;
        const double reach_out = ((ratio < 1.0) ? ratio : 1.0) * rim;
        char color[64];
        shade(color, EMBED_SIZEOF(color), miss->radius, top_radius);
        {
            mmgr_line_put(&out->line, "<circle cx=\"");
            mmgr_line_fixed(&out->line, (double)(middle_x + (reach_out * arith_sin(turn))), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(&out->line, "\" cy=\"");
            mmgr_line_fixed(&out->line, (double)(middle_y - (reach_out * arith_cos(turn))), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(&out->line, "\" r=\"2\" fill=\"");
            mmgr_line_put(&out->line, color);
            mmgr_line_put(&out->line, "\"/>");
            mmgr_line_ch(&out->line, '\n');
        }
    }
}

/** @brief The box of a panel: left, bottom, right and top. */
typedef struct
{
    int left;   /**< The left. */
    int bottom; /**< The bottom. */
    int right;  /**< The right. */
    int top;    /**< The top. */
} Box;

/**
 * @brief The axes of a panel, with the title and the labels.
 *
 * @param[in,out] out        The figure [BORROWS].
 * @param[in]     panel_left The left of the panel.
 * @param[in]     panel_top  The top of the panel.
 * @param[in]     title      The title [BORROWS].
 * @param[in]     xlabel     The label of x [BORROWS].
 * @param[in]     ylabel     The label of y [BORROWS].
 * @return                   The box.
 */
static Box axes(Figure *out, int panel_left, int panel_top, const char *title, const char *xlabel, const char *ylabel)
{
    const Box box = {panel_left + MARGIN + 10, (panel_top + PANEL) - MARGIN, (panel_left + PANEL) - 10,
                     panel_top + MARGIN};
    {
        mmgr_line_put(&out->line, "<text x=\"");
        mmgr_line_decimal_signed(&out->line, panel_left + 10);
        mmgr_line_put(&out->line, "\" y=\"");
        mmgr_line_decimal_signed(&out->line, panel_top + 18);
        mmgr_line_put(&out->line, "\" font-size=\"13\">");
        mmgr_line_put(&out->line, title);
        mmgr_line_put(&out->line, "</text>");
        mmgr_line_ch(&out->line, '\n');
    }
    {
        mmgr_line_put(&out->line, "<line x1=\"");
        mmgr_line_decimal_signed(&out->line, box.left);
        mmgr_line_put(&out->line, "\" y1=\"");
        mmgr_line_decimal_signed(&out->line, box.bottom);
        mmgr_line_put(&out->line, "\" x2=\"");
        mmgr_line_decimal_signed(&out->line, box.right);
        mmgr_line_put(&out->line, "\" y2=\"");
        mmgr_line_decimal_signed(&out->line, box.bottom);
        mmgr_line_put(&out->line, "\" stroke=\"#000\"/>");
        mmgr_line_ch(&out->line, '\n');
    }
    {
        mmgr_line_put(&out->line, "<line x1=\"");
        mmgr_line_decimal_signed(&out->line, box.left);
        mmgr_line_put(&out->line, "\" y1=\"");
        mmgr_line_decimal_signed(&out->line, box.bottom);
        mmgr_line_put(&out->line, "\" x2=\"");
        mmgr_line_decimal_signed(&out->line, box.left);
        mmgr_line_put(&out->line, "\" y2=\"");
        mmgr_line_decimal_signed(&out->line, box.top);
        mmgr_line_put(&out->line, "\" stroke=\"#000\"/>");
        mmgr_line_ch(&out->line, '\n');
    }
    // The %d of Python cuts a float toward zero, and these halves are positive.
    {
        mmgr_line_put(&out->line, "<text x=\"");
        mmgr_line_decimal_signed(&out->line, (int)((box.left + box.right) / 2.0));
        mmgr_line_put(&out->line, "\" y=\"");
        mmgr_line_decimal_signed(&out->line, box.bottom + 28);
        mmgr_line_put(&out->line, "\" font-size=\"11\" text-anchor=\"middle\">");
        mmgr_line_put(&out->line, xlabel);
        mmgr_line_put(&out->line, "</text>");
        mmgr_line_ch(&out->line, '\n');
    }
    {
        mmgr_line_put(&out->line, "<text x=\"");
        mmgr_line_decimal_signed(&out->line, panel_left + 14);
        mmgr_line_put(&out->line, "\" y=\"");
        mmgr_line_decimal_signed(&out->line, (int)((box.top + box.bottom) / 2.0));
        mmgr_line_put(&out->line, "\" font-size=\"11\" transform=\"rotate(-90 ");
        mmgr_line_decimal_signed(&out->line, panel_left + 14);
        mmgr_line_put(&out->line, " ");
        mmgr_line_decimal_signed(&out->line, (int)((box.top + box.bottom) / 2.0));
        mmgr_line_put(&out->line, ")\" text-anchor=\"middle\">");
        mmgr_line_put(&out->line, ylabel);
        mmgr_line_put(&out->line, "</text>");
        mmgr_line_ch(&out->line, '\n');
    }
    return box;
}

/** @brief The open tag of a figure, with its white ground. */
static void figure_begin(Figure *out, int width, int height)
{
    {
        mmgr_line_put(&out->line, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"");
        mmgr_line_decimal_signed(&out->line, width);
        mmgr_line_put(&out->line, "\" height=\"");
        mmgr_line_decimal_signed(&out->line, height);
        mmgr_line_put(&out->line, "\" font-family=\"sans-serif\">");
        mmgr_line_ch(&out->line, '\n');
    }
    {
        mmgr_line_put(&out->line, "<rect width=\"100%\" height=\"100%\" fill=\"white\"/>");
        mmgr_line_ch(&out->line, '\n');
    }
}

/**
 * @brief The map as an SVG: three polar panels, the turn against the distance from the track, the radii, and the
 *        curves.
 *
 * @param[in]  misses The misses [BORROWS].
 * @param[in]  radii  The radii [BORROWS].
 * @param[in]  folder The folder [BORROWS].
 * @param[out] path   The path of the map [BORROWS]. PATH_BYTES of them.
 */
static void draw(const Placements *misses, const Doubles *radii, const char *folder, char path[PATH_BYTES])
{
    Figure out;
    platform_text_begun(&out, FIGURE_MAX, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    figure_begin(&out, 3 * PANEL, 2 * PANEL);
    const double top_radius = field_ninety_fifth(misses, FIELD_RADIUS);
    polar(&out, 0, 0, misses, FIELD_ANGLE, FIELD_RADII, "from the center, heading at 0, in radii", top_radius);
    polar(&out, PANEL, 0, misses, FIELD_ANGLE, FIELD_UNITS, "the same, in units", top_radius);
    polar(&out, 2 * PANEL, 0, misses, FIELD_RESIDUAL_ANGLE, FIELD_RESIDUAL_RADII,
          "from the steady arc, the spin taken out, in radii", top_radius);
    Box box = axes(&out, 0, PANEL, "the turn before against the distance from the arc",
                   "turn over the last step, radians", "distance from the arc, radii");
    double spin_low = (misses->count > 0u) ? misses->values[0].spin : 0.0;
    double spin_high = spin_low;
    for (embed_word at = 1u; at < misses->count; at += 1u)
    {
        spin_low = (misses->values[at].spin < spin_low) ? misses->values[at].spin : spin_low;
        spin_high = (misses->values[at].spin > spin_high) ? misses->values[at].spin : spin_high;
    }
    double reach = field_ninety_fifth(misses, FIELD_RESIDUAL_RADII);
    reach = (reach != 0.0) ? reach : 1.0;
    for (embed_word at = 0u; at < misses->count; at += 1u)
    {
        const Placed *const miss = &misses->values[at];
        const double span = ((spin_high - spin_low) != 0.0) ? (spin_high - spin_low) : 1.0;
        const double across = box.left + (((double)(box.right - box.left) * (miss->spin - spin_low)) / span);
        const double ratio = miss->residual_radii / reach;
        const double up = box.bottom - ((double)(box.bottom - box.top) * ((ratio < 1.0) ? ratio : 1.0));
        char color[64];
        shade(color, EMBED_SIZEOF(color), miss->radius, top_radius);
        {
            mmgr_line_put(&out.line, "<circle cx=\"");
            mmgr_line_fixed(&out.line, (double)(across), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(&out.line, "\" cy=\"");
            mmgr_line_fixed(&out.line, (double)(up), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(&out.line, "\" r=\"2\" fill=\"");
            mmgr_line_put(&out.line, color);
            mmgr_line_put(&out.line, "\"/>");
            mmgr_line_ch(&out.line, '\n');
        }
    }
    box = axes(&out, PANEL, PANEL, "the ball's radius", "|w|, out to the 99th percentile", "share in each of 40 bins");
    const double limit = sorted_at(radii->values, radii->count, (99u * radii->count) / 100u);
    double shares[3][40];
    static const char *const COLORS[3] = {"#4a7fb5", "#e08a2c", "#3a9a3a"};
    double tallest = 0.0;
    int any_share = 0;
    for (int series = 0; series < 3; series += 1)
    {
        Doubles values = {EMBED_NULL, 0u, 0u};
        if (series == 0)
        {
            values.values = sorted_copy(radii->values, radii->count);
            values.count = radii->count;
        }
        else
        {
            field_values(misses, (series == 1) ? FIELD_RADIUS : FIELD_DIP_RADIUS, &values);
        }
        embed_i64 bins[40] = {0};
        for (embed_word at = 0u; at < values.count; at += 1u)
        {
            if (values.values[at] < limit)
            {
                // The bin of a value below the limit is from 0 to 39.
                bins[(int)((40.0 * values.values[at]) / limit)] += 1;
            }
        }
        for (int bin = 0; bin < 40; bin += 1)
        {
            shares[series][bin] = (double)bins[bin] / (double)values.count;
            tallest = (!any_share || (shares[series][bin] > tallest)) ? shares[series][bin] : tallest;
            any_share = 1;
        }
        platform_cell_released(values.values, platform_place_g_program_owner);
    }
    tallest = (tallest != 0.0) ? tallest : 1.0;
    for (int series = 0; series < 3; series += 1)
    {
        Points points;
        platform_text_begun(&points, POINTS_MAX, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        for (int bin = 0; bin < 40; bin += 1)
        {
            const double from_x = box.left + (((double)(box.right - box.left) * bin) / 40.0);
            const double to_x = box.left + (((double)(box.right - box.left) * (bin + 1)) / 40.0);
            const double up = box.bottom - (((double)(box.bottom - box.top) * shares[series][bin]) / tallest);
            {
                points_spaced(&points);
                mmgr_line_fixed(&points.line, (double)(from_x), 1u, 0u, EMBED_FALSE);
                mmgr_line_put(&points.line, ",");
                mmgr_line_fixed(&points.line, (double)(up), 1u, 0u, EMBED_FALSE);
                mmgr_line_put(&points.line, " ");
                mmgr_line_fixed(&points.line, (double)(to_x), 1u, 0u, EMBED_FALSE);
                mmgr_line_put(&points.line, ",");
                mmgr_line_fixed(&points.line, (double)(up), 1u, 0u, EMBED_FALSE);
            }
        }
        {
            mmgr_line_put(&out.line, "<polyline points=\"");
            mmgr_line_put(&out.line, text_read(&points));
            mmgr_line_put(&out.line, "\" fill=\"none\" stroke=\"");
            mmgr_line_put(&out.line, COLORS[series]);
            mmgr_line_put(&out.line, "\" stroke-width=\"1.6\"/>");
            mmgr_line_ch(&out.line, '\n');
        }
        platform_text_ended(&points);
    }
    static const char *const LEGEND[3] = {"every coarse point", "misses' centers", "misses' dips"};
    for (int at = 0; at < 3; at += 1)
    {
        mmgr_line_put(&out.line, "<text x=\"");
        mmgr_line_decimal_signed(&out.line, box.right - 130);
        mmgr_line_put(&out.line, "\" y=\"");
        mmgr_line_decimal_signed(&out.line, box.top + 14 + (14 * at));
        mmgr_line_put(&out.line, "\" font-size=\"11\" fill=\"");
        mmgr_line_put(&out.line, COLORS[at]);
        mmgr_line_put(&out.line, "\">");
        mmgr_line_put(&out.line, LEGEND[at]);
        mmgr_line_put(&out.line, "</text>");
        mmgr_line_ch(&out.line, '\n');
    }
    const int panel_left = 2 * PANEL;
    const int panel_top = PANEL;
    {
        mmgr_line_put(&out.line, "<text x=\"");
        mmgr_line_decimal_signed(&out.line, panel_left + 10);
        mmgr_line_put(&out.line, "\" y=\"");
        mmgr_line_decimal_signed(&out.line, panel_top + 18);
        mmgr_line_put(&out.line, "\" font-size=\"13\">each miss's curve over and under the center's plane</text>");
        mmgr_line_ch(&out.line, '\n');
    }
    const embed_word displayed = (misses->count < 200u) ? misses->count : 200u;
    double span = 0.0;
    int any = 0;
    double *const heights = (double *)map_memory(platform_cell_taken(
        (displayed + 1u) * EMBED_SIZEOF(double), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word at = 0u; at < displayed; at += 1u)
    {
        const Placed *const miss = &misses->values[at];
        double height = 0.0;
        for (embed_word row = 0u; row < miss->curve_count; row += 1u)
        {
            double size = arith_abs(miss->curve[row][0]);
            size = (arith_abs(miss->curve[row][1]) > size) ? arith_abs(miss->curve[row][1]) : size;
            size = (arith_abs(miss->curve[row][2]) > size) ? arith_abs(miss->curve[row][2]) : size;
            span = (!any || (size > span)) ? size : span;
            any = 1;
            height =
                ((row == 0u) || (arith_abs(miss->curve[row][2]) > height)) ? arith_abs(miss->curve[row][2]) : height;
        }
        heights[at] = height;
    }
    if (!any)
    {
        span = 1.0;
    }
    const double tripled = ninety_fifth(heights, displayed) * 3.0;
    const double bound = (tripled != 0.0) ? tripled : span;
    span = (span < bound) ? span : bound;
    platform_cell_released(heights, platform_place_g_program_owner);
    const double middle_x = panel_left + (PANEL / 2.0);
    const double middle_y = (panel_top + (PANEL / 2.0)) + 20.0;
    const double scale = ((PANEL / 2.0) - MARGIN) / ((span != 0.0) ? span : 1.0);
    const double slant[2] = {arith_cos(radians(30.0)) * 0.5, arith_sin(radians(30.0)) * 0.5};
    const double corners[4][2] = {{-span, -span}, {span, -span}, {span, span}, {-span, span}};
    Points plane;
    platform_text_begun(&plane, POINTS_MAX, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    for (int corner = 0; corner < 4; corner += 1)
    {
        points_spaced(&plane);
        mmgr_line_fixed(&plane.line,
                        (double)(middle_x + (scale * (corners[corner][0] + (slant[0] * corners[corner][1])))), 1u, 0u,
                        EMBED_FALSE);
        mmgr_line_put(&plane.line, ",");
        mmgr_line_fixed(&plane.line, (double)(middle_y - (scale * (slant[1] * corners[corner][1]))), 1u, 0u,
                        EMBED_FALSE);
    }
    {
        mmgr_line_put(&out.line, "<polygon points=\"");
        mmgr_line_put(&out.line, text_read(&plane));
        mmgr_line_put(&out.line, "\" fill=\"#eef\" stroke=\"#99a\"/>");
        mmgr_line_ch(&out.line, '\n');
    }
    platform_text_ended(&plane);
    for (embed_word at = 0u; at < displayed; at += 1u)
    {
        const Placed *const miss = &misses->values[at];
        Points points;
        platform_text_begun(&points, POINTS_MAX, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        for (embed_word row = 0u; row < miss->curve_count; row += 1u)
        {
            points_spaced(&points);
            mmgr_line_fixed(&points.line,
                            (double)(middle_x + (scale * (miss->curve[row][0] + (slant[0] * miss->curve[row][1])))), 1u,
                            0u, EMBED_FALSE);
            mmgr_line_put(&points.line, ",");
            mmgr_line_fixed(&points.line,
                            (double)(middle_y - (scale * (miss->curve[row][2] + (slant[1] * miss->curve[row][1])))), 1u,
                            0u, EMBED_FALSE);
        }
        // The hue is from 0 to 359.
        {
            mmgr_line_put(&out.line, "<polyline points=\"");
            mmgr_line_put(&out.line, text_read(&points));
            mmgr_line_put(&out.line, "\" fill=\"none\" stroke=\"hsl(");
            mmgr_line_decimal_signed(&out.line, (int)((at * 47u) % 360u));
            mmgr_line_put(&out.line, ",60");
            mmgr_line_ch(&out.line, '%');
            mmgr_line_put(&out.line, ",45");
            mmgr_line_ch(&out.line, '%');
            mmgr_line_put(&out.line, ")\" stroke-width=\"0.7\"/>");
            mmgr_line_ch(&out.line, '\n');
        }
        platform_text_ended(&points);
    }
    {
        mmgr_line_put(&out.line, "<text x=\"");
        mmgr_line_decimal_signed(&out.line, panel_left + 10);
        mmgr_line_put(&out.line, "\" y=\"");
        mmgr_line_decimal_signed(&out.line, (panel_top + PANEL) - 12);
        mmgr_line_put(&out.line, "\" font-size=\"11\">along the heading to the right, across it into the page, up away "
                                 "from zero; radii</text>");
        mmgr_line_ch(&out.line, '\n');
    }
    {
        mmgr_line_put(&out.line, "</svg>");
        mmgr_line_ch(&out.line, '\n');
    }
    join_path(path, folder, "miss_map.svg");
    figure_write(&out, path);
    platform_text_ended(&out);
}

/** @brief Makes one folder, where it is absent. */
static void make_one_folder(const char *path)
{
    (void)platform_folder_made(path);
}

/**
 * @brief Makes a folder and the folders above it, where they are absent.
 *
 * @param[in] path The folder [BORROWS].
 */
static void make_folder(const char *path)
{
    char partial[PATH_BYTES];
    {
        VerbaLinea buffer_line = mmgr_line_over(partial, EMBED_SIZEOF(partial));
        mmgr_line_put(&buffer_line, path);
        (void)mmgr_line_finish(&buffer_line);
    }
    // each separator after the first byte, reached from the one before it
    for (embed_word at = 1u + EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &partial[1],
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "/\\");
         partial[at] != '\0'; at += 1u + EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &partial[at + 1u],
                                                    .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "/\\"))
    {
        const char retained = partial[at];
        partial[at] = '\0';
        make_one_folder(partial);
        partial[at] = retained;
    }
    make_one_folder(partial);
}

/**
 * @brief The folder of a run: the one that the arguments name, else one under build/miss_map.
 *
 * @param[out] folder The folder [BORROWS]. PATH_BYTES of them.
 * @param[in]  given  The named folder, or EMBED_NULL [BORROWS].
 * @param[in]  name   The name of the folder under build/miss_map [BORROWS].
 */
void folder_of(char folder[PATH_BYTES], const char *given, const char *name)
{
    if (given != EMBED_NULL)
    {
        VerbaLinea buffer_line = mmgr_line_over(folder, PATH_BYTES);
        mmgr_line_put(&buffer_line, given);
        (void)mmgr_line_finish(&buffer_line);
    }
    else
    {
        VerbaLinea buffer_line = mmgr_line_over(folder, PATH_BYTES);
        mmgr_line_put(&buffer_line, "build/miss_map/");
        mmgr_line_put(&buffer_line, name);
        (void)mmgr_line_finish(&buffer_line);
    }
    make_folder(folder);
}

/**
 * @brief Writes doubles, one a line at six places, to a path.
 *
 * @param[in] values The doubles [BORROWS].
 * @param[in] path   The path [BORROWS].
 */
static void write_column(const Doubles *values, const char *path)
{
    PlatformFile *const handle = platform_file_open(path, "w");
    if (handle == EMBED_NULL)
    {
        zeta_stop("cannot write a column");
    }
    for (embed_word at = 0u; at < values->count; at += 1u)
    {
        mmgr_line_put(platform_file_line(handle), (at > 0u) ? "\n" : "");
        mmgr_line_fixed(platform_file_line(handle), (double)(values->values[at]), 6u, 0u, EMBED_FALSE);
    }
    platform_file_text_put("\n", handle);
    platform_file_close(handle);
}

/** @brief The turn of the heading over the last step at each coarse point past the second, into a gather. */
static void turns_of(const MapPoint *coarse, embed_word count, int size, PlatformArray *turns)
{
    for (embed_word at = 2u; at < count; at += 1u)
    {
        const Complex heading = c_sub(coarse[at].w, coarse[at - 1u].w);
        const Complex last = c_sub(coarse[at - 1u].w, coarse[at - 2u].w);
        if ((c_abs(heading) > 0.0) && (c_abs(last) > 0.0))
        {
            const double turn = c_angle(c_div(heading, last));
            const double value = size ? arith_abs(turn) : turn;
            gathered_put(turns, &value);
        }
    }
}

/**
 * @brief The map of the misses of cells first to last, coarse against fine.
 *
 * @param[in] binary      The device program [BORROWS].
 * @param[in] first       The first cell.
 * @param[in] last        The last cell.
 * @param[in] coarse_bits The bits of the coarse lattice.
 * @param[in] fine_p      The bits of the fine lattice.
 * @param[in] given       The folder, or EMBED_NULL [BORROWS].
 * @return                0 where every host check passes, else 1.
 */
int main_map(const char *binary, embed_i64 first, embed_i64 last, embed_i64 coarse_bits, embed_i64 fine_p,
             const char *given)
{
    char folder[PATH_BYTES];
    folder_of(folder, given, "map");
    TuringConstants constants;
    turing_constants(&constants);
    // The lift is 2 to the difference of two small counts of bits.
    const embed_word lift = (embed_word)1u << (unsigned)(fine_p - coarse_bits);
    PlatformArray misses_gathered;
    PlatformArray radii_gathered;
    PlatformArray spins_gathered;
    gathered_begun(&misses_gathered, EMBED_SIZEOF(Placed));
    gathered_begun(&radii_gathered, EMBED_SIZEOF(double));
    gathered_begun(&spins_gathered, EMBED_SIZEOF(double));
    embed_i64 failed = 0;
    for (embed_i64 nu = first; nu <= last; nu += 1)
    {
        Listing coarse;
        Listing fine;
        failed += run_listed(binary, &constants, nu, coarse_bits, 1, &coarse);
        failed += run_listed(binary, &constants, nu, fine_p, 1, &fine);
        for (embed_word at = 0u; at < coarse.count; at += 1u)
        {
            const double radius = c_abs(coarse.points[at].w);
            gathered_put(&radii_gathered, &radius);
        }
        turns_of(coarse.points, coarse.count, 0, &spins_gathered);
        Misses found;
        misses_of(coarse.points, coarse.count, fine.points, fine.count, lift, &found);
        for (embed_word at = 0u; at < found.count; at += 1u)
        {
            Placed placed;
            place(nu, coarse.points, fine.points, &found.values[at], lift, &placed);
            gathered_put(&misses_gathered, &placed);
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cell ");
            mmgr_line_decimal_signed(output_line, (long long)nu);
            mmgr_line_put(output_line, ": 2^");
            mmgr_line_decimal_signed(output_line, (long long)coarse_bits);
            mmgr_line_put(output_line, " against 2^");
            mmgr_line_decimal_signed(output_line, (long long)fine_p);
            mmgr_line_put(output_line, " points, ");
            mmgr_line_decimal(output_line, (unsigned long long)found.count, 1u);
            mmgr_line_put(output_line, " misses");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(found.values, platform_place_g_program_owner);
        platform_cell_released(coarse.points, platform_place_g_program_owner);
        platform_cell_released(fine.points, platform_place_g_program_owner);
    }
    // The gathers are whole, and each gives its count. Each list lasts for this call alone: the temporary tier
    Placements misses;
    Doubles radii;
    Doubles spins;
    placements_gathered(&misses_gathered, &misses, PLATFORM_TIER_TEMPORARY);
    doubles_gathered(&radii_gathered, &radii, PLATFORM_TIER_TEMPORARY);
    doubles_gathered(&spins_gathered, &spins, PLATFORM_TIER_TEMPORARY);
    summary(&misses, &radii);
    char path[PATH_BYTES];
    if ((misses.count > 0u) && (spins.count > 0u))
    {
        double *const ordered = sorted_copy(spins.values, spins.count);
        const double top = ordered[(9u * spins.count) / 10u];
        Doubles miss_spins = {EMBED_NULL, 0u, 0u};
        field_values(&misses, FIELD_SPIN, &miss_spins);
        embed_word in_top = 0u;
        for (embed_word at = 0u; at < misses.count; at += 1u)
        {
            in_top += (misses.values[at].spin >= top) ? 1u : 0u;
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the turn over a step: median ");
            mmgr_line_fixed(output_line, (double)(ordered[spins.count / 2u]), 3u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, " radians at every coarse point, ");
            mmgr_line_fixed(output_line, (double)(sorted_at(miss_spins.values, miss_spins.count, misses.count / 2u)),
                            3u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, " at the misses' centers; misses in the largest tenth of turns: ");
            mmgr_line_fixed(output_line, (double)((100.0 * (double)in_top) / (double)misses.count), 1u, 0u,
                            EMBED_FALSE);
            mmgr_line_ch(output_line, '%');
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(miss_spins.values, platform_place_g_program_owner);
        const double sixth = PI_DOUBLE / 3.0;
        embed_word steps_past = 0u;
        for (embed_word at = 0u; at < spins.count; at += 1u)
        {
            steps_past += (arith_abs(spins.values[at]) > sixth) ? 1u : 0u;
        }
        embed_word seen_past = 0u;
        embed_word true_past = 0u;
        for (embed_word at = 0u; at < misses.count; at += 1u)
        {
            seen_past += (arith_abs(misses.values[at].seen_turn) > sixth) ? 1u : 0u;
            true_past += (arith_abs(misses.values[at].true_turn) > sixth) ? 1u : 0u;
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  turns past a sixth of a turn: ");
            mmgr_line_fixed(output_line, (double)((100.0 * (double)steps_past) / (double)spins.count), 1u, 0u,
                            EMBED_FALSE);
            mmgr_line_ch(output_line, '%');
            mmgr_line_put(output_line, " of every coarse step's; at the misses, ");
            mmgr_line_fixed(output_line, (double)((100.0 * (double)seen_past) / (double)misses.count), 1u, 0u,
                            EMBED_FALSE);
            mmgr_line_ch(output_line, '%');
            mmgr_line_put(output_line, " of the steps' as the coarse chords see them and ");
            mmgr_line_fixed(output_line, (double)((100.0 * (double)true_past) / (double)misses.count), 1u, 0u,
                            EMBED_FALSE);
            mmgr_line_ch(output_line, '%');
            mmgr_line_put(output_line, " of the tip's own");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        double *const own = (double *)map_memory(platform_cell_taken(
            (misses.count + 1u) * EMBED_SIZEOF(double), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        for (embed_word at = 0u; at < misses.count; at += 1u)
        {
            own[at] = arith_abs(misses.values[at].true_turn);
        }
        {
            // the sort of MMgr, a merge through a temporary cell of every element
            void *const sort_scratch = platform_cell_taken((unsigned long long)(misses.count) * (EMBED_SIZEOF(double)),
                                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            if (sort_scratch == EMBED_NULL)
            {
                platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
                platform_process_ended(1);
            }
            (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = own, .bytes = EMBED_SIZEOF(double), .scratch = sort_scratch,
                             .count = misses.count, .order = double_order);
            platform_cell_released(sort_scratch, platform_place_g_program_owner);
        }
        const embed_word tenth = misses.count / 10u;
        const embed_word stride = (tenth > 1u) ? tenth : 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the tip's own turn across a miss's step: deciles [");
            platform_line_out_ended();
        }
        for (embed_word at = tenth; at < misses.count; at += stride)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, (at > tenth) ? ", " : "");
            mmgr_line_put(output_line, "'");
            mmgr_line_fixed(output_line, (double)(degrees(own[at])), 0u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, "'");
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "] degrees");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(own, platform_place_g_program_owner);
        platform_cell_released(ordered, platform_place_g_program_owner);
        join_path(path, folder, "spins.tsv");
        write_column(&spins, path);
    }
    join_path(path, folder, "misses.tsv");
    write_misses(&misses, path);
    char radii_path[PATH_BYTES];
    join_path(radii_path, folder, "radii.tsv");
    write_column(&radii, radii_path);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the misses: ");
        mmgr_line_put(output_line, path);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    char map_path[PATH_BYTES];
    draw(&misses, &radii, folder, map_path);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the map: ");
        mmgr_line_put(output_line, map_path);
        mmgr_line_put(output_line, "; ");
        mmgr_line_decimal_signed(output_line, (long long)failed);
        mmgr_line_put(output_line, " host checks failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    placements_free(&misses);
    platform_cell_released(radii.values, platform_place_g_program_owner);
    platform_cell_released(spins.values, platform_place_g_program_owner);
    return (failed == 0) ? 0 : 1;
}

/* ---------------------------------------------------------------- the heights an e-fold apart */

/** @brief The fields of one height. */
typedef struct
{
    Placements misses; /**< The misses. */
    Doubles radii;     /**< The radius of every coarse point. */
    Doubles turns;     /**< The size of the turn at every coarse point. */
    double rate;       /**< The mean rate kept. */
    embed_i64 zeros;   /**< The zeros of the fine lattices. */
    embed_i64 failed;  /**< The failed host checks. */
    embed_i64 nu;      /**< The first cell. */
    double time;       /**< t at the first cell. */
    double harmonic;   /**< The mean of the sum of 1/n to nu over the cells. */
} Fold;

/**
 * @brief Cells nu to nu + count - 1, each on a fine lattice, its coarse lattice every k-th fine point.
 *
 * @param[in]  binary    The device program [BORROWS].
 * @param[in]  constants The constants [BORROWS].
 * @param[in]  nu        The first cell.
 * @param[in]  count     The cells.
 * @param[in]  rate      The points a zero.
 * @param[out] fold      The fields [BORROWS].
 * @note The code chooses k for rate points a zero.
 */
static void fold_cells(const char *binary, const TuringConstants *constants, embed_i64 nu, embed_i64 count, double rate,
                       Fold *fold)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = fold, .bytes = EMBED_SIZEOF(*fold), .val = 0);
    PlatformArray misses_gathered;
    PlatformArray radii_gathered;
    PlatformArray turns_gathered;
    gathered_begun(&misses_gathered, EMBED_SIZEOF(Placed));
    gathered_begun(&radii_gathered, EMBED_SIZEOF(double));
    gathered_begun(&turns_gathered, EMBED_SIZEOF(double));
    Sum rates = {0.0, 0.0};
    for (embed_i64 at = nu; at < (nu + count); at += 1)
    {
        const double rise = turing_rises(at);
        const embed_i64 fine_p = fine_bits(rate, rise);
        const embed_i64 step = coarse_step(fine_p, rate, rise);
        Listing fine;
        fold->failed += run_listed(binary, constants, at, fine_p, 1, &fine);
        // The step is a small positive count.
        const embed_word lift = (embed_word)step;
        const embed_word coarse_count = (fine.count + lift - 1u) / lift;
        MapPoint *const coarse = (MapPoint *)map_memory(platform_cell_taken(
            (coarse_count + 1u) * EMBED_SIZEOF(MapPoint), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        for (embed_word point = 0u; point < coarse_count; point += 1u)
        {
            coarse[point] = fine.points[point * lift];
        }
        // The count of zeros fits a machine integer.
        fold->zeros += (embed_i64)zero_count(fine.points, fine.count);
        // The bits of a lattice are a small count.
        sum_add(&rates, arith_ldexp(1.0, (int)fine_p) / ((double)step * rise));
        for (embed_word point = 0u; point < coarse_count; point += 1u)
        {
            const double radius = c_abs(coarse[point].w);
            gathered_put(&radii_gathered, &radius);
        }
        turns_of(coarse, coarse_count, 1, &turns_gathered);
        Misses found;
        misses_of(coarse, coarse_count, fine.points, fine.count, lift, &found);
        for (embed_word miss = 0u; miss < found.count; miss += 1u)
        {
            Placed placed;
            place(at, coarse, fine.points, &found.values[miss], lift, &placed);
            gathered_put(&misses_gathered, &placed);
        }
        platform_cell_released(found.values, platform_place_g_program_owner);
        platform_cell_released(coarse, platform_place_g_program_owner);
        platform_cell_released(fine.points, platform_place_g_program_owner);
    }
    // The gathers are whole, and each gives its count. The fields last past this call until the caller gives them
    // back. No call below the caller holds that life: the persistent tier
    placements_gathered(&misses_gathered, &fold->misses, PLATFORM_TIER_PERSISTENT);
    doubles_gathered(&radii_gathered, &fold->radii, PLATFORM_TIER_PERSISTENT);
    doubles_gathered(&turns_gathered, &fold->turns, PLATFORM_TIER_PERSISTENT);
    Sum harmonic = {0.0, 0.0};
    for (embed_i64 at = nu; at < (nu + count); at += 1)
    {
        Sum inner = {0.0, 0.0};
        for (embed_i64 term = 1; term <= at; term += 1)
        {
            sum_add(&inner, 1.0 / (double)term);
        }
        sum_add(&harmonic, sum_value(&inner));
    }
    fold->harmonic = sum_value(&harmonic) / (double)count;
    fold->rate = sum_value(&rates) / (double)count;
    fold->nu = nu;
    fold->time = (TWO_PI * (double)nu) * (double)nu;
}

/** @brief The rows of one height, each a label and its text. */
#define FOLD_ROWS 24

/** @brief The labels of the rows of a height. */
static const char *const FOLD_LABELS[FOLD_ROWS] = {"t at the first cell",
                                                   "points a zero, coarse",
                                                   "misses a thousand zeros",
                                                   "median radius, every point",
                                                   "inertia, the mean of |w|^2",
                                                   "its law, the sum of 1/n to nu",
                                                   "misses' radius over the median",
                                                   "misses in the smallest tenth of radii",
                                                   "median turn a step, every point",
                                                   "misses' turn over the median",
                                                   "misses in the largest tenth of turns",
                                                   "bearing from the heading, median",
                                                   "distance from the arc, steps, median",
                                                   "distance from the arc, steps, tenth",
                                                   "distance from the arc, steps, ninetieth",
                                                   "pull from the arc: length, bearing",
                                                   "bearing's spread from the arc, 1 - pull",
                                                   "the pickle's width, cross-track RMS steps",
                                                   "the pickle's aspect, cross over along",
                                                   "under us, within a step of the arc",
                                                   "past a step: radius, turn over the median",
                                                   "past a step: dip radius over the median",
                                                   "past a step over the core's ninetieth",
                                                   "misses"};

/**
 * @brief The fields of one height in its own units.
 *
 * @param[in]  fold The height [BORROWS].
 * @param[out] rows The text of each row [BORROWS].
 * @note The scatter about the steady arc is in the own frame of the walker. A miss within one step of the arc is under
 *       us. The run reads a miss past it as a curl of the field at a scale beyond the reach of the walk.
 * @note The pickle splits the distance of each miss from the arc into the part along the track and the part across it.
 *       The width is the RMS across it.
 */
static void fold_row(const Fold *fold, char rows[FOLD_ROWS][64])
{
    const Placements *const misses = &fold->misses;
    const embed_word count = misses->count;
    const double denominator = (double)((count > 0u) ? count : 1u);
    const double r_mid = median_of(fold->radii.values, fold->radii.count);
    const double t_mid = median_of(fold->turns.values, fold->turns.count);
    const double r_tenth = sorted_at(fold->radii.values, fold->radii.count, fold->radii.count / 10u);
    const double t_tenth = sorted_at(fold->turns.values, fold->turns.count, (9u * fold->turns.count) / 10u);
    Sum pull_re = {0.0, 0.0};
    Sum pull_im = {0.0, 0.0};
    Doubles scatter = {EMBED_NULL, 0u, 0u};
    Doubles near_steps = {EMBED_NULL, 0u, 0u};
    Doubles far_steps = {EMBED_NULL, 0u, 0u};
    Doubles far_radius = {EMBED_NULL, 0u, 0u};
    Doubles far_spin = {EMBED_NULL, 0u, 0u};
    Doubles far_dip = {EMBED_NULL, 0u, 0u};
    // Each list takes one value a miss at most, and so the count of the misses bounds it. Each lasts for this call
    // alone: the temporary tier
    doubles_taken(&scatter, count, PLATFORM_TIER_TEMPORARY);
    doubles_taken(&near_steps, count, PLATFORM_TIER_TEMPORARY);
    doubles_taken(&far_steps, count, PLATFORM_TIER_TEMPORARY);
    doubles_taken(&far_radius, count, PLATFORM_TIER_TEMPORARY);
    doubles_taken(&far_spin, count, PLATFORM_TIER_TEMPORARY);
    doubles_taken(&far_dip, count, PLATFORM_TIER_TEMPORARY);
    Sum cross_square = {0.0, 0.0};
    Sum along_square = {0.0, 0.0};
    embed_word small_radius = 0u;
    embed_word large_turn = 0u;
    for (embed_word at = 0u; at < count; at += 1u)
    {
        const Placed *const miss = &misses->values[at];
        const double angle = radians(miss->residual_angle);
        sum_add(&pull_re, arith_cos(angle));
        sum_add(&pull_im, arith_sin(angle));
        doubles_push(&scatter, miss->residual_steps);
        if (miss->residual_steps <= 1.0)
        {
            doubles_push(&near_steps, miss->residual_steps);
        }
        else
        {
            doubles_push(&far_steps, miss->residual_steps);
            doubles_push(&far_radius, miss->radius);
            doubles_push(&far_spin, arith_abs(miss->spin));
            doubles_push(&far_dip, miss->dip_radius);
        }
        const double along = miss->residual_steps * arith_cos(angle);
        const double cross = miss->residual_steps * arith_sin(angle);
        sum_add(&along_square, along * along);
        sum_add(&cross_square, cross * cross);
        small_radius += (miss->radius <= r_tenth) ? 1u : 0u;
        large_turn += (arith_abs(miss->spin) >= t_tenth) ? 1u : 0u;
    }
    const Complex pull = c_over(cx(sum_value(&pull_re), sum_value(&pull_im)), denominator);
    doubles_sort(&scatter);
    const double cross_rms = arith_root(sum_value(&cross_square) / denominator);
    const double along_rms = arith_root(sum_value(&along_square) / denominator);
    Sum inertia = {0.0, 0.0};
    for (embed_word at = 0u; at < fold->radii.count; at += 1u)
    {
        sum_add(&inertia, fold->radii.values[at] * fold->radii.values[at]);
    }
    const double radii_count = (double)((fold->radii.count > 0u) ? fold->radii.count : 1u);
    // The zeros are a count, exact as a double.
    const double zeros = (double)((fold->zeros > 0) ? fold->zeros : 1);
    {
        VerbaLinea buffer_line = mmgr_line_over(rows[0], 64u);
        mmgr_line_general(&buffer_line, (double)(fold->time), 4u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(rows[1], 64u);
        mmgr_line_fixed(&buffer_line, (double)(fold->rate), 3u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(rows[2], 64u);
        mmgr_line_fixed(&buffer_line, (double)(((1000.0 * 2.0) * (double)count) / zeros), 3u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(rows[3], 64u);
        mmgr_line_fixed(&buffer_line, (double)(r_mid), 4u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(rows[4], 64u);
        mmgr_line_fixed(&buffer_line, (double)(sum_value(&inertia) / radii_count), 4u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(rows[5], 64u);
        mmgr_line_fixed(&buffer_line, (double)(fold->harmonic), 4u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(rows[6], 64u);
        mmgr_line_fixed(&buffer_line, (double)(field_median(misses, FIELD_RADIUS) / r_mid), 3u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(rows[7], 64u);
        mmgr_line_fixed(&buffer_line, (double)((100.0 * (double)small_radius) / denominator), 1u, 0u, EMBED_FALSE);
        mmgr_line_ch(&buffer_line, '%');
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(rows[8], 64u);
        mmgr_line_fixed(&buffer_line, (double)(t_mid), 3u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(rows[9], 64u);
        mmgr_line_fixed(&buffer_line, (double)(field_median(misses, FIELD_SPIN_SIZE) / t_mid), 3u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(rows[10], 64u);
        mmgr_line_fixed(&buffer_line, (double)((100.0 * (double)large_turn) / denominator), 1u, 0u, EMBED_FALSE);
        mmgr_line_ch(&buffer_line, '%');
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(rows[11], 64u);
        mmgr_line_fixed(&buffer_line, (double)(field_median(misses, FIELD_ANGLE)), 1u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(rows[12], 64u);
        mmgr_line_fixed(&buffer_line, (double)(field_median(misses, FIELD_RESIDUAL_STEPS)), 3u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&buffer_line);
    }
    if (scatter.count > 0u)
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(rows[13], 64u);
            mmgr_line_fixed(&buffer_line, (double)(scatter.values[scatter.count / 10u]), 3u, 0u, EMBED_FALSE);
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(rows[14], 64u);
            mmgr_line_fixed(&buffer_line, (double)(scatter.values[(9u * scatter.count) / 10u]), 3u, 0u, EMBED_FALSE);
            (void)mmgr_line_finish(&buffer_line);
        }
    }
    else
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(rows[13], 64u);
            mmgr_line_put(&buffer_line, "-");
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(rows[14], 64u);
            mmgr_line_put(&buffer_line, "-");
            (void)mmgr_line_finish(&buffer_line);
        }
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(rows[15], 64u);
        mmgr_line_fixed(&buffer_line, (double)(c_abs(pull)), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(&buffer_line, " at ");
        mmgr_line_fixed(&buffer_line, (double)(py_mod(degrees(c_angle(pull)), 360.0)), 0u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(rows[16], 64u);
        mmgr_line_fixed(&buffer_line, (double)(1.0 - c_abs(pull)), 3u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(rows[17], 64u);
        mmgr_line_fixed(&buffer_line, (double)(cross_rms), 3u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&buffer_line);
    }
    if (along_rms != 0.0)
    {
        VerbaLinea buffer_line = mmgr_line_over(rows[18], 64u);
        mmgr_line_fixed(&buffer_line, (double)(cross_rms / along_rms), 3u, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&buffer_line);
    }
    else
    {
        VerbaLinea buffer_line = mmgr_line_over(rows[18], 64u);
        mmgr_line_put(&buffer_line, "-");
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(rows[19], 64u);
        mmgr_line_fixed(&buffer_line, (double)((100.0 * (double)near_steps.count) / denominator), 3u, 0u, EMBED_FALSE);
        mmgr_line_ch(&buffer_line, '%');
        (void)mmgr_line_finish(&buffer_line);
    }
    if (far_steps.count > 0u)
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(rows[20], 64u);
            mmgr_line_fixed(&buffer_line, (double)(median_of(far_radius.values, far_radius.count) / r_mid), 3u, 0u,
                            EMBED_FALSE);
            mmgr_line_put(&buffer_line, ", ");
            mmgr_line_fixed(&buffer_line, (double)(median_of(far_spin.values, far_spin.count) / t_mid), 3u, 0u,
                            EMBED_FALSE);
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(rows[21], 64u);
            mmgr_line_fixed(&buffer_line, (double)(median_of(far_dip.values, far_dip.count) / r_mid), 3u, 0u,
                            EMBED_FALSE);
            (void)mmgr_line_finish(&buffer_line);
        }
    }
    else
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(rows[20], 64u);
            mmgr_line_put(&buffer_line, "-");
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(rows[21], 64u);
            mmgr_line_put(&buffer_line, "-");
            (void)mmgr_line_finish(&buffer_line);
        }
    }
    if ((far_steps.count > 0u) && (near_steps.count > 0u))
    {
        double core = sorted_at(near_steps.values, near_steps.count, (9u * near_steps.count) / 10u);
        core = (core != 0.0) ? core : 1.0;
        {
            VerbaLinea buffer_line = mmgr_line_over(rows[22], 64u);
            mmgr_line_fixed(&buffer_line, (double)(median_of(far_steps.values, far_steps.count) / core), 2u, 0u,
                            EMBED_FALSE);
            (void)mmgr_line_finish(&buffer_line);
        }
    }
    else
    {
        VerbaLinea buffer_line = mmgr_line_over(rows[22], 64u);
        mmgr_line_put(&buffer_line, "-");
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(rows[23], 64u);
        mmgr_line_decimal(&buffer_line, (unsigned long long)count, 1u);
        (void)mmgr_line_finish(&buffer_line);
    }
    platform_cell_released(scatter.values, platform_place_g_program_owner);
    platform_cell_released(near_steps.values, platform_place_g_program_owner);
    platform_cell_released(far_steps.values, platform_place_g_program_owner);
    platform_cell_released(far_radius.values, platform_place_g_program_owner);
    platform_cell_released(far_spin.values, platform_place_g_program_owner);
    platform_cell_released(far_dip.values, platform_place_g_program_owner);
}

/**
 * @brief The heights side by side: the pull from the arc in steps, the radius over its median, and the turn over its
 *        median.
 *
 * @param[in]  folds  The heights [BORROWS].
 * @param[in]  count  How many.
 * @param[in]  folder The folder [BORROWS].
 * @param[out] path   The path of the figure [BORROWS]. PATH_BYTES of them.
 * @note Every point has a dashed line, the misses a solid one, and each height one color.
 */
static void draw_folds(const Fold *folds, embed_word count, const char *folder, char path[PATH_BYTES])
{
    static const char *const COLORS[5] = {"#4a7fb5", "#e08a2c", "#3a9a3a", "#a03ab0", "#b03a3a"};
    const embed_word shown = (count < 5u) ? count : 5u;
    const int width = 3 * PANEL;
    Figure out;
    platform_text_begun(&out, FIGURE_MAX, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    figure_begin(&out, width, PANEL);
    const double middle_x = PANEL / 2.0;
    const double middle_y = (PANEL / 2.0) + 10.0;
    const double rim = (PANEL / 2.0) - MARGIN;
    Doubles every_steps = {EMBED_NULL, 0u, 0u};
    embed_word every_count = 0u;
    for (embed_word fold = 0u; fold < count; fold += 1u)
    {
        every_count += folds[fold].misses.count;
    }
    // The list holds the misses of every fold, counted above. It lasts for this call alone: the temporary tier
    doubles_taken(&every_steps, every_count, PLATFORM_TIER_TEMPORARY);
    for (embed_word fold = 0u; fold < count; fold += 1u)
    {
        for (embed_word at = 0u; at < folds[fold].misses.count; at += 1u)
        {
            doubles_push(&every_steps, folds[fold].misses.values[at].residual_steps);
        }
    }
    double reach = ninety_fifth(every_steps.values, every_steps.count);
    reach = (reach != 0.0) ? reach : 1.0;
    platform_cell_released(every_steps.values, platform_place_g_program_owner);
    {
        mmgr_line_put(
            &out.line,
            "<text x=\"10\" y=\"18\" font-size=\"13\">from the steady arc, heading at 0, in steps; out to the 95th "
            "percentile</text>");
        mmgr_line_ch(&out.line, '\n');
    }
    for (int ring = 1; ring <= 4; ring += 1)
    {
        {
            mmgr_line_put(&out.line, "<circle cx=\"");
            mmgr_line_fixed(&out.line, (double)(middle_x), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(&out.line, "\" cy=\"");
            mmgr_line_fixed(&out.line, (double)(middle_y), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(&out.line, "\" r=\"");
            mmgr_line_fixed(&out.line, (double)((rim * ring) / 4.0), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(&out.line, "\" fill=\"none\" stroke=\"#ccc\"/>");
            mmgr_line_ch(&out.line, '\n');
        }
        {
            mmgr_line_put(&out.line, "<text x=\"");
            mmgr_line_fixed(&out.line, (double)(middle_x + 3.0), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(&out.line, "\" y=\"");
            mmgr_line_fixed(&out.line, (double)((middle_y - ((rim * ring) / 4.0)) - 2.0), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(&out.line, "\" font-size=\"10\" fill=\"#666\">");
            mmgr_line_general(&out.line, (double)((reach * ring) / 4.0), 3u, 0u, EMBED_FALSE);
            mmgr_line_put(&out.line, "</text>");
            mmgr_line_ch(&out.line, '\n');
        }
    }
    for (int spoke = 0; spoke < 360; spoke += 45)
    {
        const double turn = radians((double)spoke);
        {
            mmgr_line_put(&out.line, "<text x=\"");
            mmgr_line_fixed(&out.line, (double)(middle_x + ((rim + 14.0) * arith_sin(turn))), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(&out.line, "\" y=\"");
            mmgr_line_fixed(&out.line, (double)((middle_y - ((rim + 14.0) * arith_cos(turn))) + 4.0), 1u, 0u,
                            EMBED_FALSE);
            mmgr_line_put(&out.line, "\" font-size=\"10\" text-anchor=\"middle\">");
            mmgr_line_decimal_signed(&out.line, spoke);
            mmgr_line_put(&out.line, "</text>");
            mmgr_line_ch(&out.line, '\n');
        }
    }
    for (embed_word fold = 0u; fold < shown; fold += 1u)
    {
        for (embed_word at = 0u; at < folds[fold].misses.count; at += 1u)
        {
            const Placed *const miss = &folds[fold].misses.values[at];
            const double turn = radians(miss->residual_angle);
            const double ratio = miss->residual_steps / reach;
            const double reach_out = ((ratio < 1.0) ? ratio : 1.0) * rim;
            {
                mmgr_line_put(&out.line, "<circle cx=\"");
                mmgr_line_fixed(&out.line, (double)(middle_x + (reach_out * arith_sin(turn))), 1u, 0u, EMBED_FALSE);
                mmgr_line_put(&out.line, "\" cy=\"");
                mmgr_line_fixed(&out.line, (double)(middle_y - (reach_out * arith_cos(turn))), 1u, 0u, EMBED_FALSE);
                mmgr_line_put(&out.line, "\" r=\"1.6\" fill=\"");
                mmgr_line_put(&out.line, COLORS[fold]);
                mmgr_line_put(&out.line, "\" fill-opacity=\"0.6\"/>");
                mmgr_line_ch(&out.line, '\n');
            }
        }
    }
    static const char *const TITLES[2] = {"the radius over its median", "the turn a step over its median"};
    for (int panel = 0; panel < 2; panel += 1)
    {
        const Box box = axes(&out, (panel + 1) * PANEL, 0, TITLES[panel], "in the height's own units, to 4", "share");
        const embed_word curve_count = 2u * shown;
        double (*const curves)[40] = (double (*)[40])map_memory(platform_cell_taken(
            (curve_count + 1u) * EMBED_SIZEOF(double[40]), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        double tallest = 0.0;
        int any = 0;
        for (embed_word fold = 0u; fold < shown; fold += 1u)
        {
            const Doubles *const every = (panel == 0) ? &folds[fold].radii : &folds[fold].turns;
            double middle = median_of(every->values, every->count);
            middle = (middle != 0.0) ? middle : 1.0;
            Doubles ours = {EMBED_NULL, 0u, 0u};
            field_values(&folds[fold].misses, (panel == 0) ? FIELD_RADIUS : FIELD_SPIN_SIZE, &ours);
            for (int series = 0; series < 2; series += 1)
            {
                const Doubles *const values = (series == 0) ? every : &ours;
                embed_i64 bins[40] = {0};
                for (embed_word at = 0u; at < values->count; at += 1u)
                {
                    const double scaled = values->values[at] / middle;
                    if (scaled < 4.0)
                    {
                        // The bin of a value below 4 is from 0 to 39.
                        bins[(int)(10.0 * scaled)] += 1;
                    }
                }
                double *const shares = curves[(2u * fold) + (embed_word)series];
                const double total = (double)((values->count > 0u) ? values->count : 1u);
                for (int bin = 0; bin < 40; bin += 1)
                {
                    shares[bin] = (double)bins[bin] / total;
                    tallest = (!any || (shares[bin] > tallest)) ? shares[bin] : tallest;
                    any = 1;
                }
            }
            platform_cell_released(ours.values, platform_place_g_program_owner);
        }
        tallest = (tallest != 0.0) ? tallest : 1.0;
        for (embed_word curve = 0u; curve < curve_count; curve += 1u)
        {
            Points points;
            platform_text_begun(&points, POINTS_MAX, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            for (int bin = 0; bin < 40; bin += 1)
            {
                points_spaced(&points);
                mmgr_line_fixed(&points.line,
                                (double)(box.left + (((double)(box.right - box.left) * (bin + 0.5)) / 40.0)), 1u, 0u,
                                EMBED_FALSE);
                mmgr_line_put(&points.line, ",");
                mmgr_line_fixed(
                    &points.line,
                    (double)(box.bottom - (((double)(box.bottom - box.top) * curves[curve][bin]) / tallest)), 1u, 0u,
                    EMBED_FALSE);
            }
            const int dashed = (curve % 2u) == 0u;
            {
                mmgr_line_put(&out.line, "<polyline points=\"");
                mmgr_line_put(&out.line, text_read(&points));
                mmgr_line_put(&out.line, "\" fill=\"none\" stroke=\"");
                mmgr_line_put(&out.line, COLORS[curve / 2u]);
                mmgr_line_put(&out.line, "\" stroke-width=\"1.4\"");
                mmgr_line_put(&out.line, dashed ? " stroke-dasharray=\"4,3\"" : "");
                mmgr_line_put(&out.line, "/>");
                mmgr_line_ch(&out.line, '\n');
            }
            platform_text_ended(&points);
        }
        platform_cell_released(curves, platform_place_g_program_owner);
    }
    for (embed_word fold = 0u; fold < shown; fold += 1u)
    {
        // The place of a legend line is a small count.
        {
            mmgr_line_put(&out.line, "<text x=\"");
            mmgr_line_decimal_signed(&out.line, width - 120);
            mmgr_line_put(&out.line, "\" y=\"");
            mmgr_line_decimal_signed(&out.line, 40 + (14 * (int)fold));
            mmgr_line_put(&out.line, "\" font-size=\"11\" fill=\"");
            mmgr_line_put(&out.line, COLORS[fold]);
            mmgr_line_put(&out.line, "\">t from ");
            mmgr_line_general(&out.line, (double)(folds[fold].time), 3u, 0u, EMBED_FALSE);
            mmgr_line_put(&out.line, "</text>");
            mmgr_line_ch(&out.line, '\n');
        }
    }
    {
        mmgr_line_put(&out.line, "</svg>");
        mmgr_line_ch(&out.line, '\n');
    }
    join_path(path, folder, "folds.svg");
    figure_write(&out, path);
    platform_text_ended(&out);
}

/**
 * @brief Cells from base, then sqrt(e) times it, e times it and on: heights an e-fold apart in t.
 *
 * @param[in] binary The device program [BORROWS].
 * @param[in] base   The first cell.
 * @param[in] count  The cells of each height.
 * @param[in] folds  The heights.
 * @param[in] rate   The points a zero of every coarse lattice.
 * @param[in] given  The folder, or EMBED_NULL [BORROWS].
 * @return           0 where every host check passes, else 1.
 */
int main_folds(const char *binary, embed_i64 base, embed_i64 count, embed_i64 folds, double rate, const char *given)
{
    char folder[PATH_BYTES];
    folder_of(folder, given, "folds");
    TuringConstants constants;
    turing_constants(&constants);
    // The count of heights is small and positive.
    const embed_word height_count = (embed_word)folds;
    Fold *const found = (Fold *)map_memory(platform_cell_cleared(
        height_count + 1u, EMBED_SIZEOF(Fold), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_i64 failed = 0;
    for (embed_word height = 0u; height < height_count; height += 1u)
    {
        const embed_i64 nu = py_round((double)base * arith_exp((double)height / 2.0));
        fold_cells(binary, &constants, nu, count, rate, &found[height]);
        char name[64];
        {
            VerbaLinea buffer_line = mmgr_line_over(name, EMBED_SIZEOF(name));
            mmgr_line_put(&buffer_line, "misses_");
            mmgr_line_decimal_signed(&buffer_line, (long long)nu);
            mmgr_line_put(&buffer_line, ".tsv");
            (void)mmgr_line_finish(&buffer_line);
        }
        char path[PATH_BYTES];
        join_path(path, folder, name);
        write_misses(&found[height].misses, path);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cells ");
            mmgr_line_decimal_signed(output_line, (long long)nu);
            mmgr_line_put(output_line, " to ");
            mmgr_line_decimal_signed(output_line, (long long)(nu + count - 1));
            mmgr_line_put(output_line, ", t from ");
            mmgr_line_general(output_line, (double)(found[height].time), 4u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, ": ");
            mmgr_line_decimal(output_line, (unsigned long long)found[height].misses.count, 1u);
            mmgr_line_put(output_line, " misses, ");
            mmgr_line_decimal_signed(output_line, (long long)found[height].failed);
            mmgr_line_put(output_line, " host checks failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += found[height].failed;
    }
    char (*const rows)[FOLD_ROWS][64] = (char (*)[FOLD_ROWS][64])map_memory(platform_cell_taken(
        (height_count + 1u) * EMBED_SIZEOF(*rows), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word height = 0u; height < height_count; height += 1u)
    {
        fold_row(&found[height], rows[height]);
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "", 40u);
        mmgr_line_put(output_line, " ");
        platform_line_out_ended();
    }
    for (embed_word height = 0u; height < height_count; height += 1u)
    {
        char label[32];
        {
            VerbaLinea buffer_line = mmgr_line_over(label, EMBED_SIZEOF(label));
            mmgr_line_put(&buffer_line, "e^");
            mmgr_line_decimal(&buffer_line, (unsigned long long)height, 1u);
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put_right(output_line, label, 18u);
            platform_line_out_ended();
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (int row = 0; row < FOLD_ROWS; row += 1)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, FOLD_LABELS[row], 40u);
            mmgr_line_put(output_line, " ");
            platform_line_out_ended();
        }
        for (embed_word height = 0u; height < height_count; height += 1u)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put_right(output_line, rows[height][row], 18u);
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    char path[PATH_BYTES];
    draw_folds(found, height_count, folder, path);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the heights: ");
        mmgr_line_put(output_line, path);
        mmgr_line_put(output_line, "; ");
        mmgr_line_decimal_signed(output_line, (long long)failed);
        mmgr_line_put(output_line, " host checks failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (embed_word height = 0u; height < height_count; height += 1u)
    {
        placements_free(&found[height].misses);
        platform_cell_released(found[height].radii.values, platform_place_g_program_owner);
        platform_cell_released(found[height].turns.values, platform_place_g_program_owner);
    }
    platform_cell_released(rows, platform_place_g_program_owner);
    platform_cell_released(found, platform_place_g_program_owner);
    return (failed == 0) ? 0 : 1;
}
