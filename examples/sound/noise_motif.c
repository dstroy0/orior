// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_motif.c: a motif of three values that comes back at places with no period, with a noise on its center. The
// places with the same two neighbors are one group, and the mean of their centers is the true value.
//
// The floor is a motif that comes one time only. Its group has one place, and no other place speaks for its value
#include "memoria_operor/memoria_operor.h"

#include "noise_rows.h"

#define MOTIF_KINDS 4u
#define MOTIF_COPIES 20u
#define MOTIF_COUNT (MOTIF_KINDS * MOTIF_COPIES)
#define MOTIF_WIDTH 3u
#define MOTIF_VALUES (MOTIF_COUNT * MOTIF_WIDTH)
#define MOTIF_NOISE 9u
#define MOTIF_ONCE 6u
#define MOTIF_WRONG_PERIOD 4u

// the left value, the center and the right value of each motif
static const int s_motifs[MOTIF_KINDS][MOTIF_WIDTH] = {{10, 100, 20}, {30, 150, 40}, {50, 200, 60}, {70, 130, 80}};

// A place with the two values beside it as one number
typedef struct
{
    unsigned long long beside;
    unsigned int at;
} MotifPlace;

static int motif_order(const void *left, const void *right)
{
    const MotifPlace *const one = (const MotifPlace *)left;
    const MotifPlace *const other = (const MotifPlace *)right;
    if (one->beside != other->beside)
    {
        return (one->beside < other->beside) ? -1 : 1;
    }
    return (one->at < other->at) ? -1 : ((one->at > other->at) ? 1 : 0);
}

static unsigned long long motif_beside(const int *values, unsigned int at)
{
    // Explicit casts of values from 0 to 255
    return ((unsigned long long)(unsigned int)values[at - 1u] << 32u) | (unsigned int)values[at + 1u];
}

// Each place with the mean of its group, from the places in the order of their neighbors. The two ends keep their own
// values. The answer is how many groups have more than one place
static unsigned int motif_means(const int *values, unsigned int count, ExactRational *means)
{
    MotifPlace places[MOTIF_VALUES];
    MotifPlace spare[MOTIF_VALUES];
    const unsigned int inside = count - 2u;
    unsigned int groups = 0u;
    for (unsigned int at = 0u; at < inside; at += 1u)
    {
        places[at] = (MotifPlace){.beside = motif_beside(values, at + 1u), .at = at + 1u};
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = places, .bytes = EMBED_SIZEOF(MotifPlace), .scratch = spare,
                     .count = (embed_word)inside, .order = motif_order);
    unsigned int start = 0u;
    while (start < inside)
    {
        unsigned int end = start;
        long long sum = 0LL;
        while ((end < inside) && (places[end].beside == places[start].beside))
        {
            sum += values[places[end].at];
            end += 1u;
        }
        const ExactRational mean = exact_rational(sum, (long long)(end - start));
        for (unsigned int member = start; member < end; member += 1u)
        {
            means[places[member].at] = mean;
        }
        groups += ((end - start) > 1u) ? 1u : 0u;
        start = end;
    }
    means[0] = exact_rational(values[0], 1LL);
    means[count - 1u] = exact_rational(values[count - 1u], 1LL);
    return groups;
}

// The same means by another route: each place goes over all of the others and takes those with its neighbors
static void motif_means_scanned(const int *values, unsigned int count, ExactRational *means)
{
    means[0] = exact_rational(values[0], 1LL);
    means[count - 1u] = exact_rational(values[count - 1u], 1LL);
    for (unsigned int at = 1u; (at + 1u) < count; at += 1u)
    {
        long long sum = 0LL;
        long long members = 0LL;
        for (unsigned int other = 1u; (other + 1u) < count; other += 1u)
        {
            const int same = (values[other - 1u] == values[at - 1u]) && (values[other + 1u] == values[at + 1u]);
            sum += same ? values[other] : 0;
            members += same ? 1LL : 0LL;
        }
        means[at] = exact_rational(sum, members);
    }
}

// the share of the noise that the means take off the centers alone
static ExactRational motif_share(const int *noisy, const ExactRational *means, const int *clean, unsigned int count)
{
    PhaseRemoval removal;
    phase_removal_begun(&removal);
    for (unsigned int at = 1u; at < count; at += MOTIF_WIDTH)
    {
        phase_removal_put(&removal, noisy[at], &means[at], clean[at]);
    }
    return phase_removal_share(&removal);
}

