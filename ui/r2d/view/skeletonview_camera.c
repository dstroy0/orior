// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_camera.c: the zoom and the pan of the viewport, as in Spine. The wheel zooms round the pointer, and a
// drag with the right button pans. The slider at the foot of the viewport, on its left, zooms round the middle. The
// button above the slider turns the rulers on and off (skeletonview_rulers.c). Of the two buttons under it, one puts
// the zoom at 100%, and the other fits the skeleton in the viewport.
//
// While J is down, a drag with the left button pans, and while U is down it zooms. A drag with the right button and
// Ctrl zooms too. Up zooms in and down zooms out, and the place of the press stays where it is.
//
// The Outline pane has a camera of its own (skeletonview_outline.c), and so has the preview of the Export pane
// (skeletonview_export_preview.c). Their calls give a layout with the frame of the pane as the viewport, and the camera
// of the pane as `at`.
//
// The hold of a press is one static record, as that of the camera of the Scene is (gameview_camera.c). A press of the
// right button that ends with no pan is a click, and the view then picks the tool before
#include "skeletonview_internal.h"

#include "../../../includes/base/arith/arith.h"

// the zooms of the wheel and the slider, the pixels of one unit of the pose
static const float s_zooms[] = {0.125f, 1.0f / 6.0f, 0.25f, 1.0f / 3.0f, 0.5f,  1.0f,  2.0f,  3.0f,  4.0f,  5.0f,
                                6.0f,   8.0f,        10.0f, 12.0f,       16.0f, 20.0f, 24.0f, 32.0f, 48.0f, 64.0f};
#define CAMERA_ZOOMS ((unsigned int)(EMBED_SIZEOF(s_zooms) / EMBED_SIZEOF(s_zooms[0])))

// The zoom `at` of the wheel and the slider. A larger Bone scale is for a larger skeleton, and each zoom shows more of
// it
static float camera_zoom(unsigned int at)
{
    return s_zooms[at] / skeletonview_bone_scale();
}

// the largest zoom that a frame of the selection takes
#define CAMERA_FRAMED 16.0f
// the share of a zoom that is no change of it
#define CAMERA_SMALL 0.001f

// the pixels that a press of the right button moves before it pans, and the length of the slider, at the scale 100
#define CAMERA_STILL 3
#define CAMERA_SLIDER 96
// the pixels of a drag up that double the zoom, at the scale 100
#define CAMERA_DOUBLES 100

// what a press does until its release
#define CAMERA_FREE 0
#define CAMERA_CLICKS 1
#define CAMERA_PANS 2
#define CAMERA_SLIDES 3
#define CAMERA_ZOOMING 4

// The hold: what the press does, and the camera that it moves. Then the place of the press, and the place at the middle
// of the viewport then and its zoom. Then come 1 while J is down and 1 while U is down. Last come the place of the
// pointer, and whether it is on the viewport
typedef struct
{
    int does;
    unsigned int at;
    int pressed_x;
    int pressed_y;
    float x;
    float y;
    float units;
    int pan_key;
    int zoom_key;
    SkeletonviewPointer pointer;
} SkeletonviewCamera;

static SkeletonviewCamera s_hold;

// a place in pixels, the middle of the viewport of `laid`
typedef struct
{
    int x;
    int y;
} CameraMiddle;

static CameraMiddle camera_middle(const SkeletonviewLaid *laid)
{
    const Rect room = laid->viewport;
    return (CameraMiddle){room.x + (room.width / 2), room.y + (room.height / 2)};
}

