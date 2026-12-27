// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pi_tower.cu: main
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/platform/platform_device.h"
#include "pi_tower_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

static int pi_tower_first_hit(PiWide multiplier, PiWide modulus, PiWide low, PiWide high, PiWide *step);

static int pi_tower_first_hit_from(const PiWide &multiplier, const PiWide &modulus, const PiWide &from,
                                   const PiWide &low, const PiWide &high, PiWide *step);

static int pi_tower_hit_between(const PiWide &multiplier, const PiWide &modulus, const PiWide &from, const PiWide &to,
                                const PiWide &low, const PiWide &high);

static PiWide pi_tower_arctan(unsigned long long x, unsigned int bits, unsigned long long *terms);

static void *pi_tower_taken(unsigned long long count, unsigned long long size, int ephemeral);

static unsigned int pi_tower_euclid_bound(unsigned int bits);

static unsigned int pi_tower_records(const PiTowerTurn &turn, int lowest, PiTowerRecord **records);

static int pi_tower_covered(const PiTowerTurn &turn, const PiWide &cell, const PiWide &count);

static int pi_tower_bracket(SimResults *results, unsigned int precision, PiWide *alpha, PiWide *low, PiWide *high);

static void pi_tower_floors(SimResults *results, const PiTowerTurn &turn, PiTowerFloors *floors);

static void pi_tower_golden(SimResults *results, const PiTowerTurn &turn, const PiTowerFloors *floors);

static void pi_tower_stop(int signal_number);

static int pi_tower_bbp_sum(SimResults *results, PiTowerBbp *bbp, int report, PiTowerBbpRun *run);

static unsigned int pi_tower_bbp_certified(const PiTowerBbp *bbp, const PiWide &sum);

static void pi_tower_bbp_hex(const PiTowerBbp *bbp, const PiWide &sum, unsigned int digits, char *hex, embed_word room);

static void pi_tower_bbp_print(SimResults *results, const PiTowerBbp *bbp, const PiTowerBbpRun *run,
                               unsigned int certified);

static unsigned long long pi_tower_bbp_lanes(void);

static PiWide pi_tower_depth_position(const PiWide &depth, unsigned int *window);

static unsigned long long pi_tower_bbp_cell(const PiTowerBbp *bbp, const PiWide &sum, unsigned int window);

static void pi_tower_segment_request(SimResults *results, int count, char **arguments, const PiWide &position,
                                     unsigned int digits);

static void pi_tower_engine(SimResults *results, int count, char **arguments, const PiTowerTurn &turn,
                            unsigned int depth);

static void pi_tower_deep(SimResults *results, int count, char **arguments, const PiWide &depth);

static int pi_tower_request(const char *text, PiWide *value);

static int pi_tower_resolution(const char *text, unsigned int *bits);

static int s_pi_tower_error = 0;

// set where a search requests a record past the range of the records
static int s_pi_tower_records_short = 0;

// set by an interrupt: the run stops after the sweep it is in and reports how far it reached
static embed_atomic_u32 s_pi_tower_stopped;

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
    sim_check(results, s_pi_tower_records_short == 0, "every count searched is within the records' range");
    mmgr_line_put(&results->line,
                  "  the second run, cell 0 to the first run's last cell, has the first run's period at ");
    mmgr_line_decimal(&results->line, same_period, 1u);
    mmgr_line_put(&results->line, " of ");
    mmgr_line_decimal(&results->line, (to_bits - from_bits) + 1u, 1u);
    mmgr_line_put(&results->line, " resolutions\n");
    sim_flush(results);
    sim_check(results, touched, "at every resolution the last cell's first touch is the step that fills the boundary");
    sim_check(results, s_pi_tower_error == 0, "no exact operation outgrew the width");
}

// Exact arithmetic and first hits

static void pi_tower_took(OriorExactStatus status)
{
    if (status != ORIOR_EXACT_OK)
    {
        s_pi_tower_error = 1;
    }
}

PiWide pi_tower_unsigned(unsigned long long number)
{
    PiWide value;
    sim_exact_unsigned(&value, number);
    return value;
}

PiWide pi_tower_power_two(unsigned int bits)
{
    PiWide value;
    orior_exact_zero(&value);
    value.limb[bits / 32u] = 1u << (bits % 32u);
    value.sign = 1;
    return value;
}

PiWide pi_tower_sum(const PiWide &left, const PiWide &right)
{
    PiWide value;
    orior_exact_zero(&value);
    pi_tower_took(orior_exact_add(&left, &right, &value));
    return value;
}

PiWide pi_tower_difference(const PiWide &left, const PiWide &right)
{
    PiWide value;
    orior_exact_zero(&value);
    pi_tower_took(orior_exact_subtract(&left, &right, &value));
    return value;
}

PiWide pi_tower_product(const PiWide &left, const PiWide &right)
{
    PiWide value;
    orior_exact_zero(&value);
    pi_tower_took(orior_exact_multiply(&left, &right, &value));
    return value;
}

// the floor of a quotient of two non-negative integers
PiWide pi_tower_quotient(const PiWide &numerator, const PiWide &divisor)
{
    PiWide quotient;
    PiWide remainder;
    orior_exact_zero(&quotient);
    orior_exact_zero(&remainder);
    pi_tower_took(orior_exact_divide(&numerator, &divisor, &quotient, &remainder));
    return quotient;
}

PiWide pi_tower_remainder(const PiWide &numerator, const PiWide &divisor)
{
    PiWide quotient;
    PiWide remainder;
    orior_exact_zero(&quotient);
    orior_exact_zero(&remainder);
    pi_tower_took(orior_exact_divide(&numerator, &divisor, &quotient, &remainder));
    return remainder;
}

int pi_tower_compare(const PiWide &left, const PiWide &right)
{
    return orior_exact_compare(&left, &right);
}

// the low 64 bits
unsigned long long pi_tower_word(const PiWide &value)
{
    return ((unsigned long long)value.limb[1] << 32u) | (unsigned long long)value.limb[0];
}

// the least x >= 0 with low <= (multiplier . x mod modulus) <= high, for low <= high < modulus; 0 where there is
// none. Where no multiple of the multiplier lands in the window, x wraps y times. Then y is the least hit of the window
// reflected into the rotation one floor down, modulus mod multiplier on multiplier: Euclid's descent.
static int pi_tower_first_hit(PiWide multiplier, PiWide modulus, PiWide low, PiWide high, PiWide *step)
{
    const PiWide one = pi_tower_unsigned(1ULL);
    // Each level is a step of Euclid's algorithm on the multiplier and the modulus, in a cell of the temporary tier. A
    // multiplier above the modulus adds one step
    const unsigned int multiplier_bits = pi_tower_bit_length(multiplier);
    const unsigned int modulus_bits = pi_tower_bit_length(modulus);
    const unsigned int bound =
        pi_tower_euclid_bound((multiplier_bits > modulus_bits) ? multiplier_bits : modulus_bits) + 1u;
    PiTowerLevel *const levels = (PiTowerLevel *)pi_tower_taken(bound, EMBED_SIZEOF(PiTowerLevel), 1);
    unsigned int depth = 0u;
    PiWide found;
    for (;;)
    {
        if (low.sign == 0)
        {
            found = pi_tower_unsigned(0ULL);
            break;
        }
        if (multiplier.sign == 0)
        {
            pi_tower_given(levels);
            return 0;
        }
        const PiWide least = pi_tower_quotient(pi_tower_sum(low, pi_tower_difference(multiplier, one)), multiplier);
        if (pi_tower_compare(pi_tower_product(multiplier, least), high) <= 0)
        {
            found = least;
            break;
        }
        if (depth == bound)
        {
            pi_tower_refused("the descent passes Lame's bound on its levels");
        }
        levels[depth].multiplier = multiplier;
        levels[depth].modulus = modulus;
        levels[depth].low = low;
        depth += 1u;
        const PiWide next_multiplier = pi_tower_remainder(modulus, multiplier);
        const PiWide next_low = pi_tower_difference(multiplier, pi_tower_remainder(high, multiplier));
        const PiWide next_high = pi_tower_difference(multiplier, pi_tower_remainder(low, multiplier));
        modulus = multiplier;
        multiplier = next_multiplier;
        low = next_low;
        high = next_high;
    }
    for (unsigned int at = depth; at > 0u; at -= 1u)
    {
        const PiTowerLevel &level = levels[at - 1u];
        const PiWide range = pi_tower_sum(level.low, pi_tower_product(level.modulus, found));
        found = pi_tower_quotient(pi_tower_sum(range, pi_tower_difference(level.multiplier, one)), level.multiplier);
    }
    pi_tower_given(levels);
    *step = found;
    return 1;
}

// the least x >= from with low <= (multiplier . x mod modulus) <= high; 0 where there is none
static int pi_tower_first_hit_from(const PiWide &multiplier, const PiWide &modulus, const PiWide &from,
                                   const PiWide &low, const PiWide &high, PiWide *step)
{
    const PiWide start = pi_tower_remainder(pi_tower_product(multiplier, from), modulus);
    const PiWide shifted_low = pi_tower_remainder(pi_tower_difference(pi_tower_sum(low, modulus), start), modulus);
    const PiWide shifted_high = pi_tower_remainder(pi_tower_difference(pi_tower_sum(high, modulus), start), modulus);
    if (pi_tower_compare(shifted_low, shifted_high) > 0)
    {
        // the window wraps past 0, and x = from is in it
        *step = from;
        return 1;
    }
    PiWide later;
    if (pi_tower_first_hit(multiplier, modulus, shifted_low, shifted_high, &later) == 0)
    {
        return 0;
    }
    *step = pi_tower_sum(from, later);
    return 1;
}

