// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scene_outline.c: the outline of each sprite renderer shadow caster, as Unity's Shadow Caster 2D takes the shape of a
// sprite. The shape is the pixels of the first frame of the mask of the object whose alpha is above 0. The trace starts
// at the first such pixel in the order of the rows. It keeps that pixel and each pixel that touches the shape at a side
// or at a corner.
//
// The trace goes on the lines between the pixels, with the shape at the left of its way. Thus the outside is at the
// right, as the edges of a box caster have it. A point of the outline is a corner where the way turns.
//
// An outline of more than REDDO2D_OUTLINE_POINTS corners keeps that many. The first point is the start of the trace.
// Each next point is the corner farthest from the lines of the points before it. The points stop where no corner is a
// pixel off a line
#include "../../platform/platform_pool.h"
#include "memoria_operor/memoria_operor.h"
#include "scene.h"

// the square of the distance in pixels that a corner must pass to come into a simplified outline
#define OUTLINE_TOLERANCE 1.0

// The frame of a trace. It holds the pixels of its top left in its image and the pixels of a row of that image. Then
// it holds the width and the height of the frame
typedef struct
{
    const Color *pixels;
    unsigned int stride;
    unsigned int width;
    unsigned int height;
} OutlineFrame;

// whether the pixel `x`, `y` of `frame` has an alpha above 0, 0 for a pixel past the frame
static int outline_inside(const OutlineFrame *frame, embed_i32 x, embed_i32 y)
{
    // a place 0 or more holds in an unsigned int
    const int on = (x >= 0) && (y >= 0) && ((unsigned int)x < frame->width) && ((unsigned int)y < frame->height);
    return on && ((frame->pixels[((unsigned int)y * frame->stride) + (unsigned int)x] >> 24u) != 0u);
}

// The first pixel of `frame` in the order of the rows whose alpha is above 0, into `start`. Each row jumps over its
// words of 0. The answer is 0 where the frame has no such pixel
static int outline_start(const OutlineFrame *frame, embed_i32 start[2])
{
    for (unsigned int y = 0u; y < frame->height; y += 1u)
    {
        const Color *const row = &frame->pixels[y * frame->stride];
        unsigned int x = 0u;
        while (x < frame->width)
        {
            const size_t clear = EMBED_CALL(memor.run, MemoriaCfg, .src = &row[x],
                                            .bytes = (size_t)(frame->width - x) * sizeof(Color), .val = 0u);
            // the words of 0 in a row are fewer than its width, which an unsigned int holds
            x += (unsigned int)(clear / sizeof(Color));
            if ((x < frame->width) && ((row[x] >> 24u) != 0u))
            {
                // a place in a frame holds in an embed_i32
                start[0] = (embed_i32)x;
                start[1] = (embed_i32)y;
                return 1;
            }
            x += 1u;
        }
    }
    return 0;
}

// Whether the pixel beside the line from the corner `corner` on the way `way` is in the shape. It is the pixel at the
// left of that line, or at its right where `right` is 1
static int outline_beside(const OutlineFrame *frame, const embed_i32 corner[2], const embed_i32 way[2], int right)
{
    const embed_i32 across = right ? (way[0] - way[1]) : (way[0] + way[1]);
    const embed_i32 down = right ? (way[0] + way[1]) : (way[1] - way[0]);
    return outline_inside(frame, corner[0] + ((across > 0) ? 0 : -1), corner[1] + ((down > 0) ? 0 : -1));
}

// The corners of the outline of `frame` from the pixel `start`, each where the way turns, into `points`. Each point is
// from the origin of the sprite at `left`, `top` of the frame. Where `points` is NULL the walk counts them alone. The
// answer is the count of the corners, 0 where the walk passes the steps that a frame of its size allows
static unsigned int outline_walked(const OutlineFrame *frame, const embed_i32 start[2], embed_i32 left, embed_i32 top,
                                   embed_i32 (*points)[2])
{
    const unsigned long long steps =
        4ULL * ((unsigned long long)frame->width + 1ULL) * ((unsigned long long)frame->height + 1ULL);
    embed_i32 corner[2] = {start[0], start[1]};
    embed_i32 way[2] = {0, 1};
    unsigned int count = 0u;
    for (unsigned long long step = 0ULL; step < steps; step += 1ULL)
    {
        corner[0] += way[0];
        corner[1] += way[1];
        // The way turns right where the pixel at its right is in the shape. Else it goes on where the pixel at its left
        // is in the shape, and else it turns left
        const int right = outline_beside(frame, corner, way, 1);
        const int ahead = outline_beside(frame, corner, way, 0);
        const embed_i32 turned[2] = {right ? -way[1] : (ahead ? way[0] : way[1]),
                                     right ? way[0] : (ahead ? way[1] : -way[0])};
        if ((turned[0] != way[0]) || (turned[1] != way[1]))
        {
            if (points != NULL)
            {
                points[count][0] = left + corner[0];
                points[count][1] = top + corner[1];
            }
            count += 1u;
        }
        way[0] = turned[0];
        way[1] = turned[1];
        if ((corner[0] == start[0]) && (corner[1] == start[1]) && (way[0] == 0) && (way[1] == 1))
        {
            return count;
        }
    }
    return 0u;
}

