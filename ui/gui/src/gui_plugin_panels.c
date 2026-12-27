// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_plugin_panels.c: the Plugins pane in the panel at the work's foot. That is its head's choices of the panels, and
// the tabs and the actions of the panel on display. Also its rows as the CLI keeps them, each drawn from the plugin's
// texts. The presses go to the CLI, which sends each command to its plugin. The typed text and the keys go to the CLI
// while a field has the keys
#include "plugin_panels.h"

#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/text/text.h"
#include "../../cli/src/command_line/pane_commands.h"
#include "../../cli/src/scripts/scripts.h"

_Static_assert(GUI_PLUGIN_PANELS_CHOOSE + CLI_SCRIPTS_PANELS <= GUI_PLUGIN_PANELS_TAB,
               "the panels' choices come before the tabs");
_Static_assert(GUI_PLUGIN_PANELS_TAB + CLI_SCRIPTS_PANEL_PARTS <= GUI_PLUGIN_PANELS_ACTION,
               "the tabs come before the actions");

// the head's rows: the choices of the panels, the tabs, and the actions
#define PLUGIN_PANELS_LINE_CHOICES 0u
#define PLUGIN_PANELS_LINE_TABS 1u
#define PLUGIN_PANELS_LINE_ACTIONS 2u

typedef struct
{
    const GuiPaneCfg *pane;
    unsigned int line;
    unsigned int place;
    unsigned int count;
    CliScriptsPanelPart *parts;
    int actions;
} PluginPanelsPartCtx;

// the tabs of the panel on display, or its actions where `actions`, into `parts`: their count
EMBED_INLINE unsigned int plugin_panels_parts(const PluginPanelsPartCtx *args)
{
    return EMBED_CALL(cli_scripts_panels.parts, CliScriptsPanelsCfg, .on = args->actions, .parts_out = args->parts);
}

// the head's row of `line`, below the rows before it that show
EMBED_INLINE int plugin_panels_line_y(const PluginPanelsPartCtx *args)
{
    CliScriptsPanelPart parts[CLI_SCRIPTS_PANEL_PARTS];
    const int choice = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args->pane, .x = GUI_PANE_CHOICE);
    int lines = (args->line > PLUGIN_PANELS_LINE_CHOICES) ? 1 : 0;
    lines += ((args->line > PLUGIN_PANELS_LINE_TABS) &&
              (EMBED_CALL(plugin_panels_parts, PluginPanelsPartCtx, .parts = parts) != 0u))
                 ? 1
                 : 0;
    return args->pane->rect.y + (lines * choice);
}

// the rectangle of the place `place` of `count` places, each an equal share of the head's row of `line`
EMBED_INLINE Rect plugin_panels_cell_rect(const PluginPanelsPartCtx *args)
{
    const Rect rect = args->pane->rect;
    // the places are few, far inside an int
    const int count = (int)args->count;
    const int share = (count > 0) ? rect.width / count : rect.width;
    // the place is under the count, far inside an int
    const int place = (int)args->place;
    return (Rect){rect.x + (place * share),
                  EMBED_CALL(plugin_panels_line_y, PluginPanelsPartCtx, .pane = args->pane, .line = args->line),
                  (args->place + 1u == args->count) ? rect.width - (place * share) : share,
                  EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args->pane, .x = GUI_PANE_CHOICE)};
}

static unsigned int plugin_panels_rows(const GuiPaneCfg *args)
{
    (void)args;
    return cli_scripts_panels_rows();
}

// the head: the choices' row, then a row of the tabs and a row of the actions where the panel on display has them
static int plugin_panels_head(const GuiPaneCfg *args)
{
    (void)args;
    CliScriptsPanelPart parts[CLI_SCRIPTS_PANEL_PARTS];
    const int tabs = EMBED_CALL(plugin_panels_parts, PluginPanelsPartCtx, .parts = parts) != 0u;
    const int actions = EMBED_CALL(plugin_panels_parts, PluginPanelsPartCtx, .parts = parts, .actions = 1) != 0u;
    return GUI_PANE_CHOICE * (1 + tabs + actions);
}

// the parts of the head's row of `line` drawn as choices, from the action `first`. The draw lights a tab that the
// plugin chose, and a part where the pointer is on it
static void plugin_panels_parts_draw(const GuiPaneCfg *args, unsigned int line, unsigned int first,
                                     const CliScriptsPanelPart *parts, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(gui_pane_field.choice_draw, GuiPaneFieldCfg, .pane = args,
                   .rect = EMBED_CALL(plugin_panels_cell_rect, PluginPanelsPartCtx, .pane = args, .line = line,
                                      .place = at, .count = count),
                   .text = parts[at].label,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = parts[at].label, .cap = CLI_SCRIPTS_PANEL_LABEL}),
                   .pointed =
                       parts[at].chosen ||
                       (EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = args->pane_number)->action ==
                        first + at));
    }
}

