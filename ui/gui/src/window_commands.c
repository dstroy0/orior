// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_commands.c: the commands that the window runs. It finds the part of the window that a command is for,
// and writes where each command got to.
#include "../../../includes/messages/messages.h"
#include "window_internal.h"
#include "../../../includes/command_line/cli_internal_calls.h"

// The commands the parts' menus run with their rows' `words`, `count` of them. A path opens, or a folder of the tree
// opens or closes. A path, a commit's id or its message goes on the clipboard. The explorer lists again or its folders
// close.
//
// The tab of a path closes, or every tab but it. A file opens in a window of its own. A commit's files open or close.
// Returns 1, or 0 where `name` is none of them
EMBED_INLINE int window_words_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    const char *const first = (args->count != 0u) ? args->words[0] : "";
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-open"))
    {
        if ((args->count != 0u) && !cli_files_explorer_open(&(CliFilesExplorerCfg){.path = first}))
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = first, .place = NULL);
        }
        return 1;
    }
    // the file opened in a window of its own on the same tree, which starts this program again with the file
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-open-window") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-new-window"))
    {
        // a start that fails says why in its notice
        if (args->count == 0u)
        {
            (void)EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
            return 1;
        }
        (void)EMBED_CALL(window_folder_window_open, GuiWindowCtx, .name = cli_command_line_root(), .words = args->words,
                         .count = 1u);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-copy-path") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "commit-copy-id"))
    {
        if (args->count != 0u)
        {
            EMBED_CALL(window_clipboard_put, GuiWindowCtx, .name = first);
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "commit-copy-message"))
    {
        char text[GUI_WINDOW_MESSAGE_MAX];
        VerbaLinea out = {text, sizeof(text), 0ULL};
        if ((args->count != 0u) &&
            EMBED_CALL(cli_git_log.message, CliGitLogCfg, .name = first, .out = &out,
                       .root = cli_command_line_root()) &&
            mmgr_line_finish(&out))
        {
            EMBED_CALL(window_clipboard_put, GuiWindowCtx, .name = text);
        }
        return 1;
    }
    // Cut and Copy keep the row's path and whether it moves, until the next of them
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-cut") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-copy"))
    {
        VerbaLinea retained = {g_window_files_clipboard, sizeof(g_window_files_clipboard), 0ULL};
        mmgr_line_put(&retained, first);
        g_window_files_clipboard_moves = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-cut");
        if (mmgr_line_finish(&retained) == 0ULL)
        {
            g_window_files_clipboard[0] = '\0';
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-paste"))
    {
        EMBED_CALL(window_files_pasted, GuiWindowCtx, .window = window, .name = first);
        return 1;
    }
    // a terminal opened in the row's folder
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-terminal"))
    {
        char folder[CLI_PATH_MAX_LEN];
        char whole[CLI_PATH_MAX_LEN];
        if (EMBED_CALL(window_row_folder, GuiWindowCtx, .name = first, .value_out = folder))
        {
            EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = cli_command_line_root(), .relative = folder,
                       .joined = whole);
            const char *const words[1] = {whole};
            (void)cli_terminal_tabs_command(&(CliTerminalTabsCfg){.name = "new", .words = words, .count = 1u});
            EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
        }
        return 1;
    }
    // Select for Compare keeps the row's file, and Compare with Selected shows it beside the row's file
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-select-compare"))
    {
        VerbaLinea retained = {g_window_files_compared, sizeof(g_window_files_compared), 0ULL};
        mmgr_line_put(&retained, first);
        if (mmgr_line_finish(&retained) == 0ULL)
        {
            g_window_files_compared[0] = '\0';
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-compare"))
    {
        EMBED_CALL(window_files_compared, GuiWindowCtx, .window = window, .name = first,
                   .value = (args->count > 1u) ? args->words[1] : g_window_files_compared);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "explorer-refresh"))
    {
        cli_files_explorer_refresh();
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "explorer-collapse"))
    {
        cli_files_explorer_collapse();
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-close"))
    {
        const unsigned int at = EMBED_CALL(window_tab_at, GuiWindowCtx, .name = first);
        if (at < cli_view_count())
        {
            EMBED_CALL(window_tab_close, GuiWindowCtx, .window = window, .at = at);
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-close-others"))
    {
        // every other view closed once, the last first, a changed one located for a second close
        char key[CLI_NAME_MAX_LEN];
        for (unsigned int at = cli_view_count(); at > 0u; at -= 1u)
        {
            if (cli_view_key(&(CliViewAtCfg){.at = at - 1u, .key_out = key}) &&
                !cellul.eq(&(CatenaFinitaCfg){.src = key, .other = first, .cap = CLI_NAME_MAX_LEN}))
            {
                EMBED_CALL(window_tab_close, GuiWindowCtx, .window = window, .at = at - 1u);
            }
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "commit-files"))
    {
        (void)EMBED_CALL(cli_git_log.toggle_id, CliGitLogCfg, .name = first, .root = cli_command_line_root());
        return 1;
    }
    return 0;
}

// A Comms command run by the CLI. The Comms pane shows in the panel at the foot where the command shows a view of it.
// The text it answers goes on the clipboard, and the file it answers opens. Returns 1, or 0 where `name` is no Comms
// command
EMBED_INLINE int window_comms_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    char clipboard_text[GUI_WINDOW_MESSAGE_MAX];
    char open_text[CLI_PATH_MAX_LEN];
    VerbaLinea clipboard = {clipboard_text, sizeof(clipboard_text), 0ULL};
    VerbaLinea open_out = {open_text, sizeof(open_text), 0ULL};
    int displayed = 0;
    if (!EMBED_CALL(cli_comms_command.run, CliCommsCommandCfg, .name = args->name, .words = args->words,
                    .count = args->count, .clipboard = &clipboard, .open_out = &open_out, .displayed_out = &displayed))
    {
        return 0;
    }
    for (unsigned int at = 0u; displayed && (at < g_gui_tools_count); at += 1u)
    {
        // the tools are fewer than an int counts
        if (cellul.eq(&(CatenaFinitaCfg){.src = g_gui_tools[at].name, .other = "comms", .cap = 16ULL}) &&
            (window->side_menu.foot != (int)at))
        {
            EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = at);
        }
    }
    if (mmgr_line_finish(&clipboard) != 0ULL)
    {
        EMBED_CALL(window_clipboard_put, GuiWindowCtx, .name = clipboard_text);
    }
    if (mmgr_line_finish(&open_out) != 0ULL)
    {
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = open_text, .place = NULL);
    }
    window->pending = 1;
    return 1;
}

// The commands of the view's changes and its crumbs. The cursor goes to a declaration's line, its word the line. The
// crumbs show or not by their word `on` or `off`, else they turn. The change at the cursor's line shows. The cursor
// goes on the change after or before it. Returns 1, or 0 where `name` is none of them
EMBED_INLINE int window_widgets_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    const char *const first = (args->count != 0u) ? args->words[0] : "";
    const unsigned long long line = (window->editor.frame != NULL) ? window->editor.frame->cursor.line : 0ULL;
    const int next = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "next-change");
    CliPosition place = {0ULL, 0ULL};
    int placed = 0;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "symbol-go"))
    {
        placed = EMBED_CALL(cli_crumbs.go, CliCrumbsCfg, .text = first, .place_out = &place);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "breadcrumbs"))
    {
        const int on = EMBED_CALL(window_is, GuiWindowCtx, .name = first, .key = "on");
        const int off = EMBED_CALL(window_is, GuiWindowCtx, .name = first, .key = "off");
        EMBED_CALL(cli_crumbs.displayed_set, CliCrumbsCfg,
                   .on = on || (!off && !EMBED_CALL(cli_crumbs.displayed, CliCrumbsCfg, .at = 0u)));
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_VIEW);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "change-peek"))
    {
        (void)EMBED_CALL(gui_change_peek.show, GuiChangePeekCfg,
                         .key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u), .line = line);
    }
    else if ((next || EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "previous-change")) &&
             EMBED_CALL(window_work_compares, GuiWindowCtx, .at = 0u))
    {
        // The diff or merge view takes the id as a key of that name, as the editor's view does. The view is over the
        // editor or in the floated window
        (void)EMBED_CALL(gui_work.key, GuiWorkCfg, .work = &g_window_work,
                         .frame = (window->floated_part == GUI_FLOATED_WORK) ? &window->floated_frame : &window->frame,
                         .glyphs = &window->glyphs, .name = name);
        window->pending = 1;
    }
    else if (next || EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "previous-change"))
    {
        placed = EMBED_CALL(gui_change_peek.step, GuiChangePeekCfg,
                            .key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u), .line = line,
                            .by = next ? 1 : -1, .line_out = &place.line);
    }
    else
    {
        return 0;
    }
    if (placed)
    {
        const CliViewInput positioned = {.type = CLI_VIEW_POSITION, .row = place.line, .column = place.col};
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 1);
        EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &positioned, .edited = 0);
    }
    return 1;
}

