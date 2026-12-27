// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_export_preview.c: the preview panel at the right of the Export pane (skeletonview_export.c), as Spine
// has it. A white box shows the bounds of the export over a checkerboard, with the size of the frame and about the size
// of the files.
//
// With Crop on, the box of Crop has orange corners. A drag of a corner changes that corner, and a drag inside the box
// moves the box. The slider and the two arrows under the frame pick the frame. The wheel and the zoom slider zoom, and
// a drag with the right button pans. A drag of the right edge or of the low edge of the pane changes the size of the
// panel
#include "skeletonview_internal.h"

#include "../../../includes/base/arith/arith.h"

// the pixels at the scale 100: a square of the checkerboard, and the length and the width of a mark at a corner
#define PREVIEW_SQUARE 16
#define PREVIEW_MARK 14
#define PREVIEW_THICK 2
// the pixels round a corner that a press takes for that corner
#define PREVIEW_NEAR 9
// the bytes of a text of the panel
#define PREVIEW_BYTES 64u
// the two grays of the checkerboard and the orange of Crop, as Spine has them
#define PREVIEW_DARK 0xff525252u
#define PREVIEW_LIGHT 0xff5c5c5cu
#define PREVIEW_ORANGE 0xffff5a28u
// the light gray of a side of a box
#define PREVIEW_LINE 0xffa8a8a8u

// the part `at_` of the panel among the parts of the pane
#define PREVIEW_PART(at_) (R2D_SKELETONVIEW_EXPORT_PREVIEW + (at_))

// 1 where the panel shows: it is open, and the format is one of images
static int preview_open(const R2dSkeletonExporterShown *exporter)
{
    return (exporter->preview.open != 0u) && (exporter->settings->format >= REDDO2D_FORMAT_GIF);
}

// the frame of the panel as a viewport of its own, with the box of the frame of the export through the camera
static void preview_port(const SkeletonviewCtx *args, SkeletonviewLaid *port)
{
    port->viewport = args->laid->panes[R2D_SKELETON_PANE_EXPORT][PREVIEW_PART(R2D_SKELETONVIEW_EXPORT_PREVIEW_FRAME)];
    EMBED_CALL(skeletonview_camera_boxed, SkeletonviewCtx, .work = args->work, .shown = args->shown, .laid_out = port,
               .at = R2D_SKELETON_CAMERA_EXPORT);
}

int skeletonview_export_preview_width(const SkeletonviewCtx *args)
{
    const R2dSkeletonExporterShown *const exporter = &args->shown->exporter;
    return preview_open(exporter) ? EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work,
                                               .pixels = exporter->preview.size[0])
                                  : 0;
}

int skeletonview_export_preview_height(const SkeletonviewCtx *args)
{
    const R2dSkeletonExporterShown *const exporter = &args->shown->exporter;
    const int bar =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_BAR);
    return preview_open(exporter) ? ((2 * bar) + EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work,
                                                            .pixels = exporter->preview.size[1]))
                                  : 0;
}

void skeletonview_export_preview_laid(const SkeletonviewCtx *args)
{
    if (args->rect.width <= 0)
    {
        return;
    }
    const WorkCfg *const work = args->work;
    Rect *const parts = args->laid_out->panes[R2D_SKELETON_PANE_EXPORT];
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int high = bar - (2 * gap);
    const Rect area = args->rect;
    const Rect ground = parts[0];
    const int buttons = area.x + area.width - ((2 * high) + gap);
    const int wide = buttons - gap - area.x;
    const int frames = area.y + area.height - (2 * bar) + gap;
    const int zoom = frames + bar;
    parts[PREVIEW_PART(R2D_SKELETONVIEW_EXPORT_PREVIEW_FRAME)] =
        (Rect){area.x, area.y, area.width, area.height - (2 * bar)};
    parts[PREVIEW_PART(R2D_SKELETONVIEW_EXPORT_PREVIEW_SLIDER)] = (Rect){area.x, frames, wide, high};
    parts[PREVIEW_PART(R2D_SKELETONVIEW_EXPORT_PREVIEW_BEFORE)] = (Rect){buttons, frames, high, high};
    parts[PREVIEW_PART(R2D_SKELETONVIEW_EXPORT_PREVIEW_AFTER)] = (Rect){buttons + high + gap, frames, high, high};
    parts[PREVIEW_PART(R2D_SKELETONVIEW_EXPORT_PREVIEW_ZOOM)] = (Rect){area.x, zoom, wide, high};
    parts[PREVIEW_PART(R2D_SKELETONVIEW_EXPORT_PREVIEW_ACTUAL)] = (Rect){buttons, zoom, high, high};
    parts[PREVIEW_PART(R2D_SKELETONVIEW_EXPORT_PREVIEW_FIT)] = (Rect){buttons + high + gap, zoom, high, high};
    parts[PREVIEW_PART(R2D_SKELETONVIEW_EXPORT_PREVIEW_ACROSS)] =
        (Rect){ground.x + ground.width - pad, area.y, pad, area.height};
    parts[PREVIEW_PART(R2D_SKELETONVIEW_EXPORT_PREVIEW_DOWN)] =
        (Rect){area.x, ground.y + ground.height - pad, area.width, pad};
}

