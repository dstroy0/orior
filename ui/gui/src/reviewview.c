// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// reviewview.c: the review drawn over the editor from the CLI's rows and sentences. The code draws the rows in the
// window of the scroll alone, and finds each by the row height. Also its presses, wheel and keys
#include "reviewview.h"

#include "../../cli/src/code/review.h"
#include "../../../includes/command_line/cli_internal.h"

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
    const CliReviewRow *row_read;
} ReviewviewCtx;

// the file and line that the last press went to, and whether the window has yet to open it
static char s_went_path[CLI_PATH_MAX_LEN];
static unsigned int s_went_line;
static int s_went;

// `pixels` of the page at the frame's scale
EMBED_INLINE int reviewview_scaled(const ReviewviewCtx *args)
{
    return EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = args->pixels,
                      .scale = args->work->frame->scale);
}

// the bar at the view's top
EMBED_INLINE GuiRect reviewview_bar(const ReviewviewCtx *args)
{
    const GuiRect rect = args->work->rect;
    return (GuiRect){rect.x, rect.y, rect.width,
                     EMBED_CALL(reviewview_scaled, ReviewviewCtx, .work = args->work, .pixels = GUI_REVIEWVIEW_BAR)};
}

// the body under the bar
EMBED_INLINE GuiRect reviewview_body(const ReviewviewCtx *args)
{
    const GuiRect rect = args->work->rect;
    const GuiRect bar = EMBED_CALL(reviewview_bar, ReviewviewCtx, .work = args->work);
    return (GuiRect){rect.x, bar.y + bar.height, rect.width, rect.height - bar.height};
}

// how many whole rows the body shows
EMBED_INLINE unsigned int reviewview_displayed(const ReviewviewCtx *args)
{
    const GuiRect body = EMBED_CALL(reviewview_body, ReviewviewCtx, .work = args->work);
    const int row = EMBED_CALL(reviewview_scaled, ReviewviewCtx, .work = args->work, .pixels = GUI_REVIEWVIEW_ROW);
    // a height and a row's both are positive where the code divides by them
    return ((row > 0) && (body.height > 0)) ? (unsigned int)(body.height / row) : 0u;
}

// the close tool at the bar's right
EMBED_INLINE GuiRect reviewview_close_rect(const ReviewviewCtx *args)
{
    const GuiRect bar = EMBED_CALL(reviewview_bar, ReviewviewCtx, .work = args->work);
    const int pad = EMBED_CALL(reviewview_scaled, ReviewviewCtx, .work = args->work, .pixels = GUI_REVIEWVIEW_PAD);
    const int tool = EMBED_CALL(reviewview_scaled, ReviewviewCtx, .work = args->work, .pixels = GUI_REVIEWVIEW_TOOL);
    return (GuiRect){bar.x + bar.width - pad - tool, bar.y + ((bar.height - tool) / 2), tool, tool};
}

// `length` bytes of `text` drawn from `x_f32` in `face` at `size` page pixels, its baseline centered in `rect`, cut to
// `clip`: the x after it
EMBED_INLINE float reviewview_text(const ReviewviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    // a text size is far inside an int and stays positive at any scale
    const unsigned int size =
        (unsigned int)EMBED_CALL(reviewview_scaled, ReviewviewCtx, .work = work, .pixels = (int)args->size);
    return EMBED_CALL(
        gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = work->raster, .glyphs = work->glyphs,
        .face = args->face, .size = size, .x_f32 = args->x_f32,
        .y = EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = work->glyphs, .face = args->face,
                        .size = size, .top = args->rect.y, .pixel_height = args->rect.height),
        .text = args->text, .length = args->length, .color = args->color,
        .clip = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->clip, .other = work->rect));
}

// `rect` filled with `color`, no further than the view
EMBED_INLINE void reviewview_fill(const ReviewviewCtx *args)
{
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = args->work->raster,
               .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->rect,
                                  .other = args->work->rect),
               .color = args->color);
}

