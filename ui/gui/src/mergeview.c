// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mergeview.c: the merge drawn over the editor from the CLI's rows. The code draws the rows in the window of the scroll
// alone, and finds each by the row height. The three columns share the body's width. Also its presses, wheel, keys and
// text, passed to the CLI's merge
#include "mergeview.h"

#include "../../../includes/glass/glass.h"
#include "../../cli/src/code/merge_view.h"
#include "../../../includes/command_line/command_line.h"
#include "../../../includes/messages/messages.h"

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
    int rows;
    int pressed;
    unsigned int action;
    const CliMergeRow *row_read;
} MergeviewCtx;

// the file that the last Mark Resolved wrote, and whether the window has yet to read it again
static char s_resolved_path[CLI_PATH_MAX_LEN];
static int s_resolved;
// the conflict that F7 last stepped to, -1 before the first step
static int s_stepped = -1;

// the labels of a head's buttons, as the catalog names them, in the order of the actions
static const char *const s_take_labels[GUI_MERGEVIEW_ACTIONS] = {"merge-view.take-yours", "merge-view.take-both",
                                                                 "merge-view.take-edit", "merge-view.take-theirs",
                                                                 "merge-view.take-done"};
// what each of the first four buttons settles a conflict as
static const unsigned int s_take_choices[4] = {CLI_MERGE_YOURS, CLI_MERGE_BOTH, CLI_MERGE_WRITTEN, CLI_MERGE_THEIRS};

// `pixels` of the page at the frame's scale
EMBED_INLINE int mergeview_scaled(const MergeviewCtx *args)
{
    return EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = args->pixels,
                      .scale = args->work->frame->scale);
}

// the bar at the view's top
EMBED_INLINE GuiRect mergeview_bar(const MergeviewCtx *args)
{
    const GuiRect rect = args->work->rect;
    return (GuiRect){rect.x, rect.y, rect.width,
                     EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = args->work, .pixels = GUI_MERGEVIEW_BAR)};
}

// the body under the bar
EMBED_INLINE GuiRect mergeview_body(const MergeviewCtx *args)
{
    const GuiRect rect = args->work->rect;
    const GuiRect bar = EMBED_CALL(mergeview_bar, MergeviewCtx, .work = args->work);
    return (GuiRect){rect.x, bar.y + bar.height, rect.width, rect.height - bar.height};
}

// how many whole rows the body shows
EMBED_INLINE unsigned int mergeview_displayed(const MergeviewCtx *args)
{
    const GuiRect body = EMBED_CALL(mergeview_body, MergeviewCtx, .work = args->work);
    const int row = EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = args->work, .pixels = GUI_MERGEVIEW_ROW);
    // a height and a row's both are positive where the code divides by them
    return ((row > 0) && (body.height > 0)) ? (unsigned int)(body.height / row) : 0u;
}

// the width of `length` bytes of `text` in the interface's face at `size` page pixels, in whole pixels
EMBED_INLINE int mergeview_width(const MergeviewCtx *args)
{
    // a text size is far inside an int and stays positive at any scale
    const unsigned int size =
        (unsigned int)EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = args->work, .pixels = (int)args->size);
    return (int)EMBED_CALL(gui_glyphs_face_size.text_width, GuiGlyphsFaceSizeCfg, .glyphs = args->work->glyphs,
                           .face = args->face, .size = size, .text = args->text, .length = args->length);
}

// `length` bytes of `text` drawn from `x_f32` in `face` at `size` page pixels, its baseline centered in `rect`, cut to
// `clip`: the x after it
EMBED_INLINE float mergeview_text(const MergeviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    // a text size is far inside an int and stays positive at any scale
    const unsigned int size =
        (unsigned int)EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = work, .pixels = (int)args->size);
    return EMBED_CALL(
        gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = work->raster, .glyphs = work->glyphs,
        .face = args->face, .size = size, .x_f32 = args->x_f32,
        .y = EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = work->glyphs, .face = args->face,
                        .size = size, .top = args->rect.y, .pixel_height = args->rect.height),
        .text = args->text, .length = args->length, .color = args->color,
        .clip = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->clip, .other = work->rect));
}

// `rect` filled with `color`, no further than the view
EMBED_INLINE void mergeview_fill(const MergeviewCtx *args)
{
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = args->work->raster,
               .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->rect,
                                  .other = args->work->rect),
               .color = args->color);
}

