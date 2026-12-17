// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preview_skeleton.h: a skeleton of reddo2d set out as the preview's items. The servers bake the sheet of each text
// once, and keep it in their store (sheets.h). Each frame plays from the store.
//
// The animation whose block holds the cursor's line plays alone. With the cursor outside every animation, the setup
// pose stands still, as the setup mode of Spine shows it. Each bone of its frame lies over the frame as a line from its
// origin to its tip. The bone whose statement holds the cursor is lit. A press on a bone puts the cursor on its
// statement.
//
// Over the frame stands the tool row of Spine: Rotate, Translate, Scale and Shear, then the axes Local, Parent and
// World. A press on a word picks it, and the word of each pick is lit. A drag of a bone moves it by the tool in the
// axes, and its statement takes the new values. The writes of one drag undo as one step.
//
// Under the frame stands each page under its name. A refusal is one run of text: the path, the line and the reason, as
// a compiler gives a fault (preview_skeleton.c)
#ifndef CLI_PREVIEW_SKELETON_H
#define CLI_PREVIEW_SKELETON_H
#include "preview.h"

typedef struct CliPreviewSkeletonCfg CliPreviewSkeletonCfg;

// The sizes of a run of text in unscaled pixels, and the height of its line. Then the most times that a frame grows
// to fill the width
#define CLI_PREVIEW_SKELETON_TEXT 14u
#define CLI_PREVIEW_SKELETON_LINE 22
#define CLI_PREVIEW_SKELETON_ZOOM 8
// the unscaled pixels from a bone within which a press takes it
#define CLI_PREVIEW_SKELETON_GRIP 6.0f

// The skeleton at the path `path` from the top of the tree `root`, set out `width_px` unscaled pixels wide into
// `items`, which holds no cell, with the cursor at `line`. The store of the servers keeps the sheet of the file. Where
// the store keeps none, the items are empty until a step finds one. 1, or 0 where the call cannot take a cell for the
// items
int cli_preview_skeleton_layout(const CliPreviewSkeletonCfg *args);
// The step at `now_ms` with the cursor at the line `line`, from 0, and the rectangle `width_px` wide. A new sheet of
// the file, a move of the cursor into another animation, or a new width sets the items out again into `items`. Another
// move of the cursor lights its bone in place. The time of the next frame moves the frame and its bones on. 1 where
// the items changed
int cli_preview_skeleton_step(const CliPreviewSkeletonCfg *args);
// The line of the statement of the bone nearest the press at `x`, `y` in the units of the items, from 1. 0 where no
// bone of the frame is inside CLI_PREVIEW_SKELETON_GRIP of the press
unsigned long long cli_preview_skeleton_press(const CliPreviewSkeletonCfg *args);
// The word of the tool row under the press at `x`, `y` in the units of the items picked, and the row of `items` lit
// again in place. 1, or 0 where the press is on no word
int cli_preview_skeleton_picked(const CliPreviewSkeletonCfg *args);
// The drag of the bone whose statement is at `line`, from 0, of the view `key` begun at the press at `x`, `y` in the
// units of the items. The drag reads the text of the view, and poses its setup as the bake does. 1, or 0 where the
// text does not read or no bone has its statement at `line`
int cli_preview_skeleton_grabbed(const CliPreviewSkeletonCfg *args);
// The bone of the drag moved to `x`, `y` in the units of the items, with the tool and the axes of the tool row. Its
// statement in the view `key` takes its new values as one replace. The first replace of a drag begins a step of undo,
// and each later one joins it. 1 where the text changed
int cli_preview_skeleton_dragged(const CliPreviewSkeletonCfg *args);
// the time of the next frame, 0 where nothing plays
unsigned long long cli_preview_skeleton_deadline_ms(const CliPreviewSkeletonCfg *args);
// The `width` pixels of the row `y` of the page `page` of the sheet from the pixel `x`, copied into `out`. 1, or 0
// where the store holds no such page, or the row passes the page
int cli_preview_skeleton_row(const CliPreviewImageCfg *args);
// the play and the head of the sheet forgotten
void cli_preview_skeleton_ended(const CliPreviewSkeletonCfg *args);

struct CliPreviewSkeletonCfg
{
    const char *key;
    const char *text;
    unsigned long long length;
    const char *root;
    const char *path;
    int width_px;
    CliPreviewItems *items;
    unsigned long long line;
    unsigned long long now_ms;
    int x;
    int y;
};

typedef struct
{
    int (*layout)(const CliPreviewSkeletonCfg *args);
    int (*step)(const CliPreviewSkeletonCfg *args);
    unsigned long long (*deadline_ms)(const CliPreviewSkeletonCfg *args);
    unsigned long long (*press)(const CliPreviewSkeletonCfg *args);
    int (*picked)(const CliPreviewSkeletonCfg *args);
    int (*grabbed)(const CliPreviewSkeletonCfg *args);
    int (*dragged)(const CliPreviewSkeletonCfg *args);
    int (*row)(const CliPreviewImageCfg *args);
    void (*ended)(const CliPreviewSkeletonCfg *args);
} CliPreviewSkeletonNs;
EMBED_TABLE_LAYOUT(CliPreviewSkeletonNs, layout, step, deadline_ms, press, picked, grabbed, dragged, row, ended);
EMBED_TABLE_STORAGE CliPreviewSkeletonNs cli_preview_skeleton EMBED_UNUSED = {
    .layout = cli_preview_skeleton_layout,
    .step = cli_preview_skeleton_step,
    .deadline_ms = cli_preview_skeleton_deadline_ms,
    .press = cli_preview_skeleton_press,
    .picked = cli_preview_skeleton_picked,
    .grabbed = cli_preview_skeleton_grabbed,
    .dragged = cli_preview_skeleton_dragged,
    .row = cli_preview_skeleton_row,
    .ended = cli_preview_skeleton_ended,
};

#endif
