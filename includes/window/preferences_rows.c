// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preferences_rows.c: the rows of Preferences. The code reads them from the catalog of the program, its settings and
// its plugins
#include "preferences_view_internal.h"

static const char *const s_preferences_said[WINDOW_PREFERENCES_ANSWERS] = {
    "window-preferences.ask-at-first-use", "window-runs.allow", "window-runs.do-not-allow"};
_Static_assert(WINDOW_PREFERENCES_PLUGINS + 1u == WINDOW_PREFERENCES_SECTIONS,
               "window_preferences_view_rights_read reads the rows of Plugins again as the last rows");

// a percent written into the text `value_out`, a row's value, as a row of Settings says it
void window_preferences_view_percent_text(const WindowPreferencesViewCfg *args)
{
    VerbaLinea line = {args->value_out, EMBED_SIZEOF(((WindowPreferenceRow *)0)->value), 0ULL};
    mmgr_line_decimal(&line, args->percent, 1u);
    mmgr_line_ch(&line, '%');
    (void)mmgr_line_finish(&line);
}

// The section of Preferences that shows the rows under the catalog's chain `name`. The fonts node's rows go in Fonts,
// and the patterns and search nodes' in Files. The sync node's go in Settings Sync, and every other row in Settings
EMBED_INLINE unsigned int preferences_section(const WindowPreferencesViewCfg *args)
{
    if (EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = args->name, .key = "fonts"))
    {
        return WINDOW_PREFERENCES_FONTS;
    }
    if (EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = args->name, .key = "patterns") ||
        EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = args->name, .key = "search"))
    {
        return WINDOW_PREFERENCES_FILES;
    }
    if (EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = args->name, .key = "sync"))
    {
        return WINDOW_PREFERENCES_SYNC;
    }
    return WINDOW_PREFERENCES_SETTINGS;
}

// The section of Preferences for the button of the catalog's command `name`, at the top of the Preferences menu. A
// theme's commands go in Theme, and the settings files' in Modified. WINDOW_PREFERENCES_SECTIONS where it has no button
EMBED_INLINE unsigned int preferences_button_section(const WindowPreferencesViewCfg *args)
{
    if (cellul.starts(&(CatenaFinitaCfg){.src = args->name, .other = "theme-", .cap = LABEL_MAX_LEN}))
    {
        return WINDOW_PREFERENCES_THEME;
    }
    if (EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = args->name, .key = "open-user-settings-json") ||
        EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = args->name, .key = "open-workspace-settings-json"))
    {
        return WINDOW_PREFERENCES_MODIFIED;
    }
    return WINDOW_PREFERENCES_SECTIONS;
}

// A row added at the end of the rows: its section, type, label, key and value, and its note. The note holds the word a
// button's command runs with, or where a line's value comes from. 1, or 0 where the rows are full
EMBED_INLINE int preferences_line_add(const WindowPreferencesViewCfg *args)
{
    WindowPreferenceValues *const values = &args->view->values;
    if (values->rows >= WINDOW_PREFERENCE_ROWS_MAX)
    {
        return 0;
    }
    WindowPreferenceRow *const row = &values->row[values->rows];
    memor.set(&(MemoriaCfg){.dst = row, .val = 0, .bytes = EMBED_SIZEOF(*row)});
    row->section = args->section;
    row->type = args->at;
    VerbaLinea label = {row->label, EMBED_SIZEOF(row->label), 0ULL};
    mmgr_line_put(&label, args->name);
    (void)mmgr_line_finish(&label);
    VerbaLinea key = {row->key, EMBED_SIZEOF(row->key), 0ULL};
    mmgr_line_put(&key, args->key);
    (void)mmgr_line_finish(&key);
    VerbaLinea value = {row->value, EMBED_SIZEOF(row->value), 0ULL};
    mmgr_line_put(&value, (args->value != EMBED_NULL) ? args->value : "");
    (void)mmgr_line_finish(&value);
    VerbaLinea note = {row->note, EMBED_SIZEOF(row->note), 0ULL};
    mmgr_line_put(&note, (args->value_out != EMBED_NULL) ? args->value_out : "");
    (void)mmgr_line_finish(&note);
    values->rows += 1u;
    return 1;
}