// whether some x in [from, to) has low <= (multiplier . x mod modulus) <= high
static int pi_tower_hit_between(const PiWide &multiplier, const PiWide &modulus, const PiWide &from, const PiWide &to,
                                const PiWide &low, const PiWide &high)
{
    if (pi_tower_compare(from, to) >= 0)
    {
        return 0;
    }
    const PiWide start = pi_tower_remainder(pi_tower_product(multiplier, from), modulus);
    const PiWide shifted_low = pi_tower_remainder(pi_tower_difference(pi_tower_sum(low, modulus), start), modulus);
    const PiWide shifted_high = pi_tower_remainder(pi_tower_difference(pi_tower_sum(high, modulus), start), modulus);
    if (pi_tower_compare(shifted_low, shifted_high) > 0)
    {
        // the window wraps past 0, and x = from is in it
        return 1;
    }
    PiWide step;
    if (pi_tower_first_hit(multiplier, modulus, shifted_low, shifted_high, &step) == 0)
    {
        return 0;
    }
    return pi_tower_compare(pi_tower_sum(from, step), to) < 0;
}

// 2^bits . arctan(1 / x) within terms + 1: the series with signs in turn, each term floored
static PiWide pi_tower_arctan(unsigned long long x, unsigned int bits, unsigned long long *terms)
{
    const PiWide square = pi_tower_unsigned(x * x);
    PiWide power = pi_tower_quotient(pi_tower_power_two(bits), pi_tower_unsigned(x));
    PiWide total = pi_tower_unsigned(0ULL);
    unsigned long long index = 0ULL;
    *terms = 0ULL;
    while (power.sign != 0)
    {
        const PiWide term = pi_tower_quotient(power, pi_tower_unsigned((2ULL * index) + 1ULL));
        total = ((index & 1ULL) == 0ULL) ? pi_tower_sum(total, term) : pi_tower_difference(total, term);
        *terms += 1ULL;
        power = pi_tower_quotient(power, square);
        index += 1ULL;
    }
    return total;
}

// Cells, partial quotients, records and floors

// the run ended with `why`, as a table passes its bound or the pool gives no cell
void pi_tower_refused(const char *why)
{
    static const char s_head[] = "pi_tower: ";
    platform_terminal_write(1, s_head, (unsigned long long)(EMBED_SIZEOF(s_head) - 1u));
    platform_terminal_write(
        1, why,
        (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = why, .cap = PLATFORM_TEXT_TO_TERMINATOR));
    platform_terminal_write(1, "\n", 1ULL);
    platform_process_ended(2);
}

// A cell of `count` elements of `size` bytes, on the temporary tier where `ephemeral` is 1 and on the persistent tier
// where it is 0. The run ends where the pool gives no cell [RETURNS OWNERSHIP]
static void *pi_tower_taken(unsigned long long count, unsigned long long size, int ephemeral)
{
    void *const cell = platform_cell_taken(count * size, (unsigned int)platform_place_g_program_owner, ephemeral);
    if (cell == EMBED_NULL)
    {
        pi_tower_refused("the pool gave no cell");
    }
    return cell;
}

// a cell that pi_tower_taken gave, given back [TAKES OWNERSHIP]
void pi_tower_given(void *cell)
{
    platform_cell_released(cell, (unsigned int)platform_place_g_program_owner);
}

// The steps of Euclid's algorithm on a pair below 2^bits, at max. Lame's bound puts them below 1.45 bits + 2, and
// 3 bits / 2 + 2 is above that
static unsigned int pi_tower_euclid_bound(unsigned int bits)
{
    return ((3u * bits) / 2u) + 2u;
}

// Pi's continued fraction's partial quotients after the 3, from numerator / denominator below 1, into `quotients`,
// which holds pi_tower_euclid_bound of the denominator's bits. The answer is their count
static unsigned int pi_tower_partial_quotients(const PiWide &numerator, const PiWide &denominator, PiWide *quotients)
{
    unsigned int count = 0u;
    PiWide top = denominator;
    PiWide bottom = numerator;
    while (bottom.sign != 0)
    {
        quotients[count] = pi_tower_quotient(top, bottom);
        count += 1u;
        const PiWide rest = pi_tower_remainder(top, bottom);
        top = bottom;
        bottom = rest;
    }
    return count;
}

// The record after the record at `place`: the first step at which the turn is lower (or higher) than at `place`. The
// answer is 0 where no step reaches it or the step passes 2^turn.range
static int pi_tower_record_next(const PiTowerTurn &turn, int lowest, const PiWide &place, PiTowerRecord *record)
{
    const PiWide one = pi_tower_unsigned(1ULL);
    PiWide step;
    int found = 0;
    if (lowest != 0)
    {
        found = (pi_tower_compare(place, one) > 0) &&
                pi_tower_first_hit(turn.multiplier, turn.modulus, one, pi_tower_difference(place, one), &step);
    }
    else
    {
        const PiWide top = pi_tower_difference(turn.modulus, one);
        found = (pi_tower_compare(place, top) < 0) &&
                pi_tower_first_hit(turn.multiplier, turn.modulus, pi_tower_sum(place, one), top, &step);
    }
    if ((found == 0) || (pi_tower_compare(step, pi_tower_power_two(turn.range)) > 0))
    {
        return 0;
    }
    record->step = step;
    record->place = pi_tower_remainder(pi_tower_product(turn.multiplier, step), turn.modulus);
    return 1;
}

// The steps at which the turn is lower (or higher) than at every step since 1, to 2^turn.range. They go in one cell of
// the persistent tier that `records` names, as the turn holds them for the whole run. The call counts the records
// first, then takes the cell at that count and fills it. The answer is the count [RETURNS OWNERSHIP]
static unsigned int pi_tower_records(const PiTowerTurn &turn, int lowest, PiTowerRecord **records)
{
    PiTowerRecord record;
    record.step = pi_tower_unsigned(1ULL);
    record.place = pi_tower_remainder(turn.multiplier, turn.modulus);
    const PiTowerRecord first = record;
    unsigned int count = 1u;
    while (pi_tower_record_next(turn, lowest, record.place, &record) != 0)
    {
        count += 1u;
    }
    PiTowerRecord *const filled = (PiTowerRecord *)pi_tower_taken(count, EMBED_SIZEOF(PiTowerRecord), 0);
    filled[0] = first;
    for (unsigned int at = 1u; at < count; at += 1u)
    {
        (void)pi_tower_record_next(turn, lowest, filled[at - 1u].place, &filled[at]);
    }
    *records = filled;
    return count;
}

