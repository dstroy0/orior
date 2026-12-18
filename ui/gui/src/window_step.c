// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_step.c: the keys, the start and the step of the window, and the frame that it draws.
#include "../../../includes/messages/messages.h"
#include "../../cli/src/notebooks/notebook_cells.h"
#include "../../cli/src/notebooks/notebook_edit.h"
#include "notebook.h"
#include "window_internal.h"
#include "../../../includes/command_line/command_line_base_calls.h"

// The catalog's item of the keys `name` runs its command, where these keys are not the ones a command passed on, as
// `keyed` says. A person pressed the keys, and a command that needs its words asks for them. 1 where the window ran
// the command. A command with no branch in the window gives 0, and its keys go on
EMBED_INLINE int window_keyed_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    CommandLineItem item;
    if (args->keyed || !menus_keyed(&(MenusCfg){.name = args->name, .item = &item}))
    {
        return 0;
    }
    window->words_asking = 1;
    const int ran =
        EMBED_CALL(window_command_run, GuiWindowCtx, .window = window, .name = item.command, .item = &item, .keyed = 1);
    window->words_asking = 0;
    return ran != 0;
}

// The key `name` taken, `on` where the name's pane is and no view takes it. The menu key and Shift+F10 open the
// terminal's menu at its key field while the panel takes the keys. They open the view's menu under the caret while the
// editor has them. The panel takes the keys ahead of the window while no menu is open. Then the menus' keys, a
// command's own, a tool's, the panels' and else the view's
void window_key_take(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const name = args->name;
    // The quick open takes every key while it is open, and the keys of its commands open it. A choice opens its file
    // or runs its command
    CliQuickChoice choice = {CLI_QUICK_CHOSE_NONE, "", {0ULL, 0ULL}, 0, "", ""};
    if (!window->rename.open && !window->remote.open && !window->words.open &&
        EMBED_CALL(gui_quick.key, GuiQuickCfg, .frame = &window->frame, .name = name, .root = command_line_root(),
                   .key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u), .now_ms = clock_milliseconds(),
                   .choice_out = &choice))
    {
        EMBED_CALL(window_quick_chosen, GuiWindowCtx, .window = window, .choice = &choice);
        window->pending = 1;
        return;
    }
    // the rename box takes every key while it is open
    if (window->rename.open)
    {
        const unsigned int answer = EMBED_CALL(gui_rename.key, GuiRenameCfg, .rename = &window->rename, .name = name);
        if (answer == GUI_RENAME_ACCEPTS)
        {
            EMBED_CALL(window_rename_accepted, GuiWindowCtx, .window = window);
        }
        else if (answer == GUI_RENAME_CLOSES)
        {
            EMBED_CALL(gui_rename.close, GuiRenameCfg, .rename = &window->rename);
        }
        window->pending = 1;
        return;
    }
    // The box of a command's words takes every key while it is open. Enter closes it and runs the command with the
    // words typed. The command can open the box again, and for that reason the box closes first
    if (window->words.open)
    {
        const unsigned int answer = EMBED_CALL(gui_rename.key, GuiRenameCfg, .rename = &window->words, .name = name);
        if ((answer == GUI_RENAME_ACCEPTS) || (answer == GUI_RENAME_CLOSES))
        {
            // the words that the command had, then the words typed after a space
            char typed[2u * NAME_MAX_LEN];
            char command[LABEL_MAX_LEN];
            VerbaLinea typed_line = {typed, sizeof(typed), 0ULL};
            if (window->words_given[0] != '\0')
            {
                mmgr_line_put(&typed_line, window->words_given);
                mmgr_line_ch(&typed_line, ' ');
            }
            mmgr_line_put(&typed_line, window->words.text);
            (void)mmgr_line_finish(&typed_line);
            memor.cpy(&(MemoriaCfg){.dst = command, .src = window->words_command, .bytes = sizeof(command)});
            // the pattern the box opened with, still whole, is no words the reader typed
            const int typed_some = !window->words.selected;
            EMBED_CALL(gui_rename.close, GuiRenameCfg, .rename = &window->words);
            if ((answer == GUI_RENAME_ACCEPTS) && typed_some)
            {
                char copied[PATH_MAX_LEN];
                const char *words[GUI_WINDOW_WORDS];
                const unsigned int count = EMBED_CALL(window_words_split, GuiWindowCtx, .name = typed,
                                                      .value_out = copied, .words_out = words, .byte = ' ');
                window->words_asking = 1;
                (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window = window, .name = command, .words = words,
                                 .count = count);
                window->words_asking = 0;
            }
        }
        window->pending = 1;
        return;
    }
    // the box of the far tree takes every key while it is open, and Enter opens the tree that it names
    if (window->remote.open)
    {
        const unsigned int answer = EMBED_CALL(gui_rename.key, GuiRenameCfg, .rename = &window->remote, .name = name);
        if (answer == GUI_RENAME_ACCEPTS)
        {
            const char *const words[1] = {window->remote.text};
            (void)EMBED_CALL(window_remote_window_open, GuiWindowCtx, .words = words, .count = 1u);
        }
        if ((answer == GUI_RENAME_ACCEPTS) || (answer == GUI_RENAME_CLOSES))
        {
            EMBED_CALL(gui_rename.close, GuiRenameCfg, .rename = &window->remote);
        }
        window->pending = 1;
        return;
    }
    // The first stroke of a chord waits for the next, as Ctrl+K of Ctrl+K V. The next stroke joins it after a space,
    // and the two go on as one key. A chord that names no command does nothing. The last stroke types text only with no
    // Ctrl and no Alt down. Only then does the window drop the text that comes after it
    if ((menus_levels() == 0u) && !args->on && (window->chord[0] != '\0'))
    {
        char joined[2u * GUI_WINDOW_CHORD];
        VerbaLinea line = {joined, sizeof(joined), 0ULL};
        mmgr_line_put(&line, window->chord);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, name);
        window->chord[0] = '\0';
        window->chord_ended =
            !cellul.has(&(CatenaFinitaCfg){
                .src = name, .cap = GUI_WINDOW_CHORD, .other = "Mod+", .other_cap = sizeof("Mod+")}) &&
            !cellul.has(
                &(CatenaFinitaCfg){.src = name, .cap = GUI_WINDOW_CHORD, .other = "Alt+", .other_cap = sizeof("Alt+")});
        window->pending = 1;
        if (mmgr_line_finish(&line) != 0ULL)
        {
            EMBED_CALL(window_key_take, GuiWindowCtx, .window = window, .name = joined, .keyed = args->keyed);
        }
        return;
    }
    // A key's name from the system fits the chord's bytes, and a longer name starts no chord. A tap of the shift key
    // starts no chord: the quick open reads two taps at its own pace, in cli_quick_shift
    if ((menus_levels() == 0u) && !args->on &&
        (cellul.len(&(CatenaFinitaCfg){.src = name, .cap = GUI_WINDOW_CHORD}) < GUI_WINDOW_CHORD) &&
        !EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "Shift") &&
        menus_chord_first(&(MenusCfg){.name = name}))
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.src = name, .cap = sizeof(window->chord), .dst = window->chord});
        window->pending = 1;
        return;
    }
    const int menu_key = (menus_levels() == 0u) && !args->on &&
                         (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "ContextMenu") ||
                          EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "Shift+F10"));
    if (menu_key && terminal_tabs_checked(&(TerminalTabsCfg){.name = "terminal-keys"}))
    {
        menus_own_open(&(MenusCfg){.rows = terminal_tabs_menu(),
                                          .count = TERMINAL_MENU_ROWS,
                                          .place = MENU_PLACE_TERMINAL_KEYS,
                                          .x = 0,
                                          .y = 0});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
        return;
    }
    if (menu_key && window->editing && EMBED_CALL(window_editor_menu, GuiWindowCtx, .window_read = window))
    {
        const Rect caret =
            EMBED_CALL(gui_editor_position.caret_rect, GuiEditorPositionCfg, .editor_read = &window->editor,
                       .glyphs = &window->glyphs, .place = window->frame.editor, .scale = window->frame.scale);
        menus_own_open(&(MenusCfg){.rows = NULL,
                                          .count = menus_own_count(),
                                          .place = MENU_PLACE_POINT,
                                          .x = caret.x,
                                          .y = caret.y + caret.height});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
        return;
    }
    // the panel gives a key that the catalog binds to its menu's command back as that command's ID. The window runs it
    // as it runs any command
    const char *terminal_command = NULL;
    if ((menus_levels() == 0u) && !args->on &&
        terminal_tabs_key(&(TerminalTabsCfg){.name = name, .command_out = &terminal_command}))
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
        return;
    }
    if (terminal_command != NULL)
    {
        (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window = window, .name = terminal_command);
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
        return;
    }
    CommandLineItem chosen;
    int chose = 0;
    if (command_line_menus_key(&(MenusCfg){.name = name, .chosen = &chosen, .chose = &chose}))
    {
        EMBED_CALL(window_menu_chosen, GuiWindowCtx, .window = window, .on = chose, .item = &chosen);
        return;
    }
    if (args->on)
    {
        return;
    }
    // A notebook over the editor takes its own keys first, as Shift+Enter runs a cell. Then the catalog's item of the
    // keys runs, where the window has a branch for its command. The keys of every other command go to the cell in the
    // edit, as its view undoes, copies and pastes
    const int notebook = EMBED_CALL(window_work_here, GuiWindowCtx, .window_read = window)->open == &gui_notebook_table;
    if (notebook &&
        EMBED_CALL(cli_notebook_edit_key.key, CliNotebookEditKeyCfg, .key = gui_notebook_shown(), .pressed = name))
    {
        window->pending = 1;
        return;
    }
    if (notebook && EMBED_CALL(window_keyed_run, GuiWindowCtx, .window = window, .name = name, .keyed = args->keyed))
    {
        return;
    }
    // The view over the editor takes its keys, and Escape closes it where the view passes Escape. A view that moved the
    // cursor of the tab's view, or changed its text, has the view taken anew
    const int answer =
        EMBED_CALL(window_work.key, WorkCfg, .work = EMBED_CALL(window_work_here, GuiWindowCtx, .window_read = window),
                   .frame = &window->frame, .glyphs = &window->glyphs, .name = name);
    if ((answer == (int)WORK_CURSOR) || (answer == (int)WORK_EDITED))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = answer == (int)WORK_EDITED);
    }
    if (answer != 0)
    {
        window->pending = 1;
        return;
    }
    // the reference peek takes its keys while it is open on the view displayed, ahead of the panes
    {
        GuiPaneOpen open = {NULL, {0ULL, 0ULL}, 0, 0};
        const int peeked =
            EMBED_CALL(gui_reference_peek.key, GuiReferencePeekCfg, .name = name,
                       .key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u), .open_out = &open);
        if (peeked == GUI_REFERENCE_PEEK_OPEN)
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = open.path, .place = &open.place);
        }
        if (peeked != GUI_REFERENCE_PEEK_NONE)
        {
            window->pending = 1;
            return;
        }
    }
    // the displayed pane's field, the side's, the foot's, the right's or the Definitions pane's, takes the key while it
    // has the keys
    if (EMBED_CALL(gui_pane.key, GuiPaneCfg,
                   .table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_pane, GuiWindowCtx, .window = window), .name = name,
                   .root = command_line_root(), .save_all = window_save_all, .context = window) ||
        EMBED_CALL(gui_pane.key, GuiPaneCfg,
                   .table = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_foot_pane, GuiWindowCtx, .window = window), .name = name,
                   .root = command_line_root(), .save_all = window_save_all, .context = window) ||
        EMBED_CALL(gui_pane.key, GuiPaneCfg,
                   .table = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_right_pane, GuiWindowCtx, .window = window), .name = name,
                   .root = command_line_root(), .save_all = window_save_all, .context = window) ||
        EMBED_CALL(gui_pane.key, GuiPaneCfg,
                   .table = EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = window),
                   .pane = &window->definitions_pane, .name = name, .root = command_line_root(),
                   .save_all = window_save_all, .context = window))
    {
        window->pending = 1;
        return;
    }
    // the notebook tried the catalog above
    if (!notebook && EMBED_CALL(window_keyed_run, GuiWindowCtx, .window = window, .name = name, .keyed = args->keyed))
    {
        return;
    }
    // a retained macro bound to the keys plays once
    const char *const macro = EMBED_CALL(window_macro_keyed, GuiWindowCtx, .name = name);
    if (macro != NULL)
    {
        const char *const words[1] = {macro};
        (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window = window, .name = "macro-play", .words = words,
                         .count = 1u);
        return;
    }
    // the change peek takes Escape while it is, ahead of the panels
    if (EMBED_CALL(gui_change_peek.key, GuiChangePeekCfg, .name = name))
    {
        window->pending = 1;
        return;
    }
    if (servers_panels_key(&(ServersPanelsCfg){.name = name}))
    {
        EMBED_CALL(window_panels_take, GuiWindowCtx, .window = window);
        window->pending = 1;
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 1);
        return;
    }
    const ViewInput keyed = {.type = EDITOR_VIEW_KEY, .name = name};
    EMBED_CALL(window_macro_recorded, GuiWindowCtx, .window = window, .key = "key", .name = name,
               .row = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = GUI_WINDOW_MACRO_BYTES}));
    EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 1);
    EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &keyed, .edited = 1);
}

