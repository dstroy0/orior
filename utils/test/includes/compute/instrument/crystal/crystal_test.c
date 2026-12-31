// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// crystal_test.c: decimals as the source has them, and the edge of a rocksalt cell from its points and from the grid.
// It then reads a deposit with every kind of column, and a shared place that an operation copies
#include "cellularum_laboro/cellularum_laboro.h"
#include "compute/instrument/crystal_deposit/crystal_deposit.h"
#include "compute/instrument/crystal_grid/crystal_grid.h"
#include "compute/instrument/crystal_symmetry/crystal_symmetry.h"
#include "platform/platform.h"

#define TEST_PLACE platform_place_g_program_owner
#define TEST_FILE "build/crystal/crystal_test.cif"
#define TEST_POINTS 4096u
#define TEST_TILES 4u

static struct
{
    unsigned int checks;
    unsigned int failed;
} s_test;

static ExactPoint s_points[TEST_POINTS];
static unsigned int s_order[TEST_POINTS];
static CrystalPlace s_places[TEST_POINTS];

// rocksalt, with an edge of two decimal places and an uncertainty
static const char s_rocksalt[] =
    "data_test\n_cell_length_a    5.64(2)\n_cell_length_b 5.64\n_cell_length_c 5.64\n"
    "_cell_angle_alpha 90\n_cell_angle_beta 90.\n_cell_angle_gamma 90.0\nloop_\n"
    "_atom_site_label\n_atom_site_type_symbol\n_atom_site_fract_x\n_atom_site_fract_y\n"
    "_atom_site_fract_z\nNa1 Na 0 0 0\nNa2 Na 0.5 0.5 0\nNa3 Na 0.5 0 0.5\n"
    "Na4 Na 0 0.5 0.5\nCl1 Cl 0.5 0.5 0.5\nCl2 Cl 0 0 0.5\nCl3 Cl 0 0.5 0\nCl4 Cl 0.5 0 0\n";

// A cell with no right angles, the element after the fractions, and Windows line ends. It has a dummy site, a site with
// no position, and Ta and W that only the operation brings to one place
static const char s_mixed[] =
    "data_test\r\n_cell_length_a 7\r\n_cell_length_b 7\r\n_cell_length_c 7\r\n_cell_angle_alpha 90\r\n"
    "_cell_angle_beta 101.5\r\n_cell_angle_gamma 90\r\nloop_\r\n_symmetry_equiv_pos_as_xyz\r\n'x, y, z'\r\n"
    "'-x+1, y+1/2, -z+2/3'\r\nx,y,z\r\nloop_\r\n_atom_site_fract_z\r\n_atom_site_fract_x\r\n_atom_site_fract_y\r\n"
    "_atom_site_type_symbol\r\n_atom_site_calc_flag\r\n_atom_site_occupancy\r\n0.25 0.5 0.125 W6+ d 0.5\r\n"
    "0.25 0.5 0.125 Mo d 0.5\r\n0.41666666 0.5 0.625 Ta5+ d 1.\r\n-1. -1. -1. O2- dum 1.\r\n? 0.5 0.5 O2- d 1.\r\n"
    "0.41 0.5 0.625 Ta5+ d 0.9\r\n\r\n_end 1\r\n";

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 27u;
}

static void test_check(int holds, const char *label)
{
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, holds ? "  ok   " : "  FAIL ");
    mmgr_line_put(line, label);
    mmgr_line_ch(line, '\n');
    s_test.checks += 1u;
    s_test.failed += holds ? 0u : 1u;
}

static embed_word test_length(const char *text)
{
    return EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
}

static int test_reads(const char *text, long long units, unsigned int places)
{
    ExactDecimal value;
    return (exact_decimal_read(text, test_length(text), &value) == EXACT_DECIMAL_READ) && (value.units == units) &&
           (value.places == places);
}

static int test_answers(const char *text, ExactDecimalAnswer answer)
{
    ExactDecimal value;
    return exact_decimal_read(text, test_length(text), &value) == answer;
}

