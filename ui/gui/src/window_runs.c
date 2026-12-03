// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// window_runs.c: the View menu's switches and tool views, the breakpoints and the debugger, the marks and the print.
// Also the line history, the workspace's folders, the clone of a repository, the trust and the jobs.
#include "window_internal.h"

// The View menu's switches and tool views. A switch takes `on` or `off` as its word, and turns from where it is
// without one. It goes into its setting and takes effect at once. A tool view opens the side_menu tool it names. It
// closes the tool where the tool shows.
//
// The place of the side_menu tool named `name`, the count where none is
unsigned int window_tool_named(const GuiWindowCtx *args)
{
    for (unsigned int at = 0u; at < g_gui_tools_count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = g_gui_tools[at].name, .other = args->name, .cap = 32ULL}))
        {
            return at;
        }
    }
    return g_gui_tools_count;
}

// the switch's next state from its word and where it is `on`
int window_switch_next(const GuiWindowCtx *args)
{
    const char *const first_word = (args->count != 0u) ? args->words[0] : "";
    const int turn_on = EMBED_CALL(window_is, GuiWindowCtx, .name = first_word, .key = "on");
    const int turn_off = EMBED_CALL(window_is, GuiWindowCtx, .name = first_word, .key = "off");
    return turn_on || (!turn_off && !args->on);
}

// whether `name` is one of the View menu's commands the window runs here
int window_view_is(const GuiWindowCtx *args)
{
    static const char *const s_view_switches[] = {"sticky-scroll", "smooth-scroll",   "flick-scroll",  "past-ends",
                                                  "whitespace",    "auto-collapse",   "margin-line",   "focus-follows",
                                                  "profile-view",  "containers-view", "database-view", "comms-view",
                                                  "pane-open",     "pane-show",       "bracket-pairs"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_view_switches,
                      .count = sizeof(s_view_switches) / sizeof(s_view_switches[0]));
}

// the View menu's commands with their `words`, `count` of them: 1 where one ran, 0 where `name` is none of them
int window_view_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "sticky-scroll"))
    {
        const int on = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                  .on = cli_view_sticky());
        cli_view_sticky_set(&(CliViewAtCfg){.on = on});
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_STICKY_KEY, .value = on ? "true" : "false");
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_VIEW);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "smooth-scroll"))
    {
        window->scroll_smooth = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                           .on = window->scroll_smooth);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_SMOOTH_KEY,
                   .value = window->scroll_smooth ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "whitespace"))
    {
        window->editor.whitespace = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words,
                                               .count = args->count, .on = window->editor.whitespace);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_WHITESPACE_KEY,
                   .value = window->editor.whitespace ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "margin-line"))
    {
        window->editor.margin_line = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words,
                                                .count = args->count, .on = window->editor.margin_line);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_MARGIN_KEY,
                   .value = window->editor.margin_line ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "bracket-pairs"))
    {
        // the colors that each half of the split keeps of its names read again in the colors of the switch
        window->editor.pairs = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                          .on = window->editor.pairs);
        window->editor.colored_palette = NULL;
        window->beside.colored_palette = NULL;
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_PAIRS_KEY,
                   .value = window->editor.pairs ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "past-ends"))
    {
        const int on = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                  .on = cli_view_past_ends());
        cli_view_past_ends_set(&(CliViewAtCfg){.on = on});
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_PAST_ENDS_KEY, .value = on ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "flick-scroll"))
    {
        window->flick_scroll = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                          .on = window->flick_scroll);
        window->flick_down = window->flick_scroll ? window->flick_down : 0.0;
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_FLICK_KEY,
                   .value = window->flick_scroll ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "focus-follows"))
    {
        window->focus_follows = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                           .on = window->focus_follows);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_FOCUS_FOLLOWS_KEY,
                   .value = window->focus_follows ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "auto-collapse"))
    {
        window->autohide_wanted = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words,
                                             .count = args->count, .on = window->autohide_wanted);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_PANES_AUTO_KEY,
                   .value = window->autohide_wanted ? "true" : "false");
        // the claim follows the switch at once: let go where it is off, made where the editor has the keys
        EMBED_CALL(window_autohide, GuiWindowCtx, .window = window, .on = window->editing);
        return 1;
    }
    // A tool by its name, the first word. Open a Pane shows it, and Show or Hide a Pane turns it as the second word
    // asks. A tool that already is as asked stays
    const int open = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "pane-open");
    if (open || EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "pane-show"))
    {
        const unsigned int named = (args->count != 0u)
                                       ? EMBED_CALL(window_tool_named, GuiWindowCtx, .name = args->words[0])
                                       : g_gui_tools_count;
        if (args->count == 0u)
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        if ((named == g_gui_tools_count) || g_gui_tools[named].menu)
        {
            cli_notice_post(&(CliNoticesCfg){.text = "Type the name of a tool window.", .failed = 1});
            return 0;
        }
        const int shown = EMBED_CALL(window_tool_shown, GuiWindowCtx, .window_read = window, .at = named);
        const int wanted = open || EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words + 1,
                                              .count = args->count - 1u, .on = shown);
        if (wanted != shown)
        {
            EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = named);
        }
        return 1;
    }
    // a tool view: the tool's name is before `-view`
    char tool[32];
    VerbaLinea line = {tool, sizeof(tool), 0ULL};
    mmgr_line_put_n(&line, name, cellul.len(&(CatenaFinitaCfg){.src = name, .cap = 32ULL}) - sizeof("-view") + 1ULL);
    (void)mmgr_line_finish(&line);
    const unsigned int at = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = tool);
    if (at == g_gui_tools_count)
    {
        return 0;
    }
    EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = at);
    return 1;
}

// The displayed view's file under the tree into `value_out`, sized for CLI_PATH_MAX_LEN, and its cursor's line from 0
// into `row`. 1, or 0 where the window shows no file's view
int window_displayed_place(const GuiWindowCtx *args)
{
    const int displayed = cli_view_displayed();
    const CliViewFrame *const frame = args->window_read->editor.frame;
    // the view displayed is among the views where it is not negative
    if ((displayed < 0) || (frame == NULL) ||
        !cli_view_path_at(&(CliViewAtCfg){.at = (unsigned int)displayed, .path_out = args->value_out}))
    {
        return 0;
    }
    *args->row_out = frame->cursor.line;
    return 1;
}

