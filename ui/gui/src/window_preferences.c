// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_preferences.c: Preferences and the settings of the window. The source preferences_view.c holds Preferences.
// This file
// gives it the calls of the window. It applies each setting as it changes, and reads the settings that orior's folder
// saved.
#include "../../../includes/messages/messages.h"
#include "window_internal.h"

// whether `name` is `key`
int window_is(const GuiWindowCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->key, .cap = LABEL_MAX_LEN});
}

unsigned int window_words_split(const GuiWindowCtx *args)
{
    VerbaLinea line = {args->value_out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->name);
    const unsigned long long length = mmgr_line_finish(&line);
    char *const end = args->value_out + length;
    char *word = args->value_out;
    unsigned int count = 0u;
    while ((word < end) && (count < GUI_WINDOW_WORDS))
    {
        // The word lies inside the copy, and the search stops at the copy's end. The call takes the byte found as its
        // offset from the word, which the call may write
        const char *const found = cellul.chr(&(CatenaFinitaCfg){
            .src = word, .cap = (unsigned long long)(end - word), .byte = (unsigned char)args->byte});
        char *const stop = (found != NULL) ? (word + (found - word)) : end;
        *stop = '\0';
        if (stop != word)
        {
            args->words_out[count] = word;
            count += 1u;
        }
        word = stop + 1;
    }
    return count;
}

// The box of the question that a command asked and no view shows yet. Its label names the words, and its empty field
// shows an example of them. Enter runs the command with the words typed, a space between two of them
static void window_question_shown(const GuiWindowCtx *args)
{
    const CliViewQuestion *const question = cli_view_commands_question_taken();
    if (question != NULL)
    {
        EMBED_CALL(gui_rename.open_empty, GuiRenameCfg, .rename = &args->window->words, .text = NULL,
                   .label = question->label, .hint = question->hint);
        args->window->pending = 1;
    }
}

int window_words_ask(const GuiWindowCtx *args)
{
    const int asked = EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name);
    window_question_shown(args);
    return asked;
}

int window_words_rest_ask(const GuiWindowCtx *args)
{
    const int asked = EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name, .given = args->words[0]);
    window_question_shown(args);
    return asked;
}

// The docks of the tools and the icons of the strip taken from the CLI. Where `on`, the view runs. Then the pane of a
// tool whose dock changed leaves its old part and shows in the new one
void window_layout_taken(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    int changed = window->frame.strip_hidden != cli_view_layout_hidden();
    window->frame.strip_hidden = cli_view_layout_hidden();
    for (unsigned int at = 0u; at < g_tools_count; at += 1u)
    {
        const unsigned int dock = EMBED_CALL(cli_view_layout.dock, CliViewLayoutCfg, .at = at);
        if (EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &window->chrome.side_menu, .at = at) == dock)
        {
            continue;
        }
        changed = 1;
        const int shown = args->on && EMBED_CALL(window_tool_shown, GuiWindowCtx, .window_read = window, .at = at);
        if (shown)
        {
            EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = at);
        }
        // a pane collapsed at the left is no longer the side's tool. The tools are fewer than an int counts
        if (args->on && (window->chrome.side_menu.displayed == (int)at))
        {
            window->chrome.side_menu.displayed = SIDE_MENU_NONE;
            window->chrome.side_menu.collapsed = 0;
            EMBED_CALL(window_side, GuiWindowCtx, .window = window);
        }
        EMBED_CALL(window_side_menu.dock_set, SideMenuCfg, .side_menu = &window->chrome.side_menu, .at = at,
                   .dock = dock);
        if (shown)
        {
            EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = at);
        }
    }
    // a slide under way takes stages made from the frame as it is now
    window->chrome.stages_stale = window->chrome.stages_stale || (args->on && changed);
}

