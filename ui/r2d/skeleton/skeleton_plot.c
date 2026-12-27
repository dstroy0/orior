// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_plot.c: the searches and the measures of the keys in the plot of the Graph
#include "skeleton_plot.h"

#include "../../../includes/base/arith/arith.h"

// a frame past each frame of a plot, and the share of the plot that a fit leaves at each side of what it fits
#define PLOT_PAST 3.0e38f
#define PLOT_MARGIN 0.1f
// the distance in frames within which a key stands at a frame
#define PLOT_NEAR 0.001f
// the zoom of one turn of the wheel, the most turns that one call takes, and the least room of the plot along an axis
#define PLOT_ZOOM 1.1f
#define PLOT_TURNS 64
#define PLOT_LEAST 0.001f

// The least and the most frame and value that a fit holds, and whether it holds any
typedef struct
{
    float least[2];
    float most[2];
    int any;
} PlotReach;

// the count of the keys of the curve of `row`, 0 for a row with no curve and for a curve with its dot off
static unsigned int plot_keys(const R2dSkeletonGraphRow *row)
{
    return ((row->kind == REDDO2D_DOPESHEET_TIMELINE) && (row->shown != 0u)) ? row->keys : 0u;
}

unsigned int r2d_skeleton_plot_row(const R2dSkeletonPlotCfg *args)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < args->rows_count; at += 1u)
    {
        const R2dSkeletonGraphRow *const row = &args->rows[at];
        const int has = (row->kind == REDDO2D_DOPESHEET_TIMELINE) && (args->at >= row->first_key) &&
                        (args->at - row->first_key < row->keys);
        found = has ? at : found;
    }
    return found;
}

int r2d_skeleton_plot_ends(const R2dSkeletonPlotCfg *args)
{
    float ends[2] = {PLOT_PAST, -PLOT_PAST};
    for (unsigned int at = 0u; at < args->rows_count; at += 1u)
    {
        const R2dSkeletonGraphKey *const keys = args->keys + args->rows[at].first_key;
        const unsigned int count = plot_keys(&args->rows[at]);
        for (unsigned int key = 0u; key < count; key += 1u)
        {
            const float frame = keys[key].frame;
            const int selected = keys[key].selected != 0u;
            ends[0] = (selected && (frame < ends[0])) ? frame : ends[0];
            ends[1] = (selected && (frame > ends[1])) ? frame : ends[1];
        }
    }
    args->box_out[0] = ends[0];
    args->box_out[1] = ends[1];
    return ends[1] > ends[0];
}

unsigned int r2d_skeleton_plot_inside(const R2dSkeletonPlotCfg *args)
{
    const Reddo2dSelectBox box = args->box;
    unsigned int count = args->count;
    for (unsigned int at = 0u; at < args->rows_count; at += 1u)
    {
        const R2dSkeletonGraphKey *const keys = args->keys + args->rows[at].first_key;
        const unsigned int shown = plot_keys(&args->rows[at]);
        for (unsigned int key = 0u; (key < shown) && (count < args->room); key += 1u)
        {
            const R2dSkeletonGraphKey *const one = &keys[key];
            args->lines_out[count] = one->line;
            // a key inside adds its line, and another key adds nothing
            count += (unsigned int)((box.left <= one->frame) && (one->frame <= box.right) && (box.top <= one->value) &&
                                    (one->value <= box.bottom));
        }
    }
    return count;
}

unsigned int r2d_skeleton_plot_lines(const R2dSkeletonPlotCfg *args)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < args->rows_count; at += 1u)
    {
        const R2dSkeletonGraphKey *const keys = args->keys + args->rows[at].first_key;
        const unsigned int shown = plot_keys(&args->rows[at]);
        for (unsigned int key = 0u; key < shown; key += 1u)
        {
            const float apart = keys[key].frame - args->frame;
            args->lines_out[count] = keys[key].line;
            // a key at the frame adds its line, and another key adds nothing
            count += (unsigned int)((apart < PLOT_NEAR) && (apart > -PLOT_NEAR));
        }
    }
    return count;
}