// The breakpoints' JSON written to the tree's file `name` where `on`, else read from it in place of the table's. 1, or
// 0 with why into `value_out`, sized for CLI_ERR_MSG_MAX_LEN. The text is in a cell of the temporary tier for this
// call alone
EMBED_INLINE int window_breakpoints_filed(const GuiWindowCtx *args)
{
    VerbaLinea err_msg = {args->value_out, CLI_ERR_MSG_MAX_LEN, 0ULL};
    const char *const root = cli_command_line_root();
    char full[CLI_PATH_MAX_LEN];
    if ((root == NULL) || !EMBED_CALL(cli_root_internal.inside, CliRootCtx, .root = root, .relative = args->name,
                                      .joined = full, .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        return 0;
    }
    if (args->on)
    {
        // a quote can double each text, and each breakpoint and file has its own marks
        const unsigned long long one =
            (2ULL * (CLI_PATH_MAX_LEN + CLI_BREAKPOINT_CONDITION + CLI_BREAKPOINT_HITS + CLI_BREAKPOINT_LOG)) + 96ULL;
        const unsigned long long bytes = ((unsigned long long)cli_breakpoints_count() * one) + 16ULL;
        char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_cli_view_owner);
        VerbaLinea json = {text, bytes, 0ULL};
        if (text != NULL)
        {
            EMBED_CALL(cli_breakpoints.json, CliBreakpointsCfg, .out = &json);
        }
        const unsigned long long length = (text != NULL) ? mmgr_line_finish(&json) : 0ULL;
        const int written =
            (length != 0ULL) && EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx,
                                           .path = full, .bytes = text, .size = length);
        g_platform_guard->persistent_buf_release(text, g_cli_view_owner);
        if (!written)
        {
            mmgr_line_put(&err_msg, args->name);
            mmgr_line_put(&err_msg, ": cannot write it");
            (void)mmgr_line_finish(&err_msg);
        }
        return written;
    }
    unsigned long long size = 0ULL;
    // the file's bytes read as its text
    char *const text = (char *)EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = full, .size_pointer = &size,
                                          .owner = g_cli_view_owner);
    const int read = (text != NULL) && EMBED_CALL(cli_breakpoints.read, CliBreakpointsCfg, .text = text, .size = size,
                                                  .err_msg = &err_msg);
    if ((text == NULL) && (err_msg.at == 0ULL))
    {
        mmgr_line_put(&err_msg, args->name);
        mmgr_line_put(&err_msg, ": cannot read it");
    }
    (void)mmgr_line_finish(&err_msg);
    g_platform_guard->persistent_buf_release(text, g_cli_view_owner);
    return read;
}

// The breakpoint commands with their `words`, `count` of them. Toggle Breakpoint turns one at the cursor's line. Edit
// Breakpoint and Add Message Breakpoint set one at a file's line, counted from 1, with its condition, hit count and
// message. Remove Breakpoint takes one out. Export and Import Breakpoints write and read their JSON at a file of the
// tree, breakpoints.json at its top where the words name none. 1 where `name` is one of them
int window_breakpoint_run(const GuiWindowCtx *args)
{
    const char *const name = args->name;
    const char *const *const words = args->words;
    const unsigned int count = args->count;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    int done = 1;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "breakpoint"))
    {
        char path[CLI_PATH_MAX_LEN];
        unsigned long long row = 0ULL;
        if (!EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = args->window, .value_out = path,
                        .row_out = &row))
        {
            return 1;
        }
        // a line of a file is far inside what an unsigned int counts
        done = EMBED_CALL(cli_breakpoints.toggle, CliBreakpointsCfg, .path = path, .line = (unsigned int)row,
                          .err_msg = &err_msg) >= 0;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "breakpoint-edit") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "breakpoint-message") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "breakpoint-remove"))
    {
        const char *stop = NULL;
        const unsigned long long line =
            (count >= 2u) ? cellul.to_ulong(&(TransfiguroCfg){.src = words[1], .end = &stop}) : 0ULL;
        const int placed = (stop != NULL) && (stop != words[1]) && (line > 0ULL);
        if (!placed)
        {
            cli_notice_post(
                &(CliNoticesCfg){.text = "Type the file path and the line number. The first line is 1.", .failed = 1});
            return 1;
        }
        // the words' line counts from 1, and a line of a file is far inside what an unsigned int counts
        const unsigned int at = (unsigned int)(line - 1ULL);
        const int message = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "breakpoint-message");
        if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "breakpoint-remove"))
        {
            // a line with no breakpoint has none to take out, and that is no failure
            (void)EMBED_CALL(cli_breakpoints.remove, CliBreakpointsCfg, .path = words[0], .line = at,
                             .err_msg = &err_msg);
        }
        else
        {
            done = EMBED_CALL(cli_breakpoints.set, CliBreakpointsCfg, .path = words[0], .line = at,
                              .condition = (!message && (count > 2u)) ? words[2] : "",
                              .hits = (!message && (count > 3u)) ? words[3] : "",
                              .log = message ? ((count > 2u) ? words[2] : "") : ((count > 4u) ? words[4] : ""),
                              .err_msg = &err_msg);
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "export-breakpoints") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "import-breakpoints"))
    {
        done = EMBED_CALL(window_breakpoints_filed, GuiWindowCtx, .name = (count != 0u) ? words[0] : "breakpoints.json",
                          .on = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "export-breakpoints"),
                          .value_out = why);
        err_msg.at = done ? 0ULL : cellul.len(&(CatenaFinitaCfg){.src = why, .cap = sizeof(why)});
    }
    else
    {
        return 0;
    }
    if (!done)
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : "The window cannot set the breakpoint.", .failed = 1});
    }
    args->window->pending = 1;
    return 1;
}

