// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// bake.c: the entry of the bake. A count of the frames and a measure of the bytes come before any cell. Then one cell
// of the temporary tier holds the state of the bake and its work. The read of a skeleton lays its tables in a cell
// in this way (skeleton.c). The pixels of the trimmed frames grow on a text of the movable tier, as the rows of a
// file of krep grow (rows.c)
#include "../arith/arith.h"
#include "../platform/platform_pool.h"
#include "bake_internal.h"
#include "memoria_operor/memoria_operor.h"

// The parts of the cell of a bake. They are the bake, the frame, the layer and the cover. Then come the points of
// the clip, its crossings and their scratch, and its counts. Last come the regions and the frames
#define BAKE_PARTS 10u

// the bytes of `count` records of `size` bytes, aligned to 8
static unsigned long long bake_part_bytes(unsigned long long count, unsigned long long size)
{
    return ((count * size) + 7ULL) & ~7ULL;
}

// the side of a page of the bake: the side of the call, else REDDO2D_BAKE_SIDE
static unsigned int bake_side(const Reddo2dBakeCfg *args)
{
    return (args->page_side == 0u) ? REDDO2D_BAKE_SIDE : args->page_side;
}

// the width or the height of a frame: the size of the skeleton, rounded up
static unsigned int bake_frame_side(double size)
{
    // a size that passes the check of the bake is inside a page
    return (unsigned int)arith_ceil_f32((float)size);
}

// the frames of the animation `at`: one for each step of the fps through its duration, and one at least
static unsigned int bake_animation_frames(const Reddo2dSkeleton *skeleton, unsigned int at)
{
    const float steps = arith_ceil_f32((float)(skeleton->animations[at].duration * skeleton->fps));
    // the frames of an animation are far fewer than an unsigned int counts
    return (steps < 1.0f) ? 1u : (unsigned int)steps;
}

// the points of the largest clip of the skeleton, with one more to close it
static unsigned int bake_clip_points(const Reddo2dSkeleton *skeleton)
{
    unsigned int points = 0u;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        const unsigned int count = (attachment->type == REDDO2D_ATTACHMENT_CLIPPING) ? (attachment->numbers / 2u) : 0u;
        points = (count > points) ? count : points;
    }
    return points + 1u;
}

unsigned int reddo2d_bake_frames(const Reddo2dBakeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned int frames = 0u;
    for (unsigned int at = 0u; at < skeleton->count.animations; at += 1u)
    {
        frames += bake_animation_frames(skeleton, at);
    }
    return frames;
}

// the bytes of each part of the cell of the bake
static void bake_parts_measured(const Reddo2dBakeCfg *args, unsigned long long *bytes)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const unsigned long long width = bake_frame_side(skeleton->width);
    const unsigned long long pixels = width * bake_frame_side(skeleton->height);
    const unsigned long long points = bake_clip_points(skeleton);
    bytes[0] = bake_part_bytes(1ULL, sizeof(Bake));
    bytes[1] = bake_part_bytes(pixels, sizeof(GuiColor));
    bytes[2] = bytes[1];
    bytes[3] = bake_part_bytes(pixels, sizeof(float));
    bytes[4] = bake_part_bytes(points, sizeof(VectorPoint));
    bytes[5] = bake_part_bytes(points, sizeof(VectorCrossing));
    bytes[6] = bytes[5];
    bytes[7] = bake_part_bytes(width, 1ULL);
    bytes[8] = bake_part_bytes(skeleton->count.attachments, sizeof(BakeRegion));
    bytes[9] = bake_part_bytes(reddo2d_bake_frames(args), sizeof(BakeFrame));
}

unsigned long long reddo2d_bake_bytes(const Reddo2dBakeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned long long bytes[BAKE_PARTS];
    bake_parts_measured(args, bytes);
    unsigned long long whole = 0ULL;
    for (unsigned int at = 0u; at < BAKE_PARTS; at += 1u)
    {
        whole += bytes[at];
    }
    const unsigned long long side = bake_side(args);
    const unsigned long long frame =
        (unsigned long long)bake_frame_side(skeleton->width) * bake_frame_side(skeleton->height) * sizeof(GuiColor);
    const unsigned long long frames = reddo2d_bake_frames(args);
    whole += frames * frame;
    whole += (2ULL * bake_part_bytes(frames, 3ULL * sizeof(unsigned int))) +
             (3ULL * GUI_SKYLINE_SLOTS(side) * sizeof(embed_u16) * REDDO2D_PAGES);
    whole += side * side * sizeof(GuiColor);
    whole += bake_art_bytes(skeleton);
    if (args->art_read != NULL)
    {
        whole += (unsigned long long)arith_ceil_f32(args->art_read->width) *
                 (unsigned long long)arith_ceil_f32(args->art_read->height) * sizeof(GuiColor);
    }
    return whole;
}

