// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// reference_peek.c: the reference peek, laid out under its line as the editor draws it. Its head has the title, the
// count and the close control. The preview and the list share the rows under the head. The box and the parts are for
// the press that follows.
//
// The peek keeps the key and the line that it opened on, the chosen result, and the lines around that result. The
// list reads the references table each time that it draws (reference_peek.h)
#include "reference_peek.h"

#include "../../../includes/window/frame.h"
#include "../../../includes/window/panel.h"
#include "../../../includes/command_line/cli_internal.h"
#include "../../../includes/messages/messages.h"

// The peek as last positioned: its box, empty for none, the close control, the preview, and each row of the list. Then
// how many rows of the list it drew
typedef struct
{
    GuiRect box;
    GuiRect close;
    GuiRect preview;
    GuiRect list[GUI_REFERENCE_PEEK_ROWS];
    unsigned int listed;
} ReferencePeekPlaces;

static ReferencePeekPlaces s_places;

// The peek. It holds whether it is open, what it holds, and the key and line that it opened on. Then the tree whose
// files the preview reads, and the function that the callers call, empty for a title of the chosen file. Then the
// chosen row of the table and the first row of the list. Last, the chosen result's file and place, its name's span in
// its line, and the lines around it
typedef struct
{
    int open;
    unsigned int from;
    char key[CLI_NAME_MAX_LEN];
    unsigned long long line;
    char root[CLI_PATH_MAX_LEN];
    char name[CLI_NAME_MAX_LEN];
    unsigned int chosen;
    unsigned int top;
    char path[CLI_PATH_MAX_LEN];
    CliPosition position;
    unsigned long long match_at;
    unsigned long long match_length;
    CliReferencesPreview preview;
} ReferencePeekShown;

static ReferencePeekShown s_peek;

typedef struct
{
    const GuiReferencePeekCfg *peek;
    int pixels;
    GuiRect rect;
    unsigned int at;
    int by;
    const char *text;
    unsigned long long length;
    VerbaLinea *out;
    float x_f32;
    int y;
    unsigned int face;
    unsigned int size;
    GuiColor color;
    GuiRect clip;
} ReferencePeekCtx;

// `pixels` of the page at the peek's scale
EMBED_INLINE int peek_scaled(const ReferencePeekCtx *args)
{
    return EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = args->pixels, .scale = args->peek->scale);
}

// `length` bytes of `text` drawn from `x_f32` on the baseline `y`, in `face` at `size` and `color` inside `clip`. The x
// where the text ends
EMBED_INLINE float peek_text(const ReferencePeekCtx *args)
{
    const GuiReferencePeekCfg *const peek = args->peek;
    return EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = peek->raster,
                      .glyphs = peek->glyphs, .face = args->face, .size = args->size, .x_f32 = args->x_f32,
                      .y = args->y, .text = args->text, .length = args->length, .color = args->color,
                      .clip = args->clip);
}

// the copy of `text` into `out`, cut to its room with a zero after it
EMBED_INLINE void peek_copied(char *out, unsigned long long capacity, const char *text)
{
    VerbaLinea copied = {out, capacity, 0ULL};
    mmgr_line_put(&copied, (text != NULL) ? text : "");
    (void)mmgr_line_finish(&copied);
}

// The row `at` of the references table read into `row`: 1 where it is a result's row, else 0
EMBED_INLINE int peek_result_row(unsigned int at, CliReferenceRow *row)
{
    return cli_references_row(&(CliReferencesAtRowCfg){.at = at, .row = row}) &&
           (row->type == CLI_REFERENCES_ROW_PLACE);
}

// The chosen result put on the peek from `row`: its file, place and name, and the lines around it read again
EMBED_INLINE void peek_chosen(const CliReferenceRow *row)
{
    peek_copied(s_peek.path, sizeof(s_peek.path), row->path);
    s_peek.position = (CliPosition){row->line, row->col};
    s_peek.match_at = row->match_at;
    s_peek.match_length = row->match_length;
    // a line of a file is far inside what an unsigned int counts
    if (!cli_references_preview(&(CliReferencesPlaceCfg){.root = (s_peek.root[0] != '\0') ? s_peek.root : NULL,
                                                         .path = s_peek.path,
                                                         .line = (unsigned int)row->line,
                                                         .preview_out = &s_peek.preview}))
    {
        s_peek.preview.count = 0u;
    }
}

