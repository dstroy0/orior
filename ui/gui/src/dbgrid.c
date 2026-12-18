// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dbgrid.c: the Database tool's grid drawn over the editor from the CLI's columns, rows and cells. The code draws the
// rows in the window of the scroll alone, and tells the grid which rows it shows. The wheel and the keys scroll the
// rows or go to the CLI's grid
#include "dbgrid.h"

#include "../../../includes/command_line/cli_internal.h"
#include "../../cli/src/databases/db_grid.h"

typedef struct
{
    const GuiWorkCfg *work;
    int pixels;
    GuiRect rect;
    unsigned int face;
    unsigned int size;
    float x_f32;
    const char *text;
    unsigned long long length;
    GuiColor color;
    int rows;
} DbgridCtx;

// `pixels` of the page at the frame's scale
EMBED_INLINE int dbgrid_scaled(const DbgridCtx *args)
{
    return EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = args->pixels,
                      .scale = args->work->frame->scale);
}

// the bar at the view's top
EMBED_INLINE GuiRect dbgrid_bar(const DbgridCtx *args)
{
    const GuiRect rect = args->work->rect;
    return (GuiRect){rect.x, rect.y, rect.width,
                     EMBED_CALL(dbgrid_scaled, DbgridCtx, .work = args->work, .pixels = GUI_DBGRID_BAR)};
}

// the body under the bar: the labels' row, then the rows
EMBED_INLINE GuiRect dbgrid_body(const DbgridCtx *args)
{
    const GuiRect rect = args->work->rect;
    const GuiRect bar = EMBED_CALL(dbgrid_bar, DbgridCtx, .work = args->work);
    const int top = bar.y + bar.height;
    return (GuiRect){rect.x, top, rect.width, rect.y + rect.height - top};
}

// how many whole rows the body shows under the labels' row
EMBED_INLINE unsigned int dbgrid_displayed(const DbgridCtx *args)
{
    const GuiRect body = EMBED_CALL(dbgrid_body, DbgridCtx, .work = args->work);
    const int row = EMBED_CALL(dbgrid_scaled, DbgridCtx, .work = args->work, .pixels = GUI_DBGRID_ROW);
    // a height and a row's both are positive where the code divides by them
    return ((row > 0) && (body.height > row)) ? (unsigned int)((body.height - row) / row) : 0u;
}

// `length` bytes of `text` drawn from `x_f32` in `face` at `size` page pixels, its baseline centered in `rect`, cut to
// `rect` inside the view: the x after it
EMBED_INLINE float dbgrid_text(const DbgridCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    // a text size is far inside an int and stays positive at any scale
    const unsigned int size =
        (unsigned int)EMBED_CALL(dbgrid_scaled, DbgridCtx, .work = work, .pixels = (int)args->size);
    return EMBED_CALL(
        gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = work->raster, .glyphs = work->glyphs,
        .face = args->face, .size = size, .x_f32 = args->x_f32,
        .y = EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = work->glyphs, .face = args->face,
                        .size = size, .top = args->rect.y, .pixel_height = args->rect.height),
        .text = args->text, .length = args->length, .color = args->color,
        .clip = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->rect, .other = work->rect));
}

// a character's width in the code face at the row's size
EMBED_INLINE float dbgrid_cell(const DbgridCtx *args)
{
    // a text size is far inside an int and stays positive at any scale
    const unsigned int size =
        (unsigned int)EMBED_CALL(dbgrid_scaled, DbgridCtx, .work = args->work, .pixels = (int)GUI_DBGRID_SIZE);
    return EMBED_CALL(gui_glyphs_face_character.cell, GuiGlyphsFaceLetterCfg, .glyphs = args->work->glyphs,
                      .size = size);
}

