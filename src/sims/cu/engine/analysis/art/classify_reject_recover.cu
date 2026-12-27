// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/platform/platform_device.h"
#include "periodic_energy.h"

#define CLASSIFY_HEIGHT 8ULL

#define CLASSIFY_WIDTH 8ULL

#define CLASSIFY_FRAME (CLASSIFY_HEIGHT * CLASSIFY_WIDTH)

#define CLASSIFY_FRAMES 48ULL

#define CLASSIFY_LENGTH (CLASSIFY_FRAME * CLASSIFY_FRAMES)

#define CLASSIFY_SWING 20LL

#define CLASSIFY_AMPLITUDE 40LL

#define CLASSIFY_DRAWS 8ULL

#define CLASSIFY_KEY 0xF17AULL

#define CLASSIFY_SUBJECT_MAX 200ULL

#define CLASSIFY_IMPULSE_MAX 255ULL

#define CLASSIFY_REPEAT_VARIANCE 144ULL

typedef struct
{
    long long scene[CLASSIFY_LENGTH];
    long long pattern[CLASSIFY_FRAME];
    long long subject[CLASSIFY_FRAME];
    long long stack[CLASSIFY_LENGTH];
    long long truth[CLASSIFY_LENGTH];
    long long shuffled[CLASSIFY_LENGTH];
    long long sums[(CLASSIFY_FRAME * (CLASSIFY_FRAME + 1ULL)) / 2ULL];
    long long welford_numerator[CLASSIFY_FRAME];
    unsigned long long welford_denominator[CLASSIFY_FRAME];
    long long by_count[CLASSIFY_FRAME];
    long long by_median[CLASSIFY_FRAME];
} ClassifyWork;

PLATFORM_DEVICE_KERNEL(classify_consensus_kernel, const long long *values, unsigned long long length,
                       unsigned long long period, long long *by_count, long long *by_median)
#if defined(__CUDACC__)
{
    const unsigned long long phase = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
    if (phase >= period)
    {
        return;
    }
    long long member[CLASSIFY_FRAMES];
    unsigned long long count = 0ULL;
    for (unsigned long long at = phase; (at < length) && (count < CLASSIFY_FRAMES); at += period)
    {
        member[count] = values[at];
        count += 1ULL;
    }
    unsigned long long max = 0ULL;
    long long chosen = 0LL;
    for (unsigned long long one = 0ULL; one < count; one += 1ULL)
    {
        unsigned long long same = 0ULL;
        for (unsigned long long other = 0ULL; other < count; other += 1ULL)
        {
            same += (member[other] == member[one]) ? 1ULL : 0ULL;
        }
        if ((same > max) || ((same == max) && (member[one] < chosen)))
        {
            max = same;
            chosen = member[one];
        }
    }
    by_count[phase] = chosen;
    for (unsigned long long at = 1ULL; at < count; at += 1ULL)
    {
        const long long key = member[at];
        unsigned long long place = at;
        while ((place > 0ULL) && (member[place - 1ULL] > key))
        {
            member[place] = member[place - 1ULL];
            place -= 1ULL;
        }
        member[place] = key;
    }
    by_median[phase] = member[(count - 1ULL) / 2ULL];
}
#endif

static int classify_consensus(SimResults *results, const long long *values, long long *by_count, long long *by_median)
{
    long long *device_values = EMBED_NULL;
    long long *device_count = EMBED_NULL;
    long long *device_median = EMBED_NULL;
    int ok = sim_status_check(results,
                              !platform_device_room_taken(CLASSIFY_LENGTH * EMBED_SIZEOF(long long),
                                                          platform_place_g_program_owner, 1, (void **)&device_values),
                              "consensus");
    ok = ok && sim_status_check(results,
                                !platform_device_room_taken(CLASSIFY_FRAME * EMBED_SIZEOF(long long),
                                                            platform_place_g_program_owner, 1, (void **)&device_count),
                                "consensus");
    ok = ok && sim_status_check(results,
                                !platform_device_room_taken(CLASSIFY_FRAME * EMBED_SIZEOF(long long),
                                                            platform_place_g_program_owner, 1, (void **)&device_median),
                                "consensus");
    ok = ok &&
         sim_status_check(
             results, !platform_device_crossed_into(device_values, values, CLASSIFY_LENGTH * EMBED_SIZEOF(long long)),
             "consensus: upload");
    if (ok)
    {
        PLATFORM_DEVICE_LAUNCH(classify_consensus_kernel, 1u, (unsigned int)CLASSIFY_FRAME, 0u, device_values,
                               CLASSIFY_LENGTH, CLASSIFY_FRAME, device_count, device_median);
        ok = sim_status_check(results, !platform_device_waited(), "consensus: launch");
        ok = ok && sim_status_check(results, !platform_device_waited(), "consensus: run");
    }
    ok = ok &&
         sim_status_check(
             results, !platform_device_crossed_out(by_count, device_count, CLASSIFY_FRAME * EMBED_SIZEOF(long long)),
             "consensus: read");
    ok = ok &&
         sim_status_check(
             results, !platform_device_crossed_out(by_median, device_median, CLASSIFY_FRAME * EMBED_SIZEOF(long long)),
             "consensus: read");
    platform_device_given(device_median, platform_place_g_program_owner);
    platform_device_given(device_count, platform_place_g_program_owner);
    platform_device_given(device_values, platform_place_g_program_owner);
    return ok;
}

