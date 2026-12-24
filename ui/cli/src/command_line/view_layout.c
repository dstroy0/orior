// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_layout.c: the tools, their docks, the icons of the strip and the items of the status bar. A command changes the
// state below and saves it as a setting. The settings read back into the same state as the view starts
#include "view_layout.h"

#include "view_panes.h"
#include "view_opens.h"
#include "view_settings.h"

#include "../../../../includes/command_line/command_line.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"

// the start of the setting of a tool's icon, and of a tool's dock. The name of the tool follows
#define LAYOUT_ICON_KEY "strip-icon."
#define LAYOUT_DOCK_KEY "tool-dock."
// the status bar's order, and the items that it hides, each as names with a space between
#define LAYOUT_ORDER_KEY "status.order"
#define LAYOUT_HIDDEN_KEY "status.hidden"
// the room of the names of the status bar's items
#define LAYOUT_NAMES (CLI_STATUS_ITEMS * 16u)

const Tool g_tools[] = {
    {"explorer", "folder", "tool.explorer", "edit-view", TOOL_TOP, 0, 1},
    {"search", "search", "tool.search", "search", TOOL_TOP, 0, 1},
    {"references", "references", "tool.references", "", TOOL_TOP, 0, 1},
    {"structure", "structure", "tool.structure", "", TOOL_TOP, 0, 1},
    {"commit", "commit", "tool.commit", "commit-view", TOOL_TOP, 0, 1},
    {"review", "review", "tool.review", "", TOOL_TOP, 0, 1},
    {"more", "more", "tool.more-tool-windows", "", TOOL_TOP, 1, 0},
    {"run", "run", "tool.run", "run-view", TOOL_FOOTER, 0, 0},
    {"debug", "debug", "tool.debug", "debug-view", TOOL_FOOTER, 0, 0},
    {"terminal", "terminal", "tool.terminal", "terminal-view", TOOL_FOOTER, 0, 0},
    {"profile", "profile", "tool.profile", "profile-view", TOOL_FOOTER, 0, 0},
    {"containers", "containers", "tool.containers", "containers-view", TOOL_FOOTER, 0, 0},
    {"database", "database", "tool.database", "database-view", TOOL_FOOTER, 0, 0},
    {"comms", "comms", "tool.comms", "comms-view", TOOL_FOOTER, 0, 0},
    {"plugins", "plugins", "tool.plugins", "", TOOL_FOOTER, 0, 0},
    {"problems", "problems", "tool.problems", "", TOOL_FOOTER, 0, 1},
    {"tests", "tests", "tool.tests", "", TOOL_FOOTER, 0, 1},
    {"git", "git", "tool.git", "", TOOL_FOOTER, 0, 1},
    {"runs", "runs", "tool.runs", "", TOOL_FOOTER, 0, 1},
};
const unsigned int g_tools_count = sizeof(g_tools) / sizeof(g_tools[0]);
_Static_assert(sizeof(g_tools) / sizeof(g_tools[0]) <= SIDE_MENU_TOOLS_MAX, "the side menu holds the view's tools");

// the names of the status bar's items, by their numbers
static const char *const s_status_names[CLI_STATUS_ITEMS] = {"lock",   "indentation", "encoding", "line-ends", "selection",
                                                             "cursor", "focus",       "memory",   "plugins"};

// the names of the docks, in the order of TOOL_DOCK_*
static const char *const s_dock_names[3] = {"left", "bottom", "right"};
_Static_assert((TOOL_DOCK_LEFT == 0u) && (TOOL_DOCK_BOTTOM == 1u) && (TOOL_DOCK_RIGHT == 2u),
               "the docks' names are in the order of the docks");

// The state. The dock of a tool is one more than its TOOL_DOCK_*, and 0 where no command or setting gave one
static struct
{
    unsigned char dock[SIDE_MENU_TOOLS_MAX];
    unsigned int hidden;
    CliStatusLayout status;
} s_layout = {.status = CLI_STATUS_LAYOUT_FIRST};

// the place of the first of the `count` `names` that reads `name`, or `count` where none does
static unsigned int layout_named(const char *const *names, unsigned int count, const char *name)
{
    unsigned int at = 0u;
    while ((at < count) && !cellul.eq(&(CatenaFinitaCfg){.src = names[at], .other = name, .cap = LABEL_MAX_LEN}))
    {
        at += 1u;
    }
    return at;
}

