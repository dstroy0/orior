// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preferences_rows.c: the rows of Preferences. The code reads them from the catalog of the program, its settings and
// its plugins
#include "preferences_view_internal.h"

static const char *const s_preferences_said[GUI_PREFERENCES_ANSWERS] = {
    "window-preferences.ask-at-first-use", "window-runs.allow", "window-runs.do-not-allow"};
_Static_assert(GUI_PREFERENCES_PLUGINS + 1u == GUI_PREFERENCES_SECTIONS,
               "gui_preferences_view_rights_read reads the rows of Plugins again as the last rows");

// a percent written into the text `value_out`, a row's value, as a row of Settings says it
void gui_preferences_view_percent_text(const GuiPreferencesViewCfg *args)
{
    VerbaLinea line = {args->value_out, sizeof(((GuiPreferenceRow *)0)->value), 0ULL};
    mmgr_line_decimal(&line, args->percent, 1u);
    mmgr_line_ch(&line, '%');
    (void)mmgr_line_finish(&line);
}

// The section of Preferences that shows the rows under the catalog's chain `name`. The fonts node's rows go in Fonts,
// and the patterns and search nodes' in Files. The sync node's go in Settings Sync, and every other row in Settings
EMBED_INLINE unsigned int preferences_section(const GuiPreferencesViewCfg *args)
{
    if (EMBED_CALL(preferences_is, GuiPreferencesViewCfg, .name = args->name, .key = "fonts"))
    {
        return GUI_PREFERENCES_FONTS;
    }
    if (EMBED_CALL(preferences_is, GuiPreferencesViewCfg, .name = args->name, .key = "patterns") ||
        EMBED_CALL(preferences_is, GuiPreferencesViewCfg, .name = args->name, .key = "search"))
    {
        return GUI_PREFERENCES_FILES;
    }
    if (EMBED_CALL(preferences_is, GuiPreferencesViewCfg, .name = args->name, .key = "sync"))
    {
        return GUI_PREFERENCES_SYNC;
    }
    return GUI_PREFERENCES_SETTINGS;
}

// The section of Preferences for the button of the catalog's command `name`, at the top of the Preferences menu. A
// theme's commands go in Theme, and the settings files' in Modified. GUI_PREFERENCES_SECTIONS where it has no button
EMBED_INLINE unsigned int preferences_button_section(const GuiPreferencesViewCfg *args)
{
    if (cellul.starts(&(CatenaFinitaCfg){.src = args->name, .other = "theme-", .cap = LABEL_MAX_LEN}))
    {
        return GUI_PREFERENCES_THEME;
    }
    if (EMBED_CALL(preferences_is, GuiPreferencesViewCfg, .name = args->name, .key = "open-user-settings-json") ||
        EMBED_CALL(preferences_is, GuiPreferencesViewCfg, .name = args->name, .key = "open-workspace-settings-json"))
    {
        return GUI_PREFERENCES_MODIFIED;
    }
    return GUI_PREFERENCES_SECTIONS;
}

// A row added at the end of the rows: its section, type, label, key and value, and its note. The note holds the word a
// button's command runs with, or where a line's value comes from. 1, or 0 where the rows are full
EMBED_INLINE int preferences_line_add(const GuiPreferencesViewCfg *args)
{
    GuiPreferenceValues *const values = &args->view->values;
    if (values->rows >= GUI_PREFERENCE_ROWS_MAX)
    {
        return 0;
    }
    GuiPreferenceRow *const row = &values->row[values->rows];
    memor.set(&(MemoriaCfg){.dst = row, .val = 0, .bytes = sizeof(*row)});
    row->section = args->section;
    row->type = args->at;
    VerbaLinea label = {row->label, sizeof(row->label), 0ULL};
    mmgr_line_put(&label, args->name);
    (void)mmgr_line_finish(&label);
    VerbaLinea key = {row->key, sizeof(row->key), 0ULL};
    mmgr_line_put(&key, args->key);
    (void)mmgr_line_finish(&key);
    VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
    mmgr_line_put(&value, (args->value != NULL) ? args->value : "");
    (void)mmgr_line_finish(&value);
    VerbaLinea note = {row->note, sizeof(row->note), 0ULL};
    mmgr_line_put(&note, (args->value_out != NULL) ? args->value_out : "");
    (void)mmgr_line_finish(&note);
    values->rows += 1u;
    return 1;
}

