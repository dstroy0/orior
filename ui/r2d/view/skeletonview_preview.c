// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_preview.c: the floating Preview of the skeleton view, as the Preview view of Spine shows a skeleton. The
// pane floats over the view, as the Preferences do. Its title and a close mark stand in its top row, and the frame of
// the tracks plays under them. The list of animations stands at the bottom left. The track controls stand at the
// bottom right: the track buttons, then Speed, Mix and Alpha, then Repeat, Hold Previous and Additive.
//
// A press on a track button makes it the active track. Another row of track buttons shows once the last track on show
// has an animation, up to 15 tracks. A press on an animation sets it on the active track, or empties the track where it
// plays that animation. A right press on a track button empties the track. A right press on an animation puts the
// cursor on its statement, which selects it in the tree. A drag on a slider moves its value with the pointer
#include "skeletonview_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/window/image.h"

_Static_assert(R2D_SKELETONVIEW_PREVIEW_TRACK_COUNT == REDDO2D_TRACKS,
               "skeletonview_preview.c: the track buttons of the Preview are the tracks of the state");

// the width of the pane, and the height of its frame, in pixels at the scale 1
#define PREVIEW_WIDTH 480
#define PREVIEW_FRAME_HEIGHT 240
// the track buttons in one row
#define PREVIEW_TRACKS_ACROSS 5u

static const char s_preview_title[] = "Preview";
// the words of the sliders and the switches, as Spine names them, in the order of R2D_SKELETON_PREVIEW_*
static const char *const s_preview_sliders[R2D_SKELETON_PREVIEW_SLIDERS] = {"Speed", "Mix", "Alpha"};
static const char *const s_preview_switches[R2D_SKELETON_PREVIEW_SWITCHES] = {"Repeat", "Hold Previous", "Additive"};
static const char *const s_preview_tracks[R2D_SKELETONVIEW_PREVIEW_TRACK_COUNT] = {
    "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14"};
// the most of each slider
static const float s_preview_most[R2D_SKELETON_PREVIEW_SLIDERS] = {R2D_SKELETON_PREVIEW_SPEED_MOST,
                                                                   R2D_SKELETON_PREVIEW_MIX_MOST, 1.0f};

// The track buttons on show: each track up to the last with an animation, and one more, in whole rows
static unsigned int preview_tracks_shown(const R2dSkeletonPreviewShown *preview)
{
    unsigned int last = 0u;
    for (unsigned int at = 0u; at < REDDO2D_TRACKS; at += 1u)
    {
        last = (preview->animations[at] != REDDO2D_NONE) ? (at + 1u) : last;
    }
    const unsigned int shown = (last < REDDO2D_TRACKS) ? (last + 1u) : REDDO2D_TRACKS;
    const unsigned int whole = ((shown + PREVIEW_TRACKS_ACROSS - 1u) / PREVIEW_TRACKS_ACROSS) * PREVIEW_TRACKS_ACROSS;
    return (whole < REDDO2D_TRACKS) ? whole : REDDO2D_TRACKS;
}

