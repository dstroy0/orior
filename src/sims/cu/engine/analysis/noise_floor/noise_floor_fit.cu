// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_floor_fit.cu: fits, bins, spreads and main
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"
#include "noise_floor_internal.h"

// the line over the level through exact_types' least-squares line (build plan item 38). Each level is a place, and
// its squares a total, at scale 1 on both
static int floor_fit(const unsigned long long *count, const unsigned long long *total, FloorLine *fit)
{
    OriorExactLineSums sums;
    orior_exact_line_sums_zero(&sums);
    fit->samples = 0ULL;
    int ok = 1;
    for (unsigned long long level = 0ULL; ok && (level < FLOOR_LEVELS); level += 1ULL)
    {
        if (count[level] == 0ULL)
        {
            continue;
        }
        fit->samples += count[level];
        OriorExactInteger measured;
        sim_exact_unsigned(&measured, total[level]);
        ok = orior_exact_line_sums_add(&sums, count[level], level, &measured) == ORIOR_EXACT_OK;
    }
    OriorExactLine line;
    ok = ok && (orior_exact_line_fit(&sums, 1ULL, 1ULL, &line) == ORIOR_EXACT_OK);
    if (ok != 0)
    {
        fit->slope = line.slope;
        fit->intercept = line.intercept;
        fit->denominator = line.denominator;
    }
    return ok;
}

static void floor_print_fit(VerbaLinea *line, const char *name, const FloorLine *fit)
{
    mmgr_line_put(line, name);
    mmgr_line_put(line, "slope ");
    sim_ratio_print(line, &fit->slope, &fit->denominator, 4u);
    mmgr_line_put(line, ", intercept ");
    sim_ratio_print(line, &fit->intercept, &fit->denominator, 3u);
    mmgr_line_put(line, ", over ");
    mmgr_line_decimal(line, fit->samples, 1u);
    mmgr_line_put(line, " pairs\n");
}

static int floor_bins_open(SimResults *results, FloorBins *bins)
{
    bins->count = EMBED_NULL;
    bins->total = EMBED_NULL;
    int ok = sim_status_check(results,
                              !platform_device_room_taken(FLOOR_LEVELS * EMBED_SIZEOF(unsigned long long),
                                                          platform_place_g_program_owner, 1, (void **)&bins->count),
                              "bins");
    ok = ok && sim_status_check(results,
                                !platform_device_room_taken(FLOOR_LEVELS * EMBED_SIZEOF(unsigned long long),
                                                            platform_place_g_program_owner, 1, (void **)&bins->total),
                                "bins");
    ok = ok && sim_status_check(results,
                                !platform_device_filled(bins->count, (unsigned char)(0),
                                                        FLOOR_LEVELS * EMBED_SIZEOF(unsigned long long)),
                                "bins zero");
    ok = ok && sim_status_check(results,
                                !platform_device_filled(bins->total, (unsigned char)(0),
                                                        FLOOR_LEVELS * EMBED_SIZEOF(unsigned long long)),
                                "bins zero");
    return ok;
}

static int floor_bins_fit(SimResults *results, const FloorBins *bins, unsigned long long *count,
                          unsigned long long *total, FloorLine *fit)
{
    int ok = sim_status_check(
        results, !platform_device_crossed_out(count, bins->count, FLOOR_LEVELS * EMBED_SIZEOF(unsigned long long)),
        "bins read");
    ok = ok &&
         sim_status_check(
             results, !platform_device_crossed_out(total, bins->total, FLOOR_LEVELS * EMBED_SIZEOF(unsigned long long)),
             "bins read");
    return ok && floor_fit(count, total, fit);
}

static void floor_bins_close(FloorBins *bins)
{
    platform_device_given(bins->total, platform_place_g_program_owner);
    platform_device_given(bins->count, platform_place_g_program_owner);
}

