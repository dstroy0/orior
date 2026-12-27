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
// the window at the next deadline of the chrome and the editor (r2d.c)
#ifndef R2D_H
#define R2D_H
#include "../../includes/base/pool/pool.h"
#include "../../includes/base/system_calls/query_calls.h"
#include "../../includes/base/system_calls/system_calls.h"
#include "../../includes/graphics/raster/raster.h"
#include "../../includes/program/command_line/command_line_base.h"
#include "../../includes/program/command_line/commands.h"
#include "../../includes/program/machine/reach.h"
#include "../../includes/reddo/reddo2d/psd_import.h"
#include "../../includes/text/messages/messages.h"
#include "../../includes/text/text.h"
#include "../../includes/window/block.h"
#include "../../includes/window/chrome.h"
#include "../../includes/window/frame.h"
#include "../../includes/window/glyphs.h"
#include "../../includes/window/icons.h"
#include "../../includes/window/input_event.h"
#include "../../includes/window/menubar.h"
#include "../../includes/window/palette.h"
#include "../../includes/window/pointer.h"
#include "../../includes/window/preferences_view.h"
#include "../../includes/window/system.h"
#include "../../includes/window/tip.h"
#include "../../includes/window/window_ground.h"
#include "../../includes/window/work.h"
#include "game/game_editor.h"
#include "r2d_backup.h"
#include "r2d_text.h"
#include "sheets/sheets.h"
#include "skeleton/skeleton_editor.h"
#include "view/gameview.h"
#include "view/skeletonview.h"

// the settings that tab gives r2d at its start: the top of the tree, and the width of the window of tab
#define R2D_SETTING_ROOT "ORIOR_ROOT"
#define R2D_SETTING_WIDTH "ORIOR_R2D_WIDTH"

// the command of that menu that opens and closes Preferences
#define R2D_COMMAND_PREFERENCES "r2d-preferences"
// the setting Interface animations of Spine. Off, it is the wish for less motion of the chrome
#define R2D_KEY_ANIMATIONS "spine.interface-animations"
#define R2D_COMMAND_CONSOLE "r2d-console"
// the command that runs the last export again, with the settings that it had
#define R2D_COMMAND_EXPORT_AGAIN "r2d-export-again"
#define R2D_COMMAND_PROJECT "r2d-project"
// the command that writes the view to its file
#define R2D_COMMAND_SAVE "save"
// the command that writes a skeleton and its media into a ZIP file
#define R2D_COMMAND_PACKAGE "package-project"
// the commands that put the Scene and the Game on show
#define R2D_COMMAND_SCENE "r2d-scene"
#define R2D_COMMAND_GAME "r2d-game"

// the word of the pacer while nothing is due. A greater one gives the next wake (r2d_pace.h)
#define R2D_PACER_STILL 0u
// The word of the baker: the count of the bakes that the window asked for, 0 before the first. A bake of another count
// stops. The greatest value stops the last bake as r2d ends
#define R2D_BAKER_ENDED ((embed_atomic_word_value) ~(embed_atomic_word_value)0u)

// The tools of the strip at their places. First come the two modes and the two views at the foot of animate mode.
// Then come the play, the floating Preview, the floating Weights and the window of Preferences
#define R2D_TOOL_SETUP 0u
#define R2D_TOOL_ANIMATE 1u
#define R2D_TOOL_DOPESHEET 2u
#define R2D_TOOL_GRAPH 3u
#define R2D_TOOL_PLAY 4u
#define R2D_TOOL_PREVIEW 5u
#define R2D_TOOL_WEIGHTS 6u
#define R2D_TOOL_PREFERENCES 7u
#define R2D_TOOLS 8u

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

// The rate of the frames that the window draws. First the time of the last one, in nanoseconds, 0 where the next draws
// at once. Then come the start of the count of the frames of a play, and that count. Last come the frames a second, 0
// where no play has a count yet
typedef struct
{
    unsigned long long drawn_ns;
    unsigned long long from_ns;
    unsigned long long frames;
    unsigned int shown;
} R2dRate;

