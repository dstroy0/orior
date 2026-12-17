// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_preview.c: the preview's items drawn as the CLI lays them out, each type in the raster's own strokes. That is a
// run of text in its face and size, struck through or underlined by its flags. Also a box filled in its role and
// bordered in its stroke, a rule, a line segment, and an image. Last, a block that the cursor's line marks, outlined
// in the signal. Every color is a role that the palette gives. Every place is an unscaled pixel that the frame's scale
// lays out.
//
// A text set on pages draws as its pages on a desk, each white, at the zoom that fits a page's width to the rectangle.
// Its items draw in the ink that a printed page takes, and each run of text moves its pen at its exact size. The edge
// of the rectangle draws in the signal while the game of the preview has the focus
#include "preview.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/compositor/compositor.h"
#include "../../cli/src/preview/latex_faces.h"

// The changes of the LaTeX preview's faces that the glyphs drew from last. The glyphs are those of the one window
static unsigned int s_faces_changes;

typedef struct
{
    const GuiPreviewCfg *preview;
    const CliPreviewItem *item;
    const char *text;
    GuiRect place;
    GuiRect clip;
    GuiColor color;
    unsigned int role;
    int pixels;
    int top;
    const CliPreviewPages *pages;
} PreviewCtx;

// `pixels` of the page at the frame's scale
EMBED_INLINE int preview_scaled(const PreviewCtx *args)
{
    return EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = args->pixels,
                      .scale = args->preview->frame->scale);
}

// the frame's pixels of one unit of the items: the pages' zoom at the frame's scale
EMBED_INLINE float preview_zoom(const PreviewCtx *args)
{
    const int scale = (args->preview->frame->scale > 0) ? args->preview->frame->scale : GUI_SCALE_ONE;
    return ((float)args->pages->zoom * (float)scale) / ((float)args->pages->unit * (float)GUI_SCALE_ONE);
}

// `pixels` of the items' unit across, from the rectangle's left, in the frame's pixels: past the pad, at the zoom, with
// no round
EMBED_INLINE float preview_across_exact(const PreviewCtx *args)
{
    const GuiRect rect = args->preview->frame->preview;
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
    const GuiRect rect = args->preview->frame->preview;
    const float place = (float)(args->pixels - args->top) *
                        EMBED_CALL(preview_zoom, PreviewCtx, .preview = args->preview, .pages = args->pages);
    return rect.y + (int)arith_round_f32(place);
}

// the palette's color of the role `role`, or its ink where the items are on pages or the role holds an ink
EMBED_INLINE GuiColor preview_role_color(const PreviewCtx *args)
{
    if ((args->pages->pages != 0u) || ((args->role & CLI_PREVIEW_ROLE_INK) != 0u))
    {
        const unsigned int ink = EMBED_CALL(cli_preview_item.ink, CliPreviewItemCfg, .role = args->role);
        return GUI_RGB((ink >> 16u) & 0xffu, (ink >> 8u) & 0xffu, ink & 0xffu);
    }
    const GuiPalette *const palette = args->preview->palette;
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
        return (args->role >= CLI_PREVIEW_ROLE_SLICE) ? palette->mark[(args->role - CLI_PREVIEW_ROLE_SLICE) % GUI_MARKS]
                                                      : palette->text;
    }
}

// `place` filled in `color`, no further than `clip`
EMBED_INLINE void preview_fill(const PreviewCtx *args)
{
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = args->preview->raster,
               .rect =
                   EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->place, .other = args->clip),
               .color = args->color);
}

// the border of `place`, a pixel at the scale wide, in `color`, no further than `clip`
EMBED_INLINE void preview_border(const PreviewCtx *args)
{
    const GuiRect place = args->place;
    const int one = EMBED_CALL(preview_scaled, PreviewCtx, .preview = args->preview, .pixels = 1);
    const GuiRect edges[4] = {{place.x, place.y, place.width, one},
                              {place.x, place.y + place.height - one, place.width, one},
                              {place.x, place.y, one, place.height},
                              {place.x + place.width - one, place.y, one, place.height}};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        EMBED_CALL(preview_fill, PreviewCtx, .preview = args->preview, .place = edges[at], .clip = args->clip,
                   .color = args->color);
    }
}

