// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_commands.c: the commands of the debugger. Those that start a session are rows of one table, each with its
// function. The Debug pane knows its steps and its own commands, and gets each name that the table does not have
#include "debug_commands.h"

#include "project_commands.h"
#include "view_panes.h"

#include "../debug/breakpoints.h"

#include "../../../../includes/develop/debug/debug.h"
#include "../../../../includes/develop/debug/debug_pane.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"

// the most texts of the Debug pane's options, its exceptions and the patterns that a step skips. Then the bytes of a
// list of the sessions or of the machine's processes
#define DEBUG_OPTION_TEXTS 48u
#define DEBUG_LISTED (1ULL << 20u)

// the session of Debug File with Its C that the step follows, 0 for none
static unsigned long long s_followed;
// whether the processes wait as the rows of a menu
static int s_menu;

// One start of a session. `start` is its JSON object. `below` is 1 where the session attaches below one that the
// reader began, and Restart does not start it again. `session` gets the number of the session, 0 for none
typedef struct
{
    const char *start;
    int below;
    unsigned long long session;
} DebugBegin;

// a list of the debugger as JSON: the cell of its text, its nodes, and its root, JSON_NONE where it does not read
typedef struct
{
    char *text;
    Json json;
    unsigned int root;
} DebugListed;

static int debug_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

// the message `id` as the notice of a refusal. Always 0
static int debug_refused(const char *id)
{
    notice_post(&(NoticesCfg){.text = command_line_message(id), .failed = 1});
    return 0;
}

// the question for the words of the command, which keeps the word that it has
static int debug_asked(const CliViewCommandsCfg *args)
{
    return EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name,
                      .given = (args->count != 0u) ? args->words[0] : NULL);
}

// the Debug pane shown at the foot, with its view `view` on display
static void debug_shown(unsigned int view)
{
    cli_view_panes_footed("debug");
    EMBED_CALL(debug_pane_view.view_set, DebugPaneViewCfg, .view = view);
}

// the text `text` of at most `cap` bytes, in quotes as JSON has it, after `out`
static void debug_quoted(VerbaLinea *out, const char *text, unsigned long long cap)
{
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = text,
               .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = cap}));
}

static unsigned int debug_member(const Json *json, unsigned int object, const char *name)
{
    return EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = object,
                      .name = name);
}

// the member `name` of the object `object` as a whole number, 0 where it is no number
static unsigned long long debug_number(const Json *json, unsigned int object, const char *name)
{
    const unsigned int member = debug_member(json, object, name);
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = member,
                    .type = CFG_JSON_NUMBER))
    {
        return 0ULL;
    }
    return cellul.to_ulong(&(TransfiguroCfg){.src = json->text + json->node[member].text});
}

// The JSON `text` read into `json`, whose nodes are the caller's to give back. Its root, or JSON_NONE
static unsigned int debug_json_read(Json *json, const char *text, unsigned long long length, VerbaLinea *err_msg)
{
    return EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = json, .text = text,
                      .size = length, .nodes_more = 0u, .text_more = 0ULL, .err_msg = err_msg, .owner = g_debug_owner);
}

// What `list` writes, read as JSON. 1, or 0 where the pool has no cell for its text. debug_list_released gives its
// cells back
static int debug_list_read(void (*list)(const DebugOutErrMsgIdStepCfg *args), DebugListed *listed)
{
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &listed->json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    listed->root = JSON_NONE;
    listed->text = g_platform_guard->temporary_buf_alloc(DEBUG_LISTED, g_debug_owner);
    if (listed->text == NULL)
    {
        return 0;
    }
    VerbaLinea out = {listed->text, DEBUG_LISTED, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    list(&(DebugOutErrMsgIdStepCfg){.out = &out, .err_msg = &err_msg});
    if (mmgr_line_ok(&out))
    {
        listed->root = debug_json_read(&listed->json, listed->text, out.at, &err_msg);
    }
    return 1;
}

static void debug_list_released(DebugListed *listed)
{
    g_platform_guard->buf_release(listed->json.node, g_debug_owner);
    g_platform_guard->buf_release(listed->text, g_debug_owner);
}

// the object at `at` of the list, JSON_NONE past its end
static unsigned int debug_listed_at(const DebugListed *listed, unsigned int at)
{
    return (listed->root == JSON_NONE) ? JSON_NONE
                                       : EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                    .json_read = &listed->json, .array = listed->root, .index = at);
}

