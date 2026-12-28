// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: CHM-4-002
//
// A reader of one period finds a constant one and does not see one that grows. The bounds of the shells must thus come
// from outside.
//
//   Usage:  examples/chemistry/build_chemistry.sh a_single_period_cannot_see_a_growing_one
//
// The reader of sequence_period.h gives one number for a whole line. A property along the atomic numbers has no such
// number, as the shells are 2, 8, 8, 18, 18 and 32 long. Here the line is a ramp that starts again at each segment. The
// lengths of the segments are none of the real shells, as element_ledger.h has those.
//
// Two routes read the line, and they can disagree. The first one looks for one period. The second one gets the bounds
// of the segments and asks if each segment starts as the first one does. Each of them has a null of its own, from
// shuffles of the same values. On the constant line both depart from it. On the line that grows the first one does not.
#include "compute/instrument/sequence_period/sequence_period.h"

#include "../../0_experimental/exact_zeta/zeta_shuffle.h"
#include "../molecule_bonds.h"

#define GROWING_DRAWS 200u
#define GROWING_SEGMENTS 16u
#define GROWING_VALUES 128u

// the segments of a line, by their lengths
typedef struct
{
    const char *name;
    unsigned int count;
    unsigned int lengths[GROWING_SEGMENTS];
} GrowingLine;

typedef struct
{
    double value;
    double highest;
} GrowingRoute;

static const GrowingLine s_constant = {
    "constant", 16u, {5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u, 5u}};
static const GrowingLine s_growing = {"growing", 7u, {4u, 6u, 8u, 10u, 12u, 14u, 16u}};

// each line is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

// The ramp of each segment from 1 up. The answer is the count of the values
static unsigned int growing_ramp(const GrowingLine *shape, unsigned char values[GROWING_VALUES])
{
    unsigned int count = 0u;
    for (unsigned int segment = 0u; segment < shape->count; segment += 1u)
    {
        for (unsigned int at = 1u; at <= shape->lengths[segment]; at += 1u)
        {
            // Explicit cast of a value up to the length of a segment
            values[count] = (unsigned char)at;
            count += 1u;
        }
    }
    return count;
}

// the score of the best single period, or 0 where the reader has none
static double growing_margin(const unsigned char *values, unsigned int count)
{
    double numbers[GROWING_VALUES];
    double score = 0.0;
    unsigned int period = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        numbers[at] = values[at];
    }
    return sequence_period(numbers, count, SEQUENCE_PERIOD_LAGS, &period, &score) ? score : 0.0;
}

// The part of the places where a later segment equals the first one, over the length that the two share
static double growing_agreement(const GrowingLine *shape, const unsigned char *values)
{
    unsigned int start = shape->lengths[0];
    unsigned int same = 0u;
    unsigned int compared = 0u;
    for (unsigned int segment = 1u; segment < shape->count; segment += 1u)
    {
        const unsigned int length = shape->lengths[segment];
        for (unsigned int at = 0u; (at < length) && (at < shape->lengths[0]); at += 1u)
        {
            same += (values[start + at] == values[at]) ? 1u : 0u;
            compared += 1u;
        }
        start += length;
    }
    return (compared != 0u) ? ((double)same / (double)compared) : 0.0;
}

static void growing_route_put(VerbaLinea *line, const GrowingRoute *route)
{
    mmgr_line_ch(line, ' ');
    mmgr_line_fixed(line, route->value, 3u, 8u, EMBED_FALSE);
    mmgr_line_ch(line, ' ');
    mmgr_line_fixed(line, route->highest, 3u, 10u, EMBED_FALSE);
    mmgr_line_ch(line, ' ');
    mmgr_line_put_columns(line, (route->value > route->highest) ? "departs" : "flat", 8u);
}

// The row of one line by both routes, each beside the highest value of its shuffles. `departs` gets 1 for a route that
// is above them
static void growing_row_put(VerbaLinea *line, const GrowingLine *shape, int departs[2])
{
    unsigned char values[GROWING_VALUES];
    char cell[16];
    const unsigned int count = growing_ramp(shape, values);
    GrowingRoute single = {.value = growing_margin(values, count)};
    GrowingRoute given = {.value = growing_agreement(shape, values)};
    for (unsigned int draw = 0u; draw < GROWING_DRAWS; draw += 1u)
    {
        unsigned char drawn[GROWING_VALUES];
        (void)growing_ramp(shape, drawn);
        zeta_permuted(drawn, count, MOLECULE_SEED + draw);
        const double margin = growing_margin(drawn, count);
        const double agreement = growing_agreement(shape, drawn);
        single.highest = (margin > single.highest) ? margin : single.highest;
        given.highest = (agreement > given.highest) ? agreement : given.highest;
    }
    VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
    mmgr_line_decimal(&words, count, 1u);
    (void)mmgr_line_finish(&words);
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, shape->name, 11u);
    mmgr_line_put_columns(line, cell, 8u);
    growing_route_put(line, &single);
    growing_route_put(line, &given);
    mmgr_line_ch(line, '\n');
    departs[0] = single.value > single.highest;
    departs[1] = given.value > given.highest;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    int constant[2];
    int growing[2];
    mmgr_line_put(line, "  A recurrence read two ways. Route one estimates a single period; route two is passed\n"
                        "  the boundaries. Each is read against its own shuffle of the same values.\n\n"
                        "  sequence   length     margin  null high route1      agree  null high route2  \n");
    growing_row_put(line, &s_constant, constant);
    growing_row_put(line, &s_growing, growing);
    const int disagree = growing[0] != growing[1];
    const int ok = constant[0] && constant[1] && !growing[0] && growing[1] && disagree;
    mmgr_line_put(line, "\n  positive control: the constant recurrence departs on both routes, route one ");
    mmgr_line_put(line, constant[0] ? "yes" : "no");
    mmgr_line_put(line, " and route two ");
    mmgr_line_put(line, constant[1] ? "yes" : "no");
    mmgr_line_put(line, ".\n  the trap: on the growing recurrence route one is ");
    mmgr_line_put(line, growing[0] ? "departing" : "flat");
    mmgr_line_put(line, " and route two is ");
    mmgr_line_put(line, growing[1] ? "departs" : "flat");
    mmgr_line_put(line, ". The single\n  period cannot see a boundary that moves; the supplied partition can.\n"
                        "  two routes, displayed able to disagree: on the growing recurrence they ");
    mmgr_line_put(line, disagree ? "disagree" : "agree");
    mmgr_line_put(line, ". Neither route\n  is the other twice.\n");
    mmgr_line_put(line, ok ? "\n  every control passed.\n" : "\n  a control did not hold; read the rows above.\n");
    return ok ? 0 : 1;
}