// The first row of the list moved so that the chosen row shows
EMBED_INLINE void peek_top_follows(void)
{
    if (s_peek.chosen < s_peek.top)
    {
        s_peek.top = s_peek.chosen;
    }
    else if (s_peek.chosen >= s_peek.top + GUI_REFERENCE_PEEK_ROWS)
    {
        s_peek.top = s_peek.chosen - GUI_REFERENCE_PEEK_ROWS + 1u;
    }
}

// The result `by` results on from the chosen one, the ends kept. 1 where the chosen result moved, else 0
EMBED_INLINE int peek_step(const ReferencePeekCtx *args)
{
    if (s_peek.from != GUI_REFERENCE_PEEK_TABLE)
    {
        return 0;
    }
    const unsigned int rows = cli_references_rows();
    CliReferenceRow row;
    unsigned int at = s_peek.chosen;
    while (((args->by > 0) && (at + 1u < rows)) || ((args->by < 0) && (at > 0u)))
    {
        at = (args->by > 0) ? at + 1u : at - 1u;
        if (peek_result_row(at, &row))
        {
            s_peek.chosen = at;
            peek_chosen(&row);
            peek_top_follows();
            return 1;
        }
    }
    return 0;
}

// The chosen result put on `open_out`, and the peek closed
EMBED_INLINE int peek_opened(const GuiReferencePeekCfg *args)
{
    *args->open_out = (GuiPaneOpen){s_peek.path, s_peek.position, 1, 0};
    s_peek.open = 0;
    return GUI_REFERENCE_PEEK_OPEN;
}

int gui_reference_peek_open(const GuiReferencePeekCfg *args)
{
    s_peek.from = args->from;
    s_peek.chosen = 0u;
    s_peek.top = 0u;
    peek_copied(s_peek.key, sizeof(s_peek.key), args->key);
    peek_copied(s_peek.root, sizeof(s_peek.root), args->root);
    peek_copied(s_peek.name, sizeof(s_peek.name), args->name);
    s_peek.line = args->line;
    s_peek.open = 0;
    CliReferenceRow row;
    if (args->from == GUI_REFERENCE_PEEK_ONE)
    {
        row = (CliReferenceRow){.type = CLI_REFERENCES_ROW_PLACE,
                                .path = args->path,
                                .line = args->position.line,
                                .col = args->position.col};
        peek_chosen(&row);
        s_peek.open = 1;
        return 1;
    }
    // the result on the line of the file `path` is the chosen one, else the first result
    const unsigned int rows = cli_references_rows();
    unsigned int first = rows;
    for (unsigned int at = 0u; at < rows; at += 1u)
    {
        if (!peek_result_row(at, &row))
        {
            continue;
        }
        first = (first == rows) ? at : first;
        if ((args->path != NULL) && (row.line == args->line) &&
            cellul.eq(&(CatenaFinitaCfg){.src = row.path, .other = args->path, .cap = CLI_PATH_MAX_LEN}))
        {
            first = at;
            break;
        }
    }
    if ((first == rows) || !peek_result_row(first, &row))
    {
        return 0;
    }
    s_peek.chosen = first;
    peek_chosen(&row);
    peek_top_follows();
    s_peek.open = 1;
    return 1;
}

void gui_reference_peek_close(const GuiReferencePeekCfg *args)
{
    (void)args;
    s_peek.open = 0;
}

int gui_reference_peek_shown(const GuiReferencePeekCfg *args)
{
    (void)args;
    return s_peek.open;
}

// The title put on `out`: the callers' function, else the chosen file's name. Then the folder of the file into
// `folder_out` with its bytes into `folder_length_out`, none for the callers
EMBED_INLINE void peek_title(VerbaLinea *out, const char **folder_out, unsigned long long *folder_length_out)
{
    *folder_out = "";
    *folder_length_out = 0ULL;
    if (s_peek.name[0] != '\0')
    {
        static const char *const s_names[1] = {"name"};
        const char *const values[1] = {s_peek.name};
        cli_message_put(&(CliMessageCfg){
            .id = "reference-peek.callers-of", .out = out, .names = s_names, .values = values, .count = 1u});
        return;
    }
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = s_peek.path, .cap = CLI_PATH_MAX_LEN});
    const char *const slash = cellul.chr_last(&(CatenaFinitaCfg){.src = s_peek.path, .cap = length, .byte = '/'});
    // a slash that chr_last finds lies inside the path
    const unsigned long long name_at = (slash != NULL) ? ((unsigned long long)(slash - s_peek.path) + 1ULL) : 0ULL;
    mmgr_line_put(out, s_peek.path + name_at);
    *folder_out = s_peek.path;
    *folder_length_out = (name_at != 0ULL) ? name_at - 1ULL : 0ULL;
}

