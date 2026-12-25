// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_shape.c: the calls of game_shape.h, with the steps that only they take
#include "game_shape.h"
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
#include "game_lens.h"
#include "game_place.h"
#include "game_shape_write.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

static long long shape_edge_distance(int x, int y, const R2dGameEditorPoint *from, const R2dGameEditorPoint *to);

// The point `index` of `shapes` of `game` into `point`. 1, or 0 where there is no such point. The edge of a mesh point
// goes round its triangle. The edge of each other point goes to the next point of its shape, the last to the first
int game_shape_point_at(const Reddo2dGame *game, const GameShapes *shapes, unsigned int index, GameShapePoint *point)
{
    long long way[2];
    if (index < shapes->lamp_count)
    {
        const Reddo2dLightPoint *const from = &game->light_points[shapes->lamp_first + index];
        game_place_out(&(GamePlaceCfg){.place = &shapes->way, .own_x = from->x, .own_y = from->y, .way_out = way});
        const unsigned int corner = index % 3u;
        const unsigned int next = (shapes->mesh != 0u) ? ((index - corner) + ((corner + 1u) % 3u))
                                                       : (((index + 1u) < shapes->lamp_count) ? (index + 1u) : 0u);
        *point = (GameShapePoint){.own_x = from->x,
                                  .own_y = from->y,
                                  .room_x = shapes->light_x + way[0],
                                  .room_y = shapes->light_y + way[1],
                                  .line = from->line,
                                  .at = from->at,
                                  .next = next,
                                  .mesh = shapes->mesh,
                                  .count = shapes->lamp_count,
                                  .origin_x = shapes->light_x,
                                  .origin_y = shapes->light_y};
        return 1;
    }
    const unsigned int at = index - shapes->lamp_count;
    if (at >= shapes->caster_count)
    {
        return 0;
    }
    const Reddo2dCasterPoint *const from = &game->caster_points[shapes->caster_first + at];
    game_place_out(&(GamePlaceCfg){.place = &shapes->way, .own_x = from->x, .own_y = from->y, .way_out = way});
    *point = (GameShapePoint){.own_x = from->x,
                              .own_y = from->y,
                              .room_x = shapes->place_x + way[0],
                              .room_y = shapes->place_y + way[1],
                              .line = from->line,
                              .at = from->at,
                              .next = ((at + 1u) < shapes->caster_count) ? (index + 1u) : shapes->lamp_count,
                              .count = shapes->caster_count,
                              .origin_x = shapes->place_x,
                              .origin_y = shapes->place_y};
    return 1;
}

// the point `index` of the shapes of the selection on the frame into `framed`. 1, or 0 where there is no such point
int game_shape_framed(const GameShapeCfg *args, const GameShapes *shapes, unsigned int index,
                      R2dGameEditorPoint *framed)
{
    GameShapePoint point;
    if (!game_shape_point_at(args->game, shapes, index, &point))
    {
        return 0;
    }
    *framed = (R2dGameEditorPoint){.x = game_lens_across(&args->lens, point.room_x),
                                   .y = game_lens_down(&args->lens, point.room_y),
                                   .line = point.line,
                                   .next = point.next,
                                   .mesh = point.mesh};
    return 1;
}

// the square of the distance from `x`, `y` to the edge from `from` to `to`, in the pixels of the window
static long long shape_edge_distance(int x, int y, const R2dGameEditorPoint *from, const R2dGameEditorPoint *to)
{
    const long long across = (long long)to->x - from->x;
    const long long down = (long long)to->y - from->y;
    const long long length = (across * across) + (down * down);
    const long long along = (((long long)x - from->x) * across) + (((long long)y - from->y) * down);
    const long long kept = (along < 0LL) ? 0LL : ((along > length) ? length : along);
    const long long near_x = from->x + ((length != 0LL) ? ((across * kept) / length) : 0LL);
    const long long near_y = from->y + ((length != 0LL) ? ((down * kept) / length) : 0LL);
    return ((x - near_x) * (x - near_x)) + ((y - near_y) * (y - near_y));
}

