// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_impulse.c: impulses that put another value at a few places of a signal with a period. The most frequent value
// of each phase gives the true one back.
//
// It has two floors. One value that comes again and again in a phase wins at more than half of it. Impulses with
// different values do not agree with each other, and the true value then wins with less than half
#include "compute/instrument/exact_period/exact_period.h"

#include "noise_rows.h"

#define IMPULSE_PERIOD 5u
#define IMPULSE_CYCLES 24u
#define IMPULSE_VALUES (IMPULSE_PERIOD * IMPULSE_CYCLES)
#define IMPULSE_COUNT (IMPULSE_VALUES / 8u)
#define IMPULSE_NULL_SEED 0x51F7u
#define IMPULSE_STUCK 255

static const int s_cycle[IMPULSE_PERIOD] = {30, 90, 150, 210, 60};
static const unsigned int s_stuck[NOISE_STEPS] = {3u, 8u, 12u, 14u};
static const unsigned int s_scattered[NOISE_STEPS] = {3u, 8u, 12u, 16u};

// the share that the most frequent value of each phase takes off
static ExactRational impulse_share(const int *signal, const int *clean)
{
    int picked[IMPULSE_PERIOD];
    int cleaned[IMPULSE_VALUES];
    phase_majority(signal, IMPULSE_VALUES, IMPULSE_PERIOD, picked);
    for (unsigned int at = 0u; at < IMPULSE_VALUES; at += 1u)
    {
        cleaned[at] = picked[at % IMPULSE_PERIOD];
    }
    return noise_whole_share(signal, cleaned, clean, IMPULSE_VALUES);
}

// The two routes, and seven values with no majority, where they must differ
static void impulse_routes(const int *signal, NoiseRow *row)
{
    static const int s_none[7] = {0, 0, 0, 10, 10, 20, 20};
    int majority[IMPULSE_PERIOD];
    int median[IMPULSE_PERIOD];
    int one = 0;
    int other = 0;
    phase_majority(signal, IMPULSE_VALUES, IMPULSE_PERIOD, majority);
    phase_median(signal, IMPULSE_VALUES, IMPULSE_PERIOD, median);
    row->agree = 1;
    for (unsigned int phase = 0u; phase < IMPULSE_PERIOD; phase += 1u)
    {
        row->agree = row->agree && (majority[phase] == median[phase]);
    }
    phase_majority(s_none, 7u, 1u, &one);
    phase_median(s_none, 7u, 1u, &other);
    row->splits = one != other;
}

static int impulse_period(const int *values, ExactPeriod *period)
{
    ExactPoint points[IMPULSE_VALUES];
    for (unsigned int at = 0u; at < IMPULSE_VALUES; at += 1u)
    {
        // Explicit cast of a byte
        points[at] = (ExactPoint){.along = {(long long)at}, .value = (unsigned int)values[at]};
    }
    return exact_period(points, IMPULSE_VALUES, 0u, NOISE_PLACE, period);
}

static int impulse_null(const int *signal, NoiseRow *row)
{
    int shuffled[IMPULSE_VALUES];
    ExactPeriod live;
    ExactPeriod dead;
    VerbaLinea words = mmgr_line_over(row->null, NOISE_TEXT);
    drawn_scene_shuffled(signal, IMPULSE_VALUES, IMPULSE_NULL_SEED, shuffled);
    const int ok = impulse_period(signal, &live) && impulse_period(shuffled, &dead);
    if (ok)
    {
        mmgr_line_put(&words, "live exact period ");
        mmgr_line_decimal_signed(&words, live.period);
        mmgr_line_put(&words, " at agreement ");
        mmgr_line_decimal(&words, live.agrees, 1u);
        mmgr_line_put(&words, "; a shuffle's best is period ");
        mmgr_line_decimal_signed(&words, dead.period);
        mmgr_line_put(&words, " at agreement ");
        mmgr_line_decimal(&words, dead.agrees, 1u);
    }
    (void)mmgr_line_finish(&words);
    return ok;
}

