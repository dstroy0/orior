// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_periodic_test.c: the reader of periodic interference, on the host body of period. The field has 4 frames of 64
// rows and 96 columns. It holds a level, a profile of period 12 along the columns and a draw from 0 to 7.
//
// The period of the columns must be 12, and the rows must have none. The profile of the field with no draw must equal
// the planted profile. The depth of the profile, shifted by noise_term_lowest, must strip and restore every sample. The
// refusals: an axis of the frames, a period of 0, and a period past the axis.
//
//     utils/test/includes/compute/instrument/noise_catalog/noise_periodic_test.sh
#include "../../../../../../includes/compute/instrument/noise_catalog/noise_periodic.h"
#include "../../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 26u;
}

#define NOISE_PERIODIC_TEST_FRAMES 4u
#define NOISE_PERIODIC_TEST_ROWS 64u
#define NOISE_PERIODIC_TEST_COLUMNS 96u
#define NOISE_PERIODIC_TEST_PERIOD 12u
#define NOISE_PERIODIC_TEST_SAMPLES                                                                                    \
    (NOISE_PERIODIC_TEST_FRAMES * NOISE_PERIODIC_TEST_ROWS * NOISE_PERIODIC_TEST_COLUMNS)

typedef struct
{
    unsigned int checks;
    unsigned int failed;
    unsigned long long state;
} NoisePeriodicTestCtx;

static NoisePeriodicTestCtx s_periodic_test = {0u, 0u, 0x9E3779B97F4A7C15ULL};

static void noise_periodic_check(int held, const char *what)
{
    s_periodic_test.checks += 1u;
    s_periodic_test.failed += (held != 0) ? 0u : 1u;
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, (held != 0) ? "  ok   " : "  FAIL ");
    mmgr_line_put(output_line, what);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

static unsigned long long noise_periodic_next(void)
{
    s_periodic_test.state ^= s_periodic_test.state << 13u;
    s_periodic_test.state ^= s_periodic_test.state >> 7u;
    s_periodic_test.state ^= s_periodic_test.state << 17u;
    return s_periodic_test.state;
}

// The planted profile: a ramp of 12 steps of 40, then the field at `level` plus the profile and, where `drawn` is 1, a
// draw from 0 to 7
static const unsigned short noise_periodic_planted[NOISE_PERIODIC_TEST_PERIOD] = {0u,   40u,  80u,  120u, 160u, 200u,
                                                                                  240u, 280u, 320u, 360u, 400u, 440u};

static void noise_periodic_filled(unsigned short *samples, unsigned short level, int drawn)
{
    for (unsigned int at = 0u; at < NOISE_PERIODIC_TEST_SAMPLES; at += 1u)
    {
        const unsigned int column = at % NOISE_PERIODIC_TEST_COLUMNS;
        const unsigned int draw = (drawn != 0) ? (unsigned int)(noise_periodic_next() % 8ULL) : 0u;
        // at max 1000 + 440 + 7, below 65536
        samples[at] = (unsigned short)(level + noise_periodic_planted[column % NOISE_PERIODIC_TEST_PERIOD] + draw);
    }
}

int program_main(int count, char **arguments)
{
    (void)count;
    (void)arguments;
    static unsigned short samples[NOISE_PERIODIC_TEST_SAMPLES];
    static unsigned short source[NOISE_PERIODIC_TEST_SAMPLES];
    static unsigned short values[NOISE_PERIODIC_TEST_FRAMES * NOISE_PERIODIC_TEST_COLUMNS];
    unsigned short profile[NOISE_PERIODIC_TEST_PERIOD];
    NoiseField field = {.samples = samples,
                        .frames = NOISE_PERIODIC_TEST_FRAMES,
                        .rows = NOISE_PERIODIC_TEST_ROWS,
                        .columns = NOISE_PERIODIC_TEST_COLUMNS};
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0u);

    noise_periodic_filled(samples, 1000u, 0);
    noise_periodic_check(noise_profile_read(&field, NOISE_AXIS_COLUMN, NOISE_PERIODIC_TEST_PERIOD, profile,
                                            platform_place_g_program_owner) &&
                             (profile[0] == 1000u) && (profile[11] == 1440u),
                         "the profile of the field with no draw is the level plus the planted profile");

    noise_periodic_filled(samples, 1000u, 1);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = source, .src = samples, .bytes = EMBED_SIZEOF(samples));
    unsigned long long periods[2] = {0ULL, 0ULL};
    noise_periodic_check(noise_periods_read(&field, periods, &error) && (periods[1] == NOISE_PERIODIC_TEST_PERIOD),
                         "the period of the columns is 12");
    noise_periodic_check(periods[0] == 0ULL, "the rows have no period");

    const NoiseTerm term = {.shape = NOISE_SHAPE_DEPTH, .axis = NOISE_AXIS_COLUMN, .values = values};
    long long lowest = 0LL;
    int ok = noise_profile_read(&field, NOISE_AXIS_COLUMN, NOISE_PERIODIC_TEST_PERIOD, profile,
                                platform_place_g_program_owner);
    noise_profile_depth(&field, NOISE_AXIS_COLUMN, NOISE_PERIODIC_TEST_PERIOD, profile, values);
    ok = ok && noise_term_lowest(&field, &term, &lowest);
    for (unsigned int at = 0u; at < (NOISE_PERIODIC_TEST_FRAMES * NOISE_PERIODIC_TEST_COLUMNS); at += 1u)
    {
        values[at] = (unsigned short)(values[at] + (unsigned short)lowest);
    }
    ok = ok && noise_term_stripped(&field, &term);
    unsigned short least = 65535u;
    unsigned short most = 0u;
    for (unsigned int at = 0u; at < NOISE_PERIODIC_TEST_SAMPLES; at += 1u)
    {
        least = (samples[at] < least) ? samples[at] : least;
        most = (samples[at] > most) ? samples[at] : most;
    }
    noise_periodic_check(ok && (least == 0u) && (most <= 8u),
                         "the strip of the shifted term leaves the draws, from 0, with no wrap");
    ok = ok && noise_term_restored(&field, &term);
    noise_periodic_check(
        ok && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = samples, .other = source, .bytes = EMBED_SIZEOF(samples)) == 0),
        "the restore gives every sample back");

    noise_periodic_check(!noise_profile_read(&field, NOISE_AXIS_FRAME, 4ULL, profile, platform_place_g_program_owner),
                         "an axis of the frames is refused");
    noise_periodic_check(!noise_profile_read(&field, NOISE_AXIS_COLUMN, 0ULL, profile, platform_place_g_program_owner),
                         "a period of 0 is refused");
    noise_periodic_check(!noise_profile_read(&field, NOISE_AXIS_ROW, 65ULL, profile, platform_place_g_program_owner),
                         "a period past the axis is refused");

    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  noise periodic test: ");
    mmgr_line_decimal(output_line, s_periodic_test.checks, 1u);
    mmgr_line_put(output_line, " checks, ");
    mmgr_line_decimal(output_line, s_periodic_test.failed, 1u);
    mmgr_line_put(output_line, " failed\n");
    platform_line_out_ended();
    return (s_periodic_test.failed == 0u) ? 0 : 1;
}
