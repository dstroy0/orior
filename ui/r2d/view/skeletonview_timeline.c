// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_timeline.c: the timeline of the skeleton view, as in Spine. A press on a ruler of frames puts the frame
// on show there, and a drag scrubs. The rulers are those of the Dopesheet, of the Graph and of the Timeline pane.
//
// The floating Timeline pane (skeletonview_panes.c) has the controls of the playback at its left. The slider of the
// zoom and the button that shows every key stand under them. The ruler of the pane shows the columns of the Dopesheet.
// The wheel over it zooms, and a drag with the right button pans. The Audio pane has the same parts, with a list
// between the controls and the slider (skeletonview_audio.c)
#include "skeletonview_internal.h"

#include "../../../includes/base/arith/arith.h"

// the width of the pane at the scale 1
#define TIMELINE_WIDTH 640
// the bytes of the number of a frame
#define TIMELINE_BYTES 24u

static const char s_timeline_zoom[] = "Zoom";

void skeletonview_ruled_port(const SkeletonviewCtx *args)
{
    SkeletonviewLaid *const port = args->laid_out;
    const Rect ruler = args->laid->panes[args->at][R2D_SKELETONVIEW_TIMELINE_RULER];
    port->ruler = ruler;
    port->names = (Rect){ruler.x, ruler.y + ruler.height, 0, 0};
    port->keys = (Rect){ruler.x, ruler.y + ruler.height, ruler.width, 0};
    // a width in pixels is far inside a float, and the columns across the ruler are 2 at least
    port->step = (float)ruler.width / arith_max_f32(args->shown->sheet_across, 1.0f);
    port->from = args->shown->sheet_from;
}

void skeletonview_ruled_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    Rect *const parts = args->laid_out->panes[args->at];
    const Rect content = args->rect;
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int high = bar - (2 * gap);
    int x = content.x;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_CONTROLS; at += 1u)
    {
        parts[R2D_SKELETONVIEW_TIMELINE_CONTROL + at] = (Rect){x, content.y, high, high};
        x += high + gap;
    }
    const int left = x - gap - content.x;
    const int row = content.y + content.height - high;
    parts[R2D_SKELETONVIEW_TIMELINE_SLIDER] = (Rect){content.x, row, left - high - gap, high};
    parts[R2D_SKELETONVIEW_TIMELINE_KEYS] = (Rect){content.x + left - high, row, high, high};
    const int ruler = content.x + left + pad;
    // a view as narrow as the controls shows no ruler
    const int room = content.x + content.width - ruler;
    parts[R2D_SKELETONVIEW_TIMELINE_RULER] = (Rect){ruler, content.y, (room > 0) ? room : 0, content.height};
}

void skeletonview_timeline_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int width = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = TIMELINE_WIDTH);
    const Rect content = EMBED_CALL(skeletonview_pane_framed, SkeletonviewCtx, .work = work, .shown = args->shown,
                                    .laid_out = args->laid_out, .at = R2D_SKELETON_PANE_TIMELINE,
                                    .rect = {0, 0, width, (2 * (bar - (2 * gap))) + gap});
    EMBED_CALL(skeletonview_ruled_laid, SkeletonviewCtx, .work = work, .laid_out = args->laid_out,
               .at = R2D_SKELETON_PANE_TIMELINE, .rect = content);
}

// the column of the ruler of `laid` under the pointer
static float timeline_column(const SkeletonviewCtx *args)
{
    return EMBED_CALL(skeletonview_sheet_column, SkeletonviewCtx, .laid = args->laid, .x = args->work->x);
}

