// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview.h: a .game as its editor over the text, the work host's view of the CLI's game editor
// (game_editor/game_editor.h).
//
// The room fills the view on the well's ground. The frame of the room stands in its middle, at the largest whole
// scale that fits inside the pad. A text that the read refuses shows its refusal at the top left in place of the
// frame, in the signal color. Each key passes on, and thus undo and redo go to tab (gameview.c)
#ifndef GUI_WINDOW_GAMEVIEW_H
#define GUI_WINDOW_GAMEVIEW_H
#include "../../../includes/window/work.h"

// the pad round the frame and the text size of the refusal, in unscaled pixels
#define GUI_GAMEVIEW_PAD 8
#define GUI_GAMEVIEW_TEXT_SIZE 12u

// the table of the game view
extern const WorkTable gui_gameview_table;

#endif