// The rows of Keys under the catalog's list `at`, the menu's title `name` before each label. Each command that keys
// run has a row. Its key is `keys.` and the command, and its value is the keys that run it now. A node's rows follow it
EMBED_INLINE void preferences_keys_under(const GuiPreferencesViewCfg *args)
{
    CommandLineItem items[GUI_PREFERENCES_ITEMS];
    const unsigned int count =
        command_line_menu_rows(&(MenusCfg){.list = args->at, .items = items, .capacity = GUI_PREFERENCES_ITEMS});
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const CommandLineItem *const item = &items[at];
        if ((item->command == NULL) || item->hidden || item->line || item->setting)
        {
            continue;
        }
        if (item->list != 0u)
        {
            // a node's commands take their names through the node, as File: New File…
            EMBED_CALL(preferences_keys_under, GuiPreferencesViewCfg, .view = args->view, .at = item->list,
                       .name = args->name, .key = (item->label != NULL) ? item->label : item->command);
            continue;
        }
        char label[GUI_PREFERENCES_TEXT];
        VerbaLinea label_line = {label, sizeof(label), 0ULL};
        mmgr_line_put(&label_line, args->name);
        mmgr_line_put(&label_line, ": ");
        if (args->key != NULL)
        {
            mmgr_line_put(&label_line, args->key);
            mmgr_line_put(&label_line, " ");
        }
        mmgr_line_put(&label_line, (item->label != NULL) ? item->label : item->command);
        (void)mmgr_line_finish(&label_line);
        char key[GUI_PREFERENCES_TEXT];
        VerbaLinea key_line = {key, sizeof(key), 0ULL};
        mmgr_line_put(&key_line, GUI_PREFERENCES_KEYS_KEY);
        mmgr_line_put(&key_line, item->command);
        (void)mmgr_line_finish(&key_line);
        (void)EMBED_CALL(preferences_line_add, GuiPreferencesViewCfg, .view = args->view,
                         .section = GUI_PREFERENCES_SHORTCUTS, .at = GUI_PREFERENCE_TYPE_KEY, .name = label, .key = key,
                         .value = (item->keys != NULL) ? item->keys : "");
    }
}

// The rows of Keys: every menu's commands, each menu's in turn
EMBED_INLINE void preferences_keys_add(const GuiPreferencesViewCfg *args)
{
    for (unsigned int menu = 0u; menu < command_line_menus(); menu += 1u)
    {
        EMBED_CALL(preferences_keys_under, GuiPreferencesViewCfg, .view = args->view,
                   .at = command_line_menu_list(&(MenusCfg){.menu = menu}),
                   .name = menu_title_text(&(MenusCfg){.menu = menu}));
    }
}

// The rows of Notices: a button for each type of notice the reader put away, which shows the type again. A line says
// so where no type is away
EMBED_INLINE void preferences_notices_add(const GuiPreferencesViewCfg *args)
{
    char *const away = notices_away_alloc();
    const unsigned long long size =
        (away != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = away, .cap = POOL_BYTES}) : 0ULL;
    int added = 0;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const unsigned long long end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = away,
                                                  .at = at, .size = size, .set = "\n");
        if (end > at)
        {
            char type[GUI_PREFERENCES_TEXT];
            VerbaLinea type_line = {type, sizeof(type), 0ULL};
            mmgr_line_put_n(&type_line, away + at, end - at);
            (void)mmgr_line_finish(&type_line);
            added = EMBED_CALL(preferences_line_add, GuiPreferencesViewCfg, .view = args->view,
                               .section = GUI_PREFERENCES_NOTIFICATIONS, .at = GUI_PREFERENCE_TYPE_ACTION, .name = type,
                               .key = "notice-show-again",
                               .value = command_line_message("window-preferences.show-again"), .value_out = type) ||
                    added;
        }
        at = end + 1ULL;
    }
    notices_away_end(&(NoticesCfg){.away = away});
    if (!added)
    {
        (void)EMBED_CALL(preferences_line_add, GuiPreferencesViewCfg, .view = args->view,
                         .section = GUI_PREFERENCES_NOTIFICATIONS, .at = GUI_PREFERENCE_TYPE_LINE,
                         .name = command_line_message("window-preferences.no-notice-put-away"), .key = "", .value = "");
    }
}

