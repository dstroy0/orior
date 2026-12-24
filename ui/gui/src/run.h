// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// run.h: the Run tool's pane table, in the panel at the work's foot. Its rows are those that the CLI's job runs list
// (runs/job_runs.h). A group shows with its arrow and its count, and a job with a dot while a run of it goes. Under the
// chosen job go its file and about. Each param shows as a field, its key in signal where the job requires it, and its
// default quieter. The choices of the focused param go each with its box.
//
// A run is a row in its state's color. The lines of the displayed run go in the code face in their stream's color and
// their spans' colors, its end last. Over the rows is the pane's head: the filter's field, Start and Stop. Stop shows
// quieter while no displayed run goes. The refusal of the last start goes under them (gui_run.c)
#ifndef GUI_WINDOW_RUN_H
#define GUI_WINDOW_RUN_H
#include "pane.h"

// the head's actions: the filter's field, which takes the keys, Start and Stop
#define GUI_RUN_FIELD 1u
#define GUI_RUN_START 2u
#define GUI_RUN_STOP 3u

// the sizes in unscaled pixels: the refusal's row and its text size, a line's text size, and the gap between a row's
// two texts. Also the live dot's side, and a choice's box side and its corners' radius
#define GUI_RUN_REFUSAL 20
#define GUI_RUN_REFUSAL_SIZE 12u
#define GUI_RUN_LINE_SIZE 12u
#define GUI_RUN_GAP 8
#define GUI_RUN_DOT 6
#define GUI_RUN_BOX 11
#define GUI_RUN_BOX_RADIUS 2

// the pane `pane` of the table in `frame` scrolled to the top the CLI answers as its rows grew, read with the rows the
// pane is tall
void gui_run_follow(const GuiPaneCfg *args);

typedef struct
{
    void (*follow)(const GuiPaneCfg *args);
} GuiRunPaneNs;
EMBED_TABLE_LAYOUT(GuiRunPaneNs, follow);
EMBED_TABLE_STORAGE GuiRunPaneNs gui_run_pane EMBED_UNUSED = {
    .follow = gui_run_follow,
};

// the Run tool's pane table
const GuiPaneTable *gui_run_pane_table(void);

#endif
