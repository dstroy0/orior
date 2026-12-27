// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_plot_test.c: the check of the searches and the measures of the plot of the Graph, over a table of three
// curves
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_plot.h"
#include "../cli/cli_check.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

// Three curves: two on show, and one with its dot off. The first has keys at the frames 0, 10 and 20, the second has
// one at 10, and the third has one at 5
static R2dSkeletonGraphRow s_rows[4];
static R2dSkeletonGraphKey s_keys[5];

// the curves with the keys at `picks` selected, one bit for each key
static void curves_made(unsigned int picks)
{
    static const float s_places[5][2] = {{0.0f, 1.0f}, {10.0f, 3.0f}, {20.0f, 9.0f}, {10.0f, 5.0f}, {5.0f, 50.0f}};
    static const unsigned int s_firsts[4] = {0u, 0u, 3u, 4u};
    static const unsigned int s_counts[4] = {0u, 3u, 1u, 1u};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        s_rows[at] = (R2dSkeletonGraphRow){.kind = (at == 0u) ? REDDO2D_DOPESHEET_RECORD : REDDO2D_DOPESHEET_TIMELINE,
                                           .shown = (at != 3u) ? 1u : 0u,
                                           .timeline = REDDO2D_TIMELINE_ROTATE,
                                           .value = at,
                                           .first_key = s_firsts[at],
                                           .keys = s_counts[at],
                                           .rest = {2.0f, 7.0f}};
    }
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        s_keys[at] = (R2dSkeletonGraphKey){
            .line = 100u + at, .frame = s_places[at][0], .value = s_places[at][1], .selected = (picks >> at) & 1u};
    }
}

// a call of the plot over the curves of this check
#define PLOT_CALL(entry_, ...)                                                                                         \
    EMBED_CALL(r2d_skeleton_plot.entry_, R2dSkeletonPlotCfg, .rows = s_rows, .rows_count = 4u, .keys = s_keys,         \
               __VA_ARGS__)

// the curve of the curve buttons with the keys at `picks` selected. The key at the frame 10 of the first curve has a
// bezier, and each other key is linear
static unsigned int curve_of(unsigned int picks)
{
    curves_made(picks);
    s_keys[1].curve = REDDO2D_CURVE_BEZIER;
    return EMBED_CALL(r2d_skeleton_plot.curve, R2dSkeletonPlotCfg, .rows = s_rows, .rows_count = 4u, .keys = s_keys);
}

static void curve_checked(void)
{
    cli_check(curve_of(0u) == REDDO2D_NONE, "with no selected key the curve buttons have no curve");
    cli_check((curve_of(1u) == REDDO2D_CURVE_LINEAR) && (curve_of(2u) == REDDO2D_CURVE_BEZIER),
              "a selected key gives its own curve");
    cli_check(curve_of(4u) == REDDO2D_CURVE_BEZIER, "the last key alone gives the curve of the key before it");
    cli_check(curve_of(5u) == REDDO2D_CURVE_LINEAR, "the last key with another one gives its own curve");
    cli_check(curve_of(3u) == (REDDO2D_CURVE_BEZIER + 1u), "two curves are no one curve");
    cli_check(curve_of(8u) == REDDO2D_CURVE_LINEAR, "the one key of a curve gives its own curve");
}