unsigned int skeletonview_ruled_press(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const unsigned int part = args->at;
    // a pane is one of R2D_SKELETON_PANES
    const unsigned int pane = (unsigned int)args->lit;
    if (part == R2D_SKELETONVIEW_TIMELINE_RULER)
    {
        SkeletonviewLaid port = {0};
        EMBED_CALL(skeletonview_ruled_port, SkeletonviewCtx, .shown = args->shown, .laid = args->laid,
                   .laid_out = &port, .at = pane);
        (void)EMBED_CALL(r2d_skeleton_timeline.held, R2dSkeletonEditorCfg, .at = R2D_SKELETON_TIMELINE_PANE,
                         .control = pane, .place = timeline_column(&(SkeletonviewCtx){.work = work, .laid = &port}),
                         .on = (work->mods & MOD_SHIFT) != 0u);
    }
    else if (part == R2D_SKELETONVIEW_TIMELINE_SLIDER)
    {
        EMBED_CALL(r2d_skeleton_timeline.slid, R2dSkeletonEditorCfg, .control = pane,
                   .place = skeletonview_slider_share(args->laid->panes[pane][part], work->x));
    }
    else if (part == R2D_SKELETONVIEW_TIMELINE_KEYS)
    {
        EMBED_CALL(r2d_skeleton_timeline.fitted, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    }
    else
    {
        (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg,
                         .control = part - R2D_SKELETONVIEW_TIMELINE_CONTROL, .now_ms = clock_milliseconds());
    }
    return WORK_TAKEN;
}

unsigned int skeletonview_timeline_press(const SkeletonviewCtx *args)
{
    return EMBED_CALL(skeletonview_ruled_press, SkeletonviewCtx, .work = args->work, .shown = args->shown,
                      .laid = args->laid, .at = args->at, .lit = R2D_SKELETON_PANE_TIMELINE);
}

unsigned int skeletonview_ruled_right_press(const SkeletonviewCtx *args)
{
    SkeletonviewLaid port = {0};
    EMBED_CALL(skeletonview_ruled_port, SkeletonviewCtx, .shown = args->shown, .laid = args->laid, .laid_out = &port,
               .at = args->at);
    if (EMBED_CALL(skeletonview_sheet_right_press, SkeletonviewCtx, .work = args->work, .laid = &port) != WORK_PASSED)
    {
        (void)EMBED_CALL(r2d_skeleton_timeline.held, R2dSkeletonEditorCfg, .at = R2D_SKELETON_TIMELINE_PANS,
                         .control = args->at);
    }
    return WORK_TAKEN;
}

unsigned int skeletonview_timeline_right_press(const SkeletonviewCtx *args)
{
    return EMBED_CALL(skeletonview_ruled_right_press, SkeletonviewCtx, .work = args->work, .shown = args->shown,
                      .laid = args->laid, .at = R2D_SKELETON_PANE_TIMELINE);
}

int skeletonview_ruled_wheel(const SkeletonviewCtx *args)
{
    SkeletonviewLaid port = {0};
    EMBED_CALL(skeletonview_ruled_port, SkeletonviewCtx, .shown = args->shown, .laid = args->laid, .laid_out = &port,
               .at = args->at);
    return EMBED_CALL(skeletonview_sheet_wheel, SkeletonviewCtx, .work = args->work, .shown = args->shown,
                      .laid = &port);
}

int skeletonview_timeline_wheel(const SkeletonviewCtx *args)
{
    return EMBED_CALL(skeletonview_ruled_wheel, SkeletonviewCtx, .work = args->work, .shown = args->shown,
                      .laid = args->laid, .at = R2D_SKELETON_PANE_TIMELINE);
}

int skeletonview_ruled_dragged(const SkeletonviewCtx *args)
{
    // the hold of another pane has the ruler of that pane
    const unsigned int hold =
        (args->shown->timeline.pane == args->at) ? args->shown->timeline.hold : R2D_SKELETON_TIMELINE_FREE;
    if (hold == R2D_SKELETON_TIMELINE_SLIDES)
    {
        const Rect slider = args->laid->panes[args->at][R2D_SKELETONVIEW_TIMELINE_SLIDER];
        EMBED_CALL(r2d_skeleton_timeline.slid, R2dSkeletonEditorCfg, .control = args->at,
                   .place = skeletonview_slider_share(slider, args->work->x));
        return 1;
    }
    SkeletonviewLaid port = {0};
    EMBED_CALL(skeletonview_ruled_port, SkeletonviewCtx, .shown = args->shown, .laid = args->laid, .laid_out = &port,
               .at = args->at);
    if (hold == R2D_SKELETON_TIMELINE_PANS)
    {
        return EMBED_CALL(skeletonview_sheet_dragged, SkeletonviewCtx, .work = args->work, .laid = &port);
    }
    return (hold == R2D_SKELETON_TIMELINE_PANE) &&
           EMBED_CALL(r2d_skeleton_timeline.scrubbed, R2dSkeletonEditorCfg,
                      .place = timeline_column(&(SkeletonviewCtx){.work = args->work, .laid = &port}),
                      .on = (args->work->mods & MOD_SHIFT) != 0u);
}

int skeletonview_timeline_dragged(const SkeletonviewCtx *args)
{
    return EMBED_CALL(skeletonview_ruled_dragged, SkeletonviewCtx, .work = args->work, .shown = args->shown,
                      .laid = args->laid, .at = R2D_SKELETON_PANE_TIMELINE);
}

int skeletonview_timeline_scrubbed(const SkeletonviewCtx *args)
{
    const unsigned int hold = args->shown->timeline.hold;
    if ((hold != R2D_SKELETON_TIMELINE_SHEET) && (hold != R2D_SKELETON_TIMELINE_PLOT))
    {
        return 0;
    }
    // a frame of the plot stands in the middle of its column
    const float column = (hold == R2D_SKELETON_TIMELINE_SHEET)
                             ? timeline_column(args)
                             : (0.5f + EMBED_CALL(skeletonview_plot_place, SkeletonviewCtx, .shown = args->shown,
                                                  .laid = args->laid, .x = args->work->x, .y = args->work->y)
                                           .frame);
    return EMBED_CALL(r2d_skeleton_timeline.scrubbed, R2dSkeletonEditorCfg, .place = column,
                      .on = (args->work->mods & MOD_SHIFT) != 0u);
}

// a diamond of the color `color` whose middle is at `x`, `y`, inside `rect`
static void timeline_diamond_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const int reach =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_KEY) / 2;
    for (int row = -reach; row <= reach; row += 1)
    {
        const int half = reach - ((row < 0) ? -row : row);
        const Rect line = {args->x - half, args->y + row, (2 * half) + 1, 1};
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = work->raster,
                   .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = line, .other = args->rect),
                   .color = args->color);
    }
}