// 1 where the selected keys of the rows have one line, and each is the last key of a row with a key before it
static int plot_last_alone(const R2dSkeletonPlotCfg *args)
{
    unsigned int line = 0u;
    int alone = 1;
    for (unsigned int row = 0u; row < args->rows_count; row += 1u)
    {
        const R2dSkeletonGraphKey *const keys = args->keys + args->rows[row].first_key;
        const unsigned int count = args->rows[row].keys;
        for (unsigned int key = 0u; key < count; key += 1u)
        {
            const int held = keys[key].selected != 0u;
            const int fits = (key != 0u) && ((key + 1u) == count) && ((line == 0u) || (keys[key].line == line));
            alone = alone && (!held || fits);
            line = held ? keys[key].line : line;
        }
    }
    return alone && (line != 0u);
}

unsigned int r2d_skeleton_plot_curve(const R2dSkeletonPlotCfg *args)
{
    // the curve before the last key is that of the key one place before it
    const unsigned int back = plot_last_alone(args) ? 1u : 0u;
    unsigned int curve = REDDO2D_NONE;
    for (unsigned int row = 0u; row < args->rows_count; row += 1u)
    {
        const R2dSkeletonGraphKey *const keys = args->keys + args->rows[row].first_key;
        for (unsigned int key = 0u; key < args->rows[row].keys; key += 1u)
        {
            if (keys[key].selected != 0u)
            {
                const unsigned int own = keys[key - back].curve;
                curve = ((curve == REDDO2D_NONE) || (curve == own)) ? own : (REDDO2D_CURVE_BEZIER + 1u);
            }
        }
    }
    return curve;
}

unsigned int r2d_skeleton_plot_all(const R2dSkeletonPlotCfg *args)
{
    const unsigned int own = (args->at < args->rows_count) ? plot_keys(&args->rows[args->at]) : 0u;
    const int anchored = own != 0u;
    int whole = 1;
    for (unsigned int at = 0u; at < own; at += 1u)
    {
        whole = whole && (args->keys[args->rows[args->at].first_key + at].selected != 0u);
    }
    unsigned int count = 0u;
    for (unsigned int row = 0u; row < args->rows_count; row += 1u)
    {
        const int taken = !anchored || whole || (row == args->at);
        const unsigned int keys = taken ? plot_keys(&args->rows[row]) : 0u;
        for (unsigned int at = 0u; at < keys; at += 1u)
        {
            args->lines_out[count] = args->keys[args->rows[row].first_key + at].line;
            count += 1u;
        }
    }
    return count;
}

int r2d_skeleton_plot_near(const R2dSkeletonPlotCfg *args)
{
    const float reach = args->reach;
    // the distances of the nearest key of the same curve and of any curve, past `reach` where none is near
    float same = reach + 1.0f;
    float any = reach + 1.0f;
    float same_value = 0.0f;
    float any_value = 0.0f;
    for (unsigned int at = 0u; at < args->rows_count; at += 1u)
    {
        const R2dSkeletonGraphKey *const keys = args->keys + args->rows[at].first_key;
        const unsigned int shown = plot_keys(&args->rows[at]);
        for (unsigned int key = 0u; key < shown; key += 1u)
        {
            const float value = keys[key].value;
            const float apart = (value > args->value) ? (value - args->value) : (args->value - value);
            const int free = keys[key].selected == 0u;
            const int nearer_same = free && (at == args->at) && (apart < same);
            const int nearer_any = free && (apart < any);
            same_value = nearer_same ? value : same_value;
            same = nearer_same ? apart : same;
            any_value = nearer_any ? value : any_value;
            any = nearer_any ? apart : any;
        }
    }
    *args->value_out = (same <= reach) ? same_value : any_value;
    return (same <= reach) || (any <= reach);
}

// `reach` grown to hold the frame `frame` and the value `value`
static void plot_reached(PlotReach *reach, float frame, float value)
{
    const float places[2] = {frame, value};
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        reach->least[axis] = (places[axis] < reach->least[axis]) ? places[axis] : reach->least[axis];
        reach->most[axis] = (places[axis] > reach->most[axis]) ? places[axis] : reach->most[axis];
    }
    reach->any = 1;
}

