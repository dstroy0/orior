// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_highlight.c: the edges of the images that Highlight attachments shows (skeleton_highlight.h)
#include "skeleton_highlight.h"

#include "../../../includes/base/arith/arith.h"

#include "skeleton_frame_outline.h"

#include "memoria_operor/memoria_operor.h"

// the colors 0xRRGGBBAA of the edge of a selected image, and of the image under the pointer
#define HIGHLIGHT_PICKED 0xffffffffu
#define HIGHLIGHT_HOVERED 0xffffffa0u
// the pixels round the box of an image, for its soft edge
#define HIGHLIGHT_ROOM 2.0f

// 1 where the outline `outline` is that of an image that shows
static int highlight_imaged(const Reddo2dBakeOutline *outline)
{
    return (outline->slot < REDDO2D_SLOTS) && (outline->attachment != REDDO2D_NONE) && (outline->count != 0u) &&
           EMBED_CALL(r2d_skeleton_frame_outline.imaged, R2dSkeletonFrameOutlineCfg, .type = outline->type);
}

static int highlight_bit(const unsigned long long *slots, unsigned int slot)
{
    return ((slots[slot / 64u] >> (slot % 64u)) & 1ULL) != 0ULL;
}

// `box` made larger so that it holds each place of the outline `outline`
static void highlight_boxed(const R2dSkeletonHighlightCfg *args, const Reddo2dBakeOutline *outline, float *box)
{
    const float *const own = &args->places_read[2u * outline->first];
    for (unsigned int at = 0u; at < outline->count; at += 1u)
    {
        box[0] = arith_min_f32(box[0], own[2u * at]);
        box[1] = arith_min_f32(box[1], own[(2u * at) + 1u]);
        box[2] = arith_max_f32(box[2], own[2u * at]);
        box[3] = arith_max_f32(box[3], own[(2u * at) + 1u]);
    }
}

int r2d_skeleton_highlight_near(const R2dSkeletonHighlightCfg *args)
{
    int found = 0;
    for (unsigned int at = 0u; (found == 0) && (at < args->count); at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &args->outlines_read[at];
        if (highlight_imaged(outline))
        {
            const float *const own = &args->places_read[2u * outline->first];
            float box[4] = {own[0], own[1], own[0], own[1]};
            highlight_boxed(args, outline, box);
            found = (args->x >= box[0]) && (args->x <= box[2]) && (args->y >= box[1]) && (args->y <= box[3]);
        }
    }
    return found;
}

int r2d_skeleton_highlight_chosen(const R2dSkeletonHighlightCfg *args)
{
    unsigned long long any = 0ULL;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->slots_out, .val = 0,
               .bytes = R2D_SKELETON_HIGHLIGHT_WORDS * EMBED_SIZEOF(unsigned long long));
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &args->outlines_read[at];
        const unsigned int slot = outline->slot;
        const int own =
            highlight_imaged(outline) && ((slot == args->lead) || (slot == args->hovered) ||
                                          ((args->picks_read != EMBED_NULL) && highlight_bit(args->picks_read, slot)));
        // a truth is 0 or 1, and an outline with no `slot` adds no bit to the first word
        const unsigned long long bit = (unsigned long long)own << (slot % 64u);
        args->slots_out[(slot % REDDO2D_SLOTS) / 64u] |= bit;
        any |= bit;
    }
    return any != 0ULL;
}

void r2d_skeleton_highlight_laid(const R2dSkeletonHighlightCfg *args)
{
    // the sides of a frame are a few thousand pixels, which a float and an int hold whole
    const float wide = (float)args->width;
    const float tall = (float)args->height;
    float box[4] = {wide, tall, 0.0f, 0.0f};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &args->outlines_read[at];
        if (highlight_imaged(outline) && highlight_bit(args->slots_read, outline->slot))
        {
            highlight_boxed(args, outline, box);
        }
    }
    const int left = (int)arith_floor_f32(arith_clamp_f32(box[0] - HIGHLIGHT_ROOM, 0.0f, wide));
    const int top = (int)arith_floor_f32(arith_clamp_f32(box[1] - HIGHLIGHT_ROOM, 0.0f, tall));
    const int right = (int)arith_ceil_f32(arith_clamp_f32(box[2] + HIGHLIGHT_ROOM, 0.0f, wide));
    const int foot = (int)arith_ceil_f32(arith_clamp_f32(box[3] + HIGHLIGHT_ROOM, 0.0f, tall));
    args->layer_out->x = left;
    args->layer_out->y = top;
    // a side below 0 is that of no image
    args->layer_out->width = (right > left) ? (unsigned int)(right - left) : 0u;
    args->layer_out->height = (foot > top) ? (unsigned int)(foot - top) : 0u;
}