// The box of Crop on the screen into `box`, from its settings and the frame on show. 1, or 0 where Crop is off
static int preview_crop(const SkeletonviewCtx *args, const SkeletonviewLaid *port, Rect *box)
{
    const Reddo2dExportSettings *const settings = args->shown->exporter.settings;
    const Reddo2dExportPreview *const frame = &args->shown->exporter.preview.frame;
    if (!(settings->crop_size[0] > 0.0) || !(settings->crop_size[1] > 0.0) ||
        EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = port->box))
    {
        return 0;
    }
    // Each place of a crop is far inside a float. The y of Spine goes up, and that of the frame goes down
    const float left = (float)settings->crop_place[0] - frame->place[0];
    const float top = (float)-(settings->crop_place[1] + settings->crop_size[1]) - frame->place[1];
    const float unit = frame->scale * port->units;
    const float start[2] = {(float)frame->box[0] * port->units, (float)frame->box[1] * port->units};
    // a box in the view is a few thousand pixels, far inside an int
    *box = (Rect){port->box.x + (int)arith_round_f32(start[0] + (left * unit)),
                  port->box.y + (int)arith_round_f32(start[1] + (top * unit)),
                  (int)arith_round_f32((float)settings->crop_size[0] * unit),
                  (int)arith_round_f32((float)settings->crop_size[1] * unit)};
    return 1;
}

// What the press of `work` on the frame holds: a corner of the box `box` of Crop, the box itself, or nothing
static unsigned int preview_held(const WorkCfg *work, Rect box)
{
    const int near = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = PREVIEW_NEAR);
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        const int right = (corner & R2D_SKELETON_EXPORT_PREVIEW_RIGHT) != 0u;
        const int low = (corner & R2D_SKELETON_EXPORT_PREVIEW_LOW) != 0u;
        const Rect mark = {box.x + (right ? box.width : 0) - near, box.y + (low ? box.height : 0) - near,
                           (2 * near) + 1, (2 * near) + 1};
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = mark, .x = work->x, .y = work->y))
        {
            return R2D_SKELETON_EXPORT_PREVIEW_CORNER + corner;
        }
    }
    return EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = box, .x = work->x, .y = work->y)
               ? R2D_SKELETON_EXPORT_PREVIEW_MOVES
               : R2D_SKELETON_EXPORT_PREVIEW_FREE;
}

// the press of `work` holds `hold`, where a unit of its drag is `scale` pixels
static void preview_grabbed(const SkeletonviewCtx *args, unsigned int hold, float scale)
{
    // a place in the view is a few thousand pixels, far inside a float
    EMBED_CALL(r2d_skeleton_export_preview.grabbed, R2dSkeletonExportPreviewCfg, .at = hold, .x = (float)args->work->x,
               .y = (float)args->work->y, .scale = scale, .settings_read = args->shown->exporter.settings);
}

// the frame of the slider at the place of the pointer
static void preview_slid(const SkeletonviewCtx *args)
{
    const Rect rect = args->laid->panes[R2D_SKELETON_PANE_EXPORT][PREVIEW_PART(R2D_SKELETONVIEW_EXPORT_PREVIEW_SLIDER)];
    const unsigned int frames = args->shown->exporter.preview.frame.frames;
    const float last = (frames != 0u) ? (float)(frames - 1u) : 0.0f;
    // the frames of an export are 2^20 at most, and a float holds each whole
    EMBED_CALL(r2d_skeleton_export_preview.framed, R2dSkeletonExportPreviewCfg,
               .at = (unsigned int)arith_round_f32(skeletonview_slider_share(rect, args->work->x) * last));
}

// the press on the frame: J or U hold the camera, and Crop holds its box
static void preview_frame_press(const SkeletonviewCtx *args, const SkeletonviewLaid *port)
{
    Rect box = {0, 0, 0, 0};
    if (EMBED_CALL(skeletonview_camera_key_press, SkeletonviewCtx, .work = args->work, .laid = port,
                   .at = R2D_SKELETON_CAMERA_EXPORT) ||
        !preview_crop(args, port, &box))
    {
        return;
    }
    const unsigned int hold = preview_held(args->work, box);
    if (hold != R2D_SKELETON_EXPORT_PREVIEW_FREE)
    {
        preview_grabbed(args, hold, args->shown->exporter.preview.frame.scale * port->units);
    }
}