// The rows of Keys under the catalog's list `at`, the menu's title `name` before each label. Each command that keys
// run has a row. Its key is `keys.` and the command, and its value is the keys that run it now. A node's rows follow it
EMBED_INLINE void preferences_keys_under(const WindowPreferencesViewCfg *args)
{
    CommandLineItem items[WINDOW_PREFERENCES_ITEMS];
    const unsigned int count =
        command_line_menu_rows(&(MenusCfg){.list = args->at, .items = items, .capacity = WINDOW_PREFERENCES_ITEMS});
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const CommandLineItem *const item = &items[at];
        if ((item->command == EMBED_NULL) || item->hidden || item->line || item->setting)
        {
            continue;
        }
        if (item->list != 0u)
        {
            // a node's commands take their names through the node, as File: New File…
            EMBED_CALL(preferences_keys_under, WindowPreferencesViewCfg, .view = args->view, .at = item->list,
                       .name = args->name, .key = (item->label != EMBED_NULL) ? item->label : item->command);
            continue;
        }
        char label[WINDOW_PREFERENCES_TEXT];
        VerbaLinea label_line = {label, EMBED_SIZEOF(label), 0ULL};
        mmgr_line_put(&label_line, args->name);
        mmgr_line_put(&label_line, ": ");
        if (args->key != EMBED_NULL)
        {
            mmgr_line_put(&label_line, args->key);
            mmgr_line_put(&label_line, " ");
        }
        mmgr_line_put(&label_line, (item->label != EMBED_NULL) ? item->label : item->command);
        (void)mmgr_line_finish(&label_line);
        char key[WINDOW_PREFERENCES_TEXT];
        VerbaLinea key_line = {key, EMBED_SIZEOF(key), 0ULL};
        mmgr_line_put(&key_line, WINDOW_PREFERENCES_KEYS_KEY);
        mmgr_line_put(&key_line, item->command);
        (void)mmgr_line_finish(&key_line);
        (void)EMBED_CALL(preferences_line_add, WindowPreferencesViewCfg, .view = args->view,
                         .section = WINDOW_PREFERENCES_SHORTCUTS, .at = WINDOW_PREFERENCE_TYPE_KEY, .name = label,
                         .key = key, .value = (item->keys != EMBED_NULL) ? item->keys : "");
    }
}

// The rows of Keys: every menu's commands, each menu's in turn
EMBED_INLINE void preferences_keys_add(const WindowPreferencesViewCfg *args)
{
    for (unsigned int menu = 0u; menu < command_line_menus(); menu += 1u)
    {
        EMBED_CALL(preferences_keys_under, WindowPreferencesViewCfg, .view = args->view,
                   .at = command_line_menu_list(&(MenusCfg){.menu = menu}),
                   .name = menu_title_text(&(MenusCfg){.menu = menu}));
    }
}

// The rows of Notices: a button for each type of notice the reader put away, which shows the type again. A line says
// so where no type is away
EMBED_INLINE void preferences_notices_add(const WindowPreferencesViewCfg *args)
{
    char *const away = notices_away_alloc();
    const unsigned long long size =
        (away != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = away, .cap = POOL_BYTES}) : 0ULL;
    int added = 0;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const unsigned long long end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = away,
                                                  .at = at, .size = size, .set = "\n");
        if (end > at)
        {
            char type[WINDOW_PREFERENCES_TEXT];
            VerbaLinea type_line = {type, EMBED_SIZEOF(type), 0ULL};
            mmgr_line_put_n(&type_line, away + at, end - at);
            (void)mmgr_line_finish(&type_line);
            added = EMBED_CALL(preferences_line_add, WindowPreferencesViewCfg, .view = args->view,
                               .section = WINDOW_PREFERENCES_NOTIFICATIONS, .at = WINDOW_PREFERENCE_TYPE_ACTION,
                               .name = type, .key = "notice-show-again",
                               .value = command_line_message("window-preferences.show-again"), .value_out = type) ||
                    added;
        }
        at = end + 1ULL;
    }
    notices_away_end(&(NoticesCfg){.away = away});
    if (!added)
    {
        (void)EMBED_CALL(preferences_line_add, WindowPreferencesViewCfg, .view = args->view,
                         .section = WINDOW_PREFERENCES_NOTIFICATIONS, .at = WINDOW_PREFERENCE_TYPE_LINE,
                         .name = command_line_message("window-preferences.no-notice-put-away"), .key = "", .value = "");
    }
}

