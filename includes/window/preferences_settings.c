// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preferences_settings.c: the settings of orior's folder that each program with Preferences takes. They are the zoom,
// the language of the messages, the opacities, less motion, the still lattice, the colors and the keys of the commands
#include "../program/command_line/saved_setting.h"
#include "preferences_view_internal.h"

void window_preferences_view_setting_save(const WindowPreferencesViewCfg *args)
{
    EMBED_CALL(saved_setting.save, SavedSettingCfg, .key = args->key, .value = args->value);
}

void window_preferences_view_percent_read(const WindowPreferencesViewCfg *args)
{
    if (args->value == EMBED_NULL)
    {
        return;
    }
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = 8ULL});
    unsigned long long end = 0ULL;
    const unsigned long long number =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = args->value, .at = 0ULL, .size = size, .end = &end);
    if ((size != 0ULL) && (size <= 3ULL) && (end == size))
    {
        // no more than three digits, far inside what an unsigned int represents
        *args->percent_out = (unsigned int)number;
    }
}

int window_preferences_view_scale(const WindowPreferencesViewCfg *args)
{
    // a percent of a percent is far inside what an int represents
    return (args->system_scale * (int)EMBED_CALL(window_preferences_step.preference_zoom_percent,
                                                 WindowPreferencesStepCfg, .step = args->view_read->values.zoom_step)) /
           SCALE_ONE;
}

void window_preferences_view_token_each(const PluginColorCfg *args)
{
    // Explicit cast reads the context as the palette that the call gave
    PaletteOwn *const own = (PaletteOwn *)args->context;
    Color color = 0u;
    if (EMBED_CALL(palette_text.value_read, PaletteTextCfg, .text_read = args->value,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = WINDOW_PREFERENCES_TEXT}),
                   .current = own->colors.editor_text, .color_pointer = &color))
    {
        EMBED_CALL(palette_own_name.token_add, PaletteOwnNameCfg, .own = own, .name = args->name, .color = color);
    }
}

// The color of the palette whose name follows `color.` in `key` set to the text `value`. A text that reads as no color,
// or as the color that is there, changes nothing
static void preferences_color_apply(const WindowPreferencesViewCfg *args)
{
    PaletteOwn *const own = args->view->palette_own;
    const unsigned int colors = EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = &own->colors);
    for (unsigned int at = 0u; at < colors; at += 1u)
    {
        char name[WINDOW_PREFERENCES_TEXT];
        EMBED_CALL(window_palette_at.name_name, PaletteAtCfg, .palette = &own->colors, .at = at, .name = name,
                   .size = EMBED_SIZEOF(name));
        if (!cellul.eq(&(CatenaFinitaCfg){.src = name,
                                          .other = args->key + EMBED_SIZEOF(WINDOW_PREFERENCES_COLOR_KEY) - 1u,
                                          .cap = EMBED_SIZEOF(name)}))
        {
            continue;
        }
        const Color current = EMBED_CALL(window_palette_at.name_color, PaletteAtCfg, .palette = &own->colors, .at = at);
        Color color = 0u;
        if (EMBED_CALL(palette_text.value_read, PaletteTextCfg, .text_read = args->value,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = WINDOW_PREFERENCES_TEXT}),
                       .current = current, .color_pointer = &color) &&
            (color != current))
        {
            EMBED_CALL(window_palette_own.name_set, PaletteOwnCfg, .own = own, .at = at, .color = color);
        }
        return;
    }
}

int window_preferences_view_setting_apply(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesView *const view = args->view;
    WindowPreferenceValues *const values = &view->values;
    if (EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = args->key, .key = WINDOW_PREFERENCES_ZOOM_KEY))
    {
        unsigned int zoom_percent = 0u;
        EMBED_CALL(window_preferences_view_percent_read, WindowPreferencesViewCfg, .value = args->value,
                   .percent_out = &zoom_percent);
        (void)EMBED_CALL(window_preferences.preference_zoom_step, WindowPreferencesCfg, .percent = zoom_percent,
                         .step_pointer = &values->zoom_step);
        return 1;
    }
    if (EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = args->key, .key = WINDOW_PREFERENCES_LANGUAGE_KEY))
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        if (!messages_locale(&(MessageCfg){.tag = args->value, .err_msg = &err_msg}) &&
            (mmgr_line_finish(&err_msg) != 0ULL))
        {
            notice_post(&(NoticesCfg){.text = why, .failed = 1});
        }
        return 1;
    }
    if (EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = args->key, .key = WINDOW_PREFERENCES_BAR_KEY))
    {
        EMBED_CALL(window_preferences_view_percent_read, WindowPreferencesViewCfg, .value = args->value,
                   .percent_out = &values->bar_percent);
        return 1;
    }
    if (EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = args->key, .key = WINDOW_PREFERENCES_EDITOR_KEY))
    {
        EMBED_CALL(window_preferences_view_percent_read, WindowPreferencesViewCfg, .value = args->value,
                   .percent_out = &values->editor_percent);
        return 1;
    }
    if (EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = args->key, .key = WINDOW_PREFERENCES_REDUCE_KEY))
    {
        view->chrome->motion_saved =
            EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = args->value, .key = "true");
        return 1;
    }
    if (EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = args->key, .key = WINDOW_PREFERENCES_LATTICE_KEY))
    {
        // the lattice's clock stays still while the setting is on, and the dots stay where the setting found them
        view->chrome->lattice_frozen =
            EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = args->value, .key = "true");
        return 1;
    }
    if (cellul.starts(&(CatenaFinitaCfg){.src = args->key, .other = WINDOW_PREFERENCES_COLOR_KEY, .cap = 64ULL}))
    {
        preferences_color_apply(args);
        return 1;
    }
    if (cellul.starts(&(CatenaFinitaCfg){.src = args->key, .other = WINDOW_PREFERENCES_KEYS_KEY, .cap = 64ULL}))
    {
        commands_keys_own(
            &(MenusCfg){.command = args->key + EMBED_SIZEOF(WINDOW_PREFERENCES_KEYS_KEY) - 1u, .keys = args->value});
        return 1;
    }
    return 0;
}

void window_preferences_view_settings_read(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesView *const view = args->view;
    view->values.zoom_step = WINDOW_PREFERENCE_ZOOM_DEFAULT_STEP;
    view->values.bar_percent = WINDOW_PREFERENCES_BAR_PERCENT;
    view->values.editor_percent = WINDOW_PREFERENCES_EDITOR_PERCENT;
    view->chrome->motion_saved = 0;
    view->chrome->lattice_frozen = 0;
    // the messages take the locale of the system until a saved language takes its place
    EMBED_CALL(window_preferences_view_setting_apply, WindowPreferencesViewCfg, .view = view,
               .key = WINDOW_PREFERENCES_LANGUAGE_KEY, .value = "system");
    for (unsigned int each = 0u; (args->entries != EMBED_NULL) && (each < args->entries->count); each += 1u)
    {
        char key[NAME_MAX_LEN];
        char value[WINDOW_PREFERENCES_TEXT];
        if ((state_entry_key(&(StateEntryCfg){
                 .entries = args->entries, .at = each, .out = key, .capacity = EMBED_SIZEOF(key)}) != EMBED_NULL) &&
            (state_entry_text(&(StateEntryCfg){
                 .entries = args->entries, .at = each, .out = value, .capacity = EMBED_SIZEOF(value)}) != EMBED_NULL))
        {
            EMBED_CALL(view->program->applied, WindowPreferencesViewCfg, .view = view, .key = key, .value = value);
        }
    }
    window_preferences_view_rows_read(args);
}