unsigned int skeletonview_export_preview_press(const SkeletonviewCtx *args)
{
    const unsigned int part = args->at;
    const R2dSkeletonExportPreviewShown *const preview = &args->shown->exporter.preview;
    SkeletonviewLaid port = {0};
    preview_port(args, &port);
    switch (part)
    {
    case R2D_SKELETONVIEW_EXPORT_PREVIEW_FRAME:
        preview_frame_press(args, &port);
        break;
    case R2D_SKELETONVIEW_EXPORT_PREVIEW_SLIDER:
        preview_grabbed(args, R2D_SKELETON_EXPORT_PREVIEW_SLIDES, 1.0f);
        preview_slid(args);
        break;
    case R2D_SKELETONVIEW_EXPORT_PREVIEW_BEFORE:
    case R2D_SKELETONVIEW_EXPORT_PREVIEW_AFTER: {
        const unsigned int before = (preview->at != 0u) ? (preview->at - 1u) : 0u;
        EMBED_CALL(r2d_skeleton_export_preview.framed, R2dSkeletonExportPreviewCfg,
                   .at = (part == R2D_SKELETONVIEW_EXPORT_PREVIEW_BEFORE) ? before : (preview->at + 1u));
        break;
    }
    case R2D_SKELETONVIEW_EXPORT_PREVIEW_ZOOM:
        EMBED_CALL(skeletonview_camera_slid, SkeletonviewCtx, .work = args->work, .laid = &port,
                   .at = R2D_SKELETON_CAMERA_EXPORT,
                   .rect =
                       args->laid->panes[R2D_SKELETON_PANE_EXPORT][PREVIEW_PART(R2D_SKELETONVIEW_EXPORT_PREVIEW_ZOOM)]);
        break;
    case R2D_SKELETONVIEW_EXPORT_PREVIEW_ACTUAL:
    case R2D_SKELETONVIEW_EXPORT_PREVIEW_FIT:
        EMBED_CALL(skeletonview_camera_buttoned, SkeletonviewCtx, .laid = &port, .at = R2D_SKELETON_CAMERA_EXPORT,
                   .start = part == R2D_SKELETONVIEW_EXPORT_PREVIEW_ACTUAL);
        break;
    default: {
        // the pixels of the window for 100 pixels of the page give the size of a pixel of the page
        const int scaled = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = 100);
        preview_grabbed(args,
                        (part == R2D_SKELETONVIEW_EXPORT_PREVIEW_ACROSS) ? R2D_SKELETON_EXPORT_PREVIEW_ACROSS
                                                                         : R2D_SKELETON_EXPORT_PREVIEW_DOWN,
                        (float)scaled / 100.0f);
        break;
    }
    }
    return WORK_TAKEN;
}

unsigned int skeletonview_export_right_press(const SkeletonviewCtx *args)
{
    if (args->at == PREVIEW_PART(R2D_SKELETONVIEW_EXPORT_PREVIEW_FRAME))
    {
        SkeletonviewLaid port = {0};
        preview_port(args, &port);
        EMBED_CALL(skeletonview_camera_right_press, SkeletonviewCtx, .work = args->work, .laid = &port,
                   .at = R2D_SKELETON_CAMERA_EXPORT);
    }
    return WORK_TAKEN;
}

int skeletonview_export_wheel(const SkeletonviewCtx *args)
{
    if (skeletonview_export_names_wheel(args))
    {
        return 1;
    }
    SkeletonviewLaid port = {0};
    preview_port(args, &port);
    return EMBED_CALL(skeletonview_camera_wheel, SkeletonviewCtx, .work = args->work, .laid = &port,
                      .at = R2D_SKELETON_CAMERA_EXPORT);
}

