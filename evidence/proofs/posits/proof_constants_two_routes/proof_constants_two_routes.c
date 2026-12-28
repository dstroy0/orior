// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PRF-x-015
//
// Five constants to 2000 places, and each of them by two routes that must agree to the digit.
//
//   Usage:  evidence/proofs/posits/proof_constants_two_routes/proof_constants_two_routes.sh
//
// A table of digits is an answer from outside. A natural constant needs no table, as arithmetic gives it at any depth.
// The check on it is two routes that meet.
//
// Pi comes from the identity of Machin (1706) and from that of Euler. The number e comes from its series of Taylor and
// from its continued fraction. The root of 2 comes from the integer steps of Newton and from its continued fraction.
// The logarithm of 2 comes from the sum of 1 / (k 2^k) and from 2 artanh(1/3). The golden ratio comes from the root of
// 5 and from the numbers of Fibonacci.
//
// Algebra gives a third route for two of them. The square of the root must bracket 2, and the golden ratio must agree
// with its own square less 1.
//
// The null is the identity of Machin with one coefficient wrong. The two routes must then disagree. A check that
// cannot fail shows nothing.
//
// The floor: this shows that the code gets to each constant by two routes, and that it stops a wrong one. It does not
// prove the identities, which are classical.
#include "base/error_frame/error_note.h"
#include "base/exact_types/integers/exact_integer.h"
#include "platform/platform.h"

// the places that the program compares, and the ones past them that take the error of each cut
#define CONSTANT_PLACES 2000u
#define CONSTANT_GUARD 20u

// The integer part of a constant times a scale
typedef void (*ConstantRoute)(const OriorExactInteger *scale, OriorExactInteger *value);

typedef struct
{
    const char *name;
    ConstantRoute one;
    ConstantRoute other;
} ConstantPair;

// each number is on the stack, and the pool holds the work of the long products and quotients
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 24u;
}

// a value past the width stops the proof with a note, and no wrong value goes on
static void constant_held(OriorExactStatus status)
{
    if (status != ORIOR_EXACT_OK)
    {
        EngineNote note;
        engine_note_begun(&note);
        mmgr_line_put(&note.line, "  a value does not fit the width of the exact integers\n");
        engine_note_written(&note);
        platform_process_ended(2);
    }
}

static void constant_added(OriorExactInteger *value, const OriorExactInteger *more)
{
    constant_held(orior_exact_add(value, more, value));
}

static void constant_taken(OriorExactInteger *value, const OriorExactInteger *less)
{
    constant_held(orior_exact_subtract(value, less, value));
}

static void constant_times(OriorExactInteger *value, embed_i64 factor)
{
    OriorExactInteger by;
    orior_exact_from_i64(factor, &by);
    constant_held(orior_exact_multiply(value, &by, value));
}

// the integer part of a quotient of two numbers above zero
static void constant_parted(const OriorExactInteger *top, const OriorExactInteger *under, OriorExactInteger *quotient)
{
    OriorExactInteger rest;
    constant_held(orior_exact_divide(top, under, quotient, &rest));
}

static void constant_over(const OriorExactInteger *top, embed_i64 divisor, OriorExactInteger *quotient)
{
    OriorExactInteger under;
    orior_exact_from_i64(divisor, &under);
    constant_parted(top, &under, quotient);
}

static void constant_ten(unsigned int power, OriorExactInteger *value)
{
    orior_exact_from_i64(1, value);
    constant_held(orior_exact_scale_by_ten(value, power));
}

// The integer part of a root by the steps of Newton. `root` goes in at or above the root, and each step goes down
static void constant_rooted(const OriorExactInteger *value, OriorExactInteger *root)
{
    OriorExactInteger next = *root;
    do
    {
        *root = next;
        constant_parted(value, root, &next);
        constant_added(&next, root);
        constant_over(&next, 2, &next);
    } while (orior_exact_compare(&next, root) < 0);
}