// The request of `begin` started: its start, with the options of the tree around it. The session stops at the
// breakpoints of the tree and sends its events to the Debug pane. 1, or 0 with why not in `err_msg`
static int debug_requested(DebugBegin *begin, const char *text, unsigned long long length, VerbaLinea *err_msg)
{
    // what the session is, its number first. A long list of its filters cuts off its end, which this call does not read
    char started[ERR_MSG_MAX_LEN];
    VerbaLinea out = {started, sizeof(started), 0ULL};
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    const unsigned int root = debug_json_read(&json, text, length, err_msg);
    const char *const tree = command_line_root();
    const int begun =
        (root != JSON_NONE) &&
        EMBED_CALL(debug_root.start, DebugRootCfg, .root = tree, .json = &json,
                   .start = debug_member(&json, root, "start"), .options = debug_member(&json, root, "options"),
                   .sink = EMBED_CALL(debug_pane_view.sink, DebugPaneViewCfg, .root = tree), .out = &out,
                   .err_msg = err_msg);
    g_platform_guard->buf_release(json.node, g_debug_owner);
    // the number of the session follows `{"id":`, the first member that its record writes
    if (begun && (out.at > 6ULL))
    {
        started[(out.at < sizeof(started)) ? out.at : (sizeof(started) - 1u)] = '\0';
        begin->session = cellul.to_ulong(&(TransfiguroCfg){.src = started + 6});
    }
    return begun;
}

// The session of `begin` started, and the Debug pane shown. 1, or 0 with a notice that tells why not
static int debug_begun(DebugBegin *begin)
{
    // the JSON of the breakpoints, the start and the options around them. A quote can double each text
    const unsigned long long one =
        (2ULL * (PATH_MAX_LEN + CLI_BREAKPOINT_CONDITION + CLI_BREAKPOINT_HITS + CLI_BREAKPOINT_LOG)) + 96ULL;
    const unsigned long long options = 2ULL * DEBUG_OPTION_TEXTS * (NAME_MAX_LEN + 3u);
    const unsigned long long bytes = ((unsigned long long)cli_breakpoints_count() * one) +
                                     cellul.len(&(CatenaFinitaCfg){.src = begin->start, .cap = ERR_MSG_MAX_LEN}) +
                                     options + 256ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_debug_owner);
    if (text == NULL)
    {
        return debug_refused("debug.no-memory");
    }
    VerbaLinea request = {text, bytes, 0ULL};
    mmgr_line_put(&request, "{\"start\":");
    mmgr_line_put(&request, begin->start);
    mmgr_line_put(&request, ",\"options\":{\"breakpoints\":");
    EMBED_CALL(cli_breakpoints.json, CliBreakpointsCfg, .out = &request);
    EMBED_CALL(debug_pane_commands.options, DebugPaneCommandCfg, .out = &request);
    mmgr_line_put(&request, "}}");
    const unsigned long long length = mmgr_line_finish(&request);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int begun = (length != 0ULL) && debug_requested(begin, text, length, &err_msg);
    g_platform_guard->buf_release(text, g_debug_owner);
    if (!begun)
    {
        const char *const known =
            (mmgr_line_finish(&err_msg) != 0ULL) ? why : command_line_message("window-notice.debug-not-started");
        notice_post(&(NoticesCfg){.text = known, .failed = 1});
        return 0;
    }
    if (!begin->below)
    {
        EMBED_CALL(debug_pane_bar.started, DebugPaneBarCfg, .root = command_line_root(), .start = begin->start);
    }
    debug_shown(DEBUG_VIEW_FRAMES);
    return 1;
}

// the session of the JSON object that `object` holds, started where the object fits its bound
static int debug_object_begun(VerbaLinea *object, const char *start)
{
    return (mmgr_line_finish(object) != 0ULL) && debug_begun(&(DebugBegin){.start = start});
}

// the path of the file on display and the line of its cursor. 1, or 0 where no file is on display
static int debug_place(char path[PATH_MAX_LEN], unsigned long long *line)
{
    char key[NAME_MAX_LEN];
    Position cursor = {0ULL, 0ULL};
    const int displayed = editor_view_displayed();
    // the view on display is among the views where it is not negative
    const int placed = (displayed >= 0) &&
                       editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = key}) &&
                       view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = path}) &&
                       EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor);
    *line = cursor.line;
    return placed;
}

// ---- the starts ----