// The file `name` of the tree, or the displayed view's where it is NULL, debugged in a session of its language. The
// session stops at the tree's breakpoints, and its events go to the Debug pane, which shows. A notice tells why a
// session did not start. The request's JSON is in a cell of the temporary tier for this call alone
void window_debug_started(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    char path[CLI_PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    VerbaLinea named = {path, sizeof(path), 0ULL};
    if (args->name != NULL)
    {
        mmgr_line_put(&named, args->name);
    }
    if (((args->name != NULL) && (mmgr_line_finish(&named) == 0ULL)) ||
        ((args->name == NULL) &&
         !EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = window, .value_out = path, .row_out = &row)))
    {
        cli_notice_post(&(CliNoticesCfg){.text = "Open a file to debug.", .failed = 1});
        return;
    }
    char language[CLI_NAME_MAX_LEN];
    if (!EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg, .path = path,
                    .id_out = language))
    {
        cli_notice_post(&(CliNoticesCfg){.text = "No plugin supports the language of this file.", .failed = 1});
        return;
    }
    // the breakpoints' JSON and the request around it: a quote can double each text
    const unsigned long long one =
        (2ULL * (CLI_PATH_MAX_LEN + CLI_BREAKPOINT_CONDITION + CLI_BREAKPOINT_HITS + CLI_BREAKPOINT_LOG)) + 96ULL;
    const unsigned long long bytes =
        ((unsigned long long)cli_breakpoints_count() * one) + (2ULL * CLI_PATH_MAX_LEN) + 256ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_cli_view_owner);
    if (text == NULL)
    {
        return;
    }
    VerbaLinea request = {text, bytes, 0ULL};
    mmgr_line_put(&request, "{\"start\":{\"type\":\"file\",\"path\":");
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &request, .text = path,
               .length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = sizeof(path)}));
    mmgr_line_put(&request, ",\"language\":");
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &request, .text = language,
               .length = cellul.len(&(CatenaFinitaCfg){.src = language, .cap = sizeof(language)}));
    mmgr_line_put(&request, "},\"options\":{\"breakpoints\":");
    EMBED_CALL(cli_breakpoints.json, CliBreakpointsCfg, .out = &request);
    mmgr_line_put(&request, "}}");
    const unsigned long long length = mmgr_line_finish(&request);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    char started[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea out = {started, sizeof(started), 0ULL};
    CliJson json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    const unsigned int root = (length != 0ULL)
                                  ? EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                                               .json = &json, .text = text, .size = length, .nodes_more = 0u,
                                               .text_more = 0ULL, .err_msg = &err_msg, .owner = g_cli_view_owner)
                                  : CLI_JSON_NONE;
    const int begun =
        (root != CLI_JSON_NONE) &&
        EMBED_CALL(cli_debug_root.start, CliDebugRootCfg, .root = cli_command_line_root(), .json = &json,
                   .start = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                       .object = root, .name = "start"),
                   .options = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                         .object = root, .name = "options"),
                   .sink = EMBED_CALL(cli_debug_pane_view.sink, CliDebugPaneViewCfg, .root = cli_command_line_root()),
                   .out = &out, .err_msg = &err_msg);
    g_platform_guard->persistent_buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    g_platform_guard->persistent_buf_release(text, g_cli_view_owner);
    if (!begun)
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : "The debug session did not start.", .failed = 1});
        return;
    }
    // the Debug pane shown at the work's foot where it is not
    const unsigned int tool = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = "debug");
    // the tools are fewer than an int counts
    if ((tool < g_gui_tools_count) && (window->side_menu.foot != (int)tool))
    {
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = tool);
    }
    window->pending = 1;
}

// The marked files' commands with their `words`, `count` of them. Mark File turns the displayed file's mark, and the
// tab's Mark File its file's. Move Up and Let Go move or let go a file's mark. Marked File 1 to 9 open the file at that
// place. Marked Files lists the marks in a menu at the editor's top, a row each, which opens its file. 1 where `name`
// is one of them
int window_marks_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    const char *const first = (args->count != 0u) ? args->words[0] : NULL;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    char path[CLI_PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "mark-file") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-mark"))
    {
        const int named = (first != NULL) || EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = window,
                                                        .value_out = path, .row_out = &row);
        if (named && (EMBED_CALL(cli_marks.toggle, CliMarksCfg, .path = (first != NULL) ? first : path,
                                 .err_msg = &err_msg) < 0))
        {
            cli_notice_post(&(CliNoticesCfg){
                .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : "The window cannot mark the file.", .failed = 1});
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "mark-up") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "mark-let-go"))
    {
        if (first != NULL)
        {
            (void)(EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "mark-up")
                       ? EMBED_CALL(cli_marks.up, CliMarksCfg, .path = first, .err_msg = &err_msg)
                       : EMBED_CALL(cli_marks.let_go, CliMarksCfg, .path = first, .err_msg = &err_msg));
        }
        return 1;
    }
    // Marked File 1 to 9: the digit after `mark-` is the place, counted from 1
    if (cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "mark-", .cap = CLI_LABEL_MAX_LEN}) &&
        (name[5] >= '1') && (name[5] <= '9') && (name[6] == '\0'))
    {
        // the digit's place is 0 to 8, far inside what an unsigned int counts
        if (EMBED_CALL(cli_marks.at, CliMarksCfg, .at = (unsigned int)(name[5] - '1'), .path_out = path))
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = path, .place = NULL);
        }
        return 1;
    }
    if (!EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "marked-files"))
    {
        return 0;
    }
    if (cli_marks_count() == 0u)
    {
        cli_notice_post(&(CliNoticesCfg){.text = "The list of marked files is empty.", .failed = 0});
        return 1;
    }
    cli_menus_own_begin();
    for (unsigned int at = 0u; EMBED_CALL(cli_marks.at, CliMarksCfg, .at = at, .path_out = path); at += 1u)
    {
        // the row's label is its place, counted from 1, then its path
        char label[CLI_PATH_MAX_LEN + 8u];
        VerbaLinea line = {label, sizeof(label), 0ULL};
        mmgr_line_decimal(&line, at + 1u, 1u);
        mmgr_line_put(&line, "  ");
        mmgr_line_put(&line, path);
        (void)mmgr_line_finish(&line);
        cli_menus_own_row(&(CliMenusCfg){.item = &(CliItem){label, "file-open", "", path, "", "", 0, 0, 0, 0, 0u}});
    }
    cli_menus_own_open(&(CliMenusCfg){.rows = NULL,
                                      .count = cli_menus_own_count(),
                                      .place = CLI_MENU_PLACE_POINT,
                                      .x = window->frame.editor.x,
                                      .y = window->frame.editor.y});
    EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
    return 1;
}

// Print and Print Here for the displayed file. Print opens the print's form over the editor, its path the file's own
// with .pdf after it where the form has none. Print Here prints with the form's settings, and a notice tells where the
// PDF went or why it failed. 1 where `name` is one of them
int window_print_run(const GuiWindowCtx *args)
{
    const int here = EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "print-here");
    if (!here && !EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "print"))
    {
        return 0;
    }
    char path[CLI_PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    if ((key == NULL) || !EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = args->window,
                                     .value_out = path, .row_out = &row))
    {
        cli_notice_post(&(CliNoticesCfg){.text = "Open a file to print.", .failed = 1});
        return 1;
    }
    char whole[CLI_PATH_MAX_LEN];
    VerbaLinea pdf = {whole, sizeof(whole), 0ULL};
    mmgr_line_put(&pdf, (cli_command_line_root() != NULL) ? cli_command_line_root() : "");
    mmgr_line_ch(&pdf, '/');
    mmgr_line_put(&pdf, path);
    mmgr_line_put(&pdf, ".pdf");
    EMBED_CALL(gui_printform_set, GuiPrintformCfg, .key = key, .title = path,
               .path = (mmgr_line_finish(&pdf) != 0ULL) ? whole : NULL);
    if (!here)
    {
        EMBED_CALL(gui_work.open, GuiWorkCfg, .work = &g_window_work, .table = &gui_printform_table,
                   .frame = &args->window->frame);
        return 1;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int printed = EMBED_CALL(gui_printform_print, GuiPrintformCfg, .err_msg = &err_msg);
    cli_notice_post(
        &(CliNoticesCfg){.text = printed ? whole : ((mmgr_line_finish(&err_msg) != 0ULL) ? why : "The print failed."),
                         .failed = !printed});
    return 1;
}