// from any of the walk's threads: the walk colored lines, the frame, the map and the names taken again as the view's
// thread wakes
static void window_colored(void)
{
    EMBED_ATOMIC_STORE(&g_window_colored, 1u);
    if (g_window_woken != NULL)
    {
        g_window_woken();
    }
}

// What the name does in this session: it is on the first start in it, and goes home on any start after. The session on
// disk is `seconds logon`, and the boot time reads a few seconds either way from one start to the next
EMBED_INLINE void window_wordmark_read(const GuiWindowCtx *args)
{
    char logon[GUI_WINDOW_LOGON_MAX_LEN];
    EMBED_CALL(capacity_logon_internal.logon_by_name, CapacityLogonCtx, .logon = logon,
               .capacity_bytes = sizeof(logon));
    const unsigned long long booted = booted_seconds();
    char saved_text[GUI_WINDOW_LOGON_MAX_LEN + 64u];
    const char *const saved = state_entry_value(&(StateEntryCfg){
        .entries = args->entries, .key = GUI_WINDOW_WORDMARK_KEY, .out = saved_text, .capacity = sizeof(saved_text)});
    int same = 0;
    if (saved != NULL)
    {
        const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = saved, .cap = POOL_BYTES});
        unsigned long long end = 0ULL;
        const unsigned long long then =
            EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = saved, .at = 0ULL, .size = size, .end = &end);
        const unsigned long long apart = (then > booted) ? (then - booted) : (booted - then);
        same = (end < size) && (saved[end] == ' ') && (apart < GUI_WINDOW_SESSION_SECONDS) &&
               cellul.eq(&(CatenaFinitaCfg){.src = saved + end + 1ULL, .other = logon, .cap = sizeof(logon)});
    }
    if (same)
    {
        EMBED_CALL(wordmark_still_table.land, WordmarkStillCfg, .wordmark = &args->window->wordmark);
    }
    else
    {
        EMBED_CALL(wordmark_frame.are, WordmarkFrameCfg, .wordmark = &args->window->wordmark,
                   .now_ms = clock_milliseconds());
    }
    char text[GUI_WINDOW_LOGON_MAX_LEN + 32u];
    VerbaLinea now = {text, sizeof(text), 0ULL};
    mmgr_line_decimal(&now, booted, 1u);
    mmgr_line_ch(&now, ' ');
    mmgr_line_put(&now, logon);
    if (mmgr_line_finish(&now) != 0ULL)
    {
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_WORDMARK_KEY, .value = text);
    }
}

// the side_menu's group saved displayed, the tool of that name where its window is the side
EMBED_INLINE void window_group_read(const GuiWindowCtx *args)
{
    char group_text[64];
    const char *const group = state_entry_value(&(StateEntryCfg){
        .entries = args->entries, .key = GUI_WINDOW_GROUP_KEY, .out = group_text, .capacity = sizeof(group_text)});
    for (unsigned int at = 0u; (group != NULL) && (at < g_tools_count); at += 1u)
    {
        if ((EMBED_CALL(window_side_menu.dock, SideMenuCfg, .at = at) == TOOL_DOCK_LEFT) &&
            cellul.eq(&(CatenaFinitaCfg){.src = g_tools[at].name, .other = group, .cap = 32ULL}))
        {
            // the tools are fewer than an int counts
            args->window->side_menu.displayed = (int)at;
        }
    }
    EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = args->window, .event = GUI_PANE_DISPLAYED);
}