// a button of glass in `rect` with `length` bytes of `text` centered on it. A pressed button has the signal's lip, and
// one that the reader cannot press has its text faded
EMBED_INLINE void mergeview_button(const MergeviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiPalette *const palette = work->palette;
    EMBED_CALL(gui_glass_button.draw, GuiGlassButtonCfg, .raster = work->raster,
               .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->rect, .other = work->rect),
               .radius = (unsigned int)EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = work, .pixels = 4),
               .tint = palette->button, .grain = palette->grain,
               .lip = args->pressed ? palette->signal : palette->line,
               .lip_width = EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = work, .pixels = 1));
    const int width = EMBED_CALL(mergeview_width, MergeviewCtx, .work = work, .face = GUI_FACE_HEAD,
                                 .size = GUI_MERGEVIEW_LINE_SIZE, .text = args->text, .length = args->length);
    // the text starts on a whole pixel
    const int left = args->rect.x + ((args->rect.width - width) / 2);
    (void)EMBED_CALL(mergeview_text, MergeviewCtx, .work = work, .face = GUI_FACE_HEAD, .size = GUI_MERGEVIEW_LINE_SIZE,
                     .x_f32 = (float)left, .text = args->text,
                     .length = args->length, .color = args->color, .rect = args->rect, .clip = args->rect);
}

// the close tool at the bar's right
EMBED_INLINE GuiRect mergeview_close_rect(const MergeviewCtx *args)
{
    const GuiRect bar = EMBED_CALL(mergeview_bar, MergeviewCtx, .work = args->work);
    const int pad = EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = args->work, .pixels = GUI_MERGEVIEW_PAD);
    const int tool = EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = args->work, .pixels = GUI_MERGEVIEW_TOOL);
    return (GuiRect){bar.x + bar.width - pad - tool, bar.y + ((bar.height - tool) / 2), tool, tool};
}

// The bar's button `action`, one of GUI_MERGEVIEW_RESOLVE, PREVIOUS and NEXT, right to left from the close tool. Each
// is as wide as its label with the padding each side
EMBED_INLINE GuiRect mergeview_bar_button(const MergeviewCtx *args)
{
    static const char *const s_labels[3] = {"merge-view.resolve", "merge-view.previous", "merge-view.next"};
    const GuiWorkCfg *const work = args->work;
    const GuiRect bar = EMBED_CALL(mergeview_bar, MergeviewCtx, .work = work);
    const int pad = EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = work, .pixels = GUI_MERGEVIEW_PAD);
    const int gap = EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = work, .pixels = GUI_MERGEVIEW_GAP);
    const int height = EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = work, .pixels = GUI_MERGEVIEW_BUTTON);
    int right = EMBED_CALL(mergeview_close_rect, MergeviewCtx, .work = work).x - gap;
    GuiRect button = {right, bar.y + ((bar.height - height) / 2), 0, height};
    // Next is nearest the close tool, then Previous, then Mark Resolved
    for (unsigned int at = GUI_MERGEVIEW_NEXT; at >= args->action; at -= 1u)
    {
        const char *const label = cli_message(s_labels[at - GUI_MERGEVIEW_RESOLVE]);
        const int width = EMBED_CALL(mergeview_width, MergeviewCtx, .work = work, .face = GUI_FACE_HEAD,
                                     .size = GUI_MERGEVIEW_LINE_SIZE, .text = label,
                                     .length = cellul.len(&(CatenaFinitaCfg){.src = label, .cap = CLI_NAME_MAX_LEN})) +
                          (2 * pad);
        button = (GuiRect){right - width, button.y, width, height};
        right = button.x - gap;
        if (at == GUI_MERGEVIEW_RESOLVE)
        {
            break;
        }
    }
    return button;
}

