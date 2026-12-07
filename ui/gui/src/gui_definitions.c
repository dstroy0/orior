// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_definitions.c: the Definitions pane's rows as the displayed file's definitions are
#include "definitions.h"

#include "../../cli/src/command_line/cli_internal.h"
#include "../../cli/src/editor/definitions.h"

// The look of a row's kind: the face and the color of its text, and of its second text
typedef struct
{
    unsigned int face;
    unsigned int aside_face;
    int signal;
    int aside_signal;
    int quiet;
    int aside_quiet;
} DefinitionsLook;

// the looks, one for each kind of row in the order of CLI_DEFINITIONS_*
static const DefinitionsLook s_definitions_looks[] = {
    {GUI_FACE_HEAD_BOLD, GUI_FACE_HEAD, 0, 0, 1, 1}, {GUI_FACE_CODE, GUI_FACE_HEAD, 0, 0, 0, 1},
    {GUI_FACE_CODE_BOLD, GUI_FACE_CODE, 1, 0, 0, 0}, {GUI_FACE_CODE, GUI_FACE_CODE, 0, 1, 0, 0},
    {GUI_FACE_CODE, GUI_FACE_CODE, 0, 0, 1, 1},      {GUI_FACE_HEAD, GUI_FACE_CODE, 0, 0, 1, 0},
    {GUI_FACE_HEAD, GUI_FACE_HEAD, 0, 0, 1, 1},      {GUI_FACE_HEAD, GUI_FACE_HEAD, 0, 0, 0, 0},
};

typedef struct
{
    const CliDefinitionsRow *row;
    const GuiPalette *palette;
    int signal;
    int quiet;
} DefinitionsCtx;

// whether a row shows its second text on a line under its first: a form's gloss and a pair's verdict
EMBED_INLINE int definitions_tall(const DefinitionsCtx *args)
{
    return ((args->row->kind == CLI_DEFINITIONS_FORM) || (args->row->kind == CLI_DEFINITIONS_PAIR)) &&
           (args->row->aside[0] != '\0');
}

// the palette's color of a look: the signal, the quiet text, or the text
EMBED_INLINE GuiColor definitions_color(const DefinitionsCtx *args)
{
    if (args->signal)
    {
        return args->palette->signal;
    }
    return args->quiet ? args->palette->text_2 : args->palette->text;
}

static unsigned int definitions_rows(const GuiPaneCfg *args)
{
    (void)args;
    return EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u);
}

// a row's height: two lines for a row that shows its second text under its first, else one
static int definitions_row_height(const GuiPaneCfg *args)
{
    CliDefinitionsRow read;
    if (!EMBED_CALL(cli_definitions.row, CliDefinitionsCfg, .at = args->row, .row = &read))
    {
        return GUI_PANE_ROW;
    }
    return EMBED_CALL(definitions_tall, DefinitionsCtx, .row = &read) ? (GUI_PANE_ROW + GUI_DEFINITIONS_ASIDE_LINE)
                                                                      : GUI_PANE_ROW;
}

// a guide down each level the row is under, then its text. Its second text goes on the line under it, or at a column
// of its own for a map's name and a ruleset's type
static void definitions_row_draw(const GuiPaneCfg *args)
{
    CliDefinitionsRow read;
    if (!EMBED_CALL(cli_definitions.row, CliDefinitionsCfg, .at = args->row, .row = &read))
    {
        return;
    }
    const DefinitionsLook *const look = &s_definitions_looks[(read.kind <= CLI_DEFINITIONS_REFUSED) ? read.kind : 0u];
    const GuiRect rect = args->rect;
    const int x =
        EMBED_CALL(gui_pane.guides, GuiPaneCfg, .raster = args->raster, .palette = args->palette, .frame = args->frame,
                   .table = args->table, .rect = rect, .clip = args->clip, .depth = read.depth);
    const int tall = EMBED_CALL(definitions_tall, DefinitionsCtx, .row = &read);
    const int aside_line =
        tall ? EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_DEFINITIONS_ASIDE_LINE) : 0;
    const GuiRect first = {rect.x, rect.y, rect.width, rect.height - aside_line};
    (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .clipped = 1, .face = look->face,
                     .size = GUI_PANE_ROW_SIZE, .x_f32 = (float)x, .text = read.text,
                     .length = cellul.len(&(CatenaFinitaCfg){.src = read.text, .cap = CLI_DEFINITIONS_TEXT}),
                     .color = EMBED_CALL(definitions_color, DefinitionsCtx, .palette = args->palette,
                                         .signal = look->signal, .quiet = look->quiet),
                     .clip = first);
    if (read.aside[0] == '\0')
    {
        return;
    }
    const GuiRect second = tall ? (GuiRect){rect.x, rect.y + first.height, rect.width, aside_line} : first;
    const int aside_x =
        tall ? x : (x + EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_DEFINITIONS_ASIDE));
    (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .clipped = 1, .face = look->aside_face,
                     .size = tall ? GUI_DEFINITIONS_ASIDE_SIZE : GUI_PANE_ROW_SIZE, .x_f32 = (float)aside_x,
                     .text = read.aside,
                     .length = cellul.len(&(CatenaFinitaCfg){.src = read.aside, .cap = CLI_DEFINITIONS_TEXT}),
                     .color = EMBED_CALL(definitions_color, DefinitionsCtx, .palette = args->palette,
                                         .signal = look->aside_signal, .quiet = look->aside_quiet),
                     .clip = second);
}

// the row's file opened with the cursor on its line, where the row has a file
static int definitions_press(const GuiPaneCfg *args)
{
    // the row's path copied into the pane's own buffer, which the open reads
    static CliDefinitionsRow s_pressed;
    if (!EMBED_CALL(cli_definitions.row, CliDefinitionsCfg, .at = args->row, .row = &s_pressed) ||
        (s_pressed.path[0] == '\0'))
    {
        return 0;
    }
    *args->open_out = (GuiPaneOpen){s_pressed.path, {s_pressed.line, 0ULL}, 1};
    return 1;
}

// The call reads the definitions of the displayed view again when the pane shows and when the reader saves a file.
// For a change of the view, it reads them only where the path or the word under the cursor changed.
static void definitions_read(const GuiPaneCfg *args)
{
    (void)EMBED_CALL(cli_definitions.read, CliDefinitionsCfg, .root = args->root, .key = args->key, .path = args->path,
                     .again = args->event != GUI_PANE_VIEW);
}

// Return the text of the row `row` and put its byte count into `length_out`. Return NULL if there is no such row.
static const char *definitions_row_text(const GuiPaneCfg *args)
{
    static CliDefinitionsRow s_named;
    if (!EMBED_CALL(cli_definitions.row, CliDefinitionsCfg, .at = args->row, .row = &s_named))
    {
        *args->length_out = 0ULL;
        return NULL;
    }
    *args->length_out = cellul.len(&(CatenaFinitaCfg){.src = s_named.text, .cap = CLI_DEFINITIONS_TEXT});
    return s_named.text;
}

const GuiPaneTable gui_definitions_table = {
    .row_text = definitions_row_text,
    .tool = "definitions",
    .rows = definitions_rows,
    .row_height = definitions_row_height,
    .row_draw = definitions_row_draw,
    .press = definitions_press,
    .read = definitions_read,
    .right = 1,
};
