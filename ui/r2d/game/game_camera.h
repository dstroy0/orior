// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_camera.h: the camera of the Scene, inside the game editor alone
#ifndef R2D_GAME_CAMERA_H
#define R2D_GAME_CAMERA_H
#include "game_editor.h"

// The camera of the Scene, inside the game editor alone (game_editor.h). It shows the room at a place
// and a zoom of its own, as the Scene view of the Unity editor does. The world keeps its own view, and the camera
// changes no step of the game.
//
// The camera begins with the view of the game in the middle of the Scene, at the largest whole scale that fits. A zoom
// above 1 is a whole scale. A zoom below 1 is a whole share. The frame then draws at the scale 1, and each square
// of its pixels gives one pixel of the Scene (game_editor.c)

typedef struct GameCameraCfg GameCameraCfg;

// the commands of the menu Edit that move the camera
#define GAME_CAMERA_FRAME "frame-selected"
#define GAME_CAMERA_LOCK "lock-view-to-selected"
// the place of the room at the middle of the Scene into `x_out` and `y_out`, in whole pixels. 1, or 0 with no place yet
int game_camera_middle(const GameCameraCfg *args);
// The place of the room at the middle of the Scene into `x_out` and `y_out`, in 16.16, and the zoom into `zoom_out`. 1,
// or 0 with no place yet
int game_camera_place(const GameCameraCfg *args);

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
