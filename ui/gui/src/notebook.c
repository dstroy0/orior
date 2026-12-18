// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// notebook.c: the notebook drawn over the editor from the model's frame. The code lays out the rows that fit, and
// finds each row by the row height from the frame's top. Also its presses, wheel, keys and text, passed to the model,
// its cells and its kernel
#include "notebook.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/command_line/cli_internal.h"
#include "../../../includes/command_line/commands.h"
#include "../../../includes/editor/document.h"
#include "../../cli/src/notebooks/notebook_cells.h"
#include "../../cli/src/notebooks/notebook_edit.h"
#include "../../cli/src/notebooks/notebook_kernel.h"
#include "../../../includes/text/text.h"

// the key of the notebook that the view shows, empty for none
static char s_key[CLI_NAME_MAX_LEN];

typedef struct
{
    const GuiWorkCfg *work;
    int pixels;
    GuiRect rect;
    GuiRect clip;
    unsigned int face;
    unsigned int size;
    float x_f32;
    const char *text;
    unsigned long long length;
    GuiColor color;
    unsigned int which;
    const char *name;
    int enabled;
    const CliNotebookFrame *frame_read;
    const CliNotebookFrameRow *row_read;
    const char *key;
    unsigned long long units;
} NotebookCtx;

void gui_notebook_show(const char *key)
{
    memor.cpy(&(MemoriaCfg){.dst = s_key,
                            .src = key,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = CLI_NAME_MAX_LEN - 1u}) + 1u});
}

const char *gui_notebook_shown(void)
{
    return s_key;
}

// `pixels` of the page at the frame's scale
EMBED_INLINE int notebook_scaled(const NotebookCtx *args)
{
    return EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = args->pixels,
                      .scale = args->work->frame->scale);
}

// the bar at the view's top
EMBED_INLINE GuiRect notebook_bar(const NotebookCtx *args)
{
    const GuiRect rect = args->work->rect;
    return (GuiRect){rect.x, rect.y, rect.width,
                     EMBED_CALL(notebook_scaled, NotebookCtx, .work = args->work, .pixels = GUI_NOTEBOOK_BAR)};
}

// the body under the bar
EMBED_INLINE GuiRect notebook_body(const NotebookCtx *args)
{
    const GuiRect rect = args->work->rect;
    const GuiRect bar = EMBED_CALL(notebook_bar, NotebookCtx, .work = args->work);
    const int top = bar.y + bar.height;
    return (GuiRect){rect.x, top, rect.width, rect.y + rect.height - top};
}

// how many rows the body shows, the last of them in part
EMBED_INLINE unsigned int notebook_displayed(const NotebookCtx *args)
{
    const GuiRect body = EMBED_CALL(notebook_body, NotebookCtx, .work = args->work);
    const int row = EMBED_CALL(notebook_scaled, NotebookCtx, .work = args->work, .pixels = GUI_NOTEBOOK_ROW);
    // a height and a row's both are positive where the code divides by them
    return ((row > 0) && (body.height > 0)) ? (unsigned int)((body.height + row - 1) / row) : 0u;
}

// The rectangle of the tool `which`, from the bar's right, Stop last. Then the kernel's text, from the bar's left to
// the tools
EMBED_INLINE GuiRect notebook_control(const NotebookCtx *args)
{
    const GuiRect bar = EMBED_CALL(notebook_bar, NotebookCtx, .work = args->work);
    const int pad = EMBED_CALL(notebook_scaled, NotebookCtx, .work = args->work, .pixels = GUI_NOTEBOOK_PAD);
    const int tool = EMBED_CALL(notebook_scaled, NotebookCtx, .work = args->work, .pixels = GUI_NOTEBOOK_TOOL);
    const int y = bar.y + ((bar.height - tool) / 2);
    const int right = bar.x + bar.width - pad;
    if (args->which == GUI_NOTEBOOK_KERNEL)
    {
        const int left = right - (5 * tool) - pad;
        return (GuiRect){bar.x + pad, bar.y, left - bar.x - pad, bar.height};
    }
    // the tools are GUI_NOTEBOOK_RUN_ALL to GUI_NOTEBOOK_STOP, five of them, Stop at the right
    const int from_right = (int)(GUI_NOTEBOOK_STOP - args->which) + 1;
    return (GuiRect){right - (from_right * tool), y, tool, tool};
}

