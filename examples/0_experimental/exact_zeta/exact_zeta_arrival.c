// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: EXP-x-024
/**
 * @file exact_zeta_arrival.c
 * @brief What each wave lands in where it joins the main sum, read at the boundaries t = 2pi n^2 by the device.
 *
 * @note Run build_exact_zeta.sh arrival [n0 ...], beside this file. Run build_exact_zeta.sh arrival stretch <n0>
 *       <windows> for a stretch of windows.
 * @note This reads no corpus. It sits in 0_experimental, and is an entry in the workbook of analytic number theory,
 *       on its rail: it claims nothing about the Riemann hypothesis.
 * @note The boundary: the main sum of Riemann-Siegel is a sum of waves m^(-1/2) e^(i(theta - t ln m)). In the frame
 *       where e^(i theta) turns, wave m spins at ln(x / m), with x = sqrt(t / 2pi). It is stationary at x = m, and
 *       joins the sum there, at t = 2pi n^2 for n = m.
 * @note There its phase is theta - t ln n = -pi n^2 - pi / 8 to the first terms of theta. That is -pi / 8 for even
 *       n, and pi - pi / 8 for odd n. The waves already there, m < n, are at 2pi n^2 ln m modulo a turn.
 * @note The reading at a boundary is the angle between the new wave and their sum. That sum is V_n, the sum
 *       over m < n of m^(-1/2) e^(-2pi i n^2 ln m). The own phase of the new wave turns it:
 *       P_n = V_n e^(2pi i n^2 ln n). theta turns both alike, and drops out.
 * @note The relation: along n, the phase n^2 ln m of wave m has the constant second difference 2 ln m. A lane steps
 *       from one boundary to the next by u <- u r and r <- r q. Here u = e^(-2pi i n^2 ln m),
 *       r = e^(-2pi i (2n + 1) ln m), and q = e^(-4pi i ln m).
 * @note exact_zeta_arrival.cu runs that on the device, one lane a wave, and sums every boundary across its lanes with
 *       cycle_record_sum. At a fixed n0, u, r, q and m^(-1/2) are completely multiplicative in m. Each comes at the
 *       primes, from ln p and the phase n0^2 ln p reduced modulo a turn as an exact integer. Each composite m is the
 *       product over its least prime factor. Only the primes ask for a cosine and a sine.
 * @note The mean: the reading of each boundary is the unit pair P_n / |P_n| at the scale S = 2^62. The tally is
 *       their exact sum, and the run is their count. The mean at every boundary is tally / run, an exact rational.
 *       The tally merges, rounds and drops nothing, and the mean of every boundary stays.
 * @note The spread is |tally|^2 / (run S^2), an exact rational. It is the run where every reading points one way,
 *       and near 1 where the readings spread like independent angles.
 * @note With stretch, windows run end to end from n0, each seeded at its own first boundary. Every reading goes into
 *       one tally over the whole stretch, beside the tally of its own window. The host sums the first and last
 *       boundaries of the stretch directly.
 * @note Positive control: a window from n0 = 0 against V_n summed directly on the host, with the phase of every wave
 *       from its own logarithm. The gap is in units of 2^-62, and every first and last boundary of a window runs the
 *       same way. The bar: the V_n of the device meets the direct sum within 2^-40 at every boundary checked.
 */
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/platform/platform.h"
#include "embed_types.h"
#include "zeta_exact.h"

#include "cellularum_laboro/cellularum_laboro.h"

/** @brief The bits of the scale S of a reading. */
#define SCALE_BITS 62

/** @brief The bits of the work scale of the seeds. */
#define WORK_BITS 96

/** @brief The boundaries of one sweep of the device. */
#define FLOORS 16

/** @brief The boundaries of one window. */
#define WINDOW 1024

/** @brief The most lanes that the host checks against the device. */
#define CHECKED 4096

/** @brief The bits of the bar: a gap under 2^(SCALE_BITS - BAR_BITS) passes. */
#define BAR_BITS 40

/** @brief The device program, and its two sources. */
#define DEVICE_BUILD "examples/0_experimental/exact_zeta_arrival.sh"
#define DEVICE_SOURCE "examples/0_experimental/exact_zeta_arrival.cu"

/**
 * @brief The text of a truth value, as Python prints it.
 *
 * @param[in] value The value.
 * @return          "True" or "False".
 */
static const char *truth(int value)
{
    return value ? "True" : "False";
}

/**
 * @brief Stops the program where an allocation fails, else returns the block.
 *
 * @param[in] block The block [OWNS].
 * @return          The same block [OWNS].
 */
static void *arrival_memory(void *block)
{
    if (block == EMBED_NULL)
    {
        zeta_stop("out of memory");
    }
    return block;
}

/**
 * @brief The seconds of the wall clock, for the times that the report prints.
 *
 * @return The seconds.
 */
static double seconds_now(void)
{
    // Explicit cast takes the microseconds of the calendar as the seconds of a double
    return (double)platform_epoch_microseconds() / 1.0e6;
}

/**
 * @brief The decimal places for the phases: n0^2 ln m keeps 30 places past its whole turns.
 *
 * @param[in] n0 The first boundary.
 * @return       The places.
 */
static embed_i32 digits_for(embed_i64 n0)
{
    char text[32];
    {
        VerbaLinea buffer_line = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_decimal_signed(&buffer_line, (long long)((n0 > 1) ? n0 : 1));
        (void)mmgr_line_finish(&buffer_line);
    }
    // The text of a machine integer has at most 20 characters.
    return 30 +
           (2 * (embed_i32)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR));
}

/**
 * @brief An integer times 2^bits.
 *
 * @param[in]  value  The integer [BORROWS].
 * @param[in]  bits   The shift.
 * @param[out] result The product [BORROWS].
 */
static void shift_left(const OriorExactInteger *value, embed_i64 bits, OriorExactInteger *result)
{
    OriorExactInteger power;
    z_two_to(bits, &power);
    z_mul(value, &power, result);
}

/**
 * @brief An integer shifted right by bits, rounded toward minus infinity, as >> of Python.
 *
 * @param[in]  value  The integer [BORROWS].
 * @param[in]  bits   The shift.
 * @param[out] result The quotient [BORROWS].
 */
static void shift_right(const OriorExactInteger *value, embed_i64 bits, OriorExactInteger *result)
{
    OriorExactInteger power;
    z_two_to(bits, &power);
    z_floor_div(value, &power, result);
}