// the bar drawn: the sides sentence from its left, cut before the close tool, then the tool and the line under it
EMBED_INLINE void reviewview_bar_draw(const ReviewviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiPalette *const palette = work->palette;
    const GuiRect bar = EMBED_CALL(reviewview_bar, ReviewviewCtx, .work = work);
    const int pad = EMBED_CALL(reviewview_scaled, ReviewviewCtx, .work = work, .pixels = GUI_REVIEWVIEW_PAD);
    const GuiRect tool = EMBED_CALL(reviewview_close_rect, ReviewviewCtx, .work = work);
    char sides[CLI_NAME_MAX_LEN + 64u];
    VerbaLinea line = {sides, sizeof(sides), 0ULL};
    EMBED_CALL(cli_review_row_table.sentence, CliReviewRowCfg, .part = CLI_REVIEW_SENTENCE_SIDES, .out = &line);
    (void)EMBED_CALL(reviewview_text, ReviewviewCtx, .work = work, .face = GUI_FACE_HEAD_BOLD,
                     .size = GUI_REVIEWVIEW_BAR_SIZE, .x_f32 = (float)(bar.x + pad), .text = sides,
                     .length = mmgr_line_ok(&line) ? line.at : 0ULL, .color = palette->text, .rect = bar,
                     .clip = (GuiRect){bar.x, bar.y, tool.x - pad - bar.x, bar.height});
    // an icon's side is far inside an int and stays positive at any scale
    const unsigned int icon =
        (unsigned int)EMBED_CALL(reviewview_scaled, ReviewviewCtx, .work = work, .pixels = GUI_REVIEWVIEW_TOOL_ICON);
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
    EMBED_CALL(reviewview_fill, ReviewviewCtx, .work = work,
               .rect = (GuiRect){bar.x, bar.y + bar.height - 1, bar.width, 1}, .color = palette->line);
}

// The color of how the change touched a piece, `row_read` its head. That is the second mark's where it came, and the
// first's where it went. It is the signal's where it moved, and the third mark's where it changed
EMBED_INLINE GuiColor reviewview_how_color(const ReviewviewCtx *args)
{
    const GuiPalette *const palette = args->work->palette;
    switch (args->row_read->how)
    {
    case CLI_REVIEW_HOW_ADDED:
        return palette->mark[1];
    case CLI_REVIEW_HOW_REMOVED:
        return palette->mark[0];
    case CLI_REVIEW_HOW_MOVED:
        return palette->signal;
    default:
        return palette->mark[2];
    }
}

// the row `row_read` drawn in `rect`
EMBED_INLINE void reviewview_row_draw(const ReviewviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiPalette *const palette = work->palette;
    const CliReviewRow *const row = args->row_read;
    const GuiRect rect = args->rect;
    const int pad = EMBED_CALL(reviewview_scaled, ReviewviewCtx, .work = work, .pixels = GUI_REVIEWVIEW_PAD);
    const int gutter = EMBED_CALL(reviewview_scaled, ReviewviewCtx, .work = work, .pixels = GUI_REVIEWVIEW_GUTTER);
    const GuiRect text = {rect.x + gutter, rect.y, rect.width - gutter, rect.height};
    if (row->type == CLI_REVIEW_ROW_GAP)
    {
        EMBED_CALL(reviewview_fill, ReviewviewCtx, .work = work,
                   .rect = (GuiRect){rect.x + pad, rect.y + (rect.height / 2), rect.width - (2 * pad), 1},
                   .color = palette->line);
        return;
    }
    if (row->type == CLI_REVIEW_ROW_PIECE)
    {
        const GuiColor how = EMBED_CALL(reviewview_how_color, ReviewviewCtx, .work = work, .row_read = row);
        EMBED_CALL(reviewview_fill, ReviewviewCtx, .work = work, .rect = rect,
                   .color = (palette->line & 0x00ffffffu) | (GUI_REVIEWVIEW_TINT << 24u));
        EMBED_CALL(reviewview_fill, ReviewviewCtx, .work = work,
                   .rect = (GuiRect){rect.x, rect.y,
                                     EMBED_CALL(reviewview_scaled, ReviewviewCtx, .work = work,
                                                .pixels = GUI_REVIEWVIEW_STRIPE),
                                     rect.height},
                   .color = how);
        (void)EMBED_CALL(reviewview_text, ReviewviewCtx, .work = work, .face = GUI_FACE_HEAD_BOLD,
                         .size = GUI_REVIEWVIEW_LINE_SIZE, .x_f32 = (float)(rect.x + pad), .text = row->text,
                         .length = row->length, .color = palette->text, .rect = rect, .clip = rect);
        return;
    }
    if (row->type == CLI_REVIEW_ROW_OTHER)
    {
        (void)EMBED_CALL(reviewview_text, ReviewviewCtx, .work = work, .face = GUI_FACE_HEAD,
                         .size = GUI_REVIEWVIEW_LINE_SIZE, .x_f32 = (float)(rect.x + pad), .text = row->text,
                         .length = row->length, .color = palette->text_3, .rect = rect, .clip = rect);
        return;
    }
    const GuiColor mark = (row->type == CLI_REVIEW_ROW_ADDED)     ? palette->mark[1]
                          : (row->type == CLI_REVIEW_ROW_REMOVED) ? palette->mark[0]
                                                                  : 0u;
    if (mark != 0u)
    {
        EMBED_CALL(reviewview_fill, ReviewviewCtx, .work = work, .rect = rect,
                   .color = (mark & 0x00ffffffu) | (GUI_REVIEWVIEW_TINT << 24u));
    }
    char gutter_text[16];
    VerbaLinea number = {gutter_text, sizeof(gutter_text), 0ULL};
    if (row->line != CLI_REVIEW_NONE)
    {
        mmgr_line_decimal(&number, (unsigned long long)row->line + 1ULL, 1u);
    }
    mmgr_line_put(&number, (row->type == CLI_REVIEW_ROW_ADDED)     ? " +"
                           : (row->type == CLI_REVIEW_ROW_REMOVED) ? " -"
                                                                   : "");
    (void)EMBED_CALL(reviewview_text, ReviewviewCtx, .work = work, .face = GUI_FACE_CODE,
                     .size = GUI_REVIEWVIEW_LINE_SIZE, .x_f32 = (float)(rect.x + pad), .text = gutter_text,
                     .length = number.at, .color = palette->text_3, .rect = rect,
                     .clip = (GuiRect){rect.x, rect.y, gutter, rect.height});
    (void)EMBED_CALL(reviewview_text, ReviewviewCtx, .work = work, .face = GUI_FACE_CODE,
                     .size = GUI_REVIEWVIEW_LINE_SIZE, .x_f32 = (float)text.x, .text = row->text,
                     .length = row->length,
                     .color = (row->type == CLI_REVIEW_ROW_SAME) ? palette->text_2 : palette->text, .rect = rect,
                     .clip = text);
}

