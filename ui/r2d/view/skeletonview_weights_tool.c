// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_weights_tool.c: the Weights tool of the skeleton view, as Spine has it, in the viewport. A drag changes
// the weights of the selected vertices on the selected bones of the Weights pane. A press with no drag
// selects a vertex, a bone of the list or another attachment.
//
// While the tool is on, Overlay fills the triangles of the mesh with the colors of its bones, each by its weight. Pies
// draws a disc at each vertex, with a slice for the weight of each bone. The bones have the colors of the list, and a
// ring at the pointer shows the size of the brush. A vertex with more bones than Influence limit has a red ring round
// its disc
#include "skeletonview_internal.h"

#include "../../../includes/base/arith/arith.h"
#include "../../../includes/window/input_event.h"

// the radius of a disc at the scale 1, that of a selected vertex, and the greatest at any scale
#define PIE_RADIUS 5
#define PIE_RADIUS_LIT 8
#define PIE_RADIUS_MOST 40
// the cover of the overlay over the image, of 256
#define OVERLAY_COVER 176u
// one turn in radians
#define TURN 6.2831853f
// a triangle under this double area has no pixel
#define OVERLAY_LEAST 0.0001f

// the color of a bone that the list does not have, as another attachment of the selection has it not
#define TOOL_BONE_DIM 0xff505050u

// 1 where the list has the bone `bone` of the attachment `mesh` selected
static int tool_bone_picked(const R2dSkeletonWeightsShown *weights, const R2dSkeletonWeightsMesh *mesh,
                            unsigned int bone)
{
    const unsigned int place = mesh->place[bone];
    return (place != 0u) && (((weights->picks >> (place - 1u)) & 1ULL) != 0ULL);
}

// 1 where the bone `bone` of the attachment `mesh` shows its color. With Selected on, the other bones show black
static int tool_bone_shows(const R2dSkeletonWeightsShown *weights, const R2dSkeletonWeightsMesh *mesh,
                           unsigned int bone)
{
    return ((weights->checks & R2D_SKELETON_WEIGHTS_SELECTED) == 0u) || tool_bone_picked(weights, mesh, bone);
}

// the color of the bone `bone` of the attachment `mesh`, that of its place in the list
static Color tool_bone_color(const R2dSkeletonWeightsMesh *mesh, unsigned int bone)
{
    return (mesh->place[bone] != 0u) ? skeletonview_weights_color(mesh->place[bone] - 1u) : TOOL_BONE_DIM;
}

// the red, the green and the blue of the vertex `vertex`, each from 0 to 255: the colors of its bones by their weights
static void overlay_color(const R2dSkeletonWeightsShown *weights, const R2dSkeletonWeightsMesh *mesh,
                          unsigned int vertex, float *color)
{
    color[0] = 0.0f;
    color[1] = 0.0f;
    color[2] = 0.0f;
    for (unsigned int bone = 0u; bone < mesh->table->bones; bone += 1u)
    {
        const float weight = tool_bone_shows(weights, mesh, bone) ? mesh->table->weight[vertex][bone] : 0.0f;
        const Color own = tool_bone_color(mesh, bone);
        color[0] += weight * (float)RED_OF(own);
        color[1] += weight * (float)GREEN_OF(own);
        color[2] += weight * (float)BLUE_OF(own);
    }
}

// The pixel `under` with the color `red`, `green`, `blue` over it by OVERLAY_COVER. Two bytes of the pixel go in each
// product, 16 bits apart, and a byte by 256 stays inside its 16 bits
static Color overlay_mixed(Color under, unsigned int red, unsigned int green, unsigned int blue)
{
    const Color sides = ((red << 16u) | blue) * OVERLAY_COVER;
    const Color middle = green * OVERLAY_COVER;
    const Color own_sides = (under & 0x00ff00ffu) * (256u - OVERLAY_COVER);
    const Color own_middle = ((under >> 8u) & 0xffu) * (256u - OVERLAY_COVER);
    return (under & 0xff000000u) | (((sides + own_sides) >> 8u) & 0x00ff00ffu) | ((middle + own_middle) & 0x0000ff00u);
}

