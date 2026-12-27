// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// diffview.c: the compare drawn over the editor from the CLI's rows and sentences. The code draws the rows in the
// window of the scroll alone, and finds each by the row height. Also its presses, wheel and keys, passed to the CLI's
// steps and options
#include "diffview.h"

#include "../../../includes/develop/editor/document.h"
#include "../../../includes/program/command_line/command_line.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/text/messages/messages.h"
#include "../../cli/src/code/diff_view.h"
#include "../../cli/src/code/review_comments.h"
#include "../../cli/src/command_line/compare_commands.h"

// A review comment of the view's file as the body sets it out. Its place in the CLI's table, and the right line where
// it sits. Then whether no line holds its text. The draft is the comment CLI_COMMENTS_NONE
typedef struct
{
    unsigned int comment;
    unsigned int line;
    int gone;
} DiffviewNote;

// the body's notes: the comments of the view's file and the draft, and how many
typedef struct
{
    DiffviewNote note[CLI_COMMENTS_MAX + 1u];
    unsigned int count;
} DiffviewNotes;

typedef struct
{
    const WorkCfg *work;
    int pixels;
    Rect rect;
    Rect clip;
    unsigned int face;
    unsigned int size;
    float x_f32;
    const char *text;
    unsigned long long length;
    Color color;
    unsigned int which;
    int rows;
    int direction;
    unsigned int row;
    int right;
    const CliDiffViewRow *row_read;
    int on;
    int enabled;
} DiffviewCtx;

// `pixels` of the page at the frame's scale
EMBED_INLINE int diffview_scaled(const DiffviewCtx *args)
{
    return EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = args->pixels,
                      .scale = args->work->frame->scale);
}

// the bar at the view's top
EMBED_INLINE Rect diffview_bar(const DiffviewCtx *args)
{
    const Rect rect = args->work->rect;
    return (Rect){rect.x, rect.y, rect.width,
                  EMBED_CALL(diffview_scaled, DiffviewCtx, .work = args->work, .pixels = GUI_DIFFVIEW_BAR)};
}

// the summary's row under the bar, of no height while the CLI answers none
EMBED_INLINE Rect diffview_summary(const DiffviewCtx *args)
{
    const Rect bar = EMBED_CALL(diffview_bar, DiffviewCtx, .work = args->work);
    unsigned long long length = 0ULL;
    char copied[CLI_DIFF_VIEW_TEXT_MAX];
    (void)EMBED_CALL(cli_diff_view_at_row_length.summary, CliDiffViewAtRowLengthCfg, .length_out = &length,
                     .text_out = copied);
    return (Rect){bar.x, bar.y + bar.height, bar.width,
                  (length != 0ULL)
                      ? EMBED_CALL(diffview_scaled, DiffviewCtx, .work = args->work, .pixels = GUI_DIFFVIEW_SUMMARY)
                      : 0};
}

// the body under the bar and the summary
EMBED_INLINE Rect diffview_body(const DiffviewCtx *args)
{
    const Rect rect = args->work->rect;
    const Rect summary = EMBED_CALL(diffview_summary, DiffviewCtx, .work = args->work);
    const int top = summary.y + summary.height;
    return (Rect){rect.x, top, rect.width, rect.y + rect.height - top};
}

// how many whole rows the body shows
EMBED_INLINE unsigned int diffview_displayed(const DiffviewCtx *args)
{
    const Rect body = EMBED_CALL(diffview_body, DiffviewCtx, .work = args->work);
    const int row = EMBED_CALL(diffview_scaled, DiffviewCtx, .work = args->work, .pixels = GUI_DIFFVIEW_ROW);
    // a height and a row's both are positive where the code divides by them
    return ((row > 0) && (body.height > 0)) ? (unsigned int)(body.height / row) : 0u;
}

// the rectangle of the control `which`: the tools from the bar's right, close last, then the structure box and the
// white space box before them
EMBED_INLINE Rect diffview_control(const DiffviewCtx *args)
{
    const Rect bar = EMBED_CALL(diffview_bar, DiffviewCtx, .work = args->work);
    const int pad = EMBED_CALL(diffview_scaled, DiffviewCtx, .work = args->work, .pixels = GUI_DIFFVIEW_PAD);
    const int tool = EMBED_CALL(diffview_scaled, DiffviewCtx, .work = args->work, .pixels = GUI_DIFFVIEW_TOOL);
    const int box = EMBED_CALL(diffview_scaled, DiffviewCtx, .work = args->work, .pixels = GUI_DIFFVIEW_BOX_WIDTH);
    const int y = bar.y + ((bar.height - tool) / 2);
    const int right = bar.x + bar.width - pad;
    switch (args->which)
    {
    case GUI_DIFFVIEW_CLOSE:
        return (Rect){right - tool, y, tool, tool};
    case GUI_DIFFVIEW_PREVIOUS:
        return (Rect){right - (2 * tool), y, tool, tool};
    case GUI_DIFFVIEW_NEXT:
        return (Rect){right - (3 * tool), y, tool, tool};
    case GUI_DIFFVIEW_STRUCTURE:
        return (Rect){right - (3 * tool) - pad - box, bar.y, box, bar.height};
    default:
        return (Rect){right - (3 * tool) - pad - (2 * box), bar.y, box, bar.height};
    }
}

// `length` bytes of `text` drawn from `x_f32` in `face` at `size` page pixels, its baseline centered in `rect`, cut to
// `clip`: the x after it
EMBED_INLINE float diffview_text(const DiffviewCtx *args)
{
    const WorkCfg *const work = args->work;
    // a text size is far inside an int and stays positive at any scale
    const unsigned int size =
        (unsigned int)EMBED_CALL(diffview_scaled, DiffviewCtx, .work = work, .pixels = (int)args->size);
    return EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = work->raster, .face = args->face,
                      .size = size, .x_f32 = args->x_f32,
                      .y = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .face = args->face, .size = size,
                                      .top = args->rect.y, .pixel_height = args->rect.height),
                      .text = args->text, .length = args->length, .color = args->color,
                      .clip =
                          EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->clip, .other = work->rect));
}

// `rect` filled with `color`, no further than the view
EMBED_INLINE void diffview_fill(const DiffviewCtx *args)
{
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->work->raster,
               .rect =
                   EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->rect, .other = args->work->rect),
               .color = args->color);
}