// a notice of the message `id`. The result is 0, as the command that asks for it refuses
static int layout_refused(const char *id)
{
    notice_post(&(NoticesCfg){.text = command_line_message(id), .failed = 1});
    return 0;
}

// the setting of the tool `at`, its key `start` and the tool's name, saved as `value`
static void layout_saved(const char *start, unsigned int at, const char *value)
{
    char key[NAME_MAX_LEN];
    VerbaLinea line = {key, sizeof(key), 0ULL};
    mmgr_line_put(&line, start);
    mmgr_line_put(&line, g_tools[at].name);
    // the start and a tool's name fit in a name
    (void)mmgr_line_finish(&line);
    EMBED_CALL(cli_view_settings.save, CliViewSettingsCfg, .key = key, .value = value);
}

void cli_view_layout_begin(void)
{
    memor.set(&(MemoriaCfg){.dst = s_layout.dock, .val = 0, .bytes = sizeof(s_layout.dock)});
    s_layout.hidden = 0u;
}

unsigned int cli_view_layout_tool(const CliViewLayoutCfg *args)
{
    unsigned int at = 0u;
    while ((at < g_tools_count) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = g_tools[at].name, .other = args->name, .cap = LABEL_MAX_LEN}))
    {
        at += 1u;
    }
    return at;
}

unsigned int cli_view_layout_dock(const CliViewLayoutCfg *args)
{
    if (args->at >= g_tools_count)
    {
        return TOOL_DOCK_BOTTOM;
    }
    if (s_layout.dock[args->at] != 0u)
    {
        return (unsigned int)s_layout.dock[args->at] - 1u;
    }
    return g_tools[args->at].side ? TOOL_DOCK_LEFT : TOOL_DOCK_BOTTOM;
}

unsigned int cli_view_layout_hidden(void)
{
    return s_layout.hidden;
}

const CliStatusLayout *cli_view_layout_status(void)
{
    return &s_layout.status;
}

int cli_view_layout_setting(const CliViewLayoutCfg *args)
{
    if (cellul.starts(&(CatenaFinitaCfg){.src = args->key, .other = LAYOUT_ICON_KEY, .cap = NAME_MAX_LEN}))
    {
        // a name that no tool has changes nothing
        const unsigned int at =
            EMBED_CALL(cli_view_layout.tool, CliViewLayoutCfg, .name = args->key + sizeof(LAYOUT_ICON_KEY) - 1u);
        const unsigned int bit = (at < g_tools_count) ? (1u << at) : 0u;
        const int on = cellul.eq(&(CatenaFinitaCfg){.src = args->value, .other = "true", .cap = LABEL_MAX_LEN});
        s_layout.hidden = on ? (s_layout.hidden & ~bit) : (s_layout.hidden | bit);
        return 1;
    }
    if (cellul.starts(&(CatenaFinitaCfg){.src = args->key, .other = LAYOUT_DOCK_KEY, .cap = NAME_MAX_LEN}))
    {
        // a word that names no dock gives the tool its own dock back
        const unsigned int at =
            EMBED_CALL(cli_view_layout.tool, CliViewLayoutCfg, .name = args->key + sizeof(LAYOUT_DOCK_KEY) - 1u);
        const unsigned int dock = layout_named(s_dock_names, 3u, args->value);
        if (at < g_tools_count)
        {
            // a dock is below 3, and one more than it fits in a byte
            s_layout.dock[at] = (dock < 3u) ? (unsigned char)(dock + 1u) : 0u;
        }
        return 1;
    }
    return 0;
}

// The numbers of the items that `names` lists with a space between two of them, into `out`. A name of no item and a
// name for the second time pass. The result is their count, and the bits of the items go into `seen`
static unsigned int layout_items(const char *names, unsigned char out[CLI_STATUS_ITEMS], unsigned int *seen)
{
    const unsigned int size = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = names, .cap = LAYOUT_NAMES});
    unsigned int count = 0u;
    *seen = 0u;
    for (unsigned int from = 0u; from < size;)
    {
        const unsigned int to = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                                         .text = names, .at = from, .size = size, .set = " ");
        char name[LAYOUT_NAMES + 1u];
        memor.cpy(&(MemoriaCfg){.dst = name, .src = names + from, .bytes = to - from});
        name[to - from] = '\0';
        const unsigned int item = layout_named(s_status_names, CLI_STATUS_ITEMS, name);
        if ((item < CLI_STATUS_ITEMS) && ((*seen & (1u << item)) == 0u))
        {
            // an item's number is below CLI_STATUS_ITEMS, which a byte holds
            out[count] = (unsigned char)item;
            count += 1u;
            *seen |= 1u << item;
        }
        from = to + 1u;
    }
    return count;
}

