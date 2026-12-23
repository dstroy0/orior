// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d.h: r2d, the skeleton editor and the game editor of reddo2d, a program with a window of its own. Tab starts it on
// the file of a tab. For a skeleton, the window holds the viewport, the tree, the Dopesheet and the Graph. For a game,
// it holds the room and the inspector. It holds no control of the IDE.
//
// The window has the chrome of tab: the lattice, the glass and the outline of the work. It also has the bar with its
// title, the controls and the eye, and the claim. The strip down the left holds the tools of r2d, and the status bar
// shows the state of the editor.
//
// R2d opens a view of the file and runs the skeleton editor on that view. R2d keeps the text of the view, its undo,
// and its save. Where the text of the view changes, r2d bakes its sheet again, and the editor reads that sheet.
//
// R2d has its own catalog of commands (commands.json). Its door takes the commands of that catalog from the command
// line and from the sessions. The door of tab takes the commands of tab in the same way (reach.h).
//
// Four threads run. The window thread takes the inputs and the commands of the door, steps the editor, and draws. The
// grounds' thread paints the lattice. The baker bakes the sheet of a skeleton, and wakes the window. The pacer wakes
// the window at the next deadline of the chrome and the editor (main.c, r2d_frame.c, r2d_chrome.c)
#ifndef R2D_H
#define R2D_H
#include "../../includes/command_line/command_line_base.h"
#include "../../includes/command_line/commands.h"
#include "../../includes/editor/document.h"
#include "../../includes/editor/view.h"
#include "../../includes/machine/reach.h"
#include "../../includes/messages/messages.h"
#include "../../includes/pool/pool.h"
#include "../../includes/raster/raster.h"
#include "../../includes/system_calls/query_calls.h"
#include "../../includes/system_calls/system_calls.h"
#include "../../includes/text/text.h"
#include "../../includes/window/block.h"
#include "../../includes/window/frame.h"
#include "../../includes/window/glyphs.h"
#include "../../includes/window/icons.h"
#include "../../includes/window/input_event.h"
#include "../../includes/window/palette.h"
#include "../../includes/window/pointer.h"
#include "../../includes/window/system.h"
#include "../../includes/window/tip.h"
#include "../../includes/window/work.h"
#include "../gui/src/chrome.h"
#include "../gui/src/menubar.h"
#include "../gui/src/preferences_view.h"
#include "../gui/src/window_ground.h"
#include "game/game_editor.h"
#include "sheets/sheets.h"
#include "skeleton/skeleton_editor.h"
#include "view/gameview.h"
#include "view/skeletonview.h"

// the settings that tab gives r2d at its start: the top of the tree, and the width of the window of tab
#define R2D_SETTING_ROOT "ORIOR_ROOT"
#define R2D_SETTING_WIDTH "ORIOR_R2D_WIDTH"

// the command of that menu that opens and closes Preferences
#define R2D_COMMAND_PREFERENCES "r2d-preferences"
#define R2D_COMMAND_CONSOLE "r2d-console"
#define R2D_COMMAND_PROJECT "r2d-project"
// the commands that put the Scene and the Game on show
#define R2D_COMMAND_SCENE "r2d-scene"
#define R2D_COMMAND_GAME "r2d-game"

// The word of the pacer: 0 while nothing is due, and else the milliseconds until the next deadline plus 1. The
// greatest value ends the pacer as r2d ends
#define R2D_PACER_STILL 0u
#define R2D_PACER_ENDED ((embed_atomic_word_value) ~(embed_atomic_word_value)0u)
// The word of the baker: the count of the bakes that the window asked for, 0 before the first. The greatest value ends
// the baker as r2d ends
#define R2D_BAKER_ENDED ((embed_atomic_word_value) ~(embed_atomic_word_value)0u)

// The tools of the strip at their places. First come the two modes and the two views at the foot of animate mode.
// Then come the play, the floating Preview and the window of Preferences
#define R2D_TOOL_SETUP 0u
#define R2D_TOOL_ANIMATE 1u
#define R2D_TOOL_DOPESHEET 2u
#define R2D_TOOL_GRAPH 3u
#define R2D_TOOL_PLAY 4u
#define R2D_TOOL_PREVIEW 5u
#define R2D_TOOL_PREFERENCES 6u
#define R2D_TOOLS 7u

// The tools of the strip where the file is a .game, at their places. They are the light batches, the 2D profiler and
// the window of Preferences
#define R2D_GAME_TOOL_BATCHING 0u
#define R2D_GAME_TOOL_PROFILER 1u
#define R2D_GAME_TOOL_PREFERENCES 2u
#define R2D_GAME_TOOLS 3u