// An image drawn into `place`, no further than `clip` and the clip of the raster. Each pixel takes the nearest pixel
// of its source. It goes over the raster as the compositor puts a pixel with its colors multiplied by its alpha. A row
// of the source reads once for each row that it gives, and the rows that it gives share one sample
EMBED_INLINE void preview_image_draw(const PreviewCtx *args)
{
    GuiRaster *const raster = args->preview->raster;
    CliPreviewImage source = {0};
    memor.cpy(&(MemoriaCfg){.dst = &source, .src = args->text, .bytes = sizeof(source)});
    GuiRect shown = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->place, .other = args->clip);
    shown = EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = raster->clip)
                ? shown
                : EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = shown, .other = raster->clip);
    if (EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = shown) || (source.width == 0u) ||
        (source.height == 0u))
    {
        return;
    }
    // the shown rectangle is inside the raster, and its sides are not negative
    const unsigned int across = (unsigned int)shown.width;
    GuiColor *const row =
        g_platform_guard->temporary_buf_alloc(((size_t)source.width + across) * sizeof(GuiColor), g_cli_preview_owner);
    if (row == NULL)
    {
        return;
    }
    GuiColor *const sample = row + source.width;
    const long long place_width = args->place.width;
    const long long place_height = args->place.height;
    unsigned int read = 0xffffffffu;
    for (int y = shown.y; y < shown.y + shown.height; y += 1)
    {
        // a place inside the item maps to a row of its source, far inside an unsigned int
        const unsigned int from =
            (unsigned int)(((long long)(y - args->place.y) * (long long)source.height) / place_height);
        if (from != read)
        {
            read = from;
            if (!EMBED_CALL(cli_preview_image.row, CliPreviewImageCfg, .page = source.page, .x = source.x,
                            .y = source.y + from, .width = source.width, .out = row))
            {
                break;
            }
            for (unsigned int x = 0u; x < across; x += 1u)
            {
                const long long inside = (long long)(shown.x - args->place.x) + (long long)x;
                sample[x] = row[(unsigned int)((inside * (long long)source.width) / place_width)];
            }
        }
        // the row is inside the raster, as the shown rectangle is
        EMBED_CALL(gui_compositor_blend.over, GuiCompositorOverCfg,
                   .target = &raster->pixels[((unsigned int)y * raster->width) + (unsigned int)shown.x],
                   .source = sample, .count = across);
    }
    g_platform_guard->buf_release(row, g_cli_preview_owner);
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
    for (unsigned int face = GUI_FACE_SERIF; face < GUI_FACES; face += 1u)
    {
        EMBED_CALL(gui_glyphs.face_free, GuiGlyphsCfg, .glyphs = args->preview->glyphs, .face = face);
    }
    EMBED_CALL(gui_glyphs.face_free, GuiGlyphsCfg, .glyphs = args->preview->glyphs, .face = GUI_FACE_MATH);
}