// The root of a small number times the scale, as the root of that number times the square of the scale
static void constant_scaled_root(const OriorExactInteger *scale, embed_i64 number, OriorExactInteger *root)
{
    OriorExactInteger square;
    constant_held(orior_exact_multiply(scale, scale, &square));
    constant_times(&square, number);
    *root = *scale;
    constant_times(root, number);
    constant_rooted(&square, root);
}

// The arctangent of 1 / `under` times the scale, by its series with alternate signs. The walk stops where the next
// power is below one unit
static void constant_arctangent(const OriorExactInteger *scale, embed_i64 under, OriorExactInteger *total)
{
    OriorExactInteger power;
    OriorExactInteger term;
    embed_i64 step = 0;
    orior_exact_zero(total);
    constant_over(scale, under, &power);
    while (power.sign != 0)
    {
        constant_over(&power, (2 * step) + 1, &term);
        if ((step % 2) == 0)
        {
            constant_added(total, &term);
        }
        else
        {
            constant_taken(total, &term);
        }
        constant_over(&power, under * under, &power);
        step += 1;
    }
}

static void constant_machin_with(const OriorExactInteger *scale, embed_i64 second, OriorExactInteger *value)
{
    OriorExactInteger less;
    constant_arctangent(scale, 5, value);
    constant_times(value, 16);
    constant_arctangent(scale, 239, &less);
    constant_times(&less, second);
    constant_taken(value, &less);
}

static void constant_pi_machin(const OriorExactInteger *scale, OriorExactInteger *value)
{
    constant_machin_with(scale, 4, value);
}

// the second coefficient is 3, and the identity needs 4
static void constant_pi_wrong(const OriorExactInteger *scale, OriorExactInteger *value)
{
    constant_machin_with(scale, 3, value);
}

static void constant_pi_euler(const OriorExactInteger *scale, OriorExactInteger *value)
{
    OriorExactInteger more;
    constant_arctangent(scale, 2, value);
    constant_arctangent(scale, 3, &more);
    constant_added(value, &more);
    constant_times(value, 4);
}

static void constant_e_taylor(const OriorExactInteger *scale, OriorExactInteger *value)
{
    OriorExactInteger term = *scale;
    embed_i64 factor = 0;
    orior_exact_zero(value);
    while (term.sign != 0)
    {
        constant_added(value, &term);
        factor += 1;
        constant_over(&term, factor, &term);
    }
}

// The part of the fraction of e at a place: 2, then 1, 2, 1, 1, 4, 1, 1, 6, 1
static embed_i64 constant_e_part(embed_i64 place)
{
    if (place == 0)
    {
        return 2;
    }
    return ((place % 3) == 2) ? (2 * ((place + 1) / 3)) : 1;
}

static embed_i64 constant_root_part(embed_i64 place)
{
    return (place == 0) ? 1 : 2;
}

// one more part of a fraction, into the pair of the last two tops or of the last two bottoms
static void constant_convergent(OriorExactInteger pair[2], embed_i64 part)
{
    OriorExactInteger next = pair[1];
    constant_times(&next, part);
    constant_added(&next, &pair[0]);
    pair[0] = pair[1];
    pair[1] = next;
}

// The convergent of a continued fraction, times the scale. The walk stops where the bottom passes the scale, as the
// error is then below one unit
static void constant_fraction(const OriorExactInteger *scale, embed_i64 (*part)(embed_i64 place),
                              OriorExactInteger *value)
{
    OriorExactInteger tops[2];
    OriorExactInteger bottoms[2];
    orior_exact_from_i64(1, &tops[0]);
    orior_exact_from_i64(part(0), &tops[1]);
    orior_exact_from_i64(0, &bottoms[0]);
    orior_exact_from_i64(1, &bottoms[1]);
    for (embed_i64 place = 1; orior_exact_compare(&bottoms[1], scale) <= 0; place += 1)
    {
        constant_convergent(tops, part(place));
        constant_convergent(bottoms, part(place));
    }
    constant_held(orior_exact_multiply(&tops[1], scale, value));
    constant_parted(value, &bottoms[1], value);
}

static void constant_e_fraction(const OriorExactInteger *scale, OriorExactInteger *value)
{
    constant_fraction(scale, constant_e_part, value);
}

