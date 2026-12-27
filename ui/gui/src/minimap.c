// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// minimap.c: the minimap part. The map's rows are the text's lines, two pixels each. Where the lines outnumber the
// rows, the line at its first row follows the view's top through the text. It stays put while the view does. Thus an
// edit that adds lines leaves the map where it was
#include "minimap.h"

#include "../../../includes/window/frame.h"

// the share of a bar's color positioned over the ground, 80%
#define MAP_BAR_ALPHA 0xccu

static GuiMinimap s_map;

void gui_minimap_init(const GuiMinimapCfg *args)
{
    (void)args;
    memor.set(&(MemoriaCfg){.dst = &s_map, .val = 0, .bytes = EMBED_SIZEOF(s_map)});
}

const GuiMinimap *gui_minimap_state(const GuiMinimapCfg *args)
{
    (void)args;
    return &s_map;
}

void gui_minimap_clear(const GuiMinimapCfg *args)
{
    (void)args;
    s_map.anchored = 0;
    s_map.dragging = 0;
}

void gui_minimap_lines_set(const GuiMinimapCfg *args)
{
    s_map.lines = args->lines;
}

int gui_minimap_drag_end(const GuiMinimapCfg *args)
{
    (void)args;
    if (!s_map.dragging)
    {
        return 0;
    }
    s_map.dragging = 0;
    return 1;
}

typedef struct
{
    int scale;
    float value;
    unsigned long long lines;
    Rect place;
    unsigned long long line;
    Raster *raster;
    const Palette *palette;
    const ViewFrame *editor;
    Rect clip;
    Color color;
} MinimapCtx;

// `place` filled with `color` no further than `clip`
EMBED_INLINE void map_fill(const MinimapCtx *args)
{
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->place, .other = args->clip),
               .color = args->color);
}
// a row's height in pixels at `scale`, one at the least
EMBED_INLINE int map_row_height(const MinimapCtx *args)
{
    int scale = args->scale;
    const int pixel_height =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_MAP_ROW, .scale = scale);
    return (pixel_height > 0) ? pixel_height : 1;
}

// `value` rounded to a line, no further than the text's first and last lines
EMBED_INLINE unsigned long long map_line_get(const MinimapCtx *args)
{
    const unsigned long long last = (args->lines != 0ULL) ? args->lines - 1ULL : 0ULL;
    if (args->value <= 0.0f)
    {
        return 0ULL;
    }
    // a line count's float is not negative here and rounds to a whole number
    const unsigned long long line = (unsigned long long)(args->value + 0.5f);
    return (line > last) ? last : line;
}

void gui_minimap_on_position(const GuiMinimapPositionCfg *args)
{
    int scale = args->scale;
    float on_screen = args->on_screen;
    GuiMapPosition *const at = &s_map.place;
    const int row_height = EMBED_CALL(map_row_height, MinimapCtx, .scale = scale);
    const int rows = args->place.height / row_height;
    const ViewFrame *const frame = EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame;
    const unsigned long long lines = (frame != EMBED_NULL) ? frame->lines : 0ULL;
    // the call counts the rows where there is capacity for them
    at->fit = (rows > 0) ? (unsigned int)rows : 1u;
    at->lines = lines;
    at->on_screen = on_screen;
    const float scrolled = (float)lines - on_screen;
    at->range = (scrolled > 1.0f) ? scrolled : 1.0f;
    const unsigned long long top = (frame != EMBED_NULL) ? frame->top : 0ULL;
    unsigned long long start = 0ULL;
    if (lines > (unsigned long long)at->fit)
    {
        const unsigned long long max = lines - (unsigned long long)at->fit;
        if (s_map.anchored && (s_map.anchor_top == top))
        {
            // the view has not moved since the map last was: the map is where it did beside it
            const long long saved = (long long)top - s_map.anchor_offset;
            start = (saved > 0LL) ? (unsigned long long)saved : 0ULL;
        }
        else
        {
            const float share = (float)top / at->range;
            start = (unsigned long long)((((share < 1.0f) ? share : 1.0f) * (float)max) + 0.5f);
        }
        start = (start > max) ? max : start;
    }
    at->start = start;
    s_map.anchored = 1;
    s_map.anchor_top = top;
    s_map.anchor_offset = (long long)top - (long long)start;
    // the slider's top is at or below the map's top, as the view's top is at or below the map's first line
    at->slider_top = (int)(top - start) * row_height;
    const int min = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_MAP_SLIDER_MIN, .scale = scale);
    const int pixel_height = (int)((on_screen * (float)row_height) + 0.5f);
    at->slider_height = (pixel_height > min) ? pixel_height : min;
}

