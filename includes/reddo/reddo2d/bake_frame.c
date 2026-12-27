// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bake_frame.c: the draw of one frame of a bake. The pose comes at the time of the frame. Each `slot` in the draw order
// then paints the region of its attachment into a clear layer. The paint goes through the matrix of its bone and the
// place of the region. A mesh fills its triangles at the places of its vertices in the pose, from its image.
//
// A clip keeps the part of each layer inside its polygon, from its `slot` to its `end` `slot`, as the clipper of Spine
// keeps it. The tint and the blend of the `slot` take the layer into the frame through the blend row of the compositor.
//
// Each frame starts from a copy of the setup pose. The layer, the frame and the cover start clear. A paint, a clip
// and a trim each clear only the box that they covered. The blend works only in the box of its layer. Each place of
// the pose goes into the pixels of the frame times the scale of the bake.
//
// The trim then finds the covered box of the frame. The digest of the pixels of the box goes on the frame, and the pack
// finds frames with the same pixels by it. The pack then draws the frame again onto its page. A live skeleton paints
// no region. Its frame keeps the joints of its pose instead (bake_live.c).
//
// The normals and the masks of the art go into frames of their own, by the cover of each layer (bake_companion.c)
#include "../../base/arith/arith.h"
#include "../../platform/platform_pool.h"
#include "bake_internal.h"
#include "hull.h"
#include "memoria_operor/memoria_operor.h"

_Static_assert((REDDO2D_BLEND_NORMAL == COMPOSITOR_NORMAL) && (REDDO2D_BLEND_ADDITIVE == COMPOSITOR_ADDITIVE) &&
                   (REDDO2D_BLEND_MULTIPLY == COMPOSITOR_MULTIPLY) && (REDDO2D_BLEND_SCREEN == COMPOSITOR_SCREEN),
               "the blend codes of a slot must be the modes of the compositor");

VectorTransform bake_bone(const Bake *bake, const Reddo2dPoseBone *bone)
{
    const float scale = bake->scale;
    return (VectorTransform){.scale_x = bone->a * scale,
                             .skew_y = bone->c * scale,
                             .skew_x = bone->b * scale,
                             .scale_y = bone->d * scale,
                             .move_x = (bone->world_x * scale) + bake->move[0],
                             .move_y = (bone->world_y * scale) + bake->move[1]};
}

// a channel of 0 to 1 as a channel of 255, rounded
static embed_u32 frame_channel(float value)
{
    const float kept = arith_min_f32(arith_max_f32(value, 0.0f), 1.0f);
    // a value of 0 to 1 scaled to 255 fits a channel
    return (embed_u32)((kept * 255.0f) + 0.5f);
}

// The light color of a `slot` and its attachment, BGRA multiplied by its alpha. The tint is the color of the `slot`
// times the color of the attachment, as Spine takes it
embed_u32 bake_light(const Reddo2dPoseSlot *slot, const Reddo2dAttachment *attachment)
{
    // a color of an attachment is 32 bits in a double
    const embed_u32 color = (embed_u32)attachment->value[REDDO2D_ATTACHMENT_COLOR];
    const float alpha = slot->color[3] * ((float)(color & 0xffu) / 255.0f);
    const float red = slot->color[0] * ((float)((color >> 24u) & 0xffu) / 255.0f) * alpha;
    const float green = slot->color[1] * ((float)((color >> 16u) & 0xffu) / 255.0f) * alpha;
    const float blue = slot->color[2] * ((float)((color >> 8u) & 0xffu) / 255.0f) * alpha;
    return (frame_channel(alpha) << 24u) | (frame_channel(red) << 16u) | (frame_channel(green) << 8u) |
           frame_channel(blue);
}

// the dark color of a `slot` as BGR, COMPOSITOR_DARK_NONE where it has none
static embed_u32 frame_dark(const Reddo2dPoseSlot *slot)
{
    if (slot->has_dark == 0u)
    {
        return COMPOSITOR_DARK_NONE;
    }
    return (frame_channel(slot->dark[0]) << 16u) | (frame_channel(slot->dark[1]) << 8u) | frame_channel(slot->dark[2]);
}