// the head drawn: a choice for each panel by its title, the panel on display lit. Under them the tabs of the panel on
// display, and its actions
static void plugin_panels_head_draw(const GuiPaneCfg *args)
{
    const unsigned int count = cli_scripts_panels_count();
    const unsigned int displayed = cli_scripts_panels_displayed();
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        char title[CLI_SCRIPTS_PANEL_TITLE];
        if (!EMBED_CALL(cli_scripts_panels.title, CliScriptsPanelsCfg, .at = at, .title_out = title))
        {
            break;
        }
        EMBED_CALL(gui_pane_field.choice_draw, GuiPaneFieldCfg, .pane = args,
                   .rect = EMBED_CALL(plugin_panels_cell_rect, PluginPanelsPartCtx, .pane = args,
                                      .line = PLUGIN_PANELS_LINE_CHOICES, .place = at, .count = count),
                   .text = title, .length = cellul.len(&(CatenaFinitaCfg){.src = title, .cap = EMBED_SIZEOF(title)}),
                   .pointed =
                       (displayed == at) ||
                       (EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = args->pane_number)->action ==
                        GUI_PLUGIN_PANELS_CHOOSE + at));
    }
    CliScriptsPanelPart parts[CLI_SCRIPTS_PANEL_PARTS];
    const unsigned int tabs = EMBED_CALL(plugin_panels_parts, PluginPanelsPartCtx, .parts = parts);
    plugin_panels_parts_draw(args, PLUGIN_PANELS_LINE_TABS, GUI_PLUGIN_PANELS_TAB, parts, tabs);
    const unsigned int actions = EMBED_CALL(plugin_panels_parts, PluginPanelsPartCtx, .parts = parts, .actions = 1);
    plugin_panels_parts_draw(args, PLUGIN_PANELS_LINE_ACTIONS, GUI_PLUGIN_PANELS_ACTION, parts, actions);
}

// the place of `count` places of the head's row of `line` at x, y, `count` for none
static unsigned int plugin_panels_place_hit(const GuiPaneCfg *args, unsigned int line, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                       .rect = EMBED_CALL(plugin_panels_cell_rect, PluginPanelsPartCtx, .pane = args, .line = line,
                                          .place = at, .count = count),
                       .x = args->x, .y = args->y))
        {
            return at;
        }
    }
    return count;
}

// the action at x, y: a panel's choice, a tab or an action, 0 for none
static unsigned int plugin_panels_head_hit(const GuiPaneCfg *args)
{
    const unsigned int count = cli_scripts_panels_count();
    const unsigned int panel = plugin_panels_place_hit(args, PLUGIN_PANELS_LINE_CHOICES, count);
    if (panel < count)
    {
        return GUI_PLUGIN_PANELS_CHOOSE + panel;
    }
    CliScriptsPanelPart parts[CLI_SCRIPTS_PANEL_PARTS];
    const unsigned int tabs = EMBED_CALL(plugin_panels_parts, PluginPanelsPartCtx, .parts = parts);
    const unsigned int tab = plugin_panels_place_hit(args, PLUGIN_PANELS_LINE_TABS, tabs);
    if (tab < tabs)
    {
        return GUI_PLUGIN_PANELS_TAB + tab;
    }
    const unsigned int actions = EMBED_CALL(plugin_panels_parts, PluginPanelsPartCtx, .parts = parts, .actions = 1);
    const unsigned int action = plugin_panels_place_hit(args, PLUGIN_PANELS_LINE_ACTIONS, actions);
    return (action < actions) ? GUI_PLUGIN_PANELS_ACTION + action : 0u;
}

// A kind of the actions of the head: its first action, and the kind that the CLI has a command for. The word of the
// command is the number of the action
typedef struct
{
    unsigned int first;
    unsigned int which;
} PluginPanelsCommand;

// the kinds from the last first, so that the first kind whose first is no more than an action holds it
static const PluginPanelsCommand s_plugin_panels_commands[] = {
    {GUI_PLUGIN_PANELS_ACTION, CLI_PANE_PANELS_ACTION},
    {GUI_PLUGIN_PANELS_TAB, CLI_PANE_PANELS_TAB},
    {GUI_PLUGIN_PANELS_CHOOSE, CLI_PANE_PANELS_VIEW},
};
#define PLUGIN_PANELS_COMMANDS (EMBED_SIZEOF(s_plugin_panels_commands) / EMBED_SIZEOF(s_plugin_panels_commands[0]))