// each plugin that declares a right listed in Plugins by its id, without one the list holds already
static void preferences_plugin_rights_each(const PluginIdCfg *args)
{
    GuiPreferences *const preferences = (GuiPreferences *)args->context;
    for (unsigned int at = 0u; at < preferences->plugins; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){
                .src = preferences->plugin_name[at], .other = args->id, .cap = GUI_PREFERENCES_TEXT}))
        {
            return;
        }
    }
    EMBED_CALL(gui_preferences_size.plugin_add, GuiPreferencesSizeCfg, .preferences = preferences, .text = args->id);
}

// The rows of Plugins: the plugins' list read again, then a choice for each right that each plugin declares. A row's
// key is GUI_PREFERENCES_RIGHTS_KEY, the plugin's id, a `.` and the right's name. Its value says the reader's answer,
// and its note holds the answers that it steps through. A key past its bound has no row
EMBED_INLINE void preferences_rights_add(const GuiPreferencesViewCfg *args)
{
    GuiPreferencesView *const view = args->view;
    GuiPreferences *const preferences = &view->preferences;
    const GuiPreferenceValues *const values = &view->values;
    char choices[GUI_PREFERENCES_TEXT * 2u];
    VerbaLinea chosen = {choices, sizeof(choices), 0ULL};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        mmgr_line_put(&chosen, command_line_message(s_preferences_said[at]));
        mmgr_line_ch(&chosen, '|');
    }
    (void)mmgr_line_finish(&chosen);
    EMBED_CALL(gui_preferences_size.plugins_clear, GuiPreferencesSizeCfg, .preferences = preferences);
    EMBED_CALL(cli_scripts_rights_each.plugins_each, PluginsEachIdCfg, .each = preferences_plugin_rights_each,
               .context = preferences);
    const unsigned int first = preferences->section_first[GUI_PREFERENCES_PLUGINS];
    for (unsigned int plugin = 0u; plugin < preferences->plugins; plugin += 1u)
    {
        const char *const id = preferences->plugin_name[plugin];
        preferences->plugin_first[plugin] = values->rows - first;
        const unsigned int declared =
            EMBED_CALL(cli_scripts_rights.declared, CliScriptsRightsCfg, .id = id, .right = 0u);
        for (unsigned int right = 0u; right < CLI_SCRIPTS_RIGHTS; right += 1u)
        {
            const char *const name =
                EMBED_CALL(cli_scripts_rights.right_name, CliScriptsRightsCfg, .id = id, .right = right);
            char key[GUI_PREFERENCES_TEXT];
            VerbaLinea keyed = {key, sizeof(key), 0ULL};
            mmgr_line_put(&keyed, GUI_PREFERENCES_RIGHTS_KEY);
            mmgr_line_put(&keyed, id);
            mmgr_line_ch(&keyed, '.');
            mmgr_line_put(&keyed, name);
            if (((declared & (1u << right)) == 0u) || (mmgr_line_finish(&keyed) == 0ULL))
            {
                continue;
            }
            const unsigned int answer =
                EMBED_CALL(cli_scripts_rights.answer, CliScriptsRightsCfg, .id = id, .right = right);
            unsigned int said = 0u;
            while ((said + 1u < 3u) && (preferences_answers[said] != answer))
            {
                said += 1u;
            }
            (void)EMBED_CALL(preferences_line_add, GuiPreferencesViewCfg, .view = view,
                             .section = GUI_PREFERENCES_PLUGINS, .at = GUI_PREFERENCE_TYPE_CHOICE, .name = name,
                             .key = key, .value = command_line_message(s_preferences_said[said]), .value_out = choices);
        }
        preferences->plugin_rows[plugin] = values->rows - first - preferences->plugin_first[plugin];
    }
}