int gui_minimap_span(const GuiMinimapFirstCfg *args)
{
    unsigned long long *first = args->first;
    unsigned long long *last = args->last;
    const GuiMapPosition *const at = &s_map.place;
    if (at->lines == 0ULL)
    {
        return 0;
    }
    const unsigned long long end = at->start + (unsigned long long)at->fit;
    *first = at->start;
    *last = ((end < at->lines) ? end : at->lines) - 1ULL;
    return 1;
}

// the map's pixel row of the text's `line` on the overview strip, which stands for the whole text
EMBED_INLINE int map_strip_y(const MinimapCtx *args)
{
    const unsigned long long last = (args->lines != 0ULL) ? args->lines - 1ULL : 0ULL;
    const unsigned long long displayed = (args->line > last) ? last : args->line;
    const float size = (args->lines > 1ULL) ? (float)args->lines : 1.0f;
    return args->place.y + (int)(((float)displayed / size) * (float)args->place.height);
}

// the overview strip drawn down the map's right edge: the editor's ground, the widget line along its left, the
// matches and the caret's line
EMBED_INLINE void map_strip_draw(const MinimapCtx *args)
{
    Raster *raster = args->raster;
    int scale = args->scale;
    const int side_menu_width =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_MAP_STRIP, .scale = scale);
    const int left = args->place.x + args->place.width - side_menu_width;
    const int inset = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = 4, .scale = scale);
    const int mark = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_MAP_MARK, .scale = scale);
    // a line's share of the strip, a mark's height at the least
    const int share =
        (int)((float)args->place.height / ((args->editor->lines > 1ULL) ? (float)args->editor->lines : 1.0f));
    const int pixel_height = (share > mark) ? share : mark;
    EMBED_CALL(map_fill, MinimapCtx, .raster = raster, .clip = args->clip,
               .place = (Rect){left, args->place.y, side_menu_width, args->place.height},
               .color = args->palette->editor_background);
    EMBED_CALL(map_fill, MinimapCtx, .raster = raster, .clip = args->clip,
               .place = (Rect){left, args->place.y,
                               EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = 1, .scale = scale),
                               args->place.height},
               .color = args->palette->widget_line);
    if (args->editor->find.open)
    {
        for (unsigned long long at = 0ULL; at < args->editor->matches; at += 1ULL)
        {
            EMBED_CALL(map_fill, MinimapCtx, .raster = raster, .clip = args->clip,
                       .place = (Rect){left + inset,
                                       EMBED_CALL(map_strip_y, MinimapCtx, .place = args->place,
                                                  .lines = args->editor->lines, .line = args->editor->match[at][0]),
                                       side_menu_width - inset, pixel_height},
                       .color = args->palette->map_match);
        }
    }
    EMBED_CALL(map_fill, MinimapCtx, .raster = raster, .clip = args->clip,
               .place = (Rect){left + inset,
                               EMBED_CALL(map_strip_y, MinimapCtx, .place = args->place, .lines = args->editor->lines,
                                          .line = args->editor->cursor.line),
                               side_menu_width - inset, mark},
               .color = args->palette->caret);
}