void skeletonview_preview_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const R2dSkeletonPreviewShown *const preview = &args->shown->preview;
    Rect *const parts = laid->preview_parts;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_PREVIEW_PARTS; at += 1u)
    {
        parts[at] = (Rect){0, 0, 0, 0};
    }
    if (!preview->open)
    {
        return;
    }
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int high = bar - (2 * gap);
    const Rect view = work->rect;
    const int wide = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = PREVIEW_WIDTH);
    const int width = (wide < view.width) ? wide : view.width;
    const int framed = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = PREVIEW_FRAME_HEIGHT);
    const unsigned int tracks = preview_tracks_shown(preview);
    // the rows of the track buttons are 3 at most
    const int track_rows = (int)(tracks / PREVIEW_TRACKS_ACROSS);
    const int inner = width - (2 * pad);
    const int column = (inner - gap) / 2;
    // Each switch takes the width of its word, and a switch that passes the column goes to the next row. Track 0 shows
    // no Hold Previous or Additive
    const int upper = preview->track != 0u;
    int switch_x[R2D_SKELETON_PREVIEW_SWITCHES];
    int switch_row[R2D_SKELETON_PREVIEW_SWITCHES];
    int switch_width[R2D_SKELETON_PREVIEW_SWITCHES];
    int edge = 0;
    int switch_rows = 1;
    for (unsigned int at = 0u; at < R2D_SKELETON_PREVIEW_SWITCHES; at += 1u)
    {
        const int shows = (at == R2D_SKELETON_PREVIEW_REPEAT) || upper;
        const int word =
            EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_preview_switches[at]);
        const int across = shows ? ((word < column) ? word : column) : 0;
        const int wraps = (edge != 0) && ((edge + gap + across) > column);
        switch_rows += wraps;
        edge = wraps ? 0 : edge;
        const int start = (edge != 0) ? (edge + gap) : 0;
        switch_x[at] = start;
        switch_row[at] = switch_rows - 1;
        switch_width[at] = across;
        edge = shows ? (start + across) : edge;
    }
    const int control_rows = track_rows + (int)R2D_SKELETON_PREVIEW_SLIDERS + switch_rows;
    const int list_rows = (int)R2D_SKELETONVIEW_PREVIEW_ROWS;
    const int rows = (control_rows > list_rows) ? control_rows : list_rows;
    const int height = (2 * pad) + high + gap + framed + gap + (rows * high);
    // a place of the pane is a few thousand pixels, far inside a float and an int
    const int wanted_x = preview->placed ? (view.x + (int)preview->place[0]) : (laid->viewport.x + pad);
    const int wanted_y = preview->placed ? (view.y + (int)preview->place[1]) : (laid->viewport.y + bar);
    const int right = view.x + view.width - width;
    const int foot = view.y + view.height - height;
    const int x = (wanted_x > right) ? right : ((wanted_x < view.x) ? view.x : wanted_x);
    const int y = (wanted_y > foot) ? foot : ((wanted_y < view.y) ? view.y : wanted_y);
    parts[0] = (Rect){x, y, width, height};
    parts[1] = (Rect){x + pad, y + pad, inner - high, high};
    parts[2] = (Rect){x + width - pad - high, y + pad, high, high};
    parts[R2D_SKELETONVIEW_PREVIEW_FRAME] = (Rect){x + pad, y + pad + high + gap, inner, framed};
    const int lower = y + pad + high + gap + framed + gap;
    const int controls = x + pad + column + gap;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_PREVIEW_ROWS; at += 1u)
    {
        // a row of the list is one of a few, far inside an int
        parts[R2D_SKELETONVIEW_PREVIEW_LIST + at] = (Rect){x + pad, lower + ((int)at * high), column, high};
    }
    const int button = (column - ((int)(PREVIEW_TRACKS_ACROSS - 1u) * gap)) / (int)PREVIEW_TRACKS_ACROSS;
    for (unsigned int at = 0u; at < tracks; at += 1u)
    {
        // a track is one of 15, far inside an int
        const int across = (int)(at % PREVIEW_TRACKS_ACROSS);
        const int down = (int)(at / PREVIEW_TRACKS_ACROSS);
        parts[R2D_SKELETONVIEW_PREVIEW_TRACKS + at] =
            (Rect){controls + (across * (button + gap)), lower + (down * high), button, high};
    }
    const int sliders = lower + (track_rows * high);
    for (unsigned int at = 0u; at < R2D_SKELETON_PREVIEW_SLIDERS; at += 1u)
    {
        const int shows = (at != R2D_SKELETON_PREVIEW_ALPHA) || upper;
        // a slider is one of 3, far inside an int
        parts[R2D_SKELETONVIEW_PREVIEW_SLIDERS + at] =
            shows ? (Rect){controls, sliders + ((int)at * high), column, high} : (Rect){0, 0, 0, 0};
    }
    const int switches = sliders + ((int)R2D_SKELETON_PREVIEW_SLIDERS * high);
    for (unsigned int at = 0u; at < R2D_SKELETON_PREVIEW_SWITCHES; at += 1u)
    {
        parts[R2D_SKELETONVIEW_PREVIEW_SWITCHES + at] =
            (switch_width[at] > 0)
                ? (Rect){controls + switch_x[at], switches + (switch_row[at] * high), switch_width[at], high}
                : (Rect){0, 0, 0, 0};
    }
}

