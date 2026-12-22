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
// The selected outline draws a mark on each vertex, and a path draws a line from each knot to its handles. A knot has
// a larger mark than a handle, and a selected vertex draws in the color of a selection. Closed and Constant Speed of
// Spine stand at the foot of the tree while a path is the selection. New Skin stands there after a press on the group
// Skins, and New Skin Placeholder after a press on a `slot`. With a skin active, a bone or a constraint has Add to
// Skin, and one under the skin has Remove. While New makes the path again, its knots draw in place of the outline of
// the path
#include "skeletonview_internal.h"

// the straight lines of each curve of a path, enough for a smooth curve at the zoom of the viewport
#define OUTLINES_STEPS 16u

// a color 0xRRGGBBAA of an attachment as a color of the raster, alpha first
static Color outlines_color(unsigned int color)
{
    return (Color)((color >> 8u) | (color << 24u));
}

// the line from the place x0, y0 to the place x1, y1 of the frame, in the color `color`
static void outlines_line(const SkeletonviewCtx *args, float x0, float y0, float x1, float y1, Color color)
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
        outlines_line(args, last_x, last_y, x, y, color);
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
            outlines_line(args, own[2u * at], own[(2u * at) + 1u], own[2u * next], own[(2u * next) + 1u], color);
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

// The properties under the tree for each set of R2D_SKELETON_PROPERTIES_*, as Spine names them, and the count of each.
// A path has Edit Path, then the keys of R2D_SKELETON_SHAPE_*. The group Skins has New Skin, and a `slot` has New Skin
// Placeholder. A skin has Duplicate. A `boundingbox` and a clip have their own edit, then the words of an attachment
// while Set Parent can take them. A bone and a `slot` have the new `boundingbox` in setup mode
#define OUTLINES_PROPERTY_SETS 11u
static const char *const s_property_words[OUTLINES_PROPERTY_SETS][R2D_SKELETONVIEW_PROPERTY_WORDS] = {
    {"", "", ""},
    {"Edit Path", "Closed", "Constant Speed"},
    {"New Skin", "", ""},
    {"New Skin Placeholder", "New Bounding Box", ""},
    {"Add to Skin", "New Bounding Box", ""},
    {"Remove", "", ""},
    {"Duplicate", "", ""},
    {"Set Parent", "New Skin Placeholder", ""},
    {"Edit Bounding Box", "Set Parent", "New Skin Placeholder"},
    {"Edit Clipping", "Set Parent", "New Skin Placeholder"},
    {"New Bounding Box", "", ""}};
static const unsigned int s_property_counts[OUTLINES_PROPERTY_SETS] = {
    0u, R2D_SKELETONVIEW_PROPERTY_WORDS, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u};
_Static_assert((R2D_SKELETONVIEW_PROPERTY_WORDS == (1u + R2D_SKELETON_SHAPE_KEYS)) &&
                   (R2D_SKELETON_PROPERTIES_BONE < OUTLINES_PROPERTY_SETS),
               "skeletonview_outlines.c: Edit Path comes before a word for each key of a path, and each set has words");

// the set of the properties of `shown`, the set with no words for a set past the table
static unsigned int outlines_property_set(const R2dSkeletonEditorShown *shown)
{
    return (shown->properties < OUTLINES_PROPERTY_SETS) ? shown->properties : R2D_SKELETON_PROPERTIES_NONE;
}

// 1 where the set `set` is that of a `boundingbox` or of a clip
static unsigned int outlines_property_polygon(unsigned int set)
{
    return (unsigned int)((set == R2D_SKELETON_PROPERTIES_BOUNDINGBOX) || (set == R2D_SKELETON_PROPERTIES_CLIPPING));
}

// the count of the words of the set of `shown`
static unsigned int outlines_property_count(const R2dSkeletonEditorShown *shown)
{
    const unsigned int set = outlines_property_set(shown);
    const int parents = (outlines_property_polygon(set) != 0u) && (shown->parent_offered != 0u);
    // the new `boundingbox` comes after the word of a `slot` and after Add to Skin
    const int boxes =
        ((set == R2D_SKELETON_PROPERTIES_SLOT) || (set == R2D_SKELETON_PROPERTIES_LINK)) && (shown->box_offered != 0u);
    return parents ? R2D_SKELETONVIEW_PROPERTY_WORDS : (s_property_counts[set] + (boxes ? 1u : 0u));
}

