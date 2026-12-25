// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_bar.h: the calls of r2d.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in r2d.c.
#ifndef UI_R2D_R2D_BAR_H
#define UI_R2D_R2D_BAR_H
#include "../../includes/command_line/command_line_base.h"
#include "../../includes/command_line/commands.h"
#include "../../includes/editor/document.h"
#include "../../includes/editor/view.h"
#include "../../includes/machine/reach.h"
#include "../../includes/machine/report.h"
#include "../../includes/messages/messages.h"
#include "../../includes/pool/pool.h"
#include "../../includes/raster/raster.h"
#include "../../includes/reddo/reddo2d/reddo_icon.h"
#include "../../includes/servers/servers_internal.h"
#include "../../includes/system_calls/query_calls.h"
#include "../../includes/system_calls/system_calls.h"
#include "../../includes/text/text.h"
#include "../../includes/window/block.h"
#include "../../includes/window/chrome.h"
#include "../../includes/window/controls.h"
#include "../../includes/window/faces.h"
#include "../../includes/window/frame.h"
#include "../../includes/window/glyphs.h"
#include "../../includes/window/hits.h"
#include "../../includes/window/icons.h"
#include "../../includes/window/input_event.h"
#include "../../includes/window/lights.h"
#include "../../includes/window/menubar.h"
#include "../../includes/window/pages.h"
#include "../../includes/window/palette.h"
#include "../../includes/window/pointer.h"
#include "../../includes/window/statusbar.h"
#include "../../includes/window/system.h"
#include "../../includes/window/tip.h"
#include "../../includes/window/window_ground.h"
#include "../../includes/window/work.h"
#include "../cli/src/editor/files.h"
#include "../gui/src/preferences_view.h"
#include "console.h"
#include "game/game_editor.h"
#include "r2d.h"
#include "r2d_pace.h"
#include "r2d_settings.h"
#include "r2d_started.h"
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
// NULL where no button is there
const char *r2d_toolbar_tip(const R2dReadCfg *args);

// The tools of the strip: those of the game editor where the file of `r2d` is a .game, and else those of the skeleton
// editor
const R2dToolSet *r2d_tool_set(const R2dReadCfg *args);

// the place among the tools of `r2d` of the tool whose command is `text`, their count where no tool has it
unsigned int r2d_tool_of(const R2dReadCfg *args);

// the tool `at` of the strip of a skeleton used. The editor works on the view that it shows
void r2d_tools_skeleton_used(unsigned int at);

// The tip of a place in the window. This is its label, its keys and the rectangle that it stands by. `beside` is 1
// where the tip stands beside a tool of the strip. The label is NULL where the place has no tip
typedef struct
{
    const char *label;
    const char *keys;
    Rect anchor;
    int beside;
} R2dTipPlace;

// the tip of the place x, y of the window of `r2d` at the time `now_ms`
R2dTipPlace r2d_tip_place(const R2d *r2d, int x, int y, unsigned long long now_ms);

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
