// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_outlines.c: the outlines of the frame on show, drawn over it as the editor of Spine draws them. Each
// takes the color of its attachment. A `boundingbox` and a clip draw each edge of their polygon, and the last vertex
// joins the first.
//
// A path draws each of its cubic curves. A knot has three vertices: the handle before it, the knot, and the handle
// after it. A curve goes from a knot through its handle after, and the handle before the next knot, to that knot. A
// closed path adds the curve from the last knot to the first.
//
// A region draws the lines round its image while it is the selection, with no marks.
//
// Another selected outline draws a mark on each vertex, and a path draws a line from each knot to its handles. A knot
// has a larger mark than a handle, and a selected vertex draws in the color of a selection. While New makes the path
// again, its knots draw in place of the outline of the path
#include "skeletonview_internal.h"

#include "../../../includes/window/input_event.h"

// the straight lines of each curve of a path, enough for a smooth curve at the zoom of the viewport
#define OUTLINES_STEPS 16u
// the pixels of the crosshair of the origin of Rotate and Scale, across and down, at the scale 100
#define OUTLINES_ORIGIN 21
// the step of Smoothing of the edges of Highlight attachments, the whole mix of the nearest pixels
#define OUTLINES_SMOOTH 10u

// a color 0xRRGGBBAA of an attachment as a color of the raster, alpha first
static Color outlines_color(unsigned int color)
{
    return (Color)((color >> 8u) | (color << 24u));
}

void skeletonview_frame_line(const SkeletonviewCtx *args, float x0, float y0, float x1, float y1, Color color)
{
    const SkeletonviewLaid *const laid = args->laid;
    EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->work->raster,
               .x0 = EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = x0, .start = laid->box.x),
               .y0 = EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = y0, .start = laid->box.y),
               .x1 = EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = x1, .start = laid->box.x),
               .y1 = EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = y1, .start = laid->box.y),
               .color = color, .clip = laid->viewport);
}

// The cubic curve through the four vertices `at` of `places`: a knot, its handle after, the handle before the next
// knot, and that knot. It draws in straight lines
static void outlines_curve(const SkeletonviewCtx *args, const float *places, const unsigned int *at, Color color)
{
    const float *const p0 = &places[2u * at[0]];
    const float *const p1 = &places[2u * at[1]];
    const float *const p2 = &places[2u * at[2]];
    const float *const p3 = &places[2u * at[3]];
    float last_x = p0[0];
    float last_y = p0[1];
    for (unsigned int step = 1u; step <= OUTLINES_STEPS; step += 1u)
    {
        // a step of the curve is a small whole number, and a float holds it whole
        const float share = (float)step / (float)OUTLINES_STEPS;
        const float rest = 1.0f - share;
        const float first = rest * rest * rest;
        const float second = 3.0f * rest * rest * share;
        const float third = 3.0f * rest * share * share;
        const float fourth = share * share * share;
        const float x = (first * p0[0]) + (second * p1[0]) + (third * p2[0]) + (fourth * p3[0]);
        const float y = (first * p0[1]) + (second * p1[1]) + (third * p2[1]) + (fourth * p3[1]);
        skeletonview_frame_line(args, last_x, last_y, x, y, color);
        last_x = x;
        last_y = y;
    }
}

// The outline `outline`, with its vertices in `places`. A polygon with `open` at 1 has no line from its last vertex to
// its first
static void outlines_one(const SkeletonviewCtx *args, const Reddo2dBakeOutline *outline, const float *places,
                         unsigned int open)
{
    const Color color = outlines_color(outline->color);
    const float *const own = places + (2u * outline->first);
    const unsigned int count = outline->count;
    if (outline->type != REDDO2D_ATTACHMENT_PATH)
    {
        for (unsigned int at = 0u; (at + open) < count; at += 1u)
        {
            const unsigned int next = ((at + 1u) < count) ? (at + 1u) : 0u;
            skeletonview_frame_line(args, own[2u * at], own[(2u * at) + 1u], own[2u * next], own[(2u * next) + 1u],
                                    color);
        }
        return;
    }
    const unsigned int knots = count / 3u;
    const unsigned int curves = (outline->closed != 0u) ? knots : ((knots != 0u) ? (knots - 1u) : 0u);
    for (unsigned int knot = 0u; knot < curves; knot += 1u)
    {
        const unsigned int next = ((knot + 1u) < knots) ? (knot + 1u) : 0u;
        const unsigned int at[4] = {(3u * knot) + 1u, (3u * knot) + 2u, 3u * next, (3u * next) + 1u};
        outlines_curve(args, own, at, color);
    }
}

