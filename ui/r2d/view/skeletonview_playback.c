// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_playback.c: the floating Playback pane of the skeleton view (skeletonview_panes.c), as the Playback view
// of Spine. It has the sliders Timeline FPS and Speed, five buttons for the speed, and the checks Stepped and
// Interpolated.
//
// A drag of Speed changes the play at once. A drag of Timeline FPS shows the number, and the text takes it at the
// release
#include "skeletonview_internal.h"

#include "../../../includes/base/arith/arith.h"

// the width of the pane at the scale 1, and its rows: a slider each, the buttons and the checks
#define PLAYBACK_WIDTH 300
#define PLAYBACK_ROWS 4

// the words of the sliders and the checks, as Spine names them, and the most of each slider
static const char *const s_playback_sliders[R2D_SKELETON_PLAYBACK_SLIDERS] = {"Timeline FPS", "Speed"};
static const char *const s_playback_checks[R2D_SKELETON_PLAYBACK_CHECKS] = {"Stepped", "Interpolated"};
static const unsigned int s_playback_most[R2D_SKELETON_PLAYBACK_SLIDERS] = {R2D_SKELETON_PLAYBACK_FPS_MOST,
                                                                            R2D_SKELETON_PLAYBACK_SPEED_MOST};
// the speed of each button and its word
static const unsigned int s_playback_speeds[R2D_SKELETONVIEW_PLAYBACK_SPEEDS] = {10u, 25u, 50u, 100u, 200u};
static const char *const s_playback_words[R2D_SKELETONVIEW_PLAYBACK_SPEEDS] = {"10%", "25%", "50%", "100%", "200%"};

// the `count` parts from `first` on across the row `row`, each as wide as the others
static void playback_row_laid(Rect *parts, unsigned int first, unsigned int count, Rect row)
{
    // the parts of a row are a few, far inside an int
    const int across = row.width / (int)count;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        parts[first + at] = (Rect){row.x + ((int)at * across), row.y, across, row.height};
    }
}

void skeletonview_playback_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    Rect *const parts = args->laid_out->panes[R2D_SKELETON_PANE_PLAYBACK];
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int width = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = PLAYBACK_WIDTH);
    const int high = bar - (2 * gap);
    const Rect content = EMBED_CALL(skeletonview_pane_framed, SkeletonviewCtx, .work = work, .shown = args->shown,
                                    .laid_out = args->laid_out, .at = R2D_SKELETON_PANE_PLAYBACK,
                                    .rect = {0, 0, width, PLAYBACK_ROWS * high});
    Rect row = {content.x, content.y, content.width, high};
    for (unsigned int at = 0u; at < R2D_SKELETON_PLAYBACK_SLIDERS; at += 1u)
    {
        parts[R2D_SKELETONVIEW_PLAYBACK_SLIDER + at] = row;
        row.y += high;
    }
    playback_row_laid(parts, R2D_SKELETONVIEW_PLAYBACK_SPEED, R2D_SKELETONVIEW_PLAYBACK_SPEEDS, row);
    row.y += high;
    playback_row_laid(parts, R2D_SKELETONVIEW_PLAYBACK_CHECK, R2D_SKELETON_PLAYBACK_CHECKS, row);
}

// the slider `at` put at the place of the pointer
static void playback_slid(const SkeletonviewCtx *args)
{
    const Rect rect = args->laid->panes[R2D_SKELETON_PANE_PLAYBACK][R2D_SKELETONVIEW_PLAYBACK_SLIDER + args->at];
    // a share of the most of a slider is from 0 to a few hundred
    const float number = skeletonview_slider_share(rect, args->work->x) * (float)s_playback_most[args->at];
    EMBED_CALL(r2d_skeleton_playback.slid, R2dSkeletonEditorCfg, .at = args->at,
               .to = (unsigned int)arith_round_f32(number));
}

unsigned int skeletonview_playback_press(const SkeletonviewCtx *args)
{
    if (args->at >= R2D_SKELETONVIEW_PLAYBACK_CHECK)
    {
        EMBED_CALL(r2d_skeleton_playback.checked, R2dSkeletonEditorCfg,
                   .at = args->at - R2D_SKELETONVIEW_PLAYBACK_CHECK);
    }
    else if (args->at >= R2D_SKELETONVIEW_PLAYBACK_SPEED)
    {
        EMBED_CALL(r2d_skeleton_playback.slid, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PLAYBACK_SPEED,
                   .to = s_playback_speeds[args->at - R2D_SKELETONVIEW_PLAYBACK_SPEED]);
        (void)EMBED_CALL(r2d_skeleton_playback.released, R2dSkeletonEditorCfg, .key = args->shown->key);
    }
    else
    {
        EMBED_CALL(playback_slid, SkeletonviewCtx, .work = args->work, .laid = args->laid,
                   .at = args->at - R2D_SKELETONVIEW_PLAYBACK_SLIDER);
    }
    return WORK_TAKEN;
}

int skeletonview_playback_dragged(const SkeletonviewCtx *args)
{
    const unsigned int slider = args->shown->playback.slider;
    if ((slider == 0u) || (slider > R2D_SKELETON_PLAYBACK_SLIDERS))
    {
        return 0;
    }
    EMBED_CALL(playback_slid, SkeletonviewCtx, .work = args->work, .laid = args->laid, .at = slider - 1u);
    return 1;
}

void skeletonview_playback_draw(const SkeletonviewCtx *args)
{
    const Rect *const parts = args->laid->panes[R2D_SKELETON_PANE_PLAYBACK];
    const R2dSkeletonPlaybackShown *const playback = &args->shown->playback;
    for (unsigned int at = 0u; at < R2D_SKELETON_PLAYBACK_SLIDERS; at += 1u)
    {
        char text[32];
        VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_put(&line, s_playback_sliders[at]);
        mmgr_line_put(&line, " ");
        const embed_word word = line.at;
        mmgr_line_decimal(&line, playback->sliders[at], 1u);
        // the number of a slider is a few hundred at most
        const float share = arith_min_f32((float)playback->sliders[at] / (float)s_playback_most[at], 1.0f);
        const SkeletonviewSlider slider = {.rect = parts[R2D_SKELETONVIEW_PLAYBACK_SLIDER + at],
                                           .text = text,
                                           .length = line.at,
                                           .share = share,
                                           .held = playback->slider == (at + 1u),
                                           .shown = args->shown,
                                           .word = word,
                                           .field = R2D_SKELETON_SLIDER(R2D_SKELETON_PANE_PLAYBACK, at)};
        skeletonview_slider_draw(args->work, &slider);
    }
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_PLAYBACK_SPEEDS; at += 1u)
    {
        const int own = playback->sliders[R2D_SKELETON_PLAYBACK_SPEED] == s_playback_speeds[at];
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = args->work,
                   .rect = parts[R2D_SKELETONVIEW_PLAYBACK_SPEED + at], .text = s_playback_words[at],
                   .lit = own ? 1ULL : 0ULL);
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_PLAYBACK_CHECKS; at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = args->work,
                   .rect = parts[R2D_SKELETONVIEW_PLAYBACK_CHECK + at], .text = s_playback_checks[at],
                   .lit = (unsigned long long)((playback->checks >> at) & 1u));
    }
}