// the body drawn: the CLI's sentence in place of rows where the review has none. Else the rows from the one scrolled
// to, as many as the body shows
EMBED_INLINE void reviewview_body_draw(const ReviewviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiRect body = EMBED_CALL(reviewview_body, ReviewviewCtx, .work = work);
    const int pad = EMBED_CALL(reviewview_scaled, ReviewviewCtx, .work = work, .pixels = GUI_REVIEWVIEW_PAD);
    const int height = EMBED_CALL(reviewview_scaled, ReviewviewCtx, .work = work, .pixels = GUI_REVIEWVIEW_ROW);
    const unsigned int rows = EMBED_CALL(cli_review_row_table.rows, CliReviewRowCfg, .at = 0u);
    if (rows == 0u)
    {
        char empty[CLI_NAME_MAX_LEN + 64u];
        VerbaLinea line = {empty, sizeof(empty), 0ULL};
        EMBED_CALL(cli_review_row_table.sentence, CliReviewRowCfg, .part = CLI_REVIEW_SENTENCE_EMPTY, .out = &line);
        const GuiRect band = {body.x, body.y + pad, body.width, height};
        (void)EMBED_CALL(reviewview_text, ReviewviewCtx, .work = work, .face = GUI_FACE_HEAD,
                         .size = GUI_REVIEWVIEW_BAR_SIZE, .x_f32 = (float)(body.x + pad), .text = empty,
                         .length = mmgr_line_ok(&line) ? line.at : 0ULL, .color = work->palette->text_2,
                         .rect = band, .clip = band);
        return;
    }
    const unsigned int displayed = EMBED_CALL(reviewview_displayed, ReviewviewCtx, .work = work) + 1u;
    const unsigned int first = work->work_read->scroll;
    for (unsigned int at = first; (at < rows) && (at < first + displayed); at += 1u)
    {
        CliReviewRow row;
        if (!EMBED_CALL(cli_review_row_table.row, CliReviewRowCfg, .at = at, .row_out = &row))
        {
            break;
        }
        // the rows drawn are fewer than the body shows, far inside an int
        const int y = body.y + ((int)(at - first) * height);
        EMBED_CALL(reviewview_row_draw, ReviewviewCtx, .work = work, .row_read = &row,
                   .rect = (GuiRect){body.x, y, body.width, height});
    }
}

static void reviewview_draw(const GuiWorkCfg *args)
{
    EMBED_CALL(reviewview_bar_draw, ReviewviewCtx, .work = args);
    EMBED_CALL(reviewview_body_draw, ReviewviewCtx, .work = args);
}