// The spreads of the truth route: `D^2` times a bound on the variance of its intercept and of its slope (Derived).
//
// A pair whose signal is constant at S reads `y = d^2`, with `d = X' - X` and
// `X = offset + pattern + g Poisson(S) + read`. The read is `Binomial(4 r^2, 1/2) - 2 r^2`, with
// `kappa4 = -r^2 / 2`. The pattern cancels in d. Then `sigma^2 = g^2 S + r^2`, `k4 = kappa4(X) = g^4 S - r^2 / 2`,
// `kappa4(d) = 2 k4`, and `var(y) = v = 8 sigma^4 + 2 k4`.
//
// Two pairs that share a frame have `cov(y, y') = c = mu4 - sigma^4 = 2 sigma^4 + k4 >= 0`. Pairs that share none are
// independent. The bound assumes that pairs correlate only within the run of static pairs of one voxel, and a run has
// one level. Thus each run carries one weight. A run of m pairs has the variance
// `m v + 2 (m - 1) c = m (v + 2 c) - 2 c <= m u`, with
// `u = v + 2 c = 12 sigma^4 + 4 k4 = 12 (g^2 S + r^2)^2 + 4 g^4 S - 2 r^2`.
//
// Let N, A and B be the sums of the counts of 1, S and `S^2`, and `D = N B - A^2`. The intercept of the fit is
// `a D = sum y (B - A S)`, and its slope is `b D = sum y (N S - A)`. Then
// `Va = sum_S count(S) (B - A S)^2 u(S) >= D^2 var(a)` and `Vb = sum_S count(S) (N S - A)^2 u(S) >= D^2 var(b)`.
static int floor_spreads(const unsigned long long *count, const SimCamera *camera, OriorExactInteger *intercept_spread,
                         OriorExactInteger *slope_spread)
{
    OriorExactInteger samples;
    OriorExactInteger along;
    OriorExactInteger along_square;
    orior_exact_zero(&samples);
    orior_exact_zero(&along);
    orior_exact_zero(&along_square);
    orior_exact_zero(intercept_spread);
    orior_exact_zero(slope_spread);
    int ok = 1;
    for (unsigned long long level = 0ULL; ok && (level < FLOOR_LEVELS); level += 1ULL)
    {
        if (count[level] == 0ULL)
        {
            continue;
        }
        OriorExactInteger number;
        OriorExactInteger weighted;
        OriorExactInteger squared;
        sim_exact_unsigned(&number, count[level]);
        ok = sim_exact_sum(&samples, &number, &samples) && sim_exact_scaled(&number, level, &weighted) &&
             sim_exact_sum(&along, &weighted, &along) && sim_exact_scaled(&weighted, level, &squared) &&
             sim_exact_sum(&along_square, &squared, &along_square);
    }
    OriorExactInteger gain;
    OriorExactInteger gain_square;
    OriorExactInteger gain_fourth;
    OriorExactInteger read;
    OriorExactInteger read_twice;
    sim_exact_unsigned(&gain, camera->gain);
    sim_exact_unsigned(&read, camera->read_square);
    ok = ok && sim_exact_product(&gain, &gain, &gain_square) &&
         sim_exact_product(&gain_square, &gain_square, &gain_fourth) && sim_exact_scaled(&read, 2ULL, &read_twice);
    for (unsigned long long level = 0ULL; ok && (level < FLOOR_LEVELS); level += 1ULL)
    {
        if (count[level] == 0ULL)
        {
            continue;
        }
        // u(S) = 12 (g^2 S + r^2)^2 + 4 g^4 S - 2 r^2, non-negative for a whole r^2
        OriorExactInteger shot;
        OriorExactInteger variance;
        OriorExactInteger fourth;
        OriorExactInteger fourth_twelve;
        OriorExactInteger shot_fourth;
        OriorExactInteger spread;
        OriorExactInteger unit;
        // a level is below 2^18. 4 S fits a word
        ok = sim_exact_scaled(&gain_square, level, &shot) && sim_exact_sum(&shot, &read, &variance) &&
             sim_exact_product(&variance, &variance, &fourth) && sim_exact_scaled(&fourth, 12ULL, &fourth_twelve) &&
             sim_exact_scaled(&gain_fourth, 4ULL * level, &shot_fourth) &&
             sim_exact_sum(&fourth_twelve, &shot_fourth, &spread) && sim_exact_less(&spread, &read_twice, &unit);
        // the intercept's weight B - A S and the slope's N S - A, each squared, times count(S) u(S)
        OriorExactInteger product;
        OriorExactInteger weight;
        OriorExactInteger weight_square;
        OriorExactInteger counted;
        OriorExactInteger term;
        ok = ok && sim_exact_scaled(&along, level, &product) && sim_exact_less(&along_square, &product, &weight) &&
             sim_exact_product(&weight, &weight, &weight_square) &&
             sim_exact_scaled(&weight_square, count[level], &counted) && sim_exact_product(&counted, &unit, &term) &&
             sim_exact_sum(intercept_spread, &term, intercept_spread);
        ok = ok && sim_exact_scaled(&samples, level, &product) && sim_exact_less(&product, &along, &weight) &&
             sim_exact_product(&weight, &weight, &weight_square) &&
             sim_exact_scaled(&weight_square, count[level], &counted) && sim_exact_product(&counted, &unit, &term) &&
             sim_exact_sum(slope_spread, &term, slope_spread);
    }
    return ok;
}

