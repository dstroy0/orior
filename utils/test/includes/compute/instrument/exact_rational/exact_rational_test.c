// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_rational_test.c: the four operations in lowest terms, the order, the text, and the step to a double
#include "../../../../../../includes/compute/instrument/exact_rational/exact_rational.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "platform/platform.h"

#define TEST_TEXT 256u

typedef struct
{
    unsigned int checks;
    unsigned int failed;
} ExactRationalTestCtx;

static ExactRationalTestCtx s_test;

static void test_check(int holds, const char *what)
{
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, holds ? "  ok   " : "  FAIL ");
    mmgr_line_put(line, what);
    mmgr_line_ch(line, '\n');
    platform_line_out_ended();
    s_test.checks += 1u;
    s_test.failed += holds ? 0u : 1u;
}

// 1 where the value writes as `wanted`, whole or cut to `places` digits
static int test_text(const ExactRational *value, unsigned int places, const char *wanted)
{
    char text[TEST_TEXT];
    VerbaLinea line = mmgr_line_over(text, TEST_TEXT);
    if (places == 0u)
    {
        exact_rational_put(&line, value);
    }
    else
    {
        exact_rational_cut_put(&line, value, places);
    }
    (void)mmgr_line_finish(&line);
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = TEST_TEXT, .other = wanted,
                      .other_cap = TEST_TEXT)
               ? 1
               : 0;
}

static void test_operations(void)
{
    const ExactRational third = exact_rational(2LL, 6LL);
    const ExactRational half = exact_rational(-3LL, -6LL);
    ExactRational value;
    test_check(test_text(&third, 0u, "1/3") && test_text(&half, 0u, "1/2"), "lowest terms, and the sign on the part");
    test_check(exact_rational_sum(&third, &half, &value) && test_text(&value, 0u, "5/6"), "a sum");
    test_check(exact_rational_difference(&third, &half, &value) && test_text(&value, 0u, "-1/6"), "a difference");
    test_check(exact_rational_product(&third, &half, &value) && test_text(&value, 0u, "1/6"), "a product");
    test_check(exact_rational_quotient(&third, &half, &value) && test_text(&value, 0u, "2/3"), "a quotient");
    const ExactRational zero = exact_rational(0LL, 5LL);
    test_check(test_text(&zero, 0u, "0") && !exact_rational_quotient(&half, &zero, &value), "nothing goes over zero");
    test_check((exact_rational_order(&third, &half) < 0) && (exact_rational_order(&half, &third) > 0) &&
                   (exact_rational_order(&half, &half) == 0) && (exact_rational_order(&zero, &third) < 0),
               "the order of two fractions");
}

static void test_values(void)
{
    const ExactRational third = exact_rational(1LL, 3LL);
    const ExactRational less = exact_rational(-22LL, 7LL);
    const ExactRational tenth = exact_rational(1LL, 10LL);
    test_check((exact_rational_value(&third) == (1.0 / 3.0)) && (exact_rational_value(&less) == (-22.0 / 7.0)) &&
                   (exact_rational_value(&tenth) == 0.1),
               "the nearest double");
    test_check(test_text(&less, 6u, "-3.142857") && test_text(&third, 3u, "0.333"), "digits cut and not rounded");
    // one third to the power of 200, whose whole is 317 bits, times three to the 200 again
    ExactRational power = exact_rational(1LL, 1LL);
    const ExactRational three = exact_rational(3LL, 1LL);
    int ok = 1;
    for (unsigned int at = 0u; at < 200u; at += 1u)
    {
        ok = ok && exact_rational_product(&power, &third, &power);
    }
    const double small = exact_rational_value(&power);
    test_check(ok && (small > 3.76e-96) && (small < 3.77e-96), "a value far below one");
    for (unsigned int at = 0u; at < 200u; at += 1u)
    {
        ok = ok && exact_rational_product(&power, &three, &power);
    }
    test_check(ok && test_text(&power, 0u, "1"), "two hundred steps there and back");
}

static void test_width(void)
{
    // the square of a value that is above 1 passes any width in the end
    ExactRational value = exact_rational(10LL, 1LL);
    ExactRational next = value;
    unsigned int steps = 0u;
    while ((steps < 64u) && exact_rational_product(&value, &value, &next))
    {
        value = next;
        steps += 1u;
    }
    char text[4096];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    exact_rational_put(&line, &value);
    const int whole = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = EMBED_SIZEOF(text));
    test_check((steps < 64u) && whole && (length == (embed_word)((1ULL << steps) + 1ULL)) && (text[0] == '1') &&
                   (text[length - 1u] == '0'),
               "an operation past the width refuses, and leaves the value");
}

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 22u;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    test_operations();
    test_values();
    test_width();
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, "  exact rational: ");
    mmgr_line_decimal(line, s_test.checks, 1u);
    mmgr_line_put(line, " checks, ");
    mmgr_line_decimal(line, s_test.failed, 1u);
    mmgr_line_put(line, " failed\n");
    return (s_test.failed == 0u) ? 0 : 1;
}