static void constant_root_newton(const OriorExactInteger *scale, OriorExactInteger *value)
{
    constant_scaled_root(scale, 2, value);
}

static void constant_root_fraction(const OriorExactInteger *scale, OriorExactInteger *value)
{
    constant_fraction(scale, constant_root_part, value);
}

// The sum of 1 / (k 2^k). The power is 2^k at each step, and the product below holds k times it
static void constant_log_powers(const OriorExactInteger *scale, OriorExactInteger *value)
{
    OriorExactInteger power;
    OriorExactInteger term;
    orior_exact_zero(value);
    orior_exact_from_i64(1, &power);
    for (embed_i64 step = 1;; step += 1)
    {
        constant_times(&power, 2);
        OriorExactInteger under = power;
        constant_times(&under, step);
        constant_parted(scale, &under, &term);
        if (term.sign == 0)
        {
            return;
        }
        constant_added(value, &term);
    }
}

static void constant_log_artanh(const OriorExactInteger *scale, OriorExactInteger *value)
{
    OriorExactInteger power;
    OriorExactInteger term;
    orior_exact_zero(value);
    constant_over(scale, 3, &power);
    for (embed_i64 step = 0; power.sign != 0; step += 1)
    {
        constant_over(&power, (2 * step) + 1, &term);
        constant_added(value, &term);
        constant_over(&power, 9, &power);
    }
    constant_times(value, 2);
}

static void constant_golden_root(const OriorExactInteger *scale, OriorExactInteger *value)
{
    constant_scaled_root(scale, 5, value);
    constant_added(value, scale);
    constant_over(value, 2, value);
}

static void constant_golden_fibonacci(const OriorExactInteger *scale, OriorExactInteger *value)
{
    OriorExactInteger pair[2];
    orior_exact_from_i64(1, &pair[0]);
    orior_exact_from_i64(1, &pair[1]);
    while (orior_exact_compare(&pair[0], scale) <= 0)
    {
        constant_convergent(pair, 1);
    }
    constant_held(orior_exact_multiply(&pair[1], scale, value));
    constant_parted(value, &pair[0], value);
}

static const ConstantPair s_pairs[] = {
    {"pi", constant_pi_machin, constant_pi_euler},
    {"e", constant_e_taylor, constant_e_fraction},
    {"sqrt(2)", constant_root_newton, constant_root_fraction},
    {"ln(2)", constant_log_powers, constant_log_artanh},
    {"golden", constant_golden_root, constant_golden_fibonacci},
};

// a constant to the places that the program compares, with the places of the guard cut from it
static void constant_placed(ConstantRoute route, OriorExactInteger *value)
{
    OriorExactInteger scale;
    OriorExactInteger drop;
    constant_ten(CONSTANT_PLACES + CONSTANT_GUARD, &scale);
    constant_ten(CONSTANT_GUARD, &drop);
    route(&scale, value);
    constant_parted(value, &drop, value);
}

// 1 where two routes agree at every place
static int constant_agreed(ConstantRoute one, ConstantRoute other)
{
    OriorExactInteger first;
    OriorExactInteger second;
    constant_placed(one, &first);
    constant_placed(other, &second);
    return orior_exact_equal(&first, &second);
}

// The first digit where two numbers of one count of digits differ, from 0 at the top. Below the first digit it is the
// place after the point
static unsigned int constant_first_apart(const OriorExactInteger *one, const OriorExactInteger *other)
{
    unsigned int place = 0u;
    int same = 1;
    while (same && (place <= CONSTANT_PLACES))
    {
        OriorExactInteger under;
        OriorExactInteger first;
        OriorExactInteger second;
        constant_ten(CONSTANT_PLACES - place, &under);
        constant_parted(one, &under, &first);
        constant_parted(other, &under, &second);
        same = orior_exact_equal(&first, &second);
        place += same ? 1u : 0u;
    }
    return place;
}

