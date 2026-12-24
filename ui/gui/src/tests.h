// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tests.h: the Tests tool's side pane table, the tree's tests as the tests pane lists them (tests/testing.h). Under the
// pane's head is a bar of actions: Run All, Run Failed, Coverage and Stop, with the Parallel choice at its right. Under
// the bar is the run's summary while one goes or after one ended. Then a row for each file, with the worst of its
// tests' outcomes as its mark. Also its icon, its name and folder, and the counts of its outcomes.
//
// Under an open file is a row for each test, with its outcome's mark, its label and its time. Under a failed test is
// its message's first line. After the files is the coverage of the last run that recorded it: a head, and a row for
// each file with its share.
//
// A pressed file's row closes or opens its tests. A test's row opens the file where the test failed or where it starts.
// A coverage row opens the file at its first missed line (tests.c)
#ifndef GUI_WINDOW_TESTS_H
#define GUI_WINDOW_TESTS_H
#include "pane.h"

// the sizes in unscaled pixels: the bar's height, an action's padding across and its text size, and the gap between
// actions. Also the Parallel box's side, the summary row's height, the mark's side and the gap after it. Then the
// file's icon box, and the folder's and a count's text sizes. Last, a message's padding at the left and its size, and
// the coverage bar's width, height and corner radius
#define GUI_TESTS_BAR 30
#define GUI_TESTS_ACTION_PAD 8
#define GUI_TESTS_ACTION_SIZE 12u
#define GUI_TESTS_ACTION_GAP 5
#define GUI_TESTS_BOX 12
#define GUI_TESTS_SAID 22
#define GUI_TESTS_MARK 8
#define GUI_TESTS_GAP 8
#define GUI_TESTS_ICON 16
#define GUI_TESTS_WHERE_SIZE 11u
#define GUI_TESTS_COUNT_SIZE 11u
#define GUI_TESTS_MESSAGE_PAD 42
#define GUI_TESTS_MESSAGE_SIZE 11u
#define GUI_TESTS_COVER_WIDTH 56
#define GUI_TESTS_COVER_HEIGHT 5
#define GUI_TESTS_COVER_RADIUS 3

// the Tests tool's pane table
const GuiPaneTable *gui_tests_pane_table(void);

#endif