// `length` bytes of `text` drawn from `x_f32` in `face` at `size` page pixels, its baseline centered in `rect`, cut to
// `clip`: the x after it
EMBED_INLINE float notebook_text(const NotebookCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    // a text size is far inside an int and stays positive at any scale
    const unsigned int size =
        (unsigned int)EMBED_CALL(notebook_scaled, NotebookCtx, .work = work, .pixels = (int)args->size);
    return EMBED_CALL(
        gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = work->raster, .glyphs = work->glyphs,
        .face = args->face, .size = size, .x_f32 = args->x_f32,
        .y = EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = work->glyphs, .face = args->face,
                        .size = size, .top = args->rect.y, .pixel_height = args->rect.height),
        .text = args->text, .length = args->length, .color = args->color,
        .clip = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->clip, .other = work->rect));
}

// the width of `length` bytes of `text` in `face` at `size` page pixels
EMBED_INLINE float notebook_width(const NotebookCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    // a text size is far inside an int and stays positive at any scale
    const unsigned int size =
        (unsigned int)EMBED_CALL(notebook_scaled, NotebookCtx, .work = work, .pixels = (int)args->size);
    return EMBED_CALL(gui_glyphs_face_size.text_width, GuiGlyphsFaceSizeCfg, .glyphs = work->glyphs,
                      .face = args->face, .size = size, .text = args->text, .length = args->length);
}

// `rect` filled with `color`, no further than the view
EMBED_INLINE void notebook_fill(const NotebookCtx *args)
{
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = args->work->raster,
               .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->rect,
                                  .other = args->work->rect),
               .color = args->color);
}

// the tool `which` drawn as the icon `name`, quieter where not `enabled`
EMBED_INLINE void notebook_tool_draw(const NotebookCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiRect tool = EMBED_CALL(notebook_control, NotebookCtx, .work = work, .which = args->which);
    // an icon's side is far inside an int and stays positive at any scale
    const unsigned int icon =
        (unsigned int)EMBED_CALL(notebook_scaled, NotebookCtx, .work = work, .pixels = GUI_NOTEBOOK_TOOL_ICON);
    const GuiMask *const mask_bits =
        (work->icons != NULL) ? EMBED_CALL(gui_icons.icon, GuiIconsCfg, .icons = work->icons, .name = args->name,
                                           .size = icon, .stroke = GUI_ICON_STROKE * (float)icon / GUI_ICON_UNITS)
                              : NULL;
    if (mask_bits != NULL)
    {
        // the icon's side is far inside what an int represents
        EMBED_CALL(gui_raster_xy_color.mask_bits, GuiRasterXYColorCfg, .raster = work->raster, .mask_bits = mask_bits,
                   .x = tool.x + ((tool.width - (int)icon) / 2), .y = tool.y + ((tool.height - (int)icon) / 2),
                   .color = args->enabled ? work->palette->text_2 : work->palette->text_3, .clip = work->rect);
    }
}

// the bar drawn: the kernel's text at its left, the tools at its right as the kernel lets them act, and the line under
EMBED_INLINE void notebook_bar_draw(const NotebookCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiPalette *const palette = work->palette;
    const GuiRect bar = EMBED_CALL(notebook_bar, NotebookCtx, .work = work);
    EMBED_CALL(notebook_fill, NotebookCtx, .work = work, .rect = bar, .color = palette->surface);
    const GuiRect kernel = EMBED_CALL(notebook_control, NotebookCtx, .work = work, .which = GUI_NOTEBOOK_KERNEL);
    unsigned long long length = 0ULL;
    const char *const label =
        EMBED_CALL(cli_notebook_kernel_state.label, CliNotebookKernelStateCfg, .key = s_key, .length_out = &length);
    (void)EMBED_CALL(notebook_text, NotebookCtx, .work = work, .face = GUI_FACE_HEAD, .size = GUI_NOTEBOOK_BAR_SIZE,
                     .x_f32 = (float)kernel.x, .text = label, .length = length, .color = palette->link, .rect = bar,
                     .clip = kernel);
    const unsigned int tools =
        EMBED_CALL(cli_notebook_kernel_state.tools, CliNotebookKernelStateCfg, .key = s_key, .length_out = NULL);
    static const char *const s_icons[5] = {"chevron", "launch", "minimize", "refresh", "close"};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        EMBED_CALL(notebook_tool_draw, NotebookCtx, .work = work, .which = GUI_NOTEBOOK_RUN_ALL + at,
                   .name = s_icons[at], .enabled = (tools & (1u << at)) != 0u);
    }
    EMBED_CALL(notebook_fill, NotebookCtx, .work = work, .rect = (GuiRect){bar.x, bar.y + bar.height - 1, bar.width, 1},
               .color = palette->line);
}