void skeletonview_frame_mark(const SkeletonviewCtx *args, const float *places, unsigned int vertex, int half,
                             Color color)
{
    const SkeletonviewLaid *const laid = args->laid;
    const int x = EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = places[2u * vertex],
                             .start = laid->box.x);
    const int y = EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = places[(2u * vertex) + 1u],
                             .start = laid->box.y);
    const Rect mark = {x - half, y - half, (2 * half) + 1, (2 * half) + 1};
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->work->raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = mark, .other = laid->viewport),
               .color = color);
}

// The vertices of the selected outline `outline`, with its places in `places`. A path draws the line from each knot
// to its two handles first
static void outlines_vertices(const SkeletonviewCtx *args, const Reddo2dBakeOutline *outline, const float *places)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    const Color color = outlines_color(outline->color);
    const Color picked = args->work->palette->signal;
    const float *const own = places + (2u * outline->first);
    const int path = outline->type == REDDO2D_ATTACHMENT_PATH;
    for (unsigned int knot = 1u; path && ((knot + 1u) < outline->count); knot += 3u)
    {
        const float x = own[2u * knot];
        const float y = own[(2u * knot) + 1u];
        skeletonview_frame_line(args, x, y, own[2u * (knot - 1u)], own[(2u * (knot - 1u)) + 1u], color);
        skeletonview_frame_line(args, x, y, own[2u * (knot + 1u)], own[(2u * (knot + 1u)) + 1u], color);
    }
    const int knot_half = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = 3);
    const int handle_half = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = 2);
    for (unsigned int vertex = 0u; (vertex < outline->count) && (vertex < REDDO2D_EDIT_VERTICES); vertex += 1u)
    {
        const int lit = R2D_SKELETONVIEW_VERTEX_BIT(shown->vertex_picks, vertex);
        const int deformed = R2D_SKELETONVIEW_VERTEX_BIT(shown->vertex_deforms, vertex);
        const Color plain = skeletonview_soft_color(&(SkeletonviewCtx){.shown = shown, .at = vertex},
                                                    deformed ? R2D_SKELETONVIEW_DEFORMED : color);
        const int knot = !path || ((vertex % 3u) == 1u);
        skeletonview_frame_mark(args, own, vertex, knot ? knot_half : handle_half, lit ? picked : plain);
    }
}

// the crosshair of the origin of Rotate and Scale, with its circle where a press takes it
static void outlines_origin(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const SkeletonviewLaid *const laid = args->laid;
    if ((shown->origin == EMBED_NULL) || (!EMBED_CALL(window_icons.ready, IconsCfg)))
    {
        return;
    }
    const int side = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = OUTLINES_ORIGIN);
    const RasterMask *const icon =
        EMBED_CALL(window_icons.icon, IconsCfg, .name = shown->origin_circled ? "origin_held" : "origin",
                   // the side of the crosshair is far inside an int and stays positive at any scale
                   .size = (unsigned int)side, .stroke = ICON_STROKE * (float)side / ICON_UNITS);
    if (icon != EMBED_NULL)
    {
        const int x = EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = shown->origin[0],
                                 .start = laid->box.x);
        const int y = EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = shown->origin[1],
                                 .start = laid->box.y);
        EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = work->raster, .mask_bits = icon,
                   .x = x - (side / 2), .y = y - (side / 2), .color = work->palette->text, .clip = laid->viewport);
    }
}

int skeletonview_slot_picked(const SkeletonviewCtx *args)
{
    const unsigned long long *const picks = args->shown->slot_picks;
    return (picks != EMBED_NULL) && (args->at < REDDO2D_SLOTS) &&
           (((picks[args->at / 64u] >> (args->at % 64u)) & 1ULL) != 0ULL);
}