// An action taken: a panel's choice, a tab or an action runs its command through the window with its number. The
// window runs every command
static void plugin_panels_action(const GuiPaneCfg *args)
{
    for (unsigned int at = 0u; at < PLUGIN_PANELS_COMMANDS; at += 1u)
    {
        if (args->which >= s_plugin_panels_commands[at].first)
        {
            char number_text[16];
            VerbaLinea number = {number_text, EMBED_SIZEOF(number_text), 0ULL};
            mmgr_line_decimal(&number, (unsigned long long)(args->which - s_plugin_panels_commands[at].first), 1u);
            if ((mmgr_line_finish(&number) != 0ULL) && (args->command_run != EMBED_NULL))
            {
                const char *const words[1] = {number_text};
                (void)args->command_run(args->context,
                                        EMBED_CALL(cli_pane_commands.panels, CliPaneCommandsCfg,
                                                   .which = s_plugin_panels_commands[at].which),
                                        words, 1u);
            }
            return;
        }
    }
}

// A field's row, as database.c draws a form's field: its status as its label, and a box of its text after the label.
// A secret field shows a star for each character. The caret shows where the field has the keys and the pane has them
static void plugin_panels_field_draw(const GuiPaneCfg *args, const CliScriptsPanelRow *row)
{
    const Rect rect = args->rect;
    const int pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = TREE_ROW_PAD);
    const int left = rect.x + pad;
    const int column = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_PLUGIN_PANELS_LABEL);
    (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .clipped = 1, .face = FACE_HEAD,
                     .size = TREE_ROW_TEXT, .x_f32 = (float)left, .text = row->status,
                     .length = cellul.len(&(CatenaFinitaCfg){.src = row->status, .cap = EMBED_SIZEOF(row->status)}),
                     .color = args->palette->text_2, .clip = (Rect){left, rect.y, column, rect.height});
    const int value = left + column;
    const Rect box = {value, rect.y + 1, rect.x + rect.width - pad - value, rect.height - 2};
    const unsigned long long length =
        cellul.len(&(CatenaFinitaCfg){.src = row->detail, .cap = EMBED_SIZEOF(row->detail)});
    // a secret field shows a star a character
    char stars[CLI_SCRIPTS_PANEL_DETAIL];
    VerbaLinea hidden = {stars, EMBED_SIZEOF(stars), 0ULL};
    const unsigned long long characters =
        row->secret ? EMBED_CALL(text_size_byte.characters, TextSizeByteCfg, .text = row->detail, .size = length)
                    : 0ULL;
    for (unsigned long long at = 0ULL; at < characters; at += 1ULL)
    {
        mmgr_line_ch(&hidden, '*');
    }
    (void)mmgr_line_finish(&hidden);
    EMBED_CALL(gui_pane_field.field_draw, GuiPaneFieldCfg, .pane = args, .rect = box,
               .text = row->secret ? stars : row->detail, .length = row->secret ? hidden.at : length, .placeholder = "",
               .keys = row->focused &&
                       EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = args->pane_number)->keys,
               .right = box.x + box.width);
}

// An item's row: its dot, in the error's color where it failed and in signal where it did not. Also its name, its
// status in a quieter color, and its detail quieter still. A heading's row has its name and its status, quieter. A
// field's row has its label and its box
static void plugin_panels_row_draw(const GuiPaneCfg *args)
{
    CliScriptsPanelRow row;
    if (!EMBED_CALL(cli_scripts_panels.row, CliScriptsPanelsCfg, .at = args->row, .row_out = &row))
    {
        return;
    }
    if (row.type == CLI_SCRIPTS_ROW_FIELD)
    {
        plugin_panels_field_draw(args, &row);
        return;
    }
    const Palette *const palette = args->palette;
    const Rect rect = args->rect;
    const int gap = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_PLUGIN_PANELS_GAP);
    int x = rect.x + EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = TREE_ROW_PAD);
    Color name_color = palette->text_2;
    Color status_color = palette->text_3;
    if (row.type == CLI_SCRIPTS_ROW_ITEM)
    {
        const int dot = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_PLUGIN_PANELS_DOT);
        const Color dot_color = row.failed ? palette->error : palette->signal;
        EMBED_CALL(gui_pane_field.box_draw, GuiPaneFieldCfg, .pane = args,
                   .rect = (Rect){x, rect.y + ((rect.height - dot) / 2), dot, dot}, .radius = GUI_PLUGIN_PANELS_DOT / 2,
                   .color = dot_color, .inside = dot_color);
        x += dot + EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_PLUGIN_PANELS_DOT_GAP);
        name_color = palette->text;
        status_color = palette->text_2;
    }
    const float after_name = EMBED_CALL(
        gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_HEAD, .size = TREE_ROW_TEXT,
        .x_f32 = (float)x, .text = row.name,
        .length = cellul.len(&(CatenaFinitaCfg){.src = row.name, .cap = EMBED_SIZEOF(row.name)}), .color = name_color);
    const float after_status =
        EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_HEAD, .size = TREE_ROW_TEXT,
                   .x_f32 = after_name + (float)gap, .text = row.status,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = row.status, .cap = EMBED_SIZEOF(row.status)}),
                   .color = status_color);
    const unsigned long long detail =
        cellul.len(&(CatenaFinitaCfg){.src = row.detail, .cap = EMBED_SIZEOF(row.detail)});
    if (detail != 0ULL)
    {
        (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_HEAD,
                         .size = TREE_ROW_TEXT, .x_f32 = after_status + (float)gap, .text = row.detail,
                         .length = detail, .color = palette->text_3);
    }
}