// The bar drawn: the file's path and how many conflicts stay open, from its left. Then Mark Resolved, which takes no
// press while one stays open. Then Previous, Next and the close tool, with the line under it
EMBED_INLINE void mergeview_bar_draw(const MergeviewCtx *args)
{
    static const char *const s_labels[3] = {"merge-view.resolve", "merge-view.previous", "merge-view.next"};
    const GuiWorkCfg *const work = args->work;
    const GuiPalette *const palette = work->palette;
    const GuiRect bar = EMBED_CALL(mergeview_bar, MergeviewCtx, .work = work);
    const int pad = EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = work, .pixels = GUI_MERGEVIEW_PAD);
    const unsigned int open = EMBED_CALL(cli_merge.open_count, CliMergeCfg, .at = 0u);
    const unsigned int conflicts = EMBED_CALL(cli_merge.conflicts, CliMergeCfg, .at = 0u);
    char said[CLI_PATH_MAX_LEN + 96u];
    VerbaLinea line = {said, sizeof(said), 0ULL};
    char path[CLI_PATH_MAX_LEN] = "";
    (void)EMBED_CALL(cli_merge.path, CliMergeCfg, .path_out = path);
    mmgr_line_put(&line, path);
    mmgr_line_put(&line, "   ");
    if (open != 0u)
    {
        cli_message_put(&(CliMessageCfg){.id = "merge-view.open-of",
                                         .out = &line,
                                         .number_names = (const char *const[]){"open", "count"},
                                         .numbers = (const unsigned long long[]){open, conflicts},
                                         .number_count = 2u});
    }
    else
    {
        mmgr_line_put(&line, cli_message("merge-view.every-conflict-settled"));
    }
    const GuiRect resolve = EMBED_CALL(mergeview_bar_button, MergeviewCtx, .work = work, .action = GUI_MERGEVIEW_RESOLVE);
    (void)EMBED_CALL(mergeview_text, MergeviewCtx, .work = work, .face = GUI_FACE_HEAD_BOLD,
                     .size = GUI_MERGEVIEW_BAR_SIZE, .x_f32 = (float)(bar.x + pad), .text = said,
                     .length = mmgr_line_ok(&line) ? line.at : 0ULL, .color = palette->text, .rect = bar,
                     .clip = (GuiRect){bar.x, bar.y, resolve.x - pad - bar.x, bar.height});
    for (unsigned int action = GUI_MERGEVIEW_RESOLVE; action <= GUI_MERGEVIEW_NEXT; action += 1u)
    {
        const char *const label = cli_message(s_labels[action - GUI_MERGEVIEW_RESOLVE]);
        EMBED_CALL(mergeview_button, MergeviewCtx, .work = work,
                   .rect = EMBED_CALL(mergeview_bar_button, MergeviewCtx, .work = work, .action = action),
                   .text = label, .length = cellul.len(&(CatenaFinitaCfg){.src = label, .cap = CLI_NAME_MAX_LEN}),
                   .pressed = 0,
                   .color = ((action == GUI_MERGEVIEW_RESOLVE) && (open != 0u)) ? palette->text_3 : palette->text);
    }
    const GuiRect tool = EMBED_CALL(mergeview_close_rect, MergeviewCtx, .work = work);
    // an icon's side is far inside an int and stays positive at any scale
    const unsigned int icon =
        (unsigned int)EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = work, .pixels = GUI_MERGEVIEW_TOOL_ICON);
    const GuiMask *const mask_bits =
        (work->icons != NULL) ? EMBED_CALL(gui_icons.icon, GuiIconsCfg, .icons = work->icons, .name = "close",
                                           .size = icon, .stroke = GUI_ICON_STROKE * (float)icon / GUI_ICON_UNITS)
                              : NULL;
    if (mask_bits != NULL)
    {
        // the icon's side is far inside what an int represents
        EMBED_CALL(gui_raster_xy_color.mask_bits, GuiRasterXYColorCfg, .raster = work->raster, .mask_bits = mask_bits,
                   .x = tool.x + ((tool.width - (int)icon) / 2), .y = tool.y + ((tool.height - (int)icon) / 2),
                   .color = palette->text_2, .clip = work->rect);
    }
    EMBED_CALL(mergeview_fill, MergeviewCtx, .work = work, .rect = (GuiRect){bar.x, bar.y + bar.height - 1, bar.width, 1},
               .color = palette->line);
}

// the column `action` of the body in `rect`: Yours at the left, the result in the middle, and Theirs at the right
EMBED_INLINE GuiRect mergeview_column(const MergeviewCtx *args)
{
    const int third = args->rect.width / 3;
    // a column is one of three
    const int left = args->rect.x + ((int)args->action * third);
    const int width = (args->action == 2u) ? (args->rect.x + args->rect.width - left) : third;
    return (GuiRect){left, args->rect.y, width, args->rect.height};
}

