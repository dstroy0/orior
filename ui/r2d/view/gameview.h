// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview.h: a .game as its editor over the text, the view of the game editor of r2d in the work host of r2d
// (game/game_editor.h).
//
// The middle has the tabs Scene and Game, as the Unity editor has. The Scene shows the room with its handles. The Game
// shows the frame alone, as the player sees it, and Play puts it on show (gameview_play.h).
//
// The Hierarchy stands at the left, and a press on one of its rows selects it (gameview_tree.c). The inspector stands
// at the right inside the pad. The Scene between them shows the room through a camera that the pointer and the keys
// move (gameview_camera.h). An outline shows the room, and another shows the view of the game. A text that the read
// refuses shows its refusal at the top left in place of the frame, in the signal color.
//
// The inspector shows a section for each statement of the selection, with a head that closes and opens it
// (gameview_inspector.c). A section has a row for each key, its key at the left and its value at the right. A press on
// a row opens its value as a field. The field takes the typed text, and Enter writes it into the text of the view.
// Each other key passes on while no field is open. Thus undo and redo go to the keys of r2d (gameview.c).
//
// While the light batches are open, the inspector shows them in place of the keys. A press on the row of a lamp shows
// the tiles that it reaches and its caster edges over the frame (gameview_batch.c).
//
// While the 2D profiler is open, the inspector shows its times and its counts in place of the keys.
// A chart of the last frames stands at the foot of the frame. A press on a row puts it into the chart
// (gameview_profile.c)
#ifndef R2D_GAMEVIEW_H
#define R2D_GAMEVIEW_H
#include "../../../includes/window/work.h"
#include "../game/game_editor.h"
#include "viewpanels.h"

// the pad round the frame, the text size, and the width of the inspector, in unscaled pixels
#define R2D_GAMEVIEW_PAD 8
#define R2D_GAMEVIEW_TEXT_SIZE 12u

// the panels of the game view beside the Scene, with the Project and the Console at the foot (consoleview.h)
#define R2D_GAMEVIEW_PANELS                                                                                            \
    (R2D_PANEL_BIT(R2D_PANEL_HIERARCHY) | R2D_PANEL_BIT(R2D_PANEL_INSPECTOR) | R2D_FOOT_BIT(R2D_FOOT_PROJECT) |        \
     R2D_FOOT_BIT(R2D_FOOT_CONSOLE) | R2D_MIDDLE_BIT(R2D_MIDDLE_GAME))

// what a hit answers on a tab of the middle, with its place added. It is before the numbers of the foot
#define R2D_GAMEVIEW_TABS 0x7D000000u
// what a hit answers on the ground of the view while the game has the keys. A press there takes them back
#define R2D_GAMEVIEW_GROUND 0x7D000100u

// the panels of the view in the rectangle of the work. Play Maximized leaves the middle alone (gameview_play.h)
R2dViewPanels gameview_panels(const WorkCfg *args);

// The frame of the middle laid, with the editor into `shown`. The answer is the place of the frame, and an empty place
// where no frame shows. The Scene covers the whole body of the middle. The Game stands in the middle of the room under
// its bar, as the bar scales and moves it
Rect gameview_laid(const WorkCfg *args, R2dGameEditorShown *shown);

// the table of the game view
const WorkTable *r2d_gameview_work_table(void);

#endif