// The vertices of the attachment of the `slot` `slot` in the pixels of the frame, into the places of the bake. They
// have the deform and the weights of the pose. The box of them that meets the frame goes into `reach`, as left, top,
// right and bottom. The answer is the count of the vertices
static unsigned int frame_vertices(Bake *bake, unsigned int slot, float *reach)
{
    const unsigned int vertices =
        EMBED_CALL(reddo2d_pose.vertices, Reddo2dPoseCfg, .pose_read = &bake->pose, .slot = slot,
                   .positions_out = bake->positions, .room = 2u * bake->measure->vertices);
    reach[0] = (float)bake->width;
    reach[1] = (float)bake->height;
    reach[2] = 0.0f;
    reach[3] = 0.0f;
    for (unsigned int place = 0u; place < (2u * vertices); place += 1u)
    {
        // the places go x then y
        const unsigned int side = place % 2u;
        bake->positions[place] = (bake->positions[place] * bake->scale) + bake->move[side];
        reach[side] = arith_min_f32(reach[side], bake->positions[place]);
        reach[side + 2u] = arith_max_f32(reach[side + 2u], bake->positions[place]);
    }
    return vertices;
}

// a place across or down kept inside 0 to `side`, as a whole pixel
static unsigned int frame_kept(float place, unsigned int side)
{
    const float kept = arith_min_f32(arith_max_f32(place, 0.0f), (float)side);
    // a place inside a frame fits an unsigned int
    return (unsigned int)kept;
}

// the corners of the convex hull of the `count` vertices of the bake put on the points of its clip. The answer is their
// count
static unsigned int frame_hull(const Bake *bake, unsigned int count)
{
    const unsigned int first =
        EMBED_CALL(reddo2d_hull.first, Reddo2dHullCfg, .places_read = bake->positions, .count = count);
    unsigned int at = first;
    unsigned int corners = 0u;
    do
    {
        bake->clip.points[corners] = (VectorPoint){.x = bake->positions[2u * at], .y = bake->positions[(2u * at) + 1u]};
        corners += 1u;
        at = EMBED_CALL(reddo2d_hull.next, Reddo2dHullCfg, .places_read = bake->positions, .count = count, .at = at);
    } while ((at != first) && (corners < count));
    return corners;
}

// The cover of the frame turned round. Each pixel takes the part of it that the polygon leaves out, and the clip has
// the box of the whole frame
static void frame_cover_inverted(Bake *bake)
{
    const embed_word pixels = (embed_word)bake->width * bake->height;
    for (embed_word at = 0u; at < pixels; at += 1u)
    {
        bake->cover[at] = 1.0f - bake->cover[at];
    }
    bake->clip.box[0] = 0u;
    bake->clip.box[1] = 0u;
    bake->clip.box[2] = bake->width;
    bake->clip.box[3] = bake->height;
}

// The cover of the polygon of the clip of the `slot` `slot`. The cover is clear before, and the box of the polygon in
// the frame goes on the clip for its end to clear. A clip with `convex` or `inverse` takes the hull of its polygon, and
// one with `inverse` covers the outside of it
static void frame_clip_filled(Bake *bake, unsigned int slot)
{
    BakeClip *const clip = &bake->clip;
    float reach[4];
    const unsigned int vertices = frame_vertices(bake, slot, reach);
    const Reddo2dAttachment *const attachment = &bake->skeleton->attachments[bake->pose.slots[slot].attachment];
    const int inverse = attachment->value[REDDO2D_ATTACHMENT_INVERSE] != 0.0;
    const int hulled = inverse || (attachment->value[REDDO2D_ATTACHMENT_CONVEX] != 0.0);
    const unsigned int points = hulled ? frame_hull(bake, vertices) : vertices;
    for (unsigned int at = 0u; !hulled && (at < points); at += 1u)
    {
        clip->points[at] = (VectorPoint){.x = bake->positions[2u * at], .y = bake->positions[(2u * at) + 1u]};
    }
    clip->box[0] = frame_kept(arith_floor_f32(reach[0]), bake->width);
    clip->box[1] = frame_kept(arith_floor_f32(reach[1]), bake->height);
    clip->box[2] = frame_kept(arith_ceil_f32(reach[2]) + 1.0f, bake->width);
    clip->box[3] = frame_kept(arith_ceil_f32(reach[3]) + 1.0f, bake->height);
    clip->points[points] = clip->points[0];
    clip->ends[0] = points + 1u;
    clip->closed[0] = 1u;
    const VectorOutline outline = {.points = clip->points,
                                   .points_room = clip->points_room,
                                   .points_count = points + 1u,
                                   .ends = clip->ends,
                                   .closed = clip->closed,
                                   .contours_room = 1u,
                                   .contours_count = 1u};
    EMBED_CALL(vector_cover_fill, VectorCfg, .outline_read = &outline, .rule = VECTOR_NONZERO, .cover = bake->cover,
               .width = bake->width, .height = bake->height, .counts = clip->counts, .work = clip->work,
               .scratch = clip->scratch);
    if (inverse)
    {
        frame_cover_inverted(bake);
    }
}

