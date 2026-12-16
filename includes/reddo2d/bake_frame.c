// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// bake_frame.c: the draw of one frame of a bake. The pose comes at the time of the frame. Each `slot` in the draw order
// then paints the region of its attachment into a clear layer. The paint goes through the matrix of its bone and the
// place of the region. A clip keeps the part of each layer inside its polygon, from its `slot` to its `end` `slot`, as
// the clipper of Spine keeps it. The tint and the blend of the `slot` take the layer into the frame through the blend
// row of the compositor.
//
// The trim then finds the covered box of the frame, and the pixels of the box go onto the movable text of the bake
#include "../arith/arith.h"
#include "bake_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

_Static_assert((REDDO2D_BLEND_NORMAL == GUI_COMPOSITOR_NORMAL) && (REDDO2D_BLEND_ADDITIVE == GUI_COMPOSITOR_ADDITIVE) &&
                   (REDDO2D_BLEND_MULTIPLY == GUI_COMPOSITOR_MULTIPLY) &&
                   (REDDO2D_BLEND_SCREEN == GUI_COMPOSITOR_SCREEN),
               "the blend codes of a slot must be the modes of the compositor");

// The matrix of a bone as a transform. A point of the bone goes to a x + b y + world x, c x + d y + world y
static VectorTransform frame_bone(const Reddo2dPoseBone *bone)
{
    return (VectorTransform){.scale_x = bone->a,
                             .skew_y = bone->c,
                             .skew_x = bone->b,
                             .scale_y = bone->d,
                             .move_x = bone->world_x,
                             .move_y = bone->world_y};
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
static embed_u32 frame_light(const Reddo2dPoseSlot *slot, const Reddo2dAttachment *attachment)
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

// the dark color of a `slot` as BGR, GUI_COMPOSITOR_DARK_NONE where it has none
static embed_u32 frame_dark(const Reddo2dPoseSlot *slot)
{
    if (slot->has_dark == 0u)
    {
        return GUI_COMPOSITOR_DARK_NONE;
    }
    return (frame_channel(slot->dark[0]) << 16u) | (frame_channel(slot->dark[1]) << 8u) | frame_channel(slot->dark[2]);
}

// the point `at` of the vertices of an attachment, through the matrix of its bone, into the frame
static VectorPoint frame_vertex(const Bake *bake, const Reddo2dAttachment *attachment, const Reddo2dPoseBone *bone,
                                unsigned int at)
{
    const float *const number = &bake->skeleton->numbers[attachment->first_number + (2u * at)];
    return (VectorPoint){.x = (bone->a * number[0]) + (bone->b * number[1]) + bone->world_x,
                         .y = (bone->c * number[0]) + (bone->d * number[1]) + bone->world_y};
}

// The cover of the polygon of the clip `attachment` on the bone `bone`, over the whole frame
static void frame_clip_filled(Bake *bake, const Reddo2dAttachment *attachment, const Reddo2dPoseBone *bone)
{
    BakeClip *const clip = &bake->clip;
    const unsigned int points = attachment->numbers / 2u;
    for (unsigned int at = 0u; at < points; at += 1u)
    {
        clip->points[at] = frame_vertex(bake, attachment, bone, at);
    }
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bake->cover, .val = 0u,
               .bytes = (size_t)bake->width * bake->height * sizeof(float));
    EMBED_CALL(vector_cover_fill, VectorCfg, .outline_read = &outline, .rule = VECTOR_NONZERO, .cover = bake->cover,
               .width = bake->width, .height = bake->height, .counts = clip->counts, .crossings = clip->crossings,
               .scratch = clip->scratch);
}

// the box of the vertices of the boundingbox `attachment` on the bone `bone` added to the box of the frame
static void frame_box_added(const Bake *bake, BakeFrame *frame, const Reddo2dAttachment *attachment,
                            const Reddo2dPoseBone *bone)
{
    for (unsigned int at = 0u; at < (attachment->numbers / 2u); at += 1u)
    {
        const VectorPoint point = frame_vertex(bake, attachment, bone, at);
        const int first = frame->has_box == 0u;
        frame->box[0] = first ? point.x : arith_min_f32(frame->box[0], point.x);
        frame->box[1] = first ? point.y : arith_min_f32(frame->box[1], point.y);
        frame->box[2] = first ? point.x : arith_max_f32(frame->box[2], point.x);
        frame->box[3] = first ? point.y : arith_max_f32(frame->box[3], point.y);
        frame->has_box = 1u;
    }
}

