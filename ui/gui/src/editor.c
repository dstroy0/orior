// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// editor.c: the editor part. It draws the view's frame as the window took it of the view. It reads the frame's rows,
// runs, folds and matches where they are in the frame's cell. A run's column counts the units that the view counts.
// Thus a character past the basic plane counts two
#include "editor.h"
#include "../../../includes/arith/arith.h"

#include "../../../includes/window/frame.h"
#include "../../../includes/code/symbols.h"
#include "../../../includes/command_line/commands.h"
#include "../../../includes/pool/pool.h"
#include "../../cli/src/comms/entry.h"
#include "../../cli/src/editor/document_changes.h"
#include "../../../includes/messages/messages.h"
#include "../../../includes/plugins/plugins.h"
#include "../../cli/src/scripts/scripts.h"
#include "../../../includes/text/text.h"
#include "gutter.h"

void gui_editor_init(const GuiEditorCfg *args)
{
    memor.set(&(MemoriaCfg){.dst = args->editor, .val = 0, .bytes = sizeof(*args->editor)});
    args->editor->caret_color = 255u;
}

// The cell position of a line that the code reads a character at a time, as the CLI computes it. It holds the cell
// index of the next character, the index of the table field that contains it, and whether a quote is open
typedef struct
{
    unsigned long long cell;
    unsigned int field;
    int quoted;
} EditorCellPosition;

typedef struct
{
    EditorCellPosition *position;
    unsigned int character;
    unsigned long long tab;
    unsigned long long lines_u64;
    const GuiEditor *editor;
    const CliViewFrameRow *line_line_pointer;
    unsigned long long col;
    const GuiPalette *palette;
    unsigned int text_color;
    GuiRaster *raster;
    int x_i32;
    int middle;
    int pixel_height;
    GuiColor color;
    GuiRect clip;
    const CliViewFrameFold *fold;
    GuiGlyphs *glyphs;
    float x;
    int top;
    int baseline;
    int line_height;
    float cell;
    unsigned int size;
    int scale;
    int y;
    GuiRect rect;
    int thick;
    GuiRect row_rect;
    float text_x;
    int boxed;
    GuiRect place;
    unsigned long long line;
    unsigned int at;
    const CliViewFrameRow *stored_line;
    int selected;
    CliPosition selected_from;
    CliPosition selected_to;
    int numbers_right;
    const unsigned char *marks;
    unsigned long long marks_from;
    unsigned long long marks_count;
    const CliScriptsMark *plugin_marks;
    unsigned int plugin_marked;
    const CliHint *hint;
    FontLine *steps_out;
    const FontLine *steps;
    unsigned long long from;
    unsigned long long to;
    unsigned long long past;
    const char *text;
    unsigned long long length;
    int focused;
    const char *label;
} EditorCtx;

// The steps of the row that the editor draws, and the steps of the line of a place that a call asks for. Each is a
// static array at a compile-time bound, as a line holds FONT_LINE_RUNS runs at most
static FontLine s_row_steps;
static FontLine s_place_steps;

// The hints on one line: the first of them and their count
typedef struct
{
    const CliHint *hint;
    unsigned int count;
} EditorHints;

// how many digits the file's line count takes, three at the least, as the page gives its gutter capacity
EMBED_INLINE unsigned int editor_digits(const EditorCtx *args)
{
    unsigned int digits = 1u;
    for (unsigned long long left = args->lines_u64; left >= 10ULL; left /= 10ULL)
    {
        digits += 1u;
    }
    return (digits < 3u) ? 3u : digits;
}

int gui_editor_gutter(const GuiEditorPositionCellCfg *args)
{
    int scale = args->scale;
    // Git Blame's column goes before the numbers while it is on
    const unsigned int history = (args->editor_read->history != NULL) ? GUI_EDITOR_HISTORY_CELLS : 0u;
    const float numbers =
        (float)(EMBED_CALL(editor_digits, EditorCtx,
                           .lines_u64 = (args->editor_read->frame != NULL) ? args->editor_read->frame->lines : 0ULL) +
                history) *
        args->cell;
    return (int)(numbers + 0.5f) + EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                              .pixels = GUI_GUTTER_BEFORE + GUI_GUTTER_AFTER, .scale = scale);
}

// `position` incremented past `character`, as the CLI increments it. A tab character increments to the next multiple
// of `tab`. A character that is not a tab and not a table's mark occupies the width that the loaded fonts give it.
//
// A table's quote character toggles the quoted state and occupies one cell. The delimiter character, outside a quoted
// field, ends the field. The next field begins at its column offset from the frame. It begins at the next cell where
// the frame has no offset for it, or where the offset is less than the current cell
EMBED_INLINE void editor_cell_next(const EditorCtx *args)
{
    EditorCellPosition *const position = args->position;
    const CliViewFrame *const frame = args->editor->frame;
    const int is_table = frame->table != 0u;
    if (is_table && (frame->table_quote != 0u) && (args->character == frame->table_quote))
    {
        position->quoted = !position->quoted;
        position->cell += 1ULL;
    }
    else if (is_table && (args->character == frame->table) && !position->quoted)
    {
        position->field += 1u;
        const unsigned long long offset =
            (position->field < frame->column_count) ? frame->column_offset[position->field] : 0ULL;
        position->cell = (offset > position->cell) ? offset : position->cell + 1ULL;
    }
    else if (args->character == '\t')
    {
        position->cell += args->tab - (position->cell % args->tab);
    }
    else
    {
        position->cell += EMBED_CALL(cli_plugins_font.width, CliPluginsFontCfg, .code = args->character);
    }
}

// The cell index of a line's unit column, with tab characters at their tab stops and a table's fields at their column
// offsets. A character past the basic plane counts two units. Where `col` is past the line's end, the line's cell
// count. The hints are not among the cells
EMBED_INLINE unsigned long long editor_text_cell_get(const EditorCtx *args)
{
    const char *const text = args->editor->frame->bytes + args->line_line_pointer->text;
    // a tab stops at the columns the view's indentation sets, as the CLI positions them
    const unsigned long long tab =
        (args->editor->frame->indent_size != 0u) ? args->editor->frame->indent_size : GUI_TAB_COLUMNS;
    unsigned long long at = 0ULL;
    unsigned long long units = 0ULL;
    EditorCellPosition position = {0ULL, 0u, 0};
    while ((at < args->line_line_pointer->length) && (units < args->col))
    {
        unsigned long long consumed = 0ULL;
        const unsigned int character =
            EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = text, .size = args->line_line_pointer->length,
                       .at = at, .length = &consumed);
        at += (consumed != 0ULL) ? consumed : 1ULL;
        units += (character >= 0x10000u) ? 2ULL : 1ULL;
        EMBED_CALL(editor_cell_next, EditorCtx, .editor = args->editor, .position = &position, .character = character,
                   .tab = tab);
    }
    return position.cell;
}

// The hints on the line `line` of the editor's frame, by a binary search of the hints in the order of their places.
// None where the hints are for another view
EMBED_INLINE EditorHints editor_hints_on(const EditorCtx *args)
{
    const CliHintsShown *const shown = args->editor->hints;
    const EditorHints none = {NULL, 0u};
    if ((shown == NULL) || (shown->count == 0u) || (args->editor->frame == NULL) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = shown->key, .other = args->editor->frame->key, .cap = CLI_NAME_MAX_LEN}))
    {
        return none;
    }
    unsigned int low = 0u;
    unsigned int high = shown->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (shown->hint[middle].line < args->line)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    unsigned int end = low;
    while ((end < shown->count) && (shown->hint[end].line == args->line))
    {
        end += 1u;
    }
    return (EditorHints){&shown->hint[low], end - low};
}

// the cells that the hints of the row's line take before the unit `col`: each hint at a column less than `col`
EMBED_INLINE unsigned long long editor_hint_cells(const EditorCtx *args)
{
    const EditorHints hints =
        EMBED_CALL(editor_hints_on, EditorCtx, .editor = args->editor, .line = args->line_line_pointer->number);
    unsigned long long cells = 0ULL;
    for (unsigned int at = 0u; (at < hints.count) && (hints.hint[at].col < args->col); at += 1u)
    {
        cells += hints.hint[at].cells;
    }
    return cells;
}

// The cell index of a line's unit column as the editor shows it: the text's cells, and the cells of the hints before
// the unit
EMBED_INLINE unsigned long long editor_cell_get(const EditorCtx *args)
{
    return EMBED_CALL(editor_text_cell_get, EditorCtx, .editor = args->editor,
                      .line_line_pointer = args->line_line_pointer, .col = args->col) +
           EMBED_CALL(editor_hint_cells, EditorCtx, .editor = args->editor,
                      .line_line_pointer = args->line_line_pointer, .col = args->col);
}

// The text's cell of the cell `col` that the editor shows on the row's line, the hints' cells taken out. A cell on a
// hint is the cell of the unit that the hint comes before
EMBED_INLINE unsigned long long editor_hint_column(const EditorCtx *args)
{
    const EditorHints hints =
        EMBED_CALL(editor_hints_on, EditorCtx, .editor = args->editor, .line = args->line_line_pointer->number);
    unsigned long long shift = 0ULL;
    for (unsigned int at = 0u; at < hints.count; at += 1u)
    {
        const unsigned long long text_cell =
            EMBED_CALL(editor_text_cell_get, EditorCtx, .editor = args->editor,
                       .line_line_pointer = args->line_line_pointer, .col = hints.hint[at].col);
        if (args->col < text_cell + shift)
        {
            break;
        }
        if (args->col < text_cell + shift + hints.hint[at].cells)
        {
            return text_cell;
        }
        shift += hints.hint[at].cells;
    }
    return args->col - shift;
}

// The row's line laid into `steps_out` by the steps that the loaded fonts give its characters (font_line.h). A
// character takes its cells, and a hint takes its cells the way of the line. The line goes east whole where no loaded
// font steps west, and in a table, which lays its fields on the grid's columns. The line holds the cells that its row
// holds, which the view cuts at its columns
EMBED_INLINE void editor_steps_laid(const EditorCtx *args)
{
    FontLine *const steps = args->steps_out;
    const CliViewFrame *const frame = args->editor->frame;
    const CliViewFrameRow *const row = args->line_line_pointer;
    const char *const text = frame->bytes + row->text;
    unsigned long long consumed = 0ULL;
    const unsigned int first =
        (row->length != 0ULL) ? EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = text, .size = row->length,
                                           .at = 0ULL, .length = &consumed)
                              : 0u;
    const int stepped = (frame->table == 0u) && (row->length != 0ULL) &&
                        EMBED_CALL(cli_plugins_font.west, CliPluginsFontCfg, .code = first);
    EMBED_CALL(font_line.begin, FontLineCfg, .line_out = steps,
               .direction = stepped ? EMBED_CALL(cli_plugins_font.step, CliPluginsFontCfg, .code = first)
                                    : FONT_DIRECTION_E);
    if (!stepped)
    {
        return;
    }
    const unsigned int hinted = steps->west ? FONT_DIRECTION_W : FONT_DIRECTION_E;
    // a tab stops at the columns the view's indentation sets, as the CLI positions them
    const unsigned long long tab = (frame->indent_size != 0u) ? frame->indent_size : GUI_TAB_COLUMNS;
    const EditorHints hints = EMBED_CALL(editor_hints_on, EditorCtx, .editor = args->editor, .line = row->number);
    unsigned int hint_at = 0u;
    unsigned long long shift = 0ULL;
    unsigned long long at = 0ULL;
    unsigned long long units = 0ULL;
    EditorCellPosition position = {0ULL, 0u, 0};
    while (at < row->length)
    {
        while ((hint_at < hints.count) && (hints.hint[hint_at].col <= units))
        {
            (void)EMBED_CALL(font_line.add, FontLineCfg, .line_out = steps, .cell = position.cell + shift,
                             .cells = hints.hint[hint_at].cells, .direction = hinted);
            shift += hints.hint[hint_at].cells;
            hint_at += 1u;
        }
        const unsigned int character = EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = text,
                                                  .size = row->length, .at = at, .length = &consumed);
        at += (consumed != 0ULL) ? consumed : 1ULL;
        units += (character >= 0x10000u) ? 2ULL : 1ULL;
        const unsigned long long from = position.cell;
        EMBED_CALL(editor_cell_next, EditorCtx, .editor = args->editor, .position = &position, .character = character,
                   .tab = tab);
        // a span past the bound of runs goes the way of the line
        (void)EMBED_CALL(font_line.add, FontLineCfg, .line_out = steps, .cell = from + shift,
                         .cells = position.cell - from,
                         .direction = EMBED_CALL(cli_plugins_font.step, CliPluginsFontCfg, .code = character));
    }
    for (; hint_at < hints.count; hint_at += 1u)
    {
        (void)EMBED_CALL(font_line.add, FontLineCfg, .line_out = steps, .cell = position.cell + shift,
                         .cells = hints.hint[hint_at].cells, .direction = hinted);
        shift += hints.hint[hint_at].cells;
    }
}