// the edges of Highlight attachments, smooth or by their nearest pixels
static void outlines_highlight(const SkeletonviewCtx *args)
{
    const SkeletonviewLaid *const laid = args->laid;
    const R2dSheetFrame *const layer = &args->shown->highlight;
    if ((layer->width == 0u) || (layer->height == 0u))
    {
        return;
    }
    const int smooth =
        EMBED_CALL(r2d_skeleton_sheet.setting, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_HIGHLIGHT_SMOOTH);
    // the offsets and the sides of the layer are a few thousand pixels, far inside a float
    const Rect place = {
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = (float)layer->offset_x,
                   .start = laid->box.x),
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = (float)layer->offset_y,
                   .start = laid->box.y),
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = (float)layer->width, .start = 0),
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = (float)layer->height, .start = 0)};
    if (!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = place))
    {
        window_image.draw(&(WindowImageCfg){.raster = args->work->raster,
                                            .place = place,
                                            .clip = laid->viewport,
                                            .source = {layer->page, 0u, 0u, layer->width, layer->height},
                                            .smoothing = smooth ? RASTER_SMOOTHED(OUTLINES_SMOOTH) : 0u,
                                            .means = 1,
                                            .row = r2d_skeleton_editor_row});
    }
}

void skeletonview_outlines_draw(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    outlines_highlight(args);
    // the places that the editor holds take the place of the outline of the selection
    const int renewed = shown->shape_places != EMBED_NULL;
    const unsigned int option = (R2D_SKELETON_OPTION_OTHERS * R2D_SKELETON_OPTION_COLUMNS) + R2D_SKELETON_OPTION_SHOW;
    const int hidden = ((shown->options >> option) & 1u) == 0u;
    for (unsigned int at = 0u; at < shown->outline_count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &shown->outlines[at];
        if (outline->type == REDDO2D_ATTACHMENT_MESH)
        {
            skeletonview_wire_draw(args, at);
            continue;
        }
        // a region draws its lines only as the selection, and so does each hidden outline
        if ((hidden || (outline->type == REDDO2D_ATTACHMENT_REGION)) && (outline->slot != shown->shape_slot) &&
            !EMBED_CALL(skeletonview_slot_picked, SkeletonviewCtx, .shown = shown, .at = outline->slot))
        {
            continue;
        }
        if (renewed && (outline->slot == shown->shape_slot))
        {
            const Reddo2dBakeOutline made = {.slot = outline->slot,
                                             .attachment = outline->attachment,
                                             .type = shown->shape_type,
                                             .color = outline->color,
                                             .count = shown->shape_count,
                                             .closed = shown->shape_places_closed};
            outlines_one(args, &made, shown->shape_places, 1u);
            outlines_vertices(args, &made, shown->shape_places);
            continue;
        }
        outlines_one(args, outline, shown->outline_places, 0u);
    }
    for (unsigned int at = 0u; (shown->vertex_picks != EMBED_NULL) && !renewed && (at < shown->outline_count); at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &shown->outlines[at];
        if ((outline->slot == shown->shape_slot) && (outline->attachment != REDDO2D_NONE) &&
            (outline->type != REDDO2D_ATTACHMENT_MESH) && (outline->type != REDDO2D_ATTACHMENT_REGION))
        {
            outlines_vertices(args, outline, shown->outline_places);
        }
    }
    skeletonview_mesh_edges_draw(args);
    skeletonview_soft_rings_draw(args);
    outlines_origin(args);
    if (shown->bone_tip != EMBED_NULL)
    {
        const int half = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = 3);
        skeletonview_frame_mark(args, shown->bone_tip, 0u, half, args->work->palette->signal);
    }
}

// The paperclip icon `at` of R2D_SKELETON_TREE_CLIP_* in `rect`. It stands in the text color for the attachment that
// its `slot` shows, and in the second text color for each other one
void skeletonview_clip_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    // the side of a row button is far inside an int and stays positive at any scale
    const RasterMask *const icon =
        (EMBED_CALL(window_icons.ready, IconsCfg))
            ? EMBED_CALL(window_icons.icon, IconsCfg, .name = "paperclip", .size = (unsigned int)args->rect.width,
                         .stroke = ICON_STROKE * (float)args->rect.width / ICON_UNITS)
            : EMBED_NULL;
    if (icon != EMBED_NULL)
    {
        EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = work->raster, .mask_bits = icon,
                   .x = args->rect.x, .y = args->rect.y,
                   .color = (args->at == R2D_SKELETON_TREE_CLIP_ON) ? work->palette->text : work->palette->text_2,
                   .clip = work->rect);
    }
}