// The record at the last record step below count, or the first record where none is below it. The steps rise through
// the records, and a binary search finds it
static const PiTowerRecord &pi_tower_record_before(const PiTowerRecord *records, unsigned int records_count,
                                                   const PiWide &count)
{
    unsigned int low = 0u;
    unsigned int high = records_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (pi_tower_compare(records[middle].step, count) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return records[(low > 0u) ? (low - 1u) : 0u];
}

// Whether the steps 0 .. count - 1 touch every cell of width cell. The count points cut the circle into count gaps of
// at max three lengths (Sos). Let u and v be the lowest and highest located steps below count. The point after point
// i is i + u where i < count - u, i - v where i >= v, and i + u - v between. A gap from p contains a whole empty cell
// exactly where (p mod cell) + gap >= 2 cell. The turn by A mod cell on cell gives p mod cell.
static int pi_tower_covered(const PiTowerTurn &turn, const PiWide &cell, const PiWide &count)
{
    if (pi_tower_compare(count, pi_tower_power_two(turn.range)) > 0)
    {
        // a record past the range can be below count, and the sim does not know the gaps
        s_pi_tower_records_short = 1;
    }
    const PiTowerRecord &lowest = pi_tower_record_before(turn.lowest, turn.lowest_count, count);
    const PiTowerRecord &highest = pi_tower_record_before(turn.highest, turn.highest_count, count);
    const PiWide zero = pi_tower_unsigned(0ULL);
    const PiWide one = pi_tower_unsigned(1ULL);
    const PiWide two_cells = pi_tower_sum(cell, cell);
    const PiWide multiplier = pi_tower_remainder(turn.multiplier, cell);
    const PiWide rising = lowest.place;
    const PiWide falling = pi_tower_difference(turn.modulus, highest.place);
    const PiWide split = pi_tower_difference(count, lowest.step);
    const PiWide from[3] = {zero, highest.step, split};
    const PiWide to[3] = {split, count, highest.step};
    const PiWide gaps[3] = {rising, falling, pi_tower_sum(rising, falling)};
    for (unsigned int type = 0u; type < 3u; type += 1u)
    {
        if ((pi_tower_compare(from[type], to[type]) >= 0) || (pi_tower_compare(gaps[type], cell) <= 0))
        {
            continue;
        }
        if (pi_tower_compare(gaps[type], two_cells) >= 0)
        {
            return 0;
        }
        if (pi_tower_hit_between(multiplier, cell, from[type], to[type], pi_tower_difference(two_cells, gaps[type]),
                                 pi_tower_difference(cell, one)))
        {
            return 0;
        }
    }
    return 1;
}

// The parts of 18 decimal digits of a value at the exact width, at max. Each part takes more than 59 bits of the value
#define PI_TOWER_DECIMAL_PARTS ((unsigned int)(ORIOR_EXACT_BITS / 59ULL) + 2u)

void pi_tower_print_decimal(VerbaLinea *line, PiWide value)
{
    static unsigned long long s_parts[PI_TOWER_DECIMAL_PARTS];
    const PiWide chunk = pi_tower_unsigned(1000000000000000000ULL);
    unsigned int count = 0u;
    do
    {
        s_parts[count] = pi_tower_word(pi_tower_remainder(value, chunk));
        count += 1u;
        value = pi_tower_quotient(value, chunk);
    } while (value.sign != 0);
    mmgr_line_decimal(line, s_parts[count - 1u], 1u);
    for (unsigned int at = count - 1u; at > 0u; at -= 1u)
    {
        mmgr_line_decimal(line, s_parts[at - 1u], 18u);
    }
}

// numerator / denominator in exponent notation, four significant digits
void pi_tower_print_exponent(VerbaLinea *line, PiWide numerator, PiWide denominator)
{
    if (numerator.sign == 0)
    {
        mmgr_line_ch(line, '0');
        return;
    }
    const PiWide ten = pi_tower_unsigned(10ULL);
    long long exponent = 0LL;
    while (pi_tower_compare(numerator, pi_tower_product(denominator, ten)) >= 0)
    {
        denominator = pi_tower_product(denominator, ten);
        exponent += 1LL;
    }
    while (pi_tower_compare(numerator, denominator) < 0)
    {
        numerator = pi_tower_product(numerator, ten);
        exponent -= 1LL;
    }
    const unsigned long long digits =
        pi_tower_word(pi_tower_quotient(pi_tower_product(numerator, pi_tower_unsigned(1000ULL)), denominator));
    mmgr_line_decimal(line, digits / 1000ULL, 1u);
    mmgr_line_ch(line, '.');
    mmgr_line_decimal(line, digits % 1000ULL, 3u);
    mmgr_line_ch(line, 'e');
    mmgr_line_decimal_signed(line, exponent);
}

// pi 2^(precision + PI_TOWER_GUARD) strictly between low and high by Machin's formula. Also A = floor(alpha
// 2^precision) where both ends agree on it; 0 where they do not
static int pi_tower_machin(unsigned int precision, PiWide *alpha, PiWide *low, PiWide *high, unsigned long long *terms)
{
    const unsigned int bits = precision + PI_TOWER_GUARD;
    unsigned long long fifth_terms = 0ULL;
    unsigned long long far_terms = 0ULL;
    const PiWide fifth = pi_tower_arctan(5ULL, bits, &fifth_terms);
    const PiWide far = pi_tower_arctan(239ULL, bits, &far_terms);
    const PiWide middle = pi_tower_difference(pi_tower_product(fifth, pi_tower_unsigned(16ULL)),
                                              pi_tower_product(far, pi_tower_unsigned(4ULL)));
    const PiWide spread = pi_tower_unsigned((16ULL * (fifth_terms + 1ULL)) + (4ULL * (far_terms + 1ULL)));
    *low = pi_tower_difference(middle, spread);
    *high = pi_tower_sum(middle, spread);
    *terms = fifth_terms + far_terms;
    const PiWide guard = pi_tower_power_two(PI_TOWER_GUARD);
    const PiWide below = pi_tower_quotient(*low, guard);
    const PiWide above = pi_tower_quotient(*high, guard);
    *alpha = pi_tower_difference(below, pi_tower_product(pi_tower_unsigned(3ULL), pi_tower_power_two(precision)));
    return pi_tower_compare(below, above) == 0;
}

// 1. pi bracketed: A = floor(alpha 2^precision), and pi 2^(precision + PI_TOWER_GUARD) strictly between low and high
static int pi_tower_bracket(SimResults *results, unsigned int precision, PiWide *alpha, PiWide *low, PiWide *high)
{
    const unsigned int bits = precision + PI_TOWER_GUARD;
    unsigned long long terms = 0ULL;
    const int agree = pi_tower_machin(precision, alpha, low, high, &terms);
    const unsigned long long leading = pi_tower_word(pi_tower_quotient(*alpha, pi_tower_power_two(precision - 64u)));
    mmgr_line_put(&results->line, "  pi by Machin's formula at ");
    mmgr_line_decimal(&results->line, bits, 1u);
    mmgr_line_put(&results->line, " bits, ");
    mmgr_line_decimal(&results->line, terms, 1u);
    mmgr_line_put(&results->line, " terms; after the point it begins 0x");
    for (unsigned int nibble = 16u; nibble > 0u; nibble -= 1u)
    {
        mmgr_line_ch(&results->line, "0123456789ABCDEF"[(leading >> (4u * (nibble - 1u))) & 15ULL]);
    }
    mmgr_line_ch(&results->line, '\n');
    sim_check(results, agree,
              "floor(pi 2^P) is one integer at both ends of Machin's bracket, at the turn's precision P");
    sim_check(results, leading == PI_TOWER_PUBLISHED_BITS, "pi's first 64 bits after the point are 0x243F6A8885A308D3");
    return agree;
}

// The closest returns of the turn to 2^PI_TOWER_RECORD_BITS steps, at max. The step of each return is at least the sum
// of the two steps before it. The steps thus grow at least as Fibonacci's numbers do
#define PI_TOWER_RETURNS_MAX ((4u * PI_TOWER_RECORD_BITS) + 4u)

// 2 and 3. The floors: pi's partial quotients and convergents, and the turn's closest returns. The floors go in two
// cells of the persistent tier, taken at the count that the bracket certifies: the run reads them to its end
static void pi_tower_floors(SimResults *results, const PiTowerTurn &turn, PiTowerFloors *floors)
{
    const unsigned long long published[PI_TOWER_PUBLISHED_FLOORS] = {7ULL, 15ULL, 1ULL, 292ULL, 1ULL,  1ULL, 1ULL,
                                                                     2ULL, 1ULL,  3ULL, 1ULL,   14ULL, 2ULL, 1ULL,
                                                                     1ULL, 2ULL,  2ULL, 2ULL,   2ULL,  1ULL, 84ULL};
    const PiWide one = pi_tower_unsigned(1ULL);
    const unsigned int bound_quotients = pi_tower_euclid_bound(pi_tower_bit_length(turn.modulus));
    PiWide *const lower = (PiWide *)pi_tower_taken(bound_quotients, EMBED_SIZEOF(PiWide), 1);
    PiWide *const upper = (PiWide *)pi_tower_taken(bound_quotients, EMBED_SIZEOF(PiWide), 1);
    const unsigned int lower_count = pi_tower_partial_quotients(turn.multiplier, turn.modulus, lower);
    const unsigned int upper_count =
        pi_tower_partial_quotients(pi_tower_sum(turn.multiplier, one), turn.modulus, upper);
    unsigned int common = 0u;
    while ((common < lower_count) && (common < upper_count) && (pi_tower_compare(lower[common], upper[common]) == 0))
    {
        common += 1u;
    }
    // the last shared quotient can differ between the two expansions of a rational endpoint. The bracket does not
    // certify it
    const unsigned int certified = (common > 0u) ? (common - 1u) : 0u;
    int agree = certified >= PI_TOWER_PUBLISHED_FLOORS;
    for (unsigned int at = 0u; (at < PI_TOWER_PUBLISHED_FLOORS) && (at < certified); at += 1u)
    {
        agree = agree && (pi_tower_compare(lower[at], pi_tower_unsigned(published[at])) == 0);
    }
    floors->count = certified + 1u;
    floors->denominator = (PiWide *)pi_tower_taken(floors->count, EMBED_SIZEOF(PiWide), 0);
    floors->quotient = (PiWide *)pi_tower_taken(floors->count, EMBED_SIZEOF(PiWide), 0);
    PiWide before = pi_tower_unsigned(0ULL);
    PiWide denominator = one;
    floors->denominator[0] = denominator;
    floors->quotient[0] = pi_tower_unsigned(0ULL);
    for (unsigned int at = 0u; at < certified; at += 1u)
    {
        const PiWide next = pi_tower_sum(pi_tower_product(lower[at], denominator), before);
        before = denominator;
        denominator = next;
        floors->denominator[at + 1u] = denominator;
        floors->quotient[at + 1u] = lower[at];
    }
    mmgr_line_put(&results->line, "  ");
    mmgr_line_decimal(&results->line, certified, 1u);
    mmgr_line_put(&results->line, " floors certified by the bracket: pi = [3; ");
    for (unsigned int at = 0u; (at < certified) && (at < 40u); at += 1u)
    {
        mmgr_line_decimal(&results->line, pi_tower_word(lower[at]), 1u);
        mmgr_line_put(&results->line, (at + 1u < certified) ? ", " : "]\n");
    }
    if (certified > 40u)
    {
        mmgr_line_put(&results->line, "...]\n");
    }
    pi_tower_given(upper);
    pi_tower_given(lower);
    sim_check(results, agree,
              "the certified floors begin 7, 15, 1, 292, 1, 1, 1, 2, 1, 3, 1, 14, 2, 1, 1, 2, 2, 2, 2, 1, 84");
    sim_flush(results);

    // the closest returns: records of the distance to the start, by first hits from both sides
    const PiWide bound = pi_tower_power_two(PI_TOWER_RECORD_BITS);
    static PiWide s_returns[PI_TOWER_RETURNS_MAX];
    unsigned int returns = 0u;
    PiWide step = one;
    for (;;)
    {
        if (returns == PI_TOWER_RETURNS_MAX)
        {
            pi_tower_refused("the turn's closest returns pass their table");
        }
        s_returns[returns] = step;
        returns += 1u;
        const PiWide place = pi_tower_remainder(pi_tower_product(turn.multiplier, step), turn.modulus);
        const PiWide mirror = pi_tower_difference(turn.modulus, place);
        const PiWide distance = (pi_tower_compare(place, mirror) < 0) ? place : mirror;
        if (pi_tower_compare(distance, one) <= 0)
        {
            break;
        }
        PiWide from_below;
        PiWide from_above;
        const int below =
            pi_tower_first_hit(turn.multiplier, turn.modulus, one, pi_tower_difference(distance, one), &from_below);
        const int above = pi_tower_first_hit(turn.multiplier, turn.modulus,
                                             pi_tower_sum(pi_tower_difference(turn.modulus, distance), one),
                                             pi_tower_difference(turn.modulus, one), &from_above);
        if ((below == 0) && (above == 0))
        {
            break;
        }
        step = (below == 0)
                   ? from_above
                   : ((above == 0) ? from_below
                                   : ((pi_tower_compare(from_below, from_above) < 0) ? from_below : from_above));
        if (pi_tower_compare(step, bound) > 0)
        {
            break;
        }
    }
    unsigned int matched = 0u;
    unsigned int floors_in_bound = 0u;
    while ((floors_in_bound < floors->count) && (pi_tower_compare(floors->denominator[floors_in_bound], bound) <= 0))
    {
        floors_in_bound += 1u;
    }
    while ((matched < returns) && (matched < floors_in_bound) &&
           (pi_tower_compare(s_returns[matched], floors->denominator[matched]) == 0))
    {
        matched += 1u;
    }
    mmgr_line_put(&results->line, "  floor j, turns on it a_j, the step q_j of its closest return, and how close\n");
    for (unsigned int at = 0u; at < floors_in_bound; at += 1u)
    {
        const PiWide place =
            pi_tower_remainder(pi_tower_product(turn.multiplier, floors->denominator[at]), turn.modulus);
        const PiWide mirror = pi_tower_difference(turn.modulus, place);
        mmgr_line_put(&results->line, "    ");
        mmgr_line_decimal(&results->line, at, 2u);
        mmgr_line_put(&results->line, "  a ");
        pi_tower_print_decimal(&results->line, floors->quotient[at]);
        mmgr_line_put(&results->line, "  q ");
        pi_tower_print_decimal(&results->line, floors->denominator[at]);
        mmgr_line_put(&results->line, "  ||q pi|| ");
        pi_tower_print_exponent(&results->line, (pi_tower_compare(place, mirror) < 0) ? place : mirror, turn.modulus);
        mmgr_line_ch(&results->line, '\n');
        sim_flush(results);
    }
    mmgr_line_put(&results->line, "  the turn's closest returns to 2^112 steps: ");
    mmgr_line_decimal(&results->line, returns, 1u);
    mmgr_line_put(&results->line, "; the floors' q_j to 2^112: ");
    mmgr_line_decimal(&results->line, floors_in_bound, 1u);
    mmgr_line_put(&results->line, "; equal in order: ");
    mmgr_line_decimal(&results->line, matched, 1u);
    mmgr_line_ch(&results->line, '\n');
    sim_check(results, (matched == returns) && (matched == floors_in_bound) && (matched > 40u),
              "the turn's closest returns are exactly the floors' convergent denominators, to 2^112 steps");
    sim_flush(results);
}

// The engine, depth and requests

// 13 and 14 on the engine: position 0 and Bailey's, and the tower's deepest resolution requested. 15, a segment, is a
// request of its own (pi_tower_segment_request)
static void pi_tower_engine(SimResults *results, int count, char **arguments, const PiTowerTurn &turn,
                            unsigned int depth)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const unsigned long long lanes = pi_tower_bbp_lanes();
    unsigned int window = 0u;
    const PiWide tower_position = pi_tower_depth_position(pi_tower_unsigned(depth), &window);
    // a plan for each published position and one for the tower's, each its own run
    static PiTowerBbp s_plans[PI_TOWER_PUBLISHED_COUNT + 1u];
    PiTowerBbp *const plans = s_plans;
    const embed_word plans_count = PI_TOWER_PUBLISHED_COUNT + 1u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_plans, .bytes = EMBED_SIZEOF(s_plans), .val = 0);
    int planned = lanes != 0ULL;
    unsigned long long declared = 0ULL;
    for (embed_word at = 0u; (planned != 0) && (at < plans_count); at += 1u)
    {
        const PiWide position = (at < PI_TOWER_PUBLISHED_COUNT)
                                    ? pi_tower_unsigned(s_pi_tower_published[at].position - 1ULL)
                                    : tower_position;
        planned = pi_tower_bbp_plan(&plans[at], position, lanes, &error);
        const unsigned long long bytes = (planned != 0) ? pi_tower_bbp_bytes(&plans[at]) : 0ULL;
        declared = (bytes > declared) ? bytes : declared;
    }
    sim_check(results, planned, "engine: keymath encodes and the scheduler arranges the term, tail and pair programs");
    if ((planned == 0) || !sim_job_submit(results, "pi_tower", count, arguments, declared))
    {
        for (embed_word at = 0u; at < plans_count; at += 1u)
        {
            pi_tower_bbp_free(&plans[at]);
        }
        return;
    }
    mmgr_line_put(&results->line, "  on the engine, pi's hex digits by BBP, each term a lane of the record machine\n");
    sim_flush(results);
    int published = 1;
    int finished = 1;
    for (embed_word at = 0u; at < PI_TOWER_PUBLISHED_COUNT; at += 1u)
    {
        PiTowerBbpRun run;
        const int ran = pi_tower_bbp_sum(results, &plans[at], 0, &run);
        const unsigned int certified = (ran != 0) ? pi_tower_bbp_certified(&plans[at], run.sum) : 0u;
        pi_tower_bbp_print(results, &plans[at], &run, certified);
        const char *const expected = s_pi_tower_published[at].digits;
        finished = finished && ran && run.finished;
        // a published string is at max 23 digits. Its length fits an unsigned int
        const unsigned int expected_length =
            (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = expected, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        const int readable = published && ran && run.finished && ((4u * expected_length) <= certified);
        char hex[PI_TOWER_HEX_MAX];
        if (readable != 0)
        {
            pi_tower_bbp_hex(&plans[at], run.sum, expected_length, hex, EMBED_SIZEOF(hex));
        }
        published = readable &&
                    (EMBED_CALL(memor.cmp, MemoriaCfg, .src = hex, .other = expected, .bytes = expected_length) == 0);
    }
    sim_check(results, finished, "engine: every run sums all its terms");
    sim_check(results, published,
              "on the engine, pi's first 64 bits are 0x243F6A8885A308D3 and its hex digits at Bailey's positions 10^6, "
              "10^6 + 1, 10^7 and 10^8 are his");
    PiTowerBbpRun run;
    PiTowerBbp *const tower = &plans[PI_TOWER_PUBLISHED_COUNT];
    const int ran = pi_tower_bbp_sum(results, tower, 0, &run);
    const unsigned int certified = (ran != 0) ? pi_tower_bbp_certified(tower, run.sum) : 0u;
    pi_tower_bbp_print(results, tower, &run, certified);
    const unsigned long long engine_cell = (ran != 0) ? pi_tower_bbp_cell(tower, run.sum, window) : 0ULL;
    const unsigned long long exact_cell =
        pi_tower_word(pi_tower_quotient(turn.multiplier, pi_tower_power_two(turn.precision - depth)));
    mmgr_line_put(&results->line, "    the cell at 2^");
    mmgr_line_decimal(&results->line, depth, 1u);
    mmgr_line_put(&results->line, ", its low 64 bits: engine 0x");
    mmgr_line_hex(&results->line, engine_cell, 16u);
    mmgr_line_put(&results->line, ", exact turn 0x");
    mmgr_line_hex(&results->line, exact_cell, 16u);
    mmgr_line_ch(&results->line, '\n');
    sim_check(results, ran && run.finished && (certified >= window) && (engine_cell == exact_cell),
              "the engine's cell at the deepest resolution requested, its low 64 bits, is the exact turn's");
    for (embed_word at = 0u; at < plans_count; at += 1u)
    {
        pi_tower_bbp_free(&plans[at]);
    }
    sim_flush(results);
}

