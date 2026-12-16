// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// game_compositor.h: the game compositor, the program that runs a .game in a window of its own. The play makes the
// game ready once. Then the world runs on the thread of the window. A pacer thread waits for each refresh of the
// display and wakes the window. Each wake steps the world on the fixed step of the game and draws the scene. It
// composes the scene into the raster of the view, scales that raster into the frame, and presents the frame.
//
// A record puts the inputs and the digest of each step into a replay file as the game ends. A play again takes the
// inputs from a replay file in place of the window. It stops at the first step whose digest differs (main.c,
// game_frame.c)
#ifndef REDDO2D_GAME_COMPOSITOR_H
#define REDDO2D_GAME_COMPOSITOR_H
#include "../../compositor/compositor.h"
#include "../../physics/physics.h"
#include "../../window/system.h"
#include "../pad.h"
#include "../play.h"
#include "../replay.h"
#include "../world.h"

// what the game does with a replay file: nothing, a record, or a play again
#define GAME_REPLAY_NONE 0u
#define GAME_REPLAY_RECORD 1u
#define GAME_REPLAY_PLAY 2u

// the commands that a layer of the view records at most, and the rectangles of the clip ring of the view
#define GAME_COMMANDS 16384u
#define GAME_RING 64u

// The side of a page of the atlas of the glyphs and its pages, and the glyphs that the atlas holds. Four pages of
// 1024 pixels hold 64 glyphs at the largest size of a font
#define GAME_ATLAS_SIDE 1024u
#define GAME_ATLAS_PAGES 4u
#define GAME_GLYPHS 1024u

// the color of the bands round the scaled view, and of the view where nothing draws
#define GAME_CLEAR 0xff000000u

// A game in its window. It holds the play, the world, the pads and the replay with what the game does with it, and the
// compositor with its block. Then it holds the raster of the view, the frame with the most pixels that its cell holds,
// and the clock of the steps. Last, it holds the window, the pacer thread and the word that stops the pacer. It also
// holds the end of the game, with the step whose digest differs
typedef struct
{
    Reddo2dPlay play;
    Reddo2dWorld world;
    Reddo2dPads pads;
    Reddo2dReplay replay;
    unsigned int replay_mode;
    char replay_path[REDDO2D_MAP_PATH_BYTES];
    GuiCompositor compositor;
    void *compositor_block;
    GuiRaster view;
    GuiRaster frame;
    unsigned long long frame_pixels;
    PhysicsClock clock;
    unsigned long long clock_ns;
    unsigned long long steps;
    GuiSystem *system;
    PlatformWorker pacer;
    embed_atomic_u32 stopped;
    unsigned int ended;
    unsigned int differs;
    unsigned long long differs_step;
} GameCompositor;

// the events of the window of `game`, which game_frame.c answers
extern const GuiSystemEvents g_game_events;

// the input `input` given to the world of `game`, as a key or a pad (game_frame.c)
void game_input_applied(void *context, const GuiInput *input);
// the pacer of `game`, which wakes the window at each refresh of the display until the game stops (game_frame.c)
void game_paced(void *context);

#endif