void skeletonview_camera_boxed(const SkeletonviewCtx *args)
{
    SkeletonviewLaid *const laid = args->laid_out;
    const R2dSheetHead *const head = args->shown->head;
    const int own = args->at == R2D_SKELETON_CAMERA_VIEWPORT;
    const int exports = args->at == R2D_SKELETON_CAMERA_EXPORT;
    const R2dSkeletonExportPreviewShown *const preview = &args->shown->exporter.preview;
    const R2dSkeletonCamera exported = {.zoom = preview->camera[0], .x = preview->camera[1], .y = preview->camera[2]};
    const R2dSkeletonCamera *const posed = own ? &args->shown->camera : &args->shown->outline.camera;
    const R2dSkeletonCamera *const camera = exports ? &exported : posed;
    const unsigned int sides[2] = {exports ? preview->frame.width : head->width,
                                   exports ? preview->frame.height : head->height};
    const int baked = (head->puts != 0ULL) && (head->refusal_length == 0u) && args->shown->framed;
    laid->box = (Rect){0, 0, 0, 0};
    laid->units = 1.0f;
    if (!(exports ? (preview->ready != 0u) : baked) || (sides[0] == 0u) || (sides[1] == 0u))
    {
        return;
    }
    const Rect room = laid->viewport;
    // the frame of an export has room round it for the marks at its corners
    const int edge =
        exports
            ? (4 * EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_PAD))
            : 0;
    const int most =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_ZOOM);
    // a frame is inside a page, a few thousand pixels a side, and a zoom of it is far inside a float
    const float across = (float)(room.width - edge) / (float)sides[0];
    const float down = (float)(room.height - edge) / (float)sides[1];
    const float fits = arith_min_f32(across, down);
    const float whole = arith_floor_f32(fits);
    const float fitted = (fits >= 1.0f) ? arith_min_f32(whole, (float)most) : fits;
    const int placed = camera->zoom > 0.0f;
    laid->units = placed ? camera->zoom : fitted;
    // the greatest zoom of the largest frame is far inside an int
    const int width = (int)((float)sides[0] * laid->units);
    const int height = (int)((float)sides[1] * laid->units);
    const CameraMiddle middle = camera_middle(laid);
    // the middle is a few frames from the frame at most, and its pixels are far inside an int
    const int x =
        placed ? (middle.x - (int)arith_round_f32(camera->x * laid->units)) : (room.x + ((room.width - width) / 2));
    const int y =
        placed ? (middle.y - (int)arith_round_f32(camera->y * laid->units)) : (room.y + ((room.height - height) / 2));
    laid->box = (Rect){x, y, width, height};
}

void skeletonview_camera_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int length = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = CAMERA_SLIDER);
    const int side = bar - (2 * gap);
    const int width = side + (2 * gap);
    const int least = side + length + (3 * gap);
    const Rect view = laid->viewport;
    const Rect options = laid->options[R2D_SKELETONVIEW_OPTION_GROUND];
    // a viewport with no room beside the viewport options, or under the words of the mode switch, shows no slider
    const int fits = (options.width > 0) && (view.width >= (width + options.width + (3 * pad))) &&
                     (view.height >= (least + bar + (3 * pad)));
    // the two buttons show where the viewport has the room for them too
    const int tall = least + (2 * (side + gap));
    const int buttons = fits && (view.height >= (tall + bar + (3 * pad)));
    const int height = buttons ? tall : least;
    const int x = view.x + pad;
    const int y = view.y + view.height - height - pad;
    const Rect none = {0, 0, 0, 0};
    laid->camera[R2D_SKELETONVIEW_CAMERA_GROUND] = fits ? (Rect){x, y, width, height} : none;
    laid->camera[R2D_SKELETONVIEW_CAMERA_RULER] = fits ? (Rect){x + gap, y + gap, side, side} : none;
    laid->camera[R2D_SKELETONVIEW_CAMERA_SLIDER] = fits ? (Rect){x + gap, y + side + (2 * gap), side, length} : none;
    const int foot = y + least;
    laid->camera[R2D_SKELETONVIEW_CAMERA_ACTUAL] = buttons ? (Rect){x + gap, foot, side, side} : none;
    laid->camera[R2D_SKELETONVIEW_CAMERA_FIT] = buttons ? (Rect){x + gap, foot + side + gap, side, side} : none;
}

int skeletonview_camera_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_CAMERA_PARTS; at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->laid->camera[at], .x = work->x,
                       .y = work->y))
        {
            *work->index_out = R2D_SKELETONVIEW_CAMERA + at;
            return 1;
        }
    }
    return 0;
}

// the zoom `zoom` of the camera `at` with the place under the pixel `x`, `y` kept where it is
static void camera_zoomed(const SkeletonviewLaid *laid, unsigned int at, float zoom, int x, int y)
{
    const CameraMiddle middle = camera_middle(laid);
    // a place in the view is a few thousand pixels, far inside a float
    const float place_x = (float)(x - laid->box.x) / laid->units;
    const float place_y = (float)(y - laid->box.y) / laid->units;
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .at = at, .zoom = zoom,
               .x = place_x - ((float)(x - middle.x) / zoom), .y = place_y - ((float)(y - middle.y) / zoom));
}

