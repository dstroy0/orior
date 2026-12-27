// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// database.c: the Database pane in the panel at the work's foot. Its head holds the connection and the bar of tools.
// Its rows are the schema, the connection form and the ask, each drawn from the CLI's row. Each press, key and text
// goes to the CLI's pane
#include "database.h"

#include "../../../includes/program/command_line/command_line_base.h"
#include "../../cli/src/databases/db_pane.h"

typedef struct
{
    const GuiPaneCfg *pane;
    unsigned int which;
    const CliDbPaneRow *row;
    Rect rect;
    int x;
} DatabaseCtx;

// the head's row `which`, counted from 0, as tall as a choice
EMBED_INLINE Rect database_head_row(const DatabaseCtx *args)
{
    const Rect rect = args->pane->rect;
    const int choice = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args->pane, .x = GUI_PANE_CHOICE);
    // the head's rows are two, far inside an int
    return (Rect){rect.x, rect.y + ((int)args->which * choice), rect.width, choice};
}

// the tool `which`'s rectangle in the head's second row, the row parted evenly among the tools
EMBED_INLINE Rect database_tool_rect(const DatabaseCtx *args)
{
    const Rect bar = EMBED_CALL(database_head_row, DatabaseCtx, .pane = args->pane, .which = 1u);
    const unsigned int tools = CLI_DB_PANE_LAST_TOOL - CLI_DB_PANE_FIRST_TOOL + 1u;
    // the tools are eight, far inside an int
    const int width = bar.width / (int)tools;
    const int place = (int)(args->which - CLI_DB_PANE_FIRST_TOOL);
    return (Rect){bar.x + (place * width), bar.y,
                  (args->which == CLI_DB_PANE_LAST_TOOL) ? bar.width - (place * width) : width, bar.height};
}

static const char *database_title(const GuiPaneCfg *args)
{
    (void)args;
    return "Database";
}

static unsigned int database_rows(const GuiPaneCfg *args)
{
    (void)args;
    return EMBED_CALL(cli_db_pane.rows, CliDbPaneCfg, .at = 0u);
}

static int database_head(const GuiPaneCfg *args)
{
    (void)args;
    // the head's rows are two, far inside an int
    return (int)EMBED_CALL(cli_db_pane_head.head_rows, CliDbPaneHeadCfg, .which = 0u) * GUI_PANE_CHOICE;
}

// The head drawn. The connection goes in the first row, lit while the pointer is on it. The tools go in the second,
// each lit while the pointer is on it and quieter while it cannot act
static void database_head_draw(const GuiPaneCfg *args)
{
    const unsigned int action = EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = args->pane_number)->action;
    unsigned long long length = 0ULL;
    const char *const title = EMBED_CALL(cli_db_pane.title, CliDbPaneCfg, .length_out = &length);
    EMBED_CALL(gui_pane_field.choice_draw, GuiPaneFieldCfg, .pane = args,
               .rect = EMBED_CALL(database_head_row, DatabaseCtx, .pane = args, .which = 0u), .text = title,
               .length = length, .pointed = action == CLI_DB_PANE_PICK);
    for (unsigned int which = CLI_DB_PANE_FIRST_TOOL; which <= CLI_DB_PANE_LAST_TOOL; which += 1u)
    {
        int enabled = 0;
        const char *const label = EMBED_CALL(cli_db_pane_head.head_tool, CliDbPaneHeadCfg, .which = which,
                                             .length_out = &length, .enabled_out = &enabled);
        const Rect rect = EMBED_CALL(database_tool_rect, DatabaseCtx, .pane = args, .which = which);
        if (enabled)
        {
            EMBED_CALL(gui_pane_field.choice_draw, GuiPaneFieldCfg, .pane = args, .rect = rect, .text = label,
                       .length = length, .pointed = action == which);
        }
        else
        {
            (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .clipped = 1, .face = FACE_HEAD,
                             .size = GUI_PANE_CHOICE_SIZE,
                             .x_f32 = (float)(rect.x + EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args,
                                                                  .x = GUI_PANE_FIELD_PAD)),
                             .text = label, .length = length, .color = args->palette->text_3, .clip = rect);
        }
    }
}