static void window_start_called(const GuiWindowCfg *args)
{
    WindowWindow *const window = args->window;
    g_window = window;
    g_window_woken = args->woken;
    window->view_displayed = -1;
    window->split_displayed_seen = -1;
    window->split_beside_seen = -1;
    window->beside_sized = -1;
    const char *const root = command_line_root();
    window->title = command_line_tree_name();
    EMBED_CALL(document_colored.colors_to, DocumentColoredCfg, .colored = window_colored, .threaded = 1);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &err_msg);
    menus_answers(&(MenusOpenCfg){
        .disabled = window_item_disabled, .checked = window_item_checked, .fill = window_menus_fill});
    EMBED_CALL(window_reader_menus_read, GuiWindowCtx, .window = window);
    servers_problems_begin(args->woken);
    EMBED_CALL(cli_scripts_window.begin, CliScriptsWindowCfg, .woken = args->woken);
    EMBED_CALL(cli_notebook_cells_step.begin, CliNotebookCellsStepCfg, .woken = args->woken);
    servers_panels_begin(&(ServersPanelsCfg){.root = root});
    char folder[PATH_MAX_LEN];
    // The entries of orior's folder, read for this call. The modules restore from them, and each copies what it keeps.
    // The entries go back before the call returns
    StateEntries entries_read = {NULL, g_view_owner, 0u};
    if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        entries_read = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    }
    const StateEntries *const entries = &entries_read;
    EMBED_CALL(window_macro_bindings_read, GuiWindowCtx, .entries = entries);
    EMBED_CALL(window_status_layout_read, GuiWindowCtx, .entries = entries);
    window_workspace_mounted();
    EMBED_CALL(cli_tests_pane.begin, CliTestsPaneCfg, .woken = args->woken, .entries = entries);
    EMBED_CALL(cli_runs_pane.begin, CliRunsPaneCfg, .woken = args->woken);
    EMBED_CALL(cli_search_pane.begin, CliSearchPaneCfg, .woken = args->woken, .entries = entries);
    EMBED_CALL(cli_git_log.begin, CliGitLogCfg, .woken = args->woken, .entries = entries);
    EMBED_CALL(cli_changes.begin, CliGitChangesCfg, .woken = args->woken);
    EMBED_CALL(cli_preview.begin, CliPreviewCfg, .entries = entries);
    EMBED_CALL(cli_crumbs.begin, CliCrumbsCfg, .entries = entries);
    EMBED_CALL(job_runs_woken.begin, JobRunsWokenCfg, .woken = args->woken);
    EMBED_CALL(debug_pane_view.begin, DebugPaneViewCfg, .root = root, .woken = args->woken);
    EMBED_CALL(cli_profile_pane.begin, CliProfilePaneCfg, .woken = args->woken);
    EMBED_CALL(cli_containers_pane.begin, CliContainersPaneCfg, .woken = args->woken);
    EMBED_CALL(comms_pane.begin, CommsPaneCfg, .woken = args->woken);
    EMBED_CALL(cli_db_pane.begin, CliDbPaneCfg, .woken = args->woken);
    EMBED_CALL(cli_breakpoints.begin, CliBreakpointsCfg, .root = root, .entries = entries);
    EMBED_CALL(cli_marks.begin, CliMarksCfg, .root = root, .entries = entries);
    EMBED_CALL(cli_bookmarks.begin, CliBookmarksCfg, .root = root, .entries = entries);
    EMBED_CALL(cli_comments.begin, CliCommentsCfg, .root = root, .entries = entries);
    EMBED_CALL(cli_forge_comments.begin, CliForgeCommentsCfg, .woken = args->woken);
    EMBED_CALL(cli_diff_view_option_on.begin, CliDiffViewOptionOnCfg, .entries = entries);
    EMBED_CALL(window_settings_read, GuiWindowCtx, .window = window, .entries = entries);
    EMBED_CALL(window_wordmark_read, GuiWindowCtx, .window = window, .entries = entries);
    notices_restore(&(NoticesCfg){.entries = entries});
    terminal_tabs_restore(&(TerminalTabsCfg){.entries = entries, .root = root, .woken = g_window_woken});
    EMBED_CALL(window_terminal, GuiWindowCtx, .window = window, .starting = 1);
    if (root != NULL)
    {
        EMBED_CALL(window_group_read, GuiWindowCtx, .window = window, .entries = entries);
        view_session_restore(root, entries, window->rows, window->columns);
    }
    state_entries_release(&(StateEntriesCfg){.entries = &entries_read});
    // the command the window started with, run as the menus run it
    const Outcome *const launch = command_line_launched();
    if (launch->command[0] != '\0')
    {
        const char *words[LAUNCH_ARGS];
        for (unsigned int at = 0u; at < launch->args; at += 1u)
        {
            words[at] = EMBED_CALL(command_line_table.launch_arg, CommandLineCfg, .launch = launch, .at = at);
        }
        (void)window_command_named(launch->command, words, launch->args);
    }
    EMBED_CALL(window_file_started, GuiWindowCtx, .window = window);
    EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 1);
    EMBED_CALL(window_panels_take, GuiWindowCtx, .window = window);
    // the strip's switch, read with the settings, makes its claim
    EMBED_CALL(window_autohide, GuiWindowCtx, .window = window, .on = window->editing);
    // the pane in sight collapses a rest after the window begins, where the pointer never comes to it
    EMBED_CALL(window_sides.settle, SidesCfg, .sides = &window->sides, .time_ms = clock_milliseconds());
    if (window->wordmark.exists && !window->wordmark.tree_read)
    {
        EMBED_CALL(wordmark_still_table.tree_read, WordmarkStillCfg, .wordmark = &window->wordmark);
    }
    window->pending = 1;
}

void gui_window_start(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_start_called(args);
    window_frames_given();
}

