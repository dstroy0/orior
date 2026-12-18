// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// problems.c: the problems pane's rows as the servers' reports are, and the editor's underlines of the displayed file's
// spans
#include "problems.h"

#include "../../../includes/command_line/command_line_base.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/messages/messages.h"
#include "../../../includes/text/text.h"

typedef struct
{
    const Palette *palette;
    unsigned int severity;
} ProblemsCtx;

// the color of a severity's mark
EMBED_INLINE Color problems_color(const ProblemsCtx *args)
{
    if (args->severity == GUI_PROBLEMS_ERROR)
    {
        return args->palette->error;
    }
    return (args->severity == GUI_PROBLEMS_WARNING) ? args->palette->warning : args->palette->hover;
}

static unsigned int problems_rows(const GuiPaneCfg *args)
{
    (void)args;
    return servers_problems_counts().rows;
}

// the height of the row `row`: a file's or a diagnostic's
static int problems_row_height(const GuiPaneCfg *args)
{
    ProblemRow row;
    const int file = servers_problems_row(&(ServersProblemsCfg){.at = args->row, .row = &row}) && row.is_file;
    return file ? GUI_PROBLEMS_FILE_ROW : GUI_PROBLEMS_ROW;
}

static int problems_head(const GuiPaneCfg *args)
{
    (void)args;
    return GUI_PROBLEMS_HEAD;
}

// the pane's head drawn: the check's progress and Stop while it runs, else the problems and files counted and the
// check offered
static void problems_head_draw(const GuiPaneCfg *args)
{
    const ProblemsCounts counted = servers_problems_counts();
    const ProblemsCounts *const problems = &counted;
    Raster *raster = args->raster;
    Glyphs *glyphs = args->glyphs;
    const int scale = args->frame->scale;
    const Rect head = args->rect;
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = (int)GUI_PROBLEMS_HEAD_SIZE, .scale = scale);
    const int baseline = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = glyphs,
                                    .face = FACE_HEAD, .size = size, .top = head.y, .pixel_height = head.height);
    const int pad =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_PROBLEMS_PAD_LEFT, .scale = scale);
    char text[160];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    const int running = (problems->total != 0ULL) && (problems->done < problems->total);
    if (running)
    {
        command_line_message_put(&(MessageCfg){.id = "problems.checking-project-files",
                                         .out = &line,
                                         .number_names = (const char *const[]){"done", "total"},
                                         .numbers = (const unsigned long long[]){(unsigned long long)(problems->done),
                                                                                 (unsigned long long)(problems->total)},
                                         .number_count = 2u});
    }
    else if (problems->items > 0u)
    {
        // each count with its own singular and plural, then the two in one sentence
        char found[NAME_MAX_LEN];
        char files[NAME_MAX_LEN];
        VerbaLinea found_line = {found, sizeof(found), 0ULL};
        VerbaLinea files_line = {files, sizeof(files), 0ULL};
        command_line_message_put(&(MessageCfg){.id = (problems->items == 1u) ? "problems.problem" : "problems.problems",
                                         .out = &found_line,
                                         .number_names = (const char *const[]){"count"},
                                         .numbers = (const unsigned long long[]){problems->items},
                                         .number_count = 1u});
        command_line_message_put(&(MessageCfg){.id = (problems->files == 1u) ? "problems.file" : "problems.files",
                                         .out = &files_line,
                                         .number_names = (const char *const[]){"count"},
                                         .numbers = (const unsigned long long[]){problems->files},
                                         .number_count = 1u});
        (void)mmgr_line_finish(&found_line);
        (void)mmgr_line_finish(&files_line);
        command_line_message_put(&(MessageCfg){.id = "problems.in-files",
                                         .out = &line,
                                         .names = (const char *const[]){"found", "files"},
                                         .values = (const char *const[]){found, files},
                                         .count = 2u});
    }
    else
    {
        mmgr_line_put(&line, command_line_message("problems.no-problems-project"));
    }
    (void)mmgr_line_finish(&line);
    (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = raster, .glyphs = glyphs,
                     .face = FACE_HEAD, .size = size, .x_f32 = (float)(head.x + pad), .y = baseline, .text = text,
                     .length = line.at, .color = FRAME_FADED(args->palette->text_2, args->frame->side_share),
                     .clip = args->clip);
    const char *const action = command_line_message(running ? "problems.stop" : "problems.check-project");
    const unsigned long long action_length = cellul.len(&(CatenaFinitaCfg){.src = action, .cap = POOL_BYTES});
    const float action_width = EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .glyphs = glyphs,
                                          .face = FACE_HEAD, .size = size, .text = action, .length = action_length);
    (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = raster, .glyphs = glyphs,
                     .face = FACE_HEAD, .size = size, .x_f32 = (float)(head.x + head.width - pad) - action_width,
                     .y = baseline, .text = action, .length = action_length,
                     .color = FRAME_FADED(args->palette->link, args->frame->side_share), .clip = args->clip);
}