// the action at x, y: the connection, a tool that can act, 0 for none
static unsigned int database_head_hit(const GuiPaneCfg *args)
{
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                   .rect = EMBED_CALL(database_head_row, DatabaseCtx, .pane = args, .which = 0u), .x = args->x,
                   .y = args->y))
    {
        return CLI_DB_PANE_PICK;
    }
    for (unsigned int which = CLI_DB_PANE_FIRST_TOOL; which <= CLI_DB_PANE_LAST_TOOL; which += 1u)
    {
        unsigned long long length = 0ULL;
        int enabled = 0;
        (void)EMBED_CALL(cli_db_pane_head.head_tool, CliDbPaneHeadCfg, .which = which, .length_out = &length,
                         .enabled_out = &enabled);
        if (enabled && EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                                  .rect = EMBED_CALL(database_tool_rect, DatabaseCtx, .pane = args, .which = which),
                                  .x = args->x, .y = args->y))
        {
            return which;
        }
    }
    return 0u;
}

// an action of the head runs its command through the window, which runs every command
static void database_action(const GuiPaneCfg *args)
{
    const char *const command = EMBED_CALL(cli_db_pane_head.action_command, CliDbPaneHeadCfg, .which = args->which);
    if ((command[0] != '\0') && (args->command_run != EMBED_NULL))
    {
        (void)args->command_run(args->context, command, EMBED_NULL, 0u);
    }
}

// The buttons of `row` from the left of `rect`, each its label's width with its padding. Where `which` is a button's
// place, its rectangle. Where `x` is not negative, the place of the button it is on, CLI_PROMPT_NONE for none
EMBED_INLINE Rect database_button(const DatabaseCtx *args)
{
    const GuiPaneCfg *const pane = args->pane;
    const int pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_DATABASE_BUTTON_PAD);
    const int gap = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_DATABASE_BUTTON_GAP);
    int left = args->rect.x + EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = TREE_ROW_PAD);
    for (unsigned int at = 0u; at < args->row->prompt.choices; at += 1u)
    {
        const float text = EMBED_CALL(gui_pane_part.text_width, GuiPanePartCfg, .pane = pane, .face = FACE_HEAD,
                                      .size = GUI_PANE_CHOICE_SIZE, .text = args->row->prompt.choice[at],
                                      .length = args->row->prompt.choice_length[at]);
        const Rect button = {left, args->rect.y + 1, (int)(text + 0.5f) + (2 * pad), args->rect.height - 2};
        if (at == args->which)
        {
            return button;
        }
        left += button.width + gap;
    }
    return (Rect){0, 0, 0, 0};
}

// the label of a form's row in its column, quiet: the x where the row's value starts
EMBED_INLINE int database_label_draw(const DatabaseCtx *args)
{
    const GuiPaneCfg *const pane = args->pane;
    const int left = args->rect.x + EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = TREE_ROW_PAD);
    const int column = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_DATABASE_LABEL);
    (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = pane, .clipped = 1, .face = FACE_HEAD,
                     .size = TREE_ROW_TEXT, .x_f32 = (float)left, .text = args->row->text,
                     .length = args->row->text_length, .color = pane->palette->text_2,
                     .clip = (Rect){left, args->rect.y, column, args->rect.height});
    return left + column;
}