void gui_minimap_draw(const GuiMinimapPositionCfg *args)
{
    const Palette *palette = args->palette;
    const ViewFrame *const editor = EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame;
    int scale = args->scale;
    const Rect displayed = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->place, .other = args->clip);
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = displayed))
    {
        return;
    }
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster, .rect = displayed,
               .color = palette->editor_background);
    EMBED_CALL(map_fill, MinimapCtx, .raster = args->raster, .clip = displayed,
               .place = (Rect){args->place.x, args->place.y,
                               EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = 1, .scale = scale),
                               args->place.height},
               .color = palette->line);
    if ((editor == EMBED_NULL) || (editor->lines == 0ULL))
    {
        return;
    }
    EMBED_CALL(gui_minimap_position.place, GuiMinimapPositionCfg, .place = args->place, .scale = scale,
               .on_screen = args->on_screen);
    const GuiMapPosition *const at = &s_map.place;
    const int row_height = EMBED_CALL(map_row_height, MinimapCtx, .scale = scale);
    const int side_menu_width =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_MAP_STRIP, .scale = scale);
    const int margin = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_MAP_MARGIN, .scale = scale);
    const int cell = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_MAP_CHAR, .scale = scale);
    const int top_menu_height = ((row_height * 3) / 4 > 0) ? (row_height * 3) / 4 : 1;
    const Rect rows = EMBED_CALL(
        raster_one.rect_intersect, RasterOneCfg, .one = displayed,
        .other = (Rect){args->place.x, args->place.y, args->place.width - side_menu_width, args->place.height});
    const unsigned long long first = at->start;
    const unsigned long long reach = at->start + (unsigned long long)at->fit;
    const unsigned long long end = (reach < editor->lines) ? reach : editor->lines;
    // the selection's rows, its ends in order
    const int anchored = (editor->anchor.line < editor->cursor.line) ||
                         ((editor->anchor.line == editor->cursor.line) && (editor->anchor.col < editor->cursor.col));
    const Position selected_from = anchored ? editor->anchor : editor->cursor;
    const Position selected_to = anchored ? editor->cursor : editor->anchor;
    const int selected = (selected_from.line != selected_to.line) || (selected_from.col != selected_to.col);
    if (selected && (selected_to.line >= first) && (selected_from.line < end))
    {
        const unsigned long long top_row = (selected_from.line > first) ? selected_from.line : first;
        const unsigned long long bottom_row = (selected_to.line < end - 1ULL) ? selected_to.line : end - 1ULL;
        // the rows are within the map's, which an int counts
        EMBED_CALL(map_fill, MinimapCtx, .raster = args->raster, .clip = rows,
                   .place = (Rect){rows.x, args->place.y + ((int)(top_row - first) * row_height), rows.width,
                                   (int)(bottom_row - top_row + 1ULL) * row_height},
                   .color = palette->map_selection);
    }
    if (editor->find.open)
    {
        for (unsigned long long each = 0ULL; each < editor->matches; each += 1ULL)
        {
            const unsigned long long line = editor->match[each][0];
            if ((line >= first) && (line < end))
            {
                EMBED_CALL(
                    map_fill, MinimapCtx, .raster = args->raster, .clip = rows,
                    .place = (Rect){rows.x, args->place.y + ((int)(line - first) * row_height), rows.width, row_height},
                    .color = palette->map_match);
            }
        }
    }
    // Each line's bars, a line the map does not hold left as ground. A bar starts a cell past the bar before it at the
    // least. Thus a bar past the first GUI_MAP_WIDEST starts past the map's width
    DocumentMapBar read[GUI_MAP_WIDEST];
    for (unsigned long long line = first; s_map.lines && (line < end); line += 1ULL)
    {
        const unsigned int bars =
            view_map_line_bars(&(ViewMapCfg){.line = line, .capacity = GUI_MAP_WIDEST, .bars_out = read});
        const int y = args->place.y + ((int)(line - first) * row_height);
        for (unsigned int bar = 0u; bar < bars; bar += 1u)
        {
            const DocumentMapBar *const one = &read[bar];
            if (one->start >= GUI_MAP_WIDEST)
            {
                continue;
            }
            const unsigned int width =
                (one->start + one->width > GUI_MAP_WIDEST) ? GUI_MAP_WIDEST - one->start : one->width;
            const Color color =
                EMBED_CALL(gui_editor_palette.color, GuiEditorPaletteCfg, .palette = palette, .name = one->name);
            // the bars' cells are within the map's width, which an int counts
            EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
                       .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                          .one = (Rect){args->place.x + margin + ((int)one->start * cell), y,
                                                        (int)width * cell, top_menu_height},
                                          .other = rows),
                       .color = (color & 0x00ffffffu) | (MAP_BAR_ALPHA << 24u));
        }
    }
    EMBED_CALL(map_fill, MinimapCtx, .raster = args->raster, .clip = displayed,
               .place = (Rect){args->place.x, args->place.y + at->slider_top, args->place.width, at->slider_height},
               .color = s_map.dragging ? palette->map_slider_on : palette->map_slider);
    EMBED_CALL(map_strip_draw, MinimapCtx, .raster = args->raster, .palette = palette, .editor = editor,
               .place = args->place, .clip = displayed, .scale = scale);
}