// the cover of the clip made clear again in the box of its polygon
static void frame_clip_ended(Bake *bake)
{
    const BakeClip *const clip = &bake->clip;
    for (unsigned int y = clip->box[1]; y < clip->box[3]; y += 1u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = bake->cover + ((embed_word)y * bake->width) + clip->box[0], .val = 0u,
                   .bytes = (embed_word)(clip->box[2] - clip->box[0]) * EMBED_SIZEOF(float));
    }
}

// the box of the vertices of the boundingbox of the `slot` `slot` added to the box of the frame
static void frame_box_added(Bake *bake, BakeFrame *frame, unsigned int slot)
{
    float reach[4];
    const unsigned int points = frame_vertices(bake, slot, reach);
    for (unsigned int at = 0u; at < points; at += 1u)
    {
        const VectorPoint point = {.x = bake->positions[2u * at], .y = bake->positions[(2u * at) + 1u]};
        const int first = frame->has_box == 0u;
        frame->box[0] = first ? point.x : arith_min_f32(frame->box[0], point.x);
        frame->box[1] = first ? point.y : arith_min_f32(frame->box[1], point.y);
        frame->box[2] = first ? point.x : arith_max_f32(frame->box[2], point.x);
        frame->box[3] = first ? point.y : arith_max_f32(frame->box[3], point.y);
        frame->has_box = 1u;
    }
}

// The point attachment `attachment` of the `slot` `slot` on the bone `bone` kept on the frame, at its place in the
// units of the skeleton. A frame keeps BAKE_POINTS points, and it leaves out the rest
static void frame_point_added(BakeFrame *frame, unsigned int slot, const Reddo2dAttachment *attachment,
                              const Reddo2dPoseBone *bone)
{
    if (frame->points == BAKE_POINTS)
    {
        return;
    }
    // a place of an attachment is a float of the file, which the read keeps in a double
    const float x = (float)attachment->value[REDDO2D_ATTACHMENT_X];
    const float y = (float)attachment->value[REDDO2D_ATTACHMENT_Y];
    frame->point_slot[frame->points] = slot;
    frame->point_x[frame->points] = (bone->a * x) + (bone->b * y) + bone->world_x;
    frame->point_y[frame->points] = (bone->c * x) + (bone->d * y) + bone->world_y;
    frame->points += 1u;
}

void bake_span(float low, float high, unsigned int side, unsigned int *span)
{
    span[0] = frame_kept(arith_floor_f32(low) - 1.0f, side);
    span[1] = frame_kept(arith_ceil_f32(high) + 1.0f, side) - span[0];
}

// the box `box` that a blend writes added to the reach of the frame
static void frame_reached(Bake *bake, const unsigned int *box)
{
    unsigned int *const reach = bake->reach;
    const int first = reach[2] == 0u;
    const unsigned int right = box[0] + box[2];
    const unsigned int bottom = box[1] + box[3];
    reach[0] = (first || (box[0] < reach[0])) ? box[0] : reach[0];
    reach[1] = (first || (box[1] < reach[1])) ? box[1] : reach[1];
    reach[2] = (right > reach[2]) ? right : reach[2];
    reach[3] = (bottom > reach[3]) ? bottom : reach[3];
}

// the box of the covered pixels of the frame, from its reach alone, as bake_covered gives it
static unsigned int frame_covered(const Bake *bake, unsigned int *box)
{
    const unsigned int *const reach = bake->reach;
    const unsigned int within[4] = {reach[0], reach[1], reach[2] - reach[0], reach[3] - reach[1]};
    return (reach[2] == 0u) ? 0u : bake_covered(&bake->frame, within, box);
}