// the tool `which` drawn as the icon `text`
EMBED_INLINE void diffview_tool_draw(const DiffviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Rect tool = EMBED_CALL(diffview_control, DiffviewCtx, .work = work, .which = args->which);
    // an icon's side is far inside an int and stays positive at any scale
    const unsigned int icon =
        (unsigned int)EMBED_CALL(diffview_scaled, DiffviewCtx, .work = work, .pixels = GUI_DIFFVIEW_TOOL_ICON);
    const RasterMask *const mask_bits = (EMBED_CALL(window_icons.ready, IconsCfg))
                                            ? EMBED_CALL(window_icons.icon, IconsCfg, .name = args->text, .size = icon,
                                                         .stroke = ICON_STROKE * (float)icon / ICON_UNITS)
                                            : EMBED_NULL;
    if (mask_bits != EMBED_NULL)
    {
        // the icon's side is far inside what an int represents
        EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = work->raster, .mask_bits = mask_bits,
                   .x = tool.x + ((tool.width - (int)icon) / 2), .y = tool.y + ((tool.height - (int)icon) / 2),
                   .color = work->palette->text_2, .clip = work->rect);
    }
}

// the box `which` drawn with its words, `which` the bar's part the CLI answers them for: pressed where `on`, quieter
// where not `enabled`
EMBED_INLINE void diffview_box_draw(const DiffviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const Rect area =
        EMBED_CALL(diffview_control, DiffviewCtx, .work = work,
                   .which = (args->which == CLI_DIFF_VIEW_BAR_SPACE) ? GUI_DIFFVIEW_SPACE : GUI_DIFFVIEW_STRUCTURE);
    const int side = EMBED_CALL(diffview_scaled, DiffviewCtx, .work = work, .pixels = GUI_DIFFVIEW_BOX);
    const int one = EMBED_CALL(diffview_scaled, DiffviewCtx, .work = work, .pixels = 1);
    const Rect box = {area.x, area.y + ((area.height - side) / 2), side, side};
    const Color border = args->enabled ? palette->line : palette->text_3;
    EMBED_CALL(diffview_fill, DiffviewCtx, .work = work, .rect = box, .color = border);
    EMBED_CALL(diffview_fill, DiffviewCtx, .work = work,
               .rect = (Rect){box.x + one, box.y + one, box.width - (2 * one), box.height - (2 * one)},
               .color = args->on ? palette->signal : palette->editor_background);
    unsigned long long length = 0ULL;
    char copied[CLI_DIFF_VIEW_TEXT_MAX];
    const char *const words = EMBED_CALL(cli_diff_view_at_row_length.bar, CliDiffViewAtRowLengthCfg,
                                         .part = args->which, .length_out = &length, .text_out = copied);
    (void)EMBED_CALL(
        diffview_text, DiffviewCtx, .work = work, .face = FACE_HEAD, .size = GUI_DIFFVIEW_BAR_SIZE,
        .x_f32 = (float)(box.x + side +
                         EMBED_CALL(diffview_scaled, DiffviewCtx, .work = work, .pixels = GUI_DIFFVIEW_BOX_GAP)),
        .text = words, .length = length, .color = args->enabled ? palette->text_2 : palette->text_3, .rect = area,
        .clip = area);
}

// the bar drawn: the label, the sides sentence and the where sentence from its left, cut before the boxes. Then the
// boxes as the CLI answers their options, the tools, and the line under it
EMBED_INLINE void diffview_bar_draw(const DiffviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const Rect bar = EMBED_CALL(diffview_bar, DiffviewCtx, .work = work);
    const int pad = EMBED_CALL(diffview_scaled, DiffviewCtx, .work = work, .pixels = GUI_DIFFVIEW_PAD);
    const Rect space = EMBED_CALL(diffview_control, DiffviewCtx, .work = work, .which = GUI_DIFFVIEW_SPACE);
    const Rect words = {bar.x, bar.y, space.x - pad - bar.x, bar.height};
    unsigned long long length = 0ULL;
    char copied[CLI_DIFF_VIEW_TEXT_MAX];
    const char *text = EMBED_CALL(cli_diff_view_at_row_length.bar, CliDiffViewAtRowLengthCfg,
                                  .part = CLI_DIFF_VIEW_BAR_LABEL, .length_out = &length, .text_out = copied);
    float x = EMBED_CALL(diffview_text, DiffviewCtx, .work = work, .face = FACE_HEAD_BOLD,
                         .size = GUI_DIFFVIEW_BAR_SIZE, .x_f32 = (float)(bar.x + pad), .text = text, .length = length,
                         .color = palette->text, .rect = bar, .clip = words);
    text = EMBED_CALL(cli_diff_view_at_row_length.bar, CliDiffViewAtRowLengthCfg, .part = CLI_DIFF_VIEW_BAR_SIDES,
                      .length_out = &length, .text_out = copied);
    x = EMBED_CALL(diffview_text, DiffviewCtx, .work = work, .face = FACE_HEAD, .size = GUI_DIFFVIEW_BAR_SIZE,
                   .x_f32 = x + (float)pad, .text = text, .length = length, .color = palette->text_2, .rect = bar,
                   .clip = words);
    text = EMBED_CALL(cli_diff_view_at_row_length.where, CliDiffViewAtRowLengthCfg, .length_out = &length,
                      .text_out = copied);
    (void)EMBED_CALL(diffview_text, DiffviewCtx, .work = work, .face = FACE_HEAD, .size = GUI_DIFFVIEW_BAR_SIZE,
                     .x_f32 = x + (float)pad, .text = text, .length = length, .color = palette->text_3, .rect = bar,
                     .clip = words);
    static const unsigned int s_options[2] = {CLI_DIFF_VIEW_SPACE, CLI_DIFF_VIEW_STRUCTURE};
    static const unsigned int s_parts[2] = {CLI_DIFF_VIEW_BAR_SPACE, CLI_DIFF_VIEW_BAR_STRUCTURE};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        int on = 0;
        int enabled = 0;
        EMBED_CALL(cli_diff_view_option_on.option_get, CliDiffViewOptionOnCfg, .option = s_options[at], .on_out = &on,
                   .enabled_out = &enabled);
        EMBED_CALL(diffview_box_draw, DiffviewCtx, .work = work, .which = s_parts[at], .on = on, .enabled = enabled);
    }
    EMBED_CALL(diffview_tool_draw, DiffviewCtx, .work = work, .which = GUI_DIFFVIEW_NEXT, .text = "pull");
    EMBED_CALL(diffview_tool_draw, DiffviewCtx, .work = work, .which = GUI_DIFFVIEW_PREVIOUS, .text = "push");
    EMBED_CALL(diffview_tool_draw, DiffviewCtx, .work = work, .which = GUI_DIFFVIEW_CLOSE, .text = "close");
    EMBED_CALL(diffview_fill, DiffviewCtx, .work = work, .rect = (Rect){bar.x, bar.y + bar.height - 1, bar.width, 1},
               .color = palette->line);
    const Rect summary = EMBED_CALL(diffview_summary, DiffviewCtx, .work = work);
    if (summary.height > 0)
    {
        text = EMBED_CALL(cli_diff_view_at_row_length.summary, CliDiffViewAtRowLengthCfg, .length_out = &length,
                          .text_out = copied);
        (void)EMBED_CALL(diffview_text, DiffviewCtx, .work = work, .face = FACE_HEAD, .size = GUI_DIFFVIEW_SUMMARY_SIZE,
                         .x_f32 = (float)(summary.x + pad), .text = text, .length = length, .color = palette->text_2,
                         .rect = summary, .clip = summary);
    }
}

