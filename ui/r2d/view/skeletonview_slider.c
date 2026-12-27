// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_slider.c: a slider of the skeleton view, for the floating panes and for Trace. Its word and its value
// stand at the left half. Its line with its knob stands at the right half. A slider of a floating pane has its value in
// a box, and a press on the left half opens it for a typed number
#include "skeletonview_internal.h"

#include "../../../includes/base/arith/arith.h"

// the width of the box of a number at the scale 100, for five digits with a point and a sign
#define SLIDER_BOX 48

// the width of the knob of a slider whose row is `pixels` high
static int slider_knob(int pixels)
{
    return (pixels / 3) + 1;
}

float skeletonview_slider_share(Rect rect, int x)
{
    // The knob stays inside the line. Thus the share starts a half knob in from the left end, and stops a half knob in
    // from the right end
    const int knob = slider_knob(rect.height);
    const int start = rect.x + (rect.width / 2) + (knob / 2);
    const int across = rect.width - (rect.width / 2) - knob;
    // a place in the view is a few thousand pixels, far inside a float
    return arith_clamp_f32((float)(x - start) / (float)((across > 0) ? across : 1), 0.0f, 1.0f);
}

// the box of the number of the slider at the right end of its left half, with the typed text while its field is open
static void slider_box_draw(const WorkCfg *work, const SkeletonviewSlider *slider)
{
    const R2dSkeletonEditorShown *const shown = slider->shown;
    const Rect rect = slider->rect;
    const int open = shown->field_open && (shown->field == slider->field);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int wide = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = SLIDER_BOX);
    const Rect box = {rect.x + (rect.width / 2) - wide - gap, rect.y + 1, wide, rect.height - 2};
    // an open field is 1 or 0
    EMBED_CALL(skeletonview_box_draw, SkeletonviewCtx, .work = work, .shown = shown, .rect = box,
               .text = open ? shown->field_text : (slider->text + slider->word),
               .length = open ? (unsigned long long)shown->field_length : (slider->length - slider->word),
               .lit = (unsigned long long)open);
}

void skeletonview_slider_draw(const WorkCfg *work, const SkeletonviewSlider *slider)
{
    const Palette *const palette = work->palette;
    const Rect rect = slider->rect;
    if (rect.width <= 0)
    {
        return;
    }
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = rect, .x = rect.x, .text = slider->text,
               .length = (slider->shown != EMBED_NULL) ? slider->word : slider->length, .color = palette->text);
    if (slider->shown != EMBED_NULL)
    {
        slider_box_draw(work, slider);
    }
    const Rect track = {rect.x + (rect.width / 2), rect.y, rect.width - (rect.width / 2), rect.height};
    const int middle = track.y + (track.height / 2);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (Rect){track.x, middle, track.width, 1},
               .color = palette->line);
    const int knob = slider_knob(track.height);
    // the share is from 0 to 1, and the knob is inside the track
    const int center = track.x + (knob / 2) + (int)(slider->share * (float)(track.width - knob));
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (Rect){center - (knob / 2), track.y + (track.height / 4), knob, track.height / 2},
               .color = slider->held ? palette->text : palette->text_2);
}