// a box drawn around `rect` on `raster`, its lines `thick` pixels wide inside the rect, in `color`, within `clip`
EMBED_INLINE void editor_box_draw(const EditorCtx *args)
{
    GuiRaster *raster = args->raster;
    GuiRect rect = args->rect;
    GuiColor color = args->color;
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster,
               .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                  .one = (GuiRect){rect.x, rect.y, rect.width, args->thick}, .other = args->clip),
               .color = color);
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster,
               .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                  .one = (GuiRect){rect.x, rect.y + rect.height - args->thick, rect.width, args->thick},
                                  .other = args->clip),
               .color = color);
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster,
               .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                  .one = (GuiRect){rect.x, rect.y, args->thick, rect.height}, .other = args->clip),
               .color = color);
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster,
               .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                  .one = (GuiRect){rect.x + rect.width - args->thick, rect.y, args->thick, rect.height},
                                  .other = args->clip),
               .color = color);
}

// The cells from `from` to `to` of the row's line, as its steps lay them on the row `row_rect` from `text_x`. Each part
// of the line takes one rectangle, and the cells past the line's end take one more. Each rectangle fills in `color`,
// or takes a box `thick` pixels wide in `color` where `boxed` is 1, inside `clip`
EMBED_INLINE void editor_cells_drawn(const EditorCtx *args)
{
    const FontLine *const steps = args->steps;
    const unsigned int segments = EMBED_CALL(font_line.segments, FontLineCfg, .line = steps);
    for (unsigned int at = 0u; at <= segments; at += 1u)
    {
        unsigned long long first = steps->total;
        unsigned long long end = ~0ULL;
        if (at < segments)
        {
            EMBED_CALL(font_line.segment, FontLineCfg, .line = steps, .at = at, .first_out = &first, .end_out = &end);
        }
        const unsigned long long low = (args->from > first) ? args->from : first;
        const unsigned long long high = (args->to < end) ? args->to : end;
        if (low >= high)
        {
            continue;
        }
        // the cells of a row in view are far inside what a float and an int represent
        const long long left_cell = (at < segments)
                                        ? EMBED_CALL(font_line.span, FontLineCfg, .line = steps, .cell = low,
                                                     .cells = high - low)
                                        : EMBED_CALL(font_line.edge, FontLineCfg, .line = steps, .cell = low);
        const long long right_cell = (at < segments)
                                         ? left_cell + (long long)(high - low)
                                         : EMBED_CALL(font_line.edge, FontLineCfg, .line = steps, .cell = high);
        const long long from_cell = (left_cell < right_cell) ? left_cell : right_cell;
        const long long to_cell = (left_cell < right_cell) ? right_cell : left_cell;
        const int left = (int)arith_round_f32(args->text_x + ((float)from_cell * args->cell));
        const int right = (int)arith_round_f32(args->text_x + ((float)to_cell * args->cell));
        const GuiRect span = {left, args->row_rect.y, right - left, args->row_rect.height};
        if (args->boxed)
        {
            EMBED_CALL(editor_box_draw, EditorCtx, .raster = args->raster, .rect = span, .thick = args->thick,
                       .color = args->color, .clip = args->clip);
        }
        else
        {
            EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = args->raster,
                       .rect =
                           EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = span, .other = args->clip),
                       .color = args->color);
        }
    }
}

// The x where a row's first cell is. It is the text's left edge `x_i32` after the gutter, moved left by the cells of
// the file's grid that the view slid past. It also moves left by the part of a cell that the scroll is past them. A
// cell left of the text's edge is out of view
EMBED_INLINE float editor_text_x(const EditorCtx *args)
{
    const CliViewFrame *const frame = args->editor->frame;
    const unsigned long long left = (frame != NULL) ? frame->left : 0ULL;
    return (float)args->x_i32 - ((float)left * args->cell) - args->editor->scroll_x;
}

int gui_editor_cell_at(const GuiEditorPositionCellScaleCfg *args)
{
    int scale = args->scale;
    unsigned long long *row = args->row;
    unsigned long long *column = args->column;
    const int line_height =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_CODE_LINE, .scale = scale);
    const int text_x = args->place.x + EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg,
                                                  .editor_read = args->editor_read, .cell = args->cell, .scale = scale);
    if ((line_height <= 0) || (args->cell <= 0.0f) || (args->y < args->place.y) ||
        (args->y >= args->place.y + args->place.height) || (args->x < text_x) ||
        (args->x >= args->place.x + args->place.width))
    {
        return 0;
    }
    // The row and the column are not negative, as the pixel is in the text. The column counts the file's own
    // cells, from where its first cell is as the view has slid
    const float first_x =
        EMBED_CALL(editor_text_x, EditorCtx, .editor = args->editor_read, .x_i32 = text_x, .cell = args->cell);
    // the frame's first row is `scroll_y` pixels above the editor's top
    *row = (unsigned long long)((args->y - args->place.y + args->editor_read->scroll_y) / line_height);
    // The shown cell under the pixel, and whether the pixel is in its right half. A cell of a row in view is far inside
    // what a long long represents
    const float across = ((float)args->x - first_x) / args->cell;
    const long long shown = (long long)across;
    const int right = (across - (float)shown) >= 0.5f;
    *column = (unsigned long long)shown + (right ? 1ULL : 0ULL);
    // The row's line among the frame's rows from the view's top. Its steps give the cell of the text at the pixel. Its
    // hints' cells come out of the column, as the view counts the text's cells alone
    const CliViewFrame *const frame = args->editor_read->frame;
    if (frame == NULL)
    {
        return 1;
    }
    unsigned int start = 0u;
    while ((start < frame->count) && (frame->row[start].number < frame->top))
    {
        start += 1u;
    }
    if (*row < (unsigned long long)(frame->count - start))
    {
        // a wrapped row's cells count from its line's start, past the cells of the rows before it
        const CliViewFrameRow *const stored = &frame->row[start + *row];
        EMBED_CALL(editor_steps_laid, EditorCtx, .editor = args->editor_read, .line_line_pointer = stored,
                   .steps_out = &s_place_steps);
        // the cells before a row are far inside what a long long represents
        *column = EMBED_CALL(font_line.hit, FontLineCfg, .line = &s_place_steps,
                             .shown = shown + (long long)stored->skip, .right = right);
        *column = EMBED_CALL(editor_hint_column, EditorCtx, .editor = args->editor_read, .line_line_pointer = stored,
                             .col = *column);
    }
    return 1;
}

unsigned int gui_editor_column_edge(const GuiEditorPositionCellScaleCfg *args)
{
    int scale = args->scale;
    const CliViewFrame *const frame = args->editor_read->frame;
    const int text_x = args->place.x + EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg,
                                                  .editor_read = args->editor_read, .cell = args->cell, .scale = scale);
    if ((frame == NULL) || (frame->table == 0u) || (args->cell <= 0.0f) || (args->y < args->place.y) ||
        (args->y >= args->place.y + args->place.height) || (args->x < text_x) ||
        (args->x >= args->place.x + args->place.width))
    {
        return 0u;
    }
    const float first_x =
        EMBED_CALL(editor_text_x, EditorCtx, .editor = args->editor_read, .x_i32 = text_x, .cell = args->cell);
    const int grip = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_EDITOR_GRIP, .scale = scale);
    for (unsigned int column = 1u; column <= frame->column_count; column += 1u)
    {
        // a line's pixel, rounded, is far inside what an int represents
        const int edge = (int)arith_round_f32(first_x + ((float)frame->column_offset[column] * args->cell));
        if ((args->x >= edge - grip) && (args->x <= edge + grip))
        {
            return column;
        }
    }
    return 0u;
}

int gui_editor_row_at(const GuiEditorPositionCellScaleCfg *args)
{
    int scale = args->scale;
    unsigned long long *row = args->row;
    const int line_height =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_CODE_LINE, .scale = scale);
    const int text_x = args->place.x + EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg,
                                                  .editor_read = args->editor_read, .cell = args->cell, .scale = scale);
    if ((line_height <= 0) || (args->y < args->place.y) || (args->y >= args->place.y + args->place.height) ||
        (args->x < args->place.x) || (args->x >= text_x))
    {
        return 0;
    }
    // the row is not negative, the pixel located in the gutter; the frame's first row is `scroll_y` pixels above
    // the editor's top
    *row = (unsigned long long)((args->y - args->place.y + args->editor_read->scroll_y) / line_height);
    return 1;
}

GuiRect gui_editor_caret_rect(const GuiEditorPositionCfg *args)
{
    GuiGlyphs *glyphs = args->glyphs;
    int scale = args->scale;
    const GuiRect none = {0, 0, 0, 0};
    if ((args->editor_read->frame == NULL) ||
        (args->editor_read->frame->find.open && args->editor_read->frame->find.focus) ||
        EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = args->place))
    {
        return none;
    }
    const unsigned int size =
        (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_CODE_SIZE, .scale = scale);
    const float cell =
        EMBED_CALL(gui_glyphs_face_character.cell, GuiGlyphsFaceLetterCfg, .glyphs = glyphs, .size = size);
    const int gutter = EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg,
                                  .editor_read = args->editor_read, .cell = cell, .scale = scale);
    const GuiRect text_clip = EMBED_CALL(
        gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->place,
        .other = (GuiRect){args->place.x + gutter, args->place.y, args->place.width - gutter, args->place.height});
    GuiRect at;
    if (!EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg, .editor_read = args->editor_read,
                    .place = args->place, .cell = cell, .scale = scale, .line = args->editor_read->frame->cursor.line,
                    .col = args->editor_read->frame->cursor.col, .past = args->editor_read->frame->cursor_past,
                    .rect = &at))
    {
        return none;
    }
    return EMBED_CALL(
        gui_raster_one.rect_intersect, GuiRasterOneCfg,
        .one = (GuiRect){at.x, at.y,
                         EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 2, .scale = scale), at.height},
        .other = text_clip);
}

// the caret's color at `text_color`'s share of its alpha: a byte's share of a byte, rounded, is a byte
EMBED_INLINE GuiColor editor_caret_color(const EditorCtx *args)
{
    return GUI_RGBA(GUI_RED_OF(args->palette->caret), GUI_GREEN_OF(args->palette->caret),
                    GUI_BLUE_OF(args->palette->caret),
                    ((GUI_ALPHA_OF(args->palette->caret) * args->text_color) + 127u) / 255u);
}

