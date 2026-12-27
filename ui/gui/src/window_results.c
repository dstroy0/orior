// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_results.c: what a command of the CLI left for the window to show (window_results.h)
#include "window_results.h"
#include "gui_chrome.h"
#include "gui_frames.h"
#include "gui_preferences.h"
#include "gui_questions.h"
#include "gui_work.h"
#include "window_file_opens.h"
#include "window_floated.h"
#include "window_own.h"
#include "window_pane_events.h"
#include "window_setting_values.h"
#include "window_settings.h"
#include "window_themes.h"
#include "window_view_frames.h"

// The box of the question that a command asked and no view shows yet. Its label names the words, and its empty field
// shows an example of them. Enter runs the command with the words typed, a space between two of them
static void window_question_shown(void)
{
    const CliViewQuestion *const question = cli_view_commands_question_taken();
    if (question != EMBED_NULL)
    {
        EMBED_CALL(gui_rename.open_empty, GuiRenameCfg, .box = GUI_RENAME_WORDS, .text = EMBED_NULL,
                   .label = question->label, .hint = question->hint);
        gui_redraw.owe();
    }
}

// Preferences opened, or closed where it is open. As it opens, its rows take the settings as orior's folder has them
static void window_preferences_turned(const GuiWindowCtx *args)
{
    EMBED_CALL(window_preferences_toggle, GuiWindowCtx, .window_read = window_own_read());
    char folder[PATH_MAX_LEN];
    if (gui_preferences_record.state()->preferences.displayed &&
        EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        StateEntries fresh = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
        EMBED_CALL(gui_preferences.rows_read, WindowPreferencesViewCfg, .entries = &fresh);
        state_entries_release(&(StateEntriesCfg){.entries = &fresh});
    }
}

// What a command of the CLI asked of the zoom and the panes. A pane that shows already stays. The side pane goes away
// where it shows, and comes back with the tool that it had
static void window_wish_done(const GuiWindowCtx *args, const CliViewWish *asked)
{
    const CliViewWish wish = *asked;
    if (wish.preferences)
    {
        window_preferences_turned(args);
    }
    if (wish.zoom != CLI_VIEW_ZOOM_NONE)
    {
        const int out = (wish.zoom == CLI_VIEW_ZOOM_OUT) ? -1 : 0;
        EMBED_CALL(gui_preferences.zoom_stepped, WindowPreferencesViewCfg,
                   .by = (wish.zoom == CLI_VIEW_ZOOM_IN) ? 1 : out);
    }
    if ((wish.pane == CLI_VIEW_PANE_NONE) || (wish.tool >= cli_view_tools_count))
    {
        return;
    }
    // the tools are fewer than an int counts, and the tool on display is among them where it is not negative
    const int displayed = gui_chrome_record.state()->side_menu.panes->displayed;
    if (wish.pane == CLI_VIEW_PANE_SIDE)
    {
        const int left = (displayed >= 0) && (EMBED_CALL(cli_view_layout.dock, CliViewLayoutCfg,
                                                         .at = (unsigned int)displayed) == TOOL_DOCK_LEFT);
        EMBED_CALL(window_own_tool_toggle, GuiWindowCtx, .at = left ? (unsigned int)displayed : wish.tool);
        return;
    }
    if (displayed != (int)wish.tool)
    {
        EMBED_CALL(window_own_tool_toggle, GuiWindowCtx, .at = wish.tool);
    }
    else if (wish.pane == CLI_VIEW_PANE_SHOWN)
    {
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window_read = window_own_read(), .event = GUI_PANE_DISPLAYED);
    }
    if (wish.pane == CLI_VIEW_PANE_KEYS)
    {
        EMBED_CALL(gui_pane_record.keys_set, GuiPaneCfg, .pane_number = wish.tool + 1u, .keys_on = 1);
    }
}

// Opens the file that a command of the CLI left. Where it does not open, the CLI can give another. The cursor of a
// step to a problem then goes past the files that do not open
static void window_opens_done(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    for (const CliViewOpen *open = cli_view_opens_taken(); open != EMBED_NULL; open = cli_view_opens_taken())
    {
        EMBED_CALL(window_file_open, GuiWindowCtx, .window_read = window_own_read(), .name = open->path,
                   .place = open->placed ? &open->place : EMBED_NULL);
        char opened[PATH_MAX_LEN];
        const int displayed = editor_view_displayed();
        // a far file opens as its text comes, and the view on display is among the views where it is not negative
        if (cellul.eq(&(CatenaFinitaCfg){.src = window->remote_opening, .other = open->path, .cap = PATH_MAX_LEN}) ||
            ((displayed >= 0) && view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = opened}) &&
             cellul.eq(&(CatenaFinitaCfg){.src = opened, .other = open->path, .cap = PATH_MAX_LEN})))
        {
            return;
        }
        cli_view_opens_failed();
    }
}

