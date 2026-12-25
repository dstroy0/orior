// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_started.h: the calls of r2d.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in r2d.c.
#ifndef UI_R2D_R2D_STARTED_H
#define UI_R2D_R2D_STARTED_H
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
#include "../../includes/window/reader_bar.h"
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
#include "sheets/sheets.h"
#include "skeleton/skeleton_editor.h"
#include "view/gameview.h"
#include "view/gameview_play.h"
#include "view/projectview.h"
#include "view/skeletonview.h"
#include "view/viewpanels.h"

// The message `id` said with the end of a line
void r2d_message_said(const char *id);

// 1 where a menu of the bar or a popup menu has a row whose command is `text`, and else 0. A setting of Preferences is
// no command
int r2d_command_named(const R2dReadCfg *args);

// 1 where the path `path` ends in `end`, after a name of its own
int r2d_path_ends(const char *path, const char *end);

// R2d started on the file `relative` of the tree `root`, beside this r2d, and let go. 1, or 0 where it does not
// start
int r2d_import_started(const char *root, const char *relative);

// Tab, the program beside this r2d, started on the tree `root` with the command `command` of its File menu on the path
// `path`, and let go. 1, or 0 where it does not start
int r2d_tab_started(const char *root, const char *command, const char *path);

#endif