// the rectangles of the hit test that the caption gives way to: the titles, the open menus, the toolbar, and
// the eye in the bar
#define R2D_HIT_CLIENTS (MENUBAR_TITLES + MENUBAR_MENU_LEVELS + 2u)

// what holds the view: nothing, a press of the left button, or a press of the right button
#define R2D_HELD_NONE 0u
#define R2D_HELD_LEFT 1u
#define R2D_HELD_RIGHT 2u
#define R2D_HELD_MIDDLE 3u

// The state of r2d. First the file: the top of the tree, the path from that top, and the whole path. Then the view of
// the file, its key and its place among the views.
//
// Then the window: the largest monitor, the system window and its title. Then its rasters, the raster that it draws
// into, its frame, and the scale of the system there. Then the glyphs, the icons, the colors of r2d and the palette
// over them. Then the chrome, the menu bar, the tip of the tool that the pointer rests on, and whether the window owes
// a frame. Then Preferences and its system window, or NULL where Preferences does not show. Then whether the system
// opens or closes that window now.
//
// Then the pointer that r2d draws over its main window. Then the pointer last sent to the surface, with its shape, its
// count of bakes and its scale (pointer.h).
//
// Then the host of the skeleton view and what holds it, and what the editor showed at the last frame. Then
// the count of presses in a row, with the time and place of the last press. Then the serial of the text last baked, and
// the count of the bakes. Then the count of the changes
// in the folder of the skeleton, which its watch writes, and that count at the last bake.
//
// Last, whether the door opened, the pacer with its word, R2D_PACER_*, and the baker with its word, R2D_BAKER_ENDED
typedef struct
{
    char root[PATH_MAX_LEN];
    const char *relative;
    char path[PATH_MAX_LEN];
    char view_key[NAME_MAX_LEN];
    int view_place;
    // 1 where the file is a .game: the game editor and the game view take it, in place of the skeleton editor
    int game;
    // 1 from the frame that put the state of the Scene of the game back (r2d_scene.c)
    int scene_begun;
    unsigned int monitor_width;
    unsigned int monitor_height;
    // the width of the window of tab, which r2d opens at, 0 where tab gave none
    unsigned int tab_width;
    System *system;
    const char *title;
    Framebuffer framebuffer;
    Raster *raster;
    WindowFrame frame;
    int system_scale;
    Glyphs glyphs;
    Icons icons;
    PaletteOwn palette_own;
    const Palette *palette;
    GuiChrome chrome;
    GuiMenubar menubar;
    unsigned int toolbar_pointed;
    int paused_way;
    Tip tip;
    int owed;
    GuiPreferencesView preferences_view;
    System *preferences_system;
    int preferences_turning;
    Pointer pointer;
    const Pointer *pointer_sent;
    unsigned int pointer_shape_sent;
    unsigned int pointer_bakes_sent;
    int pointer_scale_sent;
    int pointer_shown_sent;
    Work work;
    unsigned int held;
    R2dSkeletonEditorShown shown;
    unsigned int clicks;
    int clicked_x;
    int clicked_y;
    unsigned long long double_click_deadline_ms;
    unsigned long long baked_serial;
    unsigned long long bakes;
    embed_atomic_word art_changed;
    embed_atomic_word_value art_baked;
    int door;
    embed_atomic_word paced;
    PlatformWorker pacer;
    embed_atomic_word baked;
    PlatformWorker baker;
} R2d;

// the one r2d of the program (main.c)
extern R2d g_r2d;

// the events of the window of r2d (r2d_frame.c)
extern const SystemEvents g_r2d_events;

// The r2d of a call and a text. Then the words of a command and their count, an input of the window, and the size and
// scale of the client. Then the place of a tool on the strip. Then the rectangles that a call gives. Last whether a
// person chose the command, which then asks for its words
typedef struct
{
    R2d *r2d;
    const char *text;
    const char *const *words;
    unsigned int count;
    const Input *input;
    unsigned int width;
    unsigned int height;
    int scale;
    unsigned int at;
    Rect *rects_out;
    int asking;
    const char **command_out;
} R2dCfg;

// the tools of a strip at their places, and their count
typedef struct
{
    const Tool *tools;
    unsigned int count;
} R2dToolSet;

// the words of the program and their count, as program_main takes them
typedef struct
{
    int count;
    char **words;
} R2dWordsCfg;

