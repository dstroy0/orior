// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pi_tower_main.cu: main
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "pi_tower_internal.h"

static void pi_tower_fill(SimResults *results, const PiTowerTurn &turn, const PiTowerFloors *floors,
                          unsigned int from_bits, unsigned int to_bits, const PiWide &walk_alpha);

int program_main(int count, char **arguments)
{
    // a sim of the device runs on the device alone. On a machine with none it says so and runs no check
    if (!platform_device_required(&count, arguments))
    {
        return 1;
    }
    char line_buffer[SIM_LINE_CAPACITY];
    SimResults results;
    sim_open(&results, line_buffer);
    unsigned int from_bits = PI_TOWER_RESOLUTION_FIRST;
    unsigned int to_bits = PI_TOWER_RESOLUTION_LAST;
    const int single = (count == 2) && pi_tower_resolution(arguments[1], &from_bits);
    const int ranged = (count == 3) && pi_tower_resolution(arguments[1], &from_bits) &&
                       pi_tower_resolution(arguments[2], &to_bits) && (from_bits <= to_bits);
    if (single != 0)
    {
        to_bits = from_bits;
    }
    PiWide deep;
    if ((count == 2) && (single == 0) && (pi_tower_request(arguments[1], &deep) != 0))
    {
        pi_tower_deep(&results, count, arguments, deep);
        return sim_close(&results, "pi tower");
    }
    // 15: pi_tower segment d [digits], d whole or base^exponent and 0 allowed, digits 1 to PI_TOWER_SEGMENT_MAX
    if ((count >= 3) && (count <= 4) &&
        (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = "segment", .ci = EMBED_FALSE)))
    {
        PiWide position = pi_tower_unsigned(0ULL);
        PiWide digits = pi_tower_unsigned(PI_TOWER_SEGMENT_DIGITS);
        const int placed = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[2],
                                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "0", .ci = EMBED_FALSE)) ||
                           (pi_tower_request(arguments[2], &position) != 0);
        const int sized = (count == 3) || ((pi_tower_request(arguments[3], &digits) != 0) &&
                                           (pi_tower_compare(digits, pi_tower_unsigned(PI_TOWER_SEGMENT_MAX)) <= 0));
        if ((placed != 0) && (sized != 0))
        {
            // at max PI_TOWER_SEGMENT_MAX. An unsigned int stores it
            pi_tower_segment_request(&results, count, arguments, position, (unsigned int)pi_tower_word(digits));
            return sim_close(&results, "pi tower");
        }
    }
    if ((count > 1) && (single == 0) && (ranged == 0))
    {
        mmgr_line_put(&results.line,
                      "  usage: pi_tower [n] or pi_tower [from] [to], resolutions 2^1 to 2^1048576 cells; pi_tower "
                      "n\n  past 2^20, n whole or base^exponent, reads the depth-n turn on the engine alone; pi_tower "
                      "segment d [digits]\n  reads that many hex digits (1 to ");
        mmgr_line_decimal(&results.line, PI_TOWER_SEGMENT_MAX, 1u);
        mmgr_line_put(&results.line, ", ");
        mmgr_line_decimal(&results.line, PI_TOWER_SEGMENT_DIGITS, 1u);
        mmgr_line_put(&results.line, " if none) from position d + 1 on the engine\n");
        sim_check(&results, 0, "the request names its resolutions");
        return sim_close(&results, "pi tower");
    }
    // P = 3 n + 64 rounded up to a word, at least the walks' 384
    unsigned int precision = (((3u * to_bits) + 64u + 63u) / 64u) * 64u;
    precision = (precision < PI_TOWER_BITS) ? PI_TOWER_BITS : precision;
    const unsigned long long needed = (3ULL * (precision + PI_TOWER_GUARD)) + 64ULL;
    mmgr_line_put(&results.line, "  resolutions 2^");
    mmgr_line_decimal(&results.line, from_bits, 1u);
    mmgr_line_put(&results.line, " to 2^");
    mmgr_line_decimal(&results.line, to_bits, 1u);
    mmgr_line_put(&results.line, " cells, the turn computed to ");
    mmgr_line_decimal(&results.line, precision, 1u);
    mmgr_line_put(&results.line, " bits, in an exact width of ");
    mmgr_line_decimal(&results.line, (unsigned long long)ORIOR_EXACT_BITS, 1u);
    mmgr_line_put(&results.line, " bits\n");
    if (needed > (unsigned long long)ORIOR_EXACT_BITS)
    {
        unsigned long long limbs = 1ULL;
        while ((limbs * 32ULL) < needed)
        {
            limbs *= 2ULL;
        }
        mmgr_line_put(&results.line, "  the turn needs an exact width of ");
        mmgr_line_decimal(&results.line, needed, 1u);
        mmgr_line_put(&results.line, " bits: run with SIM_EXACT_LIMBS=");
        mmgr_line_decimal(&results.line, limbs, 1u);
        mmgr_line_ch(&results.line, '\n');
        sim_check(&results, 0, "the exact width fits the turn the resolutions request");
        return sim_close(&results, "pi tower");
    }
    PiTowerTurn turn;
    PiWide pi_low;
    PiWide pi_high;
    if (pi_tower_bracket(&results, precision, &turn.multiplier, &pi_low, &pi_high) == 0)
    {
        return sim_close(&results, "pi tower");
    }
    pi_tower_arc(&results, pi_low, pi_high, precision + PI_TOWER_GUARD);
    turn.modulus = pi_tower_power_two(precision);
    turn.precision = precision;
    turn.range = ((to_bits + PI_TOWER_RECORD_MARGIN) > PI_TOWER_RECORD_BITS) ? (to_bits + PI_TOWER_RECORD_MARGIN)
                                                                             : PI_TOWER_RECORD_BITS;
    turn.lowest_count = pi_tower_records(turn, 1, &turn.lowest);
    turn.highest_count = pi_tower_records(turn, 0, &turn.highest);
    // the walks' turn, floor(alpha 2^384): a floor of a floor is the floor
    const PiWide walk_alpha = pi_tower_quotient(turn.multiplier, pi_tower_power_two(precision - PI_TOWER_BITS));
    PiTowerFloors floors;
    pi_tower_floors(&results, turn, &floors);
    pi_tower_residues(&results, walk_alpha, &floors);
    pi_tower_golden(&results, turn, &floors);
    pi_tower_billiard(&results, walk_alpha, &floors);
    pi_tower_fill(&results, turn, &floors, from_bits, to_bits, walk_alpha);
    pi_tower_engine(&results, count, arguments, turn, to_bits);
    pi_tower_given(floors.quotient);
    pi_tower_given(floors.denominator);
    pi_tower_given(turn.highest);
    pi_tower_given(turn.lowest);
    return sim_close(&results, "pi tower");
}

