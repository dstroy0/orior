// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// stages.h: the window's movement set out once: the claim's slides, and the side pane's and the terminal panel's
// arrival. As the window sends a slide, the call sets out every stage from now until the slides rest. They go in the
// stages part of the window's block. Each stage holds the frame, the holes in the work, the base's map and the menu
// bar's titles of that moment.
//
// A frame of the movement reads its stage by index and computes nothing. The stage's map copies the base onto the
// screen, and the raster's coverage tables round the corners. The part takes the stages anew at each new slide
// (stages.c).
#ifndef WINDOW_STAGES_H
#define WINDOW_STAGES_H
#include "base.h"
#include "claim.h"
#include "docks.h"
#include "embed_dispatch_layout.h"
#include "menubar.h"
#include "sides.h"

typedef struct WindowStagesAutohideCfg WindowStagesAutohideCfg;
typedef struct WindowStagesCfg WindowStagesCfg;
typedef struct WindowStagesReadCfg WindowStagesReadCfg;

// the milliseconds a stage is, a frame at 120 frames a second; a slower display reads every other stage
#define WINDOW_STAGE_MS 8ULL

// A stage: its frame; the holes the parts make in the work; its map; and its titles, in the stages' cell
typedef struct
{
    WindowFrame frame;
    Rect holes[4];
    unsigned int hole_count;
    BaseMap map;
    const WindowTitle *title;
    unsigned int titles;
    unsigned int folded_from;
} WindowStage;

// The stages: the cell that holds the stages, their map words, their runs and their titles, and how many. Also when the
// first is and when the last does, and the claim's count of sends that they are for
typedef struct
{
    WindowStage *stage;
    unsigned int count;
    unsigned long long start_ms;
    unsigned long long end_ms;
    unsigned int created_for;
} WindowStages;

// every stage set out from `time_ms` until the claim's slides, the side pane's slide and the terminal panel's arrival
// end. Each stage's frame `frame` is where the claim's numbers put it at that stage's moment. The side is where
// `sides_read` slides it for the side_menu's tool `side_menu_read`. The panel is where `docks_read` brings it in, and
// the colors are `palette`'s.
//
// The stages fill the stages part of the block exactly. 1, or 0 with none where the part could not hold them. The
// claim's slats' shares come out as they are at the last stage, and `base` and `menubar` as the last stage set them
// out. The first stage puts the menu bar back as the window takes it. A `menubar` of EMBED_NULL gives each stage no
// titles
int window_stages_init(const WindowStagesAutohideCfg *args);
// the stage at `time_ms`, the last from when the slides end, EMBED_NULL where the call made none
const WindowStage *window_stages_at(const WindowStagesReadCfg *args);
// the claim's slats' shares put back to where `stage` is, as the window sends a slide again from there
void window_stage_autohide_alloc(const WindowStagesCfg *args);
struct WindowStagesAutohideCfg
{
    WindowStages *stages;
    Autohide *claim;
    const Sides *sides_read;
    const SideMenu *side_menu_read;
    const Docks *docks_read;
    const WindowFrame *frame;
    Base *base;
    const Palette *palette;
    WindowMenubar *menubar;
    unsigned long long time_ms;
};

struct WindowStagesCfg
{
    Autohide *claim;
    const WindowStage *stage;
};

struct WindowStagesReadCfg
{
    unsigned long long time_ms;
    const WindowStages *stages_read;
};

typedef struct
{
    int (*init)(const WindowStagesAutohideCfg *args);
} WindowStagesAutohideNs;
EMBED_TABLE_LAYOUT(WindowStagesAutohideNs, init);
EMBED_TABLE_STORAGE WindowStagesAutohideNs window_stages_autohide EMBED_UNUSED = {
    .init = window_stages_init,
};

typedef struct
{
    const WindowStage *(*at)(const WindowStagesReadCfg *args);
} WindowStagesReadNs;
EMBED_TABLE_LAYOUT(WindowStagesReadNs, at);
EMBED_TABLE_STORAGE WindowStagesReadNs window_stages_read EMBED_UNUSED = {
    .at = window_stages_at,
};

typedef struct
{
    void (*stage_autohide_alloc)(const WindowStagesCfg *args);
} WindowStagesNs;
EMBED_TABLE_LAYOUT(WindowStagesNs, stage_autohide_alloc);
EMBED_TABLE_STORAGE WindowStagesNs window_stages_table EMBED_UNUSED = {
    .stage_autohide_alloc = window_stage_autohide_alloc,
};

#endif