int gui_minimap_press(const GuiMinimapPositionScaleCfg *args)
{
    int scale = args->scale;
    unsigned long long *top = args->top;
    const Rect displayed = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->place, .other = args->clip);
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = displayed, .x = args->x, .y = args->y) ||
        (EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame == EMBED_NULL) ||
        (EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame->lines == 0ULL))
    {
        return 0;
    }
    EMBED_CALL(gui_minimap_position.place, GuiMinimapPositionCfg, .place = args->place, .scale = scale,
               .on_screen = args->on_screen);
    const GuiMapPosition *const at = &s_map.place;
    const int local_y = args->y - args->place.y;
    const int side_menu_width =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_MAP_STRIP, .scale = scale);
    if (args->x >= args->place.x + args->place.width - side_menu_width)
    {
        // the strip stands for the whole text: the call centers the pressed part in the view
        const float share = (float)local_y / (float)args->place.height;
        *top = EMBED_CALL(map_line_get, MinimapCtx,
                          .value = (share * (float)EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame->lines) -
                                   (args->on_screen / 2.0f),
                          .lines = EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame->lines);
        return 1;
    }
    unsigned long long top_line = EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame->top;
    if ((local_y < at->slider_top) || (local_y > at->slider_top + at->slider_height))
    {
        const unsigned long long row =
            at->start + (unsigned long long)(local_y / EMBED_CALL(map_row_height, MinimapCtx, .scale = scale));
        top_line = EMBED_CALL(map_line_get, MinimapCtx, .value = (float)row - (args->on_screen / 2.0f),
                              .lines = EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame->lines);
    }
    *top = top_line;
    s_map.dragging = 1;
    s_map.drag_y = args->y;
    s_map.drag_top = top_line;
    return 1;
}

int gui_minimap_drag(const GuiMinimapPositionScaleCfg *args)
{
    unsigned long long *top = args->top;
    if (!s_map.dragging)
    {
        return 0;
    }
    const GuiMapPosition *const at = &s_map.place;
    // the slider's run down the map: the rows the map shows less the view's, in pixels
    const float displayed = ((unsigned long long)at->fit < at->lines) ? (float)at->fit : (float)at->lines;
    const float run = (displayed - at->on_screen) * (float)GUI_MAP_ROW;
    const float span = (run > 1.0f) ? run : 1.0f;
    const float moved = ((float)(args->y - s_map.drag_y) * at->range) / span;
    *top = EMBED_CALL(map_line_get, MinimapCtx, .value = (float)s_map.drag_top + moved, .lines = at->lines);
    return 1;
}