int skeletonview_export_dragged(const SkeletonviewCtx *args)
{
    const unsigned int hold = args->shown->exporter.preview.hold;
    if (hold == R2D_SKELETON_EXPORT_PREVIEW_SLIDES)
    {
        preview_slid(args);
        return 1;
    }
    if (hold >= R2D_SKELETON_EXPORT_PREVIEW_ROWS)
    {
        EMBED_CALL(skeletonview_export_slid, SkeletonviewCtx, .work = args->work, .shown = args->shown,
                   .laid = args->laid, .at = hold - R2D_SKELETON_EXPORT_PREVIEW_ROWS);
        return 1;
    }
    if (hold != R2D_SKELETON_EXPORT_PREVIEW_FREE)
    {
        double crop[4] = {0.0, 0.0, 0.0, 0.0};
        // a place in the view is a few thousand pixels, far inside a float
        if (EMBED_CALL(r2d_skeleton_export_preview.moved, R2dSkeletonExportPreviewCfg, .x = (float)args->work->x,
                       .y = (float)args->work->y, .crop_out = crop))
        {
            EMBED_CALL(r2d_skeleton_exporter.cropped, R2dSkeletonExporterCfg, .crop_read = crop);
        }
        return 1;
    }
    SkeletonviewLaid port = {0};
    preview_port(args, &port);
    return EMBED_CALL(
        skeletonview_camera_moved, SkeletonviewCtx, .work = args->work, .laid = &port, .at = R2D_SKELETON_CAMERA_EXPORT,
        .rect = args->laid->panes[R2D_SKELETON_PANE_EXPORT][PREVIEW_PART(R2D_SKELETONVIEW_EXPORT_PREVIEW_ZOOM)]);
}

// the rectangle `rect` filled inside `clip`
static void preview_fill(const WorkCfg *work, Rect rect, Rect clip, Color color)
{
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = work->raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = rect, .other = clip), .color = color);
}

// the checkerboard under the frame, over the whole area
static void preview_ground_draw(const WorkCfg *work, Rect area)
{
    const int square = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = PREVIEW_SQUARE);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = area, .color = PREVIEW_DARK);
    for (int down = 0; (down * square) < area.height; down += 1)
    {
        for (int across = down & 1; (across * square) < area.width; across += 2)
        {
            preview_fill(work, (Rect){area.x + (across * square), area.y + (down * square), square, square}, area,
                         PREVIEW_LIGHT);
        }
    }
}

// the box `box` inside `clip`: a thin line at each side, and a mark at each corner
static void preview_box_draw(const WorkCfg *work, Rect box, Rect clip, Color line, Color mark)
{
    const Rect sides[4] = {{box.x, box.y, box.width, 1},
                           {box.x, box.y + box.height - 1, box.width, 1},
                           {box.x, box.y, 1, box.height},
                           {box.x + box.width - 1, box.y, 1, box.height}};
    for (unsigned int side = 0u; side < 4u; side += 1u)
    {
        preview_fill(work, sides[side], clip, line);
    }
    const int length = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = PREVIEW_MARK);
    const int thick = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = PREVIEW_THICK);
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        const int right = (corner & R2D_SKELETON_EXPORT_PREVIEW_RIGHT) != 0u;
        const int low = (corner & R2D_SKELETON_EXPORT_PREVIEW_LOW) != 0u;
        // a mark stands round the outside of its corner
        const int x = right ? (box.x + box.width) : (box.x - thick);
        const int y = low ? (box.y + box.height) : (box.y - thick);
        const Rect flat = {right ? (x + thick - length) : x, y, length, thick};
        const Rect tall = {x, low ? (y + thick - length) : y, thick, length};
        preview_fill(work, flat, clip, mark);
        preview_fill(work, tall, clip, mark);
    }
}

// The size of the frame and about the size of the files, in a panel at the foot of the area
static void preview_size_draw(const SkeletonviewCtx *args, Rect area)
{
    const WorkCfg *const work = args->work;
    const Reddo2dExportPreview *const frame = &args->shown->exporter.preview.frame;
    static const char *const s_units[4] = {" bytes", " KB", " MB", " GB"};
    unsigned int unit = 0u;
    // tenths of a unit, and the bytes of an export are under 2^52
    unsigned long long tenths = frame->bytes * 10ULL;
    while ((tenths >= 10240ULL) && (unit < 3u))
    {
        tenths /= 1024ULL;
        unit += 1u;
    }
    char text[PREVIEW_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_decimal(&line, frame->width, 1u);
    mmgr_line_ch(&line, 'x');
    mmgr_line_decimal(&line, frame->height, 1u);
    mmgr_line_put(&line, ", ~");
    // the tenths of a unit are few, and an unsigned int holds them
    mmgr_line_decimal(&line, (unsigned int)(tenths / 10ULL), 1u);
    if ((unit != 0u) && (tenths < 100ULL))
    {
        mmgr_line_ch(&line, '.');
        mmgr_line_decimal(&line, (unsigned int)(tenths % 10ULL), 1u);
    }
    mmgr_line_put(&line, s_units[unit]);
    (void)mmgr_line_finish(&line);
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int wide = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = text);
    const Rect panel = {area.x + ((area.width - wide) / 2), area.y + area.height - bar - gap, wide, bar - gap};
    EMBED_CALL(skeletonview_panel_draw, SkeletonviewCtx, .work = work, .rect = panel);
    EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = panel, .text = text, .lit = 0ULL);
}

