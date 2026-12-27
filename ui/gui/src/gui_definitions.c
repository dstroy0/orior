// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_definitions.c: the Definitions pane's head and rows as the displayed file's definitions are. Its head's shape
// copies the Git pane's buttons (changes.c) and the Search pane's field (search.c).
#include "definitions.h"

#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/text/messages/messages.h"
#include "../../cli/src/command_line/command_job.h"
#include "../../cli/src/editor/definitions.h"

// the Write button's command and its words, and what the field reads while the search is empty
#define DEFINITIONS_WRITE_COMMAND "write"
#define DEFINITIONS_WRITE_WORD "bridge"
#define DEFINITIONS_PLACEHOLDER command_line_message("definitions.search")
#define DEFINITIONS_WRITE_LABEL command_line_message("definitions.write")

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
    {FACE_HEAD_BOLD, FACE_HEAD, 0, 0, 1, 1}, {FACE_CODE, FACE_HEAD, 0, 0, 0, 1},
    {FACE_CODE_BOLD, FACE_CODE, 1, 0, 0, 0}, {FACE_CODE, FACE_CODE, 0, 1, 0, 0},
    {FACE_CODE, FACE_CODE, 0, 0, 1, 1},      {FACE_HEAD, FACE_CODE, 0, 0, 1, 0},
    {FACE_HEAD, FACE_HEAD, 0, 0, 1, 1},      {FACE_HEAD, FACE_HEAD, 0, 0, 0, 0},
    {FACE_CODE, FACE_HEAD, 0, 0, 0, 1},
};

typedef struct
{
    const CliDefinitionsRow *row;
    const Palette *palette;
    const GuiPaneCfg *pane;
    int signal;
    int quiet;
} DefinitionsCtx;

// whether a row shows its second text on a line under its first: a form's gloss, a pair's verdict and a listed key's
// tally
EMBED_INLINE int definitions_tall(const DefinitionsCtx *args)
{
    return ((args->row->kind == CLI_DEFINITIONS_FORM) || (args->row->kind == CLI_DEFINITIONS_PAIR) ||
            (args->row->kind == CLI_DEFINITIONS_LISTED)) &&
           (args->row->aside[0] != '\0');
}

// the Write button's row and the field's row under it
static int definitions_head(const GuiPaneCfg *args)
{
    (void)args;
    return GUI_PANE_CHOICE + GUI_PANE_BOX;
}

// the Write button's row, at the head's top
EMBED_INLINE Rect definitions_write_rect(const DefinitionsCtx *args)
{
    const GuiPaneCfg *const pane = args->pane;
    return (Rect){pane->rect.x, pane->rect.y, pane->rect.width,
                  EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_PANE_CHOICE)};
}

// the field's rectangle, in the row under the Write button
EMBED_INLINE Rect definitions_field_rect(const DefinitionsCtx *args)
{
    const Rect write = EMBED_CALL(definitions_write_rect, DefinitionsCtx, .pane = args->pane);
    return EMBED_CALL(gui_pane_field.field_rect, GuiPaneFieldCfg, .pane = args->pane, .y = write.y + write.height);
}