// A triangle of the overlay. First come the places of its corners in pixels, x and y, and the color of each. Then come
// the change of each color for a pixel to the right and for a pixel down
typedef struct
{
    float place[3][2];
    float color[3][3];
    float across[3];
    float down[3];
} OverlayTriangle;

// The change of the colors of the triangle over a pixel. 1, or 0 where the triangle has no area
static int overlay_sloped(OverlayTriangle *triangle)
{
    const float one_x = triangle->place[1][0] - triangle->place[0][0];
    const float one_y = triangle->place[1][1] - triangle->place[0][1];
    const float two_x = triangle->place[2][0] - triangle->place[0][0];
    const float two_y = triangle->place[2][1] - triangle->place[0][1];
    const float area = (one_x * two_y) - (two_x * one_y);
    if (arith_abs_f32(area) < OVERLAY_LEAST)
    {
        return 0;
    }
    for (unsigned int part = 0u; part < 3u; part += 1u)
    {
        const float one = triangle->color[1][part] - triangle->color[0][part];
        const float two = triangle->color[2][part] - triangle->color[0][part];
        triangle->across[part] = ((one * two_y) - (two * one_y)) / area;
        triangle->down[part] = ((two * one_x) - (one * two_x)) / area;
    }
    return 1;
}

// The ends of the row whose middle is at `middle` inside the triangle, into `ends`. A side that the row does not cross
// gives none
static void overlay_ends(const OverlayTriangle *triangle, float middle, float *ends)
{
    for (unsigned int side = 0u; side < 3u; side += 1u)
    {
        const float *const from = triangle->place[side];
        const float *const to = triangle->place[(side == 2u) ? 0u : (side + 1u)];
        // each corner is above the row or not, and thus a row through a corner crosses two sides
        if ((from[1] <= middle) == (to[1] <= middle))
        {
            continue;
        }
        const float x = from[0] + ((to[0] - from[0]) * ((middle - from[1]) / (to[1] - from[1])));
        ends[0] = arith_min_f32(ends[0], x);
        ends[1] = arith_max_f32(ends[1], x);
    }
}

// the triangle filled inside `clip`, which lies inside the raster
static void overlay_filled(const Raster *raster, const Rect *clip, const OverlayTriangle *triangle)
{
    const unsigned int pitch = EMBED_CALL(frame_buffer_raster_width.pitch, RasterWidthCfg, .width = raster->width);
    const float least =
        arith_min_f32(arith_min_f32(triangle->place[0][1], triangle->place[1][1]), triangle->place[2][1]);
    const float most =
        arith_max_f32(arith_max_f32(triangle->place[0][1], triangle->place[1][1]), triangle->place[2][1]);
    // the clamp puts the rows inside the clip, far inside an int
    const int first = (int)arith_clamp_f32(least - 1.0f, (float)clip->y, (float)(clip->y + clip->height));
    const int last = (int)arith_clamp_f32(most + 1.0f, (float)clip->y, (float)(clip->y + clip->height));
    for (int row = first; row < last; row += 1)
    {
        const float middle = (float)row + 0.5f;
        float ends[2] = {(float)(clip->x + clip->width), (float)clip->x};
        overlay_ends(triangle, middle, ends);
        // a pixel belongs to the triangle that has its middle, and thus two triangles share no pixel
        const float right = (float)(clip->x + clip->width);
        const int from = (int)arith_ceil_f32(arith_clamp_f32(ends[0] - 0.5f, (float)clip->x, right));
        const int to = (int)arith_ceil_f32(arith_clamp_f32(ends[1] - 0.5f, (float)clip->x, right));
        const float across = ((float)from + 0.5f) - triangle->place[0][0];
        const float down = middle - triangle->place[0][1];
        int part[3];
        int step[3];
        for (unsigned int at = 0u; at < 3u; at += 1u)
        {
            const float start = triangle->color[0][at] + (across * triangle->across[at]) + (down * triangle->down[at]);
            const float end = start + ((float)(to - from) * triangle->across[at]);
            // A color is from 0 to 255 in 16.16, and the half keeps a small error from a value below 0. The step comes
            // from the two ends of the row, and thus it stays inside 255 for each pixel
            const float held = arith_clamp_f32(start, 0.0f, 255.0f);
            const float held_end = arith_clamp_f32(end, 0.0f, 255.0f);
            part[at] = (int)(held * 65536.0f) + 0x7fff;
            step[at] = (to > from) ? (int)(((held_end - held) * 65536.0f) / (float)(to - from)) : 0;
        }
        // the row and the columns are inside the raster, and so not negative
        Color *const pixels = raster->pixels + ((embed_word)row * pitch);
        for (int x = from; x < to; x += 1)
        {
            // each part is from 0 to 255.5 in 16.16, and its shift is a byte
            pixels[x] = overlay_mixed(pixels[x], (unsigned int)part[0] >> 16u, (unsigned int)part[1] >> 16u,
                                      (unsigned int)part[2] >> 16u);
            part[0] += step[0];
            part[1] += step[1];
            part[2] += step[2];
        }
    }
}