GuiRect gui_editor_caret_draw(const GuiEditorRasterCfg *args)
{
    args->editor->caret_saved = 0;
    if (EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = args->caret))
    {
        return args->caret;
    }
    // the rectangle's sides are not negative where it is not empty
    const unsigned int pixel_width = (unsigned int)args->caret.width;
    const unsigned int pixel_height = (unsigned int)args->caret.height;
    if (pixel_width * pixel_height <= GUI_CARET_UNDER_MAX)
    {
        for (unsigned int row = 0u; row < pixel_height; row += 1u)
        {
            memor.cpy(
                &(MemoriaCfg){.dst = &args->editor->caret_under[row * pixel_width],
                              .src = &args->raster->pixels[(((unsigned int)args->caret.y + row) * args->raster->width) +
                                                           (unsigned int)args->caret.x],
                              .bytes = pixel_width * sizeof(GuiColor)});
        }
        args->editor->caret_rect = args->caret;
        args->editor->caret_saved = 1;
    }
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = args->raster, .rect = args->caret,
               .color = EMBED_CALL(editor_caret_color, EditorCtx, .palette = args->palette,
                                   .text_color = args->editor->caret_color));
    return args->caret;
}

GuiRect gui_editor_caret_redrawn(const GuiEditorRasterCfg *args)
{
    if (!args->editor->caret_saved)
    {
        return (GuiRect){0, 0, 0, 0};
    }
    const GuiRect caret = args->editor->caret_rect;
    // the rectangle's sides are not negative, and the code draws the rectangle that it saved
    const unsigned int pixel_width = (unsigned int)caret.width;
    const unsigned int pixel_height = (unsigned int)caret.height;
    for (unsigned int row = 0u; row < pixel_height; row += 1u)
    {
        memor.cpy(&(MemoriaCfg){
            .dst = &args->raster->pixels[(((unsigned int)caret.y + row) * args->raster->width) + (unsigned int)caret.x],
            .src = &args->editor->caret_under[row * pixel_width],
            .bytes = pixel_width * sizeof(GuiColor)});
    }
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = args->raster, .rect = caret,
               .color = EMBED_CALL(editor_caret_color, EditorCtx, .palette = args->palette,
                                   .text_color = args->editor->caret_color));
    return caret;
}

int gui_editor_position_rect(const GuiEditorPositionCellCfg *args)
{
    int scale = args->scale;
    GuiRect *rect = args->rect;
    const CliViewFrame *const frame = args->editor_read->frame;
    if (frame == NULL)
    {
        return 0;
    }
    const int line_height =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_CODE_LINE, .scale = scale);
    const int text_left =
        args->place.x + EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg,
                                   .editor_read = args->editor_read, .cell = args->cell, .scale = scale);
    const float text_x =
        EMBED_CALL(editor_text_x, EditorCtx, .editor = args->editor_read, .x_i32 = text_left, .cell = args->cell);
    unsigned int start = 0u;
    while ((start < frame->count) && (frame->row[start].number < frame->top))
    {
        start += 1u;
    }
    for (unsigned int at = start; at < frame->count; at += 1u)
    {
        // Where the view wraps its lines, the place is on the last row of its line that starts at or before it
        while ((frame->row[at].number == args->line) && (at + 1u < frame->count) &&
               (frame->row[at + 1u].number == args->line) && (frame->row[at + 1u].from <= args->col))
        {
            at += 1u;
        }
        if (frame->row[at].number == args->line)
        {
            // The row's count is far inside what an int represents. The frame's first row is `scroll_y` pixels
            // above the editor's top. A row partly outside the editor gives no place, but a clamped place takes it
            const int row = (int)(at - start);
            const int y = args->place.y + (row * line_height) - args->editor_read->scroll_y;
            const int whole = (y >= args->place.y) && (y + line_height <= args->place.y + args->place.height);
            const int part = (y + line_height > args->place.y) && (y < args->place.y + args->place.height);
            if (!(whole || (args->clamped && part)))
            {
                return 0;
            }
            // the edge of the place's cell as the line's steps lay it, the cells past its end `past` cells on
            EMBED_CALL(editor_steps_laid, EditorCtx, .editor = args->editor_read, .line_line_pointer = &frame->row[at],
                       .steps_out = &s_place_steps);
            const long long edge = EMBED_CALL(
                font_line.edge, FontLineCfg, .line = &s_place_steps,
                .cell = EMBED_CALL(editor_cell_get, EditorCtx, .editor = args->editor_read,
                                   .line_line_pointer = &frame->row[at], .col = args->col) +
                        args->past);
            // a wrapped row draws moved left by the cells of its line before it
            const int found =
                (int)arith_round_f32(text_x + ((float)(edge - (long long)frame->row[at].skip) * args->cell));
            // A place the view has slid past, left of the text's edge or past the editor's right edge, is out of
            // view. A clamped place is at the edge it is past
            const int right = args->place.x + args->place.width;
            const int outside = (found < text_left) || (found >= right);
            if (outside && !args->clamped)
            {
                return 0;
            }
            const int below_right = (found >= right) ? right : found;
            const int x = (found < text_left) ? text_left : below_right;
            *rect = (GuiRect){x, y, (int)(args->cell + 0.5f), line_height};
            return 1;
        }
    }
    return 0;
}

// the fold that opens on `line`, or NULL
EMBED_INLINE const CliViewFrameFold *editor_fold_on(const EditorCtx *args)
{
    const CliViewFrame *const frame = args->editor->frame;
    for (unsigned int at = 0u; at < frame->folds; at += 1u)
    {
        if (frame->fold[at].first == args->line)
        {
            return &frame->fold[at];
        }
    }
    return NULL;
}

// The gutter's mark of a fold closed: a triangle `pixel_height` pixels tall, its point at the right. Its left side is
// at `x` and its middle is on `middle`
EMBED_INLINE void editor_fold_mark(const EditorCtx *args)
{
    GuiRaster *raster = args->raster;
    GuiColor color = args->color;
    const int half = args->pixel_height / 2;
    for (int step = 0; step <= half; step += 1)
    {
        const int pixel_width = half - step + 1;
        EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster,
                   .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                      .one = (GuiRect){args->x_i32, args->middle - step, pixel_width, 1},
                                      .other = args->clip),
                   .color = color);
        EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster,
                   .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                      .one = (GuiRect){args->x_i32, args->middle + step, pixel_width, 1},
                                      .other = args->clip),
                   .color = color);
    }
}

// The folded mark after a line that opens a fold closed, from `x`. It is a rounded ground two cells wide with three
// dots on it, then the closer's text half a cell after it. Returns how far it reaches
EMBED_INLINE float editor_folded_draw(const EditorCtx *args)
{
    GuiRaster *raster = args->raster;
    GuiGlyphs *glyphs = args->glyphs;
    float x = args->x;
    unsigned int size = args->size;
    int scale = args->scale;
    GuiRect clip = args->clip;
    const int pixel_width = (int)arith_round_f32(2.0f * args->cell);
    const int inset = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 3, .scale = scale);
    const GuiRect box = {(int)arith_round_f32(x), args->top + inset, pixel_width, args->line_height - (2 * inset)};
    const GuiRect met = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = box, .other = clip);
    if (!EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = met))
    {
        EMBED_CALL(gui_raster_rect_color.round, GuiRasterRectColorCfg, .raster = raster, .rect = met,
                   .radius = (unsigned int)inset, .color = args->palette->same);
    }
    const int dot = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 2, .scale = scale);
    const int middle = args->top + (args->line_height / 2);
    for (int at = 0; at < 3; at += 1)
    {
        const int dot_x = box.x + ((pixel_width * (at + 1)) / 4) - (dot / 2);
        EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster,
                   .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                      .one = (GuiRect){dot_x, middle - (dot / 2), dot, dot}, .other = clip),
                   .color = args->palette->text_2);
    }
    float reach = x + (float)pixel_width + (args->cell / 2.0f);
    if (args->fold->displayed && (args->fold->closer_length != 0ULL))
    {
        const char *const closer = args->editor->frame->bytes + args->editor->frame->closers + args->fold->closer;
        EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = raster, .glyphs = glyphs,
                   .face = GUI_FACE_CODE, .size = size, .x_f32 = reach, .y = args->baseline, .text = closer,
                   .length = args->fold->closer_length, .color = args->palette->editor_text, .clip = clip);
        reach += EMBED_CALL(gui_glyphs_face_size.text_width, GuiGlyphsFaceSizeCfg, .glyphs = glyphs,
                            .face = GUI_FACE_CODE, .size = size, .text = closer, .length = args->fold->closer_length);
    }
    return reach;
}

// the first of the plugins' marks of the frame at the line `line` or after it, their count where none is. The marks
// are in the order of their lines, and the search halves them
EMBED_INLINE unsigned int editor_plugin_first(const EditorCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = args->plugin_marked;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (args->plugin_marks[middle].line < args->line)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

// The plugins' marks of the line `line`, from the mark `at`. A dot goes in the middle of the gutter's space before the
// numbers. Each mark's text goes from `x` in the color of the line numbers, with two cells between texts
EMBED_INLINE void editor_plugin_marks_draw(const EditorCtx *args)
{
    GuiRaster *raster = args->raster;
    const int side =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_EDITOR_PLUGIN_MARK, .scale = args->scale);
    const int before =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_GUTTER_BEFORE, .scale = args->scale);
    const GuiRect dot = {args->place.x + ((before - side) / 2), args->row_rect.y + ((args->line_height - side) / 2),
                         side, side};
    EMBED_CALL(gui_raster_rect_color.round, GuiRasterRectColorCfg, .raster = raster,
               .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = dot, .other = args->place),
               .radius = (unsigned int)(side / 2), .color = args->palette->note);
    float x = args->x;
    for (unsigned int mark = args->at; (mark < args->plugin_marked) && (args->plugin_marks[mark].line == args->line);
         mark += 1u)
    {
        const char *const text = args->plugin_marks[mark].text;
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_SCRIPTS_MARK_TEXT});
        EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = raster, .glyphs = args->glyphs,
                   .face = GUI_FACE_CODE, .size = args->size, .x_f32 = x, .y = args->baseline, .text = text,
                   .length = length, .color = args->palette->number, .clip = args->clip);
        x += EMBED_CALL(gui_glyphs_face_size.text_width, GuiGlyphsFaceSizeCfg, .glyphs = args->glyphs,
                        .face = GUI_FACE_CODE, .size = args->size, .text = text, .length = length) +
             (2.0f * args->cell);
    }
}