// The head drawn. The Write button is a box on the line's ground, on the hover's where pointed, with its label quiet
// while a command runs. Under it is the field with the search's text
static void definitions_head_draw(const GuiPaneCfg *args)
{
    const Palette *const palette = args->palette;
    const Rect row = EMBED_CALL(definitions_write_rect, DefinitionsCtx, .pane = args);
    const int pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = TREE_ROW_PAD);
    const int one = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = 1);
    const Rect box = {row.x + pad, row.y + one, row.width - (2 * pad), row.height - (2 * one)};
    const int runs = EMBED_CALL(cli_command_job.runs, CliCommandJobCfg, .name = EMBED_NULL);
    const int pointed =
        !runs && (EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = args->pane_number)->action ==
                  GUI_DEFINITIONS_WRITE);
    EMBED_CALL(gui_pane_field.button_draw, GuiPaneFieldCfg, .pane = args, .rect = box, .radius = GUI_PANE_RADIUS,
               .color = pointed ? palette->hover : palette->line);
    const char *const label = DEFINITIONS_WRITE_LABEL;
    (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .clipped = 1, .face = FACE_HEAD,
                     .size = GUI_PANE_CHOICE_SIZE,
                     .x_f32 = (float)(box.x + EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args,
                                                         .x = GUI_PANE_FIELD_PAD)),
                     .text = label, .length = cellul.len(&(CatenaFinitaCfg){.src = label, .cap = CLI_DEFINITIONS_TEXT}),
                     .color = runs ? palette->text_3 : palette->text_2, .clip = box);
    char query[CLI_DEFINITIONS_QUERY];
    const unsigned long long length = EMBED_CALL(cli_definitions.query, CliDefinitionsCfg, .text_out = query);
    const Rect field = EMBED_CALL(definitions_field_rect, DefinitionsCtx, .pane = args);
    EMBED_CALL(gui_pane_field.field_draw, GuiPaneFieldCfg, .pane = args, .rect = field, .right = field.x + field.width,
               .text = query, .length = length, .placeholder = DEFINITIONS_PLACEHOLDER,
               .keys = EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = args->pane_number)->keys);
}

// the action at x, y: the Write button where no command runs, else the field
static unsigned int definitions_head_hit(const GuiPaneCfg *args)
{
    if (!EMBED_CALL(cli_command_job.runs, CliCommandJobCfg, .name = EMBED_NULL) &&
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                   .rect = EMBED_CALL(definitions_write_rect, DefinitionsCtx, .pane = args), .x = args->x,
                   .y = args->y))
    {
        return GUI_DEFINITIONS_WRITE;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                   .rect = EMBED_CALL(definitions_field_rect, DefinitionsCtx, .pane = args), .x = args->x,
                   .y = args->y))
    {
        return GUI_DEFINITIONS_FIELD;
    }
    return 0u;
}

// An action taken. The field takes the keys. Write saves every view, then runs `write bridge` as the Protocol menu
// runs it, which writes Lstar.klq and each language's .klm beside the rulesets
static void definitions_action(const GuiPaneCfg *args)
{
    if (args->which == GUI_DEFINITIONS_FIELD)
    {
        if (args->pane_number != 0u)
        {
            EMBED_CALL(gui_pane_record.keys_set, GuiPaneCfg, .pane_number = args->pane_number, .keys_on = 1);
        }
        return;
    }
    if ((args->which != GUI_DEFINITIONS_WRITE) || (args->command_run == EMBED_NULL))
    {
        return;
    }
    if (args->save_all != EMBED_NULL)
    {
        args->save_all(args->context);
    }
    static const char *const s_words[1] = {DEFINITIONS_WRITE_WORD};
    (void)args->command_run(args->context, DEFINITIONS_WRITE_COMMAND, s_words, 1u);
}

// text typed goes into the search
static int definitions_text(const GuiPaneCfg *args)
{
    EMBED_CALL(cli_definitions.type, CliDefinitionsCfg, .text = args->text, .length = args->length);
    return 1;
}

// Escape lets the keys go, and Backspace erases the search's last character
static int definitions_key(const GuiPaneCfg *args)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 16ULL}))
    {
        EMBED_CALL(gui_pane_record.keys_set, GuiPaneCfg, .pane_number = args->pane_number, .keys_on = 0);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Backspace", .cap = 16ULL}))
    {
        EMBED_CALL(cli_definitions.erase, CliDefinitionsCfg, .at = 0u);
        return 1;
    }
    return 0;
}

// Return the head action with the label `name`: the field, or the Write button as `write`. Return 0 if there is none.
static unsigned int definitions_action_named(const GuiPaneCfg *args)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "field", .cap = 16ULL}))
    {
        return GUI_DEFINITIONS_FIELD;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "write", .cap = 16ULL}))
    {
        return GUI_DEFINITIONS_WRITE;
    }
    return 0u;
}

