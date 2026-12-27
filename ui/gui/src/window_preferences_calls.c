// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_preferences_calls.c: the calls between the main window and the window of Preferences
// (window_preferences_calls.h)
#include "window_preferences_calls.h"
#include "gui_frames.h"
#include "gui_palette.h"
#include "gui_preferences.h"
#include "plugin_rights.h"
#include "window_commands.h"
#include "window_frame.h"
#include "window_own.h"
#include "window_setting_values.h"
#include "window_themes.h"

static void window_program_applied(const WindowPreferencesViewCfg *args)
{
    EMBED_CALL(window_setting_apply, GuiWindowCtx, .window_read = window_own_read(), .key = args->key,
               .value = args->value);
}

static int window_program_run(const WindowPreferencesViewCfg *args)
{
    return EMBED_CALL(window_command_run, GuiWindowCtx, .window_read = window_own_read(), .name = args->name,
                      .words = args->words, .count = args->count);
}

static void window_program_layout(const WindowPreferencesViewCfg *args)
{
    EMBED_CALL(window_own_settings_layout, GuiWindowCtx, .on = args->on);
}

// the color of `change` put into the chosen theme, where a theme is the chosen one
static int window_program_colored(const WindowPreferencesViewCfg *args)
{
    if (cli_theme_commands_displayed() == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(window_theme_colored, GuiWindowCtx, .window_read = window_own_read(), .change = args->change);
    return 1;
}

// the token `name` of the plugin `key` made `color` in the palette of the window, where the displayed file is of that
// plugin
static void window_program_tokened(const WindowPreferencesViewCfg *args)
{
    if (!EMBED_CALL(gui_palette.token_set, GuiPaletteCfg, .id = args->key, .name = args->name, .color = args->color))
    {
        return;
    }
    EMBED_CALL(window_own_settings_layout, GuiWindowCtx, .on = 1);
}

// the palettes of the language plugins, which Preferences lists and changes
static const PreferencePalettesNs s_window_palettes = {
    .each = plugins_palettes_each,
    .colors = plugins_palette_each,
    .set = plugins_palette_set,
};

static const WindowPreferencesProgram s_window_program = {
    .applied = window_program_applied,
    .run = window_program_run,
    .layout = window_program_layout,
    .colored = window_program_colored,
    .tokened = window_program_tokened,
    .command = "preferences",
    .rights = &gui_plugin_rights,
    .palettes = &s_window_palettes,
    .root = command_line_root,
};

int window_preferences_begin(void)
{
    return EMBED_CALL(gui_preferences_record.begin, GuiPreferencesCfg, .palette_own = gui_palette.own(),
                      .program = &s_window_program);
}

static void window_preferences_resize_called(const GuiWindowWidthCfg *args)
{
    EMBED_CALL(gui_preferences.resize, WindowPreferencesViewCfg, .width = args->width, .height = args->height,
               .system_scale = args->system_scale);
}

void gui_window_preferences_resize(const GuiWindowWidthCfg *args)
{
    window_own_frames_taken();
    window_preferences_resize_called(args);
    gui_frames.given();
}

void gui_window_preferences_hits(const GuiWindowHitsCfg *args)
{
    window_own_frames_taken();
    window_preferences_hits_called(args);
    gui_frames.given();
}

unsigned int gui_window_preferences_hit(const GuiWindowInputCfg *args)
{
    window_own_frames_taken();
    const unsigned int answer = window_preferences_hit_called(args);
    gui_frames.given();
    return answer;
}

static void window_preferences_draw_called(const GuiWindowCfg *args)
{
    (void)args;
    EMBED_CALL(gui_preferences.draw, WindowPreferencesViewCfg);
}

void gui_window_preferences_draw(const GuiWindowCfg *args)
{
    window_own_frames_taken();
    window_preferences_draw_called(args);
    gui_frames.given();
}

static void window_preferences_close_called(const GuiWindowCfg *args)
{
    if (gui_preferences_record.state()->preferences.displayed)
    {
        EMBED_CALL(window_preferences_toggle, GuiWindowCtx, .window_read = args->window);
    }
}

void gui_window_preferences_close(const GuiWindowCfg *args)
{
    window_own_frames_taken();
    window_preferences_close_called(args);
    gui_frames.given();
}

static void window_preferences_given_called(const GuiWindowCfg *args)
{
    (void)args;
    EMBED_CALL(gui_preferences.given, WindowPreferencesViewCfg);
}

void gui_window_preferences_given(const GuiWindowCfg *args)
{
    window_own_frames_taken();
    window_preferences_given_called(args);
    gui_frames.given();
}

static void window_preferences_input_called(const GuiWindowInputTypeCfg *args)
{
    // the main window draws its border again as the focus goes to Preferences
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg, .on = (args->input->type == INPUT_FOCUS));
    EMBED_CALL(gui_preferences.input, WindowPreferencesViewCfg, .input = args->input);
}

void gui_window_preferences_input(const GuiWindowInputTypeCfg *args)
{
    window_own_frames_taken();
    window_preferences_input_called(args);
    gui_frames.given();
}
