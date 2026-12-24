// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_preview.c: the preview's items drawn as the CLI lays them out, each type in the raster's own strokes. That is a
// run of text in its face and size, struck through or underlined by its flags. Also a box filled in its role and
// bordered in its stroke, a rule, a line segment and a picture. Last, a block that the cursor's line marks, outlined
// in the signal. Every color is a role that the palette gives. Every place is an unscaled pixel that the frame's scale
// lays out.
//
// A text set on pages draws as its pages on a desk, each white, at the zoom that fits a page's width to the rectangle.
// Its items draw in the ink that a printed page takes, and each run of text moves its pen at its exact size
#include "preview.h"

#include "../../../includes/arith/arith.h"
#include "../../cli/src/preview/latex_faces.h"
#include "../../cli/src/preview/latex_pictures.h"

// The changes of the LaTeX preview's faces that the glyphs drew from last. The glyphs are those of the one window
static unsigned int s_faces_changes;

typedef struct
{
    const GuiPreviewCfg *preview;
    const CliPreviewItem *item;
    const char *text;
    Rect place;
    Rect clip;
    Color color;
    unsigned int role;
    int pixels;
    int top;
    const CliPreviewPages *pages;
} PreviewCtx;

// `pixels` of the page at the frame's scale
EMBED_INLINE int preview_scaled(const PreviewCtx *args)
{
    return EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = args->pixels,
                      .scale = args->preview->frame->scale);
}

// the frame's pixels of one unit of the items: the pages' zoom at the frame's scale
EMBED_INLINE float preview_zoom(const PreviewCtx *args)
{
    const int scale = (args->preview->frame->scale > 0) ? args->preview->frame->scale : SCALE_ONE;
    return ((float)args->pages->zoom * (float)scale) / ((float)args->pages->unit * (float)SCALE_ONE);
}

// `pixels` of the items' unit across, from the rectangle's left, in the frame's pixels: past the pad, at the zoom, with
// no round
EMBED_INLINE float preview_across_exact(const PreviewCtx *args)
{
    const Rect rect = args->preview->frame->preview;
    return (float)rect.x +
           (float)EMBED_CALL(preview_scaled, PreviewCtx, .preview = args->preview, .pixels = args->pages->pad) +
           ((float)args->pixels * EMBED_CALL(preview_zoom, PreviewCtx, .preview = args->preview, .pages = args->pages));
}

// the place of preview_across_exact at the nearest pixel
EMBED_INLINE int preview_across(const PreviewCtx *args)
{
    // a place on the screen is far inside an int
    return (int)arith_round_f32(EMBED_CALL(preview_across_exact, PreviewCtx, .preview = args->preview,
                                           .pages = args->pages, .pixels = args->pixels));
}

// `pixels` of the items' unit down, under the top `top`, in the frame's pixels from the rectangle's top
EMBED_INLINE int preview_down(const PreviewCtx *args)
{
    const Rect rect = args->preview->frame->preview;
    const float place = (float)(args->pixels - args->top) *
                        EMBED_CALL(preview_zoom, PreviewCtx, .preview = args->preview, .pages = args->pages);
    return rect.y + (int)arith_round_f32(place);
}

// the palette's color of the role `role`, or its ink where the items are on pages or the role holds an ink
EMBED_INLINE Color preview_role_color(const PreviewCtx *args)
{
    if ((args->pages->pages != 0u) || ((args->role & CLI_PREVIEW_ROLE_INK) != 0u))
    {
        const unsigned int ink = EMBED_CALL(cli_preview_item.ink, CliPreviewItemCfg, .role = args->role);
        return FORMATS_RGB((ink >> 16u) & 0xffu, (ink >> 8u) & 0xffu, ink & 0xffu);
    }
    const Palette *const palette = args->preview->palette;
    switch (args->role)
    {
    case CLI_PREVIEW_ROLE_TEXT:
        return palette->text;
    case CLI_PREVIEW_ROLE_QUIET:
        return palette->text_2;
    case CLI_PREVIEW_ROLE_FAINT:
        return palette->text_3;
    case CLI_PREVIEW_ROLE_SIGNAL:
    case CLI_PREVIEW_ROLE_HERE:
        return palette->signal;
    case CLI_PREVIEW_ROLE_LINE:
        return palette->line;
    case CLI_PREVIEW_ROLE_CODE_GROUND:
        return palette->well;
    case CLI_PREVIEW_ROLE_LINK:
        return palette->link;
    default:
        return (args->role >= CLI_PREVIEW_ROLE_SLICE)
                   ? palette->mark[(args->role - CLI_PREVIEW_ROLE_SLICE) % WINDOW_MARKS]
                   : palette->text;
    }
}