// Preferences opened, or closed where it is open. As it opens, its rows take the settings as orior's folder has them
static void window_preferences_turned(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    EMBED_CALL(window_preferences_toggle, GuiWindowCtx, .window = window);
    char folder[PATH_MAX_LEN];
    if (window->preferences_view.preferences.displayed &&
        EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        StateEntries fresh = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
        EMBED_CALL(gui_preferences_view.rows_read, GuiPreferencesViewCfg, .view = &window->preferences_view,
                   .entries = &fresh);
        state_entries_release(&(StateEntriesCfg){.entries = &fresh});
    }
}

// What a command of the CLI asked of the zoom and the panes. A pane that shows already stays. The side pane goes away
// where it shows, and comes back with the tool that it had
static void window_wish_done(const GuiWindowCtx *args, const CliViewWish *asked)
{
    WindowWindow *const window = args->window;
    const CliViewWish wish = *asked;
    if (wish.preferences)
    {
        window_preferences_turned(args);
    }
    if (wish.zoom != CLI_VIEW_ZOOM_NONE)
    {
        const int out = (wish.zoom == CLI_VIEW_ZOOM_OUT) ? -1 : 0;
        EMBED_CALL(gui_preferences_view.zoom_stepped, GuiPreferencesViewCfg, .view = &window->preferences_view,
                   .by = (wish.zoom == CLI_VIEW_ZOOM_IN) ? 1 : out);
    }
    if ((wish.pane == CLI_VIEW_PANE_NONE) || (wish.tool >= g_tools_count))
    {
        return;
    }
    // the tools are fewer than an int counts, and the tool on display is among them where it is not negative
    const int displayed = window->chrome.side_menu.displayed;
    if (wish.pane == CLI_VIEW_PANE_SIDE)
    {
        const int left = (displayed >= 0) && (EMBED_CALL(cli_view_layout.dock, CliViewLayoutCfg,
                                                         .at = (unsigned int)displayed) == TOOL_DOCK_LEFT);
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window,
                   .at = left ? (unsigned int)displayed : wish.tool);
        return;
    }
    if (displayed != (int)wish.tool)
    {
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = wish.tool);
    }
    else if (wish.pane == CLI_VIEW_PANE_SHOWN)
    {
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_DISPLAYED);
    }
    if (wish.pane == CLI_VIEW_PANE_KEYS)
    {
        window->panes[wish.tool].keys = 1;
    }
}

// Opens the file that a command of the CLI left. Where it does not open, the CLI can give another. The cursor of a
// step to a problem then goes past the files that do not open
static void window_opens_done(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    for (const CliViewOpen *open = cli_view_opens_taken(); open != NULL; open = cli_view_opens_taken())
    {
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = open->path,
                   .place = open->placed ? &open->place : NULL);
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
    WindowWindow *const window = args->window;
    static const char *const s_frame[] = {GUI_WINDOW_TOOLBAR_KEY, GUI_WINDOW_SYSTEM_TITLE_KEY,
                                          GUI_WINDOW_SIDE_TABS_KEY};
    static const char *const s_claim[] = {GUI_WINDOW_STRIP_EDGE_KEY, GUI_WINDOW_PANES_AUTO_KEY};
    static const char *const s_rows[] = {GUI_WINDOW_HIDE_COMMENTS_KEY, GUI_WINDOW_WORD_WRAP_KEY};
    static const char *const s_hints[] = {GUI_WINDOW_TYPE_HINTS_KEY, GUI_WINDOW_PARAMETER_HINTS_KEY};
    if (EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->key, .words = s_frame, .count = 3u))
    {
        // a slide under way takes stages made from the frame as it is now
        window->chrome.stages_stale = 1;
    }
    if (EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->key, .words = s_claim, .count = 2u))
    {
        // the claim follows the switch at once, and a rest at the left edge brings the strip back
        EMBED_CALL(window_autohide, GuiWindowCtx, .window = window, .on = window->editing);
    }
    if (EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->key, .words = s_rows, .count = 2u))
    {
        // the rows on display change, and the views build their frames again
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0, .on = 0);
    }
    if (EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->key, .words = s_hints, .count = 2u))
    {
        EMBED_CALL(window_hints_want, GuiWindowCtx, .window = window);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SIDE_TABS_KEY))
    {
        // the tabs scroll to the tab on display in their new place
        window->tabs_displayed_seen = -2;
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_STICKY_KEY))
    {
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_VIEW);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SCHEME_SYSTEM_KEY))
    {
        EMBED_CALL(window_scheme_apply, GuiWindowCtx, .window = window);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_FLICK_KEY))
    {
        window->flick_down = window->flick_scroll ? window->flick_down : 0.0;
    }
}

