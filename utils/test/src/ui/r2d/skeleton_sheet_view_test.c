// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_sheet_view_test.c: the check of the columns of the Dopesheet on show, with no editor
#include "../../../../../includes/base/arith/arith.h"
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_sheet_view.h"
#include "../cli/cli_check.h"

// the last frame of the timeline of this check
#define LAST 1000u

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

// 1 where `view` begins at `from` with `across` columns
static int stands(R2dSkeletonSheetView view, float from, float across)
{
    return (arith_abs_f32(view.from - from) < 0.01f) && (arith_abs_f32(view.across - across) < 0.01f);
}

// the call on the view of `across` columns from `from` of an animation of `frames` frames
static R2dSkeletonSheetViewCfg read_of(float from, float across, unsigned int frames)
{
    return (R2dSkeletonSheetViewCfg){.view = {.from = from, .across = across}, .frames = frames, .most = LAST};
}

static void view_checked(void)
{
    R2dSkeletonSheetViewCfg read = read_of(0.0f, 0.0f, 24u);
    cli_check(stands(r2d_skeleton_sheet_view.shown(&read), 0.0f, 25.0f),
              "a count of 0 shows each frame and the end of the last one");
    read = read_of(0.0f, 0.0f, 1u);
    cli_check(stands(r2d_skeleton_sheet_view.shown(&read), 0.0f, 31.0f), "an animation of one frame shows 31 columns");
    read = read_of(-5.0f, 500.0f, 24u);
    cli_check(stands(r2d_skeleton_sheet_view.shown(&read), 0.0f, 100.0f),
              "a view shows no column before 0, and 100 columns at most in a short animation");
    read = read_of(990.0f, 50.0f, 24u);
    cli_check(stands(r2d_skeleton_sheet_view.shown(&read), 950.0f, 50.0f),
              "a view stops at the last frame of the timeline");
    read = read_of(0.0f, 20.0f, 24u);
    read.from = 4.0f;
    read.across = 0.5f;
    cli_check(stands(r2d_skeleton_sheet_view.put(&read), 4.0f, 2.0f), "a view has 2 columns at least");
    read.column = 30.0f;
    cli_check(stands(r2d_skeleton_sheet_view.followed(&read), 30.0f, 20.0f),
              "a frame outside the view becomes its first column");
    read.column = 19.0f;
    cli_check(stands(r2d_skeleton_sheet_view.followed(&read), 0.0f, 20.0f), "a frame on show moves no column");
    read.column = 19.5f;
    cli_check(stands(r2d_skeleton_sheet_view.followed(&read), 19.5f, 20.0f),
              "a frame that shows in part is not on show");
}

static void zoom_checked(void)
{
    R2dSkeletonSheetViewCfg read = read_of(10.0f, 20.0f, 24u);
    read.column = 15.0f;
    read.turns = 1;
    cli_check(stands(r2d_skeleton_sheet_view.zoomed(&read), 9.5f, 22.0f),
              "a turn of the wheel zooms round the column under the pointer");
    read.turns = -500;
    cli_check(stands(r2d_skeleton_sheet_view.zoomed(&read), 14.5f, 2.0f), "the wheel stops at the fewest columns");
    read.share = 0.0f;
    cli_check(stands(r2d_skeleton_sheet_view.slid(&read), 0.0f, 100.0f),
              "the slider at its left shows the most columns");
    read.share = 1.0f;
    const R2dSkeletonSheetView least = r2d_skeleton_sheet_view.slid(&read);
    cli_check(stands(least, 19.0f, 2.0f), "the slider at its right shows the fewest, round the middle of the view");
    read.share = 0.25f;
    read.view = r2d_skeleton_sheet_view.slid(&read);
    cli_check(arith_abs_f32(r2d_skeleton_sheet_view.share(&read) - 0.25f) < 0.001f,
              "the slider stands where the drag put it");
}

static void keys_checked(void)
{
    static const R2dSkeletonSheetKey s_keys[] = {{.frame = 6u, .part = 50u}, {.frame = 3u}, {.frame = 12u}};
    R2dSkeletonSheetViewCfg read = read_of(0.0f, 0.0f, 24u);
    read.keys = s_keys;
    read.key_count = 3u;
    cli_check(stands(r2d_skeleton_sheet_view.fitted(&read), 3.0f, 10.0f), "a fit shows each key");
    read.key_count = 1u;
    cli_check(stands(r2d_skeleton_sheet_view.fitted(&read), 6.5f, 2.0f), "a fit of one key shows 2 columns");
}

static void places_checked(void)
{
    R2dSkeletonSheetViewCfg read = read_of(0.0f, 0.0f, 10u);
    read.column = 3.75f;
    cli_check(r2d_skeleton_sheet_view.place(&read) == 300u, "a press takes the frame of its column");
    read.fine = 1;
    cli_check(r2d_skeleton_sheet_view.place(&read) == 325u, "a fine press takes the place under the pointer");
    read.column = -2.0f;
    cli_check(r2d_skeleton_sheet_view.place(&read) == 0u, "a place before the timeline is its start");
    read.column = 12.5f;
    read.loops = 1;
    cli_check(r2d_skeleton_sheet_view.place(&read) == 200u, "a scrub that loops goes on from the first frame");
    read.loops = 0;
    read.column = 5000.0f;
    cli_check(r2d_skeleton_sheet_view.place(&read) == (LAST * REDDO2D_DOPESHEET_PARTS),
              "a place past the timeline is its last frame");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    view_checked();
    zoom_checked();
    keys_checked();
    places_checked();
    return cli_on_check();
}