// A resolution past that of the exact turn, as (2, n). The sim prints exact every part that does not need the bits of
// pi. The engine sums the turn at depth n sweep by sweep, until every term is in or an interrupt stops the run
static void pi_tower_deep(SimResults *results, int count, char **arguments, const PiWide &depth)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const PiWide word = pi_tower_unsigned(64ULL);
    const PiWide precision = pi_tower_product(
        pi_tower_quotient(pi_tower_sum(pi_tower_sum(pi_tower_product(depth, pi_tower_unsigned(3ULL)), word),
                                       pi_tower_unsigned(63ULL)),
                          word),
        word);
    const PiWide needed = pi_tower_sum(
        pi_tower_product(pi_tower_sum(precision, pi_tower_unsigned(PI_TOWER_GUARD)), pi_tower_unsigned(3ULL)), word);
    // the exact width a host turn would need, as a power of two of limbs
    unsigned int width = 0u;
    while (pi_tower_compare(pi_tower_product(pi_tower_power_two(width), pi_tower_unsigned(32ULL)), needed) < 0)
    {
        width += 1u;
    }
    mmgr_line_put(&results->line, "  resolution (2, n): 2^n cells, n = ");
    pi_tower_print_decimal(&results->line, depth);
    mmgr_line_put(&results->line, "\n    the turn's precision P = ");
    pi_tower_print_decimal(&results->line, precision);
    mmgr_line_put(&results->line, " bits; a host turn would need an exact width of ");
    pi_tower_print_decimal(&results->line, needed);
    mmgr_line_put(&results->line, " bits, SIM_EXACT_LIMBS = 2^");
    mmgr_line_decimal(&results->line, width, 1u);
    mmgr_line_ch(&results->line, '\n');
    sim_flush(results);
    unsigned int window = 0u;
    const PiWide position = pi_tower_depth_position(depth, &window);
    PiTowerBbp bbp;
    const unsigned long long lanes = pi_tower_bbp_lanes();
    const int planned = (lanes != 0ULL) && pi_tower_bbp_plan(&bbp, position, lanes, &error);
    sim_check(results, planned, "engine: keymath encodes and the scheduler arranges the term, tail and pair programs");
    if (planned == 0)
    {
        return;
    }
    if (!sim_job_submit(results, "pi_tower", count, arguments, pi_tower_bbp_bytes(&bbp)))
    {
        pi_tower_bbp_free(&bbp);
        return;
    }
    mmgr_line_put(&results->line,
                  "    the turn at depth n is alpha's bit n: its cell's low bits are the window from hex position ");
    pi_tower_print_decimal(&results->line, position);
    mmgr_line_put(&results->line, ", on the engine\n");
    sim_flush(results);
    EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &s_pi_tower_stopped, 0u);
    const PlatformSignalHandler was = platform_signal_handled(PLATFORM_SIGNAL_INTERRUPT, pi_tower_stop);
    PiTowerBbpRun run;
    const int ran = pi_tower_bbp_sum(results, &bbp, 1, &run);
    (void)platform_signal_handled(PLATFORM_SIGNAL_INTERRUPT, was);
    pi_tower_bbp_progress(results, &bbp, &run);
    const unsigned int certified = ((ran != 0) && (run.finished != 0)) ? pi_tower_bbp_certified(&bbp, run.sum) : 0u;
    pi_tower_bbp_print(results, &bbp, &run, certified);
    if ((run.finished != 0) && (certified >= window))
    {
        mmgr_line_put(&results->line, "    the cell at 2^n, its low 64 bits: 0x");
        mmgr_line_hex(&results->line, pi_tower_bbp_cell(&bbp, run.sum, window), 16u);
        mmgr_line_ch(&results->line, '\n');
    }
    else if (run.finished == 0)
    {
        mmgr_line_put(&results->line, "    stopped: no digit at depth n is printed until every term is summed\n");
    }
    sim_check(results, ran, "engine: every sweep the run made summed on the record machine");
    sim_check(results, (run.finished == 0) || (certified >= window),
              "a finished run certifies the window through depth n");
    pi_tower_bbp_free(&bbp);
    sim_flush(results);
}

