// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_region.h: the presses in the Scene that select more than one instance (game_picks.h), as in the Unity editor. A
// drag from a place with no handle makes a rectangle, and it selects each instance that it touches.
//
// An instance with a sprite touches the rectangle with the box of its sprite, under the turn and the scales of the
// instance. An instance with no such box touches it with its place. One that does not show takes no part, and neither
// does one whose hand is off.
//
// The outlines of the selected instances and of those below them are here too, for the draw of the Scene
// (ui/r2d/view/gameview_region.h)
#ifndef R2D_GAME_REGION_H
#define R2D_GAME_REGION_H
#include "../../../includes/reddo/reddo2d/runner.h"
#include "game_lens.h"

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

// A rectangle begun at `x`, `y` of the frame, over the selection of that moment. With the way R2D_GAME_PICK_TURNED of
// `how`, an instance that it touches goes in or out. With each other way it goes in
void game_region_begun(const R2dGameRegionCfg *args);
// The instance `index` joined to the selection by `how` at the release of the press at `x`, `y`. A drag from there
// takes that back
void game_region_waits(const R2dGameRegionCfg *args);
// The pointer at `x`, `y`, over the game of `runner` through the lens `lens`. 1 where a rectangle changed the
// selection, else 0
int game_region_moved(const R2dGameRegionCfg *args);
// The press let go. 1 where the instance that waits joined the selection, else 0
int game_region_released(const R2dGameRegionCfg *args);
// no rectangle, and no instance that waits
void game_region_cleared(const R2dGameRegionCfg *args);
// the marks of the game of `runner` read, and the count of its instances
unsigned int game_region_marks(const R2dGameRegionCfg *args);
// the corners of r2d_game_region_outlined for the game of `runner` through the lens `lens`
int game_region_outline(const R2dGameRegionCfg *args);

#endif
