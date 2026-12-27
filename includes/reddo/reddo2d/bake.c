// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bake.c: the entry of the bake. One measure gives the frames and the bytes before any cell. Then one cell of the
// temporary tier holds the state of the bake and its work. The read of a skeleton lays its tables in a cell in this
// way (skeleton.c).
//
// The bake draws each frame twice and keeps no pixels of a frame. The first draw gives the box and the digest of each
// frame, and the pack places the frames by them. The second draw fills one page at a time. Each animation with a frame
// on the page runs again from its start, as its physics comes to rest at the start.
//
// A pose bake measures one frame. Its cell and the cells of its art take the persistent tier, as they outlast the call.
// Each pose then draws into the frame of the cell, with no trim and no pack.
//
// The first draw also draws the normals and the masks of the art, as the digest of a frame takes them. The second draw
// fills a page of each after the page of the colors
#include "../../base/arith/arith.h"
#include "../../platform/platform_pool.h"
#include "bake_internal.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of `count` records of `size` bytes, aligned to 8
static unsigned long long bake_part_bytes(unsigned long long count, unsigned long long size)
{
    return ((count * size) + 7ULL) & ~7ULL;
}

unsigned int bake_scale(const Reddo2dBakeCfg *args)
{
    return (args->scale == 0u) ? 1u : args->scale;
}

// the width or the height of a frame: the size of the skeleton times the scale, rounded up
static unsigned int bake_frame_side(double size, unsigned int scale)
{
    // a size that passes the check of the bake is inside a page
    return (unsigned int)arith_ceil_f32((float)(size * (double)scale));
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
        const unsigned int count = (attachment->type == REDDO2D_ATTACHMENT_CLIPPING) ? attachment->vertices : 0u;
        points = (count > points) ? count : points;
    }
    return points + 1u;
}

// the animations that the bake draws: each of the skeleton, or none where the setup pose is alone
static unsigned int bake_animations(const Reddo2dBakeCfg *args)
{
    return (args->setup == REDDO2D_BAKE_SETUP_ALONE) ? 0u : args->skeleton_read->count.animations;
}

unsigned int reddo2d_bake_frames(const Reddo2dBakeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if (args->pose_bake != EMBED_NULL)
    {
        return 1u;
    }
    unsigned int frames = (args->setup != 0u) ? 1u : 0u;
    for (unsigned int at = 0u; at < bake_animations(args); at += 1u)
    {
        frames += bake_animation_frames(skeleton, at);
    }
    return frames;
}