// The count of the results put on `out`, one reference or many, from the files' rows. Nothing for one place
EMBED_INLINE void peek_count(VerbaLinea *out)
{
    if (s_peek.from != GUI_REFERENCE_PEEK_TABLE)
    {
        return;
    }
    unsigned long long count = 0ULL;
    const unsigned int rows = cli_references_rows();
    CliReferenceRow row;
    for (unsigned int at = 0u; at < rows; at += 1u)
    {
        if (cli_references_row(&(CliReferencesAtRowCfg){.at = at, .row = &row}) &&
            (row.type == CLI_REFERENCES_ROW_FILE))
        {
            count += row.count;
        }
    }
    static const char *const s_numbers[1] = {"count"};
    cli_message_put(&(CliMessageCfg){.id = (count == 1ULL) ? "reference-peek.reference" : "reference-peek.references",
                                     .out = out,
                                     .number_names = s_numbers,
                                     .numbers = &count,
                                     .number_count = 1u});
}

// The head drawn in `rect`: the title and the folder from the left, and the close control and the count from the
// right. A line goes under them
EMBED_INLINE void peek_head_draw(const ReferencePeekCtx *args)
{
    const GuiReferencePeekCfg *const peek = args->peek;
    const GuiPalette *const palette = peek->palette;
    const GuiRect head = args->rect;
    const int pad = EMBED_CALL(peek_scaled, ReferencePeekCtx, .peek = peek, .pixels = GUI_REFERENCE_PEEK_PAD);
    const int control = EMBED_CALL(peek_scaled, ReferencePeekCtx, .peek = peek, .pixels = GUI_REFERENCE_PEEK_CONTROL);
    // the text size is a few page pixels at the scale, far inside what an unsigned int represents
    const unsigned int size = (unsigned int)EMBED_CALL(peek_scaled, ReferencePeekCtx, .peek = peek,
                                                       .pixels = (int)GUI_REFERENCE_PEEK_TEXT_SIZE);
    const int baseline = EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = peek->glyphs,
                                    .face = GUI_FACE_HEAD, .size = size, .top = head.y, .pixel_height = head.height);
    s_places.close =
        (GuiRect){head.x + head.width - pad - control, head.y + ((head.height - control) / 2), control, control};
    if (peek->icons != NULL)
    {
        // the icon's side is a few page pixels at the scale, far inside what an unsigned int and an int represent
        const unsigned int side =
            (unsigned int)EMBED_CALL(peek_scaled, ReferencePeekCtx, .peek = peek, .pixels = GUI_REFERENCE_PEEK_ICON);
        const GuiMask *const mask_bits =
            EMBED_CALL(gui_icons.icon, GuiIconsCfg, .icons = peek->icons, .name = "close", .size = side,
                       .stroke = GUI_ICON_STROKE * (float)side / GUI_ICON_UNITS);
        if (mask_bits != NULL)
        {
            EMBED_CALL(gui_raster_xy_color.mask_bits, GuiRasterXYColorCfg, .raster = peek->raster,
                       .mask_bits = mask_bits, .x = s_places.close.x + ((control - (int)side) / 2),
                       .y = s_places.close.y + ((control - (int)side) / 2), .color = palette->text_2,
                       .clip = args->clip);
        }
    }
    char count_text[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea count = {count_text, sizeof(count_text), 0ULL};
    peek_count(&count);
    (void)mmgr_line_finish(&count);
    const float count_width = EMBED_CALL(gui_glyphs_face_size.text_width, GuiGlyphsFaceSizeCfg, .glyphs = peek->glyphs,
                                         .face = GUI_FACE_HEAD, .size = size, .text = count_text, .length = count.at);
    const float count_x = (float)(s_places.close.x - pad) - count_width;
    (void)EMBED_CALL(peek_text, ReferencePeekCtx, .peek = peek, .x_f32 = count_x, .y = baseline, .face = GUI_FACE_HEAD,
                     .size = size, .text = count_text, .length = count.at, .color = palette->text_2,
                     .clip = args->clip);
    char title_text[CLI_PATH_MAX_LEN];
    VerbaLinea title = {title_text, sizeof(title_text), 0ULL};
    const char *folder = "";
    unsigned long long folder_length = 0ULL;
    peek_title(&title, &folder, &folder_length);
    (void)mmgr_line_finish(&title);
    const GuiRect title_clip =
        EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                   .one = (GuiRect){head.x, head.y, (int)count_x - pad - head.x, head.height}, .other = args->clip);
    const float title_end = EMBED_CALL(peek_text, ReferencePeekCtx, .peek = peek, .x_f32 = (float)(head.x + pad),
                                       .y = baseline, .face = GUI_FACE_HEAD_BOLD, .size = size, .text = title_text,
                                       .length = title.at, .color = palette->text, .clip = title_clip);
    (void)EMBED_CALL(peek_text, ReferencePeekCtx, .peek = peek, .x_f32 = title_end + peek->cell, .y = baseline,
                     .face = GUI_FACE_HEAD, .size = size, .text = folder, .length = folder_length,
                     .color = palette->text_3, .clip = title_clip);
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = peek->raster,
               .rect =
                   EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                              .one = (GuiRect){head.x, head.y + head.height - 1, head.width, 1}, .other = args->clip),
               .color = palette->widget_line);
}

