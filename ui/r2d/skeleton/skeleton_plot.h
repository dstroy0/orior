// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_plot.h: the searches and the measures of the keys in the plot of the Graph. Each call reads the table of
// curves that its caller gives and holds no state (skeleton_plot.c)
#ifndef R2D_SKELETON_PLOT_H
#define R2D_SKELETON_PLOT_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/reddo/reddo2d/box_select.h"
#include "skeleton_curves.h"

// the most room of the plot along an axis
#define R2D_SKELETON_PLOT_MOST 1000000.0f
// the turns of the wheel that Alt with a right drag across a whole view zooms by
#define R2D_SKELETON_PLOT_STRETCH 16.0f

typedef struct R2dSkeletonPlotCfg R2dSkeletonPlotCfg;

// Each call reads the `rows_count` rows at `rows` and their keys at `keys`. A curve is on show where its dot is on
//
// the row whose curve has the key `at`, REDDO2D_NONE for none
unsigned int r2d_skeleton_plot_row(const R2dSkeletonPlotCfg *args);
// The first and the last frame of the selected keys of the curves on show, into the 2 frames at `box_out`. 1, or 0
// where the keys have no two frames
int r2d_skeleton_plot_ends(const R2dSkeletonPlotCfg *args);
// The lines of the keys of the curves on show inside `box`, put into `lines_out` after its first `count` lines. The
// values go up, and `top` of the box is thus its least value. The answer is the new count, at most `room`
unsigned int r2d_skeleton_plot_inside(const R2dSkeletonPlotCfg *args);
// the lines of the keys of the curves on show at the frame `frame` into `lines_out`, with their count as the answer
unsigned int r2d_skeleton_plot_lines(const R2dSkeletonPlotCfg *args);
// The curve that the curve buttons change, REDDO2D_CURVE_*: that of each selected key. Where one key is the selection
// and it is the last of its curves, it is that of the key before it (skeleton_take.h). REDDO2D_NONE with no selected
// key, and REDDO2D_CURVE_BEZIER + 1 for keys of more than one curve
unsigned int r2d_skeleton_plot_curve(const R2dSkeletonPlotCfg *args);
// The lines of each key of the curve `at` into `lines_out`, with their count as the answer. Where `at` is
// no curve on show, each curve on show gives its keys. They do so too where the selection has each key of `at`
unsigned int r2d_skeleton_plot_all(const R2dSkeletonPlotCfg *args);
// The value nearest to `value` of a key of a curve on show outside the selection, within `reach`, into `value_out`. A
// key of the row `at` comes first, as Spine prefers a key of the same curve. 1, or 0 where no key is within reach
int r2d_skeleton_plot_near(const R2dSkeletonPlotCfg *args);
// The box of the plot that shows each key of the curves on show with its handles, into the 4 numbers at `box_out`. They
// are its first frame, its least value, its frames and its values. With `selected` at 1, it shows each selected key
// alone where the selection has one. With no key, it shows `frames` frames and the values from -1 to 1
void r2d_skeleton_plot_fitted(const R2dSkeletonPlotCfg *args);
// The box `box_read` zoomed by `turns` turns of the wheel round the frame `frame` and the value `value`, into
// `box_out`. The two boxes can be the same one
void r2d_skeleton_plot_zoomed(const R2dSkeletonPlotCfg *args);
// The box `box_read` of the press of a drag moved with the pointer, into `box_out`. `pressed_read` has the place of
// the press as a share of the box along each axis, and `place_read` has that of the pointer
void r2d_skeleton_plot_panned(const R2dSkeletonPlotCfg *args);
// The box `box_read` of the press with each axis zoomed apart by the drag, into `box_out`. The frame and the value at
// the press stay at their place. A move to the right or up zooms in
void r2d_skeleton_plot_stretched(const R2dSkeletonPlotCfg *args);

struct R2dSkeletonPlotCfg
{
    const R2dSkeletonGraphRow *rows;
    unsigned int rows_count;
    const R2dSkeletonGraphKey *keys;
    unsigned int at;
    Reddo2dSelectBox box;
    float frame;
    float value;
    float reach;
    int selected;
    unsigned int frames;
    unsigned int count;
    unsigned int room;
    unsigned int *lines_out;
    float *box_out;
    float *value_out;
    const float *box_read;
    int turns;
    const float *pressed_read;
    const float *place_read;
};

typedef struct
{
    unsigned int (*row)(const R2dSkeletonPlotCfg *args);
    int (*ends)(const R2dSkeletonPlotCfg *args);
    unsigned int (*inside)(const R2dSkeletonPlotCfg *args);
    unsigned int (*lines)(const R2dSkeletonPlotCfg *args);
    unsigned int (*all)(const R2dSkeletonPlotCfg *args);
    int (*near)(const R2dSkeletonPlotCfg *args);
    void (*fitted)(const R2dSkeletonPlotCfg *args);
    void (*zoomed)(const R2dSkeletonPlotCfg *args);
    void (*panned)(const R2dSkeletonPlotCfg *args);
    void (*stretched)(const R2dSkeletonPlotCfg *args);
    unsigned int (*curve)(const R2dSkeletonPlotCfg *args);
} R2dSkeletonPlotNs;
EMBED_TABLE_LAYOUT(R2dSkeletonPlotNs, row, ends, inside, lines, all, near, fitted, zoomed, panned, stretched, curve);
EMBED_TABLE_STORAGE R2dSkeletonPlotNs r2d_skeleton_plot EMBED_UNUSED = {
    .row = r2d_skeleton_plot_row,
    .ends = r2d_skeleton_plot_ends,
    .inside = r2d_skeleton_plot_inside,
    .lines = r2d_skeleton_plot_lines,
    .all = r2d_skeleton_plot_all,
    .near = r2d_skeleton_plot_near,
    .fitted = r2d_skeleton_plot_fitted,
    .zoomed = r2d_skeleton_plot_zoomed,
    .panned = r2d_skeleton_plot_panned,
    .stretched = r2d_skeleton_plot_stretched,
    .curve = r2d_skeleton_plot_curve,
};

#endif