// `reach` grown to hold each key of the curves on show with its handles. Where `selected` is 1, it holds each selected
// key alone
static void plot_keys_reached(const R2dSkeletonPlotCfg *args, PlotReach *reach, int selected)
{
    for (unsigned int at = 0u; at < args->rows_count; at += 1u)
    {
        const R2dSkeletonGraphKey *const keys = args->keys + args->rows[at].first_key;
        const unsigned int shown = plot_keys(&args->rows[at]);
        for (unsigned int part = 0u; part < shown; part += 1u)
        {
            const R2dSkeletonGraphKey *const key = &keys[part];
            if (selected && (key->selected == 0u))
            {
                continue;
            }
            plot_reached(reach, key->frame, key->value);
            if (key->handled != 0u)
            {
                plot_reached(reach, key->handles[0], key->handles[1]);
                plot_reached(reach, key->handles[2], key->handles[3]);
            }
        }
    }
}

void r2d_skeleton_plot_fitted(const R2dSkeletonPlotCfg *args)
{
    PlotReach reach = {
        {R2D_SKELETON_PLOT_MOST, R2D_SKELETON_PLOT_MOST}, {-R2D_SKELETON_PLOT_MOST, -R2D_SKELETON_PLOT_MOST}, 0};
    if (args->selected)
    {
        plot_keys_reached(args, &reach, 1);
    }
    if (!reach.any)
    {
        plot_keys_reached(args, &reach, 0);
    }
    if (!reach.any)
    {
        // the frames of an animation are far inside the places of a float
        plot_reached(&reach, 0.0f, -1.0f);
        plot_reached(&reach, (args->frames != 0u) ? (float)args->frames : 1.0f, 1.0f);
    }
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const float apart = reach.most[axis] - reach.least[axis];
        const float room = (apart > 1.0f) ? apart : 1.0f;
        const float middle = (reach.most[axis] + reach.least[axis]) * 0.5f;
        args->box_out[axis + 2u] = room * (1.0f + (2.0f * PLOT_MARGIN));
        args->box_out[axis] = middle - (args->box_out[axis + 2u] * 0.5f);
    }
}

void r2d_skeleton_plot_zoomed(const R2dSkeletonPlotCfg *args)
{
    const int turns =
        (args->turns < -PLOT_TURNS) ? -PLOT_TURNS : ((args->turns > PLOT_TURNS) ? PLOT_TURNS : args->turns);
    const int count = (turns < 0) ? -turns : turns;
    float factor = 1.0f;
    for (int turn = 0; turn < count; turn += 1)
    {
        factor *= PLOT_ZOOM;
    }
    factor = (turns < 0) ? (1.0f / factor) : factor;
    const float places[2] = {args->frame, args->value};
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const float had = args->box_read[axis + 2u];
        const float room = arith_min_f32(arith_max_f32(had * factor, PLOT_LEAST), R2D_SKELETON_PLOT_MOST);
        const float share = (had > 0.0f) ? (room / had) : 1.0f;
        args->box_out[axis] = places[axis] - ((places[axis] - args->box_read[axis]) * share);
        args->box_out[axis + 2u] = room;
    }
}

void r2d_skeleton_plot_panned(const R2dSkeletonPlotCfg *args)
{
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        args->box_out[axis] =
            args->box_read[axis] - ((args->place_read[axis] - args->pressed_read[axis]) * args->box_read[axis + 2u]);
    }
}

void r2d_skeleton_plot_stretched(const R2dSkeletonPlotCfg *args)
{
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const float turns = (args->pressed_read[axis] - args->place_read[axis]) * R2D_SKELETON_PLOT_STRETCH;
        const float clamped = arith_min_f32(arith_max_f32(turns, -(float)PLOT_TURNS), (float)PLOT_TURNS);
        const float asked = args->box_read[axis + 2u] * arith_pow_f32(PLOT_ZOOM, clamped);
        const float room = arith_min_f32(arith_max_f32(asked, PLOT_LEAST), R2D_SKELETON_PLOT_MOST);
        const float pressed = args->box_read[axis] + (args->pressed_read[axis] * args->box_read[axis + 2u]);
        args->box_out[axis] = pressed - (args->pressed_read[axis] * room);
        args->box_out[axis + 2u] = room;
    }
}