// What a command of the CLI left for the window to show. That is its question, the setting that it saved, and the view
// that it opened over the editor. It is also what the command asked of the zoom and the panes
void window_view_result_shown(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    static const WorkTable *const s_over[4] = {
        [CLI_VIEW_OVER_CHANGES] = &gui_diffview_table,
        [CLI_VIEW_OVER_CONFLICTS] = &gui_mergeview_table,
        [CLI_VIEW_OVER_REVIEW] = &gui_reviewview_table,
    };
    window_question_shown(args);
    const CliViewWish wish = cli_view_commands_wish_taken();
    // the history of a file goes with the command that turns it off, before the next frame draws it
    window->editor.history = cli_line_history();
    // a pane on display follows its dock first, and the setting of that dock then finds it there
    EMBED_CALL(window_layout_taken, GuiWindowCtx, .window = window, .on = 1);
    char key[NAME_MAX_LEN];
    char value[PATH_MAX_LEN];
    if (EMBED_CALL(cli_view_settings.taken, CliViewSettingsCfg, .key_out = key, .value_out = value))
    {
        EMBED_CALL(window_preference_row_value, GuiWindowCtx, .window = window, .key = key, .value = value);
        EMBED_CALL(window_setting_apply, GuiWindowCtx, .window = window, .key = key, .value = value);
        EMBED_CALL(window_switch_shown, GuiWindowCtx, .window = window, .key = key);
        EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = wish.layout);
    }
    window_wish_done(args, &wish);
    window_opens_done(args);
    const unsigned int over = cli_view_commands_over_taken();
    if (over != CLI_VIEW_OVER_NONE)
    {
        EMBED_CALL(window_work.open, WorkCfg, .work = &g_window_work, .table = s_over[over], .frame = &window->frame);
    }
    window->pending = 1;
}

// the setting `key` saved as `value` in orior's folder, or taken out where `value` is NULL
void window_setting_save(const GuiWindowCtx *args)
{
    EMBED_CALL(cli_view_settings.save, CliViewSettingsCfg, .key = args->key, .value = args->value);
}

// The frame laid out again at the zoom and the palette, with the system's scale and the window's size kept. A color or
// a zoom reaches the ground, the frame and the view through it
EMBED_INLINE void window_preferences_layout(const GuiWindowCtx *args)
{
    WindowWindow *window = args->window;
    (void)EMBED_CALL(gui_window_width.resize, GuiWindowWidthCfg, .window = window, .width = window->frame.width,
                     .height = window->frame.height, .system_scale = window->system_scale);
    window->pending = 1;
    EMBED_CALL(gui_preferences_view.layout, GuiPreferencesViewCfg, .view = &window->preferences_view);
}

// The settings the window now draws with: the opacities and less motion, and Preferences owes a frame. Where `on` is
// 1, a zoom or a color changed, and the frame lays out again. That layout moves what a menu is on
void window_settings_layout(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const GuiPreferenceValues *const values = &window->preferences_view.values;
    EMBED_CALL(palette_own_bar_percent.opacity_layout, PaletteOwnBarPercentCfg, .own = &window->palette_own,
               .bar_percent = values->bar_percent, .editor_percent = values->editor_percent);
    EMBED_CALL(window_motion_layout, GuiWindowCtx, .window = window);
    window->preferences_view.pending = 1;
    if ((window->frame.width != 0u) && args->on)
    {
        window_preferences_layout(args);
    }
    window->pending = 1;
}

