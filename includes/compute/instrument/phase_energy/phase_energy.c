// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// phase_energy.c: the energies of a period as exact fractions, and the walk over the periods
#include "phase_energy.h"

// The energy between the means of the phases, and the energy inside the phases. `ok` is 0 where a number passed the
// width
typedef struct
{
    int ok;
    ExactRational between;
    ExactRational within;
} PhaseEnergies;

// `sum` more by `part` / `whole`, or less by it where `part` is below 0. A `whole` of 0 has no part to it
static int phase_more(ExactRational *sum, long long part, long long whole)
{
    const ExactRational more = exact_rational(part, whole);
    return (whole == 0LL) || exact_rational_sum(sum, &more, sum);
}

static PhaseEnergies phase_energies(const int *values, unsigned int count, unsigned int period)
{
    // a phase has this many values, or one more where its number is below the remainder
    const long long fewer = (long long)(count / period);
    const unsigned int rest = count % period;
    long long fewer_squares = 0LL;
    long long more_squares = 0LL;
    long long sum = 0LL;
    long long squares = 0LL;
    for (unsigned int phase = 0u; phase < period; phase += 1u)
    {
        long long total = 0LL;
        for (unsigned int at = phase; at < count; at += period)
        {
            total += values[at];
            squares += (long long)values[at] * values[at];
        }
        sum += total;
        more_squares += (phase < rest) ? (total * total) : 0LL;
        fewer_squares += (phase < rest) ? 0LL : (total * total);
    }
    PhaseEnergies energies = {.between = exact_rational(fewer_squares, fewer), .within = exact_rational(squares, 1LL)};
    energies.ok = phase_more(&energies.between, more_squares, fewer + 1LL);
    // the energy inside the phases is the sum of the squares less that of the phases. The mean of all is in neither
    energies.ok = energies.ok && exact_rational_difference(&energies.within, &energies.between, &energies.within) &&
                  phase_more(&energies.between, -(sum * sum), (long long)count);
    return energies;
}

ExactRational phase_energy_between(const int *values, unsigned int count, unsigned int period)
{
    return phase_energies(values, count, period).between;
}

int phase_energy_fits(const int *values, unsigned int count)
{
    unsigned long long total = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // Explicit cast of the size of a value
        total += (unsigned long long)((values[at] < 0) ? -(long long)values[at] : (long long)values[at]);
    }
    return total < PHASE_ENERGY_TOTAL;
}

int phase_energy_ratio(const int *values, unsigned int count, unsigned int period, ExactRational *ratio)
{
    if ((period < 2u) || (period >= count))
    {
        return 0;
    }
    const PhaseEnergies energies = phase_energies(values, count, period);
    const ExactRational freedom = exact_rational((long long)(count - period), (long long)(period - 1u));
    return energies.ok && (energies.within.part.sign > 0) &&
           exact_rational_quotient(&energies.between, &energies.within, ratio) &&
           exact_rational_product(ratio, &freedom, ratio);
}

void phase_energy_period(const int *values, unsigned int count, unsigned int reach, PhasePeriod *best)
{
    ExactRational ratio;
    const unsigned int top = (reach < count) ? reach : (count - 1u);
    best->found = 0;
    best->period = 0u;
    for (unsigned int period = 2u; (count >= PHASE_ENERGY_VALUES) && (period <= top); period += 1u)
    {
        if (phase_energy_ratio(values, count, period, &ratio) &&
            (!best->found || (exact_rational_order(&ratio, &best->ratio) > 0)))
        {
            best->found = 1;
            best->period = period;
            best->ratio = ratio;
        }
    }
}

void phase_energy_band(const int *values, unsigned int count, unsigned int reach, unsigned int draws, unsigned int seed,
                       PhaseShuffle shuffled, int *room, PhaseBand *band)
{
    PhasePeriod best;
    band->drawn = 0u;
    for (unsigned int draw = 0u; draw < draws; draw += 1u)
    {
        shuffled(values, count, seed + draw, room);
        phase_energy_period(room, count, reach, &best);
        if (best.found)
        {
            const int first = band->drawn == 0u;
            band->low = (first || (exact_rational_order(&best.ratio, &band->low) < 0)) ? best.ratio : band->low;
            band->high = (first || (exact_rational_order(&best.ratio, &band->high) > 0)) ? best.ratio : band->high;
            band->drawn += 1u;
        }
    }
}