// Whether the frames of the skeleton fit a page of `side`: a size above 0, and a page at most 65535 on a side
static int bake_sized(const Reddo2dSkeleton *skeleton, unsigned int side)
{
    const int wide = (skeleton->width > 0.0) && ((skeleton->width + REDDO2D_BAKE_PADDING) <= (double)side);
    const int tall = (skeleton->height > 0.0) && ((skeleton->height + REDDO2D_BAKE_PADDING) <= (double)side);
    return wide && tall && (skeleton->fps > 0.0) && (side <= 65535u);
}

// The bake laid out in the cell at `cell`, with the bytes of its parts in `bytes`
static Bake *bake_laid(const Reddo2dBakeCfg *args, unsigned char *cell, const unsigned long long *bytes)
{
    unsigned char *parts[BAKE_PARTS];
    unsigned char *place = cell;
    for (unsigned int at = 0u; at < BAKE_PARTS; at += 1u)
    {
        parts[at] = place;
        place += bytes[at];
    }
    Bake *const bake = (Bake *)(void *)parts[0];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bake, .val = 0u, .bytes = sizeof(Bake));
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    bake->args = args;
    bake->skeleton = skeleton;
    bake->width = bake_frame_side(skeleton->width);
    bake->height = bake_frame_side(skeleton->height);
    bake->frame = (GuiRaster){.width = bake->width, .height = bake->height, .pixels = (GuiColor *)(void *)parts[1]};
    bake->layer = (GuiRaster){.width = bake->width, .height = bake->height, .pixels = (GuiColor *)(void *)parts[2]};
    bake->cover = (float *)(void *)parts[3];
    bake->clip.points = (VectorPoint *)(void *)parts[4];
    bake->clip.points_room = bake_clip_points(skeleton);
    bake->clip.crossings = (VectorCrossing *)(void *)parts[5];
    bake->clip.scratch = (VectorCrossing *)(void *)parts[6];
    bake->clip.counts = parts[7];
    bake->regions = (BakeRegion *)(void *)parts[8];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bake->regions, .val = 0u, .bytes = (size_t)bytes[8]);
    bake->frames = (BakeFrame *)(void *)parts[9];
    return bake;
}

// The frames of each animation drawn in turn, at the time of each step of the fps. The answer is REDDO2D_READ, or the
// refusal of a frame
static unsigned int bake_animations_drawn(Bake *bake)
{
    const Reddo2dSkeleton *const skeleton = bake->skeleton;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int animation = 0u; (answer == REDDO2D_READ) && (animation < skeleton->count.animations);
         animation += 1u)
    {
        const unsigned int frames = bake_animation_frames(skeleton, animation);
        for (unsigned int index = 0u; (answer == REDDO2D_READ) && (index < frames); index += 1u)
        {
            answer = bake_frame_drawn(bake, animation, index, (double)index / skeleton->fps);
        }
    }
    return answer;
}

unsigned int reddo2d_bake_baked(const Reddo2dBakeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    *args->refused_out = 0u;
    if (!bake_sized(skeleton, bake_side(args)))
    {
        return REDDO2D_RANGE;
    }
    const unsigned int frames = reddo2d_bake_frames(args);
    if (frames > args->atlas->regions_room)
    {
        return REDDO2D_TABLE_FULL;
    }
    if ((args->budget != 0ULL) && (reddo2d_bake_bytes(args) > args->budget))
    {
        return REDDO2D_BUDGET;
    }
    unsigned long long bytes[BAKE_PARTS];
    bake_parts_measured(args, bytes);
    unsigned long long whole = 0ULL;
    for (unsigned int at = 0u; at < BAKE_PARTS; at += 1u)
    {
        whole += bytes[at];
    }
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc((size_t)whole, args->owner);
    if (cell == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    Bake *const bake = bake_laid(args, cell, bytes);
    const unsigned long long pixels = (unsigned long long)frames * bake->width * bake->height * sizeof(GuiColor);
    // the place of an owner in the table of owners is far inside an unsigned int
    platform_text_begun(&bake->pixels, (pixels == 0ULL) ? 1ULL : pixels, (unsigned int)args->owner->place,
                        PLATFORM_TIER_MOVABLE);
    unsigned int answer = bake_art_made(bake);
    answer = (answer == REDDO2D_READ) ? bake_animations_drawn(bake) : answer;
    answer = (answer == REDDO2D_READ) ? bake_packed(bake) : answer;
    bake_art_ended(bake);
    platform_text_ended(&bake->pixels);
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}