// The button `at` of R2D_SKELETON_TREE_DOT_* in `rect`. The skin icon of Spine stands in the second text color. A
// visibility dot is a square with its outline in the second text color, filled in the text color where it is on
void skeletonview_dot_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    // the side of a row button is far inside an int and stays positive at any scale
    const RasterMask *const icon =
        ((args->at == R2D_SKELETON_TREE_DOT_SKIN) && (EMBED_CALL(window_icons.ready, IconsCfg)))
            ? EMBED_CALL(window_icons.icon, IconsCfg, .name = "skin", .size = (unsigned int)args->rect.width,
                         .stroke = ICON_STROKE * (float)args->rect.width / ICON_UNITS)
            : EMBED_NULL;
    if (args->at == R2D_SKELETON_TREE_DOT_SKIN)
    {
        if (icon != EMBED_NULL)
        {
            EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = work->raster, .mask_bits = icon,
                       .x = args->rect.x, .y = args->rect.y, .color = palette->text_2, .clip = work->rect);
        }
        return;
    }
    const int side = args->rect.width / 2;
    const int inset = (args->rect.width - side) / 2;
    const Rect dot = {args->rect.x + inset, args->rect.y + inset, side, side};
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = dot, .color = palette->text_2);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (Rect){dot.x + 1, dot.y + 1, dot.width - 2, dot.height - 2},
               .color = (args->at == R2D_SKELETON_TREE_DOT_ON) ? palette->text : palette->surface);
}

unsigned int skeletonview_row_button_press(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    const unsigned int row = args->at;
    const unsigned int dot = (row < shown->rows) ? shown->tree[row].dot : R2D_SKELETON_TREE_DOT_NONE;
    // the skin icon picks the record under each of its skins, and the cursor goes to the statement of the first
    if (dot == R2D_SKELETON_TREE_DOT_SKIN)
    {
        const unsigned int line = EMBED_CALL(r2d_skeleton_editor.skin_row, R2dSkeletonEditorCfg, .at = row);
        if (line == 0u)
        {
            return WORK_TAKEN;
        }
        EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown->key, .line = line);
        return WORK_CURSOR;
    }
    if (dot != R2D_SKELETON_TREE_DOT_NONE)
    {
        const int animates = shown->tree[row].kind == REDDO2D_TREE_ANIMATION;
        int (*const dotted)(const R2dSkeletonEditorCfg *) =
            animates ? r2d_skeleton_animation.dotted : r2d_skeleton_editor.skinned;
        (void)EMBED_CALL(dotted, R2dSkeletonEditorCfg, .at = row);
        return WORK_TAKEN;
    }
    const unsigned int kind = (row < shown->rows) ? shown->tree[row].kind : REDDO2D_TREE_ATTACHMENT;
    int (*const keyed)(const R2dSkeletonEditorCfg *) =
        ((kind == REDDO2D_TREE_SLOT) || (kind == REDDO2D_TREE_DRAWN))     ? r2d_skeleton_visible.keyed
        : ((kind == REDDO2D_TREE_GROUP) || (kind == REDDO2D_TREE_FOLDER)) ? r2d_skeleton_draw_order.keyed
        : (kind == REDDO2D_TREE_EVENT)                                    ? r2d_skeleton_event.keyed
        : (kind == REDDO2D_TREE_BONE)                                     ? r2d_skeleton_key.boned
                                                                          : r2d_skeleton_key.deformed;
    return EMBED_CALL(keyed, R2dSkeletonEditorCfg, .key = shown->key, .at = row) ? WORK_EDITED : WORK_TAKEN;
}

unsigned int skeletonview_row_middle_press(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    // the modes that take a row for themselves keep the selection
    if ((args->at >= shown->rows) || (shown->tree[args->at].kind != REDDO2D_TREE_FOLDER) ||
        (shown->skin_adding != 0u) || (shown->parenting != 0u) || (shown->weights.mode != R2D_SKELETON_WEIGHTS_IDLE))
    {
        return WORK_PASSED;
    }
    const unsigned int line =
        EMBED_CALL(r2d_skeleton_tree.gathered, R2dSkeletonEditorCfg, .at = args->at, .every = args->work->clicks >= 2u);
    if (line == 0u)
    {
        return WORK_TAKEN;
    }
    EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown->key, .line = line);
    EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = shown->key, .line = line);
    return WORK_CURSOR;
}