// The word `bake`: `r2d bake <skeleton|game> <folder>` writes the sheets into the folder. The answer is the exit of
// the program (r2d_bake.c)
int r2d_baked(const R2dWordsCfg *args);

// 1 where a menu of the bar or a popup menu has a row whose command is `text`, and else 0. A setting of Preferences is
// no command (r2d_menus.c)
int r2d_command_named(const R2dCfg *args);
// 1 where the reader cannot choose `item` in r2d. No menu has it, or it works on the other kind of file.
// Else the selection of the game gives it no use (r2d_menus.c)
int r2d_item_disabled(const CommandLineItem *item);
// the count of the titles that the bar shows given to the menus, after the titles took their places (r2d_menus.c)
void r2d_menus_laid(const R2dCfg *args);
// each open menu closed (r2d_menus.c)
void r2d_menus_closed(const R2dCfg *args);
// The rectangles of the titles and of the open menus into `rects_out`, sized for R2D_HIT_CLIENTS. The caption gives
// way to them. The answer is their count (r2d_menus.c)
unsigned int r2d_menus_clients(const R2dCfg *args);
// 1 where the place of `input` is on a title or on an open menu, and else 0 (r2d_menus.c)
int r2d_menus_holds(const R2dCfg *args);
// The press `input` on a title or on a row of an open menu. A press on neither closes each open menu. 1 where the menus
// took the press (r2d_menus.c)
int r2d_menus_pressed(const R2dCfg *args);
// the move `input` over the menus, which marks the title or the row under the pointer (r2d_menus.c)
void r2d_menus_moved(const R2dCfg *args);
// The wheel `input` over an open menu, which scrolls its rows. A wheel off the menus closes them. 1 where the menus
// took it (r2d_menus.c)
int r2d_menus_wheeled(const R2dCfg *args);
// the key `text` where the menus take it: 1, and else 0 (r2d_menus.c)
int r2d_menus_keyed(const R2dCfg *args);
// the menu that the view has at the place of `input`, opened at that place. Nothing where the view has none
// (r2d_menus.c)
void r2d_menus_popped(const R2dCfg *args);
// the end of a rest on a row, which opens the rows beside it (r2d_menus.c)
void r2d_menus_ticked(const R2dCfg *args);

// 1 where the command `text` is of no use now, and else 0. Step needs a game that plays, or the animate mode of a
// skeleton. Pause needs the play of a skeleton. No command of the other type of file is of use (r2d_toolbar.c)
int r2d_toolbar_off(const R2dCfg *args);
// 1 where the place of `input` is on a button of the toolbar, and else 0 (r2d_toolbar.c)
int r2d_toolbar_holds(const R2dCfg *args);
// the press `input` on a button of the toolbar, which runs its command. 1 where a button took it (r2d_toolbar.c)
int r2d_toolbar_pressed(const R2dCfg *args);
// the button under the move `input` marked, and none for a NULL input (r2d_toolbar.c)
void r2d_toolbar_moved(const R2dCfg *args);
// The label of the button at the place of `input`, with its rectangle in `rects_out` and its command in `command_out`.
// NULL where no button is there (r2d_toolbar.c)
const char *r2d_toolbar_tip(const R2dCfg *args);
// the command `text` run where it is one of the toolbar: 1, and else 0 (r2d_toolbar.c)
int r2d_toolbar_run(const R2dCfg *args);
// the buttons of the toolbar drawn, after a read of the state `shown` of the skeleton editor (r2d_toolbar.c)
void r2d_toolbar_drawn(const R2dCfg *args);

