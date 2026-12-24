// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_lens.h: the way from a place of the room to a pixel of the frame. Each handle, point and body of the game
// editor goes through one lens. The Game has the lens of the view of the world, and the Scene has the lens of its
// camera (game_editor.c). These calls keep no state
#ifndef R2D_GAME_LENS_H
#define R2D_GAME_LENS_H
#include "../../../includes/reddo/reddo2d/reddo2d.h"
#include "embed_types.h"

// the farthest place on the frame that a handle or a point takes, in the pixels of the window
#define GAME_LENS_FAR 1000000

// A lens. First the place of the room at the top left of the frame, in 16.16. Then the pixels that a pixel of the room
// covers in the raster of the runner. Then the pixels of that raster that one pixel of the frame covers on each side,
// 1 or more.
//
// Last, where a rule changes the size of the view, come the pixels of the view of the game across and down.
// The size of the view of the world in 16.16 is with them, and the frame shows the second at the size of the first. All
// four are 0 for no such rule, and so they are in the lens of the Scene. A press writes a place in the Scene alone, and
// thus a way from the frame into the room takes no such size
typedef struct
{
    long long x;
    long long y;
    unsigned int scale;
    unsigned int shrink;
    unsigned int view[2];
    embed_i32 size[2];
} GameLens;

// `value` over `size`, rounded down, with `size` above 0
EMBED_INLINE long long game_lens_floored(long long value, long long size)
{
    const long long whole = value / size;
    return ((value < 0LL) && ((whole * size) != value)) ? (whole - 1LL) : whole;
}

// The way `way` in 16.16 of the room across, or down where `axis` is 1, as pixels of the frame, rounded down. It stays
// inside GAME_LENS_FAR
EMBED_INLINE int game_lens_pixels(const GameLens *lens, long long way, unsigned int axis)
{
    const int sized = lens->size[axis] != 0;
    // The place of a point is far below 2^50, and a scale is a small whole number. In a game that runs, a place is
    // below 2^34 and a view below 2^13
    const long long times = (long long)lens->scale * (sized ? (long long)lens->view[axis] : 1LL);
    const long long over = (long long)lens->shrink * (sized ? (long long)lens->size[axis] : REDDO2D_FIXED(1));
    const long long pixel = game_lens_floored(way * times, over);
    const long long raised = (pixel < -GAME_LENS_FAR) ? -GAME_LENS_FAR : pixel;
    // the clamp keeps the pixel far inside an int
    return (int)((raised > GAME_LENS_FAR) ? GAME_LENS_FAR : raised);
}

// the place `place` across, in 16.16 of the room, on the frame
EMBED_INLINE int game_lens_across(const GameLens *lens, long long place)
{
    return game_lens_pixels(lens, place - lens->x, 0u);
}

// the place `place` down, in 16.16 of the room, on the frame
EMBED_INLINE int game_lens_down(const GameLens *lens, long long place)
{
    return game_lens_pixels(lens, place - lens->y, 1u);
}

// `pixels` pixels of the frame as a way in 16.16 of the room
EMBED_INLINE long long game_lens_way(const GameLens *lens, long long pixels)
{
    const long long scale = (lens->scale != 0u) ? (long long)lens->scale : 1LL;
    return game_lens_floored(pixels * (long long)lens->shrink * REDDO2D_FIXED(1), scale);
}

// `pixels` pixels of the frame in whole pixels of the game, rounded down
EMBED_INLINE long long game_lens_whole(const GameLens *lens, long long pixels)
{
    const long long scale = (lens->scale != 0u) ? (long long)lens->scale : 1LL;
    return game_lens_floored(pixels * (long long)lens->shrink, scale);
}

#endif
