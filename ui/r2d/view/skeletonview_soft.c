// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_soft.c: the floating Mesh Tools pane of the skeleton view (skeletonview_panes.c), as the Mesh Tools view
// of Spine. It has the check Soft selection, the sliders Size and Feather, and the check Hull vertices.
//
// While the soft selection is on, a vertex that takes a share of a change stands between cyan and dark blue. A vertex
// with no share is gray. A drag of Size or of Feather shows the size as a ring in the viewport. The ring inside it
// shows where a vertex takes the whole change
#include "skeletonview_internal.h"

#include "../../../includes/base/arith/arith.h"

// the width of the pane at the scale 1, the lines of a ring, and one turn in radians
#define SOFT_WIDTH 240
#define SOFT_SIDES 64u
#define SOFT_TURN 6.28318531f
// the colors of a vertex with almost the whole share and with almost none
#define SOFT_NEAR 0xff00e5ffu
#define SOFT_FAR 0xff10307au
// the gray of a vertex with no share, as Spine draws an unselected vertex
#define SOFT_NONE 0xff8a8a8au

// the words of the checks and of the sliders, as Spine names them
static const char *const s_soft_checks[R2D_SKELETON_SOFT_CHECKS] = {"Soft selection", "Hull vertices"};
static const char *const s_soft_sliders[R2D_SKELETON_SOFT_SLIDERS] = {"Size", "Feather"};

void skeletonview_soft_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    Rect *const parts = args->laid_out->panes[R2D_SKELETON_PANE_MESH_TOOLS];
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int width = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = SOFT_WIDTH);
    const int high = bar - (2 * gap);
    const Rect content =
        EMBED_CALL(skeletonview_pane_framed, SkeletonviewCtx, .work = work, .shown = args->shown,
                   .laid_out = args->laid_out, .at = R2D_SKELETON_PANE_MESH_TOOLS, .rect = {0, 0, width, 4 * high});
    // Soft selection stands over the sliders, and Hull vertices under them
    static const unsigned int s_rows[4] = {
        R2D_SKELETONVIEW_SOFT_CHECK + R2D_SKELETON_SOFT_ON, R2D_SKELETONVIEW_SOFT_SLIDER + R2D_SKELETON_SOFT_SIZE,
        R2D_SKELETONVIEW_SOFT_SLIDER + R2D_SKELETON_SOFT_FEATHER, R2D_SKELETONVIEW_SOFT_CHECK + R2D_SKELETON_SOFT_HULL};
    for (int row = 0; row < 4; row += 1)
    {
        parts[s_rows[row]] = (Rect){content.x, content.y + (row * high), content.width, high};
    }
}

// the slider `at` put at the place of the pointer
static void soft_slid(const SkeletonviewCtx *args)
{
    const Rect rect = args->laid->panes[R2D_SKELETON_PANE_MESH_TOOLS][R2D_SKELETONVIEW_SOFT_SLIDER + args->at];
    EMBED_CALL(r2d_skeleton_soft.slid, R2dSkeletonEditorCfg, .at = args->at,
               .place = skeletonview_slider_share(rect, args->work->x));
}

unsigned int skeletonview_soft_press(const SkeletonviewCtx *args)
{
    if (args->at >= R2D_SKELETONVIEW_SOFT_SLIDER)
    {
        EMBED_CALL(soft_slid, SkeletonviewCtx, .work = args->work, .laid = args->laid,
                   .at = args->at - R2D_SKELETONVIEW_SOFT_SLIDER);
    }
    else
    {
        EMBED_CALL(r2d_skeleton_soft.checked, R2dSkeletonEditorCfg, .at = args->at - R2D_SKELETONVIEW_SOFT_CHECK);
    }
    return WORK_TAKEN;
}