// Preferences' window opens where it is not open, and closes where it is open
void window_preferences_toggle(const GuiWindowCtx *args)
{
    EMBED_CALL(gui_preferences_view.toggle, GuiPreferencesViewCfg, .view = &args->window->preferences_view);
}

// The setting `key` at the text `value` taken into what the window draws with. These are the zoom, the language of the
// messages, the bar's and the editor's opacity, and less motion. Then a color of `color.`, and a command's own keys of
// `keys.`. The key of any other setting is the CLI's alone and changes nothing here
void window_setting_apply(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    // the CLI holds each switch, and the window keeps the copy that it draws with
    (void)EMBED_CALL(cli_view_switches.setting, CliViewSwitchesCfg, .key = args->key, .value = args->value);
    if (EMBED_CALL(gui_preferences_view.setting_apply, GuiPreferencesViewCfg, .view = &window->preferences_view,
                   .key = args->key, .value = args->value))
    {
        // the lattice of each window follows its setting
        if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_PREFERENCES_LATTICE_KEY))
        {
            EMBED_CALL(window_motion_layout, GuiWindowCtx, .window = window);
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_STICKY_KEY))
    {
        view_sticky_set(&(ViewAtCfg){.on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value)});
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_FUZZY_KEY))
    {
        cli_quick_fuzzy_set(&(CliQuickCfg){.on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value)});
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_COLUMN_KEY))
    {
        g_window_column_mode = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
        window->editor.column = g_window_column_mode;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SMOOTH_KEY))
    {
        window->scroll_smooth = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_TOOLBAR_KEY))
    {
        EMBED_CALL(frame_displayed.toolbar, FrameDisplayedCfg, .frame = &window->frame,
                   .displayed = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value));
        EMBED_CALL(window_reader_bar_follow, GuiWindowCtx, .window = window);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_FOCUS_FOLLOWS_KEY))
    {
        window->focus_follows = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_PAST_ENDS_KEY))
    {
        view_past_ends_set(&(ViewAtCfg){.on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value)});
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_PAIRS_KEY))
    {
        window->editor.pairs = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
        window->editor.colored_palette = NULL;
        window->beside.colored_palette = NULL;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_FLICK_KEY))
    {
        window->flick_scroll = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_HIDE_COMMENTS_KEY))
    {
        view_comments_hidden_set(&(ViewAtCfg){.on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value)});
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_WORD_WRAP_KEY))
    {
        view_word_wrap_set(&(ViewAtCfg){.on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value)});
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_WHITESPACE_KEY))
    {
        window->editor.whitespace = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_MARGIN_KEY))
    {
        window->editor.margin_line = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_PANES_AUTO_KEY))
    {
        window->chrome.autohide_wanted = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_STRIP_EDGE_KEY))
    {
        // the window makes the strip's claim as it begins
        window->chrome.strip_edge = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SIDE_TABS_KEY))
    {
        EMBED_CALL(frame_displayed.tabs_down, FrameDisplayedCfg, .frame = &window->frame,
                   .displayed = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SYSTEM_TITLE_KEY))
    {
        // the view's thread orders the system's decorations before the first frame shows
        window->chrome.system_title = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
        EMBED_CALL(frame_displayed.controls, FrameDisplayedCfg, .frame = &window->frame,
                   .displayed = !window->chrome.system_title);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SCHEME_KEY))
    {
        // the themes, read after the settings, take the palette of the scheme
        window->scheme_chosen =
            EMBED_CALL(window_is, GuiWindowCtx, .name = args->value, .key = "light") ? SCHEME_LIGHT : SCHEME_DARK;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SCHEME_SYSTEM_KEY))
    {
        window->scheme_follows = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_TYPE_HINTS_KEY))
    {
        window->type_hints = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_PARAMETER_HINTS_KEY))
    {
        window->parameter_hints = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_AUTOSAVE_KEY))
    {
        window->autosave = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_AUTOSAVE_AFTER_KEY))
    {
        EMBED_CALL(window_autosave_after_apply, GuiWindowCtx, .window = window, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_FORMAT_ON_SAVE_KEY))
    {
        window->format_on_save = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_TRIM_KEY))
    {
        window->trim = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_FINAL_NEWLINE_KEY))
    {
        window->final_newline = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_OPERATOR_KEY))
    {
        window->operator_next_line = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_DOC_MARGIN_KEY))
    {
        // the margin's columns, or the view's own where the setting reads `none` or no number
        const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = 32ULL});
        unsigned long long end = 0ULL;
        const unsigned long long columns =
            EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = args->value, .at = 0ULL, .size = size, .end = &end);
        view_fill_set(&(ViewAtCfg){.columns = ((size != 0ULL) && (end == size)) ? columns : 0ULL});
    }
    else if (EMBED_CALL(cli_view_layout.setting, CliViewLayoutCfg, .key = args->key, .value = args->value))
    {
        // the CLI read the dock or the icon of a tool
        EMBED_CALL(window_layout_taken, GuiWindowCtx, .window = window, .on = 0);
    }
}