// The head's button `action` of the head row in `rect`: the four buttons, or Done alone while the reader writes. They
// sit side by side, centered in the middle column. Each is as wide as its label with the padding each side
EMBED_INLINE GuiRect mergeview_take_rect(const MergeviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiRect middle = EMBED_CALL(mergeview_column, MergeviewCtx, .rect = args->rect, .action = 1u);
    const int pad = EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = work, .pixels = GUI_MERGEVIEW_PAD);
    const int gap = EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = work, .pixels = GUI_MERGEVIEW_GAP / 2);
    const int height = EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = work, .pixels = GUI_MERGEVIEW_BUTTON);
    const unsigned int first = args->row_read->writing ? 4u : 0u;
    const unsigned int last = args->row_read->writing ? 4u : 3u;
    if ((args->action < first) || (args->action > last))
    {
        return (GuiRect){middle.x, middle.y, 0, 0};
    }
    int widths[GUI_MERGEVIEW_ACTIONS] = {0};
    int whole = 0;
    for (unsigned int at = first; at <= last; at += 1u)
    {
        const char *const label = cli_message(s_take_labels[at]);
        widths[at] = EMBED_CALL(mergeview_width, MergeviewCtx, .work = work, .face = GUI_FACE_HEAD,
                                .size = GUI_MERGEVIEW_LINE_SIZE, .text = label,
                                .length = cellul.len(&(CatenaFinitaCfg){.src = label, .cap = CLI_NAME_MAX_LEN})) +
                     (2 * pad);
        whole += widths[at] + ((at != last) ? gap : 0);
    }
    int x = middle.x + ((middle.width - whole) / 2);
    for (unsigned int at = first; at < args->action; at += 1u)
    {
        x += widths[at] + gap;
    }
    return (GuiRect){x, middle.y + ((middle.height - height) / 2), widths[args->action], height};
}

// the stripes of an open result across `rect`: lines down to the right, a stripe's room apart, in the warning's tint
EMBED_INLINE void mergeview_stripes(const MergeviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiRect rect =
        EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->rect, .other = work->rect);
    const int room = EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = work, .pixels = GUI_MERGEVIEW_STRIPE_ROOM);
    const GuiColor color = (work->palette->warning & 0x00ffffffu) | (GUI_MERGEVIEW_STRIPES << 24u);
    for (int y = rect.y; (room > 0) && (y < rect.y + rect.height); y += 1)
    {
        // a pixel is on a stripe where its column and its row meet a multiple of the room, which rows go down to
        // the right
        for (int x = rect.x + ((room - ((y - rect.y) % room)) % room); x < rect.x + rect.width; x += room)
        {
            EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = work->raster,
                       .rect = (GuiRect){x, y, 1, 1}, .color = color);
        }
    }
}

// The cell of a column in `rect`: its line's number in the gutter, and its text, `row_read`'s column `action`. A cell
// with no line holds nothing
EMBED_INLINE void mergeview_cell(const MergeviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const CliMergeRow *const row = args->row_read;
    const GuiRect rect = args->rect;
    const int pad = EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = work, .pixels = GUI_MERGEVIEW_PAD / 2);
    const int gutter = EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = work, .pixels = GUI_MERGEVIEW_GUTTER);
    if (row->line[args->action] == CLI_MERGE_NONE)
    {
        return;
    }
    char number_text[16];
    VerbaLinea number = {number_text, sizeof(number_text), 0ULL};
    mmgr_line_decimal(&number, (unsigned long long)row->line[args->action] + 1ULL, 1u);
    (void)EMBED_CALL(mergeview_text, MergeviewCtx, .work = work, .face = GUI_FACE_CODE, .size = GUI_MERGEVIEW_LINE_SIZE,
                     .x_f32 = (float)(rect.x + pad), .text = number_text, .length = number.at,
                     .color = work->palette->text_3, .rect = rect, .clip = (GuiRect){rect.x, rect.y, gutter, rect.height});
    (void)EMBED_CALL(mergeview_text, MergeviewCtx, .work = work, .face = GUI_FACE_CODE, .size = GUI_MERGEVIEW_LINE_SIZE,
                     .x_f32 = (float)(rect.x + gutter), .text = row->text[args->action],
                     .length = row->length[args->action],
                     .color = (row->kind == CLI_MERGE_ROW_SHARED) ? work->palette->text_2 : work->palette->text,
                     .rect = rect, .clip = (GuiRect){rect.x + gutter, rect.y, rect.width - gutter, rect.height});
}