// The measure of the bake of `args`, taken once: the size of a frame, the frames, and the bytes of each cell
static void bake_measured(const Reddo2dBakeCfg *args, BakeMeasure *measure)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    measure->side = (args->page_side == 0u) ? REDDO2D_BAKE_SIDE : args->page_side;
    const Reddo2dBakeView *const view = args->view_read;
    measure->width = (view != EMBED_NULL) ? view->width : bake_frame_side(skeleton->width, bake_scale(args));
    measure->height = (view != EMBED_NULL) ? view->height : bake_frame_side(skeleton->height, bake_scale(args));
    measure->frames = reddo2d_bake_frames(args);
    measure->points = bake_clip_points(skeleton);
    measure->vertices = bake_mesh_vertices(skeleton, &measure->triangles);
    // the width of a frame widens, and its product with the height cannot wrap
    const unsigned long long pixels = (unsigned long long)measure->width * measure->height;
    unsigned long long *const parts = measure->parts;
    parts[0u] = bake_part_bytes(1ULL, EMBED_SIZEOF(Bake));
    parts[1u] = bake_part_bytes(pixels, EMBED_SIZEOF(Color));
    // The layer and the cover of a pose bake last as long as the draw of a pose. Thus they are not parts of its cell
    const int whole = args->pose_bake == EMBED_NULL;
    parts[2u] = whole ? parts[1u] : 0ULL;
    // the cover is that of a clip, and a skeleton with no point of a clip needs none
    parts[3u] = (whole && (measure->points > 1u)) ? bake_part_bytes(pixels, EMBED_SIZEOF(float)) : 0ULL;
    parts[4u] = bake_part_bytes(measure->points, EMBED_SIZEOF(VectorPoint));
    parts[5u] = bake_part_bytes(measure->points, EMBED_SIZEOF(VectorFillWork));
    parts[6u] = parts[5u];
    parts[7u] = bake_part_bytes(measure->width, 1ULL);
    measure->records = bake_records_counted(skeleton);
    parts[8u] = bake_part_bytes(measure->records, EMBED_SIZEOF(BakeRegion));
    parts[9u] = bake_part_bytes(measure->frames, EMBED_SIZEOF(BakeFrame));
    parts[10u] = bake_part_bytes(2ULL * measure->vertices, EMBED_SIZEOF(float));
    parts[11u] = bake_part_bytes(measure->triangles, EMBED_SIZEOF(embed_u32));
    measure->companions = bake_companions_given(args);
    parts[12u] = (measure->companions != 0u) ? parts[1u] : 0ULL;
    for (unsigned int kind = 0u; kind < REDDO2D_COMPANIONS; kind += 1u)
    {
        parts[13u + kind] = (((measure->companions >> kind) & 1u) != 0u) ? parts[1u] : 0ULL;
    }
    // the count of the regions widens before the product
    const unsigned long long records = (unsigned long long)REDDO2D_COMPANIONS * measure->records;
    parts[15u] = (measure->companions != 0u) ? bake_part_bytes(records, EMBED_SIZEOF(BakeCompanion)) : 0ULL;
    measure->cell = 0ULL;
    for (unsigned int at = 0u; at < BAKE_PARTS; at += 1u)
    {
        measure->cell += parts[at];
    }
    measure->text = bake_art_bytes(skeleton);
    const unsigned long long side = measure->side;
    measure->whole = measure->cell + measure->text;
    measure->whole += (2ULL * bake_part_bytes(measure->frames, EMBED_SIZEOF(BakeOrder))) +
                      (3ULL * SKYLINE_SLOTS(side) * EMBED_SIZEOF(embed_u16) * REDDO2D_PAGES);
    measure->whole += side * side * EMBED_SIZEOF(Color);
    if (args->art_read != EMBED_NULL)
    {
        // the size of the art is a whole number above 0 after the ceiling, and an unsigned long long holds it
        measure->whole += ((unsigned long long)arith_ceil_f32(args->art_read->width) *
                           (unsigned long long)arith_ceil_f32(args->art_read->height) * EMBED_SIZEOF(Color)) +
                          bake_part_bytes(args->art_read->groups_count, BAKE_GROUP_INTS * EMBED_SIZEOF(unsigned int));
    }
    measure->whole += bake_mesh_image_bytes(args);
}

unsigned long long reddo2d_bake_bytes(const Reddo2dBakeCfg *args)
{
    BakeMeasure measure;
    bake_measured(args, &measure);
    return measure.whole;
}

// Whether the frames of the skeleton at `scale` fit a page of `side`: a size above 0, and a page at most 65535 on a
// side
static int bake_sized(const Reddo2dSkeleton *skeleton, unsigned int side, unsigned int scale)
{
    const double width = skeleton->width * (double)scale;
    const double height = skeleton->height * (double)scale;
    const int wide = (width > 0.0) && ((width + REDDO2D_BAKE_PADDING) <= (double)side);
    const int tall = (height > 0.0) && ((height + REDDO2D_BAKE_PADDING) <= (double)side);
    return wide && tall && (skeleton->fps > 0.0) && (side <= 65535u);
}

// the scale and the move of `view` put on `bake`
static void bake_viewed(Bake *bake, const Reddo2dBakeView *view)
{
    bake->scale = view->scale;
    bake->move[0] = view->x;
    bake->move[1] = view->y;
}

