// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// Proves the exact integer's multiplication ladder at the width it is built at: the ladder (long multiplication,
// Karatsuba, the Schonhage-Strassen transform) and the transform alone both equal a long multiplication implemented
// here, on keyed and edge-shaped limbs, balanced and unbalanced, across every rung boundary up to half the width;
// division and gcd are correct at the same width; and each rung is timed, so the crossovers are measured, not assumed.
// Every value is allocated from the heap. The test runs at any width the header accepts.

#include "../../../../../../includes/base/exact_types/integers/exact_integer.h"
#include "../../../../../../includes/platform/platform.h"
#include "embed_types.h"

#include "memoria_operor/memoria_operor.h"

#define LADDER_KEY 0x4C4144ULL
#define LADDER_TRIALS 3u

static int s_checks = 0;
static int s_failed = 0;

static void check(const char *name, int ok)
{
    s_checks += 1;
    if (ok == 0)
    {
        s_failed += 1;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAIL ");
            mmgr_line_put(output_line, name);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    else
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ok   ");
        mmgr_line_put(output_line, name);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

static unsigned long long ladder_mix(unsigned long long value)
{
    value ^= value >> 33u;
    value *= 0xFF51AFD7ED558CCDULL;
    value ^= value >> 33u;
    value *= 0xC4CEB9FE1A85EC53ULL;
    value ^= value >> 33u;
    return value;
}

static unsigned long long s_counter = 0ULL;

static unsigned int ladder_draw(void)
{
    s_counter += 1ULL;
    // the low word of the mixed counter
    return (unsigned int)ladder_mix(LADDER_KEY ^ ladder_mix(s_counter));
}

// The value lasts past this call until the caller gives it back. No call below the caller holds that life: the
// persistent tier
static OriorExactInteger *ladder_value(void)
{
    OriorExactInteger *const value = (OriorExactInteger *)platform_cell_taken(
        EMBED_SIZEOF(OriorExactInteger), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (value == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  no room for a value at this width");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_process_ended(1);
    }
    orior_exact_zero(value);
    return value;
}

// all ones half the time: every coefficient of the transform at its largest
static void ladder_fill(OriorExactInteger *value, embed_word limbs, int shaped)
{
    orior_exact_zero(value);
    for (embed_word at = 0u; at < limbs; at++)
    {
        value->limb[at] = (shaped != 0) ? 0xFFFFFFFFu : ladder_draw();
    }
    value->limb[limbs - 1u] |= 1u;
    value->sign = ((ladder_draw() & 1u) != 0u) ? -1 : 1;
}

static embed_word ladder_used(const OriorExactInteger *value)
{
    embed_word used = (embed_word)ORIOR_EXACT_LIMBS;
    while ((used > 0u) && (value->limb[used - 1u] == 0u))
    {
        used--;
    }
    return used;
}

// the reference: long multiplication, the sign apart
static int ladder_matches(const OriorExactInteger *left, const OriorExactInteger *right,
                          const OriorExactInteger *product)
{
    const embed_word left_used = ladder_used(left);
    const embed_word right_used = ladder_used(right);
    embed_u32 *const wide = (embed_u32 *)platform_cell_cleared(left_used + right_used + 1u, EMBED_SIZEOF(embed_u32),
                                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (wide == EMBED_NULL)
    {
        return 0;
    }
    for (embed_word low = 0u; low < left_used; low++)
    {
        unsigned long long carry = 0ULL;
        for (embed_word high = 0u; high < right_used; high++)
        {
            const unsigned long long total =
                ((unsigned long long)left->limb[low] * right->limb[high]) + wide[low + high] + carry;
            // the low word; the high word carries on
            wide[low + high] = (embed_u32)total;
            carry = total >> 32u;
        }
        // the carry is below 2^32
        wide[low + right_used] = (embed_u32)carry;
    }
    int same = (product->sign == ((left->sign == right->sign) ? 1 : -1));
    for (embed_word at = 0u; (at < (embed_word)ORIOR_EXACT_LIMBS) && (same != 0); at++)
    {
        const embed_u32 expected = (at < (left_used + right_used)) ? wide[at] : 0u;
        same = (product->limb[at] == expected);
    }
    platform_cell_released(wide, platform_place_g_program_owner);
    return same;
}

static double ladder_seconds(OriorExactStatus (*multiply)(const OriorExactInteger *, const OriorExactInteger *,
                                                          OriorExactInteger *),
                             const OriorExactInteger *left, const OriorExactInteger *right, OriorExactInteger *product)
{
    unsigned int repeats = 1u;
    for (;;)
    {
        const unsigned long long start = platform_clock_ns();
        for (unsigned int at = 0u; at < repeats; at++)
        {
            (void)multiply(left, right, product);
        }
        // the monotonic clock never runs back, and a second is 10^9 of its nanoseconds
        const double spent = (double)(platform_clock_ns() - start) / 1e9;
        if ((spent > 0.2) || (repeats >= (1u << 20u)))
        {
            return spent / repeats;
        }
        repeats *= 4u;
    }
}

static double ladder_divide_seconds(OriorExactStatus (*divide)(const OriorExactInteger *, const OriorExactInteger *,
                                                               OriorExactInteger *, OriorExactInteger *),
                                    const OriorExactInteger *numerator, const OriorExactInteger *divisor,
                                    OriorExactInteger *quotient, OriorExactInteger *remainder)
{
    unsigned int repeats = 1u;
    for (;;)
    {
        const unsigned long long start = platform_clock_ns();
        for (unsigned int at = 0u; at < repeats; at++)
        {
            (void)divide(numerator, divisor, quotient, remainder);
        }
        // the monotonic clock never runs back, and a second is 10^9 of its nanoseconds
        const double spent = (double)(platform_clock_ns() - start) / 1e9;
        if ((spent > 0.2) || (repeats >= (1u << 20u)))
        {
            return spent / repeats;
        }
        repeats *= 4u;
    }
}

// the long multiplication, for timing, through the same signature
static OriorExactInteger *s_long_scratch = EMBED_NULL;

static OriorExactStatus ladder_long(const OriorExactInteger *left, const OriorExactInteger *right,
                                    OriorExactInteger *result)
{
    (void)s_long_scratch;
    const embed_word left_used = ladder_used(left);
    const embed_word right_used = ladder_used(right);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = result->limb, .bytes = EMBED_SIZEOF(result->limb), .val = 0);
    for (embed_word low = 0u; low < left_used; low++)
    {
        unsigned long long carry = 0ULL;
        for (embed_word high = 0u; high < right_used; high++)
        {
            const unsigned long long total =
                ((unsigned long long)left->limb[low] * right->limb[high]) + result->limb[low + high] + carry;
            // the low word; the high word carries on
            result->limb[low + high] = (embed_u32)total;
            carry = total >> 32u;
        }
        // the carry is below 2^32
        result->limb[low + right_used] = (embed_u32)carry;
    }
    result->sign = 1;
    return ORIOR_EXACT_OK;
}

// the pool that the work of the exact integers comes from. At the widest width a value is 512 KiB, and the work of one
// product holds several values
extern "C" unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 30u;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  exact integer multiplication ladder at ");
        mmgr_line_decimal(output_line, (unsigned long long)ORIOR_EXACT_BITS, 1u);
        mmgr_line_put(output_line, " bits (");
        mmgr_line_decimal(output_line, (unsigned long long)ORIOR_EXACT_LIMBS, 1u);
        mmgr_line_put(output_line, " limbs; Karatsuba from ");
        mmgr_line_decimal(output_line, (unsigned int)ORIOR_EXACT_KARATSUBA_LIMBS, 1u);
        mmgr_line_put(output_line, ", transform from ");
        mmgr_line_decimal(output_line, (unsigned int)ORIOR_EXACT_TRANSFORM_LIMBS, 1u);
        mmgr_line_put(output_line, ")");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    OriorExactInteger *const left = ladder_value();
    OriorExactInteger *const right = ladder_value();
    OriorExactInteger *const product = ladder_value();
    OriorExactInteger *const quotient = ladder_value();
    OriorExactInteger *const remainder = ladder_value();
    OriorExactInteger *const common = ladder_value();

    const embed_word half = (embed_word)ORIOR_EXACT_LIMBS / 2u;
    embed_word sizes[64];
    unsigned int size_count = 0u;
    const embed_word marks[] = {1u,   2u,   3u,   31u,  32u,  33u,   63u,   64u,   65u,
                                100u, 127u, 128u, 129u, 500u, 1023u, 1024u, 1025u, 3000u};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(marks) / EMBED_SIZEOF(marks[0])); at++)
    {
        if (marks[at] <= half)
        {
            sizes[size_count] = marks[at];
            size_count++;
        }
    }
    for (embed_word size = 4096u; size <= half; size *= 4u)
    {
        sizes[size_count] = size;
        size_count++;
    }
    if (sizes[size_count - 1u] != half)
    {
        sizes[size_count] = half;
        size_count++;
    }

    unsigned int ladder_ok = 0u;
    unsigned int transform_ok = 0u;
    unsigned int tried = 0u;
    unsigned int divided = 0u;
    for (unsigned int at = 0u; at < size_count; at++)
    {
        for (unsigned int trial = 0u; trial < LADDER_TRIALS; trial++)
        {
            const embed_word left_limbs = sizes[at];
            // balanced, then shorter on the right
            const embed_word right_limbs = (trial == 0u) ? left_limbs : (1u + (ladder_draw() % left_limbs));
            ladder_fill(left, left_limbs, (int)(trial == 1u));
            ladder_fill(right, right_limbs, (int)(trial == 1u));
            tried++;
            ladder_ok +=
                ((orior_exact_multiply(left, right, product) == ORIOR_EXACT_OK) && ladder_matches(left, right, product))
                    ? 1u
                    : 0u;
            transform_ok += ((orior_exact_multiply_transform(left, right, product) == ORIOR_EXACT_OK) &&
                             ladder_matches(left, right, product))
                                ? 1u
                                : 0u;
            // the product divides back to its factors, and the gcd is the shorter one
            int back = (orior_exact_divide(product, right, quotient, remainder) == ORIOR_EXACT_OK) &&
                       (remainder->sign == 0) && orior_exact_equal(quotient, left);
            back = back && (orior_exact_divide_exact(product, left, quotient) == ORIOR_EXACT_OK) &&
                   orior_exact_equal(quotient, right);
            back = back && (orior_exact_gcd(product, right, common) == ORIOR_EXACT_OK) &&
                   (orior_exact_divide(common, right, quotient, remainder) == ORIOR_EXACT_OK) && (remainder->sign == 0);
            divided += back ? 1u : 0u;
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, tried, 1u);
        mmgr_line_put(output_line, " products, operands to ");
        mmgr_line_decimal(output_line, (unsigned long long)half, 1u);
        mmgr_line_put(output_line, " limbs");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    check("the ladder equals long multiplication at every size, balanced and not, edge-shaped and keyed",
          ladder_ok == tried);
    check("the transform alone equals long multiplication at every size", transform_ok == tried);
    check("each product divides back to its factors, exactly and with remainder, and the gcd is a factor",
          divided == tried);

    // division of values that are not multiples: numerator = quotient . divisor + remainder, 0 <= |remainder| <
    // |divisor|, the definition of the division whatever computes it; Newton's and the dispatched division agree
    OriorExactInteger *const newton_quotient = ladder_value();
    OriorExactInteger *const newton_remainder = ladder_value();
    OriorExactInteger *const rebuilt = ladder_value();
    unsigned int division_ok = 0u;
    unsigned int division_tried = 0u;
    for (unsigned int at = 0u; at < size_count; at++)
    {
        for (unsigned int trial = 0u; trial < LADDER_TRIALS; trial++)
        {
            const embed_word divisor_limbs = sizes[at];
            // the numerator twice the divisor, a limb more, or the width, whichever is least
            const embed_word twice = (2u * divisor_limbs) + (embed_word)(trial & 1u);
            const embed_word numerator_limbs =
                (twice < (embed_word)ORIOR_EXACT_LIMBS) ? twice : (embed_word)ORIOR_EXACT_LIMBS;
            ladder_fill(left, numerator_limbs, (int)(trial == 1u));
            ladder_fill(right, divisor_limbs, (int)(trial == 2u));
            division_tried++;
            int passed =
                (orior_exact_divide(left, right, quotient, remainder) == ORIOR_EXACT_OK) &&
                (orior_exact_divide_newton(left, right, newton_quotient, newton_remainder) == ORIOR_EXACT_OK) &&
                orior_exact_equal(quotient, newton_quotient) && orior_exact_equal(remainder, newton_remainder);
            passed = passed && (orior_exact_multiply(newton_quotient, right, product) == ORIOR_EXACT_OK) &&
                     (orior_exact_add(product, newton_remainder, rebuilt) == ORIOR_EXACT_OK) &&
                     orior_exact_equal(rebuilt, left);
            OriorExactInteger *const magnitude = common;
            *magnitude = *newton_remainder;
            magnitude->sign = (magnitude->sign == 0) ? 0 : 1;
            *product = *right;
            product->sign = 1;
            passed = passed && (orior_exact_compare(magnitude, product) < 0) &&
                     ((newton_remainder->sign == 0) || (newton_remainder->sign == left->sign));
            division_ok += passed ? 1u : 0u;
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, division_tried, 1u);
        mmgr_line_put(output_line, " divisions, divisors to ");
        mmgr_line_decimal(output_line, (unsigned long long)half, 1u);
        mmgr_line_put(output_line, " limbs");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    check("Newton's division meets numerator = quotient . divisor + remainder, the remainder below the divisor, and "
          "equals the dispatched division",
          division_ok == division_tried);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line,
                      "  seconds per product, balanced operands:\n  limbs        long         ladder       transform");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (embed_word size = 8u; size <= half; size *= 2u)
    {
        ladder_fill(left, size, 0);
        ladder_fill(right, size, 0);
        const double long_seconds = (size <= 8192u) ? ladder_seconds(ladder_long, left, right, product) : 0.0;
        const double ladder_time = ladder_seconds(orior_exact_multiply, left, right, product);
        const double transform_time = ladder_seconds(orior_exact_multiply_transform, left, right, product);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_decimal_columns(output_line, (unsigned long long)size, 7u);
            mmgr_line_put(output_line, "  ");
            mmgr_line_exponent(output_line, (double)(long_seconds), 3u, 11u, EMBED_FALSE);
            mmgr_line_put(output_line, "  ");
            mmgr_line_exponent(output_line, (double)(ladder_time), 3u, 11u, EMBED_FALSE);
            mmgr_line_put(output_line, "  ");
            mmgr_line_exponent(output_line, (double)(transform_time), 3u, 11u, EMBED_FALSE);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(
            output_line,
            "  seconds per division, a 2n-limb numerator by an n-limb divisor:\n  limbs        divide       newton");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (embed_word size = 8u; (2u * size) <= (embed_word)ORIOR_EXACT_LIMBS; size *= 2u)
    {
        ladder_fill(left, 2u * size, 0);
        ladder_fill(right, size, 0);
        const double divide_time = ladder_divide_seconds(orior_exact_divide, left, right, quotient, remainder);
        const double newton_time = ladder_divide_seconds(orior_exact_divide_newton, left, right, quotient, remainder);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_decimal_columns(output_line, (unsigned long long)size, 7u);
            mmgr_line_put(output_line, "  ");
            mmgr_line_exponent(output_line, (double)(divide_time), 3u, 11u, EMBED_FALSE);
            mmgr_line_put(output_line, "  ");
            mmgr_line_exponent(output_line, (double)(newton_time), 3u, 11u, EMBED_FALSE);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }

    platform_cell_released(newton_quotient, platform_place_g_program_owner);
    platform_cell_released(newton_remainder, platform_place_g_program_owner);
    platform_cell_released(rebuilt, platform_place_g_program_owner);
    platform_cell_released(left, platform_place_g_program_owner);
    platform_cell_released(right, platform_place_g_program_owner);
    platform_cell_released(product, platform_place_g_program_owner);
    platform_cell_released(quotient, platform_place_g_program_owner);
    platform_cell_released(remainder, platform_place_g_program_owner);
    platform_cell_released(common, platform_place_g_program_owner);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  exact transform test: ");
        mmgr_line_decimal_signed(output_line, s_checks);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal_signed(output_line, s_failed);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0) ? 0 : 1;
}