/**
 * @brief e^(-2pi i turns / 10^digits) at the scale 2^bits, from the cosine and the sine at the digits.
 *
 * @param[in]  turns  The turns times 10^digits [BORROWS].
 * @param[in]  digits The places.
 * @param[in]  bits   The scale.
 * @param[out] unit   The real and imaginary parts [BORROWS].
 */
static void unit_at(const OriorExactInteger *turns, embed_i32 digits, embed_i64 bits, OriorExactInteger unit[2])
{
    OriorExactInteger scale;
    z_ten_to(digits, &scale);
    OriorExactInteger angle;
    zeta_pi(digits, &angle);
    z_mul_small(&angle, 2, &angle);
    z_mul(&angle, turns, &angle);
    z_floor_div(&angle, &scale, &angle);
    OriorExactInteger cosine;
    OriorExactInteger sine;
    zeta_cos_sin(&angle, digits, &cosine, &sine);
    shift_left(&cosine, bits, &unit[0]);
    z_floor_div(&unit[0], &scale, &unit[0]);
    shift_left(&sine, bits, &unit[1]);
    z_floor_div(&unit[1], &scale, &unit[1]);
    z_neg(&unit[1], &unit[1]);
}

/**
 * @brief The product of two complex values at the scale 2^bits.
 *
 * @param[in]  left   First factor [BORROWS].
 * @param[in]  right  Second factor [BORROWS].
 * @param[in]  bits   The scale.
 * @param[out] result The product [BORROWS].
 */
static void times(const OriorExactInteger left[2], const OriorExactInteger right[2], embed_i64 bits,
                  OriorExactInteger result[2])
{
    OriorExactInteger first;
    OriorExactInteger second;
    OriorExactInteger real;
    OriorExactInteger imaginary;
    z_mul(&left[0], &right[0], &first);
    z_mul(&left[1], &right[1], &second);
    z_sub(&first, &second, &real);
    z_mul(&left[0], &right[1], &first);
    z_mul(&left[1], &right[0], &second);
    z_add(&first, &second, &imaginary);
    shift_right(&real, bits, &result[0]);
    shift_right(&imaginary, bits, &result[1]);
}

/**
 * @brief The phase n^2 ln m modulo a turn, n^2 ln m mod 10^digits, as an exact integer at the digits.
 *
 * @param[in]  factor The factor before ln m, such as n^2.
 * @param[in]  m      The wave.
 * @param[in]  digits The places.
 * @param[out] turns  The value [BORROWS].
 */
static void phase_turns(const OriorExactInteger *factor, embed_i64 m, embed_i32 digits, OriorExactInteger *turns)
{
    OriorExactInteger log;
    zeta_ln(m, digits, &log);
    OriorExactInteger scale;
    z_ten_to(digits, &scale);
    z_mul(factor, &log, turns);
    z_mod(turns, &scale, turns);
}

/**
 * @brief The seeds u, r, q and m^(-1/2) for m from 1 to top at n0, each at 2^SCALE_BITS.
 *
 * @param[in] n0  The first boundary.
 * @param[in] top The last wave.
 * @return        Seven machine integers per wave [OWNS].
 * @note The primes come from ln p. Each composite is the product over its least prime factor, worked at
 *       2^WORK_BITS.
 */