// the color of the run name `which` of the text under `key`, from the palette's token colors
EMBED_INLINE GuiColor notebook_name_color(const NotebookCtx *args)
{
    char text[CLI_NAME_MAX_LEN];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    if (!EMBED_CALL(cli_document_names.read, CliDocumentNamesCfg, .key = args->key, .name = args->which, .out = &line))
    {
        return args->work->palette->editor_text;
    }
    const unsigned long long length = mmgr_line_finish(&line);
    return EMBED_CALL(gui_palette_length.token, GuiPaletteLengthCfg, .palette = args->work->palette,
                      .name_read = text, .length = length);
}

// The bytes of the first `units` UTF-16 units of `length` bytes of `text`. A character past U+FFFF takes two units
EMBED_INLINE unsigned long long notebook_units_bytes(const NotebookCtx *args)
{
    unsigned long long at = 0ULL;
    unsigned long long units = 0ULL;
    while ((at < args->length) && (units < args->units))
    {
        unsigned long long consumed = 0ULL;
        const unsigned int character = EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = args->text,
                                                  .size = args->length, .at = at, .length = &consumed);
        at += (consumed != 0ULL) ? consumed : 1ULL;
        units += (character >= 0x10000u) ? 2ULL : 1ULL;
    }
    return at;
}

// A source line, `length` bytes of `text`, drawn from `x_f32` in `rect`. Each run of the line `units` of the text
// under `key` takes its name's color
EMBED_INLINE void notebook_source_draw(const NotebookCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const unsigned long long line = args->units;
    const unsigned int runs = EMBED_CALL(cli_document_line_run_table.count, CliDocumentLineRunCfg, .key = args->key,
                                         .line = line, .mirrored = 0);
    float x = args->x_f32;
    unsigned long long done = 0ULL;
    unsigned long long done_units = 0ULL;
    GuiColor color = work->palette->editor_text;
    for (unsigned int run = 0u; run <= runs; run += 1u)
    {
        // the run's first column ends the stretch before it, and the line's end ends the last
        unsigned int column = 0u;
        unsigned int name = 0u;
        const int has = (run < runs) && EMBED_CALL(cli_document_line_run_table.read, CliDocumentLineRunCfg,
                                                   .key = args->key, .line = line, .mirrored = 0, .run = run,
                                                   .column = &column, .name = &name);
        const unsigned long long end =
            has ? (done + EMBED_CALL(notebook_units_bytes, NotebookCtx, .text = args->text + done,
                                     .length = args->length - done, .units = column - done_units))
                : args->length;
        if (end > done)
        {
            x = EMBED_CALL(notebook_text, NotebookCtx, .work = work, .face = GUI_FACE_CODE,
                           .size = GUI_NOTEBOOK_LINE_SIZE, .x_f32 = x, .text = args->text + done,
                           .length = end - done, .color = color, .rect = args->rect, .clip = args->rect);
        }
        done = end;
        done_units = has ? column : done_units;
        color = has ? EMBED_CALL(notebook_name_color, NotebookCtx, .work = work, .key = args->key, .which = name)
                    : color;
    }
}

// The stripe color of the row `row_read`'s cell. A cell in the edit has the signal's color, and a cell whose run
// failed the failure's. A cell that runs has the third mark's, a cell out of date the quietest text's, and else the
// line's color
EMBED_INLINE GuiColor notebook_stripe(const NotebookCtx *args)
{
    const GuiPalette *const palette = args->work->palette;
    const unsigned int flags = args->row_read->row.flags;
    return ((flags & CLI_NOTEBOOK_FLAG_FOCUSED) != 0u)   ? palette->signal
           : ((flags & CLI_NOTEBOOK_FLAG_FAILED) != 0u)  ? palette->fail
           : ((flags & CLI_NOTEBOOK_FLAG_RUNNING) != 0u) ? palette->mark[2]
           : ((flags & CLI_NOTEBOOK_FLAG_STALE) != 0u)   ? palette->text_3
                                                         : palette->line;
}