// The mark of the vertex `vertex` of `places`, a square `half` pixels to each side of it, in the color `color`
static void outlines_mark(const SkeletonviewCtx *args, const float *places, unsigned int vertex, int half, Color color)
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
        outlines_line(args, x, y, own[2u * (knot - 1u)], own[(2u * (knot - 1u)) + 1u], color);
        outlines_line(args, x, y, own[2u * (knot + 1u)], own[(2u * (knot + 1u)) + 1u], color);
    }
    const int knot_half = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = 3);
    const int handle_half = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = 2);
    for (unsigned int vertex = 0u; (vertex < outline->count) && (vertex < REDDO2D_EDIT_VERTICES); vertex += 1u)
    {
        const int lit = ((shown->vertex_picks[vertex / 64u] >> (vertex % 64u)) & 1ULL) != 0ULL;
        const int knot = !path || ((vertex % 3u) == 1u);
        outlines_mark(args, own, vertex, knot ? knot_half : handle_half, lit ? picked : color);
    }
}

void skeletonview_outlines_draw(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    // the places that the editor holds take the place of the outline of the selection
    const int renewed = shown->shape_places != NULL;
    for (unsigned int at = 0u; at < shown->outline_count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &shown->outlines[at];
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
    for (unsigned int at = 0u; (shown->vertex_picks != NULL) && !renewed && (at < shown->outline_count); at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &shown->outlines[at];
        if ((outline->slot == shown->shape_slot) && (outline->attachment != REDDO2D_NONE))
        {
            outlines_vertices(args, outline, shown->outline_places);
        }
    }
}

void skeletonview_properties_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const unsigned int set = outlines_property_set(args->shown);
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const unsigned int count = outlines_property_count(args->shown);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    // a word past the right edge of the Inspector begins a row under the words before it
    int places[R2D_SKELETONVIEW_PROPERTY_WORDS] = {0};
    int widths[R2D_SKELETONVIEW_PROPERTY_WORDS] = {0};
    int rows[R2D_SKELETONVIEW_PROPERTY_WORDS] = {0};
    int row = 0;
    int place = pad;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        widths[at] =
            EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_property_words[set][at]);
        const int breaks = (at != 0u) && ((place + widths[at]) > laid->inspector.width);
        row += breaks;
        place = breaks ? pad : place;
        places[at] = place;
        rows[at] = row;
        place += widths[at] + gap;
    }
    const int high = (row + 1) * bar;
    const int room = ((count != 0u) && (laid->inspector.height >= (high + bar))) ? high : 0;
    // the name of the selected row stands over the words
    laid->properties_bar = (Rect){laid->inspector.x, laid->inspector.y + bar, laid->inspector.width, room};
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_PROPERTY_WORDS; at += 1u)
    {
        laid->properties[at] = (Rect){laid->inspector.x + places[at], laid->properties_bar.y + gap + (rows[at] * bar),
                                      (room != 0) ? widths[at] : 0, (room != 0) ? (bar - (2 * gap)) : 0};
    }
}

// The name of the row of the selection, over the words of the Inspector. It is the picked row, or the first record
// whose statement holds the cursor of the text. No name shows where there is no selection
static void outlines_name_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Rect room = args->laid->inspector;
    const R2dSkeletonEditorShown *const shown = args->shown;
    unsigned int at = (shown->picked_row != REDDO2D_NONE) ? shown->picked_row : 0u;
    while ((shown->picked_row == REDDO2D_NONE) && (at < shown->rows) &&
           ((shown->tree[at].kind == REDDO2D_TREE_GROUP) || (shown->tree[at].line == 0u) ||
            ((unsigned long long)shown->tree[at].line != args->lit)))
    {
        at += 1u;
    }
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    if ((at >= shown->rows) || (room.height < bar))
    {
        return;
    }
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = (Rect){room.x, room.y, room.width, bar},
               .x = room.x +
                    EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = 2 * R2D_SKELETONVIEW_PAD),
               .text = shown->tree[at].name,
               .length =
                   EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = shown->tree[at].name, .cap = REDDO2D_CHAIN_BYTES),
               .color = work->palette->text);
}