// The face of the pages `face` read, with each face that it falls back to. Each reads once, at the first run that takes
// it. Bold italic falls back to the bold of its family, and each style to the regular. The serif falls back to the
// sans of the pages, and the sans to the interface face of its style
static void preview_page_faces_read(const PreviewCtx *args, unsigned int face)
{
    static const unsigned int s_heads[4] = {GUI_FACE_HEAD, GUI_FACE_HEAD_BOLD, GUI_FACE_HEAD_ITALIC,
                                            GUI_FACE_HEAD_BOLD_ITALIC};
    const unsigned int first = GUI_FACE_SERIF + (((face - GUI_FACE_SERIF) / 4u) * 4u);
    const unsigned int style = face - first;
    GuiGlyphs *const glyphs = args->preview->glyphs;
    int had = EMBED_CALL(gui_glyphs.styled_read, GuiGlyphsCfg, .glyphs = glyphs, .face = face);
    if (style == 3u)
    {
        had = EMBED_CALL(gui_glyphs.styled_read, GuiGlyphsCfg, .glyphs = glyphs, .face = first + 1u) || had;
    }
    had = EMBED_CALL(gui_glyphs.styled_read, GuiGlyphsCfg, .glyphs = glyphs, .face = first) || had;
    if (had || (first == GUI_FACE_PAGE_CODE))
    {
        return;
    }
    if (first == GUI_FACE_SERIF)
    {
        preview_page_faces_read(args, GUI_FACE_PAGE_SANS + style);
        return;
    }
    (void)EMBED_CALL(gui_glyphs.styled_read, GuiGlyphsCfg, .glyphs = glyphs, .face = s_heads[style]);
    if (style == 3u)
    {
        (void)EMBED_CALL(gui_glyphs.styled_read, GuiGlyphsCfg, .glyphs = glyphs, .face = GUI_FACE_HEAD_BOLD);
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
    unsigned int face = GUI_FACE_HEAD;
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
        if (!EMBED_CALL(gui_glyphs.math_read, GuiGlyphsCfg, .glyphs = preview->glyphs))
        {
            return;
        }
        face = GUI_FACE_MATH;
    }
    else if (pages || (item->face == CLI_PREVIEW_FACE_SERIF))
    {
        const unsigned int first = (item->face == CLI_PREVIEW_FACE_SERIF)  ? GUI_FACE_SERIF
                                   : (item->face == CLI_PREVIEW_FACE_CODE) ? GUI_FACE_PAGE_CODE
                                                                           : GUI_FACE_PAGE_SANS;
        face = first + style;
        preview_page_faces_read(args, face);
    }
    else if (item->face == CLI_PREVIEW_FACE_CODE)
    {
        const unsigned int plain = italic ? GUI_FACE_CODE_ITALIC : GUI_FACE_CODE;
        face = bold ? (italic ? GUI_FACE_CODE_BOLD_ITALIC : GUI_FACE_CODE_BOLD) : plain;
    }
    else
    {
        // a bold or an italic run reads its interface face once, at the first run that takes it
        const unsigned int plain = italic ? GUI_FACE_HEAD_ITALIC : GUI_FACE_HEAD;
        face = bold ? (italic ? GUI_FACE_HEAD_BOLD_ITALIC : GUI_FACE_HEAD_BOLD) : plain;
        if (face != GUI_FACE_HEAD)
        {
            (void)EMBED_CALL(gui_glyphs.styled_read, GuiGlyphsCfg, .glyphs = preview->glyphs, .face = face);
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
    const GuiRect place = args->place;
    // a run on a page starts at its exact place, and the pixel grid moves none of its glyphs
    const float left = paged ? EMBED_CALL(preview_across_exact, PreviewCtx, .preview = preview, .pages = args->pages,
                                          .pixels = item->x)
                             : (float)place.x;
    const int foot = math || ((item->flags & CLI_PREVIEW_FOOT) != 0u);
    const int baseline = foot ? place.y + place.height
                              : EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = preview->glyphs,
                                           .face = face, .size = size, .top = place.y, .pixel_height = place.height);
    (void)EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = preview->raster,
                     .glyphs = preview->glyphs, .face = face, .size = size, .x_f32 = left, .y = baseline,
                     .text = args->text, .length = item->length, .color = args->color, .clip = args->clip,
                     .pitch = paged ? pitch : 0.0f);
    const int one = EMBED_CALL(preview_scaled, PreviewCtx, .preview = preview, .pixels = 1);
    if ((item->flags & CLI_PREVIEW_STRIKE) != 0u)
    {
        EMBED_CALL(preview_fill, PreviewCtx, .preview = preview,
                   .place = (GuiRect){place.x, place.y + (place.height / 2), place.width, one}, .clip = args->clip,
                   .color = args->color);
    }
    if ((item->flags & CLI_PREVIEW_UNDERLINE) != 0u)
    {
        EMBED_CALL(preview_fill, PreviewCtx, .preview = preview,
                   .place = (GuiRect){place.x, baseline + (2 * one), place.width, one}, .clip = args->clip,
                   .color = args->color);
    }
}

// the item drawn at `place` as its type, no further than `clip`
EMBED_INLINE void preview_item_draw(const PreviewCtx *args)
{
    const GuiPreviewCfg *const preview = args->preview;
    const CliPreviewItem *const item = args->item;
    const GuiColor color =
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
            EMBED_CALL(gui_raster_rect_color.round, GuiRasterRectColorCfg, .raster = preview->raster,
                       .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->place,
                                          .other = args->clip),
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
        const GuiRect place = args->place;
        const int one = EMBED_CALL(preview_scaled, PreviewCtx, .preview = preview, .pixels = 1);
        EMBED_CALL(preview_fill, PreviewCtx, .preview = preview,
                   .place = (GuiRect){place.x, place.y, (place.width > 0) ? place.width : one,
                                      (place.height > 0) ? place.height : one},
                   .clip = args->clip, .color = color);
        return;
    }
    case CLI_PREVIEW_ITEM_IMAGE:
        EMBED_CALL(preview_image_draw, PreviewCtx, .preview = preview, .text = args->text, .place = args->place,
                   .clip = args->clip);
        return;
    case CLI_PREVIEW_ITEM_SEGMENT:
        EMBED_CALL(gui_raster_color_x_0.line, GuiRasterColorX0Cfg, .raster = preview->raster, .x0 = args->place.x,
                   .y0 = args->place.y, .x1 = args->place.x + args->place.width,
                   .y1 = args->place.y + args->place.height, .color = color, .clip = args->clip);
        return;
    default:
        if ((item->flags & CLI_PREVIEW_HERE) != 0u)
        {
            const int out = EMBED_CALL(preview_scaled, PreviewCtx, .preview = preview, .pixels = GUI_PREVIEW_MARK_OUT);
            const GuiRect place = args->place;
            EMBED_CALL(preview_border, PreviewCtx, .preview = preview,
                       .place =
                           (GuiRect){place.x - out, place.y - out, place.width + (2 * out), place.height + (2 * out)},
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
    const GuiRect rect = preview->frame->preview;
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
               .place = (GuiRect){rect.x + rect.width - width - gap, y, width, height}, .clip = rect,
               .color = preview->palette->map_slider);
}

