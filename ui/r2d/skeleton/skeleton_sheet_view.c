// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_sheet_view.c: the columns of the Dopesheet on show
#include "skeleton_sheet_view.h"

#include "../../../includes/base/arith/arith.h"

// The zoom of one turn of the wheel, and the most turns that one call takes. Then the fewest columns across the view
#define SHEET_ZOOM 1.1f
#define SHEET_TURNS 64.0f
#define SHEET_LEAST 2.0f
// The columns of an animation with one frame, which has no length of its own. Then the most columns across the view: a
// count of them at least, and a count of times each column of the animation
#define SHEET_FIRST 31.0f
#define SHEET_MOST 100.0f
#define SHEET_PAST 2.0f

// the columns of each frame and the end of the last
static float sheet_whole(const R2dSkeletonSheetViewCfg *args)
{
    // the frames of an animation are a few thousand at most, far inside the places of a float
    return (args->frames > 1u) ? (float)(args->frames + 1u) : SHEET_FIRST;
}

// the most columns across the view, with the room past the end of the animation
static float sheet_most(const R2dSkeletonSheetViewCfg *args)
{
    return arith_max_f32(SHEET_PAST * sheet_whole(args), SHEET_MOST);
}

// the view of `across` columns that begins at the column `from` or as near to it as the timeline goes
static R2dSkeletonSheetView sheet_kept(const R2dSkeletonSheetViewCfg *args, float from, float across)
{
    // the last frame of the timeline is a few ten thousand, inside the places of a float
    return (R2dSkeletonSheetView){.from = arith_clamp_f32(from, 0.0f, (float)args->most - across), .across = across};
}

R2dSkeletonSheetView r2d_skeleton_sheet_view_shown(const R2dSkeletonSheetViewCfg *args)
{
    const float across =
        (args->view.across > 0.0f) ? arith_min_f32(args->view.across, sheet_most(args)) : sheet_whole(args);
    return sheet_kept(args, args->view.from, across);
}

R2dSkeletonSheetView r2d_skeleton_sheet_view_put(const R2dSkeletonSheetViewCfg *args)
{
    return sheet_kept(args, args->from, arith_clamp_f32(args->across, SHEET_LEAST, sheet_most(args)));
}

R2dSkeletonSheetView r2d_skeleton_sheet_view_zoomed(const R2dSkeletonSheetViewCfg *args)
{
    const R2dSkeletonSheetView had = r2d_skeleton_sheet_view_shown(args);
    const float turns = arith_clamp_f32(args->turns, -SHEET_TURNS, SHEET_TURNS);
    // a turn down zooms out, and thus it puts more columns across the view
    const float asked = had.across * arith_pow_f32(SHEET_ZOOM, turns);
    const float across = arith_clamp_f32(asked, SHEET_LEAST, sheet_most(args));
    return sheet_kept(args, args->column - ((args->column - had.from) * (across / had.across)), across);
}

R2dSkeletonSheetView r2d_skeleton_sheet_view_slid(const R2dSkeletonSheetViewCfg *args)
{
    const R2dSkeletonSheetView had = r2d_skeleton_sheet_view_shown(args);
    const float most = sheet_most(args);
    const float asked = most * arith_pow_f32(SHEET_LEAST / most, arith_clamp_f32(args->share, 0.0f, 1.0f));
    const float from = had.from + (0.5f * (had.across - asked));
    return sheet_kept(args, from, arith_clamp_f32(asked, SHEET_LEAST, most));
}

float r2d_skeleton_sheet_view_share(const R2dSkeletonSheetViewCfg *args)
{
    const float widest = sheet_most(args);
    const float most = arith_log2_f32(widest / SHEET_LEAST);
    const float across = r2d_skeleton_sheet_view_shown(args).across;
    return arith_clamp_f32(arith_log2_f32(widest / arith_max_f32(across, SHEET_LEAST)) / most, 0.0f, 1.0f);
}

R2dSkeletonSheetView r2d_skeleton_sheet_view_followed(const R2dSkeletonSheetViewCfg *args)
{
    const R2dSkeletonSheetView had = r2d_skeleton_sheet_view_shown(args);
    const int outside = (args->column < had.from) || (args->column + 1.0f > had.from + had.across);
    return outside ? sheet_kept(args, args->column, had.across) : had;
}

R2dSkeletonSheetView r2d_skeleton_sheet_view_fitted(const R2dSkeletonSheetViewCfg *args)
{
    float first = r2d_skeleton_key_frames(&args->keys[0]);
    float last = first;
    for (unsigned int at = 1u; at < args->key_count; at += 1u)
    {
        const float frame = r2d_skeleton_key_frames(&args->keys[at]);
        first = arith_min_f32(frame, first);
        last = arith_max_f32(frame, last);
    }
    // each key stands in the middle of its column
    return sheet_kept(args, first, arith_clamp_f32((last - first) + 1.0f, SHEET_LEAST, sheet_most(args)));
}

unsigned int r2d_skeleton_sheet_view_place(const R2dSkeletonSheetViewCfg *args)
{
    const float parts = (float)REDDO2D_DOPESHEET_PARTS;
    // a frame stands in the middle of its column
    const float between = arith_round_f32(arith_max_f32(args->column - 0.5f, 0.0f) * parts);
    const float snapped = arith_floor_f32(arith_max_f32(args->column, 0.0f)) * parts;
    // the last place of the timeline is a few million parts, far inside an unsigned int
    const unsigned int asked = (unsigned int)arith_min_f32(args->fine ? between : snapped, (float)args->most * parts);
    return args->loops ? (asked % (args->frames * REDDO2D_DOPESHEET_PARTS)) : asked;
}

void r2d_skeleton_sheet_view_boxed(const R2dSkeletonSheetViewCfg *args)
{
    float *const box = args->box_out;
    box[0] = args->ends[0];
    box[1] = arith_floor_f32(arith_max_f32(arith_min_f32(args->rows[0], args->rows[1]), 0.0f));
    box[2] = args->ends[1];
    // the rows of the Dopesheet are far inside the places of a float
    box[3] = arith_min_f32(arith_ceil_f32(arith_max_f32(args->rows[0], args->rows[1])), (float)args->row_count);
}

void r2d_skeleton_sheet_view_scaled(const R2dSkeletonSheetViewCfg *args)
{
    float *const box = args->box_out;
    // a frame of an animation is far inside the places of a float
    const float one = (float)(args->pivot + (((double)box[0] - args->pivot) * args->factor));
    const float other = (float)(args->pivot + (((double)box[2] - args->pivot) * args->factor));
    // a scale by a negative factor turns the box round
    box[0] = arith_min_f32(one, other);
    box[2] = arith_max_f32(one, other);
}
