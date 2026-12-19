// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_structure.c: the Outline pane's rows as the symbols' outline is
#include "structure.h"

#include "../../../includes/code/symbols.h"
#include "../../../includes/command_line/command_line_base.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/text/text.h"

// A type's mark: the type, the mark drawn for it and which of the palette's mark colors it takes
typedef struct
{
    const char *type;
    const char *glyph;
    unsigned int color;
} StructureMark;

// the marks, as the page draws them; a type not among them takes the last
static const StructureMark s_structure_marks[] = {
    {"function", "\xc6\x92", 4u},  {"method", "\xc6\x92", 4u},        {"class", "\xe2\x97\x87", 2u},
    {"module", "{}", 3u},          {"constant", "\xe2\x96\xaa", 3u},  {"field", "\xe2\x96\xaa", 5u},
    {"heading", "#", 3u},          {"label", "\xe2\x80\xba", 5u},     {"region", "\xe2\x96\xa4", 1u},
    {"bone", "\xe2\x97\x87", 4u},  {"slot", "\xe2\x96\xaa", 2u},      {"attachment", "\xe2\x96\xaa", 5u},
    {"group", "\xe2\x96\xa4", 1u}, {"skin", "\xe2\x96\xa4", 3u},      {"constraint", "\xe2\x80\xba", 2u},
    {"event", "\xe2\x80\xba", 5u}, {"animation", "\xe2\x80\xba", 4u}, {"", "\xe2\x96\xaa", 6u},
};

typedef struct
{
    const char *type;
} StructureCtx;

// The file that the Outline stays on, its path as the views keep it. It is empty where the Outline follows the file
// displayed. Then the key of the pinned file's view, as the last read found it
static char s_structure_pinned[PATH_MAX_LEN];
static char s_structure_pinned_key[NAME_MAX_LEN];

// the place of the pinned file's view among the views, -1 where the Outline has no pin or no view holds the file
static int structure_pinned_at(void)
{
    char path[PATH_MAX_LEN];
    const unsigned int count = editor_view_count();
    for (unsigned int at = 0u; (s_structure_pinned[0] != '\0') && (at < count); at += 1u)
    {
        if (view_path_at(&(ViewAtCfg){.at = at, .path_out = path}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = path, .other = s_structure_pinned, .cap = PATH_MAX_LEN}))
        {
            // the views are fewer than an int counts
            return (int)at;
        }
    }
    return -1;
}

void gui_structure_pin(const GuiPaneCfg *args)
{
    VerbaLinea line = {s_structure_pinned, sizeof(s_structure_pinned), 0ULL};
    if (args->path != NULL)
    {
        mmgr_line_put(&line, args->path);
    }
    if (mmgr_line_finish(&line) == 0ULL)
    {
        s_structure_pinned[0] = '\0';
    }
}

static const char *structure_title(const GuiPaneCfg *args)
{
    (void)args;
    return "Outline";
}

static unsigned int structure_rows(const GuiPaneCfg *args)
{
    (void)args;
    return EMBED_CALL(code_outline.rows, OutlineCfg, .at = 0u);
}

// The row of the declaration on the nearest line on or above the cursor's line, the last of the rows on that line. The
// rows of a skeleton's tree are not in the order of their lines, and each row counts. A pinned file that is not on
// display has none
static int structure_current(const GuiPaneCfg *args)
{
    int current = GUI_PANE_NONE;
    const int pinned = structure_pinned_at();
    if ((pinned >= 0) && (pinned != editor_view_displayed()))
    {
        return current;
    }
    unsigned long long nearest = 0ULL;
    CodeOutlineRow row;
    for (unsigned int at = 0u; EMBED_CALL(code_outline.row, OutlineCfg, .at = at, .row = &row); at += 1u)
    {
        if ((row.line <= args->cursor_line) && (row.line >= nearest))
        {
            nearest = row.line;
            // the rows are fewer than an int counts
            current = (int)at;
        }
    }
    return current;
}

// the mark of `type`
EMBED_INLINE const StructureMark *structure_mark(const StructureCtx *args)
{
    const unsigned int count = sizeof(s_structure_marks) / sizeof(s_structure_marks[0]);
    for (unsigned int at = 0u; at + 1u < count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = s_structure_marks[at].type, .other = args->type, .cap = 32ULL}))
        {
            return &s_structure_marks[at];
        }
    }
    return &s_structure_marks[count - 1u];
}