// the outline of the attachment `mesh` on show with as many vertices as its table, or EMBED_NULL
static const Reddo2dBakeOutline *tool_outline(const SkeletonviewCtx *args, const R2dSkeletonWeightsMesh *mesh)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    const Reddo2dBakeOutline *found = EMBED_NULL;
    for (unsigned int at = 0u; at < shown->outline_count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &shown->outlines[at];
        const int own = (outline->attachment != REDDO2D_NONE) && (outline->slot == mesh->slot) &&
                        (outline->type != REDDO2D_ATTACHMENT_REGION) && (outline->count == mesh->table->vertices);
        found = own ? outline : found;
    }
    return found;
}

// the overlay of the attachment `mesh`
static void overlay_draw(const SkeletonviewCtx *args, const R2dSkeletonWeightsMesh *mesh)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    const SkeletonviewLaid *const laid = args->laid;
    const Reddo2dBakeOutline *const outline = tool_outline(args, mesh);
    if (outline == EMBED_NULL)
    {
        return;
    }
    const Raster *const raster = args->work->raster;
    // the sides of a raster are a few thousand pixels
    const Rect whole = {0, 0, (int)raster->width, (int)raster->height};
    const Rect clip = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = whole, .other = laid->viewport);
    const float *const places = shown->outline_places + (2u * outline->first);
    for (unsigned int wire = 0u; wire < shown->wire_count; wire += 1u)
    {
        const R2dSkeletonWire *const own = &shown->wires[wire];
        const int fills = (own->attachment == outline->attachment) && (own->vertices == outline->count);
        for (unsigned int at = 0u; fills && (at < own->triangles); at += 1u)
        {
            OverlayTriangle triangle;
            for (unsigned int corner = 0u; corner < 3u; corner += 1u)
            {
                const unsigned int vertex = own->triangle[(3u * at) + corner];
                // the place of a vertex on the screen is a few thousand pixels, far inside a float
                triangle.place[corner][0] = (float)EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid,
                                                              .place = places[2u * vertex], .start = laid->box.x);
                triangle.place[corner][1] =
                    (float)EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid,
                                      .place = places[(2u * vertex) + 1u], .start = laid->box.y);
                overlay_color(&shown->weights, mesh, vertex, triangle.color[corner]);
            }
            if (overlay_sloped(&triangle))
            {
                overlay_filled(raster, &clip, &triangle);
            }
        }
    }
}

void skeletonview_weights_overlay_draw(const SkeletonviewCtx *args)
{
    const R2dSkeletonWeightsShown *const weights = &args->shown->weights;
    const int fills = (weights->checks & R2D_SKELETON_WEIGHTS_OVERLAY) != 0u;
    for (unsigned int at = 0u; fills && (at < weights->meshes); at += 1u)
    {
        overlay_draw(args, &weights->mesh[at]);
    }
}