// `place` filled in `color`, no further than `clip`
EMBED_INLINE void preview_fill(const PreviewCtx *args)
{
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->preview->raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->place, .other = args->clip),
               .color = args->color);
}

// the border of `place`, a pixel at the scale wide, in `color`, no further than `clip`
EMBED_INLINE void preview_border(const PreviewCtx *args)
{
    const Rect place = args->place;
    const int one = EMBED_CALL(preview_scaled, PreviewCtx, .preview = args->preview, .pixels = 1);
    const Rect edges[4] = {{place.x, place.y, place.width, one},
                           {place.x, place.y + place.height - one, place.width, one},
                           {place.x, place.y, one, place.height},
                           {place.x + place.width - one, place.y, one, place.height}};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        EMBED_CALL(preview_fill, PreviewCtx, .preview = args->preview, .place = edges[at], .clip = args->clip,
                   .color = args->color);
    }
}

// The faces of the pages and the math face let go where the LaTeX preview's plugin chose other files. That is, other
// files than those that the glyphs last drew from. The next run that takes one reads it again from the files now chosen
EMBED_INLINE void preview_faces_followed(const PreviewCtx *args)
{
    const unsigned int changes = latex_faces_changes();
    if (changes == s_faces_changes)
    {
        return;
    }
    s_faces_changes = changes;
    for (unsigned int face = FACE_SERIF; face < WINDOW_FACES; face += 1u)
    {
        EMBED_CALL(window_glyphs.face_free, GlyphsCfg, .glyphs = args->preview->glyphs, .face = face);
    }
    EMBED_CALL(window_glyphs.face_free, GlyphsCfg, .glyphs = args->preview->glyphs, .face = FACE_MATH);
}

// The face of the pages `face` read, with each face that it falls back to. Each reads once, at the first run that takes
// it. Bold italic falls back to the bold of its family, and each style to the regular. The serif falls back to the
// sans of the pages, and the sans to the interface face of its style
static void preview_page_faces_read(const PreviewCtx *args, unsigned int face)
{
    static const unsigned int s_heads[4] = {FACE_HEAD, FACE_HEAD_BOLD, FACE_HEAD_ITALIC, FACE_HEAD_BOLD_ITALIC};
    const unsigned int first = FACE_SERIF + (((face - FACE_SERIF) / 4u) * 4u);
    const unsigned int style = face - first;
    Glyphs *const glyphs = args->preview->glyphs;
    int had = EMBED_CALL(window_glyphs.styled_read, GlyphsCfg, .glyphs = glyphs, .face = face);
    if (style == 3u)
    {
        had = EMBED_CALL(window_glyphs.styled_read, GlyphsCfg, .glyphs = glyphs, .face = first + 1u) || had;
    }
    had = EMBED_CALL(window_glyphs.styled_read, GlyphsCfg, .glyphs = glyphs, .face = first) || had;
    if (had || (first == FACE_PAGE_CODE))
    {
        return;
    }
    if (first == FACE_SERIF)
    {
        preview_page_faces_read(args, FACE_PAGE_SANS + style);
        return;
    }
    (void)EMBED_CALL(window_glyphs.styled_read, GlyphsCfg, .glyphs = glyphs, .face = s_heads[style]);
    if (style == 3u)
    {
        (void)EMBED_CALL(window_glyphs.styled_read, GlyphsCfg, .glyphs = glyphs, .face = FACE_HEAD_BOLD);
    }
}