// What the window does past its own copy of a switch, as the CLI turns the switch of the setting `key`
static void window_switch_shown(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    static const char *const s_frame[] = {GUI_WINDOW_TOOLBAR_KEY, GUI_WINDOW_SYSTEM_TITLE_KEY,
                                          GUI_WINDOW_SIDE_TABS_KEY};
    static const char *const s_claim[] = {GUI_WINDOW_STRIP_EDGE_KEY, GUI_WINDOW_PANES_AUTO_KEY};
    static const char *const s_rows[] = {GUI_WINDOW_HIDE_COMMENTS_KEY, GUI_WINDOW_WORD_WRAP_KEY};
    static const char *const s_hints[] = {GUI_WINDOW_TYPE_HINTS_KEY, GUI_WINDOW_PARAMETER_HINTS_KEY};
    if (EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->key, .words = s_frame, .count = 3u))
    {
        // a slide under way takes stages made from the frame as it is now
        EMBED_CALL(gui_chrome_set.stages_stale, GuiChromeCfg, .on = 1);
    }
    if (EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->key, .words = s_claim, .count = 2u))
    {
        // the claim follows the switch at once, and a rest at the left edge brings the strip back
        EMBED_CALL(window_own_autohide, GuiWindowCtx, .on = gui_caret.state()->editing);
    }
    if (EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->key, .words = s_rows, .count = 2u))
    {
        // the rows on display change, and the views build their frames again
        EMBED_CALL(window_view_take, GuiWindowCtx, .window_read = window_own_read(), .edited = 0, .on = 0);
    }
    if (EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->key, .words = s_hints, .count = 2u))
    {
        EMBED_CALL(window_hints_want, GuiWindowCtx, .window_read = window);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SIDE_TABS_KEY))
    {
        // the tabs scroll to the tab on display in their new place
        window_own_tabs_scroll();
        EMBED_CALL(window_own_terminal, GuiWindowCtx);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_STICKY_KEY))
    {
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window_read = window_own_read(), .event = GUI_PANE_VIEW);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = CLI_THEME_SCHEME_SYSTEM_KEY))
    {
        cli_theme_commands_followed();
        EMBED_CALL(window_theme_wish_done, GuiWindowCtx, .window_read = window_own_read());
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_FLICK_KEY))
    {
        gui_scroll_set.flick_follow();
    }
}

// What the commands of the tabs ask of the window. The window draws the view now on display, with its notebook. It also
// opens the menu of the marked files, or of the bookmarks, at the editor
void window_tab_wish_done(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const unsigned int wish = cli_tab_commands_wish_taken();
    const int bookmarks = cli_line_commands_menu_taken();
    const int processes = cli_debug_commands_menu_taken();
    const int opened_as = cli_notebook_commands_shown_taken();
    if (((wish & CLI_TAB_WISH_SHOWN) != 0u) || opened_as)
    {
        EMBED_CALL(window_own_notebook_follow, GuiWindowCtx);
        EMBED_CALL(window_displayed, GuiWindowCtx, .window_read = window_own_read());
    }
    if (((wish & CLI_TAB_WISH_MENU) != 0u) || bookmarks || processes)
    {
        menus_own_open(&(MenusCfg){.rows = EMBED_NULL,
                                   .count = menus_own_count(),
                                   .place = MENU_PLACE_POINT,
                                   .x = window->frame.editor.x,
                                   .y = window->frame.editor.y});
        EMBED_CALL(window_own_menus_positioned, GuiWindowCtx);
    }
}

// What the commands of the compare views left. The changes whose rows are new get a key of the command's name, and
// their view goes to its row. The merge view closes once its file has the result, and each open tab reads that file
// again
static void window_compare_done(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    if (cli_compare_commands_laid() && (gui_work.view()->open == gui_diffview_work_table()))
    {
        (void)EMBED_CALL(window_work.key, WorkCfg, .work = gui_work.view(),
                         .frame = (cli_view_panes()->part == CLI_VIEW_FLOATED_WORK) ? &gui_floated.state()->frame
                                                                                    : &window->frame,
                         .name = "diff-space");
    }
    char path[PATH_MAX_LEN];
    if (cli_compare_commands_resolved_taken(path))
    {
        if (gui_work.view()->open == gui_mergeview_work_table())
        {
            EMBED_CALL(window_work.close, WorkCfg, .work = gui_work.view(), .frame = &window->frame);
        }
        window_file_reread(EMBED_NULL, path);
    }
}