// the tint of a half, `right` the right one, by what the row `row_read` is. A changed row's is in the third mark's. A
// line put in is in the second's on the right. A line taken out is in the first's on the left. Each is at the tint's
// alpha. None for a row that both share
EMBED_INLINE Color diffview_tint(const DiffviewCtx *args)
{
    const Palette *const palette = args->work->palette;
    const unsigned int type = args->row_read->type;
    const Color mark = (type == CLI_CHANGED)                               ? palette->mark[2]
                       : ((type == CLI_DIFF_VIEW_ADDED) && args->right)    ? palette->mark[1]
                       : ((type == CLI_DIFF_VIEW_REMOVED) && !args->right) ? palette->mark[0]
                                                                           : 0u;
    return (mark != 0u) ? ((mark & 0x00ffffffu) | (GUI_DIFFVIEW_TINT << 24u)) : 0u;
}

// The line of the row `row` on its right side where `right`, else its left, as UTF-8 at the end of `out`. A drawn half
// takes `units` at max, as many as it shows. A comment takes the row's own, which the line's text then matches whole
static void diffview_line_utf8(const CliDiffViewRow *row, int right, unsigned long long units, VerbaLinea *out)
{
    const unsigned long long count = right ? row->right_count : row->left_count;
    EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg,
               .units = right ? row->right_units : row->left_units, .count = (count < units) ? count : units,
               .out = out);
}

// a half of the row `row_read` drawn in `rect`, `right` the right one. A gap where the side has no line, else its tint
// and its number counted from 1. Also its line's units as UTF-8, as many as the half shows
EMBED_INLINE void diffview_half_draw(const DiffviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const CliDiffViewRow *const row = args->row_read;
    const Rect half = args->rect;
    const int has = args->right ? row->has_right : row->has_left;
    if (!has)
    {
        EMBED_CALL(diffview_fill, DiffviewCtx, .work = work, .rect = half,
                   .color = (palette->line & 0x00ffffffu) | (GUI_DIFFVIEW_TINT << 24u));
        return;
    }
    const Color tint = EMBED_CALL(diffview_tint, DiffviewCtx, .work = work, .row_read = row, .right = args->right);
    if (tint != 0u)
    {
        EMBED_CALL(diffview_fill, DiffviewCtx, .work = work, .rect = half, .color = tint);
    }
    const int pad = EMBED_CALL(diffview_scaled, DiffviewCtx, .work = work, .pixels = GUI_DIFFVIEW_PAD);
    const int number = EMBED_CALL(diffview_scaled, DiffviewCtx, .work = work, .pixels = GUI_DIFFVIEW_NUMBER);
    char digits[12];
    VerbaLinea line = {digits, EMBED_SIZEOF(digits), 0ULL};
    mmgr_line_decimal(&line, (args->right ? row->right_line : row->left_line) + 1ULL, 1u);
    (void)EMBED_CALL(diffview_text, DiffviewCtx, .work = work, .face = FACE_CODE, .size = GUI_DIFFVIEW_NUMBER_SIZE,
                     .x_f32 = (float)(half.x + pad), .text = digits, .length = line.at, .color = palette->text_3,
                     .rect = half, .clip = (Rect){half.x, half.y, number, half.height});
    char text[GUI_DIFFVIEW_LINE_BYTES];
    VerbaLinea utf8 = {text, EMBED_SIZEOF(text), 0ULL};
    diffview_line_utf8(row, args->right, GUI_DIFFVIEW_LINE_UNITS, &utf8);
    (void)EMBED_CALL(diffview_text, DiffviewCtx, .work = work, .face = FACE_CODE, .size = GUI_DIFFVIEW_LINE_SIZE,
                     .x_f32 = (float)(half.x + number), .text = text, .length = utf8.at, .color = palette->text,
                     .rect = half, .clip = (Rect){half.x + number, half.y, half.width - number, half.height});
}

// The view's file's path into `path`, sized for CLI_DIFF_VIEW_TEXT_MAX, where the view shows its changes against its
// last commit: its length, else 0
static unsigned long long diffview_path(char *path)
{
    unsigned long long length = 0ULL;
    (void)EMBED_CALL(cli_diff_view_at_row_length.bar, CliDiffViewAtRowLengthCfg, .part = CLI_DIFF_VIEW_BAR_PATH,
                     .length_out = &length, .text_out = path);
    return length;
}

// The right side's lines gathered from the rows, as cli_comments.anchor reads them. Each line's start goes into
// `starts`, its length into `lengths` and its text at `text`'s end, and their count into `count`. A first walk with no
// `starts` counts the lines and their bytes, into `count` and `text->at`
static void diffview_right_lines(const char **starts, unsigned long long *lengths, VerbaLinea *text,
                                 unsigned int *count)
{
    const unsigned int rows = EMBED_CALL(cli_diff_view_at_row_length.rows, CliDiffViewAtRowLengthCfg, .at = 0u);
    *count = 0u;
    for (unsigned int at = 0u; at < rows; at += 1u)
    {
        CliDiffViewRow row;
        if (!EMBED_CALL(cli_diff_view_at_row_length.row, CliDiffViewAtRowLengthCfg, .at = at, .row = &row) ||
            !row.has_right || (row.right_line < *count))
        {
            continue;
        }
        *count = row.right_line + 1u;
        if (starts == EMBED_NULL)
        {
            const unsigned long long units =
                (row.right_count < CLI_DIFF_VIEW_ROW_UNITS) ? row.right_count : CLI_DIFF_VIEW_ROW_UNITS;
            text->at += 3ULL * units;
        }
        else
        {
            const unsigned long long start = text->at;
            diffview_line_utf8(&row, 1, CLI_DIFF_VIEW_ROW_UNITS, text);
            starts[row.right_line] = text->out + start;
            lengths[row.right_line] = text->at - start;
        }
    }
}

