// test_exact_integer_line.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/base/includes/base/exact_types/integers/exact_integer_line.c
//
// The cases work each line by hand from its sums. The slope and the intercept are exact integers over one denominator,
// and the cases compare all three.
#include "base/exact_types/integers/exact_integer_internal.h"
#include "unity.h"

void setUp(void)
{
}

void tearDown(void)
{
}

static void line_total(long long value, OriorExactInteger *total)
{
    orior_exact_from_i64((embed_i64)value, total);
}

static void line_expect(const OriorExactInteger *value, long long expected)
{
    OriorExactInteger wanted;
    orior_exact_from_i64((embed_i64)expected, &wanted);
    TEST_ASSERT_EQUAL_INT(1, orior_exact_equal(value, &wanted));
}

// Two points at place 1 sum to 10, and one at place 3 measures 9. N = 3, A = 5, B = 11, T = 19 and C = 37. Then
// D = 3 11 - 5^2 = 8, the slope's numerator 3 37 - 5 19 = 16 and the intercept's 19 11 - 5 37 = 24: y = 2 x + 3
static void line_two_places(OriorExactLineSums *sums)
{
    OriorExactInteger total;
    orior_exact_line_sums_zero(sums);
    line_total(10, &total);
    TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_OK, orior_exact_line_sums_add(sums, 2ULL, 1ULL, &total));
    line_total(9, &total);
    TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_OK, orior_exact_line_sums_add(sums, 1ULL, 3ULL, &total));
}

void test_exact_integer_line_sums_add_gives_the_five_sums_worked_by_hand(void)
{
    OriorExactLineSums sums;
    line_two_places(&sums);
    line_expect(&sums.samples, 3);
    line_expect(&sums.along, 5);
    line_expect(&sums.along_square, 11);
    line_expect(&sums.measured, 19);
    line_expect(&sums.cross, 37);
}

void test_exact_integer_line_fit_gives_the_line_worked_by_hand(void)
{
    OriorExactLineSums sums;
    OriorExactLine line;
    line_two_places(&sums);
    TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_OK, orior_exact_line_fit(&sums, 1ULL, 1ULL, &line));
    line_expect(&line.slope, 16);
    line_expect(&line.intercept, 24);
    line_expect(&line.denominator, 8);
}

// A level of 4 places and a measurement of 5 units: the slope's numerator takes the level scale, and the denominator
// the measurement scale
void test_exact_integer_line_fit_takes_each_scale(void)
{
    OriorExactLineSums sums;
    OriorExactLine line;
    line_two_places(&sums);
    TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_OK, orior_exact_line_fit(&sums, 4ULL, 5ULL, &line));
    line_expect(&line.slope, 64);
    line_expect(&line.intercept, 24);
    line_expect(&line.denominator, 40);
}

// The points of y = -7 x + 1000 at places 0 to 9, a count of 3 each, lie on the line: slope / D is -7 and
// intercept / D is 1000 exactly
void test_exact_integer_line_fit_reads_an_exact_line_back(void)
{
    OriorExactLineSums sums;
    OriorExactLine line;
    OriorExactInteger total;
    orior_exact_line_sums_zero(&sums);
    for (long long place = 0; place < 10; place++)
    {
        line_total(3 * ((-7 * place) + 1000), &total);
        TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_OK, orior_exact_line_sums_add(&sums, 3ULL, (embed_u64)place, &total));
    }
    TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_OK, orior_exact_line_fit(&sums, 1ULL, 1ULL, &line));
    OriorExactInteger scaled;
    OriorExactInteger factor;
    orior_exact_from_i64(-7, &factor);
    TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_OK, orior_exact_multiply(&line.denominator, &factor, &scaled));
    TEST_ASSERT_EQUAL_INT(1, orior_exact_equal(&line.slope, &scaled));
    orior_exact_from_i64(1000, &factor);
    TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_OK, orior_exact_multiply(&line.denominator, &factor, &scaled));
    TEST_ASSERT_EQUAL_INT(1, orior_exact_equal(&line.intercept, &scaled));
}

// Points at one place span no two levels, and a scale of 0 has no level: each refuses, and leaves the line as it was
void test_exact_integer_line_fit_refuses_one_place_and_a_zero_scale(void)
{
    OriorExactLineSums sums;
    OriorExactLine line;
    OriorExactInteger total;
    orior_exact_zero(&line.slope);
    orior_exact_zero(&line.intercept);
    orior_exact_zero(&line.denominator);
    orior_exact_line_sums_zero(&sums);
    line_total(12, &total);
    TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_OK, orior_exact_line_sums_add(&sums, 4ULL, 6ULL, &total));
    TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_BY_ZERO, orior_exact_line_fit(&sums, 1ULL, 1ULL, &line));
    line_two_places(&sums);
    TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_BY_ZERO, orior_exact_line_fit(&sums, 0ULL, 1ULL, &line));
    TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_BY_ZERO, orior_exact_line_fit(&sums, 1ULL, 0ULL, &line));
    line_expect(&line.denominator, 0);
}

// A count and a place of 2^63 each: the sums hold their products past 64 bits, B = 2^189
void test_exact_integer_line_sums_add_holds_words_past_64_bits(void)
{
    OriorExactLineSums sums;
    OriorExactInteger total;
    orior_exact_line_sums_zero(&sums);
    line_total(1, &total);
    const embed_u64 top = 1ULL << 63;
    TEST_ASSERT_EQUAL_INT(ORIOR_EXACT_OK, orior_exact_line_sums_add(&sums, top, top, &total));
    for (embed_word limb = 0u; limb < 5u; limb++)
    {
        TEST_ASSERT_EQUAL_HEX32(0u, sums.along_square.limb[limb]);
    }
    TEST_ASSERT_EQUAL_HEX32(1u << 29u, sums.along_square.limb[5]);
    TEST_ASSERT_EQUAL_INT(1, sums.along_square.sign);
}