GuiColor gui_editor_color(const GuiEditorPaletteCfg *args)
{
    const GuiPalette *palette = args->palette;
    const GuiEditor *const editor = args->editor_read;
    if (args->name >= editor->names_count)
    {
        return palette->editor_text;
    }
    // a retained color is only for the names table's serial, its count and the palette it came from
    if ((editor->colored_serial == editor->names_serial) && (editor->name_colors == editor->names_count) &&
        (editor->colored_palette == palette) && (args->name < GUI_EDITOR_NAME_COLORS))
    {
        return editor->name_color[args->name];
    }
    // the name read from the grammar store into this call's own bytes
    char text[CLI_NAME_MAX_LEN];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    (void)EMBED_CALL(cli_document_names.read, CliDocumentNamesCfg, .key = editor->names_key, .name = args->name,
                     .out = &line);
    const unsigned long long length = mmgr_line_finish(&line);
    // A name of a pair's depth is the name of the pair, a dot and the depth. With the pairs on, its bracket takes the
    // color of the depth
    const unsigned long long head =
        length - EMBED_CALL(cellul.span_not_last, CatenaFinitaCfg, .src = text, .cap = length, .other = ".");
    const unsigned long long digits = (head != 0ULL) ? (length - head) : 0ULL;
    if (editor->pairs && (digits != 0ULL) &&
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + head, .cap = digits, .other = "0123456789") == digits))
    {
        text[head - 1ULL] = '\0';
        if ((EMBED_CALL(cli_symbols_query.name_roles, CliSymbolsQueryCfg, .name = text) & CLI_ROLE_PAIR) != 0u)
        {
            static const unsigned int s_pair_colors[] = {11u, 13u, 14u};
            unsigned int depth = 0u;
            for (unsigned long long at = head; at < length; at += 1ULL)
            {
                // each byte of the depth is a decimal digit, and the depth is less than CLI_HIGHLIGHT_DEPTHS
                depth = (depth * 10u) + (unsigned int)(text[at] - '0');
            }
            return palette->terminal[s_pair_colors[depth % (sizeof(s_pair_colors) / sizeof(s_pair_colors[0]))]];
        }
        text[head - 1ULL] = '.';
    }
    return EMBED_CALL(gui_palette_length.token, GuiPaletteLengthCfg, .palette = palette, .name_read = text,
                      .length = length);
}

void gui_editor_colors_retain(const GuiEditorPaletteCfg *args)
{
    GuiEditor *const editor = args->editor;
    if ((editor->names_count == 0u) ||
        ((editor->colored_serial == editor->names_serial) && (editor->name_colors == editor->names_count) &&
         (editor->colored_palette == args->palette)))
    {
        return;
    }
    // the cache stays invalid while the colors change, and thus a read in that time goes to the palette
    editor->colored_palette = NULL;
    const unsigned int retained =
        (editor->names_count < GUI_EDITOR_NAME_COLORS) ? editor->names_count : GUI_EDITOR_NAME_COLORS;
    for (unsigned int name = 0u; name < retained; name++)
    {
        editor->name_color[name] = EMBED_CALL(gui_editor_palette.color, GuiEditorPaletteCfg, .editor_read = editor,
                                              .palette = args->palette, .name = name);
    }
    editor->name_colors = editor->names_count;
    editor->colored_serial = editor->names_serial;
    editor->colored_palette = args->palette;
}

// The hint `hint` drawn at `x` on its row. A rounded ground goes under its text, with the cells of its spaces left
// clear. Its text goes over it in a quiet text color, a cell for each unit
EMBED_INLINE void editor_hint_draw(const EditorCtx *args)
{
    const CliHint *const hint = args->hint;
    const float cell = args->cell;
    const float left = args->x + (hint->before ? cell : 0.0f);
    const unsigned int units = (unsigned int)EMBED_CALL(cli_text_size_byte.units, CliTextSizeByteCfg,
                                                        .text = hint->text, .size = hint->length);
    const int inset = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 2, .scale = args->scale);
    // a pixel's position, rounded, is far inside what an int represents
    const GuiRect ground = {(int)arith_round_f32(left), args->row_rect.y + inset,
                            (int)arith_round_f32((float)units * cell), args->row_rect.height - (2 * inset)};
    const GuiRect met = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = ground, .other = args->clip);
    if (!EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = met))
    {
        EMBED_CALL(gui_raster_rect_color.round, GuiRasterRectColorCfg, .raster = args->raster, .rect = met,
                   .radius = (unsigned int)inset, .color = args->palette->same);
    }
    unsigned long long at = 0ULL;
    float x = left;
    while (at < hint->length)
    {
        unsigned long long consumed = 0ULL;
        const unsigned int character = EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = hint->text,
                                                  .size = hint->length, .at = at, .length = &consumed);
        at += (consumed != 0ULL) ? consumed : 1ULL;
        float advance = 0.0f;
        const GuiGlyphCell *const glyph = EMBED_CALL(
            gui_glyphs_face_character.glyph_cell, GuiGlyphsFaceLetterCfg, .glyphs = args->glyphs, .face = GUI_FACE_CODE,
            .character = character, .size = args->size, .color = args->palette->text_2, .advance = &advance);
        if (glyph != NULL)
        {
            EMBED_CALL(gui_glyphs_raster.glyph_cell_layout, GuiGlyphsRasterCfg, .raster = args->raster, .cell = glyph,
                       .x = (int)arith_round_f32(x), .y = args->y, .clip = args->clip);
        }
        x += ((character >= 0x10000u) ? 2.0f : 1.0f) * cell;
    }
}

// One line's text drawn from `x` on the baseline `y`, each character in its run's color. A tab goes to its stop, and
// each hint goes before the unit at its column. Each character and each hint goes where the line's `steps` lay it
EMBED_INLINE void editor_line_draw(const EditorCtx *args)
{
    const FontLine *const steps = args->steps;
    const GuiEditor *editor = args->editor;
    GuiRaster *raster = args->raster;
    GuiGlyphs *glyphs = args->glyphs;
    const GuiPalette *palette = args->palette;
    float x = args->x;
    int y = args->y;
    float cell = args->cell;
    unsigned int size = args->size;
    GuiRect clip = args->clip;
    const CliViewFrame *const frame = editor->frame;
    const char *const text = frame->bytes + args->line_line_pointer->text;
    // a tab stops at the columns the view's indentation sets, as the CLI positions them
    const unsigned long long tab = (frame->indent_size != 0u) ? frame->indent_size : GUI_TAB_COLUMNS;
    // A line's runs are the document's. The draw reads their count once, and each run's column and name as it gets to
    // it
    const unsigned long long line_number = args->line_line_pointer->number;
    const unsigned int runs = EMBED_CALL(cli_document_line_run_table.count, CliDocumentLineRunCfg, .key = frame->key,
                                         .line = line_number, .mirrored = 1);
    unsigned int next_column = 0u;
    if (runs != 0u)
    {
        (void)EMBED_CALL(cli_document_line_run_table.read, CliDocumentLineRunCfg, .key = frame->key,
                         .line = line_number, .mirrored = 1, .run = 0u, .column = &next_column);
    }
    unsigned long long at = 0ULL;
    unsigned long long units = 0ULL;
    EditorCellPosition position = {0ULL, 0u, 0};
    unsigned int next = 0u;
    GuiColor color = palette->editor_text;
    // Hide Comments draws no character of a comment, but on the cursor's line. A grammar with no comment name gives
    // the count of its names, which no run has
    const int hiding = cli_view_comments_hidden() && (line_number != frame->cursor.line);
    const unsigned int comment =
        hiding ? EMBED_CALL(cli_document_names.place, CliDocumentNamesCfg, .key = frame->key, .text = "comment") : 0u;
    int unseen = 0;
    const float start = x;
    // The line's hints, each drawn before the unit at its column. `shift` is the cells of the hints drawn, which move
    // the code after them right
    const EditorHints hints = EMBED_CALL(editor_hints_on, EditorCtx, .editor = editor, .line = line_number);
    unsigned int hint_at = 0u;
    unsigned long long shift = 0ULL;
    // A table's grid under the text, from the first column to the line past the last. The first line of the file is
    // the header row on its own ground. A line one scaled pixel wide goes down the left of each column after the first.
    // One more goes past the last, each over the row's height, and one goes along the row's foot. All are in the table
    // line color
    const int line_width = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 1, .scale = args->scale);
    if ((frame->table != 0u) && (frame->column_count != 0u))
    {
        // the grid's pixels, rounded, are far inside what an int represents
        const int grid_left = (int)arith_round_f32(start);
        const int grid_right = (int)arith_round_f32(start + ((float)frame->column_offset[frame->column_count] * cell));
        if (args->line_line_pointer->number == 0ULL)
        {
            EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster,
                       .rect = EMBED_CALL(
                           gui_raster_one.rect_intersect, GuiRasterOneCfg,
                           .one = (GuiRect){grid_left, args->row_rect.y, grid_right - grid_left, args->row_rect.height},
                           .other = clip),
                       .color = palette->table_head);
        }
        for (unsigned int column = 1u; column <= frame->column_count; column += 1u)
        {
            const int edge = (int)arith_round_f32(start + ((float)frame->column_offset[column] * cell)) - line_width;
            EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster,
                       .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                          .one = (GuiRect){edge, args->row_rect.y, line_width, args->row_rect.height},
                                          .other = clip),
                       .color = palette->table_line);
        }
        EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster,
                   .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                      .one = (GuiRect){grid_left, args->row_rect.y + args->row_rect.height - line_width,
                                                       grid_right - grid_left, line_width},
                                      .other = clip),
                   .color = palette->table_line);
    }
    // the character before, for the kern of a pair that one pen face draws
    unsigned int previous = 0u;
    while (at < args->line_line_pointer->length)
    {
        while ((next < runs) && (units >= next_column))
        {
            unsigned int name = 0u;
            (void)EMBED_CALL(cli_document_line_run_table.read, CliDocumentLineRunCfg, .key = frame->key,
                             .line = line_number, .mirrored = 1, .run = next, .name = &name);
            color = EMBED_CALL(gui_editor_palette.color, GuiEditorPaletteCfg, .editor_read = editor, .palette = palette,
                               .name = name);
            unseen = hiding && (name == comment);
            next += 1u;
            if (next < runs)
            {
                (void)EMBED_CALL(cli_document_line_run_table.read, CliDocumentLineRunCfg, .key = frame->key,
                                 .line = line_number, .mirrored = 1, .run = next, .column = &next_column);
            }
        }
        while ((hint_at < hints.count) && (hints.hint[hint_at].col <= units))
        {
            const long long shown = EMBED_CALL(font_line.span, FontLineCfg, .line = steps,
                                               .cell = position.cell + shift, .cells = hints.hint[hint_at].cells);
            EMBED_CALL(editor_hint_draw, EditorCtx, .hint = &hints.hint[hint_at], .raster = raster, .glyphs = glyphs,
                       .palette = palette, .x = start + ((float)shown * cell), .y = y, .cell = cell, .size = size,
                       .clip = clip, .row_rect = args->row_rect, .scale = args->scale);
            shift += hints.hint[hint_at].cells;
            hint_at += 1u;
        }
        unsigned long long consumed = 0ULL;
        const unsigned int character =
            EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = text, .size = args->line_line_pointer->length,
                       .at = at, .length = &consumed);
        at += (consumed != 0ULL) ? consumed : 1ULL;
        units += (character >= 0x10000u) ? 2ULL : 1ULL;
        // a whitespace mark: a tab as an arrow at its first cell, a space as a middle dot, each in the quietest text
        const int marked = editor->whitespace && ((character == '\t') || (character == ' '));
        // The code draws a table's delimiter as its own character where it is not a tab; its column line is the grid's.
        // The line's steps give the shown cell of the character's cells
        const unsigned long long from = position.cell + shift;
        EMBED_CALL(editor_cell_next, EditorCtx, .editor = editor, .position = &position, .character = character,
                   .tab = tab);
        const long long shown = EMBED_CALL(font_line.span, FontLineCfg, .line = steps, .cell = from,
                                           .cells = position.cell + shift - from);
        const float here = start + ((float)shown * cell);
        const int west = EMBED_CALL(font_line.screen_west, FontLineCfg, .line = steps, .cell = from);
        if ((character == '\t') && marked && !unseen)
        {
            float advance = 0.0f;
            const GuiGlyphCell *const arrow = EMBED_CALL(
                gui_glyphs_face_character.glyph_cell, GuiGlyphsFaceLetterCfg, .glyphs = glyphs, .face = GUI_FACE_CODE,
                .character = GUI_EDITOR_TAB_MARK, .size = size, .color = palette->text_3, .advance = &advance);
            if (arrow != NULL)
            {
                EMBED_CALL(gui_glyphs_raster.glyph_cell_layout, GuiGlyphsRasterCfg, .raster = raster, .cell = arrow,
                           .x = (int)arith_round_f32(here), .y = y, .clip = clip);
            }
        }
        else if ((character != '\t') && !unseen)
        {
            float advance = 0.0f;
            const GuiGlyphCell *const glyph =
                EMBED_CALL(gui_glyphs_face_character.glyph_cell, GuiGlyphsFaceLetterCfg, .glyphs = glyphs,
                           .face = GUI_FACE_CODE, .character = marked ? GUI_EDITOR_SPACE_MARK : character, .size = size,
                           .color = marked ? palette->text_3 : color, .advance = &advance);
            // The kern moves the glyph toward the one before it, and the cells of the grid stay where they are. The one
            // before it is right of it where the character goes west on the screen
            const int kern = (previous != 0u) && !marked
                                 ? EMBED_CALL(gui_glyphs_pen.kern, GuiGlyphsPenCfg, .glyphs = glyphs,
                                              .face = GUI_FACE_CODE, .size = size, .left = previous, .right = character)
                                 : 0;
            if (glyph != NULL)
            {
                // a pixel's position, rounded, is far inside what an int represents
                EMBED_CALL(gui_glyphs_raster.glyph_cell_layout, GuiGlyphsRasterCfg, .raster = raster, .cell = glyph,
                           .x = (int)arith_round_f32(here) + (west ? kern : -kern), .y = y, .clip = clip);
            }
        }
        previous = character;
        // a line that goes east whole ends its draw past the clip's right; the steps of another line go both ways
        const int east = !steps->west && (steps->runs == 0u);
        if (east && (start + ((float)(position.cell + shift) * cell) > (float)(clip.x + clip.width)))
        {
            return;
        }
    }
    // the hints at the line's end or past it
    for (; hint_at < hints.count; hint_at += 1u)
    {
        const long long shown = EMBED_CALL(font_line.span, FontLineCfg, .line = steps, .cell = position.cell + shift,
                                           .cells = hints.hint[hint_at].cells);
        EMBED_CALL(editor_hint_draw, EditorCtx, .hint = &hints.hint[hint_at], .raster = raster, .glyphs = glyphs,
                   .palette = palette, .x = start + ((float)shown * cell), .y = y, .cell = cell, .size = size,
                   .clip = clip, .row_rect = args->row_rect, .scale = args->scale);
        shift += hints.hint[hint_at].cells;
    }
}