// The bake laid out in the cell at `cell` by the measure `measure`. The frame, the layer and the cover start clear. The
// regions and the companions start with no kind, and the frames of the companions start with no image
static Bake *bake_laid(const Reddo2dBakeCfg *args, const BakeMeasure *measure, unsigned char *cell)
{
    unsigned char *parts[BAKE_PARTS];
    unsigned char *place = cell;
    for (unsigned int at = 0u; at < BAKE_PARTS; at += 1u)
    {
        parts[at] = place;
        place += measure->parts[at];
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cell, .val = 0u,
               .bytes = (embed_word)(measure->parts[0] + measure->parts[1] + measure->parts[2] + measure->parts[3]));
    Bake *const bake = (Bake *)(void *)parts[0];
    bake->args = args;
    bake->measure = measure;
    bake->skeleton = args->skeleton_read;
    bake->whole = bake;
    bake->width = measure->width;
    bake->height = measure->height;
    // a whole scale is small, and a float holds it whole
    bake->scale = (float)bake_scale(args);
    bake->outline_room = EMBED_CALL(reddo2d_bake.outline_room, Reddo2dBakeCfg, .skeleton_read = args->skeleton_read,
                                    .count_out = &bake->outlines);
    bake->frame = (Raster){.width = bake->width, .height = bake->height, .pixels = (Color *)(void *)parts[1]};
    bake->layer = (Raster){.width = bake->width, .height = bake->height, .pixels = (Color *)(void *)parts[2]};
    bake->cover = (float *)(void *)parts[3];
    bake->clip.points = (VectorPoint *)(void *)parts[4];
    bake->clip.points_room = measure->points;
    bake->clip.work = (VectorFillWork *)(void *)parts[5];
    bake->clip.scratch = (VectorFillWork *)(void *)parts[6];
    bake->clip.counts = parts[7];
    bake->regions = (BakeRegion *)(void *)parts[8];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bake->regions, .val = 0u, .bytes = (embed_word)measure->parts[8]);
    bake->records = measure->records;
    bake_records_laid(bake);
    bake->frames = (BakeFrame *)(void *)parts[9];
    bake->positions = (float *)(void *)parts[10];
    bake->triangles = (embed_u32 *)(void *)parts[11];
    bake->companions = measure->companions;
    bake->companion = (Raster){.width = bake->width, .height = bake->height, .pixels = (Color *)(void *)parts[12]};
    for (unsigned int kind = 0u; kind < REDDO2D_COMPANIONS; kind += 1u)
    {
        bake->companion_frame[kind] =
            (Raster){.width = bake->width, .height = bake->height, .pixels = (Color *)(void *)parts[13u + kind]};
    }
    bake->companion_art = (BakeCompanion *)(void *)parts[15];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bake->companion_art, .val = 0u, .bytes = (embed_word)measure->parts[15]);
    bake_companions_begun(bake);
    return bake;
}

// How far across the planted foot of the frame `from` moves to the frame `to`. A foot on the ground goes back as the
// body goes forward. Thus the planted foot is the point attachment that goes furthest back across, to the left. `to`
// finds each point by its slot. The answer is 0 where `to` holds no point of `from`
static float bake_planted_moved(const BakeFrame *from, const BakeFrame *to)
{
    float moved = 0.0f;
    unsigned int found = 0u;
    for (unsigned int at = 0u; at < from->points; at += 1u)
    {
        for (unsigned int other = 0u; other < to->points; other += 1u)
        {
            const float across = to->point_x[other] - from->point_x[at];
            const int same = to->point_slot[other] == from->point_slot[at];
            moved = (same && ((found == 0u) || (across < moved))) ? across : moved;
            found |= same ? 1u : 0u;
        }
    }
    return moved;
}

// The root of each of the `count` frames from `first`, the frames of one animation. The root of a frame goes back by
// the move of its planted foot to the next frame, as the foot stays on the ground. The last frame goes on to the first.
// An animation with no point attachment has no root
static void bake_roots_made(Bake *bake, unsigned int first, unsigned int count)
{
    BakeFrame *const frames = &bake->frames[first];
    unsigned int points = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        points |= frames[at].points;
    }
    float root = 0.0f;
    for (unsigned int at = 0u; (points != 0u) && (at < count); at += 1u)
    {
        const unsigned int next = ((at + 1u) == count) ? 0u : (at + 1u);
        frames[at].has_root = 1u;
        frames[at].root[0] = root;
        root -= bake_planted_moved(&frames[at], &frames[next]);
        frames[at].root[1] = root;
    }
}

