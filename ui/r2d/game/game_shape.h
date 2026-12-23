// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_shape.h: the shapes of the game editor, inside the editor alone (game_editor.h). A selection has a shape where
// its object has a freeform or a mesh light with points on lines of their own. A caster with the shape_editor source
// is a shape too. The points of the light come first, then the points of the caster.
//
// A point lies at its own place from the place of its light or its instance, through the scale and the turn of the
// instance. Each change goes to the view as a replace, and the view takes it as a step of the undo (game_shape.c,
// game_shape_write.c)
#ifndef R2D_GAME_SHAPE_H
#define R2D_GAME_SHAPE_H
#include "game_editor.h"
#include "game_lens.h"

typedef struct GameShapeCfg GameShapeCfg;

// The selected point taken back, and the drag let go
void game_shape_cleared(const GameShapeCfg *args);
// The selected point kept where the selection `selected` of `game` still has it. Else no point stays selected
void game_shape_read(const GameShapeCfg *args);
// The point `index` of the shapes of the selection `selected` of `game` into `point_out`, on the frame through the lens
// `lens`. 1, or 0 where the shapes have no such point
int game_shape_point(const GameShapeCfg *args);
// 1 where a point of the shapes of the selection is inside the grip of the place `x`, `y` of the frame, else 0
int game_shape_near(const GameShapeCfg *args);
// A press at `x`, `y` on the frame. A point inside R2D_GAME_EDITOR_GRIP takes the selection and the drag. Else an edge
// inside half the grip gives the view `key` a new point after the first point of the edge. 1 where the press took a
// point or an edge, and 0 where the press goes on to the handles
int game_shape_pressed(const GameShapeCfg *args);
// A move to `x`, `y` on the frame while a press holds a point. The view `key` takes its new place. 1 where the text
// changed, and 0 where no press holds a point or the place did not change
int game_shape_moved(const GameShapeCfg *args);
// the drag let go, and the selected point kept
void game_shape_released(const GameShapeCfg *args);
// The key `name`. Delete takes the line of the selected point out of the view `key`, where its shape keeps 3 points at
// least. The answer is one of R2D_GAME_EDITOR_PASSED, R2D_GAME_EDITOR_TAKEN and R2D_GAME_EDITOR_WRITTEN
int game_shape_keyed(const GameShapeCfg *args);
// the place of the line of the selected point in the text into `at_out`, and its line into `line_out`. 1, or 0 for none
int game_shape_line(const GameShapeCfg *args);
// the count of the points of the shapes and the selected point into `shown_out`
void game_shape_shown(const GameShapeCfg *args);
// The place `place_x`, `place_y` in whole pixels of the game, moved by `x`, `y` pixels of the frame through the lens
// `lens`. The new place goes over the third and the fourth word of the line `line` at `at` of the view `key`, with
// the drag `drag` of view.h. 1 where the view took a change
int game_shape_placed(const GameShapeCfg *args);
// A new line after the line `line` at `at` of the view `key`, with the first two words of that line. Its place is
// `place_x`, `place_y` moved by `x`, `y` pixels of the frame through the lens `lens`. 1 where the view took it
int game_shape_added(const GameShapeCfg *args);
// the line `line` at `at` taken out of the view `key`, with one end of a line. 1 where the view took it
int game_shape_cut(const GameShapeCfg *args);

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

#endif