unsigned int skeletonview_row_press(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    const unsigned int row = args->at;
    const unsigned int chosen = skeletonview_choose_row_press(args);
    if (chosen != WORK_PASSED)
    {
        return chosen;
    }
    if ((shown->weights.mode != R2D_SKELETON_WEIGHTS_IDLE) && (row < shown->rows))
    {
        return EMBED_CALL(skeletonview_weights_line_press, SkeletonviewCtx, .work = args->work, .shown = shown,
                          .line = (unsigned long long)shown->tree[row].line);
    }
    if (shown->parenting != 0u)
    {
        const unsigned int moved =
            EMBED_CALL(r2d_skeleton_parent.put, R2dSkeletonEditorCfg, .key = shown->key, .at = row);
        if (moved != 0u)
        {
            EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown->key, .line = moved);
        }
        return (moved != 0u) ? WORK_EDITED : WORK_TAKEN;
    }
    // Ctrl puts the row into the selection or out of it, and Shift selects each row up to it. The mode of Add to Skin
    // takes each press, and a group has no node. The files have a selection of their own
    const unsigned int kind = (row < shown->rows) ? shown->tree[row].kind : REDDO2D_TREE_GROUP;
    const int file = (row < shown->rows) && (shown->tree[row].media != 0u);
    if (file && (shown->skin_adding == 0u) && ((args->work->mods & (MOD_CONTROL | MOD_SHIFT)) != 0u))
    {
        const unsigned int ended = (shown->picked_row < shown->rows) && (shown->tree[shown->picked_row].media != 0u)
                                       ? WORK_TAKEN
                                       : EMBED_CALL(skeletonview_selection_ended, SkeletonviewCtx, .shown = shown);
        EMBED_CALL(r2d_skeleton_files.lit, R2dSkeletonEditorCfg, .at = row,
                   .adds = (args->work->mods & MOD_CONTROL) != 0u, .every = (args->work->mods & MOD_SHIFT) != 0u);
        return ended;
    }
    if (file && (shown->skin_adding == 0u) && (shown->tree[row].media_lit != 0u))
    {
        // a press on a selected file holds each of them for a drag, and the release selects it alone
        EMBED_CALL(skeletonview_parent_pressed, SkeletonviewCtx, .work = args->work, .at = row);
        return WORK_TAKEN;
    }
    const int noded = !file && (kind != REDDO2D_TREE_GROUP) && (kind != REDDO2D_TREE_FOLDER) &&
                      (kind != REDDO2D_TREE_VACANT) && (shown->skin_adding == 0u);
    if (noded && ((args->work->mods & (MOD_CONTROL | MOD_SHIFT)) != 0u))
    {
        const int adds = (args->work->mods & MOD_CONTROL) != 0u;
        unsigned int (*const change)(const R2dSkeletonEditorCfg *) =
            ((args->work->mods & MOD_SHIFT) != 0u) ? r2d_skeleton_tree.ranged : r2d_skeleton_tree.added;
        const unsigned int line = EMBED_CALL(change, R2dSkeletonEditorCfg, .at = row, .adds = adds);
        if (line == 0u)
        {
            return EMBED_CALL(skeletonview_deselected, SkeletonviewCtx, .work = args->work);
        }
        EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown->key, .line = line);
        EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = shown->key, .line = line);
        return WORK_CURSOR;
    }
    // a double press on Skins, Events or Animations makes a new one, as the first press selected the group
    const int grows = (shown->properties == R2D_SKELETON_PROPERTIES_SKINS) ||
                      (shown->properties == R2D_SKELETON_PROPERTIES_EVENTS) ||
                      (shown->properties == R2D_SKELETON_PROPERTIES_ANIMATIONS);
    if ((kind == REDDO2D_TREE_GROUP) && (row == shown->picked_row) && grows && (args->work->clicks >= 2u) &&
        (args->work->mods == 0u) && (shown->skin_adding == 0u))
    {
        WorkCfg press = *args->work;
        press.index = R2D_SKELETONVIEW_PROPERTIES;
        return EMBED_CALL(skeletonview_properties_press, SkeletonviewCtx, .work = &press, .shown = shown,
                          .laid = args->laid);
    }
    // a double press renames the node of the row, as the first press selected it
    if ((row < shown->rows) && (args->work->clicks >= 2u) && (args->work->mods == 0u) && (shown->skin_adding == 0u) &&
        ((shown->tree_edit.actions & (1u << R2D_SKELETON_TREE_RENAME)) != 0u))
    {
        return EMBED_CALL(skeletonview_tree_edit_begun, SkeletonviewCtx, .work = args->work, .shown = shown,
                          .at = R2D_SKELETON_TREE_RENAME);
    }
    // a row with no statement, a group or a file, ends the selection before it is the pick
    const int lineless = (row < shown->rows) && (shown->tree[row].line == 0u) && (shown->skin_adding == 0u) &&
                         (file || (kind == REDDO2D_TREE_GROUP) || (kind == REDDO2D_TREE_FOLDER));
    const unsigned int ended =
        lineless ? EMBED_CALL(skeletonview_selection_ended, SkeletonviewCtx, .shown = shown) : WORK_TAKEN;
    EMBED_CALL(r2d_skeleton_editor.tree_picked, R2dSkeletonEditorCfg, .at = row);
    if (lineless)
    {
        // a folder of slots or of constraints moves in their order
        const unsigned int records = (kind == REDDO2D_TREE_FOLDER) ? shown->tree[row].records : REDDO2D_NONE;
        const int constrained = records == REDDO2D_TREE_CONSTRAINT;
        if ((records == REDDO2D_TREE_DRAWN) || (constrained && (shown->mode == R2D_SKELETON_EDITOR_SETUP)))
        {
            EMBED_CALL(skeletonview_drawn_pressed, SkeletonviewCtx, .work = args->work, .shown = shown, .at = row);
        }
        else if (file || ((kind == REDDO2D_TREE_FOLDER) && !constrained))
        {
            EMBED_CALL(skeletonview_parent_pressed, SkeletonviewCtx, .work = args->work, .at = row);
        }
        return ended;
    }
    if ((row < shown->rows) && (shown->tree[row].kind == REDDO2D_TREE_PLACEHOLDER))
    {
        // a placeholder shares its line with its first attachment, which gives up the selection
        EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    }
    // the mode of Add to Skin takes each press on a row
    if (shown->skin_adding != 0u)
    {
        return EMBED_CALL(r2d_skeleton_editor.skin_linked, R2dSkeletonEditorCfg, .key = shown->key) ? WORK_EDITED
                                                                                                    : WORK_TAKEN;
    }
    if ((row >= shown->rows) || (shown->tree[row].line == 0u))
    {
        return WORK_TAKEN;
    }
    // a constraint right under its group moves in setup mode, and one under a skin does not
    unsigned int over = row;
    while ((over > 0u) && ((shown->tree[over].kind == REDDO2D_TREE_CONSTRAINT) ||
                           ((over != row) && (shown->tree[over].kind == REDDO2D_TREE_FOLDER))))
    {
        over -= 1u;
    }
    const int ordered =
        (over != row) && (shown->tree[over].kind == REDDO2D_TREE_GROUP) && (shown->mode == R2D_SKELETON_EDITOR_SETUP);
    // with the bones out, the slots stand in the draw order
    const int layered = (shown->tree[row].kind == REDDO2D_TREE_SLOT) &&
                        (((shown->tree_filter >> R2D_SKELETON_TREE_FILTER_BONES) & 1u) == 0u);
    if ((shown->tree[row].kind == REDDO2D_TREE_DRAWN) || ordered || layered)
    {
        EMBED_CALL(skeletonview_drawn_pressed, SkeletonviewCtx, .work = args->work, .shown = shown, .at = row);
    }
    if ((shown->tree[row].kind == REDDO2D_TREE_BONE) ||
        ((shown->tree[row].kind == REDDO2D_TREE_ATTACHMENT) && (shown->tree[row].clip == R2D_SKELETON_TREE_CLIP_ON)))
    {
        // a press alone selects the bone or the attachment alone
        EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        (void)EMBED_CALL(r2d_skeleton_bones.picked, R2dSkeletonEditorCfg, .line = shown->tree[row].line);
        EMBED_CALL(skeletonview_parent_pressed, SkeletonviewCtx, .work = args->work, .at = row);
    }
    else if (kind == REDDO2D_TREE_ATTACHMENT)
    {
        // an attachment that its `slot` does not show takes a drag to another `slot`
        EMBED_CALL(skeletonview_parent_pressed, SkeletonviewCtx, .work = args->work, .at = row);
    }
    if ((kind == REDDO2D_TREE_SKIN) || (kind == REDDO2D_TREE_EVENT) || (kind == REDDO2D_TREE_ANIMATION) ||
        (kind == REDDO2D_TREE_PLACEHOLDER) ||
        ((kind == REDDO2D_TREE_SLOT) && !layered && (shown->mode == R2D_SKELETON_EDITOR_SETUP)))
    {
        // A drag puts the record into another folder, and a `slot` on another bone. A skin takes copies of a dropped
        // skin or placeholder
        EMBED_CALL(skeletonview_parent_pressed, SkeletonviewCtx, .work = args->work, .at = row);
    }
    (void)EMBED_CALL(r2d_skeleton_editor.animated, R2dSkeletonEditorCfg, .at = row);
    EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown->key, .line = shown->tree[row].line);
    EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = shown->key, .line = shown->tree[row].line);
    return WORK_CURSOR;
}