// The frames of one lane. The frame of the setup pose comes first, where the caller asks for it. Then come the frames
// of each animation from its start, one step of the fps apart. The lane steps the pose of each frame, and draws only
// its own. The physics comes to rest at the start of an animation, and a loop goes from the end back to 0. The answer
// is REDDO2D_READ, or the refusal of a frame
static unsigned int bake_lane_drawn(Bake *bake, const BakeLane *lane)
{
    const Reddo2dSkeleton *const skeleton = bake->skeleton;
    unsigned int answer = REDDO2D_READ;
    if (bake->args->setup != 0u)
    {
        answer = (lane->at == 0u) ? bake_frame_drawn(bake, REDDO2D_NONE, 0u, 0.0) : REDDO2D_READ;
        bake->frames_count = (answer == REDDO2D_READ) ? 1u : 0u;
    }
    for (unsigned int animation = 0u; (answer == REDDO2D_READ) && (animation < bake_animations(bake->args));
         animation += 1u)
    {
        const unsigned int frames = bake_animation_frames(skeleton, animation);
        EMBED_CALL(reddo2d_track.begun, Reddo2dPoseCfg, .skeleton_read = skeleton, .track = &bake->track,
                   .animation = animation, .loop = 1u, .physics = &bake->physics);
        for (unsigned int index = 0u; (answer == REDDO2D_READ) && (index < frames); index += 1u)
        {
            answer = bake_lane_asked(bake, lane);
            if (answer != REDDO2D_READ)
            {
                break;
            }
            // the index of a frame widens to a double, which holds it whole
            const double time = (double)index / skeleton->fps;
            if ((bake->frames_count % lane->count) == lane->at)
            {
                answer = bake_frame_drawn(bake, animation, index, time);
            }
            else
            {
                bake_pose_stepped(bake, animation, time);
                bake->frames_count += 1u;
            }
        }
    }
    return answer;
}

// The frames of the bake drawn on its lanes, then the root of each frame of each animation. The answer is REDDO2D_READ,
// or the refusal of a frame
static unsigned int bake_animations_drawn(Bake *bake)
{
    const unsigned int answer = bake_lanes_ran(bake, bake_lane_drawn, 0u, EMBED_NULL);
    unsigned int first = (bake->args->setup != 0u) ? 1u : 0u;
    for (unsigned int animation = 0u; (answer == REDDO2D_READ) && (animation < bake_animations(bake->args));
         animation += 1u)
    {
        const unsigned int frames = bake_animation_frames(bake->skeleton, animation);
        bake_roots_made(bake, first, frames);
        first += frames;
    }
    return answer;
}

// The last of the `count` records from `first` that draws onto the page `page`, plus 1. A record that takes the place
// of another does not draw. The answer is 0 where no record draws onto the page
static unsigned int bake_page_reach(const Bake *bake, unsigned int first, unsigned int count, unsigned int page)
{
    unsigned int reach = 0u;
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        const BakeFrame *const frame = &bake->frames[first + index];
        reach = ((frame->page == page) && (frame->alias == 0u)) ? (index + 1u) : reach;
    }
    return reach;
}

// The frames of one lane on the page of the pass. Two frames of a page share no pixel, and so each lane writes the page
// with no wait. The answer is REDDO2D_READ, or the refusal of a paint
static unsigned int bake_lane_placed(Bake *bake, const BakeLane *lane)
{
    const Reddo2dSkeleton *const skeleton = bake->skeleton;
    const unsigned int page = lane->page;
    unsigned int first = (bake->args->setup != 0u) ? 1u : 0u;
    unsigned int answer = REDDO2D_READ;
    if ((lane->at == 0u) && (bake_page_reach(bake, 0u, first, page) != 0u))
    {
        bake_pose_stepped(bake, REDDO2D_NONE, 0.0);
        answer = bake_frame_placed(bake, &bake->frames[0u], lane->page_raster);
    }
    for (unsigned int animation = 0u; (answer == REDDO2D_READ) && (animation < bake_animations(bake->args));
         animation += 1u)
    {
        const unsigned int frames = bake_animation_frames(skeleton, animation);
        const unsigned int reach = bake_page_reach(bake, first, frames, page);
        if (reach != 0u)
        {
            EMBED_CALL(reddo2d_track.begun, Reddo2dPoseCfg, .skeleton_read = skeleton, .track = &bake->track,
                       .animation = animation, .loop = 1u, .physics = &bake->physics);
        }
        // each step of the animation moves its physics, and a record off the page steps with no draw
        for (unsigned int index = 0u; (answer == REDDO2D_READ) && (index < reach); index += 1u)
        {
            const BakeFrame *const frame = &bake->frames[first + index];
            bake->frames_count = first + index;
            answer = bake_lane_asked(bake, lane);
            if (answer != REDDO2D_READ)
            {
                break;
            }
            // the index of a frame widens to a double, which holds it whole
            bake_pose_stepped(bake, animation, (double)index / skeleton->fps);
            const int own = (bake->frames_count % lane->count) == lane->at;
            const int drawn = own && (frame->page == page) && (frame->alias == 0u);
            answer = drawn ? bake_frame_placed(bake, frame, lane->page_raster) : REDDO2D_READ;
        }
        first += frames;
    }
    return answer;
}