static void window_step_called(const GuiWindowCfg *args)
{
    WindowWindow *const window = args->window;
    // each command owes the frame that window_command_named gives it
    (void)reach_take(&(ReachCfg){.run = window_command_named});
    EMBED_CALL(window_glide_step, GuiWindowCtx, .window = window);
    // The door's read of the relative motion, kept as it came. It answers the counts added up since the last read, and
    // the counts start again. A count of a mouse moved for years is far inside 20 digits
    if (window->relative_read_held)
    {
        char counts[48];
        VerbaLinea line = {counts, sizeof(counts), 0ULL};
        mmgr_line_decimal_signed(&line, window->relative_x);
        mmgr_line_ch(&line, ' ');
        mmgr_line_decimal_signed(&line, window->relative_y);
        (void)mmgr_line_finish(&line);
        window->relative_x = 0LL;
        window->relative_y = 0LL;
        window->relative_read_held = 0;
        reach_held_answer(&(ReachCfg){.done = 1, .text = counts});
    }
    // a door macro command's answer, given once its steps are all answered or its text is ready
    if (window->macro_held)
    {
        char text[ERR_MSG_MAX_LEN];
        VerbaLinea line = {text, sizeof(text), 0ULL};
        int done = 0;
        if (EMBED_CALL(cli_door_macro.step, CliDoorMacroCfg, .out = &line, .done = &done))
        {
            (void)mmgr_line_finish(&line);
            window->macro_held = 0;
            reach_held_answer(&(ReachCfg){.done = done, .text = text});
        }
        window->pending = 1;
    }
    // a sessions command's answer, given once the module has every host's line
    if (window->sessions_held)
    {
        char text[ERR_MSG_MAX_LEN];
        VerbaLinea line = {text, sizeof(text), 0ULL};
        int done = 0;
        if (EMBED_CALL(cli_sessions.step, CliSessionsCfg, .out = &line, .done = &done))
        {
            (void)mmgr_line_finish(&line);
            window->sessions_held = 0;
            reach_held_answer(&(ReachCfg){.done = done, .text = text});
        }
        window->pending = 1;
    }
    if (cli_scripts_marks_step())
    {
        window->pending = 1;
    }
    if (servers_problems_step())
    {
        window->side_menu.problems_marked = servers_problems_counts().errors != 0u;
        window->pending = 1;
    }
    if (servers_panels_step())
    {
        EMBED_CALL(window_panels_take, GuiWindowCtx, .window = window);
        window->pending = 1;
    }
    if (terminal_tabs_step())
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
    }
    EMBED_CALL(window_notebook_follow, GuiWindowCtx, .window = window);
    EMBED_CALL(window_skeleton_follow, GuiWindowCtx, .window = window);
    window->pending = notices_step() || window->pending;
    if (menus_rest())
    {
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
    }
    if (EMBED_ATOMIC_LOAD(&g_window_colored) != 0u)
    {
        EMBED_ATOMIC_STORE(&g_window_colored, 0u);
        // The colorer colored more lines, or a worker's answer landed for the view, as the bracket pair does. The text
        // does not change. Where the colors moved, the runs, the map's colors, the crumbs and the outline can change,
        // and the whole frame draws. Where they did not, the frame alone moved, and the editor's part draws
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0, .on = 1);
        EMBED_CALL(window_frame_telemetry, GuiWindowCtx, .window = window, .key = "colored");
        if (window->recolored)
        {
            EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_VIEW, .on = 1);
            window->pending = 1;
        }
    }
    // a run of tests reported on its own thread: the pane drawn anew
    window->pending = EMBED_CALL(cli_tests_pane.changed, CliTestsPaneCfg, .at = 0u) || window->pending;
    const unsigned long long now_ms = clock_milliseconds();
    // the query runs listed and the opened live runs read on their beats, and the side_menu's Runs mark goes with them
    if (EMBED_CALL(cli_runs_pane.step, CliRunsPaneCfg, .root = command_line_root(), .now_ms = now_ms,
                   .displayed = EMBED_CALL(window_table_displayed, GuiWindowCtx, .window_read = window,
                                           .table_read = &gui_runs_table)))
    {
        EMBED_CALL(cli_runs_pane.marks, CliRunsPaneCfg, .live_out = &window->side_menu.runs_live,
                   .panicked_out = &window->side_menu.runs_panicked);
        window->pending = 1;
    }
    // the explorer's folders listed again as the watch reports entries that came and went
    if (cli_files_explorer_changed())
    {
        cli_files_explorer_refresh();
        window->pending = 1;
    }
    // In the remote mode a far file's text that came opens its view. A save that the far imp refused goes out as a
    // failure's notice
    if (command_line_remote() && cli_remote_views_changed())
    {
        char opening[PATH_MAX_LEN];
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = opening, .src = window->remote_opening, .cap = sizeof(opening)});
        window->remote_opening[0] = '\0';
        if (opening[0] != '\0')
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = opening, .place = NULL);
        }
        char refused[ERR_MSG_MAX_LEN];
        if (cli_remote_views_refused(refused))
        {
            notice_post(&(NoticesCfg){.text = refused, .failed = 1});
        }
        window->pending = 1;
    }
    // The Search pane's query runs as its rest passes, or as the watch marks what it found stale. The Git pane's graph
    // and the Changes read again the same way while each is in sight
    window->pending =
        EMBED_CALL(cli_search_pane.step, CliSearchPaneCfg, .root = command_line_root(), .now_ms = now_ms) ||
        window->pending;
    // the quick open's rows asked for again while the read of the tree runs
    window->pending = EMBED_CALL(cli_quick.again, CliQuickCfg, .now_ms = now_ms) || window->pending;
    // A statement that the Database pane ran on its thread adopted as it ends. Its grid then opens over the editor. The
    // grid reads the rows the view reaches
    window->pending = EMBED_CALL(cli_db_pane.step, CliDbPaneCfg, .now_ms = now_ms) || window->pending;
    static int s_db_running;
    const int db_running = EMBED_CALL(cli_db_pane.running, CliDbPaneCfg, .at = 0u);
    if (s_db_running && !db_running)
    {
        EMBED_CALL(window_work.open, WorkCfg, .work = &g_window_work, .table = &gui_dbgrid_table,
                   .frame = &window->frame);
        window->pending = 1;
    }
    s_db_running = db_running;
    window->pending = EMBED_CALL(cli_db_grid_step.step, CliDbGridStepCfg, .now_ms = now_ms) || window->pending;
    // Git Blame follows the displayed view
    EMBED_CALL(window_line_history_step, GuiWindowCtx, .window = window);
    // the displayed file's path, which the editor's rows read their breakpoints by
    static char s_editor_path[PATH_MAX_LEN];
    unsigned long long editor_row = 0ULL;
    window->editor.path = EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = window,
                                     .value_out = s_editor_path, .row_out = &editor_row)
                              ? s_editor_path
                              : NULL;
    EMBED_CALL(window_margin_step, GuiWindowCtx, .window = window);
    window->pending = EMBED_CALL(cli_git_log.step, CliGitLogCfg, .root = command_line_root(), .now_ms = now_ms,
                                 .on = EMBED_CALL(window_table_displayed, GuiWindowCtx, .window_read = window,
                                                  .table_read = &gui_git_table)) ||
                      window->pending;
    window->pending = EMBED_CALL(cli_changes.step, CliGitChangesCfg, .root = command_line_root(),
                                 .on = EMBED_CALL(window_table_displayed, GuiWindowCtx, .window_read = window,
                                                  .table_read = &gui_changes_table)) ||
                      window->pending;
    EMBED_CALL(window_runs_ended_step, GuiWindowCtx, .window = window);
    EMBED_CALL(window_ground_step, GuiWindowCtx, .window = window);
    // the edits that a server asked the window to write, taken and written into the tree's views
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const int written = servers_edits_take(&(ServersEditsCfg){
            .root = command_line_root(), .rows = window->rows, .columns = window->columns, .err_msg = &err_msg});
        if (written < 0)
        {
            why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-step.language-server-s-edits", .name = why);
        }
        else if (written > 0)
        {
            EMBED_CALL(window_displayed, GuiWindowCtx, .window = window);
        }
    }
    // what the jobs' runs reported on their threads, taken into the Run pane's rows, and the pane in the foot goes with
    // its last row
    if (EMBED_CALL(job_runs_woken.step, JobRunsWokenCfg, .woken = NULL))
    {
        if (EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window) == &gui_run_table)
        {
            EMBED_CALL(gui_run_pane.follow, GuiPaneCfg, .table = &gui_run_table,
                       .pane = EMBED_CALL(window_foot_pane, GuiWindowCtx, .window = window), .frame = &window->frame);
        }
        window->pending = 1;
    }
    // the Profile pane's reports read as the profile run writes them
    window->pending = EMBED_CALL(cli_profile_pane.step, CliProfilePaneCfg, .now_ms = now_ms) || window->pending;
    // the Review pane's pull request comments taken as a read or an act ends
    EMBED_CALL(window_comments_step, GuiWindowCtx, .window = window);
    // the Containers pane's list taken as a read or an act ends
    window->pending = EMBED_CALL(cli_containers_pane.step, CliContainersPaneCfg, .kind = 0u) || window->pending;
    // the Debug pane's events read as its sessions' adapters report them
    window->pending =
        EMBED_CALL(debug_pane_view.step, DebugPaneViewCfg, .root = command_line_root(), .now_ms = now_ms) ||
        window->pending;
    // a session of Debug File with Its C followed until it reports its process, then its native code attached
    EMBED_CALL(window_debug_mixed_follow, GuiWindowCtx, .window = window);
    // the Comms pane listed again as the comms layer moves while in sight, and a send's answer taken in
    window->pending =
        EMBED_CALL(comms_pane.step, CommsPaneCfg, .root = command_line_root(), .now_ms = now_ms,
                   .displayed = EMBED_CALL(window_table_displayed, GuiWindowCtx, .window_read = window,
                                           .table_read = &gui_comms_table)) ||
        window->pending;
    // the split laid out again where the views of its halves moved
    EMBED_CALL(window_split_follow, GuiWindowCtx, .window = window);
    // the definitions read again where the word under the cursor moved
    EMBED_CALL(window_definitions_follow, GuiWindowCtx, .window = window);
    // The preview's rectangle laid out again where its mode or its share moved, and the editor's size passed on. Its
    // items step for the view displayed in it, and its rectangle draws anew where they moved.
    //
    // A floated preview leaves no preview in the main window, and its items step at the floated window's size. The
    // preview turned off goes back from the floated window
    {
        // a mode is one of three
        const int mode = (int)EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .now_ms = now_ms);
        if ((window->floated_part == GUI_FLOATED_PREVIEW) && (mode == (int)CLI_PREVIEW_OFF))
        {
            EMBED_CALL(window_floated_part_set, GuiWindowCtx, .window = window, .at = GUI_FLOATED_TOOL);
        }
        const int floats = window->floated_part == GUI_FLOATED_PREVIEW;
        const int preview_mode = floats ? (int)CLI_PREVIEW_OFF : mode;
        const WindowFrame *const shown = floats ? &window->floated_frame : &window->frame;
        // a share is below a thousand
        const int preview_share = (int)EMBED_CALL(cli_preview.share_get, CliPreviewCfg, .now_ms = now_ms);
        if ((preview_mode != window->frame.preview_mode) || (preview_share != window->frame.preview_share))
        {
            window->frame.preview_share = preview_share;
            EMBED_CALL(frame_displayed.preview, FrameDisplayedCfg, .frame = &window->frame,
                       .displayed = preview_mode);
            if (window->stage != NULL)
            {
                window->stages_stale = 1;
                EMBED_CALL(window_autohide_layout, GuiWindowCtx, .window = window);
            }
            EMBED_CALL(window_view_resize, GuiWindowCtx, .window = window);
            window->pending = 1;
        }
        // a step that moved the items draws the preview's rectangle alone, as a change of the frame
        if (EMBED_CALL(cli_preview.step, CliPreviewCfg, .key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u),
                       .root = command_line_root(), .now_ms = now_ms, .width_px = shown->preview.width,
                       .height_px = shown->preview.height, .scale = shown->scale))
        {
            window->floated_pending = window->floated_pending || floats;
            if (!floats)
            {
                EMBED_CALL(window_damage_add, GuiWindowCtx, .window = window, .caret = window->frame.preview);
            }
        }
    }
    // The RAM readout reads the working set on every tick, and a change the readout shows, a tenth of a megabyte,
    // draws it. Nothing here sets a deadline, and an idle window draws no frame for it
    ProcessMemory measured;
    const unsigned long long was = window->memory_bytes;
    window->memory_bytes =
        EMBED_CALL(pid_internal.process_memory, PidCtx, .pid = process_own(), .memory = &measured)
            ? measured.working
            : 0ULL;
    // a readout that changes draws the status bar alone, as a change of the frame, and not a whole frame
    if ((window->memory_bytes / MEMORY_TENTH) != (was / MEMORY_TENTH))
    {
        EMBED_CALL(window_damage_add, GuiWindowCtx, .window = window, .caret = window->frame.status);
    }
    // The pages of the cellblock no cell holds go back to the system, and the working set then reads the live cells.
    // The release runs on a tick that runs for another reason, at most once in MEMORY_MS. It closes the cellblock
    // and walks every free page. Thus it runs only where the working set grew by MEMORY_GROWN after the last
    // release. A working set that did not grow holds no pages that a take touched again. It also waits for
    // MEMORY_MS without input: a take in use touches its pages again, and each page given back faults in once more
    window->memory_released_bytes =
        (window->memory_bytes < window->memory_released_bytes) ? window->memory_bytes : window->memory_released_bytes;
    // The overseer's tick on this, the main thread. The tick reads each process that it watches and applies its
    // limits. A changed state draws the dots again. Each half blink also draws them while a dot blinks
    const int overseen =
        EMBED_CALL(cli_overseer.tick, CliOverseerCfg, .now_ms = now_ms, .telemetry = window->telemetry);
    const unsigned long long blink = now_ms / CLI_OVERSEER_BLINK_MS;
    window->pending = overseen || ((blink != window->dots_blink) && cli_overseer_blinking()) || window->pending;
    window->dots_blink = blink;
    if (now_ms >= window->memory_due_ms)
    {
        if (window->telemetry)
        {
            pool_telemetry_log();
        }
        if ((now_ms >= window->input_ms + MEMORY_MS) &&
            (window->memory_bytes >= window->memory_released_bytes + MEMORY_GROWN))
        {
            pool_idle_released();
            window->memory_released_bytes =
                EMBED_CALL(pid_internal.process_memory, PidCtx, .pid = process_own(), .memory = &measured)
                    ? measured.working
                    : 0ULL;
        }
        window->memory_due_ms = now_ms + MEMORY_MS;
    }
    EMBED_CALL(busy_running.work, BusyRunningCfg, .busy = &window->busy,
               .running = servers_problems_checking(), .now_ms = clock_milliseconds());
}