// The matches on the line `line` drawn on the row `row_rect`, each cell that they span in the match ground. The current
// match is in the stronger ground, and it has a box where `boxed` is 1
EMBED_INLINE void editor_matches_draw(const EditorCtx *args)
{
    GuiRaster *raster = args->raster;
    int scale = args->scale;
    for (unsigned long long at = 0ULL; at < args->editor->frame->matches; at += 1ULL)
    {
        if (args->editor->frame->match[at][0] != args->line)
        {
            continue;
        }
        const int current =
            (args->editor->frame->find.current >= 0LL) && ((unsigned long long)args->editor->frame->find.current == at);
        if (args->boxed && !current)
        {
            continue;
        }
        const GuiColor ground = current ? args->palette->match_on : args->palette->match;
        EMBED_CALL(editor_cells_drawn, EditorCtx, .steps = args->steps, .raster = raster, .row_rect = args->row_rect,
                   .text_x = args->text_x, .cell = args->cell, .clip = args->clip, .boxed = args->boxed,
                   .thick = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 1, .scale = scale),
                   .color = args->boxed ? args->palette->signal : ground,
                   .from = EMBED_CALL(editor_cell_get, EditorCtx, .editor = args->editor,
                                      .line_line_pointer = args->stored_line, .col = args->editor->frame->match[at][1]),
                   .to = EMBED_CALL(editor_cell_get, EditorCtx, .editor = args->editor,
                                    .line_line_pointer = args->stored_line, .col = args->editor->frame->match[at][2]));
    }
}

// A field of find's bar drawn in `rect`, with its baseline at `baseline`. It holds `length` bytes of `text`, or the
// message `label` dim where the text is empty. Its edge is lit and the caret shows after `col` units where it is
// `focused`. A character past the basic plane counts two units
EMBED_INLINE void editor_find_field_draw(const EditorCtx *args)
{
    GuiRaster *const raster = args->raster;
    const GuiRect field = args->rect;
    const int scale = args->scale;
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster,
               .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = field, .other = args->place),
               .color = args->palette->editor_background);
    EMBED_CALL(editor_box_draw, EditorCtx, .raster = raster, .rect = field,
               .thick = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 1, .scale = scale),
               .color = args->focused ? args->palette->hover : args->palette->line, .clip = args->place);
    const float text_x =
        (float)(field.x + EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 7, .scale = scale));
    const GuiRect field_clip =
        EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = field, .other = args->place);
    const char *const label = cli_message(args->label);
    const int empty = args->length == 0ULL;
    EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = raster, .glyphs = args->glyphs,
               .face = GUI_FACE_HEAD, .size = args->size, .x_f32 = text_x, .y = args->baseline,
               .text = empty ? label : args->text,
               .length = empty ? cellul.len(&(CatenaFinitaCfg){.src = label, .cap = CLI_LABEL_MAX_LEN}) : args->length,
               .color = empty ? args->palette->text_3 : args->palette->editor_text, .clip = field_clip);
    if (!args->focused)
    {
        return;
    }
    // the caret after as many characters as the cursor's units count
    unsigned long long bytes = 0ULL;
    unsigned long long units = 0ULL;
    while ((bytes < args->length) && (units < args->col))
    {
        unsigned long long consumed = 0ULL;
        const unsigned int character = EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = args->text,
                                                  .size = args->length, .at = bytes, .length = &consumed);
        bytes += (consumed != 0ULL) ? consumed : 1ULL;
        units += (character >= 0x10000u) ? 2ULL : 1ULL;
    }
    const float before =
        EMBED_CALL(gui_glyphs_face_size.text_width, GuiGlyphsFaceSizeCfg, .glyphs = args->glyphs,
                   .face = GUI_FACE_HEAD, .size = args->size, .text = args->text, .length = bytes);
    EMBED_CALL(
        gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster,
        .rect = EMBED_CALL(
            gui_raster_one.rect_intersect, GuiRasterOneCfg,
            .one = (GuiRect){(int)arith_round_f32(text_x + before),
                             field.y + EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 3, .scale = scale),
                             EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 1, .scale = scale),
                             field.height -
                                 EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 6, .scale = scale)},
            .other = args->place),
        .color = args->palette->caret);
}

// Find's bar drawn at the top right of `place`. Its field holds the query, or "Find" dim where the query is empty, and
// the caret where the keys are its own. Under it the replace field shows, where Replace opened it, with "Replace" dim
// where its text is empty. Then the toggles for case, whole words and a pattern, each lit where it is on. Last the
// count, or "No results" where there is none
EMBED_INLINE void editor_find_draw(const EditorCtx *args)
{
    GuiRaster *raster = args->raster;
    GuiGlyphs *glyphs = args->glyphs;
    int scale = args->scale;
    unsigned int size = args->size;
    const int pad = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_FIND_PAD, .scale = scale);
    const int gap = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 4, .scale = scale);
    const int field_width =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_FIND_FIELD, .scale = scale);
    const int toggle_width =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_FIND_TOGGLE, .scale = scale);
    const int count_width =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_FIND_COUNT, .scale = scale);
    const int field_height =
        args->line_height + EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 4, .scale = scale);
    const int pixel_width = pad + field_width + gap + (3 * (toggle_width + gap)) + count_width + pad;
    // the replace field goes under the query's where it shows
    const int fields_height =
        args->editor->frame->find.replace_open ? ((2 * field_height) + gap) : field_height;
    const GuiRect bar = {
        args->place.x + args->place.width -
            EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_FIND_RIGHT, .scale = scale) -
            pixel_width,
        args->place.y, pixel_width, fields_height + (2 * pad)};
    const GuiRect met = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = bar, .other = args->place);
    if (EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = met))
    {
        return;
    }
    EMBED_CALL(gui_raster_rect_color.round, GuiRasterRectColorCfg, .raster = raster, .rect = met,
               .radius =
                   (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 4, .scale = scale),
               .color = args->palette->surface);
    EMBED_CALL(editor_box_draw, EditorCtx, .raster = raster, .rect = bar,
               .thick = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 1, .scale = scale),
               .color = args->palette->widget_line, .clip = args->place);
    const GuiRect field = {bar.x + pad, bar.y + pad, field_width, field_height};
    const int baseline = EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = glyphs,
                                    .face = GUI_FACE_HEAD, .size = size, .top = field.y, .pixel_height = field_height);
    const CliViewFind *const find = &args->editor->frame->find;
    EMBED_CALL(editor_find_field_draw, EditorCtx, .raster = raster, .glyphs = glyphs, .palette = args->palette,
               .size = size, .scale = scale, .place = args->place, .rect = field, .baseline = baseline,
               .text = find->query, .length = find->query_length, .col = find->at,
               .focused = find->focus == CLI_VIEW_FIND_QUERY, .label = "menu.edit.find");
    if (find->replace_open)
    {
        const GuiRect replace_field = {field.x, field.y + field_height + gap, field_width, field_height};
        EMBED_CALL(editor_find_field_draw, EditorCtx, .raster = raster, .glyphs = glyphs, .palette = args->palette,
                   .size = size, .scale = scale, .place = args->place, .rect = replace_field,
                   .baseline = baseline + field_height + gap, .text = find->replace, .length = find->replace_length,
                   .col = find->replace_at, .focused = find->focus == CLI_VIEW_FIND_REPLACE,
                   .label = "menu.edit.replace");
    }
    static const char *const s_toggle[3] = {"Aa", "ab", ".*"};
    const int on[3] = {args->editor->frame->find.match_case, args->editor->frame->find.word_text,
                       args->editor->frame->find.regex};
    int x = field.x + field_width + gap;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        const GuiRect toggle = {x, field.y, toggle_width, field_height};
        if (on[at])
        {
            EMBED_CALL(
                gui_raster_rect_color.round, GuiRasterRectColorCfg, .raster = raster,
                .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = toggle, .other = args->place),
                .radius =
                    (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 4, .scale = scale),
                .color = args->palette->selection);
            EMBED_CALL(editor_box_draw, EditorCtx, .raster = raster, .rect = toggle,
                       .thick = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 1, .scale = scale),
                       .color = args->palette->hover, .clip = args->place);
        }
        const float label_width = EMBED_CALL(gui_glyphs_face_size.text_width, GuiGlyphsFaceSizeCfg, .glyphs = glyphs,
                                             .face = GUI_FACE_HEAD, .size = size, .text = s_toggle[at], .length = 2ULL);
        EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = raster, .glyphs = glyphs,
                   .face = GUI_FACE_HEAD, .size = size,
                   .x_f32 = (float)toggle.x + (((float)toggle_width - label_width) / 2.0f), .y = baseline,
                   .text = s_toggle[at], .length = 2ULL,
                   .color = on[at] ? args->palette->editor_text : args->palette->text_2, .clip = args->place);
        x += toggle_width + gap;
    }
    char count_text[64];
    VerbaLinea count = {count_text, sizeof(count_text), 0ULL};
    if (args->editor->frame->find.count == 0ULL)
    {
        mmgr_line_put(&count, cli_message("editor.no-results"));
    }
    else
    {
        // the count of the matches holds the current match
        mmgr_line_decimal(&count,
                          (args->editor->frame->find.current >= 0LL)
                              ? (unsigned long long)args->editor->frame->find.current + 1ULL
                              : 0ULL,
                          1u);
        mmgr_line_put(&count, " of ");
        mmgr_line_decimal(&count, args->editor->frame->find.count, 1u);
    }
    EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = raster, .glyphs = glyphs,
               .face = GUI_FACE_HEAD, .size = size,
               .x_f32 = (float)(x + EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 4, .scale = scale)),
               .y = baseline, .text = count_text, .length = count.at, .color = args->palette->text_2,
               .clip = args->place);
}

