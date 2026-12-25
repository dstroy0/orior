// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_place.c: the calls of game_place.h, with the steps that only they take
#include "game_place.h"
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/system_calls/query_internal.h"
#include "../../../includes/develop/editor/document.h"
#include "../../../includes/develop/editor/view.h"
#include "../../../includes/graphics/compositor/compositor.h"
#include "../../../includes/graphics/compositor/compositor_internal.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../includes/program/command_line/commands.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/play.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "../../../includes/reddo/reddo2d/world.h"
#include "../../../includes/text/messages/messages.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/image.h"
#include "../../../includes/window/input_event.h"
#include "../console.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

// the radians of a degree
#define PLACE_RADIANS (ARITH_PI / 180.0)

// The most of a place in 16.16 and of a way in pixels. A frame shows far less, and the sum of some of them fits
#define PLACE_MOST 1.0e15

#define PLACE_PIXELS_MOST 1.0e9

static double place_value(embed_i32 value);

// a value of the game in 16.16 as a double
static double place_value(embed_i32 value)
{
    return (double)value / 65536.0;
}

void game_place_of(const GamePlaceCfg *args)
{
    const Reddo2dTransform *const frame = args->frame;
    const double across = place_value(frame->xscale);
    const double down = place_value(frame->yscale);
    const double turn = place_value(frame->angle) * PLACE_RADIANS;
    // the way down has the skew too
    const double rise = turn + (place_value(frame->shear) * PLACE_RADIANS);
    *args->place_out = (GamePlace){
        {across * arith_cos(turn), down * arith_sin(rise), -across * arith_sin(turn), down * arith_cos(rise)}};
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
