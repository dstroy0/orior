// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_preferences.c: Preferences of the program (gui_preferences.h)
#include "gui_preferences.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "gui_chrome.h"
#include "memoria_operor/memoria_operor.h"

static WindowPreferencesView s_preferences;

const WindowPreferencesView *gui_preferences_state(void)
{
    return &s_preferences;
}

Pointer *gui_preferences_pointer(void)
{
    return &s_preferences.pointer;
}

void gui_preferences_clear(void)
{
    memor.set(&(MemoriaCfg){.dst = &s_preferences, .val = 0, .bytes = EMBED_SIZEOF(s_preferences)});
}

int gui_preferences_begin(const GuiPreferencesCfg *args)
{
    s_preferences.palette_own = args->palette_own;
    EMBED_CALL(gui_chrome_record.preferences_view, GuiChromeCfg, .view = &s_preferences);
    s_preferences.program = args->program;
    s_preferences.context = args->context;
    return EMBED_CALL(window_preferences_view.begin, WindowPreferencesViewCfg, .view = &s_preferences);
}

void gui_preferences_owed(void)
{
    s_preferences.pending = 1;
}

void gui_preferences_closed(void)
{
    s_preferences.preferences.displayed = 0;
}

void gui_preferences_blurred(void)
{
    s_preferences.preferences.focused = 0;
    s_preferences.pending = 1;
}

void gui_preferences_row_value(const GuiPreferencesCfg *args)
{
    WindowPreferenceValues *const values = &s_preferences.values;
    for (unsigned int at = 0u; at < values->rows; at += 1u)
    {
        WindowPreferenceRow *const row = &values->row[at];
        if (cellul.eq(&(CatenaFinitaCfg){.src = row->key, .other = args->key, .cap = EMBED_SIZEOF(row->key)}))
        {
            VerbaLinea value = {row->value, EMBED_SIZEOF(row->value), 0ULL};
            mmgr_line_put(&value, args->value);
            (void)mmgr_line_finish(&value);
        }
    }
    s_preferences.pending = 1;
}

int gui_preferences_setting_apply(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesViewCfg own = *args;
    own.view = &s_preferences;
    own.view_read = &s_preferences;
    return window_preferences_view.setting_apply(&own);
}

void gui_preferences_settings_read(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesViewCfg own = *args;
    own.view = &s_preferences;
    own.view_read = &s_preferences;
    window_preferences_view.settings_read(&own);
}

void gui_preferences_rows_read(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesViewCfg own = *args;
    own.view = &s_preferences;
    own.view_read = &s_preferences;
    window_preferences_view.rows_read(&own);
}

void gui_preferences_rights_read(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesViewCfg own = *args;
    own.view = &s_preferences;
    own.view_read = &s_preferences;
    window_preferences_view.rights_read(&own);
}

void gui_preferences_zoom_stepped(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesViewCfg own = *args;
    own.view = &s_preferences;
    own.view_read = &s_preferences;
    window_preferences_view.zoom_stepped(&own);
}

void gui_preferences_palette_choose(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesViewCfg own = *args;
    own.view = &s_preferences;
    own.view_read = &s_preferences;
    window_preferences_view.palette_choose(&own);
}

void gui_preferences_toggle(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesViewCfg own = *args;
    own.view = &s_preferences;
    own.view_read = &s_preferences;
    window_preferences_view.toggle(&own);
}

void gui_preferences_want(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesViewCfg own = *args;
    own.view = &s_preferences;
    own.view_read = &s_preferences;
    window_preferences_view.want(&own);
}

void gui_preferences_layout(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesViewCfg own = *args;
    own.view = &s_preferences;
    own.view_read = &s_preferences;
    window_preferences_view.layout(&own);
}

void gui_preferences_input(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesViewCfg own = *args;
    own.view = &s_preferences;
    own.view_read = &s_preferences;
    window_preferences_view.input(&own);
}

void gui_preferences_resize(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesViewCfg own = *args;
    own.view = &s_preferences;
    own.view_read = &s_preferences;
    window_preferences_view.resize(&own);
}

void gui_preferences_draw(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesViewCfg own = *args;
    own.view = &s_preferences;
    own.view_read = &s_preferences;
    window_preferences_view.draw(&own);
}

void gui_preferences_given(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesViewCfg own = *args;
    own.view = &s_preferences;
    own.view_read = &s_preferences;
    window_preferences_view.given(&own);
}

void gui_preferences_shown(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesViewCfg own = *args;
    own.view = &s_preferences;
    own.view_read = &s_preferences;
    window_preferences_view.shown(&own);
}

void gui_preferences_tick(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesViewCfg own = *args;
    own.view = &s_preferences;
    own.view_read = &s_preferences;
    window_preferences_view.tick(&own);
}

void gui_preferences_hits(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesViewCfg own = *args;
    own.view = &s_preferences;
    own.view_read = &s_preferences;
    window_preferences_view.hits(&own);
}

void gui_preferences_end(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesViewCfg own = *args;
    own.view = &s_preferences;
    own.view_read = &s_preferences;
    window_preferences_view.end(&own);
}