// the row `row_read` of the frame `frame_read` drawn in `rect`
EMBED_INLINE void notebook_row_draw(const NotebookCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiPalette *const palette = work->palette;
    const CliNotebookFrameRow *const framed = args->row_read;
    const CliNotebookRow *const row = &framed->row;
    const GuiRect rect = args->rect;
    const int gutter = EMBED_CALL(notebook_scaled, NotebookCtx, .work = work, .pixels = GUI_NOTEBOOK_GUTTER);
    const int pad = EMBED_CALL(notebook_scaled, NotebookCtx, .work = work, .pixels = GUI_NOTEBOOK_PAD);
    const int stripe = EMBED_CALL(notebook_scaled, NotebookCtx, .work = work, .pixels = GUI_NOTEBOOK_STRIPE);
    const GuiRect gutter_rect = {rect.x, rect.y, gutter, rect.height};
    const GuiRect text_rect = {rect.x + gutter + pad, rect.y, rect.width - gutter - pad, rect.height};
    const char *const bytes = args->frame_read->bytes;
    if (row->type == CLI_NOTEBOOK_ROW_ADD)
    {
        (void)EMBED_CALL(notebook_text, NotebookCtx, .work = work, .face = GUI_FACE_CODE,
                         .size = GUI_NOTEBOOK_LINE_SIZE, .x_f32 = (float)(rect.x + gutter - pad - pad), .text = "+",
                         .length = 1ULL, .color = palette->text_3, .rect = rect, .clip = gutter_rect);
        EMBED_CALL(notebook_fill, NotebookCtx, .work = work,
                   .rect = (GuiRect){text_rect.x, rect.y + (rect.height / 2), text_rect.width, 1},
                   .color = palette->line);
        return;
    }
    // the cell's ground: the source's in the well, the outputs' on the editor's own ground
    const int source = (row->type == CLI_NOTEBOOK_ROW_SOURCE) || (row->type == CLI_NOTEBOOK_ROW_MARKDOWN);
    EMBED_CALL(notebook_fill, NotebookCtx, .work = work,
               .rect = (GuiRect){rect.x + gutter, rect.y, rect.width - gutter, rect.height},
               .color = source ? palette->well : palette->editor_background);
    EMBED_CALL(notebook_fill, NotebookCtx, .work = work, .rect = (GuiRect){rect.x + gutter, rect.y, stripe, rect.height},
               .color = EMBED_CALL(notebook_stripe, NotebookCtx, .work = work, .row_read = framed));
    const char *const text = bytes + framed->text;
    const char *const label = bytes + framed->label;
    if ((row->type == CLI_NOTEBOOK_ROW_SOURCE) && (framed->label_length != 0ULL))
    {
        (void)EMBED_CALL(notebook_text, NotebookCtx, .work = work, .face = GUI_FACE_CODE,
                         .size = GUI_NOTEBOOK_LINE_SIZE, .x_f32 = (float)(rect.x + pad), .text = label,
                         .length = framed->label_length,
                         .color = ((row->flags & CLI_NOTEBOOK_FLAG_RUNNING) != 0u) ? palette->signal : palette->number,
                         .rect = rect, .clip = gutter_rect);
    }
    if (row->type == CLI_NOTEBOOK_ROW_SOURCE)
    {
        char key[CLI_NOTEBOOK_TEXT_KEY];
        if (EMBED_CALL(cli_notebook_cells_row.text_key, CliNotebookCellsRowCfg, .key = s_key, .at = row->cell,
                       .output = CLI_NOTEBOOK_NONE, .key_out = key))
        {
            EMBED_CALL(notebook_source_draw, NotebookCtx, .work = work, .key = key, .units = row->line, .text = text,
                       .length = framed->length, .x_f32 = (float)text_rect.x, .rect = text_rect);
        }
        return;
    }
    if (row->type == CLI_NOTEBOOK_ROW_MARKDOWN)
    {
        // the markdown cell's first line, or its placeholder where it is empty
        const char *const end = (framed->length != 0ULL) ? memor.chr(&(MemoriaCfg){.src = text, .val = '\n',
                                                                                    .bytes = framed->length})
                                                          : NULL;
        // the newline is inside the text where the search found it
        const unsigned long long first = (end != NULL) ? (unsigned long long)(end - text) : framed->length;
        const int empty = framed->length == 0ULL;
        (void)EMBED_CALL(notebook_text, NotebookCtx, .work = work, .face = GUI_FACE_TEXT,
                         .size = GUI_NOTEBOOK_LINE_SIZE, .x_f32 = (float)text_rect.x, .text = empty ? label : text,
                         .length = empty ? framed->label_length : first,
                         .color = empty ? palette->text_3 : palette->text, .rect = rect, .clip = text_rect);
        return;
    }
    if (row->type == CLI_NOTEBOOK_ROW_CUT)
    {
        const float after = EMBED_CALL(notebook_text, NotebookCtx, .work = work, .face = GUI_FACE_CODE,
                                       .size = GUI_NOTEBOOK_LINE_SIZE, .x_f32 = (float)text_rect.x, .text = label,
                                       .length = framed->label_length, .color = palette->text_3, .rect = rect,
                                       .clip = text_rect);
        unsigned long long more_length = 0ULL;
        const char *const more =
            EMBED_CALL(cli_notebook_cells_text.text, CliNotebookCellsTextCfg, .key = s_key,
                       .which = CLI_NOTEBOOK_TEXT_MORE, .cell = row->cell, .output = row->output,
                       .length_out = &more_length);
        (void)EMBED_CALL(notebook_text, NotebookCtx, .work = work, .face = GUI_FACE_HEAD,
                         .size = GUI_NOTEBOOK_LINE_SIZE, .x_f32 = after + (float)pad, .text = more,
                         .length = more_length, .color = palette->link, .rect = rect, .clip = text_rect);
        return;
    }
    // an output's line, in the error color where it went to stderr or the run failed
    (void)EMBED_CALL(notebook_text, NotebookCtx, .work = work, .face = GUI_FACE_CODE, .size = GUI_NOTEBOOK_LINE_SIZE,
                     .x_f32 = (float)text_rect.x, .text = text, .length = framed->length,
                     .color = ((row->flags & CLI_NOTEBOOK_FLAG_STDERR) != 0u) ? palette->error : palette->text_2,
                     .rect = rect, .clip = text_rect);
}

