// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// phase_energy.c: the energies of a period over one common whole, and the walk over the periods
#include "phase_energy.h"

// The energies of a period, each times the count of the values and times the two counts that a phase can have
typedef struct
{
    long long between;
    long long within;
    long long whole;
} PhaseEnergies;

static PhaseEnergies phase_energies(const int *values, unsigned int count, unsigned int period)
{
    // a phase has this many values, or one more where its number is below the remainder
    const long long fewer = (long long)(count / period);
    const long long more = fewer + 1LL;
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
    const long long length = (long long)count;
    PhaseEnergies energies = {.whole = length * fewer * more};
    energies.between = (length * more * fewer_squares) + (length * fewer * more_squares) - (sum * sum * fewer * more);
    energies.within = (((length * squares) - (sum * sum)) * fewer * more) - energies.between;
    return energies;
}

ExactRational phase_energy_between(const int *values, unsigned int count, unsigned int period)
{
    const PhaseEnergies energies = phase_energies(values, count, period);
    return exact_rational(energies.between, energies.whole);
}

int phase_energy_ratio(const int *values, unsigned int count, unsigned int period, ExactRational *ratio)
{
    if ((period < 2u) || (period >= count))
    {
        return 0;
    }
    const PhaseEnergies energies = phase_energies(values, count, period);
    if (energies.within <= 0LL)
    {
        return 0;
    }
    const ExactRational energy = exact_rational(energies.between, energies.within);
    const ExactRational freedom = exact_rational((long long)(count - period), (long long)(period - 1u));
    return exact_rational_product(&energy, &freedom, ratio);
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