// The name at `line`, `col` of the view displayed, the file at `path`, renamed to `name` in every file of the tree.
// Returns 1 with the count of places and files in a notice, or 0 with why in a notice
EMBED_INLINE int window_rename_applied(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    unsigned int files = 0u;
    // a place in a file is far inside what an unsigned int counts
    const int written = cli_references_rename(&(CliReferencesPlaceCfg){.path = args->key,
                                                                       .line = (unsigned int)args->place->line,
                                                                       .col = (unsigned int)args->place->col,
                                                                       .name = args->name,
                                                                       .root = cli_command_line_root(),
                                                                       .rows = window->rows,
                                                                       .columns = window->columns,
                                                                       .files_out = &files,
                                                                       .err_msg = &err_msg});
    if (written <= 0)
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : cli_message("window-notice.no-symbol"), .failed = 1});
        return 0;
    }
    char said[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea line = {said, sizeof(said), 0ULL};
    // each count with its own singular and plural, then the two and the new name in one sentence
    char places[CLI_NAME_MAX_LEN];
    char renamed[CLI_NAME_MAX_LEN];
    VerbaLinea places_line = {places, sizeof(places), 0ULL};
    VerbaLinea renamed_line = {renamed, sizeof(renamed), 0ULL};
    cli_message_put(&(CliMessageCfg){.id = (written == 1) ? "window-commands.place" : "window-commands.places",
                                     .out = &places_line,
                                     .number_names = (const char *const[]){"count"},
                                     // an int that is positive counts the places written
                                     .numbers = (const unsigned long long[]){(unsigned long long)written},
                                     .number_count = 1u});
    cli_message_put(&(CliMessageCfg){.id = (files == 1u) ? "window-commands.file" : "window-commands.files",
                                     .out = &renamed_line,
                                     .number_names = (const char *const[]){"count"},
                                     .numbers = (const unsigned long long[]){files},
                                     .number_count = 1u});
    (void)mmgr_line_finish(&places_line);
    (void)mmgr_line_finish(&renamed_line);
    cli_message_put(&(CliMessageCfg){.id = "window-commands.renamed",
                                     .out = &line,
                                     .names = (const char *const[]){"places", "files", "name"},
                                     .values = (const char *const[]){places, renamed, args->name},
                                     .count = 3u});
    (void)mmgr_line_finish(&line);
    cli_notice_post(&(CliNoticesCfg){.text = said, .failed = 0});
    EMBED_CALL(window_displayed, GuiWindowCtx, .window = window);
    return 1;
}

// the rename box's name accepted: the name the box opened on renamed to the box's text, and the box closed
void window_rename_accepted(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    char path[CLI_PATH_MAX_LEN];
    const CliPosition place = window->rename.from;
    char name[CLI_NAME_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = name, .src = window->rename.text, .bytes = sizeof(name)});
    EMBED_CALL(gui_rename.close, GuiRenameCfg, .rename = &window->rename);
    if ((key != NULL) && EMBED_CALL(cli_view_path_type.path, CliViewPathTypeCfg, .key = key, .path_out = path))
    {
        (void)EMBED_CALL(window_rename_applied, GuiWindowCtx, .window = window, .key = path, .place = &place,
                         .name = name);
    }
}

// Go to Definition, Find All References and Rename Symbol, each on the name at the cursor of the view displayed. The
// first opens the file at the declaration the hover shows first. The second finds the references and shows the
// References pane. The third renames the name to the word given, or opens the rename box over the name where the words
// give none.
//
// Peek Definition and Peek References show the same results in the reference peek. Show Call Hierarchy
// shows the callers in the References pane, and Peek Call Hierarchy shows them in the peek. Returns 1, or 0 with why
// in a notice
EMBED_INLINE int window_symbol_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    char path[CLI_PATH_MAX_LEN];
    CliPosition cursor = {0ULL, 0ULL};
    if ((key == NULL) || !EMBED_CALL(cli_view_path_type.path, CliViewPathTypeCfg, .key = key, .path_out = path) ||
        !cli_view_cursor(&(CliViewCursorCfg){.key = key, .cursor = &cursor, .anchor = NULL}))
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("editor.no-file"), .failed = 1});
        return 0;
    }
    const int peek_definition = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "peek-definition");
    if (peek_definition || EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "definition"))
    {
        unsigned long long from = 0ULL;
        unsigned long long to = 0ULL;
        char word_found[CLI_NAME_MAX_LEN];
        if (!EMBED_CALL(cli_view_line.word_at, CliViewLineCfg, .key = key, .line_value = cursor.line,
                        .col_value = cursor.col, .from = &from, .to = &to, .word_text = word_found,
                        .capacity = sizeof(word_found)))
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("editor.no-symbol"), .failed = 1});
            return 0;
        }
        char found[CLI_PATH_MAX_LEN];
        unsigned long long line = 0ULL;
        unsigned long long col = 0ULL;
        // a line of a file is far inside what an unsigned int counts
        if (!cli_references_definition(&(CliReferencesPlaceCfg){.root = cli_command_line_root(),
                                                                .path = path,
                                                                .key = key,
                                                                .line = (unsigned int)cursor.line,
                                                                .name = word_found,
                                                                .path_out = found,
                                                                .line_out = &line,
                                                                .col_out = &col}))
        {
            cli_notice_post(
                &(CliNoticesCfg){.text = cli_message("window-commands.window-cannot-find-declaration"), .failed = 1});
            return 0;
        }
        const CliPosition place = {line, col};
        if (peek_definition)
        {
            return EMBED_CALL(gui_reference_peek.open, GuiReferencePeekCfg, .from = GUI_REFERENCE_PEEK_ONE, .key = key,
                              .line = cursor.line, .path = found, .position = place, .root = cli_command_line_root());
        }
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = found, .place = &place);
        return 1;
    }
    // The references of the name at the cursor, or the callers of the function on the cursor's line. They go in the
    // reference peek under the cursor's line for a peek, else in the References pane
    const int peek_callers = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "peek-call-hierarchy");
    const int peek_references = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "peek-references");
    const int callers = peek_callers || EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "show-call-hierarchy");
    if (callers || peek_references || EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "find-all-references"))
    {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        // a place in a file is far inside what an unsigned int counts
        const CliReferencesPlaceCfg place = {.path = path,
                                             .line = (unsigned int)cursor.line,
                                             .col = (unsigned int)cursor.col,
                                             .root = cli_command_line_root(),
                                             .err_msg = &err_msg};
        const int found = callers ? cli_references_callers(&place) : cli_references_find(&place);
        if (found != 1)
        {
            const char *const none =
                callers ? cli_message("window-notice.no-function") : cli_message("window-notice.no-symbol");
            cli_notice_post(&(CliNoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : none, .failed = 1});
            return 0;
        }
        if (peek_callers || peek_references)
        {
            // the callers' title names the function that they call
            char function[CLI_NAME_MAX_LEN];
            char report[CLI_ERR_MSG_MAX_LEN];
            unsigned long long reported = 0ULL;
            (void)cli_references_report(
                &(CliReferencesLengthCfg){.length_out = &reported, .text_out = report, .name_out = function});
            if (!EMBED_CALL(gui_reference_peek.open, GuiReferencePeekCfg, .from = GUI_REFERENCE_PEEK_TABLE, .key = key,
                            .line = cursor.line, .path = path, .name = peek_callers ? function : NULL,
                            .root = cli_command_line_root()))
            {
                cli_notice_post(&(CliNoticesCfg){.text = cli_message("reference-peek.no-results"), .failed = 1});
                return 0;
            }
            return 1;
        }
        // the References pane displayed where it is not, its rows read anew
        const unsigned int tool = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = "references");
        // the tools are fewer than an int counts
        if ((tool < g_gui_tools_count) && (window->side_menu.displayed != (int)tool))
        {
            EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = tool);
        }
        else
        {
            EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_DISPLAYED);
        }
        return 1;
    }
    if (args->count != 0u)
    {
        return EMBED_CALL(window_rename_applied, GuiWindowCtx, .window = window, .key = path, .place = &cursor,
                          .name = args->words[0]);
    }
    if (!EMBED_CALL(gui_rename.open, GuiRenameCfg, .rename = &window->rename, .key = key))
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("editor.no-symbol"), .failed = 1});
        return 0;
    }
    return 1;
}