static void classify_scene(long long *scene, unsigned long long key)
{
    long long members[CLASSIFY_FRAMES];
    for (unsigned long long pixel = 0ULL; pixel < CLASSIFY_FRAME; pixel += 1ULL)
    {
        const unsigned long long half = CLASSIFY_FRAMES / 2ULL;
        for (unsigned long long step = 0ULL; step < half; step += 1ULL)
        {
            // a draw below the swing is a small non-negative integer
            members[step] = 1LL + (long long)sim_draw_below(key, (pixel * CLASSIFY_FRAMES) + step, CLASSIFY_SWING);
            members[step + half] = -members[step];
        }
        for (unsigned long long at = CLASSIFY_FRAMES - 1ULL; at > 0ULL; at -= 1ULL)
        {
            const unsigned long long other =
                sim_draw_below(key ^ 0x5348554FULL, (pixel * CLASSIFY_FRAMES) + at, at + 1ULL);
            const long long temporary = members[at];
            members[at] = members[other];
            members[other] = temporary;
        }
        for (unsigned long long step = 0ULL; step < CLASSIFY_FRAMES; step += 1ULL)
        {
            scene[pixel + (step * CLASSIFY_FRAME)] = members[step];
        }
    }
}

static void classify_pattern(long long *pattern, unsigned long long key)
{
    long long total = 0LL;
    for (unsigned long long pixel = 0ULL; pixel < CLASSIFY_FRAME; pixel += 1ULL)
    {
        // the draw is below 2 A + 1, a small non-negative integer
        pattern[pixel] =
            (long long)sim_draw_below(key ^ 0x5A5AULL, pixel, (2ULL * CLASSIFY_AMPLITUDE) + 1ULL) - CLASSIFY_AMPLITUDE;
        total += pattern[pixel];
    }
    // the frame is 64, far below 2^63
    const long long frame = (long long)CLASSIFY_FRAME;
    const long long quotient = total / frame;
    const long long shift = (((total % frame) != 0LL) && (total < 0LL)) ? (quotient - 1LL) : quotient;
    for (unsigned long long pixel = 0ULL; pixel < CLASSIFY_FRAME; pixel += 1ULL)
    {
        pattern[pixel] -= shift;
    }
}

static long long classify_noise(unsigned long long key, unsigned long long at, unsigned long long variance)
{
    // a head count of at max 4 v is far below 2^62
    return (long long)sim_binomial_half(key, at, 4ULL * variance) - (2LL * (long long)variance);
}

// present where the live reading clears the top of 8 shuffles' band. Each case is one keyed draw, and a null reading
// clears the top of 8 with chance 1/9 at max
static void classify_detect(SimResults *results, ClassifyWork *work, const char *name, int *present, int *ok)
{
    EnergyMeasurement live;
    EnergyMeasurement top;
    unsigned long long reached = 0ULL;
    *ok = *ok && energy_recover(results, work->stack, CLASSIFY_LENGTH, CLASSIFY_FRAME, work->sums, &live);
    *ok = *ok && energy_band_top(results, work->stack, CLASSIFY_LENGTH, CLASSIFY_FRAME, CLASSIFY_DRAWS,
                                 CLASSIFY_KEY ^ 0x42414E44ULL, work->shuffled, work->sums, &top, &reached);
    *present = *ok && (live.period == CLASSIFY_FRAME) && energy_above(&live, &top);
    VerbaLinea *const line = &results->line;
    mmgr_line_put(line, "  ");
    mmgr_line_put(line, name);
    mmgr_line_put(line, " mode fixed-pattern: coherent component present: ");
    mmgr_line_put(line, *present ? "yes" : "no");
    mmgr_line_put(line, " (live ");
    energy_print(line, &live);
    mmgr_line_put(line, " at period ");
    mmgr_line_decimal(line, live.period, 1u);
    mmgr_line_put(line, " / band top ");
    energy_print(line, &top);
    mmgr_line_put(line, ")\n");
}