static void searches_checked(void)
{
    curves_made(0u);
    cli_check((PLOT_CALL(row, .at = 2u) == 1u) && (PLOT_CALL(row, .at = 3u) == 2u) &&
                  (PLOT_CALL(row, .at = 9u) == REDDO2D_NONE),
              "a key gives the row of its curve");
    unsigned int lines[8] = {7u};
    cli_check((PLOT_CALL(inside, .box = {.left = 5.0f, .right = 20.0f, .top = 0.0f, .bottom = 6.0f}, .count = 1u,
                         .room = 8u, .lines_out = lines) == 3u) &&
                  (lines[0] == 7u) && (lines[1] == 101u) && (lines[2] == 103u),
              "a box adds the keys inside it, and no key of a curve with its dot off");
    cli_check(PLOT_CALL(inside, .box = {.left = 0.0f, .right = 20.0f, .top = 0.0f, .bottom = 9.0f}, .count = 1u,
                        .room = 2u, .lines_out = lines) == 2u,
              "a full selection takes no more keys");
    cli_check((PLOT_CALL(lines, .frame = 10.0f, .lines_out = lines) == 2u) && (lines[0] == 101u) && (lines[1] == 103u),
              "the frame on show gives the keys at it");
    cli_check((PLOT_CALL(all, .at = 2u, .lines_out = lines) == 1u) && (lines[0] == 103u),
              "a curve gives each of its keys");
    cli_check(PLOT_CALL(all, .at = 3u, .lines_out = lines) == 4u, "a curve with its dot off gives each key on show");
    curves_made(8u);
    cli_check(PLOT_CALL(all, .at = 2u, .lines_out = lines) == 4u, "a curve that is all selected gives each key too");
    curves_made(0u);
    float found = 0.0f;
    cli_check(PLOT_CALL(near, .at = 1u, .value = 4.0f, .reach = 1.5f, .value_out = &found) && (found == 3.0f),
              "a key of the same curve comes first");
    cli_check(PLOT_CALL(near, .at = 1u, .value = 5.5f, .reach = 1.0f, .value_out = &found) && (found == 5.0f),
              "a key of another curve comes next");
    cli_check(!PLOT_CALL(near, .at = 1u, .value = 49.5f, .reach = 1.0f, .value_out = &found),
              "a key of a curve with its dot off is not near");
}

static void measures_checked(void)
{
    float ends[2] = {0.0f, 0.0f};
    curves_made(2u);
    cli_check(!PLOT_CALL(ends, .box_out = ends), "one selected key has no box to scale");
    curves_made(6u);
    cli_check(PLOT_CALL(ends, .box_out = ends) && (ends[0] == 10.0f) && (ends[1] == 20.0f),
              "two selected keys give the ends of the box");
    float box[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    PLOT_CALL(fitted, .box_out = box);
    cli_check((box[0] == -2.0f) && (box[2] == 24.0f) && (box[1] < 1.0f) && ((box[1] + box[3]) > 9.0f) &&
                  ((box[1] + box[3]) < 12.0f),
              "a fit shows each key of the curves on show with its room");
    PLOT_CALL(fitted, .box_out = box, .selected = 1);
    cli_check((box[0] == 9.0f) && (box[2] == 12.0f), "a fit of the selection shows the selected keys");
    EMBED_CALL(r2d_skeleton_plot.fitted, R2dSkeletonPlotCfg, .box_out = box, .frames = 10u);
    cli_check((box[0] == -1.0f) && (box[2] == 12.0f) && (box[1] < -1.0f), "a plot with no key shows the animation");
}

static void views_checked(void)
{
    const float held[4] = {0.0f, 0.0f, 10.0f, 4.0f};
    float box[4] = {0.0f, 0.0f, 10.0f, 4.0f};
    EMBED_CALL(r2d_skeleton_plot.zoomed, R2dSkeletonPlotCfg, .box_read = box, .box_out = box, .frame = 10.0f,
               .value = 0.0f, .turns = 1);
    cli_check((box[2] > 10.99f) && (box[2] < 11.01f) && (box[0] < -0.99f) && (box[0] > -1.01f) && (box[1] == 0.0f),
              "a turn of the wheel zooms round its place");
    EMBED_CALL(r2d_skeleton_plot.zoomed, R2dSkeletonPlotCfg, .box_read = held, .box_out = box, .turns = -100000);
    cli_check(box[2] > 0.0f, "a zoom in leaves some room");
    const float press[2] = {0.5f, 0.5f};
    const float place[2] = {0.7f, 0.25f};
    EMBED_CALL(r2d_skeleton_plot.panned, R2dSkeletonPlotCfg, .box_read = held, .box_out = box, .pressed_read = press,
               .place_read = place);
    cli_check((box[0] > -2.01f) && (box[0] < -1.99f) && (box[1] == 1.0f), "a pan moves the box against the pointer");
    EMBED_CALL(r2d_skeleton_plot.stretched, R2dSkeletonPlotCfg, .box_read = held, .box_out = box, .pressed_read = press,
               .place_read = place);
    cli_check((box[2] < 10.0f) && (box[3] > 4.0f) && ((box[0] + (box[2] * 0.5f)) > 4.99f) &&
                  ((box[0] + (box[2] * 0.5f)) < 5.01f),
              "a stretch zooms each axis apart and keeps the place of the press");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    searches_checked();
    curve_checked();
    measures_checked();
    views_checked();
    return cli_on_check();
}
