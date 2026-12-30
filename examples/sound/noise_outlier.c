// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_outlier.c: a few wrong samples on a signal that is flat near each place. The neighbors of a sample give a
// median and a largest distance from it. A sample past that distance is one that they cannot make, and it takes their
// median. This is the filter of Hampel with no constant in it.
//
// It has two floors. Two impulses in one window can hide each other. On a signal that goes up, the median of a window
// is near the true value and not always equal to it
#include "memoria_operor/memoria_operor.h"

#include "noise_rows.h"

#define OUTLIER_FLAT 20u
#define OUTLIER_LEVELS 4u
#define OUTLIER_VALUES (OUTLIER_FLAT * OUTLIER_LEVELS)
#define OUTLIER_RADIUS 3u
#define OUTLIER_WINDOW ((2u * OUTLIER_RADIUS) + 1u)
#define OUTLIER_COUNT 6u
#define OUTLIER_CROWDS 3u

static const int s_levels[OUTLIER_LEVELS] = {50, 120, 200, 80};
static const unsigned int s_crowds[OUTLIER_CROWDS] = {6u, 12u, 20u};

static int outlier_order(const void *left, const void *right)
{
    const int one = *(const int *)left;
    const int other = *(const int *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// the window of a place in the order of its values. The answer is how many it has
static unsigned int outlier_window(const int *values, unsigned int at, int window[OUTLIER_WINDOW])
{
    const unsigned int low = (at < OUTLIER_RADIUS) ? 0u : (at - OUTLIER_RADIUS);
    unsigned int count = 0u;
    int spare[OUTLIER_WINDOW];
    for (unsigned int one = low; (one < OUTLIER_VALUES) && (one <= (at + OUTLIER_RADIUS)); one += 1u)
    {
        window[count] = values[one];
        count += 1u;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = window, .bytes = EMBED_SIZEOF(int), .scratch = spare,
                     .count = (embed_word)count, .order = outlier_order);
    return count;
}

static int outlier_size(int value)
{
    return (value < 0) ? -value : value;
}

// 1 where a sample is farther from the median of its neighbors than any neighbor is. A place with no full window is
// never one
static int outlier_is(const int *values, unsigned int at)
{
    if ((at < OUTLIER_RADIUS) || ((at + OUTLIER_RADIUS) >= OUTLIER_VALUES))
    {
        return 0;
    }
    const int median = noise_window_median(values, OUTLIER_VALUES, at, OUTLIER_RADIUS, 0);
    int farthest = 0;
    for (unsigned int one = at - OUTLIER_RADIUS; one <= (at + OUTLIER_RADIUS); one += 1u)
    {
        const int apart = outlier_size(values[one] - median);
        farthest = ((one != at) && (apart > farthest)) ? apart : farthest;
    }
    return outlier_size(values[at] - median) > farthest;
}

// the signal with the median of the neighbors at each outlier. The answer is how many it had
static unsigned int outlier_restored(const int *values, int *restored)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < OUTLIER_VALUES; at += 1u)
    {
        const int is = outlier_is(values, at);
        restored[at] = is ? noise_window_median(values, OUTLIER_VALUES, at, OUTLIER_RADIUS, 0) : values[at];
        count += is ? 1u : 0u;
    }
    return count;
}

static ExactRational outlier_share(const int *noisy, const int *clean)
{
    int restored[OUTLIER_VALUES];
    (void)outlier_restored(noisy, restored);
    return noise_whole_share(noisy, restored, clean, OUTLIER_VALUES);
}

// Up to OUTLIER_COUNT places of a drawn order with no two of them in one window. With `flat`, a place near a step of
// the signal is not one of them. The answer is how many there are
static unsigned int outlier_places(ZetaTwister *twister, int flat, unsigned int places[OUTLIER_COUNT])
{
    unsigned int order[OUTLIER_VALUES];
    unsigned int count = 0u;
    const unsigned int from = flat ? 0u : OUTLIER_RADIUS;
    const unsigned int drawn = OUTLIER_VALUES - (2u * from);
    noise_places(twister, drawn, drawn, order);
    for (unsigned int at = 0u; (at < drawn) && (count < OUTLIER_COUNT); at += 1u)
    {
        const unsigned int place = order[at] + from;
        const unsigned int in = place % OUTLIER_FLAT;
        int free = !flat || ((in > OUTLIER_RADIUS) && (in < (OUTLIER_FLAT - OUTLIER_RADIUS - 1u)));
        for (unsigned int before = 0u; before < count; before += 1u)
        {
            const unsigned int apart = (places[before] > place) ? (places[before] - place) : (place - places[before]);
            free = free && (apart > OUTLIER_WINDOW);
        }
        if (free)
        {
            places[count] = place;
            count += 1u;
        }
    }
    return count;
}