// a whole number of decimal digits, from the text up to the first character that is not one; 0 where there are none
static int pi_tower_digits(const char **text, PiWide *value)
{
    const PiWide ten = pi_tower_unsigned(10ULL);
    *value = pi_tower_unsigned(0ULL);
    const char *const digits = *text;
    const embed_word length = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = digits,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "0123456789");
    // each digit is a step of the value: the value times 10, and the digit added
    for (embed_word at = 0u; at < length; at += 1u)
    {
        // one decimal digit, 0 to 9
        *value = pi_tower_sum(pi_tower_product(*value, ten), pi_tower_unsigned((unsigned long long)(digits[at] - '0')));
    }
    *text = &digits[length];
    return length != 0u;
}

// n from the request, whole or as base^exponent. The base and its operation stay apart until they make n. The answer
// is 0 where the text is neither, n is 0, or n outgrows the exact width
static int pi_tower_request(const char *text, PiWide *value)
{
    if (text == EMBED_NULL)
    {
        return 0;
    }
    s_pi_tower_error = 0;
    const char *walk = text;
    PiWide base;
    if (pi_tower_digits(&walk, &base) == 0)
    {
        return 0;
    }
    *value = base;
    if (*walk == '^')
    {
        walk += 1;
        PiWide exponent;
        if ((pi_tower_digits(&walk, &exponent) == 0) ||
            (pi_tower_compare(exponent, pi_tower_unsigned(ORIOR_EXACT_BITS)) > 0))
        {
            return 0;
        }
        // base^exponent by a square for each bit of the exponent, from the top
        *value = pi_tower_unsigned(1ULL);
        for (unsigned int bit = pi_tower_bit_length(exponent); (bit > 0u) && (s_pi_tower_error == 0); bit -= 1u)
        {
            *value = pi_tower_product(*value, *value);
            if (((exponent.limb[(bit - 1u) / 32u] >> ((bit - 1u) % 32u)) & 1u) != 0u)
            {
                *value = pi_tower_product(*value, base);
            }
        }
    }
    return (*walk == '\0') && (value->sign != 0) && (s_pi_tower_error == 0);
}

// a resolution from the request, from 1 to 2^20
static int pi_tower_resolution(const char *text, unsigned int *bits)
{
    PiWide value;
    if ((pi_tower_request(text, &value) == 0) || (pi_tower_compare(value, pi_tower_unsigned(PI_TOWER_EXACT_MAX)) > 0))
    {
        return 0;
    }
    // at max 2^20. An unsigned int stores it
    *bits = (unsigned int)pi_tower_word(value);
    return 1;
}

// The BBP sum, certificate and lanes

// The run on the device. The tail's lanes reduce to the first total. Then sweep after sweep of term lanes follows.
// Each sweep is one cycle of the term program over as many lanes as the device supports at once. It reduces with the
// total carried in
static int pi_tower_bbp_sum(SimResults *results, PiTowerBbp *bbp, int report, PiTowerBbpRun *run)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = run, .bytes = EMBED_SIZEOF(*run), .val = 0);
    unsigned int *inputs = EMBED_NULL;
    unsigned int *buffers[2] = {EMBED_NULL, EMBED_NULL};
    unsigned int *index = EMBED_NULL;
    unsigned int *total = EMBED_NULL;
    const embed_word sum_bytes = bbp->out_limbs * EMBED_SIZEOF(unsigned int);
    const unsigned long long capacity_bytes = (bbp->lanes + 1ULL) * sum_bytes;
    int ok = (cycle_record_load(&bbp->term.layout, &bbp->term.record, &error) != CYCLE_ERROR) &&
             (cycle_record_load(&bbp->tail.layout, &bbp->tail.record, &error) != CYCLE_ERROR) &&
             (cycle_record_load(&bbp->pair.layout, &bbp->pair.record, &error) != CYCLE_ERROR);
    sim_check(results, ok, "engine: the term, tail and pair programs load");
    ok = ok &&
         sim_status_check(results,
                          !platform_device_room_taken(bbp->lanes * bbp->in_limbs * EMBED_SIZEOF(unsigned int),
                                                      platform_place_g_program_owner, 1, (void **)&inputs),
                          "engine: the lanes' inputs") &&
         sim_status_check(
             results,
             !platform_device_room_taken(capacity_bytes, platform_place_g_program_owner, 1, (void **)&buffers[0]),
             "engine: the sums") &&
         sim_status_check(
             results,
             !platform_device_room_taken(capacity_bytes, platform_place_g_program_owner, 1, (void **)&buffers[1]),
             "engine: the sums") &&
         sim_status_check(results,
                          !platform_device_room_taken((bbp->lanes + 1ULL) * EMBED_SIZEOF(unsigned int),
                                                      platform_place_g_program_owner, 1, (void **)&index),
                          "engine: the index") &&
         sim_status_check(results,
                          !platform_device_room_taken(sum_bytes, platform_place_g_program_owner, 1, (void **)&total),
                          "engine: the total") &&
         pi_tower_bbp_counted(results, index, bbp->lanes + 1ULL, 1u, 0ULL) &&
         pi_tower_bbp_counted(results, inputs, bbp->tail_terms, 1u, 1ULL);
    if (ok != 0)
    {
        const CycleRecordRunRequest tail = {bbp->tail.record,
                                            {inputs, EMBED_NULL, EMBED_NULL},
                                            {bbp->tail_terms, 0ULL, 0ULL},
                                            EMBED_NULL,
                                            bbp->tail_terms,
                                            buffers[0],
                                            &error};
        ok = cycle_record_run(&tail) != CYCLE_ERROR;
        sim_check(results, ok, "engine: the tail program runs");
    }
    unsigned int *landed =
        (ok != 0) ? pi_tower_bbp_reduce(results, bbp, buffers, index, bbp->tail_terms, &error) : EMBED_NULL;
    ok = (landed != EMBED_NULL) &&
         sim_status_check(results, !platform_device_copied(total, landed, sum_bytes), "engine: the total");
    const unsigned long long start = platform_clock_ns();
    double next_report = 1.0;
    while ((ok != 0) && (EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &s_pi_tower_stopped) == 0u) &&
           (pi_tower_compare(pi_tower_unsigned(run->done), bbp->terms) < 0))
    {
        const PiWide left = pi_tower_difference(bbp->terms, pi_tower_unsigned(run->done));
        const unsigned long long sweep =
            (pi_tower_compare(left, pi_tower_unsigned(bbp->lanes)) > 0) ? bbp->lanes : pi_tower_word(left);
        ok = pi_tower_bbp_counted(results, inputs, sweep, bbp->in_limbs, run->done);
        const CycleRecordRunRequest terms = {bbp->term.record,
                                             {inputs, EMBED_NULL, EMBED_NULL},
                                             {sweep, 0ULL, 0ULL},
                                             EMBED_NULL,
                                             sweep,
                                             buffers[0],
                                             &error};
        if ((ok != 0) && (cycle_record_run(&terms) == CYCLE_ERROR))
        {
            sim_check(results, 0, "engine: the term program runs a sweep");
            ok = 0;
        }
        ok = ok &&
             sim_status_check(results, !platform_device_copied(&buffers[0][sweep * bbp->out_limbs], total, sum_bytes),
                              "engine: the total carried in");
        landed = (ok != 0) ? pi_tower_bbp_reduce(results, bbp, buffers, index, sweep + 1ULL, &error) : EMBED_NULL;
        ok = (landed != EMBED_NULL) &&
             sim_status_check(results, !platform_device_copied(total, landed, sum_bytes), "engine: the total");
        run->done += (ok != 0) ? sweep : 0ULL;
        run->sweeps += (ok != 0) ? 1ULL : 0ULL;
        // the nanoseconds since the start, as seconds in a double
        run->seconds = (double)(platform_clock_ns() - start) / 1000000000.0;
        if ((report != 0) && (run->seconds >= next_report))
        {
            pi_tower_bbp_progress(results, bbp, run);
            next_report *= 2.0;
        }
    }
    run->finished = (ok != 0) && (pi_tower_compare(pi_tower_unsigned(run->done), bbp->terms) == 0);
    ok = ok && ((run->finished == 0) || pi_tower_bbp_read(results, bbp, total, &run->sum));
    platform_device_given(inputs, platform_place_g_program_owner);
    platform_device_given(buffers[0], platform_place_g_program_owner);
    platform_device_given(buffers[1], platform_place_g_program_owner);
    platform_device_given(index, platform_place_g_program_owner);
    platform_device_given(total, platform_place_g_program_owner);
    cycle_record_release(bbp->term.record);
    cycle_record_release(bbp->tail.record);
    cycle_record_release(bbp->pair.record);
    bbp->term.record = EMBED_NULL;
    bbp->tail.record = EMBED_NULL;
    bbp->pair.record = EMBED_NULL;
    return ok;
}