int skeletonview_row_skin_draw(const SkeletonviewCtx *args)
{
    const R2dSkeletonTreeRow *const row = &args->shown->tree[args->at];
    int x = args->x;
    if (row->kind == REDDO2D_TREE_PLACEHOLDER)
    {
        const Rect button = EMBED_CALL(skeletonview_row_key, SkeletonviewCtx, .rect = args->rect);
        EMBED_CALL(skeletonview_dot_draw, SkeletonviewCtx, .work = args->work,
                   .rect = (Rect){x, button.y, button.width, button.height}, .at = R2D_SKELETON_TREE_DOT_SKIN);
        x += button.width +
             EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_GAP);
    }
    if (row->bone < args->shown->bone_look_count)
    {
        const R2dSkeletonBoneLook *const look = &args->shown->bone_looks[row->bone];
        const int side =
            EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = (int)R2D_SKELETONVIEW_ICON);
        EMBED_CALL(skeletonview_bone_icon_draw, SkeletonviewCtx, .work = args->work,
                   .rect = (Rect){x, args->rect.y, side, args->rect.height}, .text = look->icon,
                   .color = 0xff000000u | (look->color >> 8u));
        x +=
            side + EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_GAP);
    }
    x = EMBED_CALL(skeletonview_row_icon_draw, SkeletonviewCtx, .work = args->work, .shown = args->shown,
                   .rect = args->rect, .at = args->at, .x = x);
    const int pads =
        2 * EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_PAD);
    const int skinned = row->skin[0] != '\0';
    // the name of a skin placeholder that the filters take out stands before its attachment
    unsigned int over = args->at;
    while ((over > 0u) && (args->shown->tree[over].depth >= row->depth))
    {
        over -= 1u;
    }
    const R2dSkeletonTreeRow *const holder = &args->shown->tree[over];
    const int held = (holder->kind == REDDO2D_TREE_PLACEHOLDER) && (holder->out != 0u);
    // the path of the folder of a `slot` with its last slash
    char path[REDDO2D_CHAIN_BYTES];
    const int pathed = row->pathed != 0u;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = path, .src = pathed ? row->name : "", .cap = row->hidden + 1u);
    const char *const texts[6] = {holder->name, ":", row->skin, "/", "...", path};
    const int shown[6] = {held, held, skinned, skinned, row->elided != 0u, pathed};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        if (!shown[at])
        {
            continue;
        }
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = args->work, .rect = args->rect, .x = x,
                   .text = texts[at],
                   .length = EMBED_CALL(skeletonview_word_length, SkeletonviewCtx, .text = texts[at]),
                   .color = args->work->palette->text_2);
        x += EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = args->work, .text = texts[at]) - pads;
    }
    return x;
}