// no row is current
static int plugin_panels_current(const GuiPaneCfg *args)
{
    (void)args;
    return GUI_PANE_NONE;
}

// A press on a row sends its command to its plugin. The pane takes the keys where the press gives a field the keys, as
// database.c takes them. Nothing opens a file
static int plugin_panels_press(const GuiPaneCfg *args)
{
    int keys = 0;
    (void)EMBED_CALL(cli_scripts_panels.press, CliScriptsPanelsCfg, .at = args->row, .source = CLI_SCRIPTS_PRESS_ROW,
                     .keys_out = &keys);
    if (args->pane_number != 0u)
    {
        EMBED_CALL(gui_pane_record.keys_set, GuiPaneCfg, .pane_number = args->pane_number, .keys_on = keys);
    }
    return 0;
}

// text typed goes into the field that has the keys
static int plugin_panels_text(const GuiPaneCfg *args)
{
    EMBED_CALL(cli_scripts_panels.type, CliScriptsPanelsCfg, .text = args->text, .size = args->length);
    return 1;
}

// a key goes to the field that has the keys, and Escape lets the keys go where the field does not take it
static int plugin_panels_key(const GuiPaneCfg *args)
{
    const int taken = EMBED_CALL(cli_scripts_panels.key, CliScriptsPanelsCfg, .name = args->name);
    if (!taken && cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 16ULL}))
    {
        EMBED_CALL(gui_pane_record.keys_set, GuiPaneCfg, .pane_number = args->pane_number, .keys_on = 0);
        return 1;
    }
    return taken;
}

// Return the name of the row `row` and put its byte count into `length_out`. Return EMBED_NULL if there is no such row.
static const char *plugin_panels_row_text(const GuiPaneCfg *args)
{
    static CliScriptsPanelRow s_named;
    if (!EMBED_CALL(cli_scripts_panels.row, CliScriptsPanelsCfg, .at = args->row, .row_out = &s_named))
    {
        *args->length_out = 0ULL;
        return EMBED_NULL;
    }
    *args->length_out = cellul.len(&(CatenaFinitaCfg){.src = s_named.name, .cap = EMBED_SIZEOF(s_named.name)});
    return s_named.name;
}

// Return the choice of the panel whose title is `name`. Return 0 if no panel has that title.
static unsigned int plugin_panels_action_named(const GuiPaneCfg *args)
{
    const unsigned int count = cli_scripts_panels_count();
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        char title[CLI_SCRIPTS_PANEL_TITLE];
        if (EMBED_CALL(cli_scripts_panels.title, CliScriptsPanelsCfg, .at = at, .title_out = title) &&
            cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = title, .cap = EMBED_SIZEOF(title)}))
        {
            return GUI_PLUGIN_PANELS_CHOOSE + at;
        }
    }
    return 0u;
}

static const GuiPaneTable s_pane_table = {
    .row_text = plugin_panels_row_text,
    .action_named = plugin_panels_action_named,
    .tool = "plugins",
    .foot = 1,
    .rows = plugin_panels_rows,
    .head = plugin_panels_head,
    .head_draw = plugin_panels_head_draw,
    .head_hit = plugin_panels_head_hit,
    .action = plugin_panels_action,
    .row_draw = plugin_panels_row_draw,
    .current = plugin_panels_current,
    .press = plugin_panels_press,
    .text = plugin_panels_text,
    .key = plugin_panels_key,
};

const GuiPaneTable *gui_plugin_panels_pane_table(void)
{
    return &s_pane_table;
}