// The reach of the frame started over. The frame of each companion of the pass goes back to the flat normal or to white
// there
static void frame_reach_ended(Bake *bake)
{
    unsigned int *const reach = bake->reach;
    const unsigned int within[4] = {reach[0], reach[1], reach[2] - reach[0], reach[3] - reach[1]};
    for (unsigned int kind = 0u; kind < REDDO2D_COMPANIONS; kind += 1u)
    {
        if (((bake->companions >> kind) & 1u) != 0u)
        {
            bake_companion_filled(&bake->companion_frame[kind], within, kind);
        }
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = reach, .val = 0u, .bytes = EMBED_SIZEOF(bake->reach));
}

// The layer of the region `at` of the `slot` `slot`, clipped where `clipped` is 1, and blended into the frame. Only
// the box `within` of the layer can have cover. The clip and the blend work in the covered box of the layer alone, and
// the box goes clear after. The companions of the attachment go into their frames by the same cover first, as they read
// the alpha that the frame has under it. The answer is REDDO2D_READ, or the refusal of the paint of a companion
static unsigned int frame_layer_blended(Bake *bake, unsigned int slot, unsigned int at, unsigned int clipped,
                                        const unsigned int *within)
{
    const Reddo2dPoseSlot *const posed = &bake->pose.slots[slot];
    unsigned int box[4];
    if ((within[2] == 0u) || (bake_covered(&bake->layer, within, box) == 0u))
    {
        return REDDO2D_READ;
    }
    frame_reached(bake, box);
    const unsigned int answer =
        (bake->companions != 0u) ? bake_companions_blended(bake, slot, at, box, within, clipped) : REDDO2D_READ;
    // the blend code of a `slot` is a whole number from 0 to 3
    const embed_u32 mode = (embed_u32)bake->skeleton->slots[slot].value[REDDO2D_SLOT_BLEND];
    const embed_u32 light = bake_light(posed, bake_attachment_of(bake, at));
    const embed_u32 dark = frame_dark(posed);
    for (unsigned int y = 0u; y < box[3]; y += 1u)
    {
        const embed_word start = ((embed_word)(box[1] + y) * bake->width) + box[0];
        if (clipped != 0u)
        {
            EMBED_CALL(compositor_blend.covered, CompositorCoverCfg, .target = bake->layer.pixels + start,
                       .cover = bake->cover + start, .count = box[2]);
        }
        EMBED_CALL(compositor_blend.row, CompositorBlendCfg, .target = bake->frame.pixels + start,
                   .source = bake->layer.pixels + start, .count = box[2], .light = light, .dark = dark, .mode = mode);
    }
    bake_cleared(&bake->layer, box);
    return answer;
}

// The samples of a pixel for 2, 4, 8 and 16 of them, x then y of each in 16ths of a pixel from its center. They are the
// standard patterns of Direct3D. No two samples of a pattern share a row or a column
static const signed char s_samples_2[2][2] = {{4, 4}, {-4, -4}};
static const signed char s_samples_4[4][2] = {{-2, -6}, {6, -2}, {-6, 2}, {2, 6}};
static const signed char s_samples_8[8][2] = {{1, -3}, {-1, 3}, {5, 1}, {-3, -5}, {-5, 5}, {-7, -1}, {3, 7}, {7, -7}};
static const signed char s_samples_16[16][2] = {{1, 1},  {-1, -3}, {-3, 2}, {4, -1}, {-5, -2}, {2, 5},
                                                {5, 3},  {3, -5},  {-2, 6}, {0, -7}, {-4, -6}, {-6, 4},
                                                {-8, 0}, {7, -4},  {6, 7},  {-7, -8}};
static const signed char (*const s_samples[4])[2] = {s_samples_2, s_samples_4, s_samples_8, s_samples_16};
// The lanes of a pixel in a word, 16 bits each. The sum of 16 samples and its half fit a lane
#define FRAME_LANES 0x00ff00ff00ff00ffULL
#define FRAME_LANE_ONES 0x0001000100010001ULL