// The turns of the pixels of a disc of the radius `radius`. Each is the share of a turn from the top of the disc to the
// pixel, clockwise. The middle of the disc is at PIE_RADIUS_MOST
typedef struct
{
    int radius;
    float turn[(2 * PIE_RADIUS_MOST) + 1][(2 * PIE_RADIUS_MOST) + 1];
} PieTurns;

static void pie_turns_read(PieTurns *turns)
{
    for (int down = -turns->radius; down <= turns->radius; down += 1)
    {
        for (int across = -turns->radius; across <= turns->radius; across += 1)
        {
            const float turn = arith_atan2_f32((float)across, (float)-down) / TURN;
            turns->turn[down + PIE_RADIUS_MOST][across + PIE_RADIUS_MOST] = (turn < 0.0f) ? (turn + 1.0f) : turn;
        }
    }
}

// 1 where the vertex `vertex` has weights on more bones than Influence limit
static int pie_over(const R2dSkeletonWeightsShown *weights, const R2dSkeletonWeightsMesh *mesh, unsigned int vertex)
{
    unsigned int count = 0u;
    for (unsigned int bone = 0u; bone < mesh->table->bones; bone += 1u)
    {
        count += (mesh->table->weight[vertex][bone] > 0.0f) ? 1u : 0u;
    }
    return count > weights->limit;
}

// The disc of a vertex: the attachment and its vertex, its middle on the raster, and its radius
typedef struct
{
    const R2dSkeletonWeightsMesh *mesh;
    unsigned int vertex;
    int x;
    int y;
    int radius;
} Pie;

static void pie_draw(const SkeletonviewCtx *args, const PieTurns *turns, const Pie *pie)
{
    const R2dSkeletonWeightsMesh *const mesh = pie->mesh;
    const unsigned int vertex = pie->vertex;
    const int radius = pie->radius;
    const R2dSkeletonWeightsShown *const weights = &args->shown->weights;
    const Raster *const raster = args->work->raster;
    const Rect whole = {0, 0, (int)raster->width, (int)raster->height};
    const Rect clip = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = whole, .other = args->laid->viewport);
    const unsigned int pitch = EMBED_CALL(frame_buffer_raster_width.pitch, RasterWidthCfg, .width = raster->width);
    // the ring round the disc keeps it apart from the overlay, and that of a problem is one pixel wider
    const int over = pie_over(weights, mesh, vertex);
    const Color ring = over ? args->work->palette->fail : args->work->palette->well;
    const int inner = radius - (over ? 2 : 1);
    for (int down = -radius; down <= radius; down += 1)
    {
        for (int across = -radius; across <= radius; across += 1)
        {
            const int far = (down * down) + (across * across);
            const int column = pie->x + across;
            const int row = pie->y + down;
            const int inside = (column >= clip.x) && (column < (clip.x + clip.width)) && (row >= clip.y) &&
                               (row < (clip.y + clip.height)) && (far <= (radius * radius));
            if (!inside)
            {
                continue;
            }
            const float turn = turns->turn[down + PIE_RADIUS_MOST][across + PIE_RADIUS_MOST];
            // the slice of a bone starts where the slices of the bones before it end
            float end = 0.0f;
            Color color = args->work->palette->well;
            for (unsigned int bone = 0u; bone < mesh->table->bones; bone += 1u)
            {
                const float start = end;
                end += mesh->table->weight[vertex][bone];
                color = ((turn >= start) && (turn < end)) ? tool_bone_color(mesh, bone) : color;
            }
            const int edge = far > (inner * inner);
            raster->pixels[((embed_word)row * pitch) + (embed_word)column] = edge ? ring : color;
        }
    }
}