// the palette's color of a look: the signal, the quiet text, or the text
EMBED_INLINE Color definitions_color(const DefinitionsCtx *args)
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
        return TREE_ROW_HEIGHT;
    }
    return EMBED_CALL(definitions_tall, DefinitionsCtx, .row = &read) ? (TREE_ROW_HEIGHT + GUI_DEFINITIONS_ASIDE_LINE)
                                                                      : TREE_ROW_HEIGHT;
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
    const DefinitionsLook *const look = &s_definitions_looks[(read.kind <= CLI_DEFINITIONS_LISTED) ? read.kind : 0u];
    const Rect rect = args->rect;
    const int x =
        EMBED_CALL(gui_pane.guides, GuiPaneCfg, .raster = args->raster, .palette = args->palette, .frame = args->frame,
                   .table = args->table, .rect = rect, .clip = args->clip, .depth = read.depth);
    const int tall = EMBED_CALL(definitions_tall, DefinitionsCtx, .row = &read);
    const int aside_line =
        tall ? EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_DEFINITIONS_ASIDE_LINE) : 0;
    const Rect first = {rect.x, rect.y, rect.width, rect.height - aside_line};
    (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .clipped = 1, .face = look->face,
                     .size = TREE_ROW_TEXT, .x_f32 = (float)x, .text = read.text,
                     .length = cellul.len(&(CatenaFinitaCfg){.src = read.text, .cap = CLI_DEFINITIONS_TEXT}),
                     .color = EMBED_CALL(definitions_color, DefinitionsCtx, .palette = args->palette,
                                         .signal = look->signal, .quiet = look->quiet),
                     .clip = first);
    if (read.aside[0] == '\0')
    {
        return;
    }
    const Rect second = tall ? (Rect){rect.x, rect.y + first.height, rect.width, aside_line} : first;
    const int aside_x =
        tall ? x : (x + EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_DEFINITIONS_ASIDE));
    (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .clipped = 1, .face = look->aside_face,
                     .size = tall ? GUI_DEFINITIONS_ASIDE_SIZE : TREE_ROW_TEXT, .x_f32 = (float)aside_x,
                     .text = read.aside,
                     .length = cellul.len(&(CatenaFinitaCfg){.src = read.aside, .cap = CLI_DEFINITIONS_TEXT}),
                     .color = EMBED_CALL(definitions_color, DefinitionsCtx, .palette = args->palette,
                                         .signal = look->aside_signal, .quiet = look->aside_quiet),
                     .clip = second);
}

// The row's file opened with the cursor on its line, where the row has a file. A key that the search lists also erases
// the search, and so the key's bridge shows as the cursor comes to the key's line
static int definitions_press(const GuiPaneCfg *args)
{
    // the row's path copied into the pane's own buffer, which the open reads
    static CliDefinitionsRow s_pressed;
    if (!EMBED_CALL(cli_definitions.row, CliDefinitionsCfg, .at = args->row, .row = &s_pressed) ||
        (s_pressed.path[0] == '\0'))
    {
        return 0;
    }
    if (s_pressed.kind == CLI_DEFINITIONS_LISTED)
    {
        EMBED_CALL(cli_definitions.clear, CliDefinitionsCfg, .at = 0u);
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

// Return the text of the row `row` and put its byte count into `length_out`. Return EMBED_NULL if there is no such row.
static const char *definitions_row_text(const GuiPaneCfg *args)
{
    static CliDefinitionsRow s_named;
    if (!EMBED_CALL(cli_definitions.row, CliDefinitionsCfg, .at = args->row, .row = &s_named))
    {
        *args->length_out = 0ULL;
        return EMBED_NULL;
    }
    *args->length_out = cellul.len(&(CatenaFinitaCfg){.src = s_named.text, .cap = CLI_DEFINITIONS_TEXT});
    return s_named.text;
}

static const GuiPaneTable s_pane_table = {
    .row_text = definitions_row_text,
    .action_named = definitions_action_named,
    .tool = "definitions",
    .rows = definitions_rows,
    .row_height = definitions_row_height,
    .head = definitions_head,
    .head_draw = definitions_head_draw,
    .head_hit = definitions_head_hit,
    .action = definitions_action,
    .row_draw = definitions_row_draw,
    .press = definitions_press,
    .read = definitions_read,
    .text = definitions_text,
    .key = definitions_key,
    .right = 1,
};

const GuiPaneTable *gui_definitions_pane_table(void)
{
    return &s_pane_table;
}
