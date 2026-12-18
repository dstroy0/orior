// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_internal.h: the layout of the skeleton editor and the helpers that its two files share. The layout and
// the input are in skeletonview.c, and the draw is in skeletonview_draw.c
#ifndef GUI_WINDOW_SKELETONVIEW_INTERNAL_H
#define GUI_WINDOW_SKELETONVIEW_INTERNAL_H
#include "skeletonview.h"

#include "../../cli/src/skeleton/skeleton_editor.h"

_Static_assert(GUI_SKELETONVIEW_CONTROLS == CLI_SKELETON_EDITOR_CONTROLS,
               "the view shows each control of the playback of the editor");

// the words of the toolbar, the words of the mode switch, and the names of the icons of the controls of the playback
extern const char *const gui_skeletonview_words[GUI_SKELETONVIEW_WORDS];
extern const char *const gui_skeletonview_modes[GUI_SKELETONVIEW_MODES];
extern const char *const gui_skeletonview_icons[GUI_SKELETONVIEW_CONTROLS];

// The view laid out: the toolbar at the foot, each of its words, and the viewport over it. Then the box of the frame
// in the viewport and the pixels of one unit of the pose. The box is empty where nothing shows a frame. Then come the
// tree at the right, the height of its row, and the first row on show.
//
// Last come the words of the mode switch at the top left of the viewport, and the Dopesheet at the foot with its
// controls. The Dopesheet is empty in setup mode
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

#endif
