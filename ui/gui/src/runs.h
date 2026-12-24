// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runs.h: the Runs tool's side pane table, the tree's query runs as the runs listing lists them (runs/qry.h). It has a
// row for each folder of runs. Under it is a row for each run. A run shows `live` in signal or `panicked` in the
// error's color while its writer runs, and its bytes where none does.
//
// Under an open run is its detail. That is each panic's head, and the lines of its text behind a bar in the error's
// color. Also each conference's question, and its accounts behind a quiet bar, with the overseer's verdict in signal.
// Then the count of its records, and the latest of them, each with its sequence, name and bytes. Under the folder's
// runs are its lessons. A press on a run's row opens or closes it, and a tree with no run shows one row that says so
// (runs.c)
#ifndef GUI_WINDOW_RUNS_H
#define GUI_WINDOW_RUNS_H
#include "pane.h"

// the sizes in unscaled pixels: the detail's indent past a row's left padding, and a panic's or a conference's bar with
// the padding after it. Also the gap between a row's texts, and the small and the plain text sizes
#define GUI_RUNS_DETAIL_PAD 24
#define GUI_RUNS_BAR 2
#define GUI_RUNS_BAR_PAD 8
#define GUI_RUNS_GAP 8
#define GUI_RUNS_SMALL_SIZE 11u
#define GUI_RUNS_TEXT_SIZE 12u

// the Runs tool's pane table
const GuiPaneTable *gui_runs_pane_table(void);

#endif