// The comments of the view's file into `notes`. Each sits at the right line where cli_comments.anchor finds it among
// the right side's lines. Where no line holds its text, the note marks it gone from its line
static void diffview_notes_anchored(DiffviewNotes *notes)
{
    notes->count = 0u;
    char path[CLI_DIFF_VIEW_TEXT_MAX];
    if (diffview_path(path) == 0ULL)
    {
        return;
    }
    const unsigned int comments = EMBED_CALL(cli_comments.count, CliCommentsCfg, .at = 0u);
    for (unsigned int at = 0u; at < comments; at += 1u)
    {
        CliComment comment;
        if (EMBED_CALL(cli_comments.at, CliCommentsCfg, .at = at, .comment_out = &comment) &&
            cellul.eq(&(CatenaFinitaCfg){.src = comment.path, .other = path, .cap = PATH_MAX_LEN}))
        {
            notes->note[notes->count] = (DiffviewNote){at, comment.line, 1};
            notes->count += 1u;
        }
    }
    if (notes->count != 0u)
    {
        // The lines' starts, their lengths and their texts go in one cell of the temporary tier. Each line takes a
        // pointer and a length, and the texts' bytes follow them all
        VerbaLinea sizing = {EMBED_NULL, 0ULL, 0ULL};
        unsigned int count = 0u;
        diffview_right_lines(EMBED_NULL, EMBED_NULL, &sizing, &count);
        const unsigned long long slots =
            (unsigned long long)count * (EMBED_SIZEOF(char *) + EMBED_SIZEOF(unsigned long long));
        const char **const starts = g_platform_guard->temporary_buf_alloc(slots + sizing.at + 1ULL, g_diff_view_owner);
        if (starts != EMBED_NULL)
        {
            unsigned long long *const lengths = (unsigned long long *)(void *)(starts + count);
            for (unsigned int line = 0u; line < count; line += 1u)
            {
                starts[line] = "";
                lengths[line] = 0ULL;
            }
            VerbaLinea text = {(char *)(void *)(lengths + count), sizing.at + 1ULL, 0ULL};
            unsigned int filled = 0u;
            diffview_right_lines(starts, lengths, &text, &filled);
            for (unsigned int each = 0u; each < notes->count; each += 1u)
            {
                unsigned int line = notes->note[each].line;
                const int held = EMBED_CALL(cli_comments.anchor, CliCommentsCfg, .at = notes->note[each].comment,
                                            .lines = starts, .lengths = lengths, .length = filled, .line_out = &line);
                notes->note[each] = (DiffviewNote){notes->note[each].comment, line, !held};
            }
        }
        g_platform_guard->buf_release((void *)starts, g_diff_view_owner);
    }
}

// The body's notes, kept from read to read. The comments' notes and how many, and the counts of changes that they
// follow: of the CLI's comments and of its compare. The anchors walk every row. Thus the view finds them again only
// where either count moved. An empty table, no compare and no change match the notes as they begin
static struct
{
    DiffviewNotes notes;
    unsigned int comments;
    unsigned long long comment_changes;
    unsigned long long view_changes;
} s_diffview_notes;

// The body's notes: the comments of the view's file at their anchors, found again where the comments or the compare
// changed. Then the draft where it is on the file. The draft changes with each key, and each call reads it
static const DiffviewNotes *diffview_notes(void)
{
    const unsigned long long comment_changes = EMBED_CALL(cli_comments.changes, CliCommentsCfg, .at = 0u);
    const unsigned long long view_changes =
        EMBED_CALL(cli_diff_view_at_row_length.changes, CliDiffViewAtRowLengthCfg, .at = 0u);
    DiffviewNotes *const notes = &s_diffview_notes.notes;
    if ((comment_changes != s_diffview_notes.comment_changes) || (view_changes != s_diffview_notes.view_changes))
    {
        diffview_notes_anchored(notes);
        s_diffview_notes.comments = notes->count;
        s_diffview_notes.comment_changes = comment_changes;
        s_diffview_notes.view_changes = view_changes;
    }
    notes->count = s_diffview_notes.comments;
    CliComment draft;
    unsigned long long length = 0ULL;
    char path[CLI_DIFF_VIEW_TEXT_MAX];
    if (EMBED_CALL(cli_comments.draft, CliCommentsCfg, .comment_out = &draft, .length_out = &length) &&
        (diffview_path(path) != 0ULL) &&
        cellul.eq(&(CatenaFinitaCfg){.src = draft.path, .other = path, .cap = PATH_MAX_LEN}))
    {
        notes->note[notes->count] = (DiffviewNote){CLI_COMMENTS_NONE, draft.line, 0};
        notes->count += 1u;
    }
    return notes;
}

// The body of the note `note`: the comment's, or the draft's. Its length goes into `length`, and whether the reader
// resolved its comment into `done`
static const char *diffview_note_body(const DiffviewNote *note, unsigned long long *length, int *done)
{
    CliComment comment;
    *done = 0;
    if (note->comment == CLI_COMMENTS_NONE)
    {
        if (EMBED_CALL(cli_comments.draft, CliCommentsCfg, .comment_out = &comment, .length_out = length))
        {
            return comment.body;
        }
        *length = 0ULL;
        return "";
    }
    if (!EMBED_CALL(cli_comments.at, CliCommentsCfg, .at = note->comment, .comment_out = &comment))
    {
        *length = 0ULL;
        return "";
    }
    *done = comment.done;
    *length = cellul.len(&(CatenaFinitaCfg){.src = comment.body, .cap = CLI_COMMENTS_DRAFT});
    return comment.body;
}