// The triangles of `triangles` drawn into the layer with 2 to the power of `power` samples for each pixel. Each sample
// draws alone into the clear box `within` of the layer, and the layer then takes the mean of them. The answer is
// REDDO2D_READ, REDDO2D_RANGE where the fill refuses a vertex, or REDDO2D_NO_CELL
static unsigned int frame_samples_drawn(Bake *bake, CompositorTrianglesCfg *triangles, unsigned int power,
                                        const unsigned int *within)
{
    const signed char (*const samples)[2] = s_samples[power - 1u];
    // both sides widen before the product
    const embed_word pixels = (embed_word)within[2] * within[3];
    unsigned long long *const sums =
        g_platform_guard->temporary_buf_alloc((pixels + 1u) * EMBED_SIZEOF(*sums), bake->args->owner);
    if (sums == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = sums, .val = 0u, .bytes = pixels * EMBED_SIZEOF(*sums));
    int drawn = 1;
    for (unsigned int sample = 0u; drawn && (sample < (1u << power)); sample += 1u)
    {
        triangles->sample[0] = samples[sample][0] * 16;
        triangles->sample[1] = samples[sample][1] * 16;
        drawn = compositor_mesh.triangles(triangles);
        for (embed_word at = 0u; at < pixels; at += 1u)
        {
            const embed_word place = ((within[1] + (at / within[2])) * bake->width) + within[0] + (at % within[2]);
            const unsigned long long pixel = bake->layer.pixels[place];
            sums[at] += (pixel & 0x00ff00ffULL) | ((pixel & 0xff00ff00ULL) << 24u);
            bake->layer.pixels[place] = 0u;
        }
    }
    for (embed_word at = 0u; drawn && (at < pixels); at += 1u)
    {
        const embed_word place = ((within[1] + (at / within[2])) * bake->width) + within[0] + (at % within[2]);
        const unsigned long long mean = ((sums[at] + (FRAME_LANE_ONES << (power - 1u))) >> power) & FRAME_LANES;
        // the lanes hold a byte each, which the bytes of the pixel take whole
        bake->layer.pixels[place] = (Color)(mean & 0x00ff00ffULL) | (Color)((mean >> 24u) & 0xff00ff00ULL);
    }
    g_platform_guard->buf_release(sums, bake->args->owner);
    return drawn ? REDDO2D_READ : REDDO2D_RANGE;
}

// The mesh of the region `at` of the `slot` `slot` drawn into the layer on its triangles, from its image through
// its UVs, and blended into the frame. A linked mesh takes the UVs and the triangles of its parent. The answer is
// REDDO2D_READ, REDDO2D_RANGE where the fill refuses a vertex, or the refusal of the paint of a companion. A refusal
// comes at the line of the attachment
static unsigned int frame_mesh_drawn(Bake *bake, unsigned int slot, unsigned int at, unsigned int clipped)
{
    const Reddo2dSkeleton *const skeleton = bake->skeleton;
    const BakeRegion *const region = &bake->regions[at];
    const Reddo2dAttachment *const attachment = bake_attachment_of(bake, at);
    const Reddo2dAttachment *const mesh =
        (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) ? &skeleton->attachments[attachment->parent] : attachment;
    if ((region->image.width == 0u) || (region->image.height == 0u))
    {
        return REDDO2D_READ;
    }
    float reach[4];
    const unsigned int vertices = frame_vertices(bake, slot, reach);
    unsigned int columns[2];
    unsigned int rows[2];
    bake_span(reach[0], reach[2], bake->width, columns);
    bake_span(reach[1], reach[3], bake->height, rows);
    const unsigned int within[4] = {columns[0], rows[0], columns[1], rows[1]};
    CompositorTrianglesCfg triangles = {.target = &bake->layer,
                                        .source = &region->image,
                                        .positions = bake->positions,
                                        .uvs = &skeleton->numbers[mesh->first_uv],
                                        .triangles = &bake->triangles[region->first_triangle],
                                        .vertices = vertices,
                                        .count = mesh->triangles,
                                        .linear = 1,
                                        .premultiplied = (region->kind == BAKE_MESH_GROUP) ? 1 : 0,
                                        .smoothing = bake->args->smoothing,
                                        .culled = (bake->args->culled != 0u) ? 1 : 0};
    const unsigned int samples = bake->args->samples;
    const unsigned int power = (samples == 2u) ? 1u : ((samples == 4u) ? 2u : ((samples == 8u) ? 3u : 4u));
    const int sampled = (samples == (1u << power)) && (within[2] != 0u) && (within[3] != 0u);
    const unsigned int answer = sampled ? frame_samples_drawn(bake, &triangles, power, within)
                                        : (compositor_mesh.triangles(&triangles) ? REDDO2D_READ : REDDO2D_RANGE);
    if (answer != REDDO2D_READ)
    {
        *bake->args->refused_out = attachment->line;
        return answer;
    }
    return frame_layer_blended(bake, slot, at, clipped, within);
}