float skeletonview_camera_share(float units)
{
    float place = 0.0f;
    for (unsigned int at = 1u; at < CAMERA_ZOOMS; at += 1u)
    {
        const float span = camera_zoom(at) - camera_zoom(at - 1u);
        place += arith_clamp_f32((units - camera_zoom(at - 1u)) / span, 0.0f, 1.0f);
    }
    return place / (float)(CAMERA_ZOOMS - 1u);
}

// the pixels of the knob of the slider `rect` along it
static int camera_knob(Rect rect)
{
    return (rect.width / 3) + 1;
}

// the zoom of the camera `camera` at the share `share` of its slider, round the middle of the viewport
static void camera_shared(const SkeletonviewLaid *laid, unsigned int camera, float share)
{
    // the share is from 0 to 1, and its place is inside the table
    const unsigned int at = (unsigned int)arith_round_f32(share * (float)(CAMERA_ZOOMS - 1u));
    const CameraMiddle middle = camera_middle(laid);
    camera_zoomed(laid, camera, camera_zoom(at), middle.x, middle.y);
}

// the zoom of the slider of the viewport at the pixel `y`
static void camera_slid(const SkeletonviewLaid *laid, int y)
{
    const Rect rect = laid->camera[R2D_SKELETONVIEW_CAMERA_SLIDER];
    const int knob = camera_knob(rect);
    const int along = rect.height - knob;
    // the length of the slider is a few hundred pixels
    const float down = (float)(y - rect.y - (knob / 2)) / (float)((along > 0) ? along : 1);
    camera_shared(laid, R2D_SKELETON_CAMERA_VIEWPORT, 1.0f - arith_clamp_f32(down, 0.0f, 1.0f));
}

void skeletonview_camera_slid(const SkeletonviewCtx *args)
{
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->laid->box))
    {
        return;
    }
    s_hold.does = CAMERA_SLIDES;
    s_hold.at = args->at;
    camera_shared(args->laid, args->at, skeletonview_slider_share(args->rect, args->work->x));
}

int skeletonview_camera_slides(unsigned int at)
{
    return (s_hold.does == CAMERA_SLIDES) && (s_hold.at == at);
}

void skeletonview_camera_buttoned(const SkeletonviewCtx *args)
{
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->laid->box))
    {
        return;
    }
    if (!args->start)
    {
        EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .at = args->at, .zoom = 0.0f);
        return;
    }
    const CameraMiddle middle = camera_middle(args->laid);
    camera_zoomed(args->laid, args->at, 1.0f, middle.x, middle.y);
}

unsigned int skeletonview_camera_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    if ((index < R2D_SKELETONVIEW_CAMERA) || (index >= (R2D_SKELETONVIEW_CAMERA + R2D_SKELETONVIEW_CAMERA_PARTS)))
    {
        return WORK_PASSED;
    }
    const unsigned int part = index - R2D_SKELETONVIEW_CAMERA;
    if (part == R2D_SKELETONVIEW_CAMERA_RULER)
    {
        EMBED_CALL(r2d_skeleton_camera.ruled, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    }
    const int framed = !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->laid->box);
    if ((part == R2D_SKELETONVIEW_CAMERA_SLIDER) && framed)
    {
        s_hold.does = CAMERA_SLIDES;
        s_hold.at = R2D_SKELETON_CAMERA_VIEWPORT;
        camera_slid(args->laid, args->work->y);
    }
    if ((part == R2D_SKELETONVIEW_CAMERA_ACTUAL) || (part == R2D_SKELETONVIEW_CAMERA_FIT))
    {
        EMBED_CALL(skeletonview_camera_buttoned, SkeletonviewCtx, .laid = args->laid,
                   .start = part == R2D_SKELETONVIEW_CAMERA_ACTUAL);
    }
    return WORK_TAKEN;
}