// the rows of a note's box: its body's lines and the row of its buttons
static unsigned int diffview_note_rows(const DiffviewNote *note)
{
    unsigned long long length = 0ULL;
    int done = 0;
    const char *const body = diffview_note_body(note, &length, &done);
    unsigned int rows = 2u;
    unsigned long long at = 0ULL;
    while (at < length)
    {
        const char *const found =
            (const char *)memor.chr(&(MemoriaCfg){.src = &body[at], .bytes = (embed_word)(length - at), .val = '\n'});
        if (found == EMBED_NULL)
        {
            break;
        }
        rows += 1u;
        // a newline found lies within the body, past `at`
        at = (unsigned long long)(found - body) + 1ULL;
    }
    return rows;
}

// The button `which` of a note's box in `rect`, 0 the first and 1 the second, at the right end of its last row. A
// comment's are Resolve or Reopen and Delete, and the draft's Comment and Cancel. Each is as wide as its label
EMBED_INLINE Rect diffview_note_button(const DiffviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const int pad = EMBED_CALL(diffview_scaled, DiffviewCtx, .work = work, .pixels = GUI_DIFFVIEW_PAD);
    const int height = EMBED_CALL(diffview_scaled, DiffviewCtx, .work = work, .pixels = GUI_DIFFVIEW_ROW);
    // a text size is far inside an int and stays positive at any scale
    const unsigned int size =
        (unsigned int)EMBED_CALL(diffview_scaled, DiffviewCtx, .work = work, .pixels = (int)GUI_DIFFVIEW_LINE_SIZE);
    int right = args->rect.x + args->rect.width - pad;
    Rect button = {right, args->rect.y + args->rect.height - height, 0, height};
    for (unsigned int at = 2u; at > args->which; at -= 1u)
    {
        const char *const label = args->text;
        const char *const named = (at == 2u) ? args->text + 64 : label;
        const int width =
            (int)EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .face = FACE_HEAD, .size = size,
                            .text = named, .length = cellul.len(&(CatenaFinitaCfg){.src = named, .cap = 64ULL})) +
            (2 * pad);
        button = (Rect){right - width, button.y, width, height};
        right = button.x - pad;
    }
    return button;
}

// the labels of a note's two buttons into `labels`, two texts of 64 bytes, the first's and the second's
static void diffview_note_labels(const DiffviewNote *note, int done, char *labels)
{
    const char *const first = (note->comment == CLI_COMMENTS_NONE)
                                  ? command_line_message("review-comments.comment")
                                  : command_line_message(done ? "review-comments.reopen" : "review-comments.resolve");
    const char *const second =
        command_line_message((note->comment == CLI_COMMENTS_NONE) ? "review-comments.drop" : "review-comments.delete");
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = labels, .src = first, .cap = 64ULL});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = labels + 64, .src = second, .cap = 64ULL});
}

// A dashed line of a pixel from x, y, `width` wide where `across`, else `height` tall, in `color`, cut to the view
EMBED_INLINE void diffview_dashes(const DiffviewCtx *args)
{
    const int dash = EMBED_CALL(diffview_scaled, DiffviewCtx, .work = args->work, .pixels = GUI_DIFFVIEW_DASH);
    const int across = args->on;
    const int whole = across ? args->rect.width : args->rect.height;
    for (int at = 0; (dash > 0) && (at < whole); at += 2 * dash)
    {
        const int piece = (at + dash < whole) ? dash : (whole - at);
        EMBED_CALL(diffview_fill, DiffviewCtx, .work = args->work,
                   .rect = across ? (Rect){args->rect.x + at, args->rect.y, piece, 1}
                                  : (Rect){args->rect.x, args->rect.y + at, 1, piece},
                   .color = args->color);
    }
}

// The box of the note `note` in `rect`: its ground and its edge, dashed where no line holds its comment's text. Then
// its body's lines, quieter for a resolved comment, and the sentence that says no line holds it. Last its buttons, and
// the draft's caret
static void diffview_note_draw(const DiffviewCtx *args, const DiffviewNote *note)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const Rect rect = args->rect;
    const int pad = EMBED_CALL(diffview_scaled, DiffviewCtx, .work = work, .pixels = GUI_DIFFVIEW_PAD);
    const int height = EMBED_CALL(diffview_scaled, DiffviewCtx, .work = work, .pixels = GUI_DIFFVIEW_ROW);
    unsigned long long length = 0ULL;
    int done = 0;
    const char *const body = diffview_note_body(note, &length, &done);
    const Color edge = (note->comment == CLI_COMMENTS_NONE) ? palette->signal : palette->note;
    EMBED_CALL(diffview_fill, DiffviewCtx, .work = work, .rect = rect,
               .color = (edge & 0x00ffffffu) | (GUI_DIFFVIEW_NOTE_TINT << 24u));
    const Rect sides[4] = {{rect.x, rect.y, rect.width, 1},
                           {rect.x, rect.y + rect.height - 1, rect.width, 1},
                           {rect.x, rect.y, 1, rect.height},
                           {rect.x + rect.width - 1, rect.y, 1, rect.height}};
    for (unsigned int side = 0u; side < 4u; side += 1u)
    {
        if (note->gone)
        {
            EMBED_CALL(diffview_dashes, DiffviewCtx, .work = work, .rect = sides[side], .on = side < 2u, .color = edge);
        }
        else
        {
            EMBED_CALL(diffview_fill, DiffviewCtx, .work = work, .rect = sides[side], .color = edge);
        }
    }
    unsigned long long start = 0ULL;
    int y = rect.y;
    float end = (float)(rect.x + pad);
    for (unsigned long long at = 0ULL; at <= length; at += 1ULL)
    {
        if ((at < length) && (body[at] != '\n'))
        {
            continue;
        }
        const Rect line = {rect.x, y, rect.width, height};
        end = EMBED_CALL(diffview_text, DiffviewCtx, .work = work, .face = FACE_HEAD, .size = GUI_DIFFVIEW_LINE_SIZE,
                         .x_f32 = (float)(rect.x + pad), .text = body + start, .length = at - start,
                         .color = done ? palette->text_3 : palette->text, .rect = line, .clip = line);
        start = at + 1ULL;
        y += height;
    }
    if (note->comment == CLI_COMMENTS_NONE)
    {
        // the caret after the draft's text, on its last line
        EMBED_CALL(diffview_fill, DiffviewCtx, .work = work,
                   .rect = (Rect){(int)end + 1, y - height + 3, 2, height - 6}, .color = palette->signal);
    }
    const Rect last = {rect.x, rect.y + rect.height - height, rect.width, height};
    if (note->gone)
    {
        const char *const said = command_line_message("review-comments.gone");
        (void)EMBED_CALL(diffview_text, DiffviewCtx, .work = work, .face = FACE_HEAD, .size = GUI_DIFFVIEW_LINE_SIZE,
                         .x_f32 = (float)(rect.x + pad), .text = said,
                         .length = cellul.len(&(CatenaFinitaCfg){.src = said, .cap = 128ULL}), .color = palette->text_3,
                         .rect = last, .clip = last);
    }
    char labels[128];
    diffview_note_labels(note, done, labels);
    for (unsigned int which = 0u; which < 2u; which += 1u)
    {
        const Rect button =
            EMBED_CALL(diffview_note_button, DiffviewCtx, .work = work, .rect = rect, .which = which, .text = labels);
        const char *const label = labels + ((which == 0u) ? 0 : 64);
        EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = work->raster,
                   .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                      .one = (Rect){button.x, button.y + 2, button.width, button.height - 4},
                                      .other = work->rect),
                   .radius = 4u, .color = palette->line, .corners = 0u, .stroke = 1);
        (void)EMBED_CALL(diffview_text, DiffviewCtx, .work = work, .face = FACE_HEAD, .size = GUI_DIFFVIEW_LINE_SIZE,
                         .x_f32 = (float)(button.x + pad), .text = label,
                         .length = cellul.len(&(CatenaFinitaCfg){.src = label, .cap = 64ULL}),
                         .color = (which == 0u) ? palette->link : palette->text_2, .rect = button, .clip = button);
    }
}