void gui_window_step(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_step_called(args);
    window_frames_given();
}

// The panels over the editor drawn inside the work's inside. The hover goes under its word, and nothing shows where
// the word's line left the rows. The completion goes under the prefix's first cell, and the signature over the
// cursor's row
EMBED_INLINE void window_panels_draw(const GuiWindowCtx *args)
{
    const WindowFrame *const frame = &args->window->frame;
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = frame->scale);
    const float cell = EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg,
                                  .glyphs = &args->window->glyphs, .size = size);
    Rect anchor;
    const HoverPanel *const hover = args->window->hover.panel;
    args->window->hover.rect = (Rect){0, 0, 0, 0};
    if ((hover != NULL) && EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg,
                                      .editor_read = &args->window->editor, .place = frame->editor, .cell = cell,
                                      .scale = frame->scale, .line = hover->line, .col = hover->from, .rect = &anchor))
    {
        EMBED_CALL(gui_hover_raster.draw, GuiHoverRasterCfg, .hover = &args->window->hover,
                   .raster = args->window->raster, .glyphs = &args->window->glyphs, .palette = args->window->palette,
                   .anchor = anchor, .bounds = frame->inside, .scale = frame->scale);
    }
    const CompletionPanel *const completions = args->window->suggest.panel;
    args->window->suggest.rect = (Rect){0, 0, 0, 0};
    args->window->suggest.list = (Rect){0, 0, 0, 0};
    if ((completions != NULL) &&
        EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg,
                   .editor_read = &args->window->editor, .place = frame->editor, .cell = cell, .scale = frame->scale,
                   .line = completions->line, .col = completions->from, .rect = &anchor))
    {
        EMBED_CALL(gui_suggest_raster.draw, GuiSuggestRasterCfg, .suggest = &args->window->suggest,
                   .raster = args->window->raster, .glyphs = &args->window->glyphs, .palette = args->window->palette,
                   .anchor = anchor, .bounds = frame->inside, .scale = frame->scale);
    }
    args->window->signature.rect = (Rect){0, 0, 0, 0};
    if ((args->window->signature.panel != NULL) && (args->window->editor.frame != NULL) &&
        EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg,
                   .editor_read = &args->window->editor, .place = frame->editor, .cell = cell, .scale = frame->scale,
                   .line = args->window->editor.frame->cursor.line, .col = args->window->editor.frame->cursor.col,
                   .rect = &anchor))
    {
        EMBED_CALL(gui_signature_raster.draw, GuiSignatureRasterCfg, .signature = &args->window->signature,
                   .raster = args->window->raster, .glyphs = &args->window->glyphs, .palette = args->window->palette,
                   .anchor = anchor, .bounds = frame->inside, .scale = frame->scale);
    }
    // the rename box over the name's cell, where the name's line is among the rows
    if (args->window->rename.open &&
        EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg,
                   .editor_read = &args->window->editor, .place = frame->editor, .cell = cell, .scale = frame->scale,
                   .line = args->window->rename.from.line, .col = args->window->rename.from.col, .rect = &anchor))
    {
        EMBED_CALL(gui_rename.draw, GuiRenameCfg, .rename = &args->window->rename, .raster = args->window->raster,
                   .glyphs = &args->window->glyphs, .palette = args->window->palette, .anchor = anchor,
                   .bounds = frame->inside, .scale = frame->scale);
    }
    // The box of the far tree at the top of the work, a quarter of its width in. Its line is as tall as a line of code
    if (args->window->remote.open)
    {
        const int line =
            EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_CODE_LINE, .scale = frame->scale);
        const Rect top = {frame->inside.x + (frame->inside.width / 4), frame->inside.y + line, 0, line};
        EMBED_CALL(gui_rename.draw, GuiRenameCfg, .rename = &args->window->remote, .raster = args->window->raster,
                   .glyphs = &args->window->glyphs, .palette = args->window->palette, .anchor = top,
                   .bounds = frame->inside, .scale = frame->scale);
    }
    // the box of a command's words where the far tree's box goes
    if (args->window->words.open)
    {
        const int line =
            EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_CODE_LINE, .scale = frame->scale);
        const Rect top = {frame->inside.x + (frame->inside.width / 4), frame->inside.y + line, 0, line};
        EMBED_CALL(gui_rename.draw, GuiRenameCfg, .rename = &args->window->words, .raster = args->window->raster,
                   .glyphs = &args->window->glyphs, .palette = args->window->palette, .anchor = top,
                   .bounds = frame->inside, .scale = frame->scale);
    }
    // the quick open over every part, near the top of the work
    EMBED_CALL(gui_quick.draw, GuiQuickCfg, .raster = args->window->raster, .glyphs = &args->window->glyphs,
               .palette = args->window->palette, .frame = frame, .pointed = -1);
}

// what the status bar shows, from the view displayed, the editor's frame as last taken, the notices and the window's
// own
GuiStatus window_status_read(const GuiWindowCtx *args)
{
    const ViewFrame *const displayed = args->window_read->editor.frame;
    const int at = editor_view_displayed();
    // the view displayed is among the views: its path copied into the window thread's own buffer, which the status
    // reads
    static char s_status_path[PATH_MAX_LEN];
    char key[NAME_MAX_LEN];
    const int named = (at >= 0) &&
                      view_path_at(&(ViewAtCfg){.at = (unsigned int)at, .path_out = s_status_path}) &&
                      editor_view_key(&(ViewAtCfg){.at = (unsigned int)at, .key_out = key});
    // the notice on show: its first line copied into the window thread's own buffer, which the status reads
    static char s_status_notice[PATH_MAX_LEN];
    const int noticed = notice_displayed(&(NoticesCfg){.text_out = s_status_notice});
    const Position none = {0ULL, 0ULL};
    const Position cursor = (displayed != NULL) ? displayed->cursor : none;
    const Position anchor = (displayed != NULL) ? displayed->anchor : none;
    return (GuiStatus){named ? s_status_path : "",
                       displayed != NULL,
                       cursor.line,
                       cursor.col,
                       anchor.line,
                       anchor.col,
                       named && EMBED_CALL(editor_document.crlf, DocumentCfg, .key = key),
                       (displayed != NULL) ? displayed->indent_tabs : -1,
                       (displayed != NULL) ? displayed->indent_size : 4u,
                       args->window_read->memory_bytes,
                       noticed ? s_status_notice : "",
                       command_line_notice_failed(),
                       notices_focused(),
                       notices_waiting(),
                       &g_window_status_layout,
                       args->window_read->plugin_badge};
}