// The Run menu's test commands, which the Testing pane's buttons run too. A run saves every view first. Run Tests runs
// the tree's tests, and Run Tests with Coverage runs them with coverage. Rerun Failed Tests runs again the tests whose
// last outcome failed, and Cancel Test Run stops the run. Run Tests in Parallel turns the spread over the cores on or
// off, from its word or from where it is. 1 where `name` is one of them, else 0
EMBED_INLINE int window_tests_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    const int failed = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "rerun-failed-tests");
    const int cover = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "cover-tests");
    if (failed || cover || EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "run-tests"))
    {
        EMBED_CALL(window_tabs_save, GuiWindowCtx, .window = window);
        (void)EMBED_CALL(cli_tests_pane.run, CliTestsPaneCfg, .root = cli_command_line_root(), .failed = failed,
                         .cover = cover);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "cancel-test-run"))
    {
        EMBED_CALL(cli_tests_pane.stop, CliTestsPaneCfg, .at = 0u);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "parallel-tests"))
    {
        EMBED_CALL(cli_tests_pane.parallel_set, CliTestsPaneCfg,
                   .on = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                    .on = EMBED_CALL(cli_tests_pane.parallel, CliTestsPaneCfg, .at = 0u)));
    }
    else
    {
        return 0;
    }
    window->pending = 1;
    return 1;
}

// The commands of the Changes, Problems, Search, Git and Plugins panes, which their tools run too. A Changes command
// runs in the pane's own code. A commit saves every view first, and a roll back reads the open views of its files
// again. Check the Project starts the check of the tree, or stops the check that runs.
//
// A Search choice turns, and the Git choice of repository moves on. A Plugins command takes its first word as the
// number of a panel, a tab or an action. The Sessions menu's Pull is a console row, and it runs as that row. 1 where
// `name` is one of them, else 0
EMBED_INLINE int window_panes_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "check-project"))
    {
        cli_servers_problems_check(&(CliServersProblemsCfg){.root = cli_command_line_root()});
        window->pending = 1;
        return 1;
    }
    if ((args->item != NULL) && args->item->console)
    {
        return 0;
    }
    if (!EMBED_CALL(gui_changes_command_table.run, GuiPaneCfg, .name = args->name, .root = cli_command_line_root(),
                    .save_all = window_save_all, .file_reread = window_file_reread, .context = window) &&
        !EMBED_CALL(gui_search_command_table.run, GuiPaneCfg, .name = args->name) &&
        !EMBED_CALL(gui_git_command_table.run, GuiPaneCfg, .name = args->name, .root = cli_command_line_root()) &&
        !EMBED_CALL(gui_plugin_panels_command_table.run, GuiPaneCfg, .name = args->name,
                    .text = (args->count != 0u) ? args->words[0] : NULL))
    {
        return 0;
    }
    window->pending = 1;
    return 1;
}

// The editor's split as its commands run it. Split Right and Split Down open the split in their direction, or turn
// an open split that way. The view beside is the view on display before, else the view on display. A tab's Split
// Right and Split Down put that tab's view beside.
//
// Open to the Side opens its file in the other half, else the view on display before. Move Editor into Next Group gives
// the keys to the other half, and Join All Editor Groups shuts the split. Returns 1, or 0 where `name` is no command of
// the split
EMBED_INLINE int window_split_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    const int right = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "split-right") ||
                      EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-split-right");
    const int down = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "split-down") ||
                     EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-split-down");
    const int tab = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-split-right") ||
                    EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-split-down");
    const int displayed = cli_view_displayed();
    const int last = cli_view_last();
    if (right || down)
    {
        const unsigned int at = (tab && (args->count != 0u))
                                    ? EMBED_CALL(window_tab_at, GuiWindowCtx, .name = args->words[0])
                                    : cli_view_count();
        // the tab's view where it is not the one on display, else the one on display before, else the one on display
        const int other = (last >= 0) ? last : displayed;
        // the count of views is far inside what an int counts
        const int beside = ((at < cli_view_count()) && ((int)at != displayed)) ? (int)at : other;
        if ((cli_view_beside() < 0) && (beside >= 0))
        {
            cli_view_beside_show(&(CliViewAtCfg){.at = (unsigned int)beside});
        }
        EMBED_CALL(gui_frame_displayed.split, GuiFrameDisplayedCfg, .frame = &window->frame,
                   .displayed = down ? GUI_FRAME_SPLIT_DOWN : GUI_FRAME_SPLIT_RIGHT,
                   .second = window->frame.split_second);
        EMBED_CALL(window_view_resize, GuiWindowCtx, .window = window);
        EMBED_CALL(window_split_follow, GuiWindowCtx, .window = window);
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0, .on = 0);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "open-to-the-side"))
    {
        // The file opens on display in the editor's half, and the view on display before goes beside it. Then the
        // halves turn, and the file is in the other half with the keys. A file of the other half trades places as
        // it shows, and the follow turns the halves
        const int before = cli_view_beside();
        if (args->count != 0u)
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = args->words[0], .place = NULL);
        }
        else if (last >= 0)
        {
            cli_view_show(&(CliViewAtCfg){.at = (unsigned int)last});
        }
        const int opened = cli_view_displayed();
        if ((displayed >= 0) && (opened >= 0) && (opened != displayed) && (opened != before))
        {
            cli_view_beside_show(&(CliViewAtCfg){.at = (unsigned int)displayed});
            const int open = window->frame.split_mode != GUI_FRAME_SPLIT_OFF;
            EMBED_CALL(gui_frame_displayed.split, GuiFrameDisplayedCfg, .frame = &window->frame,
                       .displayed = open ? window->frame.split_mode : GUI_FRAME_SPLIT_RIGHT,
                       .second = open ? !window->frame.split_second : 1);
            EMBED_CALL(window_view_resize, GuiWindowCtx, .window = window);
        }
        EMBED_CALL(window_split_follow, GuiWindowCtx, .window = window);
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0, .on = 0);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "move-editor-into-next-group"))
    {
        EMBED_CALL(window_split_move, GuiWindowCtx, .window = window);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "join-all-editor-groups"))
    {
        cli_view_beside_close();
        EMBED_CALL(window_split_follow, GuiWindowCtx, .window = window);
        return 1;
    }
    return 0;
}

// A command of the catalog that impero runs at a terminal or in its console. The window runs it itself on a bounded
// job, as impero runs it, and what it writes prints on a printed tab of the terminal. 1 where `name` is such a command,
// whether the job starts or a notice tells why not; 0 where it is not one. The `item` that a person chose says which
// item of the name it is
EMBED_INLINE int window_terminal_item_run(const GuiWindowCtx *args)
{
    if (!EMBED_CALL(cli_command_job.is, CliCommandJobCfg, .name = args->name, .item = args->item))
    {
        return 0;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_command_job.start, CliCommandJobCfg, .name = args->name, .item = args->item,
                    .words = args->words, .count = args->count, .root = cli_command_line_root(), .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
        return 1;
    }
    EMBED_CALL(window_terminal, GuiWindowCtx, .window = args->window);
    return 1;
}

// The language servers that no open tab needs stopped: those that have none of the tabs' files open. The paths go in
// one cell of the temporary tier for this call alone. It holds a path's room for each tab and then a pointer to each.
// A notice tells how many stopped
EMBED_INLINE void window_servers_idle_stop(const GuiWindowCtx *args)
{
    (void)args;
    const unsigned int count = cli_view_count();
    const unsigned long long rooms = (unsigned long long)count * CLI_PATH_MAX_LEN;
    char *const cell = (count != 0u) ? g_platform_guard->temporary_buf_alloc(
                                           rooms + ((unsigned long long)count * sizeof(const char *)), g_cli_view_owner)
                                     : NULL;
    // Explicit cast reads the cell past the rooms, a whole number of pointers' alignment, as the pointers to them
    const char **const paths = (cell != NULL) ? (const char **)(void *)(cell + rooms) : NULL;
    unsigned int given = 0u;
    for (unsigned int at = 0u; (cell != NULL) && (at < count); at += 1u)
    {
        char *const path = cell + ((unsigned long long)at * CLI_PATH_MAX_LEN);
        if (cli_view_path_at(&(CliViewAtCfg){.at = at, .path_out = path}))
        {
            paths[given] = path;
            given += 1u;
        }
    }
    const unsigned int stopped = ((count == 0u) || (cell != NULL))
                                     ? cli_servers_stop_idle(&(CliServersPathsCfg){.paths = paths, .count = given})
                                     : 0u;
    g_platform_guard->buf_release(cell, g_cli_view_owner);
    char said[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea line = {said, sizeof(said), 0ULL};
    cli_message_put(&(CliMessageCfg){.id = "window-commands.language-servers-stopped",
                                     .out = &line,
                                     .number_names = (const char *const[]){"stopped"},
                                     .numbers = (const unsigned long long[]){(unsigned long long)(stopped)},
                                     .number_count = 1u});
    (void)mmgr_line_finish(&line);
    cli_notice_post(&(CliNoticesCfg){.text = said, .failed = 0});
}

// The number of a cursor of the view in the word `word` into `number_out`: 1, or 0 where the word is no number or the
// number is past CLI_VIEW_CURSORS
static int window_cursor_number(const char *word, unsigned int *number_out)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = word, .cap = CLI_NAME_MAX_LEN});
    unsigned long long end = 0ULL;
    const unsigned long long number =
        EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = word, .at = 0ULL, .size = size, .end = &end);
    if ((size == 0ULL) || (end != size) || (number > (unsigned long long)CLI_VIEW_CURSORS))
    {
        return 0;
    }
    // the number is no more than CLI_VIEW_CURSORS, which an unsigned int counts
    *number_out = (unsigned int)number;
    return 1;
}

