// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_shape.h: the shapes of the game editor, inside the editor alone (game_editor.h). A selection has a shape where
// its object has a freeform or a mesh light with points on lines of their own. A caster with the shape_editor source is
// a shape too. The points of the light come first, then the points of the caster. Each call here keeps no state, and
// the state machine is in game_editor.c.
#ifndef R2D_GAME_SHAPE_H
#define R2D_GAME_SHAPE_H
#include "game_editor.h"
#include "game_place.h"

// The shapes of the game editor, inside the editor alone (game_editor.h). A selection has a shape where
// its object has a freeform or a mesh light with points on lines of their own. A caster with the shape_editor source
// is a shape too. The points of the light come first, then the points of the caster.
//
// A point lies at its own place from the place of its light or its instance, through the scale and the turn of the
// instance. Each change goes to the view as a replace, and the view takes it as a step of the undo (game_editor.c)

typedef struct GameShapeCfg GameShapeCfg;

struct GameShapeCfg
{
    const Reddo2dGame *game;
    GameLens lens;
    unsigned int selected;
    const char *key;
    unsigned int index;
    int x;
    int y;
    const char *name;
    R2dGameEditorPoint *point_out;
    R2dGameEditorShown *shown_out;
    unsigned int *at_out;
    unsigned int *line_out;
    unsigned int at;
    unsigned int line;
    long long place_x;
    long long place_y;
    unsigned int drag;
};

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

// The shapes of the instance `selected` of `game` into `shapes`, with `frame` its Transform in the room. The answer is
// the count of their points
unsigned int game_shapes_of(const Reddo2dGame *game, unsigned int selected, const Reddo2dTransform *frame,
                            GameShapes *shapes);

// The point `index` of `shapes` of `game` into `point`. 1, or 0 where there is no such point. The edge of a mesh point
// goes round its triangle. The edge of each other point goes to the next point of its shape, the last to the first
int game_shape_point_at(const Reddo2dGame *game, const GameShapes *shapes, unsigned int index, GameShapePoint *point);

// the point `index` of the shapes of the selection on the frame into `framed`. 1, or 0 where there is no such point
int game_shape_framed(const GameShapeCfg *args, const GameShapes *shapes, unsigned int index,
                      R2dGameEditorPoint *framed);

// the nearest of the `count` points of `shapes` to the press inside the grip, R2D_GAME_EDITOR_NONE for none
unsigned int game_shape_nearest(const GameShapeCfg *args, const GameShapes *shapes, unsigned int count);

// The first point of the `count` points of `shapes` outside a mesh whose edge lies inside half the grip of the press.
// R2D_GAME_EDITOR_NONE for none
unsigned int game_shape_edge(const GameShapeCfg *args, const GameShapes *shapes, unsigned int count);

// The point of the press `args` added after the point `edge` of `shapes`. Its own place is the press from the origin
// of that point, back through the scale and the turn of the instance. 1 where the view took it
int game_shape_point_added(const GameShapeCfg *args, const GameShapes *shapes, unsigned int edge);

#endif