// The edge of the image in the pose bake put onto the layer in the color `color`. `rows` has two rows of the width of
// the frame, the second one clear
static void highlight_put(const R2dSkeletonHighlightCfg *args, Color *rows, unsigned int color)
{
    static const R2dSkeletonGhostSettings s_still = {{0u}, {0u}, {0u}, {0.0f}, 0u};
    const Reddo2dPoseBake *const bake = &args->sheet->pose_bake;
    const R2dSkeletonGhostLayer *const layer = args->layer;
    // the sides of a frame are a few thousand pixels, far inside an int
    const Rect inside = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                   .one = {(int)bake->box[0], (int)bake->box[1], (int)bake->box[2], (int)bake->box[3]},
                                   .other = {layer->x, layer->y, (int)layer->width, (int)layer->height});
    if ((inside.width <= 0) || (inside.height <= 0))
    {
        return;
    }
    const R2dSkeletonGhost ghost = {
        .color = color, .images = R2D_SKELETON_GHOST_NONE, .outline = R2D_SKELETON_GHOST_SILHOUETTE};
    // the rectangle lies inside the frame, and so none of its numbers is negative
    const R2dSkeletonGhostPixels pixels = {.pixels = bake->frame.pixels + ((embed_word)inside.y * bake->frame.width) +
                                                     (embed_word)inside.x,
                                           .pitch = bake->frame.width,
                                           .x = inside.x,
                                           .y = inside.y,
                                           .width = (unsigned int)inside.width,
                                           .height = (unsigned int)inside.height};
    EMBED_CALL(r2d_skeleton_ghost.put, R2dSkeletonGhostCfg, .settings = &s_still, .ghost = &ghost, .pixels = &pixels,
               .layer = layer, .rows = rows, .room = bake->frame.width);
}

int r2d_skeleton_highlight_drawn(const R2dSkeletonHighlightCfg *args)
{
    Reddo2dPose *const pose = args->pose;
    const unsigned int slots = pose->skeleton->count.slots;
    const embed_word slot_bytes = (embed_word)slots * EMBED_SIZEOF(Reddo2dPoseSlot);
    const embed_word row_bytes = 2u * (embed_word)args->sheet->pose_bake.frame.width * EMBED_SIZEOF(Color);
    // the slots of the pose come first, and then the two rows of an edge
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(slot_bytes + row_bytes, args->owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    Reddo2dPoseSlot *const kept = (Reddo2dPoseSlot *)(void *)cell;
    Color *const rows = (Color *)(void *)(cell + slot_bytes);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = kept, .src = pose->slots, .bytes = slot_bytes);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = rows, .val = 0, .bytes = row_bytes);
    for (unsigned int slot = 0u; slot < slots; slot += 1u)
    {
        pose->slots[slot].attachment = REDDO2D_NONE;
    }
    int drawn = 1;
    for (unsigned int slot = 0u; drawn && (slot < slots); slot += 1u)
    {
        if (!highlight_bit(args->slots_read, slot))
        {
            continue;
        }
        // the edge of an image that its `slot` fades shows all the same
        pose->slots[slot] = kept[slot];
        pose->slots[slot].color[3] = 1.0f;
        unsigned int line = 0u;
        drawn = EMBED_CALL(reddo2d_sheet.posed, Reddo2dSheetCfg, .sheet = args->sheet, .pose_read = pose,
                           .line_out = &line) == REDDO2D_READ;
        pose->slots[slot].attachment = REDDO2D_NONE;
        if (drawn)
        {
            highlight_put(args, rows, (slot == args->hovered) ? HIGHLIGHT_HOVERED : HIGHLIGHT_PICKED);
        }
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = pose->slots, .src = kept, .bytes = slot_bytes);
    g_platform_guard->buf_release(cell, args->owner);
    return drawn;
}