// The rows of Plugins read again in place, as an answer changes outside Preferences. Plugins is the last section. Its
// rows are thus the last rows
void gui_preferences_view_rights_read(const GuiPreferencesViewCfg *args)
{
    GuiPreferencesView *const view = args->view;
    GuiPreferences *const preferences = &view->preferences;
    GuiPreferenceValues *const values = &view->values;
    values->rows = preferences->section_first[GUI_PREFERENCES_PLUGINS];
    EMBED_CALL(preferences_rights_add, GuiPreferencesViewCfg, .view = view);
    preferences->section_rows[GUI_PREFERENCES_PLUGINS] =
        values->rows - preferences->section_first[GUI_PREFERENCES_PLUGINS];
    for (unsigned int row = preferences->section_first[GUI_PREFERENCES_PLUGINS]; row < values->rows; row += 1u)
    {
        preferences->type[row] = values->row[row].type;
    }
    EMBED_CALL(gui_preferences_size.shown, GuiPreferencesSizeCfg, .preferences = preferences);
    preferences->marked = (preferences->marked < preferences->rows) ? preferences->marked : 0u;
    view->pending = 1;
}

// The lines of Modified: each setting a settings file sets, and its value in force. Then the file and the part of it
// the value comes from. The window reads the reader's own settings files and the tree's. A line says so where none
// sets one
EMBED_INLINE void preferences_force_add(const GuiPreferencesViewCfg *args)
{
    typedef struct
    {
        MachineChain reader;
        MachineChain tree;
        Layers layers;
    } PreferencesForceRead;
    PreferencesForceRead *const read = g_platform_guard->temporary_buf_alloc(sizeof(*read), g_settings_owner);
    if (read == NULL)
    {
        return;
    }
    const char *const root = (command_line_root() != NULL) ? command_line_root() : "";
    EMBED_CALL(settings_path_table.reader, SettingsPathCfg, .chain = &read->reader);
    EMBED_CALL(settings_path_table.tree, SettingsPathCfg, .root = root, .chain = &read->tree);
    EMBED_CALL(settings_root.layers, SettingsRootCfg, .reader = &read->reader, .tree = &read->tree, .root = root,
               .layers = &read->layers);
    const Layers *const layers = &read->layers;
    int added = 0;
    for (unsigned int at = 0u; (layers->text != NULL) && (at < layers->froms); at += 1u)
    {
        const LayerSource *const source = &layers->from[at];
        // the first part of a key's parts is the part in force; the parts under it repeat its key
        if ((at != 0u) && cellul.eq(&(CatenaFinitaCfg){.src = layers->text + layers->from[at - 1u].key,
                                                       .other = layers->text + source->key,
                                                       .cap = POOL_BYTES}))
        {
            continue;
        }
        char from[GUI_PREFERENCES_TEXT * 2u];
        VerbaLinea from_line = {from, sizeof(from), 0ULL};
        mmgr_line_put(&from_line, layers->text + source->file);
        if (source->has_part)
        {
            mmgr_line_put(&from_line, " for ");
            mmgr_line_put(&from_line, layers->text + source->part);
        }
        (void)mmgr_line_finish(&from_line);
        added = EMBED_CALL(preferences_line_add, GuiPreferencesViewCfg, .view = args->view,
                           .section = GUI_PREFERENCES_MODIFIED, .at = GUI_PREFERENCE_TYPE_LINE,
                           .name = layers->text + source->key, .key = layers->text + source->key,
                           .value = layers->text + source->text, .value_out = from) ||
                added;
    }
    if (!added)
    {
        (void)EMBED_CALL(preferences_line_add, GuiPreferencesViewCfg, .view = args->view,
                         .section = GUI_PREFERENCES_MODIFIED, .at = GUI_PREFERENCE_TYPE_LINE,
                         .name = command_line_message("window-preferences.no-settings-file-sets"), .key = "",
                         .value = "");
    }
    if (read->layers.text != NULL)
    {
        platform_text_ended(&read->layers.grown);
    }
    const MachineChain *const chains[2] = {&read->reader, &read->tree};
    for (unsigned int chain = 0u; chain < 2u; chain += 1u)
    {
        if (chains[chain]->json.node != NULL)
        {
            g_platform_guard->buf_release(chains[chain]->json.node,
                                          mmgr_owner_of_buf(platform_pool_series(), chains[chain]->json.node));
        }
    }
    g_platform_guard->buf_release(read, g_settings_owner);
}