// the whole head offers the check
static unsigned int problems_head_hit(const GuiPaneCfg *args)
{
    (void)args;
    return GUI_PROBLEMS_CHECK;
}

// the head pressed: Check the project runs through the window, which runs every command
static void problems_action(const GuiPaneCfg *args)
{
    if (args->command_run != NULL)
    {
        (void)args->command_run(args->context, "check-project", NULL, 0u);
    }
}

// a file's row: the arrow, the name, the folder after it in a quieter color, and the count at the right. A diagnostic's
// row: the guide, the mark in its severity's color, and the message with its place at the right
static void problems_row_draw(const GuiPaneCfg *args)
{
    Raster *raster = args->raster;
    Glyphs *glyphs = args->glyphs;
    const WindowFrame *const frame = args->frame;
    const Rect rect = args->rect;
    const Rect on = args->clip;
    const int scale = frame->scale;
    ProblemRow read;
    if (!servers_problems_row(&(ServersProblemsCfg){.at = args->row, .row = &read}))
    {
        return;
    }
    const unsigned int name_size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                            .pixels = (int)GUI_PROBLEMS_NAME_SIZE, .scale = scale);
    const unsigned int where_size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                             .pixels = (int)GUI_PROBLEMS_WHERE_SIZE, .scale = scale);
    const unsigned int message_size = (unsigned int)EMBED_CALL(
        window_frame_pixels.scale, FramePixelsCfg, .pixels = (int)GUI_PROBLEMS_MESSAGE_SIZE, .scale = scale);
    const int pad =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_PROBLEMS_PAD_LEFT, .scale = scale);
    const int gap = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_PROBLEMS_GAP, .scale = scale);
    const int guide =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_PROBLEMS_GUIDE, .scale = scale);
    const int mark = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_PROBLEMS_MARK, .scale = scale);
    const int arrow = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_PANE_ARROW, .scale = scale);
    const ProblemRow *const file = &read;
    if (file->is_file)
    {
        EMBED_CALL(gui_pane.arrow_draw, GuiPaneCfg, .raster = raster, .x = rect.x + pad,
                   .y = rect.y + ((rect.height - arrow) / 2), .side = arrow, .open = !file->closed,
                   .color = FRAME_FADED(args->palette->text, frame->side_share), .clip = on);
        const int baseline =
            EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = glyphs, .face = FACE_HEAD,
                       .size = name_size, .top = rect.y, .pixel_height = rect.height);
        const int badge_x =
            EMBED_CALL(gui_pane_part.count_draw, GuiPanePartCfg, .pane = args, .x = GUI_PROBLEMS_PAD_LEFT, .clip = rect,
                       .count = file->count, .color = args->palette->line);
        const Rect text_clip =
            EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                       .one = (Rect){rect.x, rect.y, badge_x - gap - rect.x, rect.height}, .other = on);
        float x = (float)(rect.x + pad + arrow + gap);
        x = EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = raster, .glyphs = glyphs,
                       .face = FACE_HEAD, .size = name_size, .x_f32 = x, .y = baseline, .text = file->name,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = file->name, .cap = PATH_MAX_LEN}),
                       .color = FRAME_FADED(args->palette->text, frame->side_share), .clip = text_clip);
        // the folder is the front of the file's path, before its name
        if (file->folder_length != 0ULL)
        {
            (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = raster, .glyphs = glyphs,
                             .face = FACE_HEAD, .size = where_size, .x_f32 = x + (float)gap, .y = baseline,
                             .text = file->path, .length = file->folder_length,
                             .color = FRAME_FADED(args->palette->text_3, frame->side_share), .clip = text_clip);
        }
        return;
    }
    const ProblemRow *const inner_one = file;
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster,
               .rect = EMBED_CALL(
                   raster_one.rect_intersect, RasterOneCfg,
                   .one = (Rect){rect.x + pad + (arrow / 2), rect.y,
                                    EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = 1, .scale = scale),
                                    rect.height},
                   .other = on),
               .color = FRAME_FADED(args->palette->line, frame->side_share));
    const int mark_x = rect.x + pad + guide;
    EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = raster,
               .rect =
                   EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                              .one = (Rect){mark_x, rect.y + ((rect.height - mark) / 2), mark, mark}, .other = on),
               .radius = (unsigned int)(mark / 2),
               .color = FRAME_FADED(
                   EMBED_CALL(problems_color, ProblemsCtx, .palette = args->palette, .severity = inner_one->severity),
                   frame->side_share));
    char where_text[48];
    VerbaLinea where = {where_text, sizeof(where_text), 0ULL};
    mmgr_line_decimal(&where, inner_one->line + 1ULL, 1u);
    mmgr_line_ch(&where, ':');
    mmgr_line_decimal(&where, inner_one->col + 1ULL, 1u);
    const float where_width =
        EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .glyphs = glyphs, .face = FACE_CODE,
                   .size = where_size, .text = where_text, .length = where.at);
    const int baseline =
        EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = glyphs, .face = FACE_HEAD,
                   .size = message_size, .top = rect.y, .pixel_height = rect.height);
    const float where_x = (float)(rect.x + rect.width - pad) - where_width;
    (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = raster, .glyphs = glyphs,
                     .face = FACE_CODE, .size = where_size, .x_f32 = where_x, .y = baseline, .text = where_text,
                     .length = where.at, .color = FRAME_FADED(args->palette->text_3, frame->side_share),
                     .clip = on);
    const Rect text_clip =
        EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                   .one = (Rect){rect.x, rect.y, (int)where_x - gap - rect.x, rect.height}, .other = on);
    (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = raster, .glyphs = glyphs,
                     .face = FACE_HEAD, .size = message_size, .x_f32 = (float)(mark_x + mark + gap), .y = baseline,
                     .text = inner_one->message, .length = inner_one->message_length,
                     .color = FRAME_FADED(args->palette->text, frame->side_share), .clip = text_clip);
}