int skeletonview_camera_wheel(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid->box) ||
        !EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid->viewport, .x = work->x, .y = work->y))
    {
        return 0;
    }
    // the first zoom above the one on now, and the last one below it. The wheel up turns a count of rows below 0
    float above = laid->units;
    float below = laid->units;
    for (unsigned int at = 0u; at < CAMERA_ZOOMS; at += 1u)
    {
        const float upper = camera_zoom(CAMERA_ZOOMS - 1u - at);
        const float lower = camera_zoom(at);
        above = (upper > (laid->units * (1.0f + CAMERA_SMALL))) ? upper : above;
        below = (lower < (laid->units * (1.0f - CAMERA_SMALL))) ? lower : below;
    }
    const float zoom = (work->rows < 0) ? above : below;
    if ((work->rows != 0) && (zoom != laid->units))
    {
        // with Zoom to mouse off, the middle of the view stays where it is
        const int mouse = EMBED_CALL(r2d_skeleton_sheet.setting, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_ZOOM);
        const CameraMiddle middle = camera_middle(laid);
        camera_zoomed(laid, args->at, zoom, mouse ? work->x : middle.x, mouse ? work->y : middle.y);
    }
    return 1;
}

int r2d_skeletonview_camera_given(const Input *input)
{
    if (input->type == INPUT_BLUR)
    {
        s_hold.pan_key = 0;
        s_hold.zoom_key = 0;
        const int hovered = EMBED_CALL(r2d_skeleton_bone.hovers, R2dSkeletonEditorCfg, .on = 0);
        return EMBED_CALL(r2d_skeleton_weights.flipped, R2dSkeletonEditorCfg, .flips = 0) || hovered;
    }
    const int down = input->type == INPUT_KEY_PRESSED;
    if (!down && (input->type != INPUT_KEY_RELEASED))
    {
        return 0;
    }
    // a person gives Attachment Hover its keys, and the release of any key ends it
    const int hovered = !down && EMBED_CALL(r2d_skeleton_bone.hovers, R2dSkeletonEditorCfg, .on = 0);
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = input->name, .other = "Alt", .cap = 16ULL))
    {
        return EMBED_CALL(r2d_skeleton_weights.flipped, R2dSkeletonEditorCfg, .flips = down) || hovered;
    }
    // a key with a modifier is a shortcut, and its release ends the hold as each release does
    const int holds = down && ((input->mods & (MOD_CONTROL | MOD_ALT | MOD_SHIFT)) == 0u);
    const int pans = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = input->name, .other = "J", .cap = 16ULL);
    const int zooms = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = input->name, .other = "U", .cap = 16ULL);
    s_hold.pan_key = pans ? holds : s_hold.pan_key;
    s_hold.zoom_key = zooms ? holds : s_hold.zoom_key;
    return hovered;
}

// the hold of the press of `work` begun for the camera `at`, and what it does, `does`
static void camera_held(const SkeletonviewCtx *args, int does)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    const CameraMiddle middle = camera_middle(laid);
    // a new press ends the momentum of the pan before
    EMBED_CALL(r2d_skeleton_camera.released, R2dSkeletonEditorCfg, .now_ms = 0ULL);
    s_hold.does = does;
    s_hold.at = args->at;
    s_hold.pressed_x = work->x;
    s_hold.pressed_y = work->y;
    // a place in the view is a few thousand pixels, far inside a float
    s_hold.x = (float)(middle.x - laid->box.x) / laid->units;
    s_hold.y = (float)(middle.y - laid->box.y) / laid->units;
    s_hold.units = laid->units;
}

int skeletonview_camera_key_press(const SkeletonviewCtx *args)
{
    const int empty = EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->laid->box);
    if (empty || (!s_hold.pan_key && !s_hold.zoom_key))
    {
        return 0;
    }
    camera_held(args, s_hold.pan_key ? CAMERA_PANS : CAMERA_ZOOMING);
    return 1;
}

void skeletonview_camera_right_press(const SkeletonviewCtx *args)
{
    const int empty = EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->laid->box);
    if (empty && (args->at != R2D_SKELETON_CAMERA_VIEWPORT))
    {
        return;
    }
    const int zooms = !empty && ((args->work->mods & MOD_CONTROL) != 0u);
    camera_held(args, zooms ? CAMERA_ZOOMING : CAMERA_CLICKS);
}

void skeletonview_camera_middle_press(const SkeletonviewCtx *args)
{
    if (!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->laid->box))
    {
        camera_held(args, CAMERA_PANS);
    }
}

