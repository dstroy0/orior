// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_terms_camera.cu: the camera, lines, flicker and neighbors
#include "platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"
#include "noise_terms_internal.h"

static void terms_within(SimResults *results, const char *what, long long read, long long expected, long long tolerance)
{
    VerbaLinea *const line = &results->line;
    mmgr_line_put(line, "    ");
    mmgr_line_put(line, what);
    mmgr_line_put(line, ": read ");
    mmgr_line_decimal_signed(line, read);
    mmgr_line_put(line, ", the plant predicts ");
    mmgr_line_decimal_signed(line, expected);
    mmgr_line_put(line, " within ");
    mmgr_line_decimal_signed(line, tolerance);
    mmgr_line_ch(line, '\n');
    const long long apart = (read > expected) ? (read - expected) : (expected - read);
    sim_check(results, apart <= tolerance, what);
}

void terms_camera(SimCamera *camera)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = camera, .bytes = EMBED_SIZEOF(*camera), .val = 0);
    camera->key = TERMS_KEY;
    camera->offset = TERMS_OFFSET;
    camera->gain = 1ULL;
    camera->read_square = TERMS_READ_SQUARE;
    camera->pattern_range = TERMS_PATTERN_RANGE;
    camera->shot = SIM_SHOT_POISSON;
}

int terms_render(SimResults *results, const SimScene *scene, const SimCamera *camera, unsigned short *device_lanes,
                 unsigned short *lanes, unsigned long long count)
{
    unsigned long long clipped = 0ULL;
    const int ok = sim_render(results, scene, camera, device_lanes, EMBED_NULL, EMBED_NULL, &clipped) &&
                   sim_status_check(
                       results, !platform_device_crossed_out(lanes, device_lanes, count * EMBED_SIZEOF(unsigned short)),
                       "lanes read");
    sim_check(results, ok && (clipped == 0ULL), "the scene rendered with no lane clipped");
    return ok && (clipped == 0ULL);
}

// The eight measurements of the lines against what the planted row, column and plane variances predict. Each offset
// of variance v for each frame puts `2 v` into the frame difference, whose independent variance is `2 V`. The
// whole-plane ratios read `1000 + 1000 L v / V`, with L the voxels that share it. The static measurements read
// `1000 v / V`.
void terms_lines(SimResults *results, const unsigned short *lanes, unsigned long long row_square,
                 unsigned long long column_square, unsigned long long plane_square)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    long long readings[NOISE_PLANE_READINGS];
    const int ok = noise_lines_volume(lanes, TERMS_EXTENT, &TERMS_SETTINGS, readings, platform_place_g_program_owner,
                                      &error) == 0L;
    sim_check(results, ok, "the lines read the volume");
    if (ok == 0)
    {
        return;
    }
    // every product below is far under 2^63 at these sizes
    const long long square = (long long)TERMS_VALUE_SQUARE;
    const long long rows = 1000LL + ((1000LL * (long long)(TERMS_WIDTH * row_square)) / square);
    const long long columns = 1000LL + ((1000LL * (long long)(TERMS_HEIGHT * column_square)) / square);
    const long long plane = 1000LL + ((1000LL * (long long)(TERMS_HEIGHT * TERMS_WIDTH * plane_square)) / square);
    const long long expected[NOISE_PLANE_READINGS] = {rows,
                                                      columns,
                                                      plane,
                                                      2LL * square,
                                                      (1000LL * (long long)row_square) / square,
                                                      (1000LL * (long long)column_square) / square,
                                                      (1000LL * (long long)plane_square) / square,
                                                      2000LL * square};
    const long long tolerance[NOISE_PLANE_READINGS] = {10LL + ((rows * TERMS_LINE_PARTS) / 1000LL),
                                                       10LL + ((columns * TERMS_LINE_PARTS) / 1000LL),
                                                       30LL + ((plane * TERMS_PLANE_PARTS) / 1000LL),
                                                       2LL,
                                                       3LL,
                                                       3LL,
                                                       6LL,
                                                       1000LL};
    const char *const labels[NOISE_PLANE_READINGS] = {
        "whole planes, rows per mille",       "whole planes, columns per mille", "whole planes, the plane per mille",
        "whole planes, the independent part", "static, var_row / s per mille",   "static, var_col / s per mille",
        "static, var_plane / s per mille",    "static, s in thousandths"};
    for (unsigned int measurement = 0u; measurement < NOISE_PLANE_READINGS; measurement += 1u)
    {
        terms_within(results, labels[measurement], readings[measurement], expected[measurement],
                     tolerance[measurement]);
    }
}