int skeletonview_soft_dragged(const SkeletonviewCtx *args)
{
    const unsigned int slider = args->shown->soft.slider;
    if ((slider == 0u) || (slider > R2D_SKELETON_SOFT_SLIDERS))
    {
        return 0;
    }
    EMBED_CALL(soft_slid, SkeletonviewCtx, .work = args->work, .laid = args->laid, .at = slider - 1u);
    return 1;
}

void skeletonview_soft_draw(const SkeletonviewCtx *args)
{
    const Rect *const parts = args->laid->panes[R2D_SKELETON_PANE_MESH_TOOLS];
    const R2dSkeletonSoftShown *const soft = &args->shown->soft;
    for (unsigned int at = 0u; at < R2D_SKELETON_SOFT_CHECKS; at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = args->work,
                   .rect = parts[R2D_SKELETONVIEW_SOFT_CHECK + at], .text = s_soft_checks[at],
                   .lit = (unsigned long long)((soft->checks >> at) & 1u));
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_SOFT_SLIDERS; at += 1u)
    {
        const int sizes = at == R2D_SKELETON_SOFT_SIZE;
        char text[32];
        VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_put(&line, s_soft_sliders[at]);
        mmgr_line_put(&line, " ");
        const embed_word word = line.at;
        // a size is from 1 to a few thousand units, and a feather is from 0 to 100
        mmgr_line_decimal(&line, (unsigned int)arith_round_f32(sizes ? soft->size : (soft->sliders[at] * 100.0f)), 1u);
        const SkeletonviewSlider slider = {.rect = parts[R2D_SKELETONVIEW_SOFT_SLIDER + at],
                                           .text = text,
                                           .length = line.at,
                                           .share = soft->sliders[at],
                                           .held = soft->slider == (at + 1u),
                                           .shown = args->shown,
                                           .word = word,
                                           .field = R2D_SKELETON_SLIDER(R2D_SKELETON_PANE_MESH_TOOLS, at)};
        skeletonview_slider_draw(args->work, &slider);
    }
}

void skeletonview_ring_draw(const SkeletonviewCtx *args, const float *middle, float radius, Color color)
{
    float from[2] = {middle[0] + radius, middle[1]};
    for (unsigned int side = 1u; side <= SOFT_SIDES; side += 1u)
    {
        const float turn = ((float)side * SOFT_TURN) / (float)SOFT_SIDES;
        const float to[2] = {middle[0] + (radius * arith_cos_f32(turn)), middle[1] + (radius * arith_sin_f32(turn))};
        skeletonview_frame_line(args, from[0], from[1], to[0], to[1], color);
        from[0] = to[0];
        from[1] = to[1];
    }
}

void skeletonview_soft_rings_draw(const SkeletonviewCtx *args)
{
    const R2dSkeletonSoftShown *const soft = &args->shown->soft;
    if ((soft->slider == 0u) || !soft->placed)
    {
        return;
    }
    const Palette *const palette = args->work->palette;
    skeletonview_ring_draw(args, soft->middle, soft->size, palette->text);
    skeletonview_ring_draw(args, soft->middle, soft->size * (1.0f - soft->sliders[R2D_SKELETON_SOFT_FEATHER]),
                           palette->text_3);
}

Color skeletonview_soft_color(const SkeletonviewCtx *args, Color plain)
{
    const float *const shares = args->shown->soft.shares;
    if ((shares == EMBED_NULL) || (args->at >= REDDO2D_EDIT_VERTICES))
    {
        return plain;
    }
    const float share = shares[args->at];
    if (!(share > 0.0f))
    {
        return SOFT_NONE;
    }
    // each channel of a color is from 0 to 255, and so is a value between two of them
    Color color = 0xff000000u;
    for (unsigned int shift = 0u; shift < 24u; shift += 8u)
    {
        const float near = (float)((SOFT_NEAR >> shift) & 0xffu);
        const float far = (float)((SOFT_FAR >> shift) & 0xffu);
        color |= (unsigned int)arith_round_f32(far + ((near - far) * share)) << shift;
    }
    return color;
}
