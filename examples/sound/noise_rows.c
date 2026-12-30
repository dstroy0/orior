// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_rows.c: the draws, the window and the shares that more than one noise uses
#include "noise_rows.h"

// the most values of a line that noise_places draws from
#define NOISE_POOL 256u
// a sample draws from a list of all places up to this count, plus a power of 4 above three times the sample
#define NOISE_LIST 21u
#define NOISE_FEW 5u

void noise_value_put(VerbaLinea *line, const ExactRational *value, unsigned int decimals)
{
    ExactRational size = *value;
    size.part.sign = (value->part.sign < 0) ? 1 : value->part.sign;
    const double number = exact_rational_value(&size);
    mmgr_line_fixed(line, (value->part.sign < 0) ? -number : number, decimals, 0u, EMBED_FALSE);
}

void noise_share_put(VerbaLinea *line, const ExactRational *share)
{
    ExactRational size = *share;
    size.part.sign = (share->part.sign < 0) ? 1 : share->part.sign;
    const double number = exact_rational_value(&size) * 100.0;
    mmgr_line_fixed(line, (share->part.sign < 0) ? -number : number, 2u, 0u, EMBED_FALSE);
    mmgr_line_ch(line, '%');
}

int noise_window_median(const int *values, unsigned int count, unsigned int at, unsigned int radius, int alone)
{
    const unsigned int low = (at < radius) ? 0u : (at - radius);
    const unsigned int high = ((at + radius) < count) ? (at + radius + 1u) : count;
    const unsigned int members = (high - low) - (alone ? 0u : 1u);
    const unsigned int middle = (members - 1u) / 2u;
    int median = values[low];
    // the median is the value with the middle place in the count of the values below it and equal to it
    for (unsigned int one = low; one < high; one += 1u)
    {
        unsigned int below = 0u;
        unsigned int equal = 0u;
        for (unsigned int other = low; other < high; other += 1u)
        {
            const int in = alone || (other != at);
            below += (in && (values[other] < values[one])) ? 1u : 0u;
            equal += (in && (values[other] == values[one])) ? 1u : 0u;
        }
        median = ((alone || (one != at)) && (below <= middle) && (middle < (below + equal))) ? values[one] : median;
    }
    return median;
}

ExactRational noise_whole_share(const int *noisy, const int *cleaned, const int *clean, unsigned int count)
{
    PhaseRemoval removal;
    phase_removal_begun(&removal);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const ExactRational value = exact_rational(cleaned[at], 1LL);
        phase_removal_put(&removal, noisy[at], &value, clean[at]);
    }
    return phase_removal_share(&removal);
}

void noise_places(ZetaTwister *twister, unsigned int count, unsigned int wanted, unsigned int *places)
{
    unsigned int list = NOISE_LIST;
    unsigned int power = 1u;
    while ((wanted > NOISE_FEW) && (power < (3u * wanted)))
    {
        power *= 4u;
    }
    list += (wanted > NOISE_FEW) ? power : 0u;
    if (count <= list)
    {
        unsigned int pool[NOISE_POOL];
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            pool[at] = at;
        }
        for (unsigned int at = 0u; (at < wanted) && (at < count); at += 1u)
        {
            const unsigned int drawn = twister_below(twister, count - at);
            places[at] = pool[drawn];
            pool[drawn] = pool[count - at - 1u];
        }
        return;
    }
    for (unsigned int at = 0u; at < wanted; at += 1u)
    {
        int again = 1;
        while (again)
        {
            places[at] = twister_below(twister, count);
            again = 0;
            for (unsigned int before = 0u; before < at; before += 1u)
            {
                again = again || (places[before] == places[at]);
            }
        }
    }
}

int noise_byte(ZetaTwister *twister, int clean)
{
    // Explicit cast of a draw below 256
    const int value = (int)twister_below(twister, 256u);
    return (value != clean) ? value : ((value + 1) % 256);
}