// each plugin that declares a right listed in Plugins by its id, without one the list holds already
static void preferences_plugin_rights_each(const PluginIdCfg *args)
{
    WindowPreferences *const preferences = (WindowPreferences *)args->context;
    for (unsigned int at = 0u; at < preferences->plugins; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){
                .src = preferences->plugin_name[at], .other = args->id, .cap = WINDOW_PREFERENCES_TEXT}))
        {
            return;
        }
    }
    EMBED_CALL(window_preferences_size.plugin_add, WindowPreferencesSizeCfg, .preferences = preferences,
               .text = args->id);
}

// The rows of Plugins: the plugins' list read again, then a choice for each right that each plugin declares. A row's
// key is WINDOW_PREFERENCES_RIGHTS_KEY, the plugin's id, a `.` and the right's name. Its value says the reader's
// answer, and its note holds the answers that it steps through. A key past its bound has no row
EMBED_INLINE void preferences_rights_add(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesView *const view = args->view;
    WindowPreferences *const preferences = &view->preferences;
    const WindowPreferenceValues *const values = &view->values;
    char choices[WINDOW_PREFERENCES_TEXT * 2u];
    VerbaLinea chosen = {choices, EMBED_SIZEOF(choices), 0ULL};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        mmgr_line_put(&chosen, command_line_message(s_preferences_said[at]));
        mmgr_line_ch(&chosen, '|');
    }
    (void)mmgr_line_finish(&chosen);
    EMBED_CALL(window_preferences_size.plugins_clear, WindowPreferencesSizeCfg, .preferences = preferences);
    // a program with no plugins gives no rights, and the section has no row
    const PreferenceRightsNs *const rights = view->program->rights;
    if (rights == EMBED_NULL)
    {
        return;
    }
    EMBED_CALL(rights->plugins_each, PluginsEachIdCfg, .each = preferences_plugin_rights_each, .context = preferences);
    const unsigned int first = preferences->section_first[WINDOW_PREFERENCES_PLUGINS];
    for (unsigned int plugin = 0u; plugin < preferences->plugins; plugin += 1u)
    {
        const char *const id = preferences->plugin_name[plugin];
        preferences->plugin_first[plugin] = values->rows - first;
        const unsigned int declared = EMBED_CALL(rights->declared, PreferenceRightsCfg, .id = id, .right = 0u);
        for (unsigned int right = 0u; right < PREFERENCE_RIGHTS; right += 1u)
        {
            const char *const name = EMBED_CALL(rights->right_name, PreferenceRightsCfg, .id = id, .right = right);
            char key[WINDOW_PREFERENCES_TEXT];
            VerbaLinea keyed = {key, EMBED_SIZEOF(key), 0ULL};
            mmgr_line_put(&keyed, WINDOW_PREFERENCES_RIGHTS_KEY);
            mmgr_line_put(&keyed, id);
            mmgr_line_ch(&keyed, '.');
            mmgr_line_put(&keyed, name);
            if (((declared & (1u << right)) == 0u) || (mmgr_line_finish(&keyed) == 0ULL))
            {
                continue;
            }
            const unsigned int answer = EMBED_CALL(rights->answer, PreferenceRightsCfg, .id = id, .right = right);
            unsigned int said = 0u;
            while ((said + 1u < 3u) && (preferences_answers[said] != answer))
            {
                said += 1u;
            }
            (void)EMBED_CALL(preferences_line_add, WindowPreferencesViewCfg, .view = view,
                             .section = WINDOW_PREFERENCES_PLUGINS, .at = WINDOW_PREFERENCE_TYPE_CHOICE, .name = name,
                             .key = key, .value = command_line_message(s_preferences_said[said]), .value_out = choices);
        }
        preferences->plugin_rows[plugin] = values->rows - first - preferences->plugin_first[plugin];
    }
}