// 4, 5 and 6. At each resolution, the step that fills the boundary: the least count of steps whose points touch every
// cell. The three gap test finds it, as the count goes up by twice and back down by half
static void pi_tower_fill(SimResults *results, const PiTowerTurn &turn, const PiTowerFloors *floors,
                          unsigned int from_bits, unsigned int to_bits, const PiWide &walk_alpha)
{
    const PiWide one = pi_tower_unsigned(1ULL);
    const PiWide two = pi_tower_unsigned(2ULL);
    int certain = 1;
    int walked = 1;
    int touched = 1;
    int found_home = 1;
    unsigned int same_period = 0u;
    unsigned int walks = 0u;
    const unsigned int walks_expected =
        (from_bits > PI_TOWER_WALK_MAX)
            ? 0u
            : (((to_bits < PI_TOWER_WALK_MAX) ? to_bits : PI_TOWER_WALK_MAX) - from_bits + 1u);
    mmgr_line_put(&results->line, "  2^k cells: the step that fills the boundary, its ratio to the cells, the last "
                                  "cell filled as a place on the circle, and the floor it fills on\n");
    for (unsigned int bits = from_bits; bits <= to_bits; bits += 1u)
    {
        const PiWide cells = pi_tower_power_two(bits);
        const PiWide cell = pi_tower_power_two(turn.precision - bits);
        PiWide covering = cells;
        PiWide short_of = pi_tower_difference(cells, one);
        while (pi_tower_covered(turn, cell, covering) == 0)
        {
            short_of = covering;
            covering = pi_tower_product(covering, two);
        }
        while (pi_tower_compare(pi_tower_difference(covering, short_of), one) > 0)
        {
            const PiWide middle = pi_tower_quotient(pi_tower_sum(covering, short_of), two);
            if (pi_tower_covered(turn, cell, middle) != 0)
            {
                covering = middle;
            }
            else
            {
                short_of = middle;
            }
        }
        const PiWide fill = pi_tower_difference(covering, one);
        const PiWide place = pi_tower_remainder(pi_tower_product(turn.multiplier, fill), turn.modulus);
        const PiWide last = pi_tower_quotient(place, cell);

        // cell 0 etched again: the least step after the fill whose place is below one cell
        PiWide home;
        const int homed = pi_tower_first_hit_from(turn.multiplier, turn.modulus, covering, pi_tower_unsigned(0ULL),
                                                  pi_tower_difference(cell, one), &home);
        found_home = found_home && homed;
        // and the fill's last cell etched again after that: the second run's close
        PiWide closing;
        const PiWide closing_low = pi_tower_product(last, cell);
        const int closed = (homed != 0) &&
                           pi_tower_first_hit_from(turn.multiplier, turn.modulus, pi_tower_sum(home, one), closing_low,
                                                   pi_tower_difference(pi_tower_sum(closing_low, cell), one), &closing);
        found_home = found_home && closed;
        const PiWide range = (closed != 0) ? pi_tower_sum(closing, one) : covering;

        // The integer turn is the real one on every step below range. The real place of step n lies in (n A, n A + n).
        // That crosses into the next cell only where (n A mod cell) > cell - n
        PiWide unsure;
        const PiWide multiplier = pi_tower_remainder(turn.multiplier, cell);
        const int wanders = pi_tower_first_hit(multiplier, cell, pi_tower_sum(pi_tower_difference(cell, range), one),
                                               pi_tower_difference(cell, one), &unsure) &&
                            (pi_tower_compare(unsure, range) < 0);
        certain = certain && (wanders == 0);

        PiWide first;
        const PiWide low = pi_tower_product(last, cell);
        touched = touched &&
                  pi_tower_first_hit(turn.multiplier, turn.modulus, low,
                                     pi_tower_difference(pi_tower_sum(low, cell), one), &first) &&
                  (pi_tower_compare(first, fill) == 0);

        // the last floor whose q_j is at max the fill, from floor 0. The q_j rise, and a binary search finds it
        unsigned int below = 1u;
        unsigned int above = floors->count;
        while (below < above)
        {
            const unsigned int middle = below + ((above - below) / 2u);
            if (pi_tower_compare(floors->denominator[middle], fill) <= 0)
            {
                below = middle + 1u;
            }
            else
            {
                above = middle;
            }
        }
        const unsigned int level = below - 1u;
        mmgr_line_put(&results->line, "    2^");
        mmgr_line_decimal(&results->line, bits, 1u);
        mmgr_line_put(&results->line, "  step ");
        pi_tower_print_exponent(&results->line, fill, one);
        mmgr_line_put(&results->line, " = ");
        pi_tower_print_decimal(&results->line, fill);
        mmgr_line_put(&results->line, "  x");
        sim_ratio_print(&results->line, &fill, &cells, 4u);
        mmgr_line_put(&results->line, "  last cell at ");
        sim_ratio_print(&results->line, &last, &cells, 12u);
        mmgr_line_put(&results->line, "  floor ");
        mmgr_line_decimal(&results->line, level, 1u);
        if ((level + 1u) < floors->count)
        {
            mmgr_line_put(&results->line, " (a ");
            pi_tower_print_decimal(&results->line, floors->quotient[level + 1u]);
            mmgr_line_ch(&results->line, ')');
        }
        if (homed != 0)
        {
            mmgr_line_put(&results->line, "  cell 0 again at step ");
            pi_tower_print_decimal(&results->line, home);
            mmgr_line_put(&results->line, ", ");
            pi_tower_print_decimal(&results->line, pi_tower_difference(home, fill));
            mmgr_line_put(&results->line, " after the fill");
        }
        if (closed != 0)
        {
            const PiWide second = pi_tower_difference(closing, home);
            const int order = pi_tower_compare(second, fill);
            mmgr_line_put(&results->line, "; the last cell again at step ");
            pi_tower_print_decimal(&results->line, closing);
            mmgr_line_put(&results->line, ", ");
            pi_tower_print_decimal(&results->line, second);
            mmgr_line_put(&results->line, " after cell 0: ");
            if (order == 0)
            {
                mmgr_line_put(&results->line, "the same period");
                same_period += 1u;
            }
            else
            {
                pi_tower_print_decimal(&results->line, (order < 0) ? pi_tower_difference(fill, second)
                                                                   : pi_tower_difference(second, fill));
                mmgr_line_put(&results->line, (order < 0) ? " shorter" : " longer");
            }
        }
        if (bits <= PI_TOWER_WALK_MAX)
        {
            unsigned long long walked_last = 0ULL;
            unsigned long long stall = 0ULL;
            unsigned long long again = 0ULL;
            unsigned long long walked_home = 0ULL;
            unsigned long long walked_closing = 0ULL;
            const unsigned long long walked_fill =
                pi_tower_walk(walk_alpha, bits, &walked_last, &stall, &again, &walked_home, &walked_closing);
            walked = walked && (walked_fill == pi_tower_word(fill)) && (walked_last == pi_tower_word(last)) &&
                     (closed != 0) && (walked_home == pi_tower_word(home)) &&
                     (walked_closing == pi_tower_word(closing));
            walks += 1u;
            mmgr_line_put(&results->line, "  walked ");
            mmgr_line_decimal(&results->line, walked_fill, 1u);
            mmgr_line_put(&results->line, ", longest stall ");
            mmgr_line_decimal(&results->line, stall, 1u);
            mmgr_line_put(&results->line, ", etched again by ");
            mmgr_line_decimal(&results->line, again, 1u);
        }
        mmgr_line_ch(&results->line, '\n');
        sim_flush(results);
    }
    sim_check(results, certain,
              "the integer turn lands in the real turn's cell on every step searched, at every resolution");
    sim_check(results, walked && (walks == walks_expected),
              "the step, the last cell and cell 0's next etch read from the floors equal a walk of every step, at "
              "every resolution requested up to 2^24 cells");
    sim_check(results, found_home,
              "at every resolution cell 0 is etched again after the fill, then the fill's last cell, at steps the "
              "floors name");
    sim_check(results, g_pi_tower_records_short == 0, "every count searched is within the records' range");
    mmgr_line_put(&results->line,
                  "  the second run, cell 0 to the first run's last cell, has the first run's period at ");
    mmgr_line_decimal(&results->line, same_period, 1u);
    mmgr_line_put(&results->line, " of ");
    mmgr_line_decimal(&results->line, (to_bits - from_bits) + 1u, 1u);
    mmgr_line_put(&results->line, " resolutions\n");
    sim_flush(results);
    sim_check(results, touched, "at every resolution the last cell's first touch is the step that fills the boundary");
    sim_check(results, g_pi_tower_error == 0, "no exact operation outgrew the width");
}