// The caret of the cell in the edit, two pixels wide on its cursor, where its row is among the rows of `frame_read`.
// The cell's view keeps its frame, and the call reads it into a cell for this call alone
EMBED_INLINE void notebook_caret_draw(const NotebookCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const CliNotebookFrame *const frame = args->frame_read;
    if ((frame->focused == CLI_NOTEBOOK_NONE) || (frame->view_bytes == 0ULL))
    {
        return;
    }
    char key[CLI_NOTEBOOK_TEXT_KEY];
    void *const kept = g_platform_guard->temporary_buf_alloc(frame->view_bytes, g_cli_view_owner);
    const CliViewFrame *const view =
        ((kept != NULL) && EMBED_CALL(cli_notebook_cells_row.text_key, CliNotebookCellsRowCfg, .key = s_key,
                                      .at = frame->focused, .output = CLI_NOTEBOOK_NONE, .key_out = key))
            ? cli_view_frame_read(&(CliViewAtCfg){.key = key, .frame_out = kept, .capacity = frame->view_bytes})
            : NULL;
    const GuiRect body = EMBED_CALL(notebook_body, NotebookCtx, .work = work);
    const int height = EMBED_CALL(notebook_scaled, NotebookCtx, .work = work, .pixels = GUI_NOTEBOOK_ROW);
    const int gutter = EMBED_CALL(notebook_scaled, NotebookCtx, .work = work, .pixels = GUI_NOTEBOOK_GUTTER);
    const int pad = EMBED_CALL(notebook_scaled, NotebookCtx, .work = work, .pixels = GUI_NOTEBOOK_PAD);
    for (unsigned int at = 0u; (view != NULL) && (at < frame->count); at += 1u)
    {
        const CliNotebookFrameRow *const framed = &frame->row[at];
        if ((framed->row.type != CLI_NOTEBOOK_ROW_SOURCE) || (framed->row.cell != frame->focused) ||
            (framed->row.line != view->cursor.line))
        {
            continue;
        }
        const char *const text = frame->bytes + framed->text;
        const unsigned long long bytes = EMBED_CALL(notebook_units_bytes, NotebookCtx, .text = text,
                                                    .length = framed->length, .units = view->cursor.col);
        const float x = (float)(body.x + gutter + pad) +
                        EMBED_CALL(notebook_width, NotebookCtx, .work = work, .face = GUI_FACE_CODE,
                                   .size = GUI_NOTEBOOK_LINE_SIZE, .text = text, .length = bytes);
        // the rows drawn are fewer than the body shows, far inside an int
        const int y = body.y + ((int)at * height);
        EMBED_CALL(notebook_fill, NotebookCtx, .work = work,
                   .rect = (GuiRect){(int)arith_round_f32(x), y + 1,
                                     EMBED_CALL(notebook_scaled, NotebookCtx, .work = work, .pixels = 2), height - 2},
                   .color = work->palette->caret);
    }
    g_platform_guard->buf_release(kept, g_cli_view_owner);
}