// The file that the word names, or the file on display, in a session of its language. Record and Debug File records
// the run. Debug File with Its C also attaches to the native code of its process, once the session reports it
static int debug_file(const CliViewCommandsCfg *args)
{
    char path[PATH_MAX_LEN];
    unsigned long long line = 0ULL;
    VerbaLinea named = {path, sizeof(path), 0ULL};
    if (args->count != 0u)
    {
        mmgr_line_put(&named, args->words[0]);
    }
    if ((args->count != 0u) ? (mmgr_line_finish(&named) == 0ULL) : !debug_place(path, &line))
    {
        return debug_refused("debug.no-file");
    }
    char language[NAME_MAX_LEN];
    if (!EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = path, .id_out = language))
    {
        return debug_refused("debug.no-plugin");
    }
    const int record = debug_is(args->name, "record");
    const int mixed = debug_is(args->name, "debug-mixed");
    if ((record || mixed) && !debug_is(language, "python"))
    {
        return debug_refused(record ? "window-notice.record-debug-python" : "window-notice.debug-c-python");
    }
    char start[(2ULL * PATH_MAX_LEN) + (2ULL * NAME_MAX_LEN) + 64ULL];
    VerbaLinea object = {start, sizeof(start), 0ULL};
    mmgr_line_put(&object, record ? "{\"type\":\"record\",\"path\":" : "{\"type\":\"file\",\"path\":");
    debug_quoted(&object, path, sizeof(path));
    mmgr_line_put(&object, ",\"language\":");
    debug_quoted(&object, language, sizeof(language));
    mmgr_line_ch(&object, '}');
    DebugBegin begin = {.start = start};
    const int begun = (mmgr_line_finish(&object) != 0ULL) && debug_begun(&begin);
    s_followed = (begun && mixed) ? begin.session : s_followed;
    return begun;
}

static int debug_test(const CliViewCommandsCfg *args)
{
    char start[64u + (2u * NAME_MAX_LEN)];
    VerbaLinea object = {start, sizeof(start), 0ULL};
    mmgr_line_put(&object, "{\"type\":\"test\",\"id\":");
    debug_quoted(&object, args->words[0], NAME_MAX_LEN);
    mmgr_line_ch(&object, '}');
    return debug_object_begun(&object, start);
}

// the processes of the machine as the rows of a menu. The label of a row is the number of the process and the name of
// its program, and its word is the number
static int debug_processes_menu(const DebugListed *listed)
{
    menus_own_begin();
    unsigned int one = debug_listed_at(listed, 0u);
    for (unsigned int at = 1u; one != JSON_NONE; at += 1u)
    {
        char number[32];
        VerbaLinea numbered = {number, sizeof(number), 0ULL};
        mmgr_line_decimal(&numbered, debug_number(&listed->json, one, "pid"), 1u);
        (void)mmgr_line_finish(&numbered);
        unsigned long long length = 0ULL;
        const char *const program =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &listed->json,
                       .node = debug_member(&listed->json, one, "name"), .length_pointer = &length);
        char label[NAME_MAX_LEN + 32u];
        VerbaLinea line = {label, sizeof(label), 0ULL};
        mmgr_line_put(&line, number);
        mmgr_line_put(&line, "  ");
        mmgr_line_put_n(&line, (program != NULL) ? program : "", (program != NULL) ? length : 0ULL);
        (void)mmgr_line_finish(&line);
        menus_own_row(
            &(MenusCfg){.item = &(CommandLineItem){label, "attach-process", "", number, "", "", 0, 0, 0, 0, 0u}});
        one = debug_listed_at(listed, at);
    }
    if (menus_own_count() == 0u)
    {
        return debug_refused("debug.no-process");
    }
    s_menu = 1;
    return 1;
}

// whether the program of the process `pid` is Python, by its name
static int debug_python(const DebugListed *listed, unsigned long long pid)
{
    int python = 0;
    unsigned int one = debug_listed_at(listed, 0u);
    for (unsigned int at = 1u; !python && (one != JSON_NONE); at += 1u)
    {
        unsigned long long length = 0ULL;
        const char *const program =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &listed->json,
                       .node = debug_member(&listed->json, one, "name"), .length_pointer = &length);
        python = (debug_number(&listed->json, one, "pid") == pid) && (program != NULL) &&
                 cellul.has(&(CatenaFinitaCfg){
                     .src = program, .cap = length, .other = "python", .other_cap = sizeof("python"), .ci = 1});
        one = debug_listed_at(listed, at);
    }
    return python;
}

