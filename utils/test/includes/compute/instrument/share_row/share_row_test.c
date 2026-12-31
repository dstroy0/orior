// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// share_row_test.c: the distances of rows of shares, and each row against the means of the labels. An oracle forms each
// mean and each difference cell by cell as fractions, and the search must find what the oracle finds
#include "../../../../../../includes/compute/instrument/share_row/share_row.h"
#include "platform/platform.h"

#define TEST_PLACE platform_place_g_program_owner
#define TEST_ROWS 14u
#define TEST_LABELS 5u
#define TEST_WIDTH 6u
#define TEST_TURNS 12u

typedef struct
{
    unsigned int checks;
    unsigned int failed;
    unsigned int seed;
} ShareRowTestCtx;

static ShareRowTestCtx s_test = {.seed = 0x165667B1u};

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

// a number of the seeded sequence below `bound`
static unsigned int test_drawn(unsigned int bound)
{
    s_test.seed ^= s_test.seed << 13u;
    s_test.seed ^= s_test.seed >> 17u;
    s_test.seed ^= s_test.seed << 5u;
    return s_test.seed % bound;
}

static int test_equal(const ExactRational *value, long long part, long long whole)
{
    const ExactRational wanted = exact_rational(part, whole);
    return exact_rational_order(value, &wanted) == 0;
}

static void test_distances(void)
{
    static const unsigned int halves[] = {1u, 1u};
    static const unsigned int quarters[] = {1u, 3u};
    static const unsigned int sixths[] = {3u, 3u};
    const ShareRow half = {.counts = halves, .whole = 2u};
    const ShareRow quarter = {.counts = quarters, .whole = 4u};
    const ShareRow sixth = {.counts = sixths, .whole = 6u};
    const ShareRow none = {.counts = halves, .whole = 0u};
    ExactRational squared = exact_rational(7LL, 1LL);
    test_check(share_row_squared(&half, &quarter, 2u, &squared) && test_equal(&squared, 1LL, 8LL),
               "two quarters apart have the square 1/8");
    test_check(share_row_squared(&half, &sixth, 2u, &squared) && test_equal(&squared, 0LL, 1LL),
               "equal shares of two wholes are 0 apart");
    test_check(!share_row_squared(&half, &none, 2u, &squared) && test_equal(&squared, 0LL, 1LL),
               "a whole of 0 is refused, and the result stays");

    // the root of 1/8 at 10 bits is 362.03 of 1024
    ExactBounds distance;
    OriorExactInteger low;
    OriorExactInteger high;
    orior_exact_from_i64(362, &low);
    orior_exact_from_i64(363, &high);
    test_check(share_row_distance(&half, &quarter, 2u, 10u, &distance) && orior_exact_equal(&distance.lower, &low) &&
                   orior_exact_equal(&distance.upper, &high),
               "the distance lies between two integers");
    test_check(share_row_distance(&half, &sixth, 2u, 10u, &distance) &&
                   orior_exact_equal(&distance.lower, &distance.upper) && (distance.lower.sign == 0),
               "a distance of 0 is exact");
}

// The counts stay at the most that a row can have, where a product of two of them takes 64 bits
static void test_largest(void)
{
    static const unsigned int one[] = {0xFFFFFFFFu, 0u};
    static const unsigned int other[] = {0u, 0xFFFFFFFFu};
    static const unsigned int near[] = {0xFFFFFFFEu, 1u};
    const ShareRow left = {.counts = one, .whole = 0xFFFFFFFFu};
    const ShareRow right = {.counts = other, .whole = 0xFFFFFFFFu};
    const ShareRow beside = {.counts = near, .whole = 0xFFFFFFFFu};
    ExactRational squared;
    test_check(share_row_squared(&left, &right, 2u, &squared) && test_equal(&squared, 2LL, 1LL),
               "two rows with no share in common are the root of 2 apart");
    // 2 / (2^32 - 1)^2, which no difference of two doubles of these shares has exactly
    ExactRational step = exact_rational(1LL, 0xFFFFFFFFLL);
    const ExactRational two = exact_rational(2LL, 1LL);
    const int made = exact_rational_product(&step, &step, &step) && exact_rational_product(&step, &two, &step);
    test_check(made && share_row_squared(&left, &beside, 2u, &squared) && (exact_rational_order(&squared, &step) == 0),
               "one count of 2^32 apart is an exact distance");
}

static void test_nearest(void)
{
    static const unsigned int counts[4][2] = {{2u, 2u}, {1u, 3u}, {3u, 1u}, {9u, 11u}};
    const ShareRow rows[4] = {{.counts = counts[0], .whole = 4u},
                              {.counts = counts[1], .whole = 4u},
                              {.counts = counts[2], .whole = 4u},
                              {.counts = counts[3], .whole = 20u}};
    test_check(share_row_nearest(rows, 3u, 2u, 0u) == 1u, "the lower one of two rows as near");
    test_check(share_row_nearest(rows, 4u, 2u, 0u) == 3u, "a nearer row of another whole");
    test_check(share_row_nearest(rows, 1u, 2u, 0u) == 1u, "a row alone has no nearest one");
}