unsigned int bake_page_drawn(Bake *bake, unsigned int page, Raster *page_raster)
{
    return bake_lanes_ran(bake, bake_lane_placed, page, page_raster);
}

unsigned int reddo2d_bake_baked(const Reddo2dBakeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    *args->refused_out = 0u;
    BakeMeasure measure;
    bake_measured(args, &measure);
    if (!bake_sized(skeleton, measure.side, bake_scale(args)))
    {
        return REDDO2D_RANGE;
    }
    if (measure.frames > args->atlas->regions_room)
    {
        return REDDO2D_TABLE_FULL;
    }
    if ((args->budget != 0ULL) && (measure.whole > args->budget))
    {
        return REDDO2D_BUDGET;
    }
    const Reddo2dLive *const live = args->live;
    if ((live != EMBED_NULL) && ((live->frames != measure.frames) || (live->slots != skeleton->count.slots)))
    {
        return REDDO2D_RANGE;
    }
    // the cell of a skeleton inside its bounds is one frame and its tables, which a size holds
    unsigned char *const cell = bake_cell_taken(args, (embed_word)measure.cell);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    Bake *const bake = bake_laid(args, &measure, cell);
    // the place of the box of a skeleton is far inside the range of a float
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = skeleton, .pose = &bake->setup, .skin = args->skin,
               .x = (float)-skeleton->x, .y = (float)-skeleton->y);
    // the images of the meshes take half of their measure, and their one copy takes the other half
    const unsigned long long images = bake_mesh_image_bytes(args) / 2ULL;
    // the place of an owner in the table of owners is far inside an unsigned int
    platform_text_begun(&bake->mesh_text, (images == 0ULL) ? 1ULL : images, platform_owner_place(args->owner),
                        PLATFORM_TIER_MOVABLE);
    unsigned int answer = bake_kinds_found(bake);
    answer = (answer == REDDO2D_READ) ? bake_mesh_kinds_found(bake) : answer;
    bake_companions_found(bake);
    answer = (answer == REDDO2D_READ) ? bake_art_made(bake) : answer;
    answer = (answer == REDDO2D_READ) ? bake_meshes_made(bake) : answer;
    if ((answer == REDDO2D_READ) && (args->images_out != EMBED_NULL))
    {
        bake_images_put(bake);
    }
    if ((answer == REDDO2D_READ) && (live != EMBED_NULL))
    {
        bake_live_made(bake);
    }
    answer = (answer == REDDO2D_READ) ? bake_animations_drawn(bake) : answer;
    answer = (answer == REDDO2D_READ) ? bake_packed(bake) : answer;
    bake_meshes_ended(bake);
    bake_art_ended(bake);
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}

void *bake_cell_taken(const Reddo2dBakeCfg *args, embed_word bytes)
{
    // A bake of poses keeps the cell past this call, from pose to pose: the persistent tier
    return (args->pose_bake != EMBED_NULL) ? g_platform_guard->persistent_buf_alloc(bytes, args->owner)
                                           : g_platform_guard->temporary_buf_alloc(bytes, args->owner);
}

void reddo2d_bake_pose_ended(const Reddo2dBakeCfg *args)
{
    Reddo2dPoseBake *const pose_bake = args->pose_bake;
    if (pose_bake->cell == EMBED_NULL)
    {
        return;
    }
    Bake *const bake = (Bake *)pose_bake->cell;
    bake_meshes_ended(bake);
    bake_art_ended(bake);
    g_platform_guard->buf_release(pose_bake->cell, args->owner);
    *pose_bake = (Reddo2dPoseBake){0};
}