// With no words, a menu of the processes. With a number, a session attaches to that process. Its language is the
// second word, else Python where the program is Python, else C
static int debug_process_joined(const CliViewCommandsCfg *args)
{
    const char *const number = (args->count != 0u) ? args->words[0] : "";
    const char *end = number;
    const unsigned long long pid = cellul.to_ulong(&(TransfiguroCfg){.src = number, .end = &end});
    if ((args->count != 0u) && ((end == number) || (*end != '\0')))
    {
        return debug_refused("debug.process-id-needed");
    }
    DebugListed listed;
    if (!debug_list_read(debug_processes, &listed))
    {
        return debug_refused("window-runs.window-cannot-get-memory");
    }
    const int menu = (args->count == 0u) && debug_processes_menu(&listed);
    const char *const known = debug_python(&listed, pid) ? "python" : "c";
    debug_list_released(&listed);
    if (args->count == 0u)
    {
        return menu;
    }
    char start[64u + (NAME_MAX_LEN * 2u)];
    VerbaLinea object = {start, sizeof(start), 0ULL};
    mmgr_line_put(&object, "{\"type\":\"process\",\"pid\":");
    mmgr_line_put(&object, number);
    mmgr_line_put(&object, ",\"language\":");
    debug_quoted(&object, (args->count > 1u) ? args->words[1] : known, NAME_MAX_LEN);
    mmgr_line_ch(&object, '}');
    return debug_object_begun(&object, start);
}

// The words are host:port, then the folder of the tree on that machine. The session attaches to the debugger that
// listens there. The text after the last colon is the port where it is all digits. Else the start has no port, and the
// session says so
static int debug_address_joined(const CliViewCommandsCfg *args)
{
    const char *const address = args->words[0];
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = address, .cap = PATH_MAX_LEN});
    const char *const colon = cellul.chr_last(&(CatenaFinitaCfg){.src = address, .cap = length, .byte = ':'});
    // the host is the text before the last colon, or the whole text where it has no colon
    const embed_word host_length = (colon != NULL) ? (embed_word)(colon - address) : length;
    const char *const port = (colon != NULL) ? (colon + 1) : "";
    const embed_word port_length = length - host_length - ((colon != NULL) ? 1u : 0u);
    // a port of the protocol has five digits at most
    const int port_given =
        (port_length != 0u) && (port_length <= 5u) &&
        (cellul.span(&(CatenaFinitaCfg){.src = port, .cap = port_length, .other = "0123456789"}) == port_length);
    char start[64u + (PATH_MAX_LEN * 2u)];
    VerbaLinea object = {start, sizeof(start), 0ULL};
    mmgr_line_put(&object, "{\"type\":\"address\",\"host\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &object, .text = address,
               .length = host_length);
    if (port_given)
    {
        mmgr_line_put(&object, ",\"port\":");
        mmgr_line_put_n(&object, port, port_length);
    }
    if (args->count > 1u)
    {
        mmgr_line_put(&object, ",\"remote\":");
        debug_quoted(&object, args->words[1], PATH_MAX_LEN);
    }
    mmgr_line_ch(&object, '}');
    return debug_object_begun(&object, start);
}

// ---- the Debug pane's steps and commands ----

// The step of the bar that `args` names. Where it cannot act now, the console of the pane gives the reason. Restart
// stops the session that the pane follows, then begins the start that the pane keeps
static int debug_bar_step(const CliViewCommandsCfg *args, unsigned int step)
{
    DebugBarItem item;
    const char *const root = command_line_root();
    if ((step == DEBUG_STEP_RESTART) &&
        EMBED_CALL(debug_pane_bar.item, DebugPaneBarCfg, .at = DEBUG_STEP_RESTART, .item = &item) && item.enabled)
    {
        // the begin gives the pane its start again, and thus the start is a copy
        char start[ERR_MSG_MAX_LEN];
        VerbaLinea kept = {start, sizeof(start), 0ULL};
        mmgr_line_put(&kept, EMBED_CALL(debug_pane_bar.start, DebugPaneBarCfg, .root = NULL));
        (void)mmgr_line_finish(&kept);
        // Stop acts only on a session that the pane follows
        (void)EMBED_CALL(debug_pane_bar.run, DebugPaneBarCfg, .root = root, .at = DEBUG_STEP_STOP);
        return debug_begun(&(DebugBegin){.start = start});
    }
    const int ran = EMBED_CALL(debug_pane_bar.step_run, DebugPaneBarCfg, .root = root, .name = args->name);
    if (!ran)
    {
        debug_shown(DEBUG_VIEW_CONSOLE);
    }
    return ran;
}

