// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// panel.h: what the panels over the editor share. The box of each, the ground of the widget inside a line with the
// corners rounded. Markdown in a width: paragraphs in the text face wrapped at blanks, and fenced
// code in the code face line by line. Inline code is in the code face in the color of the type, and a rule is a line.
// Also a box placed against the cell that it answers for: below it where the room allows, else above, inside its
// bounds (panel.c)
#ifndef WINDOW_PANEL_H
#define WINDOW_PANEL_H
#include "embed_dispatch_layout.h"
#include "glyphs.h"
#include "palette.h"

typedef struct PanelRasterCfg PanelRasterCfg;
typedef struct PanelWidthCfg PanelWidthCfg;
typedef struct PanelCfg PanelCfg;

// the sizes in the pixels of the page. First the corner radius of a panel, --radius. Then the size of the text face
// and the height of its line in a hover, 13.5px over 1.5. Then the size of the code face and the height of its line,
// 12.5px over 1.45. Last, the margin of a paragraph, the margin of a rule, and how far a box is off its cell
#define PANEL_RADIUS 6
#define PANEL_TEXT_SIZE 13u
#define PANEL_TEXT_LINE 20
#define PANEL_CODE_SIZE 12u
#define PANEL_CODE_LINE 18
#define PANEL_PARAGRAPH 5
#define PANEL_RULE 7
#define PANEL_OFF 2
// the max bytes that a run of a line takes when the layout measures it
#define PANEL_RUN 1024u

// the box drawn: `rect` filled with the widget's ground inside a one pixel line of the widget's line color, the
// corners rounded
void panel_box_draw(const PanelCfg *args);
// `length` bytes of Markdown `text`, arranged `pixel_width` pixels wide at `scale` from the top left x, y. The call
// draws them on `raster`, no further than `clip`, or measures them alone where `raster` is NULL. The return is the
// height of the text in pixels.
//
// A line of three backticks opens and closes a fenced block. The call draws each line of it in the code face in the
// text color of the editor. It breaks a line by characters where the line is wider than the width. A line of three
// dashes alone is a rule, and a blank line ends a paragraph. Every other run of lines is one paragraph, with its words
// in the text face, wrapped at blanks. The text between single backticks goes in the code face, in the color of the
// type
int panel_markdown(const PanelRasterCfg *args);
// a box `pixel_width` by `pixel_height` placed for the cell `anchor`: below the cell's row, off by PANEL_OFF, where
// `bounds` has the capacity, else above it. Its left at the anchor's less `back`, saved inside the bounds; `above` 1
// prefers above
Rect panel_position(const PanelWidthCfg *args);
struct PanelRasterCfg
{
    Raster *raster;
    const Palette *palette;
    int scale;
    Glyphs *glyphs;
    const char *text;
    unsigned long long length;
    int x;
    int y;
    int pixel_width;
    Rect clip;
};

struct PanelWidthCfg
{
    int scale;
    int pixel_width;
    Rect anchor;
    int pixel_height;
    int back;
    Rect bounds;
    int above;
};

struct PanelCfg
{
    Raster *raster;
    const Palette *palette;
    Rect rect;
    int scale;
};

typedef struct
{
    void (*box_draw)(const PanelCfg *args);
} PanelNs;
EMBED_TABLE_LAYOUT(PanelNs, box_draw);
EMBED_TABLE_STORAGE PanelNs window_panel EMBED_UNUSED = {
    .box_draw = panel_box_draw,
};

typedef struct
{
    int (*markdown)(const PanelRasterCfg *args);
} PanelRasterNs;
EMBED_TABLE_LAYOUT(PanelRasterNs, markdown);
EMBED_TABLE_STORAGE PanelRasterNs panel_raster EMBED_UNUSED = {
    .markdown = panel_markdown,
};

typedef struct
{
    Rect (*place)(const PanelWidthCfg *args);
} PanelWidthNs;
EMBED_TABLE_LAYOUT(PanelWidthNs, place);
EMBED_TABLE_STORAGE PanelWidthNs panel_width EMBED_UNUSED = {
    .place = panel_position,
};

#endif