// 1 where the vertex `vertex` shows its disc. With Selected on, that is a selected vertex, one with a weight on a
// selected bone, or one past Influence limit
static int pie_shows(const R2dSkeletonWeightsShown *weights, const R2dSkeletonWeightsMesh *mesh, unsigned int vertex,
                     int lit)
{
    int shows = lit || ((weights->checks & R2D_SKELETON_WEIGHTS_SELECTED) == 0u) || pie_over(weights, mesh, vertex);
    for (unsigned int bone = 0u; !shows && (bone < mesh->table->bones); bone += 1u)
    {
        shows = tool_bone_picked(weights, mesh, bone) && (mesh->table->weight[vertex][bone] > 0.0f);
    }
    return shows;
}

// the ring at the pointer that shows the size of the brush, and inside it the size with the whole strength
static void brush_draw(const SkeletonviewCtx *args)
{
    const R2dSkeletonWeightsShown *const weights = &args->shown->weights;
    if ((weights->brush == R2D_SKELETON_WEIGHTS_DIRECT) || !weights->pointing)
    {
        return;
    }
    const float inner = weights->radius * (1.0f - weights->sliders[R2D_SKELETON_WEIGHTS_FEATHER]);
    skeletonview_ring_draw(args, weights->pointer, weights->radius, args->work->palette->text);
    skeletonview_ring_draw(args, weights->pointer, inner, args->work->palette->text_3);
}

// the discs of the vertices of the attachment `mesh`
static void pies_draw(const SkeletonviewCtx *args, const R2dSkeletonWeightsMesh *mesh)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    const SkeletonviewLaid *const laid = args->laid;
    const Reddo2dBakeOutline *const outline = tool_outline(args, mesh);
    if (outline == EMBED_NULL)
    {
        return;
    }
    const int own = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = PIE_RADIUS);
    const int large = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = PIE_RADIUS_LIT);
    PieTurns turns = {.radius = (large < PIE_RADIUS_MOST) ? large : PIE_RADIUS_MOST};
    pie_turns_read(&turns);
    const float *const places = shown->outline_places + (2u * outline->first);
    for (unsigned int vertex = 0u; vertex < outline->count; vertex += 1u)
    {
        const int lit = R2D_SKELETONVIEW_VERTEX_BIT(mesh->vertex_picks, vertex);
        if (!pie_shows(&shown->weights, mesh, vertex, lit))
        {
            continue;
        }
        const int x = EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = places[2u * vertex],
                                 .start = laid->box.x);
        const int y = EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid,
                                 .place = places[(2u * vertex) + 1u], .start = laid->box.y);
        const Pie pie = {mesh, vertex, x, y, (lit || (own > turns.radius)) ? turns.radius : own};
        pie_draw(args, &turns, &pie);
    }
}

// The vertices of the attachment `mesh` with no disc, each as a mark. The viewport draws those of the first attachment
static void marks_draw(const SkeletonviewCtx *args, const R2dSkeletonWeightsMesh *mesh)
{
    const Reddo2dBakeOutline *const outline = tool_outline(args, mesh);
    if (outline == EMBED_NULL)
    {
        return;
    }
    const int half = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = 3);
    for (unsigned int vertex = 0u; vertex < outline->count; vertex += 1u)
    {
        const int lit = R2D_SKELETONVIEW_VERTEX_BIT(mesh->vertex_picks, vertex);
        skeletonview_frame_mark(args, args->shown->outline_places + (2u * outline->first), vertex, half,
                                lit ? args->work->palette->signal : args->work->palette->text_3);
    }
}

void skeletonview_weights_pies_draw(const SkeletonviewCtx *args)
{
    const R2dSkeletonWeightsShown *const weights = &args->shown->weights;
    if (weights->meshes == 0u)
    {
        return;
    }
    const int pies = (weights->checks & R2D_SKELETON_WEIGHTS_PIES) != 0u;
    for (unsigned int at = 0u; at < weights->meshes; at += 1u)
    {
        if (pies)
        {
            pies_draw(args, &weights->mesh[at]);
        }
        else if (at != 0u)
        {
            marks_draw(args, &weights->mesh[at]);
        }
    }
    brush_draw(args);
}