static void notebook_draw(const GuiWorkCfg *args)
{
    EMBED_CALL(notebook_fill, NotebookCtx, .work = args, .rect = args->rect, .color = args->palette->editor_background);
    EMBED_CALL(notebook_bar_draw, NotebookCtx, .work = args);
    const GuiRect body = EMBED_CALL(notebook_body, NotebookCtx, .work = args);
    const int height = EMBED_CALL(notebook_scaled, NotebookCtx, .work = args, .pixels = GUI_NOTEBOOK_ROW);
    CliNotebookFrame *frame = NULL;
    if (!EMBED_CALL(cli_notebook_cells_frame.alloc, CliNotebookCellsFrameCfg, .key = s_key,
                    .count = EMBED_CALL(notebook_displayed, NotebookCtx, .work = args), .frame_out = &frame))
    {
        return;
    }
    for (unsigned int at = 0u; at < frame->count; at += 1u)
    {
        // the rows drawn are fewer than the body shows, far inside an int
        EMBED_CALL(notebook_row_draw, NotebookCtx, .work = args, .frame_read = frame, .row_read = &frame->row[at],
                   .rect = (GuiRect){body.x, body.y + ((int)at * height), body.width, height});
    }
    if (frame->rows == 0u)
    {
        // a notebook with no cells shows an add row alone, which adds its first cell
        const CliNotebookFrameRow alone = {.row = {.type = CLI_NOTEBOOK_ROW_ADD, .cell = CLI_NOTEBOOK_NONE}};
        EMBED_CALL(notebook_row_draw, NotebookCtx, .work = args, .frame_read = frame, .row_read = &alone,
                   .rect = (GuiRect){body.x, body.y, body.width, height});
    }
    EMBED_CALL(notebook_caret_draw, NotebookCtx, .work = args, .frame_read = frame);
    EMBED_CALL(cli_notebook_cells_frame.release, CliNotebookCellsFrameCfg, .frame_out = &frame);
}

// the model's row that the body shows at the pixel's height, CLI_NOTEBOOK_NONE off the rows
EMBED_INLINE unsigned int notebook_row_at(const NotebookCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiRect body = EMBED_CALL(notebook_body, NotebookCtx, .work = work);
    const int height = EMBED_CALL(notebook_scaled, NotebookCtx, .work = work, .pixels = GUI_NOTEBOOK_ROW);
    if (!EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = body, .x = work->x, .y = work->y) ||
        (height <= 0))
    {
        return CLI_NOTEBOOK_NONE;
    }
    CliNotebookFrame *frame = NULL;
    if (!EMBED_CALL(cli_notebook_cells_frame.alloc, CliNotebookCellsFrameCfg, .key = s_key,
                    .count = EMBED_CALL(notebook_displayed, NotebookCtx, .work = work), .frame_out = &frame))
    {
        return CLI_NOTEBOOK_NONE;
    }
    // the pixel is below the body's top, and the rows it is down are far fewer than an unsigned int counts
    const unsigned int down = (unsigned int)((work->y - body.y) / height);
    // the frame's top is a row of the notebook, which an unsigned int counts. A notebook with no rows has its lone add
    // row at the top
    const unsigned int row = (down < frame->count)                    ? ((unsigned int)frame->top + down)
                             : ((frame->rows == 0u) && (down == 0u)) ? 0u
                                                                       : CLI_NOTEBOOK_NONE;
    EMBED_CALL(cli_notebook_cells_frame.release, CliNotebookCellsFrameCfg, .frame_out = &frame);
    return row;
}

static int notebook_hit(const GuiWorkCfg *args)
{
    for (unsigned int which = GUI_NOTEBOOK_KERNEL; which <= GUI_NOTEBOOK_STOP; which += 1u)
    {
        if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                       .rect = EMBED_CALL(notebook_control, NotebookCtx, .work = args, .which = which), .x = args->x,
                       .y = args->y))
        {
            *args->index_out = which;
            return 1;
        }
    }
    const unsigned int row = EMBED_CALL(notebook_row_at, NotebookCtx, .work = args);
    if (row == CLI_NOTEBOOK_NONE)
    {
        return 0;
    }
    *args->index_out = GUI_NOTEBOOK_ROWS + row;
    return 1;
}