static int reviewview_hit(const GuiWorkCfg *args)
{
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                   .rect = EMBED_CALL(reviewview_close_rect, ReviewviewCtx, .work = args), .x = args->x, .y = args->y))
    {
        *args->index_out = GUI_REVIEWVIEW_CLOSE;
        return 1;
    }
    const GuiRect body = EMBED_CALL(reviewview_body, ReviewviewCtx, .work = args);
    const int height = EMBED_CALL(reviewview_scaled, ReviewviewCtx, .work = args, .pixels = GUI_REVIEWVIEW_ROW);
    if (!EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = body, .x = args->x, .y = args->y) ||
        (height <= 0))
    {
        return 0;
    }
    // the pixel is below the body's top, and the rows it is down are far fewer than an unsigned int counts
    const unsigned int row = args->work_read->scroll + (unsigned int)((args->y - body.y) / height);
    if (row >= EMBED_CALL(cli_review_row_table.rows, CliReviewRowCfg, .at = 0u))
    {
        return 0;
    }
    *args->index_out = GUI_REVIEWVIEW_ROWS + row;
    return 1;
}

// the scroll moved by `rows` rows, no further than the last row fills the body
EMBED_INLINE void reviewview_scrolled(const ReviewviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const unsigned int rows = EMBED_CALL(cli_review_row_table.rows, CliReviewRowCfg, .at = 0u);
    const unsigned int displayed = EMBED_CALL(reviewview_displayed, ReviewviewCtx, .work = work);
    const unsigned int max = (rows > displayed) ? rows - displayed : 0u;
    // the scroll and the rows are far fewer than an int counts
    const long long required = (long long)work->work->scroll + (long long)args->rows;
    // the clamped scroll lies between 0 and `max`, inside an unsigned int
    const unsigned int below_max = (required > (long long)max) ? max : (unsigned int)required;
    work->work->scroll = (required < 0LL) ? 0u : below_max;
}

// A press on a row with a place in a file keeps that place for the window, and closes the view. The close tool closes
// it, and a press on any other row does nothing
static unsigned int reviewview_press(const GuiWorkCfg *args)
{
    if (args->index == GUI_REVIEWVIEW_CLOSE)
    {
        return GUI_WORK_CLOSES;
    }
    CliReviewRow row;
    if ((args->index < GUI_REVIEWVIEW_ROWS) ||
        !EMBED_CALL(cli_review_row_table.row, CliReviewRowCfg, .at = args->index - GUI_REVIEWVIEW_ROWS,
                    .row_out = &row) ||
        (row.line == CLI_REVIEW_NONE) || (row.path[0] == '\0'))
    {
        return GUI_WORK_TAKEN;
    }
    VerbaLinea path = {s_went_path, sizeof(s_went_path), 0ULL};
    mmgr_line_put(&path, row.path);
    s_went = mmgr_line_finish(&path) != 0ULL;
    s_went_line = row.line;
    return s_went ? GUI_WORK_CLOSES : GUI_WORK_TAKEN;
}

static unsigned int reviewview_wheel(const GuiWorkCfg *args)
{
    EMBED_CALL(reviewview_scrolled, ReviewviewCtx, .work = args, .rows = args->rows);
    return GUI_WORK_TAKEN;
}

// The arrows, the pages, Home and End scroll. The view takes the keys that edit a text and does nothing, with the
// editor under the view kept where it is. Any other key passes on
static unsigned int reviewview_key(const GuiWorkCfg *args)
{
    static const char *const s_scrolls[6] = {"Up", "Down", "PageUp", "PageDown", "Home", "End"};
    static const char *const s_edits[5] = {"Backspace", "Delete", "Enter", "Tab", "Shift+Tab"};
    // the rows that the body shows are far fewer than an int counts
    const int displayed = (int)EMBED_CALL(reviewview_displayed, ReviewviewCtx, .work = args);
    const int turns[6] = {-1, 1, -displayed, displayed, -0x3fffffff, 0x3fffffff};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_scrolls[at], .cap = 16ULL}))
        {
            EMBED_CALL(reviewview_scrolled, ReviewviewCtx, .work = args, .rows = turns[at]);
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

// the view takes typed text and does nothing, with the editor under the view kept where it is
static unsigned int reviewview_text_typed(const GuiWorkCfg *args)
{
    (void)args;
    return GUI_WORK_TAKEN;
}

static void reviewview_close(const GuiWorkCfg *args)
{
    (void)args;
    EMBED_CALL(cli_review_opening.close, CliReviewOpenCfg, .root = NULL);
}

int gui_reviewview_went(char *path_out, unsigned int *line_out)
{
    if (!s_went)
    {
        return 0;
    }
    s_went = 0;
    VerbaLinea path = {path_out, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&path, s_went_path);
    *line_out = s_went_line;
    return mmgr_line_finish(&path) != 0ULL;
}

const GuiWorkTable gui_reviewview_table = {
    .name = "review",
    .draw = reviewview_draw,
    .hit = reviewview_hit,
    .press = reviewview_press,
    .wheel = reviewview_wheel,
    .key = reviewview_key,
    .text = reviewview_text_typed,
    .close = reviewview_close,
};