// The rectangle of the frame that a PNG part of the reach `reach` covers through `transform`, 2 pixels wider at each
// side for its soft edge. An empty rectangle is a part outside the frame
static Rect frame_part_box(const Bake *bake, const float *reach, const VectorTransform *transform)
{
    const float wide = arith_abs_f32(transform->scale_x * reach[0]) + arith_abs_f32(transform->skew_x * reach[1]);
    const float tall = arith_abs_f32(transform->skew_y * reach[0]) + arith_abs_f32(transform->scale_y * reach[1]);
    const unsigned int left = frame_kept(arith_floor_f32(transform->move_x - wide) - 2.0f, bake->width);
    const unsigned int top = frame_kept(arith_floor_f32(transform->move_y - tall) - 2.0f, bake->height);
    const unsigned int right = frame_kept(arith_ceil_f32(transform->move_x + wide) + 2.0f, bake->width);
    const unsigned int bottom = frame_kept(arith_ceil_f32(transform->move_y + tall) + 2.0f, bake->height);
    // the sides of a frame are far inside what an int holds
    return (Rect){(int)left, (int)top, (int)(right - left), (int)(bottom - top)};
}

// The region `at` of the `slot` `slot` painted into the layer, clipped where `clipped` is 1, and
// blended into the frame. The answer is REDDO2D_READ, or the refusal of the paint
static unsigned int frame_region_drawn(Bake *bake, unsigned int slot, unsigned int at, unsigned int clipped)
{
    const Reddo2dBakeCfg *const args = bake->args;
    const BakeRegion *const region = &bake->regions[at];
    VectorTransform transform;
    EMBED_CALL(reddo2d_svg_value.multiplied, Reddo2dSvgValueCfg,
               .first = bake_bone(bake, &bake->pose.bones[bake->skeleton->slots[slot].bone]), .then = region->local,
               .transform_out = &transform);
    // a transform that mirrors the region shows its back
    const float facing = (transform.scale_x * transform.scale_y) - (transform.skew_x * transform.skew_y);
    if ((args->culled != 0u) && (facing < 0.0f))
    {
        return REDDO2D_READ;
    }
    if (region->kind == BAKE_PART)
    {
        const Rect box = frame_part_box(bake, region->reach, &transform);
        if ((box.width <= 0) || (box.height <= 0))
        {
            return REDDO2D_READ;
        }
        bake->layer.clip = box;
    }
    unsigned int shape = 0u;
    unsigned int reach[4];
    const unsigned int answer = EMBED_CALL(
        reddo2d_svg_painted, Reddo2dSvgPaintCfg, .document_read = region->document, .raster = &bake->layer,
        .transform = transform, .first_shape = region->first_shape, .shapes = region->shapes,
        .images = (region->document == &bake->whole->shapes.document) ? bake->images : EMBED_NULL, .owner = args->owner,
        .shape_out = &shape, .premultiplied = 1u, .room = bake->room, .smoothing = args->smoothing, .reach_out = reach);
    // a mesh draws into the same layer, with no clip
    bake->layer.clip = (Rect){0, 0, 0, 0};
    if (answer != REDDO2D_READ)
    {
        *args->refused_out = bake_attachment_of(bake, at)->line;
        return answer;
    }
    const unsigned int within[4] = {reach[0], reach[1], reach[2] - reach[0], reach[3] - reach[1]};
    return frame_layer_blended(bake, slot, at, clipped, within);
}

