// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tool.h: the tools of the Scene, as the overlays Tools and Tool Settings of the Unity editor hold them. View
// moves the camera. Move, Rotate, Scale, Rect and Transform draw a gizmo at the selected instance, and a drag of a part
// of the gizmo writes the `instance` line.
//
// The gizmo is at the place of the instance with Pivot, and at the middle of its sprite with Center. With Local its
// axes take the turn of the instance, and with Global they go along the room. The axes of Scale and the box of Rect
// take the turn of the instance with both. Transform has the parts of Scale with Local alone (game_tool.c).
//
// A selection of more than one instance has one gizmo for all of them (game_tool_group.h).
//
// The write of the line is in game_tool_write.c, and the overlays are in ui/r2d/view/gameview_tool.h
#ifndef R2D_GAME_TOOL_H
#define R2D_GAME_TOOL_H
#include "../../../includes/reddo/reddo2d/runner.h"
#include "game_editor.h"
#include "game_lens.h"

typedef struct R2dSceneToolCfg R2dSceneToolCfg;
typedef struct GameToolCfg GameToolCfg;

// the tools, in the order of the overlay Tools
#define R2D_SCENE_TOOL_VIEW 0u
#define R2D_SCENE_TOOL_MOVE 1u
#define R2D_SCENE_TOOL_ROTATE 2u
#define R2D_SCENE_TOOL_SCALE 3u
#define R2D_SCENE_TOOL_RECT 4u
#define R2D_SCENE_TOOL_TRANSFORM 5u
#define R2D_SCENE_TOOLS 6u

// The parts of a gizmo that a press takes. The box of Rect has nine parts from R2D_SCENE_GRIP_BOX, three across in each
// of three rows. The middle of them moves the instance, and each other one moves its edge or its corner
#define R2D_SCENE_GRIP_NONE 0u
#define R2D_SCENE_GRIP_ACROSS 1u
#define R2D_SCENE_GRIP_UP 2u
#define R2D_SCENE_GRIP_PLANE 3u
#define R2D_SCENE_GRIP_TURN 4u
#define R2D_SCENE_GRIP_WIDER 5u
#define R2D_SCENE_GRIP_TALLER 6u
#define R2D_SCENE_GRIP_SCALE 7u
#define R2D_SCENE_GRIP_BOX 8u
#define R2D_SCENE_GRIP_MIDDLE 12u
#define R2D_SCENE_GRIP_BOX_LAST 16u

// A gizmo on the frame, in the pixels of the window. First its tool, the part that a press holds, and its place. Then
// the ends of its two axes, and the ends of the axes of its scale. An end at the place of the gizmo is no axis. Then
// the radius of its ring, 0 for none. Last, whether it has a box, and the corners of the box, round from the top left
typedef struct
{
    unsigned int tool;
    unsigned int grip;
    int x;
    int y;
    int across[2];
    int up[2];
    int wider[2];
    int taller[2];
    int ring;
    int boxed;
    int corner[4][2];
} R2dSceneGizmo;

// the tool of the Scene
unsigned int r2d_scene_tool_picked(const R2dSceneToolCfg *args);
// the tool `tool` of R2D_SCENE_TOOL_* made the tool of the Scene. Another number changes nothing
void r2d_scene_tool_used(const R2dSceneToolCfg *args);
// the tool whose key is `name`, one of Q, W, E, R, T and Y, made the tool of the Scene. 1, or 0 for each other key
int r2d_scene_tool_keyed(const R2dSceneToolCfg *args);
// 1 where the gizmo is at the middle of the sprite, as Center is, else 0. Then that turned round
int r2d_scene_tool_centered(const R2dSceneToolCfg *args);
void r2d_scene_tool_centering(const R2dSceneToolCfg *args);
// 1 where the axes go along the room, as Global is, else 0. Then that turned round
int r2d_scene_tool_global(const R2dSceneToolCfg *args);
void r2d_scene_tool_globalizing(const R2dSceneToolCfg *args);
// The gizmo of the selected instance of the open editor into `gizmo_out`, with axes of `size` pixels. 1, or 0 where the
// editor shows none (game_editor.c)
int r2d_scene_tool_gizmo(const R2dSceneToolCfg *args);

struct R2dSceneToolCfg
{
    unsigned int tool;
    const char *name;
    int size;
    R2dSceneGizmo *gizmo_out;
};