static embed_i64 *seeds(embed_i64 n0, embed_i64 top)
{
    const embed_i32 digits = digits_for(n0);
    // The sieve of least prime factors.
    embed_i64 *const least = (embed_i64 *)arrival_memory(platform_cell_taken(
        ((embed_word)top + 1u) * EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_i64 m = 0; m <= top; m += 1)
    {
        least[m] = m;
    }
    for (embed_i64 p = 2; (p * p) <= top; p += 1)
    {
        if (least[p] == p)
        {
            for (embed_i64 multiple = p * p; multiple <= top; multiple += p)
            {
                if (least[multiple] == multiple)
                {
                    least[multiple] = p;
                }
            }
        }
    }
    // Each wave keeps u, r, q (two parts each) and m^(-1/2) at the work scale.
    OriorExactInteger(*const retained)[7] = (OriorExactInteger(*)[7])arrival_memory(
        platform_cell_taken(((embed_word)top + 1u) * EMBED_SIZEOF(OriorExactInteger[7]), platform_place_g_program_owner,
                            PLATFORM_TIER_TEMPORARY));
    OriorExactInteger one;
    z_two_to(WORK_BITS, &one);
    for (unsigned part = 0u; part < 7u; part += 1u)
    {
        orior_exact_zero(&retained[1][part]);
    }
    retained[1][0] = one;
    retained[1][2] = one;
    retained[1][4] = one;
    retained[1][6] = one;
    OriorExactInteger n0_square;
    OriorExactInteger n0_odd;
    OriorExactInteger two;
    z_set(&n0_square, n0 * n0);
    z_set(&n0_odd, (2 * n0) + 1);
    z_set(&two, 2);
    for (embed_i64 m = 2; m <= top; m += 1)
    {
        const embed_i64 p = least[m];
        if (p == m)
        {
            OriorExactInteger turns;
            phase_turns(&n0_square, p, digits, &turns);
            unit_at(&turns, digits, WORK_BITS, &retained[m][0]);
            phase_turns(&n0_odd, p, digits, &turns);
            unit_at(&turns, digits, WORK_BITS, &retained[m][2]);
            phase_turns(&two, p, digits, &turns);
            unit_at(&turns, digits, WORK_BITS, &retained[m][4]);
            OriorExactInteger square;
            z_mul(&one, &one, &square);
            OriorExactInteger prime;
            z_set(&prime, p);
            z_floor_div(&square, &prime, &square);
            z_isqrt(&square, &retained[m][6]);
        }
        else
        {
            const embed_i64 rest = m / p;
            times(&retained[p][0], &retained[rest][0], WORK_BITS, &retained[m][0]);
            times(&retained[p][2], &retained[rest][2], WORK_BITS, &retained[m][2]);
            times(&retained[p][4], &retained[rest][4], WORK_BITS, &retained[m][4]);
            z_mul(&retained[p][6], &retained[rest][6], &retained[m][6]);
            shift_right(&retained[m][6], WORK_BITS, &retained[m][6]);
        }
    }
    // The rows last past this call until the caller gives them back. No call below the caller holds that life: the
    // persistent tier
    embed_i64 *const rows = (embed_i64 *)arrival_memory(platform_cell_taken(
        (embed_word)top * 7u * EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    for (embed_i64 m = 1; m <= top; m += 1)
    {
        for (unsigned part = 0u; part < 7u; part += 1u)
        {
            OriorExactInteger value;
            shift_right(&retained[m][part], WORK_BITS - SCALE_BITS, &value);
            rows[((embed_word)(m - 1) * 7u) + part] = z_small(&value);
        }
    }
    platform_cell_released(retained, platform_place_g_program_owner);
    platform_cell_released(least, platform_place_g_program_owner);
    return rows;
}

/** @brief V_n at each boundary of a device run, by n. */
typedef struct
{
    embed_i64 first;               /**< The first n. */
    embed_word count;              /**< How many boundaries the table spans. */
    unsigned char *present;        /**< Which n have a value [OWNS]. */
    OriorExactInteger (*value)[2]; /**< The value at each n [OWNS]. */
} BoundaryValues;

/**
 * @brief The device run: V_n from n0 over sweeps * FLOORS boundaries, every wave from 1 to top a lane.
 *
 * @param[in]  binary The device program [BORROWS].
 * @param[in]  n0     The first boundary.
 * @param[in]  top    The last wave.
 * @param[in]  sweeps How many sweeps.
 * @param[out] values The values [BORROWS].
 * @param[out] same   Whether the records of the host for the first sweep equal those of the device [BORROWS].
 * @param[out] steps  The steps line of the device [BORROWS]. 256 bytes.
 */
static void run_device(const char *binary, embed_i64 n0, embed_i64 top, embed_i64 sweeps, BoundaryValues *values,
                       int *same, char steps[256])
{
    char given[256];
    char taken[256];
    {
        VerbaLinea buffer_line = mmgr_line_over(given, EMBED_SIZEOF(given));
        mmgr_line_put(&buffer_line, "build/arrival_in_");
        mmgr_line_decimal_signed(&buffer_line, (long long)n0);
        mmgr_line_put(&buffer_line, ".bin");
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(taken, EMBED_SIZEOF(taken));
        mmgr_line_put(&buffer_line, "build/arrival_out_");
        mmgr_line_decimal_signed(&buffer_line, (long long)n0);
        mmgr_line_put(&buffer_line, ".txt");
        (void)mmgr_line_finish(&buffer_line);
    }
    PlatformFile *const input = platform_file_open(given, "wb");
    if (input == EMBED_NULL)
    {
        zeta_stop("cannot write the input of the device");
    }
    const embed_i64 header[6] = {top, n0, sweeps, FLOORS, (top < CHECKED) ? top : CHECKED, top};
    platform_file_write_items(header, EMBED_SIZEOF(embed_i64), 6u, input);
    embed_i64 *const rows = seeds(n0, top);
    platform_file_write_items(rows, EMBED_SIZEOF(embed_i64), (embed_word)top * 7u, input);
    platform_cell_released(rows, platform_place_g_program_owner);
    platform_file_close(input);
    const char *const run[4] = {binary, given, taken, EMBED_NULL};
    (void)platform_program_run(run, "build/exact_zeta_arrival_device.txt");

    PlatformFile *const output = platform_file_open(taken, "r");
    if (output == EMBED_NULL)
    {
        zeta_stop("the device wrote no output");
    }
    values->first = n0;
    values->count = (embed_word)(sweeps * FLOORS) + 2u;
    // The values last past this call until values_free. No call below the caller holds that life: the persistent tier
    values->present = (unsigned char *)arrival_memory(
        platform_cell_cleared(values->count, 1u, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    values->value = (OriorExactInteger(*)[2])arrival_memory(platform_cell_cleared(
        values->count, EMBED_SIZEOF(OriorExactInteger[2]), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    *same = 0;
    steps[0] = '\0';
    static char line[65536];
    int limbs = 0;
    PlatformFields scanned;
    if (platform_file_text_read(line, EMBED_SIZEOF(line), output) == EMBED_NULL ||
        !(platform_fields_text(&scanned, line) && platform_field_word(&scanned, EMBED_NULL, 0u) &&
          platform_field_i32(&scanned, &limbs)))
    {
        zeta_stop("the device output has no width");
    }
    // A value's words go into 64 words and then into the limbs of an exact integer, ORIOR_EXACT_LIMBS of them, which
    // this program's build sets to 32. One word at least holds its sign
    if ((limbs < 1) || (limbs > 64) || ((unsigned long long)limbs > (unsigned long long)ORIOR_EXACT_LIMBS))
    {
        zeta_stop("the device output's width is not 1 word to the exact integer's limbs");
    }
    while (platform_file_text_read(line, EMBED_SIZEOF(line), output) != EMBED_NULL)
    {
        line[EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "\r\n")] = '\0';
        if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "host",
                       .ci = EMBED_FALSE))
        {
            *same = (int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = line + 5, .end = EMBED_NULL);
            continue;
        }
        if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "steps", .ci = EMBED_FALSE))
        {
            {
                VerbaLinea buffer_line = mmgr_line_over(steps, 256u);
                mmgr_line_put_max(&buffer_line, line, 255u);
                (void)mmgr_line_finish(&buffer_line);
            }
            continue;
        }
        char *cursor = line;
        const embed_i64 n =
            (long long)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = cursor, .end = (const char **)(&cursor));
        if ((n < n0) || ((embed_word)(n - n0) >= values->count))
        {
            continue;
        }
        for (unsigned part = 0u; part < 2u; part += 1u)
        {
            // The words are the two's complement of the value, least significant word first.
            OriorExactInteger value;
            orior_exact_zero(&value);
            embed_u32 words[64];
            for (int at = 0; at < limbs; at += 1)
            {
                words[at] = (embed_u32)(unsigned long)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = cursor,
                                                                 .end = (const char **)(&cursor), .base = 16);
            }
            const int negative = (words[limbs - 1] & 0x80000000u) != 0u;
            embed_u32 carry = 1u;
            for (int at = 0; at < limbs; at += 1)
            {
                embed_u32 word = words[at];
                if (negative)
                {
                    // Two's complement: invert, then add one.
                    const embed_u64 sum = (embed_u64)(~word) + carry;
                    word = (embed_u32)(sum & 0xFFFFFFFFu);
                    carry = (embed_u32)(sum >> 32u);
                }
                value.limb[at] = word;
            }
            value.sign = 0;
            for (int at = 0; at < limbs; at += 1)
            {
                if (value.limb[at] != 0u)
                {
                    value.sign = negative ? -1 : 1;
                    break;
                }
            }
            values->value[n - n0][part] = value;
        }
        values->present[n - n0] = 1u;
    }
    platform_file_close(output);
}