// The view drawn: the tabs row, the editor with the map beside it, and the side where one is on display. Each goes on
// the ground where the base put it, and the panels go over them
EMBED_INLINE void window_view_draw(const GuiWindowCtx *args)
{
    const WindowFrame *const frame = &args->window->frame;
    const Palette *const palette = args->window->palette;
    Raster *const raster = args->window->raster;
    EMBED_CALL(window_tabs_follow, GuiWindowCtx, .window = args->window);
    // the tabs' beads bake one a frame, and the window owes a frame while any waits
    args->window->pending =
        (EMBED_CALL(gui_tabs_glyphs_frame.draw, GuiTabsGlyphsFrameCfg, .raster = raster,
                    .glyphs = &args->window->glyphs, .palette = palette, .frame = frame,
                    .buttons = &args->window->tab_buttons, .time_ms = clock_milliseconds()) != 0u) ||
        args->window->pending;
    // The ink of the caret's blink, before the editor draws. The other cursors' carets take it with the text, and the
    // view's own caret takes it last
    args->window->caret_color = EMBED_CALL(window_caret_color, GuiWindowCtx, .window_read = args->window);
    args->window->editor.caret_color = args->window->caret_color;
    // The view over the editor drawn in its place, else the editor. The displayed file's diagnostics get a line under
    // them on the rows drawn, and the map goes beside it
    Work *const work = EMBED_CALL(window_work_here, GuiWindowCtx, .window_read = args->window);
    if (EMBED_CALL(window_work.is_open, WorkCfg, .work_read = work))
    {
        EMBED_CALL(window_work.draw, WorkCfg, .work_read = work, .frame = frame, .raster = raster,
                   .glyphs = &args->window->glyphs, .icons = &args->window->icons, .palette = palette);
    }
    else
    {
        // the token names' colors retained for the editor's text and the map, read again only where the names change
        EMBED_CALL(gui_editor_palette.colors_retain, GuiEditorPaletteCfg, .editor = &args->window->editor,
                   .palette = palette);
        EMBED_CALL(gui_editor_position_scale.draw, GuiEditorPositionScaleCfg, .editor = &args->window->editor,
                   .raster = raster, .glyphs = &args->window->glyphs, .palette = palette, .place = frame->editor,
                   .notch = (frame->controls_pane_share > 0) ? frame->controls_pane : (Rect){0, 0, 0, 0},
                   .radius = frame->radius, .scale = frame->scale,
                   .key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u));
        // the second split's view in its half, with no caret and no scrollbars
        if (args->window->beside.frame != NULL)
        {
            EMBED_CALL(gui_editor_palette.colors_retain, GuiEditorPaletteCfg, .editor = &args->window->beside,
                       .palette = palette);
            EMBED_CALL(gui_editor_position_scale.draw, GuiEditorPositionScaleCfg, .editor = &args->window->beside,
                       .raster = raster, .glyphs = &args->window->glyphs, .palette = palette, .place = frame->split,
                       .notch = (frame->controls_pane_share > 0) ? frame->controls_pane : (Rect){0, 0, 0, 0},
                       .radius = frame->radius, .scale = frame->scale,
                       .key = EMBED_CALL(window_beside_key, GuiWindowCtx, .window = args->window));
        }
        const unsigned int code_size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                                .pixels = GUI_CODE_SIZE, .scale = frame->scale);
        EMBED_CALL(gui_problems_path_raster.underlined, GuiProblemsPathRasterCfg, .editor = &args->window->editor,
                   .raster = raster, .palette = palette, .place = frame->editor,
                   .cell = EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg,
                                      .glyphs = &args->window->glyphs, .size = code_size),
                   .scale = frame->scale);
        EMBED_CALL(gui_minimap_position.draw, GuiMinimapPositionCfg, .map = &args->window->minimap, .raster = raster,
                   .palette = palette, .editor = &args->window->editor, .place = frame->map_whole, .clip = frame->map,
                   .scale = frame->scale,
                   .on_screen = EMBED_CALL(window_on_screen, GuiWindowCtx, .window_read = args->window));
        // the editor's scrollbars, down its right side and across its foot, each where the view is on the grid
        for (int across = 0; across <= 1; across += 1)
        {
            EMBED_CALL(window_editor_bar_layout, GuiWindowCtx, .window = args->window, .on = across);
            unsigned long long total = 0ULL;
            unsigned long long displayed = 0ULL;
            unsigned long long first = 0ULL;
            EMBED_CALL(window_editor_bar_numbers, GuiWindowCtx, .window_read = args->window, .on = across,
                       .total_out = &total, .displayed_out = &displayed, .first_out = &first);
            EMBED_CALL(window_scrollbar.draw, ScrollbarCfg,
                       .bar_read = across ? &args->window->editor_across : &args->window->editor_down, .raster = raster,
                       .palette = palette, .total = total, .displayed = displayed, .first = first,
                       .pointed = args->window->editor_bar_dragged == (across ? 2u : 1u));
        }
    }
    // the preview beside the text or over the editor's rectangle, as its mode positions the frame
    EMBED_CALL(gui_preview.draw, GuiPreviewCfg, .raster = raster, .glyphs = &args->window->glyphs, .palette = palette,
               .frame = frame);
    // The tabs row's scrollbar hangs over the editor's top while the row holds more tabs than it shows. It is
    // only while the row is whole
    if (frame->tabs_share >= FIXED_ONE)
    {
        EMBED_CALL(window_tabs_bar_layout, GuiWindowCtx, .window = args->window);
        unsigned long long whole = 0ULL;
        unsigned long long width = 0ULL;
        unsigned long long left = 0ULL;
        EMBED_CALL(window_tabs_bar_numbers, GuiWindowCtx, .window_read = args->window, .total_out = &whole,
                   .displayed_out = &width, .first_out = &left);
        // the band the row grows down by takes the row's own ground, as the page's row does
        if (EMBED_CALL(window_scrollbar.needed, ScrollbarCfg, .total = whole, .displayed = width))
        {
            EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster,
                       .rect = args->window->tabs_bar.rect, .color = palette->surface);
        }
        EMBED_CALL(window_scrollbar.draw, ScrollbarCfg, .bar_read = &args->window->tabs_bar, .raster = raster,
                   .palette = palette, .total = whole, .displayed = width, .first = left,
                   .pointed = args->window->editor_bar_dragged == 3u);
    }
    if (!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = frame->side) &&
        (args->window->side_menu.displayed >= 0))
    {
        // the tool displayed is among the tools; its pane drawn where it is as it slides, the side its rectangle moved
        // by its way gone
        const Tool *const tool = EMBED_CALL(window_tool, GuiWindowCtx, .window_read = args->window);
        WindowFrame slid = *frame;
        slid.side = frame->side_pane;
        EMBED_CALL(gui_pane.draw, GuiPaneCfg,
                   .table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = args->window),
                   .pane_read = EMBED_CALL(window_pane, GuiWindowCtx, .window = args->window), .frame = &slid,
                   .raster = raster, .glyphs = &args->window->glyphs, .icons = &args->window->icons, .palette = palette,
                   .title = command_line_message(tool->label),
                   .tree = (args->window->title != NULL) ? args->window->title : "",
                   .cursor_line =
                       (args->window->editor.frame != NULL) ? args->window->editor.frame->cursor.line : 0ULL);
    }
    // the Definitions pane in its column at the right, where the column shows
    const GuiPaneTable *const definitions =
        EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = args->window);
    if (definitions != NULL)
    {
        EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = definitions, .pane_read = &args->window->definitions_pane,
                   .frame = frame, .raster = raster, .glyphs = &args->window->glyphs, .icons = &args->window->icons,
                   .palette = palette, .title = command_line_message("tool.definitions"),
                   .tree = (args->window->title != NULL) ? args->window->title : "",
                   .cursor_line =
                       (args->window->editor.frame != NULL) ? args->window->editor.frame->cursor.line : 0ULL);
    }
    // the pane of the tool docked at the right, in the side at the right
    const GuiPaneTable *const right = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = args->window);
    if (right != NULL)
    {
        // the tool at the right is among the tools
        EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = right,
                   .pane_read = EMBED_CALL(window_right_pane, GuiWindowCtx, .window = args->window), .frame = frame,
                   .raster = raster, .glyphs = &args->window->glyphs, .icons = &args->window->icons, .palette = palette,
                   .title = command_line_message(g_tools[args->window->side_menu.right].label),
                   .tree = (args->window->title != NULL) ? args->window->title : "",
                   .cursor_line =
                       (args->window->editor.frame != NULL) ? args->window->editor.frame->cursor.line : 0ULL);
    }
    // The panel drawn where it is as it arrives, its rectangle and its views' moved down by its way left. It is the
    // footer tool's pane where one is in it, else the terminal
    WindowFrame arriving = *frame;
    arriving.terminal = frame->terminal_drawn;
    arriving.terminal_views = frame->terminal_views_drawn;
    const GuiPaneTable *const foot = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = args->window);
    if (foot != NULL)
    {
        // the footer tool is among the tools
        EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = foot,
                   .pane_read = EMBED_CALL(window_foot_pane_read, GuiWindowCtx, .window_read = args->window),
                   .frame = &arriving, .raster = raster, .glyphs = &args->window->glyphs, .icons = &args->window->icons,
                   .palette = palette, .title = command_line_message(g_tools[args->window->side_menu.foot].label),
                   .tree = (args->window->title != NULL) ? args->window->title : "",
                   .cursor_line =
                       (args->window->editor.frame != NULL) ? args->window->editor.frame->cursor.line : 0ULL);
    }
    else
    {
        EMBED_CALL(gui_terminal.draw, GuiTerminalCfg, .terminal_read = &args->window->terminal, .frame = &arriving,
                   .glyphs = &args->window->glyphs, .raster = raster, .palette = palette);
    }
    // the change peek over the editor, under the lines of the change the CLI shows
    {
        const unsigned int peek_size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                                .pixels = GUI_CODE_SIZE, .scale = frame->scale);
        EMBED_CALL(gui_change_peek.draw, GuiChangePeekCfg, .raster = raster, .glyphs = &args->window->glyphs,
                   .icons = &args->window->icons, .palette = palette, .editor_read = &args->window->editor,
                   .place = frame->editor, .bounds = frame->inside,
                   .cell = EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg,
                                      .glyphs = &args->window->glyphs, .size = peek_size),
                   .scale = frame->scale);
        // the reference peek over the editor, under the line it opened on
        EMBED_CALL(gui_reference_peek.draw, GuiReferencePeekCfg, .raster = raster, .glyphs = &args->window->glyphs,
                   .icons = &args->window->icons, .palette = palette, .editor_read = &args->window->editor,
                   .place = frame->editor, .bounds = frame->inside,
                   .cell = EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg,
                                      .glyphs = &args->window->glyphs, .size = peek_size),
                   .scale = frame->scale, .key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u));
    }
    window_panels_draw(args);
}