// The walk of the body from the row scrolled to. Each row has its height, and the boxes of its notes go under it in
// the right half. `y` finds what the walk puts there: the row into `row_out`, or the note into `note_out` with its box
// into `box_out`. A `y` of -1 draws each in place. 1 where the walk found `y`, else 0
static int diffview_walk(const DiffviewCtx *args, const DiffviewNotes *notes, int y, unsigned int *row_out,
                         unsigned int *note_out, Rect *box_out)
{
    const WorkCfg *const work = args->work;
    const Rect body = EMBED_CALL(diffview_body, DiffviewCtx, .work = work);
    const int height = EMBED_CALL(diffview_scaled, DiffviewCtx, .work = work, .pixels = GUI_DIFFVIEW_ROW);
    const unsigned int rows = EMBED_CALL(cli_diff_view_at_row_length.rows, CliDiffViewAtRowLengthCfg, .at = 0u);
    const int left_width = body.width / 2;
    int top = body.y;
    for (unsigned int at = work->work_read->scroll; (at < rows) && (top < body.y + body.height); at += 1u)
    {
        CliDiffViewRow row;
        if (!EMBED_CALL(cli_diff_view_at_row_length.row, CliDiffViewAtRowLengthCfg, .at = at, .row = &row))
        {
            break;
        }
        if ((y >= top) && (y < top + height))
        {
            *row_out = at;
            return 1;
        }
        if (y < 0)
        {
            EMBED_CALL(diffview_half_draw, DiffviewCtx, .work = work, .row_read = &row, .right = 0,
                       .rect = (Rect){body.x, top, left_width, height});
            EMBED_CALL(diffview_half_draw, DiffviewCtx, .work = work, .row_read = &row, .right = 1,
                       .rect = (Rect){body.x + left_width, top, body.width - left_width, height});
        }
        top += height;
        for (unsigned int each = 0u; row.has_right && (each < notes->count); each += 1u)
        {
            if (notes->note[each].line != row.right_line)
            {
                continue;
            }
            // a note's rows are few, far inside an int
            const Rect box = {body.x + left_width, top, body.width - left_width,
                              (int)diffview_note_rows(&notes->note[each]) * height};
            if ((y >= box.y) && (y < box.y + box.height))
            {
                *note_out = each;
                *box_out = box;
                return 1;
            }
            if (y < 0)
            {
                diffview_note_draw(&(DiffviewCtx){.work = work, .rect = box}, &notes->note[each]);
            }
            top += box.height;
        }
    }
    return 0;
}

// The body drawn: the CLI's sentence in place of rows where it answers one. Else the rows from the one scrolled to, as
// many as the body shows, each in two halves. The boxes of their review comments go under them
EMBED_INLINE void diffview_body_draw(const DiffviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Rect body = EMBED_CALL(diffview_body, DiffviewCtx, .work = work);
    const int pad = EMBED_CALL(diffview_scaled, DiffviewCtx, .work = work, .pixels = GUI_DIFFVIEW_PAD);
    const int height = EMBED_CALL(diffview_scaled, DiffviewCtx, .work = work, .pixels = GUI_DIFFVIEW_ROW);
    unsigned long long length = 0ULL;
    char copied[CLI_DIFF_VIEW_TEXT_MAX];
    const char *const empty = EMBED_CALL(cli_diff_view_at_row_length.empty, CliDiffViewAtRowLengthCfg,
                                         .length_out = &length, .text_out = copied);
    if (length != 0ULL)
    {
        const Rect band = {body.x, body.y + pad, body.width, height};
        (void)EMBED_CALL(diffview_text, DiffviewCtx, .work = work, .face = FACE_HEAD, .size = GUI_DIFFVIEW_SUMMARY_SIZE,
                         .x_f32 = (float)(body.x + pad), .text = empty, .length = length,
                         .color = work->palette->text_2, .rect = band, .clip = band);
        return;
    }
    const int left_width = body.width / 2;
    unsigned int row = 0u;
    unsigned int note = 0u;
    Rect box = {0, 0, 0, 0};
    (void)diffview_walk(args, diffview_notes(), -1, &row, &note, &box);
    EMBED_CALL(diffview_fill, DiffviewCtx, .work = work, .rect = (Rect){body.x + left_width, body.y, 1, body.height},
               .color = work->palette->line);
}

static void diffview_draw(const WorkCfg *args)
{
    EMBED_CALL(diffview_bar_draw, DiffviewCtx, .work = args);
    EMBED_CALL(diffview_body_draw, DiffviewCtx, .work = args);
}

