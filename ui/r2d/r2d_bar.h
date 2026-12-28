// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_bar.h: the calls of r2d.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in r2d.c.
#ifndef UI_R2D_R2D_BAR_H
#define UI_R2D_R2D_BAR_H
#include "base/pool/pool.h"
#include "base/system_calls/command_line_base.h"
#include "base/system_calls/query_calls.h"
#include "base/system_calls/system_calls.h"
#include "graphics/raster/raster.h"
#include "program/command_line/commands.h"
#include "program/machine/reach.h"
#include "program/machine/report.h"
#include "text/messages/messages.h"
#include "text/text.h"
#include "window/block.h"
#include "window/chrome.h"
#include "window/controls.h"
#include "window/faces.h"
#include "window/frame.h"
#include "window/glyphs.h"
#include "window/hits.h"
#include "window/icons.h"
#include "window/input_event.h"
#include "window/lights.h"
#include "window/menubar.h"
#include "window/pages.h"
#include "window/palette.h"
#include "window/pointer.h"
#include "window/preferences_view.h"
#include "window/statusbar.h"
#include "window/system.h"
#include "window/tip.h"
#include "window/window_ground.h"
#include "window/work.h"
#include "console.h"
#include "game/game_editor.h"
#include "r2d.h"
#include "r2d_pace.h"
#include "r2d_settings.h"
#include "r2d_started.h"
#include "r2d_text.h"
#include "sheets/sheets.h"
#include "skeleton/skeleton_editor.h"
#include "view/gameview.h"
#include "view/gameview_play.h"
#include "view/projectview.h"
#include "view/skeletonview.h"
#include "view/viewpanels.h"

// a button of the toolbar, the gap after it and its icon, in the pixels of the page
#define R2D_TOOLBAR_BUTTON 26
#define R2D_TOOLBAR_GAP 4
#define R2D_TOOLBAR_ICON 16

// the buttons, from the left
#define TOOLBAR_PLAY 0u

#define TOOLBAR_PAUSE 1u

#define TOOLBAR_STEP 2u

#define TOOLBAR_BUTTONS 3u

// a button: its command, the message of its label, and its icon
typedef struct
{
    const char *command;
    const char *label;
    const char *icon;
} ToolbarButton;

// the button of the toolbar at `at`, TOOLBAR_PLAY to TOOLBAR_STEP
const ToolbarButton *r2d_toolbar_entry(unsigned int at);

// the panel of the command `name` put on show. 1, or 0 where `name` is no such command
int r2d_chrome_panel_run(const char *name);

// the pane whose command is `text`, R2D_SKELETON_PANES where no pane has it
unsigned int r2d_panes_place(const char *text);

// What the place x, y is on, one of CLI_HIT_*. The level of the menu goes into `level`, and the place of the title or
// of the row into `index`
unsigned int r2d_menus_hit(const R2d *r2d, const Input *input, unsigned int *level, unsigned int *index);

// the count of the titles that the bar shows given to the menus, after the titles took their places
void r2d_menus_laid(const R2dReadCfg *args);

// The rectangles of the titles and of the open menus into `rects_out`, sized for R2D_HIT_CLIENTS. The caption gives
// way to them. The answer is their count
unsigned int r2d_menus_clients(const R2dReadCfg *args);

// 1 where the place of `input` is on a title or on an open menu, and else 0
int r2d_menus_holds(const R2dReadCfg *args);

// the place of the button whose command is `command`, TOOLBAR_BUTTONS where none has it
unsigned int r2d_toolbar_place(const char *command);

// the rectangle of the button `at`. The three stand side by side at the middle of the window
Rect r2d_toolbar_button(const WindowFrame *frame, unsigned int at);

// 1 where the button `at` is on: the play, or the pause
int r2d_toolbar_lit(const R2d *r2d, unsigned int at);

// 1 where the command `text` is of no use now, and else 0. Step needs a game that plays, or the animate mode of a
// skeleton. Pause needs the play of a skeleton. No command of the other type of file is of use
int r2d_toolbar_off(const R2dReadCfg *args);

// the button at the place of `input`, TOOLBAR_BUTTONS where none is
unsigned int r2d_toolbar_hit(const R2d *r2d, const Input *input);

// 1 where the place of `input` is on a button of the toolbar, and else 0
int r2d_toolbar_holds(const R2dReadCfg *args);

// The label of the button at the place of `input`, with its rectangle in `rects_out` and its command in `command_out`.
// EMBED_NULL where no button is there
const char *r2d_toolbar_tip(const R2dReadCfg *args);

// The tools of the strip: those of the game editor where the file of `r2d` is a .game, and else those of the skeleton
// editor
const R2dToolSet *r2d_tool_set(const R2dReadCfg *args);

// the place among the tools of `r2d` of the tool whose command is `text`, their count where no tool has it
unsigned int r2d_tool_of(const R2dReadCfg *args);

// the tool `at` of the strip of a skeleton used. The editor works on the view that it shows
void r2d_tools_skeleton_used(unsigned int at);

// The tip of a place in the window. This is its label, its keys and the rectangle that it stands by. `beside` is 1
// where the tip stands beside a tool of the strip. The label is EMBED_NULL where the place has no tip
typedef struct
{
    const char *label;
    const char *keys;
    Rect anchor;
    int beside;
} R2dTipPlace;

// the tip of the place x, y of the window of `r2d`
R2dTipPlace r2d_tip_place(const R2d *r2d, int x, int y);

// The tools of the strip that show as on. These are the tool of the mode, the tool of the view at the foot and the
// tool at the right. Each is SIDE_MENU_NONE where none is on. Then one bit for each floating window that is open
typedef struct
{
    int displayed;
    int foot;
    int right;
    unsigned int window_lit;
} R2dToolsLit;

// the tools of the strip of `r2d` that show as on, from what the editor shows
R2dToolsLit r2d_tools_lit_of(const R2d *r2d);

// the place of a window whose side is `size`, in the middle of the side `over` that starts at `from`
int r2d_middle_of(int from, unsigned int over, unsigned int size);

#endif