// The place `<line>:<col>` of `text` at `at`, each counted from 1 as Go to Line counts them, into `place_out` counted
// from 0, and the place past it into `end_out`. Returns 1, or 0 where no such place is there
static int window_place_read(const char *text, unsigned long long size, unsigned long long at, CliPosition *place_out,
                             unsigned long long *end_out)
{
    unsigned long long line_end = at;
    const unsigned long long line =
        EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = text, .at = at, .size = size, .end = &line_end);
    if ((line_end == at) || (line_end >= size) || (text[line_end] != ':'))
    {
        return 0;
    }
    unsigned long long col_end = line_end + 1ULL;
    const unsigned long long col = EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = text,
                                              .at = line_end + 1ULL, .size = size, .end = &col_end);
    if ((col_end == line_end + 1ULL) || (line == 0ULL) || (col == 0ULL))
    {
        return 0;
    }
    *place_out = (CliPosition){line - 1ULL, col - 1ULL};
    *end_out = col_end;
    return 1;
}

// The word `<line>:<col>` or `<anchor line>:<anchor col>-<line>:<col>` read into the cursor's `anchor_out` and
// `place_out`. A single place puts both there. Returns 1, or 0 where the word is neither
static int window_cursor_places(const char *word, CliPosition *anchor_out, CliPosition *place_out)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = word, .cap = CLI_NAME_MAX_LEN});
    unsigned long long end = 0ULL;
    if (!window_place_read(word, size, 0ULL, anchor_out, &end))
    {
        return 0;
    }
    if (end == size)
    {
        *place_out = *anchor_out;
        return 1;
    }
    unsigned long long last = end;
    return (word[end] == '-') && window_place_read(word, size, end + 1ULL, place_out, &last) && (last == size);
}

// Whether the command `name` goes to the view by its name. The catalog's item says that it needs the editor, and the
// view says that it runs the name
EMBED_INLINE int window_view_named(const GuiWindowCtx *args)
{
    CliItem item;
    return cli_menus_named(&(CliMenusCfg){.name = args->name, .item = &item}) && (item.needs != NULL) &&
           EMBED_CALL(window_is, GuiWindowCtx, .name = item.needs, .key = "editor") &&
           cli_view_command_known(&(CliViewAtCfg){.key = args->name});
}

