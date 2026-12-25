// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_sheet_view.h: the columns of the Dopesheet on show, as Spine navigates them, and the place of the timeline
// under the pointer. The calls hold no state (skeleton_sheet_view.c)
#ifndef R2D_SKELETON_SHEET_VIEW_H
#define R2D_SKELETON_SHEET_VIEW_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "skeleton_sheet_key.h"

// The column at the left edge of the view, and the count of columns across it. A count of 0 fits each frame and the end
// of the last one
typedef struct
{
    float from;
    float across;
} R2dSkeletonSheetView;

typedef struct R2dSkeletonSheetViewCfg R2dSkeletonSheetViewCfg;

// Each call reads the view `view` of an animation of `frames` frames, and `most` is the last frame of the timeline. The
// view that it gives shows no column before 0 or past that frame, and its count is inside the bounds of the zoom
//
// the view with its count of columns, also where that is 0
R2dSkeletonSheetView r2d_skeleton_sheet_view_shown(const R2dSkeletonSheetViewCfg *args);
// the view with the count `across` of columns from `from` on
R2dSkeletonSheetView r2d_skeleton_sheet_view_put(const R2dSkeletonSheetViewCfg *args);
// The view after `turns` turns of the wheel, with the column `column` under the pointer at its place. A turn above 0
// zooms out, and a drag gives a part of a turn
R2dSkeletonSheetView r2d_skeleton_sheet_view_zoomed(const R2dSkeletonSheetViewCfg *args);
// the view with its middle at its place, zoomed to the share `share` of the slider of the Timeline pane
R2dSkeletonSheetView r2d_skeleton_sheet_view_slid(const R2dSkeletonSheetViewCfg *args);
// The place of the view on that slider, from 0 for the most columns to 1 for the fewest. The steps of the zoom are even
float r2d_skeleton_sheet_view_share(const R2dSkeletonSheetViewCfg *args);
// The view that begins at the column `column` where that column is not whole on show, and else the view as it is
R2dSkeletonSheetView r2d_skeleton_sheet_view_followed(const R2dSkeletonSheetViewCfg *args);
// the view of each of the `key_count` keys at `keys`, one at least
R2dSkeletonSheetView r2d_skeleton_sheet_view_fitted(const R2dSkeletonSheetViewCfg *args);
// The place of the column `column`, in parts of a frame. It is that of a whole frame, or with `fine` that of the
// pointer. Where `loops` is 1, a place past the animation is one of its next turn
unsigned int r2d_skeleton_sheet_view_place(const R2dSkeletonSheetViewCfg *args);

// The kept box of a drag of a box into `box_out`: its left, its top, its right and its foot. The drag goes from the row
// `rows[0]` to the row `rows[1]`, and its keys from the frame `ends[0]` to `ends[1]`. The box covers whole rows of the
// `row_count` rows
void r2d_skeleton_sheet_view_boxed(const R2dSkeletonSheetViewCfg *args);
// the kept box `box_out` scaled in time by `factor` from the frame `pivot`
void r2d_skeleton_sheet_view_scaled(const R2dSkeletonSheetViewCfg *args);

struct R2dSkeletonSheetViewCfg
{
    R2dSkeletonSheetView view;
    unsigned int frames;
    unsigned int most;
    float from;
    float across;
    float column;
    float share;
    float turns;
    int fine;
    int loops;
    const R2dSkeletonSheetKey *keys;
    unsigned int key_count;
    float rows[2];
    float ends[2];
    unsigned int row_count;
    double pivot;
    double factor;
    float *box_out;
};

typedef struct
{
    R2dSkeletonSheetView (*shown)(const R2dSkeletonSheetViewCfg *args);
    R2dSkeletonSheetView (*put)(const R2dSkeletonSheetViewCfg *args);
    R2dSkeletonSheetView (*zoomed)(const R2dSkeletonSheetViewCfg *args);
    R2dSkeletonSheetView (*slid)(const R2dSkeletonSheetViewCfg *args);
    float (*share)(const R2dSkeletonSheetViewCfg *args);
    R2dSkeletonSheetView (*followed)(const R2dSkeletonSheetViewCfg *args);
    R2dSkeletonSheetView (*fitted)(const R2dSkeletonSheetViewCfg *args);
    unsigned int (*place)(const R2dSkeletonSheetViewCfg *args);
    void (*boxed)(const R2dSkeletonSheetViewCfg *args);
    void (*scaled)(const R2dSkeletonSheetViewCfg *args);
} R2dSkeletonSheetViewNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSheetViewNs, shown, put, zoomed, slid, share, followed, fitted, place, boxed, scaled);
EMBED_TABLE_STORAGE R2dSkeletonSheetViewNs r2d_skeleton_sheet_view EMBED_UNUSED = {
    .shown = r2d_skeleton_sheet_view_shown,
    .put = r2d_skeleton_sheet_view_put,
    .zoomed = r2d_skeleton_sheet_view_zoomed,
    .slid = r2d_skeleton_sheet_view_slid,
    .share = r2d_skeleton_sheet_view_share,
    .followed = r2d_skeleton_sheet_view_followed,
    .fitted = r2d_skeleton_sheet_view_fitted,
    .place = r2d_skeleton_sheet_view_place,
    .boxed = r2d_skeleton_sheet_view_boxed,
    .scaled = r2d_skeleton_sheet_view_scaled,
};

#endif
