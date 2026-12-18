// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_internal.h: the layout of the skeleton editor and the helpers that its four files share. The layout and
// the input are in skeletonview.c, and the draw is in skeletonview_draw.c. The rows and the keys of the Dopesheet are
// in skeletonview_sheet.c, and the Graph is in skeletonview_graph.c
#ifndef GUI_WINDOW_SKELETONVIEW_INTERNAL_H
#define GUI_WINDOW_SKELETONVIEW_INTERNAL_H
#include "skeletonview.h"

#include "../../cli/src/skeleton/skeleton_editor.h"

_Static_assert(GUI_SKELETONVIEW_CONTROLS == CLI_SKELETON_EDITOR_CONTROLS,
               "the view shows each control of the playback of the editor");
_Static_assert((GUI_SKELETONVIEW_ROWS + CLI_SKELETON_EDITOR_TREE_ROWS < GUI_SKELETONVIEW_SHEET) &&
                   (GUI_SKELETONVIEW_NAMES + CLI_SKELETON_EDITOR_SHEET_ROWS <= GUI_SKELETONVIEW_MARKS) &&
                   (GUI_SKELETONVIEW_MARKS + CLI_SKELETON_EDITOR_SHEET_ROWS <= GUI_SKELETONVIEW_KEYS) &&
                   (GUI_SKELETONVIEW_KEYS + CLI_SKELETON_EDITOR_SHEET_KEYS <= GUI_SKELETONVIEW_DOTS) &&
                   (GUI_SKELETONVIEW_DOTS + CLI_SKELETON_GRAPH_ROWS <= GUI_SKELETONVIEW_CURVES) &&
                   (GUI_SKELETONVIEW_CURVES + CLI_SKELETON_GRAPH_ROWS <= GUI_SKELETONVIEW_PLOT),
               "the rows of the tree, the parts of the Dopesheet and the parts of the Graph stand apart");
_Static_assert((GUI_SKELETONVIEW_TABS == 2u) && (CLI_SKELETON_EDITOR_GRAPH == 1u),
               "the tabs of the view are the views of the foot of the editor, in their order");

// The words of the toolbar, the words of the mode switch, and the names of the icons of the controls of the playback.
// Then comes the word of Auto Key. Last come the words of the tabs, and the words of the Graph
extern const char *const gui_skeletonview_words[GUI_SKELETONVIEW_WORDS];
extern const char *const gui_skeletonview_modes[GUI_SKELETONVIEW_MODES];
extern const char *const gui_skeletonview_icons[GUI_SKELETONVIEW_CONTROLS];
extern const char gui_skeletonview_auto[];
extern const char *const gui_skeletonview_tabs[GUI_SKELETONVIEW_TABS];
extern const char *const gui_skeletonview_plot_words[GUI_SKELETONVIEW_PLOT_WORDS];

// The view laid out: the toolbar at the foot, each of its words, and the viewport over it. Then the box of the frame
// in the viewport and the pixels of one unit of the pose. The box is empty where nothing shows a frame. Then come the
// tree at the right, the height of its row, and the first row on show.
//
// Last come the words of the mode switch at the top left of the viewport, and the Dopesheet at the foot with its
// controls. The Dopesheet is empty in setup mode.
//
// The parts of the Dopesheet end the record. They are the strip of its controls, the ruler of its frames, and the
// column of the names of its rows. Then come the room of their keys under the ruler, and the pixels of one frame of
// the ruler.
//
// The key button of each tool and Auto Key end the record. Each is empty in setup mode.
//
// The tabs of the foot follow, then Frame and Auto of the Graph. Frame and Auto are empty where the Graph is not on
// show. The Graph takes the ruler, the names and the room of the keys of the Dopesheet
typedef struct
{
    GuiRect bar;
    GuiRect words[GUI_SKELETONVIEW_WORDS];
    GuiRect viewport;
    GuiRect box;
    float units;
    GuiRect tree;
    int row;
    unsigned int first;
    GuiRect modes[GUI_SKELETONVIEW_MODES];
    GuiRect sheet;
    GuiRect controls[GUI_SKELETONVIEW_CONTROLS];
    GuiRect head;
    GuiRect ruler;
    GuiRect names;
    GuiRect keys;
    float step;
    GuiRect keying[GUI_SKELETONVIEW_TOOLS];
    GuiRect automatic;
    GuiRect tabs[GUI_SKELETONVIEW_TABS];
    GuiRect plotting[GUI_SKELETONVIEW_PLOT_WORDS];
} SkeletonviewLaid;

typedef struct
{
    const GuiWorkCfg *work;
    int pixels;
    const CliSkeletonEditorShown *shown;
    CliSkeletonEditorShown *shown_out;
    SkeletonviewLaid *laid_out;
    const SkeletonviewLaid *laid;
    unsigned int at;
    GuiRect rect;
    int x;
    int y;
    const char *text;
    unsigned long long length;
    GuiColor color;
    float place;
    int start;
    unsigned long long lit;
    const char *key;
    unsigned long long line;
} SkeletonviewCtx;