typedef struct
{
    unsigned int (*picked)(const R2dSceneToolCfg *args);
    void (*used)(const R2dSceneToolCfg *args);
    int (*keyed)(const R2dSceneToolCfg *args);
    int (*centered)(const R2dSceneToolCfg *args);
    void (*centering)(const R2dSceneToolCfg *args);
    int (*global)(const R2dSceneToolCfg *args);
    void (*globalizing)(const R2dSceneToolCfg *args);
    int (*gizmo)(const R2dSceneToolCfg *args);
} R2dSceneToolNs;
EMBED_TABLE_LAYOUT(R2dSceneToolNs, picked, used, keyed, centered, centering, global, globalizing, gizmo);
EMBED_TABLE_STORAGE R2dSceneToolNs r2d_scene_tool EMBED_UNUSED = {
    .picked = r2d_scene_tool_picked,
    .used = r2d_scene_tool_used,
    .keyed = r2d_scene_tool_keyed,
    .centered = r2d_scene_tool_centered,
    .centering = r2d_scene_tool_centering,
    .global = r2d_scene_tool_global,
    .globalizing = r2d_scene_tool_globalizing,
    .gizmo = r2d_scene_tool_gizmo,
};

// The new values of an instance: its place, its two scales and its turn in degrees. The number of each is its bit in
// the values that a drag writes
#define GAME_TOOL_X 0u
#define GAME_TOOL_Y 1u
#define GAME_TOOL_XSCALE 2u
#define GAME_TOOL_YSCALE 3u
#define GAME_TOOL_ANGLE 4u
#define GAME_TOOL_VALUES 5u

// the bound of a value on each side, as the read of a line holds it to 16.16
#define GAME_TOOL_MOST 32767.0

// where an instance is: its place and the middle of its gizmo in pixels of the room, and its turn in degrees
typedef struct
{
    double place[2];
    double middle[2];
    double angle;
} GameToolPlace;

// The gizmo of the instance `index` of the game of `runner` into `gizmo_out`, through the lens `lens`, with axes of
// `size` pixels. 1, or 0 where the game has no such instance
int game_tool_gizmo(const GameToolCfg *args);
// The corners of the box of the instance `index` into `gizmo_out`, with each tool of the Scene. `boxed` is 0 where the
// instance has no box. 1, or 0 where the game has no such instance
int game_tool_box(const GameToolCfg *args);
// The part of that gizmo at `x`, `y` of the frame, R2D_SCENE_GRIP_NONE for none
unsigned int game_tool_grip(const GameToolCfg *args);
// The drag of the part `grip` of that gizmo begun by a press at `x`, `y`
void game_tool_taken(const GameToolCfg *args);
// The drag moved to `x`, `y`, from the values of the instance at the press. The corners of the box keep the shape of
// the sprite where `even` is 1. The drag goes by increments where `stepped` is 1. The first write of a drag begins a
// step of the undo in the view `key`, and each later write goes into that step. 1 where the text changed
int game_tool_moved(const GameToolCfg *args);
// Where the instance `index` is into `place_out`. The middle is that of the group where the selection has one. 1, or 0
// where the game has no such instance
int game_tool_placed(const GameToolCfg *args);
// The command `command` of Grid and Snap (game_snap.h) run on the instance `index`, on the axes of `parts` for a push.
// A push and an align go to each top of a group.
//
// 1 where the grid or the text in the view `key` changed (game_tool_snap.c)
int game_tool_snapped(const GameToolCfg *args);
// the drag ended
void game_tool_released(const GameToolCfg *args);
// The values `value` of the room written over the line of the instance `index` in the view `key`, with the drag `drag`
// of view.h. The line of an instance with a parent takes the values inside its parent. A parent with no area gives no
// way back, and then nothing goes in.
//
// `written` has a bit for each value that goes in. A key that the line does not have goes in at the end of the line,
// where its value is not that of the object. While the game plays, the values go to the instance in the world, and the
// text does not change. 1 where the text or the world changed (game_tool_write.c)
int game_tool_written(const GameToolCfg *args);

struct GameToolCfg
{
    const Reddo2dRunner *runner;
    GameLens lens;
    unsigned int index;
    int size;
    int x;
    int y;
    unsigned int grip;
    int even;
    int stepped;
    unsigned int command;
    unsigned int parts;
    GameToolPlace *place_out;
    const char *key;
    R2dSceneGizmo *gizmo_out;
    const double *value;
    unsigned int written;
    unsigned int drag;
};

#endif