// The leading bits that every value within the error of the sum shares. The real {16^d pi} 2^W lies strictly within E
// units of the sum S. S - E and S + E decide floor(x / 2^(W - k)) wherever they agree on it, and neither wraps
static unsigned int pi_tower_bbp_certified(const PiTowerBbp *bbp, const PiWide &sum)
{
    const PiWide error = pi_tower_bbp_error(bbp);
    const PiWide low = pi_tower_difference(sum, error);
    const PiWide high = pi_tower_sum(sum, error);
    if ((low.sign < 0) || (pi_tower_compare(high, pi_tower_power_two(bbp->fraction_bits)) >= 0))
    {
        return 0u;
    }
    unsigned int bits = bbp->fraction_bits;
    while ((bits > 0u) &&
           (pi_tower_compare(pi_tower_quotient(low, pi_tower_power_two(bbp->fraction_bits - bits)),
                             pi_tower_quotient(high, pi_tower_power_two(bbp->fraction_bits - bits))) != 0))
    {
        bits -= 1u;
    }
    return bits;
}

// The first `digits` hex digits of the sum's fraction, terminated, into the `room` bytes at `hex`. The run ends where
// the digits and their terminator pass the room
static void pi_tower_bbp_hex(const PiTowerBbp *bbp, const PiWide &sum, unsigned int digits, char *hex, embed_word room)
{
    if ((embed_word)digits >= room)
    {
        pi_tower_refused("a sum's hex digits pass their room");
    }
    for (unsigned int digit = 0u; digit < digits; digit += 1u)
    {
        const PiWide shifted = pi_tower_quotient(sum, pi_tower_power_two(bbp->fraction_bits - (4u * (digit + 1u))));
        hex[digit] = "0123456789ABCDEF"[pi_tower_word(shifted) & 15ULL];
    }
    hex[digits] = '\0';
}

// one run's line: its size on the engine, how it went, and the digits it certified
static void pi_tower_bbp_print(SimResults *results, const PiTowerBbp *bbp, const PiTowerBbpRun *run,
                               unsigned int certified)
{
    mmgr_line_put(&results->line, "    hex position ");
    pi_tower_print_decimal(&results->line, bbp->position);
    mmgr_line_put(&results->line, ": ");
    pi_tower_print_decimal(&results->line, bbp->terms);
    mmgr_line_put(&results->line, " term lanes of ");
    mmgr_line_decimal(&results->line, bbp->term.layout.steps, 1u);
    mmgr_line_put(&results->line, " steps on ");
    mmgr_line_decimal(&results->line, bbp->term.layout.file_limbs, 1u);
    mmgr_line_put(&results->line, " register limbs, ");
    mmgr_line_decimal(&results->line, bbp->tail_terms, 1u);
    mmgr_line_put(&results->line, " tail lanes, W ");
    mmgr_line_decimal(&results->line, bbp->fraction_bits, 1u);
    mmgr_line_put(&results->line, "; ");
    mmgr_line_decimal(&results->line, run->sweeps, 1u);
    mmgr_line_put(&results->line, " cycles of up to ");
    mmgr_line_decimal(&results->line, bbp->lanes, 1u);
    mmgr_line_put(&results->line, " lanes in ");
    // a run's seconds are non-negative and far below 2^64 microseconds. The floor fits the word
    sim_fraction_print(&results->line, (unsigned long long)(run->seconds * 1000000.0), 1000000ULL, 3u);
    mmgr_line_put(&results->line, " s");
    if (run->finished != 0)
    {
        mmgr_line_put(&results->line, "; ");
        mmgr_line_decimal(&results->line, certified, 1u);
        mmgr_line_put(&results->line, " bits certified: ");
        char hex[PI_TOWER_HEX_MAX];
        pi_tower_bbp_hex(bbp, run->sum, certified / 4u, hex, EMBED_SIZEOF(hex));
        mmgr_line_put(&results->line, hex);
    }
    mmgr_line_ch(&results->line, '\n');
    sim_flush(results);
}

// the lanes a sweep spans: every thread resident on the device at once
static unsigned long long pi_tower_bbp_lanes(void)
{
    PlatformDeviceFacts facts;
    if (!platform_device_facts_read(&facts))
    {
        return 0ULL;
    }
    // both counts are positive facts that the device measures
    return (unsigned long long)facts.processors * (unsigned long long)facts.threads_each_processor;
}

// The hex position whose window contains the turn at depth n, and the bits of the window through it. The cell at 2^n
// is floor(alpha 2^n), and its low bits are the bits n - 63 .. n of alpha. The run from position floor((n - 64) / 4)
// contains them within its first 67
static PiWide pi_tower_depth_position(const PiWide &depth, unsigned int *window)
{
    const PiWide range = pi_tower_unsigned(64ULL);
    if (pi_tower_compare(depth, range) <= 0)
    {
        // at max 64
        *window = (unsigned int)pi_tower_word(depth);
        return pi_tower_unsigned(0ULL);
    }
    const PiWide position = pi_tower_quotient(pi_tower_difference(depth, range), pi_tower_unsigned(4ULL));
    // depth - 4 d is 64 to 67
    *window =
        (unsigned int)pi_tower_word(pi_tower_difference(depth, pi_tower_product(position, pi_tower_unsigned(4ULL))));
    return position;
}

// the low 64 bits of the engine's cell at depth n: the window's first `window` bits
static unsigned long long pi_tower_bbp_cell(const PiTowerBbp *bbp, const PiWide &sum, unsigned int window)
{
    return pi_tower_word(pi_tower_quotient(sum, pi_tower_power_two(bbp->fraction_bits - window)));
}

// the bytes a segment's largest window occupies on the device: its last, whose position and widths are the largest
static int pi_tower_segment_declared(const PiWide &position, unsigned int digits, unsigned long long lanes,
                                     unsigned long long *declared, EngineError *error)
{
    const unsigned int windows = (digits + PI_TOWER_SEGMENT_STEP - 1u) / PI_TOWER_SEGMENT_STEP;
    const PiWide last =
        pi_tower_sum(position, pi_tower_unsigned((unsigned long long)(windows - 1u) * PI_TOWER_SEGMENT_STEP));
    PiTowerBbp bbp;
    if (pi_tower_bbp_plan(&bbp, last, lanes, error) == 0)
    {
        return 0;
    }
    const unsigned long long bytes = pi_tower_bbp_bytes(&bbp);
    *declared = (bytes > *declared) ? bytes : *declared;
    pi_tower_bbp_free(&bbp);
    return 1;
}