// the text `text` written to the standard error (main.c)
void r2d_said(const R2dCfg *args);
// The refusal `text` said after the path of the file, by the message r2d.refused, with the end of a line. The answer is
// 1, the exit of a refusal (main.c)
int r2d_refused(const R2dCfg *args);
// The command `text` of the menus run with its `words`, as the strip, a key or the door gives it. Undo and redo
// step the undo of the view, and save writes the view to its file. A tool's command sets the mode, the view at the foot
// or the play, or opens and closes Preview or Preferences. Import Spine Skeleton imports the files that its words name
// (r2d_import.c). 1 where r2d ran it, 0 with the reason said where it refused it, and REACH_NONE where r2d has no such
// command (r2d_chrome.c)
int r2d_command_run(const R2dCfg *args);
// The tools of the strip: those of the game editor where the file of `r2d` is a .game, and else those of the skeleton
// editor (r2d_tools.c)
const R2dToolSet *r2d_tool_set(const R2dCfg *args);
// the place among the tools of `r2d` of the tool whose command is `text`, their count where no tool has it
// (r2d_tools.c)
unsigned int r2d_tool_of(const R2dCfg *args);
// 1 where `text` is the command of a tool of the other kind of file alone, and else 0 (r2d_tools.c)
int r2d_tool_foreign(const R2dCfg *args);
// The tool `at` of the strip used. For a skeleton, a mode set, a view put at the foot, or the play started or stopped.
// Preview and Preferences each open or close their window. For a game, the light batches or the 2D profiler opened
// or closed (r2d_tools.c)
void r2d_tool_used(const R2dCfg *args);
// The tools of the strip lit by the state of the editor. The tool of the mode is lit, and in animate mode the tool of
// the view at the foot. The play is lit while it plays. Preview, Preferences, the light batches and the 2D profiler
// are each lit while they are open (r2d_tools.c)
void r2d_tools_lit(const R2dCfg *args);
// The command `text` of Import Spine Skeleton, with the paths of its files from the top of the tree as its words. The
// files import as r2d_import_files gives it. Where a person chose the command with no word, the picker of the system
// opens. 1 where each file went, 0 with each reason shown, and REACH_NONE where `text` is another command
// (r2d_import.c)
int r2d_import_run(const R2dCfg *args);
// The `count` files at `words`, each a JSON or a binary of Spine at its path from the top of the tree, imported in
// their order. Each imports into a skeleton beside it, and the atlases beside it cut into the folder of the art. A file
// that does not import does not stop the next one, and its atlases cut too.
//
// A file of the last import that a person changed stays, and the new one goes beside it. Then r2d starts on the first
// skeleton that went. 1 where each file went, or 0 with each reason shown (r2d_import_file.c)
int r2d_import_files(const R2dCfg *args);
// The file `text`, a path from the top of the tree, opened. A game or a skeleton opens in an r2d of its own, and
// another file opens in the window of tab. Tab starts where no window of it is open on the tree. 1, or 0 with the
// reason shown (r2d_import.c)
int r2d_file_opened(const R2dCfg *args);
// The file outside the tree at the whole path `text`, opened in the window of tab, which puts it beside its tree. Tab
// starts where no window of it is open on the tree. 1, or 0 with the reason shown (r2d_import.c)
int r2d_mount_opened(const R2dCfg *args);
// The command `text` of the Help menu. 1 where it ran, 0 with the reason said, and REACH_NONE where `text` is no
// command of that menu (r2d_help.c)
int r2d_help_run(const R2dCfg *args);
// The end of the system's picker of Import Spine Skeleton, which runs the import on the file that the person chose. The
// path of the file goes from the top of the tree, and a file outside the tree is a refusal (r2d_import.c)
void r2d_import_ticked(const R2dCfg *args);
// The baker: it bakes the sheet of the skeleton for each count that the window asks for, and wakes the window. A new
// count or the end of r2d stops a bake before its next frame (r2d_frame.c)
void r2d_baker(void *context);
// The call of the watch of the folder of the skeleton at a change, on the thread of the watch. The next frame asks the
// baker, which bakes where the art changed (r2d_frame.c)
void r2d_art_changed(void);
// The frame of the window: the baker asked for the sheet where the text changed, the editor stepped, and the chrome
// ticked. Where the window owes a frame, the chrome and the view drawn and the raster shown. Then the pacer told the
// next deadline (r2d_frame.c)
void r2d_framed(const R2dCfg *args);
// the pacer, which wakes the window at each deadline that the window gives it, until r2d ends (r2d_pacer.c)
void r2d_paced(void *context);
// the word of the pacer for the next wake: each refresh, a wait to the next deadline, or still (r2d_pacer.c)
embed_atomic_word_value r2d_chrome_paced(const R2dCfg *args);
// the pacer told the word of the next wake, where the word changed and r2d does not end (r2d_pacer.c)
void r2d_pace_told(const R2dCfg *args);
// The chrome begun with the tools of r2d, its eye home in the bar and the claim's switch on. The frame holds one view,
// with no tools in the bar. The paint of the lattice wakes the window. 1, or 0 where the lattice has no place
// (r2d_chrome.c)
int r2d_chrome_begun(const R2dCfg *args);
// the chrome let go and the rasters given back (r2d_chrome.c)
void r2d_chrome_ended(const R2dCfg *args);
// The rasters, the chrome and the frame at the client's `width` by `height`. The frame has the scale `scale` of the
// system times the zoom of Preferences. The first size makes the
// claim. 1, or 0 where the rasters have no room for the size, which then stays as it was (r2d_chrome.c)
int r2d_chrome_sized(const R2dCfg *args);
// The press `input` where the chrome takes it: the top band, a control, the caption, a border and the strip's tools.
// A tool of the strip runs its command of the menus. 1 where the chrome took the press (r2d_chrome.c)
int r2d_chrome_pressed(const R2dCfg *args);
// The release `input`: the beads spring back, and a control pressed and let go over itself acts (r2d_chrome.c)
void r2d_chrome_released(const R2dCfg *args);
// A move of the pointer to the place of `input`, or the pointer gone from the window where `input` is NULL. The tip
// follows the tool, the control or the eye that the pointer is on, as the tip of tab does (ui/gui/src/window_input.c).
// The window then owes a frame where the chrome moved or a tip went (r2d_chrome.c)
void r2d_chrome_moved(const R2dCfg *args);
// the tip gone, as a press or a key takes it. The window owes a frame where a tip showed (r2d_chrome.c)
void r2d_chrome_tip_cleared(const R2dCfg *args);
// The chrome's tick. The window owes a frame where the chrome moved, the lattice painted or the rest of a tip ended
// (r2d_chrome.c)
void r2d_chrome_ticked(const R2dCfg *args);
// the base of the frame under the view, then the corners of the panes (r2d_chrome.c)
void r2d_chrome_ground(const R2dCfg *args);
// The parts over the view: the outline, and the strip with the tools of the editor's state lit. Then the bar, the
// controls, the status bar, and the eye. Last the tip, over every part (r2d_chrome.c)
void r2d_chrome_parts(const R2dCfg *args);
// where the place of `input` is on the window, one of HIT_* (r2d_chrome.c)
unsigned int r2d_chrome_hit(const R2dCfg *args);
// The pointer of r2d put at the place of `input`, or off the window where `input` is NULL. Its shape is that of the
// chrome on a side or a control, the hand on a tool of the strip, and else the arrow. 1 where the pointer changed
// (r2d_chrome.c)
int r2d_chrome_pointed(const R2dCfg *args);
// A press of the right button at the place of `input`: to the view, which can take it and hold it. Where the view
// passes it, the menu of the view opens there (r2d_frame.c)
void r2d_right_pressed(const R2dCfg *args);
// The release of a button at the place of `input`. The release of the button that holds the view ends the hold, and
// the release of another button does nothing. After a hold of the right button, a menu of the view opens there
// (r2d_frame.c)
void r2d_released(const R2dCfg *args);
// The pointer over the main window, or the one over Preferences while it shows there, sent to the surface. Tab sends
// its own in the same way (ui/gui/src/thread.c). A new shape or bake sends the picture,
// and a move sends the place alone. On the window thread alone (r2d_frame.c)
void r2d_pointer_sent(const R2dCfg *args);

