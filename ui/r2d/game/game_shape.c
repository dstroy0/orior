// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_shape.c: the shapes of the game editor (game_shape.h). The points of a shape come from the read of the game,
// each with the place of its line. The place of a point copies the place of the scene (scene_light.c). The drag copies
// the drag of an instance, and the changes of the text go through game_shape_write.c
#include "game_shape.h"

#include "../../../includes/editor/view.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "game_place.h"

// The shapes of the selection. First the first point and the count of the points of its light, and whether the light
// is a mesh. Then the first point and the count of the points of its caster. Then the place of its light and of its
// instance in 16.16 of the room. Last, the scale and the turn of the instance
typedef struct
{
    unsigned int lamp_first;
    unsigned int lamp_count;
    unsigned int mesh;
    unsigned int caster_first;
    unsigned int caster_count;
    long long light_x;
    long long light_y;
    long long place_x;
    long long place_y;
    GamePlace way;
} GameShapes;

// A point of the shapes. First its own place and its place in the room, each in 16.16. Then its line and the place of
// its line in the text. Then the point at the other end of its edge, and whether the point is of a mesh. Then the
// count of the points of its shape. Last, its origin in the room: the place of its light or of its instance
typedef struct
{
    embed_i32 own_x;
    embed_i32 own_y;
    long long room_x;
    long long room_y;
    unsigned int line;
    unsigned int at;
    unsigned int next;
    unsigned int mesh;
    unsigned int count;
    long long origin_x;
    long long origin_y;
} GameShapePoint;

// The selected point, R2D_GAME_EDITOR_NONE for none. Then whether a press holds it, and whether its drag wrote the
// text. Last, the place of the press on the frame, and the own place of the point at the press in 16.16
typedef struct
{
    unsigned int selected;
    unsigned int held;
    unsigned int written;
    int pressed_x;
    int pressed_y;
    embed_i32 start_x;
    embed_i32 start_y;
} GameShape;

static GameShape s_shape = {.selected = R2D_GAME_EDITOR_NONE};

// the place `place` in 16.16 of the room, on the frame whose view starts at `view`, in the pixels of the window
static int shape_on_frame(long long place, embed_i32 view, unsigned int scale)
{
    const long long pixel = ((place - (long long)view) * (long long)scale) >> REDDO2D_FIXED_SHIFT;
    // the clamp keeps the pixel far inside an int
    return (int)((pixel < -R2D_GAME_EDITOR_FAR) ? -R2D_GAME_EDITOR_FAR
                                                : ((pixel > R2D_GAME_EDITOR_FAR) ? R2D_GAME_EDITOR_FAR : pixel));
}

// The shapes of the selection into `shapes`. The answer is the count of their points, 0 where the selection has none
static unsigned int shapes_of(const GameShapeCfg *args, GameShapes *shapes)
{
    *shapes = (GameShapes){.way = {{1.0, 0.0, 0.0, 1.0}}};
    const Reddo2dGame *const game = args->game;
    if ((game == NULL) || (args->selected >= game->count.placements))
    {
        return 0u;
    }
    const Reddo2dPlacement *const placement = &game->placements[args->selected];
    const Reddo2dObject *const object = &game->objects[placement->object];
    long long lit[2];
    game_place_of(&(GamePlaceCfg){.object = object, .place_out = &shapes->way});
    game_place_out(&(GamePlaceCfg){.place = &shapes->way,
                                   .own_x = object->value[REDDO2D_OBJECT_LIGHT_X],
                                   .own_y = object->value[REDDO2D_OBJECT_LIGHT_Y],
                                   .way_out = lit});
    shapes->place_x = placement->x;
    shapes->place_y = placement->y;
    shapes->light_x = placement->x + lit[0];
    shapes->light_y = placement->y + lit[1];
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

// The point `index` of `shapes` of `game` into `point`. 1, or 0 where there is no such point. The edge of a mesh point
// goes round its triangle. The edge of each other point goes to the next point of its shape, the last to the first
static int shape_point(const Reddo2dGame *game, const GameShapes *shapes, unsigned int index, GameShapePoint *point)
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
static int shape_framed(const GameShapeCfg *args, const GameShapes *shapes, unsigned int index,
                        R2dGameEditorPoint *framed)
{
    GameShapePoint point;
    if (!shape_point(args->game, shapes, index, &point))
    {
        return 0;
    }
    *framed = (R2dGameEditorPoint){.x = shape_on_frame(point.room_x, args->view_x, args->scale),
                                   .y = shape_on_frame(point.room_y, args->view_y, args->scale),
                                   .line = point.line,
                                   .next = point.next,
                                   .mesh = point.mesh};
    return 1;
}

// the selected point of the shapes of the selection into `point`. 1, or 0 where the selection has no selected point
static int shape_selected(const GameShapeCfg *args, GameShapes *shapes, GameShapePoint *point)
{
    return (s_shape.selected != R2D_GAME_EDITOR_NONE) && (shapes_of(args, shapes) != 0u) &&
           shape_point(args->game, shapes, s_shape.selected, point);
}

void game_shape_cleared(const GameShapeCfg *args)
{
    (void)args;
    s_shape = (GameShape){.selected = R2D_GAME_EDITOR_NONE};
}

void game_shape_read(const GameShapeCfg *args)
{
    GameShapes shapes;
    if ((s_shape.selected != R2D_GAME_EDITOR_NONE) && (s_shape.selected >= shapes_of(args, &shapes)))
    {
        game_shape_cleared(args);
    }
}

int game_shape_point(const GameShapeCfg *args)
{
    GameShapes shapes;
    return (shapes_of(args, &shapes) != 0u) && shape_framed(args, &shapes, args->index, args->point_out);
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
static unsigned int shape_nearest(const GameShapeCfg *args, const GameShapes *shapes, unsigned int count)
{
    unsigned int nearest = R2D_GAME_EDITOR_NONE;
    long long least = (long long)R2D_GAME_EDITOR_GRIP * R2D_GAME_EDITOR_GRIP;
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        R2dGameEditorPoint point;
        (void)shape_framed(args, shapes, index, &point);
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
static unsigned int shape_edge(const GameShapeCfg *args, const GameShapes *shapes, unsigned int count)
{
    const long long reach = (long long)(R2D_GAME_EDITOR_GRIP / 2) * (R2D_GAME_EDITOR_GRIP / 2);
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        R2dGameEditorPoint from;
        R2dGameEditorPoint to;
        (void)shape_framed(args, shapes, index, &from);
        const int edged = (from.mesh == 0u) && shape_framed(args, shapes, from.next, &to);
        if (edged && (shape_edge_distance(args->x, args->y, &from, &to) <= reach))
        {
            return index;
        }
    }
    return R2D_GAME_EDITOR_NONE;
}

// The point of the press `args` added after the point `edge` of `shapes`. Its own place is the press from the origin
// of that point, back through the scale and the turn of the instance. 1 where the view took it
static int shape_added(const GameShapeCfg *args, const GameShapes *shapes, unsigned int edge)
{
    GameShapePoint point;
    if (!shape_point(args->game, shapes, edge, &point))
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
                                    .x = args->x - shape_on_frame(point.origin_x, args->view_x, args->scale),
                                    .y = args->y - shape_on_frame(point.origin_y, args->view_y, args->scale),
                                    .pixels_out = back});
    added.x = back[0];
    added.y = back[1];
    return game_shape_added(&added);
}

