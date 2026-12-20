// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_editor.h: the editor of a .game of reddo2d, over the text of a view. The runner of reddo2d (runner.h) makes
// the game from the text of the view. The other files of the game read from beside its path. The runner holds the
// world as it begins and does not step it. Thus the editor shows the room of the first placement still.
//
// Each change of the text begins the game again. The frame of the room comes at the largest whole scale that fits
// the room that the window gives. A text that the read refuses gives its refusal in place of the frame. The refusal
// holds the path, the line and the reason, as a compiler gives a fault (game_editor.c)
#ifndef CLI_GAME_EDITOR_H
#define CLI_GAME_EDITOR_H
#include "../preview/preview.h"

typedef struct CliGameEditorCfg CliGameEditorCfg;

// the bytes of a refusal: its path, its line and its reason
#define CLI_GAME_EDITOR_REFUSAL_BYTES (PATH_MAX_LEN + 256u)

// the reach of a press round a handle, in the pixels of the window
#define CLI_GAME_EDITOR_GRIP 8

// no handle
#define CLI_GAME_EDITOR_NONE 0xFFFFFFFFu

// the bytes of the place that a drag writes into an `instance` line: two numbers and the gap between them
#define CLI_GAME_EDITOR_LINE_BYTES 64u

// The editor as the window shows it. First the key of the view, empty where no editor is open. Then whether a frame
// shows, its width and height in the pixels of the window, and its scale. Then the count of the handles and the
// selected handle, CLI_GAME_EDITOR_NONE for none. Last, the text of the refusal and its bytes, 0 where none
typedef struct
{
    char key[NAME_MAX_LEN];
    unsigned int framed;
    unsigned int width;
    unsigned int height;
    unsigned int scale;
    unsigned int handles;
    unsigned int selected;
    char refusal[CLI_GAME_EDITOR_REFUSAL_BYTES];
    unsigned int refusal_length;
} CliGameEditorShown;

// A handle: an instance at the start of the game. It holds its place on the frame in the pixels of the window, and
// the line of its statement, from 1. Last, the place of its light on the frame, and whether its object has a light
typedef struct
{
    int x;
    int y;
    unsigned int line;
    int light_x;
    int light_y;
    unsigned int lit;
} CliGameEditorHandle;

// The editor opened over the view `key`, after the editor that was open closes. The game begins at the next step. 1,
// or 0 where `key` is too long
int cli_game_editor_opened(const CliGameEditorCfg *args);
// the editor of the view `key` closed, and the cells of its game given back. A key of no open editor does nothing
void cli_game_editor_closed(const CliGameEditorCfg *args);
// The step of the editor of the view `key`, at the whole path `path` of its file. Where the text of the view changed,
// the game begins again on that text. 1 where the frame or the refusal changed
int cli_game_editor_step(const CliGameEditorCfg *args);
// The frame laid for a room `width` by `height` in the pixels of the window, at the largest whole scale that fits it.
// The frame draws where the scale moved or the game began. Then the editor goes into `shown_out`
void cli_game_editor_view(const CliGameEditorCfg *args);
// The `width` pixels of the row `y` of the frame from the pixel `x` copied into `out`. 1, or 0 where no frame shows or
// the row passes the frame
int cli_game_editor_row(const CliPreviewImageCfg *args);
// the handle `index` into `handle_out`. 1, or 0 where the frame has no such handle
int cli_game_editor_handle(const CliGameEditorCfg *args);
// A press at `x`, `y` on the frame, in the pixels of the window. It selects the nearest handle inside
// CLI_GAME_EDITOR_GRIP, and holds it until the release. A press on no handle selects none. 1 where the selection
// changed
int cli_game_editor_pressed(const CliGameEditorCfg *args);
// A move of the pointer to `x`, `y` on the frame while a press holds a handle. The instance moves by the whole pixels
// of the game that the pointer moved. The view `key` takes the new place as a replace of its statement. The first
// replace of a drag begins a step of the undo, and each later one joins it. 1 where the text changed
int cli_game_editor_moved(const CliGameEditorCfg *args);
// the press let go, and the selection kept
void cli_game_editor_released(const CliGameEditorCfg *args);

struct CliGameEditorCfg
{
    const char *key;
    const char *path;
    unsigned int width;
    unsigned int height;
    CliGameEditorShown *shown_out;
    unsigned int index;
    CliGameEditorHandle *handle_out;
    int x;
    int y;
};

typedef struct
{
    int (*opened)(const CliGameEditorCfg *args);
    void (*closed)(const CliGameEditorCfg *args);
    int (*step)(const CliGameEditorCfg *args);
    void (*view)(const CliGameEditorCfg *args);
    int (*row)(const CliPreviewImageCfg *args);
    int (*handle)(const CliGameEditorCfg *args);
    int (*pressed)(const CliGameEditorCfg *args);
    int (*moved)(const CliGameEditorCfg *args);
    void (*released)(const CliGameEditorCfg *args);
} CliGameEditorNs;
EMBED_TABLE_LAYOUT(CliGameEditorNs, opened, closed, step, view, row, handle, pressed, moved, released);
EMBED_TABLE_STORAGE CliGameEditorNs cli_game_editor EMBED_UNUSED = {
    .opened = cli_game_editor_opened,
    .closed = cli_game_editor_closed,
    .step = cli_game_editor_step,
    .view = cli_game_editor_view,
    .row = cli_game_editor_row,
    .handle = cli_game_editor_handle,
    .pressed = cli_game_editor_pressed,
    .moved = cli_game_editor_moved,
    .released = cli_game_editor_released,
};

#endif