// Preferences begun over the glyphs, the colors and the chrome of r2d. 1, or 0 where its lattice has no place
// (r2d_preferences.c)
int r2d_preferences_begun(const R2dCfg *args);
// the settings of orior's folder read, and r2d drawn with them (r2d_preferences.c)
void r2d_preferences_read(const R2dCfg *args);
// Preferences opens where it is not open, and closes where it is open. The next frame opens or closes its window
// (r2d_preferences.c)
void r2d_preferences_toggled(const R2dCfg *args);
// The window of Preferences opened or closed as the last command left it. Where it owes a frame, the frame drawn and
// shown. The frame of the main window calls it (r2d_preferences.c)
void r2d_preferences_framed(const R2dCfg *args);
// the size of each panel that a drag changed, saved in orior's folder (r2d_preferences.c)
void r2d_preferences_panels_saved(void);
// the mode of Play, Mute Audio and Unity Shortcuts saved in orior's folder, each where it changed (r2d_preferences.c)
void r2d_preferences_play_saved(void);
// The state of the Scene of the game put back from orior's folder, once the editor shows the game. Each frame calls it
// (r2d_scene.c)
void r2d_scene_begun(const R2dCfg *args);
// the state of the Scene saved in orior's folder, before the editor closes the game (r2d_scene.c)
void r2d_scene_ended(const R2dCfg *args);
// the time of the next frame of Preferences, 0 where none is due (r2d_preferences.c)
unsigned long long r2d_preferences_deadline_ms(const R2dCfg *args);
// the window of Preferences closed, and its lattice and rasters let go (r2d_preferences.c)
void r2d_preferences_ended(const R2dCfg *args);

#endif