// What the commands of the cursor ask of the window. A step through the changes goes to the diff view or the merge view
// over the editor as a key of its name. That view is in the main window or in the floated one
static void window_cursor_wish_done(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const unsigned int wish = cli_cursor_commands_wish_taken();
    if ((wish & (CLI_CURSOR_WISH_NEXT | CLI_CURSOR_WISH_PREVIOUS)) != 0u)
    {
        (void)EMBED_CALL(window_work.key, WorkCfg, .work = gui_work.view(),
                         .frame = (cli_view_panes()->part == CLI_VIEW_FLOATED_WORK) ? &gui_floated.state()->frame
                                                                                    : &window->frame,
                         .name = ((wish & CLI_CURSOR_WISH_NEXT) != 0u) ? "next-change" : "previous-change");
    }
    if ((wish & CLI_CURSOR_WISH_PLACED) != 0u)
    {
        EMBED_CALL(window_own_editing, GuiWindowCtx, .on = 1);
        EMBED_CALL(window_view_take, GuiWindowCtx, .window_read = window_own_read(), .edited = 0, .on = 0);
    }
    if ((wish & CLI_CURSOR_WISH_CRUMBS) != 0u)
    {
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window_read = window_own_read(), .event = GUI_PANE_VIEW);
    }
}

// What the commands on the past of a file ask of the window. The menu of the saves opens at the corner of the editor
static void window_history_wish_done(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const unsigned int wish = cli_history_commands_wish_taken();
    if ((wish & CLI_HISTORY_WISH_SHOWN) != 0u)
    {
        EMBED_CALL(window_displayed, GuiWindowCtx, .window_read = window_own_read());
    }
    if ((wish & CLI_HISTORY_WISH_MENU) != 0u)
    {
        menus_own_open(&(MenusCfg){.rows = EMBED_NULL,
                                   .count = menus_own_count(),
                                   .place = MENU_PLACE_POINT,
                                   .x = window->frame.editor.x,
                                   .y = window->frame.editor.y});
        EMBED_CALL(window_own_menus_positioned, GuiWindowCtx);
    }
}

// What the commands on the name at the cursor ask of the window. The peek opens under its line. The menu of the fixes
// and the box of the rename open at the caret
static void window_symbol_wish_done(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const unsigned int wish = cli_symbol_commands_wish_taken();
    const CliSymbolPeek *const peek = cli_symbol_commands_peek_taken();
    if (peek != EMBED_NULL)
    {
        (void)EMBED_CALL(gui_reference_peek.open, GuiReferencePeekCfg,
                         .from = peek->one ? GUI_REFERENCE_PEEK_ONE : GUI_REFERENCE_PEEK_TABLE, .key = peek->key,
                         .line = peek->line, .path = peek->path, .position = peek->place,
                         .name = (peek->name[0] != '\0') ? peek->name : EMBED_NULL, .root = command_line_root());
    }
    if ((wish & CLI_SYMBOL_WISH_SHOWN) != 0u)
    {
        EMBED_CALL(window_displayed, GuiWindowCtx, .window_read = window_own_read());
    }
    if ((wish & CLI_SYMBOL_WISH_REFERENCES) != 0u)
    {
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window_read = window_own_read(), .event = GUI_PANE_DISPLAYED);
    }
    if ((wish & CLI_SYMBOL_WISH_RENAME) != 0u)
    {
        (void)EMBED_CALL(gui_rename.open, GuiRenameCfg, .box = GUI_RENAME_SYMBOL, .key = gui_frames.displayed_key());
    }
    if ((wish & CLI_SYMBOL_WISH_ACTIONS) != 0u)
    {
        const Rect caret = EMBED_CALL(gui_editor_position.caret_rect, GuiEditorPositionCfg,
                                      .place = window->frame.editor, .scale = window->frame.scale);
        menus_own_open(&(MenusCfg){.rows = EMBED_NULL,
                                   .count = menus_own_count(),
                                   .place = MENU_PLACE_POINT,
                                   .x = caret.x,
                                   .y = caret.y + caret.height});
        EMBED_CALL(window_own_menus_positioned, GuiWindowCtx);
    }
}