// `pixels` of the page at the frame's scale
EMBED_INLINE int skeletonview_scaled(const SkeletonviewCtx *args)
{
    return EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = args->pixels,
                      .scale = args->work->frame->scale);
}

// the text size of the toolbar at the frame's scale
EMBED_INLINE unsigned int skeletonview_size(const SkeletonviewCtx *args)
{
    // a text size is far inside an int and stays positive at any scale
    return (unsigned int)EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work,
                                    .pixels = (int)GUI_SKELETONVIEW_TEXT_SIZE);
}

// the bytes of the word `text`
EMBED_INLINE unsigned long long skeletonview_word_length(const SkeletonviewCtx *args)
{
    return cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = 16ULL});
}

// `rect` filled with `color`, no further than the view
EMBED_INLINE void skeletonview_fill(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = work->raster,
               .rect =
                   EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->rect, .other = work->rect),
               .color = args->color);
}

// `length` bytes of `text` drawn from `x` in the interface face, its baseline centered in `rect`
EMBED_INLINE void skeletonview_text(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const unsigned int size = EMBED_CALL(skeletonview_size, SkeletonviewCtx, .work = work);
    (void)EMBED_CALL(
        gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = work->raster, .glyphs = work->glyphs,
        .face = GUI_FACE_HEAD, .size = size, .x_f32 = (float)args->x,
        .y = EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = work->glyphs, .face = GUI_FACE_HEAD,
                        .size = size, .top = args->rect.y, .pixel_height = args->rect.height),
        .text = args->text, .length = args->length, .color = args->color,
        .clip = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->rect, .other = work->rect));
}

// what the model shows into `shown_out`, and the view laid out from it (skeletonview.c)
void skeletonview_read(const SkeletonviewCtx *args);
// the view drawn (skeletonview_draw.c)
void skeletonview_drawn(const GuiWorkCfg *args);
// The parts of the Dopesheet laid out in `laid_out` from its rectangle and the frames that `shown` gives
// (skeletonview_sheet.c)
void skeletonview_sheet_laid(const SkeletonviewCtx *args);
// The number of what a press at the place of `work` finds in the Dopesheet, into its `index_out`. 1, or 0 where the
// place is outside the rows and the ruler (skeletonview_sheet.c)
int skeletonview_sheet_hit(const SkeletonviewCtx *args);
// The press on the part of the Dopesheet at the index of `work` used. The answer is that of the work host, and
// GUI_WORK_PASSED where the index is outside the Dopesheet (skeletonview_sheet.c)
unsigned int skeletonview_sheet_press(const SkeletonviewCtx *args);
// the wheel over the rows of the Dopesheet scrolls them. 1, or 0 where the place is outside them (skeletonview_sheet.c)
int skeletonview_sheet_wheel(const SkeletonviewCtx *args);
// A move of the pointer while a press on the Dopesheet holds: a drag of keys or of a box. GUI_WORK_EDITED where the
// text changed, GUI_WORK_CURSOR where the box moved, and else GUI_WORK_PASSED (skeletonview_sheet.c)
unsigned int skeletonview_sheet_swept(const SkeletonviewCtx *args);
// The ruler, the names and the keys of the Dopesheet drawn. The rows whose statement holds the line `lit` of the cursor
// stand on the hover's ground (skeletonview_sheet.c)
void skeletonview_sheet_rows_draw(const SkeletonviewCtx *args);
// The number of what a press at the place of `work` finds in the Graph, into its `index_out`. 1, or 0 where the place
// is outside the names, the plot and its ruler (skeletonview_graph.c)
int skeletonview_graph_hit(const SkeletonviewCtx *args);
// The press on the part of the Graph at the index of `work` used. The answer is that of the work host, and
// GUI_WORK_PASSED where the index is outside the Graph (skeletonview_graph.c)
unsigned int skeletonview_graph_press(const SkeletonviewCtx *args);
// The wheel over the plot zooms it, and the wheel over the names scrolls them. 1, or 0 where the place is outside
// them (skeletonview_graph.c)
int skeletonview_graph_wheel(const SkeletonviewCtx *args);
// A press of the right button on the plot holds it for a drag, and the view takes it. GUI_WORK_PASSED elsewhere
// (skeletonview_graph.c)
unsigned int skeletonview_graph_right_press(const SkeletonviewCtx *args);
// A move while the plot holds pans it with the pointer, and with Alt down zooms each axis apart. 1, or 0 where the
// plot does not hold (skeletonview_graph.c)
int skeletonview_graph_dragged(const SkeletonviewCtx *args);
// The ruler, the names and the plot of the Graph drawn. The rows whose line is the line `lit` of the cursor stand on
// the hover's ground (skeletonview_graph.c)
void skeletonview_graph_draw(const SkeletonviewCtx *args);

#endif