static void floor_print_correlation(VerbaLinea *line, const char *name, unsigned long long product,
                                    unsigned long long here)
{
    // the call accumulated the product total modulo `2^64`, and its magnitude is below `2^63`
    const long long signed_product = (long long)product;
    OriorExactInteger top;
    OriorExactInteger bottom;
    sim_exact_signed(&top, signed_product);
    sim_exact_unsigned(&bottom, here);
    mmgr_line_put(line, name);
    mmgr_line_put(line, "sum d d' ");
    mmgr_line_decimal_signed(line, signed_product);
    mmgr_line_put(line, ", over sum d^2 ");
    mmgr_line_decimal(line, here, 1u);
    mmgr_line_put(line, ": ");
    sim_ratio_print(line, &top, &bottom, 4u);
    mmgr_line_ch(line, '\n');
}

static void floor_transfer(SimResults *results, const SimScene *scene, const SimCamera *camera,
                           unsigned short *device_lanes, unsigned int *device_signal)
{
    const unsigned long long voxels = sim_scene_voxels(scene);
    FloorBins bins[FLOOR_ROUTES];
    FloorCoherence *device_coherence = EMBED_NULL;
    int ok = 1;
    for (unsigned int route = 0u; route < FLOOR_ROUTES; route += 1u)
    {
        ok = floor_bins_open(results, &bins[route]) && ok;
    }
    ok =
        ok && sim_status_check(results,
                               !platform_device_room_taken(EMBED_SIZEOF(FloorCoherence), platform_place_g_program_owner,
                                                           1, (void **)&device_coherence),
                               "coherence");
    ok = ok && sim_status_check(
                   results, !platform_device_filled(device_coherence, (unsigned char)(0), EMBED_SIZEOF(FloorCoherence)),
                   "coherence zero");
    if (ok)
    {
        const unsigned long long blocks = sim_launch_blocks((scene->frames - 1ULL) * voxels, SIM_RENDER_THREADS);
        // the grid is below 2^31 blocks here
        PLATFORM_DEVICE_LAUNCH(floor_transfer_kernel, (unsigned int)blocks, (unsigned int)SIM_RENDER_THREADS, 0u,
                               device_lanes, device_signal, scene->frames, voxels, scene->extent[2], bins[0], bins[1],
                               bins[2], device_coherence);
        ok = sim_status_check(results, !platform_device_waited(), "transfer: launch");
        ok = ok && sim_status_check(results, !platform_device_waited(), "transfer: run");
    }
    unsigned long long *const count = (unsigned long long *)platform_cell_taken(
        (unsigned long long)(FLOOR_LEVELS * EMBED_SIZEOF(unsigned long long)),
        (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const total = (unsigned long long *)platform_cell_taken(
        (unsigned long long)(FLOOR_LEVELS * EMBED_SIZEOF(unsigned long long)),
        (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    // the truth route's counts, retained for its spreads after the other routes reuse count
    unsigned long long *const truth_count = (unsigned long long *)platform_cell_taken(
        (unsigned long long)(FLOOR_LEVELS * EMBED_SIZEOF(unsigned long long)),
        (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    ok = ok && (count != EMBED_NULL) && (total != EMBED_NULL) && (truth_count != EMBED_NULL);
    FloorLine fit[FLOOR_ROUTES];
    for (unsigned int route = 0u; ok && (route < FLOOR_ROUTES); route += 1u)
    {
        ok = floor_bins_fit(results, &bins[route], count, total, &fit[route]);
        if (ok && (route == 0u))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = truth_count, .src = count,
                       .bytes = FLOOR_LEVELS * EMBED_SIZEOF(unsigned long long));
        }
    }
    FloorCoherence coherence;
    ok = ok && sim_status_check(
                   results, !platform_device_crossed_out(&coherence, device_coherence, EMBED_SIZEOF(FloorCoherence)),
                   "coherence read");
    sim_check(results, ok, "the transfer curve's three routes were measured");
    // the truth route's D = N B - A^2, checked positive before any ratio over it
    const int spanned = ok && (fit[0].denominator.sign > 0);
    sim_check(results, spanned, "the truth route's levels span two: D = N B - A^2 > 0");
    if (ok)
    {
        VerbaLinea *const line = &results->line;
        mmgr_line_put(line, "  the photon transfer curve, frame differences d = I(t+1) - I(t) over ");
        mmgr_line_decimal(line, coherence.pairs, 1u);
        mmgr_line_put(line, " pairs; planted gain ");
        mmgr_line_decimal(line, camera->gain, 1u);
        mmgr_line_put(line, ", read variance ");
        mmgr_line_decimal(line, camera->read_square, 1u);
        mmgr_line_ch(line, '\n');
        mmgr_line_put(line, "    truth, motion removed exactly (signal unchanged), d^2 on S: law slope 2 g^2 = ");
        mmgr_line_decimal(line, 2ULL * camera->gain * camera->gain, 1u);
        mmgr_line_put(line, ", intercept 2 r^2 = ");
        mmgr_line_decimal(line, 2ULL * camera->read_square, 1u);
        mmgr_line_ch(line, '\n');
        floor_print_fit(line, "      ", &fit[0]);
        mmgr_line_put(line, "    data only, every pair, d^2 on I(t) + I(t+1): law slope g = ");
        mmgr_line_decimal(line, camera->gain, 1u);
        mmgr_line_ch(line, '\n');
        floor_print_fit(line, "      ", &fit[1]);
        mmgr_line_put(line, "    data only, neighbor coherence, (d - d')^2 on the four lanes' sum: law slope g = ");
        mmgr_line_decimal(line, camera->gain, 1u);
        mmgr_line_ch(line, '\n');
        floor_print_fit(line, "      ", &fit[2]);

        // the truth route's standard errors squared, SE^2 = V / D^2, from floor_spreads' bounds (Derived); every check
        // squares both sides against 25 V, exact
        OriorExactInteger intercept_spread;
        OriorExactInteger slope_spread;
        OriorExactInteger denominator_square;
        const int spread = spanned && floor_spreads(truth_count, camera, &intercept_spread, &slope_spread) &&
                           sim_exact_product(&fit[0].denominator, &fit[0].denominator, &denominator_square);
        sim_check(results, spread, "the truth route's spreads were formed");
        if (spread != 0)
        {
            mmgr_line_put(line, "      SE^2 bounded above: intercept ");
            sim_ratio_print(line, &intercept_spread, &denominator_square, 8u);
            mmgr_line_put(line, ", slope ");
            sim_ratio_print(line, &slope_spread, &denominator_square, 8u);
            mmgr_line_ch(line, '\n');
        }
        OriorExactInteger law;
        OriorExactInteger scaled;
        OriorExactInteger apart;
        OriorExactInteger apart_square;
        OriorExactInteger bound;
        sim_exact_unsigned(&law, 2ULL * camera->gain * camera->gain);
        ok = spread && sim_exact_product(&law, &fit[0].denominator, &scaled) &&
             sim_exact_less(&fit[0].slope, &scaled, &apart) && sim_exact_product(&apart, &apart, &apart_square) &&
             sim_exact_scaled(&slope_spread, FLOOR_ERROR_RANGE_SQUARED, &bound) &&
             (orior_exact_compare(&apart_square, &bound) <= 0);
        sim_check(results, ok, "the truth route's slope lies within 5 SE_b of 2 g^2");
        sim_exact_unsigned(&law, 2ULL * camera->read_square);
        ok = spread && sim_exact_product(&law, &fit[0].denominator, &scaled) &&
             sim_exact_less(&fit[0].intercept, &scaled, &apart) && sim_exact_product(&apart, &apart, &apart_square) &&
             sim_exact_scaled(&intercept_spread, FLOOR_ERROR_RANGE_SQUARED, &bound) &&
             (orior_exact_compare(&apart_square, &bound) <= 0);
        sim_check(results, ok, "the truth route's intercept lies within 5 SE_a of 2 r^2");
        ok = spread && (fit[0].intercept.sign > 0) &&
             sim_exact_product(&fit[0].intercept, &fit[0].intercept, &apart_square) &&
             sim_exact_scaled(&intercept_spread, FLOOR_ERROR_RANGE_SQUARED, &bound) &&
             (orior_exact_compare(&apart_square, &bound) >= 0);
        sim_check(results, ok, "the truth route's intercept is at least 5 SE_a above 0: the read noise is there");

        mmgr_line_put(line, "  the neighbor coherence of d (x against x + 1)\n");
        floor_print_correlation(line, "    truth-static pairs: ", coherence.neighbor_product, coherence.square_here);
        floor_print_correlation(line, "    every pair:         ", coherence.neighbor_product_all,
                                coherence.square_here_all);
        // the magnitude of the product total is below `2^63`. The call reads it back signed
        const long long product = (long long)coherence.neighbor_product;
        OriorExactInteger left;
        OriorExactInteger right;
        OriorExactInteger term;
        sim_exact_signed(&term, product);
        ok = sim_exact_product(&term, &term, &left);
        sim_exact_unsigned(&term, coherence.square_here);
        sim_exact_unsigned(&right, coherence.square_beside);
        ok = ok && sim_exact_product(&term, &right, &right);
        // twenty-five, the tolerance squared, is a small positive constant
        ok = ok && sim_exact_scaled(&right, (unsigned long long)FLOOR_CORRELATION_RANGE_SQUARED, &right);
        sim_exact_unsigned(&term, coherence.both_static);
        ok = ok && sim_exact_product(&left, &term, &left) && (orior_exact_compare(&left, &right) <= 0);
        sim_check(results, ok, "static pairs' neighbor correlation lies within 5 / sqrt(N) of 0, about 4.1 sigma");
    }
    platform_cell_released(truth_count, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(total, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(count, (unsigned int)platform_place_g_program_owner);
    platform_device_given(device_coherence, platform_place_g_program_owner);
    for (unsigned int route = 0u; route < FLOOR_ROUTES; route += 1u)
    {
        floor_bins_close(&bins[route]);
    }
}

int program_main(int argc, char **argv)
{
    // a sim of the device runs on the device alone. On a machine with none it says so and runs no check
    if (!platform_device_required(&argc, argv))
    {
        return 1;
    }
    char line_buffer[SIM_LINE_CAPACITY];
    SimResults results;
    sim_open(&results, line_buffer);
    mmgr_line_put(&results.line, "  the noise floor, measured on the camera law with the answer known\n");

    FloorStream *const streams =
        (FloorStream *)platform_cell_taken((unsigned long long)(FLOOR_STREAMS * EMBED_SIZEOF(FloorStream)),
                                           (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const lengths =
        (unsigned int *)platform_cell_taken((unsigned long long)(FLOOR_STREAMS * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const regenerated =
        (unsigned int *)platform_cell_taken((unsigned long long)(FLOOR_STREAMS * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = (streams != EMBED_NULL) && (lengths != EMBED_NULL) && (regenerated != EMBED_NULL);
    sim_check(&results, ok, "stream buffers");

    SimBody body[FLOOR_FOUNDERS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = body, .bytes = EMBED_SIZEOF(body), .val = 0);
    SimScene scene;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &scene, .bytes = EMBED_SIZEOF(scene), .val = 0);
    scene.frames = 24ULL;
    scene.extent[0] = 20ULL;
    scene.extent[1] = 96ULL;
    scene.extent[2] = 96ULL;
    scene.background = 40ULL;
    scene.ramp = 2ULL;
    scene.bodies = FLOOR_FOUNDERS;
    scene.body = body;
    SimDraws draws;
    draws.key = FLOOR_KEY;
    draws.counter = 0ULL;
    sim_founders_draw(&draws, &scene, body, FLOOR_FOUNDERS);
    SimCamera camera;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &camera, .bytes = EMBED_SIZEOF(camera), .val = 0);
    camera.key = FLOOR_KEY;
    camera.offset = 100ULL;
    camera.gain = 1ULL;
    camera.read_square = 3ULL;
    camera.pattern_range = 8ULL;
    camera.shot = 1ULL;

    // The streams on the device, then the camera-law scene of 24 frames of 20 x 96 x 96 lanes. The scene's lanes and
    // signal stay beside a render, the bit planes' streams, or the transfer's bins and coherence
    const unsigned long long lanes_count = scene.frames * sim_scene_voxels(&scene);
    const unsigned long long scene_held = platform_cell_bytes(lanes_count * EMBED_SIZEOF(unsigned short)) +
                                          platform_cell_bytes(lanes_count * EMBED_SIZEOF(unsigned int));
    const unsigned long long bins = platform_cell_bytes(FLOOR_LEVELS * EMBED_SIZEOF(unsigned long long));
    const unsigned long long transfer =
        (FLOOR_ROUTES * 2ULL * bins) + platform_cell_bytes(EMBED_SIZEOF(FloorCoherence));
    const unsigned long long planes = floor_massey_bytes(floor_plane_streams(lanes_count));
    unsigned long long most = sim_render_bytes(&scene, 0);
    most = (planes > most) ? planes : most;
    most = (transfer > most) ? transfer : most;
    const unsigned long long streams_bytes = floor_massey_bytes(FLOOR_STREAMS);
    const unsigned long long declared = ((scene_held + most) > streams_bytes) ? (scene_held + most) : streams_bytes;
    ok = ok && sim_job_submit(&results, "noise_floor", 0, EMBED_NULL, declared);
    if (ok)
    {
        floor_mock(&results, streams, lengths, regenerated);
        floor_random(&results, streams, lengths, regenerated);
    }
    sim_flush(&results);

    unsigned short *const lanes = (unsigned short *)platform_cell_taken(
        (unsigned long long)((embed_word)lanes_count * EMBED_SIZEOF(unsigned short)),
        (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned short *device_lanes = EMBED_NULL;
    unsigned int *device_signal = EMBED_NULL;
    unsigned long long clipped = 0ULL;
    ok = ok && (lanes != EMBED_NULL);
    ok = ok && sim_status_check(&results,
                                !platform_device_room_taken(lanes_count * EMBED_SIZEOF(unsigned short),
                                                            platform_place_g_program_owner, 1, (void **)&device_lanes),
                                "lanes");
    ok = ok && sim_status_check(&results,
                                !platform_device_room_taken(lanes_count * EMBED_SIZEOF(unsigned int),
                                                            platform_place_g_program_owner, 1, (void **)&device_signal),
                                "signal");
    ok = ok && sim_render(&results, &scene, &camera, device_lanes, device_signal, EMBED_NULL, &clipped);
    ok = ok &&
         sim_status_check(&results,
                          !platform_device_crossed_out(lanes, device_lanes, lanes_count * EMBED_SIZEOF(unsigned short)),
                          "lanes read");
    sim_check(&results, ok && (clipped == 0ULL), "the lattice rendered with no lane clipped");
    if (ok)
    {
        floor_planes(&results, lanes, lanes_count);
        sim_flush(&results);
        floor_transfer(&results, &scene, &camera, device_lanes, device_signal);
    }

    platform_device_given(device_signal, platform_place_g_program_owner);
    platform_device_given(device_lanes, platform_place_g_program_owner);
    platform_cell_released(lanes, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(regenerated, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(lengths, (unsigned int)platform_place_g_program_owner);
    platform_cell_released(streams, (unsigned int)platform_place_g_program_owner);
    return sim_close(&results, "noise floor");
}