// the nearest of the `count` points of `shapes` to the press inside the grip, R2D_GAME_EDITOR_NONE for none
unsigned int game_shape_nearest(const GameShapeCfg *args, const GameShapes *shapes, unsigned int count)
{
    unsigned int nearest = R2D_GAME_EDITOR_NONE;
    long long least = (long long)R2D_GAME_EDITOR_GRIP * R2D_GAME_EDITOR_GRIP;
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        R2dGameEditorPoint point;
        (void)game_shape_framed(args, shapes, index, &point);
        const long long across = (long long)point.x - args->x;
        const long long down = (long long)point.y - args->y;
        const long long distance = (across * across) + (down * down);
        nearest = (distance <= least) ? index : nearest;
        least = (distance <= least) ? distance : least;
    }
    return nearest;
}

// The first point of the `count` points of `shapes` outside a mesh whose edge lies inside half the grip of the press.
// R2D_GAME_EDITOR_NONE for none
unsigned int game_shape_edge(const GameShapeCfg *args, const GameShapes *shapes, unsigned int count)
{
    const long long reach = (long long)(R2D_GAME_EDITOR_GRIP / 2) * (R2D_GAME_EDITOR_GRIP / 2);
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        R2dGameEditorPoint from;
        R2dGameEditorPoint to;
        (void)game_shape_framed(args, shapes, index, &from);
        const int edged = (from.mesh == 0u) && game_shape_framed(args, shapes, from.next, &to);
        if (edged && (shape_edge_distance(args->x, args->y, &from, &to) <= reach))
        {
            return index;
        }
    }
    return R2D_GAME_EDITOR_NONE;
}

// The point of the press `args` added after the point `edge` of `shapes`. Its own place is the press from the origin
// of that point, back through the scale and the turn of the instance. 1 where the view took it
int game_shape_point_added(const GameShapeCfg *args, const GameShapes *shapes, unsigned int edge)
{
    GameShapePoint point;
    if (!game_shape_point_at(args->game, shapes, edge, &point))
    {
        return 0;
    }
    GameShapeCfg added = *args;
    added.at = point.at;
    added.line = point.line;
    added.place_x = 0LL;
    added.place_y = 0LL;
    int back[2];
    game_place_back(&(GamePlaceCfg){.place = &shapes->way,
                                    .x = args->x - game_lens_across(&args->lens, point.origin_x),
                                    .y = args->y - game_lens_down(&args->lens, point.origin_y),
                                    .pixels_out = back});
    added.x = back[0];
    added.y = back[1];
    return game_shape_added(&added);
}

unsigned int game_shapes_of(const Reddo2dGame *game, unsigned int selected, const Reddo2dTransform *frame,
                            GameShapes *shapes)
{
    const Reddo2dObject *const object = &game->objects[game->placements[selected].object];
    long long lit[2];
    game_place_of(&(GamePlaceCfg){.frame = frame, .place_out = &shapes->way});
    game_place_out(&(GamePlaceCfg){.place = &shapes->way,
                                   .own_x = object->value[REDDO2D_OBJECT_LIGHT_X],
                                   .own_y = object->value[REDDO2D_OBJECT_LIGHT_Y],
                                   .way_out = lit});
    shapes->place_x = frame->x;
    shapes->place_y = frame->y;
    shapes->light_x = frame->x + lit[0];
    shapes->light_y = frame->y + lit[1];
    if (object->lamp != REDDO2D_NONE)
    {
        const Reddo2dLight *const light = &game->lights[object->lamp];
        const int pointed = (light->kind == REDDO2D_LIGHT_FREEFORM) || (light->kind == REDDO2D_LIGHT_MESH);
        // the square of a freeform light with no points has no line of its own, and its place in the text is 0
        const int lined = pointed && (light->points != 0u) && (game->light_points[light->point_first].at != 0u);
        shapes->lamp_first = light->point_first;
        shapes->lamp_count = lined ? light->points : 0u;
        shapes->mesh = (light->kind == REDDO2D_LIGHT_MESH) ? 1u : 0u;
    }
    if (object->value[REDDO2D_OBJECT_SHADOW_CASTER] == REDDO2D_FIXED(REDDO2D_CASTER_SHAPE_EDITOR))
    {
        shapes->caster_first = object->caster_first;
        shapes->caster_count = object->caster_points;
    }
    return shapes->lamp_count + shapes->caster_count;
}