// The preview drawn in `rect`: each line's number, then its text in the code face. The chosen line has the current
// line's ground, with the name in signal
EMBED_INLINE void peek_preview_draw(const ReferencePeekCtx *args)
{
    const GuiReferencePeekCfg *const peek = args->peek;
    const GuiPalette *const palette = peek->palette;
    const GuiRect rect = args->rect;
    const GuiRect clip = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = rect, .other = args->clip);
    const int pad = EMBED_CALL(peek_scaled, ReferencePeekCtx, .peek = peek, .pixels = GUI_REFERENCE_PEEK_PAD);
    const int row_height = EMBED_CALL(peek_scaled, ReferencePeekCtx, .peek = peek, .pixels = GUI_REFERENCE_PEEK_ROW);
    const unsigned int size =
        (unsigned int)EMBED_CALL(peek_scaled, ReferencePeekCtx, .peek = peek, .pixels = (int)GUI_CODE_SIZE);
    // the numbers take the columns of the last line's number and a gap
    char last_text[24];
    VerbaLinea last = {last_text, sizeof(last_text), 0ULL};
    mmgr_line_decimal(&last, s_peek.preview.first + s_peek.preview.count, 1u);
    const float text_x = (float)(rect.x + pad) + (peek->cell * (float)(last.at + 2ULL));
    for (unsigned int at = 0u; at < s_peek.preview.count; at += 1u)
    {
        const unsigned long long line = s_peek.preview.first + at;
        // the row's place is below GUI_REFERENCE_PEEK_ROWS, far inside an int
        const int row_y = rect.y + ((int)at * row_height);
        const int chosen = line == s_peek.position.line;
        if (chosen)
        {
            EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = peek->raster,
                       .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                          .one = (GuiRect){rect.x, row_y, rect.width, row_height}, .other = clip),
                       .color = palette->current);
        }
        const int baseline = EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = peek->glyphs,
                                        .face = GUI_FACE_CODE, .size = size, .top = row_y, .pixel_height = row_height);
        char number_text[24];
        VerbaLinea number = {number_text, sizeof(number_text), 0ULL};
        mmgr_line_decimal(&number, line + 1ULL, 1u);
        (void)EMBED_CALL(peek_text, ReferencePeekCtx, .peek = peek, .x_f32 = (float)(rect.x + pad), .y = baseline,
                         .face = GUI_FACE_CODE, .size = size, .text = number_text, .length = number.at,
                         .color = palette->number, .clip = clip);
        const char *const text = s_peek.preview.text[at];
        const unsigned long long length = s_peek.preview.length[at];
        // the name in signal on the chosen line, where its span lies inside the line
        const int marked = chosen && (s_peek.match_length != 0ULL) && (s_peek.match_at + s_peek.match_length <= length);
        const unsigned long long before = marked ? s_peek.match_at : length;
        float x =
            EMBED_CALL(peek_text, ReferencePeekCtx, .peek = peek, .x_f32 = text_x, .y = baseline, .face = GUI_FACE_CODE,
                       .size = size, .text = text, .length = before, .color = palette->editor_text, .clip = clip);
        if (marked)
        {
            x = EMBED_CALL(peek_text, ReferencePeekCtx, .peek = peek, .x_f32 = x, .y = baseline,
                           .face = GUI_FACE_CODE_BOLD, .size = size, .text = text + before,
                           .length = s_peek.match_length, .color = palette->signal, .clip = clip);
            const unsigned long long after = before + s_peek.match_length;
            (void)EMBED_CALL(peek_text, ReferencePeekCtx, .peek = peek, .x_f32 = x, .y = baseline,
                             .face = GUI_FACE_CODE, .size = size, .text = text + after, .length = length - after,
                             .color = palette->editor_text, .clip = clip);
        }
    }
}