// The row `row_read` drawn in `rect`. A shared row holds its line in each column. A head row holds git's names at its
// sides and the buttons in its middle. A conflict's row has Yours and Theirs on their tints, and the result's line, or
// stripes while the conflict is open
EMBED_INLINE void mergeview_row_draw(const MergeviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiPalette *const palette = work->palette;
    const CliMergeRow *const row = args->row_read;
    const GuiRect rect = args->rect;
    const int pad = EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = work, .pixels = GUI_MERGEVIEW_PAD);
    GuiRect columns[3];
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        columns[at] = EMBED_CALL(mergeview_column, MergeviewCtx, .rect = rect, .action = at);
    }
    if (row->kind == CLI_MERGE_ROW_HEAD)
    {
        EMBED_CALL(mergeview_fill, MergeviewCtx, .work = work, .rect = rect,
                   .color = (palette->line & 0x00ffffffu) | (GUI_MERGEVIEW_TINT << 24u));
        (void)EMBED_CALL(mergeview_text, MergeviewCtx, .work = work, .face = GUI_FACE_HEAD_BOLD,
                         .size = GUI_MERGEVIEW_LINE_SIZE, .x_f32 = (float)(columns[0].x + pad), .text = row->text[0],
                         .length = row->length[0], .color = palette->link, .rect = rect, .clip = columns[0]);
        const int width = EMBED_CALL(mergeview_width, MergeviewCtx, .work = work, .face = GUI_FACE_HEAD_BOLD,
                                     .size = GUI_MERGEVIEW_LINE_SIZE, .text = row->text[2], .length = row->length[2]);
        (void)EMBED_CALL(mergeview_text, MergeviewCtx, .work = work, .face = GUI_FACE_HEAD_BOLD,
                         .size = GUI_MERGEVIEW_LINE_SIZE,
                         .x_f32 = (float)(columns[2].x + columns[2].width - pad - width), .text = row->text[2],
                         .length = row->length[2], .color = palette->note, .rect = rect, .clip = columns[2]);
        for (unsigned int action = 0u; action < GUI_MERGEVIEW_ACTIONS; action += 1u)
        {
            const GuiRect button =
                EMBED_CALL(mergeview_take_rect, MergeviewCtx, .work = work, .rect = rect, .row_read = row, .action = action);
            if (button.width <= 0)
            {
                continue;
            }
            const char *const label = cli_message(s_take_labels[action]);
            EMBED_CALL(mergeview_button, MergeviewCtx, .work = work, .rect = button, .text = label,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = label, .cap = CLI_NAME_MAX_LEN}),
                       .pressed = (action < 4u) && (row->choice == s_take_choices[action]), .color = palette->text);
        }
        return;
    }
    if (row->kind == CLI_MERGE_ROW_LINE)
    {
        EMBED_CALL(mergeview_fill, MergeviewCtx, .work = work, .rect = columns[0],
                   .color = (palette->link & 0x00ffffffu) | (GUI_MERGEVIEW_TINT << 24u));
        EMBED_CALL(mergeview_fill, MergeviewCtx, .work = work, .rect = columns[2],
                   .color = (palette->note & 0x00ffffffu) | (GUI_MERGEVIEW_TINT << 24u));
        if (row->choice == CLI_MERGE_OPEN)
        {
            EMBED_CALL(mergeview_stripes, MergeviewCtx, .work = work, .rect = columns[1]);
        }
    }
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EMBED_CALL(mergeview_cell, MergeviewCtx, .work = work, .rect = columns[at], .row_read = row, .action = at);
    }
    // the dividers between the columns
    EMBED_CALL(mergeview_fill, MergeviewCtx, .work = work, .rect = (GuiRect){columns[1].x, rect.y, 1, rect.height},
               .color = palette->line);
    EMBED_CALL(mergeview_fill, MergeviewCtx, .work = work, .rect = (GuiRect){columns[2].x, rect.y, 1, rect.height},
               .color = palette->line);
}