// whether `name` is a command that the quick open reads, each with the box it opens
int window_quick_is(const GuiWindowCtx *args)
{
    static const char *const s_quick_commands[] = {"palette",           "file",        "symbol", "line", "symbol-tree",
                                                   "search-everywhere", "recent-files"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_quick_commands,
                      .count = sizeof(s_quick_commands) / sizeof(s_quick_commands[0]));
}

// Line History's history of the displayed view's file, NULL while the switch is off. It is a cell of the persistent
// tier, unzeroed, because it lives across frames while the switch is on, and no caller holds it. Then the key of the
// view the history is for, empty where the next step reads it again
CliLineHistory *g_window_line_history;
char g_window_line_history_key[CLI_NAME_MAX_LEN];

// Line History turned `on` or off. Off gives the history's cells back. On takes the history's cell, and the next step
// fills it. 1, or 0 where the cellblock cannot meet the cell
int window_line_history_set(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    window->editor.history = NULL;
    g_window_line_history_key[0] = '\0';
    if (!args->on)
    {
        if (g_window_line_history != NULL)
        {
            EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &g_window_line_history->text);
            g_platform_guard->persistent_buf_release(g_window_line_history, g_cli_view_owner);
        }
        g_window_line_history = NULL;
        return 1;
    }
    if (g_window_line_history == NULL)
    {
        g_window_line_history =
            g_platform_guard->persistent_buf_alloc(sizeof(*g_window_line_history), g_cli_view_owner);
        if (g_window_line_history == NULL)
        {
            return 0;
        }
        g_window_line_history->text = (CliGitText){0};
    }
    return 1;
}

// The file's path under the tree, and whether git read its history
typedef struct
{
    const char *path;
    int read;
} WindowLineHistoryRead;

// The view's whole text, as the editor holds it, read by git into Line History's history. A file that git cannot read
// has none, and a notice tells why
static void window_line_history_text(const CliEachTextLengthCfg *args)
{
    WindowLineHistoryRead *const read = args->context;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    read->read = EMBED_CALL(cli_git_length.line_history, CliGitLengthCfg, .root = cli_command_line_root(),
                            .file = read->path, .text_text = args->text, .length = args->length,
                            .found_line_history_pointer = g_window_line_history, .err_msg = &err_msg);
    if (!read->read && (mmgr_line_finish(&err_msg) != 0ULL))
    {
        cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
    }
}

// The formatter's line width of the editor's file read again where the file is not the one it is for. The file's
// language comes from its extension, and the width from the project's settings for that language's formatter. A file
// with no formatter, or no file, has no width
void window_margin_step(const GuiWindowCtx *args)
{
    static char s_margin_path[CLI_PATH_MAX_LEN];
    GuiEditor *const editor = &args->window->editor;
    const char *const path = (editor->path != NULL) ? editor->path : "";
    if (cellul.eq(&(CatenaFinitaCfg){.src = s_margin_path, .other = path, .cap = CLI_PATH_MAX_LEN}))
    {
        return;
    }
    VerbaLinea retained = {s_margin_path, sizeof(s_margin_path), 0ULL};
    mmgr_line_put(&retained, path);
    (void)mmgr_line_finish(&retained);
    editor->margin = 0u;
    const char *const root = cli_command_line_root();
    if ((path[0] == '\0') || (root == NULL))
    {
        return;
    }
    char full[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = path, .joined = full);
    char language[CLI_NAME_MAX_LEN];
    unsigned int width = 0u;
    if (EMBED_CALL(cli_format_table.language_get, CliFormatCfg, .path = full, .id = language) &&
        EMBED_CALL(cli_format_path_language.width, CliFormatPathLanguageCfg, .path = full, .language = language,
                   .width = &width))
    {
        editor->margin = width;
    }
    args->window->pending = 1;
}

// Line History's history read again where the displayed view is not the one it is for
void window_line_history_step(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    if ((g_window_line_history == NULL) || (key == NULL) ||
        cellul.eq(&(CatenaFinitaCfg){.src = key, .other = g_window_line_history_key, .cap = CLI_NAME_MAX_LEN}))
    {
        window->editor.history = (key == NULL) ? NULL : window->editor.history;
        return;
    }
    VerbaLinea retained = {g_window_line_history_key, sizeof(g_window_line_history_key), 0ULL};
    mmgr_line_put(&retained, key);
    (void)mmgr_line_finish(&retained);
    window->editor.history = NULL;
    window->pending = 1;
    char path[CLI_PATH_MAX_LEN];
    // the view displayed is among the views
    if (!cli_view_path_at(&(CliViewAtCfg){.at = (unsigned int)cli_view_displayed(), .path_out = path}))
    {
        return;
    }
    EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &g_window_line_history->text);
    WindowLineHistoryRead read = {path, 0};
    (void)EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = key, .each = window_line_history_text,
                     .context = &read);
    window->editor.history = read.read ? g_window_line_history : NULL;
}

// Whether `name` is one of the File menu's commands. They make a folder or a repository in the tree, and open a folder
// or a cloned repository in a window of its own. They begin a project from a template, and keep the tree as one. Then
// come the trust question, and auto save as a switch and setting. Then the plugins read again and the tree's
// environment set. Last, a file or a folder from another place added beside the tree, or taken away
int window_file_is(const GuiWindowCtx *args)
{
    static const char *const s_file_commands[] = {
        "create-file", "create-folder",      "create-repository", "open-file",
        "open-folder", "open-folder-window", "create-project",    "retain-template",
        "trust-tree",  "auto-save",          "auto-save-after",   "format-on-save",
        "trim",        "final-newline",      "reload-plugins",    "environment",
        "open-remote", "open-repository",    "add-file",          "add-folder",
        "file-remove", "open-workspace"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_file_commands,
                      .count = sizeof(s_file_commands) / sizeof(s_file_commands[0]));
}

