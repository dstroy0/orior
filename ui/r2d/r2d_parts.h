// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_parts.h: the calls that the files of the program r2d make to each other. The state machine is in r2d.c. Its
// menus, its toolbar, its Preferences, its import and its baker each have a file. Each call gets the state of the
// program from its caller
#ifndef R2D_PARTS_H
#define R2D_PARTS_H
#include "../../includes/base/job_ring/job_ring.h"
#include "../../includes/base/job_ring/job_workers.h"
#include "../../includes/base/pool/pool.h"
#include "../../includes/base/system_calls/query_calls.h"
#include "../../includes/base/system_calls/system_calls.h"
#include "../../includes/base/ticket_order/ticket_order.h"
#include "../../includes/graphics/raster/raster.h"
#include "../../includes/program/command_line/command_line_base.h"
#include "../../includes/program/command_line/commands.h"
#include "../../includes/program/machine/reach.h"
#include "../../includes/program/machine/report.h"
#include "../../includes/text/messages/messages.h"
#include "../../includes/text/text.h"
#include "../../includes/window/bar_mark.h"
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
#include "../../includes/window/path_icon.h"
#include "../../includes/window/pointer.h"
#include "../../includes/window/preferences_view.h"
#include "../../includes/window/statusbar.h"
#include "../../includes/window/system.h"
#include "../../includes/window/tip.h"
#include "../../includes/window/window_ground.h"
#include "../../includes/window/window_hands.h"
#include "../../includes/window/work.h"
#include "console.h"
#include "game/game_editor.h"
#include "r2d.h"
#include "r2d_bar.h"
#include "r2d_drive.h"
#include "r2d_pace.h"
#include "r2d_project.h"
#include "r2d_settings.h"
#include "r2d_started.h"
#include "r2d_text.h"
#include "sheets/sheets.h"
#include "skeleton/skeleton_editor.h"
#include "skeleton/skeleton_ground.h"
#include "skeleton/skeleton_size.h"
#include "view/gameview.h"
#include "view/gameview_play.h"
#include "view/projectview.h"
#include "view/skeletonview.h"
#include "view/viewpanels.h"

// the places of each ring of r2d, as a shift
#define R2D_JOBS_SHIFT 2u

// the one state of the program, for a job on a worker, which has no caller that gives it (r2d.c)
R2d *r2d_state(void);