// The zoom of the hold with the pointer `down` pixels under the press. The place of the press stays where it is. With
// Zoom to mouse off, the middle of the view stays where it is
static void camera_drag_zoomed(const SkeletonviewCtx *args, float down)
{
    const float doubles =
        (float)EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = CAMERA_DOUBLES);
    const float asked = s_hold.units * arith_pow_f32(2.0f, -down / doubles);
    const float zoom = arith_clamp_f32(asked, camera_zoom(0u), camera_zoom(CAMERA_ZOOMS - 1u));
    const CameraMiddle middle = camera_middle(args->laid);
    // a place in the view is a few thousand pixels, far inside a float
    const float mouse =
        EMBED_CALL(r2d_skeleton_sheet.setting, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_ZOOM) ? 1.0f : 0.0f;
    const float across = (float)(s_hold.pressed_x - middle.x) * mouse;
    const float under = (float)(s_hold.pressed_y - middle.y) * mouse;
    const float shift = (1.0f / s_hold.units) - (1.0f / zoom);
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .at = args->at, .zoom = zoom,
               .x = s_hold.x + (across * shift), .y = s_hold.y + (under * shift));
}

int skeletonview_camera_moved(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    const int own = args->at == R2D_SKELETON_CAMERA_VIEWPORT;
    if (own)
    {
        // the rulers show the place of the pointer over the viewport alone
        s_hold.pointer =
            (SkeletonviewPointer){.x = work->x,
                                  .y = work->y,
                                  .inside = EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                                                       .rect = laid->viewport, .x = work->x, .y = work->y)};
    }
    if ((s_hold.does == CAMERA_FREE) || (s_hold.at != args->at))
    {
        return 0;
    }
    if ((s_hold.does == CAMERA_SLIDES) && own)
    {
        camera_slid(laid, work->y);
        return 1;
    }
    if (s_hold.does == CAMERA_SLIDES)
    {
        skeletonview_camera_slid(args);
        return 1;
    }
    // a move in the view is a few thousand pixels, far inside a float
    const float across = (float)(work->x - s_hold.pressed_x);
    const float down = (float)(work->y - s_hold.pressed_y);
    if (s_hold.does == CAMERA_ZOOMING)
    {
        camera_drag_zoomed(args, down);
        return 1;
    }
    const int still = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = CAMERA_STILL);
    const int pans =
        (arith_max_f32(arith_abs_f32(across), arith_abs_f32(down)) > (float)still) || (s_hold.does == CAMERA_PANS);
    if (pans && !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid->box))
    {
        s_hold.does = CAMERA_PANS;
        EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .at = args->at, .zoom = laid->units,
                   .x = s_hold.x - (across / laid->units), .y = s_hold.y - (down / laid->units),
                   .now_ms = clock_milliseconds());
    }
    return 1;
}

int skeletonview_camera_released(void)
{
    // a click on the frame of a pane picks no tool
    const int clicks = (s_hold.does == CAMERA_CLICKS) && (s_hold.at == R2D_SKELETON_CAMERA_VIEWPORT);
    if (s_hold.does == CAMERA_PANS)
    {
        EMBED_CALL(r2d_skeleton_camera.released, R2dSkeletonEditorCfg, .now_ms = clock_milliseconds());
    }
    s_hold.does = CAMERA_FREE;
    return clicks;
}

void skeletonview_camera_pointed(const SkeletonviewCtx *args, int inside)
{
    s_hold.pointer = (SkeletonviewPointer){.x = args->work->x, .y = args->work->y, .inside = inside};
}

SkeletonviewPointer skeletonview_camera_pointer(void)
{
    return s_hold.pointer;
}

// the box `box` made larger so that it holds the place `x`, `y`
static void camera_box_held(float box[4], float x, float y)
{
    box[0] = arith_min_f32(box[0], x);
    box[1] = arith_min_f32(box[1], y);
    box[2] = arith_max_f32(box[2], x);
    box[3] = arith_max_f32(box[3], y);
}