// pairs t in [0, frames - lag) whose octave's block, t >> octave, differs from that of t + lag
static unsigned long long terms_crossings(unsigned long long lag, unsigned int octave)
{
    unsigned long long crossed = 0ULL;
    for (unsigned long long frame = 0ULL; (frame + lag) < TERMS_FRAMES; frame += 1ULL)
    {
        crossed += ((frame >> octave) != ((frame + lag) >> octave)) ? 1ULL : 0ULL;
    }
    return crossed;
}

// The measurements of the structure function against the plant. At lag k over n_k pairs, the mean square of the frame
// difference is `2 V`. Each octave adds `2 f` times the share of pairs whose block changes. Thus `D(k) n_k` is
// proportional to `V n_k + f C(k)`, with `C(k)` the count of the pairs that cross a block over every octave. Both
// routes read the same ratio.
void terms_flicker(SimResults *results, const unsigned short *lanes, unsigned long long flicker_square,
                   unsigned int octaves)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    unsigned long long per_mille[NOISE_FLICKER_LAGS];
    unsigned long long neighbor_per_mille[NOISE_FLICKER_LAGS];
    const int ok = noise_flicker_volume(lanes, TERMS_EXTENT, &TERMS_SETTINGS, per_mille, neighbor_per_mille,
                                        platform_place_g_program_owner, &error) == 0L;
    sim_check(results, ok, "the flicker pass read the volume");
    if (ok == 0)
    {
        return;
    }
    unsigned long long weight[NOISE_FLICKER_LAGS];
    unsigned long long pairs[NOISE_FLICKER_LAGS];
    for (unsigned int lag = 0u; lag < NOISE_FLICKER_LAGS; lag += 1u)
    {
        pairs[lag] = TERMS_FRAMES - (1ULL << lag);
        weight[lag] = TERMS_VALUE_SQUARE * pairs[lag];
        for (unsigned int octave = 0u; octave < octaves; octave += 1u)
        {
            weight[lag] += flicker_square * terms_crossings(1ULL << lag, octave);
        }
    }
    const char *const labels[NOISE_FLICKER_LAGS] = {"lag 1", "lag 2", "lag 4", "lag 8", "lag 16", "lag 32", "lag 64"};
    for (unsigned int lag = 0u; lag < NOISE_FLICKER_LAGS; lag += 1u)
    {
        // each factor is below 2^20 here. The product is far under 2^63
        const long long expected = (long long)((1000ULL * weight[lag] * pairs[0]) / (weight[0] * pairs[lag]));
        mmgr_line_put(&results->line, "    ");
        mmgr_line_put(&results->line, labels[lag]);
        mmgr_line_ch(&results->line, '\n');
        // a mean square per mille is far below 2^63
        terms_within(results, "  the frame difference", (long long)per_mille[lag], expected, 10LL);
        terms_within(results, "  less its x neighbor's", (long long)neighbor_per_mille[lag], expected, 10LL);
    }
}

// The neighbor pass against the plant. A mix of planes next to each other shares no draw between planes two or more
// apart. Every radius past the first along z reads 0 in the null and in the mix alike.
void terms_neighbors(SimResults *results, const unsigned short *lanes, long long expected_z)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    long long per_mille[NOISE_NEIGHBOR_RADII];
    const int ok = noise_neighbors_volume(lanes, TERMS_EXTENT, &TERMS_SETTINGS, per_mille,
                                          platform_place_g_program_owner, &error) == 0L;
    sim_check(results, ok, "the neighbor pass read the volume");
    if (ok == 0)
    {
        return;
    }
    terms_within(results, "z neighbor, per mille", per_mille[0], expected_z, 6LL);
    terms_within(results, "y neighbor, per mille", per_mille[1], 0LL, 5LL);
    terms_within(results, "x neighbor, per mille", per_mille[2], 0LL, 5LL);
    const char *const labels[NOISE_NEIGHBOR_RADII - ENGINE_AXES] = {
        "2 planes on along z, per mille", "4 planes on along z, per mille", "8 planes on along z, per mille",
        "16 planes on along z, per mille", "32 planes on along z, per mille"};
    for (unsigned int radius = ENGINE_AXES; radius < NOISE_NEIGHBOR_RADII; radius += 1u)
    {
        terms_within(results, labels[radius - ENGINE_AXES], per_mille[radius], 0LL, 5LL);
    }
}

