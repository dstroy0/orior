// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: SND-3-001
//
// The background that a period gives a sound, and how little of it a shuffle also has.
//
//   Usage:  examples/sound/build_sound.sh period_background_and_its_null
//
// The program reads no corpus. Its signal is a scene whose sum over each phase is 0, plus a tone of six values.
//
// The background is the mean of each phase. It says nothing that the phase did not already have. On a signal with a
// period the means are far apart, and the background has energy. A shuffle of the same values has no phase, and its
// means come near to the mean of all. The difference between the two is the only part of the measurement that counts.
#include "compute/instrument/phase_background/phase_background.h"
#include "compute/instrument/phase_energy/phase_energy.h"
#include "platform/platform.h"

#include "../drawn_scene.h"

#define TONE_PERIOD 6u
#define TONE_CYCLES 40u
#define TONE_SWING 24u
#define TONE_VALUES (TONE_PERIOD * TONE_CYCLES)
#define TONE_PEDESTAL 128
#define TONE_SEED 0x53D3u
#define TONE_PERIODS 6u

// one cycle of the tone, whose sum the background gives back
static const int s_tone[TONE_PERIOD] = {10, 40, 70, 40, 10, -20};
static const unsigned int s_periods[TONE_PERIODS] = {2u, 3u, TONE_PERIOD, TONE_PERIOD * 2u, 7u, 11u};

// the signal is on the stack, and the pool holds the work of the fractions and the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 22u;
}

static void tone_value_put(VerbaLinea *line, double value, unsigned int columns)
{
    char cell[32];
    VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
    mmgr_line_fixed(&words, value, 3u, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, columns);
}

static void tone_ratio_put(VerbaLinea *line, const int *values, unsigned int period)
{
    ExactRational ratio;
    if (phase_energy_ratio(values, TONE_VALUES, period, &ratio))
    {
        tone_value_put(line, exact_rational_value(&ratio), 0u);
    }
    else
    {
        mmgr_line_put(line, "none");
    }
}

// the six values of the tone, each of them in quotes where `quoted` is 1
static void tone_put(VerbaLinea *line, int quoted)
{
    for (unsigned int phase = 0u; phase < TONE_PERIOD; phase += 1u)
    {
        mmgr_line_put(line, (phase != 0u) ? ", " : "");
        mmgr_line_put(line, quoted ? "'" : "");
        mmgr_line_decimal_signed(line, s_tone[phase]);
        mmgr_line_put(line, quoted ? "'" : "");
    }
}

static void tone_background_put(VerbaLinea *line, const int *signal)
{
    ExactRational means[TONE_PERIOD];
    (void)phase_means(signal, TONE_VALUES, TONE_PERIOD, means);
    mmgr_line_put(line, "  the phase-mean background at the true period, one cycle:\n    recovered [");
    for (unsigned int phase = 0u; phase < TONE_PERIOD; phase += 1u)
    {
        mmgr_line_put(line, (phase != 0u) ? ", '" : "'");
        exact_rational_put(line, &means[phase]);
        mmgr_line_ch(line, '\'');
    }
    mmgr_line_put(line, "]\n    injected  [");
    tone_put(line, 1);
    mmgr_line_put(line, "]\n    the background is the tone plus the target's phase mean, which is zero by design\n\n");
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    int signal[TONE_VALUES];
    int raised[TONE_VALUES];
    int shuffled[TONE_VALUES];
    drawn_scene(TONE_PERIOD, TONE_CYCLES, TONE_SWING, TONE_SEED, signal);
    for (unsigned int at = 0u; at < TONE_VALUES; at += 1u)
    {
        signal[at] += s_tone[at % TONE_PERIOD];
        raised[at] = signal[at] + TONE_PEDESTAL;
    }
    drawn_scene_shuffled(raised, TONE_VALUES, TONE_SEED, shuffled);

    mmgr_line_put(line, "  the background a period allows, and its null\n  declared inputs: period=");
    mmgr_line_decimal(line, TONE_PERIOD, 1u);
    mmgr_line_put(line, " cycles=");
    mmgr_line_decimal(line, TONE_CYCLES, 1u);
    mmgr_line_put(line, " swing=");
    mmgr_line_decimal(line, TONE_SWING, 1u);
    mmgr_line_put(line, " tone=(");
    tone_put(line, 0);
    mmgr_line_put(line, ") seed=0x53D3\n\n");
    tone_background_put(line, signal);
    mmgr_line_put(line, "  how much of the reading a shuffle also reaches, swept over candidate periods:\n"
                        "  period    live energy      shuffle energy   dispersion live/null\n");
    for (unsigned int at = 0u; at < TONE_PERIODS; at += 1u)
    {
        const ExactRational live = phase_energy_between(raised, TONE_VALUES, s_periods[at]);
        const ExactRational dead = phase_energy_between(shuffled, TONE_VALUES, s_periods[at]);
        char cell[16];
        VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
        mmgr_line_decimal(&words, s_periods[at], 1u);
        (void)mmgr_line_finish(&words);
        mmgr_line_put(line, "  ");
        mmgr_line_put_columns(line, cell, 10u);
        tone_value_put(line, exact_rational_value(&live), 17u);
        tone_value_put(line, exact_rational_value(&dead), 17u);
        tone_ratio_put(line, raised, s_periods[at]);
        mmgr_line_put(line, " / ");
        tone_ratio_put(line, shuffled, s_periods[at]);
        mmgr_line_ch(line, '\n');
    }
    mmgr_line_put(line, "\n  the true period is far above its shuffle; the others sit near it. the reference\n"
                        "  invents nothing a shuffle does not also reach. The part that clears the null is\n"
                        "  the whole reading. This is the null a sound measurement had been missing.\n");
    return 0;
}