static void classify_fixed_pattern(SimResults *results, ClassifyWork *work, const char *name, int expect_present)
{
    int present = 0;
    int ok = 1;
    classify_detect(results, work, name, &present, &ok);
    VerbaLinea *const line = &results->line;
    sim_check(results, ok && (present == expect_present),
              expect_present ? "the fixed pattern is classified present" : "incoherent noise is declined");
    if ((ok == 0) || (present == 0))
    {
        mmgr_line_put(line,
                      "                              declined: no fixed pattern above the null; nothing removed\n\n");
        return;
    }
    EnergyMeasurement phases;
    ok = energy_recover(results, work->stack, CLASSIFY_LENGTH, CLASSIFY_FRAME, work->sums, &phases);
    ok = ok && energy_welford(results, work->stack, CLASSIFY_LENGTH, CLASSIFY_FRAME, work->welford_numerator,
                              work->welford_denominator);
    const long long *const batch = &work->sums[energy_phase_base(CLASSIFY_FRAME)];
    unsigned long long flagged = 0ULL;
    unsigned long long exact = 0ULL;
    for (unsigned long long phase = 0ULL; ok && (phase < CLASSIFY_FRAME); phase += 1ULL)
    {
        // a phase's member count and the Welford denominator are both below 2^16
        const long long members = (long long)energy_members(CLASSIFY_LENGTH, CLASSIFY_FRAME, phase);
        const long long denominator = (long long)work->welford_denominator[phase];
        flagged += ((batch[phase] * denominator) != (work->welford_numerator[phase] * members)) ? 1ULL : 0ULL;
    }
    for (unsigned long long at = 0ULL; ok && (at < CLASSIFY_LENGTH); at += 1ULL)
    {
        // the member count is below 2^16
        const long long members = (long long)energy_members(CLASSIFY_LENGTH, CLASSIFY_FRAME, at % CLASSIFY_FRAME);
        exact +=
            (((members * work->stack[at]) - batch[at % CLASSIFY_FRAME]) == (members * work->truth[at])) ? 1ULL : 0ULL;
    }
    OriorExactInteger share_numerator;
    OriorExactInteger share_denominator;
    ok = ok && energy_reduction(work->stack, work->truth, CLASSIFY_LENGTH, CLASSIFY_FRAME, batch, &share_numerator,
                                &share_denominator);
    OriorExactInteger percent;
    mmgr_line_put(line, "                              reject per-pixel mean: subject equals truth on ");
    mmgr_line_decimal(line, exact, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, CLASSIFY_LENGTH, 1u);
    mmgr_line_put(line, ", reduction ");
    if (ok && sim_exact_scaled(&share_numerator, 100ULL, &percent))
    {
        sim_ratio_print(line, &percent, &share_denominator, 4u);
    }
    // both routes are exact means of the same values. They agree on any input: the count checks the arithmetic
    mmgr_line_put(line, "%\n                              the batch and incremental routes disagree on ");
    mmgr_line_decimal(line, flagged, 1u);
    mmgr_line_put(line, " of 64 pixels\n\n");
    sim_check(results, ok && (exact == CLASSIFY_LENGTH) && (flagged == 0ULL),
              "the subject is recovered bit-exact, and the batch and incremental routes agree");
}