int game_shape_pressed(const GameShapeCfg *args)
{
    GameShapes shapes;
    const unsigned int count = shapes_of(args, &shapes);
    const unsigned int nearest = shape_nearest(args, &shapes, count);
    GameShapePoint point;
    if ((nearest != R2D_GAME_EDITOR_NONE) && shape_point(args->game, &shapes, nearest, &point))
    {
        s_shape = (GameShape){nearest, 1u, 0u, args->x, args->y, point.own_x, point.own_y};
        return 1;
    }
    game_shape_cleared(args);
    const unsigned int edge = shape_edge(args, &shapes, count);
    if (edge == R2D_GAME_EDITOR_NONE)
    {
        return 0;
    }
    s_shape.selected = shape_added(args, &shapes, edge) ? (edge + 1u) : R2D_GAME_EDITOR_NONE;
    return 1;
}

int game_shape_moved(const GameShapeCfg *args)
{
    GameShapes shapes;
    GameShapePoint point;
    if ((s_shape.held == 0u) || !shape_selected(args, &shapes, &point))
    {
        return 0;
    }
    // the way of the pointer goes back through the scale and the turn of the instance
    int back[2];
    game_place_back(&(GamePlaceCfg){
        .place = &shapes.way, .x = args->x - s_shape.pressed_x, .y = args->y - s_shape.pressed_y, .pixels_out = back});
    GameShapeCfg placed = *args;
    placed.at = point.at;
    placed.line = point.line;
    placed.place_x = (long long)s_shape.start_x >> REDDO2D_FIXED_SHIFT;
    placed.place_y = (long long)s_shape.start_y >> REDDO2D_FIXED_SHIFT;
    placed.x = back[0];
    placed.y = back[1];
    placed.drag = (s_shape.written != 0u) ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN;
    const int taken = game_shape_placed(&placed);
    s_shape.written = (taken || (s_shape.written != 0u)) ? 1u : 0u;
    return taken;
}

void game_shape_released(const GameShapeCfg *args)
{
    (void)args;
    s_shape.held = 0u;
    s_shape.written = 0u;
}

int game_shape_keyed(const GameShapeCfg *args)
{
    const int cut = (args->name != NULL) &&
                    EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = "Delete", .cap = 16u);
    if (!cut || (s_shape.selected == R2D_GAME_EDITOR_NONE))
    {
        return R2D_GAME_EDITOR_PASSED;
    }
    GameShapes shapes;
    GameShapePoint point;
    if (!shape_selected(args, &shapes, &point) || (point.mesh != 0u) || (point.count <= 3u))
    {
        return R2D_GAME_EDITOR_TAKEN;
    }
    GameShapeCfg taken_out = *args;
    taken_out.at = point.at;
    taken_out.line = point.line;
    const int taken = game_shape_cut(&taken_out);
    game_shape_cleared(args);
    return taken ? R2D_GAME_EDITOR_WRITTEN : R2D_GAME_EDITOR_TAKEN;
}

int game_shape_line(const GameShapeCfg *args)
{
    GameShapes shapes;
    GameShapePoint point;
    if (!shape_selected(args, &shapes, &point))
    {
        return 0;
    }
    *args->at_out = point.at;
    *args->line_out = point.line;
    return 1;
}

void game_shape_shown(const GameShapeCfg *args)
{
    GameShapes shapes;
    args->shown_out->points = shapes_of(args, &shapes);
    args->shown_out->point = s_shape.selected;
}
