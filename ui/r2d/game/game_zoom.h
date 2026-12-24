// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_zoom.h: the steps of the zoom of the Scene, the lens of a zoom, and the start of a frame about a middle. Then
// the zoom that frames a box. A zoom of 1 and above is a whole scale, and a zoom below -1 is the share -zoom. These
// calls keep no state. The game editor keeps the camera and gives each call the values that it reads (game_editor.c)
#ifndef R2D_GAME_ZOOM_H
#define R2D_GAME_ZOOM_H
#include "../../../includes/reddo/reddo2d/world.h"
#include "game_lens.h"

typedef struct GameZoomCfg GameZoomCfg;

// the largest whole zoom, and the largest zoom that a frame of the selection takes
#define GAME_ZOOM_NEAREST 64
#define GAME_ZOOM_FRAMED 16

// the largest share of a zoom below 1
#define GAME_ZOOM_FARTHEST 8

// the most pixels of the raster that a zoom below 1 averages for the Scene
#define GAME_ZOOM_PIXELS (1ULL << 25u)

// the least and the greatest place of a room, in 16.16
#define GAME_ZOOM_LEAST (-32768LL * REDDO2D_FIXED(1))
#define GAME_ZOOM_MOST (32767LL * REDDO2D_FIXED(1))

// The next zoom from `zoom` toward the room, at `nearest` at most
int game_zoom_nearer(const GameZoomCfg *args);
// The next zoom from `zoom` away from the room, at the share `farthest` at most
int game_zoom_farther(const GameZoomCfg *args);
// the scale of the raster and the share of the frame at the zoom `zoom`
GameLens game_zoom_lens(const GameZoomCfg *args);
// The lens of `zoom` for a Scene of `width` by `height` pixels. Its share falls until the raster holds
// GAME_ZOOM_PIXELS at most
GameLens game_zoom_fitted(const GameZoomCfg *args);
// The place of the room at the left or the top of a raster of `pixels` pixels at `scale`, whose middle is `middle`. The
// middle first moves inside the places of a room, and that middle goes into `middle_out`. The start is a whole pixel of
// the raster
long long game_zoom_start(const GameZoomCfg *args);
// The largest zoom that shows `box` in half of a Scene of `width` by `height` pixels, between `nearest` and the share
// `farthest`. The box holds its left, its top, its right and its bottom in 16.16 of the room
int game_zoom_framed(const GameZoomCfg *args);
// The box of the row `row` of `world` into `box_out`, in 16.16 of the room, as left, top, right and bottom. It is the
// mask of the row, or a square about its place where it has none
void game_zoom_box(const GameZoomCfg *args);

struct GameZoomCfg
{
    int zoom;
    int nearest;
    int farthest;
    long long middle;
    unsigned int pixels;
    unsigned int scale;
    unsigned int width;
    unsigned int height;
    const long long *box;
    const Reddo2dWorld *world;
    unsigned int row;
    long long *middle_out;
    long long *box_out;
};

#endif