// the path `name` as a whole path into `value_out`, sized CLI_PATH_MAX_LEN: as it is where it starts at a root, else
// under the tree's top
void window_path_whole(const GuiWindowCtx *args)
{
    const char *const name = args->name;
    const int whole = EMBED_CALL(cli_path_internal.top, CliPathCtx, .path = name) != 0ULL;
    VerbaLinea line = {args->value_out, CLI_PATH_MAX_LEN, 0ULL};
    if (!whole)
    {
        mmgr_line_put(&line, cli_command_line_root());
        mmgr_line_ch(&line, '/');
    }
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
}

// a notice of `key` with `name` after it, a failure where `on` is 1
void window_joined_notice(const GuiWindowCtx *args)
{
    char said[CLI_ERR_MSG_MAX_LEN + 64u];
    VerbaLinea line = {said, sizeof(said), 0ULL};
    mmgr_line_put(&line, args->key);
    mmgr_line_put(&line, args->name);
    (void)mmgr_line_finish(&line);
    cli_notice_post(&(CliNoticesCfg){.text = said, .failed = args->on});
}

// a notice of the failure `key` with why, `name`, after it
void window_failed_notice(const GuiWindowCtx *args)
{
    EMBED_CALL(window_joined_notice, GuiWindowCtx, .key = args->key, .name = args->name, .on = 1);
}

// The folder `at` of the workspace file at `name`, a file in the .code-workspace form. That is the `path` of the item
// `at` of its `folders` array, a whole path or one from the file's own folder. It goes into `value_out`, sized for
// CLI_PATH_MAX_LEN. 1, or 0 where the file has no such folder
int window_workspace_folder(const GuiWindowCtx *args)
{
    CliJson json;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned int top =
        EMBED_CALL(cli_json_tree_err_msg.json_file_alloc, CliJsonTreeErrMsgCfg, .json = &json, .path = args->name,
                   .nodes_more = 0u, .text_more = 0ULL, .err_msg = &err_msg, .owner = g_cli_view_owner);
    const unsigned int folders = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                            .object = top, .name = "folders");
    const unsigned int item = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                         .json_read = &json, .array = folders, .index = args->at);
    unsigned long long length = 0ULL;
    const char *const path =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                      .object = item, .name = "path"),
                   .length_pointer = &length);
    char given[CLI_PATH_MAX_LEN];
    VerbaLinea given_line = {given, sizeof(given), 0ULL};
    if (path != NULL)
    {
        mmgr_line_put_n(&given_line, path, length);
    }
    int found = (path != NULL) && (length != 0ULL) && (mmgr_line_finish(&given_line) != 0ULL);
    g_platform_guard->persistent_buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    if (found)
    {
        VerbaLinea line = {args->value_out, CLI_PATH_MAX_LEN, 0ULL};
        // a path that is not whole starts at the workspace file's own folder, the file's path to its last separator
        if (EMBED_CALL(cli_path_internal.top, CliPathCtx, .path = given) == 0ULL)
        {
            const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_PATH_MAX_LEN});
            mmgr_line_put_n(
                &line, args->name,
                whole - cellul.span_not_last(&(CatenaFinitaCfg){.src = args->name, .cap = whole, .other = "/\\"}));
        }
        mmgr_line_put(&line, given);
        found = mmgr_line_finish(&line) != 0ULL;
    }
    return found;
}

// The folders after the first of the workspace file that ORIOR_WORKSPACE names, each beside the tree as a mount. The
// window that Open Workspace starts reads them as it starts. A folder that is not there gets a notice
void window_workspace_mounted(void)
{
    char workspace[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_WORKSPACE",
                    .value_out = workspace, .capacity = sizeof(workspace)) ||
        (workspace[0] == '\0'))
    {
        return;
    }
    char folder[CLI_PATH_MAX_LEN];
    for (unsigned int at = 1u;
         EMBED_CALL(window_workspace_folder, GuiWindowCtx, .name = workspace, .at = at, .value_out = folder); at += 1u)
    {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        char mounted[CLI_NAME_MAX_LEN];
        if (!EMBED_CALL(cli_path_err_msg_name_internal.mount, CliPathErrMsgNameCtx, .path = folder, .err_msg = &err_msg,
                        .name_out = mounted))
        {
            why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
            EMBED_CALL(window_failed_notice, GuiWindowCtx,
                       .key = "The window cannot add the workspace's folder: ", .name = why);
        }
    }
}

// This program started again on the tree at `name`, a window of its own. Where `value` is not NULL, it is the workspace
// file that the window reads its other folders from. 1, or 0 with a notice
int window_folder_window_open(const GuiWindowCtx *args)
{
    char program[CLI_PATH_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_path_capacity_internal.program_own, CliPathCapacityCtx, .path_out = program,
                    .capacity_bytes = sizeof(program)))
    {
        cli_notice_post(&(CliNoticesCfg){.text = "The window cannot find its executable file.", .failed = 1});
        return 0;
    }
    const char *const words[2] = {program, NULL};
    const PlatformSetting settings[2] = {{"ORIOR_ROOT", args->name}, {"ORIOR_WORKSPACE", args->value}};
    PlatformProgram spawned;
    if (!EMBED_CALL(cli_words_err_msg_internal.spawn, CliWordsErrMsgCtx, .words = words, .folder = args->name,
                    .settings = settings, .count = (args->value != NULL) ? 2u : 1u, .detached = 1, .spawned = &spawned,
                    .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "The window could not open: ", .name = why);
        return 0;
    }
    return 1;
}

// This program started again on the far tree that the first word names as `user@host:folder`, a window of its own in
// the remote mode. 1, or 0 with a notice
int window_remote_window_open(const GuiWindowCtx *args)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliLinkAddress address;
    if (args->count == 0u)
    {
        cli_notice_post(&(CliNoticesCfg){.text = "Type the remote folder as user@host:folder.", .failed = 1});
        return 0;
    }
    if (!EMBED_CALL(cli_link_text.address_parse, CliLinkTextCfg, .text = args->words[0], .address_out = &address,
                    .err_msg = &err_msg) ||
        (address.way != CLI_LINK_SSH))
    {
        cli_notice_post(&(CliNoticesCfg){.text = "Type the remote folder as user@host:folder.", .failed = 1});
        return 0;
    }
    char program[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_path_capacity_internal.program_own, CliPathCapacityCtx, .path_out = program,
                    .capacity_bytes = sizeof(program)))
    {
        cli_notice_post(&(CliNoticesCfg){.text = "The window cannot find its executable file.", .failed = 1});
        return 0;
    }
    const char *const words[2] = {program, NULL};
    const PlatformSetting settings[1] = {{"ORIOR_REMOTE", args->words[0]}};
    PlatformProgram spawned;
    if (!EMBED_CALL(cli_words_err_msg_internal.spawn, CliWordsErrMsgCtx, .words = words, .settings = settings,
                    .count = 1u, .detached = 1, .spawned = &spawned, .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "The window could not open: ", .name = why);
        return 0;
    }
    return 1;
}