// The ground of the row `row_rect` of `line`, its stored row at `stored_line`. It is the current line's where the
// cursor is on it and nothing is `selected`. Else it is the span of the selection from `selected_from` to `selected_to`
// that the line holds. The row's text starts at `text_x` with cells `cell` wide, inside `clip`
EMBED_INLINE void editor_selection_draw(const EditorCtx *args)
{
    const unsigned long long line = args->line;
    if ((line == args->editor->frame->cursor.line) && !args->selected)
    {
        EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = args->raster,
                   .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->row_rect,
                                      .other = args->place),
                   .color = args->palette->current);
    }
    if (!args->selected || (line < args->selected_from.line) || (line > args->selected_to.line))
    {
        return;
    }
    // A block in Column Selection Mode: on each line the span between the anchor's and the cursor's units. A block of
    // no width shows as a caret's bar on each of its lines
    const CliViewFrame *const frame = args->editor->frame;
    if (args->editor->column && (frame->anchor.line != frame->cursor.line))
    {
        const unsigned long long low = (frame->anchor.col < frame->cursor.col) ? frame->anchor.col : frame->cursor.col;
        const unsigned long long high = (frame->anchor.col < frame->cursor.col) ? frame->cursor.col : frame->anchor.col;
        const unsigned long long low_cell = EMBED_CALL(editor_cell_get, EditorCtx, .editor = args->editor,
                                                       .line_line_pointer = args->stored_line, .col = low);
        const unsigned long long high_cell = EMBED_CALL(editor_cell_get, EditorCtx, .editor = args->editor,
                                                        .line_line_pointer = args->stored_line, .col = high);
        if (high_cell > low_cell)
        {
            EMBED_CALL(editor_cells_drawn, EditorCtx, .steps = args->steps, .raster = args->raster,
                       .row_rect = args->row_rect, .text_x = args->text_x, .cell = args->cell, .clip = args->clip,
                       .boxed = 0, .color = args->palette->selection, .from = low_cell, .to = high_cell);
            return;
        }
        // the cells of a row in view are far inside what a float represents
        const long long edge = EMBED_CALL(font_line.edge, FontLineCfg, .line = args->steps, .cell = low_cell);
        const int bar_left = (int)arith_round_f32(args->text_x + ((float)edge * args->cell));
        const int bar = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 2, .scale = args->scale);
        EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = args->raster,
                   .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                      .one = (GuiRect){bar_left, args->row_rect.y, bar, args->line_height},
                                      .other = args->clip),
                   .color = args->palette->caret);
        return;
    }
    const unsigned long long start_cell =
        (line == args->selected_from.line)
            ? EMBED_CALL(editor_cell_get, EditorCtx, .editor = args->editor, .line_line_pointer = args->stored_line,
                         .col = args->selected_from.col)
            : 0ULL;
    const unsigned long long end_cell =
        (line == args->selected_to.line)
            ? EMBED_CALL(editor_cell_get, EditorCtx, .editor = args->editor, .line_line_pointer = args->stored_line,
                         .col = args->selected_to.col)
            : EMBED_CALL(editor_cell_get, EditorCtx, .editor = args->editor, .line_line_pointer = args->stored_line,
                         .col = ~0ULL) +
                  1ULL;
    EMBED_CALL(editor_cells_drawn, EditorCtx, .steps = args->steps, .raster = args->raster, .row_rect = args->row_rect,
               .text_x = args->text_x, .cell = args->cell, .clip = args->clip, .boxed = 0,
               .color = args->palette->selection, .from = start_cell, .to = end_cell);
}

// The selection of each cursor of the view beside its own, the span of it that `line` holds, on the ground of the
// selection. The row `row_rect` of `line` has its stored row at `stored_line`, its text from `text_x` with cells
// `cell` wide, inside `clip`
EMBED_INLINE void editor_others_draw(const EditorCtx *args)
{
    const CliViewFrame *const frame = args->editor->frame;
    const unsigned long long line = args->line;
    for (unsigned int each = 0u; each < frame->others; each += 1u)
    {
        const CliViewFrameCursor *const one = &frame->other[each];
        const int anchored = (one->anchor.line < one->cursor.line) ||
                             ((one->anchor.line == one->cursor.line) && (one->anchor.col < one->cursor.col));
        const CliPosition from = anchored ? one->anchor : one->cursor;
        const CliPosition to = anchored ? one->cursor : one->anchor;
        if (((from.line == to.line) && (from.col == to.col)) || (line < from.line) || (line > to.line))
        {
            continue;
        }
        const unsigned long long start_cell = (line == from.line)
                                                  ? EMBED_CALL(editor_cell_get, EditorCtx, .editor = args->editor,
                                                               .line_line_pointer = args->stored_line, .col = from.col)
                                                  : 0ULL;
        const unsigned long long end_cell = (line == to.line)
                                                ? EMBED_CALL(editor_cell_get, EditorCtx, .editor = args->editor,
                                                             .line_line_pointer = args->stored_line, .col = to.col)
                                                : EMBED_CALL(editor_cell_get, EditorCtx, .editor = args->editor,
                                                             .line_line_pointer = args->stored_line, .col = ~0ULL) +
                                                      1ULL;
        EMBED_CALL(editor_cells_drawn, EditorCtx, .steps = args->steps, .raster = args->raster,
                   .row_rect = args->row_rect, .text_x = args->text_x, .cell = args->cell, .clip = args->clip,
                   .boxed = 0, .color = args->palette->selection, .from = start_cell, .to = end_cell);
    }
}

// A box drawn about each bracket of the pair at the cursor that is on `line`, its stored row at `stored_line`. The box
// is in the row `row_rect`, whose text starts at `text_x` with cells `cell` wide, inside `clip`
EMBED_INLINE void editor_pair_draw(const EditorCtx *args)
{
    for (unsigned int each = 0u; args->editor->frame->has_pair && (each < 2u); each += 1u)
    {
        if (args->editor->frame->pair[each].line != args->line)
        {
            continue;
        }
        const unsigned long long pair_cell =
            EMBED_CALL(editor_cell_get, EditorCtx, .editor = args->editor, .line_line_pointer = args->stored_line,
                       .col = args->editor->frame->pair[each].col);
        EMBED_CALL(editor_cells_drawn, EditorCtx, .steps = args->steps, .raster = args->raster,
                   .row_rect = args->row_rect, .text_x = args->text_x, .cell = args->cell, .clip = args->clip,
                   .boxed = 1,
                   .thick = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 1, .scale = args->scale),
                   .color = args->palette->caret, .from = pair_cell, .to = pair_cell + 1ULL);
    }
}

// Git Blame's column for the line `line`, at the gutter's left with its baseline at `y`. It shows the author of the
// line's commit, cut to GUI_EDITOR_HISTORY_AUTHOR bytes, and its day as year, month and day. A line that no commit
// holds shows nothing, and so does every line while Git Blame is off
EMBED_INLINE void editor_history_draw(const EditorCtx *args)
{
    const CliLineHistory *const history = args->editor->history;
    if ((history == NULL) || (args->line >= history->lines) || (history->line[args->line] < 0))
    {
        return;
    }
    // a line's commit is among the commits where it is not negative
    const CliLineCommit *const commit = &history->commit[(unsigned int)history->line[args->line]];
    const char *const author =
        EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &history->text, .at = commit->author);
    CliCivil civil = {1970u, 1u, 1u, 0u, 0u};
    EMBED_CALL(cli_clock_civil, CliClockCivilCtx, .seconds = commit->when, .civil_out = &civil);
    char said[GUI_EDITOR_HISTORY_AUTHOR + 16u];
    VerbaLinea line = {said, sizeof(said), 0ULL};
    // the author's name ends where a second name in brackets starts after it
    const char *const bracket =
        cellul.find(&(CatenaFinitaCfg){.src = author, .cap = CLI_POOL_BYTES, .other = " (", .other_cap = 3ULL});
    const unsigned long long length = (bracket != NULL)
                                          ? (unsigned long long)(bracket - author)
                                          : cellul.len(&(CatenaFinitaCfg){.src = author, .cap = CLI_POOL_BYTES});
    mmgr_line_put_n(&line, author, (length < GUI_EDITOR_HISTORY_AUTHOR) ? length : GUI_EDITOR_HISTORY_AUTHOR);
    mmgr_line_ch(&line, ' ');
    mmgr_line_decimal(&line, civil.year, 4u);
    mmgr_line_ch(&line, '-');
    mmgr_line_decimal(&line, civil.month, 2u);
    mmgr_line_ch(&line, '-');
    mmgr_line_decimal(&line, civil.day, 2u);
    const int left = args->place.x + EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_GUTTER_BEFORE,
                                                .scale = args->scale);
    const float width = (float)GUI_EDITOR_HISTORY_CELLS * args->cell;
    const GuiRect clip = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->place,
                                    .other = (GuiRect){left, args->place.y, (int)width, args->place.height});
    (void)EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = args->raster,
                     .glyphs = args->glyphs, .face = GUI_FACE_CODE, .size = args->size, .x_f32 = (float)left,
                     .y = args->y, .text = said, .length = mmgr_line_ok(&line) ? line.at : 0ULL,
                     .color = args->palette->text_3, .clip = clip);
}

