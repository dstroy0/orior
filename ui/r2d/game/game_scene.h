// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_scene.h: the Scene of the game editor: its options, its selection, its grid and snaps, its state and its tools
#ifndef R2D_GAME_SCENE_H
#define R2D_GAME_SCENE_H
#include "game_editor.h"

// The View Options of the Scene, as in the Unity editor. They are the light of the Scene, its gizmos,
// and a switch for each kind of gizmo. The kinds go for the gizmos of the Game too. The options change what the editor
// shows, and never the game. The switch of the eyes is part of the Hierarchy (game_editor.h, game_editor.c)

typedef struct R2dSceneOptionsCfg R2dSceneOptionsCfg;

// The switches: the light of the Scene, all of its gizmos, and the panel of the kinds
#define R2D_OPTION_LIT 0u
#define R2D_OPTION_GIZMOS 1u
#define R2D_OPTION_OPEN 2u
// Then the kinds of gizmos: the handles of the instances, the places of their lights, and the boxes of the collisions.
// Then the bones of the ragdolls, the limits of their joints, the points of the shapes, and the outlines of the camera.
// Last the outlines of the selection
#define R2D_OPTION_INSTANCES 3u
#define R2D_OPTION_LIGHTS 4u
#define R2D_OPTION_COLLIDERS 5u
#define R2D_OPTION_BONES 6u
#define R2D_OPTION_LIMITS 7u
#define R2D_OPTION_SHAPES 8u
#define R2D_OPTION_CAMERA 9u
#define R2D_OPTION_OUTLINE 10u
#define R2D_OPTIONS 11u

// 1 where the switch `at` is on, else 0
int r2d_scene_options_on(const R2dSceneOptionsCfg *args);
// the switch `at` turned round. The open editor then draws the Scene again (game_editor.c)
void r2d_scene_options_switched(const R2dSceneOptionsCfg *args);

struct R2dSceneOptionsCfg
{
    unsigned int at;
};

typedef struct
{
    int (*on)(const R2dSceneOptionsCfg *args);
    void (*switched)(const R2dSceneOptionsCfg *args);
} R2dSceneOptionsNs;
EMBED_TABLE_LAYOUT(R2dSceneOptionsNs, on, switched);
EMBED_TABLE_STORAGE R2dSceneOptionsNs r2d_scene_options EMBED_UNUSED = {
    .on = r2d_scene_options_on,
    .switched = r2d_scene_options_switched,
};

// The presses in the Scene that select more than one instance (game_editor.h), as in the Unity editor. A
// drag from a place with no handle makes a rectangle, and it selects each instance that it touches.
//
// An instance with a sprite touches the rectangle with the box of its sprite, under the turn and the scales of the
// instance. An instance with no such box touches it with its place. One that does not show takes no part, and neither
// does one whose hand is off.
//
// The outlines of the selected instances and of those below them are here too, for the draw of the Scene
// (ui/r2d/view/gameview_region.h)

typedef struct R2dGameRegionCfg R2dGameRegionCfg;

// The marks of an instance in a draw: no mark, a selected instance, and one below a selected instance
#define R2D_GAME_REGION_NONE 0u
#define R2D_GAME_REGION_CHOSEN 1u
#define R2D_GAME_REGION_BELOW 2u

// The rectangle of the drag into `box_out`, as left, top, right and bottom on the frame. 1, or 0 where no drag makes
// one
int r2d_game_region_boxed(const R2dGameRegionCfg *args);
// The marks of all instances read for a draw. The count of the instances, or 0 while the Scene shows no handle
// (game_editor.c)
unsigned int r2d_game_region_marked(const R2dGameRegionCfg *args);
// the mark R2D_GAME_REGION_* of the instance `index` in those marks
unsigned int r2d_game_region_mark(const R2dGameRegionCfg *args);
// The corners of the box of the instance `index` into `corner_out`, round from the top left. 1, or 0 where it has no
// mark, no box, or does not show (game_editor.c)
int r2d_game_region_outlined(const R2dGameRegionCfg *args);

struct R2dGameRegionCfg
{
    const Reddo2dRunner *runner;
    GameLens lens;
    unsigned int index;
    unsigned int how;
    int x;
    int y;
    int *box_out;
    int (*corner_out)[2];
};