// the folder `name` picked by the reader where no word named one, into `value_out`: 1, or 0 where the reader chose none
int window_folder_wanted(const GuiWindowCtx *args)
{
    if (args->count != 0u)
    {
        EMBED_CALL(window_path_whole, GuiWindowCtx, .name = args->words[0], .value_out = args->value_out);
        return 1;
    }
    return EMBED_CALL(cli_path_capacity_internal.file_pick, CliPathCapacityCtx, .path_out = args->value_out,
                      .capacity_bytes = CLI_PATH_MAX_LEN, .type = CLI_PICK_FOLDER);
}

// A file of orior's own outside the tree, at the whole path `name`, opened in a tab. The file goes beside the tree as a
// mount, and the tab opens it as `@` and the mount's name. A file mounted before keeps its name. The call posts a
// notice where it cannot mount the file
void window_own_file_open(const GuiWindowCtx *args)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    char mounted[CLI_NAME_MAX_LEN + 1u];
    mounted[0] = '@';
    if (!EMBED_CALL(cli_path_err_msg_name_internal.mount, CliPathErrMsgNameCtx, .path = args->name, .err_msg = &err_msg,
                    .name_out = mounted + 1))
    {
        why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "The window cannot open the file: ", .name = why);
        return;
    }
    EMBED_CALL(window_file_open, GuiWindowCtx, .window = args->window, .name = mounted, .place = NULL);
}

// the states of the clone of File, Open, Repository: none, one that runs, one that ended with its repository, and one
// that ended with none
#define GUI_WINDOW_CLONE_IDLE 0u
#define GUI_WINDOW_CLONE_RUNNING 1u
#define GUI_WINDOW_CLONE_DONE 2u
#define GUI_WINDOW_CLONE_FAILED 3u

// The clone of File, Open, Repository, on a thread of its own: the address, and the folder that it clones into. Also
// why it failed, and its thread. The window's thread writes the rest only while the state is GUI_WINDOW_CLONE_IDLE. The
// clone's thread writes `why` and the state, and then wakes the window
typedef struct
{
    char url[CLI_PATH_MAX_LEN];
    char target[CLI_PATH_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    CliThread thread;
    EMBED_ALIGN(64) embed_atomic_u32 state;
} GuiWindowClone;

static GuiWindowClone s_clone;

// a line of the progress of git, which the window does not show
static void window_clone_line(const CliEachLineEndedCfg *args)
{
    (void)args;
}

// the clone run on its own thread, with its end stored and the window woken
static void window_clone_run(void *context)
{
    GuiWindowClone *const clone = (GuiWindowClone *)context;
    VerbaLinea err_msg = {clone->why, sizeof(clone->why), 0ULL};
    const int cloned = EMBED_CALL(cli_git_err_msg.clone, CliGitErrMsgCfg, .url = clone->url, .target = clone->target,
                                  .progress_line = window_clone_line, .context = NULL, .err_msg = &err_msg);
    clone->why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
    EMBED_ATOMIC_STORE(&clone->state, cloned ? GUI_WINDOW_CLONE_DONE : GUI_WINDOW_CLONE_FAILED);
    if (g_window_woken != NULL)
    {
        g_window_woken();
    }
}

// The repository at the address `name` cloned into its own folder under the repositories' folder of orior, and then
// opened in a window of its own. A clone made before opens as it is. The clone runs on a thread of its own, and
// window_clone_step opens it. 1, or 0 with a notice
int window_clone_open(const GuiWindowCtx *args)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (EMBED_ATOMIC_LOAD(&s_clone.state) != GUI_WINDOW_CLONE_IDLE)
    {
        cli_notice_post(&(CliNoticesCfg){.text = "A clone runs. Wait for its end.", .failed = 1});
        return 0;
    }
    char parent[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_git_err_msg_folder.opened_parent, CliGitErrMsgFolderCfg, .folder = parent,
                    .err_msg = &err_msg) ||
        !EMBED_CALL(cli_git_err_msg_folder.clone_folder, CliGitErrMsgFolderCfg, .url = args->name, .parent = parent,
                    .folder = s_clone.target, .err_msg = &err_msg))
    {
        why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "The window cannot clone the repository: ", .name = why);
        return 0;
    }
    char git[CLI_PATH_MAX_LEN];
    VerbaLinea git_line = {git, sizeof(git), 0ULL};
    mmgr_line_put(&git_line, s_clone.target);
    mmgr_line_put(&git_line, "/.git");
    if ((mmgr_line_finish(&git_line) != 0ULL) &&
        EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = git))
    {
        return EMBED_CALL(window_folder_window_open, GuiWindowCtx, .name = s_clone.target);
    }
    if (cellul.copy(&(CatenaFinitaCfg){.dst = s_clone.url, .src = args->name, .cap = sizeof(s_clone.url)}) == 0u)
    {
        cli_notice_post(&(CliNoticesCfg){.text = "The address of the repository is too long.", .failed = 1});
        return 0;
    }
    s_clone.thread = (CliThread){window_clone_run, &s_clone};
    // the state goes to running before the thread starts, and the thread's end stores the next state after this store
    EMBED_ATOMIC_STORE(&s_clone.state, GUI_WINDOW_CLONE_RUNNING);
    if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &s_clone.thread))
    {
        EMBED_ATOMIC_STORE(&s_clone.state, GUI_WINDOW_CLONE_IDLE);
        cli_notice_post(&(CliNoticesCfg){.text = "The clone could not start.", .failed = 1});
        return 0;
    }
    EMBED_CALL(window_joined_notice, GuiWindowCtx, .key = "The window clones the repository into ",
               .name = s_clone.target, .on = 0);
    return 1;
}

