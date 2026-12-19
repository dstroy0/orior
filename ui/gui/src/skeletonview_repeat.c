// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_repeat.c: the curve of the Graph outside its keys, as the Repeat of Spine shows it. Repeat is the loop
// of the playback. With the loop off, the setup pose stands at the left of the first key. The value of the last key
// stands at the right of the last key.
//
// With the loop on, the animation starts again after its last frame. The curve then stands dim before and after the
// animation, once for each time that the plot shows. The setup pose holds before the first key of each time, and the
// value of the last key holds after the last key. Where the first and the last keys have one value and are bezier
// keys, each of the two shows the handle of the other key
#include "skeletonview_internal.h"

// the most times of the curve on show at each side of the animation
#define REPEAT_TIMES 64

// the values of two keys that are less than this apart are one value
#define REPEAT_SAME 0.0001f

// The curve of `row` moved `shift` frames. The hold of the setup pose comes first, from the frame `start` to the first
// point. The line through the points follows, then the hold of the last point to the frame `end`
static void repeat_time_draw(const SkeletonviewCtx *args, const CliSkeletonGraphRow *row, float shift, float start,
                             float end)
{
    const CliSkeletonGraphPoint *const points = &args->shown->graph_points[row->first_point];
    const CliSkeletonGraphPoint last = points[row->points - 1u];
    const float before[2] = {start, row->rest[1]};
    const float first[2] = {shift + points[0].frame, row->rest[1]};
    EMBED_CALL(skeletonview_plot_line_draw, SkeletonviewCtx, .work = args->work, .shown = args->shown,
               .laid = args->laid, .color = args->color, .from = before, .to = first);
    for (unsigned int at = 1u; at < row->points; at += 1u)
    {
        const float from[2] = {shift + points[at - 1u].frame, points[at - 1u].value};
        const float to[2] = {shift + points[at].frame, points[at].value};
        EMBED_CALL(skeletonview_plot_line_draw, SkeletonviewCtx, .work = args->work, .shown = args->shown,
                   .laid = args->laid, .color = args->color, .from = from, .to = to);
    }
    const float held[2] = {shift + last.frame, last.value};
    const float after[2] = {end, last.value};
    EMBED_CALL(skeletonview_plot_line_draw, SkeletonviewCtx, .work = args->work, .shown = args->shown,
               .laid = args->laid, .color = args->color, .from = held, .to = after);
}

// The handle `handle` of the key `key` moved `shift` frames. The line comes from the key, or from the key after it
// for the second handle. The square at the end of the line follows
static void repeat_handle_draw(const SkeletonviewCtx *args, const CliSkeletonGraphKey *key, unsigned int handle,
                               float shift)
{
    const CliSkeletonGraphKey *const owner = key + handle;
    const float from[2] = {shift + owner->frame, owner->value};
    const float to[2] = {shift + key->handles[2u * handle], key->handles[(2u * handle) + 1u]};
    EMBED_CALL(skeletonview_plot_line_draw, SkeletonviewCtx, .work = args->work, .shown = args->shown,
               .laid = args->laid, .color = args->color, .from = from, .to = to);
    const int side =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = GUI_SKELETONVIEW_KEY);
    EMBED_CALL(skeletonview_plot_square_draw, SkeletonviewCtx, .work = args->work, .shown = args->shown,
               .laid = args->laid, .color = args->color, .to = to, .pixels = side / 2);
}

void skeletonview_repeat_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const CliSkeletonEditorShown *const shown = args->shown;
    const CliSkeletonGraphRow *const row = &shown->graph[args->at];
    const unsigned int frames = shown->span->frames;
    if (row->points == 0u)
    {
        return;
    }
    const float left = shown->plot[0];
    const float right = shown->plot[0] + shown->plot[2];
    // the count of frames of an animation is a few thousand at most, far inside a float
    const float period = (float)frames;
    if (!shown->loop || (period <= 0.0f))
    {
        // the holds reach to each side of the plot, or stop at the curve where it passes the plot
        const float first = shown->graph_points[row->first_point].frame;
        const float last = shown->graph_points[row->first_point + row->points - 1u].frame;
        repeat_time_draw(args, row, 0.0f, (left < first) ? left : first, (right > last) ? right : last);
        return;
    }
    repeat_time_draw(args, row, 0.0f, 0.0f, period);
    const SkeletonviewCtx dim = {.work = work, .shown = shown, .laid = args->laid, .color = work->palette->text_3};
    for (int time = 1; time <= REPEAT_TIMES; time += 1)
    {
        // a count of times is at most REPEAT_TIMES, far inside a float
        const float shift = (float)time * period;
        if (shift < right)
        {
            repeat_time_draw(&dim, row, shift, shift, shift + period);
        }
        if (period - shift > left)
        {
            repeat_time_draw(&dim, row, -shift, -shift, period - shift);
        }
    }
    const CliSkeletonGraphKey *const keys = &shown->graph_keys[row->first_key];
    const unsigned int last = (row->keys > 0u) ? (row->keys - 1u) : 0u;
    const float apart = keys[0].value - keys[last].value;
    const int opposite = (row->keys >= 2u) && (apart < REPEAT_SAME) && (apart > -REPEAT_SAME) &&
                         (keys[0].curve == REDDO2D_CURVE_BEZIER) && (keys[last].curve == REDDO2D_CURVE_BEZIER) &&
                         (keys[0].handled != 0u) && (keys[last - 1u].handled != 0u);
    if (opposite)
    {
        const SkeletonviewCtx handle = {
            .work = work, .shown = shown, .laid = args->laid, .color = work->palette->text_2};
        repeat_handle_draw(&handle, &keys[0], 0u, period);
        repeat_handle_draw(&handle, &keys[last - 1u], 1u, -period);
    }
}
