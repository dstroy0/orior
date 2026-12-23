// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_inspector.c: the inspector of the game view (gameview_inspector.h). The rows copy the fields of the print
// form (printform.c), and the arrow of a head is that of the panes of tabvla (ui/gui/src/pane.h)
#include "gameview_inspector.h"
#include "../../gui/src/pane.h"
#include "../game/game_sections.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "gameview.h"

// the width of the box of an arrow, in unscaled pixels
#define GAMEVIEW_INSPECTOR_TWISTY 16

// the first line of the inspector that shows, as the wheel moved it
static unsigned int s_top;

int gameview_scaled(const WorkCfg *args, int pixels)
{
    return EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = pixels, .scale = args->frame->scale);
}

// the text size at the frame's scale
static unsigned int inspector_size(const WorkCfg *args)
{
    // a text size is far inside an int and stays positive at any scale
    return (unsigned int)gameview_scaled(args, (int)R2D_GAMEVIEW_TEXT_SIZE);
}

int gameview_row_height(const WorkCfg *args)
{
    // a text size is far inside an int
    return (int)inspector_size(args) * 2;
}

// the text of gameview_text_draw in the face `face`
static void inspector_text_draw(const WorkCfg *args, Rect line, const char *text, unsigned long long length,
                                Color color, Rect clip, unsigned int face)
{
    const unsigned int size = inspector_size(args);
    (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = args->raster, .glyphs = args->glyphs,
                     .face = face, .size = size, .x_f32 = (float)line.x,
                     .y = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = args->glyphs, .face = face,
                                     .size = size, .top = line.y, .pixel_height = line.height),
                     .text = text, .length = length, .color = color,
                     .clip = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = line, .other = clip));
}

void gameview_text_draw(const WorkCfg *args, Rect line, const char *text, unsigned long long length, Color color,
                        Rect clip)
{
    inspector_text_draw(args, line, text, length, color, clip, FACE_HEAD);
}

void gameview_bold_draw(const WorkCfg *args, Rect line, const char *text, unsigned long long length, Color color,
                        Rect clip)
{
    // the read looks for the face once. With no such face the draw takes the plain one
    (void)EMBED_CALL(window_glyphs.styled_read, GlyphsCfg, .glyphs = args->glyphs, .face = FACE_HEAD_BOLD);
    inspector_text_draw(args, line, text, length, color, clip, FACE_HEAD_BOLD);
}

// the room of the lines in the panel `body`, inside the pad
static Rect inspector_room(const WorkCfg *args, Rect body)
{
    const int pad = gameview_scaled(args, R2D_GAMEVIEW_PAD);
    return (Rect){body.x + pad, body.y + pad, body.width - (2 * pad), body.height - (2 * pad)};
}

// the lines that the height of `room` holds, with a line kept at its foot for the refusal of the field
static unsigned int inspector_held(const WorkCfg *args, Rect room)
{
    const int lines = (room.height / gameview_row_height(args)) - 1;
    // a count of lines is far inside an unsigned int
    return (lines > 0) ? (unsigned int)lines : 0u;
}

// 1 where the light batches or the 2D profiler are open, whose rows stand in no section
static int inspector_listed(const R2dGameEditorShown *shown)
{
    return (shown->batching != 0u) || (shown->profiling != 0u);
}

// the count of the lines of the inspector
static unsigned int inspector_lines(const R2dGameEditorShown *shown)
{
    return inspector_listed(shown) ? shown->rows : EMBED_CALL(r2d_game_sections.lines, R2dGameSectionsCfg, .at = 0u);
}

// the line of the inspector at the place `at` into `line`. 1, or 0 past them
static int inspector_line(const R2dGameEditorShown *shown, unsigned int at, R2dGameSectionLine *line)
{
    if (inspector_listed(shown))
    {
        *line = (R2dGameSectionLine){.index = at};
        return at < shown->rows;
    }
    return EMBED_CALL(r2d_game_sections.line, R2dGameSectionsCfg, .at = at, .line_out = line);
}

// The head of a section at `line`, on the ground of the header row of a table: its arrow, then its text
static void inspector_head_draw(const WorkCfg *args, Rect line, const R2dGameSectionLine *head)
{
    const int side = gameview_scaled(args, GUI_PANE_ARROW);
    const int twisty = gameview_scaled(args, GAMEVIEW_INSPECTOR_TWISTY);
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = line, .other = args->rect),
               .color = args->palette->table_head);
    EMBED_CALL(gui_pane.arrow_draw, GuiPaneCfg, .raster = args->raster, .x = line.x + ((twisty - side) / 2),
               .y = line.y + ((line.height - side) / 2), .side = side, .open = head->closed == 0u,
               .color = args->palette->text_2, .clip = args->rect);
    const Rect text = {line.x + twisty, line.y, line.width - twisty, line.height};
    gameview_text_draw(args, text, head->text, head->length, args->palette->text, text);
}

void gameview_field_draw(const WorkCfg *args, Rect value, const R2dGameEditorShown *shown)
{
    const Palette *const palette = args->palette;
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = value, .other = args->rect),
               .color = palette->selection);
    gameview_text_draw(args, value, shown->field, shown->field_length, palette->editor_text, value);
    const float width =
        EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .glyphs = args->glyphs, .face = FACE_HEAD,
                   .size = inspector_size(args), .text = shown->field, .length = shown->field_length);
    // the width of a field is far inside the view, and so inside an int
    const Rect caret = {value.x + (int)width, value.y + (value.height / 6), 1, (value.height * 2) / 3};
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = caret, .other = value),
               .color = palette->caret);
}