int skeletonview_preview_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Rect *const parts = args->laid->preview_parts;
    // a part of the pane stands over its ground, and so the search goes from the last part to the ground
    for (unsigned int at = R2D_SKELETONVIEW_PREVIEW_PARTS; at > 0u; at -= 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = parts[at - 1u], .x = work->x, .y = work->y))
        {
            *work->index_out = R2D_SKELETONVIEW_PREVIEW + at - 1u;
            return 1;
        }
    }
    return 0;
}

// The width of the knob of a slider whose row is `pixels` high
static int preview_knob(int pixels)
{
    return (pixels / 3) + 1;
}

// The place of the slider `at` under the pointer, from 0 to the most of the slider. The knob stays inside the line.
// Thus the place starts a half knob in from the left end, and stops a half knob in from the right end
static float preview_slider_place(const SkeletonviewCtx *args)
{
    const Rect rect = args->laid->preview_parts[R2D_SKELETONVIEW_PREVIEW_SLIDERS + args->at];
    const int knob = preview_knob(rect.height);
    const int start = rect.x + (rect.width / 2) + (knob / 2);
    const int across = rect.width - (rect.width / 2) - knob;
    // a place in the view is a few thousand pixels, far inside a float
    const float share = (float)(args->work->x - start) / (float)((across > 0) ? across : 1);
    return arith_clamp_f32(share, 0.0f, 1.0f) * s_preview_most[args->at];
}

unsigned int skeletonview_preview_press(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const unsigned int index = work->index;
    const R2dSkeletonPreviewShown *const preview = &args->shown->preview;
    if ((index < R2D_SKELETONVIEW_PREVIEW) || (index >= R2D_SKELETONVIEW_PREVIEW + R2D_SKELETONVIEW_PREVIEW_PARTS))
    {
        return WORK_PASSED;
    }
    const unsigned int part = index - R2D_SKELETONVIEW_PREVIEW;
    const Rect pane = args->laid->preview_parts[0];
    if (part == 1u)
    {
        // the grip is the place of the press in the pane, a few hundred pixels at most
        EMBED_CALL(r2d_skeleton_preview.held, R2dSkeletonEditorCfg, .x = (float)(work->x - pane.x),
                   .y = (float)(work->y - pane.y));
    }
    else if (part == 2u)
    {
        EMBED_CALL(r2d_skeleton_preview.turned, R2dSkeletonEditorCfg, .key = NULL);
    }
    else if (part >= R2D_SKELETONVIEW_PREVIEW_LIST)
    {
        (void)EMBED_CALL(r2d_skeleton_preview.animated, R2dSkeletonEditorCfg,
                         .at = preview->first + part - R2D_SKELETONVIEW_PREVIEW_LIST);
    }
    else if (part >= R2D_SKELETONVIEW_PREVIEW_SWITCHES)
    {
        EMBED_CALL(r2d_skeleton_preview.switched, R2dSkeletonEditorCfg, .at = part - R2D_SKELETONVIEW_PREVIEW_SWITCHES);
    }
    else if (part >= R2D_SKELETONVIEW_PREVIEW_SLIDERS)
    {
        const unsigned int slider = part - R2D_SKELETONVIEW_PREVIEW_SLIDERS;
        (void)EMBED_CALL(r2d_skeleton_preview.valued, R2dSkeletonEditorCfg, .at = slider,
                         .place =
                             preview_slider_place(&(SkeletonviewCtx){.work = work, .laid = args->laid, .at = slider}));
    }
    else if (part >= R2D_SKELETONVIEW_PREVIEW_TRACKS)
    {
        EMBED_CALL(r2d_skeleton_preview.tracked, R2dSkeletonEditorCfg, .at = part - R2D_SKELETONVIEW_PREVIEW_TRACKS);
    }
    return WORK_TAKEN;
}