// The `slot` records of the pose drawn into the frame in the draw order, with the boxes of the boundingbox
// attachments on `frame`. The answer is REDDO2D_READ, or the refusal of a paint
static unsigned int frame_slots_drawn(Bake *bake, BakeFrame *frame)
{
    const Reddo2dSkeleton *const skeleton = bake->skeleton;
    unsigned int clip_end = REDDO2D_NONE;
    for (unsigned int place = 0u; place < skeleton->count.slots; place += 1u)
    {
        const unsigned int slot = bake->pose.order[place];
        const unsigned int at = bake->pose.slots[slot].attachment;
        const Reddo2dAttachment *const attachment = (at == REDDO2D_NONE) ? EMBED_NULL : &skeleton->attachments[at];
        const Reddo2dPoseBone *const bone = &bake->pose.bones[skeleton->slots[slot].bone];
        const unsigned int type = (attachment == EMBED_NULL) ? REDDO2D_NONE : attachment->type;
        if ((type == REDDO2D_ATTACHMENT_CLIPPING) && (clip_end == REDDO2D_NONE) && (attachment->vertices >= 3u))
        {
            frame_clip_filled(bake, slot);
            // a clip with no `end` goes up to the last `slot`
            clip_end = (attachment->end_slot == REDDO2D_NONE) ? REDDO2D_SLOTS : attachment->end_slot;
        }
        if (type == REDDO2D_ATTACHMENT_BOUNDINGBOX)
        {
            frame_box_added(bake, frame, slot);
        }
        if (type == REDDO2D_ATTACHMENT_POINT)
        {
            frame_point_added(frame, slot, attachment, bone);
        }
        // the region of the image that a sequence shows
        const unsigned int record = (attachment == EMBED_NULL) ? 0u : bake_record_shown(bake, slot);
        const int region = (type == REDDO2D_ATTACHMENT_REGION) && (bake->regions[record].document != EMBED_NULL) &&
                           (bake->args->live == EMBED_NULL);
        const int mesh = (type == REDDO2D_ATTACHMENT_MESH) || (type == REDDO2D_ATTACHMENT_LINKEDMESH);
        const unsigned int clipped = (clip_end != REDDO2D_NONE) ? 1u : 0u;
        unsigned int answer = region ? frame_region_drawn(bake, slot, record, clipped) : REDDO2D_READ;
        answer = mesh ? frame_mesh_drawn(bake, slot, record, clipped) : answer;
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
        if (slot == clip_end)
        {
            frame_clip_ended(bake);
            clip_end = REDDO2D_NONE;
        }
    }
    if (clip_end != REDDO2D_NONE)
    {
        frame_clip_ended(bake);
    }
    return REDDO2D_READ;
}

// The covered box of the frame onto the record, and its pixels into the digest, row after row. The pixels of the box of
// each companion follow. The box then goes clear. A frame with no covered pixel keeps one clear pixel
static void frame_trimmed(Bake *bake, BakeFrame *frame)
{
    unsigned int box[4u];
    if (frame_covered(bake, box) == 0u)
    {
        box[0u] = 0u;
        box[1u] = 0u;
        box[2u] = 1u;
        box[3u] = 1u;
    }
    frame->left = box[0u];
    frame->top = box[1u];
    frame->width = box[2u];
    frame->height = box[3u];
    // a width inside a frame widens to a size
    const embed_word row_bytes = (embed_word)box[2u] * EMBED_SIZEOF(Color);
    Blake3 digest;
    blake3_begun(&digest);
    for (unsigned int raster = 0u; raster <= REDDO2D_COMPANIONS; raster += 1u)
    {
        // the frame of the colors comes first, and those of the companions of the pass follow
        const int drawn = (raster == 0u) || (((bake->companions >> (raster - 1u)) & 1u) != 0u);
        const Color *const pixels = (raster == 0u) ? bake->frame.pixels : bake->companion_frame[raster - 1u].pixels;
        for (unsigned int line = 0u; drawn && (line < box[3u]); line += 1u)
        {
            // a row inside a frame widens to a size
            blake3_taken(&digest, pixels + ((embed_word)(box[1u] + line) * bake->width) + box[0u], row_bytes);
        }
    }
    blake3_digest(&digest, frame->digest);
    bake_cleared(&bake->frame, box);
    frame_reach_ended(bake);
    // The place of the root is the place of the pose in pixels less the box of the trim. A place inside a frame is a
    // whole number that a float holds exactly
    frame->pivot_x = (bake->pose.x * bake->scale) - (float)box[0u];
    frame->pivot_y = (bake->pose.y * bake->scale) - (float)box[1u];
    if (frame->has_box != 0u)
    {
        frame->box[0u] -= (float)box[0u];
        frame->box[1u] -= (float)box[1u];
        frame->box[2u] -= (float)box[0u];
        frame->box[3u] -= (float)box[1u];
    }
}

// Each bone of the pose into the bones of the caller at the frame `frame`. A bone holds its origin, and its tip one
// length along its matrix, times the scale of the bake
static void frame_bones_put(const Bake *bake, unsigned int frame)
{
    const unsigned int count = bake->skeleton->count.bones;
    Reddo2dBakeBone *const bones = bake->args->bones_out + ((embed_word)frame * count);
    const float scale = bake->scale;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dPoseBone *const bone = &bake->pose.bones[at];
        // a length of a bone is far inside the range of a float
        const float length = (float)bake->skeleton->bones[at].value[REDDO2D_BONE_LENGTH];
        bones[at] = (Reddo2dBakeBone){bone->world_x * scale, bone->world_y * scale,
                                      (bone->world_x + (bone->a * length)) * scale,
                                      (bone->world_y + (bone->c * length)) * scale};
    }
}