// the end of a task of the Export pane, which wakes the window
void r2d_export_woken(void);
// The worker of the baker started: 1, or 0 where the system starts none. A bake is a job of its ring, and a job that
// wakes the window follows it. A new count or the end of r2d stops a bake before its next frame
int r2d_baker_begun(void);
// the end of the last bake waited for
void r2d_baker_ended(void);
// The call of the watch of the folder of the skeleton at a change, on the thread of the watch. The next frame asks the
// baker, which bakes where the art changed
void r2d_art_changed(void);
// The baker asked for the sheet where the serial of the text moved, or a file in the folder of the skeleton changed. A
// change of the settings `Missing images` and `Backface culling` asks for it too. A text and art as the last bake read
// them bake no more (servers_sheets_bake.c)
void r2d_sheet_baked(R2d *r2d);
// The pointer over the main window, or the one over Preferences while it shows there, sent to the surface. Tab sends
// its own in the same way (ui/gui/src/thread.c). A new shape or bake sends the picture,
// and a move sends the place alone. On the window thread alone
void r2d_pointer_sent(const R2dCfg *args);
// The rasters, the chrome and the frame at the client's `width` by `height`. The frame has the scale `scale` of the
// system times the zoom of Preferences. The first size makes the
// claim. 1, or 0 where the rasters have no room for the size, which then stays as it was
int r2d_chrome_sized(const R2dCfg *args);
// The command `text` of the menus run with its `words`, as the strip, a key or the door gives it. Undo and redo
// step the undo of the view, and save writes the view to its file. A tool's command sets the mode, the view at the foot
// or the play, or opens and closes Preview or Preferences. Import Spine Skeleton imports the files that its words name.
// 1 where r2d ran it, 0 with the reason said where it refused it, and REACH_NONE where r2d has no such command
int r2d_command_run(const R2dCfg *args);
// 1 where the reader cannot choose `item` in r2d. No menu has it, or it works on the other kind of file.
// Else the selection of the game gives it no use
int r2d_item_disabled(const CommandLineItem *item);
// each open menu closed
void r2d_menus_closed(const R2dCfg *args);
// The press `input` on a title or on a row of an open menu. A press on neither closes each open menu. 1 where the menus
// took the press
int r2d_menus_pressed(const R2dCfg *args);
// the menu that the view has at the place of `input`, opened at that place. Nothing where the view has none
void r2d_menus_popped(const R2dCfg *args);
// the move `input` over the menus, which marks the title or the row under the pointer
void r2d_menus_moved(const R2dCfg *args);
// The wheel `input` over an open menu, which scrolls its rows. A wheel off the menus closes them. 1 where the menus
// took it
int r2d_menus_wheeled(const R2dCfg *args);
// the key `text` where the menus take it: 1, and else 0
int r2d_menus_keyed(const R2dCfg *args);
// the end of a rest on a row, which opens the rows beside it
void r2d_menus_ticked(const R2dCfg *args);
// the press `input` on a button of the toolbar, which runs its command. 1 where a button took it
int r2d_toolbar_pressed(const R2dCfg *args);
// the button under the move `input` marked, and none for an EMBED_NULL input
void r2d_toolbar_moved(const R2dCfg *args);
// the command `text` run where it is one of the toolbar: 1, and else 0
int r2d_toolbar_run(const R2dCfg *args);
// the buttons of the toolbar drawn, after a read of the state `shown` of the skeleton editor
void r2d_toolbar_drawn(const R2dCfg *args);
// The tool `at` of the strip used. For a skeleton, a mode set, a view put at the foot, or the play started or stopped.
// Preview and Preferences each open or close their window. For a game, the light batches or the 2D profiler opened
// or closed
void r2d_tool_used(const R2dCfg *args);
// The tools of the strip lit by the state of the editor. The tool of the mode is lit, and in animate mode the tool of
// the view at the foot. The play is lit while it plays. Preview, Preferences, the light batches and the 2D profiler
// are each lit while they are open
void r2d_tools_lit(const R2dCfg *args);
// The command `text` of the Help menu. 1 where it ran, 0 with the reason said, and REACH_NONE where `text` is no
// command of that menu
int r2d_help_run(const R2dCfg *args);
// The picker of the system opened for `type`, PICK_*, on a worker. The path that the person chooses goes to the command
// `command`. 1, or 0 with the reason shown where a picker is open or none starts (r2d_import.c)
int r2d_pick_asked(R2d *r2d, const char *command, unsigned int type);
// A package of the text of a view. The whole path of the skeleton and that of the ZIP file come in. The answer comes
// out, a REDDO2D_*, with the path of the file that gives it, and the count of the files in the package. REDDO2D_RANGE
// is that of a path from the root of a drive
typedef struct
{
    const char *skeleton;
    const char *path;
    unsigned int answer;
    char file[REDDO2D_ART_PATH];
    unsigned int count;
} R2dPackage;
// the text of a skeleton written with its images and its sounds into a ZIP file, whose context is a R2dPackage
// (r2d_package.c)
void r2d_package_made(const EachTextLengthCfg *args);
// The command `text` of New Project, Open Project, Save As or Package Project, with the path of its file as its word.
// With no word, a person gets the picker of the system. 1 where it ran, 0 with the reason said, and REACH_NONE where
// `text` is another command (r2d_files.c)
int r2d_files_run(const R2dCfg *args);
// The hotkeys of the skeleton view as commands (r2d_hotkeys.c). The first is 0 where the skeleton view takes `command`,
// and 1 where a game does not take it. It is REACH_NONE where the command is no hotkey here. The second runs the
// command `text`: 1 where the view took it, 0 where it did not, and REACH_NONE for another command.
//
// The third gives the view the hotkey whose keys are `text`. It is 1 where the press ends there, and 0 where the key
// goes on
int r2d_hotkey_barred(const R2d *r2d, const char *command);
int r2d_hotkey_run(const R2dCfg *args);
int r2d_hotkey_keyed(const R2dCfg *args);
// The project at `path` put first in the recent projects of orior's folder, ten at most (r2d_recent.c)
void r2d_recent_put(const char *path);
// The rows `name` of an open menu built: a row for each recent project that is there. A press on a row opens its
// project
void r2d_recent_filled(const char *name);
// The end of the system's picker, which runs its command on the file that the person chose. For the two imports, the
// path of the file goes from the top of the tree, and a file outside the tree is a refusal
void r2d_import_ticked(const R2dCfg *args);
// The command `text` of Import Spine Skeleton or Import PSD, with the paths of its files from the top of the tree as
// its words. The files import as r2d_import_files and r2d_import_psds give it. Where a person chose the command with no
// word, the picker of the system opens. 1 where each file went, 0 with each reason shown, and REACH_NONE where `text`
// is another command
int r2d_import_run(const R2dCfg *args);
// the size of each panel that a drag changed, saved in orior's folder
void r2d_preferences_panels_saved(void);
// the mode of Play, Mute Audio and Unity Shortcuts saved in orior's folder, each where it changed
void r2d_preferences_play_saved(void);
// Preferences begun over the glyphs, the colors and the chrome of r2d. 1, or 0 where its lattice has no place
int r2d_preferences_begun(const R2dCfg *args);
// the settings of orior's folder read, and r2d drawn with them
void r2d_preferences_read(const R2dCfg *args);
// Preferences opens where it is not open, and closes where it is open. The next frame opens or closes its window
void r2d_preferences_toggled(const R2dCfg *args);
// The window of Preferences opened or closed as the last command left it. Where it owes a frame, the frame drawn and
// shown. The frame of the main window calls it
void r2d_preferences_framed(const R2dCfg *args);
// the window of Preferences closed, and its lattice and rasters let go
void r2d_preferences_ended(const R2dCfg *args);
// The question of Spine about unsaved changes, before the window closes. Its first button closes the window, its second
// one saves the file first, and its third one leaves the window open. 1 where the question shows, or 0 where the file
// has no change to save (r2d_unsaved.c)
int r2d_unsaved_asked(const R2dCfg *args);
// 1 while the question shows, and the main window then takes no press, key or wheel
int r2d_unsaved_displayed(void);
// the key `text` given to the question
void r2d_unsaved_keyed(const R2dCfg *args);
// the pointer over the window of the question with that window, or EMBED_NULL where the pointer is not there
Pointer *r2d_unsaved_pointed(System **system_out);
// The window of the question opened, drawn or closed, as the last event left it. The frame of the main window calls it.
// 1 where the answer closes the main window
int r2d_unsaved_framed(const R2dCfg *args);
// the window of the question closed, and its raster let go
void r2d_unsaved_ended(const R2dCfg *args);
// the worker of the pacer started: 1, or 0 where the system starts none
int r2d_pacer_begun(void);
// the last wait of the pacer ended
void r2d_pacer_ended(void);
// the pacer given its next wait, where the word of the next wake changed or the last wait ended
void r2d_pace_told(const R2dCfg *args);
// a job of a ring of r2d run. The worker stays for the next one
int r2d_job_ran(void *job);

// The file outside the tree at the whole path `text`, opened in the window of tab, which puts it beside its tree. Tab
// starts where no window of it is open on the tree. 1, or 0 with the reason shown
int r2d_mount_opened(const R2dCfg *args);

#endif