// The caret after the reader's text, in the signal's color. It goes at the end of the last line of the conflict that
// the reader writes, on the row `rect` of that line
EMBED_INLINE void mergeview_caret(const MergeviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const CliMergeRow *const row = args->row_read;
    const GuiRect middle = EMBED_CALL(mergeview_column, MergeviewCtx, .rect = args->rect, .action = 1u);
    const int gutter = EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = work, .pixels = GUI_MERGEVIEW_GUTTER);
    const int width = EMBED_CALL(mergeview_width, MergeviewCtx, .work = work, .face = GUI_FACE_CODE,
                                 .size = GUI_MERGEVIEW_LINE_SIZE, .text = row->text[1], .length = row->length[1]);
    EMBED_CALL(mergeview_fill, MergeviewCtx, .work = work,
               .rect = (GuiRect){middle.x + gutter + width + 1, args->rect.y + 2,
                                 EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = work, .pixels = 2),
                                 args->rect.height - 4},
               .color = work->palette->signal);
}

// The body drawn: the rows from the one scrolled to, as many as the body shows. The caret goes on the last line of the
// result that the reader writes
EMBED_INLINE void mergeview_body_draw(const MergeviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiRect body = EMBED_CALL(mergeview_body, MergeviewCtx, .work = work);
    const int height = EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = work, .pixels = GUI_MERGEVIEW_ROW);
    const unsigned int rows = EMBED_CALL(cli_merge.rows, CliMergeCfg, .at = 0u);
    const unsigned int displayed = EMBED_CALL(mergeview_displayed, MergeviewCtx, .work = work) + 1u;
    const unsigned int first = work->work_read->scroll;
    const unsigned int writing = EMBED_CALL(cli_merge.writing, CliMergeCfg, .at = 0u);
    for (unsigned int at = first; (at < rows) && (at < first + displayed); at += 1u)
    {
        CliMergeRow row;
        if (!EMBED_CALL(cli_merge.row, CliMergeCfg, .at = at, .row_out = &row))
        {
            break;
        }
        // the rows drawn are fewer than the body shows, far inside an int
        const GuiRect rect = {body.x, body.y + ((int)(at - first) * height), body.width, height};
        EMBED_CALL(mergeview_row_draw, MergeviewCtx, .work = work, .row_read = &row, .rect = rect);
        // past the last row, the next row reads as one with no result
        CliMergeRow next = {.kind = CLI_MERGE_ROW_SHARED,
                            .conflict = CLI_MERGE_NONE,
                            .line = {CLI_MERGE_NONE, CLI_MERGE_NONE, CLI_MERGE_NONE}};
        const int last = !EMBED_CALL(cli_merge.row, CliMergeCfg, .at = at + 1u, .row_out = &next) ||
                         (next.kind != CLI_MERGE_ROW_LINE) || (next.conflict != row.conflict) ||
                         (next.line[1] == CLI_MERGE_NONE);
        // the result's last line of the conflict that the reader writes, or its head where the text is empty
        const int text_end = (row.kind == CLI_MERGE_ROW_LINE) && (row.line[1] != CLI_MERGE_NONE) && last;
        const int empty_head = (row.kind == CLI_MERGE_ROW_HEAD) && (next.line[1] == CLI_MERGE_NONE);
        if ((writing != CLI_MERGE_NONE) && (row.conflict == writing) && (text_end || empty_head))
        {
            CliMergeRow shown = row;
            shown.text[1] = empty_head ? "" : row.text[1];
            shown.length[1] = empty_head ? 0ULL : row.length[1];
            EMBED_CALL(mergeview_caret, MergeviewCtx, .work = work, .row_read = &shown,
                       .rect = empty_head ? (GuiRect){rect.x, rect.y + height, rect.width, height} : rect);
        }
    }
}

static void mergeview_draw(const GuiWorkCfg *args)
{
    EMBED_CALL(mergeview_bar_draw, MergeviewCtx, .work = args);
    EMBED_CALL(mergeview_body_draw, MergeviewCtx, .work = args);
}