// The motifs in a drawn order. The noise of each kind is ten drawn values and the same ten with the other sign
static void motif_drawn(int *signal, int *clean)
{
    int order[MOTIF_COUNT];
    int noise[MOTIF_KINDS][MOTIF_COPIES];
    unsigned int used[MOTIF_KINDS] = {0u};
    ZetaTwister twister;
    twister_seed(&twister, NOISE_SEED);
    for (unsigned int at = 0u; at < MOTIF_COUNT; at += 1u)
    {
        // Explicit cast of a kind below MOTIF_KINDS
        order[at] = (int)(at / MOTIF_COPIES);
    }
    drawn_scene_turned(&twister, order, MOTIF_COUNT);
    for (unsigned int kind = 0u; kind < MOTIF_KINDS; kind += 1u)
    {
        for (unsigned int at = 0u; at < (MOTIF_COPIES / 2u); at += 1u)
        {
            noise[kind][at] = 1 + (int)twister_below(&twister, MOTIF_NOISE);
            noise[kind][at + (MOTIF_COPIES / 2u)] = -noise[kind][at];
        }
        drawn_scene_turned(&twister, noise[kind], MOTIF_COPIES);
    }
    for (unsigned int at = 0u; at < MOTIF_COUNT; at += 1u)
    {
        const int kind = order[at];
        for (unsigned int part = 0u; part < MOTIF_WIDTH; part += 1u)
        {
            clean[(at * MOTIF_WIDTH) + part] = s_motifs[kind][part];
            signal[(at * MOTIF_WIDTH) + part] = s_motifs[kind][part];
        }
        signal[(at * MOTIF_WIDTH) + 1u] += noise[kind][used[kind]];
        used[kind] += 1u;
    }
}

// The null: the centers in a drawn order, with the neighbors as they were. The groups stay, and they say nothing about
// a center
static void motif_null(const int *signal, const int *clean, unsigned int groups, ExactRational *means, NoiseRow *row)
{
    int centers[MOTIF_COUNT];
    int shuffled[MOTIF_VALUES];
    VerbaLinea words = mmgr_line_over(row->null, NOISE_TEXT);
    for (unsigned int at = 0u; at < MOTIF_COUNT; at += 1u)
    {
        centers[at] = signal[(at * MOTIF_WIDTH) + 1u];
    }
    int turned[MOTIF_COUNT];
    drawn_scene_shuffled(centers, MOTIF_COUNT, NOISE_SEED ^ 2u, turned);
    for (unsigned int at = 0u; at < MOTIF_VALUES; at += 1u)
    {
        shuffled[at] = ((at % MOTIF_WIDTH) == 1u) ? turned[at / MOTIF_WIDTH] : signal[at];
    }
    (void)motif_means(shuffled, MOTIF_VALUES, means);
    const ExactRational share = motif_share(shuffled, means, clean, MOTIF_VALUES);
    mmgr_line_decimal(&words, groups, 1u);
    mmgr_line_put(&words, " contexts recur; live recovers 100%, but with the centers shuffled the same grouping "
                          "recovers ");
    noise_share_put(&words, &share);
    (void)mmgr_line_finish(&words);
}

static void motif_once(ExactRational *means, NoiseRow *row)
{
    static const int s_once[MOTIF_ONCE] = {90, 111, 91, 70, 222, 71};
    static const int s_clean[MOTIF_ONCE] = {90, 100, 91, 70, 200, 71};
    NoiseFloor *const floor = &row->floors[0];
    floor->label = "a context that recurs only once (occurrences)";
    floor->steps = 1u;
    floor->parameters[0] = 1u;
    (void)motif_means(s_once, MOTIF_ONCE, means);
    floor->shares[0] = motif_share(s_once, means, s_clean, MOTIF_ONCE);
    row->floor = floor->shares[0];
}

void noise_motif(NoiseRow *row)
{
    static ExactRational s_means[MOTIF_VALUES];
    static ExactRational s_scanned[MOTIF_VALUES];
    int signal[MOTIF_VALUES];
    int clean[MOTIF_VALUES];
    ExactRational phases[MOTIF_WRONG_PERIOD];
    const ExactRational one = exact_rational(1LL, 1LL);
    *row = (NoiseRow){.name = "recurring motif",
                      .reference = "context mean (radius 1)",
                      .routes = {"similar_background", "similar_background_scanned"},
                      .wrong_reference = "phase mean (period 4)",
                      .untouched = 1,
                      .agree = 1};
    motif_drawn(signal, clean);
    const unsigned int groups = motif_means(signal, MOTIF_VALUES, s_means);
    motif_means_scanned(signal, MOTIF_VALUES, s_scanned);
    row->removed = motif_share(signal, s_means, clean, MOTIF_VALUES);
    for (unsigned int at = 0u; at < MOTIF_VALUES; at += 1u)
    {
        ExactRational broken = s_means[at];
        if ((at % MOTIF_WIDTH) == 1u)
        {
            (void)exact_rational_sum(&broken, &one, &broken);
        }
        row->agree = row->agree && (exact_rational_order(&s_means[at], &s_scanned[at]) == 0);
        row->splits = row->splits || (exact_rational_order(&s_means[at], &broken) != 0);
    }
    motif_null(signal, clean, groups, s_means, row);
    motif_once(s_means, row);

    (void)motif_means(clean, MOTIF_VALUES, s_means);
    for (unsigned int at = 1u; at < MOTIF_VALUES; at += MOTIF_WIDTH)
    {
        const ExactRational center = exact_rational(clean[at], 1LL);
        row->untouched = row->untouched && (exact_rational_order(&s_means[at], &center) == 0);
    }

    (void)phase_means(signal, MOTIF_VALUES, MOTIF_WRONG_PERIOD, phases);
    for (unsigned int at = 0u; at < MOTIF_VALUES; at += 1u)
    {
        s_means[at] = phases[at % MOTIF_WRONG_PERIOD];
    }
    row->wrong = motif_share(signal, s_means, clean, MOTIF_VALUES);
}