static void test_decimals(void)
{
    test_check(test_reads("4.76050(5)", 47605LL, 4u) && test_reads(" -.5 ", -5LL, 1u) && test_reads("12.", 12LL, 0u) &&
                   test_reads("+0.000", 0LL, 0u),
               "a decimal is its units and its places, with no zero at the end");
    test_check(test_answers("", EXACT_DECIMAL_OTHER) && test_answers(".", EXACT_DECIMAL_OTHER) &&
                   test_answers("1e5", EXACT_DECIMAL_OTHER) && test_answers("1.2()", EXACT_DECIMAL_OTHER) &&
                   test_answers("?", EXACT_DECIMAL_OTHER) && test_answers("1.2(3", EXACT_DECIMAL_OTHER),
               "a text of another form is no decimal");
    test_check(test_reads("9223372036854775807", 9223372036854775807LL, 0u) &&
                   test_answers("9223372036854775808", EXACT_DECIMAL_WIDE) &&
                   test_answers("0.1234567890123456789", EXACT_DECIMAL_WIDE),
               "a number past the width is a refusal");
    const ExactDecimal third = {.units = 3333333333333333333LL, .places = 18u};
    const ExactDecimal tenth = {.units = 1LL, .places = 1u};
    test_check((exact_decimal_value(&third) == 3.333333333333333333) && (exact_decimal_value(&tenth) == 0.1),
               "the nearest double");
}

// The deposit of a text through a file
static CrystalAnswer test_deposit(const char *text, unsigned long long bytes, CrystalDeposit *deposit)
{
    return platform_file_written(TEST_FILE, text, bytes) ? crystal_deposit_read(TEST_FILE, TEST_PLACE, deposit)
                                                         : CRYSTAL_ABSENT;
}

static void test_rocksalt(void)
{
    CrystalDeposit deposit;
    CrystalPoints tiled = {.points = s_points, .tiles = TEST_TILES};
    ExactPeriod period = {0};
    test_check((test_deposit(s_rocksalt, EMBED_SIZEOF(s_rocksalt) - 1ULL, &deposit) == CRYSTAL_READ) &&
                   (deposit.row_count == 8u) && (deposit.element_count == 2u),
               "a deposit with eight sites of two elements");
    test_check((crystal_points(&deposit, &tiled) == CRYSTAL_READ) && (tiled.count == 512u) && (tiled.scale == 3u) &&
                   (tiled.edges[0] == 5640LL),
               "the points are at the scale of a fraction and an edge together");
    int same = 1;
    for (unsigned int axis = 0u; axis < EXACT_PERIOD_AXES; axis += 1u)
    {
        same = same && exact_period(s_points, tiled.count, axis, TEST_PLACE, &period) && period.found &&
               (period.period == 5640LL);
    }
    test_check(same && (period.agrees == 6u) && (period.planes == 8u) && (period.candidates == 7u) &&
                   (period.next == 0u),
               "the period is the published edge on every axis");
    for (unsigned int at = 0u; at < tiled.count; at += 1u)
    {
        s_points[at].value = 0u;
    }
    test_check(exact_period(s_points, tiled.count, 0u, TEST_PLACE, &period) && (period.period == 2820LL),
               "the places alone repeat at half of the edge");
    test_check(exact_period(s_points, 1u, 0u, TEST_PLACE, &period) && !period.found && (period.planes == 1u),
               "one point has no period");
    CrystalGrid grid;
    unsigned int lag = 0u;
    double fraction = 0.0;
    test_check((crystal_grid_made(&deposit, TEST_PLACE, &grid) == CRYSTAL_READ) &&
                   crystal_grid_period(&grid, 0u, 51u, &lag, &fraction),
               "the grid has a period");
    const double apart = (((double)lag + fraction) * CRYSTAL_VOXEL) - 5.64;
    test_check((apart < CRYSTAL_VOXEL) && (apart > -CRYSTAL_VOXEL) && (apart != 0.0),
               "the grid is inside one voxel of the edge, and not on it");
    crystal_grid_released(&grid);
    crystal_deposit_released(&deposit);
}

static int test_operation(const char *text, CrystalOperationAnswer wanted)
{
    CrystalOperation operation;
    // Explicit cast of a short length
    return crystal_operation_read(text, (unsigned int)test_length(text), &operation) == wanted;
}

