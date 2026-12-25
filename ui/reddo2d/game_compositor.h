// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_compositor.h: the game compositor, the program that runs a .game in a window of its own. The play makes the
// game ready once. Then the world runs on the thread of the window. A pacer thread waits for each refresh of the
// display and wakes the window. Each wake steps the world on the fixed step of the game and draws the scene. It
// composes the scene into the raster of the view, copies that raster into the frame, and presents the frame.
//
// The raster of the view is the view of the game times the largest whole scale that the window holds. Its sprites and
// tiles draw at the pixels of that scale. A crop of the game that is open, or its upscale, shows the picture that the
// runner makes from that raster.
//
// A record puts the inputs and the digest of each step into a replay file as the game ends. A play again takes the
// inputs from a replay file in place of the window. It stops at the first step whose digest differs.
//
// A watch of the folder of the game sets a word at each save under that folder. The next wake makes the play again
// from the files and begins the world again in the same window, as a new run. A record begins again with it. A refusal
// of the files says its line, and the window keeps its last frame until the next save. A play again takes no watch, as
// its run must take the files that it began with.
//
// The sounds of each step go to a mixer. The device of the system plays the mixer on a thread of its own
// (main.c, game_frame.c)
#ifndef REDDO2D_GAME_COMPOSITOR_H
#define REDDO2D_GAME_COMPOSITOR_H
#include "../../includes/reddo/reddo2d/replay.h"
#include "../../includes/reddo/reddo2d/runner.h"
#include "../../includes/window/system.h"

// what the game does with a replay file: nothing, a record, or a play again
#define GAME_REPLAY_NONE 0u
#define GAME_REPLAY_RECORD 1u
#define GAME_REPLAY_PLAY 2u

// the color of the bands round the scaled view
#define GAME_CLEAR REDDO2D_RUNNER_CLEAR

// A game in its window. It holds the path of its .game, the runner of the game, and the replay with what the game does
// with it. Then it holds the frame with the most pixels that its cell holds. The largest monitor and the steps of each
// second that `--speed` gives come next, 0 for the speed of the game. Then it holds the window, the pacer thread and
// the word that stops the pacer. It also holds the end of the game with the step whose digest differs.
//
// The pacer sets `woken` at a wake, and the window clears it as it takes the wake. While it is 1, the pacer sends no
// other wake. Thus the queue of the window holds one wake at most, and a slow frame keeps no input back.
//
// The watch sets `changed` at a save, and `refused` is 1 while the files of the game refuse. `whole` is 1 where the
// next wake draws the whole frame: at the start of a run, and after the window changes its size
typedef struct
{
    const char *game_file;
    Reddo2dRunner runner;
    Reddo2dReplay replay;
    unsigned int replay_mode;
    char replay_path[REDDO2D_MAP_PATH_BYTES];
    Raster frame;
    unsigned long long frame_pixels;
    unsigned int monitor_width;
    unsigned int monitor_height;
    unsigned int speed;
    System *system;
    PlatformWorker pacer;
    embed_atomic_u32 stopped;
    embed_atomic_u32 woken;
    unsigned int ended;
    unsigned int differs;
    unsigned long long differs_step;
    embed_atomic_u32 changed;
    unsigned int refused;
    unsigned int whole;
} GameCompositor;

// the events of the window of `game`, which game_frame.c answers
const SystemEvents *game_events(void);

// the input `input` given to the world of `game`, as a key or a pad (game_frame.c)
void game_input_applied(void *context, const Input *input);
// the pacer of `game`, which wakes the window at each refresh of the display until the game stops (game_frame.c)
void game_paced(void *context);
// The cells of the play of `game` given back, then the play made again from its files and the world begun again, as
// a new run. The call says a refusal, and the refusal sets `refused` (main.c)
void game_restarted(GameCompositor *game);
// The size of the window of `game` for the scale and the fit of its view, into `width` and `height`. It is the frame,
// no larger than the largest monitor. Before the window has a size it is 0 by 0, as the window then opens as a window
// box (main.c)
void game_window(const GameCompositor *game, unsigned int *width, unsigned int *height);
// The view of `game`, its compositor, the drawn set of its play and its texts made again. They take the whole scale
// `scale` and the size of the window. The world goes on. The call says a refusal, and the refusal sets `refused`
// (main.c)
void game_rescaled(GameCompositor *game, unsigned int scale);

#endif