// The base the frame just laid on the window's raster, kept whole. The kept raster comes again at the window's size
// where the size moved. Where no raster is there to take, no base stays, and the frames of changes lay their own base
EMBED_INLINE void window_base_retain(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const Raster *const raster = window->raster;
    Raster *const retained = &window->base_retained;
    window->base_retained_whole = 0;
    if ((retained->pixels == NULL) || (retained->width != raster->width) || (retained->height != raster->height))
    {
        retained->pixels = NULL;
        if (!EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = retained, .width = raster->width,
                        .height = raster->height, .part = BLOCK_BASE_RETAINED))
        {
            retained->pixels = NULL;
            return;
        }
    }
    memor.cpy(&(MemoriaCfg){.dst = retained->pixels,
                            .src = raster->pixels,
                            .bytes = (embed_word)raster->width * raster->height * sizeof(Color)});
    window->base_retained_whole = 1;
}

// The part `caret` of the kept base copied onto the window's raster, row by row. The part lies on both rasters, both of
// the same size, and its sides are not negative
EMBED_INLINE void window_base_copy(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window;
    const Raster *const retained = &window->base_retained;
    Raster *const raster = window->raster;
    const Rect part = args->caret;
    for (int y = part.y; y < part.y + part.height; y += 1)
    {
        const embed_word at = ((embed_word)y * raster->width) + (embed_word)part.x;
        memor.cpy(&(MemoriaCfg){.dst = raster->pixels + at,
                                .src = retained->pixels + at,
                                .bytes = (embed_word)part.width * sizeof(Color)});
    }
}

static void window_draw_called(const GuiWindowCfg *args)
{
    const WindowFrame *const frame = &args->window->frame;
    const Palette *const palette = args->window->palette;
    Raster *const raster = args->window->raster;
    // A frame with a clip draws again only the frame's changes, and the caret and the circle are as they were
    // outside it
    const Rect clip = raster->clip;
    const int clipped = (clip.width > 0) && (clip.height > 0);
    args->window->pending = 0;
    if (!clipped)
    {
        // a whole frame draws every change
        args->window->caret_alone = 0;
        args->window->busy_alone = 0;
        args->window->damage = (Rect){0, 0, 0, 0};
    }
    if (raster->pixels == NULL)
    {
        return;
    }
    // The base: the lattice as it is where its raster is the window's size, else the deep color. One pass through the
    // map lays the glass sheet about the work over it. The work's parts' grounds and the panes that slid in go over it
    // in the same pass. The controls' pane is the base's once it is there. While the name's pane is there, the view
    // does not draw and the lattice shows through the work
    const Raster *background_fill = &args->window->background_fill.raster;
    if ((background_fill->pixels == NULL) || (background_fill->width != raster->width) ||
        (background_fill->height != raster->height))
    {
        background_fill = NULL;
    }
    const int view_displayed = !args->window->wordmark.exists;
    // a stage of the claim's movement brings its map and its holes; only a frame at rest positions them
    const GuiStage *const stage = view_displayed ? args->window->stage : NULL;
    const Raster *const retained = &args->window->base_retained;
    const int retained_fits = args->window->base_retained_whole && (retained->pixels != NULL) &&
                              (retained->width == raster->width) && (retained->height == raster->height);
    if (clipped && retained_fits)
    {
        // a frame of changes alone copies its part of the base the last whole frame positioned
        EMBED_CALL(window_base_copy, GuiWindowCtx, .window = args->window, .caret = clip);
    }
    else if (stage != NULL)
    {
        EMBED_CALL(base_frame.paint, BaseFrameCfg, .base = &args->window->base, .palette = palette);
        EMBED_CALL(base_raster.map_draw, BaseRasterCfg, .base_read = &args->window->base, .map = &stage->map,
                   .raster = raster, .background_fill = background_fill, .color = palette->deep);
    }
    else
    {
        const WindowFrame *based = frame;
        WindowFrame bare;
        if (!view_displayed)
        {
            bare = *frame;
            bare.side = (Rect){0, 0, 0, 0};
            bare.tabs = (Rect){0, 0, 0, 0};
            bare.editor = (Rect){0, 0, 0, 0};
            bare.map = (Rect){0, 0, 0, 0};
            based = &bare;
        }
        (void)EMBED_CALL(base_frame.layout, BaseFrameCfg, .base = &args->window->base, .frame = based,
                         .palette = palette, .controls_steady = frame->controls_pane_share >= FIXED_ONE);
        EMBED_CALL(base_raster.draw, BaseRasterCfg, .base_read = &args->window->base, .raster = raster,
                   .background_fill = background_fill, .color = palette->deep);
    }
    // the theme's image over the editor's ground, where the base drew anew and the view shows
    if (view_displayed && !(clipped && retained_fits))
    {
        EMBED_CALL(window_theme_image_draw, GuiWindowCtx, .window = args->window);
    }
    if (!clipped)
    {
        // the base a whole frame positioned retained for the frames of changes alone after it
        EMBED_CALL(window_base_retain, GuiWindowCtx, .window = args->window);
    }
    // the table the panes lie on: the lattice with the sheet's tint and grain; each pane's corners rounded on it
    const Under table = EMBED_CALL(glass_glass.table, GlassCfg, .background_fill = background_fill,
                                      .color = palette->deep, .glass = palette->glass, .grain = palette->grain);
    const Color pane = EMBED_CALL(glass_glass.pane_tint, GlassCfg, .glass = palette->glass);
    // each pane as it draws, stretched by its bead's lag, gets round corners
    EMBED_CALL(raster_rect_radius_background.pane, RasterRectRadiusBackgroundCfg, .raster = raster,
               .background_fill = table, .rect = frame->top_menu_pane, .radius = frame->pane_radius, .inner = pane,
               .corners_only = 1);
    EMBED_CALL(raster_rect_radius_background.pane, RasterRectRadiusBackgroundCfg, .raster = raster,
               .background_fill = table, .rect = frame->side_menu_pane, .radius = frame->pane_radius, .inner = pane,
               .corners_only = 1);
    EMBED_CALL(raster_rect_radius_background.pane, RasterRectRadiusBackgroundCfg, .raster = raster,
               .background_fill = table, .rect = frame->status_pane, .radius = frame->pane_radius, .inner = pane,
               .corners_only = 1);
    // The work's inside: the tabs row, the editor with the map beside it, and the side where one is on display. Each
    // goes on the ground where the base put it
    if (view_displayed)
    {
        EMBED_CALL(window_view_draw, GuiWindowCtx, .window = args->window);
    }
    // The work's outline is a layer over the work's inside. First the holes that the parts make take the base again,
    // and a pane that comes down is over the rows under it. Then the outline goes over the rows and the holes, in the
    // lines the page draws. The signal goes along its head, with a thin line of it down its left. The link goes darker
    // down its right and along its foot, bent round its corners and round the holes. While
    // Preferences' window holds the focus, the signal is on its sheet's outline and the work's head and left take the
    // right's line
    const Color right_line = palette->work_line;
    const int work_focused = !(args->window->preferences.displayed && args->window->preferences.focused);
    const RasterOutline lines = {
        work_focused ? palette->signal : right_line,
        right_line,
        right_line,
        work_focused ? palette->work_left : right_line,
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = WORK_PAD_TOP, .scale = frame->scale),
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = WORK_PAD_RIGHT, .scale = frame->scale),
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = WORK_PAD_BOTTOM, .scale = frame->scale),
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = WORK_PAD_LEFT, .scale = frame->scale)};
    const Under clear = {background_fill, 0u, NULL, 0u, palette->deep};
    Rect holes_positioned[4];
    const unsigned int count = (stage != NULL) ? stage->hole_count
                                               : EMBED_CALL(frame_holes_table.holes, FrameHolesCfg,
                                                            .frame_read = frame, .holes = holes_positioned);
    const Rect *const holes = (stage != NULL) ? stage->holes : holes_positioned;
    const int base_fits = args->window->base_retained_whole && (retained->pixels != NULL) &&
                          (retained->width == raster->width) && (retained->height == raster->height);
    // a raster's sides are far inside what an int represents
    const Rect whole = clipped ? clip : (Rect){0, 0, (int)raster->width, (int)raster->height};
    for (unsigned int hole = 0u; base_fits && view_displayed && (hole < count); hole += 1u)
    {
        const Rect part =
            EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = holes[hole],
                       .other = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = whole,
                                           .other = (Rect){0, 0, (int)raster->width, (int)raster->height}));
        if (!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = part))
        {
            EMBED_CALL(window_base_copy, GuiWindowCtx, .window = args->window, .caret = part);
        }
    }
    EMBED_CALL(raster_radius_work.outline, RasterRadiusWorkCfg, .raster = raster, .work = frame->work,
               .inside = frame->inside, .radius = frame->radius, .lines = &lines, .holes = holes, .count = count,
               .table = table, .clear = clear);
    // the parts about the work, each on its pane: the side_menu, the bar with the menu bar's titles and the controls,
    // and the status bar
    EMBED_CALL(side_menu_frame_raster.draw, SideMenuFrameRasterCfg, .raster = raster,
               .icons = &args->window->icons, .palette = palette, .frame = frame,
               .side_menu_read = &args->window->side_menu, .buttons = &args->window->side_menu.buttons,
               .time_ms = clock_milliseconds());
    EMBED_CALL(top_menu_raster.draw, TopMenuRasterCfg, .raster = raster, .glyphs = &args->window->glyphs,
               .icons = &args->window->icons, .palette = palette, .frame = frame,
               .title = (args->window->title != NULL) ? args->window->title : "",
               .buttons = &args->window->top_menu_buttons, .time_ms = clock_milliseconds(),
               .pointed = args->window->top_menu_tool_pointed,
               .unread = (notices_waiting() != 0u) || notice_displayed(&(NoticesCfg){.text_out = NULL}));
    EMBED_CALL(controls_raster.draw, ControlsRasterCfg, .raster = raster, .palette = palette, .frame = frame,
               .buttons = &args->window->controls_buttons, .time_ms = clock_milliseconds());
    EMBED_CALL(gui_reader_bar.draw, GuiReaderBarCfg, .frame = frame, .raster = raster, .glyphs = &args->window->glyphs,
               .icons = &args->window->icons, .palette = palette, .pointed = args->window->reader_bar_pointed);
    EMBED_CALL(gui_menubar_glyphs_frame.titles_draw, GuiMenubarGlyphsFrameCfg, .menubar_read = &args->window->menubar,
               .raster = raster, .glyphs = &args->window->glyphs, .palette = palette, .frame = frame);
    const GuiStatus status = EMBED_CALL(window_status_read, GuiWindowCtx, .window_read = args->window);
    EMBED_CALL(gui_statusbar_status.draw, GuiStatusbarStatusCfg, .raster = raster, .glyphs = &args->window->glyphs,
               .icons = &args->window->icons, .palette = palette, .frame = frame, .status = &status);
    // the large name as it is or goes, the funnel over the whole window, and the eye over the bar and the side_menu
    EMBED_CALL(wordmark_frame.draw, WordmarkFrameCfg, .wordmark = &args->window->wordmark, .raster = raster,
               .glyphs = &args->window->glyphs, .icons = &args->window->icons, .palette = palette, .frame = frame,
               .now_ms = clock_milliseconds());
    EMBED_CALL(wordmark_frame.logo_draw, WordmarkFrameCfg, .wordmark_read = &args->window->wordmark,
               .raster = raster, .icons = &args->window->icons, .palette = palette, .frame = frame,
               .now_ms = clock_milliseconds());
    // the menus open go over every part, and the tip over them
    EMBED_CALL(gui_menubar_glyphs_frame.menus_draw, GuiMenubarGlyphsFrameCfg, .menubar_read = &args->window->menubar,
               .raster = raster, .glyphs = &args->window->glyphs, .palette = palette, .frame = frame);
    // the frame's size is pixels, well inside an int
    EMBED_CALL(tip_raster.draw, TipRasterCfg, .tip = &args->window->tip, .raster = raster,
               .glyphs = &args->window->glyphs, .palette = palette,
               .bounds = (Rect){0, 0, (int)frame->width, (int)frame->height}, .scale = frame->scale);
    // The caret last, at the ink its blink is at, where no panel or menu lies over it. It draws over the frame whole,
    // and its blink's flips draw it again alone. No caret shows while the view does not draw
    const Rect caret =
        EMBED_CALL(gui_editor_position.caret_rect, GuiEditorPositionCfg, .editor_read = &args->window->editor,
                   .glyphs = &args->window->glyphs, .place = frame->editor, .scale = frame->scale);
    // A clipped frame draws the caret only where the clip holds the caret and the caret drawn last. The caret writes
    // its pixels itself and saves those under it, and outside the clip it is as it was
    const Rect caret_in = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = caret, .other = clip);
    const Rect drawn = args->window->editor.caret_rect;
    const Rect drawn_in = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = drawn, .other = clip);
    const int caret_held = (caret_in.width == caret.width) && (caret_in.height == caret.height);
    const int drawn_held =
        !args->window->editor.caret_saved || ((drawn_in.width == drawn.width) && (drawn_in.height == drawn.height));
    const int caret_reached = !clipped || (caret_held && drawn_held);
    if (caret_reached && view_displayed && !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = caret) &&
        !EMBED_CALL(window_caret_cover, GuiWindowCtx, .window_read = args->window, .caret = caret))
    {
        (void)EMBED_CALL(gui_editor_raster.caret_draw, GuiEditorRasterCfg, .editor = &args->window->editor,
                         .raster = raster, .palette = palette, .caret = caret);
        args->window->caret_alone = 0;
    }
    else if (!clipped)
    {
        args->window->editor.caret_saved = 0;
    }
    // The busy circle over all of it, the pixels under it saved for its stages' steps. A clipped frame draws it only
    // where the clip holds it
    if (!clipped || !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg,
                                .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                                   .one = args->window->busy.under_rect, .other = clip)))
    {
        EMBED_CALL(busy_frame.draw, BusyFrameCfg, .now_ms = clock_milliseconds(),
                   .busy = &args->window->busy, .raster = raster, .palette = palette, .frame = frame);
    }
}

