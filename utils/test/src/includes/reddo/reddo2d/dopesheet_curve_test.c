// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_curve_test.c: the check of the split of a bezier at a new key. The two parts go through the places of the
// whole curve, at each place of the split. A new key off the curve moves the parts with it
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/dopesheet_internal.h"
#include "../../../../../../includes/reddo/reddo2d/pose.h"
#include "../../../ui/cli/cli_check.h"

// the start and the end of the step of the check in seconds, and its samples
#define CHECK_START 0.5
#define CHECK_STOP 2.5
#define CHECK_SAMPLES 64u
// the most difference of a sample, for values of a few tens in floats
#define CHECK_NEAR 0.002f

// the shapes of the check, from 0 to 1 across the step: a line, an ease, one past its ends, and one with steep handles
#define CHECK_SHAPES 4u
static const float s_shapes[CHECK_SHAPES][4] = {{1.0f / 3.0f, 1.0f / 3.0f, 2.0f / 3.0f, 2.0f / 3.0f},
                                                {0.25f, 0.0f, 0.75f, 1.0f},
                                                {0.4f, 1.6f, 0.6f, -0.6f},
                                                {0.8f, 0.0f, 0.2f, 1.0f}};

// a key at `time` with the value `value`, and the bezier of `shape` over a step that rises by `rise`
static Reddo2dDopesheetEntry key_made(double time, float value, float rise, const float *shape)
{
    Reddo2dDopesheetEntry entry = {.time = time,
                                   .timeline = REDDO2D_TIMELINE_ROTATE,
                                   .owned = 1u,
                                   .own = REDDO2D_CURVE_BEZIER,
                                   .curves = 1u,
                                   .values = {value},
                                   .rise = {rise},
                                   .span = CHECK_STOP - CHECK_START};
    entry.handles[0][0] = shape[0];
    entry.handles[0][1] = shape[1] * rise;
    entry.handles[0][2] = shape[2];
    entry.handles[0][3] = (shape[3] - 1.0f) * rise;
    return entry;
}

// the value at `time` of the step from `from` to `to`, as the write gives its numbers and the pose reads them
static float value_at(const Reddo2dDopesheetEntry *from, double start, const Reddo2dDopesheetEntry *to, double stop,
                      double time)
{
    double numbers[4];
    dopesheet_curve_numbers(from, 0u, start, to, stop, numbers);
    // the numbers of the check lie far inside the range of a float
    const float handles[4] = {(float)numbers[0], (float)numbers[1], (float)numbers[2], (float)numbers[3]};
    const float end = (from->timeline == REDDO2D_TIMELINE_DEFORM) ? 1.0f : to->values[0];
    return EMBED_CALL(reddo2d_pose.bezier, Reddo2dPoseCfg, .start = start, .stop = stop, .time = time,
                      .from = from->values[0], .to = end, .handles_read = handles);
}

// the most difference between the curve of `shape` and its two parts with a new key at the share `part` of the step
static float split_far(const float *shape, double part)
{
    const Reddo2dDopesheetEntry first = key_made(CHECK_START, 10.0f, 30.0f, shape);
    const Reddo2dDopesheetEntry last = key_made(CHECK_STOP, 40.0f, 0.0f, shape);
    const double middle = CHECK_START + ((CHECK_STOP - CHECK_START) * part);
    Reddo2dDopesheetEntry before = first;
    Reddo2dDopesheetEntry fresh = {.timeline = REDDO2D_TIMELINE_ROTATE, .curves = 1u};
    fresh.values[0] = value_at(&first, CHECK_START, &last, CHECK_STOP, middle);
    dopesheet_curve_split(&before, &fresh, part);
    float far = 0.0f;
    for (unsigned int sample = 0u; sample <= CHECK_SAMPLES; sample += 1u)
    {
        const double time = CHECK_START + ((CHECK_STOP - CHECK_START) * (double)sample / (double)CHECK_SAMPLES);
        const float whole = value_at(&first, CHECK_START, &last, CHECK_STOP, time);
        const float parted = (time < middle) ? value_at(&before, CHECK_START, &fresh, middle, time)
                                             : value_at(&fresh, middle, &last, CHECK_STOP, time);
        far = arith_max_f32(far, arith_abs_f32(whole - parted));
    }
    return far;
}

static void split_checked(void)
{
    float far = 0.0f;
    for (unsigned int shape = 0u; shape < CHECK_SHAPES; shape += 1u)
    {
        for (unsigned int part = 1u; part < 20u; part += 1u)
        {
            far = arith_max_f32(far, split_far(s_shapes[shape], (double)part / 20.0));
        }
    }
    cli_check(far < CHECK_NEAR, "the two parts of a split go through the places of the whole curve");
}

static void moved_checked(void)
{
    const Reddo2dDopesheetEntry first = key_made(0.0, 0.0f, 10.0f, s_shapes[0]);
    const Reddo2dDopesheetEntry last = key_made(1.0, 10.0f, 0.0f, s_shapes[0]);
    Reddo2dDopesheetEntry before = first;
    Reddo2dDopesheetEntry fresh = {.timeline = REDDO2D_TIMELINE_ROTATE, .curves = 1u, .values = {9.0f}};
    dopesheet_curve_split(&before, &fresh, 0.5);
    double in[4];
    double out[4];
    dopesheet_curve_numbers(&before, 0u, 0.0, &fresh, 0.5, in);
    dopesheet_curve_numbers(&fresh, 0u, 0.5, &last, 1.0, out);
    // the handles of the new key keep the slope of the curve there, 10 a second
    const double slopes[2] = {(9.0 - in[3]) / (0.5 - in[2]), (out[1] - 9.0) / (out[0] - 0.5)};
    cli_check((arith_abs_f32((float)slopes[0] - 10.0f) < CHECK_NEAR) &&
                  (arith_abs_f32((float)slopes[1] - 10.0f) < CHECK_NEAR) && (fresh.own == REDDO2D_CURVE_BEZIER) &&
                  (fresh.owned == 1u),
              "a new key off the curve keeps the slope of the curve in its two handles");
}

static void deform_checked(void)
{
    Reddo2dDopesheetEntry before = key_made(0.0, 0.0f, 1.0f, s_shapes[1]);
    const Reddo2dDopesheetEntry whole = before;
    before.timeline = REDDO2D_TIMELINE_DEFORM;
    Reddo2dDopesheetEntry fresh = {.timeline = REDDO2D_TIMELINE_DEFORM, .curves = 1u, .rise = {1.0f}};
    const Reddo2dDopesheetEntry end = {.timeline = REDDO2D_TIMELINE_ROTATE, .curves = 1u, .values = {1.0f}};
    dopesheet_curve_split(&before, &fresh, 0.25);
    const float stands = value_at(&whole, 0.0, &end, 1.0, 0.25);
    float far = 0.0f;
    for (unsigned int sample = 0u; sample <= CHECK_SAMPLES; sample += 1u)
    {
        const double time = (double)sample / (double)CHECK_SAMPLES;
        const float one = value_at(&whole, 0.0, &end, 1.0, time);
        // each step of a deform goes from 0 to 1 between the deforms of its keys
        const float parted = (time < 0.25) ? (stands * value_at(&before, 0.0, &fresh, 0.25, time))
                                           : (stands + ((1.0f - stands) * value_at(&fresh, 0.25, &end, 1.0, time)));
        far = arith_max_f32(far, arith_abs_f32(one - parted));
    }
    cli_check(far < CHECK_NEAR, "each part of a deform goes from 0 to 1");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    split_checked();
    moved_checked();
    deform_checked();
    return cli_on_check();
}