static int mergeview_hit(const GuiWorkCfg *args)
{
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                   .rect = EMBED_CALL(mergeview_close_rect, MergeviewCtx, .work = args), .x = args->x, .y = args->y))
    {
        *args->index_out = GUI_MERGEVIEW_CLOSE;
        return 1;
    }
    for (unsigned int action = GUI_MERGEVIEW_RESOLVE; action <= GUI_MERGEVIEW_NEXT; action += 1u)
    {
        if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                       .rect = EMBED_CALL(mergeview_bar_button, MergeviewCtx, .work = args, .action = action),
                       .x = args->x, .y = args->y))
        {
            *args->index_out = action;
            return 1;
        }
    }
    const GuiRect body = EMBED_CALL(mergeview_body, MergeviewCtx, .work = args);
    const int height = EMBED_CALL(mergeview_scaled, MergeviewCtx, .work = args, .pixels = GUI_MERGEVIEW_ROW);
    if (!EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = body, .x = args->x, .y = args->y) ||
        (height <= 0))
    {
        return 0;
    }
    // the pixel is below the body's top, and the rows it is down are far fewer than an unsigned int counts
    const unsigned int down = (unsigned int)((args->y - body.y) / height);
    const unsigned int at = args->work_read->scroll + down;
    CliMergeRow row;
    if (!EMBED_CALL(cli_merge.row, CliMergeCfg, .at = at, .row_out = &row))
    {
        return 0;
    }
    if (row.kind == CLI_MERGE_ROW_HEAD)
    {
        // the rows down are far inside an int
        const GuiRect rect = {body.x, body.y + ((int)down * height), body.width, height};
        for (unsigned int action = 0u; action < GUI_MERGEVIEW_ACTIONS; action += 1u)
        {
            if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                           .rect = EMBED_CALL(mergeview_take_rect, MergeviewCtx, .work = args, .rect = rect,
                                              .row_read = &row, .action = action),
                           .x = args->x, .y = args->y))
            {
                *args->index_out = GUI_MERGEVIEW_TAKES + (row.conflict * GUI_MERGEVIEW_ACTIONS) + action;
                return 1;
            }
        }
    }
    *args->index_out = GUI_MERGEVIEW_ROWS + at;
    return 1;
}

// the scroll moved by `rows` rows, no further than the last row fills the body
EMBED_INLINE void mergeview_scrolled(const MergeviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const unsigned int rows = EMBED_CALL(cli_merge.rows, CliMergeCfg, .at = 0u);
    const unsigned int displayed = EMBED_CALL(mergeview_displayed, MergeviewCtx, .work = work);
    const unsigned int max = (rows > displayed) ? rows - displayed : 0u;
    // the scroll and the rows are far fewer than an int counts
    const long long required = (long long)work->work->scroll + (long long)args->rows;
    // the clamped scroll lies between 0 and `max`, inside an unsigned int
    const unsigned int below_max = (required > (long long)max) ? max : (unsigned int)required;
    work->work->scroll = (required < 0LL) ? 0u : below_max;
}

// The next conflict's head scrolled to a row under the body's top, or the previous one's where `rows` is -1. The steps
// go round from the last to the first, and from the first to the last
EMBED_INLINE void mergeview_stepped(const MergeviewCtx *args)
{
    const unsigned int conflicts = EMBED_CALL(cli_merge.conflicts, CliMergeCfg, .at = 0u);
    if (conflicts == 0u)
    {
        return;
    }
    // the conflicts are far fewer than an int counts
    const int count = (int)conflicts;
    s_stepped = (((s_stepped + args->rows) % count) + count) % count;
    // the conflict is one of them, 0 or more
    const unsigned int head = EMBED_CALL(cli_merge.head, CliMergeCfg, .at = (unsigned int)s_stepped);
    args->work->work->scroll = (head > 1u) ? (head - 1u) : 0u;
    EMBED_CALL(mergeview_scrolled, MergeviewCtx, .work = args->work, .rows = 0);
}

// A press: the close tool closes, and Mark Resolved writes and stages the file where no conflict stays open. Previous
// and Next step. A head's button settles its conflict, begins the reader's text, or ends it. A row does nothing
static unsigned int mergeview_press(const GuiWorkCfg *args)
{
    if (args->index == GUI_MERGEVIEW_CLOSE)
    {
        return GUI_WORK_CLOSES;
    }
    if (args->index == GUI_MERGEVIEW_RESOLVE)
    {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        char path[CLI_PATH_MAX_LEN] = "";
        (void)EMBED_CALL(cli_merge.path, CliMergeCfg, .path_out = path);
        if (!EMBED_CALL(cli_merge.resolve, CliMergeCfg, .err_msg = &err_msg))
        {
            cli_notice_post(&(CliNoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL)
                                                         ? why
                                                         : cli_message("merge-view.cannot-resolve"),
                                             .failed = 1});
            return GUI_WORK_TAKEN;
        }
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_resolved_path, .src = path, .cap = sizeof(s_resolved_path)});
        s_resolved = 1;
        return GUI_WORK_CLOSES;
    }
    if ((args->index == GUI_MERGEVIEW_PREVIOUS) || (args->index == GUI_MERGEVIEW_NEXT))
    {
        EMBED_CALL(mergeview_stepped, MergeviewCtx, .work = args,
                   .rows = (args->index == GUI_MERGEVIEW_NEXT) ? 1 : -1);
        return GUI_WORK_TAKEN;
    }
    if ((args->index >= GUI_MERGEVIEW_TAKES) && (args->index < GUI_MERGEVIEW_ROWS))
    {
        const unsigned int conflict = (args->index - GUI_MERGEVIEW_TAKES) / GUI_MERGEVIEW_ACTIONS;
        const unsigned int action = (args->index - GUI_MERGEVIEW_TAKES) % GUI_MERGEVIEW_ACTIONS;
        if (action == 4u)
        {
            EMBED_CALL(cli_merge.done, CliMergeCfg, .at = conflict);
        }
        else
        {
            EMBED_CALL(cli_merge.take, CliMergeCfg, .at = conflict, .choice = s_take_choices[action]);
        }
    }
    return GUI_WORK_TAKEN;
}