// 15. A segment of `digits` hex digits from hex position d + 1. The sim reads it as windows at d, d + 20, d + 40, ...
// Each window is its own run on the engine. Each window must certify PI_TOWER_BBP_CERTIFIED / 4 = 24 digits. It gives
// the segment its first 20. The 4 or more that it certifies past them must be the first of the next window. Bailey
// checks a result at position d with a run at position d - 1.
// The segment's digits go into `segment`, which holds PI_TOWER_SEGMENT_MAX of them and a terminator, and their count
// into `length`
static PiTowerSegment pi_tower_bbp_segment(SimResults *results, const PiWide &position, unsigned int digits,
                                           unsigned long long lanes, int report, char *segment, unsigned int *length)
{
    PiTowerSegment result = {1, 1, 1, 1, 0u};
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    *length = 0u;
    segment[0] = '\0';
    // the digits a window certifies past the ones it gives, which the next window's first must be
    char pending[PI_TOWER_HEX_MAX];
    unsigned int pending_length = 0u;
    while ((result.ran != 0) && (result.finished != 0) && (*length < digits))
    {
        const PiWide window =
            pi_tower_sum(position, pi_tower_unsigned((unsigned long long)result.windows * PI_TOWER_SEGMENT_STEP));
        PiTowerBbp bbp;
        if (pi_tower_bbp_plan(&bbp, window, lanes, &error) == 0)
        {
            result.ran = 0;
            break;
        }
        PiTowerBbpRun run;
        result.ran = pi_tower_bbp_sum(results, &bbp, report, &run);
        result.finished = (result.ran != 0) && (run.finished != 0);
        const unsigned int certified = (result.finished != 0) ? pi_tower_bbp_certified(&bbp, run.sum) : 0u;
        if (report != 0)
        {
            pi_tower_bbp_print(results, &bbp, &run, certified);
        }
        if (result.finished != 0)
        {
            result.windows += 1u;
            char read[PI_TOWER_HEX_MAX];
            const unsigned int read_length = certified / 4u;
            pi_tower_bbp_hex(&bbp, run.sum, read_length, read, EMBED_SIZEOF(read));
            result.certified = result.certified && (read_length >= (PI_TOWER_BBP_CERTIFIED / 4u));
            result.overlapped =
                result.overlapped && (read_length >= pending_length) &&
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = read, .other = pending, .bytes = pending_length) == 0);
            const unsigned int wanted =
                ((digits - *length) < PI_TOWER_SEGMENT_STEP) ? (digits - *length) : PI_TOWER_SEGMENT_STEP;
            // a window gives the digits it read, up to the ones the segment wants
            const unsigned int taken = (read_length < wanted) ? read_length : wanted;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &segment[*length], .src = read, .bytes = taken);
            *length += taken;
            segment[*length] = '\0';
            pending_length = (read_length > PI_TOWER_SEGMENT_STEP) ? (read_length - PI_TOWER_SEGMENT_STEP) : 0u;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = pending, .src = &read[PI_TOWER_SEGMENT_STEP],
                       .bytes = pending_length);
        }
        pi_tower_bbp_free(&bbp);
    }
    return result;
}

// a segment's digits, 64 to a line, each line headed by the position of its first digit
static void pi_tower_segment_print(SimResults *results, const PiWide &position, const char *segment,
                                   unsigned int length)
{
    for (unsigned int at = 0u; at < length; at += 64u)
    {
        mmgr_line_put(&results->line, "    ");
        pi_tower_print_decimal(&results->line,
                               pi_tower_sum(position, pi_tower_unsigned((unsigned long long)at + 1ULL)));
        mmgr_line_put(&results->line, "  ");
        mmgr_line_put_n(&results->line, &segment[at], ((length - at) < 64u) ? (length - at) : 64u);
        mmgr_line_ch(&results->line, '\n');
        sim_flush(results);
    }
}

// 15 on the engine: the segment the request names, the job declared at its last window's bytes, and the segment printed
// 64 digits a line. Where it starts at one of Bailey's positions, its head against his
static void pi_tower_segment_request(SimResults *results, int count, char **arguments, const PiWide &position,
                                     unsigned int digits)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const unsigned long long lanes = pi_tower_bbp_lanes();
    unsigned long long declared = 0ULL;
    const int planned = (lanes != 0ULL) && pi_tower_segment_declared(position, digits, lanes, &declared, &error);
    sim_check(results, planned, "engine: keymath encodes and the scheduler arranges the term, tail and pair programs");
    if ((planned == 0) || !sim_job_submit(results, "pi_tower", count, arguments, declared))
    {
        return;
    }
    mmgr_line_put(&results->line, "  a segment on the engine: ");
    mmgr_line_decimal(&results->line, digits, 1u);
    mmgr_line_put(&results->line, " hex digits from position ");
    pi_tower_print_decimal(&results->line, pi_tower_sum(position, pi_tower_unsigned(1ULL)));
    mmgr_line_put(&results->line, ", a window every ");
    mmgr_line_decimal(&results->line, PI_TOWER_SEGMENT_STEP, 1u);
    mmgr_line_ch(&results->line, '\n');
    sim_flush(results);
    // the segment's digits: one request reads one segment, and the table holds the most a request may name
    static char s_segment[PI_TOWER_SEGMENT_MAX + 1u];
    unsigned int length = 0u;
    const PiTowerSegment result = pi_tower_bbp_segment(results, position, digits, lanes, 1, s_segment, &length);
    pi_tower_segment_print(results, position, s_segment, length);
    mmgr_line_put(&results->line, "    ");
    mmgr_line_decimal(&results->line, result.windows, 1u);
    mmgr_line_put(&results->line, " windows\n");
    sim_flush(results);
    sim_check(results, result.ran && result.finished && (length == digits),
              "engine: every window ran and summed all its terms");
    sim_check(results, result.certified, "every window certified at least 24 hex digits");
    sim_check(results, result.overlapped, "every window's digits past the 20 it gives are the next window's first");
    int matched = 1;
    unsigned int compared = 0u;
    for (embed_word at = 0u; at < PI_TOWER_PUBLISHED_COUNT; at += 1u)
    {
        const char *const expected = s_pi_tower_published[at].digits;
        const embed_word expected_length =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = expected, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        if ((pi_tower_compare(pi_tower_unsigned(s_pi_tower_published[at].position - 1ULL), position) == 0) &&
            ((embed_word)length >= expected_length))
        {
            mmgr_line_put(&results->line, "    Bailey's at position ");
            mmgr_line_decimal(&results->line, s_pi_tower_published[at].position, 1u);
            mmgr_line_put(&results->line, ": ");
            mmgr_line_put(&results->line, expected);
            mmgr_line_ch(&results->line, '\n');
            matched = matched && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_segment, .other = expected,
                                             .bytes = expected_length) == 0);
            compared += 1u;
        }
    }
    if (compared != 0u)
    {
        sim_check(results, matched, "the segment's head is Bailey's published digits at its position");
    }
    sim_flush(results);
}

// Residues, golden and the record program