// a run of text drawn in its face and size on its line, its strike through the line's middle and its underline under
// the baseline
EMBED_INLINE void preview_text_draw(const PreviewCtx *args)
{
    const GuiPreviewCfg *const preview = args->preview;
    const CliPreviewItem *const item = args->item;
    const int bold = (item->flags & CLI_PREVIEW_BOLD) != 0u;
    const int italic = (item->flags & CLI_PREVIEW_ITALIC) != 0u;
    const unsigned int style = (bold ? 1u : 0u) + (italic ? 2u : 0u);
    unsigned int face = FACE_HEAD;
    const int math = item->face == CLI_PREVIEW_FACE_MATH;
    // a text set on pages is a LaTeX text, which draws in the files that the LaTeX preview measures with
    const int pages = args->pages->pages != 0u;
    if (pages || math)
    {
        preview_faces_followed(args);
    }
    if (math)
    {
        // the math face reads once, at the first run that takes it, and a run draws nothing without it
        if (!EMBED_CALL(window_glyphs.math_read, GlyphsCfg, .glyphs = preview->glyphs))
        {
            return;
        }
        face = FACE_MATH;
    }
    else if (item->face == CLI_PREVIEW_FACE_SYMBOL)
    {
        if (!EMBED_CALL(window_glyphs.symbol_read, GlyphsCfg, .glyphs = preview->glyphs))
        {
            return;
        }
        face = FACE_SYMBOL;
    }
    else if (pages || (item->face == CLI_PREVIEW_FACE_SERIF))
    {
        const unsigned int first = (item->face == CLI_PREVIEW_FACE_SERIF)  ? FACE_SERIF
                                   : (item->face == CLI_PREVIEW_FACE_CODE) ? FACE_PAGE_CODE
                                                                           : FACE_PAGE_SANS;
        face = first + style;
        preview_page_faces_read(args, face);
    }
    else if (item->face == CLI_PREVIEW_FACE_CODE)
    {
        const unsigned int plain = italic ? FACE_CODE_ITALIC : FACE_CODE;
        face = bold ? (italic ? FACE_CODE_BOLD_ITALIC : FACE_CODE_BOLD) : plain;
    }
    else
    {
        // a bold or an italic run reads its interface face once, at the first run that takes it
        const unsigned int plain = italic ? FACE_HEAD_ITALIC : FACE_HEAD;
        face = bold ? (italic ? FACE_HEAD_BOLD_ITALIC : FACE_HEAD_BOLD) : plain;
        if (face != FACE_HEAD)
        {
            (void)EMBED_CALL(window_glyphs.styled_read, GlyphsCfg, .glyphs = preview->glyphs, .face = face);
        }
    }
    // A run on a page draws each glyph at its exact size, at its place to a quarter of a pixel. Thus its glyphs stand
    // where the page puts them at any zoom. A text's size in pixels is a few dozen
    const int paged = args->pages->pages != 0u;
    const float pitch =
        (float)item->size * EMBED_CALL(preview_zoom, PreviewCtx, .preview = preview, .pages = args->pages);
    const int rounded = (int)arith_round_f32(pitch);
    const unsigned int size =
        paged ? (unsigned int)((rounded > 0) ? rounded : 1)
              : (unsigned int)EMBED_CALL(preview_scaled, PreviewCtx, .preview = preview, .pixels = (int)item->size);
    const Rect place = args->place;
    // a run on a page starts at its exact place, and the pixel grid moves none of its glyphs
    const float left = paged ? EMBED_CALL(preview_across_exact, PreviewCtx, .preview = preview, .pages = args->pages,
                                          .pixels = item->x)
                             : (float)place.x;
    const int foot = math || ((item->flags & CLI_PREVIEW_FOOT) != 0u);
    const int baseline = foot ? place.y + place.height
                              : EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = preview->glyphs,
                                           .face = face, .size = size, .top = place.y, .pixel_height = place.height);
    (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = preview->raster,
                     .glyphs = preview->glyphs, .face = face, .size = size, .x_f32 = left, .y = baseline,
                     .text = args->text, .length = item->length, .color = args->color, .clip = args->clip,
                     .pitch = paged ? pitch : 0.0f);
    const int one = EMBED_CALL(preview_scaled, PreviewCtx, .preview = preview, .pixels = 1);
    if ((item->flags & CLI_PREVIEW_STRIKE) != 0u)
    {
        EMBED_CALL(preview_fill, PreviewCtx, .preview = preview,
                   .place = (Rect){place.x, place.y + (place.height / 2), place.width, one}, .clip = args->clip,
                   .color = args->color);
    }
    if ((item->flags & CLI_PREVIEW_UNDERLINE) != 0u)
    {
        EMBED_CALL(preview_fill, PreviewCtx, .preview = preview,
                   .place = (Rect){place.x, baseline + (2 * one), place.width, one}, .clip = args->clip,
                   .color = args->color);
    }
}