// One row of the section `section` for the catalog's setting `item`, where the chain `name` puts the item in that
// section. Its key is the chain and the item's command, and its value comes from `entries`. The item's arguments give
// its type: the zoom's own key the zoom, `<percent>` a percent, `[on|off]` a switch, `<count>` a count, and any other
// text. A count with a range from the program is a range. The zoom and the two opacities the window draws with read
// their values from what the window is at. An opacity with no value is 100%, and a switch with no value is as the
// program starts it
EMBED_INLINE void preferences_row_add(const GuiPreferencesViewCfg *args)
{
    GuiPreferencesView *const view = args->view;
    GuiPreferenceValues *const values = &view->values;
    if ((values->rows >= GUI_PREFERENCE_ROWS_MAX) ||
        (EMBED_CALL(preferences_section, GuiPreferencesViewCfg, .name = args->name) != args->section))
    {
        return;
    }
    GuiPreferenceRow *const row = &values->row[values->rows];
    memor.set(&(MemoriaCfg){.dst = row, .val = 0, .bytes = sizeof(*row)});
    row->section = args->section;
    VerbaLinea key = {row->key, sizeof(row->key), 0ULL};
    if (args->name[0] != '\0')
    {
        mmgr_line_put(&key, args->name);
        mmgr_line_ch(&key, '.');
    }
    mmgr_line_put(&key, args->item->command);
    VerbaLinea label = {row->label, sizeof(row->label), 0ULL};
    mmgr_line_put(&label, (args->item->label != NULL) ? args->item->label : args->item->command);
    if ((mmgr_line_finish(&key) == 0ULL) || (mmgr_line_finish(&label) == 0ULL))
    {
        return;
    }
    const char *const takes = (args->item->args != NULL) ? args->item->args : "";
    char saved_text[GUI_PREFERENCES_TEXT];
    const char *const saved = state_entry_value(
        &(StateEntryCfg){.entries = args->entries, .key = row->key, .out = saved_text, .capacity = sizeof(saved_text)});
    if (EMBED_CALL(preferences_is, GuiPreferencesViewCfg, .name = row->key, .key = GUI_PREFERENCES_ZOOM_KEY))
    {
        row->type = GUI_PREFERENCE_TYPE_ZOOM;
        EMBED_CALL(gui_preferences_view_percent_text, GuiPreferencesViewCfg, .value_out = row->value,
                   .percent = EMBED_CALL(gui_preferences_step.preference_zoom_percent, GuiPreferencesStepCfg,
                                         .step = values->zoom_step));
    }
    else if (EMBED_CALL(preferences_is, GuiPreferencesViewCfg, .name = takes, .key = "<percent>"))
    {
        row->type = GUI_PREFERENCE_TYPE_PERCENT;
        const int bar =
            EMBED_CALL(preferences_is, GuiPreferencesViewCfg, .name = row->key, .key = GUI_PREFERENCES_BAR_KEY);
        const int editor =
            EMBED_CALL(preferences_is, GuiPreferencesViewCfg, .name = row->key, .key = GUI_PREFERENCES_EDITOR_KEY);
        // an opacity that nothing sets is whole
        unsigned int percent = GUI_PREFERENCE_OPACITY_MAX;
        EMBED_CALL(gui_preferences_view_percent_read, GuiPreferencesViewCfg, .value = saved, .percent_out = &percent);
        if (bar || editor)
        {
            percent = bar ? values->bar_percent : values->editor_percent;
        }
        EMBED_CALL(gui_preferences_view_percent_text, GuiPreferencesViewCfg, .value_out = row->value,
                   .percent = percent);
    }
    else if (EMBED_CALL(preferences_is, GuiPreferencesViewCfg, .name = takes, .key = "[on|off]"))
    {
        // a switch the CLI saves as true or false; one that nothing sets is as the program starts it, off for most
        row->type = GUI_PREFERENCE_TYPE_SWITCH;
        const int first = (view->program->switched != NULL) &&
                          EMBED_CALL(view->program->switched, GuiPreferencesViewCfg, .view = view, .key = row->key);
        const int on =
            (saved != NULL) ? EMBED_CALL(preferences_is, GuiPreferencesViewCfg, .name = saved, .key = "true") : first;
        VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
        mmgr_line_put(&value, on ? "on" : "off");
        (void)mmgr_line_finish(&value);
    }
    else
    {
        const int counts = EMBED_CALL(preferences_is, GuiPreferencesViewCfg, .name = takes, .key = "<count>");
        unsigned int number = 0u;
        const int ranges = counts && (view->program->ranged != NULL) &&
                           EMBED_CALL(view->program->ranged, GuiPreferencesViewCfg, .view = view, .key = row->key,
                                      .row_out = row, .percent_out = &number);
        row->type =
            ranges ? GUI_PREFERENCE_TYPE_RANGE : (counts ? GUI_PREFERENCE_TYPE_COUNT : GUI_PREFERENCE_TYPE_TEXT);
        VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
        if (ranges)
        {
            EMBED_CALL(gui_preferences_view_percent_read, GuiPreferencesViewCfg, .value = saved,
                       .percent_out = &number);
            number = (number < row->least) ? row->least : ((number > row->most) ? row->most : number);
            mmgr_line_decimal(&value, number, 1u);
        }
        else
        {
            mmgr_line_put(&value, (saved != NULL) ? saved : "");
        }
        (void)mmgr_line_finish(&value);
    }
    values->rows += 1u;
}