typedef struct
{
    int (*boxed)(const R2dGameRegionCfg *args);
    unsigned int (*marked)(const R2dGameRegionCfg *args);
    unsigned int (*mark)(const R2dGameRegionCfg *args);
    int (*outlined)(const R2dGameRegionCfg *args);
} R2dGameRegionNs;
EMBED_TABLE_LAYOUT(R2dGameRegionNs, boxed, marked, mark, outlined);
EMBED_TABLE_STORAGE R2dGameRegionNs r2d_game_region EMBED_UNUSED = {
    .boxed = r2d_game_region_boxed,
    .marked = r2d_game_region_marked,
    .mark = r2d_game_region_mark,
    .outlined = r2d_game_region_outlined,
};

// The grid of the Scene and the snaps of its tools, as Grid and Snap of the Unity editor.
//
// The grid has a size on each axis, a place and a turn. A snap to the grid puts the gizmo of Move on a line of the
// grid. It needs axes along the room: with Local on a turned instance, the drag goes by increments. The increments of
// Move, of Rotate and of Scale each have a switch and a size. Control in a drag turns the increments on.
//
// The grid of a game starts at the size of the tiles of its first map, and at R2D_SNAP_GRID pixels with no map. The
// increment of Move starts at half of the grid (game_editor.c)

typedef struct R2dSceneSnapCfg R2dSceneSnapCfg;
typedef struct GameSnapCfg GameSnapCfg;

// The switches: the grid on show, the snap to the grid, and the increments of Move, of Rotate and of Scale. Last, the
// panel of the settings
#define R2D_SNAP_SHOWN 0u
#define R2D_SNAP_GRIDDED 1u
#define R2D_SNAP_STEPPED 2u
#define R2D_SNAP_TURNED 3u
#define R2D_SNAP_SCALED 4u
#define R2D_SNAP_OPEN 5u
#define R2D_SNAP_SWITCHES 6u

// The values: the size of the grid and the increment of Move. Then the increments of Rotate, in degrees, and of Scale,
// and the opacity of the grid from 0 to 1. Last the place of the grid in pixels of the room, and its turn in degrees
#define R2D_SNAP_GRID_X 0u
#define R2D_SNAP_GRID_Y 1u
#define R2D_SNAP_STEP_X 2u
#define R2D_SNAP_STEP_Y 3u
#define R2D_SNAP_ANGLE 4u
#define R2D_SNAP_SCALE 5u
#define R2D_SNAP_OPACITY 6u
#define R2D_SNAP_PLACE_X 7u
#define R2D_SNAP_PLACE_Y 8u
#define R2D_SNAP_TURN 9u
#define R2D_SNAP_VALUES 10u

// the size of the grid of a game with no map, in pixels of the room
#define R2D_SNAP_GRID 16.0

// The least pixels of the window between two lines of the grid. A grid with less shows each second line, or each
// fourth, and further by doubles
#define R2D_SNAP_LEAST 8.0

// The commands of Grid and Snap in the menu Edit, in the order of this table
#define R2D_SNAP_SETTINGS 0u
#define R2D_SNAP_TOGGLE 1u
#define R2D_SNAP_PUSH 2u
#define R2D_SNAP_ALIGN 3u
#define R2D_SNAP_GROW 4u
#define R2D_SNAP_SHRINK 5u
#define R2D_SNAP_TO_HANDLE 6u
#define R2D_SNAP_TO_OBJECT 7u
#define R2D_SNAP_TURN_TO_HANDLE 8u
#define R2D_SNAP_TURN_TO_OBJECT 9u
#define R2D_SNAP_WORLD 10u
#define R2D_SNAP_CUSTOM 11u
#define R2D_SNAP_COMMANDS 12u

// the switches and the values, and whether a last custom place of the grid is there for the command R2D_SNAP_CUSTOM
typedef struct
{
    int on[R2D_SNAP_SWITCHES];
    double value[R2D_SNAP_VALUES];
    int custom;
} R2dSceneSnap;

// The lines of the grid on the frame, in pixels of the window. A crossing of two lines comes first, then the ways from
// it to the next crossing across and down
typedef struct
{
    double x;
    double y;
    double across[2];
    double down[2];
} R2dSceneGrid;