unsigned int skeletonview_preview_right_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    const R2dSkeletonPreviewShown *const preview = &args->shown->preview;
    const unsigned int part = index - R2D_SKELETONVIEW_PREVIEW;
    if ((index < R2D_SKELETONVIEW_PREVIEW) || (part >= R2D_SKELETONVIEW_PREVIEW_PARTS))
    {
        return WORK_PASSED;
    }
    const unsigned int listed = preview->first + part - R2D_SKELETONVIEW_PREVIEW_LIST;
    if ((part >= R2D_SKELETONVIEW_PREVIEW_LIST) && (listed < preview->list_count))
    {
        EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = args->shown->key,
                   .line = (unsigned long long)preview->list[listed].line);
        return WORK_CURSOR;
    }
    if ((part >= R2D_SKELETONVIEW_PREVIEW_TRACKS) && (part < R2D_SKELETONVIEW_PREVIEW_SLIDERS))
    {
        (void)EMBED_CALL(r2d_skeleton_preview.cleared, R2dSkeletonEditorCfg,
                         .at = part - R2D_SKELETONVIEW_PREVIEW_TRACKS);
    }
    return WORK_TAKEN;
}

int skeletonview_preview_wheel(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Rect *const parts = args->laid->preview_parts;
    const Rect first = parts[R2D_SKELETONVIEW_PREVIEW_LIST];
    const Rect list = {first.x, first.y, first.width, first.height * (int)R2D_SKELETONVIEW_PREVIEW_ROWS};
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = list, .x = work->x, .y = work->y))
    {
        return 0;
    }
    EMBED_CALL(r2d_skeleton_preview.scrolled, R2dSkeletonEditorCfg, .rows = work->rows);
    return 1;
}

int skeletonview_preview_dragged(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonPreviewShown *const preview = &args->shown->preview;
    if (preview->held)
    {
        // a place in the view is a few thousand pixels, far inside a float
        return EMBED_CALL(r2d_skeleton_preview.placed, R2dSkeletonEditorCfg,
                          .x = (float)(work->x - work->rect.x) - preview->grip[0],
                          .y = (float)(work->y - work->rect.y) - preview->grip[1]);
    }
    if ((preview->slider == 0u) || (preview->slider > R2D_SKELETON_PREVIEW_SLIDERS))
    {
        return 0;
    }
    const unsigned int slider = preview->slider - 1u;
    return EMBED_CALL(r2d_skeleton_preview.valued, R2dSkeletonEditorCfg, .at = slider,
                      .place =
                          preview_slider_place(&(SkeletonviewCtx){.work = work, .laid = args->laid, .at = slider}));
}

// The frame of the tracks in the frame of the pane, at the largest whole zoom that fits, or less where none fits
static void preview_frame_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonPreviewShown *const preview = &args->shown->preview;
    const Rect area = args->laid->preview_parts[R2D_SKELETONVIEW_PREVIEW_FRAME];
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = area, .color = work->palette->well);
    if (!preview->ready || !(preview->size[0] > 0.0f) || !(preview->size[1] > 0.0f))
    {
        return;
    }
    // the sides of the frame and of the skeleton are a few thousand pixels, far inside a float
    const float fits = arith_min_f32((float)area.width / preview->size[0], (float)area.height / preview->size[1]);
    const float units = (fits >= 1.0f) ? arith_floor_f32(fits) : fits;
    const int box_x = area.x + ((area.width - (int)(preview->size[0] * units)) / 2);
    const int box_y = area.y + ((area.height - (int)(preview->size[1] * units)) / 2);
    const R2dSheetFrame *const frame = &preview->frame;
    const float top = preview->size[1] - (float)frame->offset_y - (float)frame->height;
    const Rect place = {box_x + (int)arith_round_f32((float)frame->offset_x * units),
                        box_y + (int)arith_round_f32(top * units), (int)arith_round_f32((float)frame->width * units),
                        (int)arith_round_f32((float)frame->height * units)};
    EMBED_CALL(window_image.draw, WindowImageCfg, .raster = work->raster, .place = place, .clip = area,
               .source = (WindowImage){frame->page, frame->x, frame->y, frame->width, frame->height},
               .row = r2d_skeleton_editor_row);
}