// The rows of the section `section` under the catalog's list `at`, the chain `name` before their keys. Each setting
// is a row, each command a button, and each node's rows come after it under its own chain. A setting of `each` key,
// as the keys of each command, has a section of its own and no row here. A command at the top of the menu is a button
// where its section is one. A command in a node is a button of the node's section
EMBED_INLINE void preferences_rows_under(const GuiPreferencesViewCfg *args)
{
    CommandLineItem items[GUI_PREFERENCES_ITEMS];
    const unsigned int count =
        command_line_menu_rows(&(MenusCfg){.list = args->at, .items = items, .capacity = GUI_PREFERENCES_ITEMS});
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const CommandLineItem *const item = &items[at];
        if ((item->command == NULL) || item->hidden || item->each)
        {
            continue;
        }
        const unsigned int button_section =
            (args->name[0] == '\0')
                ? EMBED_CALL(preferences_button_section, GuiPreferencesViewCfg, .name = item->command)
                : EMBED_CALL(preferences_section, GuiPreferencesViewCfg, .name = args->name);
        const char *const label = (item->label != NULL) ? item->label : item->command;
        if (item->setting)
        {
            EMBED_CALL(preferences_row_add, GuiPreferencesViewCfg, .view = args->view, .item = item, .name = args->name,
                       .entries = args->entries, .section = args->section);
        }
        else if ((item->list == 0u) && !item->line && (button_section == args->section))
        {
            (void)EMBED_CALL(preferences_line_add, GuiPreferencesViewCfg, .view = args->view, .section = args->section,
                             .at = GUI_PREFERENCE_TYPE_ACTION, .name = label, .key = item->command, .value = label);
        }
        else if ((item->list != 0u) && (args->name[0] == '\0'))
        {
            // a node of the menu, one level down: its chain is its own command
            EMBED_CALL(preferences_rows_under, GuiPreferencesViewCfg, .view = args->view, .at = item->list,
                       .name = item->command, .entries = args->entries, .section = args->section);
        }
    }
}