void skeletonview_properties_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    outlines_name_draw(args);
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid->properties_bar))
    {
        return;
    }
    const Rect bar = laid->properties_bar;
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (Rect){bar.x, bar.y, bar.width, 1},
               .color = work->palette->line);
    const unsigned int set = outlines_property_set(args->shown);
    const int path = set == R2D_SKELETON_PROPERTIES_PATH;
    // Add to Skin and Set Parent are lit while their modes are on
    const unsigned int parents = (set == R2D_SKELETON_PROPERTIES_ATTACHMENT) ? args->shown->parenting : 0u;
    const unsigned int first = (set == R2D_SKELETON_PROPERTIES_LINK) ? args->shown->skin_adding : parents;
    const int polygon = outlines_property_polygon(set) != 0u;
    const unsigned int second = polygon ? args->shown->parenting : 0u;
    const unsigned int on[R2D_SKELETONVIEW_PROPERTY_WORDS] = {(path || polygon) ? args->shown->path_editing : first,
                                                              path ? args->shown->shape_closed : second,
                                                              path ? args->shown->shape_constant : 0u};
    for (unsigned int at = 0u; at < outlines_property_count(args->shown); at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->properties[at],
                   .text = s_property_words[set][at], .lit = (unsigned long long)on[at]);
    }
}

// The button `at` of R2D_SKELETON_TREE_DOT_* in `rect`. The skin icon of Spine stands in the color of a text of the
// second rank. The visibility dot of a skin is a square in the line color, filled in the text color where it is on
void skeletonview_dot_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    // the side of a row button is far inside an int and stays positive at any scale
    const RasterMask *const icon = ((args->at == R2D_SKELETON_TREE_DOT_SKIN) && (work->icons != NULL))
                                       ? EMBED_CALL(window_icons.icon, IconsCfg, .icons = work->icons, .name = "skin",
                                                    .size = (unsigned int)args->rect.width,
                                                    .stroke = ICON_STROKE * (float)args->rect.width / ICON_UNITS)
                                       : NULL;
    if (args->at == R2D_SKELETON_TREE_DOT_SKIN)
    {
        if (icon != NULL)
        {
            EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = work->raster, .mask_bits = icon,
                       .x = args->rect.x, .y = args->rect.y, .color = palette->text_2, .clip = args->rect);
        }
        return;
    }
    const int side = args->rect.width / 2;
    const int inset = (args->rect.width - side) / 2;
    const Rect dot = {args->rect.x + inset, args->rect.y + inset, side, side};
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = dot, .color = palette->line);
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
        (void)EMBED_CALL(r2d_skeleton_editor.skinned, R2dSkeletonEditorCfg, .at = row);
        return WORK_TAKEN;
    }
    return EMBED_CALL(r2d_skeleton_key.deformed, R2dSkeletonEditorCfg, .key = shown->key, .at = row) ? WORK_EDITED
                                                                                                     : WORK_TAKEN;
}

unsigned int skeletonview_row_press(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    const unsigned int row = args->at;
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
    EMBED_CALL(r2d_skeleton_editor.tree_picked, R2dSkeletonEditorCfg, .at = row);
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
    (void)EMBED_CALL(r2d_skeleton_editor.animated, R2dSkeletonEditorCfg, .at = row);
    EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = shown->key, .line = shown->tree[row].line);
    EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown->key, .line = shown->tree[row].line);
    return WORK_CURSOR;
}

