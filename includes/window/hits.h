// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// hits.h: the codes of what a pixel of a window is on, for the bars of the library. A program adds codes of its own
// from WINDOW_HIT_PROGRAM
#ifndef WINDOW_HITS_H
#define WINDOW_HITS_H

// on nothing of a bar, on a title of the menu bar, or on a row of a menu
#define WINDOW_HIT_NONE 0u
#define WINDOW_HIT_MENU_TITLE 1u
#define WINDOW_HIT_MENU_ROW 2u
// on the status bar: the notice it shows, the Silence beside it, and Do Not Disturb
#define WINDOW_HIT_STATUS_NOTICE 3u
#define WINDOW_HIT_STATUS_SILENCE 4u
#define WINDOW_HIT_STATUS_FOCUS 5u
// the first code of a program
#define WINDOW_HIT_PROGRAM 16u

#endif