// The own command of the Debug pane that `args` names. Open Disassembly View with no session reads the line of the
// cursor in the file on display
static int debug_pane_ran(const CliViewCommandsCfg *args)
{
    if (args->count < EMBED_CALL(debug_pane_commands.least, DebugPaneCommandCfg, .name = args->name))
    {
        return debug_asked(args);
    }
    char path[PATH_MAX_LEN];
    char whole[PATH_MAX_LEN];
    unsigned long long line = 0ULL;
    const int placed = debug_place(path, &line);
    if (placed)
    {
        EMBED_CALL(cli_project_commands.whole, CliProjectCfg, .path = path, .path_out = whole);
    }
    // a line of a file is far inside an unsigned int
    const int ran = EMBED_CALL(debug_pane_commands.command, DebugPaneCommandCfg, .root = command_line_root(),
                               .name = args->name, .words = args->words, .count = args->count,
                               .path = placed ? whole : NULL, .line = (unsigned int)line);
    debug_shown(DEBUG_VIEW_CONSOLE);
    return ran;
}

int cli_debug_commands_command(const CliViewCommandsCfg *args)
{
    // `least` is the count of the words that the command needs
    static const struct
    {
        const char *name;
        unsigned int least;
        int (*run)(const CliViewCommandsCfg *args);
    } s_commands[] = {
        {"attach-address", 1u, debug_address_joined},
        {"attach-process", 0u, debug_process_joined},
        {"debug", 0u, debug_file},
        {"debug-mixed", 0u, debug_file},
        {"record", 0u, debug_file},
        {"test-debug", 1u, debug_test},
    };
    for (unsigned int at = 0u; at < sizeof(s_commands) / sizeof(s_commands[0]); at += 1u)
    {
        if (debug_is(args->name, s_commands[at].name))
        {
            *args->ran_out = (args->count < s_commands[at].least) ? debug_asked(args) : s_commands[at].run(args);
            return 1;
        }
    }
    const unsigned int step = EMBED_CALL(debug_pane_bar.named, DebugPaneBarCfg, .name = args->name);
    if (step < DEBUG_STEPS)
    {
        *args->ran_out = debug_bar_step(args, step);
        return 1;
    }
    if (EMBED_CALL(debug_pane_commands.command_is, DebugPaneCommandCfg, .name = args->name))
    {
        *args->ran_out = debug_pane_ran(args);
        return 1;
    }
    return 0;
}

int cli_debug_commands_menu_taken(void)
{
    const int menu = s_menu;
    s_menu = 0;
    return menu;
}

int cli_debug_commands_step(void)
{
    DebugListed listed;
    if ((s_followed == 0ULL) || !debug_list_read(debug_sessions, &listed))
    {
        return 0;
    }
    int found = 0;
    unsigned long long process = 0ULL;
    unsigned int one = debug_listed_at(&listed, 0u);
    for (unsigned int at = 1u; !found && (one != JSON_NONE); at += 1u)
    {
        found = debug_number(&listed.json, one, "id") == s_followed;
        process = found ? debug_number(&listed.json, one, "process") : 0ULL;
        one = debug_listed_at(&listed, at);
    }
    debug_list_released(&listed);
    const unsigned long long parent = s_followed;
    // the step lets go a session that ended, and one that reports its process
    s_followed = (found && (process == 0ULL)) ? parent : 0ULL;
    if (process == 0ULL)
    {
        return 0;
    }
    // the text around the two numbers has 60 bytes, and each number has 20 digits at most
    char start[160];
    VerbaLinea object = {start, sizeof(start), 0ULL};
    mmgr_line_put(&object, "{\"type\":\"process\",\"pid\":");
    mmgr_line_decimal(&object, process, 1u);
    mmgr_line_put(&object, ",\"language\":\"c\",\"parent\":");
    mmgr_line_decimal(&object, parent, 1u);
    mmgr_line_ch(&object, '}');
    (void)mmgr_line_finish(&object);
    return debug_begun(&(DebugBegin){.start = start, .below = 1});
}