static unsigned int mergeview_wheel(const GuiWorkCfg *args)
{
    EMBED_CALL(mergeview_scrolled, MergeviewCtx, .work = args, .rows = args->rows);
    return GUI_WORK_TAKEN;
}

// While the reader writes, Enter and Backspace go to the text, and Escape or Ctrl+Enter ends it. F7 and Shift+F7 step.
// The arrows, the pages, Home and End scroll. The view takes the other keys that edit a text and does nothing, with the
// editor under the view kept where it is. Any other key passes on
static unsigned int mergeview_key(const GuiWorkCfg *args)
{
    static const char *const s_scrolls[6] = {"Up", "Down", "PageUp", "PageDown", "Home", "End"};
    static const char *const s_edits[5] = {"Backspace", "Delete", "Enter", "Tab", "Shift+Tab"};
    const int writing = EMBED_CALL(cli_merge.writing, CliMergeCfg, .at = 0u) != CLI_MERGE_NONE;
    if (writing && (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 16ULL}) ||
                    cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+Enter", .cap = 16ULL})))
    {
        EMBED_CALL(cli_merge.done, CliMergeCfg, .at = 0u);
        return GUI_WORK_TAKEN;
    }
    if (writing && EMBED_CALL(cli_merge.key, CliMergeCfg, .name = args->name))
    {
        return GUI_WORK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "next-change", .cap = 16ULL}) ||
        cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "previous-change", .cap = 16ULL}))
    {
        EMBED_CALL(mergeview_stepped, MergeviewCtx, .work = args, .rows = (args->name[0] == 'p') ? -1 : 1);
        return GUI_WORK_TAKEN;
    }
    // the rows that the body shows are far fewer than an int counts
    const int displayed = (int)EMBED_CALL(mergeview_displayed, MergeviewCtx, .work = args);
    const int turns[6] = {-1, 1, -displayed, displayed, -0x3fffffff, 0x3fffffff};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_scrolls[at], .cap = 16ULL}))
        {
            EMBED_CALL(mergeview_scrolled, MergeviewCtx, .work = args, .rows = turns[at]);
            return GUI_WORK_TAKEN;
        }
    }
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_edits[at], .cap = 16ULL}))
        {
            return GUI_WORK_TAKEN;
        }
    }
    return GUI_WORK_PASSED;
}

// typed text goes to the reader's text while the reader writes, and else the view takes it and does nothing
static unsigned int mergeview_text_typed(const GuiWorkCfg *args)
{
    EMBED_CALL(cli_merge.type, CliMergeCfg, .text = args->text, .length = args->length);
    return GUI_WORK_TAKEN;
}

static void mergeview_close(const GuiWorkCfg *args)
{
    (void)args;
    s_stepped = -1;
    EMBED_CALL(cli_merge.close, CliMergeCfg, .at = 0u);
}

int gui_mergeview_resolved(char *path_out)
{
    if (!s_resolved)
    {
        return 0;
    }
    s_resolved = 0;
    VerbaLinea path = {path_out, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&path, s_resolved_path);
    return mmgr_line_finish(&path) != 0ULL;
}

const GuiWorkTable gui_mergeview_table = {
    .name = "merge",
    .draw = mergeview_draw,
    .hit = mergeview_hit,
    .press = mergeview_press,
    .wheel = mergeview_wheel,
    .key = mergeview_key,
    .text = mergeview_text_typed,
    .close = mergeview_close,
};