// A row drawn as its type has it. A node has its guides and its arrow where it opens, its label and its type quieter
// after it. A sentence is quiet, or in the error's color where it failed. A form's field and choice go after their
// label, and a box goes before its label. The form's buttons and an ask's buttons go from the left. An ask's sentence
// and statement are its own lines
static void database_row_draw(const GuiPaneCfg *args)
{
    CliDbPaneRow row;
    if (!EMBED_CALL(cli_db_pane.row, CliDbPaneCfg, .at = args->row, .row = &row))
    {
        return;
    }
    const Palette *const palette = args->palette;
    const Rect rect = args->rect;
    const int pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = TREE_ROW_PAD);
    const int gap = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_DATABASE_GAP);
    const CliPromptRow *const prompt = &row.prompt;
    const int buttons = (row.type == CLI_DB_PANE_ROW_BUTTONS) ||
                        ((row.type == CLI_DB_PANE_ROW_PROMPT) && (prompt->type == CLI_PROMPT_ROW_BUTTONS));
    if (buttons)
    {
        for (unsigned int at = 0u; at < prompt->choices; at += 1u)
        {
            const Rect button =
                EMBED_CALL(database_button, DatabaseCtx, .pane = args, .row = &row, .rect = rect, .which = at);
            EMBED_CALL(gui_pane_field.button_draw, GuiPaneFieldCfg, .pane = args, .rect = button,
                       .radius = GUI_PANE_RADIUS, .color = palette->line);
            (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .clipped = 1, .face = FACE_HEAD,
                             .size = GUI_PANE_CHOICE_SIZE,
                             .x_f32 = (float)(button.x + EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args,
                                                                    .x = GUI_DATABASE_BUTTON_PAD)),
                             .text = prompt->choice[at], .length = prompt->choice_length[at], .color = palette->text,
                             .clip = button);
        }
        return;
    }
    if (row.type == CLI_DB_PANE_ROW_PROMPT)
    {
        const int field = prompt->type == CLI_PROMPT_ROW_FIELD;
        // a password's field shows a dot a character
        char dots[CLI_DB_PANE_ROW_TEXT];
        VerbaLinea hidden = {dots, EMBED_SIZEOF(dots), 0ULL};
        for (unsigned long long at = 0ULL; prompt->secret && (at < prompt->characters); at += 1ULL)
        {
            mmgr_line_ch(&hidden, '*');
        }
        (void)mmgr_line_finish(&hidden);
        if (field)
        {
            EMBED_CALL(gui_pane_field.field_draw, GuiPaneFieldCfg, .pane = args,
                       .rect = (Rect){rect.x + pad, rect.y + 1, rect.width - (2 * pad), rect.height - 2},
                       .text = prompt->secret ? dots : prompt->text,
                       .length = prompt->secret ? hidden.at : prompt->length, .placeholder = "", .keys = 1,
                       .right = rect.x + rect.width - pad);
            return;
        }
        (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args,
                         .face = (prompt->type == CLI_PROMPT_ROW_STATEMENT) ? FACE_CODE : FACE_HEAD,
                         .size = TREE_ROW_TEXT, .x_f32 = (float)(rect.x + pad), .text = prompt->text,
                         .length = prompt->length, .color = palette->text);
        return;
    }
    if (row.type == CLI_DB_PANE_ROW_NOTE)
    {
        (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_HEAD,
                         .size = TREE_ROW_TEXT, .x_f32 = (float)(rect.x + pad), .text = row.text,
                         .length = row.text_length, .color = row.failed ? palette->error : palette->text_2);
        return;
    }
    if (row.type == CLI_DB_PANE_ROW_NODE)
    {
        GuiPaneCfg guided = *args;
        guided.depth = row.depth;
        int x = gui_pane.guides(&guided);
        const int arrow = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = TREE_ROW_ARROW);
        const int twisty = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = TREE_ROW_STEP);
        if (row.opens)
        {
            EMBED_CALL(window_tree_rows.arrow, TreeRowsCfg, .raster = args->raster, .x = x + ((twisty - arrow) / 2),
                       .y = rect.y + ((rect.height - arrow) / 2), .side = arrow, .open = row.open,
                       .color = palette->text_2, .clip = args->clip);
        }
        x += twisty;
        const float after = EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_HEAD,
                                       .size = TREE_ROW_TEXT, .x_f32 = (float)x, .text = row.text,
                                       .length = row.text_length, .color = row.failed ? palette->error : palette->text);
        (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_HEAD,
                         .size = TREE_ROW_TEXT, .x_f32 = after + (float)gap, .text = row.detail,
                         .length = row.detail_length, .color = palette->text_3);
        return;
    }
    // a box goes first, its whole label after it
    if (row.type == CLI_DB_PANE_ROW_BOX)
    {
        const int side = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_DATABASE_BOX);
        EMBED_CALL(gui_pane_field.box_draw, GuiPaneFieldCfg, .pane = args,
                   .rect = (Rect){rect.x + pad, rect.y + ((rect.height - side) / 2), side, side}, .radius = 2,
                   .color = palette->line, .inside = row.on ? palette->signal : palette->editor_background);
        (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_HEAD,
                         .size = TREE_ROW_TEXT, .x_f32 = (float)(rect.x + pad + side + gap), .text = row.text,
                         .length = row.text_length, .color = palette->text_2);
        return;
    }
    const int value = EMBED_CALL(database_label_draw, DatabaseCtx, .pane = args, .row = &row, .rect = rect);
    const Rect box = {value, rect.y + 1, rect.x + rect.width - pad - value, rect.height - 2};
    if (row.type == CLI_DB_PANE_ROW_FIELD)
    {
        // a password's field shows a dot a character
        char dots[CLI_DB_PANE_ROW_TEXT];
        VerbaLinea hidden = {dots, EMBED_SIZEOF(dots), 0ULL};
        for (unsigned long long at = 0ULL; row.secret && (at < row.characters); at += 1ULL)
        {
            mmgr_line_ch(&hidden, '*');
        }
        (void)mmgr_line_finish(&hidden);
        EMBED_CALL(gui_pane_field.field_draw, GuiPaneFieldCfg, .pane = args, .rect = box,
                   .text = row.secret ? dots : row.detail, .length = row.secret ? hidden.at : row.detail_length,
                   .placeholder = "", .keys = row.focused, .right = box.x + box.width);
    }
    else if (row.type == CLI_DB_PANE_ROW_CHOICE)
    {
        EMBED_CALL(gui_pane_field.choice_draw, GuiPaneFieldCfg, .pane = args, .rect = box, .text = row.detail,
                   .length = row.detail_length, .pointed = 0);
    }
}