// the settings orior's folder saved, the CLI's `entries`, taken over the window's defaults one at a time
void window_settings_read(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    window->scroll_smooth = 1;
    window->chrome.autohide_wanted = 1;
    window->chrome.strip_edge = 0;
    cli_view_layout_begin();
    cli_view_switches_begin();
    EMBED_CALL(window_layout_taken, GuiWindowCtx, .window = window, .on = 0);
    window->scheme_chosen = SCHEME_DARK;
    window->scheme_follows = 0;
    window->type_hints = 0;
    window->parameter_hints = 0;
    window->editor.whitespace = 0;
    window->autosave = 0;
    window->autosave_ms = GUI_WINDOW_AUTOSAVE_DEFAULT_MS;
    view_sticky_set(&(ViewAtCfg){.on = 1});
    view_fill_set(&(ViewAtCfg){.columns = 0ULL});
    window->operator_next_line = 0;
    EMBED_CALL(gui_preferences_view.settings_read, GuiPreferencesViewCfg, .view = &window->preferences_view,
               .entries = args->entries);
    if (window->themes.cell != NULL)
    {
        EMBED_CALL(window_themes_read, GuiWindowCtx, .window = window, .entries = args->entries);
    }
    else if (window_scheme(window) != SCHEME_DARK)
    {
        EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
    }
    EMBED_CALL(window_hints_want, GuiWindowCtx, .window = window);
    EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 1);
}

// the window of a call of Preferences
EMBED_INLINE WindowWindow *window_of_preferences(const GuiPreferencesViewCfg *args)
{
    // Explicit cast reads the context as the window that window_preferences_begin gave
    return (WindowWindow *)args->view->context;
}

static void window_program_applied(const GuiPreferencesViewCfg *args)
{
    EMBED_CALL(window_setting_apply, GuiWindowCtx, .window = window_of_preferences(args), .key = args->key,
               .value = args->value);
}

static int window_program_run(const GuiPreferencesViewCfg *args)
{
    return EMBED_CALL(window_command_run, GuiWindowCtx, .window = window_of_preferences(args), .name = args->name,
                      .words = args->words, .count = args->count);
}

static void window_program_layout(const GuiPreferencesViewCfg *args)
{
    EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window_of_preferences(args), .on = args->on);
}

// the color of `change` put into the chosen theme, where a theme is the chosen one
static int window_program_colored(const GuiPreferencesViewCfg *args)
{
    WindowWindow *const window = window_of_preferences(args);
    if ((window->themes.cell == NULL) || (window->theme_chosen >= window->themes.count))
    {
        return 0;
    }
    EMBED_CALL(window_theme_colored, GuiWindowCtx, .window = window, .change = args->change);
    return 1;
}