static int diffview_hit(const WorkCfg *args)
{
    static const unsigned int s_controls[5] = {GUI_DIFFVIEW_NEXT, GUI_DIFFVIEW_PREVIOUS, GUI_DIFFVIEW_CLOSE,
                                               GUI_DIFFVIEW_SPACE, GUI_DIFFVIEW_STRUCTURE};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                       .rect = EMBED_CALL(diffview_control, DiffviewCtx, .work = args, .which = s_controls[at]),
                       .x = args->x, .y = args->y))
        {
            *args->index_out = s_controls[at];
            return 1;
        }
    }
    const Rect body = EMBED_CALL(diffview_body, DiffviewCtx, .work = args);
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = body, .x = args->x, .y = args->y))
    {
        return 0;
    }
    const DiffviewNotes *const notes = diffview_notes();
    unsigned int row = 0u;
    unsigned int note = CLI_COMMENTS_NONE;
    Rect box = {0, 0, 0, 0};
    int found = diffview_walk(&(DiffviewCtx){.work = args}, notes, args->y, &row, &note, &box);
    if (found && (note != CLI_COMMENTS_NONE))
    {
        // a note's button: the draft's Comment and Cancel, or a comment's two
        const DiffviewNote held = notes->note[note];
        unsigned long long length = 0ULL;
        int done = 0;
        (void)diffview_note_body(&held, &length, &done);
        char labels[128];
        diffview_note_labels(&held, done, labels);
        found = 0;
        for (unsigned int which = 0u; which < 2u; which += 1u)
        {
            if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                           .rect = EMBED_CALL(diffview_note_button, DiffviewCtx, .work = args, .rect = box,
                                              .which = which, .text = labels),
                           .x = args->x, .y = args->y))
            {
                *args->index_out = (held.comment == CLI_COMMENTS_NONE)
                                       ? ((which == 0u) ? GUI_DIFFVIEW_KEEP : GUI_DIFFVIEW_DROP)
                                       : (GUI_DIFFVIEW_NOTES + (held.comment * 2u) + which);
                found = 1;
            }
        }
    }
    else if (found)
    {
        // a press on the right line's number begins a comment, where the view shows a file's changes
        const int left_width = body.width / 2;
        const int number = EMBED_CALL(diffview_scaled, DiffviewCtx, .work = args, .pixels = GUI_DIFFVIEW_NUMBER);
        char path[CLI_DIFF_VIEW_TEXT_MAX];
        const int on_number = (args->x >= body.x + left_width) && (args->x < body.x + left_width + number) &&
                              (diffview_path(path) != 0ULL);
        *args->index_out = on_number ? (GUI_DIFFVIEW_NUMBERS + row) : (GUI_DIFFVIEW_ROWS + row);
    }
    return found;
}

// the scroll moved by `rows` rows, no further than the last row fills the body. Where `on`, the code also steps to the
// last change whose first row is in view or above it. Thus the where sentence follows the rows in view
EMBED_INLINE void diffview_scrolled(const DiffviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const unsigned int rows = EMBED_CALL(cli_diff_view_at_row_length.rows, CliDiffViewAtRowLengthCfg, .at = 0u);
    const unsigned int displayed = EMBED_CALL(diffview_displayed, DiffviewCtx, .work = work);
    const unsigned int max = (rows > displayed) ? rows - displayed : 0u;
    // the scroll and the rows are far fewer than an int counts
    const long long required = (long long)work->work->scroll + (long long)args->rows;
    // the clamped scroll lies between 0 and `max`, inside an unsigned int
    const unsigned int below_max = (required > (long long)max) ? max : (unsigned int)required;
    work->work->scroll = (required < 0LL) ? 0u : below_max;
    if (args->on)
    {
        (void)EMBED_CALL(cli_diff_view_at_row_length.step, CliDiffViewAtRowLengthCfg, .direction = 0,
                         .at = work->work->scroll + ((displayed != 0u) ? (displayed - 1u) : 0u));
    }
}

// the scroll set to show the row `row` in the body's middle, no further than the last row fills the body
EMBED_INLINE void diffview_centered(const DiffviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const unsigned int displayed = EMBED_CALL(diffview_displayed, DiffviewCtx, .work = work);
    work->work->scroll = 0u;
    const unsigned int top = (args->row > (displayed / 2u)) ? args->row - (displayed / 2u) : 0u;
    // the top row is far fewer than an int counts
    EMBED_CALL(diffview_scrolled, DiffviewCtx, .work = work, .rows = (int)top, .on = 0);
}

// the scroll at the row that a command laid again, where one did
EMBED_INLINE void diffview_laid(const DiffviewCtx *args)
{
    unsigned int row = 0u;
    if (cli_compare_commands_row_taken(&row))
    {
        args->work->work->scroll = 0u;
        // the row is far fewer than an int counts
        EMBED_CALL(diffview_scrolled, DiffviewCtx, .work = args->work, .rows = (int)row, .on = 0);
    }
}

// the change stepped to in `direction`, with the scroll after it
EMBED_INLINE void diffview_stepped(const DiffviewCtx *args)
{
    const unsigned int row = EMBED_CALL(cli_diff_view_at_row_length.step, CliDiffViewAtRowLengthCfg,
                                        .direction = args->direction, .at = args->work->work->scroll);
    EMBED_CALL(diffview_centered, DiffviewCtx, .work = args->work, .row = row);
}

// the draft kept as a comment, and why on the status bar where the CLI refuses it
EMBED_INLINE void diffview_draft_kept(const DiffviewCtx *args)
{
    (void)args;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(cli_comments.draft_keep, CliCommentsCfg, .err_msg = &err_msg) &&
        (mmgr_line_finish(&err_msg) != 0ULL))
    {
        notice_post(&(NoticesCfg){.text = why, .failed = 1});
    }
}

// A press `which` past the rows: a comment's button resolves it, opens it again or deletes it. A right line's number
// begins a draft on that line, with the line's text
EMBED_INLINE void diffview_note_pressed(const DiffviewCtx *args)
{
    if (args->which >= GUI_DIFFVIEW_NOTES)
    {
        CliComment comment;
        const unsigned int at = (args->which - GUI_DIFFVIEW_NOTES) / 2u;
        if (!EMBED_CALL(cli_comments.at, CliCommentsCfg, .at = at, .comment_out = &comment))
        {
            return;
        }
        const int resolves = ((args->which - GUI_DIFFVIEW_NOTES) % 2u) == 0u;
        const char *const words[2] = {comment.id, comment.done ? "open" : "done"};
        (void)args->work->command_run(args->work->context, resolves ? "comment-resolve" : "comment-delete", words,
                                      resolves ? 2u : 1u);
        return;
    }
    CliDiffViewRow row;
    char path[CLI_DIFF_VIEW_TEXT_MAX];
    if ((args->which < GUI_DIFFVIEW_NUMBERS) || (diffview_path(path) == 0ULL) ||
        !EMBED_CALL(cli_diff_view_at_row_length.row, CliDiffViewAtRowLengthCfg,
                    .at = args->which - GUI_DIFFVIEW_NUMBERS, .row = &row) ||
        !row.has_right)
    {
        return;
    }
    char text[CLI_COMMENTS_LINE];
    VerbaLinea utf8 = {text, EMBED_SIZEOF(text), 0ULL};
    diffview_line_utf8(&row, 1, CLI_DIFF_VIEW_ROW_UNITS, &utf8);
    EMBED_CALL(cli_comments.draft_begin, CliCommentsCfg, .path = path, .line = row.right_line, .text = text,
               .length = utf8.at);
}