// A press on the row `row`, on the button under the press where the row has buttons. The pane takes the keys where the
// CLI gives a field the keys. Nothing opens a file
static int database_press(const GuiPaneCfg *args)
{
    CliDbPaneRow row;
    unsigned int choice = CLI_PROMPT_NONE;
    if (EMBED_CALL(cli_db_pane.row, CliDbPaneCfg, .at = args->row, .row = &row))
    {
        const Rect rect = EMBED_CALL(gui_pane.row_rect, GuiPaneCfg, .pane_number = args->pane_number,
                                     .table = args->table, .frame = args->frame, .row = args->row);
        for (unsigned int at = 0u; at < row.prompt.choices; at += 1u)
        {
            const Rect button =
                EMBED_CALL(database_button, DatabaseCtx, .pane = args, .row = &row, .rect = rect, .which = at);
            choice = EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = button, .x = args->x, .y = args->y)
                         ? at
                         : choice;
        }
    }
    const int keys =
        EMBED_CALL(cli_db_pane_tree.press, CliDbPaneTreeCfg, .at = args->row, .choice = choice, .root = args->root);
    if (args->pane_number != 0u)
    {
        EMBED_CALL(gui_pane_record.keys_set, GuiPaneCfg, .pane_number = args->pane_number, .keys_on = keys);
    }
    return 0;
}

// the connections read again as the pane shows
static void database_read(const GuiPaneCfg *args)
{
    if (args->event == GUI_PANE_DISPLAYED)
    {
        EMBED_CALL(cli_db_pane.read, CliDbPaneCfg, .root = args->root);
    }
}

// text typed goes into the ask or the form's field that has the keys
static int database_text(const GuiPaneCfg *args)
{
    EMBED_CALL(cli_db_pane_input.type, CliDbPaneInputCfg, .text = args->text, .size = args->length);
    return 1;
}

// a key goes to the ask or the form, and Escape lets the keys go where neither takes it
static int database_key(const GuiPaneCfg *args)
{
    const int taken = EMBED_CALL(cli_db_pane_input.key, CliDbPaneInputCfg, .name = args->name, .root = args->root);
    if (!taken && cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 16ULL}))
    {
        EMBED_CALL(gui_pane_record.keys_set, GuiPaneCfg, .pane_number = args->pane_number, .keys_on = 0);
        return 1;
    }
    return taken;
}

// the menu of the row `row`, or of the pane past its rows
static int database_menu(const GuiPaneCfg *args)
{
    return EMBED_CALL(cli_db_pane_tree.menu, CliDbPaneTreeCfg, .at = args->row, .root = args->root);
}

// Return the text of the row `row` and put its byte count into `length_out`. Return EMBED_NULL if there is no such row.
static const char *database_row_text(const GuiPaneCfg *args)
{
    static CliDbPaneRow s_named;
    if (!EMBED_CALL(cli_db_pane.row, CliDbPaneCfg, .at = args->row, .row = &s_named))
    {
        *args->length_out = 0ULL;
        return EMBED_NULL;
    }
    *args->length_out = s_named.text_length;
    return s_named.text;
}

// Return the tool whose label is `name`. Return 0 if no tool has that label.
static unsigned int database_action_named(const GuiPaneCfg *args)
{
    for (unsigned int which = CLI_DB_PANE_FIRST_TOOL; which <= CLI_DB_PANE_LAST_TOOL; which += 1u)
    {
        unsigned long long length = 0ULL;
        int enabled = 0;
        const char *const label = EMBED_CALL(cli_db_pane_head.head_tool, CliDbPaneHeadCfg, .which = which,
                                             .length_out = &length, .enabled_out = &enabled);
        if ((label != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = label, .cap = 32ULL}))
        {
            return which;
        }
    }
    return 0u;
}

static const GuiPaneTable s_pane_table = {
    .row_text = database_row_text,
    .action_named = database_action_named,
    .tool = "database",
    .foot = 1,
    .title = database_title,
    .rows = database_rows,
    .head = database_head,
    .head_draw = database_head_draw,
    .head_hit = database_head_hit,
    .action = database_action,
    .row_draw = database_row_draw,
    .press = database_press,
    .read = database_read,
    .text = database_text,
    .key = database_key,
    .menu = database_menu,
};

const GuiPaneTable *gui_database_pane_table(void)
{
    return &s_pane_table;
}
