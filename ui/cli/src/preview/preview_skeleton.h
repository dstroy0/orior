// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// preview_skeleton.h: a skeleton of reddo2d set out as the preview's items. A change of the text makes its sheet once
// (sheet.h). The pages of the sheet and its frames then stay in movable cells, and each frame plays from them.
//
// The animation whose block holds the cursor's line plays alone. With the cursor outside every animation, the first
// plays. Under it stands each page under its name. A refusal is one run of text: the path, the line and the reason, as
// a compiler gives a fault (preview_skeleton.c)
#ifndef CLI_PREVIEW_SKELETON_H
#define CLI_PREVIEW_SKELETON_H
#include "preview.h"

typedef struct CliPreviewSkeletonCfg CliPreviewSkeletonCfg;

// The sizes of a run of text in unscaled pixels, and the height of its line. Then the most times that a frame grows
// to fill the width. Last, the bytes that the bake of a preview takes at most
#define CLI_PREVIEW_SKELETON_TEXT 14u
#define CLI_PREVIEW_SKELETON_LINE 22
#define CLI_PREVIEW_SKELETON_ZOOM 8
#define CLI_PREVIEW_SKELETON_BUDGET (1ULL << 28u)

// The `length` bytes at `text`, the skeleton at the path `path` from the top of the tree `root`, set out `width_px`
// unscaled pixels wide into `items`, which holds no cell. The call gives back the pages and the frames of the last
// sheet first. 1, or 0 where the call cannot take a cell for the items
int cli_preview_skeleton_layout(const CliPreviewSkeletonCfg *args);
// The step at `now_ms` with the cursor at the line `line`, from 0, and the rectangle `width_px` wide. A move of the
// cursor into another animation, or a new width, sets the items out again into `items`. The time of the next frame
// moves the frame on. 1 where the items changed
int cli_preview_skeleton_step(const CliPreviewSkeletonCfg *args);
// the time of the next frame, 0 where nothing plays
unsigned long long cli_preview_skeleton_deadline_ms(const CliPreviewSkeletonCfg *args);
// the pages and the frames given back
void cli_preview_skeleton_ended(const CliPreviewSkeletonCfg *args);

struct CliPreviewSkeletonCfg
{
    const char *text;
    unsigned long long length;
    const char *root;
    const char *path;
    int width_px;
    CliPreviewItems *items;
    unsigned long long line;
    unsigned long long now_ms;
};

typedef struct
{
    int (*layout)(const CliPreviewSkeletonCfg *args);
    int (*step)(const CliPreviewSkeletonCfg *args);
    unsigned long long (*deadline_ms)(const CliPreviewSkeletonCfg *args);
    void (*ended)(const CliPreviewSkeletonCfg *args);
} CliPreviewSkeletonNs;
EMBED_TABLE_LAYOUT(CliPreviewSkeletonNs, layout, step, deadline_ms, ended);
EMBED_TABLE_STORAGE CliPreviewSkeletonNs cli_preview_skeleton EMBED_UNUSED = {
    .layout = cli_preview_skeleton_layout,
    .step = cli_preview_skeleton_step,
    .deadline_ms = cli_preview_skeleton_deadline_ms,
    .ended = cli_preview_skeleton_ended,
};

#endif