static void impulse_floors(const int *clean, NoiseRow *row)
{
    NoiseFloor *const stuck = &row->floors[0];
    NoiseFloor *const scattered = &row->floors[1];
    stuck->label = "one stuck value filling a phase class (count)";
    stuck->steps = NOISE_STEPS;
    scattered->label = "scattered impulses, plurality stays robust past half (per-class count)";
    scattered->steps = NOISE_STEPS;
    for (unsigned int step = 0u; step < NOISE_STEPS; step += 1u)
    {
        int one[IMPULSE_VALUES];
        int many[IMPULSE_VALUES];
        ZetaTwister twister;
        for (unsigned int at = 0u; at < IMPULSE_VALUES; at += 1u)
        {
            const int in = ((at % IMPULSE_PERIOD) == 0u) && ((at / IMPULSE_PERIOD) < s_stuck[step]);
            one[at] = in ? IMPULSE_STUCK : clean[at];
            many[at] = clean[at];
        }
        twister_seed(&twister, NOISE_SEED ^ (s_scattered[step] << 8u));
        for (unsigned int phase = 0u; phase < IMPULSE_PERIOD; phase += 1u)
        {
            unsigned int cycles[IMPULSE_CYCLES];
            noise_places(&twister, IMPULSE_CYCLES, s_scattered[step], cycles);
            for (unsigned int hit = 0u; hit < s_scattered[step]; hit += 1u)
            {
                const unsigned int at = phase + (cycles[hit] * IMPULSE_PERIOD);
                many[at] = noise_byte(&twister, clean[at]);
            }
        }
        stuck->parameters[step] = s_stuck[step];
        stuck->shares[step] = impulse_share(one, clean);
        scattered->parameters[step] = s_scattered[step];
        scattered->shares[step] = impulse_share(many, clean);
    }
    row->floor = stuck->shares[NOISE_STEPS - 1u];
}

// the method of the hum on impulses: the value less the mean of its phase
static ExactRational impulse_wrong(const int *signal, const int *clean)
{
    ExactRational means[IMPULSE_PERIOD];
    PhaseRemoval removal;
    (void)phase_means(signal, IMPULSE_VALUES, IMPULSE_PERIOD, means);
    phase_removal_begun(&removal);
    for (unsigned int at = 0u; at < IMPULSE_VALUES; at += 1u)
    {
        ExactRational rest = exact_rational(signal[at], 1LL);
        (void)exact_rational_difference(&rest, &means[at % IMPULSE_PERIOD], &rest);
        phase_removal_put(&removal, signal[at], &rest, clean[at]);
    }
    return phase_removal_share(&removal);
}

int noise_impulse(NoiseRow *row)
{
    int clean[IMPULSE_VALUES];
    int signal[IMPULSE_VALUES];
    int picked[IMPULSE_PERIOD];
    unsigned int places[IMPULSE_COUNT];
    ZetaTwister twister;
    *row = (NoiseRow){.name = "incoherent impulse",
                      .reference = "phase consensus (period 5)",
                      .routes = {"consensus_majority", "consensus_median"},
                      .wrong_reference = "phase mean (additive)"};
    for (unsigned int at = 0u; at < IMPULSE_VALUES; at += 1u)
    {
        clean[at] = s_cycle[at % IMPULSE_PERIOD];
        signal[at] = clean[at];
    }
    twister_seed(&twister, NOISE_SEED);
    noise_places(&twister, IMPULSE_VALUES, IMPULSE_COUNT, places);
    for (unsigned int hit = 0u; hit < IMPULSE_COUNT; hit += 1u)
    {
        signal[places[hit]] = noise_byte(&twister, clean[places[hit]]);
    }
    row->removed = impulse_share(signal, clean);
    impulse_routes(signal, row);
    impulse_floors(clean, row);
    row->wrong = impulse_wrong(signal, clean);
    phase_majority(clean, IMPULSE_VALUES, IMPULSE_PERIOD, picked);
    row->untouched = 1;
    for (unsigned int phase = 0u; phase < IMPULSE_PERIOD; phase += 1u)
    {
        row->untouched = row->untouched && (picked[phase] == clean[phase]);
    }
    return impulse_null(signal, row);
}