void gui_window_draw(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_draw_called(args);
    window_frames_given();
}

static Rect window_damage_draw_called(const GuiWindowCfg *args)
{
    WindowWindow *const window = args->window;
    Raster *const back = window->raster;
    Raster *const displayed = (window->displayed != NULL) ? window->displayed : back;
    const Rect damage = window->damage;
    window->damage = (Rect){0, 0, 0, 0};
    if (displayed->pixels == NULL)
    {
        return (Rect){0, 0, 0, 0};
    }
    // a raster's sides are far inside what an int represents
    const Rect cut = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = damage,
                                   .other = (Rect){0, 0, (int)displayed->width, (int)displayed->height});
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = cut))
    {
        return cut;
    }
    // the frame drawn as a whole frame is, on the raster displayed, every write cut to the changes
    window->raster = displayed;
    displayed->clip = cut;
    gui_window_draw(args);
    displayed->clip = (Rect){0, 0, 0, 0};
    window->raster = back;
    return cut;
}

Rect gui_window_damage_draw(const GuiWindowCfg *args)
{
    window_frames_taken();
    const Rect answer = window_damage_draw_called(args);
    window_frames_given();
    return answer;
}

static void window_hits_called(const GuiWindowHitsCfg *args)
{
    const WindowWindow *const window = args->window;
    const WindowFrame *const frame = &window->frame;
    ViewHits *const hits = args->hits;
    hits->width = frame->width;
    hits->height = frame->height;
    hits->border = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = BORDER, .scale = frame->scale);
    hits->minimize = EMBED_CALL(window_controls.rect, ControlsCfg, .frame = frame, .which = CONTROL_MINIMIZE);
    hits->maximize = EMBED_CALL(window_controls.rect, ControlsCfg, .frame = frame, .which = CONTROL_MAXIMIZE);
    hits->close = EMBED_CALL(window_controls.rect, ControlsCfg, .frame = frame, .which = CONTROL_CLOSE);
    // the menu bar's titles and its open menus are the client's, not the caption's, and the eye in the bar is too
    unsigned int clients = 0u;
    for (unsigned int at = 0u; at < window->menubar.titles; at += 1u)
    {
        hits->client[clients] = window->menubar.title[at].rect;
        clients += 1u;
    }
    const unsigned int levels = menus_levels();
    for (unsigned int level = 0u; (level < levels) && (level < MENUBAR_MENU_LEVELS); level += 1u)
    {
        hits->client[clients] = window->menubar.menu_rect[level];
        clients += 1u;
    }
    if (window->wordmark.home)
    {
        hits->client[clients] = EMBED_CALL(wordmark_frame.logo_square, WordmarkFrameCfg, .frame = frame,
                                           .now_ms = clock_milliseconds());
        clients += 1u;
    }
    // the bar's tools are the client's, each a button, not the caption's
    for (unsigned int at = 0u; at < TOP_MENU_TOOLS; at += 1u)
    {
        hits->client[clients] = EMBED_CALL(window_top_menu.tool_rect, TopMenuCfg, .frame = frame, .which = at);
        clients += 1u;
    }
    // the reader's toolbar row is the client's, its buttons and the room between them
    hits->client[clients] = frame->reader_bar;
    clients += 1u;
    hits->clients = clients;
    hits->caption = frame->top_menu;
    // The system's title bar moves the window, and the system's frame sizes it. The window's own row and edges are
    // then the client's, and a tiling manager's edges show no cursor of a resize
    if (window->system_title)
    {
        hits->border = 0;
        hits->caption = (Rect){0, 0, 0, 0};
    }
}

void gui_window_hits(const GuiWindowHitsCfg *args)
{
    window_frames_taken();
    window_hits_called(args);
    window_frames_given();
}

static unsigned int window_hit_called(const GuiWindowInputCfg *args)
{
    Rect client[WINDOW_HIT_CLIENTS];
    ViewHits hits = {.client = client};
    EMBED_CALL(gui_window_table.hits, GuiWindowHitsCfg, .window = args->window_read, .hits = &hits);
    return cli_view_hit_of(&(CliViewThreadCfg){.hits = &hits, .x = args->input->x, .y = args->input->y});
}

unsigned int gui_window_hit(const GuiWindowInputCfg *args)
{
    window_frames_taken();
    const unsigned int answer = window_hit_called(args);
    window_frames_given();
    return answer;
}