// The square of the distance of a row to the mean of the other rows of a label, cell by cell. 0 where there is none
static int oracle_apart(const ShareRow *rows, unsigned int row, unsigned int label, ExactRational *squared)
{
    long long held = 0LL;
    for (unsigned int other = 0u; other < TEST_ROWS; other += 1u)
    {
        held += ((other != row) && (rows[other].label == label)) ? 1LL : 0LL;
    }
    *squared = exact_rational(0LL, 1LL);
    int ok = held != 0LL;
    for (unsigned int at = 0u; ok && (at < TEST_WIDTH); at += 1u)
    {
        ExactRational apart = exact_rational(rows[row].counts[at], rows[row].whole);
        for (unsigned int other = 0u; ok && (other < TEST_ROWS); other += 1u)
        {
            if ((other != row) && (rows[other].label == label))
            {
                const ExactRational share = exact_rational(rows[other].counts[at], rows[other].whole * held);
                ok = exact_rational_difference(&apart, &share, &apart);
            }
        }
        ok = ok && exact_rational_product(&apart, &apart, &apart) && exact_rational_sum(squared, &apart, squared);
    }
    return ok;
}

static void test_search(void)
{
    static unsigned int counts[TEST_ROWS][TEST_WIDTH];
    ShareRow rows[TEST_ROWS];
    unsigned int found[TEST_ROWS];
    unsigned int before[TEST_ROWS];
    unsigned int wrong = 0u;
    unsigned int unplaced = 0u;
    int ran = 1;
    for (unsigned int turn = 0u; turn < TEST_TURNS; turn += 1u)
    {
        for (unsigned int row = 0u; row < TEST_ROWS; row += 1u)
        {
            unsigned int whole = test_drawn(3u);
            for (unsigned int at = 0u; at < TEST_WIDTH; at += 1u)
            {
                // small counts at the even turns, where two means are often as near
                counts[row][at] = test_drawn(((turn % 2u) == 0u) ? 3u : 100000u);
                whole += counts[row][at];
            }
            // the last label has one row, and thus no other row for it
            rows[row] = (ShareRow){.counts = counts[row],
                                   .whole = (whole != 0u) ? whole : 1u,
                                   .label = (row == 0u) ? (TEST_LABELS - 1u) : test_drawn(TEST_LABELS - 1u)};
        }
        ran = ran && share_row_leave_one_out(&(ShareRowLeaveCfg){.rows = rows,
                                                                 .row_count = TEST_ROWS,
                                                                 .label_count = TEST_LABELS,
                                                                 .width = TEST_WIDTH,
                                                                 .found = found,
                                                                 .before = before,
                                                                 .place = TEST_PLACE});
        for (unsigned int row = 0u; row < TEST_ROWS; row += 1u)
        {
            ExactRational own;
            ExactRational least = exact_rational(0LL, 1LL);
            const int placed = oracle_apart(rows, row, rows[row].label, &own);
            unsigned int nearest = SHARE_ROW_UNPLACED;
            unsigned int earlier = 0u;
            for (unsigned int label = 0u; label < TEST_LABELS; label += 1u)
            {
                ExactRational apart;
                if (!oracle_apart(rows, row, label, &apart))
                {
                    continue;
                }
                if ((nearest == SHARE_ROW_UNPLACED) || (exact_rational_order(&apart, &least) < 0))
                {
                    nearest = label;
                    least = apart;
                }
                const int order = placed ? exact_rational_order(&apart, &own) : 1;
                earlier += ((order < 0) || ((order == 0) && (label < rows[row].label))) ? 1u : 0u;
            }
            unplaced += placed ? 0u : 1u;
            wrong += ((found[row] != nearest) || (before[row] != (placed ? earlier : TEST_LABELS))) ? 1u : 0u;
        }
    }
    test_check(ran && (wrong == 0u), "each row finds the label that the oracle finds, and the labels before its own");
    test_check(unplaced >= TEST_TURNS, "a label with no other row comes after every label");
}

static void test_refused(void)
{
    static const unsigned int counts[] = {1u, 1u};
    ShareRow rows[2] = {{.counts = counts, .whole = 2u, .label = 0u}, {.counts = counts, .whole = 0u, .label = 0u}};
    unsigned int found[2] = {7u, 7u};
    ShareRowLeaveCfg search = {
        .rows = rows, .row_count = 2u, .label_count = 1u, .width = 2u, .found = found, .place = TEST_PLACE};
    test_check(!share_row_leave_one_out(&search), "a row with a whole of 0 is refused");
    rows[1].whole = 2u;
    rows[1].label = 1u;
    test_check(!share_row_leave_one_out(&search), "a label past the count is refused");
    search.row_count = 1u;
    test_check(share_row_leave_one_out(&search) && (found[0] == SHARE_ROW_UNPLACED), "a row alone has no place");
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    test_distances();
    test_largest();
    test_nearest();
    test_search();
    test_refused();
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, "  share row: ");
    mmgr_line_decimal(line, s_test.checks, 1u);
    mmgr_line_put(line, " checks, ");
    mmgr_line_decimal(line, s_test.failed, 1u);
    mmgr_line_put(line, " failed\n");
    platform_line_out_ended();
    return (s_test.failed == 0u) ? 0 : 1;
}