static void classify_repeat(SimResults *results, ClassifyWork *work, const char *name, int expect_resolved_everywhere)
{
    const int ok = classify_consensus(results, work->stack, work->by_count, work->by_median);
    unsigned long long flagged = 0ULL;
    unsigned long long resolved_exact = 0ULL;
    for (unsigned long long phase = 0ULL; ok && (phase < CLASSIFY_FRAME); phase += 1ULL)
    {
        if (work->by_count[phase] != work->by_median[phase])
        {
            flagged += 1ULL;
            continue;
        }
        resolved_exact += (work->by_count[phase] == work->subject[phase]) ? 1ULL : 0ULL;
    }
    VerbaLinea *const line = &results->line;
    mmgr_line_put(line, "  ");
    mmgr_line_put(line, name);
    mmgr_line_put(line, " mode repeat: subject by per-pixel consensus (greatest count, and the lower median of 48)\n");
    mmgr_line_put(line, "                              exact on ");
    mmgr_line_decimal(line, resolved_exact, 1u);
    mmgr_line_put(line, " of the ");
    mmgr_line_decimal(line, CLASSIFY_FRAME - flagged, 1u);
    mmgr_line_put(line, " pixels the two routes agree on; ");
    mmgr_line_decimal(line, flagged, 1u);
    mmgr_line_put(line, " of 64 flagged (the floor)\n\n");
    sim_check(results, ok, "the consensus ran");
    if (expect_resolved_everywhere)
    {
        sim_check(results, (flagged == 0ULL) && (resolved_exact == CLASSIFY_FRAME),
                  "impulses on a repeat are recovered exactly on every pixel");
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
    ClassifyWork *const work = (ClassifyWork *)platform_cell_cleared(
        (unsigned long long)(1u), (unsigned long long)(EMBED_SIZEOF(ClassifyWork)),
        (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    sim_check(&results, work != EMBED_NULL, "work buffers");
    if (work == EMBED_NULL)
    {
        return sim_close(&results, "classify reject recover");
    }
    // the most that one call holds on the device. That is a recover of every period to the frame, the means of the
    // frame's period, or the consensus of the frame's phases
    const unsigned long long recover = energy_recover_bytes(CLASSIFY_LENGTH, CLASSIFY_FRAME);
    const unsigned long long welford = energy_welford_bytes(CLASSIFY_LENGTH, CLASSIFY_FRAME);
    const unsigned long long consensus = platform_cell_bytes(CLASSIFY_LENGTH * EMBED_SIZEOF(long long)) +
                                         (2ULL * platform_cell_bytes(CLASSIFY_FRAME * EMBED_SIZEOF(long long)));
    unsigned long long declared = (recover > welford) ? recover : welford;
    declared = (consensus > declared) ? consensus : declared;
    if (!sim_job_submit(&results, "classify_reject_recover", 0, EMBED_NULL, declared))
    {
        platform_cell_released(work, (unsigned int)platform_place_g_program_owner);
        return sim_close(&results, "classify reject recover");
    }
    mmgr_line_put(&results.line, "  classify, reject, return the clean subject with the uncertainty stated exactly "
                                 "(ART-4-007, ported)\n  declared inputs: frame=8x8 frames=48 key=0x");
    mmgr_line_hex(&results.line, CLASSIFY_KEY, 1u);
    mmgr_line_put(&results.line, " draws=8\n\n");
    classify_scene(work->scene, CLASSIFY_KEY);
    classify_pattern(work->pattern, CLASSIFY_KEY);
    for (unsigned long long pixel = 0ULL; pixel < CLASSIFY_FRAME; pixel += 1ULL)
    {
        // the draw is at max 200, a small non-negative integer
        work->subject[pixel] =
            (long long)sim_draw_below(CLASSIFY_KEY ^ 0x53554AULL, pixel, CLASSIFY_SUBJECT_MAX + 1ULL);
    }

    for (unsigned long long at = 0ULL; at < CLASSIFY_LENGTH; at += 1ULL)
    {
        work->stack[at] = work->scene[at] + work->pattern[at % CLASSIFY_FRAME];
        work->truth[at] = work->scene[at];
    }
    classify_fixed_pattern(&results, work, "fixed pattern, varies    ", 1);

    for (unsigned long long at = 0ULL; at < CLASSIFY_LENGTH; at += 1ULL)
    {
        // the amplitude is 40: its square is 1,600
        work->stack[at] =
            work->scene[at] + classify_noise(CLASSIFY_KEY ^ 0x47415553ULL, at,
                                             (unsigned long long)(CLASSIFY_AMPLITUDE * CLASSIFY_AMPLITUDE));
    }
    classify_fixed_pattern(&results, work, "incoherent, varies       ", 0);
    sim_flush(&results);

    for (unsigned long long at = 0ULL; at < CLASSIFY_LENGTH; at += 1ULL)
    {
        work->stack[at] = work->subject[at % CLASSIFY_FRAME];
    }
    for (unsigned long long impulse = 0ULL; impulse < (CLASSIFY_LENGTH / 10ULL); impulse += 1ULL)
    {
        const unsigned long long at = sim_draw_below(CLASSIFY_KEY ^ 0x494D50ULL, 2ULL * impulse, CLASSIFY_LENGTH);
        // the draw is at max 255, a small non-negative integer
        work->stack[at] =
            (long long)sim_draw_below(CLASSIFY_KEY ^ 0x494D50ULL, (2ULL * impulse) + 1ULL, CLASSIFY_IMPULSE_MAX + 1ULL);
    }
    classify_repeat(&results, work, "impulses on a repeat     ", 1);

    for (unsigned long long at = 0ULL; at < CLASSIFY_LENGTH; at += 1ULL)
    {
        work->stack[at] = work->subject[at % CLASSIFY_FRAME] +
                          classify_noise(CLASSIFY_KEY ^ 0x52455045ULL, at, CLASSIFY_REPEAT_VARIANCE);
    }
    classify_repeat(&results, work, "incoherent on a repeat   ", 0);

    mmgr_line_put(&results.line,
                  "  fixed-pattern removes a shared pattern from a varying subject to the bit and declines\n");
    mmgr_line_put(&results.line,
                  "  incoherent noise; repeat retains a shared subject and recovers it exactly where a majority\n");
    mmgr_line_put(&results.line,
                  "  survives, flagging the rest. neither mode guesses which the shared component is.\n");
    platform_cell_released(work, (unsigned int)platform_place_g_program_owner);
    return sim_close(&results, "classify reject recover");
}