unsigned int reddo2d_bake_pose_begun(const Reddo2dBakeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    Reddo2dPoseBake *const pose_bake = args->pose_bake;
    *args->refused_out = 0u;
    *pose_bake = (Reddo2dPoseBake){0};
    BakeMeasure measure;
    bake_measured(args, &measure);
    const Reddo2dBakeView *const view = args->view_read;
    const int sized = (view != EMBED_NULL) ? ((view->width != 0u) && (view->width <= 65535u) && (view->height != 0u) &&
                                              (view->height <= 65535u) && (view->scale > 0.0f))
                                           : bake_sized(skeleton, measure.side, bake_scale(args));
    if (!sized)
    {
        return REDDO2D_RANGE;
    }
    unsigned char *const cell = bake_cell_taken(args, (embed_word)measure.cell);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    Bake *const bake = bake_laid(args, &measure, cell);
    bake->held_args = *args;
    bake->held_args.refused_out = &bake->refused;
    bake->held_args.atlas = EMBED_NULL;
    bake->held_args.live = EMBED_NULL;
    bake->held_args.companion_put = EMBED_NULL;
    bake->held_args.bones_out = EMBED_NULL;
    bake->held_args.outlines_out = EMBED_NULL;
    bake->held_args.pose_read = EMBED_NULL;
    bake->held_args.view_read = EMBED_NULL;
    if (view != EMBED_NULL)
    {
        bake_viewed(bake, view);
    }
    bake->held_measure = measure;
    bake->args = &bake->held_args;
    bake->measure = &bake->held_measure;
    pose_bake->cell = cell;
    // the place of the box of a skeleton is far inside the range of a float
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = skeleton, .pose = &bake->setup, .skin = args->skin,
               .x = (float)-skeleton->x, .y = (float)-skeleton->y);
    // the images of the meshes take half of their measure, and their one copy takes the other half
    const unsigned long long images = bake_mesh_image_bytes(args) / 2ULL;
    platform_text_begun(&bake->mesh_text, (images == 0ULL) ? 1ULL : images, platform_owner_place(args->owner),
                        PLATFORM_TIER_MOVABLE);
    unsigned int answer = bake_kinds_found(bake);
    answer = (answer == REDDO2D_READ) ? bake_mesh_kinds_found(bake) : answer;
    answer = (answer == REDDO2D_READ) ? bake_art_made(bake) : answer;
    answer = (answer == REDDO2D_READ) ? bake_meshes_made(bake) : answer;
    // the meshes hold one copy of their images, and the text of the images goes now
    platform_text_ended(&bake->mesh_text);
    if ((answer == REDDO2D_READ) && (args->images_out != EMBED_NULL))
    {
        bake_images_put(bake);
    }
    bake->held_args.images_out = EMBED_NULL;
    pose_bake->frame = bake->frame;
    *args->refused_out = bake->refused;
    if (answer != REDDO2D_READ)
    {
        reddo2d_bake_pose_ended(args);
    }
    return answer;
}

unsigned int reddo2d_bake_posed(const Reddo2dBakeCfg *args)
{
    Reddo2dPoseBake *const pose_bake = args->pose_bake;
    *args->refused_out = 0u;
    if (pose_bake->cell == EMBED_NULL)
    {
        return REDDO2D_RANGE;
    }
    Bake *const bake = (Bake *)pose_bake->cell;
    if (args->view_read != EMBED_NULL)
    {
        bake_viewed(bake, args->view_read);
    }
    // The layer, the cover of a clip and the room of the paints last as long as this draw. Their bytes are those of a
    // few frames, which a size holds
    const embed_word pixels = (embed_word)bake->width * bake->height;
    const embed_word layer = ((pixels * EMBED_SIZEOF(Color)) + 7u) & ~(embed_word)7u;
    const embed_word cover =
        (bake->measure->points > 1u) ? (((pixels * EMBED_SIZEOF(float)) + 7u) & ~(embed_word)7u) : 0u;
    unsigned char *const planes =
        g_platform_guard->temporary_buf_alloc(layer + cover + (embed_word)bake_room_bytes(bake), bake->args->owner);
    if (planes == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = planes, .val = 0u, .bytes = layer + cover);
    // Explicit casts take the start of the planes as the layer, and the place after it as the cover
    bake->layer.pixels = (Color *)(void *)planes;
    bake->cover = (float *)(void *)(planes + layer);
    bake->room = planes + layer + cover;
    bake_cleared(&bake->frame, pose_bake->box);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &bake->pose, .src = args->pose_read, .bytes = EMBED_SIZEOF(Reddo2dPose));
    bake->refused = 0u;
    const unsigned int answer = bake_frame_posed(bake, pose_bake->box);
    bake->layer.pixels = EMBED_NULL;
    bake->cover = EMBED_NULL;
    bake->room = EMBED_NULL;
    g_platform_guard->buf_release(planes, bake->args->owner);
    *args->refused_out = bake->refused;
    return answer;
}