// The units of the source line `units` of the cell `which` before the pixel's x. The line's text comes from the cell's
// document, and the call steps its characters until their width passes the pixel
EMBED_INLINE unsigned long long notebook_column_at(const NotebookCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const int gutter = EMBED_CALL(notebook_scaled, NotebookCtx, .work = work, .pixels = GUI_NOTEBOOK_GUTTER);
    const int pad = EMBED_CALL(notebook_scaled, NotebookCtx, .work = work, .pixels = GUI_NOTEBOOK_PAD);
    const float wanted = (float)(work->x - (work->rect.x + gutter + pad));
    char key[CLI_NOTEBOOK_TEXT_KEY];
    char text[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    if ((wanted <= 0.0f) ||
        !EMBED_CALL(cli_notebook_cells_row.text_key, CliNotebookCellsRowCfg, .key = s_key, .at = args->which,
                    .output = CLI_NOTEBOOK_NONE, .key_out = key) ||
        !EMBED_CALL(cli_document_key.lines_read, CliDocumentKeyCfg, .key = key, .first = args->units,
                    .last = args->units, .out = &line))
    {
        return 0ULL;
    }
    const unsigned long long length = line.at;
    unsigned long long at = 0ULL;
    unsigned long long units = 0ULL;
    while (at < length)
    {
        unsigned long long consumed = 0ULL;
        const unsigned int character =
            EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = text, .size = length, .at = at, .length = &consumed);
        const unsigned long long next = at + ((consumed != 0ULL) ? consumed : 1ULL);
        const float before = EMBED_CALL(notebook_width, NotebookCtx, .work = work, .face = GUI_FACE_CODE,
                                        .size = GUI_NOTEBOOK_LINE_SIZE, .text = text, .length = at);
        const float after = EMBED_CALL(notebook_width, NotebookCtx, .work = work, .face = GUI_FACE_CODE,
                                       .size = GUI_NOTEBOOK_LINE_SIZE, .text = text, .length = next);
        if (wanted < ((before + after) / 2.0f))
        {
            return units;
        }
        at = next;
        units += (character >= 0x10000u) ? 2ULL : 1ULL;
    }
    return units;
}

static unsigned int notebook_press(const GuiWorkCfg *args)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    switch (args->index)
    {
    case GUI_NOTEBOOK_KERNEL:
        // the machine's kernels as a menu under the kernel's text
        if (EMBED_CALL(cli_notebook_kernel_pick.menu, CliNotebookKernelPickCfg, .key = s_key))
        {
            const GuiRect kernel = EMBED_CALL(notebook_control, NotebookCtx, .work = args, .which = GUI_NOTEBOOK_KERNEL);
            cli_menus_own_open(&(CliMenusCfg){.rows = NULL,
                                              .count = cli_menus_own_count(),
                                              .place = CLI_MENU_PLACE_POINT,
                                              .x = kernel.x,
                                              .y = kernel.y + kernel.height});
        }
        return GUI_WORK_TAKEN;
    case GUI_NOTEBOOK_RUN_ALL:
        (void)EMBED_CALL(cli_notebook_kernel_run.run_all, CliNotebookKernelRunCfg, .key = s_key, .err_msg = &err_msg);
        return GUI_WORK_TAKEN;
    case GUI_NOTEBOOK_RESTART_RUN_ALL:
        (void)EMBED_CALL(cli_notebook_kernel_run.restart_run_all, CliNotebookKernelRunCfg, .key = s_key,
                         .err_msg = &err_msg);
        return GUI_WORK_TAKEN;
    case GUI_NOTEBOOK_INTERRUPT:
        (void)EMBED_CALL(cli_notebook_kernel_stop.interrupt, CliNotebookKernelStopCfg, .key = s_key,
                         .err_msg = &err_msg);
        return GUI_WORK_TAKEN;
    case GUI_NOTEBOOK_RESTART:
        (void)EMBED_CALL(cli_notebook_kernel_stop.restart, CliNotebookKernelStopCfg, .key = s_key, .err_msg = &err_msg);
        return GUI_WORK_TAKEN;
    case GUI_NOTEBOOK_STOP:
        (void)EMBED_CALL(cli_notebook_kernel_stop.stop, CliNotebookKernelStopCfg, .key = s_key, .err_msg = &err_msg);
        return GUI_WORK_TAKEN;
    default:
        break;
    }
    CliNotebookRow row;
    if (args->index < GUI_NOTEBOOK_ROWS)
    {
        return GUI_WORK_TAKEN;
    }
    if (!EMBED_CALL(cli_notebook_cells_row.row, CliNotebookCellsRowCfg, .key = s_key,
                    .at = args->index - GUI_NOTEBOOK_ROWS, .row = &row))
    {
        // the lone add row of a notebook with no cells adds its first cell
        if (EMBED_CALL(cli_notebook_cells_row.rows, CliNotebookCellsRowCfg, .key = s_key) == 0u)
        {
            (void)EMBED_CALL(cli_notebook_edit_cell.add, CliNotebookEditCellCfg, .key = s_key,
                             .cell = CLI_NOTEBOOK_NONE, .type = CLI_NOTEBOOK_CODE);
        }
        return GUI_WORK_TAKEN;
    }
    if (row.type == CLI_NOTEBOOK_ROW_ADD)
    {
        (void)EMBED_CALL(cli_notebook_edit_cell.add, CliNotebookEditCellCfg, .key = s_key, .cell = row.cell,
                         .type = CLI_NOTEBOOK_CODE);
    }
    else if (row.type == CLI_NOTEBOOK_ROW_CUT)
    {
        (void)EMBED_CALL(cli_notebook_edit_menu.command, CliNotebookEditMenuCfg, .key = s_key, .cell = row.cell,
                         .output = row.output, .menu_word = "notebook-show-all");
    }
    else if ((row.type == CLI_NOTEBOOK_ROW_SOURCE) || (row.type == CLI_NOTEBOOK_ROW_MARKDOWN))
    {
        const unsigned long long column =
            (row.type == CLI_NOTEBOOK_ROW_SOURCE)
                ? EMBED_CALL(notebook_column_at, NotebookCtx, .work = args, .which = row.cell, .units = row.line)
                : 0ULL;
        (void)EMBED_CALL(cli_notebook_edit_focus.focus, CliNotebookEditFocusCfg, .key = s_key, .cell = row.cell,
                         .line = row.line, .column = column, .err_msg = &err_msg);
    }
    return GUI_WORK_TAKEN;
}

