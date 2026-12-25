// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// suggest.c: the completion panel, its rows as the panels over the editor rank them, read where they are
#include "suggest.h"

#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/frame.h"

// The completion of the program. It keeps the rows that the panels gave last, and the panel shown (NULL for none).
// It also keeps the rectangles of the list, its rows and the detail pane that the call drew last
typedef struct
{
    CompletionPanel held;
    const CompletionPanel *panel;
    Rect rect;
    Rect list;
    Rect detail;
} GuiSuggest;

static GuiSuggest s_suggest;

void gui_suggest_init(const GuiSuggestCfg *args)
{
    (void)args;
    memor.set(&(MemoriaCfg){.dst = &s_suggest, .val = 0, .bytes = sizeof(s_suggest)});
}

int gui_suggest_take(const GuiSuggestCfg *args)
{
    (void)args;
    s_suggest.panel = servers_panels_completion(&(ServersPanelsCfg){.panel = &s_suggest.held}) ? &s_suggest.held : NULL;
    return s_suggest.panel != NULL;
}

void gui_suggest_end(const GuiSuggestCfg *args)
{
    (void)args;
    s_suggest.panel = NULL;
}

const CompletionPanel *gui_suggest_shown(const GuiSuggestCfg *args)
{
    (void)args;
    return s_suggest.panel;
}

void gui_suggest_box_clear(const GuiSuggestCfg *args)
{
    (void)args;
    s_suggest.rect = (Rect){0, 0, 0, 0};
    s_suggest.list = (Rect){0, 0, 0, 0};
}

int gui_suggest_meets(const GuiSuggestCfg *args)
{
    return (s_suggest.panel != NULL) && !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg,
                                                    .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                                                       .one = s_suggest.rect, .other = args->rect));
}

typedef struct
{
    unsigned long long length;
    const Palette *palette;
    const char *type;
} SuggestCtx;

int gui_suggest_holds(const GuiSuggestCfg *args)
{
    return (s_suggest.panel != NULL) &&
           EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = s_suggest.rect, .x = args->x, .y = args->y);
}

int gui_suggest_row_at(const GuiSuggestCfg *args)
{
    const CompletionPanel *const panel = s_suggest.panel;
    const Rect list = s_suggest.list;
    if ((panel == NULL) || (panel->rows == 0u) || (list.height <= 0) ||
        !EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = list, .x = args->x, .y = args->y))
    {
        return 0;
    }
    // the list's height is a row for each row displayed, and a pixel inside the list is on a row that is not negative
    const int row_height = list.height / (int)panel->rows;
    const int row = (row_height > 0) ? (args->y - list.y) / row_height : 0;
    if ((unsigned int)row >= panel->rows)
    {
        return 0;
    }
    *args->at = panel->first + (unsigned int)row;
    return 1;
}

// the color of a type's mark: the token colors the page gives each type
EMBED_INLINE Color suggest_type_color(const SuggestCtx *args)
{
    const Palette *palette = args->palette;
    const char *type = args->type;
    unsigned long long length = args->length;
    static const struct
    {
        const char *type;
        const char *token;
    } s_marks[] = {{"type", "type"},           {"class", "type"},         {"state", "type"},
                   {"function", "predefined"}, {"method", "predefined"},  {"operator", "predefined"},
                   {"field", "attribute"},     {"property", "attribute"}, {"variable", "variable"},
                   {"parameter", "variable"},  {"local", "variable"},     {"constant", "number"},
                   {"snippet", "string"},      {"module", "tag"}};
    for (unsigned int at = 0u; at < sizeof(s_marks) / sizeof(s_marks[0]); at += 1u)
    {
        const unsigned long long known = cellul.len(&(CatenaFinitaCfg){.src = s_marks[at].type, .cap = 32ULL});
        if ((known == length) &&
            (memor.cmp(&(MemoriaCfg){.src = s_marks[at].type, .other = type, .bytes = length}) == 0))
        {
            const char *const token = s_marks[at].token;
            return EMBED_CALL(palette_length.token, PaletteLengthCfg, .palette = palette, .name_read = token,
                              .length = cellul.len(&(CatenaFinitaCfg){.src = token, .cap = 32ULL}));
        }
    }
    return EMBED_CALL(palette_length.token, PaletteLengthCfg, .palette = palette, .name_read = "keyword",
                      .length = 7ULL);
}