// Less motion, the window's own switch, added as a row of Settings
EMBED_INLINE void preferences_reduce_add(const GuiPreferencesViewCfg *args)
{
    GuiPreferencesView *const view = args->view;
    GuiPreferenceValues *const values = &view->values;
    if (values->rows < GUI_PREFERENCE_ROWS_MAX)
    {
        GuiPreferenceRow *const row = &values->row[values->rows];
        memor.set(&(MemoriaCfg){.dst = row, .val = 0, .bytes = sizeof(*row)});
        VerbaLinea label = {row->label, sizeof(row->label), 0ULL};
        mmgr_line_put(&label, command_line_message("window-preferences.reduce-motion"));
        (void)mmgr_line_finish(&label);
        VerbaLinea key = {row->key, sizeof(row->key), 0ULL};
        mmgr_line_put(&key, GUI_PREFERENCES_REDUCE_KEY);
        (void)mmgr_line_finish(&key);
        row->type = GUI_PREFERENCE_TYPE_SWITCH;
        VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
        mmgr_line_put(&value, view->chrome->motion_saved ? "on" : "off");
        (void)mmgr_line_finish(&value);
        values->rows += 1u;
    }
}

// Every section's rows read again from the catalog's Preferences menu and the settings in `entries`, one section after
// another so that each section's rows are together. Less motion, the window's own switch, ends Settings. Colors has
// no rows. Plugins' rows come from the plugins' rights
void gui_preferences_view_rows_read(const GuiPreferencesViewCfg *args)
{
    GuiPreferencesView *const view = args->view;
    GuiPreferenceValues *const values = &view->values;
    GuiPreferences *const preferences = &view->preferences;
    values->rows = 0u;
    // the settings' menu, found by its word and not by its title, which the reader's language changes
    unsigned int settings_menu = 0u;
    const int settings_listed =
        command_line_menu_by_name(&(CommandsWordCfg){.word_text = SETTINGS_MENU, .menu_pointer = &settings_menu});
    for (unsigned int section = 0u; section < GUI_PREFERENCES_SECTIONS; section += 1u)
    {
        preferences->section_first[section] = values->rows;
        if ((section != GUI_PREFERENCES_COLORS) && settings_listed)
        {
            EMBED_CALL(preferences_rows_under, GuiPreferencesViewCfg, .view = view,
                       .at = command_line_menu_list(&(MenusCfg){.menu = settings_menu}), .name = "",
                       .entries = args->entries, .section = section);
        }
        if (section == GUI_PREFERENCES_SETTINGS)
        {
            EMBED_CALL(preferences_reduce_add, GuiPreferencesViewCfg, .view = view);
        }
        else if (section == GUI_PREFERENCES_SHORTCUTS)
        {
            EMBED_CALL(preferences_keys_add, GuiPreferencesViewCfg, .view = view);
        }
        else if (section == GUI_PREFERENCES_MODIFIED)
        {
            EMBED_CALL(preferences_force_add, GuiPreferencesViewCfg, .view = view);
        }
        else if (section == GUI_PREFERENCES_NOTIFICATIONS)
        {
            EMBED_CALL(preferences_notices_add, GuiPreferencesViewCfg, .view = view);
        }
        else if (section == GUI_PREFERENCES_PLUGINS)
        {
            EMBED_CALL(preferences_rights_add, GuiPreferencesViewCfg, .view = view);
        }
        preferences->section_rows[section] = values->rows - preferences->section_first[section];
    }
    // the part reads each row's type to know how a key or a press changes the row
    for (unsigned int row = 0u; row < values->rows; row += 1u)
    {
        preferences->type[row] = values->row[row].type;
    }
    EMBED_CALL(gui_preferences_size.shown, GuiPreferencesSizeCfg, .preferences = preferences);
    preferences->marked = (preferences->marked < preferences->rows) ? preferences->marked : 0u;
}