// the end of the clone taken on the window's thread: the repository opened in its own window, or why it failed
void window_clone_step(void)
{
    const embed_u32 state = EMBED_ATOMIC_LOAD(&s_clone.state);
    if (state == GUI_WINDOW_CLONE_DONE)
    {
        (void)EMBED_CALL(window_folder_window_open, GuiWindowCtx, .name = s_clone.target);
        EMBED_ATOMIC_STORE(&s_clone.state, GUI_WINDOW_CLONE_IDLE);
    }
    else if (state == GUI_WINDOW_CLONE_FAILED)
    {
        EMBED_CALL(window_failed_notice, GuiWindowCtx,
                   .key = "The window cannot clone the repository: ", .name = s_clone.why);
        EMBED_ATOMIC_STORE(&s_clone.state, GUI_WINDOW_CLONE_IDLE);
    }
}

// The states of the system's picker: none open, open, closed on a path, and closed with none
#define GUI_WINDOW_PICK_IDLE 0u
#define GUI_WINDOW_PICK_OPEN 1u
#define GUI_WINDOW_PICK_CHOSEN 2u
#define GUI_WINDOW_PICK_NONE 3u

// The system's picker for a command of File with no words, on a thread of its own. It holds the command, the kind of
// pick, the path that the user chose, and the thread. The window's thread writes the rest only while the state is
// GUI_WINDOW_PICK_IDLE. The picker's thread writes the path and the state, and then wakes the window
typedef struct
{
    char name[CLI_NAME_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    unsigned int type;
    CliThread thread;
    EMBED_ALIGN(64) embed_atomic_u32 state;
} GuiWindowPick;

static GuiWindowPick s_pick;

// the picker run on its own thread, with its end stored and the window woken
static void window_pick_run(void *context)
{
    GuiWindowPick *const pick = (GuiWindowPick *)context;
    const int chosen = EMBED_CALL(cli_path_capacity_internal.file_pick, CliPathCapacityCtx, .path_out = pick->path,
                                  .capacity_bytes = sizeof(pick->path), .type = pick->type);
    EMBED_ATOMIC_STORE(&pick->state, chosen ? GUI_WINDOW_PICK_CHOSEN : GUI_WINDOW_PICK_NONE);
    if (g_window_woken != NULL)
    {
        g_window_woken();
    }
}

// The system's picker opened for the command `name` of File, with the kind of pick in `at`. The window goes on while
// the picker is open, and window_pick_step runs the command on the path that the user chose. 1, or 0 with a notice
int window_pick_open(const GuiWindowCtx *args)
{
    if (EMBED_ATOMIC_LOAD(&s_pick.state) != GUI_WINDOW_PICK_IDLE)
    {
        cli_notice_post(
            &(CliNoticesCfg){.text = "The system's picker is open. Choose in it or close it.", .failed = 1});
        return 0;
    }
    if (cellul.copy(&(CatenaFinitaCfg){.dst = s_pick.name, .src = args->name, .cap = sizeof(s_pick.name)}) == 0u)
    {
        return 0;
    }
    s_pick.type = args->at;
    s_pick.thread = (CliThread){window_pick_run, &s_pick};
    // the state goes to open before the thread starts, and the thread's end stores the next state after this store
    EMBED_ATOMIC_STORE(&s_pick.state, GUI_WINDOW_PICK_OPEN);
    if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &s_pick.thread))
    {
        EMBED_ATOMIC_STORE(&s_pick.state, GUI_WINDOW_PICK_IDLE);
        cli_notice_post(&(CliNoticesCfg){.text = "The system's picker could not start.", .failed = 1});
        return 0;
    }
    return 1;
}

// The end of the picker, taken on the window's thread. Its command runs on the path that the user chose. A picker that
// the user closed with no path ends with no notice
void window_pick_step(const GuiWindowCtx *args)
{
    const embed_u32 state = EMBED_ATOMIC_LOAD(&s_pick.state);
    if (state == GUI_WINDOW_PICK_CHOSEN)
    {
        const char *const words[1] = {s_pick.path};
        (void)EMBED_CALL(window_file_run, GuiWindowCtx, .window = args->window, .name = s_pick.name, .words = words,
                         .count = 1u);
        args->window->pending = 1;
        EMBED_ATOMIC_STORE(&s_pick.state, GUI_WINDOW_PICK_IDLE);
    }
    else if (state == GUI_WINDOW_PICK_NONE)
    {
        EMBED_ATOMIC_STORE(&s_pick.state, GUI_WINDOW_PICK_IDLE);
    }
}

// the trust question asked in the dialog: Trust or Do not trust, the answer taken at the next tick
int window_trust_ask(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    static const char *const s_labels[2] = {"Trust", "Do not trust"};
    int trusted = 0;
    const int answered = cli_trust_answer(&(CliTrustTreeCfg){.tree = cli_command_line_root(), .trusted = &trusted});
    const char *const body =
        !answered
            ? "Its tools run the project's own code as they read it: build scripts, procedural macros, JavaScript "
              "configurations and git hooks. Until you trust it, that code stays off."
        : trusted ? "You trust this project. Its code can run when its tools read it."
                  : "You do not trust this project. Its code does not run when its tools read it.";
    if (!EMBED_CALL(gui_window_dialog_asking.ask, GuiWindowDialogAskCfg, .window = window,
                    .owner = (window->preferences.displayed && window->preferences.focused) ? CLI_VIEW_PREFERENCES
                                                                                            : CLI_VIEW_MAIN,
                    .title = "Trust this project?", .body = body, .labels = s_labels, .count = 2u,
                    .preferred = (answered && !trusted) ? 1u : 0u, .held = 0, .error = 0))
    {
        return 0;
    }
    window->trust_asked = 1;
    return 1;
}

// The trust question's answer, taken once the dialog ends. Trust or Do not trust goes into the store for the tree, and
// a close stores nothing
void window_trust_answered(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (!window->trust_asked || (window->dialog_answer.type == GUI_DIALOG_NOTHING))
    {
        return;
    }
    const GuiDialogChange answer = window->dialog_answer;
    window->trust_asked = 0;
    window->dialog_answer = (GuiDialogChange){GUI_DIALOG_NOTHING, GUI_DIALOG_BUTTONS_MAX};
    if (answer.type != GUI_DIALOG_ANSWERED)
    {
        return;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_trust_folder.answer_set, CliTrustFolderCfg, .folder = cli_command_line_root(),
                    .trusted_value = answer.button == 0u, .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "The answer could not be retained: ", .name = why);
        return;
    }
    cli_notice_post(&(CliNoticesCfg){
        .text = (answer.button == 0u) ? "You trust this project." : "You do not trust this project.", .failed = 0});
    window->pending = 1;
}