// The list's row `at` drawn in `rect`. A file's row has its name and folder, and its count at the right. A result's
// row has its line's text, from its first character that is not a blank. The chosen row has the selection's ground
EMBED_INLINE void peek_row_draw(const ReferencePeekCtx *args)
{
    const GuiReferencePeekCfg *const peek = args->peek;
    const GuiPalette *const palette = peek->palette;
    const GuiRect rect = args->rect;
    const GuiRect clip = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = rect, .other = args->clip);
    const int pad = EMBED_CALL(peek_scaled, ReferencePeekCtx, .peek = peek, .pixels = GUI_REFERENCE_PEEK_PAD);
    const unsigned int size = (unsigned int)EMBED_CALL(peek_scaled, ReferencePeekCtx, .peek = peek,
                                                       .pixels = (int)GUI_REFERENCE_PEEK_TEXT_SIZE);
    CliReferenceRow row;
    if (s_peek.from == GUI_REFERENCE_PEEK_ONE)
    {
        row = (CliReferenceRow){.type = CLI_REFERENCES_ROW_PLACE, .text = s_peek.path};
        row.text_length = cellul.len(&(CatenaFinitaCfg){.src = s_peek.path, .cap = CLI_PATH_MAX_LEN});
    }
    else if (!cli_references_row(&(CliReferencesAtRowCfg){.at = args->at, .row = &row}))
    {
        return;
    }
    const int chosen = (s_peek.from == GUI_REFERENCE_PEEK_ONE) || (args->at == s_peek.chosen);
    if (chosen)
    {
        EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = peek->raster, .rect = clip,
                   .color = palette->selection);
    }
    const unsigned int face = (row.type == CLI_REFERENCES_ROW_FILE) ? GUI_FACE_HEAD : GUI_FACE_CODE;
    const int baseline = EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = peek->glyphs,
                                    .face = face, .size = size, .top = rect.y, .pixel_height = rect.height);
    if (row.type == CLI_REFERENCES_ROW_FILE)
    {
        char count_text[24];
        VerbaLinea count = {count_text, sizeof(count_text), 0ULL};
        mmgr_line_decimal(&count, row.count, 1u);
        const float count_width =
            EMBED_CALL(gui_glyphs_face_size.text_width, GuiGlyphsFaceSizeCfg, .glyphs = peek->glyphs,
                       .face = GUI_FACE_HEAD, .size = size, .text = count_text, .length = count.at);
        const float count_x = (float)(rect.x + rect.width - pad) - count_width;
        (void)EMBED_CALL(peek_text, ReferencePeekCtx, .peek = peek, .x_f32 = count_x, .y = baseline,
                         .face = GUI_FACE_HEAD, .size = size, .text = count_text, .length = count.at,
                         .color = palette->text_3, .clip = clip);
        const GuiRect text_clip =
            EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                       .one = (GuiRect){rect.x, rect.y, (int)count_x - pad - rect.x, rect.height}, .other = clip);
        const float name_end = EMBED_CALL(peek_text, ReferencePeekCtx, .peek = peek, .x_f32 = (float)(rect.x + pad),
                                          .y = baseline, .face = GUI_FACE_HEAD_BOLD, .size = size, .text = row.name,
                                          .length = row.name_length, .color = palette->text, .clip = text_clip);
        (void)EMBED_CALL(peek_text, ReferencePeekCtx, .peek = peek, .x_f32 = name_end + peek->cell, .y = baseline,
                         .face = GUI_FACE_HEAD, .size = size, .text = row.path, .length = row.folder_length,
                         .color = palette->text_3, .clip = text_clip);
        return;
    }
    const unsigned long long blanks =
        cellul.span(&(CatenaFinitaCfg){.src = row.text, .cap = row.text_length, .other = " \t"});
    (void)EMBED_CALL(peek_text, ReferencePeekCtx, .peek = peek, .x_f32 = (float)(rect.x + (2 * pad)), .y = baseline,
                     .face = GUI_FACE_CODE, .size = size, .text = row.text + blanks, .length = row.text_length - blanks,
                     .color = chosen ? palette->text : palette->text_2, .clip = clip);
}