// The state of r2d. First the file: the top of the tree, the path from that top, and the whole path. Then the view of
// the file, its key and its place among the views.
//
// Then the window: the largest monitor, the system window and its title. Then its rasters, the raster that it draws
// into, its frame, and the scale of the system there. Then the glyphs, the icons, the colors of r2d and the palette
// over them. Then the chrome, the menu bar, the tip of the tool that the pointer rests on, and whether the window owes
// a frame. Then Preferences and its system window, or EMBED_NULL where Preferences does not show. Then whether the
// system opens or closes that window now.
//
// Then the pointer that r2d draws over its main window. Then the pointer last sent to the surface, with its shape, its
// count of bakes and its scale (pointer.h).
//
// Then the host of the skeleton view and what holds it, and what the editor showed at the last frame. Then
// the count of presses in a row, with the time and place of the last press. Then the serial of the text last baked, and
// the count of the bakes. Then the count of the changes
// in the folder of the skeleton, which its watch writes, and that count at the last bake.
//
// Last, whether the door opened. Then comes `ended`, 1 as r2d ends, after which no other thread wakes the window. Then
// come the last word of the pacer, R2D_PACER_*, and the word of the baker
typedef struct
{
    char root[PATH_MAX_LEN];
    const char *relative;
    char path[PATH_MAX_LEN];
    char view_key[NAME_MAX_LEN];
    // 1 while the text `view_key` is open
    int viewed;
    // the backups of the view (r2d_backup.h)
    R2dBackup backup;
    // 1 where the file is a .game: the game editor and the game view take it, in place of the skeleton editor
    int game;
    // 1 from the frame that put the state of the Scene of the game back (r2d.c)
    int scene_begun;
    unsigned int monitor_width;
    unsigned int monitor_height;
    // the width of the window of tab, which r2d opens at, 0 where tab gave none
    unsigned int tab_width;
    System *system;
    const char *title;
    // the frames that the window drew (r2d_pace.h), and 1 where the frame that it owes waits for Editor frame rate
    R2dRate rate;
    int rate_waits;
    Raster *raster;
    WindowFrame frame;
    int system_scale;
    PaletteOwn palette_own;
    const Palette *palette;
    WindowChrome chrome;
    WindowMenubar menubar;
    unsigned int toolbar_pointed;
    int paused_way;
    int owed;
    // 1 from a press that ran a hotkey to its text, which the view does not take (r2d_hotkeys.c)
    int text_taken;
    WindowPreferencesView preferences_view;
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
    unsigned int clicked_button;
    int clicked_x;
    int clicked_y;
    unsigned long long double_click_deadline_ms;
    unsigned long long baked_serial;
    unsigned long long bakes;
    embed_atomic_word_value looks;
    embed_atomic_word art_changed;
    embed_atomic_word_value art_baked;
    int door;
    embed_atomic_word ended;
    embed_atomic_word_value paced;
    embed_atomic_word baked;
} R2d;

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

// The r2d of a call that reads it and does not change it. Then a text and an input of the window. Last the rectangles
// and the command that the call gives
typedef struct
{
    const R2d *r2d;
    const char *text;
    const Input *input;
    Rect *rects_out;
    const char **command_out;
} R2dReadCfg;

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
// The word `export`: `r2d export <skeleton> <folder> json[+pack]|binary[+pack]|<settings> [--clean]` exports the
// skeleton into the folder, and a folder of skeletons one after the other. `r2d export <settings> [--clean]` takes both
// paths from the settings. The answer is the exit of the program (r2d_export.c)
int r2d_exported(const R2dWordsCfg *args);
// The word `pack`: `r2d pack <images> <folder> <name|settings> [<name>] [--project <skeleton>]` packs the folder of
// images into the atlas of the name. The answer is the exit of the program (r2d_pack.c)
int r2d_packed(const R2dWordsCfg *args);

// The word `unpack`: `r2d unpack <atlas> <folder> [<pages>] [--unpremultiply] [--project <skeleton>]` writes each image
// of the atlas into the folder. The answer is the exit of the program (r2d_pack.c)
int r2d_unpacked(const R2dWordsCfg *args);