// 1 where the square of the root of 2 is at most 2, and the square of the next number is above 2
static int constant_root_brackets(const OriorExactInteger *scale)
{
    OriorExactInteger root;
    OriorExactInteger square;
    OriorExactInteger one;
    OriorExactInteger two;
    constant_placed(constant_root_newton, &root);
    orior_exact_from_i64(1, &one);
    constant_held(orior_exact_multiply(scale, scale, &two));
    constant_times(&two, 2);
    constant_held(orior_exact_multiply(&root, &root, &square));
    const int below = orior_exact_compare(&square, &two) <= 0;
    constant_added(&root, &one);
    constant_held(orior_exact_multiply(&root, &root, &square));
    return below && (orior_exact_compare(&square, &two) > 0);
}

// 1 where the square of the golden ratio is the ratio plus 1, to two units of the scale, as each factor has one cut
static int constant_golden_holds(const OriorExactInteger *scale)
{
    OriorExactInteger golden;
    OriorExactInteger square;
    OriorExactInteger other;
    OriorExactInteger bound = *scale;
    constant_placed(constant_golden_root, &golden);
    constant_held(orior_exact_multiply(&golden, &golden, &square));
    constant_added(&golden, scale);
    constant_held(orior_exact_multiply(&golden, scale, &other));
    constant_times(&bound, 2);
    constant_taken(&square, &other);
    // the size of the difference, with no sign
    square.sign = (square.sign < 0) ? 1 : square.sign;
    return orior_exact_compare(&square, &bound) <= 0;
}

static void constant_answer_put(VerbaLinea *line, const char *label, int answer)
{
    mmgr_line_put(line, label);
    mmgr_line_put(line, answer ? "True\n" : "False\n");
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    OriorExactInteger scale;
    OriorExactInteger right;
    OriorExactInteger wrong;
    int control = 1;
    constant_ten(CONSTANT_PLACES, &scale);
    mmgr_line_put(line, "  natural constants: computed to ");
    mmgr_line_decimal(line, CONSTANT_PLACES, 1u);
    mmgr_line_put(line, " places, checked by two routes, not by a stored table\n\n"
                        "  positive control: each constant to ");
    mmgr_line_decimal(line, CONSTANT_PLACES, 1u);
    mmgr_line_put(line, " places, two routes, displayed agreeing\n");
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_pairs) / EMBED_SIZEOF(s_pairs[0])); at += 1u)
    {
        const int agreed = constant_agreed(s_pairs[at].one, s_pairs[at].other);
        control = control && agreed;
        mmgr_line_put(line, "    ");
        mmgr_line_put_columns(line, s_pairs[at].name, 10u);
        mmgr_line_put(line, "routes agree to ");
        mmgr_line_decimal(line, CONSTANT_PLACES, 1u);
        constant_answer_put(line, " places: ", agreed);
    }

    mmgr_line_put(line, "\n  algebraic identity as a third route, independent of the series\n");
    const int brackets = constant_root_brackets(&scale);
    const int golden = constant_golden_holds(&scale);
    constant_answer_put(line, "    sqrt(2)^2 brackets 2 at scale: ", brackets);
    constant_answer_put(line, "    phi^2 equals phi + 1 at scale (within rounding): ", golden);

    mmgr_line_put(line, "\n  drawn null: a Machin identity with one coefficient wrong is refused\n");
    constant_placed(constant_pi_machin, &right);
    constant_placed(constant_pi_wrong, &wrong);
    const int differs = !orior_exact_equal(&right, &wrong);
    const int stopped = !constant_agreed(constant_pi_machin, constant_pi_wrong);
    mmgr_line_put(line, "    true and wrong pi differ: ");
    mmgr_line_put(line, differs ? "True" : "False");
    mmgr_line_put(line, ", first at decimal place ");
    mmgr_line_decimal(line, constant_first_apart(&right, &wrong), 1u);
    constant_answer_put(line, "\n    the two-route check raises on the wrong series: ", stopped);

    constant_answer_put(line, "\n  positive control passed: ", control);
    constant_answer_put(line, "  algebraic identities held: ", brackets && golden);
    constant_answer_put(line, "  wrong series refused:     ", differs && stopped);
    return (control && brackets && golden && differs && stopped) ? 0 : 1;
}