unsigned int skeletonview_weights_tool_press(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewPlace place = EMBED_CALL(skeletonview_place, SkeletonviewCtx, .work = work, .laid = args->laid);
    EMBED_CALL(r2d_skeleton_weights.begun, R2dSkeletonEditorCfg, .key = args->shown->key, .x = place.x, .y = place.y,
               .grip = place.grip, .adds = (work->mods & MOD_CONTROL) != 0u, .flips = (work->mods & MOD_ALT) != 0u,
               .keep = ((work->mods & MOD_SHIFT) != 0u) ? REDDO2D_EDIT_ANGLE : 0u);
    return WORK_TAKEN;
}

unsigned int skeletonview_weights_stroked(const SkeletonviewCtx *args)
{
    if (args->shown->weights.stroke == 0u)
    {
        return WORK_PASSED;
    }
    const SkeletonviewPlace place =
        EMBED_CALL(skeletonview_place, SkeletonviewCtx, .work = args->work, .laid = args->laid);
    const unsigned int stroked =
        EMBED_CALL(r2d_skeleton_weights.stroked, R2dSkeletonEditorCfg, .key = args->shown->key, .x = place.x,
                   .y = place.y, .keep = ((args->work->mods & MOD_SHIFT) != 0u) ? REDDO2D_EDIT_ANGLE : 0u);
    if (stroked == R2D_SKELETON_WEIGHTS_BOXES)
    {
        // the box takes this move and the next ones
        return WORK_PASSED;
    }
    return (stroked == R2D_SKELETON_WEIGHTS_WRITES) ? WORK_EDITED : WORK_TAKEN;
}

void skeletonview_weights_clicked(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    if ((shown->weights.stroke == 0u) ||
        EMBED_CALL(r2d_skeleton_weights.clicked, R2dSkeletonEditorCfg, .key = shown->key))
    {
        return;
    }
    const float x = shown->weights.press[0];
    const float y = shown->weights.press[1];
    const float grip = shown->weights.press[2];
    // with `adds`, the two find the attachment and change no selection
    unsigned long long line = EMBED_CALL(r2d_skeleton_vertices.pressed, R2dSkeletonEditorCfg, .key = shown->key, .x = x,
                                         .y = y, .grip = grip, .adds = 1, .at = 1u);
    line = (line != 0ULL) ? line
                          : EMBED_CALL(r2d_skeleton_vertices.imaged, R2dSkeletonEditorCfg, .key = shown->key, .x = x,
                                       .y = y, .grip = grip, .adds = 1);
    line = (line != 0ULL) ? line
                          : EMBED_CALL(r2d_skeleton_editor.press, R2dSkeletonEditorCfg, .x = x, .y = y, .grip = grip);
    (void)EMBED_CALL(r2d_skeleton_weights.emptied, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    if (line != 0ULL)
    {
        EMBED_CALL(skeletonview_weights_line_shown, SkeletonviewCtx, .shown = shown, .line = line);
    }
}

unsigned int skeletonview_weights_key(const SkeletonviewCtx *args)
{
    R2dSkeletonEditorShown shown;
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
    // the keys of the tool work over the viewport, and in animate mode the Dopesheet has them elsewhere
    const int over = (shown.mode != R2D_SKELETON_EDITOR_ANIMATE) || shown.pointed;
    if ((shown.weights.table == EMBED_NULL) || !over)
    {
        return WORK_PASSED;
    }
    const char *const name = args->work->name;
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = "Mod+A", .cap = 16ULL))
    {
        EMBED_CALL(r2d_skeleton_weights.all, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = "Mod+C", .cap = 16ULL) &&
        EMBED_CALL(r2d_skeleton_weights.copied, R2dSkeletonEditorCfg, .key = EMBED_NULL))
    {
        return WORK_TAKEN;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = "Mod+V", .cap = 16ULL))
    {
        const int pasted = EMBED_CALL(r2d_skeleton_weights.pasted, R2dSkeletonEditorCfg, .key = shown.key);
        return (pasted == 0) ? WORK_PASSED : ((pasted == 2) ? WORK_EDITED : WORK_TAKEN);
    }
    return WORK_PASSED;
}