// The rows of Plugins read again in place, as an answer changes outside Preferences. Plugins is the last section. Its
// rows are thus the last rows
void window_preferences_view_rights_read(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesView *const view = args->view;
    WindowPreferences *const preferences = &view->preferences;
    WindowPreferenceValues *const values = &view->values;
    values->rows = preferences->section_first[WINDOW_PREFERENCES_PLUGINS];
    EMBED_CALL(preferences_rights_add, WindowPreferencesViewCfg, .view = view);
    preferences->section_rows[WINDOW_PREFERENCES_PLUGINS] =
        values->rows - preferences->section_first[WINDOW_PREFERENCES_PLUGINS];
    for (unsigned int row = preferences->section_first[WINDOW_PREFERENCES_PLUGINS]; row < values->rows; row += 1u)
    {
        preferences->type[row] = values->row[row].type;
    }
    EMBED_CALL(window_preferences_size.shown, WindowPreferencesSizeCfg, .preferences = preferences);
    preferences->marked = (preferences->marked < preferences->rows) ? preferences->marked : 0u;
    view->pending = 1;
}

// The lines of Modified: each setting a settings file sets, and its value in force. Then the file and the part of it
// the value comes from. The window reads the reader's own settings files and the tree's. A line says so where none
// sets one
EMBED_INLINE void preferences_force_add(const WindowPreferencesViewCfg *args)
{
    typedef struct
    {
        MachineChain reader;
        MachineChain tree;
        Layers layers;
    } PreferencesForceRead;
    PreferencesForceRead *const read = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*read), g_settings_owner);
    if (read == EMBED_NULL)
    {
        return;
    }
    const WindowPreferencesProgram *const program = args->view->program;
    const char *const open = (program->root != EMBED_NULL) ? program->root() : EMBED_NULL;
    const char *const root = (open != EMBED_NULL) ? open : "";
    EMBED_CALL(settings_path_table.reader, SettingsPathCfg, .chain = &read->reader);
    EMBED_CALL(settings_path_table.tree, SettingsPathCfg, .root = root, .chain = &read->tree);
    EMBED_CALL(settings_root.layers, SettingsRootCfg, .reader = &read->reader, .tree = &read->tree, .root = root,
               .layers = &read->layers);
    const Layers *const layers = &read->layers;
    int added = 0;
    for (unsigned int at = 0u; (layers->text != EMBED_NULL) && (at < layers->froms); at += 1u)
    {
        const LayerSource *const source = &layers->from[at];
        // the first part of a key's parts is the part in force; the parts under it repeat its key
        if ((at != 0u) && cellul.eq(&(CatenaFinitaCfg){.src = layers->text + layers->from[at - 1u].key,
                                                       .other = layers->text + source->key,
                                                       .cap = POOL_BYTES}))
        {
            continue;
        }
        char from[WINDOW_PREFERENCES_TEXT * 2u];
        VerbaLinea from_line = {from, EMBED_SIZEOF(from), 0ULL};
        mmgr_line_put(&from_line, layers->text + source->file);
        if (source->has_part)
        {
            mmgr_line_put(&from_line, " for ");
            mmgr_line_put(&from_line, layers->text + source->part);
        }
        (void)mmgr_line_finish(&from_line);
        added = EMBED_CALL(preferences_line_add, WindowPreferencesViewCfg, .view = args->view,
                           .section = WINDOW_PREFERENCES_MODIFIED, .at = WINDOW_PREFERENCE_TYPE_LINE,
                           .name = layers->text + source->key, .key = layers->text + source->key,
                           .value = layers->text + source->text, .value_out = from) ||
                added;
    }
    if (!added)
    {
        (void)EMBED_CALL(preferences_line_add, WindowPreferencesViewCfg, .view = args->view,
                         .section = WINDOW_PREFERENCES_MODIFIED, .at = WINDOW_PREFERENCE_TYPE_LINE,
                         .name = command_line_message("window-preferences.no-settings-file-sets"), .key = "",
                         .value = "");
    }
    if (read->layers.text != EMBED_NULL)
    {
        platform_text_ended(&read->layers.grown);
    }
    const MachineChain *const chains[2] = {&read->reader, &read->tree};
    for (unsigned int chain = 0u; chain < 2u; chain += 1u)
    {
        if (chains[chain]->json.node != EMBED_NULL)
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
EMBED_INLINE void preferences_row_add(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesView *const view = args->view;
    WindowPreferenceValues *const values = &view->values;
    if ((values->rows >= WINDOW_PREFERENCE_ROWS_MAX) ||
        (EMBED_CALL(preferences_section, WindowPreferencesViewCfg, .name = args->name) != args->section))
    {
        return;
    }
    WindowPreferenceRow *const row = &values->row[values->rows];
    memor.set(&(MemoriaCfg){.dst = row, .val = 0, .bytes = EMBED_SIZEOF(*row)});
    row->section = args->section;
    VerbaLinea key = {row->key, EMBED_SIZEOF(row->key), 0ULL};
    if (args->name[0] != '\0')
    {
        mmgr_line_put(&key, args->name);
        mmgr_line_ch(&key, '.');
    }
    mmgr_line_put(&key, args->item->command);
    VerbaLinea label = {row->label, EMBED_SIZEOF(row->label), 0ULL};
    mmgr_line_put(&label, (args->item->label != EMBED_NULL) ? args->item->label : args->item->command);
    if ((mmgr_line_finish(&key) == 0ULL) || (mmgr_line_finish(&label) == 0ULL))
    {
        return;
    }
    const char *const takes = (args->item->args != EMBED_NULL) ? args->item->args : "";
    const unsigned long long taken = cellul.len(&(CatenaFinitaCfg){.src = takes, .cap = WINDOW_PREFERENCES_TEXT * 2u});
    char saved_text[WINDOW_PREFERENCES_TEXT];
    const char *const saved = state_entry_value(&(StateEntryCfg){
        .entries = args->entries, .key = row->key, .out = saved_text, .capacity = EMBED_SIZEOF(saved_text)});
    if (EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = row->key, .key = WINDOW_PREFERENCES_ZOOM_KEY))
    {
        row->type = WINDOW_PREFERENCE_TYPE_ZOOM;
        EMBED_CALL(window_preferences_view_percent_text, WindowPreferencesViewCfg, .value_out = row->value,
                   .percent = EMBED_CALL(window_preferences_step.preference_zoom_percent, WindowPreferencesStepCfg,
                                         .step = values->zoom_step));
    }
    else if (EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = takes, .key = "<percent>"))
    {
        row->type = WINDOW_PREFERENCE_TYPE_PERCENT;
        const int bar =
            EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = row->key, .key = WINDOW_PREFERENCES_BAR_KEY);
        const int editor = EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = row->key,
                                      .key = WINDOW_PREFERENCES_EDITOR_KEY);
        // an opacity that nothing sets is whole
        unsigned int percent = WINDOW_PREFERENCE_OPACITY_MAX;
        EMBED_CALL(window_preferences_view_percent_read, WindowPreferencesViewCfg, .value = saved,
                   .percent_out = &percent);
        if (bar || editor)
        {
            percent = bar ? values->bar_percent : values->editor_percent;
        }
        EMBED_CALL(window_preferences_view_percent_text, WindowPreferencesViewCfg, .value_out = row->value,
                   .percent = percent);
    }
    else if (EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = takes, .key = "[on|off]"))
    {
        // a switch the CLI saves as true or false; one that nothing sets is as the program starts it, off for most
        row->type = WINDOW_PREFERENCE_TYPE_SWITCH;
        const int first = (view->program->switched != EMBED_NULL) &&
                          EMBED_CALL(view->program->switched, WindowPreferencesViewCfg, .view = view, .key = row->key);
        const int on = (saved != EMBED_NULL)
                           ? EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = saved, .key = "true")
                           : first;
        VerbaLinea value = {row->value, EMBED_SIZEOF(row->value), 0ULL};
        mmgr_line_put(&value, on ? "on" : "off");
        (void)mmgr_line_finish(&value);
    }
    else if ((takes[0] == '[') &&
             (cellul.chr(&(CatenaFinitaCfg){.src = takes, .cap = taken, .byte = '|'}) != EMBED_NULL))
    {
        // the words between the brackets are the choices, and the first one stands where nothing sets the row
        row->type = WINDOW_PREFERENCE_TYPE_CHOICE;
        const unsigned long long inside =
            cellul.span_not(&(CatenaFinitaCfg){.src = takes + 1, .cap = taken - 1ULL, .other = "]"});
        VerbaLinea choices = {row->note, EMBED_SIZEOF(row->note), 0ULL};
        mmgr_line_put_n(&choices, takes + 1, inside);
        (void)mmgr_line_finish(&choices);
        VerbaLinea value = {row->value, EMBED_SIZEOF(row->value), 0ULL};
        mmgr_line_put_n(
            &value, (saved != EMBED_NULL) ? saved : row->note,
            (saved != EMBED_NULL)
                ? cellul.len(&(CatenaFinitaCfg){.src = saved, .cap = WINDOW_PREFERENCES_TEXT})
                : cellul.span_not(&(CatenaFinitaCfg){.src = row->note, .cap = WINDOW_PREFERENCES_TEXT, .other = "|"}));
        (void)mmgr_line_finish(&value);
    }
    else
    {
        const int counts = EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = takes, .key = "<count>");
        unsigned int number = 0u;
        const int ranges = counts && (view->program->ranged != EMBED_NULL) &&
                           EMBED_CALL(view->program->ranged, WindowPreferencesViewCfg, .view = view, .key = row->key,
                                      .row_out = row, .percent_out = &number);
        row->type = ranges ? WINDOW_PREFERENCE_TYPE_RANGE
                           : (counts ? WINDOW_PREFERENCE_TYPE_COUNT : WINDOW_PREFERENCE_TYPE_TEXT);
        VerbaLinea value = {row->value, EMBED_SIZEOF(row->value), 0ULL};
        if (ranges)
        {
            EMBED_CALL(window_preferences_view_percent_read, WindowPreferencesViewCfg, .value = saved,
                       .percent_out = &number);
            number = (number < row->least) ? row->least : ((number > row->most) ? row->most : number);
            mmgr_line_decimal(&value, number, 1u);
        }
        else
        {
            mmgr_line_put(&value, (saved != EMBED_NULL) ? saved : "");
        }
        (void)mmgr_line_finish(&value);
    }
    values->rows += 1u;
}