// the switches and the values into `snap_out`
void r2d_scene_snap_read(const R2dSceneSnapCfg *args);
// the switch `at` turned round
void r2d_scene_snap_switched(const R2dSceneSnapCfg *args);
// The value `at` made `value`, inside its bounds. The size of the grid and the increment of Move take it on both axes
// where `both` is 1
void r2d_scene_snap_valued(const R2dSceneSnapCfg *args);
// The lines of the grid of the open editor into `grid_out`. 1, or 0 where the grid is off or no game shows
// (game_editor.c)
int r2d_scene_snap_grid(const R2dSceneSnapCfg *args);
// The command `at` of the table above run on the selection of the open editor. A push goes along the axes of `parts`,
// 1 for x, 2 for y and 3 for both. 1, or 0 where it changed nothing
// (game_editor.c)
int r2d_scene_snap_run(const R2dSceneSnapCfg *args);

struct R2dSceneSnapCfg
{
    unsigned int at;
    double value;
    int both;
    unsigned int parts;
    R2dSceneSnap *snap_out;
    R2dSceneGrid *grid_out;
};

typedef struct
{
    void (*read)(const R2dSceneSnapCfg *args);
    void (*switched)(const R2dSceneSnapCfg *args);
    void (*valued)(const R2dSceneSnapCfg *args);
    int (*grid)(const R2dSceneSnapCfg *args);
    int (*run)(const R2dSceneSnapCfg *args);
} R2dSceneSnapNs;
EMBED_TABLE_LAYOUT(R2dSceneSnapNs, read, switched, valued, grid, run);
EMBED_TABLE_STORAGE R2dSceneSnapNs r2d_scene_snap EMBED_UNUSED = {
    .read = r2d_scene_snap_read,
    .switched = r2d_scene_snap_switched,
    .valued = r2d_scene_snap_valued,
    .grid = r2d_scene_snap_grid,
    .run = r2d_scene_snap_run,
};

struct GameSnapCfg
{
    const Reddo2dRunner *runner;
    const R2dSceneSnap *snap;
    const char *name;
    const double *from;
    const double *axis;
    double *way;
    unsigned int parts;
    int aligned;
    int stepped;
    double amount;
};

// The state of the Scene as a text, which the reader of a game has back at its next open. The Unity
// editor keeps the same state in the folder Library of a project. The text is no part of the game.
//
// It has a line for each of these: the tool, the camera, Grid and Snap, the View Options and the switch of the eyes.
// Then come the rows of the Hierarchy, each with its identity. A row has a line where its arrow, its hand or its eye is
// not as at the start. The default parent has a line too. A row that the game no longer has is no fault (game_editor.c)

typedef struct R2dSceneStateCfg R2dSceneStateCfg;

// the bytes that a text of the state can take, with the 0 at the end (game_editor.c)
unsigned long long r2d_scene_state_room(const R2dSceneStateCfg *args);
// The state of the open editor onto `out`. 1, or 0 where the editor shows no game (game_editor.c)
int r2d_scene_state_written(const R2dSceneStateCfg *args);
// The `length` bytes at `text` put into the open editor. A line that no state has changes nothing. 1, or 0 where the
// editor shows no game yet (game_editor.c)
int r2d_scene_state_read(const R2dSceneStateCfg *args);

struct R2dSceneStateCfg
{
    VerbaLinea *out;
    const char *text;
    unsigned int length;
};

typedef struct
{
    unsigned long long (*room)(const R2dSceneStateCfg *args);
    int (*written)(const R2dSceneStateCfg *args);
    int (*read)(const R2dSceneStateCfg *args);
} R2dSceneStateNs;
EMBED_TABLE_LAYOUT(R2dSceneStateNs, room, written, read);
EMBED_TABLE_STORAGE R2dSceneStateNs r2d_scene_state EMBED_UNUSED = {
    .room = r2d_scene_state_room,
    .written = r2d_scene_state_written,
    .read = r2d_scene_state_read,
};

// The tools of the Scene, as the overlays Tools and Tool Settings of the Unity editor hold them. View
// moves the camera. Move, Rotate, Scale, Rect and Transform draw a gizmo at the selected instance, and a drag of a part
// of the gizmo writes the `instance` line.
//
// The gizmo is at the place of the instance with Pivot, and at the middle of its sprite with Center. With Local its
// axes take the turn of the instance, and with Global they go along the room. The axes of Scale and the box of Rect
// take the turn of the instance with both. Transform has the parts of Scale with Local alone (game_editor.c).
//
// A selection of more than one instance has one gizmo for all of them (game_editor.h).
//
// The write of the line is in game_editor.c, and the overlays are in ui/r2d/view/gameview_tool.h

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