// The region of the attachment `at` of the `slot` `slot` painted into the layer, clipped where `clipped` is 1, and
// blended into the frame. The answer is REDDO2D_READ, or the refusal of the paint
static unsigned int frame_region_drawn(Bake *bake, unsigned int slot, unsigned int at, unsigned int clipped)
{
    const Reddo2dBakeCfg *const args = bake->args;
    const BakeRegion *const region = &bake->regions[at];
    const Reddo2dPoseSlot *const posed = &bake->pose.slots[slot];
    const size_t pixels = (size_t)bake->width * bake->height;
    VectorTransform transform;
    EMBED_CALL(reddo2d_svg_value.multiplied, Reddo2dSvgValueCfg,
               .first = frame_bone(&bake->pose.bones[bake->skeleton->slots[slot].bone]), .then = region->local,
               .transform_out = &transform);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bake->layer.pixels, .val = 0u, .bytes = pixels * sizeof(GuiColor));
    unsigned int shape = 0u;
    const unsigned int answer =
        EMBED_CALL(reddo2d_svg_painted, Reddo2dSvgPaintCfg, .document_read = region->document, .raster = &bake->layer,
                   .transform = transform, .first_shape = region->first_shape, .shapes = region->shapes,
                   .images = (region->document == &bake->shapes.document) ? bake->images : NULL, .owner = args->owner,
                   .shape_out = &shape, .premultiplied = 1u);
    if (answer != REDDO2D_READ)
    {
        *args->refused_out = bake->skeleton->attachments[at].line;
        return answer;
    }
    if (clipped != 0u)
    {
        // a frame of a page side holds fewer pixels than an embed_u32 counts
        EMBED_CALL(gui_compositor_covered_row, GuiCompositorCoverCfg, .target = bake->layer.pixels,
                   .cover = bake->cover, .count = (embed_u32)pixels);
    }
    // the blend code of a `slot` is a whole number from 0 to 3
    const embed_u32 mode = (embed_u32)bake->skeleton->slots[slot].value[REDDO2D_SLOT_BLEND];
    // a frame of a page side holds fewer pixels than an embed_u32 counts
    EMBED_CALL(gui_compositor_blend_row, GuiCompositorBlendCfg, .target = bake->frame.pixels,
               .source = bake->layer.pixels, .count = (embed_u32)pixels,
               .light = frame_light(posed, &bake->skeleton->attachments[at]), .dark = frame_dark(posed), .mode = mode);
    return REDDO2D_READ;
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
        const Reddo2dAttachment *const attachment = (at == REDDO2D_NONE) ? NULL : &skeleton->attachments[at];
        const Reddo2dPoseBone *const bone = &bake->pose.bones[skeleton->slots[slot].bone];
        const unsigned int type = (attachment == NULL) ? REDDO2D_NONE : attachment->type;
        if ((type == REDDO2D_ATTACHMENT_CLIPPING) && (clip_end == REDDO2D_NONE) && (attachment->numbers >= 6u))
        {
            frame_clip_filled(bake, attachment, bone);
            clip_end = attachment->end_slot;
        }
        if (type == REDDO2D_ATTACHMENT_BOUNDINGBOX)
        {
            frame_box_added(bake, frame, attachment, bone);
        }
        const unsigned int answer = ((type == REDDO2D_ATTACHMENT_REGION) && (bake->regions[at].document != NULL))
                                        ? frame_region_drawn(bake, slot, at, clip_end != REDDO2D_NONE)
                                        : REDDO2D_READ;
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
        clip_end = (slot == clip_end) ? REDDO2D_NONE : clip_end;
    }
    return REDDO2D_READ;
}

// The covered box of the frame onto the record and its pixels onto the text, row after row. A frame with no covered
// pixel keeps one clear pixel. The answer is REDDO2D_READ, or REDDO2D_NO_CELL where the text cannot grow
static unsigned int frame_trimmed(Bake *bake, BakeFrame *frame)
{
    unsigned int box[4];
    if (bake_covered(&bake->frame, box) == 0u)
    {
        box[0] = 0u;
        box[1] = 0u;
        box[2] = 1u;
        box[3] = 1u;
    }
    frame->left = box[0];
    frame->top = box[1];
    frame->width = box[2];
    frame->height = box[3];
    frame->pixels = platform_text_size(&bake->pixels);
    const size_t row_bytes = (size_t)box[2] * sizeof(GuiColor);
    for (unsigned int y = 0u; y < box[3]; y += 1u)
    {
        const GuiColor *const row = bake->frame.pixels + ((size_t)(box[1] + y) * bake->width) + box[0];
        if (mmgr_line_put_n(&bake->pixels.line, (const char *)(const void *)row, row_bytes) != row_bytes)
        {
            return REDDO2D_NO_CELL;
        }
    }
    // the place of the root is the place of the pose less the box of the trim
    frame->pivot_x = bake->pose.x - (float)box[0];
    frame->pivot_y = bake->pose.y - (float)box[1];
    if (frame->has_box != 0u)
    {
        frame->box[0] -= (float)box[0];
        frame->box[1] -= (float)box[1];
        frame->box[2] -= (float)box[0];
        frame->box[3] -= (float)box[1];
    }
    return REDDO2D_READ;
}

unsigned int bake_frame_drawn(Bake *bake, unsigned int animation, unsigned int index, double time)
{
    const Reddo2dSkeleton *const skeleton = bake->skeleton;
    // the place of the box of a skeleton is far inside the range of a float
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = skeleton, .pose = &bake->pose,
               .skin = bake->args->skin, .x = (float)-skeleton->x, .y = (float)-skeleton->y);
    EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .skeleton_read = skeleton, .pose = &bake->pose,
               .animation = animation, .time = time);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .skeleton_read = skeleton, .pose = &bake->pose);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bake->frame.pixels, .val = 0u,
               .bytes = (size_t)bake->width * bake->height * sizeof(GuiColor));
    BakeFrame *const frame = &bake->frames[bake->frames_count];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = frame, .val = 0u, .bytes = sizeof(BakeFrame));
    frame->animation = animation;
    frame->index = index;
    unsigned int answer = frame_slots_drawn(bake, frame);
    answer = (answer == REDDO2D_READ) ? frame_trimmed(bake, frame) : answer;
    bake->frames_count += (answer == REDDO2D_READ) ? 1u : 0u;
    return answer;
}