void bake_pose_stepped(Bake *bake, unsigned int animation, double time)
{
    if (animation == REDDO2D_NONE)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &bake->pose, .src = &bake->setup, .bytes = EMBED_SIZEOF(Reddo2dPose));
        EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &bake->pose);
    }
    else
    {
        (void)EMBED_CALL(reddo2d_track.forwarded, Reddo2dPoseCfg, .track = &bake->track, .pose = &bake->pose,
                         .pose_read = &bake->setup, .physics = &bake->physics, .time = time);
    }
}

unsigned int bake_frame_drawn(Bake *bake, unsigned int animation, unsigned int index, double time)
{
    bake_pose_stepped(bake, animation, time);
    if (bake->args->bones_out != EMBED_NULL)
    {
        frame_bones_put(bake, bake->frames_count);
    }
    if (bake->args->outlines_out != EMBED_NULL)
    {
        const embed_word frame = bake->frames_count;
        EMBED_CALL(reddo2d_bake.outlined, Reddo2dBakeCfg, .skeleton_read = bake->skeleton, .pose_read = &bake->pose,
                   .scale = bake->args->scale, .images_read = bake->args->images_out,
                   .images = (bake->args->images_out != EMBED_NULL) ? bake->skeleton->count.attachments : 0u,
                   .outlines_out = bake->args->outlines_out + (frame * bake->outlines),
                   .places_out = bake->args->places_out + (frame * 2u * bake->outline_room));
    }
    BakeFrame *const frame = &bake->frames[bake->frames_count];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = frame, .val = 0u, .bytes = EMBED_SIZEOF(BakeFrame));
    frame->animation = animation;
    frame->index = index;
    if (bake->args->live != EMBED_NULL)
    {
        bake_live_posed(bake, bake->frames_count);
    }
    const unsigned int answer = frame_slots_drawn(bake, frame);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    frame_trimmed(bake, frame);
    bake->frames_count += 1u;
    return REDDO2D_READ;
}

unsigned int bake_frame_placed(Bake *bake, const BakeFrame *frame, Raster *page)
{
    // the draw writes its boxes and its points on a record of its own, and the record of the frame stays
    BakeFrame drawn;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &drawn, .val = 0u, .bytes = EMBED_SIZEOF(BakeFrame));
    const unsigned int answer = frame_slots_drawn(bake, &drawn);
    const Color *pixels = bake->frame.pixels;
    for (unsigned int kind = 0u; kind < REDDO2D_COMPANIONS; kind += 1u)
    {
        pixels = (((bake->companions >> kind) & 1u) != 0u) ? bake->companion_frame[kind].pixels : pixels;
    }
    // a width and the rows inside a frame and a page widen to a size
    const embed_word row_bytes = (embed_word)frame->width * EMBED_SIZEOF(Color);
    for (unsigned int line = 0u; (answer == REDDO2D_READ) && (line < frame->height); line += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg,
                   .dst = page->pixels + ((embed_word)(frame->y + line) * page->width) + frame->x,
                   .src = pixels + ((embed_word)(frame->top + line) * bake->width) + frame->left, .bytes = row_bytes);
    }
    unsigned int box[4u];
    if (frame_covered(bake, box) != 0u)
    {
        bake_cleared(&bake->frame, box);
    }
    frame_reach_ended(bake);
    return answer;
}

unsigned int bake_frame_posed(Bake *bake, unsigned int *box)
{
    // a pose bake measures one frame, and its record takes the boxes and the points of the pose
    BakeFrame *const frame = &bake->frames[0];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = frame, .val = 0u, .bytes = EMBED_SIZEOF(BakeFrame));
    const unsigned int answer = frame_slots_drawn(bake, frame);
    if ((answer != REDDO2D_READ) || (frame_covered(bake, box) == 0u))
    {
        bake_cleared(&bake->frame, (const unsigned int[4]){0u, 0u, bake->width, bake->height});
        box[0] = 0u;
        box[1] = 0u;
        box[2] = 0u;
        box[3] = 0u;
    }
    frame_reach_ended(bake);
    return answer;
}