void gui_preview_draw(const GuiPreviewCfg *args)
{
    const GuiRect rect = args->frame->preview;
    if (EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = rect))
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
        EMBED_CALL(preview_fill, PreviewCtx, .preview = args, .place = (GuiRect){x, y, right - x, foot - y},
                   .clip = rect, .color = GUI_RGB(0xffu, 0xffu, 0xffu));
    }
    const unsigned int count = EMBED_CALL(cli_preview_item.count, CliPreviewItemCfg, .at = 0u);
    for (unsigned int at = EMBED_CALL(cli_preview_item.first, CliPreviewItemCfg, .top_px = top); at < count; at += 1u)
    {
        const char *text = NULL;
        const CliPreviewItem *const item =
            EMBED_CALL(cli_preview_item.item, CliPreviewItemCfg, .at = at, .text_out = &text);
        const int x = EMBED_CALL(preview_across, PreviewCtx, .preview = args, .pages = &pages, .pixels = item->x);
        const int y =
            EMBED_CALL(preview_down, PreviewCtx, .preview = args, .pages = &pages, .pixels = item->y, .top = top);
        const GuiRect place = {
            x, y,
            EMBED_CALL(preview_across, PreviewCtx, .preview = args, .pages = &pages, .pixels = item->x + item->width) -
                x,
            EMBED_CALL(preview_down, PreviewCtx, .preview = args, .pages = &pages, .pixels = item->y + item->height,
                       .top = top) -
                y};
        if ((item->type == CLI_PREVIEW_ITEM_BLOCK) && (place.y >= bottom))
        {
            break;
        }
        EMBED_CALL(preview_item_draw, PreviewCtx, .preview = args, .item = item, .text = text, .place = place,
                   .clip = rect, .top = top, .pages = &pages);
    }
    EMBED_CALL(preview_thumb_draw, PreviewCtx, .preview = args, .top = top, .pages = &pages);
    // the edge of the rectangle in the signal while the game of the preview has the focus, and thus each key
    if (EMBED_CALL(cli_preview_game.focused, CliPreviewGameCfg, .focused = 0))
    {
        EMBED_CALL(preview_border, PreviewCtx, .preview = args, .place = rect, .clip = rect,
                   .color = args->palette->signal);
    }
}

int gui_preview_wheel(const GuiPreviewCfg *args)
{
    return EMBED_CALL(cli_preview_scroll.by, CliPreviewScrollCfg, .delta_px = args->rows * GUI_PREVIEW_ROW);
}

unsigned int gui_preview_press(const GuiPreviewCfg *args)
{
    const GuiRect rect = args->frame->preview;
    if (!EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = rect, .x = args->x, .y = args->y))
    {
        return CLI_PREVIEW_OPEN_NONE;
    }
    const int scale = (args->frame->scale > 0) ? args->frame->scale : GUI_SCALE_ONE;
    return EMBED_CALL(cli_preview_mark.press, CliPreviewMarkCfg, .x = ((args->x - rect.x) * GUI_SCALE_ONE) / scale,
                      .y = ((args->y - rect.y) * GUI_SCALE_ONE) / scale, .open_out = args->open_out);
}

int gui_preview_drag(const GuiPreviewCfg *args)
{
    const GuiRect rect = args->frame->preview;
    const int scale = (args->frame->scale > 0) ? args->frame->scale : GUI_SCALE_ONE;
    return EMBED_CALL(cli_preview_mark.drag, CliPreviewMarkCfg, .x = ((args->x - rect.x) * GUI_SCALE_ONE) / scale,
                      .y = ((args->y - rect.y) * GUI_SCALE_ONE) / scale);
}