// The command `name` run with its `count` `words`, whoever asked for it. The catalog's `item` comes where a person
// chose a row or pressed the keys of one, and NULL where the command comes by its name alone
int window_command_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    // 1 where a branch below runs the command, 0 where its part refused it or none takes it. Also where the command got
    // to, a branch of the window's own until a fall below says other
    int ran = 1;
    const char *part = "window";
    // what came of it where a fall below says, else ran or refused as `ran` says
    const char *outcome = NULL;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "exit"))
    {
        window->closing = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "next-display"))
    {
        // the view's thread orders the move of the system, and the system moves the window
        window->displays_moved += 1u;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "preferences") && (args->count >= 2u))
    {
        // a setting the CLI wrote to settings.json as it sent it here, its key and its text the command's words
        EMBED_CALL(window_setting_apply, GuiWindowCtx, .window = window, .key = args->words[0],
                   .value = args->words[1]);
        EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 1);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "preferences"))
    {
        EMBED_CALL(window_preferences_toggle, GuiWindowCtx, .window = window);
        // Preferences opened lists its rows anew from the settings as they are, which the CLI writes to as it goes
        char folder[CLI_PATH_MAX_LEN];
        if (window->preferences.displayed &&
            EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder))
        {
            CliStateEntries fresh =
                cli_state_entries_alloc(&(CliStateEntriesCfg){.folder = folder, .owner = g_cli_view_owner});
            EMBED_CALL(window_preference_rows_read, GuiWindowCtx, .window = window, .entries = &fresh);
            cli_state_entries_release(&(CliStateEntriesCfg){.entries = &fresh});
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "open-user-settings-json") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "open-workspace-settings-json"))
    {
        EMBED_CALL(window_settings_file_open, GuiWindowCtx, .window = window,
                   .on = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "open-workspace-settings-json"));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = CLI_SYNC_PLACE_KEY))
    {
        // this machine's place for the settings' sync, which an export or an import with no file or folder takes
        if (args->count == 0u)
        {
            ran = EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        else
        {
            EMBED_CALL(window_setting_save, GuiWindowCtx, .key = CLI_SYNC_PLACE_KEY, .value = args->words[0]);
            EMBED_CALL(window_preference_row_value, GuiWindowCtx, .window = window, .key = CLI_SYNC_PLACE_KEY,
                       .value = args->words[0]);
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "checkers"))
    {
        // The checkers that the reader names, one word each, go into the setting `checkers` with commas between them.
        // Without words, the box asks for them. A check of the tree then runs with them, where no check runs now. A
        // check that runs now keeps the checkers that it began with
        if (args->count == 0u)
        {
            ran = EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        else
        {
            char names[CLI_PATH_MAX_LEN];
            VerbaLinea line = {names, sizeof(names), 0ULL};
            for (unsigned int at = 0u; at < args->count; at += 1u)
            {
                if (at != 0u)
                {
                    mmgr_line_ch(&line, ',');
                }
                mmgr_line_put(&line, args->words[at]);
            }
            ran = (mmgr_line_finish(&line) != 0ULL);
            if (ran)
            {
                EMBED_CALL(window_setting_save, GuiWindowCtx, .key = name, .value = names);
                EMBED_CALL(window_preference_row_value, GuiWindowCtx, .window = window, .key = name, .value = names);
                if (!cli_servers_problems_checking())
                {
                    cli_servers_problems_check(&(CliServersProblemsCfg){.root = cli_command_line_root()});
                }
            }
            else
            {
                cli_notice_post(
                    &(CliNoticesCfg){.text = cli_message("window-notice.cannot-save-setting"), .failed = 1});
            }
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "servers-stop-idle"))
    {
        EMBED_CALL(window_servers_idle_stop, GuiWindowCtx, .window = window);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "maven-settings"))
    {
        // Maven's settings for the reader in the editor, made where they are not there yet
        char path[CLI_PATH_MAX_LEN];
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const int found = EMBED_CALL(cli_maven_out_internal.user_settings, CliMavenOutCtx, .out_capacity = path);
        if (!found)
        {
            mmgr_line_put(&err_msg, cli_message("window-commands.impero-cannot-find-home"));
        }
        if (found && EMBED_CALL(cli_path_text_err_msg_internal.home_file_ensure, CliPathTextErrMsgCtx, .path = path,
                                .text = CLI_MAVEN_SETTINGS_EMPTY, .err_msg = &err_msg))
        {
            EMBED_CALL(window_own_file_open, GuiWindowCtx, .window = window, .name = path);
        }
        else
        {
            cli_notice_post(&(CliNoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL)
                                                         ? why
                                                         : cli_message("window-notice.cannot-open-maven-settings"),
                                             .failed = 1});
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "back") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "forward"))
    {
        ran = EMBED_CALL(window_place_go, GuiWindowCtx, .window = window,
                         .on = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "forward"));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "status-show") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "status-move") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "status-reset"))
    {
        ran = EMBED_CALL(window_status_run, GuiWindowCtx, .name = name, .words = args->words, .count = args->count);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "run-sql-file") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "run-statement"))
    {
        ran = EMBED_CALL(window_sql_run, GuiWindowCtx, .window = window,
                         .on = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "run-sql-file"));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "quick-fix"))
    {
        ran = EMBED_CALL(window_actions_open, GuiWindowCtx, .window = window, .value = NULL);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "quick-fix-apply"))
    {
        ran = (args->count != 0u) ? EMBED_CALL(window_act, GuiWindowCtx, .window = window, .name = args->words[0])
                                  : EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
    }
    else if (EMBED_CALL(window_refactor_kind, GuiWindowCtx, .name = name) != NULL)
    {
        // a refactor of its own kind at the cursor or over the choice
        ran = EMBED_CALL(window_actions_open, GuiWindowCtx, .window = window,
                         .value = EMBED_CALL(window_refactor_kind, GuiWindowCtx, .name = name));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "show-or-focus-hover"))
    {
        // the hover of the word at the cursor
        cli_servers_panels_caret_hover();
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "trigger-suggest"))
    {
        // the completions at the cursor
        cli_servers_panels_completion_show();
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "trigger-parameter-hints"))
    {
        // the signature of the call the cursor is in
        cli_servers_panels_signature_show();
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "commit-view"))
    {
        // the Commit tool's pane displayed where it is not, its rows read anew where it is
        const unsigned int tool = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = "commit");
        ran = (tool < g_gui_tools_count);
        // the tools are fewer than an int counts
        if (ran && (window->side_menu.displayed != (int)tool))
        {
            EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = tool);
        }
        else if (ran)
        {
            EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_DISPLAYED);
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "strip-icon"))
    {
        // A tool's icon on the side_menu. The word after the tool's name shows it with `on` and hides it with `off`.
        // Without that word, the icon changes from one to the other. Each tool's icon is a setting of its own
        const unsigned int tool = (args->count != 0u)
                                      ? EMBED_CALL(window_tool_named, GuiWindowCtx, .name = args->words[0])
                                      : g_gui_tools_count;
        if (args->count == 0u)
        {
            ran = EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        else if (tool < g_gui_tools_count)
        {
            const unsigned int bit = 1u << tool;
            const int shown = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words + 1,
                                         .count = args->count - 1u, .on = (window->frame.strip_hidden & bit) == 0u);
            window->frame.strip_hidden =
                shown ? (window->frame.strip_hidden & ~bit) : (window->frame.strip_hidden | bit);
            char key[CLI_NAME_MAX_LEN];
            VerbaLinea line = {key, sizeof(key), 0ULL};
            mmgr_line_put(&line, GUI_WINDOW_STRIP_ICON_KEY);
            mmgr_line_put(&line, g_gui_tools[tool].name);
            // the start and a tool's name fit in a name
            (void)mmgr_line_finish(&line);
            EMBED_CALL(window_setting_save, GuiWindowCtx, .key = key, .value = shown ? "true" : "false");
            // a slide under way takes stages made from the frame as it is now
            window->stages_stale = 1;
            window->pending = 1;
            ran = 1;
        }
        else
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("view.tool-window-needed"), .failed = 1});
            ran = 0;
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tool-dock"))
    {
        // A tool's pane docked at the left, the right or the bottom, by the word after the tool's name. A pane on
        // display leaves its old part and shows in the new one. Each tool's dock is a setting of its own
        const unsigned int tool = (args->count != 0u)
                                      ? EMBED_CALL(window_tool_named, GuiWindowCtx, .name = args->words[0])
                                      : g_gui_tools_count;
        const unsigned int dock = (args->count > 1u)
                                      ? EMBED_CALL(window_dock_named, GuiWindowCtx, .name = args->words[1])
                                      : GUI_TOOL_DOCK_OWN;
        const int paned = (tool < g_gui_tools_count) && !g_gui_tools[tool].menu &&
                          (EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = g_gui_tools[tool].name) != NULL);
        if ((args->count != 0u) && !paned)
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("view.tool-window-needed"), .failed = 1});
            ran = 0;
        }
        else if (dock > GUI_TOOL_DOCK_RIGHT)
        {
            ran = EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        else
        {
            const unsigned int before = EMBED_CALL(gui_side_menu.dock, GuiSideMenuCfg, .at = tool);
            const int shown = EMBED_CALL(window_tool_shown, GuiWindowCtx, .window_read = window, .at = tool);
            if ((before != dock) && shown)
            {
                EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = tool);
            }
            // a pane collapsed at the left is no longer the side's tool; the tools are fewer than an int counts
            if ((before != dock) && (window->side_menu.displayed == (int)tool))
            {
                window->side_menu.displayed = GUI_SIDE_MENU_NONE;
                window->side_menu.collapsed = 0;
                EMBED_CALL(window_side, GuiWindowCtx, .window = window);
            }
            EMBED_CALL(gui_side_menu.dock_set, GuiSideMenuCfg, .at = tool, .dock = dock);
            char key[CLI_NAME_MAX_LEN];
            VerbaLinea line = {key, sizeof(key), 0ULL};
            mmgr_line_put(&line, GUI_WINDOW_TOOL_DOCK_KEY);
            mmgr_line_put(&line, g_gui_tools[tool].name);
            // the start and a tool's name fit in a name
            (void)mmgr_line_finish(&line);
            EMBED_CALL(window_setting_save, GuiWindowCtx, .key = key, .value = args->words[1]);
            if ((before != dock) && shown)
            {
                EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = tool);
            }
            // a slide under way takes stages made from the frame as it is now
            window->stages_stale = 1;
            window->pending = 1;
            ran = 1;
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "outline-pin"))
    {
        // The Outline stays on a file: the file displayed without words, else the file named, which opens first. The
        // word `none` ends the pin
        if ((args->count != 0u) && EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[0], .key = "none"))
        {
            gui_structure_pin(&(GuiPaneCfg){.path = NULL});
        }
        else
        {
            if (args->count != 0u)
            {
                EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = args->words[0], .place = NULL);
            }
            char path[CLI_PATH_MAX_LEN];
            const int displayed = cli_view_displayed();
            // the view displayed is among the views where it is not negative
            ran =
                (displayed >= 0) && cli_view_path_at(&(CliViewAtCfg){.at = (unsigned int)displayed, .path_out = path});
            if (ran)
            {
                gui_structure_pin(&(GuiPaneCfg){.path = path});
            }
        }
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_VIEW);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "side-bar"))
    {
        // the side pane collapsed where it shows, else shown with the side tool it had, the explorer where it had none
        const int displayed = window->side_menu.displayed;
        unsigned int at = 0u;
        if ((displayed >= 0) && ((unsigned int)displayed < g_gui_tools_count) &&
            (EMBED_CALL(gui_side_menu.dock, GuiSideMenuCfg, .at = (unsigned int)displayed) == GUI_TOOL_DOCK_LEFT))
        {
            // the tool displayed is among the tools where it is not negative
            at = (unsigned int)displayed;
        }
        else
        {
            while ((at < g_gui_tools_count) &&
                   !cellul.eq(&(CatenaFinitaCfg){.src = g_gui_tools[at].name, .other = "explorer", .cap = 16ULL}))
            {
                at += 1u;
            }
        }
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = at);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "next-problem") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "previous-problem"))
    {
        (void)EMBED_CALL(window_problem_go, GuiWindowCtx, .window = window,
                         .on = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "next-problem"));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "new-window"))
    {
        // a window of its own on the folder named, or on the same tree where the words name none
        char folder[CLI_PATH_MAX_LEN];
        if (args->count != 0u)
        {
            EMBED_CALL(window_path_whole, GuiWindowCtx, .name = args->words[0], .value_out = folder);
        }
        ran = EMBED_CALL(window_folder_window_open, GuiWindowCtx,
                         .name = (args->count != 0u) ? folder : cli_command_line_root());
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "zoom-in") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "zoom-out") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "zoom-reset"))
    {
        EMBED_CALL(window_zoom_stepped, GuiWindowCtx, .window = window, .name = name);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "show-release-notes"))
    {
        // the notes of this release, written from the program to orior's folder and opened in the editor
        char path[CLI_PATH_MAX_LEN];
        VerbaLinea line = {path, sizeof(path), 0ULL};
        char home[CLI_PATH_MAX_LEN];
        if (EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = home))
        {
            mmgr_line_put(&line, home);
            mmgr_line_put(&line, "/release_notes.md");
        }
        if ((line.at != 0ULL) && (mmgr_line_finish(&line) != 0ULL) &&
            EMBED_CALL(cli_path_bytes_internal.file_append, CliPathBytesCtx, .path = path,
                       .bytes = (const char *)g_cli_release_notes, .size = g_cli_release_notes_size, .fresh = 1))
        {
            EMBED_CALL(window_own_file_open, GuiWindowCtx, .window = window, .name = path);
        }
        else
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("help.release-notes-not-written"), .failed = 1});
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "close-editor"))
    {
        // the view displayed is among the views
        const int displayed = cli_view_displayed();
        if (displayed >= 0)
        {
            EMBED_CALL(window_tab_close, GuiWindowCtx, .window = window, .at = (unsigned int)displayed);
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "close-all"))
    {
        EMBED_CALL(window_tabs_close, GuiWindowCtx, .window = window);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "previous-used-editor"))
    {
        // the view displayed before is among the views
        const int last = cli_view_last();
        if (last >= 0)
        {
            EMBED_CALL(window_tab_show, GuiWindowCtx, .window = window, .at = (unsigned int)last);
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "save"))
    {
        // the view displayed is among the views
        const int displayed = cli_view_displayed();
        if (displayed >= 0)
        {
            EMBED_CALL(window_tab_save, GuiWindowCtx, .window = window, .at = (unsigned int)displayed);
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "save-all"))
    {
        EMBED_CALL(window_tabs_save, GuiWindowCtx, .window = window);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "do-not-disturb"))
    {
        cli_notices_focus(&(CliNoticesCfg){.on = !cli_notices_focused()});
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "notice-show-again"))
    {
        if (args->count != 0u)
        {
            cli_notices_show_again(&(CliNoticesCfg){.type = args->words[0]});
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_REDUCE_KEY))
    {
        // on or off by its word, else turned from what shows, the saved setting or the system's wish
        const char *const first_word = (args->count != 0u) ? args->words[0] : "";
        const int on = EMBED_CALL(window_is, GuiWindowCtx, .name = first_word, .key = "on");
        const int off = EMBED_CALL(window_is, GuiWindowCtx, .name = first_word, .key = "off");
        window->motion_saved = on || (!off && !(window->motion_saved || window->motion_system));
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_REDUCE_KEY,
                   .value = window->motion_saved ? "true" : "false");
        EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 0);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_AUTHORS_KEY))
    {
        // on or off by its word, else turned from what the Git pane shows
        const char *const first_word = (args->count != 0u) ? args->words[0] : "";
        const int on = EMBED_CALL(window_is, GuiWindowCtx, .name = first_word, .key = "on");
        const int off = EMBED_CALL(window_is, GuiWindowCtx, .name = first_word, .key = "off");
        EMBED_CALL(cli_git_log.authors_set, CliGitLogCfg,
                   .on = on || (!off && !EMBED_CALL(cli_git_log.authors, CliGitLogCfg, .at = 0u)),
                   .now_ms = cli_clock_milliseconds());
        window->pending = 1;
    }
    else if (EMBED_CALL(cli_db_pane_tree.command, CliDbPaneTreeCfg, .name = name, .words = args->words,
                        .count = args->count, .root = cli_command_line_root()))
    {
        // the Database pane's own commands: db-choose, db-copy-name, db-first-rows, db-read-again and its head's
        // actions
        window->pending = 1;
    }
    else if (EMBED_CALL(window_breakpoint_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                        .count = args->count))
    {
        // a breakpoint command ran
    }
    else if (EMBED_CALL(window_marks_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                        .count = args->count))
    {
        // a marked files' command ran
        window->pending = 1;
    }
    else if (EMBED_CALL(window_bookmarks_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                        .count = args->count))
    {
        // a bookmarks' command ran
        window->pending = 1;
    }
    else if (EMBED_CALL(window_group_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                        .count = args->count))
    {
        // a command of the tabs' groups ran
    }
    else if (EMBED_CALL(window_notebook_is, GuiWindowCtx, .name = name))
    {
        ran = EMBED_CALL(window_notebook_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count) == 1;
    }
    else if (EMBED_CALL(window_print_run, GuiWindowCtx, .window = window, .name = name) ||
             EMBED_CALL(window_export_run, GuiWindowCtx, .window = window, .name = name))
    {
        // a print or an export command ran
        window->pending = 1;
    }
    else if (EMBED_CALL(window_debug_is, GuiWindowCtx, .name = name))
    {
        ran = EMBED_CALL(window_debug_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count) == 1;
    }
    else if (EMBED_CALL(window_profile_is, GuiWindowCtx, .name = name))
    {
        ran = EMBED_CALL(window_profile_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count) == 1;
    }
    else if (EMBED_CALL(window_containers_is, GuiWindowCtx, .name = name))
    {
        ran = EMBED_CALL(window_containers_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count) == 1;
    }
    else if (EMBED_CALL(window_quick_is, GuiWindowCtx, .name = name))
    {
        // the quick open for the command, with the command's word typed after what it reads
        const char *const typed = (args->count != 0u) ? args->words[0] : "";
        (void)EMBED_CALL(cli_quick.open, CliQuickCfg, .command = name, .root = cli_command_line_root(),
                         .key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u), .text = typed,
                         .length = cellul.len(&(CatenaFinitaCfg){.src = typed, .cap = CLI_QUICK_TEXT_MAX}),
                         .displayed = EMBED_CALL(gui_quick.displayed, GuiQuickCfg, .frame = &window->frame),
                         .now_ms = cli_clock_milliseconds());
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "git-blame"))
    {
        const int on = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                  .on = g_window_line_history != NULL);
        if (!EMBED_CALL(window_line_history_set, GuiWindowCtx, .window = window, .on = on))
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("git.line-history-no-memory"), .failed = 1});
        }
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_COLUMN_KEY))
    {
        g_window_column_mode = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                          .on = g_window_column_mode);
        window->editor.column = g_window_column_mode;
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_COLUMN_KEY,
                   .value = g_window_column_mode ? "true" : "false");
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "fuzzy-files"))
    {
        const int on = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                  .on = cli_quick_fuzzy());
        cli_quick_fuzzy_set(&(CliQuickCfg){.on = on});
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_FUZZY_KEY, .value = on ? "true" : "false");
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "shape-search"))
    {
        // the Search pane displayed with the choice of a pattern of code on, and its field takes the keys
        if (!EMBED_CALL(cli_search_pane.on, CliSearchPaneCfg, .which = CLI_SEARCH_SHAPE))
        {
            EMBED_CALL(cli_search_pane.option, CliSearchPaneCfg, .which = CLI_SEARCH_SHAPE,
                       .now_ms = cli_clock_milliseconds());
        }
        const unsigned int tool = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = "search");
        // the tools are fewer than an int counts
        if ((tool < g_gui_tools_count) && (window->side_menu.displayed != (int)tool))
        {
            EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = tool);
        }
        if (tool < g_gui_tools_count)
        {
            window->panes[tool].keys = 1;
        }
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "definition") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "peek-definition") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "find-all-references") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "peek-references") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "peek-call-hierarchy") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "show-call-hierarchy") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "rename"))
    {
        ran = EMBED_CALL(window_symbol_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count);
        window->pending = 1;
    }
    else if (EMBED_CALL(window_file_is, GuiWindowCtx, .name = name))
    {
        ran = EMBED_CALL(window_file_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count);
        window->pending = 1;
    }
    else if (EMBED_CALL(window_edit_is, GuiWindowCtx, .name = name))
    {
        ran = EMBED_CALL(window_edit_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count);
        window->pending = 1;
    }
    else if (EMBED_CALL(window_jobs_is, GuiWindowCtx, .name = name))
    {
        ran = EMBED_CALL(window_jobs_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count);
        window->pending = 1;
    }
    else if (EMBED_CALL(window_view_is, GuiWindowCtx, .name = name))
    {
        ran = EMBED_CALL(window_view_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count);
        window->pending = 1;
    }
    else if (EMBED_CALL(window_theme_is, GuiWindowCtx, .name = name))
    {
        ran = EMBED_CALL(window_theme_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count);
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "show-changes") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "change-show"))
    {
        // the file's changes against the last commit side by side over the editor, the displayed view's without a word
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        if (EMBED_CALL(cli_diff_view_source_err_msg.open, CliDiffViewSourceErrMsgCfg, .root = cli_command_line_root(),
                       .source = CLI_DIFF_VIEW_HEAD, .path = (args->count != 0u) ? args->words[0] : NULL,
                       .err_msg = &err_msg))
        {
            EMBED_CALL(gui_work.open, GuiWorkCfg, .work = &g_window_work, .table = &gui_diffview_table,
                       .frame = &window->frame);
        }
        else if (mmgr_line_finish(&err_msg) != 0ULL)
        {
            cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
        }
        window->pending = 1;
    }
    else if (EMBED_CALL(window_comments_is, GuiWindowCtx, .name = name))
    {
        // a command of the Review popup on a review comment by its id
        ran = EMBED_CALL(window_comments_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count);
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "conflicts"))
    {
        // A file that a merge left in conflict, in three columns over the editor. A word names the file under the
        // tree, and with none the view takes the first file that git holds in conflict
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const char *const root = cli_command_line_root();
        ran = (root != NULL) && EMBED_CALL(cli_merge.open, CliMergeCfg, .root = root,
                                           .path = (args->count != 0u) ? args->words[0] : NULL, .err_msg = &err_msg);
        if (ran)
        {
            EMBED_CALL(gui_work.open, GuiWorkCfg, .work = &g_window_work, .table = &gui_mergeview_table,
                       .frame = &window->frame);
        }
        else
        {
            cli_notice_post(&(CliNoticesCfg){
                .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : cli_message("merge-view.no-file-in-conflict"),
                .failed = 1});
        }
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "review-structure"))
    {
        // The change of the tree against its last commit, reviewed by its structure over the editor. A word names a
        // commit, whose change against its first parent the review shows
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        ran = EMBED_CALL(cli_review_opening.open, CliReviewOpenCfg, .root = cli_command_line_root(),
                         .commit = (args->count != 0u) ? args->words[0] : NULL, .err_msg = &err_msg);
        if (ran)
        {
            EMBED_CALL(gui_work.open, GuiWorkCfg, .work = &g_window_work, .table = &gui_reviewview_table,
                       .frame = &window->frame);
        }
        else if (mmgr_line_finish(&err_msg) != 0ULL)
        {
            cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
        }
        window->pending = 1;
    }
    else if (EMBED_CALL(window_comms_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                        .count = args->count))
    {
        window->pending = 1;
    }
    else if (EMBED_CALL(window_split_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                        .count = args->count))
    {
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "definitions"))
    {
        // the definitions' column shown or taken away, as the bar's m does
        EMBED_CALL(window_definitions_toggle, GuiWindowCtx, .window = window);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "menus-and-toolbar"))
    {
        // menus.json, made with a note on its parts where it is not there, opened in the reader's own program as
        // the reader's settings.json is. It lies outside every tree. The window reads it again as it comes back to the
        // front
        char path[CLI_PATH_MAX_LEN];
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        ran = EMBED_CALL(cli_reader_menus.file, CliReaderMenusCfg, .path_out = path, .err_msg = &err_msg) &&
              EMBED_CALL(cli_path_err_msg_name_internal.home_reveal, CliPathErrMsgNameCtx, .path = path,
                         .err_msg = &err_msg);
        if (!ran && (mmgr_line_finish(&err_msg) != 0ULL))
        {
            cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
        }
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "open-preview-to-the-side") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "open-preview"))
    {
        // the mode its word reads, else the command's own turned on or off; the step positions the frame for it
        EMBED_CALL(cli_preview.mode_set, CliPreviewCfg,
                   .mode = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "open-preview")
                               ? CLI_PREVIEW_ALONE
                               : CLI_PREVIEW_BESIDE,
                   .mode_word = (args->count != 0u) ? args->words[0] : NULL);
        window->pending = 1;
    }
    else if (EMBED_CALL(window_words_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                        .count = args->count))
    {
        window->pending = 1;
    }
    else if (EMBED_CALL(window_widgets_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                        .count = args->count))
    {
        window->pending = 1;
    }
    else if (cli_terminal_tabs_command(&(CliTerminalTabsCfg){.name = name, .words = args->words, .count = args->count}))
    {
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
    }
    else if (EMBED_CALL(window_tests_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                        .count = args->count))
    {
        // a test command of the Run menu ran
    }
    else if (EMBED_CALL(window_panes_run, GuiWindowCtx, .window = window, .name = name, .item = args->item))
    {
        // a command of the Changes or the Problems pane ran
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "update-snapshots"))
    {
        // the update runs on a bounded job of this process, and its notice tells how it ended
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        if (!EMBED_CALL(cli_builds_path_root.build_snapshots_update, CliBuildsPathRootCfg,
                        .root = cli_command_line_root(), .err_msg = &err_msg))
        {
            (void)mmgr_line_finish(&err_msg);
            cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "cursor"))
    {
        // `cursor <number> <line>:<col>[-<line>:<col>]` puts the view's cursor of that number there, its anchor at the
        // first place where two come. Cursor 0 is the view's own, and a number one past the last adds a cursor
        part = "view";
        unsigned int cursor_number = 0u;
        CliPosition anchor = {0ULL, 0ULL};
        CliPosition place = {0ULL, 0ULL};
        if (args->count == 0u)
        {
            ran = EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        else
        {
            ran = (args->count == 2u) && window_cursor_number(args->words[0], &cursor_number) &&
                  (window->editor.frame != NULL) && (cursor_number <= window->editor.frame->others + 1u) &&
                  window_cursor_places(args->words[1], &anchor, &place);
            if (ran)
            {
                const CliViewInput put = {.type = CLI_VIEW_CURSOR, .row = cursor_number, .from = anchor, .to = place};
                EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 1);
                EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &put, .edited = 1);
            }
        }
    }
    else if (EMBED_CALL(window_terminal_item_run, GuiWindowCtx, .window = window, .name = name, .item = args->item,
                        .words = args->words, .count = args->count))
    {
        // a command of the command line runs in a terminal tab of its own
        part = "terminal";
    }
    else if (EMBED_CALL(window_view_named, GuiWindowCtx, .name = name))
    {
        // A command of the editor with no branch here goes to the view by its name, its keys or not. The catalog's
        // item says that it needs the editor, and the view says that it runs the name. Keys of two strokes reach the
        // view as no key that it knows, and so the name goes in their place
        part = "view";
        EMBED_CALL(window_key_take, GuiWindowCtx, .window = window, .name = name, .on = 0, .keyed = 1);
    }
    else if (args->keyed)
    {
        // the keys brought a command with no branch here, and their own path goes on with them
        part = "keys";
        outcome = "passed";
        ran = 0;
    }
    else
    {
        ran = 0;
        part = "none";
        outcome = "none";
    }
    // The command's telemetry line to the error stream: `command <chain> <part> <outcome>`. The part is where it got
    // to: a branch of the window, its keys, the view by its name, a terminal tab, or none. The outcome is ran, refused
    // where its part refused it, passed where its keys go on down their own path, or none
    if (window->telemetry)
    {
        char text[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea line = {text, sizeof(text), 0ULL};
        mmgr_line_put(&line, "command ");
        mmgr_line_put(&line, name);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, part);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, (outcome != NULL) ? outcome : (ran ? "ran" : "refused"));
        mmgr_line_ch(&line, '\n');
        EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = text,
                   .length = mmgr_line_finish(&line));
    }
    return ran;
}