// The row `row_rect` of `line`, its stored row at `stored_line` and the frame's row `at`. It draws the row's ground and
// selection, and the find's matches under it. Then its number, which ends at `numbers_right`, and Git Blame's
// column. Then its fold's mark, and its text from `text_x` with its baseline at `y`. Last, what a closed fold hides
// after it, the bracket pair's boxes and the matches boxed over it
EMBED_INLINE void editor_row_draw(const EditorCtx *args)
{
    GuiRaster *const raster = args->raster;
    const unsigned long long line = args->line;
    const CliViewFrameRow *const stored_line = args->stored_line;
    const int find_open = args->editor->frame->find.open;
    const CliViewFrameFold *const fold = EMBED_CALL(editor_fold_on, EditorCtx, .editor = args->editor, .line = line);
    const int folded = (fold != NULL) && fold->closed;
    EMBED_CALL(editor_steps_laid, EditorCtx, .editor = args->editor, .line_line_pointer = stored_line,
               .steps_out = &s_row_steps);
    const FontLine *const steps = &s_row_steps;
    EMBED_CALL(editor_selection_draw, EditorCtx, .editor = args->editor, .raster = raster, .palette = args->palette,
               .line = line, .stored_line = stored_line, .row_rect = args->row_rect, .place = args->place,
               .text_x = args->text_x, .cell = args->cell, .line_height = args->line_height, .clip = args->clip,
               .selected = args->selected, .selected_from = args->selected_from, .selected_to = args->selected_to,
               .steps = steps, .scale = args->scale);
    // the sticky rows after the rows on display show no selection
    if (args->at < args->editor->frame->count)
    {
        EMBED_CALL(editor_others_draw, EditorCtx, .editor = args->editor, .raster = raster, .palette = args->palette,
                   .line = line, .stored_line = stored_line, .row_rect = args->row_rect, .text_x = args->text_x,
                   .cell = args->cell, .clip = args->clip, .steps = steps);
    }
    if (find_open)
    {
        EMBED_CALL(editor_matches_draw, EditorCtx, .editor = args->editor, .stored_line = stored_line, .line = line,
                   .raster = raster, .palette = args->palette, .row_rect = args->row_rect, .text_x = args->text_x,
                   .cell = args->cell, .boxed = 0, .scale = args->scale, .clip = args->clip, .steps = steps);
    }
    // The number, Git Blame's column and the gutter's marks go on a line's first row alone. The rows that a wrapped
    // line goes on to have none
    const int first = stored_line->from == 0ULL;
    char digits[24];
    VerbaLinea number = {digits, sizeof(digits), 0ULL};
    mmgr_line_decimal(&number, line + 1ULL, 1u);
    const float number_width =
        EMBED_CALL(gui_glyphs_face_size.text_width, GuiGlyphsFaceSizeCfg, .glyphs = args->glyphs, .face = GUI_FACE_CODE,
                   .size = args->size, .text = digits, .length = number.at);
    EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = raster, .glyphs = args->glyphs,
               .face = GUI_FACE_CODE, .size = args->size, .x_f32 = (float)args->numbers_right - number_width,
               .y = args->y, .text = digits, .length = first ? number.at : 0ULL, .color = args->palette->number,
               .clip = args->place);
    if (first)
    {
        EMBED_CALL(editor_history_draw, EditorCtx, .editor = args->editor, .raster = raster, .glyphs = args->glyphs,
                   .palette = args->palette, .line = line, .size = args->size, .cell = args->cell, .y = args->y,
                   .scale = args->scale, .place = args->place);
    }
    // a breakpoint's dot before the number, in the error's color
    if (first && (args->editor->path != NULL) &&
        EMBED_CALL(cli_breakpoints.has, CliBreakpointsCfg, .path = args->editor->path, .line = (unsigned int)line))
    {
        const int side = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_EDITOR_BREAKPOINT,
                                    .scale = args->scale);
        const int gap = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_EDITOR_BREAKPOINT_GAP,
                                   .scale = args->scale);
        const GuiRect dot = {args->numbers_right - (int)(number_width + 0.5f) - gap - side,
                             args->row_rect.y + ((args->line_height - side) / 2), side, side};
        EMBED_CALL(gui_raster_rect_color.round, GuiRasterRectColorCfg, .raster = raster,
                   .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = dot, .other = args->place),
                   .radius = (unsigned int)(side / 2), .color = args->palette->error);
    }
    // A bookmark's ribbon in the gutter's space before the numbers, in the signal's color. It takes the middle half of
    // that space, and the row's height less a quarter
    if (first && (args->editor->path != NULL) &&
        EMBED_CALL(cli_bookmarks.has, CliBookmarksCfg, .path = args->editor->path, .line = (unsigned int)line))
    {
        const int before =
            EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_GUTTER_BEFORE, .scale = args->scale);
        const int width = (before / 2 > 1) ? (before / 2) : 1;
        const int height = args->line_height - (args->line_height / 4);
        const GuiRect ribbon = {args->place.x + ((before - width) / 2),
                                args->row_rect.y + ((args->line_height - height) / 2), width, height};
        EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster,
                   .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = ribbon,
                                      .other = args->place),
                   .color = args->palette->signal);
    }
    if (folded && first)
    {
        EMBED_CALL(editor_fold_mark, EditorCtx, .raster = raster,
                   .x_i32 = args->numbers_right +
                            EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 4, .scale = args->scale),
                   .middle = args->row_rect.y + (args->line_height / 2),
                   .pixel_height =
                       EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 7, .scale = args->scale),
                   .color = args->palette->number, .clip = args->place);
    }
    // The text's left is a whole pixel, the gutter's width rounded. The row's mark is the mark that the frame read for
    // its line among the lines in view
    const int marked =
        (args->marks != NULL) && (line >= args->marks_from) && (line < args->marks_from + args->marks_count);
    EMBED_CALL(gui_gutter.mark_draw, GuiGutterCfg, .raster = raster, .palette = args->palette,
               .mark = marked ? args->marks[line - args->marks_from] : CLI_CHANGE_MARK_NONE, .rect = args->row_rect,
               .text_x = (int)args->text_x, .scale = args->scale, .clip = args->place);
    EMBED_CALL(editor_line_draw, EditorCtx, .editor = args->editor, .line_line_pointer = stored_line, .at = args->at,
               .raster = raster, .glyphs = args->glyphs, .palette = args->palette, .x = args->text_x, .y = args->y,
               .cell = args->cell, .size = args->size, .clip = args->clip, .row_rect = args->row_rect,
               .scale = args->scale, .steps = steps);
    // The folded mark and the plugins' marks go after the line's end, the plugins' marks after the folded mark
    const unsigned int plugin_at = EMBED_CALL(editor_plugin_first, EditorCtx, .plugin_marks = args->plugin_marks,
                                              .plugin_marked = args->plugin_marked, .line = line);
    const int plugin_marked = (plugin_at < args->plugin_marked) && (args->plugin_marks[plugin_at].line == line);
    if (folded || plugin_marked)
    {
        float after = args->text_x + ((float)(EMBED_CALL(editor_cell_get, EditorCtx, .editor = args->editor,
                                                         .line_line_pointer = stored_line, .col = ~0ULL) +
                                              1ULL) *
                                      args->cell);
        if (folded)
        {
            after = EMBED_CALL(editor_folded_draw, EditorCtx, .editor = args->editor, .fold = fold, .raster = raster,
                               .glyphs = args->glyphs, .palette = args->palette, .x = after, .top = args->row_rect.y,
                               .baseline = args->y, .line_height = args->line_height, .cell = args->cell,
                               .size = args->size, .scale = args->scale, .clip = args->clip) +
                    args->cell;
        }
        if (plugin_marked)
        {
            EMBED_CALL(editor_plugin_marks_draw, EditorCtx, .raster = raster, .glyphs = args->glyphs,
                       .palette = args->palette, .plugin_marks = args->plugin_marks,
                       .plugin_marked = args->plugin_marked, .at = plugin_at, .line = line, .x = after + args->cell,
                       .baseline = args->y, .row_rect = args->row_rect, .line_height = args->line_height,
                       .cell = args->cell, .size = args->size, .scale = args->scale, .place = args->place,
                       .clip = args->clip);
        }
    }
    EMBED_CALL(editor_pair_draw, EditorCtx, .editor = args->editor, .raster = raster, .palette = args->palette,
               .line = line, .stored_line = stored_line, .row_rect = args->row_rect, .text_x = args->text_x,
               .cell = args->cell, .line_height = args->line_height, .scale = args->scale, .clip = args->clip,
               .steps = steps);
    if (find_open)
    {
        EMBED_CALL(editor_matches_draw, EditorCtx, .editor = args->editor, .stored_line = stored_line, .line = line,
                   .raster = raster, .palette = args->palette, .row_rect = args->row_rect, .text_x = args->text_x,
                   .cell = args->cell, .boxed = 1, .scale = args->scale, .clip = args->clip, .steps = steps);
    }
}

// the cells of the grid that `length` bytes of `text` take, each character at the width that the loaded fonts give it
EMBED_INLINE unsigned long long editor_text_cells(const EditorCtx *args)
{
    unsigned long long cells = 0ULL;
    unsigned long long at = 0ULL;
    while (at < args->length)
    {
        unsigned long long consumed = 0ULL;
        const unsigned int character = EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = args->text,
                                                  .size = args->length, .at = at, .length = &consumed);
        at += (consumed != 0ULL) ? consumed : 1ULL;
        cells += EMBED_CALL(cli_plugins_font.width, CliPluginsFontCfg, .code = character);
    }
    return cells;
}

// The text entry of the comms layer (entry.h) drawn at the cursor, where the editor shows the view on display. The
// composition goes over the cursor's cells on the editor's ground, with a line under it. The candidate list goes
// under the cursor's row, a row for each candidate after its number. The candidate selected is on the selection's
// ground
EMBED_INLINE void editor_entry_draw(const EditorCtx *args)
{
    const CliEntry *const entry = cli_entry_state();
    const CliViewFrame *const frame = args->editor->frame;
    if ((entry->length == 0ULL) && (entry->candidates == 0u))
    {
        return;
    }
    const int displayed = cli_view_displayed();
    char key[CLI_NAME_MAX_LEN];
    // the place of the view on display is not negative where it is among the views
    if ((displayed < 0) || !cli_view_key(&(CliViewAtCfg){.at = (unsigned int)displayed, .key_out = key}) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = key, .other = frame->key, .cap = CLI_NAME_MAX_LEN}))
    {
        return;
    }
    GuiRect at = {0, 0, 0, 0};
    if (!EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg, .editor_read = args->editor,
                    .place = args->place, .cell = args->cell, .scale = args->scale, .line = frame->cursor.line,
                    .col = frame->cursor.col, .past = frame->cursor_past, .rect = &at))
    {
        return;
    }
    const int pixel = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 1, .scale = args->scale);
    if (entry->length != 0ULL)
    {
        const unsigned long long cells =
            EMBED_CALL(editor_text_cells, EditorCtx, .text = entry->compose, .length = entry->length);
        // the cells of a composition are far inside what a float and an int represent
        const GuiRect ground = {at.x, at.y, (int)arith_round_f32((float)cells * args->cell), at.height};
        EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = args->raster,
                   .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = ground, .other = args->clip),
                   .color = args->palette->editor_background);
        (void)EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = args->raster,
                         .glyphs = args->glyphs, .face = GUI_FACE_CODE, .size = args->size, .x_f32 = (float)at.x,
                         .y = at.y + args->baseline, .text = entry->compose, .length = entry->length,
                         .color = args->palette->editor_text, .clip = args->clip);
        EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = args->raster,
                   .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                      .one = (GuiRect){at.x, at.y + at.height - (2 * pixel), ground.width, pixel},
                                      .other = args->clip),
                   .color = args->palette->editor_text);
    }
    if (entry->candidates == 0u)
    {
        return;
    }
    unsigned long long widest = 0ULL;
    for (unsigned int each = 0u; each < entry->candidates; each += 1u)
    {
        const unsigned long long cells = EMBED_CALL(editor_text_cells, EditorCtx, .text = entry->candidate[each],
                                                    .length = entry->candidate_length[each]);
        widest = (cells > widest) ? cells : widest;
    }
    // The list's box: a cell before each number, the number and a cell after it, then the widest candidate and a cell.
    // Its cells and its rows are far inside what a float and an int represent
    const GuiRect list = {at.x, at.y + at.height, (int)arith_round_f32((float)(widest + 4ULL) * args->cell),
                          (int)entry->candidates * args->line_height};
    const GuiRect shown = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = list, .other = args->place);
    if (EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = shown))
    {
        return;
    }
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = args->raster, .rect = shown,
               .color = args->palette->surface);
    for (unsigned int each = 0u; each < entry->candidates; each += 1u)
    {
        const GuiRect row = {list.x, list.y + ((int)each * args->line_height), list.width, args->line_height};
        if (each == entry->selected)
        {
            EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = args->raster,
                       .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = row,
                                          .other = args->place),
                       .color = args->palette->selection);
        }
        // the number that takes the candidate: 1 to 9, then 0 for the tenth
        const char number = (char)('0' + ((each + 1u) % 10u));
        (void)EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = args->raster,
                         .glyphs = args->glyphs, .face = GUI_FACE_CODE, .size = args->size,
                         .x_f32 = (float)list.x + args->cell, .y = row.y + args->baseline, .text = &number,
                         .length = 1ULL, .color = args->palette->text_3, .clip = args->place);
        (void)EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = args->raster,
                         .glyphs = args->glyphs, .face = GUI_FACE_CODE, .size = args->size,
                         .x_f32 = (float)list.x + (3.0f * args->cell), .y = row.y + args->baseline,
                         .text = entry->candidate[each], .length = entry->candidate_length[each],
                         .color = args->palette->editor_text, .clip = args->place);
    }
    EMBED_CALL(editor_box_draw, EditorCtx, .raster = args->raster, .rect = list, .thick = pixel,
               .color = args->palette->widget_line, .clip = args->place);
}