// A script plugin's question of a right asked in the dialog: Allow or Do not allow. The window asks only while no
// dialog shows and no trust question waits. A dialog that does not open refuses the calls of that right
void window_rights_ask(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (window->rights_asked || window->trust_asked || window->dialog.displayed)
    {
        return;
    }
    char title[CLI_NAME_MAX_LEN + 64u];
    char body[512];
    VerbaLinea titled = {title, sizeof(title), 0ULL};
    VerbaLinea bodied = {body, sizeof(body), 0ULL};
    if (!EMBED_CALL(cli_scripts_question_table.question, CliScriptsQuestionCfg, .title = &titled, .body = &bodied))
    {
        return;
    }
    (void)mmgr_line_finish(&titled);
    (void)mmgr_line_finish(&bodied);
    static const char *const s_labels[2] = {"Allow", "Do not allow"};
    window->rights_asked = EMBED_CALL(
        gui_window_dialog_asking.ask, GuiWindowDialogAskCfg, .window = window,
        .owner = (window->preferences.displayed && window->preferences.focused) ? CLI_VIEW_PREFERENCES : CLI_VIEW_MAIN,
        .title = title, .body = body, .labels = s_labels, .count = 2u, .preferred = 1u, .held = 0, .error = 0);
    if (!window->rights_asked)
    {
        EMBED_CALL(cli_scripts_question_table.answered, CliScriptsQuestionCfg, .answer = CLI_SCRIPTS_UNASKED);
    }
}

// The question's answer, taken once the dialog ends. Allow or Do not allow goes into the plugin's store, and a close
// stores nothing. Each call that waits on the right gets its answer
void window_rights_answered(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (!window->rights_asked || (window->dialog_answer.type == GUI_DIALOG_NOTHING))
    {
        return;
    }
    const GuiDialogChange answer = window->dialog_answer;
    window->rights_asked = 0;
    window->dialog_answer = (GuiDialogChange){GUI_DIALOG_NOTHING, GUI_DIALOG_BUTTONS_MAX};
    const unsigned int given = (answer.type != GUI_DIALOG_ANSWERED) ? CLI_SCRIPTS_UNASKED
                               : (answer.button == 0u)              ? CLI_SCRIPTS_ALLOWED
                                                                    : CLI_SCRIPTS_REFUSED;
    EMBED_CALL(cli_scripts_question_table.answered, CliScriptsQuestionCfg, .answer = given);
    window->pending = 1;
}

// the Run pane's row commands run here: whether `name` is one
int window_jobs_is(const GuiWindowCtx *args)
{
    static const char *const s_jobs_commands[] = {"job-start",   "job-stop",        "job-edit",         "job-copy-path",
                                                  "output-copy", "output-copy-all", "output-select-all"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_jobs_commands,
                      .count = sizeof(s_jobs_commands) / sizeof(s_jobs_commands[0]));
}

// A job's commands with its id as the first of `words`, `count` of them. Start chooses the job, saves the tabs and
// starts it. Stop chooses it and stops its run. Edit opens the job's file, and Copy path copies the file's path.
//
// A line's Copy copies the line of the row that the word numbers. Copy all copies each line of the displayed run, each
// ended. Select all selects each line of the displayed run, and Copy then copies them all. 1 where one ran, 0 where
// the window refused it with a notice
int window_jobs_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "output-select-all"))
    {
        cli_job_runs_select_all();
        if (!cli_job_runs_selected())
        {
            cli_notice_post(&(CliNoticesCfg){.text = "No run is on display to select.", .failed = 1});
        }
        window->pending = 1;
        return cli_job_runs_selected();
    }
    // Copy of a line while Select all holds the lines copies each line, as Copy all does
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "output-copy-all") ||
        (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "output-copy") && cli_job_runs_selected()))
    {
        // the lines go in a cell of the temporary tier for this call alone
        PlatformText text;
        platform_text_begun(&text, GUI_WINDOW_CLIPBOARD_BYTES, platform_place_g_cli_view_owner,
                            PLATFORM_TIER_TEMPORARY);
        const unsigned int rows = EMBED_CALL(cli_job_runs_row.rows, CliJobRunsRowCfg, .row_at = 0u);
        for (unsigned int row = 0u; (text.cell != NULL) && (row < rows); row += 1u)
        {
            CliJobRunLine line;
            if (EMBED_CALL(cli_job_runs_row.line, CliJobRunsRowCfg, .row_at = row, .line_out = &line))
            {
                mmgr_line_put_n(&text.line, line.text, line.length);
                mmgr_line_ch(&text.line, '\n');
            }
        }
        const unsigned long long length = (text.cell != NULL) ? mmgr_line_finish(&text.line) : 0ULL;
        if (length != 0ULL)
        {
            (void)cli_clipboard_text_write(&(CliSizeTextCtx){.size = length, .text = platform_text_bytes(&text)});
        }
        platform_text_ended(&text);
        if (length == 0ULL)
        {
            cli_notice_post(&(CliNoticesCfg){
                .text = "There is no output to copy, or the output is too large for the clipboard.", .failed = 1});
        }
        return length != 0ULL;
    }
    if (args->count == 0u)
    {
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
    }
    const char *const first = args->words[0];
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "output-copy"))
    {
        const char *stop = NULL;
        const unsigned long long row = cellul.to_ulong(&(TransfiguroCfg){.src = first, .end = &stop});
        CliJobRunLine line;
        // the row's number is far inside what an unsigned int counts where the store has such a row
        if ((stop == first) || (row > 0xffffffffULL) ||
            !EMBED_CALL(cli_job_runs_row.line, CliJobRunsRowCfg, .row_at = (unsigned int)row, .line_out = &line))
        {
            cli_notice_post(&(CliNoticesCfg){.text = "The row is not an output line.", .failed = 1});
            return 0;
        }
        (void)cli_clipboard_text_write(&(CliSizeTextCtx){.size = line.length, .text = line.text});
        return 1;
    }
    const int copy_path = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "job-copy-path");
    char path[CLI_PATH_MAX_LEN];
    path[0] = '\0';
    if (!EMBED_CALL(cli_job_runs_row.choose, CliJobRunsRowCfg, .id = first, .path_out = path, .chosen_stays = copy_path))
    {
        cli_notice_post(&(CliNoticesCfg){.text = "No job has this ID.", .failed = 1});
        return 0;
    }
    if (copy_path)
    {
        EMBED_CALL(window_clipboard_put, GuiWindowCtx, .name = path);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "job-edit"))
    {
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = path, .place = NULL);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "job-stop"))
    {
        return EMBED_CALL(cli_job_runs_run.stop, CliJobRunsRunCfg, .root = cli_command_line_root());
    }
    window_save_all(window);
    return EMBED_CALL(cli_job_runs_run.start, CliJobRunsRunCfg, .root = cli_command_line_root());
}