// One row of the inspector at `line`. The key stands at the left in the quiet color, and
// `step` pixels further in under a head. The value stands at the right,
// in the signal color where it is a refusal. The row of the edit shows the field on the ground of a selection, with
// the caret after its last character.
//
// The name of a light batch takes the signal color. A lamp that a batch beside its batch lacks takes the link color.
// The row of the selected lamp, or of the chart of the 2D profiler, stands on the ground of a selection
static void inspector_row_draw(const WorkCfg *args, Rect line, int step, unsigned int index,
                               const R2dGameEditorShown *shown)
{
    R2dGameEditorRow row;
    if (EMBED_CALL(r2d_game_editor.inspected, R2dGameEditorCfg, .index = index, .row_out = &row) == 0)
    {
        return;
    }
    const Palette *const palette = args->palette;
    if (row.kind != R2D_GAME_EDITOR_ROW_KEY)
    {
        const int apart = (line.width * 2) / 5;
        const Rect name = {line.x, line.y, apart, line.height};
        const Rect counts = {line.x + apart, line.y, line.width - apart, line.height};
        if ((index == shown->batch_row) || (index == shown->profile_row))
        {
            EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
                       .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = line, .other = args->rect),
                       .color = palette->selection);
        }
        const Color color = (row.kind == R2D_GAME_EDITOR_ROW_PARTS) ? palette->link : palette->text;
        gameview_text_draw(args, name, row.key,
                           EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = row.key, .cap = R2D_GAME_EDITOR_VALUE_BYTES),
                           (row.kind == R2D_GAME_EDITOR_ROW_BATCH) ? palette->signal : color, name);
        gameview_text_draw(args, counts, row.value, row.length, color, counts);
        return;
    }
    const int half = line.width / 2;
    const Rect key = {line.x + step, line.y, half - step, line.height};
    const Rect value = {line.x + half, line.y, line.width - half, line.height};
    const unsigned long long key_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = row.key, .cap = R2D_GAME_EDITOR_VALUE_BYTES);
    gameview_text_draw(args, key, row.key, key_length, palette->status_quiet, key);
    if (index != shown->editing)
    {
        gameview_text_draw(args, value, row.value, row.length, (row.refused != 0u) ? palette->signal : palette->text,
                           value);
        return;
    }
    gameview_field_draw(args, value, shown);
}

void gameview_inspector_draw(const WorkCfg *args, Rect body, const R2dGameEditorShown *shown)
{
    const Rect room = inspector_room(args, body);
    const int height = gameview_row_height(args);
    const int twisty = gameview_scaled(args, GAMEVIEW_INSPECTOR_TWISTY);
    const unsigned int held = inspector_held(args, room);
    s_top = (s_top < inspector_lines(shown)) ? s_top : 0u;
    R2dGameSectionLine line;
    for (unsigned int at = 0u; (at < held) && inspector_line(shown, s_top + at, &line); at += 1u)
    {
        // a line of the inspector is far inside an int
        const Rect place = {room.x, room.y + ((int)at * height), room.width, height};
        if (line.head != 0u)
        {
            inspector_head_draw(args, place, &line);
        }
        else
        {
            inspector_row_draw(args, place, (line.stepped != 0u) ? twisty : 0, line.index, shown);
        }
    }
    if (shown->field_refusal != NULL)
    {
        const Rect foot = {room.x, room.y + room.height - height, room.width, height};
        gameview_text_draw(args, foot, shown->field_refusal,
                           EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = shown->field_refusal, .cap = 256u),
                           args->palette->signal, foot);
    }
}

int gameview_inspector_hit(const WorkCfg *args, Rect body, const R2dGameEditorShown *shown)
{
    const Rect room = inspector_room(args, body);
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = room, .x = args->x, .y = args->y))
    {
        return 0;
    }
    // a place in the room is at or below its top
    const unsigned int at = (unsigned int)((args->y - room.y) / gameview_row_height(args));
    R2dGameSectionLine line;
    if ((at >= inspector_held(args, room)) || !inspector_line(shown, s_top + at, &line))
    {
        return 0;
    }
    *args->index_out = (line.head != 0u) ? (R2D_GAMEVIEW_SECTIONS + line.index) : (1u + line.index);
    return 1;
}

void gameview_inspector_pressed(const WorkCfg *args)
{
    if (args->index >= R2D_GAMEVIEW_SECTIONS)
    {
        EMBED_CALL(r2d_game_selection.folded, R2dGameEditorCfg, .index = args->index - R2D_GAMEVIEW_SECTIONS,
                   .every = (args->mods & MOD_ALT) != 0u);
        return;
    }
    (void)EMBED_CALL(r2d_game_editor.row_pressed, R2dGameEditorCfg, .index = args->index - 1u);
}

void gameview_inspector_wheel(const WorkCfg *args, const R2dGameEditorShown *shown)
{
    const unsigned int lines = inspector_lines(shown);
    const long long top = (long long)s_top + (long long)args->rows;
    const long long last = (lines > 0u) ? ((long long)lines - 1LL) : 0LL;
    // the top lies from 0 to the last line, inside an unsigned int
    s_top = (unsigned int)((top < 0LL) ? 0LL : ((top > last) ? last : top));
}
