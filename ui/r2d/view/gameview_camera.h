// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_camera.h: the pointer and the keys that move the camera of the Scene, as in the Scene view of the Unity
// editor.
//
// A drag of the middle button or the right button moves the room with the pointer. A drag of the left button with
// Control and Alt does the same. With the tool View, each drag of the left button does it (game_editor.h). The wheel
// zooms at the pointer, and so does a drag of the right button with Alt. An arrow key moves the camera, and Shift makes
// it faster.
//
// A press of the right button with no drag moves nothing, and its release opens the menu of the Scene
// (gameview_camera.c)
#ifndef R2D_GAMEVIEW_CAMERA_H
#define R2D_GAMEVIEW_CAMERA_H
#include "../../../includes/window/work.h"
#include "../game/game_editor.h"

typedef struct GameviewCameraCfg GameviewCameraCfg;

// The last release of the camera: none since the last question, a right press with no drag, or another right press
#define GAMEVIEW_CAMERA_NONE 0
#define GAMEVIEW_CAMERA_STILL 1
#define GAMEVIEW_CAMERA_DRAGGED 2

// The press of the button `button` on the frame of the Scene at the place of the work. 1 where it moves the camera
// until its release, or 0
int gameview_camera_pressed(const GameviewCameraCfg *args);
// the camera moved to the pointer while such a press holds. 1 where one holds, else 0
int gameview_camera_moved(const GameviewCameraCfg *args);
// the press let go
void gameview_camera_released(const GameviewCameraCfg *args);
// How the last press of the right button ended, once: the next question has the answer GAMEVIEW_CAMERA_NONE
int gameview_camera_ended(const GameviewCameraCfg *args);
// the wheel of the work over the frame at `place`: one step of the zoom at the pointer
void gameview_camera_wheel(const GameviewCameraCfg *args);
// the key `name`, where it is an arrow. 1 where it moved the camera, else 0
int gameview_camera_keyed(const GameviewCameraCfg *args);
// The outline of the room on the frame at `place` of the editor `shown`. Then a solid green outline of the area that
// the window of the game shows. A dotted green outline shows its Reference Resolution, as Unity draws the two. Where
// the two areas are one, the solid outline shows
void gameview_camera_draw(const GameviewCameraCfg *args);

struct GameviewCameraCfg
{
    const WorkCfg *work;
    unsigned int button;
    Rect place;
    const R2dGameEditorShown *shown;
    const char *name;
};

typedef struct
{
    int (*pressed)(const GameviewCameraCfg *args);
    int (*moved)(const GameviewCameraCfg *args);
    void (*released)(const GameviewCameraCfg *args);
    int (*ended)(const GameviewCameraCfg *args);
    void (*wheel)(const GameviewCameraCfg *args);
    int (*keyed)(const GameviewCameraCfg *args);
    void (*draw)(const GameviewCameraCfg *args);
} GameviewCameraNs;
EMBED_TABLE_LAYOUT(GameviewCameraNs, pressed, moved, released, ended, wheel, keyed, draw);
EMBED_TABLE_STORAGE GameviewCameraNs gameview_camera EMBED_UNUSED = {
    .pressed = gameview_camera_pressed,
    .moved = gameview_camera_moved,
    .released = gameview_camera_released,
    .ended = gameview_camera_ended,
    .wheel = gameview_camera_wheel,
    .keyed = gameview_camera_keyed,
    .draw = gameview_camera_draw,
};

#endif