// The items that the order names go first, and the items that it does not name follow in the order of their numbers.
// An order that names no item leaves the order as it is
void cli_view_layout_status_read(const CliViewLayoutCfg *args)
{
    char text[LAYOUT_NAMES];
    CliStatusLayout read = {{0u}, 0u};
    unsigned int seen = 0u;
    const char *const order = state_entry_value(&(StateEntryCfg){
        .entries = args->entries, .key = LAYOUT_ORDER_KEY, .out = text, .capacity = sizeof(text)});
    unsigned int placed = (order != NULL) ? layout_items(order, read.order, &seen) : 0u;
    if (placed != 0u)
    {
        for (unsigned int item = 0u; item < CLI_STATUS_ITEMS; item += 1u)
        {
            if ((seen & (1u << item)) == 0u)
            {
                read.order[placed] = (unsigned char)item;
                placed += 1u;
            }
        }
        memor.cpy(&(MemoriaCfg){.dst = s_layout.status.order, .src = read.order, .bytes = sizeof(read.order)});
    }
    const char *const hidden = state_entry_value(&(StateEntryCfg){
        .entries = args->entries, .key = LAYOUT_HIDDEN_KEY, .out = text, .capacity = sizeof(text)});
    s_layout.status.hidden = 0u;
    if (hidden != NULL)
    {
        (void)layout_items(hidden, read.order, &s_layout.status.hidden);
    }
}

// the status bar's layout saved as its two settings, each taken out where it is as the bar starts
static void layout_status_saved(void)
{
    char order[LAYOUT_NAMES];
    char hidden[LAYOUT_NAMES];
    VerbaLinea order_line = {order, sizeof(order), 0ULL};
    VerbaLinea hidden_line = {hidden, sizeof(hidden), 0ULL};
    int first = 1;
    for (unsigned int at = 0u; at < CLI_STATUS_ITEMS; at += 1u)
    {
        mmgr_line_put(&order_line, (at != 0u) ? " " : "");
        mmgr_line_put(&order_line, s_status_names[s_layout.status.order[at]]);
        first = first && (s_layout.status.order[at] == at);
        if ((s_layout.status.hidden & (1u << at)) != 0u)
        {
            mmgr_line_put(&hidden_line, (hidden_line.at != 0ULL) ? " " : "");
            mmgr_line_put(&hidden_line, s_status_names[at]);
        }
    }
    (void)mmgr_line_finish(&order_line);
    (void)mmgr_line_finish(&hidden_line);
    EMBED_CALL(cli_view_settings.save, CliViewSettingsCfg, .key = LAYOUT_ORDER_KEY,
               .value = first ? NULL : order);
    EMBED_CALL(cli_view_settings.save, CliViewSettingsCfg, .key = LAYOUT_HIDDEN_KEY,
               .value = (s_layout.status.hidden != 0u) ? hidden : NULL);
}

// the status bar as it starts
static int layout_status_reset(const CliViewCommandsCfg *args)
{
    (void)args;
    const CliStatusLayout first = CLI_STATUS_LAYOUT_FIRST;
    s_layout.status = first;
    layout_status_saved();
    return 1;
}

// the item of the status bar that the first word names, shown or hidden by the second word
static int layout_status_show(const CliViewCommandsCfg *args)
{
    const unsigned int item =
        (args->count != 0u) ? layout_named(s_status_names, CLI_STATUS_ITEMS, args->words[0]) : CLI_STATUS_ITEMS;
    if (item == CLI_STATUS_ITEMS)
    {
        return layout_refused("status.item-needed");
    }
    const unsigned int bit = 1u << item;
    const int on = EMBED_CALL(cli_view_commands.switched, CliViewCommandsCfg, .words = args->words + 1,
                              .count = args->count - 1u, .on = (s_layout.status.hidden & bit) == 0u);
    s_layout.status.hidden = on ? (s_layout.status.hidden & ~bit) : (s_layout.status.hidden | bit);
    layout_status_saved();
    return 1;
}