// 12. The golden helix. The residues flip sign each floor, a half turn, and shrink by 1 / [a_(j+1); a_(j+2), ...].
// On the cylinder of angle and log size they step down a helix. The golden ratio [1; 1, 1, ...] shrinks by exactly
// 1 / phi every half turn. Every tower is at least as tall as the tower of the golden ratio,
// q_j >= F_(j+1). The turn brackets each
// residue in (qA - pM, qA - pM + q), and both ends decide every comparison.
static void pi_tower_golden(SimResults *results, const PiTowerTurn &turn, const PiTowerFloors *floors)
{
    const PiWide bound = pi_tower_power_two(PI_TOWER_RECORD_BITS);
    const PiWide *const denominators = floors->denominator;
    const PiWide *const quotients = floors->quotient;
    const unsigned int floors_count = floors->count;
    // the bracket of each residue's size, a floor each, in two cells of the temporary tier at the count of the floors
    PiWide *const low = (PiWide *)pi_tower_taken(floors_count, EMBED_SIZEOF(PiWide), 1);
    PiWide *const high = (PiWide *)pi_tower_taken(floors_count, EMBED_SIZEOF(PiWide), 1);
    unsigned int retained = 0u;
    PiWide numerator_before = pi_tower_unsigned(1ULL);
    PiWide numerator = pi_tower_unsigned(0ULL);
    PiWide fibonacci_before = pi_tower_unsigned(0ULL);
    PiWide fibonacci = pi_tower_unsigned(1ULL);
    int alternates = 1;
    int above_golden_floor = 1;
    int under_next = 1;
    for (unsigned int at = 0u; (at < floors_count) && (pi_tower_compare(denominators[at], bound) <= 0); at += 1u)
    {
        if (at > 0u)
        {
            const PiWide next = pi_tower_sum(pi_tower_product(quotients[at], numerator), numerator_before);
            numerator_before = numerator;
            numerator = next;
        }
        // F_(j+1): F_1 = 1 at j = 0
        above_golden_floor = above_golden_floor && (pi_tower_compare(denominators[at], fibonacci) >= 0);
        const PiWide residue = pi_tower_difference(pi_tower_product(denominators[at], turn.multiplier),
                                                   pi_tower_product(numerator, turn.modulus));
        PiWide size = residue;
        size.sign = (residue.sign == 0) ? 0 : 1;
        // the real residue's size: (size, size + q) where it is positive, (size - q, size) where negative
        low[retained] = (residue.sign > 0) ? size : pi_tower_difference(size, denominators[at]);
        high[retained] = (residue.sign > 0) ? pi_tower_sum(size, denominators[at]) : size;
        retained += 1u;
        alternates = alternates && (residue.sign == (((at & 1u) == 0u) ? 1 : -1));
        // under the next floor: |delta_j| < 1 / q_(j+1), and so under the golden 1 / F_(j+2)
        if ((at + 1u) < floors_count)
        {
            under_next = under_next && (pi_tower_compare(pi_tower_product(high[retained - 1u], denominators[at + 1u]),
                                                         turn.modulus) < 0);
        }
        const PiWide next_fibonacci = pi_tower_sum(fibonacci, fibonacci_before);
        fibonacci_before = fibonacci;
        fibonacci = next_fibonacci;
    }
    mmgr_line_put(&results->line, "  the golden helix: floor j (a_(j+1)), the residue's shrink |delta_j| / "
                                  "|delta_(j-1)|, against 1/phi = 0.6180\n");
    int band_ok = 1;
    int decided = 1;
    unsigned int below = 0u;
    unsigned int above = 0u;
    unsigned int banded = 0u;
    // |delta_(j-1)| = a_(j+1) |delta_j| + |delta_(j+1)| (Euclid). The shrink lies in (1 / (a_(j+1) + 1), 1 /
    // a_(j+1))
    for (unsigned int at = 1u; (at < retained) && ((at + 1u) < floors_count); at += 1u)
    {
        // shrink below 1/phi exactly where (2 x + y)^2 < 5 y^2, x = |delta_j|, y = |delta_(j-1)|: that falls as x
        // rises and rises with y. The two corners of the bracket decide it
        const PiWide least =
            pi_tower_difference(pi_tower_product(pi_tower_unsigned(5ULL), pi_tower_product(low[at - 1u], low[at - 1u])),
                                pi_tower_product(pi_tower_sum(pi_tower_sum(high[at], high[at]), low[at - 1u]),
                                                 pi_tower_sum(pi_tower_sum(high[at], high[at]), low[at - 1u])));
        const PiWide max = pi_tower_difference(
            pi_tower_product(pi_tower_unsigned(5ULL), pi_tower_product(high[at - 1u], high[at - 1u])),
            pi_tower_product(pi_tower_sum(pi_tower_sum(low[at], low[at]), high[at - 1u]),
                             pi_tower_sum(pi_tower_sum(low[at], low[at]), high[at - 1u])));
        const int under = least.sign > 0;
        decided = decided && (least.sign == max.sign) && (least.sign != 0);
        below += (under != 0) ? 1u : 0u;
        above += (under == 0) ? 1u : 0u;
        // the shrink is between 1/2 and 1 exactly on the floors of 1: 2 x > y
        const int wide = pi_tower_compare(pi_tower_sum(low[at], low[at]), high[at - 1u]) > 0;
        const int narrow = pi_tower_compare(pi_tower_sum(high[at], high[at]), low[at - 1u]) < 0;
        decided = decided && ((wide != 0) || (narrow != 0));
        const int one_floor = pi_tower_compare(quotients[at + 1u], pi_tower_unsigned(1ULL)) == 0;
        band_ok = band_ok && (wide == one_floor);
        banded += (wide != 0) ? 1u : 0u;
        mmgr_line_put(&results->line, "    ");
        mmgr_line_decimal(&results->line, at, 2u);
        mmgr_line_put(&results->line, " (");
        pi_tower_print_decimal(&results->line, quotients[at + 1u]);
        mmgr_line_put(&results->line, ")  ");
        sim_ratio_print(&results->line, &low[at], &high[at - 1u], 4u);
        mmgr_line_put(&results->line, (under != 0) ? "  below the golden shrink\n" : "  above the golden shrink\n");
        sim_flush(results);
    }
    pi_tower_given(high);
    pi_tower_given(low);
    // the mean growth a floor, q_J^(1 / J), to 6 places: the largest r with r^J <= q_J 10^(6 J)
    const embed_word last = retained - 1u;
    PiWide scaled = denominators[last];
    for (embed_word place = 0u; place < (6u * last); place += 1u)
    {
        scaled = pi_tower_product(scaled, pi_tower_unsigned(10ULL));
    }
    unsigned long long root_low = 1000000ULL;
    unsigned long long root_high = 100000000ULL;
    while ((root_high - root_low) > 1ULL)
    {
        const unsigned long long middle = root_low + ((root_high - root_low) / 2ULL);
        PiWide power = pi_tower_unsigned(1ULL);
        for (embed_word times = 0u; times < last; times += 1u)
        {
            power = pi_tower_product(power, pi_tower_unsigned(middle));
        }
        if (pi_tower_compare(power, scaled) <= 0)
        {
            root_low = middle;
        }
        else
        {
            root_high = middle;
        }
    }
    // phi = (1 + sqrt 5) / 2 to 6 places: (10^6 + floor(sqrt(5 10^12))) / 2, the root's floor taken exactly
    const unsigned long long golden =
        (1000000ULL + pi_tower_word(pi_tower_root(pi_tower_unsigned(5000000000000ULL)))) / 2ULL;
    mmgr_line_put(&results->line, "    ");
    mmgr_line_decimal(&results->line, below, 1u);
    mmgr_line_put(&results->line, " floors shrink below the golden 1/phi and ");
    mmgr_line_decimal(&results->line, above, 1u);
    mmgr_line_put(&results->line, " above; ");
    mmgr_line_decimal(&results->line, banded, 1u);
    mmgr_line_put(&results->line, " shrink between 1/2 and 1, the floors of 1\n    growth a floor, q_");
    mmgr_line_decimal(&results->line, last, 1u);
    mmgr_line_put(&results->line, "^(1/");
    mmgr_line_decimal(&results->line, last, 1u);
    mmgr_line_put(&results->line, ") = ");
    mmgr_line_decimal(&results->line, root_low / 1000000ULL, 1u);
    mmgr_line_ch(&results->line, '.');
    mmgr_line_decimal(&results->line, root_low % 1000000ULL, 6u);
    mmgr_line_put(&results->line, ", against the golden phi = ");
    mmgr_line_decimal(&results->line, golden / 1000000ULL, 1u);
    mmgr_line_ch(&results->line, '.');
    mmgr_line_decimal(&results->line, golden % 1000000ULL, 6u);
    mmgr_line_ch(&results->line, '\n');
    sim_check(results, alternates,
              "the residues flip sign on every floor, a half turn: from above on even floors, from below on odd");
    sim_check(results, above_golden_floor && under_next,
              "every floor is at least the golden one, q_j >= F_(j+1), and every residue is under the next floor's 1 / "
              "q_(j+1)");
    sim_check(results, decided && band_ok,
              "the shrink is between 1/2 and 1 exactly where the next floor is 1, each side of 1/phi decided at "
              "both ends");
    sim_flush(results);
}

static void pi_tower_stop(int signal_number)
{
    (void)signal_number;
    EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &s_pi_tower_stopped, 1u);
}

unsigned int pi_tower_bit_length(const PiWide &value)
{
    unsigned int limb = ORIOR_EXACT_LIMBS;
    while ((limb > 0u) && (value.limb[limb - 1u] == 0u))
    {
        limb -= 1u;
    }
    if (limb == 0u)
    {
        return 0u;
    }
    unsigned int bits = 32u * (limb - 1u);
    for (unsigned int top = value.limb[limb - 1u]; top != 0u; top >>= 1u)
    {
        bits += 1u;
    }
    return bits;
}

unsigned int pi_tower_step(PiTowerSteps *steps, EngineRecordOperation operation, unsigned int left, unsigned int right)
{
    if (steps->count == PI_TOWER_STEPS_MAX)
    {
        pi_tower_refused("a record program passes its table of steps");
    }
    EngineRecordStep *const step = &steps->step[steps->count];
    step->operation = operation;
    step->left = left;
    step->right = right;
    step->member = 0u;
    steps->count += 1u;
    return steps->count - 1u;
}

unsigned int pi_tower_field(PiTowerSteps *steps, unsigned int field, unsigned int member)
{
    const unsigned int step = pi_tower_step(steps, ENGINE_RECORD_FIELD, field, 0u);
    steps->step[step].member = member;
    return step;
}

// A register that stores a non-negative integer: one constant below 2^64. Past it, Horner's rule over the 32-bit limbs
// from the top, a product by 2^32 and a sum a limb
unsigned int pi_tower_constant(PiTowerSteps *steps, const PiWide &value)
{
    unsigned int used = ORIOR_EXACT_LIMBS;
    while ((used > 1u) && (value.limb[used - 1u] == 0u))
    {
        used -= 1u;
    }
    if (used <= 2u)
    {
        return pi_tower_step(steps, ENGINE_RECORD_CONSTANT, value.limb[0], (used > 1u) ? value.limb[1] : 0u);
    }
    unsigned int last_step = pi_tower_step(steps, ENGINE_RECORD_CONSTANT, value.limb[used - 2u], value.limb[used - 1u]);
    for (unsigned int limb = used - 2u; limb > 0u; limb -= 1u)
    {
        const unsigned int shift = pi_tower_step(steps, ENGINE_RECORD_CONSTANT, 0u, 1u);
        last_step = pi_tower_step(steps, ENGINE_RECORD_PRODUCT, last_step, shift);
        if (value.limb[limb - 1u] != 0u)
        {
            const unsigned int low = pi_tower_step(steps, ENGINE_RECORD_CONSTANT, value.limb[limb - 1u], 0u);
            last_step = pi_tower_step(steps, ENGINE_RECORD_SUM, last_step, low);
        }
    }
    return last_step;
}

// 4 S_1 - 2 S_4 - S_5 - S_6 of a lane's four fractions, wrapped to W bits: the lane's sum mod 2^W
void pi_tower_bbp_combine(PiTowerSteps *steps, const unsigned int *fraction, unsigned int fraction_bits)
{
    const unsigned int four = pi_tower_step(steps, ENGINE_RECORD_CONSTANT, 4u, 0u);
    const unsigned int two = pi_tower_step(steps, ENGINE_RECORD_CONSTANT, 2u, 0u);
    const unsigned int first = pi_tower_step(steps, ENGINE_RECORD_PRODUCT, four, fraction[0]);
    const unsigned int second = pi_tower_step(steps, ENGINE_RECORD_PRODUCT, two, fraction[1]);
    const unsigned int less = pi_tower_step(steps, ENGINE_RECORD_DIFFERENCE, first, second);
    const unsigned int fewer = pi_tower_step(steps, ENGINE_RECORD_DIFFERENCE, less, fraction[2]);
    const unsigned int least = pi_tower_step(steps, ENGINE_RECORD_DIFFERENCE, fewer, fraction[3]);
    pi_tower_step(steps, ENGINE_RECORD_WRAP, least, fraction_bits);
}