// a file's row pressed closes or opens its diagnostics; a diagnostic's opens the file at its place
static int problems_press(const GuiPaneCfg *args)
{
    ProblemRow row;
    if (!servers_problems_press(&(ServersProblemsCfg){.at = args->row, .row = &row}))
    {
        return 0;
    }
    *args->open_out = (GuiPaneOpen){row.path, {row.line, row.col}, 1};
    return 1;
}

// Return the text of the row `row` and put its byte count into `length_out`. Return NULL if there is no such row.
static const char *problems_row_text(const GuiPaneCfg *args)
{
    static ProblemRow s_named;
    if (!servers_problems_row(&(ServersProblemsCfg){.at = args->row, .row = &s_named}))
    {
        *args->length_out = 0ULL;
        return NULL;
    }
    *args->length_out = cellul.len(&(CatenaFinitaCfg){.src = s_named.name, .cap = PATH_MAX_LEN});
    return s_named.name;
}

const GuiPaneTable gui_problems_table = {
    .remote_dot = 1,
    .row_text = problems_row_text,
    .tool = "problems",
    .rows = problems_rows,
    .row_height = problems_row_height,
    .head = problems_head,
    .head_draw = problems_head_draw,
    .head_hit = problems_head_hit,
    .action = problems_action,
    .row_draw = problems_row_draw,
    .press = problems_press,
};

void gui_problems_underlined(const GuiProblemsPathRasterCfg *args)
{
    const GuiEditor *editor = args->editor;
    Rect place = args->place;
    float cell = args->cell;
    int scale = args->scale;
    // the spans of the file the editor shows, its path the displayed view's; a view's place is far inside an int
    const int displayed = editor_view_displayed();
    char displayed_path[PATH_MAX_LEN];
    const char *const path = ((displayed >= 0) && view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed,
                                                                                   .path_out = displayed_path}))
                                 ? displayed_path
                                 : NULL;
    const int thick = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = 1, .scale = scale);
    const int up = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = 2, .scale = scale);
    ProblemSpan span;
    for (unsigned int at = 0u;
         servers_problems_span(&(ServersProblemsCfg){.path = path, .at = at, .span = &span}); at += 1u)
    {
        const ProblemSpan *const one = &span;
        const Color color =
            EMBED_CALL(problems_color, ProblemsCtx, .palette = args->palette, .severity = one->severity);
        for (unsigned long long line = one->from_line; line <= one->to_line; line += 1ULL)
        {
            const unsigned long long from = (line == one->from_line) ? one->from_col : 0ULL;
            const unsigned long long to = (line == one->to_line) ? one->to_col : ~0ULL;
            Rect start;
            Rect end;
            // Keep the span's ends at the text's edges if the view has slid past them.
            if (!EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg, .editor_read = editor,
                            .place = place, .cell = cell, .scale = scale, .line = line, .col = from, .rect = &start,
                            .clamped = 1) ||
                !EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg, .editor_read = editor,
                            .place = place, .cell = cell, .scale = scale, .line = line, .col = to, .rect = &end,
                            .clamped = 1))
            {
                continue;
            }
            // a span that the view slid wholly past has both ends at one edge, and the part draws nothing of it
            const int text_left = place.x + EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg,
                                                       .editor_read = editor, .cell = cell, .scale = scale);
            if ((start.x == end.x) && ((start.x == text_left) || (start.x == place.x + place.width)) && (from != to))
            {
                continue;
            }
            // a span of no width underlines its one cell
            const int right = (end.x > start.x) ? end.x : start.x + start.width;
            const Rect under = {start.x, start.y + start.height - up, right - start.x, thick};
            EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
                       .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = under, .other = place),
                       .color = color);
        }
    }
}