unsigned int skeletonview_properties_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    const unsigned int set = outlines_property_set(args->shown);
    if ((index < R2D_SKELETONVIEW_PROPERTIES) ||
        (index >= (R2D_SKELETONVIEW_PROPERTIES + outlines_property_count(args->shown))))
    {
        return ((index >= R2D_SKELETONVIEW_PROPERTIES) &&
                (index < (R2D_SKELETONVIEW_PROPERTIES + R2D_SKELETONVIEW_PROPERTY_WORDS)))
                   ? WORK_TAKEN
                   : WORK_PASSED;
    }
    const int second = (index != R2D_SKELETONVIEW_PROPERTIES) &&
                       ((set == R2D_SKELETON_PROPERTIES_SLOT) || (set == R2D_SKELETON_PROPERTIES_LINK));
    if (second || (set == R2D_SKELETON_PROPERTIES_BONE))
    {
        const unsigned int made = EMBED_CALL(r2d_skeleton_paths.made, R2dSkeletonEditorCfg, .key = args->shown->key);
        if (made != 0u)
        {
            EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = args->shown->key, .line = made);
        }
        return (made != 0u) ? WORK_EDITED : WORK_TAKEN;
    }
    if ((set == R2D_SKELETON_PROPERTIES_LINK) || (set == R2D_SKELETON_PROPERTIES_UNLINK))
    {
        const int edited =
            (set == R2D_SKELETON_PROPERTIES_LINK)
                ? EMBED_CALL(r2d_skeleton_editor.skin_added, R2dSkeletonEditorCfg, .key = args->shown->key)
                : EMBED_CALL(r2d_skeleton_editor.skin_removed, R2dSkeletonEditorCfg, .key = args->shown->key);
        return edited ? WORK_EDITED : WORK_TAKEN;
    }
    // Set Parent and New Skin Placeholder come after the edit of a polygon
    const unsigned int parent = R2D_SKELETONVIEW_PROPERTIES + outlines_property_polygon(set);
    const int parents = (set == R2D_SKELETON_PROPERTIES_ATTACHMENT) || (outlines_property_polygon(set) != 0u);
    if (parents && (index > parent))
    {
        const unsigned int moved = EMBED_CALL(r2d_skeleton_parent.made, R2dSkeletonEditorCfg, .key = args->shown->key);
        if (moved != 0u)
        {
            EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = args->shown->key, .line = moved);
        }
        return (moved != 0u) ? WORK_EDITED : WORK_TAKEN;
    }
    if (parents && (index == parent))
    {
        EMBED_CALL(r2d_skeleton_parent.turned, R2dSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    if (set == R2D_SKELETON_PROPERTIES_SKIN)
    {
        (void)EMBED_CALL(r2d_skeleton_duplicate.opened, R2dSkeletonEditorCfg, .key = args->shown->key);
        return WORK_TAKEN;
    }
    // New Skin and New Skin Placeholder put the cursor on the new statement
    if ((set == R2D_SKELETON_PROPERTIES_SKINS) || (set == R2D_SKELETON_PROPERTIES_SLOT))
    {
        const unsigned int line =
            (set == R2D_SKELETON_PROPERTIES_SKINS)
                ? EMBED_CALL(r2d_skeleton_editor.skin_made, R2dSkeletonEditorCfg, .key = args->shown->key)
                : EMBED_CALL(r2d_skeleton_editor.placeholder_made, R2dSkeletonEditorCfg, .key = args->shown->key);
        if (line != 0u)
        {
            EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = args->shown->key, .line = line);
        }
        return (line != 0u) ? WORK_EDITED : WORK_TAKEN;
    }
    if (index == R2D_SKELETONVIEW_PROPERTIES)
    {
        EMBED_CALL(r2d_skeleton_paths.turned, R2dSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    return EMBED_CALL(r2d_skeleton_vertices.keyed, R2dSkeletonEditorCfg, .key = args->shown->key,
                      .at = index - R2D_SKELETONVIEW_PROPERTIES - 1u)
               ? WORK_EDITED
               : WORK_TAKEN;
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
    const int pads =
        2 * EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_PAD);
    const int skinned = row->skin[0] != '\0';
    const char *const texts[3] = {row->skin, "/", "..."};
    const int shown[3] = {skinned, skinned, row->hidden != 0u};
    for (unsigned int at = 0u; at < 3u; at += 1u)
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