// The picture whose file the item's text names, put on `place`, no further than `clip`. A file that does not read gives
// the border of its place
EMBED_INLINE void preview_picture_draw(const PreviewCtx *args)
{
    const GuiPreviewCfg *const preview = args->preview;
    Raster *const raster = preview->raster;
    const Rect place = args->place;
    // the sides of a raster are far inside an int
    const Rect whole = {0, 0, (int)raster->width, (int)raster->height};
    const Rect cut =
        EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .other = whole,
                   .one = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = place, .other = args->clip));
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = cut))
    {
        return;
    }
    char path[PATH_MAX_LEN];
    VerbaLinea line = {path, sizeof(path), 0ULL};
    (void)mmgr_line_put_n(&line, args->text, args->item->length);
    // a place with a part on the raster has a width and a height
    const Raster *const picture =
        (mmgr_line_finish(&line) != 0ULL)
            ? latex_picture_shown(path, args->item->page, (unsigned int)place.width, (unsigned int)place.height)
            : NULL;
    if (picture == NULL)
    {
        EMBED_CALL(preview_border, PreviewCtx, .preview = preview, .place = place, .clip = args->clip,
                   .color = args->color);
        return;
    }
    // a picture larger than its file shows each pixel with sharp sides, as the PDF does
    const unsigned int linear = (picture->width >= (unsigned int)place.width) ? 1u : 0u;
    // the part of the picture under the cut, in 16.16 of its pixels. A side of a picture is at most 16384 pixels
    const long long across = (long long)picture->width * 65536LL;
    const long long down = (long long)picture->height * 65536LL;
    const embed_i32 from_width = (embed_i32)((across * cut.width) / place.width);
    const embed_i32 from_height = (embed_i32)((down * cut.height) / place.height);
    (void)EMBED_CALL(raster_scale.stretched, RasterStretchedCfg, .target = raster, .source = picture,
                     .from_x = (embed_i32)((across * (cut.x - place.x)) / place.width),
                     .from_y = (embed_i32)((down * (cut.y - place.y)) / place.height),
                     .from_width = (from_width > 0) ? from_width : 1,
                     .from_height = (from_height > 0) ? from_height : 1, .place = cut, .linear = linear);
}

