// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_setting_values.c: the value of a setting taken into what the window draws with, and the settings read as the
// window starts (window_setting_values.h)
#include "window_setting_values.h"
#include "gui_chrome.h"
#include "gui_preferences.h"
#include "gui_switches.h"
#include "window_frame.h"
#include "window_own.h"
#include "window_themes.h"

// whether a setting's text, `true` or `on`, switches on
static int window_setting_on(const GuiWindowCtx *args)
{
    return (args->value != EMBED_NULL) && (EMBED_CALL(window_is, GuiWindowCtx, .name = args->value, .key = "true") ||
                                           EMBED_CALL(window_is, GuiWindowCtx, .name = args->value, .key = "on"));
}

// Preferences' window opens where it is not open, and closes where it is open
void window_preferences_toggle(const GuiWindowCtx *args)
{
    (void)args;
    EMBED_CALL(gui_preferences.toggle, WindowPreferencesViewCfg);
}

// the row of Preferences whose key is `key` given the value `value`, where one is
void window_preference_row_value(const GuiWindowCtx *args)
{
    EMBED_CALL(gui_preferences_record.row_value, GuiPreferencesCfg, .key = args->key, .value = args->value);
}

// The setting `key` at the text `value` taken into what the window draws with. These are the zoom, the language of the
// messages, the bar's and the editor's opacity, and less motion. Then a color of `color.`, and a command's own keys of
// `keys.`. The key of any other setting is the CLI's alone and changes nothing here
void window_setting_apply(const GuiWindowCtx *args)
{
    // the CLI holds each switch, and the window keeps the copy that it draws with
    (void)EMBED_CALL(cli_view_switches.setting, CliViewSwitchesCfg, .key = args->key, .value = args->value);
    if (EMBED_CALL(gui_preferences.setting_apply, WindowPreferencesViewCfg, .key = args->key, .value = args->value))
    {
        // the lattice of each window follows its setting
        if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = WINDOW_PREFERENCES_LATTICE_KEY))
        {
            EMBED_CALL(window_own_motion_layout, GuiWindowCtx);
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
        EMBED_CALL(gui_editor_set.column, GuiEditorSetCfg,
                   .on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SMOOTH_KEY))
    {
        EMBED_CALL(gui_scroll_set.smooth, GuiScrollCfg,
                   .on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_TOOLBAR_KEY))
    {
        EMBED_CALL(window_own_toolbar, GuiWindowCtx,
                   .on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value));
        EMBED_CALL(window_own_reader_bar_follow, GuiWindowCtx);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_FOCUS_FOLLOWS_KEY))
    {
        EMBED_CALL(gui_switches.focus_follows, GuiSwitchesCfg,
                   .on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_PAST_ENDS_KEY))
    {
        view_past_ends_set(&(ViewAtCfg){.on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value)});
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_PAIRS_KEY))
    {
        EMBED_CALL(gui_editor_set.pairs, GuiEditorSetCfg,
                   .on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value));
        EMBED_CALL(gui_editor_set.colors_stale, GuiEditorSetCfg);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_FLICK_KEY))
    {
        EMBED_CALL(gui_scroll_set.flick, GuiScrollCfg,
                   .on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value));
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
        EMBED_CALL(gui_editor_set.whitespace, GuiEditorSetCfg,
                   .on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_MARGIN_KEY))
    {
        EMBED_CALL(gui_editor_set.margin_line, GuiEditorSetCfg,
                   .on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_PANES_AUTO_KEY))
    {
        EMBED_CALL(gui_chrome_set.autohide_wanted, GuiChromeCfg,
                   .on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_STRIP_EDGE_KEY))
    {
        // the window makes the strip's claim as it begins
        EMBED_CALL(gui_chrome_set.strip_edge, GuiChromeCfg,
                   .on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SIDE_TABS_KEY))
    {
        EMBED_CALL(window_own_tabs_down, GuiWindowCtx,
                   .on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SYSTEM_TITLE_KEY))
    {
        // the view's thread orders the system's decorations before the first frame shows
        EMBED_CALL(gui_chrome_set.system_title, GuiChromeCfg,
                   .on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value));
        EMBED_CALL(window_own_controls, GuiWindowCtx, .on = !gui_chrome_record.state()->system_title);
    }
    else if (cli_theme_commands_setting(args->key, args->value))
    {
        // The CLI keeps the scheme. The themes, read after the settings, take the palette of the scheme
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_TYPE_HINTS_KEY))
    {
        EMBED_CALL(gui_switches.type_hints, GuiSwitchesCfg,
                   .on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_PARAMETER_HINTS_KEY))
    {
        EMBED_CALL(gui_switches.parameter_hints, GuiSwitchesCfg,
                   .on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value));
    }
    else if (cli_save_commands_setting(args->key, args->value))
    {
        // a setting of the saves, which the CLI keeps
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
        EMBED_CALL(window_own_layout_taken, GuiWindowCtx, .on = 0);
    }
}

// the settings orior's folder saved, the CLI's `entries`, taken over the window's defaults one at a time
void window_settings_read(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    EMBED_CALL(gui_scroll_set.smooth, GuiScrollCfg, .on = 1);
    EMBED_CALL(gui_chrome_set.autohide_wanted, GuiChromeCfg, .on = 1);
    EMBED_CALL(gui_chrome_set.strip_edge, GuiChromeCfg, .on = 0);
    cli_view_layout_begin();
    cli_view_switches_begin();
    EMBED_CALL(window_own_layout_taken, GuiWindowCtx, .on = 0);
    cli_theme_commands_begin();
    EMBED_CALL(gui_switches.type_hints, GuiSwitchesCfg, .on = 0);
    EMBED_CALL(gui_switches.parameter_hints, GuiSwitchesCfg, .on = 0);
    EMBED_CALL(gui_editor_set.whitespace, GuiEditorSetCfg, .on = 0);
    cli_save_commands_begin();
    view_sticky_set(&(ViewAtCfg){.on = 1});
    view_fill_set(&(ViewAtCfg){.columns = 0ULL});
    EMBED_CALL(gui_switches.focus_follows, GuiSwitchesCfg, .on = 0);
    EMBED_CALL(gui_preferences.settings_read, WindowPreferencesViewCfg, .entries = args->entries);
    EMBED_CALL(window_themes_read, GuiWindowCtx, .window_read = window, .entries = args->entries);
    EMBED_CALL(window_hints_want, GuiWindowCtx, .window_read = window);
    EMBED_CALL(window_own_settings_layout, GuiWindowCtx, .on = 1);
}