// a turn of rows scrolls them. A turn of none, as the view opens, leaves the rows where they are
static unsigned int notebook_wheel(const GuiWorkCfg *args)
{
    if (args->rows != 0)
    {
        EMBED_CALL(cli_notebook_cells_scroll.scroll, CliNotebookCellsScrollCfg, .key = s_key, .rows = args->rows);
    }
    return GUI_WORK_TAKEN;
}

// The notebook's own keys first: Shift+Enter, Ctrl+Enter and Escape. Then a key goes to the cell in the edit. With no
// cell in the edit, the arrows and the pages scroll. Escape and every other key stay in the view, as the editor under
// it is the same file's text
static unsigned int notebook_key(const GuiWorkCfg *args)
{
    if (EMBED_CALL(cli_notebook_edit_key.key, CliNotebookEditKeyCfg, .key = s_key, .pressed = args->name))
    {
        return GUI_WORK_TAKEN;
    }
    const CliViewInput input = {.type = CLI_VIEW_KEY, .name = args->name};
    if (EMBED_CALL(cli_notebook_edit_focus.input, CliNotebookEditFocusCfg, .key = s_key, .input = &input))
    {
        return GUI_WORK_TAKEN;
    }
    static const char *const s_scrolls[4] = {"Up", "Down", "PageUp", "PageDown"};
    const int displayed = (int)EMBED_CALL(notebook_displayed, NotebookCtx, .work = args);
    // the rows are far fewer than an int counts
    const int turns[4] = {-1, 1, -displayed, displayed};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_scrolls[at], .cap = 16ULL}))
        {
            EMBED_CALL(cli_notebook_cells_scroll.scroll, CliNotebookCellsScrollCfg, .key = s_key, .rows = turns[at]);
            return GUI_WORK_TAKEN;
        }
    }
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 16ULL}) ? GUI_WORK_TAKEN
                                                                                            : GUI_WORK_PASSED;
}

// typed text goes to the cell in the edit, and with none the view takes it and does nothing
static unsigned int notebook_text_typed(const GuiWorkCfg *args)
{
    const CliViewInput input = {.type = CLI_VIEW_TEXT, .text = args->text, .length = args->length};
    (void)EMBED_CALL(cli_notebook_edit_focus.input, CliNotebookEditFocusCfg, .key = s_key, .input = &input);
    return GUI_WORK_TAKEN;
}

// the menu of the cell whose row is under the pointer
static int notebook_menu(const GuiWorkCfg *args)
{
    CliNotebookRow row;
    return (args->index >= GUI_NOTEBOOK_ROWS) &&
           EMBED_CALL(cli_notebook_cells_row.row, CliNotebookCellsRowCfg, .key = s_key,
                      .at = args->index - GUI_NOTEBOOK_ROWS, .row = &row) &&
           EMBED_CALL(cli_notebook_edit_menu.menu, CliNotebookEditMenuCfg, .key = s_key, .cell = row.cell);
}

// The view closed. The model stays open with its tab, and the tab's close or Open As Text closes it
static void notebook_close(const GuiWorkCfg *args)
{
    (void)args;
}

const GuiWorkTable gui_notebook_table = {
    .name = "notebook",
    .draw = notebook_draw,
    .hit = notebook_hit,
    .press = notebook_press,
    .wheel = notebook_wheel,
    .key = notebook_key,
    .text = notebook_text_typed,
    .menu = notebook_menu,
    .close = notebook_close,
};