/**
 * @brief The value at a boundary. A boundary with no value stops the program.
 *
 * @param[in] values The values [BORROWS].
 * @param[in] n      The boundary.
 * @return           The value [BORROWS].
 */
static const OriorExactInteger *value_at(const BoundaryValues *values, embed_i64 n)
{
    if ((n < values->first) || ((embed_word)(n - values->first) >= values->count) ||
        !values->present[n - values->first])
    {
        zeta_stop("the device gave no value at a boundary");
    }
    return values->value[n - values->first];
}

/**
 * @brief Frees the values of a run.
 *
 * @param[in,out] values The values [BORROWS].
 */
static void values_free(BoundaryValues *values)
{
    platform_cell_released(values->present, platform_place_g_program_owner);
    platform_cell_released(values->value, platform_place_g_program_owner);
    values->present = EMBED_NULL;
    values->value = EMBED_NULL;
}

/**
 * @brief V_n summed on the host, with the phase of every wave from its own logarithm, at 2^SCALE_BITS.
 *
 * @param[in]  n      The boundary.
 * @param[in]  digits The places.
 * @param[out] result The real and imaginary parts [BORROWS].
 */
static void direct(embed_i64 n, embed_i32 digits, OriorExactInteger result[2])
{
    orior_exact_zero(&result[0]);
    orior_exact_zero(&result[1]);
    OriorExactInteger n_square;
    z_set(&n_square, n * n);
    OriorExactInteger full;
    z_two_to(2 * SCALE_BITS, &full);
    for (embed_i64 m = 1; m < n; m += 1)
    {
        OriorExactInteger turns;
        phase_turns(&n_square, m, digits, &turns);
        OriorExactInteger unit[2];
        unit_at(&turns, digits, SCALE_BITS, unit);
        OriorExactInteger share;
        OriorExactInteger wave;
        z_set(&wave, m);
        z_floor_div(&full, &wave, &share);
        OriorExactInteger amplitude;
        z_isqrt(&share, &amplitude);
        for (unsigned part = 0u; part < 2u; part += 1u)
        {
            OriorExactInteger term;
            z_mul(&unit[part], &amplitude, &term);
            shift_right(&term, SCALE_BITS, &term);
            z_add(&result[part], &term, &result[part]);
        }
    }
}

/**
 * @brief The largest gap between the device and the direct sum at a boundary, in units of 2^-62.
 *
 * @param[in]  values The values of the device [BORROWS].
 * @param[in]  n      The boundary.
 * @param[in]  digits The places.
 * @param[out] gap    The gap [BORROWS].
 */
static void gap_at(const BoundaryValues *values, embed_i64 n, embed_i32 digits, OriorExactInteger *gap)
{
    OriorExactInteger host[2];
    direct(n, digits, host);
    const OriorExactInteger *const device = value_at(values, n);
    OriorExactInteger first;
    OriorExactInteger second;
    z_sub(&device[0], &host[0], &first);
    z_abs(&first, &first);
    z_sub(&device[1], &host[1], &second);
    z_abs(&second, &second);
    *gap = (z_cmp(&first, &second) >= 0) ? first : second;
}

/** @brief The exact sum of the unit readings, their count, and the mean at every boundary. */
typedef struct
{
    OriorExactInteger re;         /**< The real part of the tally. */
    OriorExactInteger im;         /**< The imaginary part of the tally. */
    embed_i64 run;                /**< The count. */
    embed_i64 first;              /**< The first boundary that holds a mean. */
    embed_word count;             /**< How many boundaries the means span. */
    unsigned char *present;       /**< Which boundaries hold a mean [OWNS]. */
    OriorExactInteger (*mean)[2]; /**< The tally at each boundary [OWNS]. */
    embed_i64 *runs;              /**< The run at each boundary [OWNS]. */
} Tally;

/**
 * @brief An empty tally over the boundaries first .. first + count - 1.
 *
 * @param[out] tally The tally [BORROWS].
 * @param[in]  first The first boundary.
 * @param[in]  count How many boundaries.
 */