static void outlier_floors(const int *clean, NoiseRow *row)
{
    NoiseFloor *const crowd = &row->floors[0];
    NoiseFloor *const ramp = &row->floors[1];
    ZetaTwister twister;
    crowd->label = "impulses allowed to crowd, two per window mask one (count)";
    crowd->steps = OUTLIER_CROWDS;
    for (unsigned int step = 0u; step < OUTLIER_CROWDS; step += 1u)
    {
        int noisy[OUTLIER_VALUES];
        unsigned int places[OUTLIER_VALUES];
        for (unsigned int at = 0u; at < OUTLIER_VALUES; at += 1u)
        {
            noisy[at] = clean[at];
        }
        twister_seed(&twister, NOISE_SEED ^ s_crowds[step]);
        noise_places(&twister, OUTLIER_VALUES, s_crowds[step], places);
        for (unsigned int hit = 0u; hit < s_crowds[step]; hit += 1u)
        {
            noisy[places[hit]] = noise_byte(&twister, clean[places[hit]]);
        }
        crowd->parameters[step] = s_crowds[step];
        crowd->shares[step] = outlier_share(noisy, clean);
    }
    row->floor = crowd->shares[1];

    int up[OUTLIER_VALUES];
    int dirty[OUTLIER_VALUES];
    unsigned int hits[OUTLIER_COUNT];
    for (unsigned int at = 0u; at < OUTLIER_VALUES; at += 1u)
    {
        // Explicit cast of a place below 80
        up[at] = 20 + (int)at;
        dirty[at] = up[at];
    }
    twister_seed(&twister, NOISE_SEED ^ 0xA5u);
    const unsigned int count = outlier_places(&twister, 0, hits);
    for (unsigned int hit = 0u; hit < count; hit += 1u)
    {
        dirty[hits[hit]] += 90;
    }
    ramp->label = "a varying ramp restores to the median, not exactly (impulses)";
    ramp->steps = 1u;
    ramp->parameters[0] = count;
    ramp->shares[0] = outlier_share(dirty, up);
}

// The median of each window by the order of its values and by a count of them, against the mean of the window. The mean
// is also the method that is wrong for this noise
static void outlier_routes(const int *signal, const int *clean, NoiseRow *row)
{
    PhaseRemoval removal;
    phase_removal_begun(&removal);
    row->agree = 1;
    row->splits = 0;
    for (unsigned int at = 0u; at < OUTLIER_VALUES; at += 1u)
    {
        int window[OUTLIER_WINDOW];
        long long sum = 0LL;
        const unsigned int count = outlier_window(signal, at, window);
        for (unsigned int one = 0u; one < count; one += 1u)
        {
            sum += window[one];
        }
        const int median = window[(count != 0u) ? ((count - 1u) / 2u) : 0u];
        const ExactRational mean = exact_rational(sum, count);
        row->agree = row->agree && (median == noise_window_median(signal, OUTLIER_VALUES, at, OUTLIER_RADIUS, 1));
        row->splits = row->splits || (sum != ((long long)median * count));
        phase_removal_put(&removal, signal[at], &mean, clean[at]);
    }
    row->wrong = phase_removal_share(&removal);
}

void noise_outlier(NoiseRow *row)
{
    int clean[OUTLIER_VALUES];
    int signal[OUTLIER_VALUES];
    int restored[OUTLIER_VALUES];
    unsigned int places[OUTLIER_COUNT];
    ZetaTwister twister;
    VerbaLinea words = mmgr_line_over(row->null, NOISE_TEXT);
    *row = (NoiseRow){.name = "sparse outlier",
                      .reference = "window median (radius 3)",
                      .routes = {"window_median", "window_median_counted"},
                      .wrong_reference = "window mean"};
    for (unsigned int at = 0u; at < OUTLIER_VALUES; at += 1u)
    {
        clean[at] = s_levels[at / OUTLIER_FLAT];
        signal[at] = clean[at];
    }
    twister_seed(&twister, NOISE_SEED);
    const unsigned int count = outlier_places(&twister, 1, places);
    for (unsigned int hit = 0u; hit < count; hit += 1u)
    {
        signal[places[hit]] = (clean[places[hit]] + 37) % 256;
    }
    const unsigned int found = outlier_restored(signal, restored);
    row->removed = noise_whole_share(signal, restored, clean, OUTLIER_VALUES);
    outlier_routes(signal, clean, row);
    outlier_floors(clean, row);
    const unsigned int quiet = outlier_restored(clean, restored);
    row->untouched = 1;
    for (unsigned int at = 0u; at < OUTLIER_VALUES; at += 1u)
    {
        row->untouched = row->untouched && (restored[at] == clean[at]);
    }
    mmgr_line_put(&words, "flagged ");
    mmgr_line_decimal(&words, found, 1u);
    mmgr_line_put(&words, " = the impulses; a clean signal draws ");
    mmgr_line_decimal(&words, quiet, 1u);
    mmgr_line_put(&words, " flags (band drawn from neighbors)");
    (void)mmgr_line_finish(&words);
}