// The rows of the section `section` under the catalog's list `at`, the chain `name` before their keys. Each setting
// is a row, each command a button, and each node's rows come after it under its own chain. A setting of `each` key,
// as the keys of each command, has a section of its own and no row here. A command at the top of the menu is a button
// where its section is one. A command in a node is a button of the node's section
EMBED_INLINE void preferences_rows_under(const WindowPreferencesViewCfg *args)
{
    CommandLineItem items[WINDOW_PREFERENCES_ITEMS];
    const unsigned int count =
        command_line_menu_rows(&(MenusCfg){.list = args->at, .items = items, .capacity = WINDOW_PREFERENCES_ITEMS});
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const CommandLineItem *const item = &items[at];
        if ((item->command == EMBED_NULL) || item->hidden || item->each)
        {
            continue;
        }
        const unsigned int button_section =
            (args->name[0] == '\0')
                ? EMBED_CALL(preferences_button_section, WindowPreferencesViewCfg, .name = item->command)
                : EMBED_CALL(preferences_section, WindowPreferencesViewCfg, .name = args->name);
        const char *const label = (item->label != EMBED_NULL) ? item->label : item->command;
        if (item->setting)
        {
            EMBED_CALL(preferences_row_add, WindowPreferencesViewCfg, .view = args->view, .item = item,
                       .name = args->name, .entries = args->entries, .section = args->section);
        }
        else if ((item->list == 0u) && !item->line && (button_section == args->section))
        {
            (void)EMBED_CALL(preferences_line_add, WindowPreferencesViewCfg, .view = args->view,
                             .section = args->section, .at = WINDOW_PREFERENCE_TYPE_ACTION, .name = label,
                             .key = item->command, .value = label);
        }
        else if ((item->list != 0u) && (args->name[0] == '\0'))
        {
            // a node of the menu, one level down: its chain is its own command
            EMBED_CALL(preferences_rows_under, WindowPreferencesViewCfg, .view = args->view, .at = item->list,
                       .name = item->command, .entries = args->entries, .section = args->section);
        }
    }
}