void gui_reference_peek_draw(const GuiReferencePeekCfg *args)
{
    s_places = (ReferencePeekPlaces){{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {{0, 0, 0, 0}}, 0u};
    GuiRect anchor;
    if (!s_peek.open || (args->key == NULL) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = s_peek.key, .other = args->key, .cap = CLI_NAME_MAX_LEN}) ||
        !EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg, .editor_read = args->editor_read,
                    .place = args->place, .cell = args->cell, .scale = args->scale, .line = s_peek.line, .col = 0ULL,
                    .rect = &anchor))
    {
        return;
    }
    const int pad = EMBED_CALL(peek_scaled, ReferencePeekCtx, .peek = args, .pixels = GUI_REFERENCE_PEEK_PAD);
    const int head = EMBED_CALL(peek_scaled, ReferencePeekCtx, .peek = args, .pixels = GUI_REFERENCE_PEEK_HEAD);
    const int row_height = EMBED_CALL(peek_scaled, ReferencePeekCtx, .peek = args, .pixels = GUI_REFERENCE_PEEK_ROW);
    // the rows are GUI_REFERENCE_PEEK_ROWS, far inside an int
    const int pixel_height = head + ((int)GUI_REFERENCE_PEEK_ROWS * row_height);
    const int right = args->place.x + args->place.width - pad;
    // under the line where the bounds reach, else above it, inside the bounds
    int top = anchor.y + anchor.height;
    if (top + pixel_height > args->bounds.y + args->bounds.height)
    {
        top = anchor.y - pixel_height;
    }
    top = (top < args->bounds.y) ? args->bounds.y : top;
    const GuiRect box = {anchor.x, top, right - anchor.x, pixel_height};
    if ((box.width <= 0) || (box.height <= 0))
    {
        return;
    }
    s_places.box = box;
    const GuiPalette *const palette = args->palette;
    EMBED_CALL(gui_panel.box_draw, GuiPanelCfg, .raster = args->raster, .palette = palette, .rect = box,
               .scale = args->scale);
    const GuiRect clip = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = box, .other = args->bounds);
    EMBED_CALL(peek_head_draw, ReferencePeekCtx, .peek = args, .rect = (GuiRect){box.x, box.y, box.width, head},
               .clip = clip);
    // the preview at the left, a line, then the list on the well's ground at the right
    const int preview_width = (box.width * GUI_REFERENCE_PEEK_PREVIEW_THIRDS) / 3;
    s_places.preview = (GuiRect){box.x, box.y + head, preview_width, box.height - head};
    EMBED_CALL(peek_preview_draw, ReferencePeekCtx, .peek = args, .rect = s_places.preview, .clip = clip);
    const GuiRect list = {box.x + preview_width + 1, box.y + head, box.width - preview_width - 1, box.height - head};
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = args->raster,
               .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                  .one = (GuiRect){list.x - 1, list.y, 1, list.height}, .other = clip),
               .color = palette->widget_line);
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = args->raster,
               .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = list, .other = clip),
               .color = palette->well);
    const unsigned int rows = (s_peek.from == GUI_REFERENCE_PEEK_ONE) ? 1u : cli_references_rows();
    for (unsigned int at = s_peek.top; (at < rows) && (s_places.listed < GUI_REFERENCE_PEEK_ROWS); at += 1u)
    {
        // the rows drawn are below GUI_REFERENCE_PEEK_ROWS, far inside an int
        const GuiRect rect = {list.x, list.y + ((int)s_places.listed * row_height), list.width, row_height};
        s_places.list[s_places.listed] = rect;
        s_places.listed += 1u;
        EMBED_CALL(peek_row_draw, ReferencePeekCtx, .peek = args, .rect = rect, .at = at, .clip = clip);
    }
}