void skeletonview_timeline_marks_draw(const SkeletonviewCtx *args, int (*placed)(const SkeletonviewCtx *args))
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const Rect ruler = args->laid->ruler;
    const Color orange = work->palette->dot_stopping;
    const int listed = (shown->sheet_rows != 0u) && (shown->sheet[0].kind == REDDO2D_DOPESHEET_OVERVIEW);
    const unsigned int first = listed ? shown->sheet[0].first : 0u;
    const unsigned int last = listed ? (first + shown->sheet[0].keys) : 0u;
    float highest = 0.0f;
    int before = ruler.x - 1;
    for (unsigned int at = first; at < last; at += 1u)
    {
        const float frame = r2d_skeleton_key_frames(&shown->keys[at]);
        const int x = placed(&(SkeletonviewCtx){.shown = shown, .laid = args->laid, .place = frame});
        highest = (frame > highest) ? frame : highest;
        // the keys of a frame are one mark
        if (x != before)
        {
            EMBED_CALL(timeline_diamond_draw, SkeletonviewCtx, .work = work, .rect = ruler, .x = x,
                       .y = ruler.y + ruler.height - (ruler.height / 4), .color = orange);
        }
        before = x;
    }
    const int end = placed(&(SkeletonviewCtx){.shown = shown, .laid = args->laid, .place = highest});
    if ((first < last) && (end >= ruler.x) && (end < (ruler.x + ruler.width)))
    {
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (Rect){end, ruler.y, 1, ruler.height},
                   .color = orange);
    }
}

// the frame on show of the pane: its line, and its number on the ground of the pane
static void timeline_position_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const Rect ruler = args->laid->ruler;
    const int x =
        EMBED_CALL(skeletonview_sheet_place_x, SkeletonviewCtx, .laid = args->laid, .place = args->shown->moment);
    if ((x < ruler.x) || (x >= (ruler.x + ruler.width)))
    {
        return;
    }
    char number[TIMELINE_BYTES];
    VerbaLinea line = mmgr_line_over(number, EMBED_SIZEOF(number));
    r2d_skeleton_frames_put(&line, args->shown->at, args->shown->part);
    (void)mmgr_line_finish(&line);
    // the width of a word has a pad at each side
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int width = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = number) - (2 * pad);
    const int most = ruler.x + ruler.width - width;
    const Rect name = {(x + 2 < most) ? (x + 2) : most, ruler.y, width, ruler.height / 2};
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = name, .color = palette->well);
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = name, .x = name.x, .text = number,
               .length = line.at, .color = palette->signal);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (Rect){x, ruler.y, 1, ruler.height},
               .color = palette->signal);
}

void skeletonview_ruled_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const Rect *const parts = args->laid->panes[args->at];
    const int slides = (shown->timeline.pane == args->at) && (shown->timeline.hold == R2D_SKELETON_TIMELINE_SLIDES);
    const int lit[R2D_SKELETONVIEW_CONTROLS] = {0, 0, shown->playing < 0, shown->playing > 0, 0, 0, shown->loop};
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_CONTROLS; at += 1u)
    {
        // a lit control is 1 or 0
        EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work,
                   .rect = parts[R2D_SKELETONVIEW_TIMELINE_CONTROL + at], .text = r2d_skeletonview_icons[at],
                   .lit = (unsigned long long)(lit[at] != 0));
    }
    const SkeletonviewSlider slider = {.rect = parts[R2D_SKELETONVIEW_TIMELINE_SLIDER],
                                       .text = s_timeline_zoom,
                                       .length = EMBED_SIZEOF(s_timeline_zoom) - 1u,
                                       .share = shown->timeline.share,
                                       .held = slides};
    skeletonview_slider_draw(work, &slider);
    EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work, .rect = parts[R2D_SKELETONVIEW_TIMELINE_KEYS],
               .text = "maximize", .lit = 0ULL);
    const Rect ruler = parts[R2D_SKELETONVIEW_TIMELINE_RULER];
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = ruler, .color = work->palette->well);
    if ((ruler.width <= 0) || (shown->mode != R2D_SKELETON_EDITOR_ANIMATE) || (shown->frames == 0u))
    {
        return;
    }
    SkeletonviewLaid port = {0};
    EMBED_CALL(skeletonview_ruled_port, SkeletonviewCtx, .shown = shown, .laid = args->laid, .laid_out = &port,
               .at = args->at);
    port.ruler.height = args->pixels;
    EMBED_CALL(skeletonview_sheet_ruler_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = &port);
    EMBED_CALL(timeline_position_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = &port);
}

void skeletonview_timeline_draw(const SkeletonviewCtx *args)
{
    EMBED_CALL(skeletonview_ruled_draw, SkeletonviewCtx, .work = args->work, .shown = args->shown, .laid = args->laid,
               .at = R2D_SKELETON_PANE_TIMELINE,
               .pixels = args->laid->panes[R2D_SKELETON_PANE_TIMELINE][R2D_SKELETONVIEW_TIMELINE_RULER].height);
}