// the token `name` of the plugin `key` made `color` in the palette of the window, where the displayed file is of that
// plugin
static void window_program_tokened(const GuiPreferencesViewCfg *args)
{
    WindowWindow *const window = window_of_preferences(args);
    if (!cellul.eq(&(CatenaFinitaCfg){.src = window->tokens_id, .other = args->key, .cap = sizeof(window->tokens_id)}))
    {
        return;
    }
    for (unsigned int at = 0u; at < window->palette_own.colors.token_count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){
                .src = window->palette_own.token[at].name, .other = args->name, .cap = PALETTE_TOKEN_NAME}))
        {
            window->palette_own.token[at].color = args->color;
        }
    }
    EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 1);
}

static const GuiPreferencesProgram s_window_program = {
    .applied = window_program_applied,
    .run = window_program_run,
    .layout = window_program_layout,
    .colored = window_program_colored,
    .tokened = window_program_tokened,
    .command = "preferences",
};

int window_preferences_begin(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    GuiPreferencesView *const view = &window->preferences_view;
    view->glyphs = &window->glyphs;
    view->palette_own = &window->palette_own;
    view->chrome = &window->chrome;
    view->program = &s_window_program;
    view->context = window;
    return EMBED_CALL(gui_preferences_view.begin, GuiPreferencesViewCfg, .view = view);
}

static void window_preferences_resize_called(const GuiWindowWidthCfg *args)
{
    EMBED_CALL(gui_preferences_view.resize, GuiPreferencesViewCfg, .view = &args->window->preferences_view,
               .width = args->width, .height = args->height, .system_scale = args->system_scale);
}

void gui_window_preferences_resize(const GuiWindowWidthCfg *args)
{
    window_frames_taken();
    window_preferences_resize_called(args);
    window_frames_given();
}

static void window_preferences_hits_called(const GuiWindowHitsCfg *args)
{
    EMBED_CALL(gui_preferences_view.hits, GuiPreferencesViewCfg, .view_read = &args->window->preferences_view,
               .hits = args->hits);
}

void gui_window_preferences_hits(const GuiWindowHitsCfg *args)
{
    window_frames_taken();
    window_preferences_hits_called(args);
    window_frames_given();
}

static unsigned int window_preferences_hit_called(const GuiWindowInputCfg *args)
{
    Rect client[WINDOW_HIT_CLIENTS];
    ViewHits hits = {.client = client};
    EMBED_CALL(gui_window_table.preferences_hits, GuiWindowHitsCfg, .window = args->window_read, .hits = &hits);
    return EMBED_CALL(gui_chrome.hit_of, GuiChromeCfg, .hits_read = &hits, .x = args->input->x, .y = args->input->y);
}

unsigned int gui_window_preferences_hit(const GuiWindowInputCfg *args)
{
    window_frames_taken();
    const unsigned int answer = window_preferences_hit_called(args);
    window_frames_given();
    return answer;
}

static void window_preferences_draw_called(const GuiWindowCfg *args)
{
    EMBED_CALL(gui_preferences_view.draw, GuiPreferencesViewCfg, .view = &args->window->preferences_view);
}

void gui_window_preferences_draw(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_preferences_draw_called(args);
    window_frames_given();
}

static void window_preferences_close_called(const GuiWindowCfg *args)
{
    if (args->window->preferences_view.preferences.displayed)
    {
        EMBED_CALL(window_preferences_toggle, GuiWindowCtx, .window = args->window);
    }
}

void gui_window_preferences_close(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_preferences_close_called(args);
    window_frames_given();
}

static void window_preferences_given_called(const GuiWindowCfg *args)
{
    EMBED_CALL(gui_preferences_view.given, GuiPreferencesViewCfg, .view = &args->window->preferences_view);
}

void gui_window_preferences_given(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_preferences_given_called(args);
    window_frames_given();
}