// The item of the status bar that the first word names, moved a place. The second word says left or right. A place
// further to the left is a place further from the right end
static int layout_status_move(const CliViewCommandsCfg *args)
{
    static const char *const s_ways[2] = {"left", "right"};
    const unsigned int item =
        (args->count != 0u) ? layout_named(s_status_names, CLI_STATUS_ITEMS, args->words[0]) : CLI_STATUS_ITEMS;
    if (item == CLI_STATUS_ITEMS)
    {
        return layout_refused("status.item-needed");
    }
    const unsigned int way = (args->count > 1u) ? layout_named(s_ways, 2u, args->words[1]) : 2u;
    if (way == 2u)
    {
        return layout_refused("status.side-needed");
    }
    unsigned char *const order = s_layout.status.order;
    unsigned int at = 0u;
    while ((at + 1u < CLI_STATUS_ITEMS) && (order[at] != item))
    {
        at += 1u;
    }
    const unsigned int to = (way == 0u) ? at + 1u : ((at > 0u) ? at - 1u : at);
    if ((to < CLI_STATUS_ITEMS) && (to != at))
    {
        const unsigned char moved = order[to];
        order[to] = order[at];
        order[at] = moved;
        layout_status_saved();
    }
    return 1;
}

// The icon of the tool that the first word names, in the strip or not by the second word. Each tool's icon is a
// setting of its own
static int layout_strip_icon(const CliViewCommandsCfg *args)
{
    if (args->count == 0u)
    {
        return cli_view_commands_ask(args);
    }
    const unsigned int at = EMBED_CALL(cli_view_layout.tool, CliViewLayoutCfg, .name = args->words[0]);
    if (at == g_tools_count)
    {
        return layout_refused("view.tool-window-needed");
    }
    const unsigned int bit = 1u << at;
    const int shown = EMBED_CALL(cli_view_commands.switched, CliViewCommandsCfg, .words = args->words + 1,
                                 .count = args->count - 1u, .on = (s_layout.hidden & bit) == 0u);
    s_layout.hidden = shown ? (s_layout.hidden & ~bit) : (s_layout.hidden | bit);
    layout_saved(LAYOUT_ICON_KEY, at, shown ? "true" : "false");
    return 1;
}

// The pane of the tool that the first word names, docked at the left, the right or the bottom by the second word. The
// terminal and the menu of the other tools have no pane that docks. Each tool's dock is a setting of its own
static int layout_tool_dock(const CliViewCommandsCfg *args)
{
    if (args->count == 0u)
    {
        return cli_view_commands_ask(args);
    }
    const unsigned int at = EMBED_CALL(cli_view_layout.tool, CliViewLayoutCfg, .name = args->words[0]);
    if ((at == g_tools_count) || g_tools[at].menu ||
        cellul.eq(&(CatenaFinitaCfg){.src = g_tools[at].name, .other = "terminal", .cap = LABEL_MAX_LEN}))
    {
        return layout_refused("view.tool-window-needed");
    }
    const unsigned int dock = (args->count > 1u) ? layout_named(s_dock_names, 3u, args->words[1]) : 3u;
    if (dock == 3u)
    {
        return cli_view_commands_ask(args);
    }
    // a dock is below 3, and one more than it fits in a byte
    s_layout.dock[at] = (unsigned char)(dock + 1u);
    layout_saved(LAYOUT_DOCK_KEY, at, s_dock_names[dock]);
    // a pane on display follows its dock
    cli_view_panes_docked();
    return 1;
}

int cli_view_layout_command(const CliViewCommandsCfg *args)
{
    static const struct
    {
        const char *name;
        int (*run)(const CliViewCommandsCfg *args);
    } s_commands[] = {
        {"status-move", layout_status_move}, {"status-reset", layout_status_reset}, {"status-show", layout_status_show},
        {"strip-icon", layout_strip_icon},   {"tool-dock", layout_tool_dock},
    };
    for (unsigned int at = 0u; at < sizeof(s_commands) / sizeof(s_commands[0]); at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_commands[at].name, .cap = LABEL_MAX_LEN}))
        {
            *args->ran_out = s_commands[at].run(args);
            return 1;
        }
    }
    return cli_view_opens_command(args);
}
