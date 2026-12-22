// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_profile.h: the 2D profiler of the game editor, inside the editor alone (game_editor.h). While it is open, the
// world of the runner steps on its clock with no input and no sound. Each frame gives the times of its steps and its
// counts (Reddo2dProfile of runner.h). The profiler keeps the last R2D_GAME_EDITOR_SAMPLES frames (game_profile.c)
#ifndef R2D_GAME_PROFILE_H
#define R2D_GAME_PROFILE_H
#include "../../../includes/reddo/reddo2d/runner.h"
#include "game_editor.h"

typedef struct GameProfileCfg GameProfileCfg;

// The answers of a step. The world stays still where the profiler is not open or no step is due. Else the world moved,
// or it ended
#define GAME_PROFILE_STILL 0
#define GAME_PROFILE_MOVED 1
#define GAME_PROFILE_ENDED 2

// the profiler opened, or closed where it is open. No frame stays, and no row stays selected
void game_profile_turned(const GameProfileCfg *args);
// 1 where the profiler is open, else 0
int game_profile_open(const GameProfileCfg *args);
// no frame and no selected row. The profiler stays open or closed
void game_profile_cleared(const GameProfileCfg *args);
// The steps that the clock of `runner` owes, with a profile that begins at 0. The answer is one of GAME_PROFILE_STILL,
// GAME_PROFILE_MOVED and GAME_PROFILE_ENDED
int game_profile_stepped(const GameProfileCfg *args);
// the profile of the frame that `runner` drew kept as the last frame, where a step began one
void game_profile_kept(const GameProfileCfg *args);
// The row `index` into `row_out`: a time of the last frame and the greatest of the frames kept, or a count and its
// greatest. 1, or 0 past the rows
int game_profile_row(const GameProfileCfg *args);
// The row `index` selected, or no row where it is the selected row. 1 where the selection changed
int game_profile_pressed(const GameProfileCfg *args);
// The rows, the selected row, the count of the frames and the greatest value of the chart into `shown_out`, in place of
// those of the inspector. The chart is that of the selected row, else of the time of the frame. While the profiler is
// not open, only the marks of a closed view go in
void game_profile_shown(const GameProfileCfg *args);

struct GameProfileCfg
{
    Reddo2dRunner *runner;
    unsigned int index;
    R2dGameEditorRow *row_out;
    R2dGameEditorShown *shown_out;
};

#endif