// the frame of the export with its boxes, or the refusal of the last draw
static void preview_frame_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const R2dSkeletonExportPreviewShown *const preview = &args->shown->exporter.preview;
    SkeletonviewLaid port = {0};
    preview_port(args, &port);
    const Rect area = port.viewport;
    preview_ground_draw(work, area);
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = port.box))
    {
        const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
        const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = (Rect){area.x, area.y, area.width, bar},
                   .x = area.x + pad, .text = preview->refusal,
                   .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = preview->refusal,
                                        .cap = R2D_SKELETON_EXPORT_PREVIEW_BYTES),
                   .color = palette->error);
        return;
    }
    EMBED_CALL(window_image.draw, WindowImageCfg, .raster = work->raster, .place = port.box, .clip = area,
               .source = (WindowImage){0u, 0u, 0u, preview->frame.shown[0], preview->frame.shown[1]},
               .row = r2d_skeleton_export_preview.row);
    preview_box_draw(work, port.box, area, PREVIEW_LINE, 0xffffffffu);
    Rect crop = {0, 0, 0, 0};
    if (preview_crop(args, &port, &crop))
    {
        preview_box_draw(work, crop, area, PREVIEW_LINE, PREVIEW_ORANGE);
    }
    preview_size_draw(args, area);
}

void skeletonview_export_preview_draw(const SkeletonviewCtx *args)
{
    if (!preview_open(&args->shown->exporter))
    {
        return;
    }
    const WorkCfg *const work = args->work;
    const Rect *const parts = &args->laid->panes[R2D_SKELETON_PANE_EXPORT][R2D_SKELETONVIEW_EXPORT_PREVIEW];
    const R2dSkeletonExportPreviewShown *const preview = &args->shown->exporter.preview;
    preview_frame_draw(args);
    char text[PREVIEW_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "Frame ");
    const embed_word word = line.at;
    mmgr_line_decimal(&line, preview->at, 1u);
    const unsigned int last = (preview->frame.frames > 1u) ? (preview->frame.frames - 1u) : 1u;
    // the frames of an export are 2^20 at most, and a float holds each whole
    const SkeletonviewSlider frames = {.rect = parts[R2D_SKELETONVIEW_EXPORT_PREVIEW_SLIDER],
                                       .text = text,
                                       .length = line.at,
                                       .share = arith_min_f32((float)preview->at / (float)last, 1.0f),
                                       .held = preview->hold == R2D_SKELETON_EXPORT_PREVIEW_SLIDES,
                                       .shown = args->shown,
                                       .word = word,
                                       .field = R2D_SKELETON_SLIDER(R2D_SKELETON_PANE_EXPORT, 0u)};
    skeletonview_slider_draw(work, &frames);
    SkeletonviewLaid port = {0};
    preview_port(args, &port);
    const int framed = !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = port.box);
    char zoomed[PREVIEW_BYTES];
    line = mmgr_line_over(zoomed, EMBED_SIZEOF(zoomed));
    mmgr_line_put(&line, "Zoom ");
    // a zoom is 64 at most, and its percentage is far inside an unsigned int
    mmgr_line_decimal(&line, framed ? (unsigned int)arith_round_f32(port.units * 100.0f) : 100u, 1u);
    mmgr_line_put(&line, "%");
    const SkeletonviewSlider zoom = {.rect = parts[R2D_SKELETONVIEW_EXPORT_PREVIEW_ZOOM],
                                     .text = zoomed,
                                     .length = line.at,
                                     .share = skeletonview_camera_share(framed ? port.units : 1.0f),
                                     .held = skeletonview_camera_slides(R2D_SKELETON_CAMERA_EXPORT)};
    skeletonview_slider_draw(work, &zoom);
    static const struct
    {
        unsigned int part;
        const char *icon;
    } s_controls[4] = {{R2D_SKELETONVIEW_EXPORT_PREVIEW_BEFORE, "previous"},
                       {R2D_SKELETONVIEW_EXPORT_PREVIEW_AFTER, "next"},
                       {R2D_SKELETONVIEW_EXPORT_PREVIEW_ACTUAL, "search"},
                       {R2D_SKELETONVIEW_EXPORT_PREVIEW_FIT, "maximize"}};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work, .rect = parts[s_controls[at].part],
                   .text = s_controls[at].icon, .lit = 0ULL);
    }
}
