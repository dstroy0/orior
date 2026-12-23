// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_lens.h: the way from a place of the room to a pixel of the frame, inside the game editor alone (game_editor.h).
// Each handle, point and body of the editor goes through one lens. The Game has the lens of the view of the world, and
// the Scene has the lens of its camera (game_camera.h)
#ifndef R2D_GAME_LENS_H
#define R2D_GAME_LENS_H
#include "../../../includes/reddo/reddo2d/game.h"
#include "game_editor.h"

// A lens. First the place of the room at the top left of the frame, in 16.16. Then the pixels that a pixel of the room
// covers in the raster of the runner. Last, the pixels of that raster that one pixel of the frame covers on each side,
// 1 or more
typedef struct
{
    long long x;
    long long y;
    unsigned int scale;
    unsigned int shrink;
} GameLens;

// `value` over `size`, rounded down, with `size` above 0
EMBED_INLINE long long game_lens_floored(long long value, long long size)
{
    const long long whole = value / size;
    return ((value < 0LL) && ((whole * size) != value)) ? (whole - 1LL) : whole;
}

// The way `way` in 16.16 of the room as pixels of the frame, rounded down. It stays inside R2D_GAME_EDITOR_FAR
EMBED_INLINE int game_lens_pixels(const GameLens *lens, long long way)
{
    // a place of a point is far below 2^50, and a scale is a small whole number
    const long long raster = (way * (long long)lens->scale) >> REDDO2D_FIXED_SHIFT;
    const long long pixel = game_lens_floored(raster, (long long)lens->shrink);
    const long long raised = (pixel < -R2D_GAME_EDITOR_FAR) ? -R2D_GAME_EDITOR_FAR : pixel;
    // the clamp keeps the pixel far inside an int
    return (int)((raised > R2D_GAME_EDITOR_FAR) ? R2D_GAME_EDITOR_FAR : raised);
}

// the place `place` across, in 16.16 of the room, on the frame
EMBED_INLINE int game_lens_across(const GameLens *lens, long long place)
{
    return game_lens_pixels(lens, place - lens->x);
}

// the place `place` down, in 16.16 of the room, on the frame
EMBED_INLINE int game_lens_down(const GameLens *lens, long long place)
{
    return game_lens_pixels(lens, place - lens->y);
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