static unsigned int diffview_press(const WorkCfg *args)
{
    switch (args->index)
    {
    case GUI_DIFFVIEW_NEXT:
        EMBED_CALL(diffview_stepped, DiffviewCtx, .work = args, .direction = 1);
        return WORK_TAKEN;
    case GUI_DIFFVIEW_PREVIOUS:
        EMBED_CALL(diffview_stepped, DiffviewCtx, .work = args, .direction = -1);
        return WORK_TAKEN;
    case GUI_DIFFVIEW_CLOSE:
        return WORK_CLOSES;
    case GUI_DIFFVIEW_SPACE:
        cli_compare_commands_row(args->work->scroll);
        (void)args->command_run(args->context, "diff-space", EMBED_NULL, 0u);
        EMBED_CALL(diffview_laid, DiffviewCtx, .work = args);
        return WORK_TAKEN;
    case GUI_DIFFVIEW_STRUCTURE:
        // the CLI has no compare by structure for a text yet, and the box takes the press
        return WORK_TAKEN;
    case GUI_DIFFVIEW_KEEP:
        EMBED_CALL(diffview_draft_kept, DiffviewCtx, .work = args);
        return WORK_TAKEN;
    case GUI_DIFFVIEW_DROP:
        EMBED_CALL(cli_comments.draft_drop, CliCommentsCfg, .at = 0u);
        return WORK_TAKEN;
    default:
        EMBED_CALL(diffview_note_pressed, DiffviewCtx, .work = args, .which = args->index);
        return WORK_TAKEN;
    }
}

// a turn of rows scrolls them, and the where sentence follows. A turn of none brings the first change into sight
static unsigned int diffview_wheel(const WorkCfg *args)
{
    if (args->rows == 0)
    {
        const unsigned int row =
            EMBED_CALL(cli_diff_view_at_row_length.step, CliDiffViewAtRowLengthCfg, .direction = 0, .at = 0u);
        EMBED_CALL(diffview_centered, DiffviewCtx, .work = args, .row = row);
        return WORK_TAKEN;
    }
    EMBED_CALL(diffview_scrolled, DiffviewCtx, .work = args, .rows = args->rows, .on = 1);
    return WORK_TAKEN;
}

// F7 steps to the next change, and Shift+F7 to the one before. The arrows, the pages, Home and End scroll. The view
// takes the keys that edit a text and does nothing, with the editor under the view kept where it is. Any other key
// passes on
static unsigned int diffview_key(const WorkCfg *args)
{
    static const char *const s_scrolls[6] = {"Up", "Down", "PageUp", "PageDown", "Home", "End"};
    static const char *const s_edits[5] = {"Backspace", "Delete", "Enter", "Tab", "Shift+Tab"};
    // While the reader writes a comment, Escape drops it and Ctrl+Enter keeps it, and Enter and Backspace write it
    CliComment draft;
    unsigned long long draft_length = 0ULL;
    if (EMBED_CALL(cli_comments.draft, CliCommentsCfg, .comment_out = &draft, .length_out = &draft_length))
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 16ULL}))
        {
            EMBED_CALL(cli_comments.draft_drop, CliCommentsCfg, .at = 0u);
            return WORK_TAKEN;
        }
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+Enter", .cap = 16ULL}))
        {
            EMBED_CALL(diffview_draft_kept, DiffviewCtx, .work = args);
            return WORK_TAKEN;
        }
        if (EMBED_CALL(cli_comments.draft_key, CliCommentsCfg, .name = args->name))
        {
            return WORK_TAKEN;
        }
    }
    const int displayed = (int)EMBED_CALL(diffview_displayed, DiffviewCtx, .work = args);
    // the rows are far fewer than an int counts
    const int turns[6] = {-1, 1, -displayed, displayed, -0x3fffffff, 0x3fffffff};
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "diff-space", .cap = 16ULL}))
    {
        EMBED_CALL(diffview_laid, DiffviewCtx, .work = args);
        return WORK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "next-change", .cap = 16ULL}) ||
        cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "previous-change", .cap = 16ULL}))
    {
        EMBED_CALL(diffview_stepped, DiffviewCtx, .work = args, .direction = (args->name[0] == 'n') ? 1 : -1);
        return WORK_TAKEN;
    }
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_scrolls[at], .cap = 16ULL}))
        {
            EMBED_CALL(diffview_scrolled, DiffviewCtx, .work = args, .rows = turns[at], .on = 1);
            return WORK_TAKEN;
        }
    }
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_edits[at], .cap = 16ULL}))
        {
            return WORK_TAKEN;
        }
    }
    return WORK_PASSED;
}

// Typed text goes to the draft while the reader writes a comment. Else the view takes it and does nothing, and the
// editor under the view stays as it is
static unsigned int diffview_text_typed(const WorkCfg *args)
{
    EMBED_CALL(cli_comments.draft_type, CliCommentsCfg, .text = args->text, .length = args->length);
    return WORK_TAKEN;
}

// the view closed, with the draft dropped
static void diffview_close(const WorkCfg *args)
{
    (void)args;
    EMBED_CALL(cli_comments.draft_drop, CliCommentsCfg, .at = 0u);
    EMBED_CALL(cli_diff_view_source_err_msg.close, CliDiffViewSourceErrMsgCfg, .root = EMBED_NULL);
}

static const WorkTable s_work_table = {
    .name = "diff",
    .draw = diffview_draw,
    .hit = diffview_hit,
    .press = diffview_press,
    .wheel = diffview_wheel,
    .key = diffview_key,
    .text = diffview_text_typed,
    .close = diffview_close,
};

const WorkTable *gui_diffview_work_table(void)
{
    return &s_work_table;
}