// a guide down each level the row is under, then the type's mark centered in its box, then the name
static void structure_row_draw(const GuiPaneCfg *args)
{
    Raster *raster = args->raster;
    Glyphs *glyphs = args->glyphs;
    const WindowFrame *const frame = args->frame;
    const Rect rect = args->rect;
    const Rect on = args->clip;
    const int scale = frame->scale;
    CodeOutlineRow read;
    if (!EMBED_CALL(code_outline.row, OutlineCfg, .at = args->row, .row = &read))
    {
        return;
    }
    const unsigned int row_size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                           .pixels = (int)GUI_PANE_ROW_SIZE, .scale = scale);
    const unsigned int mark_size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                            .pixels = (int)GUI_STRUCTURE_MARK_SIZE, .scale = scale);
    const int mark_box =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_STRUCTURE_MARK, .scale = scale);
    const int gap = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_STRUCTURE_GAP, .scale = scale);
    // the rows are fewer than an int counts
    const int lit = (args->pane_read->pointed == (int)args->row) || (structure_current(args) == (int)args->row);
    const int x = EMBED_CALL(gui_pane.guides, GuiPaneCfg, .raster = raster, .palette = args->palette, .frame = frame,
                             .rect = rect, .clip = on, .depth = read.depth);
    const StructureMark *const mark = EMBED_CALL(structure_mark, StructureCtx, .type = read.type);
    const unsigned long long glyph_length = cellul.len(&(CatenaFinitaCfg){.src = mark->glyph, .cap = 8ULL});
    const float glyph_width =
        EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .glyphs = glyphs, .face = FACE_HEAD,
                   .size = mark_size, .text = mark->glyph, .length = glyph_length);
    (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = raster, .glyphs = glyphs,
                     .face = FACE_HEAD, .size = mark_size, .x_f32 = (float)x + (((float)mark_box - glyph_width) / 2.0f),
                     .y = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = glyphs, .face = FACE_HEAD,
                                     .size = mark_size, .top = rect.y, .pixel_height = rect.height),
                     .text = mark->glyph, .length = glyph_length,
                     .color = FRAME_FADED(args->palette->mark[mark->color], frame->side_share), .clip = on);
    (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = raster, .glyphs = glyphs,
                     .face = FACE_HEAD, .size = row_size, .x_f32 = (float)(x + mark_box + gap),
                     .y = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = glyphs, .face = FACE_HEAD,
                                     .size = row_size, .top = rect.y, .pixel_height = rect.height),
                     .text = read.name, .length = read.length,
                     .color = FRAME_FADED(lit ? args->palette->text : args->palette->text_2, frame->side_share),
                     .clip = on);
}

// the row's declaration: the pinned file, else the file displayed, opened with the cursor on its line
static int structure_press(const GuiPaneCfg *args)
{
    CodeOutlineRow row;
    const int pinned = structure_pinned_at();
    const int displayed = (pinned >= 0) ? pinned : editor_view_displayed();
    if ((displayed < 0) || !EMBED_CALL(code_outline.row, OutlineCfg, .at = args->row, .row = &row))
    {
        return 0;
    }
    // the displayed view is among the views. The call copies its path into the pane's own buffer, which the open reads
    static char s_displayed_path[PATH_MAX_LEN];
    if (!view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = s_displayed_path}))
    {
        return 0;
    }
    *args->open_out = (GuiPaneOpen){s_displayed_path, {row.line, 0ULL}, 1};
    return 1;
}

// The outline read anew as the pane shows, and as the reader displays or edits a view. It is of the pinned file while
// a view holds it. A pin whose view closed ends, and the outline is of the displayed view again
static void structure_read(const GuiPaneCfg *args)
{
    if ((args->event != GUI_PANE_DISPLAYED) && (args->event != GUI_PANE_VIEW))
    {
        return;
    }
    const int pinned = structure_pinned_at();
    if ((pinned >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)pinned, .key_out = s_structure_pinned_key}))
    {
        EMBED_CALL(code_outline.read, OutlineCfg, .key = s_structure_pinned_key, .path = s_structure_pinned);
        return;
    }
    s_structure_pinned[0] = '\0';
    EMBED_CALL(code_outline.read, OutlineCfg, .key = args->key, .path = args->path);
}

// Return the text of the row `row` and put its byte count into `length_out`. Return NULL if there is no such row.
static const char *structure_row_text(const GuiPaneCfg *args)
{
    static CodeOutlineRow s_named;
    if (!EMBED_CALL(code_outline.row, OutlineCfg, .at = args->row, .row = &s_named))
    {
        *args->length_out = 0ULL;
        return NULL;
    }
    *args->length_out = s_named.length;
    return s_named.name;
}

const GuiPaneTable gui_structure_table = {
    .row_text = structure_row_text,
    .tool = "structure",
    .title = structure_title,
    .rows = structure_rows,
    .row_draw = structure_row_draw,
    .current = structure_current,
    .press = structure_press,
    .read = structure_read,
};
