// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_place.c: the scale and the turn of an instance in the game editor (game_place.h). The matrix is the matrix of
// the scene (scene_internal.h). It works in doubles, and each answer rounds to its nearest whole number
#include "game_place.h"

#include "../../../includes/arith/arith.h"

// the radians of a degree
#define PLACE_RADIANS (ARITH_PI / 180.0)

// The most of a place in 16.16 and of a way in pixels. A frame shows far less, and the sum of some of them fits
#define PLACE_MOST 1.0e15
#define PLACE_PIXELS_MOST 1.0e9

// a value of the game in 16.16 as a double
static double place_value(embed_i32 value)
{
    return (double)value / 65536.0;
}

void game_place_of(const GamePlaceCfg *args)
{
    const embed_i32 *const value = args->placement->value;
    const double across = place_value(value[REDDO2D_PLACEMENT_IMAGE_XSCALE]);
    const double down = place_value(value[REDDO2D_PLACEMENT_IMAGE_YSCALE]);
    const double turn = place_value(value[REDDO2D_PLACEMENT_IMAGE_ANGLE]) * PLACE_RADIANS;
    const double cosine = arith_cos(turn);
    const double sine = arith_sin(turn);
    *args->place_out = (GamePlace){{across * cosine, down * sine, -across * sine, down * cosine}};
}

void game_place_out(const GamePlaceCfg *args)
{
    const double *const way = args->place->way;
    const double x = (way[0] * args->own_x) + (way[1] * args->own_y);
    const double y = (way[2] * args->own_x) + (way[3] * args->own_y);
    args->way_out[0] = arith_round_whole(arith_clamp(x, -PLACE_MOST, PLACE_MOST));
    args->way_out[1] = arith_round_whole(arith_clamp(y, -PLACE_MOST, PLACE_MOST));
}

void game_place_back(const GamePlaceCfg *args)
{
    const double *const way = args->place->way;
    const double area = (way[0] * way[3]) - (way[1] * way[2]);
    args->pixels_out[0] = 0;
    args->pixels_out[1] = 0;
    if (!((area > 0.0) || (area < 0.0)))
    {
        return;
    }
    const double x = ((way[3] * args->x) - (way[1] * args->y)) / area;
    const double y = ((way[0] * args->y) - (way[2] * args->x)) / area;
    // the clamp keeps each way inside an int
    args->pixels_out[0] = (int)arith_round_whole(arith_clamp(x, -PLACE_PIXELS_MOST, PLACE_PIXELS_MOST));
    args->pixels_out[1] = (int)arith_round_whole(arith_clamp(y, -PLACE_PIXELS_MOST, PLACE_PIXELS_MOST));
}