// A command the command line asks for, through the interface or as the window started. A path's file opens, or a
// command of the menus, the window's or the view's runs. Returns 1, 0 where its part refused it, and CLI_REACH_NONE
// where it is none of them
int window_command_named(const char *command, const char *const *words, unsigned int count)
{
    GuiWindow *const window = g_window;
    if (window == NULL)
    {
        return 0;
    }
    // A command can change any part of the window, and it owes a frame. The pointer's command owes none of its own.
    // Each input it drives owes the frame that its handler finds
    if (!EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "pointer"))
    {
        window->pending = 1;
    }
    // The door macros: a macro starts under a name or ends, the macros list, and one goes away. One goes to every host
    // as often as asked, on the hand the sender's name gives. The door holds each until the window steps, and a send
    // until every step has its answer. The door refuses a second while one waits
    const int door_record = EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "door-record");
    const int door_stop = EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "door-stop");
    const int door_macros = EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "door-macros");
    const int door_forget = EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "door-forget");
    const int door_send = EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "door-send");
    if (door_record || door_stop || door_macros || door_forget || door_send)
    {
        if (cli_door_macro_pending() || window->macro_held)
        {
            return 0;
        }
        char text[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea line = {text, sizeof(text), 0ULL};
        const char *const first = (count > 0u) ? words[0] : NULL;
        int ok = 0;
        if (door_macros)
        {
            EMBED_CALL(cli_door_macro.list, CliDoorMacroCfg, .out = NULL);
            window->macro_held = 1;
            return CLI_REACH_HOLD;
        }
        if (door_record)
        {
            ok = EMBED_CALL(cli_door_macro.record, CliDoorMacroCfg, .name = first, .err_msg = &line);
            if (ok)
            {
                mmgr_line_put(&line, "recording ");
                mmgr_line_put(&line, first);
            }
        }
        else if (door_stop)
        {
            ok = EMBED_CALL(cli_door_macro.stop, CliDoorMacroCfg, .out = &line, .err_msg = &line);
        }
        else if (door_forget)
        {
            ok = EMBED_CALL(cli_door_macro.forget, CliDoorMacroCfg, .name = first, .err_msg = &line);
            if (ok)
            {
                mmgr_line_put(&line, "forgot ");
                mmgr_line_put(&line, first);
            }
        }
        else
        {
            // the words after the name: a number is the times to replay, `--as` and a name the sender
            unsigned long long times = 1ULL;
            const char *sender = NULL;
            for (unsigned int at = 1u; at < count; at += 1u)
            {
                if (EMBED_CALL(window_is, GuiWindowCtx, .name = words[at], .key = "--as") && (at + 1u < count))
                {
                    sender = words[at + 1u];
                    at += 1u;
                }
                else
                {
                    // a count of rounds is far inside what an int represents
                    times = (unsigned long long)EMBED_CALL(window_word_number, GuiWindowCtx, .name = words[at]);
                }
            }
            ok = EMBED_CALL(cli_door_macro.send, CliDoorMacroCfg, .name = first, .times = times, .sender = sender,
                            .err_msg = &line);
            if (ok)
            {
                window->macro_held = 1;
                return CLI_REACH_HOLD;
            }
        }
        EMBED_CALL(cli_door_macro.answered, CliDoorMacroCfg, .out = &line, .ok = ok);
        window->macro_held = 1;
        return CLI_REACH_HOLD;
    }
    // every other command the door runs is a step of the door macro that records
    if (cli_door_macro_recording())
    {
        (void)EMBED_CALL(cli_door_macro.recorded, CliDoorMacroCfg, .command = command, .request = words,
                         .count = count);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "file"))
    {
        if (count != 0u)
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = words[0], .place = NULL);
        }
        return count != 0u;
    }
    // A question asked in the dialog: its title, its body and one to four buttons, after `--error` where it tells of an
    // error. The dialog is modal over the window that holds the focus. The interface holds the command until a person
    // answers, and the answer is the label of the button pressed
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "ask"))
    {
        const int error = (count != 0u) && EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "--error");
        // the flag word, where it is, comes before the title
        const unsigned int first = error ? 1u : 0u;
        const unsigned int owner =
            (window->preferences.displayed && window->preferences.focused) ? CLI_VIEW_PREFERENCES : CLI_VIEW_MAIN;
        const int asked =
            (count >= first + 3u) &&
            EMBED_CALL(gui_window_dialog_asking.ask, GuiWindowDialogAskCfg, .window = window, .owner = owner,
                       .title = words[first], .body = words[first + 1u], .labels = words + first + 2u,
                       .count = count - first - 2u, .preferred = 0u, .held = 1, .error = error);
        return asked ? CLI_REACH_HOLD : 0;
    }
    // The window's own pointer for a test, and the system's cursor stays where it is. While it is on, the window does
    // not read the system's leaves, and a cursor off the window does not end a rest. `off` gives the pointer back
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "pointer"))
    {
        if ((count != 0u) && EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "off"))
        {
            window->pointer_own = 0;
            return 1;
        }
        return EMBED_CALL(window_pointer_drive, GuiWindowCtx, .window = window, .words = words, .count = count);
    }
    // The mouse's raw input: `on` reads the mouse's own motion as relative input, and `off` stops the read. `lock`
    // keeps the pointer in the window's middle and takes it off the screen, and `free` lets it go. `read` answers the
    // relative motion added up since the last read, across then down, and starts the counts again
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "raw"))
    {
        if (count == 0u)
        {
            return 0;
        }
        if (EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "read"))
        {
            window->relative_read_held = 1;
            return CLI_REACH_HOLD;
        }
        const int on = EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "on");
        const int off = EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "off");
        const int lock = EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "lock");
        const int free_word = EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "free");
        window->raw_wanted = on ? 1 : (off ? 0 : window->raw_wanted);
        window->lock_wanted = lock ? 1 : (free_word ? 0 : window->lock_wanted);
        return on || off || lock || free_word;
    }
    // The sessions on other hosts, reached as text: a host joins or leaves, the hosts list, and a menu's command goes
    // to every host. The door holds each until the sessions module has its answer, which gathers as the window steps.
    // The door refuses a second while one gathers
    const int session_join = EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "session-join");
    const int session_leave = EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "session-leave");
    const int session_send = EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "session-send");
    if (session_join || session_leave || session_send ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "sessions"))
    {
        if (cli_sessions_pending() || window->sessions_held)
        {
            return 0;
        }
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const char *const first = (count > 0u) ? words[0] : NULL;
        int begun = 1;
        if (session_join)
        {
            begun = EMBED_CALL(cli_sessions.join, CliSessionsCfg, .address = first, .root = cli_command_line_root(),
                               .request = (count > 1u) ? words + 1 : NULL, .count = (count > 1u) ? count - 1u : 0u,
                               .err_msg = &err_msg);
        }
        else if (session_leave)
        {
            begun = EMBED_CALL(cli_sessions.leave, CliSessionsCfg, .address = first, .err_msg = &err_msg);
        }
        else if (session_send)
        {
            begun = EMBED_CALL(cli_sessions.send, CliSessionsCfg, .menu = first,
                               .command = (count > 1u) ? words[1] : NULL, .request = (count > 2u) ? words + 2 : NULL,
                               .count = (count > 2u) ? count - 2u : 0u, .err_msg = &err_msg);
        }
        else
        {
            EMBED_CALL(cli_sessions.list, CliSessionsCfg, .out = NULL);
        }
        if (!begun)
        {
            EMBED_CALL(cli_sessions.refused, CliSessionsCfg, .err_msg = &err_msg);
        }
        window->sessions_held = 1;
        return CLI_REACH_HOLD;
    }
    // The window's telemetry lines to the error stream, `on` or `off`. They are the cells' log on the memory tick, the
    // frames' line, the walk's line a step and a frame take's line. They are off until asked, and a window in use
    // writes nothing
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "telemetry"))
    {
        if (count == 0u)
        {
            return 0;
        }
        const int on = EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "on");
        if (!on && !EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "off"))
        {
            return 0;
        }
        window->telemetry = on;
        if (on)
        {
            cli_document_telemetry_on();
        }
        else
        {
            cli_document_telemetry_off();
        }
        return 1;
    }
    CliItem item;
    const int keyed = cli_menus_named(&(CliMenusCfg){.name = command, .item = &item});
    // a command under a group of its own, as Preferences' rows run it, has its chain joined by dots
    CliItem chained;
    const int known = keyed || cli_chain_item(&(CliCommandsMenuCfg){.word_text = command, .item = &chained});
    // the window refuses a command of the menus it runs no part for, and the interface answers that it is none of the
    // window's
    if (!known)
    {
        return CLI_REACH_NONE;
    }
    return EMBED_CALL(window_command_run, GuiWindowCtx, .window = window, .name = command, .words = words,
                      .count = count);
}