// Less motion, the window's own switch, added as a row of Settings
EMBED_INLINE void preferences_reduce_add(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesView *const view = args->view;
    WindowPreferenceValues *const values = &view->values;
    if (values->rows < WINDOW_PREFERENCE_ROWS_MAX)
    {
        WindowPreferenceRow *const row = &values->row[values->rows];
        memor.set(&(MemoriaCfg){.dst = row, .val = 0, .bytes = EMBED_SIZEOF(*row)});
        VerbaLinea label = {row->label, EMBED_SIZEOF(row->label), 0ULL};
        mmgr_line_put(&label, command_line_message("window-preferences.reduce-motion"));
        (void)mmgr_line_finish(&label);
        VerbaLinea key = {row->key, EMBED_SIZEOF(row->key), 0ULL};
        mmgr_line_put(&key, WINDOW_PREFERENCES_REDUCE_KEY);
        (void)mmgr_line_finish(&key);
        row->type = WINDOW_PREFERENCE_TYPE_SWITCH;
        VerbaLinea value = {row->value, EMBED_SIZEOF(row->value), 0ULL};
        mmgr_line_put(&value, view->chrome->motion_saved ? "on" : "off");
        (void)mmgr_line_finish(&value);
        values->rows += 1u;
    }
}

// Every section's rows read again from the catalog's Preferences menu and the settings in `entries`, one section after
// another so that each section's rows are together. Less motion, the window's own switch, ends Settings. Colors has
// no rows. Plugins' rows come from the plugins' rights
void window_preferences_view_rows_read(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesView *const view = args->view;
    WindowPreferenceValues *const values = &view->values;
    WindowPreferences *const preferences = &view->preferences;
    values->rows = 0u;
    // the settings' menu, found by its word and not by its title, which the reader's language changes
    unsigned int settings_menu = 0u;
    const int settings_listed =
        command_line_menu_by_name(&(CommandsWordCfg){.word_text = SETTINGS_MENU, .menu_pointer = &settings_menu});
    for (unsigned int section = 0u; section < WINDOW_PREFERENCES_SECTIONS; section += 1u)
    {
        preferences->section_first[section] = values->rows;
        if ((section != WINDOW_PREFERENCES_COLORS) && settings_listed)
        {
            EMBED_CALL(preferences_rows_under, WindowPreferencesViewCfg, .view = view,
                       .at = command_line_menu_list(&(MenusCfg){.menu = settings_menu}), .name = "",
                       .entries = args->entries, .section = section);
        }
        if (section == WINDOW_PREFERENCES_SETTINGS)
        {
            EMBED_CALL(preferences_reduce_add, WindowPreferencesViewCfg, .view = view);
        }
        else if (section == WINDOW_PREFERENCES_SHORTCUTS)
        {
            EMBED_CALL(preferences_keys_add, WindowPreferencesViewCfg, .view = view);
        }
        else if (section == WINDOW_PREFERENCES_MODIFIED)
        {
            EMBED_CALL(preferences_force_add, WindowPreferencesViewCfg, .view = view);
        }
        else if (section == WINDOW_PREFERENCES_NOTIFICATIONS)
        {
            EMBED_CALL(preferences_notices_add, WindowPreferencesViewCfg, .view = view);
        }
        else if (section == WINDOW_PREFERENCES_PLUGINS)
        {
            EMBED_CALL(preferences_rights_add, WindowPreferencesViewCfg, .view = view);
        }
        preferences->section_rows[section] = values->rows - preferences->section_first[section];
    }
    // the part reads each row's type to know how a key or a press changes the row
    for (unsigned int row = 0u; row < values->rows; row += 1u)
    {
        preferences->type[row] = values->row[row].type;
    }
    EMBED_CALL(window_preferences_size.shown, WindowPreferencesSizeCfg, .preferences = preferences);
    preferences->marked = (preferences->marked < preferences->rows) ? preferences->marked : 0u;
}