// What the commands of the tools ask of the window. The window draws the terminal as its tabs now are. It also tells
// the quick open how many rows its box shows
static void window_tool_wish_done(const GuiWindowCtx *args)
{
    const unsigned int wish = cli_tool_commands_wish_taken();
    if ((wish & CLI_TOOL_WISH_TERMINAL) != 0u)
    {
        EMBED_CALL(window_own_terminal, GuiWindowCtx);
    }
    if ((wish & CLI_TOOL_WISH_QUICK) != 0u)
    {
        EMBED_CALL(cli_quick.step, CliQuickCfg,
                   .displayed = EMBED_CALL(gui_quick.displayed, GuiQuickCfg, .frame = &args->window_read->frame));
    }
}

// What the commands of folders and projects ask of the window. That is the box for the address of a far tree, whose
// label and example come from the row of the command in the catalog. It is also the question of the trust, and the
// plugins read again
static void window_project_wish_done(const GuiWindowCtx *args)
{
    const unsigned int wish = cli_project_commands_wish_taken();
    if ((wish & CLI_PROJECT_WISH_REMOTE) != 0u)
    {
        CommandLineItem item;
        const int named = menus_named(&(MenusCfg){.name = "open-remote", .item = &item});
        EMBED_CALL(gui_rename.open_empty, GuiRenameCfg, .box = GUI_RENAME_REMOTE,
                   .label = named ? item.input : EMBED_NULL, .hint = named ? item.hint : EMBED_NULL);
    }
    if ((wish & CLI_PROJECT_WISH_TRUST) != 0u)
    {
        (void)gui_questions.trust_ask();
    }
    if ((wish & CLI_PROJECT_WISH_PLUGINS) != 0u)
    {
        // the window reads the plugins from their folders on each ask: the palette and the view read them anew
        EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window_read = window_own_read());
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window_read = window_own_read(), .event = GUI_PANE_VIEW);
    }
}

// What a command of the CLI left for the window to show. That is its question, the setting that it saved, and the view
// that it opened over the editor. It is also what the command asked of the zoom and the panes
void window_view_result_shown(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    static const WorkTable *(*const s_over[5])(void) = {
        [CLI_VIEW_OVER_CHANGES] = gui_diffview_work_table,
        [CLI_VIEW_OVER_CONFLICTS] = gui_mergeview_work_table,
        [CLI_VIEW_OVER_REVIEW] = gui_reviewview_work_table,
        [CLI_VIEW_OVER_PRINT] = gui_printform_work_table,
    };
    window_question_shown();
    const CliViewWish wish = cli_view_commands_wish_taken();
    // the history of a file goes with the command that turns it off, before the next frame draws it
    EMBED_CALL(gui_editor_set.history, GuiEditorSetCfg, .history = cli_line_history());
    // a pane on display follows its dock first, and the setting of that dock then finds it there
    EMBED_CALL(window_own_layout_taken, GuiWindowCtx, .on = 1);
    window_own_panes_follow();
    char key[NAME_MAX_LEN];
    char value[PATH_MAX_LEN];
    if (EMBED_CALL(saved_setting.taken, SavedSettingCfg, .key_out = key, .value_out = value))
    {
        EMBED_CALL(window_preference_row_value, GuiWindowCtx, .window_read = window_own_read(), .key = key,
                   .value = value);
        EMBED_CALL(window_setting_apply, GuiWindowCtx, .window_read = window_own_read(), .key = key, .value = value);
        EMBED_CALL(window_switch_shown, GuiWindowCtx, .window_read = window, .key = key);
        EMBED_CALL(window_own_settings_layout, GuiWindowCtx, .on = wish.layout);
    }
    window_wish_done(args, &wish);
    window_project_wish_done(args);
    window_tab_wish_done(args);
    if (cli_split_commands_shown_taken())
    {
        EMBED_CALL(window_displayed, GuiWindowCtx, .window_read = window_own_read());
    }
    EMBED_CALL(window_own_split_follow, GuiWindowCtx);
    window_tool_wish_done(args);
    window_symbol_wish_done(args);
    window_history_wish_done(args);
    window_cursor_wish_done(args);
    window_compare_done(args);
    if (cli_macro_commands_played_taken())
    {
        EMBED_CALL(window_own_editing, GuiWindowCtx, .on = 1);
        EMBED_CALL(window_displayed, GuiWindowCtx, .window_read = window_own_read());
    }
    window_theme_wish_done(args);
    window_own_saved_done();
    window_opens_done(args);
    if (cli_place_commands_pin_taken())
    {
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window_read = window_own_read(), .event = GUI_PANE_VIEW);
    }
    const unsigned int over = cli_view_commands_over_taken();
    if (over != CLI_VIEW_OVER_NONE)
    {
        EMBED_CALL(window_work.open, WorkCfg, .work = gui_work.view(), .table = s_over[over](),
                   .frame = &window->frame);
    }
    gui_redraw.owe();
}