// the item drawn at `place` as its type, no further than `clip`
EMBED_INLINE void preview_item_draw(const PreviewCtx *args)
{
    const GuiPreviewCfg *const preview = args->preview;
    const CliPreviewItem *const item = args->item;
    const Color color =
        EMBED_CALL(preview_role_color, PreviewCtx, .preview = preview, .role = item->role, .pages = args->pages);
    switch (item->type)
    {
    case CLI_PREVIEW_ITEM_TEXT:
        EMBED_CALL(preview_text_draw, PreviewCtx, .preview = preview, .item = item, .text = args->text,
                   .place = args->place, .clip = args->clip, .color = color, .pages = args->pages);
        return;
    case CLI_PREVIEW_ITEM_BOX:
        if (item->role != CLI_PREVIEW_ROLE_NONE)
        {
            // a radius in pixels is a few
            EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = preview->raster,
                       .rect =
                           EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->place, .other = args->clip),
                       .radius = (unsigned int)EMBED_CALL(preview_scaled, PreviewCtx, .preview = preview,
                                                          .pixels = (int)item->radius),
                       .color = color);
        }
        if (item->stroke != CLI_PREVIEW_ROLE_NONE)
        {
            EMBED_CALL(preview_border, PreviewCtx, .preview = preview, .place = args->place, .clip = args->clip,
                       .color = EMBED_CALL(preview_role_color, PreviewCtx, .preview = preview, .role = item->stroke,
                                           .pages = args->pages));
        }
        return;
    case CLI_PREVIEW_ITEM_RULE: {
        // a rule thinner than a pixel at the zoom draws a pixel high, as a printed hairline shows
        const Rect place = args->place;
        const int one = EMBED_CALL(preview_scaled, PreviewCtx, .preview = preview, .pixels = 1);
        EMBED_CALL(preview_fill, PreviewCtx, .preview = preview,
                   .place = (Rect){place.x, place.y, (place.width > 0) ? place.width : one,
                                   (place.height > 0) ? place.height : one},
                   .clip = args->clip, .color = color);
        return;
    }
    case CLI_PREVIEW_ITEM_SEGMENT:
        EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = preview->raster, .x0 = args->place.x,
                   .y0 = args->place.y, .x1 = args->place.x + args->place.width,
                   .y1 = args->place.y + args->place.height, .color = color, .clip = args->clip);
        return;
    case CLI_PREVIEW_ITEM_PICTURE:
        EMBED_CALL(preview_picture_draw, PreviewCtx, .preview = preview, .item = item, .text = args->text,
                   .place = args->place, .clip = args->clip, .color = color);
        return;
    default:
        if ((item->flags & CLI_PREVIEW_HERE) != 0u)
        {
            const int out = EMBED_CALL(preview_scaled, PreviewCtx, .preview = preview, .pixels = GUI_PREVIEW_MARK_OUT);
            const Rect place = args->place;
            EMBED_CALL(preview_border, PreviewCtx, .preview = preview,
                       .place = (Rect){place.x - out, place.y - out, place.width + (2 * out), place.height + (2 * out)},
                       .clip = args->clip, .color = color);
        }
        return;
    }
}

// the scroll thumb at the rectangle's right, where the items pass the rectangle. Its height is the share of the items
// that the rectangle shows. Its top is the share of the way that the top came
EMBED_INLINE void preview_thumb_draw(const PreviewCtx *args)
{
    const GuiPreviewCfg *const preview = args->preview;
    const Rect rect = preview->frame->preview;
    const int extent =
        EMBED_CALL(preview_down, PreviewCtx, .preview = preview, .pages = args->pages,
                   .pixels = EMBED_CALL(cli_preview_item.extent, CliPreviewItemCfg, .at = 0u), .top = 0) -
        rect.y;
    if (extent <= rect.height)
    {
        return;
    }
    const int least = EMBED_CALL(preview_scaled, PreviewCtx, .preview = preview, .pixels = GUI_PREVIEW_THUMB_MIN);
    // a share of the rectangle's height is no taller than it, an int
    const int displayed = (int)(((long long)rect.height * (long long)rect.height) / (long long)extent);
    const int height = (displayed > least) ? displayed : least;
    const int top =
        EMBED_CALL(preview_down, PreviewCtx, .preview = preview, .pages = args->pages, .pixels = args->top, .top = 0) -
        rect.y;
    const int travel = rect.height - height;
    // the top came no further than the items less the rectangle. Thus its share of the travel is within it
    const int y = rect.y + (int)(((long long)travel * (long long)top) / (long long)(extent - rect.height));
    const int width = EMBED_CALL(preview_scaled, PreviewCtx, .preview = preview, .pixels = GUI_PREVIEW_THUMB);
    const int gap = EMBED_CALL(preview_scaled, PreviewCtx, .preview = preview, .pixels = GUI_PREVIEW_THUMB_GAP);
    EMBED_CALL(preview_fill, PreviewCtx, .preview = preview,
               .place = (Rect){rect.x + rect.width - width - gap, y, width, height}, .clip = rect,
               .color = preview->palette->map_slider);
}