static void tally_begin(Tally *tally, embed_i64 first, embed_word count)
{
    orior_exact_zero(&tally->re);
    orior_exact_zero(&tally->im);
    tally->run = 0;
    tally->first = first;
    tally->count = count;
    // The tally lasts past this call until tally_free. No call below the caller holds that life: the persistent tier
    tally->present = (unsigned char *)arrival_memory(
        platform_cell_cleared(count + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    tally->mean = (OriorExactInteger(*)[2])arrival_memory(platform_cell_cleared(
        count + 1u, EMBED_SIZEOF(OriorExactInteger[2]), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    tally->runs = (embed_i64 *)arrival_memory(platform_cell_cleared(
        count + 1u, EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
}

/**
 * @brief Frees a tally.
 *
 * @param[in,out] tally The tally [BORROWS].
 */
static void tally_free(Tally *tally)
{
    platform_cell_released(tally->present, platform_place_g_program_owner);
    platform_cell_released(tally->mean, platform_place_g_program_owner);
    platform_cell_released(tally->runs, platform_place_g_program_owner);
}

/**
 * @brief Reads one boundary into the tally: P_n / |P_n| at the scale, added, and the mean kept.
 *
 * @param[in,out] tally  The tally [BORROWS].
 * @param[in]     n      The boundary.
 * @param[in]     v      V_n [BORROWS].
 * @param[in]     digits The places.
 */
static void tally_read(Tally *tally, embed_i64 n, const OriorExactInteger v[2], embed_i32 digits)
{
    // The phase of the new wave, e^(+2pi i n^2 ln n): the conjugate of unit_at.
    OriorExactInteger n_square;
    z_set(&n_square, n * n);
    OriorExactInteger turns;
    phase_turns(&n_square, n, digits, &turns);
    OriorExactInteger unit[2];
    unit_at(&turns, digits, SCALE_BITS, unit);
    OriorExactInteger first;
    OriorExactInteger second;
    OriorExactInteger p_re;
    OriorExactInteger p_im;
    z_mul(&v[0], &unit[0], &first);
    z_mul(&v[1], &unit[1], &second);
    z_add(&first, &second, &p_re);
    shift_right(&p_re, SCALE_BITS, &p_re);
    z_mul(&v[1], &unit[0], &first);
    z_mul(&v[0], &unit[1], &second);
    z_sub(&first, &second, &p_im);
    shift_right(&p_im, SCALE_BITS, &p_im);
    OriorExactInteger size;
    z_mul(&p_re, &p_re, &first);
    z_mul(&p_im, &p_im, &second);
    z_add(&first, &second, &size);
    z_isqrt(&size, &size);
    if (size.sign == 0)
    {
        z_set(&size, 1);
    }
    OriorExactInteger part;
    shift_left(&p_re, SCALE_BITS, &part);
    z_floor_div(&part, &size, &part);
    z_add(&tally->re, &part, &tally->re);
    shift_left(&p_im, SCALE_BITS, &part);
    z_floor_div(&part, &size, &part);
    z_add(&tally->im, &part, &tally->im);
    tally->run += 1;
    if ((n >= tally->first) && ((embed_word)(n - tally->first) < tally->count))
    {
        tally->present[n - tally->first] = 1u;
        tally->mean[n - tally->first][0] = tally->re;
        tally->mean[n - tally->first][1] = tally->im;
        tally->runs[n - tally->first] = tally->run;
    }
}

/**
 * @brief Whether the tally holds a mean at a boundary.
 *
 * @param[in] tally The tally [BORROWS].
 * @param[in] n     The boundary.
 * @return          1 where it does.
 */
static int tally_has(const Tally *tally, embed_i64 n)
{
    return (n >= tally->first) && ((embed_word)(n - tally->first) < tally->count) && tally->present[n - tally->first];
}

/**
 * @brief Writes |tally|^2 / (run S^2) at a boundary, at the places, into a buffer.
 *
 * @param[in]  tally    The tally [BORROWS].
 * @param[in]  n        The boundary.
 * @param[in]  places   The places.
 * @param[out] text     The buffer [BORROWS].
 * @param[in]  capacity Bytes of the buffer.
 */
static void spread_at(const Tally *tally, embed_i64 n, embed_i32 places, char *text, embed_word capacity)
{
    const OriorExactInteger *const mean = tally->mean[n - tally->first];
    OriorExactInteger first;
    OriorExactInteger second;
    z_mul(&mean[0], &mean[0], &first);
    z_mul(&mean[1], &mean[1], &second);
    z_add(&first, &second, &first);
    zeta_require(orior_exact_scale_by_ten(&first, (embed_u32)places), "scale");
    OriorExactInteger under;
    z_set(&under, tally->runs[n - tally->first]);
    shift_left(&under, 2 * SCALE_BITS, &under);
    z_floor_div(&first, &under, &first);
    DecimalPair pair;
    pair_make(&first, places, &pair);
    pair_text(&pair, places, text, capacity);
}

/**
 * @brief An exact integer as the nearest double, ties to even, as the conversion of Python rounds.
 *
 * @param[in] value The integer [BORROWS].
 * @return          The double.
 */
static double to_double(const OriorExactInteger *value)
{
    const embed_i64 bits = z_bit_length(value);
    if (bits <= 53)
    {
        return (double)z_small(value);
    }
    OriorExactInteger size;
    z_abs(value, &size);
    OriorExactInteger top;
    shift_right(&size, bits - 54, &top);
    // The top 54 bits fit a machine integer. The last bit and the rest decide the rounding to 53 bits.
    embed_i64 mantissa = z_small(&top);
    OriorExactInteger back;
    shift_left(&top, bits - 54, &back);
    const int rest = z_cmp(&back, &size) != 0;
    const int half = (int)(mantissa & 1);
    mantissa >>= 1;
    if (half && (rest || ((mantissa & 1) != 0)))
    {
        mantissa += 1;
    }
    // The shift is at least zero, and fits an int.
    const double magnitude = arith_ldexp((double)mantissa, (int)(bits - 53));
    return (value->sign < 0) ? -magnitude : magnitude;
}

// the newest device program in the folders of the build, of the names that a search seeks
typedef struct
{
    char *binary;              // The path of the newest program so far, 512 bytes [BORROWS].
    unsigned long long newest; // The time of its last write, in microseconds of the calendar.
    const char *tail;          // The end of the name of each folder that holds a program [BORROWS].
    const char *const *names;  // The two names of the program [BORROWS].
} BinarySearch;

// One entry of the folder of the build heard. In a folder whose name ends in the tail, a program of either name can
// be newer than the newest so far. That program becomes the newest
static void binary_heard(void *context, const char *name, int folder)
{
    BinarySearch *const search = (BinarySearch *)context;
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word tail_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = search->tail, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (!folder || (length < tail_length) ||
        !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name + length - tail_length, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = search->tail, .ci = EMBED_FALSE))
    {
        return;
    }
    for (unsigned int which = 0u; which < 2u; which += 1u)
    {
        char path[512];
        VerbaLinea path_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&path_line, "build/");
        mmgr_line_put_max(&path_line, name, 200u);
        mmgr_line_put(&path_line, "/");
        mmgr_line_put(&path_line, search->names[which]);
        (void)mmgr_line_finish(&path_line);
        unsigned long long stamp = 0ULL;
        if (platform_file_modified(path, &stamp) && (stamp > search->newest))
        {
            search->newest = stamp;
            VerbaLinea binary_line = mmgr_line_over(search->binary, 512u);
            mmgr_line_put(&binary_line, path);
            (void)mmgr_line_finish(&binary_line);
        }
    }
}

/**
 * @brief Finds the newest device program newer than its sources, else builds one.
 *
 * @param[out] binary The path of the program [BORROWS]. 512 bytes.
 */
static void find_binary(char binary[512])
{
    unsigned long long newest_source = 0ULL;
    unsigned long long stamp = 0ULL;
    if (platform_file_modified(DEVICE_BUILD, &stamp))
    {
        newest_source = stamp;
    }
    if (platform_file_modified(DEVICE_SOURCE, &stamp) && (stamp > newest_source))
    {
        newest_source = stamp;
    }
    binary[0] = '\0';
    static const char *const names[2] = {"exact_zeta_arrival.exe", "exact_zeta_arrival"};
    BinarySearch search = {binary, 0ULL, "_exact_zeta_arrival", names};
    (void)platform_folder_listed("build", binary_heard, &search);
    const unsigned long long newest = search.newest;
    if ((binary[0] != '\0') && (newest > newest_source))
    {
        return;
    }
    binary[0] = '\0';
    // the build writes its output to a log, and the last line of it names the program
    const char *const build[3] = {"bash", DEVICE_BUILD, EMBED_NULL};
    const long built = platform_program_run_in(build, EMBED_NULL, "build/exact_zeta_arrival_build.txt",
                                               "build/exact_zeta_arrival_build_errors.txt", 0);
    PlatformFile *const made = platform_file_open("build/exact_zeta_arrival_build.txt", "r");
    if (made == EMBED_NULL)
    {
        zeta_stop("cannot run the build of the device program");
    }
    char line[512];
    while (platform_file_text_read(line, EMBED_SIZEOF(line), made) != EMBED_NULL)
    {
        line[EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "\r\n")] = '\0';
        if (line[0] != '\0')
        {
            VerbaLinea buffer_line = mmgr_line_over(binary, 512u);
            mmgr_line_put(&buffer_line, line);
            (void)mmgr_line_finish(&buffer_line);
        }
    }
    if ((platform_file_close(made) != 0) || (built != 0) || (binary[0] == '\0'))
    {
        zeta_stop("the build of the device program failed");
    }
}

/** @brief One more than the most places of a run: 30 plus twice the 20 characters of a machine integer. */
#define ARRIVAL_PLACES_BOUND 71

/**
 * @brief Notes a window in the reach of its places: the furthest wave that the run asks the log of, at each count of
 *        places.
 *
 * @param[in,out] reach The furthest wave at each count of places, zero where the run asks none [BORROWS].
 * @param[in]     start The first boundary of the window.
 * @param[in]     top   The last wave of the window.
 */
static void arrival_window_reached(embed_i64 reach[ARRIVAL_PLACES_BOUND], embed_i64 start, embed_i64 top)
{
    // The seeds read ln p for each prime p up to top, at the places of start
    const embed_i32 seeded = digits_for(start);
    reach[seeded] = (top > reach[seeded]) ? top : reach[seeded];
    // The direct sums and the tallies read ln m for each m below top, at the places of top
    const embed_i32 read = digits_for(top);
    reach[read] = (top > reach[read]) ? top : reach[read];
}

/**
 * @brief States the constants of the run: pi, and ln m for each m from 1 to the reach, at each count of places.
 *
 * @param[in] reach The furthest wave at each count of places, zero where the run asks none [BORROWS].
 */
static void arrival_constants_stated(const embed_i64 reach[ARRIVAL_PLACES_BOUND])
{
    embed_word count = 0u;
    for (embed_i32 places = 0; places < ARRIVAL_PLACES_BOUND; places += 1)
    {
        count += (reach[places] > 0) ? (1u + (embed_word)reach[places]) : 0u;
    }
    // The keys serve this call alone, which gives them to zeta_constants_stated: the temporary tier
    ZetaConstantKey *const keys = (ZetaConstantKey *)arrival_memory(platform_cell_taken(
        count * EMBED_SIZEOF(ZetaConstantKey), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_word at = 0u;
    for (embed_i32 places = 0; places < ARRIVAL_PLACES_BOUND; places += 1)
    {
        if (reach[places] > 0)
        {
            keys[at] = zeta_constant_key(ZETA_CONSTANT_PI, 0, places);
            at += 1u;
            for (embed_i64 m = 1; m <= reach[places]; m += 1)
            {
                keys[at] = zeta_constant_key(ZETA_CONSTANT_LN, m, places);
                at += 1u;
            }
        }
    }
    zeta_constants_stated(keys, count);
    platform_cell_released(keys, platform_place_g_program_owner);
}

/**
 * @brief The windows from each n0, after the control from n0 = 0.
 *
 * @param[in] out     The stream [BORROWS].
 * @param[in] windows The first boundary of each window [BORROWS].
 * @param[in] count   How many windows.
 * @return            The exit code: 0 where every check lands.
 */
static int main_windows(PlatformFile *out, const embed_i64 *windows, embed_word count)
{
    {
        // the control from n0 = 0 to its eight sweeps of floors, then each window
        embed_i64 reach[ARRIVAL_PLACES_BOUND] = {0};
        arrival_window_reached(reach, 0, 8 * FLOORS);
        for (embed_word which = 0u; which < count; which += 1u)
        {
            arrival_window_reached(reach, windows[which], windows[which] + WINDOW);
        }
        arrival_constants_stated(reach);
    }
    platform_file_text_put("  what each wave lands in where it joins the main sum, at t = 2pi n^2, on the device\n",
                           out);
    platform_file_text_put("  this reads angles at boundaries and claims nothing about the Riemann hypothesis\n\n",
                           out);
    char binary[512];
    find_binary(binary);
    {
        mmgr_line_put(platform_file_line(out), "  binary ");
        mmgr_line_put(platform_file_line(out), binary);
        mmgr_line_put(platform_file_line(out), "\n");
    }

    // Positive control: from n0 = 0, against the direct sum.
    double begun = seconds_now();
    const embed_i64 sweeps = 8;
    embed_i64 top = sweeps * FLOORS;
    BoundaryValues values;
    int same = 0;
    char steps[256];
    run_device(binary, 0, top, sweeps, &values, &same, steps);
    embed_i32 digits = digits_for(top);
    OriorExactInteger worst;
    orior_exact_zero(&worst);
    for (embed_i64 n = 2; n < top; n += 17)
    {
        OriorExactInteger gap;
        gap_at(&values, n, digits, &gap);
        worst = (z_cmp(&gap, &worst) > 0) ? gap : worst;
    }
    values_free(&values);
    OriorExactInteger bar;
    z_two_to(SCALE_BITS - BAR_BITS, &bar);
    const int held = z_cmp(&worst, &bar) < 0;
    {
        mmgr_line_put(platform_file_line(out), "  control: n0 = 0, ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)top);
        mmgr_line_put(platform_file_line(out), " boundaries, V_n against the direct sum at every 17th: largest gap ");
    }
    z_print(&worst, out);
    {
        mmgr_line_put(platform_file_line(out), " units of 2^-62, within 2^-");
        mmgr_line_decimal_signed(platform_file_line(out), BAR_BITS);
        mmgr_line_put(platform_file_line(out), ": ");
        mmgr_line_put(platform_file_line(out), truth(held));
        mmgr_line_put(platform_file_line(out), "; host equals device on the first sweep: ");
        mmgr_line_put(platform_file_line(out), truth(same));
        mmgr_line_put(platform_file_line(out), "; ");
        mmgr_line_put(platform_file_line(out), steps);
        mmgr_line_put(platform_file_line(out), "; ");
        mmgr_line_fixed(platform_file_line(out), (double)(seconds_now() - begun), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_file_line(out), "s\n\n");
    }
    platform_file_flush(out);

    int every = held && same;
    for (embed_word which = 0u; which < count; which += 1u)
    {
        const embed_i64 n0 = windows[which];
        begun = seconds_now();
        top = n0 + WINDOW;
        run_device(binary, n0, top, WINDOW / FLOORS, &values, &same, steps);
        Tally tally;
        tally_begin(&tally, n0, WINDOW + 2u);
        digits = digits_for(top);
        for (embed_i64 n = (n0 > 2) ? n0 : 2; n < (n0 + WINDOW); n += 1)
        {
            tally_read(&tally, n, value_at(&values, n), digits);
        }
        static const embed_i64 marks[4] = {16, 64, 256, 1024};
        char text[1024];
        embed_word used = 0u;
        text[0] = '\0';
        for (unsigned mark = 0u; mark < 4u; mark += 1u)
        {
            const embed_i64 n = n0 + marks[mark] - 1;
            if (!tally_has(&tally, n))
            {
                continue;
            }
            char spread[64];
            spread_at(&tally, n, 4, spread, EMBED_SIZEOF(spread));
            VerbaLinea formed_line_1 = mmgr_line_over(text + used, EMBED_SIZEOF(text) - used);
            mmgr_line_put(&formed_line_1, (used > 0u) ? "  " : "");
            mmgr_line_put(&formed_line_1, "run ");
            mmgr_line_decimal_signed(&formed_line_1, (long long)tally.runs[n - tally.first]);
            mmgr_line_put(&formed_line_1, ": ");
            mmgr_line_put(&formed_line_1, spread);
            (void)mmgr_line_finish(&formed_line_1);
            used += (embed_word)(int)formed_line_1.at;
        }
        const double spent = seconds_now() - begun;
        // The second route of the window: its first and last boundaries, summed directly on the host.
        const embed_i64 first_n = (n0 > 2) ? n0 : 2;
        OriorExactInteger gaps[2];
        gap_at(&values, first_n, digits, &gaps[0]);
        gap_at(&values, n0 + WINDOW - 1, digits, &gaps[1]);
        const OriorExactInteger *const larger = (z_cmp(&gaps[0], &gaps[1]) >= 0) ? &gaps[0] : &gaps[1];
        const int far = z_cmp(larger, &bar) < 0;
        {
            mmgr_line_put(platform_file_line(out), "  n0 = ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)n0);
            mmgr_line_put(platform_file_line(out), ": ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)top);
            mmgr_line_put(platform_file_line(out), " waves, boundaries ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)first_n);
            mmgr_line_put(platform_file_line(out), " to ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)(n0 + WINDOW - 1));
            mmgr_line_put(platform_file_line(out), "; |tally|^2 / (run S^2) at ");
            mmgr_line_put(platform_file_line(out), text);
            mmgr_line_put(platform_file_line(out), "; host equals device: ");
            mmgr_line_put(platform_file_line(out), truth(same));
            mmgr_line_put(platform_file_line(out), "; first and last boundary against the direct sum [");
        }
        z_print(&gaps[0], out);
        platform_file_text_put(", ", out);
        z_print(&gaps[1], out);
        {
            mmgr_line_put(platform_file_line(out), "] units of 2^-62, within 2^-");
            mmgr_line_decimal_signed(platform_file_line(out), BAR_BITS);
            mmgr_line_put(platform_file_line(out), ": ");
            mmgr_line_put(platform_file_line(out), truth(far));
            mmgr_line_put(platform_file_line(out), "; ");
            mmgr_line_put(platform_file_line(out), steps);
            mmgr_line_put(platform_file_line(out), "; ");
            mmgr_line_fixed(platform_file_line(out), (double)(spent), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(platform_file_line(out), "s on the device and the readings\n");
        }
        platform_file_flush(out);
        every = every && same && far;
        tally_free(&tally);
        values_free(&values);
    }
    return every ? 0 : 1;
}

/**
 * @brief A count of windows end to end from n0, each seeded at its own first boundary.
 *
 * @param[in] out   The stream [BORROWS].
 * @param[in] n0    The first boundary.
 * @param[in] count How many windows.
 * @return          The exit code: 0 where every check lands.
 * @note Every reading goes into one tally over the whole stretch, beside the tally of its own window.
 */
static int main_stretch(PlatformFile *out, embed_i64 n0, embed_i64 count)
{
    {
        embed_i64 reach[ARRIVAL_PLACES_BOUND] = {0};
        for (embed_i64 j = 0; j < count; j += 1)
        {
            arrival_window_reached(reach, n0 + (j * WINDOW), n0 + (j * WINDOW) + WINDOW);
        }
        arrival_constants_stated(reach);
    }
    char binary[512];
    find_binary(binary);
    {
        mmgr_line_put(platform_file_line(out), "  a stretch of ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)count);
        mmgr_line_put(platform_file_line(out), " windows from n0 = ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)n0);
        mmgr_line_put(platform_file_line(out), ", binary ");
        mmgr_line_put(platform_file_line(out), binary);
        mmgr_line_put(platform_file_line(out), "\n");
    }
    Tally whole;
    tally_begin(&whole, n0, (embed_word)(count * WINDOW) + 2u);
    double *const spreads = (double *)arrival_memory(platform_cell_cleared(
        (embed_word)count + 1u, EMBED_SIZEOF(double), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    int every = 1;
    const double begun = seconds_now();
    OriorExactInteger bar;
    z_two_to(SCALE_BITS - BAR_BITS, &bar);
    for (embed_i64 j = 0; j < count; j += 1)
    {
        const embed_i64 start = n0 + (j * WINDOW);
        const embed_i64 top = start + WINDOW;
        BoundaryValues values;
        int same = 0;
        char steps[256];
        run_device(binary, start, top, WINDOW / FLOORS, &values, &same, steps);
        Tally window;
        tally_begin(&window, start, WINDOW + 2u);
        const embed_i32 digits = digits_for(top);
        for (embed_i64 n = (start > 2) ? start : 2; n < top; n += 1)
        {
            tally_read(&window, n, value_at(&values, n), digits);
            tally_read(&whole, n, value_at(&values, n), digits);
        }
        OriorExactInteger first;
        OriorExactInteger second;
        z_mul(&window.re, &window.re, &first);
        z_mul(&window.im, &window.im, &second);
        z_add(&first, &second, &first);
        OriorExactInteger under;
        z_set(&under, window.run);
        shift_left(&under, 2 * SCALE_BITS, &under);
        spreads[j] = to_double(&first) / to_double(&under);
        every = every && same;
        if ((j == 0) || (j == (count - 1)))
        {
            const embed_i64 n = (j == 0) ? ((start > 2) ? start : 2) : (top - 1);
            OriorExactInteger gap;
            gap_at(&values, n, digits, &gap);
            const int within = z_cmp(&gap, &bar) < 0;
            every = every && within;
            {
                mmgr_line_put(platform_file_line(out), "  boundary ");
                mmgr_line_decimal_signed(platform_file_line(out), (long long)n);
                mmgr_line_put(platform_file_line(out), " against the direct sum: ");
            }
            z_print(&gap, out);
            {
                mmgr_line_put(platform_file_line(out), " units of 2^-62, within 2^-");
                mmgr_line_decimal_signed(platform_file_line(out), BAR_BITS);
                mmgr_line_put(platform_file_line(out), ": ");
                mmgr_line_put(platform_file_line(out), truth(within));
                mmgr_line_put(platform_file_line(out), "\n");
            }
            platform_file_flush(out);
        }
        tally_free(&window);
        values_free(&values);
    }
    double total = 0.0;
    for (embed_i64 j = 0; j < count; j += 1)
    {
        total += spreads[j];
    }
    const double mean = total / (double)count;
    double squares = 0.0;
    double least = spreads[0];
    double most = spreads[0];
    embed_i64 below = 0;
    for (embed_i64 j = 0; j < count; j += 1)
    {
        squares += (spreads[j] - mean) * (spreads[j] - mean);
        least = (spreads[j] < least) ? spreads[j] : least;
        most = (spreads[j] > most) ? spreads[j] : most;
        below += (spreads[j] < 1.0) ? 1 : 0;
    }
    const double deviation = arith_root(squares / (double)count);
    {
        mmgr_line_put(platform_file_line(out), "  each window's spread at its last boundary: mean ");
        mmgr_line_fixed(platform_file_line(out), (double)(mean), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_file_line(out), ", deviation ");
        mmgr_line_fixed(platform_file_line(out), (double)(deviation), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_file_line(out), ", least ");
        mmgr_line_fixed(platform_file_line(out), (double)(least), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_file_line(out), ", max ");
        mmgr_line_fixed(platform_file_line(out), (double)(most), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_file_line(out), ", ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)below);
        mmgr_line_put(platform_file_line(out), " of ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)count);
        mmgr_line_put(platform_file_line(out), " below 1; independent angles give 1 and 1\n");
    }
    const embed_i64 first = (n0 > 2) ? n0 : 2;
    embed_i64 marks[66];
    embed_word mark_count = 0u;
    for (embed_i64 k = 0; (((embed_i64)1) << k) <= count; k += 1)
    {
        marks[mark_count] = first + (WINDOW << k) - 1;
        mark_count += 1u;
    }
    marks[mark_count] = n0 + (count * WINDOW) - 1;
    mark_count += 1u;
    // The marks in ascending order, each once.
    for (embed_word at = 1u; at < mark_count; at += 1u)
    {
        const embed_i64 moving = marks[at];
        embed_word place = at;
        while ((place > 0u) && (moving < marks[place - 1u]))
        {
            marks[place] = marks[place - 1u];
            place -= 1u;
        }
        marks[place] = moving;
    }
    for (embed_word at = 0u; at < mark_count; at += 1u)
    {
        if (((at > 0u) && (marks[at] == marks[at - 1u])) || !tally_has(&whole, marks[at]))
        {
            continue;
        }
        char spread[64];
        spread_at(&whole, marks[at], 4, spread, EMBED_SIZEOF(spread));
        {
            mmgr_line_put(platform_file_line(out), "  the whole stretch at boundary ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)marks[at]);
            mmgr_line_put(platform_file_line(out), ", run ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)whole.runs[marks[at] - whole.first]);
            mmgr_line_put(platform_file_line(out), ": ");
            mmgr_line_put(platform_file_line(out), spread);
            mmgr_line_put(platform_file_line(out), "\n");
        }
        platform_file_flush(out);
    }
    {
        mmgr_line_put(platform_file_line(out), "  host equals device and both ends within the bar: ");
        mmgr_line_put(platform_file_line(out), truth(every));
        mmgr_line_put(platform_file_line(out), "; ");
        mmgr_line_fixed(platform_file_line(out), (double)(seconds_now() - begun), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_file_line(out), "s\n");
    }
    platform_cell_released(spreads, platform_place_g_program_owner);
    tally_free(&whole);
    return every ? 0 : 1;
}

// The pool of the program. A window of 1000000 places keeps seven exact integers a place, which is more than 1 GB
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 31u;
}

int program_main(int argument_count, char **arguments)
{
    PlatformFile *const out = platform_file_output();
    if ((argument_count > 3) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[1],
                                            .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "stretch", .ci = EMBED_FALSE)))
    {
        return main_stretch(
            out, (long long)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = arguments[2], .end = EMBED_NULL),
            (long long)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = arguments[3], .end = EMBED_NULL));
    }
    static const embed_i64 defaults[4] = {1000, 10000, 100000, 1000000};
    embed_i64 given[64];
    embed_word count = 0u;
    for (int at = 1; (at < argument_count) && (count < 64u); at += 1)
    {
        given[count] = (long long)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = arguments[at], .end = EMBED_NULL);
        count += 1u;
    }
    return (count > 0u) ? main_windows(out, given, count) : main_windows(out, defaults, 4u);
}
