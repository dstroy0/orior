// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_press.h: the lines of a text as they were at the press of a drag. Each move of the drag changes them again
// from the press, and the view has the lines of the move before. Only the thread of the window calls here
// (skeleton_press.c)
#ifndef R2D_SKELETON_PRESS_H
#define R2D_SKELETON_PRESS_H
#include "skeleton_run.h"

// The lines of a new press, with none yet. Then the lines given back
void skeleton_press_begun(void);
void skeleton_press_ended(void);
// The lines of the press for an edit, as skeleton_text_lines gives those of a view. The first edit that asks for a line
// takes it from the view, and the press keeps it. 1, or 0 where the lines do not read
int skeleton_press_lines(const Reddo2dSkeletonLinesCfg *args);
// The run `run` of a move, whose pieces count the lines of the press, made a run for the view. Lines that a move before
// it changed, and that this one does not, go back to those of the press. 1, or 0 where the pool has no room
int skeleton_press_turned(R2dSkeletonRun *run);
// the view has the run of the last call now
void skeleton_press_followed(void);

#endif