static void test_operations(void)
{
    CrystalOperation operation;
    const char text[] = "-Y, x - y ,z+0.25-1/3";
    const int reads =
        crystal_operation_read(text, (unsigned int)EMBED_SIZEOF(text) - 1u, &operation) == CRYSTAL_OPERATION_READ;
    test_check(reads && (operation.turns[0][1] == -1) && (operation.turns[1][0] == 1) &&
                   (operation.turns[1][1] == -1) && (operation.turns[2][2] == 1) && (operation.shift[2] == -2),
               "the terms of an operation add up in units of 1/24");
    test_check(test_operation("x+1/5,y,z", CRYSTAL_OPERATION_PART) &&
                   test_operation("x+0.3,y,z", CRYSTAL_OPERATION_PART) &&
                   test_operation("x,y", CRYSTAL_OPERATION_OTHER) && test_operation("x,,z", CRYSTAL_OPERATION_OTHER) &&
                   test_operation("x,y,z,x", CRYSTAL_OPERATION_OTHER),
               "a part that does not divide 24 is a refusal, and another text is no operation");
}

static unsigned int test_shared(const ExactPoint *points, unsigned int count)
{
    unsigned int shared = 0u;
    const unsigned int places = crystal_places(points, count, TEST_PLACE, s_order, s_places);
    for (unsigned int at = 0u; at < places; at += 1u)
    {
        unsigned int values[3];
        shared += (crystal_place_values(points, s_order, &s_places[at], values, 3u) > 1u) ? 1u : 0u;
    }
    return shared;
}

static void test_mixed(void)
{
    CrystalDeposit deposit;
    CrystalSites sites = {.points = &s_points[TEST_POINTS / 2u]};
    CrystalPoints tiled = {.points = s_points, .tiles = 1u};
    CrystalOperation operations[CRYSTAL_OPERATIONS];
    test_check((test_deposit(s_mixed, EMBED_SIZEOF(s_mixed) - 1ULL, &deposit) == CRYSTAL_READ) &&
                   (deposit.row_count == 5u) && (deposit.element_count == 4u),
               "a dummy site is no site, and the columns go by their names");
    test_check(crystal_points(&deposit, &tiled) == CRYSTAL_ABSENT, "a cell with no right angles has no points");
    test_check((crystal_sites(&deposit, &sites) == CRYSTAL_READ) && (sites.count == 4u) && (sites.skipped == 1u) &&
                   (sites.scale == 8u) && (sites.points[0].along[2] == 25000000LL),
               "the sites are at the scale of the longest fraction");
    test_check(test_shared(sites.points, sites.count) == 1u, "W and Mo share a place");
    const unsigned int count = crystal_operations(&deposit, operations);
    test_check((count == 2u) && (operations[1].shift[0] == 24) && (operations[1].shift[2] == 16),
               "the same operation counts one time");
    test_check(crystal_expanded(&sites, operations, count, s_points) &&
                   (s_points[1].along[0] == (12LL * 100000000LL)) && (s_points[1].along[1] == (15LL * 100000000LL)) &&
                   (s_points[1].along[2] == (10LL * 100000000LL)),
               "a third of a cell is exact");
    test_check(test_shared(s_points, sites.count * count) == 2u, "the operation makes a copy of the shared place");
    crystal_deposit_released(&deposit);
}

// 1 where the gate takes a cell of two right angles and the angle of `units` at `places`
static int test_angle(long long units, unsigned int places)
{
    const ExactDecimal parameters[CRYSTAL_PARAMETERS] = {{5LL, 0u},  {5LL, 0u},  {5LL, 0u},
                                                         {90LL, 0u}, {90LL, 0u}, {units, places}};
    return crystal_right_angled(parameters);
}

static void test_angles(void)
{
    test_check(test_angle(90LL, 0u) && test_angle(9001LL, 2u) && test_angle(8999LL, 2u) && test_angle(9001000LL, 5u),
               "a right angle, to a hundredth of a degree on each side");
    test_check(!test_angle(90011LL, 3u) && !test_angle(89989LL, 3u) && !test_angle(120LL, 0u) && !test_angle(-90LL, 0u),
               "an angle past the hundredth is not right");
    test_check(test_angle(9000000000000000000LL, 17u) && !test_angle(9000000000000000000LL, 18u) &&
                   !test_angle(9223372036854775807LL, 0u) && !test_angle(-9223372036854775807LL, 17u),
               "an angle at the width of the decimal");
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    test_decimals();
    test_rocksalt();
    test_operations();
    test_mixed();
    test_angles();
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, "  crystal: ");
    mmgr_line_decimal(line, s_test.checks, 1u);
    mmgr_line_put(line, " checks, ");
    mmgr_line_decimal(line, s_test.failed, 1u);
    mmgr_line_put(line, " failed\n");
    return (s_test.failed == 0u) ? 0 : 1;
}
