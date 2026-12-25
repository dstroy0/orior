// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// minimap.h: the minimap part: the text drawn small down the editor's right edge. Each word is a bar in its token's
// color, as the CLI's view passes the lines' bars. A slider that drags marks the part in view. Where every line fits,
// the map shows them all. Where they do not, it scrolls with the text, and the slider stays over the part in view.
//
// Along its right edge, the overview strip marks the whole text, the caret's line and find's matches. A press goes to
// that part of the text (minimap.c)
#ifndef GUI_WINDOW_MINIMAP_H
#define GUI_WINDOW_MINIMAP_H
#include "editor.h"
#include "embed_dispatch_layout.h"

typedef struct GuiMinimapPositionScaleCfg GuiMinimapPositionScaleCfg;
typedef struct GuiMinimapPositionCfg GuiMinimapPositionCfg;
typedef struct GuiMinimapCfg GuiMinimapCfg;
typedef struct GuiMinimapFirstCfg GuiMinimapFirstCfg;

// the sizes in unscaled pixels: a row's height, a cell's width, and the margin before the bars. Also the max cells that
// a line's bars reach, and the overview strip's width. Last, a mark's least height and the slider's least height
#define GUI_MAP_ROW 2
#define GUI_MAP_CHAR 1
#define GUI_MAP_MARGIN 4
#define GUI_MAP_WIDEST 160u
#define GUI_MAP_STRIP 8
#define GUI_MAP_MARK 2
#define GUI_MAP_SLIDER_MIN 8

// Where the map is beside the view: the rows that it has capacity for, the file's lines, and the line at its first row.
// Also the view's rows as a line count, with its fraction, and the lines that the view scrolls over. Last, the slider's
// top and height in pixels from the map's top
typedef struct
{
    unsigned int fit;
    unsigned long long lines;
    unsigned long long start;
    float on_screen;
    float range;
    int slider_top;
    int slider_height;
} GuiMapPosition;

// The minimap. It holds whether the views hold its lines, which it reads from them a line at a time. It holds the
// view's top it last was beside and the rows above the slider where it began. These keep it still as the view moves.
// It also holds the place it last was at, and the drag: whether one runs, where it began and the view's top then.
// The minimap is static state of minimap.c
typedef struct
{
    int lines;
    int anchored;
    unsigned long long anchor_top;
    long long anchor_offset;
    GuiMapPosition place;
    int dragging;
    int drag_y;
    unsigned long long drag_top;
} GuiMinimap;

// the minimap at zero, as the window starts
void gui_minimap_init(const GuiMinimapCfg *args);
// the minimap, to read
const GuiMinimap *gui_minimap_state(const GuiMinimapCfg *args);
// the view's top that it was beside, forgotten, and any drag ended, as a tab shows
void gui_minimap_clear(const GuiMinimapCfg *args);
// whether the views hold the map's lines, set to `lines`
void gui_minimap_lines_set(const GuiMinimapCfg *args);
// the drag ended. 1, or 0 where no drag runs
int gui_minimap_drag_end(const GuiMinimapCfg *args);
// the map placed in `place` at `scale` beside the view of `editor`, which shows `on_screen` lines: its rows, the line
// at its first row and the slider
void gui_minimap_on_position(const GuiMinimapPositionCfg *args);
// the lines the map placed is for, first and last: 1, or 0 where the text has none
int gui_minimap_span(const GuiMinimapFirstCfg *args);
// the map drawn in `place` at `scale`, no pixel of it outside `clip`, where it shows as the claim slides it out past
// the editor's edge. First the editor's ground and the line along its left. Then, while the text has lines, the
// selection's rows, the matches' rows, and each line's bars in their tokens' colors. Last, the slider, and the overview
// strip at its right with the matches and the caret's line
void gui_minimap_draw(const GuiMinimapPositionCfg *args);
// a press at x, y within `clip`. On the strip, the view's top goes to that part of the text. On the map outside the
// slider, the top centers the row's line, and the slider's drag begins. On the slider, the top stays as it is and the
// drag begins. 1, or 0 where the press is outside the shown map or the text has no lines
int gui_minimap_press(const GuiMinimapPositionScaleCfg *args);
// the pointer moved to `y` while the drag runs, with the top set by the slider's run. 1, or 0 where no drag runs
int gui_minimap_drag(const GuiMinimapPositionScaleCfg *args);
struct GuiMinimapPositionScaleCfg
{
    Rect place;
    Rect clip;
    int scale;
    const GuiEditor *editor;
    float on_screen;
    int x;
    int y;
    unsigned long long *top;
};

struct GuiMinimapPositionCfg
{
    Rect place;
    Rect clip;
    int scale;
    const GuiEditor *editor;
    float on_screen;
    Raster *raster;
    const Palette *palette;
};

struct GuiMinimapCfg
{
    int lines;
};

struct GuiMinimapFirstCfg
{
    unsigned long long *first;
    unsigned long long *last;
};

typedef struct
{
    void (*init)(const GuiMinimapCfg *args);
    const GuiMinimap *(*state)(const GuiMinimapCfg *args);
    void (*clear)(const GuiMinimapCfg *args);
    void (*lines_set)(const GuiMinimapCfg *args);
    int (*drag_end)(const GuiMinimapCfg *args);
} GuiMinimapNs;
EMBED_TABLE_LAYOUT(GuiMinimapNs, init, state, clear, lines_set, drag_end);
EMBED_TABLE_STORAGE GuiMinimapNs gui_minimap EMBED_UNUSED = {
    .init = gui_minimap_init,
    .state = gui_minimap_state,
    .clear = gui_minimap_clear,
    .lines_set = gui_minimap_lines_set,
    .drag_end = gui_minimap_drag_end,
};

typedef struct
{
    void (*place)(const GuiMinimapPositionCfg *args);
    void (*draw)(const GuiMinimapPositionCfg *args);
} GuiMinimapPositionNs;
EMBED_TABLE_LAYOUT(GuiMinimapPositionNs, place, draw);
EMBED_TABLE_STORAGE GuiMinimapPositionNs gui_minimap_position EMBED_UNUSED = {
    .place = gui_minimap_on_position,
    .draw = gui_minimap_draw,
};

typedef struct
{
    int (*span)(const GuiMinimapFirstCfg *args);
} GuiMinimapFirstNs;
EMBED_TABLE_LAYOUT(GuiMinimapFirstNs, span);
EMBED_TABLE_STORAGE GuiMinimapFirstNs gui_minimap_first EMBED_UNUSED = {
    .span = gui_minimap_span,
};

typedef struct
{
    int (*press)(const GuiMinimapPositionScaleCfg *args);
    int (*drag)(const GuiMinimapPositionScaleCfg *args);
} GuiMinimapPositionScaleNs;
EMBED_TABLE_LAYOUT(GuiMinimapPositionScaleNs, press, drag);
EMBED_TABLE_STORAGE GuiMinimapPositionScaleNs gui_minimap_position_scale EMBED_UNUSED = {
    .press = gui_minimap_press,
    .drag = gui_minimap_drag,
};

#endif
