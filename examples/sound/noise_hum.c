// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_hum.c: a hum that adds the same short cycle again and again. The mean of each phase has all of it, and the rest
// is the signal. A signal with energy of its own at that period loses that energy too, and this is the floor
#include "compute/instrument/phase_energy/phase_energy.h"

#include "noise_rows.h"

#define HUM_PERIOD 4u
#define HUM_CYCLES 48u
#define HUM_VALUES (HUM_PERIOD * HUM_CYCLES)
#define HUM_SWING 30u
#define HUM_PEDESTAL 128
#define HUM_REACH 32u
#define HUM_DRAWS 8u
#define HUM_NULL_SEED 0x51F7u
#define HUM_RADIUS 3u

static const int s_hum[HUM_PERIOD] = {-48, -16, 16, 48};
static const unsigned int s_depths[NOISE_STEPS] = {0u, 5u, 15u, 30u};

// the value at a place less the mean of its phase
static ExactRational hum_rest(const int *signal, unsigned int at, const ExactRational *means)
{
    ExactRational rest = exact_rational(signal[at], 1LL);
    (void)exact_rational_difference(&rest, &means[at % HUM_PERIOD], &rest);
    return rest;
}

// the share of the hum that the means of the phases take off
static ExactRational hum_share(const int *signal, const int *target)
{
    ExactRational means[HUM_PERIOD];
    PhaseRemoval removal;
    (void)phase_means(signal, HUM_VALUES, HUM_PERIOD, means);
    phase_removal_begun(&removal);
    for (unsigned int at = 0u; at < HUM_VALUES; at += 1u)
    {
        const ExactRational rest = hum_rest(signal, at, means);
        phase_removal_put(&removal, signal[at], &rest, target[at]);
    }
    return phase_removal_share(&removal);
}

static int hum_same(const ExactRational *one, const ExactRational *other)
{
    int same = 1;
    for (unsigned int phase = 0u; phase < HUM_PERIOD; phase += 1u)
    {
        same = same && (exact_rational_order(&one[phase], &other[phase]) == 0);
    }
    return same;
}

// The two routes of the means against each other, and against a mean over one value too many
static void hum_routes(const int *signal, NoiseRow *row)
{
    ExactRational means[HUM_PERIOD];
    ExactRational stepped[HUM_PERIOD];
    ExactRational broken[HUM_PERIOD];
    const ExactRational less = exact_rational(HUM_CYCLES, HUM_CYCLES + 1u);
    const int ok = phase_means(signal, HUM_VALUES, HUM_PERIOD, means) &&
                   phase_means_stepped(signal, HUM_VALUES, HUM_PERIOD, stepped);
    for (unsigned int phase = 0u; phase < HUM_PERIOD; phase += 1u)
    {
        (void)exact_rational_product(&means[phase], &less, &broken[phase]);
    }
    row->agree = ok && hum_same(means, stepped);
    row->splits = !hum_same(means, broken) && !hum_same(stepped, broken);
}

static void hum_null(const int *signal, NoiseRow *row)
{
    int raised[HUM_VALUES];
    int room[HUM_VALUES];
    PhasePeriod live;
    PhaseBand band;
    VerbaLinea words = mmgr_line_over(row->null, NOISE_TEXT);
    for (unsigned int at = 0u; at < HUM_VALUES; at += 1u)
    {
        raised[at] = signal[at] + HUM_PEDESTAL;
    }
    phase_energy_period(raised, HUM_VALUES, HUM_REACH, &live);
    phase_energy_band(raised, HUM_VALUES, HUM_REACH, HUM_DRAWS, HUM_NULL_SEED, drawn_scene_shuffled, room, &band);
    mmgr_line_put(&words, "period ");
    mmgr_line_decimal(&words, live.period, 1u);
    mmgr_line_put(&words, " at ratio ");
    noise_value_put(&words, &live.ratio, 1u);
    mmgr_line_put(&words, " vs null band ");
    noise_value_put(&words, &band.low, 2u);
    mmgr_line_put(&words, "..");
    noise_value_put(&words, &band.high, 2u);
    mmgr_line_put(&words, " over ");
    mmgr_line_decimal(&words, HUM_DRAWS, 1u);
    mmgr_line_put(&words, " shuffles");
    (void)mmgr_line_finish(&words);
}

void noise_hum(NoiseRow *row)
{
    int target[HUM_VALUES];
    int signal[HUM_VALUES];
    int medians[HUM_VALUES];
    ExactRational quiet[HUM_PERIOD];
    *row = (NoiseRow){.name = "coherent hum",
                      .reference = "phase mean (period 4)",
                      .routes = {"mean_background", "mean_background_incremental"},
                      .wrong_reference = "window median"};
    drawn_scene(HUM_PERIOD, HUM_CYCLES, HUM_SWING, NOISE_SEED, target);
    for (unsigned int at = 0u; at < HUM_VALUES; at += 1u)
    {
        signal[at] = target[at] + s_hum[at % HUM_PERIOD];
    }
    row->removed = hum_share(signal, target);
    hum_routes(signal, row);
    hum_null(signal, row);

    // a signal with no hum has a mean of 0 at each phase, and nothing goes from it
    (void)phase_means(target, HUM_VALUES, HUM_PERIOD, quiet);
    row->untouched = 1;
    for (unsigned int phase = 0u; phase < HUM_PERIOD; phase += 1u)
    {
        row->untouched = row->untouched && (quiet[phase].part.sign == 0);
    }

    NoiseFloor *const floor = &row->floors[0];
    floor->label = "target energy at the hum's period (depth)";
    floor->steps = NOISE_STEPS;
    for (unsigned int step = 0u; step < NOISE_STEPS; step += 1u)
    {
        int shaped[HUM_VALUES];
        int dirty[HUM_VALUES];
        for (unsigned int at = 0u; at < HUM_VALUES; at += 1u)
        {
            // Explicit cast of a depth of at most 30
            shaped[at] = target[at] + (((at % HUM_PERIOD) == 0u) ? (int)s_depths[step] : 0);
            dirty[at] = shaped[at] + s_hum[at % HUM_PERIOD];
        }
        floor->parameters[step] = s_depths[step];
        floor->shares[step] = hum_share(dirty, shaped);
    }
    row->floor = floor->shares[2];

    for (unsigned int at = 0u; at < HUM_VALUES; at += 1u)
    {
        medians[at] = noise_window_median(signal, HUM_VALUES, at, HUM_RADIUS, 1);
    }
    row->wrong = noise_whole_share(signal, medians, target, HUM_VALUES);
}