int gui_reference_peek_hit(const GuiReferencePeekCfg *args)
{
    if (!s_peek.open ||
        !EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = s_places.box, .x = args->x, .y = args->y))
    {
        return 0;
    }
    *args->action_out = GUI_REFERENCE_PEEK_BOX;
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = s_places.close, .x = args->x, .y = args->y))
    {
        *args->action_out = GUI_REFERENCE_PEEK_CLOSE;
    }
    else if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = s_places.preview, .x = args->x,
                        .y = args->y))
    {
        *args->action_out = GUI_REFERENCE_PEEK_PREVIEW;
    }
    for (unsigned int at = 0u; at < s_places.listed; at += 1u)
    {
        if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = s_places.list[at], .x = args->x,
                       .y = args->y))
        {
            *args->action_out = GUI_REFERENCE_PEEK_LIST;
            *args->row_out = s_peek.top + at;
        }
    }
    return 1;
}

GuiRect gui_reference_peek_box(const GuiReferencePeekCfg *args)
{
    (void)args;
    return s_places.box;
}

int gui_reference_peek_key(const GuiReferencePeekCfg *args)
{
    if (!s_peek.open || (args->key == NULL) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = s_peek.key, .other = args->key, .cap = CLI_NAME_MAX_LEN}))
    {
        return GUI_REFERENCE_PEEK_NONE;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 16ULL}))
    {
        s_peek.open = 0;
        return GUI_REFERENCE_PEEK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Enter", .cap = 16ULL}))
    {
        return peek_opened(args);
    }
    const int down = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Down", .cap = 16ULL});
    if (down || cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Up", .cap = 16ULL}))
    {
        (void)EMBED_CALL(peek_step, ReferencePeekCtx, .by = down ? 1 : -1);
        return GUI_REFERENCE_PEEK_TAKEN;
    }
    return GUI_REFERENCE_PEEK_NONE;
}

int gui_reference_peek_press(const GuiReferencePeekCfg *args)
{
    if (!s_peek.open)
    {
        return GUI_REFERENCE_PEEK_NONE;
    }
    if (args->action == GUI_REFERENCE_PEEK_CLOSE)
    {
        s_peek.open = 0;
        return GUI_REFERENCE_PEEK_TAKEN;
    }
    if ((args->action == GUI_REFERENCE_PEEK_PREVIEW) ||
        ((args->action == GUI_REFERENCE_PEEK_LIST) &&
         ((s_peek.from == GUI_REFERENCE_PEEK_ONE) || (args->row == s_peek.chosen))))
    {
        return peek_opened(args);
    }
    if (args->action != GUI_REFERENCE_PEEK_LIST)
    {
        return GUI_REFERENCE_PEEK_TAKEN;
    }
    CliReferenceRow row;
    if (peek_result_row(args->row, &row))
    {
        s_peek.chosen = args->row;
        peek_chosen(&row);
        return GUI_REFERENCE_PEEK_TAKEN;
    }
    // A file's row closes or opens its results. The chosen result keeps its place where its row shows, else the next
    // result after the file's row is the chosen one
    (void)cli_references_press(&(CliReferencesAtRowCfg){.at = args->row, .row = &row});
    if ((s_peek.chosen > args->row) || !peek_result_row(s_peek.chosen, &row) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = row.path, .other = s_peek.path, .cap = CLI_PATH_MAX_LEN}) ||
        (row.line != s_peek.position.line))
    {
        s_peek.chosen = args->row;
        if (!EMBED_CALL(peek_step, ReferencePeekCtx, .by = 1))
        {
            s_peek.chosen = 0u;
            (void)EMBED_CALL(peek_step, ReferencePeekCtx, .by = 1);
        }
    }
    peek_top_follows();
    return GUI_REFERENCE_PEEK_TAKEN;
}