// the bar drawn: the grid's title, its sentence quieter after it, and the line under it
EMBED_INLINE void dbgrid_bar_draw(const DbgridCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiRect bar = EMBED_CALL(dbgrid_bar, DbgridCtx, .work = work);
    const int pad = EMBED_CALL(dbgrid_scaled, DbgridCtx, .work = work, .pixels = GUI_DBGRID_PAD);
    unsigned long long length = 0ULL;
    const char *text = EMBED_CALL(cli_db_grid.title, CliDbGridCfg, .length_out = &length);
    const float after = EMBED_CALL(dbgrid_text, DbgridCtx, .work = work, .face = GUI_FACE_HEAD_BOLD,
                                   .size = GUI_DBGRID_BAR_SIZE, .x_f32 = (float)(bar.x + pad), .text = text,
                                   .length = length, .color = work->palette->text, .rect = bar);
    text = EMBED_CALL(cli_db_grid.head_text, CliDbGridCfg, .length_out = &length);
    (void)EMBED_CALL(dbgrid_text, DbgridCtx, .work = work, .face = GUI_FACE_HEAD, .size = GUI_DBGRID_BAR_SIZE,
                     .x_f32 = after + (float)pad, .text = text, .length = length, .color = work->palette->text_2,
                     .rect = bar);
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = work->raster,
               .rect = (GuiRect){bar.x, bar.y + bar.height - 1, bar.width, 1}, .color = work->palette->line);
}

// The columns' labels in the body's first row, and the rows under them from the one scrolled to. A row of cells puts
// each cell at its column's start, a number at the column's right. Any other row is its one line. The grid learns
// which rows the view shows
EMBED_INLINE void dbgrid_body_draw(const DbgridCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiPalette *const palette = work->palette;
    const GuiRect body = EMBED_CALL(dbgrid_body, DbgridCtx, .work = work);
    const int pad = EMBED_CALL(dbgrid_scaled, DbgridCtx, .work = work, .pixels = GUI_DBGRID_PAD);
    const int height = EMBED_CALL(dbgrid_scaled, DbgridCtx, .work = work, .pixels = GUI_DBGRID_ROW);
    const float cell = EMBED_CALL(dbgrid_cell, DbgridCtx, .work = work);
    const float left = (float)(body.x + pad);
    const unsigned int columns = EMBED_CALL(cli_db_grid.columns, CliDbGridCfg, .at = 0ULL);
    const GuiRect labels = {body.x, body.y, body.width, height};
    for (unsigned int column_at = 0u; column_at < columns; column_at += 1u)
    {
        CliDbGridColumn column;
        if (EMBED_CALL(cli_db_grid.column, CliDbGridCfg, .column_at = column_at, .column = &column) &&
            (column.start >= 0LL))
        {
            (void)EMBED_CALL(dbgrid_text, DbgridCtx, .work = work, .face = GUI_FACE_CODE_BOLD, .size = GUI_DBGRID_SIZE,
                             .x_f32 = left + ((float)column.start * cell), .text = column.label,
                             .length = column.label_length, .color = palette->text_2, .rect = labels);
        }
    }
    const unsigned long long rows = EMBED_CALL(cli_db_grid.rows, CliDbGridCfg, .at = 0ULL);
    const unsigned long long first = work->work_read->scroll;
    const unsigned long long displayed = EMBED_CALL(dbgrid_displayed, DbgridCtx, .work = work) + 1ULL;
    const unsigned long long last = (first + displayed < rows) ? first + displayed : rows;
    if (last > first)
    {
        EMBED_CALL(cli_db_grid.reach, CliDbGridCfg, .first = first, .last = last - 1ULL);
    }
    for (unsigned long long at = first; at < last; at += 1ULL)
    {
        // the rows drawn are fewer than the body shows, far inside an int
        const GuiRect band = {body.x, body.y + ((int)(at - first + 1ULL) * height), body.width, height};
        CliDbGridRow row;
        if (!EMBED_CALL(cli_db_grid.row, CliDbGridCfg, .at = at, .row = &row))
        {
            break;
        }
        if (row.type != CLI_DB_GRID_ROW_CELLS)
        {
            const GuiColor color = (row.type == CLI_DB_GRID_ROW_FAILURE)  ? palette->error
                                   : (row.type == CLI_DB_GRID_ROW_NOTICE) ? palette->text_2
                                                                          : palette->text_3;
            (void)EMBED_CALL(dbgrid_text, DbgridCtx, .work = work, .face = GUI_FACE_CODE, .size = GUI_DBGRID_SIZE,
                             .x_f32 = left, .text = row.text, .length = row.length, .color = color, .rect = band);
            continue;
        }
        for (unsigned int column_at = 0u; column_at < columns; column_at += 1u)
        {
            CliDbGridColumn column;
            CliDbGridCell value;
            if (!EMBED_CALL(cli_db_grid.column, CliDbGridCfg, .column_at = column_at, .column = &column) ||
                (column.start < 0LL) ||
                !EMBED_CALL(cli_db_grid.cell, CliDbGridCfg, .at = at, .column_at = column_at, .cell = &value))
            {
                continue;
            }
            // A column's width holds the gap after it, and its values go in the width less the gap. A number goes at
            // that part's right, its characters counted as its bytes
            const unsigned int inside =
                (column.width > CLI_DB_GRID_WIDTH_GAP) ? column.width - CLI_DB_GRID_WIDTH_GAP : column.width;
            const unsigned long long shown = (value.length < inside) ? value.length : inside;
            const float right_shift = value.numeric ? (float)(inside - shown) * cell : 0.0f;
            const float start = left + ((float)column.start * cell);
            (void)EMBED_CALL(dbgrid_text, DbgridCtx, .work = work, .face = GUI_FACE_CODE, .size = GUI_DBGRID_SIZE,
                             .x_f32 = start + right_shift, .text = value.text, .length = value.length,
                             .color = value.null ? palette->text_3 : palette->text,
                             .rect = (GuiRect){(int)start, band.y, (int)((float)inside * cell), band.height});
        }
    }
}