// The bar's tool `at` pressed. Notifications presses the notice the status bar shows, as the page's bell opened the
// notices. Every other tool runs the command of its name, as the menus run theirs. The window refuses a command it has
// no part for, as it refuses any
void window_bar_tool_pressed(const GuiWindowCtx *args)
{
    if (args->at >= GUI_TOP_MENU_TOOLS)
    {
        return;
    }
    if (args->at == GUI_TOP_MENU_TOOL_NOTIFICATIONS)
    {
        cli_notices_press(&(CliNoticesCfg){.part = CLI_NOTICES_PRESS_NOTICE});
        args->window->pending = 1;
        return;
    }
    (void)window_command_named(g_gui_top_menu_tools[args->at].name, NULL, 0u);
}

// the keys of the catalog row of the command `name`, empty where no row is or the row has no keys
const char *window_command_keys(const GuiWindowCtx *args)
{
    CliItem item;
    return ((args->name[0] != '\0') && cli_menus_named(&(CliMenusCfg){.name = args->name, .item = &item})) ? item.keys
                                                                                                           : "";
}

// a menu's choice: the menus laid out again and, `on` where the reader chose an item, the `item`'s command run with
// its keys
void window_menu_chosen(const GuiWindowCtx *args)
{
    EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = args->window);
    if (args->on)
    {
        // A part's own row runs with the words its args carry, a tab between two of them. A path or an id holds no
        // tab
        const char *const own_word = cli_menus_own_word(&(CliMenusCfg){.item_args = args->item->args});
        char copied[CLI_PATH_MAX_LEN];
        const char *words[GUI_WINDOW_WORDS];
        const unsigned int count = (own_word != NULL)
                                       ? EMBED_CALL(window_words_split, GuiWindowCtx, .name = own_word,
                                                    .value_out = copied, .words_out = words, .byte = '\t')
                                       : 0u;
        // a person chose the row, and a command that needs its words asks for them
        args->window->words_asking = 1;
        (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window = args->window, .name = args->item->command,
                         .item = args->item, .words = words, .count = count);
        args->window->words_asking = 0;
    }
}

// What a choice of the quick open opens: a file at its place where it has one, or a command run with its keys
void window_quick_chosen(const GuiWindowCtx *args)
{
    const CliQuickChoice *const choice = args->choice;
    if (choice->type == CLI_QUICK_CHOSE_PATH)
    {
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = args->window, .name = choice->path,
                   .place = choice->placed ? &choice->place : NULL);
    }
    else if (choice->type == CLI_QUICK_CHOSE_COMMAND)
    {
        // a person chose the command, and a command that needs its words asks for them
        args->window->words_asking = 1;
        (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window = args->window, .name = choice->command);
        args->window->words_asking = 0;
    }
}