// a path, a folder, the format of an export, the text for the answer, and the text for the path of images
typedef struct
{
    const char *path;
    const char *folder;
    unsigned int format;
    char *name_out;
    char *images_out;
} R2dPathCfg;
// The name of the file at `path` with no folder and no end, into `name_out` of REDDO2D_CHAIN_BYTES bytes. 1, or 0 where
// the name is empty or does not fit (r2d_path.c)
int r2d_path_stemmed(const R2dPathCfg *args);
// The folder of the output `path` of an export of the format `format`, into `name_out` of REDDO2D_ART_PATH bytes. The
// output of a data format is a folder. That of images is a file or the begin of each path, and its folder ends at the
// last slash. With no slash it is the folder at hand (r2d_path.c)
void r2d_path_foldered(const R2dPathCfg *args);
// The path `path` from the folder `folder` into `name_out` of REDDO2D_ART_PATH bytes, with a `../` for each folder that
// it goes up. Both have a `/` between two names. A path with no root goes in as it is. So does a path of another drive,
// and one that does not fit (r2d_path.c)
void r2d_path_related(const R2dPathCfg *args);
// each back slash of `path`, of PATH_MAX_LEN bytes, made a slash (r2d_path.c)
void r2d_path_slashed(char *path);
// the path `path` whole into `name_out`, from the folder `folder` where it has no root. 1, or 0 where it does not fit
int r2d_path_whole(const R2dPathCfg *args);
// The place of the record of an import (import_record.h) into the skeleton in the folder `folder` with the images
// `path`. Its folder goes into `name_out` of REDDO2D_ART_PATH bytes. The path of the images from there, with a slash at
// its end, goes into `images_out` of REDDO2D_CHAIN_BYTES bytes. A skeleton with no images gets `./images/`.
//
// The record stands beside the skeleton. Where the folder of the images is outside of that folder, the record stands in
// it, and `images_out` is empty. Each path has slashes alone. 1, or 0 where one does not fit (r2d_path.c)
int r2d_path_recorded(const R2dPathCfg *args);

// a file of a word: its path, then its text and its bytes as the read gives them
typedef struct
{
    const char *path;
    char **text_out;
    unsigned long long *got_out;
} R2dFileCfg;
// The file at `path` read once into a temporary cell at its size, into `text_out` with its bytes in `got_out`. The
// answer is REDDO2D_READ, REDDO2D_UNREAD for a file that does not read, REDDO2D_TOO_LARGE past 64 MiB, or
// REDDO2D_NO_CELL. The caller gives back the cell where it is not EMBED_NULL (r2d_bake.c)
unsigned int r2d_file_read(const R2dFileCfg *args);

// The program on the words `words`: the window of the file, until it closes. The answer is the exit of the program
// (r2d.c)
int r2d_ran(const R2dWordsCfg *args);

// the text `text` written to the standard error (main.c)
void r2d_said(const R2dCfg *args);
// The refusal `text` said after the path of the file, by the message r2d.refused, with the end of a line. The answer is
// 1, the exit of a refusal (main.c)
int r2d_refused(const R2dCfg *args);
// The `count` files at `words`, each a JSON or a binary of Spine at its path from the top of the tree, imported in
// their order. Each imports into a skeleton beside it, and the atlases beside it cut into the folder of the art. A file
// that does not import does not stop the next one, and its atlases cut too.
//
// A file of the last import that a person changed stays, and the new one goes beside it. Then r2d starts on the first
// skeleton that went. 1 where each file went, or 0 with each reason shown (r2d_import_file.c)
int r2d_import_files(const R2dCfg *args);
// The files at `words`, each a PSD at its path from the top of the tree, imported in the same way (psd_import.h). The
// options after them are `--scale <number>`, `--pad <pixels>`, `--no-trim`, and `--hidden` for the layers that do not
// show. `--delete` deletes the images of the last import that this one does not write.
//
// With `--into` the import goes into the skeleton of the view, and `--replace` replaces the attachments that it has.
// The answer is that of the call above
int r2d_import_psds(const R2dCfg *args);
// The PSD file at the whole path `path` imported with `settings`, for the pane Import PSD. A file outside the tree is a
// refusal. 1, or 0 with each reason shown (r2d_import.c)
int r2d_import_chosen(const char *path, const Reddo2dPsdSettings *settings);
// The file `text`, a path from the top of the tree, opened. A game or a skeleton opens in an r2d of its own, and
// another file opens in the window of tab. Tab starts where no window of it is open on the tree. 1, or 0 with the
// reason shown (r2d.c)
int r2d_file_opened(const R2dCfg *args);

#endif