// The slider `at` of the active track: its word and its value at the left half, then its line with its knob at the
// right half. The knob is lit while a drag holds it
static void preview_slider_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const R2dSkeletonPreviewShown *const preview = &args->shown->preview;
    const Rect rect = args->laid->preview_parts[R2D_SKELETONVIEW_PREVIEW_SLIDERS + args->at];
    if (rect.width <= 0)
    {
        return;
    }
    const float value = preview->sliders[preview->track][args->at];
    char text[32];
    VerbaLinea line = {text, sizeof(text), 0u, NULL, NULL, 0u};
    mmgr_line_put(&line, s_preview_sliders[args->at]);
    mmgr_line_put(&line, " ");
    // a value of a slider is from 0 to 2, and its hundredths are far inside an unsigned int
    const unsigned int hundredths = (unsigned int)arith_round_f32(value * 100.0f);
    mmgr_line_decimal(&line, hundredths / 100u, 1u);
    mmgr_line_put(&line, ".");
    mmgr_line_decimal(&line, hundredths % 100u, 2u);
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = rect, .x = rect.x, .text = text,
               .length = line.at, .color = palette->text);
    const Rect track = {rect.x + (rect.width / 2), rect.y, rect.width - (rect.width / 2), rect.height};
    const int middle = track.y + (track.height / 2);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (Rect){track.x, middle, track.width, 1},
               .color = palette->line);
    const int knob = preview_knob(track.height);
    // the share of the value is from 0 to 1, and the knob is inside the track
    const int center = track.x + (knob / 2) + (int)((value / s_preview_most[args->at]) * (float)(track.width - knob));
    const int held = preview->slider == (args->at + 1u);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (Rect){center - (knob / 2), track.y + (track.height / 4), knob, track.height / 2},
               .color = held ? palette->text : palette->text_2);
}

void skeletonview_preview_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const Rect *const parts = args->laid->preview_parts;
    const R2dSkeletonPreviewShown *const preview = &args->shown->preview;
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = parts[0]))
    {
        return;
    }
    EMBED_CALL(skeletonview_panel_draw, SkeletonviewCtx, .work = work, .rect = parts[0]);
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = parts[1], .x = parts[1].x,
               .text = s_preview_title, .length = sizeof(s_preview_title) - 1u, .color = palette->text);
    EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work, .rect = parts[2], .text = "close",
               .lit = 0ULL);
    preview_frame_draw(args);
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_PREVIEW_ROWS; at += 1u)
    {
        const unsigned int listed = preview->first + at;
        if (listed < preview->list_count)
        {
            // a pick is 1 or 0
            EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work,
                       .rect = parts[R2D_SKELETONVIEW_PREVIEW_LIST + at], .text = preview->list[listed].name,
                       .lit = (unsigned long long)(preview->animations[preview->track] == listed));
        }
    }
    for (unsigned int at = 0u; at < REDDO2D_TRACKS; at += 1u)
    {
        if (parts[R2D_SKELETONVIEW_PREVIEW_TRACKS + at].width > 0)
        {
            // a pick is 1 or 0
            EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work,
                       .rect = parts[R2D_SKELETONVIEW_PREVIEW_TRACKS + at], .text = s_preview_tracks[at],
                       .lit = (unsigned long long)(preview->track == at));
        }
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_PREVIEW_SLIDERS; at += 1u)
    {
        preview_slider_draw(&(SkeletonviewCtx){.work = work, .shown = args->shown, .laid = args->laid, .at = at});
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_PREVIEW_SWITCHES; at += 1u)
    {
        if (parts[R2D_SKELETONVIEW_PREVIEW_SWITCHES + at].width > 0)
        {
            // a switch is 1 or 0
            EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work,
                       .rect = parts[R2D_SKELETONVIEW_PREVIEW_SWITCHES + at], .text = s_preview_switches[at],
                       .lit = (unsigned long long)((preview->switches[preview->track] >> at) & 1u));
        }
    }
}