static void dbgrid_draw(const GuiWorkCfg *args)
{
    EMBED_CALL(dbgrid_bar_draw, DbgridCtx, .work = args);
    EMBED_CALL(dbgrid_body_draw, DbgridCtx, .work = args);
}

// the view holds no control and no row a press acts on
static int dbgrid_hit(const GuiWorkCfg *args)
{
    (void)args;
    return 0;
}

static unsigned int dbgrid_press(const GuiWorkCfg *args)
{
    (void)args;
    return GUI_WORK_TAKEN;
}

// the scroll moved by `rows` rows, no further than the last row fills the body
EMBED_INLINE void dbgrid_scrolled(const DbgridCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const unsigned long long rows = EMBED_CALL(cli_db_grid.rows, CliDbGridCfg, .at = 0ULL);
    const unsigned long long displayed = EMBED_CALL(dbgrid_displayed, DbgridCtx, .work = work);
    const unsigned long long max = (rows > displayed) ? rows - displayed : 0ULL;
    // the scroll and the rows a turn moves are far fewer than a long long counts
    const long long required = (long long)work->work->scroll + (long long)args->rows;
    // the scroll stays below what an unsigned int counts, the work's own type for it
    const unsigned long long below_max = (required > (long long)max) ? max : (unsigned long long)required;
    work->work->scroll = (required < 0LL) ? 0u : (unsigned int)below_max;
}

static unsigned int dbgrid_wheel(const GuiWorkCfg *args)
{
    EMBED_CALL(dbgrid_scrolled, DbgridCtx, .work = args, .rows = args->rows);
    return GUI_WORK_TAKEN;
}

// Up, Down, PageUp and PageDown scroll the rows. Left, Right, Home and End go to the grid, which moves its columns. Any
// other key passes on
static unsigned int dbgrid_key(const GuiWorkCfg *args)
{
    static const char *const s_scrolls[4] = {"Up", "Down", "PageUp", "PageDown"};
    // the rows the body shows are far fewer than an int counts
    const int displayed = (int)EMBED_CALL(dbgrid_displayed, DbgridCtx, .work = args);
    const int turns[4] = {-1, 1, -displayed, displayed};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_scrolls[at], .cap = 16ULL}))
        {
            EMBED_CALL(dbgrid_scrolled, DbgridCtx, .work = args, .rows = turns[at]);
            return GUI_WORK_TAKEN;
        }
    }
    return EMBED_CALL(cli_db_grid_step.key, CliDbGridStepCfg, .name = args->name) ? GUI_WORK_TAKEN : GUI_WORK_PASSED;
}

// the view takes typed text and does nothing, with the editor under the view kept where it is
static unsigned int dbgrid_text_typed(const GuiWorkCfg *args)
{
    (void)args;
    return GUI_WORK_TAKEN;
}

// the grid emptied as the view closes
static void dbgrid_close(const GuiWorkCfg *args)
{
    (void)args;
    EMBED_CALL(cli_db_grid.clear, CliDbGridCfg, .open = NULL, .title = NULL);
}

const GuiWorkTable gui_dbgrid_table = {
    .name = "grid",
    .draw = dbgrid_draw,
    .hit = dbgrid_hit,
    .press = dbgrid_press,
    .wheel = dbgrid_wheel,
    .key = dbgrid_key,
    .text = dbgrid_text_typed,
    .close = dbgrid_close,
};