void gui_editor_draw(const GuiEditorPositionScaleCfg *args)
{
    GuiRaster *raster = args->raster;
    GuiGlyphs *glyphs = args->glyphs;
    int scale = args->scale;
    if ((args->editor->frame == NULL) || EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = args->place))
    {
        return;
    }
    // the code's size and its line in pixels at the scale, the size a whole pixel
    const unsigned int size =
        (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_CODE_SIZE, .scale = scale);
    const int line_height =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_CODE_LINE, .scale = scale);
    const float cell =
        EMBED_CALL(gui_glyphs_face_character.cell, GuiGlyphsFaceLetterCfg, .glyphs = glyphs, .size = size);
    const int gutter = EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg,
                                  .editor_read = args->editor, .cell = cell, .scale = scale);
    // the baseline inside a row, from the row's top
    const int baseline = EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = glyphs,
                                    .face = GUI_FACE_CODE, .size = size, .top = 0, .pixel_height = line_height);
    const int numbers_right =
        args->place.x + gutter -
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_GUTTER_AFTER, .scale = scale);
    const float text_x =
        EMBED_CALL(editor_text_x, EditorCtx, .editor = args->editor, .x_i32 = args->place.x + gutter, .cell = cell);
    const GuiRect text_clip = EMBED_CALL(
        gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->place,
        .other = (GuiRect){args->place.x + gutter, args->place.y, args->place.width - gutter, args->place.height});
    // The frame's first row is `scroll_y` pixels above the editor's top. Thus the rows run that much further down.
    // Each part of a row clips to the editor
    const int scroll_y = args->editor->scroll_y;
    const int rows = (line_height > 0) ? (args->place.height + scroll_y + line_height - 1) / line_height : 0;
    // the selection's ends in order
    const int anchored = (args->editor->frame->anchor.line < args->editor->frame->cursor.line) ||
                         ((args->editor->frame->anchor.line == args->editor->frame->cursor.line) &&
                          (args->editor->frame->anchor.col < args->editor->frame->cursor.col));
    const CliPosition selected_from = anchored ? args->editor->frame->anchor : args->editor->frame->cursor;
    const CliPosition selected_to = anchored ? args->editor->frame->cursor : args->editor->frame->anchor;
    const int selected = ((selected_from.line != selected_to.line) || (selected_from.col != selected_to.col));
    // the first row drawn is the first line stored at or below the view's top
    unsigned int start = 0u;
    while ((start < args->editor->frame->count) && (args->editor->frame->top > args->editor->frame->row[start].number))
    {
        start += 1u;
    }
    // The change marks of the lines in view, from the first row's line to the last's. The code reads them off the
    // store's diff once for the frame into a temporary cell
    unsigned int last = start;
    for (int row = 0; row < rows; row += 1)
    {
        const unsigned int at = start + (unsigned int)row;
        if ((at >= args->editor->frame->count) || (args->editor->frame->row[at].number >= args->editor->frame->lines))
        {
            break;
        }
        last = at;
    }
    const unsigned long long marks_from =
        (start < args->editor->frame->count) ? args->editor->frame->row[start].number : 0ULL;
    const unsigned long long marks_count =
        (start < args->editor->frame->count) ? (args->editor->frame->row[last].number + 1ULL - marks_from) : 0ULL;
    unsigned char *const marks = ((args->key != NULL) && (marks_count != 0ULL))
                                     ? g_platform_guard->temporary_buf_alloc(marks_count, g_cli_views_owner)
                                     : NULL;
    if (marks != NULL)
    {
        EMBED_CALL(cli_document_change.marks, CliChangeCfg, .key = args->key, .line = marks_from,
                   .count = (unsigned int)marks_count, .marks_out = marks);
    }
    // The plugins' marks of the lines in view, in the order of their lines. The code counts them, takes a temporary
    // cell of their count, then reads them once for the frame. The key's path from the tree's top comes after its head
    const int keyed =
        (args->key != NULL) &&
        cellul.starts(&(CatenaFinitaCfg){.src = args->key, .other = CLI_VIEW_KEY_HEAD, .cap = CLI_PATH_MAX_LEN});
    const char *const marked_path = keyed ? args->key + (sizeof(CLI_VIEW_KEY_HEAD) - 1u) : NULL;
    const unsigned int plugin_count = ((marked_path != NULL) && (marks_count != 0ULL))
                                          ? EMBED_CALL(cli_scripts_marks.counted, CliScriptsMarksCfg,
                                                       .path = marked_path, .line = marks_from, .lines = marks_count)
                                          : 0u;
    CliScriptsMark *const plugin_marks =
        (plugin_count != 0u) ? g_platform_guard->temporary_buf_alloc(
                                   (unsigned long long)plugin_count * sizeof(CliScriptsMark), g_cli_views_owner)
                             : NULL;
    const unsigned int plugin_marked =
        (plugin_marks != NULL)
            ? EMBED_CALL(cli_scripts_marks.read, CliScriptsMarksCfg, .path = marked_path, .line = marks_from,
                         .lines = marks_count, .marks_out = plugin_marks, .capacity = plugin_count)
            : 0u;
    for (int row = 0; row < rows; row += 1)
    {
        // a row's count is not negative
        const unsigned int at = start + (unsigned int)row;
        if ((at >= args->editor->frame->count) || (args->editor->frame->row[at].number >= args->editor->frame->lines))
        {
            break;
        }
        EMBED_CALL(editor_row_draw, EditorCtx, .editor = args->editor, .raster = raster, .glyphs = glyphs,
                   .palette = args->palette, .place = args->place, .at = at,
                   .line = args->editor->frame->row[at].number, .stored_line = &args->editor->frame->row[at],
                   .y = args->place.y + (row * line_height) - scroll_y + baseline,
                   .row_rect = (GuiRect){text_clip.x, args->place.y + (row * line_height) - scroll_y, text_clip.width,
                                         line_height},
                   .text_x = text_x - ((float)args->editor->frame->row[at].skip * cell), .cell = cell, .size = size,
                   .scale = scale, .clip = text_clip, .numbers_right = numbers_right, .line_height = line_height,
                   .selected = selected, .selected_from = selected_from, .selected_to = selected_to, .marks = marks,
                   .marks_from = marks_from, .marks_count = marks_count, .plugin_marks = plugin_marks,
                   .plugin_marked = plugin_marked);
    }
    g_platform_guard->buf_release(plugin_marks, g_cli_views_owner);
    g_platform_guard->buf_release(marks, g_cli_views_owner);
    // the formatter's line width: a line down the text at its cell column, in the color of the editor's lines
    if (args->editor->margin_line && (args->editor->margin != 0u))
    {
        const int margin_x = (int)(text_x + ((float)args->editor->margin * cell));
        const GuiRect margin_rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = text_clip,
                                               .other = (GuiRect){margin_x, args->place.y, 1, args->place.height});
        EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster, .rect = margin_rect,
                   .color = args->palette->line);
    }
    // the caret of each cursor of the view beside its own, at the ink of the blink of its own, under the sticky rows
    const GuiColor others_ink =
        EMBED_CALL(editor_caret_color, EditorCtx, .palette = args->palette, .text_color = args->editor->caret_color);
    for (unsigned int each = 0u; each < args->editor->frame->others; each += 1u)
    {
        GuiRect at;
        if (EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg, .editor_read = args->editor,
                       .place = args->place, .cell = cell, .scale = scale,
                       .line = args->editor->frame->other[each].cursor.line,
                       .col = args->editor->frame->other[each].cursor.col, .past = 0ULL, .rect = &at))
        {
            const GuiRect bar = {at.x, at.y,
                                 EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 2, .scale = scale),
                                 at.height};
            EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster,
                       .rect =
                           EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = bar, .other = text_clip),
                       .color = others_ink);
        }
    }
    // The sticky rows pinned over the rows at the editor's top. Each is on the widget's ground with its number and its
    // runs as a row displayed, and a line goes along their foot. They are whole for each part of a row that the view
    // scrolls
    for (unsigned int pinned = 0u; pinned < args->editor->frame->stickies; pinned += 1u)
    {
        const unsigned int at = args->editor->frame->count + pinned;
        // the count of sticky rows is far inside what an int represents
        const int row_y = args->place.y + ((int)pinned * line_height);
        // a row the notch is down beside stops short of the notch by the border's bend, inside the border
        const int notched = !EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = args->notch) &&
                            (args->notch.y < row_y + line_height) && (args->notch.y + args->notch.height > row_y) &&
                            (args->notch.x - (int)args->radius < args->place.x + args->place.width);
        const int row_right = notched ? args->notch.x - (int)args->radius : args->place.x + args->place.width;
        if (row_right <= args->place.x)
        {
            continue;
        }
        const GuiRect row_rect = {args->place.x, row_y, row_right - args->place.x, line_height};
        const GuiRect row_clip =
            EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = text_clip,
                       .other = (GuiRect){args->place.x, args->place.y, row_right - args->place.x, args->place.height});
        EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster, .rect = row_rect,
                   .color = args->palette->surface);
        EMBED_CALL(
            editor_row_draw, EditorCtx, .editor = args->editor, .raster = raster, .glyphs = glyphs,
            .palette = args->palette, .place = args->place, .at = at, .line = args->editor->frame->row[at].number,
            .stored_line = &args->editor->frame->row[at], .y = row_rect.y + baseline,
            .row_rect = (GuiRect){row_clip.x, row_rect.y, row_clip.width, line_height}, .text_x = text_x, .cell = cell,
            .size = size, .scale = scale, .clip = row_clip, .numbers_right = numbers_right, .line_height = line_height,
            .selected = 0, .selected_from = selected_from, .selected_to = selected_to);
        if (pinned + 1u == args->editor->frame->stickies)
        {
            EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster,
                       .rect = (GuiRect){args->place.x, row_rect.y + line_height - 1, row_rect.width, 1},
                       .color = args->palette->line);
        }
    }
    EMBED_CALL(editor_entry_draw, EditorCtx, .editor = args->editor, .raster = raster, .glyphs = glyphs,
               .palette = args->palette, .place = args->place, .clip = text_clip, .scale = scale, .size = size,
               .cell = cell, .line_height = line_height, .baseline = baseline);
    if (args->editor->frame->find.open)
    {
        EMBED_CALL(editor_find_draw, EditorCtx, .editor = args->editor, .raster = raster, .glyphs = glyphs,
                   .palette = args->palette, .place = args->place, .scale = scale, .size = size,
                   .line_height = line_height);
    }
}

int gui_editor_sticky_at(const GuiEditorPositionCellScaleCfg *args)
{
    const CliViewFrame *const frame = args->editor_read->frame;
    const int line_height =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_CODE_LINE, .scale = args->scale);
    if ((frame == NULL) || (frame->stickies == 0u) || (line_height <= 0) || (args->y < args->place.y) ||
        (args->x < args->place.x) || (args->x >= args->place.x + args->place.width))
    {
        return 0;
    }
    // the pixel is under the editor's top, and thus the row it is on is not negative
    const unsigned long long pinned = (unsigned long long)((args->y - args->place.y) / line_height);
    if (pinned >= frame->stickies)
    {
        return 0;
    }
    *args->row = frame->row[frame->count + pinned].number;
    return 1;
}
