// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_camera.h: the camera of the Scene, inside the game editor alone (game_editor.h). It shows the room at a place
// and a zoom of its own, as the Scene view of the Unity editor does. The world keeps its own view, and the camera
// changes no step of the game.
//
// The camera begins with the view of the game in the middle of the Scene, at the largest whole scale that fits. A zoom
// above 1 is a whole scale. A zoom below 1 is a whole share. The frame then draws at the scale 1, and each square
// of its pixels gives one pixel of the Scene (game_camera.c)
#ifndef R2D_GAME_CAMERA_H
#define R2D_GAME_CAMERA_H
#include "../../../includes/reddo/reddo2d/runner.h"
#include "game_editor.h"
#include "game_lens.h"

typedef struct GameCameraCfg GameCameraCfg;

// the commands of the menu Edit that move the camera
#define GAME_CAMERA_FRAME "frame-selected"
#define GAME_CAMERA_LOCK "lock-view-to-selected"

// the camera with no place, as at the open of a game. The next look begins it
void game_camera_cleared(const GameCameraCfg *args);
// The camera looks at the room of `runner` for a Scene of `width` by `height` pixels. The view that the runner shows
// goes into `seen_out`, and the lens of its frame into `lens_out`. The first look puts the view of the game in the
// middle, at the largest whole scale that leaves `margin` pixels free on each side. A camera with a lock follows its
// instances
void game_camera_looked(const GameCameraCfg *args);
// The zoom of the last look refused by the game. The camera takes the next zoom toward 1, and that zoom is its limit
// until the open of another game. 1, or 0 where the zoom was 1 already
int game_camera_refused(const GameCameraCfg *args);
// the place of the room at the middle of the Scene into `x_out` and `y_out`, in whole pixels. 1, or 0 with no place yet
int game_camera_middle(const GameCameraCfg *args);
// The place of the room at the middle of the Scene into `x_out` and `y_out`, in 16.16, and the zoom into `zoom_out`. 1,
// or 0 with no place yet
int game_camera_place(const GameCameraCfg *args);
// The camera put at the place and the zoom of `place`, in the order of game_camera_place, inside the bounds of a
// camera. It then follows no instance
void game_camera_placed(const GameCameraCfg *args);
// 1 where `name` is one of the two commands, else 0
int game_camera_named(const GameCameraCfg *args);
// The command `name` run on the row `kind`, `index` of the Hierarchy. The first command puts the box round each
// selected instance in the middle, at the largest zoom that shows it in half of the Scene. For another row, the box is
// that of the row.
//
// The second command does this too, and the camera then follows the middle of those instances until that command comes
// again. An instance that does not live has no part in the box. 1, or 0 where `name` is no command of the camera
int game_camera_commanded(const GameCameraCfg *args);

struct GameCameraCfg
{
    const Reddo2dRunner *runner;
    unsigned int width;
    unsigned int height;
    unsigned int margin;
    const char *name;
    unsigned int kind;
    unsigned int index;
    Reddo2dRunnerSeen *seen_out;
    GameLens *lens_out;
    long long *x_out;
    long long *y_out;
    int *zoom_out;
    const double *place;
};

#endif
