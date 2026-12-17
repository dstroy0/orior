// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preview_game.h: a game of reddo2d that runs in the preview. The runner of reddo2d (runner.h) makes the game from the
// text of the editor. The other files of the game read from beside its path. Each change of the text begins the game
// again. The game plays its sounds, and its steps go on at the speed of the game while the preview shows.
//
// The items are the view of the game as one image, at the largest whole scale that fits the rectangle. A refusal is
// one run of text: the path, the line and the reason, as a compiler gives a fault. The keys go to the game only while
// the preview has the focus. A click on the preview gives the focus, and a click outside it takes the focus back
// (preview_game.c)
#ifndef CLI_PREVIEW_GAME_H
#define CLI_PREVIEW_GAME_H
#include "../../../../includes/window/input_event.h"
#include "preview.h"

typedef struct CliPreviewGameCfg CliPreviewGameCfg;

// the size of the run of text of a refusal in unscaled pixels, and the height of its line
#define CLI_PREVIEW_GAME_TEXT 14u
#define CLI_PREVIEW_GAME_LINE 22

// the page of the source of the image of the view, which no sheet of a skeleton has
#define CLI_PREVIEW_GAME_PAGE 0xfffffffeu

// The game in the `length` bytes at `text`, at the path `path` from the top of the tree `root`, begun and started. Its
// items go into `items`, which holds no cell, for a rectangle `width_px` by `height_px` at the frame's scale `scale` in
// percent. The game that ran before ends first. 1, or 0 where the call cannot take a cell for the items
int cli_preview_game_layout(const CliPreviewGameCfg *args);
// The step at `now_ms` for a rectangle `width_px` by `height_px` at the scale `scale`. The steps of the time since the
// last step move the game, and the view composes. A new whole scale makes the view and the items again into `items`.
// 1 where the view or the items changed
int cli_preview_game_step(const CliPreviewGameCfg *args);
// the time of the next step of the game, 0 where no game runs
unsigned long long cli_preview_game_deadline_ms(const CliPreviewGameCfg *args);
// The input `input` given to the game where the preview has the focus, else nothing. A key of the editor and a run of
// text go to the game as nothing. 1 where the game took the input, else 0
int cli_preview_game_input(const CliPreviewGameCfg *args);
// the focus given to the preview where `focused` is 1 and a game runs, else taken back, with each key that is down let go
void cli_preview_game_focus(const CliPreviewGameCfg *args);
// 1 where the preview has the focus, else 0
int cli_preview_game_focused(const CliPreviewGameCfg *args);
// The `width` pixels of the row `y` of the view from the pixel `x` copied into `out`. 1, or 0 where no game runs or the
// row passes the view
int cli_preview_game_row(const CliPreviewImageCfg *args);
// the game ended, its device of sounds closed and its cells given back, with the focus taken back
void cli_preview_game_ended(const CliPreviewGameCfg *args);

struct CliPreviewGameCfg
{
    const char *text;
    unsigned long long length;
    const char *root;
    const char *path;
    int width_px;
    int height_px;
    int scale;
    CliPreviewItems *items;
    unsigned long long now_ms;
    const GuiInput *input;
    int focused;
};

typedef struct
{
    int (*layout)(const CliPreviewGameCfg *args);
    int (*step)(const CliPreviewGameCfg *args);
    unsigned long long (*deadline_ms)(const CliPreviewGameCfg *args);
    int (*input)(const CliPreviewGameCfg *args);
    void (*focus)(const CliPreviewGameCfg *args);
    int (*focused)(const CliPreviewGameCfg *args);
    int (*row)(const CliPreviewImageCfg *args);
    void (*ended)(const CliPreviewGameCfg *args);
} CliPreviewGameNs;
EMBED_TABLE_LAYOUT(CliPreviewGameNs, layout, step, deadline_ms, input, focus, focused, row, ended);
EMBED_TABLE_STORAGE CliPreviewGameNs cli_preview_game EMBED_UNUSED = {
    .layout = cli_preview_game_layout,
    .step = cli_preview_game_step,
    .deadline_ms = cli_preview_game_deadline_ms,
    .input = cli_preview_game_input,
    .focus = cli_preview_game_focus,
    .focused = cli_preview_game_focused,
    .row = cli_preview_game_row,
    .ended = cli_preview_game_ended,
};

#endif