void gui_preview_draw(const GuiPreviewCfg *args)
{
    const Rect rect = args->frame->preview;
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = rect))
    {
        return;
    }
    EMBED_CALL(preview_fill, PreviewCtx, .preview = args, .place = rect, .clip = rect,
               .color = args->palette->editor_background);
    CliPreviewPages pages = {0};
    EMBED_CALL(cli_preview_item.pages, CliPreviewItemCfg, .pages_out = &pages);
    const int top = EMBED_CALL(cli_preview_scroll.top, CliPreviewScrollCfg, .delta_px = 0);
    const int bottom = rect.y + rect.height;
    // each page in the rectangle drawn white on the desk, its edges at the zoom
    for (unsigned int page = 0u; page < pages.pages; page += 1u)
    {
        const int page_top = pages.page_gap + ((int)page * (pages.page_height + pages.page_gap));
        const int y =
            EMBED_CALL(preview_down, PreviewCtx, .preview = args, .pages = &pages, .pixels = page_top, .top = top);
        const int foot = EMBED_CALL(preview_down, PreviewCtx, .preview = args, .pages = &pages,
                                    .pixels = page_top + pages.page_height, .top = top);
        if ((foot <= rect.y) || (y >= bottom))
        {
            continue;
        }
        const int x = EMBED_CALL(preview_across, PreviewCtx, .preview = args, .pages = &pages, .pixels = 0);
        const int right =
            EMBED_CALL(preview_across, PreviewCtx, .preview = args, .pages = &pages, .pixels = pages.page_width);
        EMBED_CALL(preview_fill, PreviewCtx, .preview = args, .place = (Rect){x, y, right - x, foot - y}, .clip = rect,
                   .color = FORMATS_RGB(0xffu, 0xffu, 0xffu));
    }
    // the place at the rectangle's foot in the items' unit, far inside an int
    const int last =
        top + 1 +
        (int)((float)rect.height / EMBED_CALL(preview_zoom, PreviewCtx, .preview = args, .pages = &pages));
    const unsigned int end = EMBED_CALL(cli_preview_item.end, CliPreviewItemCfg, .top_px = last);
    for (unsigned int at = EMBED_CALL(cli_preview_item.first, CliPreviewItemCfg, .top_px = top); at < end; at += 1u)
    {
        const char *text = NULL;
        const CliPreviewItem *const item =
            EMBED_CALL(cli_preview_item.item, CliPreviewItemCfg, .at = at, .text_out = &text);
        const int x = EMBED_CALL(preview_across, PreviewCtx, .preview = args, .pages = &pages, .pixels = item->x);
        const int y =
            EMBED_CALL(preview_down, PreviewCtx, .preview = args, .pages = &pages, .pixels = item->y, .top = top);
        const Rect place = {
            x, y,
            EMBED_CALL(preview_across, PreviewCtx, .preview = args, .pages = &pages, .pixels = item->x + item->width) -
                x,
            EMBED_CALL(preview_down, PreviewCtx, .preview = args, .pages = &pages, .pixels = item->y + item->height,
                       .top = top) -
                y};
        if ((pages.pages == 0u) && (item->type == CLI_PREVIEW_ITEM_BLOCK) && (place.y >= bottom))
        {
            break;
        }
        EMBED_CALL(preview_item_draw, PreviewCtx, .preview = args, .item = item, .text = text, .place = place,
                   .clip = rect, .top = top, .pages = &pages);
    }
    EMBED_CALL(preview_thumb_draw, PreviewCtx, .preview = args, .top = top, .pages = &pages);
}

int gui_preview_wheel(const GuiPreviewCfg *args)
{
    return EMBED_CALL(cli_preview_scroll.by, CliPreviewScrollCfg, .delta_px = args->rows * GUI_PREVIEW_ROW);
}

unsigned int gui_preview_press(const GuiPreviewCfg *args)
{
    const Rect rect = args->frame->preview;
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = rect, .x = args->x, .y = args->y))
    {
        return CLI_PREVIEW_OPEN_NONE;
    }
    const int scale = (args->frame->scale > 0) ? args->frame->scale : SCALE_ONE;
    return EMBED_CALL(cli_preview_mark.press, CliPreviewMarkCfg, .x = ((args->x - rect.x) * SCALE_ONE) / scale,
                      .y = ((args->y - rect.y) * SCALE_ONE) / scale, .open_out = args->open_out);
}