void gui_suggest_draw(const GuiSuggestRasterCfg *args)
{
    Raster *raster = args->raster;
    const Palette *palette = args->palette;
    Rect anchor = args->anchor;
    Rect bounds = args->bounds;
    int scale = args->scale;
    const CompletionPanel *const panel = s_suggest.panel;
    if ((panel == NULL) || (panel->rows == 0u))
    {
        return;
    }
    const unsigned int size =
        (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = PANEL_CODE_SIZE, .scale = scale);
    const int row_height =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_SUGGEST_ROW, .scale = scale);
    const int pad_x =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_SUGGEST_PAD_X, .scale = scale);
    const int pad_y =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_SUGGEST_PAD_Y, .scale = scale);
    const int gap = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_SUGGEST_GAP, .scale = scale);
    const int mark = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_SUGGEST_TYPE, .scale = scale);
    const unsigned int rows = panel->rows;
    // the list's width is its widest row's, between the least and the max
    float widest = 0.0f;
    for (unsigned int row = 0u; row < rows; row += 1u)
    {
        CompletionRow read = {"", 0ULL, "", "", 0ULL, 0u};
        (void)servers_panels_completion_row(&(ServersPanelsCfg){.row = row, .out = &read});
        const CompletionRow *const item = &read;
        float pixel_width = EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .face = FACE_CODE, .size = size,
                                       .text = item->label, .length = item->label_length);
        if (item->detail_length > 0ULL)
        {
            pixel_width += (float)gap + EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .face = FACE_CODE,
                                                   .size = size, .text = item->detail, .length = item->detail_length);
        }
        widest = (pixel_width > widest) ? pixel_width : widest;
    }
    int list_width = (int)(widest + 0.5f) + (2 * pad_x) + mark + gap;
    const int min = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_SUGGEST_MIN, .scale = scale);
    const int max = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_SUGGEST_MAX, .scale = scale);
    if (list_width < min)
    {
        list_width = min;
    }
    else if (list_width > max)
    {
        list_width = max;
    }
    // the rows are few: their height is far inside what an int represents
    const int list_height = ((int)rows * row_height) + (2 * pad_y);
    // the row chosen is always among the rows displayed
    CompletionRow chosen_row = {"", 0ULL, "", "", 0ULL, 0u};
    (void)servers_panels_completion_row(&(ServersPanelsCfg){.row = panel->chosen - panel->first, .out = &chosen_row});
    const CompletionRow *const chosen = &chosen_row;
    const int detailed = chosen->detail_length > 0ULL;
    const int detail_width =
        detailed ? EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_SUGGEST_DETAIL, .scale = scale)
                 : 0;
    int pixel_width = list_width + detail_width;
    pixel_width = (pixel_width > bounds.width) ? bounds.width : pixel_width;
    s_suggest.rect = EMBED_CALL(
        panel_width.place, PanelWidthCfg, .anchor = anchor, .pixel_width = pixel_width, .pixel_height = list_height,
        .back = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_SUGGEST_BACK, .scale = scale),
        .bounds = bounds, .above = 0, .scale = scale);
    s_suggest.list = (Rect){s_suggest.rect.x, s_suggest.rect.y + pad_y, list_width, (int)rows * row_height};
    s_suggest.detail =
        detailed ? (Rect){s_suggest.rect.x + list_width, s_suggest.rect.y, pixel_width - list_width, list_height}
                 : (Rect){0, 0, 0, 0};
    EMBED_CALL(window_panel.box_draw, PanelCfg, .raster = raster, .palette = palette, .rect = s_suggest.rect,
               .scale = scale);
    const Rect clip = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = s_suggest.rect, .other = bounds);
    const int baseline = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .face = FACE_CODE, .size = size, .top = 0,
                                    .pixel_height = row_height);
    for (unsigned int row = 0u; row < rows; row += 1u)
    {
        const unsigned int at = panel->first + row;
        CompletionRow read = {"", 0ULL, "", "", 0ULL, 0u};
        (void)servers_panels_completion_row(&(ServersPanelsCfg){.row = row, .out = &read});
        const CompletionRow *const item = &read;
        const Rect row_rect = {s_suggest.list.x, s_suggest.list.y + ((int)row * row_height), list_width, row_height};
        if (at == panel->chosen)
        {
            EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster,
                       .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = row_rect, .other = clip),
                       .color = palette->selection);
        }
        const Rect mark_rect = {row_rect.x + pad_x, row_rect.y + ((row_height - mark) / 2), mark, mark};
        EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = raster,
                   .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = mark_rect, .other = clip),
                   .radius =
                       (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = 2, .scale = scale),
                   .color = EMBED_CALL(suggest_type_color, SuggestCtx, .palette = palette, .type = item->type,
                                       .length = cellul.len(&(CatenaFinitaCfg){.src = item->type, .cap = POOL_BYTES})));
        const Rect text_clip =
            EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                       .one = (Rect){row_rect.x, row_rect.y, list_width - pad_x, row_height}, .other = clip);
        float x = (float)(row_rect.x + pad_x + mark + gap);
        const char *const label = item->label;
        const unsigned long long typed = item->marked;
        if (typed != 0ULL)
        {
            x = EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = raster, .face = FACE_CODE_BOLD,
                           .size = size, .x_f32 = x, .y = row_rect.y + baseline, .text = label, .length = typed,
                           .color = palette->signal, .clip = text_clip);
            x = EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = raster, .face = FACE_CODE,
                           .size = size, .x_f32 = x, .y = row_rect.y + baseline, .text = label + typed,
                           .length = item->label_length - typed, .color = palette->text, .clip = text_clip);
        }
        else
        {
            x = EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = raster, .face = FACE_CODE,
                           .size = size, .x_f32 = x, .y = row_rect.y + baseline, .text = label,
                           .length = item->label_length, .color = palette->text, .clip = text_clip);
        }
        if (item->detail_length > 0ULL)
        {
            const float detail_width_text =
                EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .face = FACE_CODE, .size = size,
                           .text = item->detail, .length = item->detail_length);
            float detail_x = (float)(row_rect.x + list_width - pad_x) - detail_width_text;
            detail_x = (detail_x < x + (float)gap) ? x + (float)gap : detail_x;
            (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = raster, .face = FACE_CODE,
                             .size = size, .x_f32 = detail_x, .y = row_rect.y + baseline, .text = item->detail,
                             .length = item->detail_length, .color = palette->text_3, .clip = text_clip);
        }
    }
    if (detailed)
    {
        const int line = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = 1, .scale = scale);
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster,
                   .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                      .one = (Rect){s_suggest.detail.x, s_suggest.detail.y + line, line,
                                                    s_suggest.detail.height - (2 * line)},
                                      .other = clip),
                   .color = palette->widget_line);
        const int detail_pad_x =
            EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_SUGGEST_DETAIL_PAD_X, .scale = scale);
        const int detail_pad_y =
            EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_SUGGEST_DETAIL_PAD_Y, .scale = scale);
        // the detail goes in as code, the panel's inline code, inside one pair of backticks
        char fenced[PANEL_RUN + 2u];
        VerbaLinea text = {fenced, sizeof(fenced), 0ULL};
        mmgr_line_ch(&text, '`');
        mmgr_line_put_n(&text, chosen->detail, (chosen->detail_length < PANEL_RUN) ? chosen->detail_length : PANEL_RUN);
        mmgr_line_ch(&text, '`');
        const Rect detail_clip = EMBED_CALL(
            raster_one.rect_intersect, RasterOneCfg,
            .one = (Rect){s_suggest.detail.x + detail_pad_x, s_suggest.detail.y + detail_pad_y,
                          s_suggest.detail.width - (2 * detail_pad_x), s_suggest.detail.height - (2 * detail_pad_y)},
            .other = clip);
        (void)EMBED_CALL(panel_raster.markdown, PanelRasterCfg, .raster = raster, .palette = palette, .text = fenced,
                         .length = mmgr_line_ok(&text) ? text.at : 0ULL, .x = s_suggest.detail.x + detail_pad_x,
                         .y = s_suggest.detail.y + detail_pad_y,
                         .pixel_width = s_suggest.detail.width - (2 * detail_pad_x), .scale = scale,
                         .clip = detail_clip);
    }
}
