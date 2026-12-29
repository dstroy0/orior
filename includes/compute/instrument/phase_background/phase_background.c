// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// phase_background.c: the means of the phases by two routes, their most frequent values and medians, and the energy
// left
#include "phase_background.h"

ExactRational phase_mean(const int *values, unsigned int count, unsigned int period, unsigned int phase)
{
    long long sum = 0LL;
    long long members = 0LL;
    for (unsigned int at = phase; at < count; at += period)
    {
        sum += values[at];
        members += 1LL;
    }
    return exact_rational(sum, members);
}

int phase_mean_stepped(const int *values, unsigned int count, unsigned int period, unsigned int phase,
                       ExactRational *mean)
{
    long long seen = 0LL;
    int ok = 1;
    *mean = exact_rational(0LL, 1LL);
    for (unsigned int at = phase; ok && (at < count); at += period)
    {
        ExactRational step = exact_rational(values[at], 1LL);
        seen += 1LL;
        const ExactRational so_far = exact_rational(seen, 1LL);
        ok = exact_rational_difference(&step, mean, &step) && exact_rational_quotient(&step, &so_far, &step) &&
             exact_rational_sum(mean, &step, mean);
    }
    return ok;
}

void phase_means(const int *values, unsigned int count, unsigned int period, ExactRational *means)
{
    for (unsigned int phase = 0u; phase < period; phase += 1u)
    {
        means[phase] = phase_mean(values, count, period, phase);
    }
}

int phase_means_stepped(const int *values, unsigned int count, unsigned int period, ExactRational *means)
{
    int ok = 1;
    for (unsigned int phase = 0u; ok && (phase < period); phase += 1u)
    {
        ok = phase_mean_stepped(values, count, period, phase, &means[phase]);
    }
    return ok;
}

// how many values of a phase are below a value, and how many are equal to it
static void phase_ranked(const int *values, unsigned int count, unsigned int period, unsigned int at,
                         unsigned int *below, unsigned int *equal)
{
    *below = 0u;
    *equal = 0u;
    for (unsigned int other = at % period; other < count; other += period)
    {
        *below += (values[other] < values[at]) ? 1u : 0u;
        *equal += (values[other] == values[at]) ? 1u : 0u;
    }
}

void phase_majority(const int *values, unsigned int count, unsigned int period, int *picked)
{
    for (unsigned int phase = 0u; phase < period; phase += 1u)
    {
        unsigned int most = 0u;
        for (unsigned int at = phase; at < count; at += period)
        {
            unsigned int below = 0u;
            unsigned int equal = 0u;
            phase_ranked(values, count, period, at, &below, &equal);
            if ((equal > most) || ((equal == most) && (values[at] < picked[phase])))
            {
                most = equal;
                picked[phase] = values[at];
            }
        }
    }
}

void phase_median(const int *values, unsigned int count, unsigned int period, int *picked)
{
    for (unsigned int phase = 0u; phase < period; phase += 1u)
    {
        const unsigned int members = (count / period) + ((phase < (count % period)) ? 1u : 0u);
        const unsigned int middle = (members - 1u) / 2u;
        for (unsigned int at = phase; at < count; at += period)
        {
            unsigned int below = 0u;
            unsigned int equal = 0u;
            phase_ranked(values, count, period, at, &below, &equal);
            picked[phase] = ((below <= middle) && (middle < (below + equal))) ? values[at] : picked[phase];
        }
    }
}

void phase_removal_begun(PhaseRemoval *removal)
{
    removal->ok = 1;
    removal->injected = 0LL;
    removal->left = exact_rational(0LL, 1LL);
}

void phase_removal_put(PhaseRemoval *removal, int noisy, const ExactRational *cleaned, int clean)
{
    const long long noise = (long long)noisy - clean;
    const ExactRational target = exact_rational(clean, 1LL);
    ExactRational apart;
    removal->injected += noise * noise;
    removal->ok = removal->ok && exact_rational_difference(cleaned, &target, &apart) &&
                  exact_rational_product(&apart, &apart, &apart) &&
                  exact_rational_sum(&removal->left, &apart, &removal->left);
}

ExactRational phase_removal_share(const PhaseRemoval *removal)
{
    ExactRational share = exact_rational(1LL, 1LL);
    if (removal->injected != 0LL)
    {
        const ExactRational injected = exact_rational(removal->injected, 1LL);
        ExactRational left;
        if (exact_rational_quotient(&removal->left, &injected, &left))
        {
            (void)exact_rational_difference(&share, &left, &share);
        }
    }
    return share;
}