// The shot law read back by the moment pass. At S electrons, with the variance `r^2` of the read draw (symmetric:
// third cumulant 0, fourth `-r^2/2`), a Poisson shot gives `k2 = S + r^2`, `k3 = S` and `k4 = S - r^2/2`. The
// symmetric shot gives `k2 = S + r^2`, `k3 = 0` and `k4 = -S/2 - r^2/2`. Each tolerance is about 5 standard errors of
// the mean over the static blocks of 5 frames.
void terms_shot_law(SimResults *results, const unsigned short *lanes, unsigned long long law)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    long long cumulants[NOISE_MOMENT_CUMULANTS];
    const int ok = noise_moments_volume(lanes, TERMS_EXTENT, &TERMS_SETTINGS, cumulants, platform_place_g_program_owner,
                                        &error) == 0L;
    sim_check(results, ok, "the moment pass read the volume");
    if (ok == 0)
    {
        return;
    }
    // the scene's electrons and the read variance are each far below 2^31
    const long long shot = (long long)TERMS_SHOT_BACKGROUND;
    const long long read = (long long)TERMS_READ_SQUARE;
    const int poisson = law == SIM_SHOT_POISSON;
    const long long expected[NOISE_MOMENT_CUMULANTS] = {1000LL * (shot + read), poisson ? (1000LL * shot) : 0LL,
                                                        poisson ? ((1000LL * shot) - (500LL * read))
                                                                : ((-500LL * shot) - (500LL * read))};
    const long long range[NOISE_MOMENT_CUMULANTS] = {100LL, 500LL, 7000LL};
    const char *const labels[NOISE_MOMENT_CUMULANTS] = {
        "the second cumulant, thousandths", "the third cumulant, thousandths", "the fourth cumulant, thousandths"};
    for (unsigned int order = 0u; order < NOISE_MOMENT_CUMULANTS; order += 1u)
    {
        terms_within(results, labels[order], cumulants[order], expected[order], range[order]);
    }
}

// numerator / denominator, the denominator positive, within range_numerator / range_denominator of expected_numerator
// / expected_denominator: the difference cross-multiplied, |numerator ed rd - en denominator rd| against rn
// denominator ed
void terms_ratio_within(SimResults *results, const char *what, const OriorExactInteger *numerator,
                        const OriorExactInteger *denominator, long long expected_numerator,
                        unsigned long long expected_denominator, unsigned long long range_numerator,
                        unsigned long long range_denominator)
{
    VerbaLinea *const line = &results->line;
    mmgr_line_put(line, "    ");
    mmgr_line_put(line, what);
    mmgr_line_put(line, ": read ");
    sim_ratio_print(line, numerator, denominator, 4u);
    mmgr_line_put(line, ", the plant predicts ");
    // printed in lowest terms: a magnitude below 2^63 re-signs exactly
    unsigned long long common =
        (expected_numerator < 0LL) ? (unsigned long long)(-expected_numerator) : (unsigned long long)expected_numerator;
    unsigned long long other = expected_denominator;
    while (other != 0ULL)
    {
        const unsigned long long rest = common % other;
        common = other;
        other = rest;
    }
    common = (common == 0ULL) ? 1ULL : common;
    // the common factor divides the numerator's magnitude. The quotient preserves its sign and range
    mmgr_line_decimal_signed(line, expected_numerator / (long long)common);
    if ((expected_denominator / common) != 1ULL)
    {
        mmgr_line_ch(line, '/');
        mmgr_line_decimal(line, expected_denominator / common, 1u);
    }
    mmgr_line_put(line, " within ");
    mmgr_line_decimal(line, range_numerator, 1u);
    if (range_denominator != 1ULL)
    {
        mmgr_line_ch(line, '/');
        mmgr_line_decimal(line, range_denominator, 1u);
    }
    mmgr_line_ch(line, '\n');
    OriorExactInteger left;
    OriorExactInteger right;
    OriorExactInteger term;
    sim_exact_signed(&term, expected_numerator);
    int ok = sim_exact_scaled(numerator, expected_denominator, &left) &&
             sim_exact_scaled(&left, range_denominator, &left) && sim_exact_product(&term, denominator, &right) &&
             sim_exact_scaled(&right, range_denominator, &right) && sim_exact_less(&left, &right, &left);
    left.sign = (left.sign < 0) ? 1 : left.sign;
    ok = ok && sim_exact_scaled(denominator, range_numerator, &right) &&
         sim_exact_scaled(&right, expected_denominator, &right) && (orior_exact_compare(&left, &right) <= 0);
    sim_check(results, ok, what);
}