// the box of the selected bones and attachments in the units of the frame, 1, or 0 with no selection
static int camera_selection(const SkeletonviewCtx *args, float box[4])
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    const R2dSheetHead *const head = shown->head;
    int found = 0;
    for (unsigned int at = 0u; at < head->bones; at += 1u)
    {
        const Reddo2dBakeBone *const bone = &shown->bones[at];
        const int picked =
            (shown->bone_picks != EMBED_NULL) && (((shown->bone_picks[at / 64u] >> (at % 64u)) & 1ULL) != 0ULL);
        if (picked || ((unsigned long long)head->bone_lines[at] == args->lit))
        {
            box[0] = found ? box[0] : bone->x0;
            box[1] = found ? box[1] : bone->y0;
            box[2] = found ? box[2] : bone->x0;
            box[3] = found ? box[3] : bone->y0;
            camera_box_held(box, bone->x0, bone->y0);
            camera_box_held(box, bone->x1, bone->y1);
            found = 1;
        }
    }
    for (unsigned int at = 0u; at < shown->outline_count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &shown->outlines[at];
        const int picked = (outline->slot == shown->shape_slot) ||
                           EMBED_CALL(skeletonview_slot_picked, SkeletonviewCtx, .shown = shown, .at = outline->slot);
        const unsigned int vertices = (picked && (outline->attachment != REDDO2D_NONE)) ? outline->count : 0u;
        for (unsigned int vertex = 0u; vertex < vertices; vertex += 1u)
        {
            const float *const place = &shown->outline_places[2u * (outline->first + vertex)];
            box[0] = found ? box[0] : place[0];
            box[1] = found ? box[1] : place[1];
            box[2] = found ? box[2] : place[0];
            box[3] = found ? box[3] : place[1];
            camera_box_held(box, place[0], place[1]);
            found = 1;
        }
    }
    return found;
}

void skeletonview_camera_framed(const SkeletonviewCtx *args)
{
    float box[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    if (!camera_selection(args, box))
    {
        EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 0.0f);
        return;
    }
    // the largest zoom that shows the box in half of the viewport
    const Rect room = args->laid->viewport;
    const float width = 2.0f * (box[2] - box[0]);
    const float height = 2.0f * (box[3] - box[1]);
    float zoom = camera_zoom(0u);
    for (unsigned int at = 1u; at < CAMERA_ZOOMS; at += 1u)
    {
        // the sides of the viewport are a few thousand pixels, far inside a float
        const float next = camera_zoom(at);
        const int fits =
            (next <= CAMERA_FRAMED) && ((width * next) <= (float)room.width) && ((height * next) <= (float)room.height);
        zoom = fits ? next : zoom;
    }
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = zoom, .x = (box[0] + box[2]) * 0.5f,
               .y = (box[1] + box[3]) * 0.5f);
}

void skeletonview_camera_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const Rect ground = args->laid->camera[R2D_SKELETONVIEW_CAMERA_GROUND];
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = ground))
    {
        return;
    }
    EMBED_CALL(skeletonview_panel_draw, SkeletonviewCtx, .work = work, .rect = ground);
    // a flag is 1 or 0
    EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work,
               .rect = args->laid->camera[R2D_SKELETONVIEW_CAMERA_RULER], .text = "ruler",
               .lit = (unsigned long long)args->shown->camera.rulers);
    const Rect track = args->laid->camera[R2D_SKELETONVIEW_CAMERA_SLIDER];
    const int knob = camera_knob(track);
    // a share is from 0 to 1, and its place is inside the slider
    const float along = (float)(track.height - knob);
    const int one = track.y + (knob / 2) + (int)((1.0f - skeletonview_camera_share(1.0f)) * along);
    const int place = track.y + (int)((1.0f - skeletonview_camera_share(args->laid->units)) * along);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (Rect){track.x + (track.width / 2), track.y, 1, track.height}, .color = palette->line);
    // a mark at the zoom 1
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (Rect){track.x + (track.width / 4), one, track.width / 2, 1}, .color = palette->line);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (Rect){track.x + (track.width / 4), place, track.width / 2, knob},
               .color = skeletonview_camera_slides(R2D_SKELETON_CAMERA_VIEWPORT) ? palette->text : palette->text_2);
    const Rect actual = args->laid->camera[R2D_SKELETONVIEW_CAMERA_ACTUAL];
    if (!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = actual))
    {
        EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work, .rect = actual, .text = "search",
                   .lit = 0ULL);
        EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work,
                   .rect = args->laid->camera[R2D_SKELETONVIEW_CAMERA_FIT], .text = "maximize", .lit = 0ULL);
    }
}