// The square of the distance of the point `point` from the line through `from` and `to`, in pixels. Where the two are
// one point, it is the square of the distance from that point
static double outline_off(const embed_i32 point[2], const embed_i32 from[2], const embed_i32 to[2])
{
    const double way_x = (double)(to[0] - from[0]);
    const double way_y = (double)(to[1] - from[1]);
    const double gap_x = (double)(point[0] - from[0]);
    const double gap_y = (double)(point[1] - from[1]);
    const double cross = (way_x * gap_y) - (way_y * gap_x);
    const double length = (way_x * way_x) + (way_y * way_y);
    return (length > 0.0) ? ((cross * cross) / length) : ((gap_x * gap_x) + (gap_y * gap_y));
}

// the place after `from` of the next point that `kept` marks among `count`, and `count` where none follows
static unsigned int outline_next(const unsigned char *kept, unsigned int from, unsigned int count)
{
    const unsigned char *const found =
        EMBED_CALL(memor.chr, MemoriaCfg, .src = &kept[from + 1u], .bytes = (size_t)(count - from - 1u), .val = 1u);
    // a place among the points is below their count, which an unsigned int holds
    return (found != NULL) ? (unsigned int)(found - kept) : count;
}

// The corner of `points` farthest from the line of the two kept points about it, over each such pair in turn. Its
// place goes into `farthest`, and the answer is the square of its distance
static double outline_farthest(const embed_i32 (*points)[2], const unsigned char *kept, unsigned int count,
                               unsigned int *farthest)
{
    double most = 0.0;
    unsigned int from = 0u;
    while (from < count)
    {
        const unsigned int to = outline_next(kept, from, count);
        for (unsigned int at = from + 1u; at < to; at += 1u)
        {
            const double off = outline_off(points[at], points[from], points[to % count]);
            *farthest = (off > most) ? at : *farthest;
            most = (off > most) ? off : most;
        }
        from = to;
    }
    return most;
}

// The outline of the object `object` of `scene` from the frame `frame` of the image `image`. The trace takes one cell
// from `owner` for the corners and their marks, and gives it back. The answer is REDDO2D_READ, or REDDO2D_NO_CELL
static unsigned int outline_made(Reddo2dScene *scene, unsigned int object, const Reddo2dSceneFrame *frame,
                                 const Raster *image, const CellOwner *owner)
{
    const int drawn = image->pixels != NULL;
    const OutlineFrame shape = {drawn ? &image->pixels[(frame->source_y * image->width) + frame->source_x] : NULL,
                                image->width, drawn ? frame->width : 0u, frame->height};
    embed_i32 start[2] = {0, 0};
    const unsigned int count =
        outline_start(&shape, start) ? outline_walked(&shape, start, frame->left, frame->top, NULL) : 0u;
    if (count == 0u)
    {
        return REDDO2D_READ;
    }
    unsigned char *const cell =
        g_platform_guard->temporary_buf_alloc(((size_t)count * sizeof(embed_i32[2])) + count, owner);
    if (cell == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    embed_i32(*const points)[2] = (embed_i32(*)[2])(void *)cell;
    unsigned char *const kept = &cell[(size_t)count * sizeof(embed_i32[2])];
    (void)outline_walked(&shape, start, frame->left, frame->top, points);
    const int whole = count <= REDDO2D_OUTLINE_POINTS;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = kept, .bytes = count, .val = whole ? 1u : 0u);
    kept[0] = 1u;
    unsigned int marked = whole ? count : 1u;
    unsigned int farthest = 0u;
    while ((marked < REDDO2D_OUTLINE_POINTS) && (outline_farthest(points, kept, count, &farthest) > OUTLINE_TOLERANCE))
    {
        kept[farthest] = 1u;
        marked += 1u;
    }
    unsigned int put = 0u;
    for (unsigned int at = 0u; at < count; at = outline_next(kept, at, count))
    {
        scene->outline[object][put][0] = points[at][0];
        scene->outline[object][put][1] = points[at][1];
        put += 1u;
    }
    scene->outline_count[object] = put;
    g_platform_guard->buf_release(cell, owner);
    return REDDO2D_READ;
}

unsigned int reddo2d_scene_outlined(const Reddo2dSceneCfg *args)
{
    Reddo2dScene *const scene = args->scene;
    const Reddo2dGame *const game = args->game_read;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int object = 0u; (answer == REDDO2D_READ) && (object < game->count.objects); object += 1u)
    {
        const unsigned int sprite = scene->caster_sprite[object];
        scene->outline_count[object] = 0u;
        if (sprite != REDDO2D_NONE)
        {
            const Reddo2dSceneFrame *const frame = &scene->frames[scene->first[sprite]];
            answer = outline_made(scene, object, frame, &args->images[frame->image], args->owner);
        }
    }
    return answer;
}
